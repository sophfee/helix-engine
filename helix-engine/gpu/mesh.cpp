// ReSharper disable CppCStyleCast
// ReSharper disable CppClangTidyCertErr33C

// ReSharper disable CppClangTidyMiscUseAnonymousNamespace
// ReSharper disable CppTooWideScope
#include "mesh.hpp"
#include "gltf.h"
#include <Windows.h>

#include <future>
#include <cassert>
#include <utility>

#include "material.hpp"
#include "util.hpp"
#include "khr/ktx.h"
#include "khr/ktx_ext.h"
#include "loaders/dds.hpp"

#include "mesh.hpp"

#include <glm/gtx/string_cast.hpp>

#include "draw_list.hpp"
#include "driver.hpp"
#include "png.h"
#include "backends/vulkan_backend.hpp"
#include "engine/engine.h"
#include "engine/main-loop.hpp"
#include "renderers/renderer.hpp"

namespace {
	template <typename T>
	[[maybe_unused]] T const *accessorPtr(gltf::Data const &data, gltf::id const accessor_id) {
		gltf::Accessor const &acc = data.accessors[accessor_id];
		assert(
			acc.get_stride() == sizeof(T) &&
			"Stride (size of each contiguous element) of the given GLTFAccessor is unequal to the type parameter T.");
		gltf::BufferView const &bv = data.buffer_views[acc.get_buffer_view()];
		assert(
			bv.stride == acc.get_stride() &&
			"Accessor stride (procedural) and Buffer view stride (set by GLTF file) are inequal.");
		gltf::Buffer const &buf = data.buffers[bv.buffer];
		return reinterpret_cast<T const*>(buf.get_data().data() + bv.offset + acc.get_offset());
	}

	template <typename T>
	std::span<T> accessor_span(gltf::Data const &data, gltf::id const accessor_id) {
		gltf::Accessor const &acc = data.accessors[accessor_id];
		const size_t acc_stride = acc.get_stride();
		assert(
			acc_stride == sizeof(T) &&
			"Stride (size of each contiguous element) of the given GLTFAccessor is unequal to the type parameter T.");
		gltf::BufferView const &bv = data.buffer_views[acc.get_buffer_view()];
		assert(
			(bv.stride == acc.get_stride() || bv.stride == 0) &&
			"Accessor stride (procedural) and Buffer view stride (set by GLTF file) are inequal.");
		gltf::Buffer const &buf = data.buffers[bv.buffer];
		T *pointer = reinterpret_cast<T*>(const_cast<char*>(buf.get_data().data() + bv.offset + acc.get_offset()));
		std::span spaniard(pointer, acc.get_count());
		return spaniard;
	}
}

#define GLTF_USE_MANY_BUFFERS

Mesh::Mesh() {
}

Mesh::Mesh(gltf::Data const &data) {
}

Mesh::Mesh(gltf::Data const &data, _STD size_t const mesh_id) {
}

Mesh::Mesh(gltf::Data &data, std::size_t const mesh_id, Vector<SharedPtr<gltf::Buffer>> &views) {
	process_mesh(data, data.meshes[mesh_id], views);
}

Mesh::Mesh(gltf::Data &data, _STD size_t const mesh_id, [[maybe_unused]] _STD size_t skin_id) {
}

Mesh::~Mesh() {
	IGpuDriver *driver = GraphicsSystem::get_driver();
	driver->destroy_bind_group(bind_group_);
	driver->destroy_buffer(buffer_);
}

_STD size_t Mesh::get_sub_mesh_count() const {
	return 1;
}

void Mesh::draw_sub_mesh(RenderPassInfo const &info, _STD size_t const submesh) {
}

