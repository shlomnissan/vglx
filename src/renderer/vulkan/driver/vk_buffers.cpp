/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <format>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

auto vk_create_buffer(const VulkanParamsCreateBuffer& params) -> std::expected<VulkanBuffer, std::string> {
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
        return std::unexpected(std::format("Failed to allocate buffer data: {}", string_VkResult(result)));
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
