#pragma once

#include <array>
#include <memory>

namespace wglib
{
struct MeshVertex
{
    std::array<float, 3> position;
    std::array<float, 3> color;
};

class MeshRenderer;

class MeshHandle
{
  public:
    MeshHandle() = default;

    explicit operator bool() const noexcept
    {
        return m_mesh != nullptr;
    }

  private:
    friend class MeshRenderer;
    struct Mesh;
    std::shared_ptr<const Mesh> m_mesh;
};
} // namespace wglib
