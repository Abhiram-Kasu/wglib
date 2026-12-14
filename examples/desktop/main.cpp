#include <algorithm>
#include <array>
#include <cmath>
#include <glm/ext/matrix_transform.hpp>
#include <numbers>
#include <print>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

#include "GLFW/glfw3.h"
#include <wglib/CoreEngine.hpp>
#include <wglib/CoreInput.hpp>
#include <wglib/CoreRenderer.hpp>
#include <wglib/render_layer/RenderLayer.hpp>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

#include <wglib/CoreUtil.hpp>

#include <wglib/compute/ExampleLayers/ConwaysGameOfLife.hpp>
#include <wglib/compute/ExampleLayers/ExampleLayer.hpp>
#include <wglib/compute/ExampleLayers/ParticleSimulation.hpp>
#include <wglib/render_layer/CircleRenderLayer.hpp>
#include <wglib/render_layer/RectangleRenderLayer.hpp>
#include <wglib/render_layer/TextureRenderLayer.hpp>
#include <wglib/render_layer/TriangleRenderLayer.hpp>
#include "webgpu/webgpu_cpp.h"

static auto engine_window_size = glm::u32vec2{};

auto runSimpleTriangleExample()
{
    auto engine = wglib::Engine(glm::vec2{1000, 1000}, "triangle");
    engine_window_size = engine.GetWindowSize();
    auto triangle = engine.CreateRenderLayer<wglib::render_layers::TriangleRenderLayer>(
        std::array<wglib::render_layers::Vertex, 3>{wglib::render_layers::Vertex{
                                                        .position = {1000.0f / 3, 1000 / 3 * 2},
                                                        .color = {1, 0, 0},
                                                    },
                                                    wglib::render_layers::Vertex{
                                                        .position = {1000.0f / 2, 1000 / 3},
                                                        .color = {0, 1, 0},
                                                    },
                                                    wglib::render_layers::Vertex{
                                                        .position = {1000.0f / 3 * 2, 1000 / 3 * 2},
                                                        .color = {0, 0, 1},
                                                    }});

    engine.OnUpdate([&](auto dt) { engine.Draw(triangle); });

    engine.Start();
}

auto runComputeAndDrawingExample()
{
    constexpr auto height = 1440uz;
    constexpr auto width = 1440uz;
    wglib::Engine engine(glm::vec2{height, width}, "title");
    engine_window_size = engine.GetWindowSize();

    auto rect1 = engine.CreateRenderLayer<wglib::render_layers::RectangleRenderLayer>(
        glm::vec2{10, 10}, glm::vec2{300, 300}, glm::vec3{0.0f, 1.0f, 0.0f});

    auto circle = engine.CreateRenderLayer<wglib::render_layers::CircleRenderLayer>(glm::vec2{250, 250}, 50.0f,
                                                                                    glm::vec3{0.0f, 0.0f, 1.0f});

    auto compute = engine.InitComputeLayer<wglib::compute::ExampleLayer<50000>>(static_cast<float>(std::numbers::pi));

    engine.PushComputeLayer(compute, [](std::optional<std::span<const float, 50000>> res) {
        if (not res)
        {
            wglib::util::log("failed to get items");
        }
        else
        {
            auto span = *res;
            for (const auto &item : span | std::ranges::views::take(10))
            {
                wglib::util::log("Item: {}", item);
            }
        }
    });

    engine.OnUpdate([&](const double s) {
        engine.Draw(rect1);
        static auto velocity = glm::vec2{50};
        if (rect1->getPosition().x + rect1->getSize().x > width or rect1->getPosition().x < 0)
        {
            velocity.x *= -1;
        }
        if (rect1->getPosition().y + rect1->getSize().y > height or rect1->getPosition().y < 0)
        {
            velocity.y *= -1;
        }

        rect1->setPosition(rect1->getPosition() + velocity * static_cast<float>(s));

        engine.Draw(circle);
        auto radius = circle->getRadius() - circle->getRadius() * s;
        if (radius <= 10)
            radius = 100;
        circle->setRadius(radius);

        auto time = glfwGetTime();
        auto rotating_color = glm::vec3((sin(time * 1.0f) + 1.0f) * 0.5f, // Red channel
                                        (sin(time * 1.3f) + 1.0f) * 0.5f, // Green channel
                                        (sin(time * 1.7f) + 1.0f) * 0.5f  // Blue channel
        );
        circle->setColor(rotating_color);
    });

    engine.Start();
}

