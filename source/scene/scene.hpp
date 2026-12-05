#pragma once
#include <string>

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>

#include "source/scene/mesh.hpp"

namespace graphics::scene{

struct SceneObject{
	uint32_t id{0u};
	std::string name;
	MeshType mesh_type{MeshType::PYRAMID};

	glm::vec3 position = glm::vec3(0.0f);
	glm::vec3 rotation = glm::vec3(0.0f);
	glm::vec3 scale = glm::vec3(1.0f);

	bool visible = true;

	glm::mat4 get_model_matrix() const;
};

class Scene{
public:
	SceneObject &addObject(MeshType type);
	void removeObject(uint32_t id);

	std::vector<SceneObject> &objects();
	const std::vector<SceneObject> objects() const;

private:
	std::vector<SceneObject> _objects;
	uint32_t _nextId = 1;
};

}