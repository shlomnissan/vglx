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

auto vk_copy_data_to_buffer(const VulkanParamsCopyDataToBuffer& params) -> std::expected<void, std::string> {
    auto dst_size = params.destination.size;
    auto dst_offset = params.destination_offset;
    if (dst_offset > dst_size || params.data.size_bytes() > dst_size - dst_offset) {
        return std::unexpected("Failed to transfer: data size exceeds buffer capacity");
    }

    if (params.data.empty()) return {};

    auto staging_buffer = vk_create_buffer({
        .device = params.device,
        .size = params.data.size_bytes(),
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        .allocation = {
            .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO
        }
    });

    if (!staging_buffer.has_value()) {
        return std::unexpected(staging_buffer.error());
    }

    auto result = vmaCopyMemoryToAllocation(
        params.device.allocator,
        params.data.data(),
        staging_buffer.value().allocation,
        0,
        params.data.size_bytes()
    );

    if (result != VK_SUCCESS) {
        vk_destroy_buffer(params.device, staging_buffer.value());
        return std::unexpected(std::format("Failed to transfer data: {}", string_VkResult(result)));
    }

    auto command_pool = params.device.transfer_command_pool;
    auto command_buffer = vk_allocate_command_buffer(params.device, command_pool);
    if (!command_buffer.has_value()) {
        vk_destroy_buffer(params.device, staging_buffer.value());
        return std::unexpected(command_buffer.error());
    }

    auto command_result = vk_cmd_begin_recording(command_buffer.value(), VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    if (!command_result.has_value()) {
        vk_free_command_buffer(params.device, command_pool, command_buffer.value());
        vk_destroy_buffer(params.device, staging_buffer.value());
        return std::unexpected(command_result.error());
    }

    auto region = VkBufferCopy {
        .dstOffset = dst_offset,
        .size = params.data.size_bytes()
    };

    vkCmdCopyBuffer(
        command_buffer.value(),
        staging_buffer.value().handle,
        params.destination.handle,
        1,
        &region
    );

    command_result = vk_cmd_end_recording(command_buffer.value());
    if (!command_result.has_value()) {
        vk_free_command_buffer(params.device, command_pool, command_buffer.value());
        vk_destroy_buffer(params.device, staging_buffer.value());
        return std::unexpected(command_result.error());
    }

    command_result = vk_submit_command_buffer({params.device.graphics.handle, command_buffer.value()});
    if (!command_result.has_value()) {
        vk_free_command_buffer(params.device, command_pool, command_buffer.value());
        vk_destroy_buffer(params.device, staging_buffer.value());
        return std::unexpected(command_result.error());
    }

    result = vkQueueWaitIdle(params.device.graphics.handle);

    if (result == VK_SUCCESS || result == VK_ERROR_DEVICE_LOST) {
        // Other results leave the copy potentially in flight
        vk_free_command_buffer(params.device, command_pool, command_buffer.value());
        vk_destroy_buffer(params.device, staging_buffer.value());
    }

    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to wait for transfer commands: {}", string_VkResult(result)));
    }

    return {};
}

auto vk_destroy_buffer(const VulkanDevice& device, VulkanBuffer& buffer) -> void {
    if (buffer.handle && buffer.allocation) {
        vmaDestroyBuffer(device.allocator, buffer.handle, buffer.allocation);
    }

    buffer = {};
}

}
