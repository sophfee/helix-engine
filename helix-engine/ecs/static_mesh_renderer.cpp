#include "static_mesh_renderer.h"
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/string_cast.hpp>
#include "imgui.h"
#include "transform.h"
#include "3d/camera.hpp"
#include "core/scene_tree.hpp"
#include "gpu/driver.hpp"
#include "gpu/material.hpp"
#include "gpu/window.hpp"
#include "gpu/renderers/renderer.hpp"

ComponentProvider<StaticMeshRenderer3D> ComponentProvider<StaticMeshRenderer3D>::instance_ = ComponentProvider();

namespace {
	mat4 search_for_model_matrix(Entity* entity) {
		if (entity->has_component<Transform>())
			return entity->get_component<Transform>().get_matrix();
		return entity->is_root() ? mat4(1.0) : search_for_model_matrix(entity->get_parent());
	}
}

StaticMeshRenderer3D::StaticMeshRenderer3D() : mesh(nullptr) {
}

StaticMeshRenderer3D::StaticMeshRenderer3D(SharedPtr<SceneTree> const &p_tree, const RID p_entity): Component(p_tree, p_entity) {
	IGpuDriver* driver = GraphicsSystem::get_driver();
	
	draw_batch_item_ = driver->draw_batch_create_item(p_tree->get_window()->get_renderer()->get_primary_draw_batch());
}

bool StaticMeshRenderer3D::culled(RenderPassInfo const &pass_info) {
	return false;
}

void StaticMeshRenderer3D::update(double x) {
}

void StaticMeshRenderer3D::draw(RenderPassInfo const &pass_info) {
	
	if (pass_info.draw_batch.valid()) {
		IGpuDriver *driver = GraphicsSystem::get_driver();
		RID draw_batch = pass_info.draw_batch;
		driver->draw_batch_item_set_mesh_array(draw_batch, draw_batch_item_, mesh->get_mesh_array_rid());
		driver->draw_batch_item_set_model(draw_batch, draw_batch_item_, search_for_model_matrix(get_entity()));
		driver->draw_batch_item_set_normal(draw_batch, draw_batch_item_, glm::inverse(glm::transpose(pass_info.view * search_for_model_matrix(get_entity()))));
	}
	/*
	const Entity *owner = get_entity();
	const RID cmd = pass_info.cmd;
	
	IGpuDriver *driver = GraphicsSystem::get_driver();
	
	driver->push_label(cmd, owner->name_);
	
	const Transform &transform = owner->get_component<Transform>();
	const mat4 model = transform.get_matrix();
	const Camera3D *camera = Camera3D::get_current_camera_entity();
	
	const float4x4 normal = glm::inverse(glm::transpose(pass_info.view * model));
	*/
}

void StaticMeshRenderer3D::render_setup(RenderPassInfo const &pass_info) {
	//bind_group_layout = pass_info.material_bind_group_layout;
	const Entity *owner = get_entity();
	for (const auto &material : mesh->materials)
		material->render_setup(pass_info, *mesh, *owner);
}

void StaticMeshRenderer3D::destroy() {
	mesh.reset();
}

#ifdef _DEBUG


void StaticMeshRenderer3D::editor() {
	ImGui::Spacing();
	ImGui::SeparatorText("Component: StaticMeshRenderer3D");
} 
#endif
