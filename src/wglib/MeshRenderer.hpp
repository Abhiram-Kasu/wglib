#pragma once

#include <array>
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
    auto UpdateMesh(const MeshHandle &mesh, std::span<const MeshVertex> vertices,
                    std::span<const uint32_t> indices) const -> bool;
    auto UpdateMeshVertices(const MeshHandle &mesh, size_t vertex_offset,
                            std::span<const MeshVertex> vertices) const -> bool;
    auto SetCamera(const Camera3D &camera) -> bool;
    auto Draw(const MeshHandle &mesh, const glm::mat4 &model, MeshCullMode cull) -> void;
    auto Render(wgpu::CommandEncoder &encoder, const wgpu::Texture &target, const wgpu::TextureView &view) -> bool;
    auto Clear() -> void;

  private:
    struct DrawItem
    {
        std::shared_ptr<const MeshHandle::Mesh> mesh;
        glm::mat4 model;
        MeshCullMode cull;
    };

    struct DepthTarget
    {
        uint32_t width;
        uint32_t height;
        wgpu::Texture texture;
        wgpu::TextureView view;
    };

    struct MeshLimits
    {
        uint64_t max_buffer_size;
        uint32_t uniform_stride;
    };

    struct DrawBuffer
    {
        uint64_t capacity;
        wgpu::Buffer buffer;
        wgpu::BindGroup bind_group;
    };

    const wgpu::Device &m_device;
    std::optional<MeshLimits> m_limits;
    std::optional<glm::mat4> m_square_view_projection;
    bool m_reported_missing_camera = false;
    std::vector<DrawItem> m_draws;

    std::optional<DepthTarget> m_depth;
    wgpu::TextureFormat m_color_format = wgpu::TextureFormat::Undefined;
    // One pipeline per MeshCullMode, rebuilt when the color format changes.
    std::array<wgpu::RenderPipeline, 3> m_pipelines;
    wgpu::BindGroupLayout m_draw_layout;
    std::optional<DrawBuffer> m_draw_buffer;
    std::vector<std::byte> m_uniform_data;
    // Inputs behind the last uniform upload. Empty until the first upload
    // and after the draw buffer is recreated.
    std::optional<glm::mat4> m_uploaded_view_projection;
    std::vector<glm::mat4> m_uploaded_models;

    auto PreparePipeline(wgpu::TextureFormat format, MeshCullMode cull) -> const wgpu::RenderPipeline &;
    auto PrepareDepth(uint32_t width, uint32_t height) -> void;
    auto UploadDraws(const glm::mat4 &view_projection) -> uint32_t;
};
} // namespace wglib
