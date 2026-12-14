#include <glm/geometric.hpp>
#include <iostream>
#include <limits>
#include <wglib/three_d/Primitives.hpp>

namespace
{
using wglib::primitives::MeshData;

auto position(const MeshData &mesh, uint32_t index) -> glm::vec3
{
    const auto &p = mesh.vertices[index].position;
    return {p[0], p[1], p[2]};
}

auto outward_winding(const MeshData &mesh) -> bool
{
    for (size_t i = 0; i < mesh.indices.size(); i += 3)
    {
        if (mesh.indices[i] >= mesh.vertices.size() || mesh.indices[i + 1] >= mesh.vertices.size() ||
            mesh.indices[i + 2] >= mesh.vertices.size())
            return false;
        const auto a = position(mesh, mesh.indices[i]);
        const auto b = position(mesh, mesh.indices[i + 1]);
        const auto c = position(mesh, mesh.indices[i + 2]);
        if (!(glm::dot(glm::cross(b - a, c - a), a + b + c) > 0.0f))
            return false;
    }
    return true;
}

auto cube_is_valid() -> bool
{
    using wglib::primitives::MakeCube;
    const glm::vec3 color{0.25f, 0.5f, 0.75f};
    const auto mesh = MakeCube(4.0f, color);
    if (mesh.vertices.size() != 24 || mesh.indices.size() != 36)
        return false;
    for (const auto &vertex : mesh.vertices)
    {
        for (const auto coordinate : vertex.position)
            if (coordinate != -2.0f && coordinate != 2.0f)
                return false;
        if (vertex.color != std::array{color.r, color.g, color.b})
            return false;
    }
    return outward_winding(mesh) && MakeCube(0.0f).vertices.empty() &&
           MakeCube(std::numeric_limits<float>::infinity()).vertices.empty();
}
} // namespace

int main()
{
    if (!cube_is_valid())
    {
        std::cerr << "Cube geometry failed validation\n";
        return 1;
    }
}
