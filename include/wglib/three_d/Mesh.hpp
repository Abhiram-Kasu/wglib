#pragma once

#include <array>
#include <memory>

namespace wglib
{
struct MeshVertex
{
    std::array<float, 3> position;
    std::array<float, 3> color;
    // Unit length, object space. Zero normals shade as fully ambient.
    std::array<float, 3> normal;
};

// Per-draw face culling. None draws both sides, for planes and triangles.
enum class MeshCullMode
{
    Back,
    Front,
    None,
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
