#pragma once
#include "source/graphics/texture.hpp"

#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>
#include <glm/glm.hpp>
#include <vector>

namespace graphics {

struct Context;
struct RenderPass;

namespace scene {
	class Scene;
	class MeshRegistry;
}

struct PointLight {
	glm::vec3 position = {0.0f, 2.0f, 0.0f};
	float intensity = 1.0f;
	glm::vec3 color = {1.0f, 1.0f, 1.0f};
	float radius = 5.0f;
};

struct SpotLight {
	alignas(16) glm::vec3 position;
	float intensity;
	alignas(16) glm::vec3 color;
	float radius;
	alignas(16) glm::vec3 direction;
	float inner_cos;
	float outer_cos;
	float _pad; // padding до 16 байт
};

struct SceneSettings {
	glm::vec3 camera_pos = {2.0f, 2.0f, 2.0f};
	glm::vec3 camera_target = {0.0f, 0.0f, 0.0f};
	bool is_perspective = true;
	float fov_degrees = 45.0f;
	float ortho_size = 3.0f;

	glm::vec3 light_dir = {-0.5f, -0.3f, -1.0f};
	glm::vec3 light_color = {1.0f, 1.0f, 1.0f};
	float light_intensity = 1.0f;

	glm::vec3 albedo = {0.8f, 0.8f, 0.8f};
	glm::vec3 spec_color = {1.0f, 1.0f, 1.0f};
	float shininess = 32.0f;

	glm::vec3 ambient = {0.1f, 0.1f, 0.1f};
	std::vector<PointLight> point_lights;
	std::vector<SpotLight> spot_lights;

	glm::vec2 shadow_area = {10.0f, 10.0f};
	float shadow_distance=20.0f;
	float shadow_near=1.0f;
	float shadow_far=50.0f;

	float depth_bias_constant = 1.25f;
	float depth_bias_slope = 1.75f;
};

class SceneRenderer {
public:
	bool create(Context& ctx, const RenderPass& render_pass);
	void destroy(Context& ctx);
	bool recreate(Context& ctx, const RenderPass& render_pass);

	void update_settings(const SceneSettings& settings);
	void draw(Context& ctx, const RenderPass& render_pass,
			  const scene::Scene& scene, scene::MeshRegistry& mesh_registry);

private:
	struct SceneUBO {
		glm::mat4 view;
		glm::mat4 proj;
		glm::vec4 camera_pos;
		glm::vec4 light_dir;
		glm::vec4 light_color;
		glm::vec4 ambient;
		glm::vec4 light_counts;
	};

	struct ModelUBO {
		glm::mat4 model;
		glm::vec4 albedo;
		glm::vec4 spec_color;
	};

	static constexpr uint32_t MAX_SPOT_LIGHTS = 32;
	static constexpr uint32_t MAX_POINT_LIGHTS = 64;
	static constexpr uint32_t MAX_MODEL_SLOTS = 16;

	SceneSettings current_settings;

	std::vector<VkBuffer> scene_uniform_buffers;
	std::vector<VkDeviceMemory> scene_uniform_buffers_memory;

	std::vector<VkBuffer> point_light_buffers;
	std::vector<VkDeviceMemory> point_light_buffers_memory;

	std::vector<VkBuffer> spot_light_buffers;
	std::vector<VkDeviceMemory> spot_light_buffers_memory;

	std::vector<VkDescriptorSet> scene_descriptor_sets;
	VkDescriptorSetLayout scene_descriptor_set_layout = VK_NULL_HANDLE;
	VkDescriptorPool scene_descriptor_pool = VK_NULL_HANDLE;

	Texture albedo_texture;

	VkBuffer model_dynamic_buffers;
	VkDeviceMemory model_dynamic_memory;
	void *model_mapped_memory;

	uint32_t model_dynamic_stride = 0;

	VkDescriptorSetLayout model_descriptor_set_layout = VK_NULL_HANDLE;
	VkDescriptorPool model_descriptor_pool = VK_NULL_HANDLE;
	VkDescriptorSet model_descriptor_set;

	VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
	VkPipeline graphics_pipeline = VK_NULL_HANDLE;

	void update_scene_uniform_buffer(Context& ctx, uint32_t current_image);
	void update_model_uniform_buffer(uint32_t slot, const glm::mat4& model_matrix);

	static constexpr uint32_t SHADOW_MAP_WIDTH = 2048;
	static constexpr uint32_t SHADOW_MAP_HEIGHT = 2048;

	VkFormat shadow_format = VK_FORMAT_UNDEFINED;

	VkImage shadow_image = VK_NULL_HANDLE;
	VmaAllocation shadow_allocation = VK_NULL_HANDLE;
	VkImageView shadow_image_view = VK_NULL_HANDLE;
	VkSampler shadow_sampler = VK_NULL_HANDLE;

	VkPipeline shadow_pipeline = VK_NULL_HANDLE;
	VkPipelineLayout shadow_pipeline_layout = VK_NULL_HANDLE;

	VkImageLayout shadow_current_layout = VK_IMAGE_LAYOUT_UNDEFINED;

	glm::mat4 current_light_space = glm::mat4(1.0f);
};

} // namespace graphics