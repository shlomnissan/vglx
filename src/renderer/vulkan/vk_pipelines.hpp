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

struct VKPipelines {
    const VulkanDevice& device;

    std::vector<std::pair<VulkanPipelineProperties, VkPipeline>> cache {};

    explicit VKPipelines(const VulkanDevice& device) : device(device) {};

    VKPipelines(const VKPipelines&) = delete;
    VKPipelines(VKPipelines&&) = delete;

    auto operator=(const VKPipelines&) -> VKPipelines& = delete;
    auto operator=(VKPipelines&&) -> VKPipelines& = delete;

    auto GetPipeline(const VulkanPipelineProperties& properties) -> VulkanResult<VkPipeline>;

    auto Destroy() -> void;

    ~VKPipelines();
};

}
