/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"
#include "renderer/vulkan/vk_programs.hpp"

#include <cstdint>
#include <vector>

namespace vglx {

struct VKDescriptorPoolAllocator {
    struct PoolGroup {
        VKDescriptorCounts counts;
        std::vector<VkDescriptorPool> pools {};
        uint32_t allocated {0};
    };

    std::vector<PoolGroup> groups {};

    VKDescriptorPoolAllocator() = default;

    VKDescriptorPoolAllocator(const VKDescriptorPoolAllocator&) = delete;
    VKDescriptorPoolAllocator(VKDescriptorPoolAllocator&&) = delete;

    auto operator=(const VKDescriptorPoolAllocator&) -> VKDescriptorPoolAllocator& = delete;
    auto operator=(VKDescriptorPoolAllocator&&) -> VKDescriptorPoolAllocator& = delete;

    auto Allocate(const VulkanDevice& device, const VKDescriptorSetLayout& set_layout) -> VulkanResult<VkDescriptorSet>;

    auto Reset(const VulkanDevice& device) -> VulkanResult<void>;

    auto Destroy(const VulkanDevice& device) -> void;

    ~VKDescriptorPoolAllocator() = default;
};

}
