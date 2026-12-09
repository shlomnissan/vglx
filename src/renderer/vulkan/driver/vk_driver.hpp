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
#include <string_view>
#include <vector>

#include "vk_mem_alloc.h"

namespace vglx {

constexpr auto kVulkanTargetVersion = VK_API_VERSION_1_3;

struct VulkanError {
    std::optional<VkResult> result {std::nullopt};
    std::string message;
};

template<typename T>
using VulkanResult = std::expected<T, VulkanError>;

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

    VkPhysicalDeviceProperties device_properties {};
    VkPhysicalDeviceDriverProperties driver_properties {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES
    };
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
    VkCommandBuffer draw_command_buffer {VK_NULL_HANDLE};
    VkCommandBuffer upload_command_buffer {VK_NULL_HANDLE};
    VkFence in_flight {VK_NULL_HANDLE};
    VkSemaphore image_available {VK_NULL_HANDLE};
};

struct VulkanBuffer {
    VkBuffer handle {VK_NULL_HANDLE};
    VkDeviceSize size {0u};
    VmaAllocation allocation {VK_NULL_HANDLE};
};

struct VulkanImage {
    VkImage handle {VK_NULL_HANDLE};
    VkImageView view {VK_NULL_HANDLE};
    VmaAllocation allocation {VK_NULL_HANDLE};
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
    VkSampleCountFlagBits sample_count {VK_SAMPLE_COUNT_1_BIT};
};

struct VulkanParamsCreateImage {
    const VulkanDevice& device;
    VkExtent2D extent;
    VkFormat format;
    VkImageUsageFlags usage;
    VkSampleCountFlagBits sample_count {VK_SAMPLE_COUNT_1_BIT};
    VkImageAspectFlags aspect_flags {VK_IMAGE_ASPECT_COLOR_BIT};
    VmaAllocationCreateInfo allocation {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
};

struct VulkanParamsCreateImageView {
    const VulkanDevice& device;
    VkImage image;
    VkFormat format;
    VkImageAspectFlags aspect_flags {VK_IMAGE_ASPECT_COLOR_BIT};
    uint32_t mip_levels {1};
};

struct VulkanParamsSubmitCommandBuffer {
    VkQueue queue;
    VkCommandBuffer command_buffer;
    VkSemaphore wait_semaphore {VK_NULL_HANDLE};
    VkPipelineStageFlags2 wait_stage {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
    VkSemaphore signal_semaphore {VK_NULL_HANDLE};
    VkPipelineStageFlags2 signal_stage {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
    VkFence fence {VK_NULL_HANDLE};
};

struct VulkanParamsCreateBuffer {
    const VulkanDevice& device;
    VkDeviceSize size;
    VkBufferUsageFlags usage;
    VmaAllocationCreateInfo allocation {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
};

struct VulkanParamsCopyBuffer {
    VkCommandBuffer command_buffer;
    VkBuffer src_buffer;
    VkBuffer dst_buffer;
    VkDeviceSize src_offset;
    VkDeviceSize dst_offset;
    VkDeviceSize size;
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

auto vk_error(VkResult result, std::string_view message) -> std::unexpected<VulkanError>;

auto vk_error(std::string message) -> std::unexpected<VulkanError>;

auto vk_create_instance(std::span<const char* const> extensions) -> VulkanResult<VulkanInstance>;

auto vk_create_surface(VkSurfaceKHR handle) -> VulkanSurface;

auto vk_query_surface_properties(VkPhysicalDevice adapter, VkSurfaceKHR surface) -> VulkanResult<VulkanSurfaceProperties>;

auto vk_create_device(const VulkanInstance& instance, const VulkanSurface& surface) -> VulkanResult<VulkanDevice>;

auto vk_create_swapchain(const VulkanParamsCreateSwapchain& params) -> VulkanResult<std::optional<VulkanSwapchain>>;

auto vk_create_semaphore(const VulkanDevice& device) -> VulkanResult<VkSemaphore>;

auto vk_create_fence(const VulkanDevice& device, VkFenceCreateFlags flags = {}) -> VulkanResult<VkFence>;

auto vk_create_frame(const VulkanDevice& device) -> VulkanResult<VulkanFrame>;

auto vk_create_pipeline(const VulkanParamsCreatePipeline& params) -> VulkanResult<VulkanPipeline>;

auto vk_create_buffer(const VulkanParamsCreateBuffer& params) -> VulkanResult<VulkanBuffer>;

auto vk_create_image(const VulkanParamsCreateImage& params) -> VulkanResult<VulkanImage>;

auto vk_create_image_view(const VulkanParamsCreateImageView& params) -> VulkanResult<VkImageView>;

auto vk_acquire_next_image(const VulkanDevice& device, const VulkanSwapchain& swapchain, const VulkanFrame& frame) -> VulkanResult<std::optional<uint32_t>>;

auto vk_present(const VulkanDevice& device, const VulkanSwapchain& swapchain, uint32_t image_idx) -> VulkanResult<VulkanPresentationResult>;

auto vk_allocate_command_buffer(const VulkanDevice& device, VkCommandPool pool) -> VulkanResult<VkCommandBuffer>;

auto vk_free_command_buffer(const VulkanDevice& device, VkCommandPool pool, VkCommandBuffer command_buffer) -> void;

auto vk_submit_command_buffer(const VulkanParamsSubmitCommandBuffer& params) -> VulkanResult<void>;

auto vk_command_submit_frame(const VulkanDevice& device, const VulkanFrame& frame, const VulkanSwapchainImage& image) -> VulkanResult<void>;

auto vk_command_begin_recording(VkCommandBuffer command_buffer, VkCommandBufferUsageFlags flags = {}) -> VulkanResult<void>;

auto vk_command_end_recording(VkCommandBuffer command_buffer) -> VulkanResult<void>;

auto vk_command_copy_buffer(const VulkanParamsCopyBuffer& params) -> void;

auto vk_command_transition_image_layout(const VulkanParamsTransitionImageLayout& params) -> void;

auto vk_destroy_pipeline(const VulkanDevice& device, VulkanPipeline& pipeline) -> void;

auto vk_destroy_frame(const VulkanDevice& device, VulkanFrame& frame) -> void;

auto vk_destroy_semaphore(const VulkanDevice& device, VkSemaphore semaphore) -> void;

auto vk_destroy_fence(const VulkanDevice& device, VkFence fence) -> void;

auto vk_destroy_swapchain(const VulkanDevice& device, VulkanSwapchain& swapchain) -> void;

auto vk_destroy_device(VulkanDevice& device) -> void;

auto vk_destroy_surface(const VulkanInstance& instance, VulkanSurface& surface) -> void;

auto vk_destroy_instance(VulkanInstance& instance) -> void;

auto vk_destroy_buffer(const VulkanDevice& device, VulkanBuffer& buffer) -> void;

auto vk_destroy_image(const VulkanDevice& device, VulkanImage& image) -> void;

auto vk_destroy_image_view(const VulkanDevice& device, VkImageView image_view) -> void;

}
