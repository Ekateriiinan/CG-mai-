#pragma once
#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>
#include <vector>

namespace graphics {

struct Context;

struct RenderPass {
	VkRenderPass render_pass = nullptr;

	VkFormat depth_format;
	VkImage depth_image = nullptr;
	VmaAllocation depth_allocation = nullptr;
	VkImageView depth_image_view = nullptr;

	std::vector<VkFramebuffer> framebuffers;

	bool create(Context& ctx);
	void destroy(Context& ctx);
	bool recreate(Context& ctx);
};

} // namespace graphics