#include "draw_list.hpp"

DrawList::DrawList() {
	create_buffer();
}

DrawList::~DrawList() {
	free_buffer();
}

void DrawList::add(const DrawParam &param) {
	draw_params_.push_back(param);
	draw_params_dirty_ = true;
}

void DrawList::remove(const DrawParam &param) {
	const auto it = std::find(draw_params_.begin(), draw_params_.end(), param);
	if (it != draw_params_.end()) {
		draw_params_.erase(it);
		draw_params_dirty_ = true;
	}
}

void DrawList::push_state(const RID command) {
	clean_buffer();
	
	IGpuDriver *driver = GraphicsSystem::get_driver();
	// TEMP
	VkGraphicsDriverBackend *vulkan_driver = (VkGraphicsDriverBackend *)driver;

	driver->push_data(command, buffer_contents_, sizeof(BufferContents), 0);
	
}
void DrawList::clear() {
	draw_params_.clear();
	draw_params_dirty_ = true;
}

void DrawList::clean_buffer() {
	if (!draw_params_dirty_)
		return;

	using namespace gfx;
	IGpuDriver *driver = GraphicsSystem::get_driver();
	VkGraphicsDriverBackend* vk = (VkGraphicsDriverBackend*)driver;

	// Commented out: I think we can ignore the possibility of there being a case where you have stale Draw Params in the buffer since there is a count field, so it won't index into stale memory.
	// std::memset(buffer_contents_, 0, sizeof(DrawParam) * ParamsPerBuffer); // Clear the DrawParams part of the buffer
	std::memcpy(buffer_contents_->draw_params, draw_params_.data(), sizeof(DrawParam) * draw_params_.size());
	std::memset(buffer_contents_->params_to_use, 0, sizeof(u32) * ParamsPerBuffer);
	buffer_contents_->params_count = static_cast<u32>(draw_params_.size());
	buffer_contents_->active_params_count = 0;
	
	Vector<vk::ResourceDescriptorInfoEXT> res;
	Vector<vk::HostAddressRangeEXT> ranges;
	Vector<u8*> descriptors;

	for (u32 i = 0; i < static_cast<u32>(draw_params_.size()); ++i) {
		buffer_contents_->params_to_use[i] = i;
		
		DrawParam &draw_param = draw_params_[i];
		
		buffer_contents_->draw_commands[i] = VkDrawIndexedIndirectCommand{
			.indexCount = draw_param.mesh->index_count,
			.instanceCount = 1,
			.firstIndex = 0,
			.vertexOffset = 0,
			.firstInstance = 0
		};
		
		descriptors.push_back(new u8[vk->descriptor_heap_info.sampled_image_size]);
		
		ranges.push_back(vk::HostAddressRangeEXT()
			.setSize(vk->descriptor_heap_info.sampled_image_size)
			.setAddress(descriptors.back()));
		
		auto image_descriptor_info = vk::ImageDescriptorInfoEXT()
			.setPView(&vk->get_image_view_storage(draw_params_[i].material->diffuse_view_).create_info)
			.setLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
		
		res.push_back(vk::ResourceDescriptorInfoEXT()
			.setType(vk::DescriptorType::eSampledImage)
			.setData(vk::ResourceDescriptorDataEXT()
				.setPImage(&image_descriptor_info)
			)
		);
	}
	// vk->device_.writeResourceDescriptorsEXT()

	draw_params_dirty_ = false;
}

void DrawList::create_buffer() {
	using namespace gfx;
	IGpuDriver *driver = GraphicsSystem::get_driver();
	const VkGraphicsDriverBackend* vk = (VkGraphicsDriverBackend*)driver;
	
	// Draw Params
	this->draw_params_buffer_ = driver->create_buffer({
		.label = "DrawListBuffer",
		.size = sizeof(BufferContents),
		.usage = BufferUsage::eStorage | BufferUsage::eShaderDeviceAddress | BufferUsage::eIndirect,
		.memory_usage = MemoryUsage::eAuto,
		.allocation_hints = AllocationHint::eMapped | AllocationHint::eHostAccessRandom
	});
	this->buffer_contents_ = driver->get_mapped_data<BufferContents>(this->draw_params_buffer_);
	
	// Resource Heap
	const std::size_t image_descriptor_blob_size	= aligned_size(vk->descriptor_heap_info.sampled_image_size * TexturesPerBuffer,	vk->descriptor_heap_info.image_alignment);
	const std::size_t sampler_descriptor_blob_size	= aligned_size(vk->descriptor_heap_info.sampler_size,								vk->descriptor_heap_info.sampler_alignment);
	
	this->resource_heap_	=	driver->create_buffer({
		.label 				= 		"Resource Heap",
		.size  				= 		aligned_size(image_descriptor_blob_size + vk->descriptor_heap_info.min_resource_reserved_size, vk->descriptor_heap_info.resource_heap_alignment),
		.usage 				= 		BufferUsage::eShaderDeviceAddress | BufferUsage::eResourceDescriptorBuffer,
		.allocation_hints	= 		AllocationHint::eMapped | AllocationHint::eHostAccessRandom | AllocationHint::eDedicated
	});
	
	this->sampler_heap_		=	driver->create_buffer({
		.label				=		"Sampler Heap",
		.size				=		aligned_size(sampler_descriptor_blob_size + vk->descriptor_heap_info.min_sampler_reserved_size_with_embedded, vk->descriptor_heap_info.sampler_heap_alignment),
		.usage				=		BufferUsage::eShaderDeviceAddress | BufferUsage::eSamplerDescriptorBuffer,
		.allocation_hints	=		AllocationHint::eMapped | AllocationHint::eHostAccessRandom | AllocationHint::eDedicated
	});
}

void DrawList::free_buffer() {
	using namespace gfx;
	IGpuDriver *driver = GraphicsSystem::get_driver();
	driver->destroy_buffer(this->draw_params_buffer_);
	driver->destroy_buffer(this->resource_heap_);
	driver->destroy_buffer(this->sampler_heap_);
	this->draw_params_buffer_ = RID(0);
	this->buffer_contents_ = nullptr;
}
