#pragma once

#include <vulkan/vulkan.hpp>

namespace graphics {

VkPipeline create_graphics_pipeline(VkDevice device, VkRenderPass render_pass, VkPipelineLayout layout);

VkPipelineLayout create_pipeline_layout(VkDevice device, const std::vector<VkDescriptorSetLayout>& set_layouts);

VkShaderModule load_shader(VkDevice device, const std::string& path);

}