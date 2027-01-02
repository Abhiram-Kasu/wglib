#include "CoreEngine.hpp"
#include "CoreUtil.hpp"
#include "GLFW/glfw3.h"
#include <wglib/CoreInput.hpp>
#include <wglib/compute/ComputeEngine.hpp>

#include <memory>
#ifndef __EMSCRIPTEN__
#include <webgpu/webgpu_cpp_print.h>
#endif
#ifndef __EMSCRIPTEN__
#include <chrono>
#include <thread>
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "webgpu/webgpu_cpp.h"

namespace wglib
{
Engine::Engine(glm::vec<2, uint32_t> size, std::string_view title) : m_window_size(size)
{

    constexpr auto K_TIMED_WAIT_ANY = wgpu::InstanceFeatureName::TimedWaitAny;
    const wgpu::InstanceDescriptor instanceDesc{.requiredFeatureCount = 1, .requiredFeatures = &K_TIMED_WAIT_ANY};
    m_instance = wgpu::CreateInstance(&instanceDesc);

    const auto f1 =
        m_instance.RequestAdapter(nullptr, wgpu::CallbackMode::WaitAnyOnly,
                                  [&](wgpu::RequestAdapterStatus status, wgpu::Adapter a, wgpu::StringView message) {
                                      if (status != wgpu::RequestAdapterStatus::Success)
                                      {
                                          util::log("Request Adapter: {}", message.data);

                                          exit(0);
                                      }
                                      m_adapter = std::move(a);
                                  });
    if (const auto res = m_instance.WaitAny(f1, UINT64_MAX); res != wgpu::WaitStatus::Success)
    {
        util::log("Failed to wait for adapter request");
        exit(0);
    };

    // auto device = m_adapter.CreateDevice();
    // auto queue = device.GetQueue();
    // queue.Submit(0, nullptr);
    // exit(1);

    wgpu::DeviceDescriptor desc{};
    desc.SetDeviceLostCallback(wgpu::CallbackMode::AllowSpontaneous,
                               [](const wgpu::Device &, wgpu::DeviceLostReason reason, wgpu::StringView stringView) {
                                   util::log("Lost device with reason: {} -> {}", reason, stringView.data);
                               });
    desc.SetUncapturedErrorCallback([](const wgpu::Device &, wgpu::ErrorType errorType, wgpu::StringView message) {
        util::log("Error: {} - message: {}", static_cast<uint32_t>(errorType), message.data);
    });

    wgpu::Future f2 =
        m_adapter.RequestDevice(&desc, wgpu::CallbackMode::WaitAnyOnly,
                                [&](wgpu::RequestDeviceStatus status, wgpu::Device d, wgpu::StringView message) {
                                    if (status != wgpu::RequestDeviceStatus::Success)
                                    {
                                        util::log("Request Device: {}", message.data);
                                        exit(0);
                                    }
                                    m_device = std::move(d);
                                });
    if (const auto res = m_instance.WaitAny(f2, UINT64_MAX); res != wgpu::WaitStatus::Success)
    {
        ;
        util::log("Failed to wait for device request");
        exit(0);
    };

    // Create Window
    this->m_window_manager = std::make_unique<WindowManager>(size.x, size.y, title, m_instance, m_device, m_adapter);

    // Pass to Renderer
    //
    this->m_input_manager = std::make_unique<InputManager>(m_window_manager->window());

    // The surface and transforms use the framebuffer size, so the renderer's
    // screen_size uniform starts from it too, not the requested window size.
    m_window_size = m_window_manager->GetFramebufferSize();
    this->m_renderer = std::make_unique<Renderer>(m_instance, m_adapter, m_device, m_window_manager->format(),
                                                    m_window_size);

    // create computeEngine
    this->m_computeEngine = std::make_unique<compute::ComputeEngine>(m_device);

    // Keep the window size and the renderer's screen_size uniform in sync on resize
    m_window_manager->OnResize([this](glm::vec<2, uint32_t> size) {
        m_window_size = size;
        m_renderer->SetScreenSize(size);
    });
}

auto Engine::Start() -> void
{
#if defined(__EMSCRIPTEN__)
    // For Emscripten, we need a lambda wrapper since render() is a member
    // function
    emscripten_set_main_loop_arg(
        [](void *arg) {
            auto *engine = static_cast<Engine *>(arg);
            static double last_time = emscripten_get_now() / 1000.0;
            double current_time = emscripten_get_now() / 1000.0;
            double delta = current_time - last_time;
            last_time = current_time;
            engine->update_frame(delta);
        },
        this, 0, true);
#else
    // Seed so the first delta is a frame time, not time since glfwInit
    m_last_frame_time = glfwGetTime();
    while (!glfwWindowShouldClose(m_window_manager->window()))
    {
        const auto frameStart = glfwGetTime();
        const auto delta = frameStart - m_last_frame_time;
        m_last_frame_time = frameStart;
        update_frame(delta);
        // Pace the loop when a target frame time is set
        if (m_target_frame_time > 0.0)
        {
            const auto remaining = m_target_frame_time - (glfwGetTime() - frameStart);
            if (remaining > 0.0)
            {
                std::this_thread::sleep_for(std::chrono::duration<double>(remaining));
            }
        }
    }
#endif
}

auto Engine::update_frame(double delta) -> void
{
    m_accumulator += delta;

    m_accumulator = 0.0;
    glfwPollEvents();
    m_instance.ProcessEvents();
    if (m_update_function)
    {
        m_update_function(delta);
    }
    m_computeEngine->Compute(*this);
    render();
    m_input_manager->update();
}

auto Engine::render() -> void
{
    if (m_window_size.x == 0 || m_window_size.y == 0)
    {
        m_renderer->DiscardFrame();
        return;
    }

    wgpu::SurfaceTexture surface_texture;
    m_window_manager->surface().GetCurrentTexture(&surface_texture);
    using Status = wgpu::SurfaceGetCurrentTextureStatus;
    if (!surface_texture.texture ||
        (surface_texture.status != Status::SuccessOptimal && surface_texture.status != Status::SuccessSuboptimal))
    {
        m_renderer->DiscardFrame();
        if (surface_texture.status == Status::Outdated || surface_texture.status == Status::Lost)
            m_window_manager->configureSurface();
        return;
    }
    m_renderer->Render(surface_texture);
#ifndef __EMSCRIPTEN__
    // Emscripten handles presentation automatically via requestAnimationFrame
    m_window_manager->surface().Present();
#endif
    if (surface_texture.status == Status::SuccessSuboptimal)
        m_window_manager->configureSurface();
}

auto Engine::CreateMesh(std::span<const MeshVertex> vertices, std::span<const uint32_t> indices) const -> MeshHandle
{
    return m_renderer->CreateMesh(vertices, indices);
}

auto Engine::UpdateMesh(const MeshHandle &mesh, std::span<const MeshVertex> vertices,
                        std::span<const uint32_t> indices) const -> bool
{
    return m_renderer->UpdateMesh(mesh, vertices, indices);
}

auto Engine::UpdateMeshVertices(const MeshHandle &mesh, size_t vertex_offset,
                                std::span<const MeshVertex> vertices) const -> bool
{
    return m_renderer->UpdateMeshVertices(mesh, vertex_offset, vertices);
}
auto Engine::SetCamera(const Camera3D &camera) -> bool
{
    return m_renderer->SetCamera(camera);
}

auto Engine::DrawMesh(const MeshHandle &mesh, const glm::mat4 &model, MeshCullMode cull) -> void
{
    m_renderer->DrawMesh(mesh, model, cull);
}

auto Engine::Input() -> const InputManager &
{
    return *m_input_manager;
}

auto Engine::GetWindowSize() -> glm::u32vec2
{
    return m_window_size;
}

auto Engine::GetDevice() -> const wgpu::Device &
{
    return m_device;
}

Engine::~Engine() = default;

} // namespace wglib
