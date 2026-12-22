#pragma once

#include <vulkan/vulkan.hpp>

namespace graphics {

VkPipeline create_graphics_pipeline(
	VkDevice device,
	VkRenderPass render_pass,
	VkPipelineLayout layout);

VkPipelineLayout create_pipeline_layout(
	VkDevice device,
	const std::vector<VkDescriptorSetLayout>& set_layouts);

VkPipeline create_shadow_pipeline(
	VkDevice device,
	VkPipelineLayout layout,
	VkFormat depth_format
	);

VkPipelineLayout create_shadow_pipeline_layout(VkDevice device);

VkShaderModule load_shader(VkDevice device, const std::string& path);

}