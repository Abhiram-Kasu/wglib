#include <cmath>
#include <glm/geometric.hpp>
#include <iostream>
#include <limits>
#include <wglib/three_d/Primitives.hpp>

namespace
{
using wglib::three_d::MeshData;

auto position(const MeshData &mesh, uint32_t index) -> glm::vec3
{
    const auto &p = mesh.vertices[index].position;
    return {p[0], p[1], p[2]};
}

auto normal(const MeshData &mesh, uint32_t index) -> glm::vec3
{
    const auto &n = mesh.vertices[index].normal;
    return {n[0], n[1], n[2]};
}

auto unit_normals(const MeshData &mesh) -> bool
{
    for (uint32_t i = 0; i < mesh.vertices.size(); ++i)
        if (std::abs(glm::length(normal(mesh, i)) - 1.0f) > 0.00001f)
            return false;
    return true;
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
    using wglib::three_d::MakeCube;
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
    // Each face's four vertices share the face normal, pointing outward.
    for (uint32_t face = 0; face < 6; ++face)
        for (uint32_t corner = 0; corner < 4; ++corner)
            if (normal(mesh, face * 4 + corner) != normal(mesh, face * 4) ||
                glm::dot(normal(mesh, face * 4 + corner), position(mesh, face * 4 + corner)) <= 0.0f)
                return false;
    return unit_normals(mesh) && outward_winding(mesh) && MakeCube(0.0f).vertices.empty() &&
           MakeCube(std::numeric_limits<float>::infinity()).vertices.empty();
}

auto sphere_is_valid() -> bool
{
    using wglib::three_d::MakeSphere;
    constexpr uint32_t slices = 17;
    constexpr uint32_t stacks = 9;
    constexpr float radius = 2.0f;
    const auto sphere = MakeSphere(radius, glm::vec3{0.5f}, slices, stacks);
    if (sphere.vertices.size() != 2 + slices * (stacks - 1) || sphere.indices.size() != 6 * slices * (stacks - 1))
        return false;
    for (uint32_t i = 0; i < sphere.vertices.size(); ++i)
        if (std::abs(glm::length(position(sphere, i)) - radius) > 0.00001f ||
            glm::length(normal(sphere, i) - position(sphere, i) / radius) > 0.00001f)
            return false;

    const auto minimum = MakeSphere(radius, glm::vec3{1.0f}, 3, 2);
    return minimum.vertices.size() == 5 && minimum.indices.size() == 18 && outward_winding(minimum) &&
           outward_winding(sphere) && MakeSphere(-1.0f).vertices.empty() &&
           MakeSphere(radius, glm::vec3{1.0f}, 2, stacks).vertices.empty() &&
           MakeSphere(radius, glm::vec3{1.0f}, slices, 1).vertices.empty() &&
           MakeSphere(radius, glm::vec3{1.0f}, std::numeric_limits<uint32_t>::max(), stacks).vertices.empty();
}

auto cylinder_is_valid() -> bool
{
    using wglib::three_d::MakeCylinder;
    constexpr uint32_t segments = 17;
    constexpr float radius = 2.0f;
    constexpr float height = 3.0f;
    const glm::vec3 color{0.25f, 0.5f, 0.75f};
    const auto mesh = MakeCylinder(radius, height, color, segments);
    if (mesh.vertices.size() != 4 * segments + 2 || mesh.indices.size() != 12 * segments)
        return false;
    for (const auto &vertex : mesh.vertices)
        if (vertex.color != std::array{color.r, color.g, color.b})
            return false;

    // Side rings: on the radius at both height bounds, radial normals.
    for (uint32_t i = 0; i < 2 * segments; ++i)
    {
        const auto point = position(mesh, i);
        const auto expected_y = i < segments ? height * 0.5f : -height * 0.5f;
        if (point.y != expected_y || std::abs(std::hypot(point.x, point.z) - radius) > 0.00001f ||
            glm::length(normal(mesh, i) - glm::vec3{point.x, 0.0f, point.z} / radius) > 0.00001f)
            return false;
    }
    // Caps: center plus duplicated rim, axial normals.
    const auto top_center = 2 * segments;
    const auto bottom_center = 3 * segments + 1;
    if (position(mesh, top_center) != glm::vec3{0.0f, height * 0.5f, 0.0f} ||
        normal(mesh, top_center) != glm::vec3{0.0f, 1.0f, 0.0f} ||
        position(mesh, bottom_center) != glm::vec3{0.0f, -height * 0.5f, 0.0f} ||
        normal(mesh, bottom_center) != glm::vec3{0.0f, -1.0f, 0.0f})
        return false;
    for (uint32_t i = 0; i < segments; ++i)
    {
        const auto top = position(mesh, top_center + 1 + i);
        const auto bottom = position(mesh, bottom_center + 1 + i);
        if (top.y != height * 0.5f || bottom.y != -height * 0.5f ||
            std::abs(std::hypot(top.x, top.z) - radius) > 0.00001f ||
            std::abs(std::hypot(bottom.x, bottom.z) - radius) > 0.00001f ||
            normal(mesh, top_center + 1 + i) != glm::vec3{0.0f, 1.0f, 0.0f} ||
            normal(mesh, bottom_center + 1 + i) != glm::vec3{0.0f, -1.0f, 0.0f})
            return false;
    }

    const auto minimum = MakeCylinder(radius, height, color, 3);
    constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
    constexpr auto inf = std::numeric_limits<float>::infinity();
    return minimum.vertices.size() == 14 && minimum.indices.size() == 36 && unit_normals(mesh) &&
           outward_winding(mesh) && outward_winding(minimum) && MakeCylinder(0.0f, height).vertices.empty() &&
           MakeCylinder(-radius, height).vertices.empty() && MakeCylinder(nan, height).vertices.empty() &&
           MakeCylinder(radius, 0.0f).vertices.empty() && MakeCylinder(radius, -height).vertices.empty() &&
           MakeCylinder(radius, inf).vertices.empty() && MakeCylinder(radius, height, color, 2).vertices.empty() &&
           MakeCylinder(radius, height, color, std::numeric_limits<uint32_t>::max()).vertices.empty();
}

auto plane_is_valid() -> bool
{
    using wglib::three_d::MakePlane;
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
    for (uint32_t i = 0; i < plane.vertices.size(); ++i)
        if (normal(plane, i) != glm::vec3{0.0f, 1.0f, 0.0f})
            return false;
    return MakePlane({0.0f, 1.0f}).vertices.empty() && MakePlane({1.0f, -1.0f}).vertices.empty();
}

auto triangle_is_valid() -> bool
{
    using wglib::three_d::MakeTriangle;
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
    // Zero input normals are filled with the unit face normal.
    if (!unit_normals(triangle) || normal(triangle, 0) != normal(triangle, 1) ||
        normal(triangle, 1) != normal(triangle, 2) ||
        glm::dot(normal(triangle, 0), glm::cross(position(triangle, 1) - position(triangle, 0),
                                                  position(triangle, 2) - position(triangle, 0))) <= 0.0f)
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
    if (!cylinder_is_valid())
    {
        std::cerr << "Cylinder geometry failed validation\n";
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
