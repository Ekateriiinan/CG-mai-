#pragma once
#include <cstdint>
#include <vector>

#include "source/common/vertex.hpp"

namespace graphics::scene{

enum class MeshType{
	PYRAMID,
	CUBE,
	PLANE
};

struct Mesh{
	std::vector<common::Vertex> vertices;
	std::vector<uint32_t> indices;
};

void generate_flat_normals(Mesh &mesh) noexcept;
void generate_uvs(Mesh& mesh) noexcept;

Mesh create_pyramid() noexcept;
Mesh create_cube() noexcept;
Mesh create_plane() noexcept;

Mesh create_mesh(MeshType type) noexcept;

}