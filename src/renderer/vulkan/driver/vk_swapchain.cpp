/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "utilities/logger.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <span>
#include <utility>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

namespace {

constexpr auto kPreferredCompositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

auto select_surface_format(std::span<const VkSurfaceFormatKHR> formats) -> VkSurfaceFormatKHR {
    for (const auto preferred : {VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_SRGB}) {
        for (const auto& format : formats) {
            if (format.format == preferred && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                return format;
            }
        }
    }

    const auto fallback = formats.front();
    Logger::LogOnce(
        LogLevel::Warning,
        "No preferred sRGB swapchain format available. Using {} with {}",
        string_VkFormat(fallback.format),
        string_VkColorSpaceKHR(fallback.colorSpace)
    );

    return fallback;
}

}

auto vk_create_swapchain(const VulkanParamsCreateSwapchain& params) -> VulkanResult<std::optional<VulkanSwapchain>> {
    if (params.extent.width == 0 || params.extent.height == 0) {
        return std::nullopt;
    }

    if (params.old_swapchain != VK_NULL_HANDLE) {
        auto result = vkDeviceWaitIdle(params.device.handle);
        if (result != VK_SUCCESS) {
            return vk_error(result, "Failed to wait on device during swapchain recreation");
        }
    }

    const auto& device = params.device;

    auto properties = VulkanSurfaceProperties {};
    if (auto result = vk_query_surface_properties(device.adapter, params.surface.handle); result.has_value()) {
        properties = std::move(result.value());
    } else {
        return std::unexpected(result.error());
    }

    if (properties.formats.empty() || properties.present_modes.empty()) {
        return vk_error("No surface formats or present modes available for swapchain creation");
    }

    auto selected_present_mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!params.vsync) {
        for (const auto present_mode : {VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR}) {
            if (std::ranges::contains(properties.present_modes, present_mode)) {
                selected_present_mode = present_mode;
                break;
            }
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
        return vk_error("No supported composite alpha mode for swapchain creation");
    }

    const auto selected_format = select_surface_format(properties.formats);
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
        device.graphics.family_index,
        device.present.family_index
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

    auto result = vkCreateSwapchainKHR(device.handle, &create_info, nullptr, &swapchain.handle);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create swapchain");
    }

    auto image_count = uint32_t {0};
    result = vkGetSwapchainImagesKHR(device.handle, swapchain.handle, &image_count, nullptr);
    if (result != VK_SUCCESS) {
        vk_destroy_swapchain(device, swapchain);
        return vk_error(result, "Failed to count swapchain images");
    }

    auto images = std::vector<VkImage>(image_count);
    if (image_count > 0) {
        result = vkGetSwapchainImagesKHR(device.handle, swapchain.handle, &image_count, images.data());
        if (result != VK_SUCCESS) {
            vk_destroy_swapchain(device, swapchain);
            return vk_error(result, "Failed to retrieve swapchain images");
        }
    }

    if (image_count == 0) {
        vk_destroy_swapchain(device, swapchain);
        return vk_error("Vulkan swapchain contains no images");
    }

    swapchain.images.resize(image_count);

    for (size_t i = 0; i < swapchain.images.size(); ++i) {
        auto& image = swapchain.images[i];
        image.handle = images[i];

        auto semaphore = vk_create_semaphore(device);
        if (!semaphore.has_value()) {
            vk_destroy_swapchain(device, swapchain);
            return std::unexpected(semaphore.error());
        }

        image.render_finished = semaphore.value();

        auto image_view = vk_create_image_view({
            .device = device,
            .image = image.handle,
            .format = swapchain.format,
            .aspect_flags = VK_IMAGE_ASPECT_COLOR_BIT,
            .mip_levels = 1
        });

        if (!image_view.has_value()) {
            vk_destroy_swapchain(device, swapchain);
            return std::unexpected(image_view.error());
        }

        image.view = image_view.value();
        vk_set_debug_name(device, VK_OBJECT_TYPE_IMAGE, image.handle, "Swapchain[{}]", i);
        vk_set_debug_name(device, VK_OBJECT_TYPE_IMAGE_VIEW, image.view, "Swapchain[{}] View", i);
    }

    return swapchain;
}

auto vk_destroy_swapchain(const VulkanDevice& device, VulkanSwapchain& swapchain) -> void {
    for (const auto& image : swapchain.images) {
        vk_destroy_semaphore(device, image.render_finished);
        vk_destroy_image_view(device, image.view);
    }

    vkDestroySwapchainKHR(device.handle, swapchain.handle, nullptr);

    swapchain = {};
}

}
