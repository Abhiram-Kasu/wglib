#pragma once
#include "webgpu/webgpu_cpp.h"
#include <atomic>
#include <memory>
#include <ranges>
#include <span>
#include <vector>
#include <wglib/CoreUtil.hpp>
#include <wglib/compute/ComputeLayer.hpp>

namespace wglib::compute
{

template <size_t numItems> class ExampleLayer : public ComputeLayer<std::optional<std::span<const float, numItems>>>
{

    struct alignas(16) Uniforms
    {
        float multiplier;
    };

  private:
    wgpu::Buffer m_initalBuffer, m_multiplierBuffer, m_ResultBuffer;
    wgpu::ComputePipeline m_computePipeline;
    wgpu::BindGroup m_bindGroup;
    uint64_t m_numItems = numItems;
    float m_multiplier;

    std::vector<float> m_items;

    // Shared with the map callback, which may run after this layer is gone.
    // Results are copied out and the staging buffer unmapped there, so the
    // next run can copy into it again. A returned span stays valid until
    // the next run completes.
    struct Readback
    {
        wgpu::Buffer staging;
        std::vector<float> results;
        std::atomic<bool> ready{false};
        std::atomic<bool> pending{false};
        bool encoded{false};
    };
    std::shared_ptr<Readback> m_readback = std::make_shared<Readback>();

    auto initBuffers(wgpu::Device &) -> void;
    bool init{false};
    auto initBindGroup(wgpu::Device &) -> void;
    auto initComputePipeline(wgpu::Device &) -> void;
    auto initItems() -> void;

  public:
    ExampleLayer(float multiplier) : m_multiplier(multiplier)
    {
        initItems();
    }

    ~ExampleLayer() = default;

  protected:
    auto getResultImpl() -> std::optional<std::span<const float, numItems>> override
    {
        if (m_readback->ready.load(std::memory_order_acquire) && m_readback->results.size() == numItems)
        {
            return std::span<const float, numItems>(m_readback->results.data(), numItems);
        }
        else
        {
            util::log("Results not ready");
            return std::nullopt;
        }
    }
    auto InitImpl(wgpu::Device &) -> void override;
    auto ComputeImpl(wgpu::CommandEncoder &e, wgpu::Queue &, Engine &engine) -> void override;
    auto OnSubmittedImpl(wgpu::Queue &) -> void override;
};

template <size_t numItems> auto ExampleLayer<numItems>::initItems() -> void
{
    m_items = std::move(std::ranges::views::iota(0uz, m_numItems) | std::ranges::to<std::vector<float>>());
}

template <size_t numItems> auto ExampleLayer<numItems>::initBuffers(wgpu::Device &device) -> void
{
    m_initalBuffer =
        util::createBuffer<float, wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst>(device, m_items.size());
    m_ResultBuffer =
        util::createBuffer<float, wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc>(device, m_items.size());
    m_readback->staging =
        util::createBuffer<float, wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst>(device, m_items.size());
    m_multiplierBuffer =
        util::createBuffer<Uniforms, wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst>(device, 1);
}

template <size_t numItems> auto ExampleLayer<numItems>::initComputePipeline(wgpu::Device &device) -> void
{
    const auto shaderModule = util::createShaderModuleFromFile(util::shaderPath("example.wgsl"), device);
    const wgpu::ComputePipelineDescriptor desc{.compute = {.module = shaderModule}};
    m_computePipeline = device.CreateComputePipeline(&desc);
}

template <size_t numItems> auto ExampleLayer<numItems>::initBindGroup(wgpu::Device &device) -> void
{
    wgpu::BindGroupEntry entries[3]{{.binding = 0, .buffer = m_multiplierBuffer},
                                    {.binding = 1, .buffer = m_initalBuffer},
                                    {.binding = 2, .buffer = m_ResultBuffer}};
    wgpu::BindGroupDescriptor desc{
        .layout = m_computePipeline.GetBindGroupLayout(0), .entryCount = 3, .entries = entries};
    m_bindGroup = device.CreateBindGroup(&desc);
}

template <size_t numItems> auto ExampleLayer<numItems>::InitImpl(wgpu::Device &device) -> void
{
    if (init)
        return;
    initBuffers(device);
    initComputePipeline(device);
    initBindGroup(device);
    init = true;
}

template <size_t numItems>
auto ExampleLayer<numItems>::ComputeImpl(wgpu::CommandEncoder &e, wgpu::Queue &queue, Engine &engine) -> void
{
    if (m_readback->pending.exchange(true, std::memory_order_acq_rel))
    {
        util::log("Previous readback still pending, skipping run");
        return;
    }
    m_readback->ready.store(false, std::memory_order_release);
    m_readback->encoded = true;

    // Upload input data to buffer
    queue.WriteBuffer(m_initalBuffer, 0, m_items.data(), m_items.size() * sizeof(float));

    // Upload multiplier to uniform buffer
    Uniforms uniforms{m_multiplier};
    queue.WriteBuffer(m_multiplierBuffer, 0, &uniforms, sizeof(Uniforms));

    auto computePass = e.BeginComputePass();
    computePass.SetPipeline(m_computePipeline);
    computePass.SetBindGroup(0, m_bindGroup);
    computePass.DispatchWorkgroups(util::divCeil(m_items.size(), 64uz));
    computePass.End();

    // Copy result buffer to staging buffer for CPU readback
    e.CopyBufferToBuffer(m_ResultBuffer, 0, m_readback->staging, 0, m_items.size() * sizeof(float));
}

template <size_t numItems> auto ExampleLayer<numItems>::OnSubmittedImpl(wgpu::Queue &) -> void
{
    if (!m_readback->encoded)
        return;
    m_readback->encoded = false;

    m_readback->staging.MapAsync(
        wgpu::MapMode::Read, 0, m_readback->staging.GetSize(), wgpu::CallbackMode::AllowSpontaneous,
        [readback = m_readback](wgpu::MapAsyncStatus status, wgpu::StringView error) {
            if (status == wgpu::MapAsyncStatus::Success)
            {
                const auto *float_ptr = static_cast<const float *>(readback->staging.GetConstMappedRange());
                if (float_ptr != nullptr)
                {
                    readback->results.assign(float_ptr, float_ptr + numItems);
                    readback->ready.store(true, std::memory_order_release);
                }
                readback->staging.Unmap();
                util::log("Done mapping buffer, ready to be read");
            }
            else
            {
                util::log("Failed to map result buffer: {}", error.data);
            }
            readback->pending.store(false, std::memory_order_release);
        });
}

} // namespace wglib::compute
