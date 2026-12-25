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

namespace {

auto aligned_capacity(const VKStagingBufferAllocator::Block& block, VkDeviceSize alignment) -> VkDeviceSize {
    const auto available = block.buffer.size - block.write_offset;
    const auto remainder = block.write_offset % alignment;
    const auto padding = remainder == 0 ? 0 : alignment - remainder;
    return padding < available ? available - padding : 0;
}

}

auto VKStagingBufferAllocator::Write(const VulkanDevice& device, std::span<const std::byte> data, VkDeviceSize alignment) -> VulkanResult<std::vector<Slice>> {
    if (alignment == 0) {
        return vk_error("Staging buffer write alignment must be greater than zero");
    }

    auto slices = std::vector<Slice> {};

    for (auto i = curr_block; !data.empty(); ++i) {
        if (i >= blocks.size()) {
            if (const auto result = AppendBlock(device, kBlockSize); !result.has_value()) {
                return std::unexpected(result.error());
            }
        }

        auto& block = blocks[i];
        const auto capacity = aligned_capacity(block, alignment);
        if (capacity == 0) {
            continue;
        }

        const auto size = static_cast<std::size_t>(std::min<VkDeviceSize>(data.size_bytes(), capacity));
        const auto slice = WriteSlice(device, block, block.buffer.size - capacity, data.first(size));
        if (!slice.has_value()) {
            return std::unexpected(slice.error());
        }

        slices.push_back(slice.value());

        data = data.subspan(size);
    }

    return slices;
}

auto VKStagingBufferAllocator::WriteContiguous(const VulkanDevice& device, std::span<const std::byte> data, VkDeviceSize alignment) -> VulkanResult<Slice> {
    if (alignment == 0) {
        return vk_error("Staging buffer write alignment must be greater than zero");
    }

    if (data.empty()) {
        return vk_error("Cannot write an empty contiguous staging buffer slice");
    }

    auto block_idx = blocks.size();
    auto block_capacity = VkDeviceSize {0};
    for (auto i = curr_block; i < blocks.size(); ++i) {
        const auto capacity = aligned_capacity(blocks[i], alignment);
        if (data.size_bytes() <= capacity && (block_idx == blocks.size() || capacity < block_capacity)) {
            block_idx = i;
            block_capacity = capacity;
            if (capacity == data.size_bytes()) {
                break;
            }
        }
    }

    if (block_idx == blocks.size()) {
        block_capacity = std::max<VkDeviceSize>(kBlockSize, data.size_bytes());
        if (const auto result = AppendBlock(device, block_capacity); !result.has_value()) {
            return std::unexpected(result.error());
        }
    }

    auto& block = blocks[block_idx];

    return WriteSlice(device, block, block.buffer.size - block_capacity, data);
}

auto VKStagingBufferAllocator::Reset(const VulkanDevice& device) -> void {
    auto retained_bytes = VkDeviceSize {0};
    auto retained_blocks = std::size_t {0};

    for (auto i = std::size_t {0}; i < blocks.size(); ++i) {
        auto& block = blocks[i];
        if (block.buffer.size > kMaxRetainedBytes - retained_bytes) {
            vk_destroy_buffer(device, block.buffer);
            continue;
        }

        retained_bytes += block.buffer.size;
        block.write_offset = 0;

        if (i != retained_blocks) {
            blocks[retained_blocks] = block;
        }
        ++retained_blocks;
    }

    blocks.resize(retained_blocks);
    curr_block = 0;
}

auto VKStagingBufferAllocator::Destroy(const VulkanDevice& device) -> void {
    for (auto& block : blocks) {
        vk_destroy_buffer(device, block.buffer);
    }
    blocks.clear();
    curr_block = 0;
}

auto VKStagingBufferAllocator::AppendBlock(const VulkanDevice& device, VkDeviceSize size) -> VulkanResult<void> {
    const auto result = vk_create_buffer({
        .device = device,
        .size = size,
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

    return {};
}

auto VKStagingBufferAllocator::WriteSlice(const VulkanDevice& device, Block& block, VkDeviceSize offset, std::span<const std::byte> data) -> VulkanResult<Slice> {
    const auto result = vk_copy_to_buffer({
        .device = device,
        .buffer = block.buffer,
        .data = data,
        .offset = offset
    });

    if (!result.has_value()) {
        return std::unexpected(result.error());
    }

    block.write_offset = offset + data.size_bytes();
    while (curr_block < blocks.size() && blocks[curr_block].write_offset == blocks[curr_block].buffer.size) {
        ++curr_block;
    }

    return Slice {
        .buffer = block.buffer.handle,
        .offset = offset,
        .size = data.size_bytes()
    };
}

}
