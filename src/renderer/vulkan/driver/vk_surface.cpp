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

auto vk_create_surface(VkSurfaceKHR handle) -> VulkanSurface {
    return VulkanSurface {.handle = handle};
}

auto vk_query_surface_properties(VkPhysicalDevice adapter, VkSurfaceKHR surface) -> std::expected<VulkanSurfaceProperties, std::string> {
    auto properties = VulkanSurfaceProperties {};
    auto result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(adapter, surface, &properties.capabilities);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to get surface capabilities: {}", string_VkResult(result)));
    }

    auto format_count = uint32_t {0};
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(adapter, surface, &format_count, nullptr);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to count surface formats: {}", string_VkResult(result)));
    }

    if (format_count > 0) {
        properties.formats.resize(format_count);
        result = vkGetPhysicalDeviceSurfaceFormatsKHR(adapter, surface, &format_count, properties.formats.data());
        if (result != VK_SUCCESS) {
            return std::unexpected(std::format("Failed to get surface formats: {}", string_VkResult(result)));
        }

        properties.formats.resize(format_count);
    }

    auto present_mode_count = uint32_t {0};
    result = vkGetPhysicalDeviceSurfacePresentModesKHR(adapter, surface, &present_mode_count, nullptr);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to count surface present modes: {}", string_VkResult(result)));
    }

    if (present_mode_count > 0) {
        properties.present_modes.resize(present_mode_count);
        result = vkGetPhysicalDeviceSurfacePresentModesKHR(adapter, surface, &present_mode_count, properties.present_modes.data());
        if (result != VK_SUCCESS) {
            return std::unexpected(std::format("Failed to get surface present modes: {}", string_VkResult(result)));
        }

        properties.present_modes.resize(present_mode_count);
    }

    return properties;
}

auto vk_destroy_surface(const VulkanInstance& instance, VulkanSurface& surface) -> void {
    if (instance.handle != VK_NULL_HANDLE && surface.handle != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance.handle, surface.handle, nullptr);
    }

    surface = {};
}

}
