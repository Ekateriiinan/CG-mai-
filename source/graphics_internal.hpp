#pragma once

#include <cstdint>

#include <vulkan/vulkan_core.h>

#include <vk_mem_alloc.h>

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>

#include "source/scene/mesh_registry.hpp"
#include "source/scene/scene.hpp"

struct GLFWwindow;

namespace graphics::internal {

struct Context {
	VkPhysicalDevice physical_device;
	VkDevice device;

	VmaAllocator allocator;

	VkQueue graphics_queue;
	uint32_t graphics_queue_index;

	VkFormat swapchain_format;
	VkExtent2D swapchain_extent;

	VkRenderPass render_pass;
};

struct FrameData {
	VkFramebuffer framebuffer;
	VkCommandBuffer command_buffer;
};

struct SceneSettings {
    glm::vec3 camera_pos = {2.0f, 2.0f, 2.0f};
    glm::vec3 camera_target = {0.0f, 0.0f, 0.0f};

    bool is_perspective = true; // true = Перспектива, false = Ортогональная
    float fov_degrees = 45.0f; // Угол обзора для перспективы
    float ortho_size = 3.0f; // Размер видимой области для ортогональной проекции
};

extern Context context;

bool initialize(GLFWwindow* const window);
void shutdown();

void resize(uint32_t width, uint32_t height);

void update_scene_settings(const SceneSettings& new_settings);

FrameData prepare();
void submit_and_present(const scene::Scene& scene, scene::MeshRegistry& mesh_registry);

} // namespace graphics::internal