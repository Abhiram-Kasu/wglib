#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <wglib/three_d/Mesh.hpp>

namespace wglib::detail
{
// Matches CreateMesh/UpdateMesh: position and normal must be finite; color is unchecked.
inline auto HasFiniteMeshVertices(std::span<const MeshVertex> vertices) -> bool
{
    const auto finite = [](float component) { return std::isfinite(component); };
    return std::ranges::all_of(vertices, [&](const MeshVertex &vertex) {
        return std::ranges::all_of(vertex.position, finite) && std::ranges::all_of(vertex.normal, finite);
    });
}

inline auto IsValidMeshVertexUpdate(size_t vertex_count, size_t vertex_offset,
                                    std::span<const MeshVertex> vertices) -> bool
{
    return vertex_offset <= vertex_count && vertices.size() <= vertex_count - vertex_offset &&
           HasFiniteMeshVertices(vertices);
}
} // namespace wglib::detail
