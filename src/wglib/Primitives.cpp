#include <wglib/three_d/Primitives.hpp>

#include <array>
#include <cmath>
#include <glm/geometric.hpp>
#include <limits>
#include <numbers>

namespace wglib::three_d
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

    // Face order is +Z, -Z, -X, +X, +Y, -Y.
    constexpr std::array<std::array<float, 3>, 6> face_normals{{
        {0.0f, 0.0f, 1.0f},
        {0.0f, 0.0f, -1.0f},
        {-1.0f, 0.0f, 0.0f},
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f},
        {0.0f, -1.0f, 0.0f},
    }};

    MeshData mesh;
    mesh.vertices.reserve(24);
    mesh.indices.reserve(36);
    for (size_t face = 0; face < faces.size(); ++face)
    {
        const auto color = face_colors[face];
        const auto base = static_cast<uint32_t>(mesh.vertices.size());
        for (const auto corner : faces[face])
            mesh.vertices.push_back({corners[corner], {color.r, color.g, color.b}, face_normals[face]});
        mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    return mesh;
}

auto MakeSphere(float radius, glm::vec3 color, uint32_t slices, uint32_t stacks) -> MeshData
{
    if (!std::isfinite(radius) || radius <= 0.0f || slices < 3 || stacks < 2)
        return {};

    const uint64_t ring_vertices = static_cast<uint64_t>(slices) * (stacks - 1);
    // There are two triangles per slice between rings, and one per slice at each cap.
    if (ring_vertices > std::numeric_limits<uint32_t>::max() / 6)
        return {};

    MeshData mesh;
    if (ring_vertices + 2 > mesh.vertices.max_size() || ring_vertices * 6 > mesh.indices.max_size())
        return {};

    mesh.vertices.reserve(static_cast<size_t>(ring_vertices + 2));
    mesh.indices.reserve(static_cast<size_t>(ring_vertices * 6));
    const std::array rgb{color.r, color.g, color.b};
    mesh.vertices.push_back({{0.0f, radius, 0.0f}, rgb, {0.0f, 1.0f, 0.0f}});
    const double stack_step = std::numbers::pi / stacks;
    const double slice_step = 2.0 * std::numbers::pi / slices;
    for (uint32_t stack = 1; stack < stacks; ++stack)
    {
        const double inclination = stack * stack_step;
        const double ring_radius = radius * std::sin(inclination);
        const auto y = static_cast<float>(radius * std::cos(inclination));
        for (uint32_t slice = 0; slice < slices; ++slice)
        {
            const double longitude = slice * slice_step;
            const std::array position{static_cast<float>(ring_radius * std::cos(longitude)), y,
                                      static_cast<float>(ring_radius * std::sin(longitude))};
            // Sphere normals point straight out from the center.
            mesh.vertices.push_back(
                {position, rgb, {position[0] / radius, position[1] / radius, position[2] / radius}});
        }
    }
    const auto south_pole = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({{0.0f, -radius, 0.0f}, rgb, {0.0f, -1.0f, 0.0f}});

    const auto last_ring = south_pole - slices;
    for (uint32_t slice = 0; slice < slices; ++slice)
    {
        const auto next = (slice + 1) % slices;
        mesh.indices.insert(mesh.indices.end(), {0, 1 + next, 1 + slice});
        for (uint32_t ring = 1; ring < last_ring; ring += slices)
        {
            const auto a = ring + slice;
            const auto b = ring + next;
            mesh.indices.insert(mesh.indices.end(), {a, b, a + slices, b, b + slices, a + slices});
        }
        mesh.indices.insert(mesh.indices.end(), {south_pole, last_ring + slice, last_ring + next});
    }
    return mesh;
}

