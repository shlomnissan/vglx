/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"
#include "renderer/vulkan/vk_pipelines.hpp"
#include "renderer/vulkan/vk_shaders.hpp"
#include "renderer/vulkan/vk_uniforms.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace vglx {

class Material;
class Texture;

enum class VKTextureMap : uint32_t {
    BaseColorMap = 1,
    AlphaMap = 2,
    Count
};

using MaterialTextures = std::array<const Texture*, std::to_underlying(VKTextureMap::Count)>;

struct VKMaterialState {
    VulkanBlendState blend {};
    VkCullModeFlags cull_mode {VK_CULL_MODE_BACK_BIT};
    VkCompareOp depth_compare_op {VK_COMPARE_OP_ALWAYS};

    float depth_bias_constant_factor {0.0f};
    float depth_bias_slope_factor {0.0f};

    bool depth_bias {false};
    bool depth_test {false};
    bool depth_write {false};
    bool wireframe {false};
};

struct VKMaterialInfo {
    std::string_view vertex;
    std::string_view fragment;

    VKShaderProperties vertex_properties;
    VKShaderProperties fragment_properties;

    VKMaterialState state;
    VKShaderConstants constants;
    MaterialUniforms uniforms;
    MaterialTextures textures {};
};

[[nodiscard]] auto get_material_info(Material& material) -> std::optional<VKMaterialInfo>;

}
