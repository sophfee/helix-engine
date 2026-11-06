#pragma once
#include "backends/gpu_resource.hpp"
#include <slang/slang.h>
#include <slang/slang-com-ptr.h>
#include <slang/slang-com-helper.h>

#include "buffer.hpp"
#include "image.hpp"
#include "driver.hpp"
#include "util.hpp"

class IGpuDriver;

namespace slang {
	struct IModule;
}

namespace gfx {
	enum class ShaderStage;
	class Buffer;
	class MaterialInstance;
	
	constexpr ShaderStage get_shader_stage_from_string(const std::string_view shader_stage) {
		switch (hash(shader_stage)) {
		case hash("vertex"): return ShaderStage::eVertex;
		case hash("fragment"):
		case hash("pixel"): return ShaderStage::eFragment;
		case hash("compute"): return ShaderStage::eCompute;
		case hash("geometry"): return ShaderStage::eGeometry;
		case hash("mesh"): return ShaderStage::eMesh;
		case hash("amplification"):
		case hash("task"): return ShaderStage::eTask;
		default: return ShaderStage::eAllGraphics;
		}
	}

	/**
	 * \brief A Material is a GPU resource that abstracts Graphics Pipelines.
	 */
	class Material : public IGpuResource {
	public:
		Material(const String &name, const String &path);
		~Material() override;
		
		void free() override;
		void queue_free() override;
		[[nodiscard]] bool is_valid() const override;
		[[nodiscard]] RID get_subresource(int subresource) const override;
		[[nodiscard]] int get_subresource_count() const override;
		
		
		enum class ParameterType {
			Scalar,
			Vector,
			Matrix,
			Resource
		};
		
		struct ShaderParameterInfo {
			std::size_t offset;
			ParameterType type;
			std::string hint;
		};
		
		[[nodiscard]] std::size_t get_parameter_count() const;
		[[nodiscard]] ShaderParameterInfo& get_shader_parameter_by_index(std::size_t index);
		[[nodiscard]] const ShaderParameterInfo& get_shader_parameter_by_index(std::size_t index) const;
		[[nodiscard]] StringView get_shader_parameter_name(std::size_t index) const;
		[[nodiscard]] ShaderParameterInfo& get_shader_parameter_info(const StringView name);
		[[nodiscard]] const ShaderParameterInfo& get_shader_parameter_info(const StringView name) const;
		
		[[nodiscard]] std::size_t get_parameter_buffer_size() const;

#ifdef _DEBUG
		void draw_configurator();
#endif
		
	protected:
		void reflect();
		void process_entry_point(Slang::ComPtr<slang::IEntryPoint> entry_point, Vector<VertexInputAttributeDescriptor> &attributes);
		void process_engine_inputs();
		Slang::ComPtr<slang::IBlob> get_entry_point(ShaderStage stage);
		enum class MaterialBindingType {
			BufferBinding,
			BufferArrayBinding,
			ImageBinding,
			ImageArrayBinding
		};
		[[nodiscard]] MaterialBindingType get_binding_type_by_index(const u32 index) const;
		
	private:
		Slang::ComPtr<slang::IModule> module_ = nullptr;
		UnorderedMap<u8, Slang::ComPtr<slang::IBlob>> compiled_code;
		UnorderedMap<String, u32> textures_;
		
		DepthStencilDescriptor depth_stencil_;
		
		struct ShaderInfo {
			RID shader_module;
			String entry_point;
			ShaderStage shader_stage;
			PushConstantRangeDescriptor push_constant_range;
		};
		Vector<ShaderInfo> shader_infos_;
		
		std::size_t parameter_buffer_size_ = 0;
		UnorderedMap<String, ShaderParameterInfo> parameters_;
		Vector<MaterialBindingType> bindings_;
		
		RID pipeline_layout_;
		RID pipeline_;
		RID bind_group_layout_;
	public:
		friend class MaterialInstance;
	};

	/**
	 * \brief An instance is a child of a Material used to store per-instance data such as textures and shader parameters. It is a GPU resource that can be used to render objects with the same material but different properties.
	 */
	class MaterialInstance : public IGpuResource {
	public:
		MaterialInstance(Material *material);
		~MaterialInstance() override;
		
		void free() override;
		void queue_free() override;
		[[nodiscard]] bool is_valid() const override;
		[[nodiscard]] RID get_subresource(int subresource) const override;
		[[nodiscard]] int get_subresource_count() const override;
		
		void set(const StringView property, const Any &value) override;
		
		
		void set_shader_parameter(const StringView property, const i32 &value);
		void set_shader_parameter(const StringView property, const u32 &value);
		void set_shader_parameter(const StringView property, const f32 &value);
		void set_shader_parameter(const StringView property, const int2 &value);
		void set_shader_parameter(const StringView property, const uint2 &value);
		void set_shader_parameter(const StringView property, const float2 &value);
		void set_shader_parameter(const StringView property, const int3 &value);
		void set_shader_parameter(const StringView property, const uint3 &value);
		void set_shader_parameter(const StringView property, const float3 &value);
		void set_shader_parameter(const StringView property, const float3x3 &value);
		void set_shader_parameter(const StringView property, const int4 &value);
		void set_shader_parameter(const StringView property, const uint4 &value);
		void set_shader_parameter(const StringView property, const float4 &value);
		void set_shader_parameter(const StringView property, const float4x4 &value);
		void set_shader_parameter(const StringView property, Ref<Image> image);
		
		//void set_shader_parameter(const StringView property, const float2x2 &value);
		
	protected:
		
		virtual void create_subresources();
		Queue<String> parameter_updates_;
		UnorderedMap<String, Ref<Image>> images_;
		
		RID bind_group_;
		Buffer* buffer_;
		Ref<Material> material_;
		
		static IGpuDriver* get_driver();
		
	public:
		friend class Material;
	};
}
