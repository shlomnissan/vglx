/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"
#include "renderer/vulkan/vk_pipelines.hpp"

#include <optional>
#include <string_view>

namespace vglx {

class Material;

struct VKMaterialState {
    VulkanBlendState blend {};
    VkCullModeFlags cull_mode {VK_CULL_MODE_BACK_BIT};
    VkCompareOp depth_compare_op {VK_COMPARE_OP_ALWAYS};

    bool depth_test {false};
    bool depth_write {false};
    bool wireframe {false};
};

struct VKMaterialInfo {
    std::string_view vertex;
    std::string_view fragment;

    VKMaterialState state;
    VKShaderConstants constants;
};

[[nodiscard]] auto get_material_info(const Material& material) -> std::optional<VKMaterialInfo>;

}