void Mesh::draw_all_sub_meshes(RenderPassInfo const &info) {
	const RID cmd = info.cmd;

	IGpuDriver *driver = GraphicsSystem::get_driver();
#ifdef INDIVIDUAL_DRAW_CALLS
	for (const Primitive &prim : buffers_) {
		SharedPtr<Material> const &material = prim.material;

		//if (!material)
		//	continue;
		if (material->bind_group_.lower == 0)
			continue;

		PushConstantRangeDescriptor descriptor{
			.visibility = gfx::ShaderStage::eVertex | gfx::ShaderStage::eFragment,
			.offset = sizeof(float4x4) + sizeof(GpuDeviceAddress) * 2,
			.size = sizeof(GpuDeviceAddress) * 4 + sizeof(u32)
		};

		driver->bind_vertex_buffer(cmd, VertexBufferDescriptor{
			                           .buffer = prim.vertex_buffer,
			                           .binding = 0,
			                           .offset = 0
		                           });

		driver->bind_index_buffer(cmd, IndexBufferDescriptor{
			                          .buffer = prim.vertex_buffer,
			                          .index_type = gfx::IndexType::eUInt32,
			                          .offset = prim.vertex_offset,
		                          });

		driver->set_bind_group(cmd, info.pipeline_layout, 0, material->bind_group_, gfx::ShaderStage::eFragment);
		driver->draw_indexed(cmd, static_cast<u32>(prim.index_count), 1, 0, 0, 0);
		//constexpr uint32_t taskDispatchX = 32;
		//uint32_t xCount = (meshlet_count + (taskDispatchX - 1)) / taskDispatchX;
		//driver->DispatchMesh(cmd, meshlet_count, 1, 1);
	}
#else
	// multi draw indirect

	bool any_material_dirty = false;

	for (const SharedPtr<Material> &material : materials) {
		material->update(info.material_bind_group_layout);
		if (material->dirty_bind_group) {
			any_material_dirty = true;
			break;
		}
	}

	if (!bind_group_.valid() || any_material_dirty) {
		Vector<BindingResource::ImageBinding> diffuses(materials.size());
		Vector<BindingResource::ImageBinding> normals(materials.size());
		Vector<BindingResource::ImageBinding> orms(materials.size());

		for (std::size_t i = 0; i < materials.size(); ++i) {
			diffuses[i] = BindingResource::ImageBinding(materials[i]->get_diffuse_texture_view(),
			                                            gfx::ImageLayout::eReadOnly);
			normals[i] = BindingResource::ImageBinding(materials[i]->get_normal_texture_view(),
			                                           gfx::ImageLayout::eReadOnly);
			orms[i] = BindingResource::ImageBinding(materials[i]->get_orm_texture_view(), gfx::ImageLayout::eReadOnly);
			materials[i]->dirty_bind_group = false;
		}

		RID sampler_ = driver->get_default_sampler();

		BindGroupDescriptor bind_group_descriptor{
			.label = "enter name here",
			.layout = info.material_bind_group_layout,
			.entries = {
				BindGroupEntryDescriptor{
					.binding = 0,
					.resource = diffuses
				},
				BindGroupEntryDescriptor{
					.binding = 1,
					.resource = orms
				},
				BindGroupEntryDescriptor{
					.binding = 2,
					.resource = normals
				},
				BindGroupEntryDescriptor{
					.binding = 3,
					.resource = BindingResource(sampler_)
				}
			}
		};

		if (bind_group_.valid())
			driver->update_bind_group(bind_group_, bind_group_descriptor.entries);
		else
			bind_group_ = driver->create_bind_group(bind_group_descriptor);
	}
	driver->bind_vertex_buffer(cmd, VertexBufferDescriptor{
		                           .buffer = buffer_,
		                           .binding = 0,
		                           .offset = vertex_buffer_offset_
	                           });
	driver->bind_index_buffer(cmd, IndexBufferDescriptor{
		                          .buffer = buffer_,
		                          .index_type = gfx::IndexType::eUInt32,
		                          .offset = index_buffer_offset_
	                          });
	if (info.pass == RenderPassType::Normal)
		driver->set_bind_group(cmd, info.pipeline_layout, 0, bind_group_, gfx::ShaderStage::eFragment);
	driver->draw_indexed_indirect(cmd, buffer_, 0, buffer_, count_offset_, 16, 20);
#endif
}

void Mesh::set_material(std::size_t const index, SharedPtr<Material> const &material) {
}

constexpr auto alloc_block_step = 0x100000;

#undef min
#undef max


void Mesh::process_mesh_and_skin(gltf::Data &data, gltf::Mesh &mesh, gltf::skin &skin) {
}

static void dds_load(gltf::Image const &image, std::shared_ptr<RID> const &impl) {
	FILE *F;
	errno_t const ore = fopen_s(&F, image.file.c_str(), "rb");
	assert(ore == 0 && F != nullptr);
	std::string err;
	Error const res = DDS_UploadFromStdIO(F, impl, err);
	if (res != OK) __debugbreak();
	assert(res == OK);
	// The loader may close the file on its own.
	if (F)
		assert(fclose(F) == 0);
}

static void ktx_load(gltf::Image const &image, std::shared_ptr<Texture> const &impl) {
	auto const ktx2 = image.ktx2_texture;
	// Error const res = ktx::textureLoad(ktx2, impl->texture_object_);
	//assert(res == OK);

	ktxTexture_Destroy(ktx2);
}

