#include "source/graphics/scene_renderer.hpp"
#include "source/graphics/context.hpp"
#include "source/graphics/render_pass.hpp"
#include "source/graphics/pipeline.hpp"
#include "source/scene/scene.hpp"
#include "source/scene/mesh_registry.hpp"
#include "source/graphics/gpu_mesh.hpp"

#include <iostream>
#include <glm/gtc/matrix_transform.hpp>

namespace {

void create_buffer(VkDevice device, VkPhysicalDevice physical_device,
				   VkDeviceSize size, VkBufferUsageFlags usage,
				   VkMemoryPropertyFlags properties,
				   VkBuffer& buffer, VkDeviceMemory& buffer_memory) {
	VkBufferCreateInfo buffer_info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
	buffer_info.size = size;
	buffer_info.usage = usage;
	buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	if (vkCreateBuffer(device, &buffer_info, nullptr, &buffer) != VK_SUCCESS) {
		throw std::runtime_error("Failed to create buffer!");
	}

	VkMemoryRequirements mem_requirements;
	vkGetBufferMemoryRequirements(device, buffer, &mem_requirements);

	VkMemoryAllocateInfo alloc_info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
	alloc_info.allocationSize = mem_requirements.size;

	VkPhysicalDeviceMemoryProperties mem_properties;
	vkGetPhysicalDeviceMemoryProperties(physical_device, &mem_properties);

	for (uint32_t i = 0; i < mem_properties.memoryTypeCount; i++) {
		if ((mem_requirements.memoryTypeBits & (1 << i)) &&
			(mem_properties.memoryTypes[i].propertyFlags & properties) == properties) {
			alloc_info.memoryTypeIndex = i;
			break;
		}
	}

	if (vkAllocateMemory(device, &alloc_info, nullptr, &buffer_memory) != VK_SUCCESS) {
		throw std::runtime_error("Failed to allocate buffer memory!");
	}

	vkBindBufferMemory(device, buffer, buffer_memory, 0);
}

uint32_t align_up(uint32_t value, uint32_t alignment)
{
	return (value + alignment - 1) & ~(alignment - 1);
}

struct ShadowFormatInfo {
	VkFormat format = VK_FORMAT_UNDEFINED;
	bool supports_linear = false;
};

ShadowFormatInfo select_shadow_depth_format(VkPhysicalDevice physical_device)
{
	const VkFormat candidates[] = {
		VK_FORMAT_D32_SFLOAT,
		VK_FORMAT_D16_UNORM,
	};

	const VkFormatFeatureFlags required =
		VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT |
		VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;

	for (VkFormat format : candidates) {
		VkFormatProperties properties{};
		vkGetPhysicalDeviceFormatProperties(physical_device, format, &properties);

		if ((properties.optimalTilingFeatures & required) == required) {
			bool supports_linear =
				(properties.optimalTilingFeatures &
				 VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) ==
				VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;

			return {format, supports_linear};
		}
	}

	return {};
}

glm::mat4 compute_light_space_matrix(const graphics::SceneSettings& settings)
{
	glm::vec3 dir = glm::vec3(0.0f, 0.0f, -1.0f);

	if (glm::length(settings.light_dir) > 1e-6f) {
		dir = glm::normalize(settings.light_dir);
	}

	glm::vec3 target = glm::vec3(0.0f);

	glm::vec3 eye = target - dir * settings.shadow_distance;

	glm::vec3 up = glm::vec3(0.0f, 0.0f, 1.0f);

	if (glm::abs(glm::dot(dir, up)) > 0.99f) {
		up = glm::vec3(0.0f, 1.0f, 0.0f);
	}

	glm::mat4 view = glm::lookAt(eye, target, up);

	float w = glm::max(0.1f, settings.shadow_area.x * 0.5f);
	float h = glm::max(0.1f, settings.shadow_area.y * 0.5f);

	float near_plane = settings.shadow_near;
	float far_plane = settings.shadow_far;

	if (far_plane <= near_plane + 0.1f) {
		far_plane = near_plane + 0.1f;
	}

	glm::mat4 proj = glm::ortho(
		-w, w,
		-h, h,
		near_plane,
		far_plane
		);

	return proj * view;
}

void transition_shadow_image(
	VkCommandBuffer cmd,
	VkImage image,
	VkImageLayout old_layout,
	VkImageLayout new_layout
	) {
	VkImageMemoryBarrier barrier{};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	barrier.oldLayout = old_layout;
	barrier.newLayout = new_layout;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = image;

	barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
	barrier.subresourceRange.baseMipLevel = 0;
	barrier.subresourceRange.levelCount = 1;
	barrier.subresourceRange.baseArrayLayer = 0;
	barrier.subresourceRange.layerCount = 1;

	VkPipelineStageFlags src_stage;
	VkPipelineStageFlags dst_stage;

	if (old_layout == VK_IMAGE_LAYOUT_UNDEFINED &&
		new_layout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL) {

		barrier.srcAccessMask = 0;
		barrier.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

		src_stage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
		dst_stage =
			VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
			VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;

	} else if (old_layout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL &&
			 new_layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {

		barrier.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

		src_stage =
			VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
			VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;

		dst_stage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;

	} else if (old_layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL &&
			 new_layout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL) {

		barrier.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
		barrier.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

		src_stage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		dst_stage =
			VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
			VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;

	} else {
		barrier.srcAccessMask = 0;
		barrier.dstAccessMask = 0;

		src_stage = VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT;
		dst_stage = VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT;
	}

	vkCmdPipelineBarrier(
		cmd,
		src_stage,
		dst_stage,
		0,
		0, nullptr,
		0, nullptr,
		1, &barrier
		);
}

struct ShadowPushConstants {
	glm::mat4 light_space;
	glm::mat4 model;
};

} // anonymous namespace

bool graphics::SceneRenderer::create(Context& ctx, const RenderPass& render_pass) {
	const uint32_t image_count = uint32_t(ctx.swapchain_images.size());

	try {
		// Scene UBO buffers
		scene_uniform_buffers.resize(image_count);
		scene_uniform_buffers_memory.resize(image_count);
		for (uint32_t i = 0; i < image_count; i++) {
			create_buffer(ctx.device, ctx.physical_device, sizeof(SceneUBO),
						  VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
						  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
						  scene_uniform_buffers[i], scene_uniform_buffers_memory[i]);
		}

		// Point lights SSBO buffers
		point_light_buffers.resize(image_count);
		point_light_buffers_memory.resize(image_count);
		for (uint32_t i = 0; i < image_count; i++) {
			create_buffer(ctx.device, ctx.physical_device, sizeof(PointLight) * MAX_POINT_LIGHTS,
						  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
						  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
						  point_light_buffers[i], point_light_buffers_memory[i]);
		}

		spot_light_buffers.resize(image_count);
		spot_light_buffers_memory.resize(image_count);
		for (uint32_t i = 0; i < image_count; i++) {
			create_buffer(ctx.device, ctx.physical_device, sizeof(PointLight) * MAX_SPOT_LIGHTS,
						  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
						  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
						  spot_light_buffers[i], spot_light_buffers_memory[i]);
		}

		ShadowFormatInfo shadow_format_info = select_shadow_depth_format(ctx.physical_device);

		if (shadow_format_info.format == VK_FORMAT_UNDEFINED) {
			std::cerr << "Failed to find supported shadow depth format\n";
			return false;
		}

		shadow_format = shadow_format_info.format;

		VkImageCreateInfo shadow_image_info{};
		shadow_image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
		shadow_image_info.imageType = VK_IMAGE_TYPE_2D;
		shadow_image_info.format = shadow_format;
		shadow_image_info.extent = {
			SHADOW_MAP_WIDTH,
			SHADOW_MAP_HEIGHT,
			1
		};
		shadow_image_info.mipLevels = 1;
		shadow_image_info.arrayLayers = 1;
		shadow_image_info.samples = VK_SAMPLE_COUNT_1_BIT;
		shadow_image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
		shadow_image_info.usage =
			VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
			VK_IMAGE_USAGE_SAMPLED_BIT;
		shadow_image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		shadow_image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

		VmaAllocationCreateInfo shadow_allocation_info{};
		shadow_allocation_info.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

		if (vmaCreateImage(
				ctx.allocator,
				&shadow_image_info,
				&shadow_allocation_info,
				&shadow_image,
				&shadow_allocation,
				nullptr
				) != VK_SUCCESS) {
			std::cerr << "Failed to create shadow map image\n";
			return false;
		}

		VkImageViewCreateInfo shadow_view_info{};
		shadow_view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		shadow_view_info.image = shadow_image;
		shadow_view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
		shadow_view_info.format = shadow_format;
		shadow_view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
		shadow_view_info.subresourceRange.baseMipLevel = 0;
		shadow_view_info.subresourceRange.levelCount = 1;
		shadow_view_info.subresourceRange.baseArrayLayer = 0;
		shadow_view_info.subresourceRange.layerCount = 1;

		if (vkCreateImageView(
				ctx.device,
				&shadow_view_info,
				nullptr,
				&shadow_image_view
				) != VK_SUCCESS) {
			std::cerr << "Failed to create shadow map image view\n";
			return false;
		}

		VkSamplerCreateInfo shadow_sampler_info{};
		shadow_sampler_info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;

		shadow_sampler_info.magFilter =
			shadow_format_info.supports_linear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
		shadow_sampler_info.minFilter =
			shadow_format_info.supports_linear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;

		shadow_sampler_info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;

		shadow_sampler_info.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
		shadow_sampler_info.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
		shadow_sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;

		shadow_sampler_info.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;

		shadow_sampler_info.anisotropyEnable = VK_FALSE;
		shadow_sampler_info.maxAnisotropy = 1.0f;

		shadow_sampler_info.compareEnable = VK_TRUE;
		shadow_sampler_info.compareOp = VK_COMPARE_OP_LESS;

		shadow_sampler_info.unnormalizedCoordinates = VK_FALSE;

		shadow_sampler_info.mipLodBias = 0.0f;
		shadow_sampler_info.minLod = 0.0f;
		shadow_sampler_info.maxLod = 1.0f;

		if (vkCreateSampler(
				ctx.device,
				&shadow_sampler_info,
				nullptr,
				&shadow_sampler
				) != VK_SUCCESS) {
			std::cerr << "Failed to create shadow sampler\n";
			return false;
		}

		shadow_current_layout = VK_IMAGE_LAYOUT_UNDEFINED;

		VkDescriptorSetLayoutBinding bindings[4]{};
		bindings[0] = {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
		bindings[1] = {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,         1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}; // Point lights
		bindings[2] = {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}; // Shadow map
		bindings[3] = {3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,         1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}; // Spot lights ← НОВОЕ

		VkDescriptorSetLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
		layout_info.bindingCount = 4; // ← было 3
		layout_info.pBindings = bindings;

		if (vkCreateDescriptorSetLayout(ctx.device, &layout_info, nullptr, &scene_descriptor_set_layout) != VK_SUCCESS) {
			std::cerr << "Failed to create scene descriptor set layout!\n";
			return false;
		}

		// Scene descriptor pool
		VkDescriptorPoolSize pool_sizes[4] = {
											  {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         image_count},
											  {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,         image_count * 2}, // ×2: point + spot
											  {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, image_count},
											  };
		VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
		pool_info.poolSizeCount = 3; // 3 типа, но storage buffer count удвоен
		pool_info.pPoolSizes = pool_sizes;
		pool_info.maxSets = image_count;

		if (vkCreateDescriptorPool(ctx.device, &pool_info, nullptr, &scene_descriptor_pool) != VK_SUCCESS) {
			std::cerr << "Failed to create scene descriptor pool!\n";
			return false;
		}

		// Allocate scene descriptor sets
		std::vector<VkDescriptorSetLayout> layouts(image_count, scene_descriptor_set_layout);
		VkDescriptorSetAllocateInfo alloc_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
		alloc_info.descriptorPool = scene_descriptor_pool;
		alloc_info.descriptorSetCount = image_count;
		alloc_info.pSetLayouts = layouts.data();

		scene_descriptor_sets.resize(image_count);
		if (vkAllocateDescriptorSets(ctx.device, &alloc_info, scene_descriptor_sets.data()) != VK_SUCCESS) {
			std::cerr << "Failed to allocate scene descriptor sets!\n";
			return false;
		}

		VkDescriptorImageInfo shadow_image_descriptor_info{};
		shadow_image_descriptor_info.sampler = shadow_sampler;
		shadow_image_descriptor_info.imageView = shadow_image_view;
		shadow_image_descriptor_info.imageLayout =
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		// Update scene descriptor sets
		for (uint32_t i = 0; i < image_count; i++) {
			VkDescriptorBufferInfo ubo_info{scene_uniform_buffers[i], 0, sizeof(SceneUBO)};
			VkDescriptorBufferInfo ssbo_info{point_light_buffers[i], 0, sizeof(PointLight) * MAX_POINT_LIGHTS};

			VkWriteDescriptorSet descriptor_writes[4]{};

			descriptor_writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			descriptor_writes[0].dstSet = scene_descriptor_sets[i];
			descriptor_writes[0].dstBinding = 0;
			descriptor_writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			descriptor_writes[0].descriptorCount = 1;
			descriptor_writes[0].pBufferInfo = &ubo_info;

			descriptor_writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			descriptor_writes[1].dstSet = scene_descriptor_sets[i];
			descriptor_writes[1].dstBinding = 1;
			descriptor_writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			descriptor_writes[1].descriptorCount = 1;
			descriptor_writes[1].pBufferInfo = &ssbo_info;

			descriptor_writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			descriptor_writes[2].dstSet = scene_descriptor_sets[i];
			descriptor_writes[2].dstBinding = 2;
			descriptor_writes[2].descriptorType =
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			descriptor_writes[2].descriptorCount = 1;
			descriptor_writes[2].pImageInfo = &shadow_image_descriptor_info;

			VkDescriptorBufferInfo spot_ssbo_info{spot_light_buffers[i], 0, sizeof(SpotLight) * MAX_SPOT_LIGHTS};
			descriptor_writes[3].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			descriptor_writes[3].dstSet          = scene_descriptor_sets[i];
			descriptor_writes[3].dstBinding      = 3;
			descriptor_writes[3].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			descriptor_writes[3].descriptorCount = 1;
			descriptor_writes[3].pBufferInfo     = &spot_ssbo_info;

			vkUpdateDescriptorSets(ctx.device, 4, descriptor_writes, 0, nullptr);
		}

		// ─── Model dynamic UBO ───

		VkPhysicalDeviceProperties properties{};
		vkGetPhysicalDeviceProperties(ctx.physical_device, &properties);

		uint32_t min_offset_alignment = properties.limits.minUniformBufferOffsetAlignment;

		model_dynamic_stride = align_up(
			static_cast<uint32_t>(sizeof(ModelUBO)),
			min_offset_alignment
			);

		VkDeviceSize model_buffer_size =
			static_cast<VkDeviceSize>(model_dynamic_stride) * MAX_MODEL_SLOTS;

		create_buffer(ctx.device, ctx.physical_device, model_buffer_size,
					  VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
					  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
					  model_dynamic_buffers, model_dynamic_memory);

		if (vkMapMemory(ctx.device, model_dynamic_memory, 0,
						model_buffer_size, 0, &model_mapped_memory) != VK_SUCCESS) {
			std::cerr << "Failed to map model uniform buffer!\n";
			return false;
		}

		if (!create_texture_from_ktx2(ctx, "textures/crate.ktx2", albedo_texture)) {
			std::cerr << "Failed to create albedo texture!\n";
			return false;
		}

		// ─── Material descriptor set layout (2 bindings, ОДИН РАЗ) ───

		VkDescriptorSetLayoutBinding material_bindings[2] = {};

		material_bindings[0].binding = 0;
		material_bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
		material_bindings[0].descriptorCount = 1;
		material_bindings[0].stageFlags =
			VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
		material_bindings[0].pImmutableSamplers = nullptr;

		material_bindings[1].binding = 1;
		material_bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
		material_bindings[1].descriptorCount = 1;
		material_bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
		material_bindings[1].pImmutableSamplers = nullptr;

		VkDescriptorSetLayoutCreateInfo material_layout_info{};
		material_layout_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
		material_layout_info.bindingCount = 2;
		material_layout_info.pBindings = material_bindings;

		if (vkCreateDescriptorSetLayout(ctx.device, &material_layout_info,
										nullptr, &model_descriptor_set_layout) != VK_SUCCESS) {
			std::cerr << "Failed to create material descriptor set layout!\n";
			return false;
		}

		// ─── Material descriptor pool (2 типа, ОДИН РАЗ) ───

		VkDescriptorPoolSize material_pool_sizes[2] = {};
		material_pool_sizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
		material_pool_sizes[0].descriptorCount = 1;
		material_pool_sizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
		material_pool_sizes[1].descriptorCount = 1;

		VkDescriptorPoolCreateInfo material_pool_info{};
		material_pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
		material_pool_info.poolSizeCount = 2;
		material_pool_info.pPoolSizes = material_pool_sizes;
		material_pool_info.maxSets = 1;

		if (vkCreateDescriptorPool(ctx.device, &material_pool_info,
								   nullptr, &model_descriptor_pool) != VK_SUCCESS) {
			std::cerr << "Failed to create material descriptor pool!\n";
			return false;
		}

		VkDescriptorSetAllocateInfo material_alloc_info{};
		material_alloc_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
		material_alloc_info.descriptorPool = model_descriptor_pool;
		material_alloc_info.descriptorSetCount = 1;
		material_alloc_info.pSetLayouts = &model_descriptor_set_layout;

		if (vkAllocateDescriptorSets(ctx.device, &material_alloc_info,
									 &model_descriptor_set) != VK_SUCCESS) {
			std::cerr << "Failed to allocate material descriptor set!\n";
			return false;
		}

		VkDescriptorBufferInfo model_buffer_info{};
		model_buffer_info.buffer = model_dynamic_buffers;
		model_buffer_info.offset = 0;
		model_buffer_info.range = model_dynamic_stride;

		VkDescriptorImageInfo material_image_info{};
		material_image_info.sampler = albedo_texture.sampler;
		material_image_info.imageView = albedo_texture.image_view;
		material_image_info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		VkWriteDescriptorSet material_writes[2] = {};

		material_writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		material_writes[0].dstSet = model_descriptor_set;
		material_writes[0].dstBinding = 0;
		material_writes[0].descriptorCount = 1;
		material_writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
		material_writes[0].pBufferInfo = &model_buffer_info;

		material_writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		material_writes[1].dstSet = model_descriptor_set;
		material_writes[1].dstBinding = 1;
		material_writes[1].descriptorCount = 1;
		material_writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
		material_writes[1].pImageInfo = &material_image_info;

		vkUpdateDescriptorSets(ctx.device, 2, material_writes, 0, nullptr);

		std::vector<VkDescriptorSetLayout> set_layouts = {
			scene_descriptor_set_layout,
			model_descriptor_set_layout
		};

		pipeline_layout = create_pipeline_layout(ctx.device, set_layouts);

		graphics_pipeline = create_graphics_pipeline(
			ctx.device, render_pass.render_pass, pipeline_layout);

		shadow_pipeline_layout = create_shadow_pipeline_layout(ctx.device);
		if (shadow_pipeline_layout == VK_NULL_HANDLE) {
			std::cerr << "Failed to create shadow pipeline layout\n";
			return false;
		}

		shadow_pipeline = create_shadow_pipeline(
			ctx.device,
			shadow_pipeline_layout,
			shadow_format
			);

		if (shadow_pipeline == VK_NULL_HANDLE) {
			std::cerr << "Failed to create shadow pipeline\n";
			return false;
		}

	} catch (const std::exception& e) {
		std::cerr << e.what() << '\n';
		return false;
	}

	return true;
}

void graphics::SceneRenderer::destroy(Context& ctx) {
	vkDeviceWaitIdle(ctx.device);

	if (shadow_pipeline != VK_NULL_HANDLE) {
		vkDestroyPipeline(ctx.device, shadow_pipeline, nullptr);
		shadow_pipeline = VK_NULL_HANDLE;
	}

	if (shadow_pipeline_layout != VK_NULL_HANDLE) {
		vkDestroyPipelineLayout(ctx.device, shadow_pipeline_layout, nullptr);
		shadow_pipeline_layout = VK_NULL_HANDLE;
	}

	if (shadow_sampler != VK_NULL_HANDLE) {
		vkDestroySampler(ctx.device, shadow_sampler, nullptr);
		shadow_sampler = VK_NULL_HANDLE;
	}

	if (shadow_image_view != VK_NULL_HANDLE) {
		vkDestroyImageView(ctx.device, shadow_image_view, nullptr);
		shadow_image_view = VK_NULL_HANDLE;
	}

	if (shadow_image != VK_NULL_HANDLE) {
		vmaDestroyImage(ctx.allocator, shadow_image, shadow_allocation);
		shadow_image = VK_NULL_HANDLE;
		shadow_allocation = VK_NULL_HANDLE;
	}

	shadow_current_layout = VK_IMAGE_LAYOUT_UNDEFINED;

	destroy_texture(ctx, albedo_texture);

	vkDestroyPipeline(ctx.device, graphics_pipeline, nullptr);
	vkDestroyPipelineLayout(ctx.device, pipeline_layout, nullptr);

	if (model_mapped_memory != nullptr) {
		vkUnmapMemory(ctx.device, model_dynamic_memory);
		model_mapped_memory = nullptr;
	}

	if (model_dynamic_buffers != VK_NULL_HANDLE) {
		vkDestroyBuffer(ctx.device, model_dynamic_buffers, nullptr);
		model_dynamic_buffers = VK_NULL_HANDLE;
	}

	if (model_dynamic_memory != VK_NULL_HANDLE) {
		vkFreeMemory(ctx.device, model_dynamic_memory, nullptr);
		model_dynamic_memory = VK_NULL_HANDLE;
	}

	vkDestroyDescriptorPool(ctx.device, model_descriptor_pool, nullptr);
	vkDestroyDescriptorSetLayout(ctx.device, model_descriptor_set_layout, nullptr);

	for (size_t i = 0; i < scene_uniform_buffers.size(); i++) {
		vkDestroyBuffer(ctx.device, scene_uniform_buffers[i], nullptr);
		vkFreeMemory(ctx.device, scene_uniform_buffers_memory[i], nullptr);
	}
	for (size_t i = 0; i < point_light_buffers.size(); i++) {
		vkDestroyBuffer(ctx.device, point_light_buffers[i], nullptr);
		vkFreeMemory(ctx.device, point_light_buffers_memory[i], nullptr);
	}

	for (size_t i = 0; i < spot_light_buffers.size(); i++) {
		vkDestroyBuffer(ctx.device, spot_light_buffers[i], nullptr);
		vkFreeMemory(ctx.device, spot_light_buffers_memory[i], nullptr);
	}

	vkDestroyDescriptorPool(ctx.device, scene_descriptor_pool, nullptr);
	vkDestroyDescriptorSetLayout(ctx.device, scene_descriptor_set_layout, nullptr);
}

bool graphics::SceneRenderer::recreate(Context& ctx, const RenderPass& render_pass) {
	destroy(ctx);
	return create(ctx, render_pass);
}

void graphics::SceneRenderer::update_settings(const SceneSettings& settings) {
	current_settings = settings;
}

void graphics::SceneRenderer::update_scene_uniform_buffer(Context& ctx, uint32_t current_image) {
	SceneUBO ubo{};
	ubo.view = glm::lookAt(current_settings.camera_pos, current_settings.camera_target, glm::vec3(0.0f, 0.0f, 1.0f));
	float aspect_ratio = float(ctx.swapchain_extent.width) / float(ctx.swapchain_extent.height);
	if (current_settings.is_perspective) {
		ubo.proj = glm::perspective(glm::radians(current_settings.fov_degrees), aspect_ratio, 0.1f, 100.0f);
	} else {
		float h = current_settings.ortho_size;
		float w = h * aspect_ratio;
		ubo.proj = glm::ortho(-w, w, -h, h, 0.1f, 100.0f);
	}
	ubo.proj[1][1] *= -1.0f;
	ubo.camera_pos   = glm::vec4(current_settings.camera_pos, 1.0f);
	ubo.light_dir    = glm::vec4(glm::normalize(current_settings.light_dir), 0.0f);
	ubo.light_color  = glm::vec4(current_settings.light_color * current_settings.light_intensity, 0.0f);
	ubo.ambient      = glm::vec4(current_settings.ambient, 0.0f);
	ubo.light_counts = glm::vec4(
		float(current_settings.point_lights.size()),
		float(current_settings.spot_lights.size()),
		0.0f, 0.0f
		);

	void* data;
	vkMapMemory(ctx.device, scene_uniform_buffers_memory[current_image], 0, sizeof(ubo), 0, &data);
	memcpy(data, &ubo, sizeof(ubo));
	vkUnmapMemory(ctx.device, scene_uniform_buffers_memory[current_image]);

		   // Point lights SSBO
	void* light_data;
	vkMapMemory(ctx.device, point_light_buffers_memory[current_image], 0,
				sizeof(PointLight) * MAX_POINT_LIGHTS, 0, &light_data);
	if (!current_settings.point_lights.empty()) {
		memcpy(light_data, current_settings.point_lights.data(),
			   current_settings.point_lights.size() * sizeof(PointLight));
	}
	vkUnmapMemory(ctx.device, point_light_buffers_memory[current_image]);

		   // Spot lights SSBO
	void* spot_data;
	vkMapMemory(ctx.device, spot_light_buffers_memory[current_image], 0,
				sizeof(SpotLight) * MAX_SPOT_LIGHTS, 0, &spot_data);
	if (!current_settings.spot_lights.empty()) {
		memcpy(spot_data, current_settings.spot_lights.data(),
			   current_settings.spot_lights.size() * sizeof(SpotLight));
	}
	vkUnmapMemory(ctx.device, spot_light_buffers_memory[current_image]);
}

void graphics::SceneRenderer::update_model_uniform_buffer(uint32_t slot, const glm::mat4& model_matrix) {
	ModelUBO ubo{};
	ubo.model = model_matrix;
	ubo.albedo = glm::vec4(current_settings.albedo, 1.0f);
	ubo.spec_color = glm::vec4(current_settings.spec_color, current_settings.shininess);

	uint8_t* dst = static_cast<uint8_t*>(model_mapped_memory);
	dst += static_cast<size_t>(slot) * model_dynamic_stride;

	memcpy(dst, &ubo, sizeof(ubo));
}

void graphics::SceneRenderer::draw(Context& ctx, const RenderPass& render_pass,
								   const scene::Scene& scene, scene::MeshRegistry& mesh_registry) {
	update_scene_uniform_buffer(ctx, ctx.current_image);

	vkResetCommandBuffer(ctx.command_buffer, 0);

	VkCommandBufferBeginInfo begin_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
	begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	vkBeginCommandBuffer(ctx.command_buffer, &begin_info);

	current_light_space = compute_light_space_matrix(current_settings);

	transition_shadow_image(
		ctx.command_buffer,
		shadow_image,
		shadow_current_layout,
		VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);

	shadow_current_layout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

	VkClearValue shadow_clear{};
	shadow_clear.depthStencil.depth = 1.0f;
	shadow_clear.depthStencil.stencil = 0;

	VkRenderingAttachmentInfo shadow_depth_attachment{};
	shadow_depth_attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
	shadow_depth_attachment.imageView = shadow_image_view;
	shadow_depth_attachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
	shadow_depth_attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	shadow_depth_attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	shadow_depth_attachment.clearValue = shadow_clear;

	VkRenderingInfo shadow_rendering_info{};
	shadow_rendering_info.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
	shadow_rendering_info.renderArea.offset = {0, 0};
	shadow_rendering_info.renderArea.extent = {
		SHADOW_MAP_WIDTH,
		SHADOW_MAP_HEIGHT
	};
	shadow_rendering_info.layerCount = 1;
	shadow_rendering_info.colorAttachmentCount = 0;
	shadow_rendering_info.pColorAttachments = nullptr;
	shadow_rendering_info.pDepthAttachment = &shadow_depth_attachment;

	vkCmdBeginRendering(ctx.command_buffer, &shadow_rendering_info);

	vkCmdBindPipeline(
		ctx.command_buffer,
		VK_PIPELINE_BIND_POINT_GRAPHICS,
		shadow_pipeline
		);

	VkViewport shadow_viewport{};
	shadow_viewport.x = 0.0f;
	shadow_viewport.y = 0.0f;
	shadow_viewport.width = static_cast<float>(SHADOW_MAP_WIDTH);
	shadow_viewport.height = static_cast<float>(SHADOW_MAP_HEIGHT);
	shadow_viewport.minDepth = 0.0f;
	shadow_viewport.maxDepth = 1.0f;

	vkCmdSetViewport(ctx.command_buffer, 0, 1, &shadow_viewport);

	VkRect2D shadow_scissor{};
	shadow_scissor.offset = {0, 0};
	shadow_scissor.extent = {SHADOW_MAP_WIDTH, SHADOW_MAP_HEIGHT};

	vkCmdSetScissor(ctx.command_buffer, 0, 1, &shadow_scissor);

	vkCmdSetDepthBias(
		ctx.command_buffer,
		current_settings.depth_bias_constant,
		0.0f,
		current_settings.depth_bias_slope
		);

	for (const auto& object : scene.objects()) {
		if (!object.visible) {
			continue;
		}

		ShadowPushConstants push{};
		push.light_space = current_light_space;
		push.model = object.get_model_matrix();

		vkCmdPushConstants(
			ctx.command_buffer,
			shadow_pipeline_layout,
			VK_SHADER_STAGE_VERTEX_BIT,
			0,
			sizeof(ShadowPushConstants),
			&push
			);

		GpuMesh& mesh = mesh_registry.get(object.mesh_type);

		VkDeviceSize offsets[] = {0};

		vkCmdBindVertexBuffers(
			ctx.command_buffer,
			0,
			1,
			&mesh.vertex_buffer,
			offsets
			);

		vkCmdBindIndexBuffer(
			ctx.command_buffer,
			mesh.index_buffer,
			0,
			mesh.index_type
			);

		vkCmdDrawIndexed(
			ctx.command_buffer,
			mesh.index_count,
			1,
			0,
			0,
			0
			);
	}

	vkCmdEndRendering(ctx.command_buffer);

	transition_shadow_image(
		ctx.command_buffer,
		shadow_image,
		shadow_current_layout,
		VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
		);

	shadow_current_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;


	VkClearValue clear_values[2];
	clear_values[0].color = {{0.1f, 0.1f, 0.2f, 1.0f}};
	clear_values[1].depthStencil = {1.0f, 0};

	VkRenderPassBeginInfo render_pass_info{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
	render_pass_info.renderPass = render_pass.render_pass;
	render_pass_info.framebuffer = render_pass.framebuffers[ctx.current_image];
	render_pass_info.renderArea.extent = ctx.swapchain_extent;
	render_pass_info.clearValueCount = 2;
	render_pass_info.pClearValues = clear_values;

	vkCmdBeginRenderPass(ctx.command_buffer, &render_pass_info, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdBindPipeline(ctx.command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphics_pipeline);

	vkCmdPushConstants(
		ctx.command_buffer,
		pipeline_layout,
		VK_SHADER_STAGE_VERTEX_BIT,
		0,
		sizeof(glm::mat4),
		&current_light_space
		);

	vkCmdBindDescriptorSets(ctx.command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
							pipeline_layout, 0, 1, &scene_descriptor_sets[ctx.current_image], 0, nullptr);

	VkViewport viewport{0.0f, 0.0f, float(ctx.swapchain_extent.width), float(ctx.swapchain_extent.height), 0.0f, 1.0f};
	vkCmdSetViewport(ctx.command_buffer, 0, 1, &viewport);

	VkRect2D scissor{{0, 0}, ctx.swapchain_extent};
	vkCmdSetScissor(ctx.command_buffer, 0, 1, &scissor);

	uint32_t slot = 0;
	for (const auto& object : scene.objects()) {
		if (!object.visible || slot >= MAX_MODEL_SLOTS) continue;

		update_model_uniform_buffer(slot, object.get_model_matrix());

		uint32_t dynamic_offset = slot * model_dynamic_stride;

		vkCmdBindDescriptorSets(
			ctx.command_buffer,
			VK_PIPELINE_BIND_POINT_GRAPHICS,
			pipeline_layout,
			1,
			1,
			&model_descriptor_set,
			1,
			&dynamic_offset
			);

		GpuMesh& mesh = mesh_registry.get(object.mesh_type);

		VkDeviceSize offsets[] = {0};

		vkCmdBindVertexBuffers(
			ctx.command_buffer,
			0,
			1,
			&mesh.vertex_buffer,
			offsets
			);

		vkCmdBindIndexBuffer(
			ctx.command_buffer,
			mesh.index_buffer,
			0,
			mesh.index_type
			);

		vkCmdDrawIndexed(
			ctx.command_buffer,
			mesh.index_count,
			1,
			0,
			0,
			0
			);

		slot++;
	}

	vkCmdEndRenderPass(ctx.command_buffer);
	vkEndCommandBuffer(ctx.command_buffer);
}