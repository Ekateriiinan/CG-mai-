#include <iostream>
#include <vector>

#include <VkBootstrap.h>
#include <GLFW/glfw3.h>

#include "source/graphics/context.hpp"

#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>

namespace {

uint32_t find_graphics_queue_family(VkPhysicalDevice physical_device, VkSurfaceKHR surface)
{
	uint32_t family_count = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &family_count, nullptr);

	std::vector<VkQueueFamilyProperties> families(family_count);
	vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &family_count, families.data());

	uint32_t graphics_only = UINT32_MAX;

	for (uint32_t i = 0; i < family_count; ++i) {
		if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) {
			continue;
		}

		if (graphics_only == UINT32_MAX) {
			graphics_only = i;
		}

		VkBool32 present_support = VK_FALSE;
		VkResult result = vkGetPhysicalDeviceSurfaceSupportKHR(
			physical_device,
			i,
			surface,
			&present_support
			);

		if (result == VK_SUCCESS && present_support == VK_TRUE) {
			return i;
		}
	}

	return graphics_only;
}

} // namespace

bool
graphics::initialize(Context &ctx, GLFWwindow *window)
{
	vkb::InstanceBuilder ib;

	auto ibr = ib.require_api_version(VK_MAKE_VERSION(1, 3, 0))
				   .request_validation_layers()
				   .build();

	if (!ibr) {
		std::cerr << ibr.error().message() << '\n';
		return false;
	}

	auto vkb_instance = ibr.value();
	ctx.instance = vkb_instance.instance;
	ctx.api_version = vkb_instance.api_version;

	if (glfwCreateWindowSurface(ctx.instance, window, nullptr, &ctx.surface) != VK_SUCCESS) {
		const char *message = nullptr;
		glfwGetError(&message);
		std::cerr << message << '\n';
		return false;
	}

	vkb::PhysicalDeviceSelector pds(vkb_instance, ctx.surface);

	auto pds_result = pds.prefer_gpu_device_type(vkb::PreferredDeviceType::discrete)
						  .require_present()
						  .select();
	if (!pds_result) {
		std::cerr << pds_result.error().message() << '\n';
		return false;
	}

	auto vkb_physical_device = pds_result.value();
	ctx.physical_device = vkb_physical_device.physical_device;

	VkPhysicalDeviceProperties physical_device_properties{};
	vkGetPhysicalDeviceProperties(ctx.physical_device, &physical_device_properties);

	if (physical_device_properties.apiVersion < VK_API_VERSION_1_3) {
		std::cerr << "Selected physical device does not support Vulkan 1.3\n";
		return false;
	}

	uint32_t queue_family = find_graphics_queue_family(ctx.physical_device, ctx.surface);
	if (queue_family == UINT32_MAX) {
		std::cerr << "Failed to find graphics queue family\n";
		return false;
	}

	ctx.graphics_queue_index = queue_family;

	// Проверяем, что устройство поддерживает dynamicRendering
	VkPhysicalDeviceVulkan13Features supported_vk13_features{};
	supported_vk13_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;

	VkPhysicalDeviceFeatures2 supported_features2{};
	supported_features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	supported_features2.pNext = &supported_vk13_features;

	vkGetPhysicalDeviceFeatures2(ctx.physical_device, &supported_features2);

	if (!supported_vk13_features.dynamicRendering) {
		std::cerr << "Physical device does not support dynamicRendering\n";
		return false;
	}

	// Создаём логическое устройство вручную
	float queue_priority = 1.0f;

	VkDeviceQueueCreateInfo queue_create_info{};
	queue_create_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queue_create_info.queueFamilyIndex = queue_family;
	queue_create_info.queueCount = 1;
	queue_create_info.pQueuePriorities = &queue_priority;

	VkPhysicalDeviceVulkan13Features enabled_vk13_features{};
	enabled_vk13_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
	enabled_vk13_features.dynamicRendering = VK_TRUE;

	const char* device_extensions[] = {
		VK_KHR_SWAPCHAIN_EXTENSION_NAME
	};

	VkDeviceCreateInfo device_create_info{};
	device_create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	device_create_info.queueCreateInfoCount = 1;
	device_create_info.pQueueCreateInfos = &queue_create_info;
	device_create_info.enabledExtensionCount = 1;
	device_create_info.ppEnabledExtensionNames = device_extensions;
	device_create_info.pNext = &enabled_vk13_features;

	if (vkCreateDevice(
			ctx.physical_device,
			&device_create_info,
			nullptr,
			&ctx.device
			) != VK_SUCCESS) {
		std::cerr << "Failed to create logical device with dynamicRendering\n";
		return false;
	}

	vkGetDeviceQueue(ctx.device, queue_family, 0, &ctx.graphics_queue);

	const VmaAllocatorCreateInfo allocator = {
		.physicalDevice = ctx.physical_device,
		.device = ctx.device,
		.instance = ctx.instance,
		.vulkanApiVersion = ctx.api_version,
	};

	if (vmaCreateAllocator(&allocator, &ctx.allocator) != VK_SUCCESS) {
		std::cerr << "Failed to create Vulkan Memory Allocator\n";
		return false;
	}

	vkb::SwapchainBuilder sb(ctx.physical_device, ctx.device, ctx.surface);
	auto sb_result = sb.use_default_format_selection()
						 .set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
						 .use_default_image_usage_flags()
						 .build();
	if (!sb_result) {
		std::cerr << sb_result.error().message() << '\n';
		return false;
	}

	auto vkb_swapchain = sb_result.value();

	ctx.swapchain = vkb_swapchain.swapchain;
	ctx.swapchain_format = vkb_swapchain.image_format;
	ctx.swapchain_extent = vkb_swapchain.extent;
	ctx.swapchain_images = vkb_swapchain.get_images().value();
	ctx.swapchain_image_views = vkb_swapchain.get_image_views().value();

	ctx.current_image = UINT32_MAX;

	const uint32_t swapchain_images_count = uint32_t(ctx.swapchain_images.size());

	const VkSemaphoreCreateInfo semaphore = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };

	const VkFenceCreateInfo fence = {
		.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
		.flags = VK_FENCE_CREATE_SIGNALED_BIT,
	};

	ctx.semaphores_image_finished.resize(swapchain_images_count);

	for (uint32_t i = 0; i < swapchain_images_count; ++i) {
		if (vkCreateSemaphore(ctx.device, &semaphore, nullptr,
							  &ctx.semaphores_image_finished[i]) != VK_SUCCESS) {
			std::cerr << "Failed to create Vulkan semaphore #" << i << " for finished image\n";
			return false;
		}
	}

	if (vkCreateSemaphore(ctx.device, &semaphore, NULL,
						  &ctx.semaphore_image_available) != VK_SUCCESS) {
		std::cerr << "Failed to create Vulkan semaphore for available image\n";
		return false;
	}

	if (vkCreateFence(ctx.device, &fence, nullptr, &ctx.fence_frame_in_flight) != VK_SUCCESS) {
		std::cerr << "Failed to create Vulkan semaphore for image in flight\n";
		return false;
	}

	const VkCommandPoolCreateInfo command_pool = {
		.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
		.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
		.queueFamilyIndex = ctx.graphics_queue_index,
	};

	if (vkCreateCommandPool(ctx.device, &command_pool, nullptr, &ctx.command_pool) != VK_SUCCESS) {
		std::cerr << "Failed to create Vulkan command pool\n";
		return false;
	}

	const VkCommandBufferAllocateInfo command_buffers = {
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
		.commandPool = ctx.command_pool,
		.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
		.commandBufferCount = 1,
	};

	if (vkAllocateCommandBuffers(ctx.device, &command_buffers, &ctx.command_buffer) != VK_SUCCESS) {
		std::cerr << "Failed to allocate Vulkan command buffer\n";
		return false;
	}

	return true;
}

