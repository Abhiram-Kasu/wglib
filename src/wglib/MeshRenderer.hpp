#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/mat4x4.hpp>
#include <optional>
#include <span>
#include <vector>
#include <webgpu/webgpu_cpp.h>
#include <wglib/three_d/Camera3D.hpp>
#include <wglib/three_d/Mesh.hpp>

namespace wglib
{
class MeshRenderer
{
  public:
    explicit MeshRenderer(const wgpu::Device &device);

    auto CreateMesh(std::span<const MeshVertex> vertices, std::span<const uint32_t> indices) const -> MeshHandle;
    auto SetCamera(const Camera3D &camera) -> bool;
    auto Draw(const MeshHandle &mesh, const glm::mat4 &model) -> void;
    auto Render(wgpu::CommandEncoder &encoder, const wgpu::Texture &target, const wgpu::TextureView &view) -> bool;
    auto Clear() -> void;

  private:
    struct DrawItem
    {
        MeshHandle mesh;
        glm::mat4 model;
    };

    const wgpu::Device &m_device;
    std::optional<wgpu::Limits> m_limits;
    std::optional<Camera3D> m_camera;
    bool m_reported_missing_camera = false;
    std::vector<DrawItem> m_draws;

    wgpu::Texture m_depth_texture;
    wgpu::TextureView m_depth_view;
    wgpu::TextureFormat m_color_format = wgpu::TextureFormat::Undefined;
    wgpu::RenderPipeline m_pipeline;
    wgpu::BindGroupLayout m_draw_layout;
    wgpu::Buffer m_uniform_buffer;
    wgpu::BindGroup m_draw_bind_group;
    std::vector<std::byte> m_uniform_data;

    auto PreparePipeline(wgpu::TextureFormat format) -> void;
    auto PrepareDepth(uint32_t width, uint32_t height) -> void;
    auto UploadDraws(const glm::mat4 &view_projection) -> uint32_t;
};
} // namespace wglib