auto runConwaysGameOfLife()
{
    wglib::Engine engine({2560, 1440}, "title");
    engine_window_size = engine.GetWindowSize();

    auto compute = engine.InitComputeLayer<wglib::compute::ConwaysGameOfLifeComputeLayer>(glm::vec2{2560, 1440});
    auto textureRenderLayer = engine.CreateRenderLayer<wglib::render_layers::TextureRenderLayer>(2560, 1440);

    engine.SetTargetFPS(120.0);

    auto ready = true;
    engine.OnUpdate([&](auto) {
        if (ready)
        {
            ready = false;
            engine.PushComputeLayer(compute, [&](wgpu::Texture texture) {
                textureRenderLayer->setTexture(texture);
                ready = true;
            });
        }
        engine.Draw(textureRenderLayer);
    });

    engine.Start();
}

auto runParticleSimulation()
{
    wglib::Engine engine({2560, 1440}, "title");
    engine_window_size = engine.GetWindowSize();

    auto compute = engine.InitComputeLayer<wglib::compute::ParticleSimulationLayer>(
        10000, glm::vec2{2560, 1440}, 2, glm::vec4{0, 1, 1, 1}, glm::vec2{500, 500}, 100, 0.016, 500, 0.98, 2000, 50);

    auto textureRenderLayer = engine.CreateRenderLayer<wglib::render_layers::TextureRenderLayer>(2560, 1440);

    engine.SetTargetFPS(120.0);

    auto is_compute_in_flight = false;

    engine.OnUpdate([&](auto) {
        if (not is_compute_in_flight)
        {
            is_compute_in_flight = true;
            engine.PushComputeLayer(compute, [&](std::optional<wgpu::Texture> res) {
                if (not res)
                {
                    wglib::util::log("Failed to get results");
                }
                else
                {
                    textureRenderLayer->setTexture(std::move(*res));
                }
                is_compute_in_flight = false;
            });
        }

        engine.Draw(textureRenderLayer);
    });

    engine.Start();
}

auto refactorTest()
{
    wglib::Engine engine{{500, 500}, "Game"};
    engine_window_size = engine.GetWindowSize();
    auto circleRenderLayer = engine.CreateRenderLayer<wglib::render_layers::CircleRenderLayer>(
        glm::vec2{250, 250}, 50.0f, glm::vec3{0.0f, 0.0f, 1.0f});
    engine.OnUpdate([&](auto dt) { engine.Draw(circleRenderLayer); });
    engine.Start();
}

auto interactionTest() -> void
{
    wglib::Engine engine{{500, 500}, "Game"};
    engine_window_size = engine.GetWindowSize();
    using Circle = wglib::Renderer::Ref<wglib::render_layers::CircleRenderLayer>;
    std::set<Circle> set;
    engine.OnUpdate([&](auto delta) {
        if (engine.Input().get_cursor_down(wglib::InputManager::MouseButton::Left))
        {
            auto pos = engine.Input().get_cursor_pos();
            auto xPos = pos.x;
            auto yPos = pos.y;
            set.insert(engine.CreateRenderLayer<wglib::render_layers::CircleRenderLayer>(glm::vec2{xPos, yPos}, 50.0f,
                                                                                         glm::vec3{0.5, 0, 0.25}));
        }
        std::erase_if(set, [&engine](auto circle) {
            if (circle->getOrigin().y + circle->getRadius() > 500)
            {
                return true;
            }
            else
            {
                circle->setOrigin(circle->getOrigin() + glm::vec2{0, 1});
                engine.Draw(circle);
                return false;
            }
        });
    });
    engine.Start();
}

