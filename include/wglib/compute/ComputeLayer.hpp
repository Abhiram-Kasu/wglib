#pragma once
#include "webgpu/webgpu_cpp.h"
namespace wglib
{
struct Engine;
}
namespace wglib::compute
{
// Type Erased Interface for ComputeLayer
class IComputeLayer
{
  public:
    virtual ~IComputeLayer() = default;
    virtual auto Init(wgpu::Device &) -> void = 0;
    // Encode work only. ComputeEngine finishes and submits the encoder,
    // then calls OnSubmitted. Layers must not Finish or Submit themselves.
    virtual auto Compute(wgpu::CommandEncoder &, wgpu::Queue &, Engine &) -> void = 0;
    virtual auto OnSubmitted(wgpu::Queue &) -> void
    {
    }
};

template <typename T> class ComputeLayer : public IComputeLayer
{
    friend class ComputeEngine;

  public:
    using ResultType = T;

  private:
    virtual auto getResult() -> T final
    {
        return this->getResultImpl();
    }
    virtual auto Init(wgpu::Device &d) -> void final
    {
        this->InitImpl(d);
    }
    virtual auto Compute(wgpu::CommandEncoder &e, wgpu::Queue &q, Engine &engine) -> void final
    {
        this->ComputeImpl(e, q, engine);
    }
    virtual auto OnSubmitted(wgpu::Queue &q) -> void final
    {
        this->OnSubmittedImpl(q);
    }

  protected:
    virtual auto getResultImpl() -> T = 0;
    virtual auto InitImpl(wgpu::Device &) -> void = 0;
    virtual auto ComputeImpl(wgpu::CommandEncoder &e, wgpu::Queue &, Engine &) -> void = 0;
    // Runs after the engine submits. Start readback mapping here.
    virtual auto OnSubmittedImpl(wgpu::Queue &) -> void
    {
    }
};
} // namespace wglib::compute
