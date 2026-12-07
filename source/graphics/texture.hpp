#pragma once

#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>
#include <string>

namespace graphics{

    struct Context;

    struct Texture{
        VkImage image = nullptr;
        VmaAllocation allocation = nullptr;
        VkImageView image_view = nullptr;
        VkSampler sampler = nullptr;

        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t mip_levels = 1;
		VkFormat format;
	};

    bool create_texture_from_ktx2(Context &ctx, const std::string& path, Texture &texture);
    void destroy_texture(Context &ctx, Texture &texture);
}
