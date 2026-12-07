#include <cstring>
#include "source/graphics/gpu_mesh.hpp"

graphics::GpuMesh
graphics::create_gpu_mesh(VmaAllocator allocator, const scene::Mesh &mesh)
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

void graphics::destroy_gpu_mesh(VmaAllocator allocator, GpuMesh &gpu_mesh)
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

graphics::GpuMesh
graphics::create_gpu_mesh_device_local(VmaAllocator allocator, VkCommandBuffer command_buffer, const scene::Mesh &mesh, GpuMeshStaging &staging)
{
	GpuMesh gpu_mesh;

	const VkDeviceSize vertex_size =
		sizeof(common::Vertex) * mesh.vertices.size();

	const VkDeviceSize index_size =
		sizeof(uint32_t) * mesh.indices.size();

		   // -------------------------
		   // Staging vertex buffer
		   // -------------------------
	VkBufferCreateInfo vertex_staging_info{};
	vertex_staging_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	vertex_staging_info.size = vertex_size;
	vertex_staging_info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;

	VmaAllocationCreateInfo vertex_staging_alloc{};
	vertex_staging_alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
	vertex_staging_alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;

	vmaCreateBuffer(
		allocator,
		&vertex_staging_info,
		&vertex_staging_alloc,
		&staging.vertex_staging,
		&staging.vertex_staging_allocation,
		nullptr
		);

	void* vertex_data = nullptr;
	vmaMapMemory(allocator, staging.vertex_staging_allocation, &vertex_data);
	memcpy(vertex_data, mesh.vertices.data(), vertex_size);
	vmaUnmapMemory(allocator, staging.vertex_staging_allocation);

		   // -------------------------
		   // GPU vertex buffer
		   // -------------------------
	VkBufferCreateInfo vertex_gpu_info{};
	vertex_gpu_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	vertex_gpu_info.size = vertex_size;
	vertex_gpu_info.usage =
		VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
		VK_BUFFER_USAGE_TRANSFER_DST_BIT;

	VmaAllocationCreateInfo vertex_gpu_alloc{};
	vertex_gpu_alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

	vmaCreateBuffer(
		allocator,
		&vertex_gpu_info,
		&vertex_gpu_alloc,
		&gpu_mesh.vertex_buffer,
		&gpu_mesh.vertex_allocation,
		nullptr
		);

		   // -------------------------
		   // Staging index buffer
		   // -------------------------
	VkBufferCreateInfo index_staging_info{};
	index_staging_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	index_staging_info.size = index_size;
	index_staging_info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;

	VmaAllocationCreateInfo index_staging_alloc{};
	index_staging_alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
	index_staging_alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;

	vmaCreateBuffer(
		allocator,
		&index_staging_info,
		&index_staging_alloc,
		&staging.index_staging,
		&staging.index_staging_allocation,
		nullptr
		);

	void* index_data = nullptr;
	vmaMapMemory(allocator, staging.index_staging_allocation, &index_data);
	memcpy(index_data, mesh.indices.data(), index_size);
	vmaUnmapMemory(allocator, staging.index_staging_allocation);

		   // -------------------------
		   // GPU index buffer
		   // -------------------------
	VkBufferCreateInfo index_gpu_info{};
	index_gpu_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	index_gpu_info.size = index_size;
	index_gpu_info.usage =
		VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
		VK_BUFFER_USAGE_TRANSFER_DST_BIT;

	VmaAllocationCreateInfo index_gpu_alloc{};
	index_gpu_alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

	vmaCreateBuffer(
		allocator,
		&index_gpu_info,
		&index_gpu_alloc,
		&gpu_mesh.index_buffer,
		&gpu_mesh.index_allocation,
		nullptr
		);

		   // -------------------------
		   // Copy commands
		   // -------------------------
	VkBufferCopy vertex_copy{};
	vertex_copy.size = vertex_size;

	vkCmdCopyBuffer(
		command_buffer,
		staging.vertex_staging,
		gpu_mesh.vertex_buffer,
		1,
		&vertex_copy
		);

	VkBufferCopy index_copy{};
	index_copy.size = index_size;

	vkCmdCopyBuffer(
		command_buffer,
		staging.index_staging,
		gpu_mesh.index_buffer,
		1,
		&index_copy
		);

	gpu_mesh.index_count = static_cast<uint32_t>(mesh.indices.size());
	gpu_mesh.index_type = VK_INDEX_TYPE_UINT32;

	return gpu_mesh;
}

void
graphics::destroy_gpu_mesh_staging(VmaAllocator allocator, GpuMeshStaging &staging)
{
	if (staging.vertex_staging != VK_NULL_HANDLE) {
		vmaDestroyBuffer(
			allocator,
			staging.vertex_staging,
			staging.vertex_staging_allocation
			);
		staging.vertex_staging = VK_NULL_HANDLE;
		staging.vertex_staging_allocation = VK_NULL_HANDLE;
	}

	if (staging.index_staging != VK_NULL_HANDLE) {
		vmaDestroyBuffer(
			allocator,
			staging.index_staging,
			staging.index_staging_allocation
			);
		staging.index_staging = VK_NULL_HANDLE;
		staging.index_staging_allocation = VK_NULL_HANDLE;
	}
}
