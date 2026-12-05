/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_driver.hpp"

#include <format>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

auto vk_allocate_command_buffer(const VulkanDevice& device, VkCommandPool pool) -> std::expected<VkCommandBuffer, std::string> {
    auto allocate_info = VkCommandBufferAllocateInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1
    };

    auto command_buffer = VkCommandBuffer {VK_NULL_HANDLE};
    auto result = vkAllocateCommandBuffers(device.handle, &allocate_info, &command_buffer);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to allocate command buffer: {}", string_VkResult(result)));
    }

    return command_buffer;
}

auto vk_free_command_buffer(const VulkanDevice& device, VkCommandPool pool, VkCommandBuffer command_buffer) -> void {
    if (command_buffer != VK_NULL_HANDLE) {
        vkFreeCommandBuffers(device.handle, pool, 1, &command_buffer);
    }
}

auto vk_submit_command_buffer(const VulkanParamsSubmitCommandBuffer& params) -> std::expected<void, std::string> {
    const auto wait_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = params.wait_semaphore,
        .stageMask = params.wait_stage
    };

    const auto signal_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = params.signal_semaphore,
        .stageMask = params.signal_stage
    };

    const auto command_buffer_info = VkCommandBufferSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = params.command_buffer
    };

    const auto submit_info = VkSubmitInfo2 {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = wait_info.semaphore ? 1u : 0u,
        .pWaitSemaphoreInfos = wait_info.semaphore ? &wait_info : nullptr,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &command_buffer_info,
        .signalSemaphoreInfoCount = signal_info.semaphore ? 1u : 0u,
        .pSignalSemaphoreInfos = signal_info.semaphore ? &signal_info : nullptr
    };

    const auto result = vkQueueSubmit2(params.queue, 1, &submit_info, params.fence);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to submit command buffer: {}", string_VkResult(result)));
    }

    return {};
}

auto vk_cmd_begin_recording(VkCommandBuffer command_buffer, VkCommandBufferUsageFlags flags) -> std::expected<void, std::string> {
    auto begin_info = VkCommandBufferBeginInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = flags
    };
    auto result = vkBeginCommandBuffer(command_buffer, &begin_info);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to begin recording command: {}", string_VkResult(result)));
    }

    return {};
}

auto vk_cmd_end_recording(VkCommandBuffer command_buffer) -> std::expected<void, std::string> {
    auto result = vkEndCommandBuffer(command_buffer);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to end recording commands: {}", string_VkResult(result)));
    }

    return {};
}

auto vk_cmd_transition_image_layout(const VulkanParamsTransitionImageLayout& params) -> void {
    auto barrier = VkImageMemoryBarrier2 {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = params.src_stage,
        .srcAccessMask = params.src_access,
        .dstStageMask = params.dst_stage,
        .dstAccessMask = params.dst_access,
        .oldLayout = params.old_layout,
        .newLayout = params.new_layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = params.image,
        .subresourceRange = {
            .aspectMask = params.aspect_mask,
            .baseMipLevel = params.base_level,
            .levelCount = params.level_count,
            .layerCount = params.layer_count
        }
    };

    auto dependency_info = VkDependencyInfo {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier
    };

    vkCmdPipelineBarrier2(params.command_buffer, &dependency_info);
}

}
