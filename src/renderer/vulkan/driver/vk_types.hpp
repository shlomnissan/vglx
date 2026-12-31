/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include <volk.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "vk_mem_alloc.h"

namespace vglx {

constexpr auto kVulkanTargetVersion = VK_API_VERSION_1_3;

struct VulkanPipelineProperties;
struct VulkanSurface;
struct VulkanSwapchainImage;

struct VulkanBlendState {
    bool enabled {false};
    VkBlendFactor src_color {VK_BLEND_FACTOR_ONE};
    VkBlendFactor dst_color {VK_BLEND_FACTOR_ZERO};
    VkBlendFactor src_alpha {VK_BLEND_FACTOR_ONE};
    VkBlendFactor dst_alpha {VK_BLEND_FACTOR_ZERO};

    auto operator==(const VulkanBlendState&) const -> bool = default;
};

struct VulkanBuffer {
    VkBuffer handle {VK_NULL_HANDLE};
    VkDeviceSize size {0u};
    VmaAllocation allocation {VK_NULL_HANDLE};
};

struct VulkanDevice {
    struct Features {
        bool fill_mode_non_solid {false};
        bool sampler_anisotropy {false};
    };

    struct Queue {
        VkQueue handle {VK_NULL_HANDLE};
        uint32_t family_index {0};
    };

    VkPhysicalDevice adapter {VK_NULL_HANDLE};
    VkDevice handle {VK_NULL_HANDLE};
    VmaAllocator allocator {nullptr};

    Queue graphics {};
    Queue compute {};
    Queue present {};

    VkCommandPool graphics_command_pool {VK_NULL_HANDLE};
    VkCommandPool compute_command_pool {VK_NULL_HANDLE};

