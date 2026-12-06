#include "source/graphics/imgui_renderer.hpp"
#include "source/graphics/context.hpp"
#include <imgui.h>
#include <backends/imgui_impl_vulkan.h>
#include <iostream>

bool graphics::ImGuiRenderer::create(Context& ctx) {
	const VkDescriptorPoolSize descriptor_pool_sizes[] = {
														  {VK_DESCRIPTOR_TYPE_SAMPLER, IMGUI_IMPL_VULKAN_MINIMUM_SAMPLER_POOL_SIZE},
														  {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE},
														  };

	VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
	pool_info.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
	pool_info.maxSets = uint32_t(ctx.swapchain_images.size());
	pool_info.poolSizeCount = sizeof(descriptor_pool_sizes) / sizeof(descriptor_pool_sizes[0]);
	pool_info.pPoolSizes = descriptor_pool_sizes;

	if (vkCreateDescriptorPool(ctx.device, &pool_info, nullptr, &descriptor_pool) != VK_SUCCESS) {
		std::cerr << "Failed to create ImGui descriptor pool\n";
		return false;
	}

	VkAttachmentDescription attachment{};
	attachment.format = ctx.swapchain_format;
	attachment.samples = VK_SAMPLE_COUNT_1_BIT;
	attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
	attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	attachment.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

	VkAttachmentReference color_attachment{};
	color_attachment.attachment = 0;
	color_attachment.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	VkSubpassDescription subpass{};
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.colorAttachmentCount = 1;
	subpass.pColorAttachments = &color_attachment;

	VkSubpassDependency dependency{};
	dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
	dependency.dstSubpass = 0;
	dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	dependency.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

	VkRenderPassCreateInfo render_pass_info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
	render_pass_info.attachmentCount = 1;
	render_pass_info.pAttachments = &attachment;
	render_pass_info.subpassCount = 1;
	render_pass_info.pSubpasses = &subpass;
	render_pass_info.dependencyCount = 1;
	render_pass_info.pDependencies = &dependency;

	if (vkCreateRenderPass(ctx.device, &render_pass_info, nullptr, &render_pass) != VK_SUCCESS) {
		std::cerr << "Failed to create ImGui render pass\n";
		return false;
	}

	const uint32_t image_count = uint32_t(ctx.swapchain_images.size());
	framebuffers.resize(image_count);

	VkFramebufferCreateInfo framebuffer_info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
	framebuffer_info.renderPass = render_pass;
	framebuffer_info.attachmentCount = 1;
	framebuffer_info.width = ctx.swapchain_extent.width;
	framebuffer_info.height = ctx.swapchain_extent.height;
	framebuffer_info.layers = 1;

	for (uint32_t i = 0; i < image_count; ++i) {
		framebuffer_info.pAttachments = &ctx.swapchain_image_views[i];
		if (vkCreateFramebuffer(ctx.device, &framebuffer_info, nullptr, &framebuffers[i]) != VK_SUCCESS) {
			std::cerr << "Failed to create ImGui framebuffer #" << i << '\n';
			return false;
		}
	}

	VkCommandPoolCreateInfo pool_info_cmd{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
	pool_info_cmd.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	pool_info_cmd.queueFamilyIndex = ctx.graphics_queue_index;

	if (vkCreateCommandPool(ctx.device, &pool_info_cmd, nullptr, &command_pool) != VK_SUCCESS) {
		std::cerr << "Failed to create ImGui command pool\n";
		return false;
	}

	VkCommandBufferAllocateInfo alloc_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
	alloc_info.commandPool = command_pool;
	alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	alloc_info.commandBufferCount = 1;

	if (vkAllocateCommandBuffers(ctx.device, &alloc_info, &_command_buffer) != VK_SUCCESS) {
		std::cerr << "Failed to allocate ImGui command buffer\n";
		return false;
	}

	ImGui_ImplVulkan_InitInfo init{};
	init.ApiVersion = ctx.api_version;
	init.Instance = ctx.instance;
	init.PhysicalDevice = ctx.physical_device;
	init.Device = ctx.device;
	init.QueueFamily = ctx.graphics_queue_index;
	init.Queue = ctx.graphics_queue;
	init.DescriptorPool = descriptor_pool;
	init.MinImageCount = image_count;
	init.ImageCount = image_count;
	init.PipelineInfoMain.RenderPass = render_pass;

	return ImGui_ImplVulkan_Init(&init);
}

void graphics::ImGuiRenderer::destroy(Context& ctx) {
	ImGui_ImplVulkan_Shutdown();
	vkDestroyCommandPool(ctx.device, command_pool, nullptr);
	for (auto& fb : framebuffers) {
		vkDestroyFramebuffer(ctx.device, fb, nullptr);
	}
	vkDestroyRenderPass(ctx.device, render_pass, nullptr);
	vkDestroyDescriptorPool(ctx.device, descriptor_pool, nullptr);
}

bool graphics::ImGuiRenderer::recreate(Context& ctx) {
	destroy(ctx);
	return create(ctx);
}

void graphics::ImGuiRenderer::draw(Context& ctx, uint32_t current_image) {
	vkResetCommandBuffer(_command_buffer, 0);

	VkCommandBufferBeginInfo begin_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
	begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	vkBeginCommandBuffer(_command_buffer, &begin_info);

	VkRenderPassBeginInfo render_pass_info{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
	render_pass_info.renderPass = render_pass;
	render_pass_info.framebuffer = framebuffers[current_image];
	render_pass_info.renderArea.extent = ctx.swapchain_extent;

	vkCmdBeginRenderPass(_command_buffer, &render_pass_info, VK_SUBPASS_CONTENTS_INLINE);
	ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), _command_buffer);
	vkCmdEndRenderPass(_command_buffer);

	vkEndCommandBuffer(_command_buffer);
}