/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vglx/math/color.hpp"
#include "vglx/math/matrix3.hpp"
#include "vglx/math/matrix4.hpp"
#include "vglx/math/vector3.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace vglx {

struct UniformMatrix3 {
    alignas(16) Vector3 x;
    alignas(16) Vector3 y;
    alignas(16) Vector3 z;

    explicit UniformMatrix3(const Matrix3& m) : x(m[0]), y(m[1]), z(m[2]) {}
};

struct SceneUniforms {
    alignas(16) Matrix4 view {1.0f};
    alignas(16) Matrix4 projection {1.0f};
};

struct DrawUniforms {
    alignas(16) Matrix4 model {1.0f};
};

struct UnlitMaterialUniforms {
    alignas(16) Color color {};
    float opacity {1.0f};
    float alpha_test {0.0f};
    uint32_t transparent {0};
    UniformMatrix3 uv_transform {Matrix3::Identity()};
};

template <typename T>
[[nodiscard]] auto as_uniform_bytes(const T& data) -> std::span<const std::byte> {
    static_assert(std::is_trivially_copyable_v<T>);
    return std::as_bytes(std::span {&data, 1});
}

}
