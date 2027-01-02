#include "MeshRenderer.hpp"
#include "MeshVertexUpdate.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <limits>
#include <numbers>
#include <type_traits>
#include <utility>
#include <wglib/CoreUtil.hpp>

namespace wglib
{
namespace
{
constexpr auto depth_format = wgpu::TextureFormat::Depth24Plus;
// Matches DrawUniforms in mesh3d.wgsl. mat3x3 columns are padded to 16 bytes.
struct DrawUniformData
{
    std::array<float, 16> mvp;
    std::array<std::array<float, 4>, 3> normal_matrix;
};
constexpr uint32_t draw_uniform_size = sizeof(DrawUniformData);
static_assert(draw_uniform_size == 112);
static_assert(sizeof(float) == 4);
static_assert(std::is_standard_layout_v<MeshVertex> && std::is_trivially_copyable_v<MeshVertex>);
static_assert(sizeof(MeshVertex) == 36);
static_assert(offsetof(MeshVertex, position) == 0 && offsetof(MeshVertex, color) == 12 &&
              offsetof(MeshVertex, normal) == 24);

auto SquareViewProjection(const Camera3D &camera) -> std::optional<glm::mat4>
{
    if (!(camera.fov_y > 0.0f && camera.fov_y < std::numbers::pi_v<float>) ||
        !(camera.near_plane > 0.0f && camera.far_plane > camera.near_plane && std::isfinite(camera.far_plane)))
        return std::nullopt;

    // Normalize in double precision first so the basis test is independent of vector lengths.
    const glm::dvec3 eye{camera.eye};
    const glm::dvec3 direction = glm::dvec3{camera.target} - eye;
    const glm::dvec3 up{camera.up};
    const double direction_length = glm::length(direction);
    const double up_length = glm::length(up);
    if (!(direction_length > 0.0 && std::isfinite(direction_length) && up_length > 0.0 && std::isfinite(up_length)))
        return std::nullopt;

    const auto forward = direction / direction_length;
    const double basis_sine = glm::length(glm::cross(forward, up / up_length));
    constexpr auto min_basis_sine = std::numeric_limits<float>::epsilon();
    if (basis_sine <= min_basis_sine)
        return std::nullopt;

    const auto projection = glm::perspectiveRH_ZO<double>(camera.fov_y, 1.0, camera.near_plane, camera.far_plane);
    const auto square = projection * glm::lookAtRH(eye, glm::dvec3{camera.target}, up);
    const std::span coefficients{glm::value_ptr(square), 16};
    if (std::ranges::any_of(coefficients, [](double value) {
            return !std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max();
        }))
        return std::nullopt;
    return glm::mat4{square};
}
} // namespace

struct MeshHandle::Mesh
{
    wgpu::Device device;
    wgpu::Buffer vertices;
    wgpu::Buffer indices;
    uint32_t vertex_count;
    uint32_t index_count;
};

MeshRenderer::MeshRenderer(const wgpu::Device &device) : m_device(device)
{
    wgpu::Limits limits{};
    if (m_device.GetLimits(&limits) && limits.minUniformBufferOffsetAlignment != 0)
    {
        const auto alignment = limits.minUniformBufferOffsetAlignment;
        m_limits.emplace(limits.maxBufferSize, util::divCeil(draw_uniform_size, alignment) * alignment);
    }
}

auto MeshRenderer::CreateMesh(std::span<const MeshVertex> vertices, std::span<const uint32_t> indices) const
    -> MeshHandle
{
    if (!m_limits || vertices.empty() || indices.empty() || indices.size() % 3 != 0 ||
        indices.size() > std::numeric_limits<uint32_t>::max() ||
        vertices.size() > std::numeric_limits<uint32_t>::max() ||
        vertices.size() > m_limits->max_buffer_size / sizeof(MeshVertex) ||
        indices.size() > m_limits->max_buffer_size / sizeof(uint32_t) ||
        std::ranges::any_of(indices, [count = vertices.size()](uint32_t index) { return index >= count; }) ||
        !detail::HasFiniteMeshVertices(vertices))
    {
        util::log("Invalid 3D mesh vertex or index data");
        return {};
    }

    auto vertex_buffer = util::createBuffer<MeshVertex, wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst>(m_device, vertices.size(), true);
    auto index_buffer = util::createBuffer<uint32_t, wgpu::BufferUsage::Index | wgpu::BufferUsage::CopyDst>(m_device, indices.size(), true);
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
        m_device, std::move(vertex_buffer), std::move(index_buffer), static_cast<uint32_t>(vertices.size()),
        static_cast<uint32_t>(indices.size())});
    return handle;
}

