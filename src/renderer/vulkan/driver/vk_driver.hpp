/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vk_types.hpp"

#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace vglx {

auto vk_acquire_next_image(const VulkanDevice& device, const VulkanSwapchain& swapchain, const VulkanFrame& frame) -> VulkanResult<std::optional<uint32_t>>;

auto vk_allocate_command_buffer(const VulkanDevice& device, VkCommandPool pool) -> VulkanResult<VkCommandBuffer>;

auto vk_allocate_descriptor_set(const VulkanParamsAllocateDescriptorSet& params) -> VulkanResult<VkDescriptorSet>;

auto vk_command_begin_debug_label(VkCommandBuffer command_buffer, const char* name) -> void;

auto vk_command_begin_recording(VkCommandBuffer command_buffer, VkCommandBufferUsageFlags flags = {}) -> VulkanResult<void>;

auto vk_command_bind_descriptor_set(const VulkanParamsBindDescriptorSet& params) -> void;

auto vk_command_clear_color_image(VkCommandBuffer command_buffer, VkImage image, const VkClearColorValue& color) -> void;

auto vk_command_copy_buffer(const VulkanParamsCopyBuffer& params) -> void;

auto vk_command_copy_buffer_to_image(const VulkanParamsCopyBufferToImage& params) -> void;

auto vk_command_end_debug_label(VkCommandBuffer command_buffer) -> void;

auto vk_command_end_recording(VkCommandBuffer command_buffer) -> VulkanResult<void>;

auto vk_command_generate_mipmaps(const VulkanParamsGenerateMipmaps& params) -> void;

auto vk_command_submit_frame(const VulkanDevice& device, const VulkanFrame& frame, const VulkanSwapchainImage& image) -> VulkanResult<void>;

auto vk_command_transition_image_layout(const VulkanParamsTransitionImageLayout& params) -> void;

auto vk_copy_to_buffer(const VulkanParamsCopyToBuffer& params) -> VulkanResult<void>;

auto vk_create_buffer(const VulkanParamsCreateBuffer& params) -> VulkanResult<VulkanBuffer>;

auto vk_create_descriptor_set_layout(const VulkanDevice& device, std::span<const VkDescriptorSetLayoutBinding> bindings) -> VulkanResult<VkDescriptorSetLayout>;

auto vk_create_device(const VulkanInstance& instance, const VulkanSurface& surface) -> VulkanResult<VulkanDevice>;

auto vk_create_descriptor_pool(const VulkanParamsCreateDescriptorPool& params) -> VulkanResult<VkDescriptorPool>;

auto vk_create_fence(const VulkanDevice& device, VkFenceCreateFlags flags = {}) -> VulkanResult<VkFence>;

auto vk_create_frame(const VulkanDevice& device) -> VulkanResult<VulkanFrame>;

auto vk_create_image(const VulkanParamsCreateImage& params) -> VulkanResult<VulkanImage>;

auto vk_create_image_view(const VulkanParamsCreateImageView& params) -> VulkanResult<VkImageView>;

auto vk_create_instance(std::span<const char* const> extensions) -> VulkanResult<VulkanInstance>;

auto vk_create_pipeline(const VulkanParamsCreatePipeline& params) -> VulkanResult<VkPipeline>;

auto vk_create_pipeline_cache(const VulkanDevice& device) -> VulkanResult<VkPipelineCache>;

auto vk_create_pipeline_layout(const VulkanParamsCreatePipelineLayout& params) -> VulkanResult<VkPipelineLayout>;

auto vk_create_sampler(const VulkanDevice& device, const VulkanSamplerProperties& properties) -> VulkanResult<VkSampler>;

auto vk_create_semaphore(const VulkanDevice& device) -> VulkanResult<VkSemaphore>;

auto vk_create_shader_module(const VulkanDevice& device, std::span<uint32_t> source) -> VulkanResult<VkShaderModule>;

auto vk_create_surface(VkSurfaceKHR handle) -> VulkanSurface;

auto vk_create_swapchain(const VulkanParamsCreateSwapchain& params) -> VulkanResult<std::optional<VulkanSwapchain>>;

auto vk_destroy_buffer(const VulkanDevice& device, VulkanBuffer& buffer) -> void;

auto vk_destroy_descriptor_set_layout(const VulkanDevice& device, VkDescriptorSetLayout set_layout) -> void;

auto vk_destroy_device(VulkanDevice& device) -> void;

auto vk_destroy_descriptor_pool(const VulkanDevice& device, VkDescriptorPool descriptor_pool) -> void;

auto vk_destroy_fence(const VulkanDevice& device, VkFence fence) -> void;

auto vk_destroy_frame(const VulkanDevice& device, VulkanFrame& frame) -> void;

auto vk_destroy_image(const VulkanDevice& device, VulkanImage& image) -> void;

auto vk_destroy_image_view(const VulkanDevice& device, VkImageView image_view) -> void;

auto vk_destroy_instance(VulkanInstance& instance) -> void;

auto vk_destroy_pipeline(const VulkanDevice& device, VkPipeline pipeline) -> void;

auto vk_destroy_pipeline_cache(const VulkanDevice& device, VkPipelineCache pipeline_cache) -> void;

auto vk_destroy_pipeline_layout(const VulkanDevice& device, VkPipelineLayout pipeline_layout) -> void;

auto vk_destroy_sampler(const VulkanDevice& device, VkSampler sampler) -> void;

auto vk_destroy_semaphore(const VulkanDevice& device, VkSemaphore semaphore) -> void;

auto vk_destroy_surface(const VulkanInstance& instance, VulkanSurface& surface) -> void;

auto vk_destroy_swapchain(const VulkanDevice& device, VulkanSwapchain& swapchain) -> void;

auto vk_error(VkResult result, std::string_view message) -> std::unexpected<VulkanError>;

auto vk_error(std::string message) -> std::unexpected<VulkanError>;

auto vk_free_command_buffer(const VulkanDevice& device, VkCommandPool pool, VkCommandBuffer command_buffer) -> void;

auto vk_get_depth_image_format(const VulkanDevice& device) -> VulkanResult<VkFormat>;

auto vk_get_attachment_sample_counts(const VulkanDevice& device, VkFormat color_format, VkFormat depth_format) -> VulkanResult<VkSampleCountFlags>;

auto vk_present(const VulkanDevice& device, const VulkanSwapchain& swapchain, uint32_t image_idx) -> VulkanResult<VulkanPresentationResult>;

auto vk_reset_descriptor_pool(const VulkanDevice& device, VkDescriptorPool descriptor_pool) -> VulkanResult<void>;

auto vk_query_surface_properties(VkPhysicalDevice adapter, VkSurfaceKHR surface) -> VulkanResult<VulkanSurfaceProperties>;

template <typename Handle, typename... Args>
auto vk_set_debug_name(const VulkanDevice& device, VkObjectType type, Handle handle, std::format_string<Args...> format, Args&&... args) -> void {
    if (vkSetDebugUtilsObjectNameEXT == nullptr || handle == VK_NULL_HANDLE) return;

    const auto name = std::format(format, std::forward<Args>(args)...);
    const auto info = VkDebugUtilsObjectNameInfoEXT {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
        .objectType = type,
        .objectHandle = reinterpret_cast<uint64_t>(handle),
        .pObjectName = name.c_str()
    };
    vkSetDebugUtilsObjectNameEXT(device.handle, &info);
}

auto vk_update_descriptor_set(const VulkanDevice& device, std::span<const VkWriteDescriptorSet> writes) -> void;

}
