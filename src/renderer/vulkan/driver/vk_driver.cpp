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

namespace {

auto create_fence(const VulkanDevice& device) -> std::expected<VkFence, std::string> {
    auto create_info = VkFenceCreateInfo {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT
    };

    auto fence = VkFence {VK_NULL_HANDLE};
    auto result = vkCreateFence(device.handle, &create_info, nullptr, &fence);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to create fence: {}", string_VkResult(result)));
    }

    return fence;
}

auto destroy_fence(const VulkanDevice& device, VkFence fence) -> void {
    if (fence != VK_NULL_HANDLE) {
        vkDestroyFence(device.handle, fence, nullptr);
    }
}

auto allocate_graphics_command_buffer(const VulkanDevice& device) -> std::expected<VkCommandBuffer, std::string> {
    auto allocate_info = VkCommandBufferAllocateInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = device.graphics_command_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1
    };

    auto command_buffer = VkCommandBuffer {VK_NULL_HANDLE};
    auto result = vkAllocateCommandBuffers(device.handle, &allocate_info, &command_buffer);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to create graphics command buffer: {}", string_VkResult(result)));
    }

    return command_buffer;
}

}

auto vk_create_semaphore(const VulkanDevice& device) -> std::expected<VkSemaphore, std::string> {
    auto create_info = VkSemaphoreCreateInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
    };

    auto semaphore = VkSemaphore {VK_NULL_HANDLE};
    auto result = vkCreateSemaphore(device.handle, &create_info, nullptr, &semaphore);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to create semaphore: {}", string_VkResult(result)));
    }

    return semaphore;
}

auto vk_create_frame(const VulkanDevice& device) -> std::expected<VulkanFrame, std::string> {
    auto frame = VulkanFrame {};

    auto fence = create_fence(device);
    if (!fence.has_value()) {
        return std::unexpected(fence.error());
    }
    frame.in_flight = fence.value();

    auto semaphore = vk_create_semaphore(device);
    if (!semaphore.has_value()) {
        vk_destroy_frame(device, frame);
        return std::unexpected(semaphore.error());
    }
    frame.image_available = semaphore.value();

    auto command_buffer = allocate_graphics_command_buffer(device);
    if (!command_buffer.has_value()) {
        vk_destroy_frame(device, frame);
        return std::unexpected(command_buffer.error());
    }
    frame.command_buffer = command_buffer.value();

    return frame;
}

auto vk_acquire_next_image(const VulkanDevice& device, const VulkanSwapchain& swapchain, const VulkanFrame& frame) -> std::expected<std::optional<uint32_t>, std::string> {
    auto image = uint32_t {0};
    auto result = vkAcquireNextImageKHR(device.handle, swapchain.handle, UINT64_MAX, frame.image_available, VK_NULL_HANDLE, &image);
    if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) {
        return image;
    }

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        return std::nullopt;
    }

    return std::unexpected(std::format("Failed to acquire swapchain image: {}", string_VkResult(result)));
}

auto vk_begin_command_buffer(VkCommandBuffer command_buffer) -> std::expected<void, std::string> {
    auto begin_info = VkCommandBufferBeginInfo {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    auto result = vkBeginCommandBuffer(command_buffer, &begin_info);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to begin recording command: {}", string_VkResult(result)));
    }

    return {};
}

auto vk_end_command_buffer(VkCommandBuffer command_buffer) -> std::expected<void, std::string> {
    auto result = vkEndCommandBuffer(command_buffer);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to end recording commands: {}", string_VkResult(result)));
    }

    return {};
}

auto vk_submit_frame(const VulkanParamsSubmitFrame& params) -> std::expected<void, std::string> {
    auto submit_wait_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = params.frame.image_available,
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT
    };

    auto submit_signal_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = params.image.render_finished,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
    };

    auto submit_command_buffer_info = VkCommandBufferSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = params.frame.command_buffer
    };

    auto submit_info = VkSubmitInfo2 {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1u,
        .pWaitSemaphoreInfos = &submit_wait_info,
        .commandBufferInfoCount = 1u,
        .pCommandBufferInfos = &submit_command_buffer_info,
        .signalSemaphoreInfoCount = 1u,
        .pSignalSemaphoreInfos = &submit_signal_info
    };

    auto result = vkResetFences(params.device.handle, 1, &params.frame.in_flight);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to reset frame-in-flight fence: {}", string_VkResult(result)));
    }

    result = vkQueueSubmit2(params.device.graphics.handle, 1, &submit_info, params.frame.in_flight);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to submit graphics command buffer: {}", string_VkResult(result)));
    }

    return {};
}

auto vk_present(const VulkanDevice& device, const VulkanSwapchain& swapchain, uint32_t image_idx) -> std::expected<VulkanPresentationResult, std::string> {
    auto present_info = VkPresentInfoKHR {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &swapchain.images[image_idx].render_finished,
        .swapchainCount = 1,
        .pSwapchains = &swapchain.handle,
        .pImageIndices = &image_idx
    };

    auto result = vkQueuePresentKHR(device.present.handle, &present_info);

    if (result == VK_SUBOPTIMAL_KHR) return VulkanPresentationResult::Suboptimal;
    if (result == VK_ERROR_OUT_OF_DATE_KHR) return VulkanPresentationResult::OutOfDate;
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to present swapchain image: {}", string_VkResult(result)));
    }

    return VulkanPresentationResult::Presented;
}

auto vk_transition_image_layout(const VulkanParamsTransitionImageLayout& params) -> void {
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

auto vk_destroy_frame(const VulkanDevice& device, VulkanFrame& frame) -> void {
    if (frame.command_buffer != VK_NULL_HANDLE) {
        vkFreeCommandBuffers(device.handle, device.graphics_command_pool, 1, &frame.command_buffer);
    }

    vk_destroy_semaphore(device, frame.image_available);
    destroy_fence(device, frame.in_flight);

    frame = {};
}

auto vk_destroy_semaphore(const VulkanDevice& device, VkSemaphore semaphore) -> void {
    if (semaphore != VK_NULL_HANDLE) {
        vkDestroySemaphore(device.handle, semaphore, nullptr);
    }
}

}
