#pragma once
#include "driver.hpp"
#include "math.hpp"
#include "mesh.hpp"
#include "types.hpp"
#include "backends/vulkan_backend.hpp"
#include "engine/rid.hpp"


namespace gfx {
	class MaterialInstance;
}

class DrawList {
public:
	static constexpr std::size_t ParamsPerBuffer = 512llu;
	static constexpr std::size_t TexturesPerBuffer = ParamsPerBuffer * 4llu;
	
	DrawList();
	virtual ~DrawList();

	struct Vertex {
		float3 position;
		float3 normal;
		float4 tangent;
		float4 color;
		float2 uv;
	};

	struct Mesh {
		Vertex *vertices;
		u32 *indices;
		u32 vertex_count;
		u32 index_count;
		float4 bounds_min; // w = nothing, just better alignment, in local space
		float4 bounds_max; // w = nothing, just better alignment, in local space
		u64 padding;       // NOTE: Consider making this a pointer to a fallback material, could be useful.
	};
	
	struct DrawParam {
		/** \brief Store GPU pointer in buffer */
		Mesh* mesh;
		Material* material;
		float4x4 model;
		float3x4 normal;
		
		[[nodiscard]] bool operator==(const DrawParam& other) const {
			return mesh == other.mesh && material == other.material && model == other.model && normal == other.normal;
		}
		[[nodiscard]] bool operator!=(const DrawParam& other) const {
			return !(*this == other);
		}
	};

	void add(const DrawParam &param);
	void remove(const DrawParam &param);
	void push_state(RID command);
	void clear();

protected:
	struct BufferContents {
		DrawParam draw_params[ParamsPerBuffer];
		u32 params_count;
		u32 active_params_count;
		u32 params_to_use[ParamsPerBuffer];
		VkDrawIndexedIndirectCommand draw_commands[ParamsPerBuffer];
	};

	// Called when the buffer is dirty, updates the contents.
	virtual void clean_buffer();

	static constexpr std::size_t ActualDrawParamsOffset = sizeof(DrawParam) * ParamsPerBuffer;

	RID draw_params_buffer_;
	RID resource_heap_;
	RID sampler_heap_;
	void* resource_heap_mapped_;
	void* sampler_heap_mapped_;
	Vector<DrawParam> draw_params_;
	BufferContents *buffer_contents_;

private:
	void create_buffer();
	void free_buffer();

	bool draw_params_dirty_ = false;
};