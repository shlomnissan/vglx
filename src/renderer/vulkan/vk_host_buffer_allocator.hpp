/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace vglx {

struct VKHostBufferAllocator {
    struct Block {
        VulkanBuffer buffer {};
        VkDeviceSize write_offset {0};
    };

    struct Slice {
        VkBuffer buffer {};
        VkDeviceSize offset {0};
        VkDeviceSize size {0};
    };

    static constexpr auto kBlockSize = 65536; // 64 KiB

    std::vector<Block> blocks {};

    uint32_t curr_block {0};

    VKHostBufferAllocator() = default;

    VKHostBufferAllocator(const VKHostBufferAllocator&) = delete;
    VKHostBufferAllocator(VKHostBufferAllocator&&) = delete;

    auto operator=(const VKHostBufferAllocator&) -> VKHostBufferAllocator& = delete;
    auto operator=(VKHostBufferAllocator&&) -> VKHostBufferAllocator& = delete;

    auto Write(const VulkanDevice& device, std::span<const std::byte> data) -> VulkanResult<std::vector<Slice>>;

    auto Reset() -> void;

    auto Destroy(const VulkanDevice& device) -> void;

    ~VKHostBufferAllocator() = default;
};

}
