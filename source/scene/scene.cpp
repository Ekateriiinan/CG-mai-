#include <glm/gtc/matrix_transform.hpp>

#include "source/scene/scene.hpp"

glm::mat4
graphics::scene::SceneObject::get_model_matrix() const
{
	glm::mat4 model(1.0f);

	model = glm::translate(model, position);

	model = glm::rotate(model, rotation.z, glm::vec3(0.0f, 0.0f, 1.0f));
	model = glm::rotate(model, rotation.y, glm::vec3(0.0f, 1.0f, 0.0f));
	model = glm::rotate(model, rotation.x, glm::vec3(1.0f, 0.0f, 0.0f));

	model = glm::scale(model, scale);

	return model;
}

graphics::scene::SceneObject &
graphics::scene::Scene::addObject(MeshType type)
{
	SceneObject obj;
	obj.id = _nextId++;
	obj.mesh_type = type;
	obj.name = std::string(std::to_string(obj.id));

	_objects.push_back(std::move(obj));
	return _objects.back();
}

void
graphics::scene::Scene::removeObject(uint32_t id)
{
	auto it = std::ranges::find_if(_objects, [&](const SceneObject &obj){
		return obj.id == id;
	});

	if(it != _objects.end())
	{
		_objects.erase(it);
	}
}

const std::vector<graphics::scene::SceneObject>
graphics::scene::Scene::objects() const
{
	return _objects;
}

std::vector<graphics::scene::SceneObject> &
graphics::scene::Scene::objects()
{
	return _objects;
}
