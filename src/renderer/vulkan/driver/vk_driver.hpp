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

struct VulkanPipeline {
    VkPipeline handle {VK_NULL_HANDLE};
    VkPipelineLayout layout {VK_NULL_HANDLE};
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

struct VulkanParamsCreatePipeline {
    const VulkanDevice& device;
    VkFormat color_format;
};

struct VulkanParamsSubmitFrame {
    const VulkanDevice& device;
    const VulkanFrame& frame;
    const VulkanSwapchainImage& image;
};

struct VulkanParamsTransitionImageLayout {
    VkImage image;
    VkCommandBuffer command_buffer;
    VkImageLayout old_layout {VK_IMAGE_LAYOUT_UNDEFINED};
    VkImageLayout new_layout {VK_IMAGE_LAYOUT_UNDEFINED};
    VkPipelineStageFlags2 src_stage {VK_PIPELINE_STAGE_2_NONE};
    VkAccessFlags2 src_access {VK_ACCESS_2_NONE};
    VkPipelineStageFlags2 dst_stage {VK_PIPELINE_STAGE_2_NONE};
    VkAccessFlags2 dst_access {VK_ACCESS_2_NONE};
    VkImageAspectFlags aspect_mask {VK_IMAGE_ASPECT_COLOR_BIT};
    uint32_t base_level {0};
    uint32_t level_count {VK_REMAINING_MIP_LEVELS};
    uint32_t layer_count {VK_REMAINING_ARRAY_LAYERS};
};

enum class VulkanPresentationResult { Presented, Suboptimal, OutOfDate };

auto vk_create_instance(std::span<const char* const> extensions) -> std::expected<VulkanInstance, std::string>;

auto vk_create_surface(VkSurfaceKHR handle) -> VulkanSurface;

auto vk_query_surface_properties(VkPhysicalDevice adapter, VkSurfaceKHR surface) -> std::expected<VulkanSurfaceProperties, std::string>;

auto vk_create_device(const VulkanInstance& instance, const VulkanSurface& surface) -> std::expected<VulkanDevice, std::string>;

auto vk_create_swapchain(const VulkanParamsCreateSwapchain& params) -> std::expected<std::optional<VulkanSwapchain>, std::string>;

auto vk_create_semaphore(const VulkanDevice& device) -> std::expected<VkSemaphore, std::string>;

auto vk_create_frame(const VulkanDevice& device) -> std::expected<VulkanFrame, std::string>;

auto vk_create_pipeline(const VulkanParamsCreatePipeline& params) -> std::expected<VulkanPipeline, std::string>;

auto vk_acquire_next_image(const VulkanDevice& device, const VulkanSwapchain& swapchain, const VulkanFrame& frame) -> std::expected<std::optional<uint32_t>, std::string>;

auto vk_submit_frame(const VulkanParamsSubmitFrame& params) -> std::expected<void, std::string>;

auto vk_present(const VulkanDevice& device, const VulkanSwapchain& swapchain, uint32_t image_idx) -> std::expected<VulkanPresentationResult, std::string>;

auto vk_cmd_begin_recording(VkCommandBuffer command_buffer) -> std::expected<void, std::string>;

auto vk_cmd_end_recording(VkCommandBuffer command_buffer) -> std::expected<void, std::string>;

auto vk_cmd_transition_image_layout(const VulkanParamsTransitionImageLayout& params) -> void;

auto vk_destroy_pipeline(const VulkanDevice& device, VulkanPipeline& pipeline) -> void;

auto vk_destroy_frame(const VulkanDevice& device, VulkanFrame& frame) -> void;

auto vk_destroy_semaphore(const VulkanDevice& device, VkSemaphore semaphore) -> void;

auto vk_destroy_swapchain(const VulkanDevice& device, VulkanSwapchain& swapchain) -> void;

auto vk_destroy_device(VulkanDevice& device) -> void;

auto vk_destroy_surface(const VulkanInstance& instance, VulkanSurface& surface) -> void;

auto vk_destroy_instance(VulkanInstance& instance) -> void;

}