    VkPhysicalDeviceProperties device_properties {};
    VkPhysicalDeviceDriverProperties driver_properties {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES
    };
    Features features {};
};

using VulkanDeviceFeatures = VulkanDevice::Features;

struct VulkanError {
    std::optional<VkResult> result {std::nullopt};
    std::string message;
};

struct VulkanFrame {
    VkCommandBuffer draw_command_buffer {VK_NULL_HANDLE};
    VkCommandBuffer upload_command_buffer {VK_NULL_HANDLE};
    VkFence in_flight {VK_NULL_HANDLE};
    VkSemaphore image_available {VK_NULL_HANDLE};
};

struct VulkanImage {
    VkImage handle {VK_NULL_HANDLE};
    VkImageView view {VK_NULL_HANDLE};
    VmaAllocation allocation {VK_NULL_HANDLE};
    VkFormat format {VK_FORMAT_UNDEFINED};
};

struct VulkanInstance {
    VkInstance handle {VK_NULL_HANDLE};
    VkDebugUtilsMessengerEXT debug_messenger {VK_NULL_HANDLE};
};

struct VulkanParamsAllocateDescriptorSet {
    const VulkanDevice& device;
    VkDescriptorPool pool;
    VkDescriptorSetLayout set_layout;
};

struct VulkanParamsBindDescriptorSet {
    VkCommandBuffer command_buffer;
    VkPipelineLayout pipeline_layout;
    VkDescriptorSet descriptor_set;
    uint32_t set_index;
};

struct VulkanParamsCopyBuffer {
    VkCommandBuffer command_buffer;
    VkBuffer src_buffer;
    VkBuffer dst_buffer;
    VkDeviceSize src_offset;
    VkDeviceSize dst_offset;
    VkDeviceSize size;
};

struct VulkanParamsCopyBufferToImage {
    VkCommandBuffer command_buffer;
    VkBuffer src_buffer;
    VkImage dst_image;
    VkDeviceSize src_offset;
    VkExtent2D extent;
    VkOffset2D dst_offset {};
    uint32_t mip_level {0};
};

struct VulkanParamsCopyToBuffer {
    const VulkanDevice& device;
    const VulkanBuffer& buffer;
    std::span<const std::byte> data;
    VkDeviceSize offset;
};

struct VulkanParamsCreateBuffer {
    const VulkanDevice& device;
    VkDeviceSize size;
    VkBufferUsageFlags usage;
    VmaAllocationCreateInfo allocation {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
};

struct VulkanParamsCreateDescriptorPool {
    const VulkanDevice& device;
    uint32_t max_sets {0};
    std::span<const VkDescriptorPoolSize> pool_sizes;
};

struct VulkanParamsCreateImage {
    const VulkanDevice& device;
    VkExtent2D extent;
    VkFormat format;
    VkImageUsageFlags usage;
    uint32_t mip_levels {1};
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

struct VulkanParamsCreatePipeline {
    const VulkanDevice& device;
    const VulkanPipelineProperties& properties;
    VkShaderModule vertex_module;
    VkShaderModule fragment_module;
    VkPipelineLayout pipeline_layout;
    std::span<const VkVertexInputBindingDescription> vertex_bindings;
    std::span<const VkVertexInputAttributeDescription> vertex_attributes;
    const VkSpecializationInfo* fragment_constants {nullptr};
    VkPipelineCache pipeline_cache {VK_NULL_HANDLE};
};

struct VulkanParamsCreatePipelineLayout {
    const VulkanDevice& device;
    std::span<const VkDescriptorSetLayout> set_layouts {};
    std::span<const VkPushConstantRange> push_constants {};
};

struct VulkanParamsCreateSwapchain {
    const VulkanDevice& device;
    const VulkanSurface& surface;
    VkExtent2D extent;
    bool vsync;
    VkSwapchainKHR old_swapchain {VK_NULL_HANDLE};
};

struct VulkanParamsGenerateMipmaps {
    VkCommandBuffer command_buffer;
    VkImage image;
    VkExtent2D extent;
    uint32_t mip_levels;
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

struct VulkanPipelineProperties {
    VkFormat color_format {VK_FORMAT_UNDEFINED};
    VkFormat depth_format {VK_FORMAT_UNDEFINED};
    VkPrimitiveTopology topology {VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkPolygonMode polygon_mode {VK_POLYGON_MODE_FILL};
    VkCullModeFlags cull_mode {VK_CULL_MODE_BACK_BIT};
    bool depth_test {false};
    bool depth_write {false};
    VkCompareOp depth_compare_op {VK_COMPARE_OP_ALWAYS};
    VulkanBlendState blend {};
    VkSampleCountFlagBits sample_count {VK_SAMPLE_COUNT_1_BIT};

    auto operator==(const VulkanPipelineProperties&) const -> bool = default;
};

enum class VulkanPresentationResult { Presented, Suboptimal, OutOfDate };

using VulkanQueue = VulkanDevice::Queue;

template<typename T>
using VulkanResult = std::expected<T, VulkanError>;

struct VulkanSamplerProperties {
    VkFilter min_filter;
    VkFilter mag_filter;
    VkSamplerMipmapMode mipmap_mode;
    VkSamplerAddressMode address_mode_u;
    VkSamplerAddressMode address_mode_v;
    float max_anisotropy;
    float max_lod;

    auto operator==(const VulkanSamplerProperties&) const -> bool = default;
};

struct VulkanSurface {
    VkSurfaceKHR handle {VK_NULL_HANDLE};
};

struct VulkanSurfaceProperties {
    VkSurfaceCapabilitiesKHR capabilities {};
    std::vector<VkSurfaceFormatKHR> formats {};
    std::vector<VkPresentModeKHR> present_modes {};
};

struct VulkanSwapchain {
    VkSwapchainKHR handle {VK_NULL_HANDLE};
    std::vector<VulkanSwapchainImage> images {};
    VkFormat format {VK_FORMAT_UNDEFINED};
    VkExtent2D extent {};
};

struct VulkanSwapchainImage {
    VkImage handle {VK_NULL_HANDLE};
    VkImageView view {VK_NULL_HANDLE};
    VkSemaphore render_finished {VK_NULL_HANDLE};
};

}
