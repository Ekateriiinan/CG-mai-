#include "source/application.hpp"
#include "source/graphics_internal.hpp"
#include "source/graphics/scene_renderer.hpp"

#include <imgui.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>

namespace application {

// ──────────────────────────────────────────────
//  Состояние
// ──────────────────────────────────────────────
graphics::internal::SceneSettings scene_settings;
graphics::scene::Scene editor_scene;
graphics::scene::MeshRegistry mesh_registry;

namespace {
GLFWwindow* app_window = nullptr;

	   // Камера: состояние мыши для режима «полёта»
double last_mouse_x = 0.0;
double last_mouse_y = 0.0;
bool rmb_was_pressed = false;
float camera_speed = 3.0f;       // единиц/сек
float mouse_sensitivity = 0.003f;

constexpr float panel_width = 320.0f;
}

// ──────────────────────────────────────────────
//  Init / Shutdown
// ──────────────────────────────────────────────
bool initialize(GLFWwindow* window) {
	app_window = window;

	auto& ctx = graphics::internal::ctx;
	mesh_registry.preload(ctx, graphics::scene::MeshType::CUBE);
	mesh_registry.preload(ctx, graphics::scene::MeshType::PYRAMID);
	mesh_registry.preload(ctx, graphics::scene::MeshType::PLANE);

	editor_scene.addObject(graphics::scene::MeshType::PYRAMID);
	auto &cube = editor_scene.addObject(graphics::scene::MeshType::CUBE);
	cube.position = glm::vec3(-1.0, -1.0, -1.0);
	auto &pyramid = editor_scene.addObject(graphics::scene::MeshType::PYRAMID);
	pyramid.position = glm::vec3(1.0, 1.0, 1.0);

	auto &floor = editor_scene.addObject(graphics::scene::MeshType::PLANE);
	floor.name = "Floor";
	floor.position = glm::vec3(0.0f, 0.0f, -1.0f);
	floor.scale = glm::vec3(12.0f, 12.0f, 0.2f);

	return true;
}

void shutdown() {
	auto& ctx = graphics::internal::ctx;
	vkQueueWaitIdle(ctx.graphics_queue);
	mesh_registry.destroy_all(ctx.allocator);
}

// ──────────────────────────────────────────────
//  UE5-подобное управление камерой
// ──────────────────────────────────────────────
void handleCameraInput(double dt) {
	if (!app_window) return;

		   // Не перехватываем ввод, если ImGui активен
	ImGuiIO& io = ImGui::GetIO();

		   // --- Вращение (правая кнопка мыши) ---
	int rmb = glfwGetMouseButton(app_window, GLFW_MOUSE_BUTTON_RIGHT);
	bool want_mouse = io.WantCaptureMouse;

	if (rmb == GLFW_PRESS && !want_mouse) {
		if (!rmb_was_pressed) {
			rmb_was_pressed = true;
			glfwGetCursorPos(app_window, &last_mouse_x, &last_mouse_y);
			// Скрываем и захватываем курсор
			glfwSetInputMode(app_window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
		}

		double mx, my;
		glfwGetCursorPos(app_window, &mx, &my);
		double dx = mx - last_mouse_x;
		double dy = my - last_mouse_y;
		last_mouse_x = mx;
		last_mouse_y = my;

			   // Текущее направление взгляда
		glm::vec3 dir = scene_settings.camera_target - scene_settings.camera_pos;

			   // Yaw: вращение вокруг оси Z (Z-up)
		float yaw = static_cast<float>(-dx * mouse_sensitivity);
		glm::mat4 yaw_rot = glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 0, 1));
		dir = glm::vec3(yaw_rot * glm::vec4(dir, 0.0f));

			   // Pitch: вращение вокруг локальной правой оси
		glm::vec3 right = glm::normalize(glm::cross(dir, glm::vec3(0, 0, 1)));
		float pitch = static_cast<float>(-dy * mouse_sensitivity);
		glm::mat4 pitch_rot = glm::rotate(glm::mat4(1.0f), pitch, right);
		glm::vec3 new_dir = glm::vec3(pitch_rot * glm::vec4(dir, 0.0f));

			   // Ограничиваем pitch, чтобы не «переворачивало»
		float angle_to_up = glm::dot(glm::normalize(new_dir), glm::vec3(0, 0, 1));
		if (glm::abs(angle_to_up) < 0.99f) {
			dir = new_dir;
		}

		scene_settings.camera_target = scene_settings.camera_pos + dir;
	} else {
		if (rmb_was_pressed) {
			rmb_was_pressed = false;
			glfwSetInputMode(app_window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		}
	}

		   // --- Перемещение (WASD + Q/E) ---
	bool want_keyboard = io.WantCaptureKeyboard;
	if (want_keyboard) return;

	glm::vec3 forward = glm::normalize(scene_settings.camera_target - scene_settings.camera_pos);
	glm::vec3 right   = glm::normalize(glm::cross(forward, glm::vec3(0, 0, 1)));
	glm::vec3 up(0.0f, 0.0f, 1.0f);

	glm::vec3 move(0.0f);
	if (glfwGetKey(app_window, GLFW_KEY_W) == GLFW_PRESS) move += forward;
	if (glfwGetKey(app_window, GLFW_KEY_S) == GLFW_PRESS) move -= forward;
	if (glfwGetKey(app_window, GLFW_KEY_D) == GLFW_PRESS) move += right;
	if (glfwGetKey(app_window, GLFW_KEY_A) == GLFW_PRESS) move -= right;
	if (glfwGetKey(app_window, GLFW_KEY_E) == GLFW_PRESS) move += up;
	if (glfwGetKey(app_window, GLFW_KEY_Q) == GLFW_PRESS) move -= up;

	if (glm::length(move) > 0.001f) {
		move = glm::normalize(move) * camera_speed * static_cast<float>(dt);
		scene_settings.camera_pos    += move;
		scene_settings.camera_target += move;
	}
}

// ──────────────────────────────────────────────
//  UI-секции (каждая — отдельная функция)
// ──────────────────────────────────────────────
void renderCameraSection() {
	if (!ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen))
		return;

