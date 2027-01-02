#include "../src/wglib/MeshVertexUpdate.hpp"
#include <array>
#include <cstddef>
#include <limits>
#include <span>
#include <type_traits>
#include <wglib/CoreEngine.hpp>
#include <wglib/CoreUtil.hpp>
#include <wglib/compute/ComputeLayer.hpp>
#include <wglib/render_layer/CircleRenderLayer.hpp>
#include <wglib/render_layer/RectangleRenderLayer.hpp>

namespace
{
using UpdateMeshVertices = bool (wglib::Engine::*)(const wglib::MeshHandle &, size_t,
                                                   std::span<const wglib::MeshVertex>) const;
static_assert(std::is_same_v<decltype(&wglib::Engine::UpdateMeshVertices), UpdateMeshVertices>);

auto vertex_update_validation_is_valid() -> bool
{
    using wglib::detail::IsValidMeshVertexUpdate;
    const std::array<wglib::MeshVertex, 3> vertices{{{{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}},
                                                     {{1.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}},
                                                     {{0.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}}}};
    const std::span<const wglib::MeshVertex> all{vertices};
    const std::span<const wglib::MeshVertex> none;
    if (!IsValidMeshVertexUpdate(5, 2, all) || !IsValidMeshVertexUpdate(5, 5, none) ||
        IsValidMeshVertexUpdate(5, 3, all) || IsValidMeshVertexUpdate(5, 6, none) ||
        IsValidMeshVertexUpdate(5, std::numeric_limits<size_t>::max(), all.subspan(0, 1)))
        return false;

    auto non_finite = vertices;
    non_finite[1].position[0] = std::numeric_limits<float>::infinity();
    if (IsValidMeshVertexUpdate(5, 0, non_finite))
        return false;
    non_finite = vertices;
    non_finite[2].normal[1] = std::numeric_limits<float>::quiet_NaN();
    return !IsValidMeshVertexUpdate(5, 0, non_finite);
}
} // namespace

int main()
{
    return wglib::util::divCeil(9u, 4u) == 3u && vertex_update_validation_is_valid() ? 0 : 1;
}
