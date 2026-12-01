/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include <volk.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "vk_mem_alloc.h"

namespace vglx {

constexpr auto kVulkanTargetVersion = VK_API_VERSION_1_3;

struct VulkanInstance {
    VkInstance handle {VK_NULL_HANDLE};
    VkDebugUtilsMessengerEXT debug_messenger {VK_NULL_HANDLE};
};

struct VulkanQueue {
    VkQueue handle {VK_NULL_HANDLE};
    uint32_t family_index {0};
};

struct VulkanDeviceFeatures {
    bool synchronization2 {false};
    bool dynamic_rendering {false};
    bool sampler_anisotropy {false};
};

struct VulkanSurface {
    VkSurfaceKHR handle {VK_NULL_HANDLE};
};

struct VulkanSurfaceProperties {
    VkSurfaceCapabilitiesKHR capabilities {};
    std::vector<VkSurfaceFormatKHR> formats {};
    std::vector<VkPresentModeKHR> present_modes {};
};

struct VulkanDevice {
    VkPhysicalDevice adapter {VK_NULL_HANDLE};
    VkDevice handle {VK_NULL_HANDLE};
    VmaAllocator allocator {nullptr};

    VulkanQueue graphics {};
    VulkanQueue compute {};
    VulkanQueue present {};

    VkCommandPool graphics_command_pool {VK_NULL_HANDLE};
    VkCommandPool compute_command_pool {VK_NULL_HANDLE};

    VkPhysicalDeviceProperties properties {};
    VulkanDeviceFeatures features {};
};

struct VulkanSwapchainImage {
    VkImage handle {VK_NULL_HANDLE};
    VkImageView view {VK_NULL_HANDLE};
    VkSemaphore render_finished {VK_NULL_HANDLE};
};

struct VulkanSwapchain {
    VkSwapchainKHR handle {VK_NULL_HANDLE};
    std::vector<VulkanSwapchainImage> images {};
    VkFormat format {VK_FORMAT_UNDEFINED};
    VkExtent2D extent {};
};

struct VulkanFrame {
    VkCommandBuffer command_buffer {VK_NULL_HANDLE};
    VkFence in_flight {VK_NULL_HANDLE};
    VkSemaphore image_available {VK_NULL_HANDLE};
};

struct VulkanParamsCreateSwapchain {
    const VulkanDevice& device;
    const VulkanSurface& surface;
    VkExtent2D extent;
    bool vsync;
    VkSwapchainKHR old_swapchain {VK_NULL_HANDLE};
};

struct VulkanParamsSubmitFrame {
    const VulkanDevice& device;
    const VulkanFrame& frame;
    const VulkanSwapchainImage& image;
};

[[nodiscard]] auto vk_create_instance(std::span<const char* const> extensions) -> std::expected<VulkanInstance, std::string>;

[[nodiscard]] auto vk_create_surface(VkSurfaceKHR handle) -> VulkanSurface;

[[nodiscard]] auto vk_query_surface_properties(VkPhysicalDevice adapter, VkSurfaceKHR surface) -> std::expected<VulkanSurfaceProperties, std::string>;

[[nodiscard]] auto vk_create_device(const VulkanInstance& instance, const VulkanSurface& surface) -> std::expected<VulkanDevice, std::string>;

[[nodiscard]] auto vk_create_swapchain(const VulkanParamsCreateSwapchain& params) -> std::expected<std::optional<VulkanSwapchain>, std::string>;

[[nodiscard]] auto vk_create_semaphore(const VulkanDevice& device) -> std::expected<VkSemaphore, std::string>;

[[nodiscard]] auto vk_create_frame(const VulkanDevice& device) -> std::expected<VulkanFrame, std::string>;

[[nodiscard]] auto vk_acquire_next_image(const VulkanDevice& device, const VulkanSwapchain& swapchain, const VulkanFrame& frame) -> std::expected<std::optional<uint32_t>, std::string>;

[[nodiscard]] auto vk_begin_command_buffer(VkCommandBuffer command_buffer) -> std::expected<void, std::string>;

[[nodiscard]] auto vk_end_command_buffer(VkCommandBuffer command_buffer) -> std::expected<void, std::string>;

[[nodiscard]] auto vk_submit_frame(const VulkanParamsSubmitFrame& params) -> std::expected<void, std::string>;

auto vk_destroy_frame(const VulkanDevice& device, VulkanFrame& frame) -> void;

auto vk_destroy_semaphore(const VulkanDevice& device, VkSemaphore semaphore) -> void;

auto vk_destroy_swapchain(const VulkanDevice& device, VulkanSwapchain& swapchain) -> void;

auto vk_destroy_device(VulkanDevice& device) -> void;

auto vk_destroy_surface(const VulkanInstance& instance, VulkanSurface& surface) -> void;

auto vk_destroy_instance(VulkanInstance& instance) -> void;

}
