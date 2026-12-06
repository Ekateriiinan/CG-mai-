#include "source/graphics_internal.hpp"

#include "source/graphics/render_pass.hpp"
#include "source/graphics/scene_renderer.hpp"
#include "source/graphics/imgui_renderer.hpp"
#include "source/scene/scene.hpp"
#include "source/scene/mesh_registry.hpp"

#include <iostream>

namespace graphics::internal {

namespace {
RenderPass    render_pass;
SceneRenderer scene_renderer;
ImGuiRenderer imgui_renderer;

uint32_t resize_width  = 0;
uint32_t resize_height = 0;
bool     resize_required = false;

bool do_rebuild_swapchain(uint32_t width, uint32_t height) {
	if (!graphics::rebuild_swapchain(ctx, width, height)) {
		std::cerr << "Failed to rebuild swapchain\n";
		return false;
	}
	if (!render_pass.recreate(ctx)) {
		std::cerr << "Failed to recreate render pass\n";
		return false;
	}
	if (!scene_renderer.recreate(ctx, render_pass)) {
		std::cerr << "Failed to recreate scene renderer\n";
		return false;
	}
	if (!imgui_renderer.recreate(ctx)) {
		std::cerr << "Failed to recreate imgui renderer\n";
		return false;
	}
	return true;
}
} // anonymous namespace

Context ctx;

bool initialize(GLFWwindow* const window) {
	if (!graphics::initialize(ctx, window)) {
		std::cerr << "Failed to init vulkan context\n";
		return false;
	}
	if (!render_pass.create(ctx)) {
		std::cerr << "Failed to create render pass\n";
		return false;
	}
	if (!scene_renderer.create(ctx, render_pass)) {
		std::cerr << "Failed to create scene renderer\n";
		return false;
	}
	if (!imgui_renderer.create(ctx)) {
		std::cerr << "Failed to create imgui renderer\n";
		return false;
	}
	return true;
}

void shutdown() {
	imgui_renderer.destroy(ctx);
	scene_renderer.destroy(ctx);
	render_pass.destroy(ctx);
	graphics::shutdown(ctx);
}

void resize(uint32_t width, uint32_t height) {
	if (width == 0 || height == 0) return;
	resize_width  = width;
	resize_height = height;
	resize_required = true;
}

void update_scene_settings(const SceneSettings& new_settings) {
	scene_renderer.update_settings(new_settings);
}

FrameData prepare() {
	vkWaitForFences(ctx.device, 1, &ctx.fence_frame_in_flight, VK_TRUE, UINT64_MAX);

retry_acquire:
	switch (vkAcquireNextImageKHR(ctx.device, ctx.swapchain, UINT64_MAX,
								  ctx.semaphore_image_available, VK_NULL_HANDLE,
								  &ctx.current_image)) {
	case VK_SUCCESS:
		break;
	case VK_ERROR_OUT_OF_DATE_KHR:
		do_rebuild_swapchain(resize_width, resize_height);
		goto retry_acquire;
	case VK_SUBOPTIMAL_KHR:
		std::cerr << "Swapchain is suboptimal\n";
		break;
	default:
		std::cerr << "Failed to acquire swapchain image\n";
		return {};
	}

	vkResetFences(ctx.device, 1, &ctx.fence_frame_in_flight);

	return {
		.framebuffer   = render_pass.framebuffers[ctx.current_image],
		.command_buffer = ctx.command_buffer,
	};
}

void submit_and_present(const scene::Scene& scene,
						scene::MeshRegistry& mesh_registry) {
	scene_renderer.draw(ctx, render_pass, scene, mesh_registry);
	imgui_renderer.draw(ctx, ctx.current_image);

	const VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	const VkCommandBuffer command_buffers[] = {
		ctx.command_buffer,
		imgui_renderer.command_buffer(),
	};

	const VkSubmitInfo submit = {
		.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO,
		.waitSemaphoreCount = 1,
		.pWaitSemaphores    = &ctx.semaphore_image_available,
		.pWaitDstStageMask  = &stage,
		.commandBufferCount = 2,
		.pCommandBuffers    = command_buffers,
		.signalSemaphoreCount = 1,
		.pSignalSemaphores  = &ctx.semaphores_image_finished[ctx.current_image],
	};
	vkQueueSubmit(ctx.graphics_queue, 1, &submit, ctx.fence_frame_in_flight);

	const VkPresentInfoKHR present = {
		.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
		.waitSemaphoreCount = 1,
		.pWaitSemaphores    = &ctx.semaphores_image_finished[ctx.current_image],
		.swapchainCount     = 1,
		.pSwapchains        = &ctx.swapchain,
		.pImageIndices      = &ctx.current_image,
	};

	VkResult result = vkQueuePresentKHR(ctx.graphics_queue, &present);
	if (result == VK_ERROR_OUT_OF_DATE_KHR ||
		result == VK_SUBOPTIMAL_KHR ||
		resize_required) {
		resize_required = false;
		do_rebuild_swapchain(resize_width, resize_height);
	} else if (result != VK_SUCCESS) {
		std::cerr << "Failed to present Vulkan swapchain image\n";
	}
}

} // namespace graphics::internal