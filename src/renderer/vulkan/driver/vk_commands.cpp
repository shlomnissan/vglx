/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_driver.hpp"

#include <array>

namespace vglx {

auto vk_allocate_command_buffer(const VulkanDevice& device, VkCommandPool pool) -> VulkanResult<VkCommandBuffer> {
    auto allocate_info = VkCommandBufferAllocateInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1
    };

    auto command_buffer = VkCommandBuffer {VK_NULL_HANDLE};
    auto result = vkAllocateCommandBuffers(device.handle, &allocate_info, &command_buffer);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to allocate command buffer");
    }

    return command_buffer;
}

auto vk_free_command_buffer(const VulkanDevice& device, VkCommandPool pool, VkCommandBuffer command_buffer) -> void {
    if (command_buffer != VK_NULL_HANDLE) {
        vkFreeCommandBuffers(device.handle, pool, 1, &command_buffer);
    }
}

auto vk_submit_command_buffer(const VulkanParamsSubmitCommandBuffer& params) -> VulkanResult<void> {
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
        return vk_error(result, "Failed to submit command buffer");
    }

    return {};
}

auto vk_command_submit_frame(const VulkanDevice& device, const VulkanFrame& frame, const VulkanSwapchainImage& image) -> VulkanResult<void> {
    const auto wait_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = frame.image_available,
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT
    };

    const auto signal_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = image.render_finished,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
    };

    const auto command_buffers = std::array {
        VkCommandBufferSubmitInfo {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = frame.upload_command_buffer
        },
        VkCommandBufferSubmitInfo {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = frame.draw_command_buffer
        }
    };

    const auto submit_info = VkSubmitInfo2 {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &wait_info,
        .commandBufferInfoCount = static_cast<uint32_t>(command_buffers.size()),
        .pCommandBufferInfos = command_buffers.data(),
        .signalSemaphoreInfoCount = 1,
        .pSignalSemaphoreInfos = &signal_info
    };

    const auto result = vkQueueSubmit2(device.graphics.handle, 1, &submit_info, frame.in_flight);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to submit frame");
    }

    return {};
}

auto vk_command_begin_recording(VkCommandBuffer command_buffer, VkCommandBufferUsageFlags flags) -> VulkanResult<void> {
    auto begin_info = VkCommandBufferBeginInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = flags
    };
    auto result = vkBeginCommandBuffer(command_buffer, &begin_info);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to begin recording command");
    }

    return {};
}

auto vk_command_end_recording(VkCommandBuffer command_buffer) -> VulkanResult<void> {
    auto result = vkEndCommandBuffer(command_buffer);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to end recording commands");
    }

    return {};
}

auto vk_command_copy_buffer(const VulkanParamsCopyBuffer& params) -> void {
    const auto before_copy_barrier = VkBufferMemoryBarrier2 {
        .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
        .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = params.dst_buffer,
        .offset = params.dst_offset,
        .size = params.size
    };

    const auto before_dependency = VkDependencyInfo {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .bufferMemoryBarrierCount = 1,
        .pBufferMemoryBarriers = &before_copy_barrier
    };

    vkCmdPipelineBarrier2(params.command_buffer, &before_dependency);

    const auto region = VkBufferCopy {
        .srcOffset = params.src_offset,
        .dstOffset = params.dst_offset,
        .size = params.size
    };

    vkCmdCopyBuffer(params.command_buffer, params.src_buffer, params.dst_buffer, 1, &region);

    const auto after_copy_barrier = VkBufferMemoryBarrier2 {
        .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
        .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = params.dst_buffer,
        .offset = params.dst_offset,
        .size = params.size
    };

    const auto after_dependency = VkDependencyInfo {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .bufferMemoryBarrierCount = 1,
        .pBufferMemoryBarriers = &after_copy_barrier
    };

    vkCmdPipelineBarrier2(params.command_buffer, &after_dependency);
}

auto vk_command_transition_image_layout(const VulkanParamsTransitionImageLayout& params) -> void {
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