void
graphics::shutdown(Context &ctx)
{
	if (ctx.device == VK_NULL_HANDLE) return;

	vkQueueWaitIdle(ctx.graphics_queue);

	vkDestroyCommandPool(ctx.device, ctx.command_pool, nullptr);

	vkDestroyFence(ctx.device, ctx.fence_frame_in_flight, nullptr);
	for (size_t i = 0, n = ctx.swapchain_images.size(); i < n; ++i) {
		vkDestroySemaphore(ctx.device, ctx.semaphores_image_finished[i], nullptr);
	}
	vkDestroySemaphore(ctx.device, ctx.semaphore_image_available, nullptr);

	for (size_t i = 0, n = ctx.swapchain_images.size(); i < n; ++i) {
		vkDestroyImageView(ctx.device, ctx.swapchain_image_views[i], nullptr);
	}
	vkDestroySwapchainKHR(ctx.device, ctx.swapchain, nullptr);

	vmaDestroyAllocator(ctx.allocator);
	vkDestroyDevice(ctx.device, nullptr);

	vkDestroySurfaceKHR(ctx.instance, ctx.surface, nullptr);
	vkDestroyInstance(ctx.instance, nullptr);
}

bool graphics::rebuild_swapchain(Context& ctx, uint32_t width, uint32_t height) {
	if (ctx.device == VK_NULL_HANDLE || width == 0 || height == 0) {
		return false;   // окно свёрнуто — пересоздавать нечего
	}

		   // Ждём GPU: дальше уничтожаем ресурсы, которые он мог читать
	vkDeviceWaitIdle(ctx.device);

		   // Клампим extent по возможностям surface (обязательно для Wayland/X11)
	VkSurfaceCapabilitiesKHR caps{};
	if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx.physical_device, ctx.surface, &caps)
		!= VK_SUCCESS) {
		std::cerr << "Failed to query surface capabilities\n";
		return false;
	}
	if (caps.currentExtent.width != UINT32_MAX) {
		width  = caps.currentExtent.width;
		height = caps.currentExtent.height;
	} else {
		width  = std::clamp(width,  caps.minImageExtent.width,  caps.maxImageExtent.width);
		height = std::clamp(height, caps.minImageExtent.height, caps.maxImageExtent.height);
	}
	if (width == 0 || height == 0) return false;

	vkb::SwapchainBuilder sb(ctx.physical_device, ctx.device, ctx.surface);
	auto sb_result = sb.set_desired_extent(width, height)
						 .use_default_format_selection()
						 .set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
						 .use_default_image_usage_flags()
						 .set_old_swapchain(ctx.swapchain)
						 .build();
	if (!sb_result) {
		std::cerr << "Swapchain rebuild failed: " << sb_result.error().message() << '\n';
		return false;
	}
	auto vkb_swapchain = sb_result.value();

		   // Вытаскиваем images/views ДО уничтожения старых ресурсов
	auto images_result = vkb_swapchain.get_images();
	auto views_result  = vkb_swapchain.get_image_views();

		   // Вызывающий код уже уничтожил framebuffers/pipeline — теперь можно чистить
	for (VkImageView view : ctx.swapchain_image_views) {
		vkDestroyImageView(ctx.device, view, nullptr);
	}
	ctx.swapchain_image_views.clear();
	ctx.swapchain_images.clear();

	for (VkSemaphore s : ctx.semaphores_image_finished) {
		vkDestroySemaphore(ctx.device, s, nullptr);
	}
	ctx.semaphores_image_finished.clear();

	vkDestroySwapchainKHR(ctx.device, ctx.swapchain, nullptr);

	ctx.swapchain             = vkb_swapchain.swapchain;
	ctx.swapchain_format      = vkb_swapchain.image_format;
	ctx.swapchain_extent      = vkb_swapchain.extent;
	ctx.swapchain_images      = images_result.value();
	ctx.swapchain_image_views = views_result.value();
	ctx.current_image         = UINT32_MAX;

		   // Семафоры finished привязаны к ИНДЕКСУ изображения — пересоздаём
	const uint32_t image_count = uint32_t(ctx.swapchain_images.size());
	const VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
	ctx.semaphores_image_finished.resize(image_count, VK_NULL_HANDLE);
	for (uint32_t i = 0; i < image_count; ++i) {
		if (vkCreateSemaphore(ctx.device, &semaphore, nullptr,
							  &ctx.semaphores_image_finished[i]) != VK_SUCCESS) {
			std::cerr << "Failed to recreate finished semaphore #" << i << '\n';
			return false;
		}
	}
	return true;
}

