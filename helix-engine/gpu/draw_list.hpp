#pragma once
#include "driver.hpp"
#include "math.hpp"
#include "types.hpp"
#include "engine/rid.hpp"

namespace gfx {
	class MaterialInstance;
}

struct DrawParam {
	/** \brief GPU pointer */
	u64 mesh;
	/** \brief GPU pointer */
	u64 material;
	float4x4 model;
	float3x4 normal;
};

template <typename TDrawParam = DrawParam, std::size_t ParamsPerBuffer = 256>
class DrawList {
public:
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

	void add(const TDrawParam &param);
	void remove(const TDrawParam &param);
	
	void push_state(RID command);

	void clear();

protected:
	struct BufferContents {
		TDrawParam draw_params[ParamsPerBuffer];
		u32 params_count;
		u32 active_params_count;
		u32 params_to_use[ParamsPerBuffer];
		VkDrawIndexedIndirectCommand draw_commands[ParamsPerBuffer];
	};

	// Called when the buffer is dirty, updates the contents.
	virtual void clean_buffer();

	static constexpr std::size_t ActualDrawParamsOffset = sizeof(TDrawParam) * ParamsPerBuffer;

	RID draw_params_buffer_;
	Vector<TDrawParam> draw_params_;
	BufferContents *buffer_contents_;

private:
	void create_buffer();
	void free_buffer();

	bool draw_params_dirty_ = false;
};

template <typename TDrawParam, std::size_t ParamsPerBuffer>
DrawList<TDrawParam, ParamsPerBuffer>::DrawList() {
	create_buffer();
}

template <typename TDrawParam, std::size_t ParamsPerBuffer>
DrawList<TDrawParam, ParamsPerBuffer>::~DrawList() {
	free_buffer();
}

template <typename TDrawParam, std::size_t ParamsPerBuffer>
void DrawList<TDrawParam, ParamsPerBuffer>::add(const TDrawParam &param) {
	draw_params_.push_back(param);
	draw_params_dirty_ = true;
}

template <typename TDrawParam, std::size_t ParamsPerBuffer>
void DrawList<TDrawParam, ParamsPerBuffer>::remove(const TDrawParam &param) {
	auto it = std::find(draw_params_.begin(), draw_params_.end(), param);
	if (it != draw_params_.end()) {
		draw_params_.erase(it);
		draw_params_dirty_ = true;
	}
}

template <typename TDrawParam, std::size_t ParamsPerBuffer>
void DrawList<TDrawParam, ParamsPerBuffer>::push_state(RID command) {
	clean_buffer();

	IGpuDriver *driver = GraphicsSystem::get_driver();
	driver->push_data(command, buffer_contents_, sizeof(BufferContents), 0);
}

template <typename TDrawParam, std::size_t ParamsPerBuffer>
void DrawList<TDrawParam, ParamsPerBuffer>::clear() {
	draw_params_.clear();
	draw_params_dirty_ = true;
}

template <typename TDrawParam, std::size_t ParamsPerBuffer>
void DrawList<TDrawParam, ParamsPerBuffer>::clean_buffer() {
	if (!draw_params_dirty_)
		return;

	using namespace gfx;
	IGpuDriver *driver = GraphicsSystem::get_driver();

	// Commented out: I think we can ignore the possibility of there being a case where you have stale Draw Params in the buffer since there is a count field, so it won't index into stale memory.
	// std::memset(buffer_contents_, 0, sizeof(TDrawParam) * ParamsPerBuffer); // Clear the DrawParams part of the buffer
	std::memcpy(buffer_contents_->draw_params, draw_params_.data(), sizeof(TDrawParam) * draw_params_.size());
	std::memset(buffer_contents_->params_to_use, 0, sizeof(u32) * ParamsPerBuffer);
	buffer_contents_->params_count = static_cast<u32>(draw_params_.size());
	buffer_contents_->active_params_count = 0;

	for (u32 i = 0; i < static_cast<u32>(draw_params_.size()); ++i) {
		buffer_contents_->params_to_use[i] = i;
		buffer_contents_->draw_commands[i] = VkDrawIndexedIndirectCommand{
			.indexCount = draw_params_[i].mesh->index_count,
			.instanceCount = 1,
			.firstIndex = 0,
			.vertexOffset = 0,
			.firstInstance = 0
		};
	}

	draw_params_dirty_ = false;
}

template <typename TDrawParam, std::size_t ParamsPerBuffer>
void DrawList<TDrawParam, ParamsPerBuffer>::create_buffer() {
	using namespace gfx;
	IGpuDriver *driver = GraphicsSystem::get_driver();
	
	this->draw_params_buffer_ = driver->create_buffer({
		.label = "DrawListBuffer",
		.size = sizeof(BufferContents),
		.usage = BufferUsage::eStorage | BufferUsage::eTransferDst | BufferUsage::eShaderDeviceAddress |
					BufferUsage::eIndirect | BufferUsage::eResourceDescriptorBuffer,
		.memory_usage = MemoryUsage::eAuto,
		.allocation_hints = AllocationHint::eMapped | AllocationHint::eDedicated | AllocationHint::eHostAccessRandom
	});
	this->buffer_contents_ = driver->get_mapped_data(this->draw_params_buffer_);
}

template <typename TDrawParam, std::size_t ParamsPerBuffer>
void DrawList<TDrawParam, ParamsPerBuffer>::free_buffer() {
	using namespace gfx;
	IGpuDriver *driver = GraphicsSystem::get_driver();
	driver->destroy_buffer(this->draw_params_buffer_);
	this->draw_params_buffer_ = RID(0);
	this->buffer_contents_ = nullptr;
}
