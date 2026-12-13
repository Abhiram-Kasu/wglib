#include "ComputeEngine.hpp"
#include "webgpu/webgpu_cpp.h"
#include <wglib/CoreUtil.hpp>

namespace wglib::compute
{
ComputeEngine::ComputeEngine(wgpu::Device &device) : m_device(device)
{
}

auto ComputeEngine::Compute(Engine &engine) -> void
{
    auto queue = m_device.GetQueue();

    while (not m_computeQueue.empty())
    {
        auto task = std::move(m_computeQueue.front());

        m_computeQueue.pop();

        auto commandEncoder = m_device.CreateCommandEncoder();
        task.layer->Compute(commandEncoder, queue, engine);

        queue.OnSubmittedWorkDone(wgpu::CallbackMode::AllowProcessEvents,
                                  [callback = std::move(task.onComplete), keepAlive = std::move(task.layer)](
                                      wgpu::QueueWorkDoneStatus status, wgpu::StringView error) {
                                      if (status != wgpu::QueueWorkDoneStatus::Success)
                                      {
                                          util::log("Compute work failed: {}", error.data);
                                      }
                                      // Always complete: callers gate on this callback to
                                      // reset their in-flight flag, so dropping it on
                                      // failure stalls them permanently
                                      if (callback)
                                      {
                                          callback();
                                      }
                                  });
    }
}

} // namespace wglib::compute
