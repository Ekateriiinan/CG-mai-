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

struct PointLight
{
	glm::vec3 position = {0.0f, 2.0f, 0.0f};
	float intensity = 1.0f;
	glm::vec3 color = {1.0f, 1.0f, 1.0f};
	float radius = 5.0f;
};


struct SceneSettings {
	// Камера (было)
	glm::vec3 camera_pos    = {2.0f, 2.0f, 2.0f};
	glm::vec3 camera_target = {0.0f, 0.0f, 0.0f};
	bool is_perspective     = true;
	float fov_degrees       = 45.0f;
	float ortho_size        = 3.0f;

		   // Направленный свет (новое)
		   // Направление, КУДА светит (как луч солнца). В шейдере инвертируется.
	glm::vec3 light_dir       = {-0.5f, -0.3f, -1.0f};
	glm::vec3 light_color     = {1.0f, 1.0f, 1.0f};
	float light_intensity     = 1.0f;

		   // Материал (новое)
	glm::vec3 albedo          = {0.8f, 0.8f, 0.8f};
	glm::vec3 spec_color      = {1.0f, 1.0f, 1.0f};
	float shininess           = 32.0f;

		   // Ambient (новое)
	glm::vec3 ambient         = {0.1f, 0.1f, 0.1f};

	std::vector<PointLight> point_lights;
};

extern Context context;

bool initialize(GLFWwindow* const window);
void shutdown();

void resize(uint32_t width, uint32_t height);

void update_scene_settings(const SceneSettings& new_settings);

FrameData prepare();
void submit_and_present(const scene::Scene& scene, scene::MeshRegistry& mesh_registry);

} // namespace graphics::internal