auto MeshRenderer::UpdateMesh(const MeshHandle &mesh, std::span<const MeshVertex> vertices,
                              std::span<const uint32_t> indices) const -> bool
{
    if (!mesh || mesh.m_mesh->device.Get() != m_device.Get() || vertices.size() != mesh.m_mesh->vertex_count ||
        indices.size() != mesh.m_mesh->index_count ||
        std::ranges::any_of(indices, [count = vertices.size()](uint32_t index) { return index >= count; }) ||
        !detail::HasFiniteMeshVertices(vertices))
    {
        util::log("Mesh update requires the same vertex and index counts as creation");
        return false;
    }
    auto queue = m_device.GetQueue();
    queue.WriteBuffer(mesh.m_mesh->vertices, 0, vertices.data(), vertices.size_bytes());
    queue.WriteBuffer(mesh.m_mesh->indices, 0, indices.data(), indices.size_bytes());
    return true;
}

auto MeshRenderer::UpdateMeshVertices(const MeshHandle &mesh, size_t vertex_offset,
                                      std::span<const MeshVertex> vertices) const -> bool
{
    if (!mesh || mesh.m_mesh->device.Get() != m_device.Get() ||
        !detail::IsValidMeshVertexUpdate(mesh.m_mesh->vertex_count, vertex_offset, vertices))
    {
        util::log("Mesh vertex update range is outside the mesh or contains non-finite data");
        return false;
    }
    if (!vertices.empty())
        m_device.GetQueue().WriteBuffer(mesh.m_mesh->vertices, vertex_offset * sizeof(MeshVertex), vertices.data(),
                                        vertices.size_bytes());
    return true;
}

auto MeshRenderer::SetCamera(const Camera3D &camera) -> bool
{
    auto view_projection = SquareViewProjection(camera);
    if (!view_projection)
    {
        util::log("Invalid 3D camera");
        return false;
    }

    m_square_view_projection = std::move(view_projection);
    m_reported_missing_camera = false;
    return true;
}

