// ReSharper disable CppTooWideScopeInitStatement
#include "shader.hpp"

#include <iostream>

#include "driver.hpp"
#include "mesh.hpp"
#include "shader_manager.hpp"
#include "util.hpp"
#include "engine/engine.h"


gfx::Material::Material(const String &name, const String &path) {
	ShaderManager* shader_manager = ShaderManager::get_singleton();
	this->module_ = shader_manager->load_module(name, path);
	assert(module_.get() != nullptr);
	reflect();
}

gfx::Material::~Material() {
	Material::free();
}

void gfx::Material::free() {
	IGpuDriver *driver = GraphicsSystem::get_driver();
	if (pipeline_.valid()) driver->destroy_pipeline(pipeline_);
	if (pipeline_layout_.valid()) driver->destroy_pipeline_layout(pipeline_layout_);
	if (bind_group_layout_.valid()) driver->destroy_bind_group_layout(bind_group_layout_);
}

void gfx::Material::queue_free() {
	free();
}

bool gfx::Material::is_valid() const {
	return true;
}

RID gfx::Material::get_subresource(int subresource) const {
	switch (subresource) {
	case 0: return pipeline_;
	case 1: return pipeline_layout_;
	case 2: return bind_group_layout_;
	default: return 0;
	}
}

int gfx::Material::get_subresource_count() const {
	return 3;
}

std::size_t gfx::Material::get_parameter_count() const {
	return parameters_.size();
}

gfx::Material::ShaderParameterInfo & gfx::Material::get_shader_parameter_by_index(const std::size_t index) {
	auto it = parameters_.begin();
	std::advance(it, index);
	return it->second;
}

const gfx::Material::ShaderParameterInfo & gfx::Material::get_shader_parameter_by_index(const std::size_t index) const {
	auto it = parameters_.begin();
	std::advance(it, index);
	return it->second;
}

StringView gfx::Material::get_shader_parameter_name(const std::size_t index) const {
	auto it = parameters_.begin();
	std::advance(it, index);
	return it->first;
}

gfx::Material::ShaderParameterInfo & gfx::Material::get_shader_parameter_info(const StringView name) {
	return parameters_[String(name)];
}

const gfx::Material::ShaderParameterInfo & gfx::Material::get_shader_parameter_info(const StringView name) const {
	return parameters_.at(String(name));
}

std::size_t gfx::Material::get_parameter_buffer_size() const {
	return parameter_buffer_size_;
}

#ifdef _DEBUG

#include <imgui/imgui.h>

void gfx::Material::draw_configurator() {
	using namespace ImGui;
	
	bool updated = false;
	
#define OPT(...) updated = updated || __VA_ARGS__
	
	if (Begin("Material Configurator")) {
		if (CollapsingHeader("Depth and Stencil")) {
			SeparatorText("Depth");
			OPT(Checkbox("Do Depth Test", &depth_stencil_.depth_test));
			OPT(Checkbox("Do Depth Write", &depth_stencil_.depth_write));
			OPT(Checkbox("Do Depth Bounds Test", &depth_stencil_.depth_bounds_test));
			OPT(Combo("Depth Compare Op", (int*)&depth_stencil_.depth_compare_op, "Never\0Less\0Equal\0Less or Equal\0Greater\0"));
			SeparatorText("Stencil");
		}
		
		
		
		End();
	}
}

#endif

namespace  {
	void reflect_vertex_input(slang::VariableLayoutReflection* var, Vector<VertexInputAttributeDescriptor> &attributes) {
		if (var->getType()->getKind() == slang::TypeReflection::Kind::Struct) {
			for (u32 i = 0; i < var->getTypeLayout()->getFieldCount(); ++i) {
				slang::VariableLayoutReflection* field = var->getTypeLayout()->getFieldByIndex(i);
				reflect_vertex_input(field, attributes);
				attributes.back().location = attributes.size() - 1;
			}
			return;
		}
		
		VertexInputAttributeDescriptor attribute{ .location = 0, .binding = 0 };
		const char* semantic_name = var->getSemanticName();
		if (!semantic_name) return;
		
		switch (hash(semantic_name)) {
		case hash("POSITION"):
			attribute.location = 0;
			attribute.format = gfx::Format::eRgb32Sfloat;
			attribute.offset = offsetof(Vertex, position);
			break;
		case hash("NORMAL"):
			attribute.location = 1;
			attribute.format = gfx::Format::eRgb32Sfloat;
			attribute.offset = offsetof(Vertex, normal);
			break;
		case hash("TANGENT"):
			attribute.location = 2;
			attribute.format = gfx::Format::eRgba32Sfloat;
			attribute.offset = offsetof(Vertex, tangent);
			break;
		case hash("TEXCOORD"):
		case hash("TEXCOORD0"):
			attribute.location = 3;
			attribute.format = gfx::Format::eRg32Sfloat;
			attribute.offset = offsetof(Vertex, uv);
			break;
		}
		if (!std::ranges::any_of(attributes, [&](const VertexInputAttributeDescriptor &existing) {
			return existing.location == attribute.location;
		})) attributes.push_back(attribute);
	}
}

