/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <limits>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

namespace {

constexpr auto kPreferredFormat = VK_FORMAT_B8G8R8A8_SRGB;
constexpr auto kPreferredColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
constexpr auto kPreferredPresentModeVSyncOff = VK_PRESENT_MODE_IMMEDIATE_KHR;
constexpr auto kPreferredPresentModeVSyncOn = VK_PRESENT_MODE_MAILBOX_KHR;
constexpr auto kPreferredCompositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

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

auto vk_create_swapchain(const VulkanCreateSwapchainParams& params) -> std::expected<std::optional<VulkanSwapchain>, std::string> {
    if (params.extent.width == 0 || params.extent.height == 0) {
        return std::nullopt;
    }

    auto properties = VulkanSurfaceProperties {};
    if (auto result = vk_query_surface_properties(params.device.adapter, params.surface.handle); result.has_value()) {
        properties = std::move(result.value());
    } else {
        return std::unexpected(result.error());
    }

    if (properties.formats.empty() || properties.present_modes.empty()) {
        return std::unexpected("No surface formats or present modes available for swapchain creation");
    }

    auto selected_format = properties.formats.front();
    for (const auto& format : properties.formats) {
        if (format.format == kPreferredFormat && format.colorSpace == kPreferredColorSpace) {
            selected_format = format;
            break;
        }
    }

    auto selected_present_mode = VK_PRESENT_MODE_FIFO_KHR;
    for (const auto& present_mode : properties.present_modes) {
        if (params.vsync && present_mode ==
            kPreferredPresentModeVSyncOn) {
            selected_present_mode = present_mode;
            break;
        }
        if (!params.vsync && present_mode == kPreferredPresentModeVSyncOff) {
            selected_present_mode = present_mode;
            break;
        }
    }

    const auto& capabilities = properties.capabilities;

    auto selected_extent = capabilities.currentExtent;
    if (capabilities.currentExtent.width == std::numeric_limits<uint32_t>::max()) {
        selected_extent.width = std::clamp(
            params.extent.width,
            capabilities.minImageExtent.width,
            capabilities.maxImageExtent.width
        );
        selected_extent.height = std::clamp(
            params.extent.height,
            capabilities.minImageExtent.height,
            capabilities.maxImageExtent.height
        );
    }

    if (selected_extent.width == 0 || selected_extent.height == 0) {
        return std::nullopt;
    }

    auto selected_image_count = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0) {
        selected_image_count = std::min(selected_image_count, capabilities.maxImageCount);
    }

    auto selected_composite_alpha = std::optional<VkCompositeAlphaFlagBitsKHR> {};
    for (const auto alpha : {
        kPreferredCompositeAlpha,
        VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
        VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
        VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
    }) {
        if ((capabilities.supportedCompositeAlpha & alpha) != 0) {
            selected_composite_alpha = alpha;
            break;
        }
    }

    if (!selected_composite_alpha.has_value()) {
        return std::unexpected("No supported composite alpha mode for swapchain creation");
    }

    auto create_info = VkSwapchainCreateInfoKHR {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = params.surface.handle,
        .minImageCount = selected_image_count,
        .imageFormat = selected_format.format,
        .imageColorSpace = selected_format.colorSpace,
        .imageExtent = selected_extent,
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = capabilities.currentTransform,
        .compositeAlpha = selected_composite_alpha.value(),
        .presentMode = selected_present_mode,
        .clipped = VK_TRUE,
        .oldSwapchain = params.old_swapchain
    };

    const auto queue_family_indices = std::array {
        params.device.graphics.family_index,
        params.device.present.family_index
    };

    if (queue_family_indices[0] != queue_family_indices[1]) {
        create_info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        create_info.queueFamilyIndexCount = static_cast<uint32_t>(queue_family_indices.size());
        create_info.pQueueFamilyIndices = queue_family_indices.data();
    }

    auto swapchain = VulkanSwapchain {
        .format = selected_format.format,
        .extent = selected_extent
    };

    auto result = vkCreateSwapchainKHR(params.device.handle, &create_info, nullptr, &swapchain.handle);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to create swapchain: {}", string_VkResult(result)));
    }

    // TODO: create images

    vk_destroy_swapchain(params.device, swapchain);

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
