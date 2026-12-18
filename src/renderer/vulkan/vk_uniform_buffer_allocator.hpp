/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace vglx {

struct VKUniformBufferAllocator {
    struct Block {
        VulkanBuffer buffer;
        VkDeviceSize write_offset {0};
    };

    struct Slice {
        VkBuffer buffer {VK_NULL_HANDLE};
        VkDeviceSize size {0};
        VkDeviceSize offset {0};
    };

    std::vector<Block> blocks;

    std::size_t curr_block {0};

    VkDeviceSize alignment {0};
    VkDeviceSize block_size {0};

    VKUniformBufferAllocator() = default;

    VKUniformBufferAllocator(const VKUniformBufferAllocator&) = delete;
    VKUniformBufferAllocator(VKUniformBufferAllocator&&) = delete;

    auto operator=(const VKUniformBufferAllocator&) -> VKUniformBufferAllocator& = delete;
    auto operator=(VKUniformBufferAllocator&&) -> VKUniformBufferAllocator& = delete;

    auto Write(const VulkanDevice& device, std::span<const std::byte> data) -> VulkanResult<Slice>;

    auto Reset() -> void;

    auto Destroy(const VulkanDevice& device) -> void;

    ~VKUniformBufferAllocator() = default;
};

}
