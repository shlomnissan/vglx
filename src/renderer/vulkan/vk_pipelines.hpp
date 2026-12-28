/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include <utility>
#include <vector>

namespace vglx {

struct VKProgram;

struct VKShaderConstants {
    VkBool32 use_alpha_test {VK_FALSE};
    VkBool32 premultiply_alpha {VK_FALSE};

    auto operator==(const VKShaderConstants&) const -> bool = default;
};

struct VKPipelineKey {
    const VKProgram* program;
    VulkanPipelineProperties properties;
    VKShaderConstants constants;

    auto operator==(const VKPipelineKey&) const -> bool = default;
};

struct VKPipelines {
    const VulkanDevice& device;

    VkPipelineCache pipeline_cache {VK_NULL_HANDLE};

    std::vector<std::pair<VKPipelineKey, VkPipeline>> cache {};

    explicit VKPipelines(const VulkanDevice& device) : device(device) {};

    VKPipelines(const VKPipelines&) = delete;
    VKPipelines(VKPipelines&&) = delete;

    auto operator=(const VKPipelines&) -> VKPipelines& = delete;
    auto operator=(VKPipelines&&) -> VKPipelines& = delete;

    auto Initialize() -> VulkanResult<void>;

    auto GetPipeline(const VKPipelineKey& key) -> VulkanResult<VkPipeline>;

    auto Destroy() -> void;

    ~VKPipelines();
};

}
