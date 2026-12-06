#include <iostream>

#include "source/graphics/context.hpp"
#include "source/graphics/render_pass.hpp"

namespace {

VkFormat select_depth_format(VkPhysicalDevice physical_device) {
	// Prefer the original format and preserve stencil support in the fallback.
	const VkFormat candidates[] = {
		VK_FORMAT_D24_UNORM_S8_UINT,
		VK_FORMAT_D32_SFLOAT_S8_UINT,
	};

	for (VkFormat format : candidates) {
		VkFormatProperties properties{};
		vkGetPhysicalDeviceFormatProperties(physical_device, format, &properties);
		if (properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
			return format;
		}
	}

	return VK_FORMAT_UNDEFINED;
}

}

bool
graphics::RenderPass::create(Context &ctx)
{
	depth_format = select_depth_format(ctx.physical_device);
	if (depth_format == VK_FORMAT_UNDEFINED) {
		std::cerr << "No supported depth/stencil attachment format found\n";
		return false;
	}

	const VkImageCreateInfo depth_buffer = {
											.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
											.imageType = VK_IMAGE_TYPE_2D,
											.format = depth_format,
											.extent = { ctx.swapchain_extent.width, ctx.swapchain_extent.height, 1 },
											.mipLevels = 1,
											.arrayLayers = 1,
											.samples = VK_SAMPLE_COUNT_1_BIT,
											.tiling = VK_IMAGE_TILING_OPTIMAL,
											.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
											.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
											.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
											};

	const VmaAllocationCreateInfo depth_buffer_allocation = {
		.usage = VMA_MEMORY_USAGE_AUTO,
	};

	if (vmaCreateImage(ctx.allocator, &depth_buffer, &depth_buffer_allocation,
					   &depth_image, &depth_allocation,
					   nullptr) != VK_SUCCESS) {
		std::cerr << "Failed to allocate and create Vulkan image for depth buffer\n";
		return false;
	}

	const VkImageViewCreateInfo depth_buffer_view = {
		.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
		.image = depth_image,
		.viewType = VK_IMAGE_VIEW_TYPE_2D,
		.format = depth_format,
		.subresourceRange = {
			.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
			.baseMipLevel = 0,
			.levelCount = 1,
			.baseArrayLayer = 0,
			.layerCount = 1,
		},
	};

	if (vkCreateImageView(ctx.device, &depth_buffer_view, nullptr,
						  &depth_image_view) != VK_SUCCESS) {
		std::cerr << "Failed to create Vulkan image view for depth buffer\n";
		return false;
	}

	const VkAttachmentDescription render_pass_attachments[] = {
		{
			.format = ctx.swapchain_format,
			.samples = VK_SAMPLE_COUNT_1_BIT,
			.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
			.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
			.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
			.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
			.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
			.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
		},
		{
			.format = depth_format,
			.samples = VK_SAMPLE_COUNT_1_BIT,
			.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
			.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
			.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
			.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
			.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
			.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
		},
	};

	const VkAttachmentReference render_pass_color_attachment = {
		.attachment = 0,
		.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
	};

	const VkAttachmentReference render_pass_depth_attachment = {
		.attachment = 1,
		.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
	};

	const VkSubpassDescription render_pass_subpass = {
		.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
		.colorAttachmentCount = 1,
		.pColorAttachments = &render_pass_color_attachment,
		.pDepthStencilAttachment = &render_pass_depth_attachment,
	};

	const VkRenderPassCreateInfo render_pass_info = {
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
		.attachmentCount = sizeof(render_pass_attachments) / sizeof(render_pass_attachments[0]),
		.pAttachments = render_pass_attachments,
		.subpassCount = 1,
		.pSubpasses = &render_pass_subpass,
	};

	if (vkCreateRenderPass(ctx.device, &render_pass_info, nullptr, &render_pass) != VK_SUCCESS) {
		std::cerr << "Failed to create Vulkan render pass\n";
		return false;
	}

	VkImageView framebuffer_attachments[] = {
		VK_NULL_HANDLE,
		depth_image_view
	};

	const VkFramebufferCreateInfo framebuffer = {
		.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
		.renderPass = render_pass,
		.attachmentCount = sizeof(framebuffer_attachments) / sizeof(framebuffer_attachments[0]),
		.pAttachments = framebuffer_attachments,
		.width = ctx.swapchain_extent.width,
		.height = ctx.swapchain_extent.height,
		.layers = 1,
	};

	framebuffers.resize(ctx.swapchain_images.size());

	for (uint32_t i = 0; i < ctx.swapchain_images.size(); ++i) {
		framebuffer_attachments[0] = ctx.swapchain_image_views[i];

		if (vkCreateFramebuffer(ctx.device, &framebuffer, nullptr,
								&framebuffers[i]) != VK_SUCCESS) {
			std::cerr << "Failed to create Vulkan framebuffer #" << i << '\n';
			return false;
		}
	}

	return true;
}

void
graphics::RenderPass::destroy(Context &ctx)
{
	for (size_t i = 0, n = ctx.swapchain_images.size(); i < n; ++i) {
		vkDestroyFramebuffer(ctx.device, framebuffers[i], nullptr);
	}
	vkDestroyRenderPass(ctx.device, render_pass, nullptr);

	vkDestroyImageView(ctx.device, depth_image_view, nullptr);
	vmaDestroyImage(ctx.allocator, depth_image, depth_allocation);

}

bool
graphics::RenderPass::recreate(Context &ctx)
{
	destroy(ctx);
	return create(ctx);
}
