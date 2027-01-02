#pragma once
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <vector>
#include <webgpu/webgpu_cpp.h>

#include "glm/ext/vector_float2.hpp"
#include "render_layer/RenderLayer.hpp"
#include "three_d/Camera3D.hpp"
#include "three_d/Mesh.hpp"
#include <glm/mat4x4.hpp>

namespace wglib
{

class MeshRenderer;

struct alignas(16) Uniforms
{
    glm::vec2 screen_size;
};

template <typename T>
concept RenderableLayer = std::derived_from<T, render_layers::RenderLayer>;

class Renderer
{
  public:
    template <RenderableLayer Layer> struct Ref
    {
        auto operator<=>(const Ref &) const = default;

        Layer *operator->()
        {
            return layer.get();
        }
        Layer &operator*()
        {
            return *layer;
        }
        Layer *get()
        {
            return layer.get();
        }

        explicit operator bool() const
        {
            return layer != nullptr;
        }

      private:
        friend Renderer;

        const auto getLayer() const
        {
            return layer;
        }
        std::shared_ptr<Layer> layer;
        explicit Ref(std::shared_ptr<Layer> l) : layer(std::move(l))
        {
        }
    };

  private:
    const wgpu::Instance &m_instance;
    const wgpu::Adapter &m_adapter;
    const wgpu::Device &m_device;
    const wgpu::TextureFormat m_format;

    std::vector<std::shared_ptr<const render_layers::RenderLayer>> m_render_layers{};

    std::unique_ptr<MeshRenderer> m_mesh_renderer;

    Uniforms m_uniforms;
    glm::vec<2, uint32_t> m_screen_size;
    bool m_uniforms_dirty{false};
    wgpu::Buffer m_uniform_buffer;
    wgpu::BindGroupLayout m_bind_group_layout;
    wgpu::BindGroup m_bind_group;

    auto BindUniforms() -> void;

    auto UpdateUniformBuffer() -> void;

    auto CreateAndInitUniformBuffer() -> void;

    auto CreateBindGroupLayout() -> void;

    auto CreateBindGroup() -> void;

  public:
    Renderer(const wgpu::Instance &instance, wgpu::Adapter &adapter, wgpu::Device &device, wgpu::TextureFormat format,
             glm::vec2 screenSize);
    template <std::derived_from<render_layers::RenderLayer> Layer> auto pushRenderLayer(Ref<Layer> &renderLayer) -> void
    {
        m_render_layers.push_back(renderLayer.getLayer());
    }

    [[nodiscard]] auto CreateMesh(std::span<const MeshVertex> vertices, std::span<const uint32_t> indices) const
        -> MeshHandle;
    [[nodiscard]] auto UpdateMesh(const MeshHandle &mesh, std::span<const MeshVertex> vertices,
                                  std::span<const uint32_t> indices) const -> bool;
    [[nodiscard]] auto UpdateMeshVertices(const MeshHandle &mesh, size_t vertex_offset,
                                          std::span<const MeshVertex> vertices) const -> bool;
    [[nodiscard]] auto SetCamera(const Camera3D &camera) -> bool;
    auto DrawMesh(const MeshHandle &mesh, const glm::mat4 &model, MeshCullMode cull = MeshCullMode::Back) -> void;

    auto Render(wgpu::SurfaceTexture &) -> void;
    auto DiscardFrame() -> void;

    template <RenderableLayer Layer, typename... Args> auto CreateRenderLayer(Args &&...args) const -> Ref<Layer>
    {
        auto layer = std::make_shared<Layer>(std::forward<Args>(args)...);
        layer->InitRes(m_device, m_format, m_bind_group_layout);
        return Ref<Layer>(layer);
    }

    auto SetUniforms(const Uniforms &value) -> void
    {
        m_uniforms = value;
        m_uniforms_dirty = true;
    }

    auto SetScreenSize(glm::vec<2, uint32_t> size) -> void
    {
        m_screen_size = size;
        m_uniforms.screen_size = size;
        m_uniforms_dirty = true;
    }

    ~Renderer();
};
} // namespace wglib
