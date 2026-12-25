#pragma once

#include <array>
#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <vector>
#include <wglib/three_d/Mesh.hpp>

namespace wglib::three_d
{
// CPU-side triangle-list data. Upload it once with Engine::CreateMesh.
struct MeshData
{
    std::vector<MeshVertex> vertices;
    std::vector<uint32_t> indices;
};

// Cubes are centered at the origin. Invalid sizes return empty geometry.
[[nodiscard]] auto MakeCube(float size = 1.0f, glm::vec3 color = glm::vec3{1.0f}) -> MeshData;
// Face order is +Z, -Z, -X, +X, +Y, -Y.
[[nodiscard]] auto MakeCube(float size, const std::array<glm::vec3, 6> &face_colors) -> MeshData;

// Spheres are centered at the origin with poles on Y.
// Slices run around the equator. Stacks run from pole to pole.
[[nodiscard]] auto MakeSphere(float radius = 0.5f, glm::vec3 color = glm::vec3{1.0f}, uint32_t slices = 32,
                              uint32_t stacks = 16) -> MeshData;

// Capped cylinders are centered at the origin with the axis on Y.
// Invalid sizes or fewer than 3 radial segments return empty geometry.
[[nodiscard]] auto MakeCylinder(float radius = 0.5f, float height = 1.0f, glm::vec3 color = glm::vec3{1.0f},
                                uint32_t radial_segments = 32) -> MeshData;

// A rectangle centered at the origin in XZ. Its front face points toward +Y.
[[nodiscard]] auto MakePlane(glm::vec2 size = glm::vec2{1.0f}, glm::vec3 color = glm::vec3{1.0f}) -> MeshData;

// Vertex order determines which side faces the viewer. Degenerate positions return empty geometry.
[[nodiscard]] auto MakeTriangle(const std::array<MeshVertex, 3> &vertices) -> MeshData;
[[nodiscard]] auto MakeTriangle(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 color = glm::vec3{1.0f}) -> MeshData;
} // namespace wglib::three_d
