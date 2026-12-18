#include "TextureRenderLayer.hpp"
#include <vector>
#include <wglib/CoreUtil.hpp>

namespace wglib::render_layers
{

TextureRenderLayer::TextureRenderLayer(wgpu::Texture texture, float width, float height)
    : m_texture(std::move(texture)), m_width(width), m_height(height), m_isDirty(true)
{
}

TextureRenderLayer::TextureRenderLayer(float width, float height)
    : m_texture(std::nullopt), m_width(width), m_height(height), m_isDirty(true)
{
}

TextureRenderLayer::~TextureRenderLayer()
{
    if (m_vertexBuffer)
    {
        m_vertexBuffer.Destroy();
    }
}

void TextureRenderLayer::Render(wgpu::RenderPassEncoder &renderPassEncoder) const
{
    if (!m_pipeline || !m_bindGroup)
    {
        return;
    }
    renderPassEncoder.SetPipeline(m_pipeline);
    // Group 0 is the screen-size uniform, bound by the renderer.
    renderPassEncoder.SetBindGroup(1, m_bindGroup);
    renderPassEncoder.SetVertexBuffer(0, m_vertexBuffer);
    renderPassEncoder.Draw(4, 1, 0, 0);
}

void TextureRenderLayer::InitRes(const wgpu::Device &device, wgpu::TextureFormat format,
                                 const wgpu::BindGroupLayout &bindGroupLayout)
{
    // Vertex buffer: screen-space position + tex coord, triangle strip.
    const std::vector<float> vertices = {
        0.0f,    0.0f,     0.0f, 0.0f, // top-left
        m_width, 0.0f,     1.0f, 0.0f, // top-right
        0.0f,    m_height, 0.0f, 1.0f, // bottom-left
        m_width, m_height, 1.0f, 1.0f, // bottom-right
    };

    const auto bufferDesc = wgpu::BufferDescriptor{
        .usage = wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst,
        .size = vertices.size() * sizeof(float),
    };
    m_vertexBuffer = device.CreateBuffer(&bufferDesc);
    device.GetQueue().WriteBuffer(m_vertexBuffer, 0, vertices.data(), bufferDesc.size);

    // Shader
    const auto shaderModule = util::createShaderModuleFromFile(util::shaderPath("texture.wgsl"), device);

    // Bind group layout
    const wgpu::BindGroupLayoutEntry bglEntries[] = {
        {
            .binding = 0,
            .visibility = wgpu::ShaderStage::Fragment,
            .texture =
                {
                    .sampleType = wgpu::TextureSampleType::Float,
                    .viewDimension = wgpu::TextureViewDimension::e2D,
                },
        },
        {
            .binding = 1,
            .visibility = wgpu::ShaderStage::Fragment,
            .sampler =
                {
                    .type = wgpu::SamplerBindingType::Filtering,
                },
        },
    };

    const auto bglDesc = wgpu::BindGroupLayoutDescriptor{
        .entryCount = std::size(bglEntries),
        .entries = bglEntries,
    };
    m_bindGroupLayout = device.CreateBindGroupLayout(&bglDesc);

    // Pipeline layout: group 0 is the renderer's screen-size uniform,
    // group 1 is the texture/sampler pair above.
    const wgpu::BindGroupLayout bindGroupLayouts[] = {bindGroupLayout, m_bindGroupLayout};
    const auto layoutDesc = wgpu::PipelineLayoutDescriptor{
        .bindGroupLayoutCount = std::size(bindGroupLayouts),
        .bindGroupLayouts = bindGroupLayouts,
    };
    const auto pipelineLayout = device.CreatePipelineLayout(&layoutDesc);

    // Pipeline
    const wgpu::VertexAttribute vertexAttribs[] = {
        {
            .format = wgpu::VertexFormat::Float32x2,
            .offset = 0,
            .shaderLocation = 0,
        },
        {
            .format = wgpu::VertexFormat::Float32x2,
            .offset = 2 * sizeof(float),
            .shaderLocation = 1,
        },
    };

    const wgpu::VertexBufferLayout vertexBufferLayout{
        .arrayStride = 4 * sizeof(float),
        .attributeCount = std::size(vertexAttribs),
        .attributes = vertexAttribs,
    };

    const wgpu::ColorTargetState colorTarget{
        .format = format,
    };

    const wgpu::FragmentState fragmentState{
        .module = shaderModule,
        .entryPoint = "fs_main",
        .targetCount = 1,
        .targets = &colorTarget,
    };

    const auto pipelineDesc = wgpu::RenderPipelineDescriptor{
        .layout = pipelineLayout,
        .vertex =
            {
                .module = shaderModule,
                .entryPoint = "vs_main",
                .bufferCount = 1,
                .buffers = &vertexBufferLayout,
            },
        .primitive =
            {
                .topology = wgpu::PrimitiveTopology::TriangleStrip,
            },
        .fragment = &fragmentState,
    };

    m_pipeline = device.CreateRenderPipeline(&pipelineDesc);
}

auto TextureRenderLayer::UpdateRes(const wgpu::Device &device) const -> void
{
    if (!m_isDirty)
    {
        return;
    }

    if (m_texture)
    {
        bool needsBindGroup = false;

        if (!m_sampler)
        {
            const auto samplerDesc = wgpu::SamplerDescriptor{
                .magFilter = wgpu::FilterMode::Linear,
                .minFilter = wgpu::FilterMode::Linear,
            };
            m_sampler = device.CreateSampler(&samplerDesc);
            needsBindGroup = true;
        }

        if (!m_textureView)
        {
            m_textureView = m_texture->CreateView();
            needsBindGroup = true;
        }

        if (needsBindGroup)
        {
            const wgpu::BindGroupEntry bgEntries[] = {
                {
                    .binding = 0,
                    .textureView = m_textureView,
                },
                {
                    .binding = 1,
                    .sampler = m_sampler,
                },
            };

            const auto bgDesc = wgpu::BindGroupDescriptor{
                .layout = m_bindGroupLayout,
                .entryCount = 2,
                .entries = bgEntries,
            };
            m_bindGroup = device.CreateBindGroup(&bgDesc);
        }
    }
    else
    {
        m_bindGroup = nullptr;
    }

    m_isDirty = false;
}

void TextureRenderLayer::setTexture(wgpu::Texture texture)
{
    m_texture = std::move(texture);
    m_textureView = nullptr;
    m_isDirty = true;
}

auto TextureRenderLayer::getTexture() const -> std::optional<wgpu::Texture>
{
    return m_texture;
}

} // namespace wglib::render_layers
