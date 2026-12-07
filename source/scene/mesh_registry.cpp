#include <stdexcept>

#include "source/graphics/context.hpp"
#include "source/scene/mesh_registry.hpp"

graphics::GpuMesh &
graphics::scene::MeshRegistry::get(MeshType type)
{
	auto it = _meshes.find(type);

	if (it == _meshes.end()) {
		throw std::runtime_error("Mesh was not preloaded");
	}

	return it->second;
}

void
graphics::scene::MeshRegistry::preload(Context &ctx, MeshType type)
{
	Mesh cpu_mesh = create_mesh(type);

	VkCommandBuffer cmd = graphics::begin_single_time_commands(ctx);

	GpuMeshStaging staging{};

	GpuMesh gpu_mesh = create_gpu_mesh_device_local(
		ctx.allocator,
		cmd,
		cpu_mesh,
		staging
		);

	graphics::end_single_time_commands(ctx, cmd);

	destroy_gpu_mesh_staging(ctx.allocator, staging);

	_meshes[type] = gpu_mesh;
}

void
graphics::scene::MeshRegistry::destroy_all(VmaAllocator allocator)
{
	for(auto it = _meshes.begin(); it != _meshes.end(); ++it)
	{
		graphics::destroy_gpu_mesh(allocator, it->second);
	}
}
