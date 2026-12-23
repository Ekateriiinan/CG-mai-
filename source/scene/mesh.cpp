#include <glm/glm.hpp>
#include <glm/geometric.hpp>

#include "source/scene/mesh.hpp"

using namespace graphics::scene;

Mesh
graphics::scene::create_pyramid() noexcept
{
	return Mesh{
		.vertices = {
			{{ 0.0f,  0.8f,  0.0f}, {}, {1.0f, 1.0f}}, // 0: Вершина (белая)
			{{-0.5f, -0.5f,  0.5f}, {}, {1.0f, 0.0f}}, // 1: Передний левый
			{{ 0.5f, -0.5f,  0.5f}, {}, {0.0f, 0.0f}}, // 2: Передний правый
			{{ 0.5f, -0.5f, -0.5f}, {}, {0.0f, 1.0f}}, // 3: Задний правый
			{{-0.5f, -0.5f, -0.5f}, {}, {1.0f, 0.0f}}  // 4: Задний левый
		},
		.indices = {
			0, 2, 1,  // Передняя грань
			0, 3, 2,  // Правая грань
			0, 4, 3,  // Задняя грань
			0, 1, 4,  // Левая грань
			1, 3, 4,  // Основание, часть 1
			1, 2, 3   // Основание, часть 2
		}
	};
}

Mesh
graphics::scene::create_cube() noexcept
{
	return Mesh{
		.vertices = {
			// Нижняя грань (Y = -0.5)
			{{-0.5f, -0.5f, -0.5f}, {}, {1.0f, 1.0f}}, // 0
			{{ 0.5f, -0.5f, -0.5f}, {}, {1.0f, 0.0f}}, // 1
			{{ 0.5f, -0.5f,  0.5f}, {}, {0.0f, 0.0f}}, // 2
			{{-0.5f, -0.5f,  0.5f}, {}, {1.0f, 10.0f}}, // 3
			// Верхняя грань (Y = 0.5)
			{{-0.5f,  0.5f, -0.5f}, {}, {0.0f, 1.0f}}, // 4
			{{ 0.5f,  0.5f, -0.5f}, {}, {1.0f, 1.0f}}, // 5
			{{ 0.5f,  0.5f,  0.5f}, {}, {0.0f, 1.0f}}, // 6
			{{-0.5f,  0.5f,  0.5f}, {}, {1.0f, 1.0f}}  // 7
		},
		.indices = {
			// Передняя грань (Z = +0.5)
			3, 6, 2,
			3, 7, 6,
			// Задняя грань (Z = -0.5)
			0, 1, 5,
			0, 5, 4,
			// Правая грань (X = +0.5)
			1, 2, 6,
			1, 6, 5,
			// Левая грань (X = -0.5)
			3, 0, 4,
			3, 4, 7,
			// Верхняя грань (Y = +0.5)
			7, 5, 6,
			7, 4, 5,
			// Нижняя грань (Y = -0.5)
			0, 2, 1,
			0, 3, 2
		}
	};
}

Mesh graphics::scene::create_plane() noexcept {
	return Mesh{
		.vertices = {
			// Front face (normal +Z) - Winding CW for Vulkan
			{{-0.5f, -0.5f, 0.0f}, {0,0,1}, {0,0}}, // 0
			{{ 0.5f, -0.5f, 0.0f}, {0,0,1}, {1,0}}, // 1
			{{ 0.5f,  0.5f, 0.0f}, {0,0,1}, {1,1}}, // 2
			{{-0.5f,  0.5f, 0.0f}, {0,0,1}, {0,1}}, // 3

			// Back face (normal -Z) - Winding CW relative to -Z viewer
			{{-0.5f, -0.5f, 0.0f}, {0,0,-1}, {0,0}}, // 4
			{{ 0.5f, -0.5f, 0.0f}, {0,0,-1}, {1,0}}, // 5
			{{ 0.5f,  0.5f, 0.0f}, {0,0,-1}, {1,1}}, // 6
			{{-0.5f,  0.5f, 0.0f}, {0,0,-1}, {0,1}}, // 7
		},
		.indices = {
			// Front: CW order (0 -> 2 -> 1) and (0 -> 3 -> 2)
			0, 2, 1,   0, 3, 2,

			// Back: CW order when looking from -Z towards +Z
			// From -Z side: 4 is bottom-left, 5 is bottom-right, etc.
			// To be CW from that viewpoint: 4 -> 5 -> 6 and 4 -> 6 -> 7
			4, 5, 6,   4, 6, 7
		}
	};
}
void
graphics::scene::generate_flat_normals(Mesh &mesh) noexcept
{
	const auto &src_verts = mesh.vertices;
	const auto &src_indices = mesh.indices;

	std::vector<graphics::common::Vertex> new_vertices;
	new_vertices.reserve(src_indices.size());
	std::vector<uint32_t> new_indices;
	new_indices.reserve(src_indices.size());

	for(size_t i = 0; i < src_indices.size(); i+=3)
	{
		const graphics::common::Vertex &v0 = src_verts[src_indices[i]];
		const graphics::common::Vertex &v1 = src_verts[src_indices[i+1]];
		const graphics::common::Vertex &v2 = src_verts[src_indices[i+2]];

		glm::vec3 p0{v0.pos[0], v0.pos[1], v0.pos[2]};
		glm::vec3 p1{v1.pos[0], v1.pos[1], v1.pos[2]};
		glm::vec3 p2{v2.pos[0], v2.pos[1], v2.pos[2]};

		glm::vec3 normal = glm::normalize(glm::cross(p2-p0, p1 - p0));
		uint32_t base = static_cast<uint32_t>(new_vertices.size());

		for(const graphics::common::Vertex *src : {&v0, &v1, &v2})
		{
			graphics::common::Vertex out = *src;
			out.normal[0] = normal.x;
			out.normal[1] = normal.y;
			out.normal[2] = normal.z;
			new_vertices.push_back(out);
		}

		new_indices.push_back(base);
		new_indices.push_back(base+1);
		new_indices.push_back(base+2);
	}

	mesh.vertices = std::move(new_vertices);
	mesh.indices = std::move(new_indices);
}

Mesh
graphics::scene::create_mesh(MeshType type) noexcept
{
	Mesh mesh;
	if(type == MeshType::CUBE)
	{
		mesh = create_cube();
	}
	if(type == MeshType::PYRAMID)
	{
		mesh = create_pyramid();
	}
	if(type == MeshType::PLANE)
	{
		return create_plane();
	}
	generate_flat_normals(mesh);
	generate_uvs(mesh);

	return mesh;
}

void
graphics::scene::generate_uvs(Mesh &mesh) noexcept
{
	for (auto& v : mesh.vertices) {
		glm::vec3 n{v.normal[0], v.normal[1], v.normal[2]};
		glm::vec3 p{v.pos[0], v.pos[1], v.pos[2]};

		float ax = std::fabs(n.x);
		float ay = std::fabs(n.y);
		float az = std::fabs(n.z);

		if (az >= ax && az >= ay) {
			v.uv[0] = p.x + 0.5f;
			v.uv[1] = p.y + 0.5f;
		} else if (ay >= ax) {
			v.uv[0] = p.x + 0.5f;
			v.uv[1] = p.z + 0.5f;
		} else {
			v.uv[0] = p.y + 0.5f;
			v.uv[1] = p.z + 0.5f;
		}
	}
}