auto runMeshExample() -> void
{
    wglib::Engine engine({960, 640}, "3D meshes");
    engine_window_size = engine.GetWindowSize();

    constexpr std::array<std::array<float, 3>, 8> corners{{
        {-0.5f, -0.5f, -0.5f},
        {0.5f, -0.5f, -0.5f},
        {0.5f, 0.5f, -0.5f},
        {-0.5f, 0.5f, -0.5f},
        {-0.5f, -0.5f, 0.5f},
        {0.5f, -0.5f, 0.5f},
        {0.5f, 0.5f, 0.5f},
        {-0.5f, 0.5f, 0.5f},
    }};
    constexpr std::array<std::array<uint32_t, 4>, 6> faces{{
        {4, 5, 6, 7},
        {1, 0, 3, 2},
        {0, 4, 7, 3},
        {5, 1, 2, 6},
        {7, 6, 2, 3},
        {0, 1, 5, 4},
    }};
    constexpr std::array<std::array<float, 3>, 6> colors{{
        {0.15f, 0.8f, 0.75f},
        {0.18f, 0.55f, 0.95f},
        {0.9f, 0.35f, 0.35f},
        {0.95f, 0.65f, 0.2f},
        {0.7f, 0.5f, 0.95f},
        {0.35f, 0.75f, 0.4f},
    }};
    std::array<wglib::MeshVertex, 24> vertices{};
    std::array<uint32_t, 36> indices{};
    for (uint32_t face = 0; face < faces.size(); ++face)
    {
        const uint32_t base = face * 4;
        for (uint32_t corner = 0; corner < 4; ++corner)
            vertices[base + corner] = {corners[faces[face][corner]], colors[face]};

        const std::array face_indices{base, base + 1, base + 2, base, base + 2, base + 3};
        std::ranges::copy(face_indices, indices.begin() + face * 6);
    }

    const auto cube = engine.CreateMesh(vertices, indices);
    if (!cube || !engine.SetCamera({.eye = {0.0f, 0.0f, 3.2f}}))
        return;

    const auto hud = engine.CreateRenderLayer<wglib::render_layers::RectangleRenderLayer>(
        glm::vec2{16.0f, 16.0f}, glm::vec2{100.0f, 8.0f}, glm::vec3{0.15f, 0.8f, 0.75f});
    engine.OnUpdate([&engine, cube, hud, angle = 0.0f](float dt) mutable {
        angle = std::fmod(angle + dt, 2.0f * std::numbers::pi_v<float>);
        const glm::mat4 identity{1.0f};
        const auto left = glm::rotate(glm::translate(identity, {-0.45f, 0.0f, 0.1f}), angle, {0.4f, 1.0f, 0.2f});
        const auto right = glm::rotate(glm::translate(identity, {0.45f, 0.0f, -0.4f}), -angle, {0.2f, 1.0f, 0.3f});
        engine.DrawMesh(cube, left);
        engine.DrawMesh(cube, right);
        engine.Draw(hud);
    });
    engine.Start();
}

int main(int argc, char **argv)
{
    if (argc == 2)
    {
        switch (std::stoi(argv[1]))
        {
        case 0:
            runParticleSimulation();
            break;
        case 1:
            refactorTest();
            break;
        case 2:
            runConwaysGameOfLife();
            break;
        case 3:
            runSimpleTriangleExample();
            break;
        case 4:
            std::println("Staring interaction test");
            interactionTest();
            break;
        case 6:
            runMeshExample();
            break;
        default:
            runComputeAndDrawingExample();
        }
    }
    else
    {
        runConwaysGameOfLife();
    }
}

#ifdef __EMSCRIPTEN__
extern "C"
{
    EMSCRIPTEN_KEEPALIVE
    int get_argc()
    {
        return 6;
    }
    EMSCRIPTEN_KEEPALIVE
    int get_window_height()
    {
        return engine_window_size.y;
    }
    EMSCRIPTEN_KEEPALIVE
    int get_window_width()
    {
        return engine_window_size.x;
    }
}
#endif
