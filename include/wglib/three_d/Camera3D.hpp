#pragma once

#include <glm/vec3.hpp>

namespace wglib
{
struct Camera3D
{
    glm::vec3 eye{0.0f, 0.0f, 5.0f};
    glm::vec3 target{0.0f};
    glm::vec3 up{0.0f, 1.0f, 0.0f};
    float fov_y = 1.04719755f; // Radians
    float near_plane = 0.1f;
    float far_plane = 100.0f;
};
} // namespace wglib
