#include <cmath>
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

auto sphere_is_valid() -> bool
{
    using wglib::primitives::MakeSphere;
    constexpr uint32_t slices = 17;
    constexpr uint32_t stacks = 9;
    constexpr float radius = 2.0f;
    const auto sphere = MakeSphere(radius, glm::vec3{0.5f}, slices, stacks);
    if (sphere.vertices.size() != 2 + slices * (stacks - 1) || sphere.indices.size() != 6 * slices * (stacks - 1))
        return false;
    for (uint32_t i = 0; i < sphere.vertices.size(); ++i)
        if (std::abs(glm::length(position(sphere, i)) - radius) > 0.00001f)
            return false;

    const auto minimum = MakeSphere(radius, glm::vec3{1.0f}, 3, 2);
    return minimum.vertices.size() == 5 && minimum.indices.size() == 18 && outward_winding(minimum) &&
           outward_winding(sphere) && MakeSphere(-1.0f).vertices.empty() &&
           MakeSphere(radius, glm::vec3{1.0f}, 2, stacks).vertices.empty() &&
           MakeSphere(radius, glm::vec3{1.0f}, slices, 1).vertices.empty() &&
           MakeSphere(radius, glm::vec3{1.0f}, std::numeric_limits<uint32_t>::max(), stacks).vertices.empty();
}

auto plane_is_valid() -> bool
{
    using wglib::primitives::MakePlane;
    const auto plane = MakePlane({6.0f, 4.0f});
    if (plane.vertices.size() != 4 || plane.indices != std::vector<uint32_t>{0, 1, 2, 0, 2, 3})
        return false;
    for (uint32_t i = 0; i < plane.vertices.size(); ++i)
    {
        const auto point = position(plane, i);
        if (std::abs(point.x) != 3.0f || point.y != 0.0f || std::abs(point.z) != 2.0f)
            return false;
    }
    for (size_t i = 0; i < plane.indices.size(); i += 3)
    {
        const auto a = position(plane, plane.indices[i]);
        const auto b = position(plane, plane.indices[i + 1]);
        const auto c = position(plane, plane.indices[i + 2]);
        if (glm::cross(b - a, c - a).y <= 0.0f)
            return false;
    }
    return MakePlane({0.0f, 1.0f}).vertices.empty() && MakePlane({1.0f, -1.0f}).vertices.empty();
}

auto triangle_is_valid() -> bool
{
    using wglib::primitives::MakeTriangle;
    const std::array<wglib::MeshVertex, 3> vertices{{
        {{0.0f, 0.0f, 2.0f}, {1.0f, 0.0f, 0.0f}},
        {{1.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}},
        {{0.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}},
    }};
    const auto triangle = MakeTriangle(vertices);
    if (triangle.vertices.size() != vertices.size() || triangle.indices != std::vector<uint32_t>{0, 1, 2})
        return false;
    for (size_t i = 0; i < vertices.size(); ++i)
        if (triangle.vertices[i].position != vertices[i].position || triangle.vertices[i].color != vertices[i].color)
            return false;

    constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
    return MakeTriangle({0, 0, 0}, {1, 0, 0}, {0, 1, 0}).vertices.size() == 3 &&
           MakeTriangle({0, 0, 0}, {1, 0, 0}, {2, 0, 0}).vertices.empty() &&
           MakeTriangle({0, 0, 0}, {1, 0, 0}, {nan, 1, 0}).vertices.empty();
}
} // namespace

int main()
{
    if (!cube_is_valid())
    {
        std::cerr << "Cube geometry failed validation\n";
        return 1;
    }
    if (!sphere_is_valid())
    {
        std::cerr << "Sphere geometry failed validation\n";
        return 1;
    }
    if (!plane_is_valid())
    {
        std::cerr << "Plane geometry failed validation\n";
        return 1;
    }
    if (!triangle_is_valid())
    {
        std::cerr << "Triangle geometry failed validation\n";
        return 1;
    }
}