	ImGui::DragFloat3("Position", &scene_settings.camera_pos.x, 0.1f, -50.0f, 50.0f, "%.2f");
	ImGui::DragFloat3("Target", &scene_settings.camera_target.x, 0.1f, -50.0f, 50.0f, "%.2f");
	ImGui::Separator();

	ImGui::Text("Projection");
	if (ImGui::RadioButton("Perspective", scene_settings.is_perspective))
		scene_settings.is_perspective = true;
	ImGui::SameLine();
	if (ImGui::RadioButton("Orthographic", !scene_settings.is_perspective))
		scene_settings.is_perspective = false;

	if (scene_settings.is_perspective) {
		ImGui::SliderFloat("FOV", &scene_settings.fov_degrees, 10.0f, 120.0f, "%.1f deg");
	} else {
		ImGui::SliderFloat("Ortho Size", &scene_settings.ortho_size, 1.0f, 20.0f, "%.1f");
	}

	ImGui::Spacing();
	ImGui::SliderFloat("Move Speed", &camera_speed, 0.5f, 20.0f, "%.1f");
	ImGui::SliderFloat("Mouse Sensitivity", &mouse_sensitivity, 0.001f, 0.01f, "%.4f");
}

void renderSceneObjectsSection() {
	if (!ImGui::CollapsingHeader("Scene Objects"))
		return;

	auto& objects = editor_scene.objects();
	for (auto& obj : objects) {
		ImGui::PushID(obj.id);
		if (ImGui::TreeNode(obj.name.c_str())) {
			ImGui::DragFloat3("Position", &obj.position.x, 0.1f, -50.0f, 50.0f, "%.2f");
			ImGui::DragFloat3("Rotation", &obj.rotation.x, 0.01f, -3.14f, 3.14f, "%.2f rad");
			ImGui::DragFloat3("Scale", &obj.scale.x, 0.1f, 0.1f, 10.0f, "%.2f");
			ImGui::Checkbox("Visible", &obj.visible);
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	if (objects.empty()) {
		ImGui::TextDisabled("Scene is empty.");
	}
}

void renderLightingSection() {
	if (!ImGui::CollapsingHeader("Lighting & Material", ImGuiTreeNodeFlags_DefaultOpen))
	{
		return;
	}

	ImGui::Text("Directional Light");
	ImGui::Separator();
	ImGui::DragFloat3("Direction", &scene_settings.light_dir.x, 0.05f);
	ImGui::ColorEdit3("Color", &scene_settings.light_color.x);
	ImGui::SliderFloat("Intensity", &scene_settings.light_intensity, 0.0f, 3.0f, "%.2f");

	ImGui::Spacing();
	ImGui::Separator();

	ImGui::Text("Material (Blinn-Phong)");
	ImGui::Separator();
	ImGui::ColorEdit3("Albedo", &scene_settings.albedo.x);
	ImGui::ColorEdit3("Specular Color", &scene_settings.spec_color.x);
	ImGui::SliderFloat("Shininess", &scene_settings.shininess, 1.0f, 256.0f, "%.0f");

	ImGui::Spacing();
	ImGui::Separator();

	ImGui::Text("Ambient Light");
	ImGui::Separator();
	ImGui::ColorEdit3("Ambient", &scene_settings.ambient.x);


	ImGui::Spacing();
	ImGui::Separator();
	ImGui::Text("Point Lights");

	if (ImGui::Button("Add Point Light")) {
		graphics::internal::PointLight new_light;
		// Размещаем их по линии для удобства
		float offset = static_cast<float>(scene_settings.point_lights.size()) * 1.5f;
		new_light.position = glm::vec3(offset - 3.0f, 2.0f, 0.0f);
		new_light.intensity = 1.0f;
		new_light.color = glm::vec3(1.0f, 1.0f, 1.0f);
		new_light.radius = 5.0f;
		scene_settings.point_lights.push_back(new_light);
	}
	ImGui::SameLine();
	if (ImGui::Button("Remove Last")) {
		if (!scene_settings.point_lights.empty()) {
			scene_settings.point_lights.pop_back();
		}
	}

	for (size_t i = 0; i < scene_settings.point_lights.size(); i++) {
		ImGui::PushID(static_cast<int>(i));
		char label[32];
		snprintf(label, sizeof(label), "Light %zu", i);
		if (ImGui::TreeNode(label)) {
			auto& light = scene_settings.point_lights[i];
			ImGui::DragFloat3("Position", &light.position.x, 0.1f);
			ImGui::ColorEdit3("Color", &light.color.x);
			ImGui::SliderFloat("Intensity", &light.intensity, 0.0f, 5.0f, "%.2f");

			if (ImGui::Button("Delete")) {
				scene_settings.point_lights.erase(scene_settings.point_lights.begin() + i);
				i--; // Корректируем индекс после удаления
			}
			ImGui::TreePop();
		}
		ImGui::PopID();
	}

	ImGui::Spacing();
	ImGui::Separator();
	ImGui::Text("Shadow Mapping");
	ImGui::Separator();

	ImGui::DragFloat2(
		"Ortho Area Size",
		&scene_settings.shadow_area.x,
		0.1f,
		1.0f,
		100.0f,
		"%.1f"
		);

	ImGui::Text(
		"Covered area: %.2f",
		scene_settings.shadow_area.x * scene_settings.shadow_area.y
		);

	ImGui::SliderFloat(
		"Shadow Distance",
		&scene_settings.shadow_distance,
		1.0f,
		100.0f,
		"%.1f"
		);

	ImGui::SliderFloat(
		"Shadow Near",
		&scene_settings.shadow_near,
		0.1f,
		10.0f,
		"%.2f"
		);

	ImGui::SliderFloat(
		"Shadow Far",
		&scene_settings.shadow_far,
		1.0f,
		200.0f,
		"%.1f"
		);

	ImGui::SliderFloat(
		"Depth Bias Constant",
		&scene_settings.depth_bias_constant,
		0.0f,
		10.0f,
		"%.2f"
		);

	ImGui::SliderFloat(
		"Depth Bias Slope",
		&scene_settings.depth_bias_slope,
		0.0f,
		10.0f,
		"%.2f"
		);

	ImGui::Spacing();
	ImGui::Separator();
	ImGui::Text("Spot Lights");
	if (ImGui::Button("Add Spot Light")) {
		graphics::SpotLight new_spot;
		float offset = static_cast<float>(scene_settings.spot_lights.size()) * 2.0f;
		new_spot.position   = glm::vec3(offset - 2.0f, 3.0f, 2.0f);
		new_spot.direction  = glm::vec3(0.0f, 0.0f, -1.0f);
		new_spot.intensity  = 2.0f;
		new_spot.color      = glm::vec3(1.0f, 0.9f, 0.7f);
		new_spot.radius     = 10.0f;
		new_spot.inner_cos  = std::cos(glm::radians(15.0f));
		new_spot.outer_cos  = std::cos(glm::radians(25.0f));
		scene_settings.spot_lights.push_back(new_spot);
	}
	ImGui::SameLine();
	if (ImGui::Button("Remove Last Spot")) {
		if (!scene_settings.spot_lights.empty()) scene_settings.spot_lights.pop_back();
	}
	for (size_t i = 0; i < scene_settings.spot_lights.size(); i++) {
		ImGui::PushID(static_cast<int>(i + 1000)); // уникальный ID, не конфликтует с point lights
		char label[32];
		snprintf(label, sizeof(label), "Spot %zu", i);
		if (ImGui::TreeNode(label)) {
			auto& sl = scene_settings.spot_lights[i];
			ImGui::DragFloat3("Position", &sl.position.x, 0.1f);
			ImGui::DragFloat3("Direction", &sl.direction.x, 0.05f);
			ImGui::ColorEdit3("Color", &sl.color.x);
			ImGui::SliderFloat("Intensity", &sl.intensity, 0.0f, 10.0f, "%.2f");
			// Углы: храним cos, показываем градусы
			float inner_deg = glm::degrees(std::acos(sl.inner_cos));
			float outer_deg = glm::degrees(std::acos(sl.outer_cos));
			if (ImGui::SliderFloat("Inner Angle", &inner_deg, 1.0f, 89.0f, "%.1f deg"))
				sl.inner_cos = std::cos(glm::radians(inner_deg));
			if (ImGui::SliderFloat("Outer Angle", &outer_deg, 1.0f, 89.0f, "%.1f deg"))
				sl.outer_cos = std::cos(glm::radians(outer_deg));
			if (ImGui::Button("Delete")) {
				scene_settings.spot_lights.erase(scene_settings.spot_lights.begin() + i);
				i--;
			}
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
}

// ──────────────────────────────────────────────
//  Главный update: фиксированная панель слева
// ──────────────────────────────────────────────
void update([[maybe_unused]] double time) {
	static double prev_time = time;
	double dt = time - prev_time;
	prev_time = time;

		   // Обработка ввода камеры (до UI, чтобы не конфликтовать с ImGui)
	handleCameraInput(dt);

		   // Фиксированная панель слева на всю высоту
	ImGuiIO& io = ImGui::GetIO();
	ImGui::SetNextWindowPos(ImVec2(0, 0));
	ImGui::SetNextWindowSize(ImVec2(panel_width, io.DisplaySize.y));

	ImGuiWindowFlags flags =
		ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoResize |
		ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoBringToFrontOnFocus |
		ImGuiWindowFlags_NoScrollbar;

	ImGui::Begin("Editor Panel", nullptr, flags);

	ImGui::Text("Vulkan Scene Editor");
	ImGui::Separator();
	ImGui::Spacing();

	renderCameraSection();
	ImGui::Spacing();
	renderSceneObjectsSection();
	ImGui::Spacing();
	renderLightingSection();

	ImGui::End();

		   // Передаём настройки рендереру
	graphics::internal::update_scene_settings(scene_settings);
}

void render(const graphics::internal::FrameData& fd) {
	(void)fd;
}

graphics::scene::Scene &get_scene() noexcept {
	return editor_scene;
}

graphics::scene::MeshRegistry &get_mesh_registry() noexcept {
	return mesh_registry;
}

} // namespace application