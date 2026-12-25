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

struct VKStagingBufferAllocator {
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
    static constexpr auto kMaxRetainedBytes = 2097152; // 2 MiB

    std::vector<Block> blocks {};

    std::size_t curr_block {0};

    VKStagingBufferAllocator() = default;

    VKStagingBufferAllocator(const VKStagingBufferAllocator&) = delete;
    VKStagingBufferAllocator(VKStagingBufferAllocator&&) = delete;

    auto operator=(const VKStagingBufferAllocator&) -> VKStagingBufferAllocator& = delete;
    auto operator=(VKStagingBufferAllocator&&) -> VKStagingBufferAllocator& = delete;

    auto Write(const VulkanDevice& device, std::span<const std::byte> data, VkDeviceSize alignment) -> VulkanResult<std::vector<Slice>>;

    auto WriteContiguous(const VulkanDevice& device, std::span<const std::byte> data, VkDeviceSize alignment) -> VulkanResult<Slice>;

    auto Reset(const VulkanDevice& device) -> void;

    auto Destroy(const VulkanDevice& device) -> void;

    ~VKStagingBufferAllocator() = default;

private:
    auto AppendBlock(const VulkanDevice& device, VkDeviceSize size) -> VulkanResult<void>;

    auto WriteSlice(const VulkanDevice& device, Block& block, VkDeviceSize offset, std::span<const std::byte> data) -> VulkanResult<Slice>;
};

}