void gfx::Material::reflect() {
	IGpuDriver* driver = GraphicsSystem::get_driver();
	
	BindGroupLayoutDescriptor bind_group_layout_descriptor{};
	PipelineLayoutDescriptor pipeline_layout_descriptor{};
	
	slang::ProgramLayout* program_layout = module_->getLayout(0);
	
	this->parameter_buffer_size_ = program_layout->getGlobalConstantBufferSize();
	
	UnorderedMap<u32, BindGroupLayoutEntryDescriptor> bind_group_entries;
	Vector<u32> bind_group_entries_order;
	VertexInputDescriptor vertex_input_descriptor{};
	
	bind_group_layout_descriptor.entries.push_back(BindGroupLayoutEntryDescriptor{
		.binding = static_cast<u32>(program_layout->getGlobalConstantBufferBinding()),
		.visibility = ShaderStage::eAllGraphics,
		.type = BindingType::eUniformBuffer,
		.count = 1
	});
	bindings_.push_back(MaterialBindingType::BufferBinding);
	
	//vertex_input_descriptor.bindings.push_back(VertexInputBindingDescriptor{
	//	.binding = 0,
	//	.stride = sizeof(Vertex),
	//	.input_rate = InputRate::eVertex
	//});
	
	for (u32 param = 0u; param < program_layout->getParameterCount(); ++param) {
		slang::VariableLayoutReflection *var = program_layout->getParameterByIndex(param);
		switch (var->getCategory()) {
		case slang::ParameterCategory::Uniform:
			parameters_[var->getName()] = ShaderParameterInfo{
				.offset = var->getOffset(),
				.type = ParameterType::Scalar,
				.hint = ""
			};
			break;
		case slang::ParameterCategory::DescriptorTableSlot:
			textures_[var->getName()] = var->getBindingIndex();
			bind_group_layout_descriptor.entries.push_back(BindGroupLayoutEntryDescriptor{
				.binding = var->getBindingIndex(),
				.visibility = ShaderStage::eAllGraphics,
				.type = BindingType::eSampledImage,
				.count = 1
			});
			bindings_.push_back(MaterialBindingType::ImageBinding);
			break;
		case slang::ParameterCategory::VaryingInput: {
			break;
		}
		default:
			continue;
		}
	}

	
	for (int i = 0; i < module_->getDefinedEntryPointCount(); ++i) {
		Slang::ComPtr<slang::IEntryPoint> entry_point;
		assert(SLANG_SUCCEEDED(module_->getDefinedEntryPoint(i, entry_point.writeRef())));
		process_entry_point(entry_point, vertex_input_descriptor.attributes);
	}

	util::distinct(vertex_input_descriptor.attributes);
	
	bind_group_layout_ = driver->create_bind_group_layout(bind_group_layout_descriptor);
	pipeline_layout_descriptor.bind_group_layouts = { bind_group_layout_ };
	
	for (ShaderInfo& shaderInfo : shader_infos_) {
		pipeline_layout_descriptor.push_constants.push_back(shaderInfo.push_constant_range);
	}
	
	// pipeline_layout_ = driver->create_pipeline_layout(pipeline_layout_descriptor);
	
	
	GraphicsPipelineDescriptor graphics_pipeline_descriptor {
		.stages = {
			pipeline_stage(shader_infos_[0].shader_module, shader_infos_[0].shader_stage, shader_infos_[0].entry_point),
			pipeline_stage(shader_infos_[1].shader_module, shader_infos_[1].shader_stage, shader_infos_[1].entry_point)
		},
		.rendering = {
			.color_formats = { gfx::Format::eWindow },
			.depth_format = gfx::Format::eDepth32SfloatStencil8Uint
		},
		.vertex_input = vertex_input_descriptor,
		.input_assembly = InputAssemblyDescriptor::topology(PrimitiveTopology::eTriangleList),
		.viewport = {
			.viewports = { viewport(800.0f, 600.0f) },
			.scissors = { Rect2D{.offset = {0, 0}, .extent = {800, 600} } }
		},
		.rasterization = {
			.cull_mode = gfx::CullMode::eNone,
		},
		.dynamic_states = { DynamicState::eViewport, DynamicState::eScissor } //, DynamicState::eDepthTestEnable, DynamicState::eDepthWriteEnable },
	};
	
	
	pipeline_ = driver->create_pipeline(graphics_pipeline_descriptor);
	// __debugbreak();
}

