//
// Created by Abhiram Kasu on 12/1/25.
//

#pragma once
#include "RenderLayer.hpp"
#include "Vertex.hpp"
#include "glm/vec2.hpp"
#include "webgpu/webgpu_cpp.h"

namespace wglib::render_layers
{
class RectangleRenderLayer : public RenderLayer
{
  private:
    std::optional<wgpu::RenderPipeline> m_render_pipeline;

    glm::vec2 m_size;
    glm::vec2 m_position;
    glm::vec4 m_color;

    wgpu::Buffer m_vertex_buffer;
    mutable bool m_vertex_buffer_dirty{false};
    wgpu::Buffer m_index_buffer;
    static constexpr uint32_t m_indices[6]{0, 1, 2, 2, 3, 0};

    Vertex m_vertices[4];

    bool m_isInitialized{false};

    auto calculateVertices() -> void;

    auto updateVertexBuffer() -> void;

    auto initRenderPipeline(const wgpu::Device &, wgpu::TextureFormat, const wgpu::BindGroupLayout &) -> void;

  public:
    RectangleRenderLayer(glm::vec2 position, glm::vec2 size, glm::vec4 color);
    RectangleRenderLayer(glm::vec2 position, glm::vec2 size, glm::vec3 color);

    auto InitRes(const wgpu::Device &device, wgpu::TextureFormat format, const wgpu::BindGroupLayout &bindGroupLayout)
        -> void override;

    auto Render(wgpu::RenderPassEncoder &renderPassEncoder) const -> void override;

    auto UpdateRes(const wgpu::Device &device) const -> void override;

    auto getPosition() const -> glm::vec2;

    auto setPosition(glm::vec2 pos) -> void;

    auto getSize() const -> glm::vec2;

    auto setSize(glm::vec2 size) -> void;

    auto getColor() const -> glm::vec4;
    auto setColor(glm::vec4) -> void;
    auto setColor(glm::vec3) -> void;

    ~RectangleRenderLayer() override;
};
} // namespace wglib::render_layers
