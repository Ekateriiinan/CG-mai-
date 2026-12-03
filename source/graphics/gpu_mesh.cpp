#include <cstring>
#include "source/graphics/gpu_mesh.hpp"

graphics::GpuMesh
graphics::createGpuMesh(VmaAllocator allocator, const scene::Mesh &mesh)
{
	GpuMesh gpu_mesh;

	const VkDeviceSize vertex_size = sizeof(common::Vertex) * mesh.vertices.size();
	const VkDeviceSize index_size = sizeof(uint32_t) * mesh.indices.size();

	VkBufferCreateInfo vertexBufferInfo{};
	vertexBufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	vertexBufferInfo.size = vertex_size;
	vertexBufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
	vertexBufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	VmaAllocationCreateInfo vertexAllocInfo{};
	vertexAllocInfo.usage = VMA_MEMORY_USAGE_AUTO;
	vertexAllocInfo.flags =
		VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;

	vmaCreateBuffer(
		allocator,
		&vertexBufferInfo,
		&vertexAllocInfo,
		&gpu_mesh.vertex_buffer,
		&gpu_mesh.vertex_allocation,
		nullptr
	);

	void* vertexData = nullptr;
	vmaMapMemory(allocator, gpu_mesh.vertex_allocation, &vertexData);
	memcpy(vertexData, mesh.vertices.data(), vertex_size);
	vmaUnmapMemory(allocator, gpu_mesh.vertex_allocation);

	VkBufferCreateInfo indexBufferInfo{};
	indexBufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	indexBufferInfo.size = index_size;
	indexBufferInfo.usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
	indexBufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	VmaAllocationCreateInfo indexAllocInfo{};
	indexAllocInfo.usage = VMA_MEMORY_USAGE_AUTO;
	indexAllocInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;

	vmaCreateBuffer(
		allocator,
		&indexBufferInfo,
		&indexAllocInfo,
		&gpu_mesh.index_buffer,
		&gpu_mesh.index_allocation,
		nullptr
	);

	void* indexData = nullptr;
	vmaMapMemory(allocator, gpu_mesh.index_allocation, &indexData);
	memcpy(indexData, mesh.indices.data(), index_size);
	vmaUnmapMemory(allocator, gpu_mesh.index_allocation);

	gpu_mesh.index_count = static_cast<uint32_t>(mesh.indices.size());
	gpu_mesh.index_type = VK_INDEX_TYPE_UINT32;

	return gpu_mesh;
}

void graphics::destroyGpuMesh(VmaAllocator allocator, GpuMesh &gpu_mesh)
{
	if (gpu_mesh.index_buffer != nullptr)
	{
		vmaDestroyBuffer(
			allocator,
			gpu_mesh.index_buffer,
			gpu_mesh.index_allocation
		);

		gpu_mesh.index_buffer = nullptr;
		gpu_mesh.index_allocation = nullptr;
	}

	if (gpu_mesh.vertex_buffer != VK_NULL_HANDLE)
	{
		vmaDestroyBuffer(
			allocator,
			gpu_mesh.vertex_buffer,
			gpu_mesh.vertex_allocation
		);

		gpu_mesh.vertex_buffer = VK_NULL_HANDLE;
		gpu_mesh.vertex_allocation = VK_NULL_HANDLE;
	}

	gpu_mesh.index_count = 0;
}