void gfx::Material::process_entry_point(Slang::ComPtr<slang::IEntryPoint> entry_point, Vector<VertexInputAttributeDescriptor> &attributes) {
	const Slang::ComPtr<slang::ISession> session = ShaderManager::get_singleton()->session_;
	Slang::ComPtr<slang::IBlob> diagnostics;
	
	slang::IComponentType* components[] = { module_.get(), entry_point.get() };
	Slang::ComPtr<slang::IComponentType> linked_program;
	session->createCompositeComponentType(components, 2, linked_program.writeRef());
	
	Slang::ComPtr<slang::IBlob> spirv_code;
	const SlangResult result = linked_program->getEntryPointCode(0, 0, spirv_code.writeRef(), diagnostics.writeRef());
	if (result != SLANG_OK || diagnostics) {
		std::cerr << "Failed to get SPIR-V code for entry point: " << diagnostics->getBufferPointer() << '\n';
		return;
	}
	
	slang::EntryPointReflection* entry_point_reflection = linked_program->getLayout()->getEntryPointByIndex(0);
	
	IGpuDriver* driver = GraphicsSystem::get_driver();
	const RID shader = driver->create_shader(SpirvDescriptor{
		.label = entry_point_reflection->getName(),
		.code_size = spirv_code->getBufferSize(),
		.code = (const uint32_t*)spirv_code->getBufferPointer(),
	});
	
	const SlangStage stage = entry_point_reflection->getStage();
	ShaderStage shader_stage = ShaderStage::eAll;
	switch (stage) {
	case SLANG_STAGE_FRAGMENT:
		shader_stage = ShaderStage::eFragment;
		break;
	case SLANG_STAGE_COMPUTE:
		shader_stage = ShaderStage::eCompute;
		break;
	case SLANG_STAGE_GEOMETRY:
		shader_stage = ShaderStage::eGeometry;
		break;
	case SLANG_STAGE_MESH:
		shader_stage = ShaderStage::eMesh;
		break;
	case SLANG_STAGE_AMPLIFICATION:
		shader_stage = ShaderStage::eTask;
		break;
	case SLANG_STAGE_RAY_GENERATION:
		shader_stage = ShaderStage::eRaygen;
		break;
	case SLANG_STAGE_VERTEX:
		shader_stage = ShaderStage::eVertex;
		break;
	}
	
	std::size_t push_constant_min = 0;
	std::size_t push_constant_max = 0;
	
	for (size_t param_idx = 0; param_idx < entry_point_reflection->getParameterCount(); ++param_idx) {
		slang::VariableLayoutReflection* var = entry_point_reflection->getParameterByIndex(param_idx);
		
		if (var->getCategory() == slang::ParameterCategory::Uniform) {
			push_constant_min = std::min(push_constant_min, var->getOffset());
			push_constant_max = std::max(push_constant_max, var->getOffset() + var->getTypeLayout()->getSize(slang::ParameterCategory::Uniform));
		}
		else if (var->getCategory() == slang::ParameterCategory::VaryingInput) {
			//reflect_vertex_input(var, attributes);
		}
	}
	
	shader_infos_.push_back(ShaderInfo{
		.shader_module = shader,
		.entry_point = entry_point_reflection->getName(),
		.shader_stage = shader_stage,
		.push_constant_range = push_constant(shader_stage, static_cast<u32>(push_constant_max - push_constant_min), static_cast<u32>(push_constant_min))
	});
}

void gfx::Material::process_engine_inputs() {
}

Slang::ComPtr<slang::IBlob> gfx::Material::get_entry_point(ShaderStage stage) {
	return nullptr;
}

using gfx::MaterialInstance;

MaterialInstance::MaterialInstance(Material *material) {
	material_ = material;
	MaterialInstance::create_subresources();
}

MaterialInstance::~MaterialInstance() {
	MaterialInstance::free();
}

void MaterialInstance::free() {
	IGpuDriver *driver = get_driver();
	if (bind_group_.valid()) driver->destroy_bind_group(bind_group_);
	if (buffer_ != nullptr && buffer_->is_valid()) buffer_->free();
	delete buffer_;
	material_ = nullptr;
}

void MaterialInstance::queue_free() {
	free();
}

bool MaterialInstance::is_valid() const {
	return material_.get() != nullptr && material_->is_valid();
}

RID MaterialInstance::get_subresource(int subresource) const {
	return 0;
}

int MaterialInstance::get_subresource_count() const {
	return 0;
}

