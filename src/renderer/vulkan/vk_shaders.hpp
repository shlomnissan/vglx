/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include "vglx/geometries/buffer_attribute.hpp"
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
    std::string name;
    uint32_t location;
    BufferAttribute::Format format;
};

struct VKShaderDescriptorBinding {
    uint32_t set;
    uint32_t binding;
    uint32_t count;
    VkDescriptorType type;
    VkShaderStageFlags stages;
};

struct VKShader {
    VkShaderModule handle {VK_NULL_HANDLE};
    std::vector<VKShaderVertexAttribute> vertex_attributes;
    std::vector<VkVertexInputBindingDescription> vertex_bindings;
    std::vector<VkVertexInputAttributeDescription> vertex_descriptions;
    std::vector<VKShaderDescriptorBinding> descriptor_bindings;
};

struct VKProgram {
    const VKShader* vertex;
    const VKShader* fragment;

    auto operator==(const VKProgram&) const -> bool = default;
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