static RID png_load(Mesh &mesh, gltf::Image const &image, std::shared_ptr<RID> impl) {
	IGpuDriver *driver = GraphicsSystem::get_driver();

	const ImageDescriptor desc{
		.label = "image",
		.format = gfx::Format::eRgba8Unorm,
		.usage = gfx::ImageUsage::eSampled | gfx::ImageUsage::eTransferDst,
		.size = uvec3(static_cast<u32>(4096), static_cast<u32>(4096), 1u)
	};
	RID real_rid = driver->create_image(desc);

	//mesh.async_tasks_.push_back(std::async([&mesh, real_rid, image, impl] {
	//IGpuDriver *driver = GraphicsSystem::get_driver();
	// std::shared_ptr should almost always be copied! The IDE will yell at you but this is good practice with concurrency.
	FILE *f;
	std::string uri(image.uri);
	assert(fopen_s(&f,image.uri.c_str(), "rb") == 0);

	png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
	png_infop info_ptr = png_create_info_struct(png_ptr);
	png_init_io(png_ptr, f);
	png_read_info(png_ptr, info_ptr);

	png_byte const bit_depth = png_get_bit_depth(png_ptr, info_ptr);
	png_byte const channels = png_get_channels(png_ptr, info_ptr);
	int const w = static_cast<int>(png_get_image_width(png_ptr, info_ptr));
	int const h = static_cast<int>(png_get_image_height(png_ptr, info_ptr));

	//driver->image_create(real_rid, desc);

	*impl = real_rid;

	png_byte const color_type = png_get_color_type(png_ptr, info_ptr);

	if (color_type == PNG_COLOR_TYPE_PALETTE)
		png_set_palette_to_rgb(png_ptr);
	if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8)
		png_set_expand_gray_1_2_4_to_8(png_ptr);
	if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS))
		png_set_tRNS_to_alpha(png_ptr);
	if (bit_depth == 16)
		png_set_strip_16(png_ptr);
	if (color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_GRAY_ALPHA)
		png_set_gray_to_rgb(png_ptr);
	if (channels != 4)
		png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER); // adds opaque alpha

	png_read_update_info(png_ptr, info_ptr);

	size_t const rowbytes = png_get_rowbytes(png_ptr, info_ptr);
	VkDeviceSize const alloc_size = rowbytes * h;

	const BufferDescriptor buffer_create_desc = {
		.size = static_cast<u64>(w * h * 4),
		.usage = gfx::BufferUsage::eTransferSrc,
		.memory_usage = gfx::MemoryUsage::eAuto,
		.allocation_hints = gfx::AllocationHint::eHostSequentialWrite | gfx::AllocationHint::eAllowTransferInstead |
		                    gfx::AllocationHint::eMapped
	};

	const RID staging_buffer = driver->create_buffer(buffer_create_desc);
	u8 *data = (u8*)driver->get_mapped_data(staging_buffer);

	std::vector<png_bytep> rowPointers(h);
	for (int i = 0; i < h; i++) {
		rowPointers[i] = (png_bytep)data + i * rowbytes;
	}

	png_read_image(png_ptr, rowPointers.data());
	for (ptrdiff_t i = 0; i < static_cast<ptrdiff_t>(h); i++) {
		memcpy(data + i * rowbytes, rowPointers[i], rowbytes);
	}

	VkGraphicsDriverBackend *vk = dynamic_cast<VkGraphicsDriverBackend*>(driver);
	assert(vk != nullptr &&
		"load_image_from_buffer is currently only implemented on the Vulkan backend, and you are not using the Vulkan backend.");

	VkBufferImageCopy2 imageCopy2{
		.sType = VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
		.bufferRowLength = static_cast<u32>(w),
		.bufferImageHeight = static_cast<u32>(h),
		.imageSubresource = {
			.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
			.mipLevel = 0,
			.baseArrayLayer = 0,
			.layerCount = 1
		},
		.imageOffset = {
			.x = 0,
			.y = 0,
			.z = 0
		},
		.imageExtent = {
			.width = static_cast<u32>(w),
			.height = static_cast<u32>(h),
			.depth = 1
		}
	};
	const VkFence fence = vk->load_image_from_buffer(real_rid, staging_buffer, imageCopy2);

	png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
	fclose(f);
	static Vector<std::future<void>> futures;
	Engine::get_singleton()->add_lazy_task_to_main_thread_queue([&vk, fence, staging_buffer] {
		VkResult result = vkWaitForFences(vk->get_device(), 1, &fence, VK_TRUE, 10);
		if (result == VK_SUCCESS) {
			vk->destroy_buffer(staging_buffer); // lazy but i hope it works!
			vkDestroyFence(vk->get_device(), fence, nullptr);
			return true;
		}
		return false;
	});
	return real_rid;
}

#if 0
static void loadPNG(gltf::Image const &image, std::shared_ptr<Texture> const &impl) {
	std::string const cached_image_path = ".local/img-cache/" + std::to_string(image.hash_value) + ".hltx";

	bool const image_is_compressed = image.compressed || image.is_dds || image.is_ktx2;
	gl::InternalFormat internal_format;
	gl::PixelFormat pixel_format;
	channelsToInternalFormat(image.channels, image_is_compressed, internal_format, pixel_format);
	impl->allocate(image.size, 1, internal_format);
	if (image.compressed) {
		impl->uploadImage2D(
			image.external_data->data(),
			0,
			ivec2(0, 0),
			image.size,
			pixel_format,
			gl::PixelType::UnsignedByte
		);
		impl->setFilter(gl::TextureMinFilter::LinearMipmapLinear, gl::TextureMagFilter::Linear);
	}
	else if (image.external_data->data() != nullptr) {
		impl->uploadImage2D(
			image.external_data->data(),
			0,
			ivec2(0, 0),
			image.size,
			pixel_format,
			gl::PixelType::UnsignedByte
		);

		image.external_data->clear();
		image.external_data->shrink_to_fit();

		glMemoryBarrier(GL_TEXTURE_UPDATE_BARRIER_BIT);

		std::vector<u8> compressed_data;
		impl->imageData(compressed_data, 0);

		_STD wstring wImageUid = string_to_wstring(cached_image_path);

		FILE *compressed_data_file = fopen(cached_image_path.c_str(), "wb");
		assert(compressed_data_file != nullptr);

		u16 const size_data[2]{static_cast<u16>(image.size.x), static_cast<u16>(image.size.y)};
		assert(fwrite(size_data, sizeof(u16), 2, compressed_data_file) == 2);

		u8 const channels_image = static_cast<u8>(image.channels);
		assert(fwrite(&channels_image, 1, 1, compressed_data_file) == 1);
		assert(
			fwrite(compressed_data.data(), 1, compressed_data.size(), compressed_data_file) == compressed_data.size());
		assert(fclose(compressed_data_file) == 0);
	}
}
#endif

static RID load_texture(Mesh &mesh, const gltf::Data &data, gltf::Texture &texture) {
	if (texture.impl_exists)
		//< Should this be marked as Likely? Texture loading is fairly lazy, in the sense we don't do any manual checking of existence up until now. Materials share textures quite often.
		return {};

	texture.impl = std::make_shared<RID>();
	texture.impl_exists = true;

	gltf::Image const &image = data.images[texture.source];
	SharedPtr<RID> const impl = texture.impl;
	switch (image.image_type) {
	case gltf::eDDS:
		dds_load(image, impl);
		break;
	case gltf::eKTX2:
		//loadKTX2(image, impl);
		break;
	case gltf::ePNG:
		return png_load(mesh, image, impl);
	case gltf::eGeneric:
		break;
	}
	return *impl;
}

