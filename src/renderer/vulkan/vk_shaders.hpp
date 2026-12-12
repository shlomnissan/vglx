/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include "vglx/materials/material.hpp"

#include <cstdint>
#include <deque>
#include <expected>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vglx {

enum class ShaderStage { Vertex, Fragment };

struct VKShaderProperties {
    Material::Type material;

    bool use_vertex_color {false};

    auto operator==(const VKShaderProperties&) const -> bool = default;
};

struct VKShaderKey {
    ShaderStage stage;
    VKShaderProperties properties;

    auto operator==(const VKShaderKey&) const -> bool = default;
};

struct VKShaderVertexAttribute {
    enum Type { Float, Vector2, Vector3, Vector4, Matrix3, Matrix4 };
    std::string name;
    uint32_t location;
    Type type;
};

struct VKShader {
    VkShaderModule handle {VK_NULL_HANDLE};
    std::vector<VKShaderVertexAttribute> vertex_attributes;
};

struct VKProgram {
    const VKShader& vertex;
    const VKShader& fragment;
};

struct VKShaders {
    const VulkanDevice& device;

    std::deque<std::pair<VKShaderKey, VKShader>> cache {};

    explicit VKShaders(const VulkanDevice& device) : device(device) {}

    VKShaders(const VKShaders&) = delete;
    VKShaders(VKShaders&&) = delete;

    auto operator=(const VKShaders&) -> VKShaders& = delete;
    auto operator=(VKShaders&&) -> VKShaders& = delete;

    auto GetShader(ShaderStage stage, const VKShaderProperties& properties) -> VulkanResult<std::reference_wrapper<const VKShader>>;

    auto GetProgram(const VKShaderProperties& properties) -> VulkanResult<VKProgram>;

    auto Destroy() -> void;

    ~VKShaders();
};

}
