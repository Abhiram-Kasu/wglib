#include "MeshRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <limits>
#include <numbers>
#include <utility>
#include <wglib/CoreUtil.hpp>

namespace wglib
{
namespace
{
constexpr auto depth_format = wgpu::TextureFormat::Depth24Plus;
constexpr uint32_t mvp_size = 16 * sizeof(float);
static_assert(sizeof(float) == 4);
static_assert(sizeof(MeshVertex) == 24);
static_assert(offsetof(MeshVertex, position) == 0 && offsetof(MeshVertex, color) == 12);

auto finite(glm::vec3 v) -> bool
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
} // namespace

struct MeshHandle::Mesh
{
    wgpu::Device device;
    wgpu::Buffer vertices;
    wgpu::Buffer indices;
    uint32_t index_count;
};

MeshRenderer::MeshRenderer(const wgpu::Device &device) : m_device(device)
{
    wgpu::Limits limits{};
    if (m_device.GetLimits(&limits))
        m_limits = limits;
}

auto MeshRenderer::CreateMesh(std::span<const MeshVertex> vertices, std::span<const uint32_t> indices) const
    -> MeshHandle
{
    if (!m_limits || vertices.empty() || indices.empty() || indices.size() % 3 != 0 ||
        indices.size() > std::numeric_limits<uint32_t>::max() ||
        vertices.size() > m_limits->maxBufferSize / sizeof(MeshVertex) ||
        indices.size() > m_limits->maxBufferSize / sizeof(uint32_t) ||
        std::ranges::any_of(indices, [count = vertices.size()](uint32_t index) { return index >= count; }))
    {
        util::log("Invalid 3D mesh vertex or index data");
        return {};
    }

    auto vertex_buffer = util::createBuffer<MeshVertex, wgpu::BufferUsage::Vertex>(m_device, vertices.size(), true);
    auto index_buffer = util::createBuffer<uint32_t, wgpu::BufferUsage::Index>(m_device, indices.size(), true);
    if (!vertex_buffer || !index_buffer)
        return {};

    const bool vertices_written = vertex_buffer.WriteMappedRange(0, vertices.data(), vertices.size_bytes());
    const bool indices_written = index_buffer.WriteMappedRange(0, indices.data(), indices.size_bytes());
    vertex_buffer.Unmap();
    index_buffer.Unmap();
    if (!vertices_written || !indices_written)
    {
        util::log("Could not upload 3D mesh buffers");
        return {};
    }

    MeshHandle handle;
    handle.m_mesh = std::make_shared<MeshHandle::Mesh>(MeshHandle::Mesh{
        m_device, std::move(vertex_buffer), std::move(index_buffer), static_cast<uint32_t>(indices.size())});
    return handle;
}

auto MeshRenderer::SetCamera(const Camera3D &camera) -> bool
{
    const auto direction = camera.target - camera.eye;
    const float direction_length = glm::length(direction);
    const float up_length = glm::length(camera.up);
    const auto right = glm::cross(direction, camera.up);
    const float right_length = glm::length(right);
    if (!finite(camera.eye) || !finite(camera.target) || !finite(camera.up) || !std::isfinite(direction_length) ||
        direction_length <= 0.0f || !std::isfinite(up_length) || up_length <= 0.0f || !std::isfinite(right_length) ||
        right_length <= 0.0f || !(camera.fov_y > 0.0f && camera.fov_y < std::numbers::pi_v<float>) ||
        !(camera.near_plane > 0.0f && camera.far_plane > camera.near_plane && std::isfinite(camera.far_plane)))
    {
        m_camera.reset();
        m_reported_missing_camera = true;
        util::log("Invalid 3D camera");
        return false;
    }

    m_camera = camera;
    m_reported_missing_camera = false;
    return true;
}

auto MeshRenderer::Draw(const MeshHandle &mesh, const glm::mat4 &model) -> void
{
    if (!mesh || mesh.m_mesh->device.Get() != m_device.Get())
    {
        util::log("3D draw requires a mesh from this device");
        return;
    }
    m_draws.push_back({mesh, model});
}

auto MeshRenderer::Clear() -> void
{
    m_draws.clear();
}

auto MeshRenderer::Render(wgpu::CommandEncoder &encoder, const wgpu::Texture &target, const wgpu::TextureView &view)
    -> bool
{
    if (m_draws.empty())
        return false;
    if (!m_camera)
    {
        if (!m_reported_missing_camera)
        {
            util::log("Set a 3D camera before rendering meshes");
            m_reported_missing_camera = true;
        }
        return false;
    }

    const auto width = target.GetWidth();
    const auto height = target.GetHeight();
    const auto &camera = *m_camera;
    const auto projection = glm::perspectiveRH_ZO(camera.fov_y, static_cast<float>(width) / static_cast<float>(height),
                                                  camera.near_plane, camera.far_plane);
    const auto view_projection = projection * glm::lookAtRH(camera.eye, camera.target, camera.up);

    PreparePipeline(target.GetFormat());
    const auto stride = UploadDraws(view_projection);
    if (stride == 0)
        return false;
    PrepareDepth(width, height);

    const wgpu::RenderPassColorAttachment color{
        .view = view, .loadOp = wgpu::LoadOp::Clear, .storeOp = wgpu::StoreOp::Store};
    const wgpu::RenderPassDepthStencilAttachment depth{.view = m_depth_view,
                                                       .depthLoadOp = wgpu::LoadOp::Clear,
                                                       .depthStoreOp = wgpu::StoreOp::Discard,
                                                       .depthClearValue = 1.0f};
    const wgpu::RenderPassDescriptor desc{
        .colorAttachmentCount = 1, .colorAttachments = &color, .depthStencilAttachment = &depth};
    auto pass = encoder.BeginRenderPass(&desc);
    pass.SetPipeline(m_pipeline);
    uint32_t offset = 0;
    for (const auto &draw : m_draws)
    {
        const auto &mesh = *draw.mesh.m_mesh;
        pass.SetBindGroup(0, m_draw_bind_group, 1, &offset);
        pass.SetVertexBuffer(0, mesh.vertices);
        pass.SetIndexBuffer(mesh.indices, wgpu::IndexFormat::Uint32);
        pass.DrawIndexed(mesh.index_count);
        offset += stride;
    }

    pass.End();
    return true;
}

auto MeshRenderer::PreparePipeline(wgpu::TextureFormat format) -> void
{
    if (m_pipeline && m_color_format == format)
        return;

    if (!m_draw_layout)
    {
        const wgpu::BindGroupLayoutEntry entry{
            .binding = 0,
            .visibility = wgpu::ShaderStage::Vertex,
            .buffer = {.type = wgpu::BufferBindingType::Uniform, .hasDynamicOffset = true, .minBindingSize = mvp_size}};
        const wgpu::BindGroupLayoutDescriptor desc{.entryCount = 1, .entries = &entry};
        m_draw_layout = m_device.CreateBindGroupLayout(&desc);
    }
    const wgpu::PipelineLayoutDescriptor layout_desc{.bindGroupLayoutCount = 1, .bindGroupLayouts = &m_draw_layout};
    const auto layout = m_device.CreatePipelineLayout(&layout_desc);
    const auto shader = util::createShaderModuleFromFile(util::shaderPath("mesh3d.wgsl"), m_device);
    const wgpu::VertexAttribute attributes[] = {
        {.format = wgpu::VertexFormat::Float32x3, .offset = offsetof(MeshVertex, position), .shaderLocation = 0},
        {.format = wgpu::VertexFormat::Float32x3, .offset = offsetof(MeshVertex, color), .shaderLocation = 1},
    };
    const wgpu::VertexBufferLayout vertices{.stepMode = wgpu::VertexStepMode::Vertex,
                                            .arrayStride = sizeof(MeshVertex),
                                            .attributeCount = std::size(attributes),
                                            .attributes = attributes};
    const wgpu::ColorTargetState color{.format = format};
    const wgpu::FragmentState fragment{
        .module = shader, .entryPoint = "fragmentMain", .targetCount = 1, .targets = &color};
    const wgpu::DepthStencilState depth{
        .format = depth_format, .depthWriteEnabled = true, .depthCompare = wgpu::CompareFunction::Less};
    const wgpu::RenderPipelineDescriptor desc{
        .layout = layout,
        .vertex = {.module = shader, .entryPoint = "vertexMain", .bufferCount = 1, .buffers = &vertices},
        .primitive = {.topology = wgpu::PrimitiveTopology::TriangleList,
                      .frontFace = wgpu::FrontFace::CCW,
                      .cullMode = wgpu::CullMode::Back},
        .depthStencil = &depth,
        .fragment = &fragment};
    m_pipeline = m_device.CreateRenderPipeline(&desc);
    m_color_format = format;
}

auto MeshRenderer::PrepareDepth(uint32_t width, uint32_t height) -> void
{
    if (m_depth_texture && m_depth_texture.GetWidth() == width && m_depth_texture.GetHeight() == height)
        return;

    const wgpu::TextureDescriptor desc{
        .usage = wgpu::TextureUsage::RenderAttachment, .size = {width, height, 1}, .format = depth_format};
    m_depth_texture = m_device.CreateTexture(&desc);
    m_depth_view = m_depth_texture.CreateView();
}

auto MeshRenderer::UploadDraws(const glm::mat4 &view_projection) -> uint32_t
{
    if (!m_limits)
        return 0;

    const uint32_t alignment = m_limits->minUniformBufferOffsetAlignment;
    const auto stride = util::divCeil(mvp_size, alignment) * alignment;
    const auto max_bytes = std::min<uint64_t>(
        m_limits->maxBufferSize, std::min<uint64_t>(std::numeric_limits<uint32_t>::max(), m_uniform_data.max_size()));
    if (m_draws.size() > max_bytes / stride)
    {
        util::log("3D draw data exceeds the uniform upload capacity");
        return 0;
    }

    const uint64_t size = static_cast<uint64_t>(stride) * m_draws.size();
    if (!m_uniform_buffer || m_uniform_buffer.GetSize() < size)
    {
        const uint64_t previous_size = m_uniform_buffer ? m_uniform_buffer.GetSize() : 0;
        const wgpu::BufferDescriptor desc{.usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst,
                                          .size = std::max(size, std::min(previous_size * 2, max_bytes))};
        m_uniform_buffer = m_device.CreateBuffer(&desc);
        const wgpu::BindGroupEntry entry{.binding = 0, .buffer = m_uniform_buffer, .size = mvp_size};
        const wgpu::BindGroupDescriptor bind_desc{.layout = m_draw_layout, .entryCount = 1, .entries = &entry};
        m_draw_bind_group = m_device.CreateBindGroup(&bind_desc);
    }

    m_uniform_data.resize(static_cast<size_t>(size));
    size_t offset = 0;
    for (const auto &draw : m_draws)
    {
        const auto mvp = view_projection * draw.model;
        std::memcpy(m_uniform_data.data() + offset, glm::value_ptr(mvp), mvp_size);
        offset += stride;
    }
    m_device.GetQueue().WriteBuffer(m_uniform_buffer, 0, m_uniform_data.data(), size);
    return stride;
}
} // namespace wglib