static RID load_texture(Mesh &mesh, gltf::Data &data, gltf::id const texture_id) {
	//< Bounds check.
	std::size_t const texture_index = static_cast<std::size_t>(texture_id);
	if (texture_index >= data.textures.size()) {
		assert(false && "Texture ID out of bounds");
		return {};
	}
	return load_texture(mesh, data, data.textures[texture_index]);
}

static SharedPtr<Material> load_material(Mesh &mesh, gltf::Data &data, gltf::Material &gltf_material) {
	if (gltf_material.impl != nullptr)
		return gltf_material.impl;

	const SharedPtr<Material> mtl = std::make_shared<Material>();

	mtl->roughness_ = gltf_material.pbr_metallic_roughness.roughness_factor;
	mtl->metallic_ = gltf_material.pbr_metallic_roughness.metallic_factor;
	mtl->emissive_color_mod_ = gltf_material.emissive_factor;

	if (gltf_material.pbr_metallic_roughness.base_color_texture.exists) {
		gltf::id const texture_id = gltf_material.pbr_metallic_roughness.base_color_texture.index;
		//std::future<RID> const impl = ;
		mtl->set_diffuse_texture(load_texture(mesh, data, texture_id),
		                         gltf_material.pbr_metallic_roughness.base_color_factor);
		//mtl->setDiffuse(*impl, gltf_material.pbr_metallic_roughness.base_color_factor);
	}

	if (gltf_material.pbr_metallic_roughness.metallic_roughness_texture.exists) {
		gltf::id const texture_id = gltf_material.pbr_metallic_roughness.metallic_roughness_texture.index;
		mtl->set_orm_texture(load_texture(mesh, data, texture_id));
	}

	if (gltf_material.normal_texture.exists) {
		gltf::id const texture_id = gltf_material.normal_texture.index;
		mtl->set_normal_texture(load_texture(mesh, data, texture_id));
	}

	if (gltf_material.emissive_texture.exists) {
		gltf::id const texture_id = gltf_material.emissive_texture.index;
		mtl->set_emissive_texture(load_texture(mesh, data, texture_id));
	}

	gltf_material.impl = mtl;
	return mtl;
}

static SharedPtr<Material> load_material(Mesh &mesh, gltf::Data &data, u32 const material_id) {
	std::size_t const material_index = static_cast<std::size_t>(material_id);
	if (material_index >= data.materials.size()) {
		assert(false && "Material ID out of bounds");
		return nullptr;
	}

	gltf::Material &gltf_material = data.materials[material_index];
	return load_material(mesh, data, gltf_material);
}

#if 0
static SharedPtr<Material> loadMaterial(Mesh &mesh, gltf::Data &data, gltf::Material &gltf_material) {
	if (gltf_material.impl != nullptr)
		return gltf_material.impl;

	auto const mtl = std::make_shared<Material>();

	mtl->roughness_ = gltf_material.pbr_metallic_roughness.roughness_factor;
	mtl->metallic_ = gltf_material.pbr_metallic_roughness.metallic_factor;
	mtl->emissive_color_mod_ = gltf_material.emissive_factor;

	if (gltf_material.pbr_metallic_roughness.base_color_texture.exists) {
		[[maybe_unused]] gltf::id const texture_id = gltf_material.pbr_metallic_roughness.base_color_texture.index;
		SharedPtr<RID> const impl = load_texture(mesh, data, texture_id);
		// mtl->setDiffuse(impl, gltf_material.pbr_metallic_roughness.base_color_factor);
	}

	if (gltf_material.pbr_metallic_roughness.metallic_roughness_texture.exists) {
		[[maybe_unused]] gltf::id const texture_id = gltf_material.pbr_metallic_roughness.metallic_roughness_texture.
		                                                           index;
		SharedPtr<RID> const impl = load_texture(mesh, data, texture_id);
		// mtl->orm_ = impl;
	}

	if (gltf_material.normal_texture.exists) {
		[[maybe_unused]] gltf::id const texture_id = gltf_material.normal_texture.index;
		SharedPtr<RID> const impl = load_texture(mesh, data, texture_id);
		// mtl->normal_ = impl;
	}

	if (gltf_material.emissive_texture.exists) {
		[[maybe_unused]] gltf::id const texture_id = gltf_material.emissive_texture.index;
		SharedPtr<RID> const impl = load_texture(mesh, data, texture_id);
		// mtl->emissive_ = impl;
	}

	gltf_material.impl = mtl;

	return mtl;
}

[[maybe_unused]] static SharedPtr<Material> loadMaterial(Mesh &mesh, gltf::Data &data, u32 const material_id) {
	std::size_t const material_index = static_cast<std::size_t>(material_id);
	if (material_index >= data.materials.size()) {
		assert(false && "Material ID out of bounds");
		return nullptr;
	}

	gltf::Material &gltf_material = data.materials[material_index];
	return loadMaterial(mesh, data, gltf_material);
}

#endif

#ifdef GLTF_USE_MANY_BUFFERS
#define SetupAttribute(N0,N1,C,D,E,F) applyAccessorAsAttribute(C,D,E,F, views)
#else
#define SetupAttribute(A,B,D,E,F,G,H,I) applyAccessorAsAttributeSingleBufferUnskinned(A,B,D,E,F,G,H,I)
#endif

