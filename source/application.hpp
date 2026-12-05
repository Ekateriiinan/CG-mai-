#pragma once
#include "source/graphics_internal.hpp"

#include "source/scene/scene.hpp"
#include "source/scene/mesh_registry.hpp"

struct GLFWwindow;

namespace application {

bool initialize(GLFWwindow* window);
void shutdown();

void update(double time);
void render(const graphics::internal::FrameData& fd);

graphics::scene::Scene &get_scene() noexcept;
graphics::scene::MeshRegistry &get_mesh_registry() noexcept;

} // namespace application