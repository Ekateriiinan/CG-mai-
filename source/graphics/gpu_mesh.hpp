#pragma once

#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>

#include "source/scene/mesh.hpp"

namespace graphics{

struct GpuMesh{
	VkBuffer vertex_buffer = nullptr;
	VmaAllocation vertex_allocation = nullptr;

	VkBuffer index_buffer = nullptr;
	VmaAllocation index_allocation = nullptr;

	uint32_t index_count = 0u;
	VkIndexType index_type = VK_INDEX_TYPE_UINT32;
};

GpuMesh createGpuMesh(VmaAllocator allocator, const scene::Mesh& mesh);

void destroyGpuMesh(VmaAllocator allocator, GpuMesh& gpu_mesh);

}