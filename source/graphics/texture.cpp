#include "source/graphics/texture.hpp"
#include "source/graphics/context.hpp"

#include <ktx.h>
#include <ktxvulkan.h>
#include <iostream>
#include <cstring>

namespace {

void transition_image_layout(
	VkCommandBuffer cmd,
	VkImage image,
	VkImageLayout old_layout,
	VkImageLayout new_layout,
	uint32_t mip_levels
	) {
	VkImageMemoryBarrier barrier{};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	barrier.oldLayout = old_layout;
	barrier.newLayout = new_layout;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = image;
	barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	barrier.subresourceRange.baseMipLevel = 0;
	barrier.subresourceRange.levelCount = mip_levels;
	barrier.subresourceRange.baseArrayLayer = 0;
	barrier.subresourceRange.layerCount = 1;

	VkPipelineStageFlags src_stage;
	VkPipelineStageFlags dst_stage;

	if (old_layout == VK_IMAGE_LAYOUT_UNDEFINED &&
		new_layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
		barrier.srcAccessMask = 0;
		barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		src_stage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
		dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
	} else if (old_layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
			 new_layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
		barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		src_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
		dst_stage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
	} else {
		barrier.srcAccessMask = 0;
		barrier.dstAccessMask = 0;
		src_stage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
		dst_stage = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
	}

	vkCmdPipelineBarrier(
		cmd, src_stage, dst_stage, 0,
		0, nullptr, 0, nullptr, 1, &barrier
		);
}
}

