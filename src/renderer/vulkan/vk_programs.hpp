/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"
#include "renderer/vulkan/vk_shaders.hpp"

#include <deque>
#include <vector>

namespace vglx {

struct VKProgramKey {
    const VKShader* vertex;
    const VKShader* fragment;

    auto operator==(const VKProgramKey&) const -> bool = default;
};

struct VKProgram {
    VKProgramKey shaders;

    std::vector<VkDescriptorSetLayout> set_layouts {};

    VkPipelineLayout pipeline_layout {VK_NULL_HANDLE};
};

struct VKPrograms {
    const VulkanDevice& device;

    std::deque<VKProgram> cache {};

    explicit VKPrograms(const VulkanDevice& device) : device(device) {}

    VKPrograms(const VKPrograms&) = delete;
    VKPrograms(VKPrograms&&) = delete;

    auto operator=(const VKPrograms&) -> VKPrograms& = delete;
    auto operator=(VKPrograms&&) -> VKPrograms& = delete;

    auto GetProgram(const VKShader& vertex, const VKShader& fragment) -> VulkanResult<const VKProgram*>;

    auto Destroy() -> void;

    ~VKPrograms();
};

}
