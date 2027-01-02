//
// Created by Abhiram Kasu on 11/27/25.
//

#include "CoreRenderer.hpp"
#include "MeshRenderer.hpp"

#include "CoreUtil.hpp"
#include "webgpu/webgpu_cpp.h"

namespace wglib
{
Renderer::Renderer(const wgpu::Instance &instance, wgpu::Adapter &adapter, wgpu::Device &device,
                   wgpu::TextureFormat format, glm::vec2 screenSize)
    : m_instance(instance), m_adapter(adapter), m_device(device), m_format(format),
      m_mesh_renderer(std::make_unique<MeshRenderer>(device)), m_screen_size(screenSize)
{
    BindUniforms();
    CreateBindGroupLayout();
    CreateAndInitUniformBuffer();
    CreateBindGroup();
}

auto Renderer::CreateBindGroupLayout() -> void
{
    wgpu::BindGroupLayoutEntry entry{
        .binding = 0,
        .visibility = wgpu::ShaderStage::Vertex,
        .buffer = {.type = wgpu::BufferBindingType::Uniform, .minBindingSize = sizeof(Uniforms)}};

    wgpu::BindGroupLayoutDescriptor layoutDesc{.entryCount = 1, .entries = &entry};

    m_bind_group_layout = m_device.CreateBindGroupLayout(&layoutDesc);
}

auto Renderer::CreateAndInitUniformBuffer() -> void
{
    m_uniform_buffer =
        util::createBuffer<Uniforms, wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::Uniform>(m_device, 1, true);
    m_uniform_buffer.WriteMappedRange(0, &m_uniforms, sizeof(Uniforms));
    m_uniform_buffer.Unmap();
}

auto Renderer::CreateBindGroup() -> void
{
    wgpu::BindGroupEntry entry{.binding = 0, .buffer = m_uniform_buffer, .offset = 0, .size = sizeof(Uniforms)};
    wgpu::BindGroupDescriptor desc{
        .layout = m_bind_group_layout,
        .entryCount = 1,
        .entries = &entry,
    };
    m_bind_group = m_device.CreateBindGroup(&desc);
}

auto Renderer::UpdateUniformBuffer() -> void
{
    if (m_uniforms_dirty)
    {
        m_device.GetQueue().WriteBuffer(m_uniform_buffer, 0, reinterpret_cast<std::byte *>(&m_uniforms),
                                        sizeof(Uniforms));
        m_uniforms_dirty = false;
    }
}

auto Renderer::CreateMesh(std::span<const MeshVertex> vertices, std::span<const uint32_t> indices) const -> MeshHandle
{
    return m_mesh_renderer->CreateMesh(vertices, indices);
}

auto Renderer::UpdateMesh(const MeshHandle &mesh, std::span<const MeshVertex> vertices,
                          std::span<const uint32_t> indices) const -> bool
{
    return m_mesh_renderer->UpdateMesh(mesh, vertices, indices);
}

auto Renderer::UpdateMeshVertices(const MeshHandle &mesh, size_t vertex_offset,
                                  std::span<const MeshVertex> vertices) const -> bool
{
    return m_mesh_renderer->UpdateMeshVertices(mesh, vertex_offset, vertices);
}
auto Renderer::SetCamera(const Camera3D &camera) -> bool
{
    return m_mesh_renderer->SetCamera(camera);
}

auto Renderer::DrawMesh(const MeshHandle &mesh, const glm::mat4 &model, MeshCullMode cull) -> void
{
    m_mesh_renderer->Draw(mesh, model, cull);
}

auto Renderer::Render(wgpu::SurfaceTexture &surface_texture) -> void
{
    for (const auto &layer : m_render_layers)
        layer->UpdateRes(m_device);
    UpdateUniformBuffer();

    auto encoder = m_device.CreateCommandEncoder();
    const auto view = surface_texture.texture.CreateView();
    const bool rendered_meshes = m_mesh_renderer->Render(encoder, surface_texture.texture, view);
    if (!rendered_meshes || !m_render_layers.empty())
    {
        const auto load_op = rendered_meshes ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
        const wgpu::RenderPassColorAttachment attachment{
            .view = view, .loadOp = load_op, .storeOp = wgpu::StoreOp::Store};
        const wgpu::RenderPassDescriptor desc{.colorAttachmentCount = 1, .colorAttachments = &attachment};
        auto pass = encoder.BeginRenderPass(&desc);
        for (const auto &layer : m_render_layers)
        {
            // A layer can use its own group 0. Restore the screen uniform for the next layer.
            pass.SetBindGroup(0, m_bind_group);
            layer->Render(pass);
        }
        pass.End();
    }

    const auto commands = encoder.Finish();
    m_device.GetQueue().Submit(1, &commands);
    DiscardFrame();
}

auto Renderer::DiscardFrame() -> void
{
    m_render_layers.clear();
    m_mesh_renderer->Clear();
}

auto Renderer::BindUniforms() -> void
{
    m_uniforms = {.screen_size = m_screen_size};
}

Renderer::~Renderer() = default;
} // namespace wglib
