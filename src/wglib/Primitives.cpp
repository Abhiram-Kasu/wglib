#include <wglib/three_d/Primitives.hpp>

#include <array>
#include <cmath>

namespace wglib::primitives
{
auto MakeCube(float size, glm::vec3 color) -> MeshData
{
    std::array<glm::vec3, 6> face_colors;
    face_colors.fill(color);
    return MakeCube(size, face_colors);
}

auto MakeCube(float size, const std::array<glm::vec3, 6> &face_colors) -> MeshData
{
    const float half = size * 0.5f;
    if (!std::isfinite(half) || half <= 0.0f)
        return {};

    const std::array<std::array<float, 3>, 8> corners{{
        {-half, -half, -half},
        {half, -half, -half},
        {half, half, -half},
        {-half, half, -half},
        {-half, -half, half},
        {half, -half, half},
        {half, half, half},
        {-half, half, half},
    }};
    constexpr std::array<std::array<uint32_t, 4>, 6> faces{{
        {4, 5, 6, 7},
        {1, 0, 3, 2},
        {0, 4, 7, 3},
        {5, 1, 2, 6},
        {7, 6, 2, 3},
        {0, 1, 5, 4},
    }};

    MeshData mesh;
    mesh.vertices.reserve(24);
    mesh.indices.reserve(36);
    for (size_t face = 0; face < faces.size(); ++face)
    {
        const auto color = face_colors[face];
        const auto base = static_cast<uint32_t>(mesh.vertices.size());
        for (const auto corner : faces[face])
            mesh.vertices.push_back({corners[corner], {color.r, color.g, color.b}});
        mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    return mesh;
}
} // namespace wglib::primitives
