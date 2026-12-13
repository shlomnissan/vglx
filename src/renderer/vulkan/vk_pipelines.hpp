/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"
#include "renderer/vulkan/vk_shaders.hpp"

#include <utility>
#include <vector>

namespace vglx {

struct VKPipelineProperties {
    VKProgram program;
    VkFormat color_format;
    VkSampleCountFlagBits sample_count {VK_SAMPLE_COUNT_1_BIT};

    auto operator==(const VKPipelineProperties&) const -> bool = default;
};

struct VKPipelines {
    const VulkanDevice& device;

    std::vector<std::pair<VKPipelineProperties, VulkanPipeline>> cache {};

    explicit VKPipelines(const VulkanDevice& device) : device(device) {};

    VKPipelines(const VKPipelines&) = delete;
    VKPipelines(VKPipelines&&) = delete;

    auto operator=(const VKPipelines&) -> VKPipelines& = delete;
    auto operator=(VKPipelines&&) -> VKPipelines& = delete;

    auto GetPipeline(const VKPipelineProperties& properties) -> VulkanResult<VulkanPipeline>;

    auto Destroy() -> void;

    ~VKPipelines();
};

}
