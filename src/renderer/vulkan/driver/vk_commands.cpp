/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_driver.hpp"

#include <format>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

auto vk_cmd_begin_recording(VkCommandBuffer command_buffer) -> std::expected<void, std::string> {
    auto begin_info = VkCommandBufferBeginInfo {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    auto result = vkBeginCommandBuffer(command_buffer, &begin_info);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to begin recording command: {}", string_VkResult(result)));
    }

    return {};
}

auto vk_cmd_end_recording(VkCommandBuffer command_buffer) -> std::expected<void, std::string> {
    auto result = vkEndCommandBuffer(command_buffer);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to end recording commands: {}", string_VkResult(result)));
    }

    return {};
}

auto vk_cmd_transition_image_layout(const VulkanParamsTransitionImageLayout& params) -> void {
    auto barrier = VkImageMemoryBarrier2 {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = params.src_stage,
        .srcAccessMask = params.src_access,
        .dstStageMask = params.dst_stage,
        .dstAccessMask = params.dst_access,
        .oldLayout = params.old_layout,
        .newLayout = params.new_layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = params.image,
        .subresourceRange = {
            .aspectMask = params.aspect_mask,
            .baseMipLevel = params.base_level,
            .levelCount = params.level_count,
            .layerCount = params.layer_count
        }
    };

    auto dependency_info = VkDependencyInfo {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier
    };

    vkCmdPipelineBarrier2(params.command_buffer, &dependency_info);
}

}
