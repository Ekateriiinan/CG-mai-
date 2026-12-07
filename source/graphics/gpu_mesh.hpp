#pragma once

#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>

#include "source/scene/mesh.hpp"

namespace graphics{

struct GpuMeshStaging {
	VkBuffer vertex_staging = VK_NULL_HANDLE;
	VmaAllocation vertex_staging_allocation = VK_NULL_HANDLE;

	VkBuffer index_staging = VK_NULL_HANDLE;
	VmaAllocation index_staging_allocation = VK_NULL_HANDLE;
};

struct GpuMesh{
	VkBuffer vertex_buffer = nullptr;
	VmaAllocation vertex_allocation = nullptr;

	VkBuffer index_buffer = nullptr;
	VmaAllocation index_allocation = nullptr;

	uint32_t index_count = 0u;
	VkIndexType index_type = VK_INDEX_TYPE_UINT32;
};

GpuMesh create_gpu_mesh_device_local(
	VmaAllocator allocator,
	VkCommandBuffer command_buffer,
	const scene::Mesh& mesh,
	GpuMeshStaging& staging
);

void destroy_gpu_mesh_staging(
	VmaAllocator allocator,
	GpuMeshStaging& staging
	);


GpuMesh create_gpu_mesh(VmaAllocator allocator, const scene::Mesh& mesh);

void destroy_gpu_mesh(VmaAllocator allocator, GpuMesh& gpu_mesh);

}