template <typename T, std::size_t OFFSET>
[[maybe_unused]] static void iterate(gltf::Data &data, Vector<Vertex> &out_vertices, gltf::id const acc,
                                     std::size_t const count) {
	Span<T> span = accessor_span<T>(data, acc);
	for (std::size_t i = 0; i < count; ++i)
		*reinterpret_cast<T*>((u8*)(&out_vertices[i]) + OFFSET) = span[i];
}

template <typename T, std::size_t OFFSET>
[[maybe_unused]] static void iterate(gltf::Data &data, Vector<Vertex> &out_vertices, gltf::id const acc,
                                     std::size_t const count, auto fun) {
	Span<T> span = accessor_span<T>(data, acc);
	for (std::size_t i = 0; i < count; ++i) {
		*reinterpret_cast<T*>((u8*)(&out_vertices[i]) + OFFSET) = span[i];
		//*(T*)((u8*)(&out_vertices[i]) + OFFSET) = accessor_span[i];
		fun(*reinterpret_cast<T*>((u8*)(&out_vertices[i]) + OFFSET));
	}
}

void Mesh::process_primitive_into_vertex_vector(gltf::Data &data, gltf::Primitive const &primitive,
                                                Vector<Vertex> &out_vertices) {
	_STD size_t count_ = 0;

	for (auto const &[name, accessor_id] : primitive.attributes) {
		assert(data.accessors.size() > static_cast<_STD size_t>(accessor_id));
		gltf::Accessor &accessor = data.accessors[accessor_id];
		//vertex_size_ += gltf::componentsForType(accessor.type()) * gltf::sizeForComponentType(accessor.componentType());
		count_ = std::max(count_, accessor.get_count());
	}

	_STD size_t const start_index_ = out_vertices.size();
	out_vertices.resize(out_vertices.size() + count_);

	for (auto const &[name, accessor_id] : primitive.attributes) {
		switch (hash(name)) {
		case hash("POSITION"): {
			Span<vec3> positions = accessor_span<vec3>(data, accessor_id);
			size_t i = 0;
			for (vec3 const &pos : positions) {
				if (i >= count_) break;
				out_vertices[i].position = pos;
				++i;
			}
			break;
		}
		case hash("NORMAL"): {
			Span<vec3> normals = accessor_span<vec3>(data, accessor_id);
			size_t i = 0;
			for (vec3 const &normal : normals) {
				if (i >= count_) break;
				out_vertices[i].normal = normal;
				++i;
			}
			break;
		}
		case hash("TANGENT"): {
			Span<vec4> tangents = accessor_span<vec4>(data, accessor_id);
			size_t i = 0;
			for (vec4 const &tangent : tangents) {
				if (i >= count_) break;
				out_vertices[i].tangent = tangent;
				++i;
			}
			break;
		}
		case hash("TEXCOORD_0"): {
			Span<vec2> uvs = accessor_span<vec2>(data, accessor_id);
			size_t i = 0;
			for (vec2 const &uv : uvs) {
				if (i >= count_) break;
				out_vertices[i].texcoord0 = uv;
				++i;
			}
			break;
		}
		//case hash("TEXCOORD_1"): {
		//	Span<vec2> uvs = accessorSpan<vec2>(data, accessor_id);
		//	size_t i = 0;
		//	for (vec2 const& uv : uvs) {
		//		if (i >= count_) break;
		//		//out_vertices[i].texcoord1 = uv;
		//		++i;
		//	}
		//	break;
		//}
		default:
			break;
		}
	}
}

GpuMesh Mesh::process_primitive_to_individual_vectors(gltf::Data &data, gltf::Primitive const &primitive,
                                                      Vector<vec3> &position_vector, Vector<vec3> &normal_vector,
                                                      Vector<vec4> &tangent_vector, Vector<vec2> &texcoord0_vector,
                                                      Vector<vec2> &texcoord1_vector) {
	_STD size_t count_ = 0;

	for (auto const &[name, accessor_id] : primitive.attributes) {
		assert(data.accessors.size() > static_cast<_STD size_t>(accessor_id));
		gltf::Accessor &accessor = data.accessors[accessor_id];
		count_ = std::max(count_, accessor.get_count());
	}

	_STD size_t const start_index_ = position_vector.size();
	position_vector.reserve(position_vector.capacity() + count_);
	normal_vector.reserve(normal_vector.capacity() + count_);
	tangent_vector.reserve(tangent_vector.capacity() + count_);
	texcoord0_vector.reserve(texcoord0_vector.capacity() + count_);
	texcoord1_vector.reserve(texcoord1_vector.capacity() + count_);

	vec3 bounds_min(0.0f);
	vec3 bounds_max(0.0f);

	for (auto const &[name, accessor_id] : primitive.attributes) {
		switch (hash(name)) {
		case hash("POSITION"): {
			std::span<vec3> positions = accessor_span<vec3>(data, accessor_id);
			position_vector.insert(position_vector.end(), positions.begin(), positions.end());
			for (vec3 const &pos : positions) {
				//< calculate min and max
				bounds_min.x = std::min(bounds_min.x, pos.x);
				bounds_min.y = std::min(bounds_min.y, pos.y);
				bounds_min.z = std::min(bounds_min.z, pos.z);
				bounds_max.x = std::max(bounds_max.x, pos.x);
				bounds_max.y = std::max(bounds_max.y, pos.y);
				bounds_max.z = std::max(bounds_max.z, pos.z);
				//position_vector.push_back(pos);
			}
			break;
		}
		case hash("NORMAL"): {
			std::span<vec3> normals = accessor_span<vec3>(data, accessor_id);
			normal_vector.insert(normal_vector.end(), normals.begin(), normals.end());
			break;
		}
		case hash("TANGENT"): {
			std::span<vec4> tangents = accessor_span<vec4>(data, accessor_id);
			tangent_vector.insert(tangent_vector.end(), tangents.begin(), tangents.end());
			break;
		}
		case hash("TEXCOORD_0"): {
			std::span<vec2> texcoords = accessor_span<vec2>(data, accessor_id);
			texcoord0_vector.insert(texcoord0_vector.end(), texcoords.begin(), texcoords.end());
			break;
		}
		case hash("TEXCOORD_1"): {
			std::span<vec2> texcoords1 = accessor_span<vec2>(data, accessor_id);
			texcoord1_vector.insert(texcoord1_vector.end(), texcoords1.begin(), texcoords1.end());
			break;
		}
		default:
			break;
		}
	}

	// Ensure all attribute vectors have the same size (use defaults for missing attributes)
	if (position_vector.size() > normal_vector.size())
		normal_vector.resize(position_vector.size(), vec3(0.0f, 1.0f, 0.0f)); // Default normal is up
	if (position_vector.size() > tangent_vector.size())
		tangent_vector.resize(position_vector.size(), vec4(1.0f, 0.0f, 0.0f, 1.0f)); // Default tangent
	if (position_vector.size() > texcoord0_vector.size())
		texcoord0_vector.resize(position_vector.size(), vec2(0.0f, 0.0f));
	if (position_vector.size() > texcoord1_vector.size())
		texcoord1_vector.resize(position_vector.size(), vec2(0.0f, 0.0f));

	GpuMesh mesh;
	mesh.localBoundsMin = bounds_min;
	mesh.localBoundsMax = bounds_max;
	mesh.instanceCount = 1;
	mesh.vertexCount = static_cast<u32>(count_);

	return mesh;
}

