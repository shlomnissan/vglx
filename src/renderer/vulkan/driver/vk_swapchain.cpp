/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"

namespace vglx {

namespace {

auto destroy_semaphore(const VulkanDevice& device, VkSemaphore semaphore) -> void {
    if (semaphore != VK_NULL_HANDLE) {
        vkDestroySemaphore(device.handle, semaphore, nullptr);
    }
}

auto destroy_image_view(const VulkanDevice& device, VkImageView image_view) -> void {
    if (image_view != VK_NULL_HANDLE) {
        vkDestroyImageView(device.handle, image_view, nullptr);
    }
}

}

auto vk_create_swapchain(const VulkanSwapchainCreateInfo& create_info) -> std::expected<VulkanSwapchain, std::string> {
    const auto result = vk_query_surface_properties(create_info.device.adapter, create_info.surface.handle);
    if (!result.has_value()) {
        return std::unexpected(result.error());
    }

    const auto& properties = result.value();
    if (properties.formats.empty() || properties.present_modes.empty()) {
        return std::unexpected("No surface formats or present modes available for swapchain creation");
    }

    return std::unexpected("Vulkan swapchain creation is not implemented");
}

auto vk_destroy_swapchain(const VulkanDevice& device, VulkanSwapchain& swapchain) -> void {
    for (const auto& image : swapchain.images) {
        destroy_semaphore(device, image.render_finished);
        destroy_image_view(device, image.view);
    }

    vkDestroySwapchainKHR(device.handle, swapchain.handle, nullptr);

    swapchain = {};
}

}