auto MakeCylinder(float radius, float height, glm::vec3 color, uint32_t radial_segments) -> MeshData
{
    const float half = height * 0.5f;
    if (!std::isfinite(radius) || radius <= 0.0f || !std::isfinite(half) || half <= 0.0f || radial_segments < 3)
        return {};
    // Side wall takes 6 indices per segment, each cap 3.
    if (radial_segments > std::numeric_limits<uint32_t>::max() / 12)
        return {};

    MeshData mesh;
    const uint64_t vertex_count = 4ULL * radial_segments + 2;
    if (vertex_count > mesh.vertices.max_size() || 12ULL * radial_segments > mesh.indices.max_size())
        return {};
    mesh.vertices.reserve(static_cast<size_t>(vertex_count));
    mesh.indices.reserve(12ULL * radial_segments);

    const std::array rgb{color.r, color.g, color.b};
    const double step = 2.0 * std::numbers::pi / radial_segments;
    const auto rim = [&](uint32_t segment, float y, std::array<float, 3> normal) {
        const double angle = segment * step;
        const auto x = static_cast<float>(radius * std::cos(angle));
        const auto z = static_cast<float>(radius * std::sin(angle));
        mesh.vertices.push_back({{x, y, z}, rgb, normal});
    };

    // Side rings first, top then bottom, with radial normals.
    for (uint32_t segment = 0; segment < radial_segments; ++segment)
    {
        const double angle = segment * step;
        rim(segment, half, {static_cast<float>(std::cos(angle)), 0.0f, static_cast<float>(std::sin(angle))});
    }
    for (uint32_t segment = 0; segment < radial_segments; ++segment)
    {
        const double angle = segment * step;
        rim(segment, -half, {static_cast<float>(std::cos(angle)), 0.0f, static_cast<float>(std::sin(angle))});
    }
    // Cap rims are duplicated so caps shade flat against the smooth side.
    const auto top_center = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({{0.0f, half, 0.0f}, rgb, {0.0f, 1.0f, 0.0f}});
    for (uint32_t segment = 0; segment < radial_segments; ++segment)
        rim(segment, half, {0.0f, 1.0f, 0.0f});
    const auto bottom_center = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({{0.0f, -half, 0.0f}, rgb, {0.0f, -1.0f, 0.0f}});
    for (uint32_t segment = 0; segment < radial_segments; ++segment)
        rim(segment, -half, {0.0f, -1.0f, 0.0f});

    for (uint32_t segment = 0; segment < radial_segments; ++segment)
    {
        const auto next = (segment + 1) % radial_segments;
        mesh.indices.insert(mesh.indices.end(),
                            {segment, next, radial_segments + segment, next, radial_segments + next,
                             radial_segments + segment});
        mesh.indices.insert(mesh.indices.end(), {top_center, top_center + 1 + next, top_center + 1 + segment});
        mesh.indices.insert(mesh.indices.end(),
                            {bottom_center, bottom_center + 1 + segment, bottom_center + 1 + next});
    }
    return mesh;
}

auto MakePlane(glm::vec2 size, glm::vec3 color) -> MeshData
{
    const auto half = size * 0.5f;
    if (!std::isfinite(half.x) || !std::isfinite(half.y) || half.x <= 0.0f || half.y <= 0.0f)
        return {};

    const std::array rgb{color.r, color.g, color.b};
    constexpr std::array up{0.0f, 1.0f, 0.0f};
    return {
        {{{-half.x, 0.0f, half.y}, rgb, up},
         {{half.x, 0.0f, half.y}, rgb, up},
         {{half.x, 0.0f, -half.y}, rgb, up},
         {{-half.x, 0.0f, -half.y}, rgb, up}},
        {0, 1, 2, 0, 2, 3},
    };
}

auto MakeTriangle(const std::array<MeshVertex, 3> &vertices) -> MeshData
{
    const auto position = [](const MeshVertex &vertex) -> glm::dvec3 {
        return {vertex.position[0], vertex.position[1], vertex.position[2]};
    };
    const auto a = position(vertices[0]);
    const auto normal = glm::cross(position(vertices[1]) - a, position(vertices[2]) - a);
    const auto area_squared = glm::dot(normal, normal);
    if (!std::isfinite(area_squared) || area_squared <= 0.0)
        return {};

    // Keep supplied normals; fill zero ones with the flat face normal.
    const auto face_normal = glm::vec3{normal / std::sqrt(area_squared)};
    MeshData mesh{{vertices.begin(), vertices.end()}, {0, 1, 2}};
    for (auto &vertex : mesh.vertices)
        if (vertex.normal == std::array<float, 3>{})
            vertex.normal = {face_normal.x, face_normal.y, face_normal.z};
    return mesh;
}

auto MakeTriangle(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 color) -> MeshData
{
    const std::array rgb{color.r, color.g, color.b};
    const std::array<MeshVertex, 3> vertices{{
        {{a.x, a.y, a.z}, rgb},
        {{b.x, b.y, b.z}, rgb},
        {{c.x, c.y, c.z}, rgb},
    }};
    return MakeTriangle(vertices);
}
} // namespace wglib::three_d