void Mesh::dispose() {
}

bool Mesh::disposed() const {
	return false;
}

static size_t optimize(const Vector<Vertex> &vertices, const Vector<u32> &indices, Vector<Vertex> &vertices_out,
                       Vector<u32> &indices_out) {
	const std::size_t index_count = indices.size();
	const std::size_t vertex_count = vertices.size();
	std::vector<u32> remap(std::max(index_count, vertex_count));
	const size_t unique_vertex_count = meshopt_generateVertexRemap<u32>(remap.data(), indices.data(), index_count,
	                                                                    vertices.data(), vertex_count, sizeof(Vertex));
	meshopt_remapIndexBuffer(indices_out.data(), indices.data(), index_count, remap.data());
	meshopt_remapVertexBuffer(vertices_out.data(), vertices.data(), vertex_count, sizeof(Vertex), remap.data());
	meshopt_optimizeVertexCache(indices_out.data(), indices_out.data(), index_count, vertex_count);
	meshopt_optimizeVertexFetch(vertices_out.data(), indices_out.data(), index_count, vertices_out.data(), vertex_count,
	                            sizeof(Vertex));
	return unique_vertex_count;
}

static void build_meshlets(Vector<Vertex> const &vertices, Vector<u32> const &indices, Vector<Meshlet> &meshlets_out,
                           Vector<u32> &meshlet_vertices_out, Vector<u8> &meshlet_triangles_out) {
	constexpr size_t max_vertices = 64;
	constexpr size_t max_triangles = 64;

	const size_t max_meshlets = meshopt_buildMeshletsBound(indices.size(), max_vertices, max_triangles);
	std::vector<meshopt_Meshlet> meshlets(max_meshlets);
	meshlet_vertices_out.resize(max_meshlets * max_vertices); // Each triangle
	meshlet_triangles_out.resize(max_meshlets * max_triangles * 3);

	const size_t meshlet_count = meshopt_buildMeshlets(
		meshlets.data(),
		meshlet_vertices_out.data(),
		meshlet_triangles_out.data(),
		indices.data(),
		indices.size(),
		reinterpret_cast<const float*>(vertices.data()),
		vertices.size(),
		sizeof(Vertex),
		max_vertices,
		max_triangles,
		0.0f
	);
	meshlets.resize(meshlet_count);
	meshlets_out.resize(meshlet_count);
	for (const meshopt_Meshlet &meshlet : meshlets) {
		meshopt_optimizeMeshlet(
			&meshlet_vertices_out[meshlet.vertex_offset],
			&meshlet_triangles_out[meshlet.triangle_offset],
			meshlet.triangle_count,
			meshlet.vertex_count
		);
	}

	constexpr u32 vertex_offset = 0;
	constexpr u32 meshlet_vertex_offset = 0;
	constexpr u32 meshlet_triangle_offset = 0;

	// Now shove into my little buffers
	for (std::size_t i = 0; i < meshlet_count; ++i) {
		const meshopt_Bounds bounds = meshopt_computeMeshletBounds(
			&meshlet_vertices_out[meshlets[i].vertex_offset],
			&meshlet_triangles_out[meshlets[i].triangle_offset],
			meshlets[i].triangle_count,
			reinterpret_cast<const float*>(vertices.data()),
			vertices.size(),
			sizeof(Vertex)
		);

		meshlets_out[i] = Meshlet{
			.bounding_sphere = float4(bounds.center[0], bounds.center[1], bounds.center[2], bounds.radius),
			.cone_apex = float3(bounds.cone_apex[0], bounds.cone_apex[1], bounds.cone_apex[2]),
			.cutoff = bounds.cone_cutoff,
			.cone_axis = float3(bounds.cone_axis[0], bounds.cone_axis[1], bounds.cone_axis[2]),
			.vertex_offset = vertex_offset,
			.meshlet_vertices_offset = meshlet_vertex_offset + meshlets[i].vertex_offset,
			.meshlet_triangle_offset = meshlet_triangle_offset + meshlets[i].triangle_offset,
			.meshlet_vertices_count = meshlets[i].vertex_count,
			.meshlet_triangle_count = meshlets[i].triangle_count
		};
	}
}

