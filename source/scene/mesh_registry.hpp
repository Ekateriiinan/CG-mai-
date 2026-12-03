#pragma once
#include <unordered_map>

#include "source/scene/mesh.hpp"
#include "source/graphics/gpu_mesh.hpp"

namespace graphics::scene{

class MeshRegistry{
public:
	GpuMesh &get(VmaAllocator allocator, MeshType type);
	void destroyAll(VmaAllocator allocator);

private:
	std::unordered_map<MeshType, GpuMesh> _meshes;
};

}