void MaterialInstance::set(const StringView property, const Any &value) {
	if (property.starts_with("shader_parameters/")) {
		const type_info &type_inf = value.type();
		const std::string_view sub_view = property.substr(18);
		
#define MaterialInstance_set_branch(TYPE) if (type_inf == typeid(TYPE)) { set_shader_parameter(sub_view, std::any_cast<##TYPE##>(value)); return; }
		
		MaterialInstance_set_branch(f32)
		MaterialInstance_set_branch(float2)
		MaterialInstance_set_branch(float3)
		MaterialInstance_set_branch(float4)
		MaterialInstance_set_branch(float3x3)
		MaterialInstance_set_branch(float4x4)
		MaterialInstance_set_branch(i32)
		MaterialInstance_set_branch(int2)
		MaterialInstance_set_branch(int3)
		MaterialInstance_set_branch(int4)
		MaterialInstance_set_branch(u32)
		MaterialInstance_set_branch(uint2)
		MaterialInstance_set_branch(uint3)
		MaterialInstance_set_branch(uint4)
		
#undef MaterialInstance_set_branch
	}
	
	IGpuResource::set(property, value);
}

#define SET_SHADER_PARAMETER_IMPL(T) void MaterialInstance::set_shader_parameter(const StringView property, const T &value) {	\
	assert(buffer_->data() && "Buffer not allocated!");																			\
	*( T *)(buffer_->data() + material_->get_shader_parameter_info(property).offset) = value;									\
}

SET_SHADER_PARAMETER_IMPL(i32);
SET_SHADER_PARAMETER_IMPL(int2);
SET_SHADER_PARAMETER_IMPL(int3);
SET_SHADER_PARAMETER_IMPL(int4);
SET_SHADER_PARAMETER_IMPL(u32);
SET_SHADER_PARAMETER_IMPL(uint2);
SET_SHADER_PARAMETER_IMPL(uint3);
SET_SHADER_PARAMETER_IMPL(uint4);
SET_SHADER_PARAMETER_IMPL(f32);
SET_SHADER_PARAMETER_IMPL(float2);
SET_SHADER_PARAMETER_IMPL(float3);
SET_SHADER_PARAMETER_IMPL(float4);
SET_SHADER_PARAMETER_IMPL(float3x3);
SET_SHADER_PARAMETER_IMPL(float4x4)

void MaterialInstance::set_shader_parameter(const StringView property, Ref<Image> image) {
	IGpuDriver* driver = get_driver();
	
	Material::ShaderParameterInfo parameter_info = material_->get_shader_parameter_info(property);
	
	if (parameter_info.type != Material::ParameterType::Resource) return; // Coherent memory allocation allows us to only need to update the 
	
	images_[String(property)] = image;
	
	driver->update_bind_group(bind_group_, {
		BindGroupEntryDescriptor{
			.binding = parameter_info.offset, // offset means binding when used for resources, I just decided to not name it "offset_or_binding"
			.resource = BindingResource(image->get_subresource(1), ImageLayout::eShaderReadOnly, false)
		}
	});
}

#undef SET_SHADER_PARAMETER_IMPL

void MaterialInstance::create_subresources() {
	delete buffer_;
	buffer_ = new Buffer(BufferDescriptor{
		.label = "MaterialInstance Parameter Buffer",
		.size = material_->get_parameter_buffer_size(),
		.usage = BufferUsage::eUniform | BufferUsage::eTransferDst,
		.memory_usage = BitFlag(MemoryUsage::eAuto),
		.allocation_hints = BitFlag(AllocationHint::eMapped | AllocationHint::eHostAccessRandom)
	});
	
	IGpuDriver* driver = GraphicsSystem::get_driver();
	
	Vector<BindGroupEntryDescriptor> entries;
	
	for (const Material::MaterialBindingType binding_type : material_->bindings_) {
		switch (binding_type) {
		case Material::MaterialBindingType::BufferBinding:
			entries.push_back(BindGroupEntryDescriptor{
				.binding = 0,
				.resource = BindingResource(buffer_->get_subresource(0), 0, material_->get_parameter_buffer_size())
			});
			break;
		case Material::MaterialBindingType::ImageBinding:
			entries.push_back(BindGroupEntryDescriptor{
				.binding = material_->textures_.begin()->second,
				.resource = BindingResource(RID(), ImageLayout::eShaderReadOnly, false)
			});
			break;
		}
	}
	
	bind_group_ = driver->create_bind_group(BindGroupDescriptor{
		.label = "MaterialInstance Bind Group",
		.layout = material_->get_subresource(2),
		.entries = entries
	});
}

IGpuDriver* MaterialInstance::get_driver() {
	return GraphicsSystem::get_driver();
}
