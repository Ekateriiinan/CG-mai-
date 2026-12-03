#pragma once
#include <cstdint>
#include <vector>

#include "source/common/vertex.hpp"

namespace graphics::scene{

enum class MeshType{
	PYRAMID,
	CUBE
};

struct Mesh{
	std::vector<common::Vertex> vertices;
	std::vector<uint32_t> indices;
};

Mesh createPyramid() noexcept;
Mesh createCube() noexcept;

Mesh createMesh(MeshType type) noexcept;

}