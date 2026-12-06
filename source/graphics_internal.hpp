#pragma once
#include <cstdint>
#include <vulkan/vulkan_core.h>
#include <vk_mem_alloc.h>
#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>

#include "source/graphics/context.hpp"
#include "source/graphics/scene_renderer.hpp"   // PointLight, SceneSettings

struct GLFWwindow;

namespace graphics::scene {
class Scene;
class MeshRegistry;
}

namespace graphics::internal {

struct FrameData {
	VkFramebuffer framebuffer;
	VkCommandBuffer command_buffer;
};

// Алиасы — чтобы application.cpp не пришлось переписывать
using PointLight    = graphics::PointLight;
using SceneSettings = graphics::SceneSettings;

extern Context ctx;

bool  initialize(GLFWwindow* const window);
void  shutdown();
void  resize(uint32_t width, uint32_t height);
void  update_scene_settings(const SceneSettings& new_settings);
FrameData prepare();
void  submit_and_present(const scene::Scene& scene,
						scene::MeshRegistry& mesh_registry);

} // namespace graphics::internal