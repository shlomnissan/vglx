/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_staging_buffer_allocator.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <algorithm>

namespace vglx {

auto VKStagingBufferAllocator::Write(const VulkanDevice& device, std::span<const std::byte> data) -> VulkanResult<std::vector<Slice>> {
    auto slices = std::vector<Slice> {};

    for (auto i = curr_block; !data.empty(); ++i) {
        if (i >= blocks.size()) {
            const auto result = vk_create_buffer({
                .device = device,
                .size = VKStagingBufferAllocator::kBlockSize,
                .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                .allocation = {
                    .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
                    .usage = VMA_MEMORY_USAGE_AUTO
                }
            });

            if (!result.has_value()) {
                return std::unexpected(result.error());
            }

            blocks.emplace_back(Block {.buffer = result.value()});
        }

        auto& block = blocks[i];

        const auto size = std::min<VkDeviceSize>(data.size_bytes(), block.buffer.size - block.write_offset);
        const auto result = vk_copy_to_buffer({
            .device = device,
            .buffer = block.buffer,
            .data = data.first(static_cast<std::size_t>(size)),
            .offset = block.write_offset
        });

        if (!result.has_value()) {
            return std::unexpected(result.error());
        }

        slices.push_back({
            .buffer = block.buffer.handle,
            .offset = block.write_offset,
            .size = size
        });

        data = data.subspan(static_cast<std::size_t>(size));
    }

    for (const auto& slice : slices) {
        auto& block = blocks[curr_block];
        block.write_offset += slice.size;
        if (block.write_offset == block.buffer.size) {
            ++curr_block;
        }
    }

    return slices;
}

auto VKStagingBufferAllocator::Reset() -> void {
    for (auto& block : blocks) block.write_offset = 0;
    curr_block = 0;
}

auto VKStagingBufferAllocator::Destroy(const VulkanDevice& device) -> void {
    for (auto& block : blocks) {
        vk_destroy_buffer(device, block.buffer);
    }
    blocks.clear();
    curr_block = 0;
}

}
