#pragma once
#include <unordered_map>

#include "source/scene/mesh.hpp"
#include "source/graphics/gpu_mesh.hpp"

namespace graphics {
struct Context;
}

namespace graphics::scene{

class MeshRegistry{
public:
	void preload(graphics::Context &ctx, MeshType type);
	GpuMesh &get(MeshType type);
	void destroy_all(VmaAllocator allocator);

private:
	std::unordered_map<MeshType, GpuMesh> _meshes;
};

}