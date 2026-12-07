#pragma once
#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <vector>

struct GLFWwindow;

namespace graphics{

struct Context{
	VkInstance instance;
	uint32_t api_version;
	VkSurfaceKHR surface;
	VkPhysicalDevice physical_device;
	VkDevice device;
	VmaAllocator allocator;
	VkQueue graphics_queue;
	uint32_t graphics_queue_index;
	VkFormat swapchain_format;
	VkExtent2D swapchain_extent;

	// swapchain
	VkSwapchainKHR swapchain;
	std::vector<VkImage> swapchain_images;
	std::vector<VkImageView> swapchain_image_views;
	uint32_t current_image;

	// sync
	VkSemaphore semaphore_image_available;
	std::vector<VkSemaphore> semaphores_image_finished;
	VkFence fence_frame_in_flight;

	// command
	VkCommandPool command_pool;
	VkCommandBuffer command_buffer;
};

bool initialize(Context& ctx, GLFWwindow* window);
void shutdown(Context& ctx);
bool rebuild_swapchain(Context& ctx, uint32_t width, uint32_t height);

VkCommandBuffer begin_single_time_commands(Context& ctx);
void end_single_time_commands(Context &ctx, VkCommandBuffer command_buffer);

}