/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_driver.hpp"

#include "renderer/vulkan/vk_shaders.hpp"

#include <format>
#include <utility>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

auto vk_create_fence(const VulkanDevice& device, VkFenceCreateFlags flags) -> VulkanResult<VkFence> {
    auto create_info = VkFenceCreateInfo {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = flags
    };

    auto fence = VkFence {VK_NULL_HANDLE};
    auto result = vkCreateFence(device.handle, &create_info, nullptr, &fence);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create fence");
    }

    return fence;
}

auto vk_destroy_fence(const VulkanDevice& device, VkFence fence) -> void {
    if (fence != VK_NULL_HANDLE) {
        vkDestroyFence(device.handle, fence, nullptr);
    }
}

auto vk_error(VkResult result, std::string_view message) -> std::unexpected<VulkanError> {
    return std::unexpected(VulkanError {
        .result = result,
        .message = std::format("{}: {}", message, string_VkResult(result))
    });
}

auto vk_error(std::string message) -> std::unexpected<VulkanError> {
    return std::unexpected(VulkanError {.message = std::move(message)});
}

auto vk_create_shader_module(const VulkanDevice& device, std::span<uint32_t> source) -> VulkanResult<VkShaderModule> {
    auto create_info = VkShaderModuleCreateInfo {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = source.size_bytes(),
        .pCode = source.data()
    };

    auto shader_module = VkShaderModule {VK_NULL_HANDLE};
    auto result = vkCreateShaderModule(device.handle, &create_info, nullptr, &shader_module);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create shader module");
    }

    return shader_module;
}

auto vk_create_semaphore(const VulkanDevice& device) -> VulkanResult<VkSemaphore> {
    auto create_info = VkSemaphoreCreateInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
    };

    auto semaphore = VkSemaphore {VK_NULL_HANDLE};
    auto result = vkCreateSemaphore(device.handle, &create_info, nullptr, &semaphore);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create semaphore");
    }

    return semaphore;
}

auto vk_create_frame(const VulkanDevice& device) -> VulkanResult<VulkanFrame> {
    auto frame = VulkanFrame {};

    auto fence = vk_create_fence(device, VK_FENCE_CREATE_SIGNALED_BIT);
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

    auto draw_command_buffer = vk_allocate_command_buffer(device, device.graphics_command_pool);
    if (!draw_command_buffer.has_value()) {
        vk_destroy_frame(device, frame);
        return std::unexpected(draw_command_buffer.error());
    }
    frame.draw_command_buffer = draw_command_buffer.value();

    auto upload_command_buffer = vk_allocate_command_buffer(device, device.graphics_command_pool);
    if (!upload_command_buffer.has_value()) {
        vk_destroy_frame(device, frame);
        return std::unexpected(upload_command_buffer.error());
    }
    frame.upload_command_buffer = upload_command_buffer.value();

    return frame;
}

auto vk_acquire_next_image(const VulkanDevice& device, const VulkanSwapchain& swapchain, const VulkanFrame& frame) -> VulkanResult<std::optional<uint32_t>> {
    auto image = uint32_t {0};
    auto result = vkAcquireNextImageKHR(device.handle, swapchain.handle, UINT64_MAX, frame.image_available, VK_NULL_HANDLE, &image);
    if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) {
        return image;
    }

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        return std::nullopt;
    }

    return vk_error(result, "Failed to acquire swapchain image");
}

auto vk_present(const VulkanDevice& device, const VulkanSwapchain& swapchain, uint32_t image_idx) -> VulkanResult<VulkanPresentationResult> {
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
        return vk_error(result, "Failed to present swapchain image");
    }

    return VulkanPresentationResult::Presented;
}

auto vk_destroy_frame(const VulkanDevice& device, VulkanFrame& frame) -> void {
    vk_free_command_buffer(device, device.graphics_command_pool, frame.upload_command_buffer);
    vk_free_command_buffer(device, device.graphics_command_pool, frame.draw_command_buffer);
    vk_destroy_semaphore(device, frame.image_available);
    vk_destroy_fence(device, frame.in_flight);

    frame = {};
}

auto vk_destroy_semaphore(const VulkanDevice& device, VkSemaphore semaphore) -> void {
    if (semaphore != VK_NULL_HANDLE) {
        vkDestroySemaphore(device.handle, semaphore, nullptr);
    }
}

}
