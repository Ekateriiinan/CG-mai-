#include "source/scene/mesh_registry.hpp"

graphics::GpuMesh &
graphics::scene::MeshRegistry::get(VmaAllocator allocator, MeshType type)
{
	auto it = _meshes.find(type);
	if(it != _meshes.end())
	{
		return it->second;
	}

	_meshes[type] = createGpuMesh(allocator, create_mesh(type));
	return _meshes[type];
}

void
graphics::scene::MeshRegistry::destroyAll(VmaAllocator allocator)
{
	for(auto it = _meshes.begin(); it != _meshes.end(); ++it)
	{
		graphics::destroyGpuMesh(allocator, it->second);
	}
}
