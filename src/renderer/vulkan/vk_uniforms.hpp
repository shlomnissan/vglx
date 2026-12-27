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
#include <variant>

namespace vglx {

struct UniformMatrix3 {
    alignas(16) Vector3 x;
    alignas(16) Vector3 y;
    alignas(16) Vector3 z;

    explicit UniformMatrix3(const Matrix3& m) : x(m[0]), y(m[1]), z(m[2]) {}
};

struct SceneUniforms {
    enum class FogMode : uint32_t { Disabled = 0, Linear = 1, Exponential = 2 };

    alignas(16) Matrix4 view {1.0f};
    alignas(16) Matrix4 projection {1.0f};
    alignas(16) Color fog_color {};
    float fog_density {0.0f};
    float fog_near {0.0f};
    float fog_far {0.0f};
    FogMode fog_mode {FogMode::Disabled};
};

struct DrawUniforms {
    alignas(16) Matrix4 model {1.0f};
};

struct UnlitMaterialUniforms {
    alignas(16) Color color {};
    float opacity {1.0f};
    float alpha_test {0.0f};
    uint32_t transparent {0};
    uint32_t fog {1};
    UniformMatrix3 uv_transform {Matrix3::Identity()};
};

using MaterialUniforms = std::variant<UnlitMaterialUniforms>;

template <typename T>
[[nodiscard]] auto as_uniform_bytes(const T& data) -> std::span<const std::byte> {
    static_assert(std::is_trivially_copyable_v<T>);
    return std::as_bytes(std::span {&data, 1});
}

[[nodiscard]] inline auto as_uniform_bytes(const MaterialUniforms& uniforms) -> std::span<const std::byte> {
    return std::visit([](const auto& data) {
        return as_uniform_bytes(data);
    }, uniforms);
}

}
