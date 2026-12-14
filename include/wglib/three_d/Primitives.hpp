#pragma once

#include <cstdint>
#include <glm/vec3.hpp>
#include <vector>
#include <wglib/three_d/Mesh.hpp>

namespace wglib::primitives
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
} // namespace wglib::primitives
