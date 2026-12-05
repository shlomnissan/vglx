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

    auto command_buffer = vk_allocate_command_buffer(device, device.graphics_command_pool);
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

auto vk_destroy_frame(const VulkanDevice& device, VulkanFrame& frame) -> void {
    vk_free_command_buffer(device, device.graphics_command_pool, frame.command_buffer);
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
