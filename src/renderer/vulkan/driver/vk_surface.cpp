/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"

namespace vglx {

auto vk_create_surface(VkSurfaceKHR handle) -> VulkanSurface {
    return VulkanSurface {.handle = handle};
}

auto vk_query_surface_properties(VkPhysicalDevice adapter, VkSurfaceKHR surface) -> VulkanResult<VulkanSurfaceProperties> {
    auto properties = VulkanSurfaceProperties {};
    auto result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(adapter, surface, &properties.capabilities);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to get surface capabilities");
    }

    auto format_count = uint32_t {0};

    do {
        result = vkGetPhysicalDeviceSurfaceFormatsKHR(adapter, surface, &format_count, nullptr);
        if (result != VK_SUCCESS) {
            return vk_error(result, "Failed to count surface formats");
        }

        properties.formats.resize(format_count);
        if (format_count == 0) break;

        result = vkGetPhysicalDeviceSurfaceFormatsKHR(adapter, surface, &format_count, properties.formats.data());
    } while (result == VK_INCOMPLETE);

    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to get surface formats");
    }

    properties.formats.resize(format_count);

    auto present_mode_count = uint32_t {0};

    do {
        result = vkGetPhysicalDeviceSurfacePresentModesKHR(adapter, surface, &present_mode_count, nullptr);
        if (result != VK_SUCCESS) {
            return vk_error(result, "Failed to count surface present modes");
        }

        properties.present_modes.resize(present_mode_count);
        if (present_mode_count == 0) break;

        result = vkGetPhysicalDeviceSurfacePresentModesKHR(adapter, surface, &present_mode_count, properties.present_modes.data());
    } while (result == VK_INCOMPLETE);

    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to get surface present modes");
    }

    properties.present_modes.resize(present_mode_count);

    return properties;
}

auto vk_destroy_surface(const VulkanInstance& instance, VulkanSurface& surface) -> void {
    if (instance.handle != VK_NULL_HANDLE && surface.handle != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance.handle, surface.handle, nullptr);
    }

    surface = {};
}

}