auto MeshRenderer::Draw(const MeshHandle &mesh, const glm::mat4 &model, MeshCullMode cull) -> void
{
    if (!mesh || mesh.m_mesh->device.Get() != m_device.Get())
    {
        util::log("3D draw requires a mesh from this device");
        return;
    }
    if (cull != MeshCullMode::Back && cull != MeshCullMode::Front && cull != MeshCullMode::None)
    {
        util::log("Invalid 3D mesh cull mode");
        return;
    }
    m_draws.push_back({mesh.m_mesh, model, cull});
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
    if (!m_square_view_projection)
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
    if (width == 0 || height == 0)
        return false;

    // Aspect ratio only scales clip-space X. Keep the camera's square-aspect matrix
    // until the caller changes the camera.
    auto view_projection = *m_square_view_projection;
    const float inverse_aspect = static_cast<float>(height) / static_cast<float>(width);
    for (glm::length_t column = 0; column < 4; ++column)
        view_projection[column].x *= inverse_aspect;

    PreparePipeline(target.GetFormat(), m_draws.front().cull);
    const auto stride = UploadDraws(view_projection);
    if (stride == 0)
        return false;
    PrepareDepth(width, height);

    const wgpu::RenderPassColorAttachment color{
        .view = view, .loadOp = wgpu::LoadOp::Clear, .storeOp = wgpu::StoreOp::Store};
    const wgpu::RenderPassDepthStencilAttachment depth{.view = m_depth->view,
                                                       .depthLoadOp = wgpu::LoadOp::Clear,
                                                       .depthStoreOp = wgpu::StoreOp::Discard,
                                                       .depthClearValue = 1.0f};
    const wgpu::RenderPassDescriptor desc{
        .colorAttachmentCount = 1, .colorAttachments = &color, .depthStencilAttachment = &depth};
    auto pass = encoder.BeginRenderPass(&desc);
    uint32_t offset = 0;
    const MeshHandle::Mesh *bound_mesh = nullptr;
    std::optional<MeshCullMode> bound_cull;
    for (const auto &draw : m_draws)
    {
        if (bound_cull != draw.cull)
        {
            pass.SetPipeline(PreparePipeline(target.GetFormat(), draw.cull));
            bound_cull = draw.cull;
        }
        const auto *mesh = draw.mesh.get();
        if (mesh != bound_mesh)
        {
            pass.SetVertexBuffer(0, mesh->vertices);
            pass.SetIndexBuffer(mesh->indices, wgpu::IndexFormat::Uint32);
            bound_mesh = mesh;
        }
        pass.SetBindGroup(0, m_draw_buffer->bind_group, 1, &offset);
        pass.DrawIndexed(mesh->index_count);
        offset += stride;
    }

    pass.End();
    return true;
}

auto MeshRenderer::PreparePipeline(wgpu::TextureFormat format, MeshCullMode cull) -> const wgpu::RenderPipeline &
{
    auto &pipeline = m_pipelines[static_cast<size_t>(cull)];
    if (pipeline && m_color_format == format)
        return pipeline;
    if (m_color_format != format)
        m_pipelines = {};

    if (!m_draw_layout)
    {
        const wgpu::BindGroupLayoutEntry entry{
            .binding = 0,
            .visibility = wgpu::ShaderStage::Vertex,
            .buffer = {.type = wgpu::BufferBindingType::Uniform, .hasDynamicOffset = true,
                       .minBindingSize = draw_uniform_size}};
        const wgpu::BindGroupLayoutDescriptor desc{.entryCount = 1, .entries = &entry};
        m_draw_layout = m_device.CreateBindGroupLayout(&desc);
    }
    const wgpu::PipelineLayoutDescriptor layout_desc{.bindGroupLayoutCount = 1, .bindGroupLayouts = &m_draw_layout};
    const auto layout = m_device.CreatePipelineLayout(&layout_desc);
    const auto shader = util::createShaderModuleFromFile(util::shaderPath("mesh3d.wgsl"), m_device);
    const wgpu::VertexAttribute attributes[] = {
        {.format = wgpu::VertexFormat::Float32x3, .offset = offsetof(MeshVertex, position), .shaderLocation = 0},
        {.format = wgpu::VertexFormat::Float32x3, .offset = offsetof(MeshVertex, color), .shaderLocation = 1},
        {.format = wgpu::VertexFormat::Float32x3, .offset = offsetof(MeshVertex, normal), .shaderLocation = 2},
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
                      .cullMode = cull == MeshCullMode::Back    ? wgpu::CullMode::Back
                                  : cull == MeshCullMode::Front ? wgpu::CullMode::Front
                                                                : wgpu::CullMode::None},
        .depthStencil = &depth,
        .fragment = &fragment};
    pipeline = m_device.CreateRenderPipeline(&desc);
    m_color_format = format;
    return pipeline;
}