static void build_mesh_primitive_for_mesh_shading_pipeline(const String &mesh_name, Mesh::Primitive &prim, Mesh *mesh,
                                                           const Vector<Vertex> &vertices, const Vector<u32> &indices) {
	Vector<Meshlet> meshlets;
	Vector<u32> meshlet_vertices(indices.size());
	Vector<u8> meshlet_triangles(indices.size());
	build_meshlets(vertices, indices, meshlets, meshlet_vertices, meshlet_triangles);

	prim.loader_type = Mesh::MeshLoaderType::eMeshShader;
	prim.vertex_buffer = gfx::allocate_buffer(mesh_name, vertices, gfx::BufferUsage::eShaderDeviceAddress);
	prim.meshlet_vertices_buffer = gfx::allocate_buffer(mesh_name, meshlet_vertices,
	                                                    gfx::BufferUsage::eShaderDeviceAddress);
	prim.meshlet_triangles_buffer = gfx::allocate_buffer(mesh_name, meshlet_triangles,
	                                                     gfx::BufferUsage::eShaderDeviceAddress);
	prim.meshlets_buffer = gfx::allocate_buffer(mesh_name, meshlets, gfx::BufferUsage::eShaderDeviceAddress);
	prim.meshlet_count = static_cast<u32>(meshlets.size());
}

static void build_mesh_primitive_for_standard_shading_pipeline(const String &mesh_name, Mesh::Primitive &prim,
                                                               Mesh *mesh, const Vector<Vertex> &vertices,
                                                               const Vector<u32> &indices) {
	prim.loader_type = Mesh::MeshLoaderType::eStandard;

	const BufferDescriptor descriptor{
		.label = mesh_name + " Vertex Buffer",
		.size = sizeof(Vertex) * vertices.size() + sizeof(u32) * indices.size(),
		.usage = gfx::BufferUsage::eVertex | gfx::BufferUsage::eIndex | gfx::BufferUsage::eShaderDeviceAddress,
		.memory_usage = gfx::MemoryUsage::eAuto,
		.allocation_hints = gfx::AllocationHint::eHostSequentialWrite | gfx::AllocationHint::eAllowTransferInstead |
		                    gfx::AllocationHint::eMapped
	};

	IGpuDriver *driver = GraphicsSystem::get_driver();
	prim.vertex_buffer = driver->create_buffer(descriptor);
	driver->set_buffer_name(prim.vertex_buffer, (mesh_name + " Vertex Buffer").c_str());

	u8 *mapped = (u8*)driver->get_mapped_data(prim.vertex_buffer);
	std::memcpy(mapped, vertices.data(), sizeof(Vertex) * vertices.size());
	std::memcpy(mapped + sizeof(Vertex) * vertices.size(), indices.data(), sizeof(u32) * indices.size());

	prim.index_count = indices.size();
	prim.vertex_offset = sizeof(Vertex) * vertices.size();
}

constexpr Mesh::MeshLoaderType loader = Mesh::MeshLoaderType::eStandard;

static Mesh::Primitive build_mesh_primitive(const String &mesh_name, Mesh *mesh, Vector<Vertex> &vertices,
                                            Vector<u32> &indices) {
	Mesh::Primitive prim;
	switch (loader) {
	case Mesh::MeshLoaderType::eStandard:
		build_mesh_primitive_for_standard_shading_pipeline(mesh_name, prim, mesh, vertices, indices);
		break;
	case Mesh::MeshLoaderType::eMeshShader:
		build_mesh_primitive_for_mesh_shading_pipeline(mesh_name, prim, mesh, vertices, indices);
		break;
	}

	return prim;
}

