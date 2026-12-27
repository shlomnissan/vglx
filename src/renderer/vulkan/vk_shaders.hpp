/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include "vglx/geometries/buffer_attribute.hpp"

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
    bool use_vertex_color {false};
    bool use_vertex_uv {false};
    bool use_instancing {false};
    bool use_base_color_map {false};
    bool use_alpha_map {false};

    auto operator==(const VKShaderProperties&) const -> bool = default;
};

struct VKShaderKey {
    const char* source;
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

using ShaderResult = VulkanResult<std::reference_wrapper<const VKShader>>;

struct VKShaders {
    const VulkanDevice& device;

    std::deque<std::pair<VKShaderKey, VKShader>> cache {};

    explicit VKShaders(const VulkanDevice& device) : device(device) {}

    VKShaders(const VKShaders&) = delete;
    VKShaders(VKShaders&&) = delete;

    auto operator=(const VKShaders&) -> VKShaders& = delete;
    auto operator=(VKShaders&&) -> VKShaders& = delete;

    auto GetShader(ShaderStage stage, std::string_view source, const VKShaderProperties& properties) -> ShaderResult;

    auto Destroy() -> void;

    ~VKShaders();
};

}