auto MeshRenderer::PrepareDepth(uint32_t width, uint32_t height) -> void
{
    if (m_depth && m_depth->width == width && m_depth->height == height)
        return;

    const wgpu::TextureDescriptor desc{
        .usage = wgpu::TextureUsage::RenderAttachment, .size = {width, height, 1}, .format = depth_format};
    auto texture = m_device.CreateTexture(&desc);
    auto view = texture.CreateView();
    m_depth.emplace(width, height, std::move(texture), std::move(view));
}

auto MeshRenderer::UploadDraws(const glm::mat4 &view_projection) -> uint32_t
{
    if (!m_limits)
        return 0;

    const auto stride = m_limits->uniform_stride;
    const auto max_bytes = std::min<uint64_t>(
        m_limits->max_buffer_size, std::min<uint64_t>(std::numeric_limits<uint32_t>::max(), m_uniform_data.max_size()));
    if (m_draws.size() > max_bytes / stride)
    {
        util::log("3D draw data exceeds the uniform upload capacity");
        return 0;
    }

    const uint64_t size = static_cast<uint64_t>(stride) * m_draws.size();
    if (!m_draw_buffer || m_draw_buffer->capacity < size)
    {
        const uint64_t previous_size = m_draw_buffer ? m_draw_buffer->capacity : 0;
        const wgpu::BufferDescriptor desc{.usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst,
                                          .size = std::max(size, std::min(previous_size * 2, max_bytes))};
        auto buffer = m_device.CreateBuffer(&desc);
        const wgpu::BindGroupEntry entry{.binding = 0, .buffer = buffer, .size = draw_uniform_size};
        const wgpu::BindGroupDescriptor bind_desc{.layout = m_draw_layout, .entryCount = 1, .entries = &entry};
        auto bind_group = m_device.CreateBindGroup(&bind_desc);
        m_draw_buffer.emplace(desc.size, std::move(buffer), std::move(bind_group));
        m_uploaded_view_projection.reset();
        m_uploaded_models.clear();
    }

    // The uniform bytes depend only on the view-projection and the model
    // matrices. If neither changed, the buffer already holds them.
    const auto same_matrix = [](const glm::mat4 &a, const glm::mat4 &b) {
        return std::memcmp(glm::value_ptr(a), glm::value_ptr(b), sizeof(glm::mat4)) == 0;
    };
    if (m_uploaded_view_projection && same_matrix(*m_uploaded_view_projection, view_projection) &&
        m_uploaded_models.size() == m_draws.size() &&
        std::ranges::equal(m_uploaded_models, m_draws,
                           [&](const glm::mat4 &model, const DrawItem &draw) { return same_matrix(model, draw.model); }))
        return stride;

    m_uniform_data.resize(static_cast<size_t>(size));
    size_t offset = 0;
    for (const auto &draw : m_draws)
    {
        DrawUniformData uniforms{};
        const auto mvp = view_projection * draw.model;
        std::memcpy(uniforms.mvp.data(), glm::value_ptr(mvp), sizeof(uniforms.mvp));
        // Normals transform by the inverse transpose so non-uniform scale
        // does not skew them. A singular model gives non-finite values,
        // which the shader treats as unlit.
        const auto normal_matrix = glm::transpose(glm::inverse(glm::mat3{draw.model}));
        for (glm::length_t column = 0; column < 3; ++column)
            std::memcpy(uniforms.normal_matrix[column].data(), glm::value_ptr(normal_matrix[column]),
                        sizeof(glm::vec3));
        std::memcpy(m_uniform_data.data() + offset, &uniforms, draw_uniform_size);
        offset += stride;
    }
    m_device.GetQueue().WriteBuffer(m_draw_buffer->buffer, 0, m_uniform_data.data(), size);
    m_uploaded_view_projection = view_projection;
    m_uploaded_models.clear();
    m_uploaded_models.reserve(m_draws.size());
    for (const auto &draw : m_draws)
        m_uploaded_models.push_back(draw.model);
    return stride;
}
} // namespace wglib