void Mesh::process_mesh(gltf::Data &data, gltf::Mesh const &mesh, Vector<SharedPtr<gltf::Buffer>> &views) {
	IRenderer *renderer = Main::get_renderer().value();
	assert(renderer && "Renderer should be initialized before processing meshes");

	IGpuDriver *driver = GraphicsSystem::get_driver();

	struct PrimRecord {
		SharedPtr<::Material> material;
		u32 vertices_count;
		u32 indices_count;
	};

	std::vector<PrimRecord> records;
	records.reserve(mesh.primitives.size());

	char label_suffix = '0';

	Vector<GpuMaterial> gpu_materials;
	Vector<GpuMeshInstance> mesh_instances;

	Vector<VkDrawIndexedIndirectCommand> indirect_commands;
	Vector<DrawList<>::Mesh> draw_list_meshes;

	Vector<Vertex> whole_vertices;
	Vector<u32> whole_indices;

	u32 indices_count = 0u;

	for (gltf::Primitive const &primitive : mesh.primitives) {
		switch (renderer->get_renderer_type()) {
		case RendererType::FORWARD: {
			SharedPtr<Material> material = load_material(*this, data, primitive.material);
			// Vertex (soon to be marked deprecated) and DrawList<>::Vertex (new) are congruent, they can be C pointer casted into each other.
			Vector<Vertex> vertices;
			Vector<u32> indices;
			Vector<float3> positions;
			Vector<float3> normals;
			Vector<float4> tangents;
			Vector<float2> texcoord0s;
			Vector<float2> texcoord1s;

			[[maybe_unused]]
				GpuMesh gpu_mesh = process_primitive_to_individual_vectors(
					data,
					primitive,
					positions,
					normals,
					tangents,
					texcoord0s,
					texcoord1s
				);

			if (primitive.indices != -1) {
				assert(data.accessors.size() > static_cast<std::size_t>(primitive.indices));
				gltf::Accessor const &index_accessor = data.accessors[primitive.indices];
				switch (index_accessor.get_component_type()) {
				case gltf::Component::eUnsignedByte: {
					Span<u8> indices_data = accessor_span<u8>(data, primitive.indices);
					indices.reserve(indices_data.size());
					for (u8 index : indices_data)
						indices.push_back(static_cast<u32>(index));
					break;
				}
				case gltf::Component::eUnsignedShort: {
					Span<u16> indices_data = accessor_span<u16>(data, primitive.indices);
					indices.reserve(indices_data.size());
					for (u16 index : indices_data)
						indices.push_back(static_cast<u32>(index));
					break;
				}
				case gltf::Component::eUnsignedInt: {
					Span<u32> indices_data = accessor_span<u32>(data, primitive.indices);
					indices.reserve(indices_data.size());
					for (u32 index : indices_data)
						indices.push_back(index);
					break;
				}
				default:
					assert(false && "Unsupported index component type in glTF primitive");
					break;
				}
			}
			// Populate vertices from separate attribute vectors
			vertices.resize(positions.size());
			indices_count = static_cast<u32>(vertices.size());

			for (std::uint32_t i = 0; i < positions.size(); ++i) {
				vertices[i].position = positions[i];
				vertices[i].normal = normals[i];
				vertices[i].tangent = tangents[i];
				vertices[i].texcoord0 = texcoord0s[i];
			}

			Vector<Vertex> optimized_vertices(vertices.size());
			Vector<u32> optimized_indices(indices.size());
			size_t unique_vertex_count = optimize(vertices, indices, optimized_vertices, optimized_indices);
			optimized_vertices.resize(unique_vertex_count);

			indirect_commands.push_back(VkDrawIndexedIndirectCommand{
				.indexCount = static_cast<u32>(optimized_indices.size()),
				.instanceCount = 1,
				.firstIndex = static_cast<u32>(whole_indices.size()),
				.vertexOffset = static_cast<i32>(whole_vertices.size()),
				.firstInstance = 0
			});

			draw_list_meshes.push_back(DrawList<>::Mesh{
				.vertices = nullptr, // GPU Pointer
				.indices = nullptr,  // GPU Pointer
				.vertex_count = static_cast<u32>(optimized_vertices.size()),
				.index_count = static_cast<u32>(optimized_indices.size()),
				.bounds_min = float4(gpu_mesh.localBoundsMin, 0.0),
				.bounds_max = float4(gpu_mesh.localBoundsMax, 0.0),
				.padding = 0
			});

			whole_vertices.insert(whole_vertices.end(), optimized_vertices.begin(), optimized_vertices.end());
			whole_indices.insert(whole_indices.end(), optimized_indices.begin(), optimized_indices.end());
			materials.push_back(material);

			++label_suffix;
			++primitive_count_;

			break;
		}
		default:
			assert(false && "Unsupported renderer type");
			break;
		}
	}

	Primitive prim;
	prim.loader_type = Mesh::MeshLoaderType::eStandard;

	size_t buffer_size = 0;

	size_t commands_size = indirect_commands.size() * sizeof(VkDrawIndexedIndirectCommand);
	size_t vertex_size = whole_vertices.size() * sizeof(Vertex);
	size_t indices_size = whole_indices.size() * sizeof(u32);

	buffer_size += commands_size;
	buffer_size += sizeof(u32);
	buffer_size += vertex_size;
	buffer_size += indices_size;

	const BufferDescriptor descriptor{
		.label = "mesh",
		.size = buffer_size,
		.usage = gfx::BufferUsage::eUniform | gfx::BufferUsage::eStorage
		         | gfx::BufferUsage::eShaderDeviceAddress,
		.memory_usage = gfx::MemoryUsage::eAuto,
		.allocation_hints = gfx::AllocationHint::eHostSequentialWrite
		                    | gfx::AllocationHint::eAllowTransferInstead
		                    | gfx::AllocationHint::eMapped
	};

	buffer_ = driver->create_buffer(descriptor);

	u8 *buffer_addr = (u8*)driver->get_buffer_virtual_address(buffer_);
	u8 *mapped = (u8*)driver->get_mapped_data(buffer_);

	std::size_t v_count = 0;
	std::size_t i_count = 0;
	for (DrawList<>::Mesh &m : draw_list_meshes) {
		m.vertices = (DrawList<>::Vertex*)(buffer_addr + (v_count * sizeof(Vertex)));
		m.indices = (u32*)(buffer_addr + vertex_size + (i_count * sizeof(u32)));
		v_count += m.vertex_count;
		i_count += m.index_count;
	}

	std::memcpy(mapped, indirect_commands.data(), commands_size);
	std::memcpy(mapped + commands_size, &primitive_count_, sizeof(u32));
	std::memcpy(mapped + commands_size + sizeof(u32), whole_vertices.data(), sizeof(Vertex) * whole_vertices.size());
	std::memcpy(mapped + commands_size + sizeof(u32) + vertex_size, whole_indices.data(),
	            sizeof(u32) * whole_indices.size());
	count_offset_ = commands_size;
	vertex_buffer_offset_ = commands_size + sizeof(u32);
	index_buffer_offset_ = commands_size + sizeof(u32) + vertex_size;
}
