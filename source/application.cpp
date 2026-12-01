#include "application.hpp"
#include "graphics_internal.hpp"

#include <imgui.h>

namespace application {

graphics::internal::SceneSettings scene_settings;

bool initialize() {
	return true;
}

void shutdown() {
	auto& context = graphics::internal::context;
	vkQueueWaitIdle(context.graphics_queue);
}

void update([[maybe_unused]] double time) {
    // 1. Начинаем рисовать окно ImGui
    ImGui::Begin("3D Scene Settings");

    // --- Позиция камеры ---
    ImGui::Text("Camera Position");
    // SliderFloat3 принимает указатель на первый элемент vec3 (x), и ImGui сам редактирует x, y, z подряд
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

    // --- Параметры проекции (меняются в зависимости от типа) ---
    if (scene_settings.is_perspective) {
        ImGui::SliderFloat("Field of View (FOV)", &scene_settings.fov_degrees, 10.0f, 120.0f, "%.1f deg");
    } else {
        ImGui::SliderFloat("Ortho Size (Height)", &scene_settings.ortho_size, 1.0f, 20.0f, "%.1f");
    }

    ImGui::End();

    graphics::internal::update_scene_settings(scene_settings);
}

void render(const graphics::internal::FrameData& fd) {


	(void)fd;
}

} // namespace application