bool
graphics::create_texture_from_ktx2(Context& ctx, const std::string& path, Texture& texture)
{
	ktxTexture2 *ktx_texture = nullptr;
	KTX_error_code err = ktxTexture2_CreateFromNamedFile(
        path.c_str(),
        KTX_TEXTURE_CREATE_LOAD_IMAGE_DATA_BIT,
        &ktx_texture
    );

    if (err != KTX_SUCCESS) {
        std::cerr << "Failed to load KTX2 texture: " << path
                  << " (" << ktxErrorString(err) << ")\n";
        return false;
    }

	// Если KTX2 содержит BasisU/UASTC, его нужно транскодировать
	if (ktxTexture2_NeedsTranscoding(ktx_texture)) {
		// Для теста безопаснее всего распаковать в обычный RGBA8
		KTX_error_code transcode_err =
			ktxTexture2_TranscodeBasis(ktx_texture, KTX_TTF_RGBA32, 0);

		if (transcode_err != KTX_SUCCESS) {
			std::cerr << "Failed to transcode KTX2 texture: "
					  << ktxErrorString(transcode_err) << "\n";
			ktxTexture_Destroy(ktxTexture(ktx_texture));
			return false;
		}
	}

    texture.width = ktx_texture->baseWidth;
    texture.height = ktx_texture->baseHeight;
    texture.mip_levels = ktx_texture->numLevels;
	texture.format = static_cast<VkFormat>(ktx_texture->vkFormat);

	if (texture.width == 0 || texture.height == 0 || texture.mip_levels == 0 ||
		texture.format == VK_FORMAT_UNDEFINED) {
		std::cerr << "Invalid KTX2 texture parameters\n";
		ktxTexture_Destroy(ktxTexture(ktx_texture));
		return false;
	}

	ktx_size_t data_size = ktxTexture_GetDataSize(ktxTexture(ktx_texture));

    // 5. Staging buffer в host-visible памяти
    VkBufferCreateInfo staging_info{};
    staging_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    staging_info.size = data_size;
    staging_info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;

    VmaAllocationCreateInfo staging_alloc{};
    staging_alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
    staging_alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;

    VkBuffer staging_buffer;
    VmaAllocation staging_allocation;
	if (vmaCreateBuffer(ctx.allocator, &staging_info, &staging_alloc,
						&staging_buffer, &staging_allocation, nullptr) != VK_SUCCESS) {
		std::cerr << "Failed to create staging buffer\n";
		ktxTexture_Destroy(ktxTexture(ktx_texture));
		return false;
	}

    void* mapped = nullptr;
	if (vmaMapMemory(ctx.allocator, staging_allocation, &mapped) != VK_SUCCESS) {
		std::cerr << "Failed to map staging buffer\n";
		vmaDestroyBuffer(ctx.allocator, staging_buffer, staging_allocation);
		ktxTexture_Destroy(ktxTexture(ktx_texture));
		return false;
	}
	memcpy(mapped, ktxTexture_GetData(ktxTexture(ktx_texture)), data_size);
    vmaUnmapMemory(ctx.allocator, staging_allocation);

    VkImageCreateInfo image_info{};
    image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image_info.imageType = VK_IMAGE_TYPE_2D;
    image_info.format = texture.format;
    image_info.extent = { texture.width, texture.height, 1 };
    image_info.mipLevels = texture.mip_levels;
    image_info.arrayLayers = 1;
    image_info.samples = VK_SAMPLE_COUNT_1_BIT;
    image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
    image_info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VmaAllocationCreateInfo image_alloc{};
    image_alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

	if (vmaCreateImage(ctx.allocator, &image_info, &image_alloc,
					   &texture.image, &texture.allocation, nullptr) != VK_SUCCESS) {
		std::cerr << "Failed to create texture image\n";
		return false;
	}

    VkCommandBuffer cmd = begin_single_time_commands(ctx);
    transition_image_layout(cmd, texture.image,
        VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        texture.mip_levels);
    
    for (uint32_t level = 0; level < texture.mip_levels; ++level) {
        uint32_t mip_width  = std::max(1u, texture.width  >> level);
        uint32_t mip_height = std::max(1u, texture.height >> level);

        ktx_size_t offset = 0;
		ktxTexture_GetImageOffset(ktxTexture(ktx_texture),
                                  level, 0, 0, &offset);

        VkBufferImageCopy region{};
        region.bufferOffset = offset;
        region.bufferRowLength = 0;    // tightly packed
        region.bufferImageHeight = 0;
        region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.imageSubresource.mipLevel = level;
        region.imageSubresource.baseArrayLayer = 0;
        region.imageSubresource.layerCount = 1;
        region.imageOffset = {0, 0, 0};
        region.imageExtent = { mip_width, mip_height, 1 };

        vkCmdCopyBufferToImage(
            cmd, staging_buffer, texture.image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1, &region
        );
    }

	transition_image_layout(cmd, texture.image,
							VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
							VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
							texture.mip_levels);

	end_single_time_commands(ctx, cmd);

	vmaDestroyBuffer(ctx.allocator, staging_buffer, staging_allocation);

	VkImageViewCreateInfo view_info{};
	view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	view_info.image = texture.image;
	view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
	view_info.format = texture.format;
	view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	view_info.subresourceRange.baseMipLevel = 0;
	view_info.subresourceRange.levelCount = texture.mip_levels;
	view_info.subresourceRange.baseArrayLayer = 0;
	view_info.subresourceRange.layerCount = 1;

	if (vkCreateImageView(ctx.device, &view_info, nullptr, &texture.image_view) != VK_SUCCESS) {
		std::cerr << "Failed to create texture image view\n";
		return false;
	}

		   // 10. Создаём Sampler с mipmaps
	VkSamplerCreateInfo sampler_info{};
	sampler_info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	sampler_info.magFilter = VK_FILTER_LINEAR;
	sampler_info.minFilter = VK_FILTER_LINEAR;
	sampler_info.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
	sampler_info.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
	sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
	sampler_info.anisotropyEnable = VK_FALSE;
	sampler_info.maxAnisotropy = 1.0f;
	sampler_info.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
	sampler_info.unnormalizedCoordinates = VK_FALSE;
	sampler_info.compareEnable = VK_FALSE;
	sampler_info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
	sampler_info.mipLodBias = 0.0f;
	sampler_info.minLod = 0.0f;
	sampler_info.maxLod = static_cast<float>(texture.mip_levels);

	if (vkCreateSampler(ctx.device, &sampler_info, nullptr, &texture.sampler) != VK_SUCCESS) {
		std::cerr << "Failed to create texture sampler\n";
		return false;
	}
		   // 11. KTX-данные больше не нужны
	ktxTexture_Destroy(ktxTexture(ktx_texture));

	VkFormatProperties format_props{};
	vkGetPhysicalDeviceFormatProperties(ctx.physical_device, texture.format, &format_props);

	const VkFormatFeatureFlags required_features =
		VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
		VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;

	const bool format_ok =
		(format_props.optimalTilingFeatures & required_features) == required_features;

	std::cerr << "vkFormat=" << texture.format
			  << ", sampled_linear_support=" << format_ok
			  << "\n";

	if (!format_ok) {
		std::cerr << "Texture format is not supported for sampled linear filtering!\n";
		ktxTexture_Destroy(ktxTexture(ktx_texture));
		return false;
	}

	return true;
}

void
graphics::destroy_texture(Context &ctx, Texture &texture)
{
	if (texture.sampler != VK_NULL_HANDLE) {
		vkDestroySampler(ctx.device, texture.sampler, nullptr);
		texture.sampler = VK_NULL_HANDLE;
	}
	if (texture.image_view != VK_NULL_HANDLE) {
		vkDestroyImageView(ctx.device, texture.image_view, nullptr);
		texture.image_view = VK_NULL_HANDLE;
	}
	if (texture.image != VK_NULL_HANDLE) {
		vmaDestroyImage(ctx.allocator, texture.image, texture.allocation);
		texture.image = VK_NULL_HANDLE;
		texture.allocation = VK_NULL_HANDLE;
	}
}
