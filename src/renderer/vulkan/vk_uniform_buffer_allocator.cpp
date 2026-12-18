/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_uniform_buffer_allocator.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

#include "utilities/assert.hpp"

namespace vglx {

namespace {

auto create_buffer(const VulkanDevice& device, VkDeviceSize size) -> VulkanResult<VulkanBuffer> {
    return vk_create_buffer({
        .device = device,
        .size = size,
        .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
        .allocation = {
            .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO
        }
    });
}

}

auto VKUniformBufferAllocator::Write(const VulkanDevice& device, std::span<const std::byte> data) -> VulkanResult<Slice> {
    VGLX_ASSERT(alignment != 0, "Alignment must be set before writing");
    VGLX_ASSERT(block_size != 0, "Block size must be set before writing");

    if (data.empty()) {
        return vk_error("Uniform buffer allocator error: attempting to allocate with empty data");
    }

    if (data.size_bytes() > block_size) {
        return vk_error("Uniform buffer allocator error: data cannot exceed the maximum uniform buffer range");
    }

    auto idx = curr_block;

    if (idx < blocks.size() && blocks[idx].write_offset > block_size - data.size_bytes()) {
        ++idx;
    }

    if (idx == blocks.size()) {
        auto result = create_buffer(device, block_size);
        if (!result.has_value()) return std::unexpected(result.error());
        blocks.emplace_back(result.value());
    }

    auto& block = blocks[idx];
    const auto offset = block.write_offset;

    auto result = vk_copy_to_buffer({
        .device = device,
        .buffer = block.buffer,
        .data = data,
        .offset = offset
    });

    if (!result.has_value()) {
        return std::unexpected(result.error());
    }

    curr_block = idx;
    block.write_offset += (data.size_bytes() + alignment - 1) / alignment * alignment;

    return Slice {
        .buffer = block.buffer.handle,
        .size = data.size_bytes(),
        .offset = offset
    };
}

auto VKUniformBufferAllocator::Reset() -> void {
    for (auto& block : blocks) {
        block.write_offset = 0;
    }
    curr_block = 0;
}

auto VKUniformBufferAllocator::Destroy(const VulkanDevice& device) -> void {
    for (auto& block : blocks) {
        vk_destroy_buffer(device, block.buffer);
    }
    blocks.clear();
    curr_block = 0;
}

}
