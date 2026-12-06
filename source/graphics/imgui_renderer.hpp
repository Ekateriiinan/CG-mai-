#pragma once
#include <vulkan/vulkan.h>
#include <vector>

namespace graphics {

struct Context;

class ImGuiRenderer {
public:
	bool create(Context& ctx);
	void destroy(Context& ctx);
	bool recreate(Context& ctx);

	void draw(Context& ctx, uint32_t current_image);

	VkCommandBuffer command_buffer() const { return _command_buffer; }

private:
	VkDescriptorPool descriptor_pool = VK_NULL_HANDLE;
	VkRenderPass render_pass = VK_NULL_HANDLE;
	std::vector<VkFramebuffer> framebuffers;
	VkCommandPool command_pool = VK_NULL_HANDLE;
	VkCommandBuffer _command_buffer = VK_NULL_HANDLE;
};

} // namespace graphics