/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"

namespace vglx {

auto vk_copy_to_buffer(const VulkanParamsCopyToBuffer& params) -> VulkanResult<void> {
    auto result = vmaCopyMemoryToAllocation(
        params.device.allocator,
        params.data.data(),
        params.buffer.allocation,
        params.offset,
        params.data.size_bytes()
    );

    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to copy data to buffer");
    }

    return {};
}

auto vk_create_buffer(const VulkanParamsCreateBuffer& params) -> VulkanResult<VulkanBuffer> {
    auto create_info = VkBufferCreateInfo {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = params.size,
        .usage = params.usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE
    };

    auto buffer = VulkanBuffer {.size = params.size};

    auto result = vmaCreateBuffer(
        params.device.allocator,
        &create_info,
        &params.allocation,
        &buffer.handle,
        &buffer.allocation,
        nullptr
    );

    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to allocate buffer data");
    }

    return buffer;
}

auto vk_destroy_buffer(const VulkanDevice& device, VulkanBuffer& buffer) -> void {
    if (buffer.handle && buffer.allocation) {
        vmaDestroyBuffer(device.allocator, buffer.handle, buffer.allocation);
    }

    buffer = {};
}

}
