/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vglx/math/color.hpp"
#include "vglx/math/matrix4.hpp"

#include <cstddef>
#include <span>
#include <type_traits>

namespace vglx {

struct SceneUniforms {
    alignas(16) Matrix4 view {1.0f};
    alignas(16) Matrix4 projection {1.0f};
};

struct DrawUniforms {
    alignas(16) Matrix4 model {1.0f};
};

struct UnlitMaterialUniforms {
    alignas(16) Color color {};
};

template <typename T>
[[nodiscard]] auto as_uniform_bytes(const T& data) -> std::span<const std::byte> {
    static_assert(std::is_trivially_copyable_v<T>);
    return std::as_bytes(std::span {&data, 1});
}

}
