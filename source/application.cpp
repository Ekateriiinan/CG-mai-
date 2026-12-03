#include "source/application.hpp"
#include "source/graphics_internal.hpp"

#include <imgui.h>

namespace application {

graphics::internal::SceneSettings scene_settings;

graphics::scene::Scene editor_scene;
graphics::scene::MeshRegistry mesh_registry;

bool initialize() {
	editor_scene.addObject(graphics::scene::MeshType::PYRAMID);

	auto &cube = editor_scene.addObject(graphics::scene::MeshType::CUBE);
	cube.position = glm::vec3(-1.0, -1.0, -1.0);

	auto &pyramid = editor_scene.addObject(graphics::scene::MeshType::PYRAMID);
	pyramid.position = glm::vec3(1.0, 1.0, 1.0);

	return true;
}

void shutdown() {
	auto& context = graphics::internal::context;
	vkQueueWaitIdle(context.graphics_queue);
	mesh_registry.destroyAll(context.allocator);
}

void update([[maybe_unused]] double time) {
	// 1. Начинаем рисовать окно ImGui с настройками камеры
	ImGui::Begin("3D Scene Settings");

	// --- Позиция камеры ---
	ImGui::Text("Camera Position");
	ImGui::SliderFloat3("Position", &scene_settings.camera_pos.x, -10.0f, 10.0f, "%.2f");
	ImGui::Text("Camera Target");
	ImGui::SliderFloat3("Target", &scene_settings.camera_target.x, -10.0f, 10.0f, "%.2f");
	ImGui::Separator();

	// --- Тип проекции ---
	ImGui::Text("Projection Type");
	if (ImGui::RadioButton("Perspective", scene_settings.is_perspective)) {
		scene_settings.is_perspective = true;
	}
	ImGui::SameLine();
	if (ImGui::RadioButton("Orthographic", !scene_settings.is_perspective)) {
		scene_settings.is_perspective = false;
	}

	if (scene_settings.is_perspective) {
		ImGui::SliderFloat("Field of View (FOV)", &scene_settings.fov_degrees, 10.0f, 120.0f, "%.1f deg");
	} else {
		ImGui::SliderFloat("Ortho Size (Height)", &scene_settings.ortho_size, 1.0f, 20.0f, "%.1f");
	}
	ImGui::End();

		   // 2. НОВОЕ ОКНО: Список объектов сцены
	ImGui::Begin("Scene Objects");
	ImGui::Text("Edit object transforms:");
	ImGui::Separator();

	// Получаем ссылку на вектор объектов, чтобы иметь возможность их изменять
	auto& objects = editor_scene.objects();

	for (auto& obj : objects) {
		// PushID необходим, чтобы ImGui уникально идентифицировал виджеты
		// для каждого объекта (иначе будут конфликты ID)
		ImGui::PushID(obj.id);

		// CollapsingHeader создает сворачиваемый заголовок
		if (ImGui::CollapsingHeader(obj.name.c_str())) {
			// DragFloat3 позволяет "тянуть" значения мышкой
			ImGui::DragFloat3("Position", &obj.position.x, 0.1f, -50.0f, 50.0f, "%.2f");
			ImGui::DragFloat3("Rotation", &obj.rotation.x, 0.01f, -3.14f, 3.14f, "%.2f rad");
			ImGui::DragFloat3("Scale", &obj.scale.x, 0.1f, 0.1f, 10.0f, "%.2f");
			ImGui::Checkbox("Visible", &obj.visible);
		}

		ImGui::PopID();
	}

	if (objects.empty()) {
		ImGui::TextDisabled("Scene is empty.");
	}
	ImGui::End();

		   // Обновляем настройки сцены для рендерера
	graphics::internal::update_scene_settings(scene_settings);
}

void render(const graphics::internal::FrameData& fd) {
	(void)fd;
}

graphics::scene::Scene &get_scene() noexcept
{
	return editor_scene;
}

graphics::scene::MeshRegistry &get_mesh_registry() noexcept
{
	return mesh_registry;
}

} // namespace application