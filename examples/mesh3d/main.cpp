#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <glm/ext/matrix_transform.hpp>
#include <numbers>
#include <wglib/CoreEngine.hpp>

int main()
{
    wglib::Engine engine({800, 600}, "wglib 3D pyramid");

    // Base normals lean outward; the apex points up. The shader normalizes.
    constexpr std::array<wglib::MeshVertex, 5> vertices{{
        {{-0.7f, -0.55f, -0.7f}, {0.12f, 0.5f, 1.0f}, {-0.6f, 0.5f, -0.6f}},
        {{0.7f, -0.55f, -0.7f}, {0.7f, 0.25f, 0.9f}, {0.6f, 0.5f, -0.6f}},
        {{0.7f, -0.55f, 0.7f}, {0.12f, 0.85f, 0.65f}, {0.6f, 0.5f, 0.6f}},
        {{-0.7f, -0.55f, 0.7f}, {0.1f, 0.4f, 0.85f}, {-0.6f, 0.5f, 0.6f}},
        {{0.0f, 0.85f, 0.0f}, {1.0f, 0.85f, 0.3f}, {0.0f, 1.0f, 0.0f}},
    }};
    constexpr std::array<uint32_t, 18> indices{0, 1, 2, 0, 2, 3, 1, 0, 4, 2, 1, 4, 3, 2, 4, 0, 3, 4};

    // Upload once. Each frame submits the same mesh with a new model matrix.
    const auto pyramid = engine.CreateMesh(vertices, indices);
    if (!pyramid || !engine.SetCamera({.eye = {0.0f, 1.1f, 3.0f}}))
        return EXIT_FAILURE;

    engine.OnUpdate([&engine, pyramid, angle = 0.0f](float dt) mutable {
        angle = std::fmod(angle + dt, 2.0f * std::numbers::pi_v<float>);
        const auto model = glm::rotate(glm::mat4{1.0f}, angle, glm::vec3{0.0f, 1.0f, 0.0f});
        engine.DrawMesh(pyramid, model);
    });
    engine.Start();
}
