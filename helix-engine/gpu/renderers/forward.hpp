#pragma once

#include "renderer.hpp"
#include "types.hpp"
#include "ecs/light.hpp"
#include "engine/rid.hpp"
#include "gpu/hi_z.hpp"
#include "gpu/mesh.hpp"


#include "gpu/shader.hpp"

struct Vertex;
class EditorCamera3D;
struct CulledData
{
	uint32_t frustumCulled{0};
	uint32_t backfaceCulled{0};
	uint32_t totalCulled{0};
};

struct MeshSource {
	GpuDeviceAddress buffer;
	uint32_t vertex_count;
	uint32_t index_count;
};

class ForwardRenderer : public IRenderer {
public:
	ForwardRenderer(SharedPtr<Window> const &window);
	
	Result<> resize(ivec2) override;
	Result<> render() override;

	RendererType get_renderer_type() const override;
	
	[[nodiscard]] RID get_primary_bind_group_layout() const override;
	void request_new_frame() override;
	
	[[nodiscard]] RID get_primary_draw_batch() const override;
	
	[[nodiscard]] const SceneDataDEPRECATED &get_scene_data_DEPRECATED() const override;
	[[nodiscard]] SceneDataDEPRECATED &get_scene_data_DEPRECATED() override;
	[[nodiscard]] RID get_scene_data_rid() const override;
	
	[[nodiscard]] SharedPtr<SceneTree> get_scene_tree() const override;
	
	void dispose() override;
	[[nodiscard]] bool disposed() const override;
	[[nodiscard]] const SceneData & get_scene_data() const override;
	[[nodiscard]] SceneData & get_scene_data() override;

	UniquePtr<gfx::Material> material;
	
	SceneData scene_data_;
	SceneData* scene_data_mapped_address_;
	CulledData culled_data_;
	CulledData* culled_data_mapped_address_;
	RID scene_data_rid_;
	RID culled_data_rid_;
	
	std::binary_semaphore render_semaphore{1};
	std::future<void> render_future;
	
	RID camera;
	EditorCamera3D* editor_camera_;
	RID shader;
	RID pipeline;
	RID pipeline_layout;
	RID bind_group_layout;
	
	f32 last_time_ = 0.0f;
	f64 timer_ = 0.0;
	
	RID indirect_draw_buffer_;
	RID transforms_buffer_;
	
	RID batch_;
	
	HiZ hi_z;
	
	OmniLightShadowPass omni_light_shadow_pass;
	
	bool is_disposed_ = false;
	bool is_up_to_date_ = false;
	
private:
	
	SharedPtr<Window> window_;
};