VkCommandBuffer
graphics::begin_single_time_commands(Context &ctx)
{
	VkCommandBufferAllocateInfo alloc_info{};
	alloc_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	alloc_info.commandPool = ctx.command_pool;
	alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	alloc_info.commandBufferCount = 1;

	VkCommandBuffer command_buffer = VK_NULL_HANDLE;

	if (vkAllocateCommandBuffers(ctx.device, &alloc_info, &command_buffer) != VK_SUCCESS) {
		return VK_NULL_HANDLE;
	}

	VkCommandBufferBeginInfo begin_info{};
	begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

	if (vkBeginCommandBuffer(command_buffer, &begin_info) != VK_SUCCESS) {
		vkFreeCommandBuffers(ctx.device, ctx.command_pool, 1, &command_buffer);
		return VK_NULL_HANDLE;
	}

	return command_buffer;
}

void
graphics::end_single_time_commands(Context &ctx, VkCommandBuffer command_buffer)
{
	if (command_buffer == VK_NULL_HANDLE) {
		return;
	}

	vkEndCommandBuffer(command_buffer);

	VkSubmitInfo submit{};
	submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &command_buffer;

	vkQueueSubmit(ctx.graphics_queue, 1, &submit, VK_NULL_HANDLE);
	vkQueueWaitIdle(ctx.graphics_queue);

	vkFreeCommandBuffers(ctx.device, ctx.command_pool, 1, &command_buffer);
}
