/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_driver.hpp"

#include <algorithm>
#include <array>

namespace vglx {

auto vk_allocate_command_buffer(const VulkanDevice& device, VkCommandPool pool) -> VulkanResult<VkCommandBuffer> {
    auto allocate_info = VkCommandBufferAllocateInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1
    };

    auto command_buffer = VkCommandBuffer {VK_NULL_HANDLE};
    auto result = vkAllocateCommandBuffers(device.handle, &allocate_info, &command_buffer);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to allocate command buffer");
    }

    return command_buffer;
}

auto vk_free_command_buffer(const VulkanDevice& device, VkCommandPool pool, VkCommandBuffer command_buffer) -> void {
    if (command_buffer != VK_NULL_HANDLE) {
        vkFreeCommandBuffers(device.handle, pool, 1, &command_buffer);
    }
}

auto vk_command_submit_frame(const VulkanDevice& device, const VulkanFrame& frame, const VulkanSwapchainImage& image) -> VulkanResult<void> {
    const auto wait_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = frame.image_available,
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT
    };

    const auto signal_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = image.render_finished,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
    };

    const auto command_buffers = std::array {
        VkCommandBufferSubmitInfo {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = frame.upload_command_buffer
        },
        VkCommandBufferSubmitInfo {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = frame.draw_command_buffer
        }
    };

    const auto submit_info = VkSubmitInfo2 {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &wait_info,
        .commandBufferInfoCount = static_cast<uint32_t>(command_buffers.size()),
        .pCommandBufferInfos = command_buffers.data(),
        .signalSemaphoreInfoCount = 1,
        .pSignalSemaphoreInfos = &signal_info
    };

    const auto result = vkQueueSubmit2(device.graphics.handle, 1, &submit_info, frame.in_flight);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to submit frame");
    }

    return {};
}

auto vk_command_begin_debug_label(VkCommandBuffer command_buffer, const char* name) -> void {
    if (vkCmdBeginDebugUtilsLabelEXT == nullptr || vkCmdEndDebugUtilsLabelEXT == nullptr) return;

    const auto label = VkDebugUtilsLabelEXT {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT,
        .pLabelName = name
    };
    vkCmdBeginDebugUtilsLabelEXT(command_buffer, &label);
}

auto vk_command_end_debug_label(VkCommandBuffer command_buffer) -> void {
    if (vkCmdBeginDebugUtilsLabelEXT == nullptr || vkCmdEndDebugUtilsLabelEXT == nullptr) return;
    vkCmdEndDebugUtilsLabelEXT(command_buffer);
}

auto vk_command_begin_recording(VkCommandBuffer command_buffer, VkCommandBufferUsageFlags flags) -> VulkanResult<void> {
    auto begin_info = VkCommandBufferBeginInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = flags
    };
    auto result = vkBeginCommandBuffer(command_buffer, &begin_info);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to begin recording command");
    }

    return {};
}

auto vk_command_bind_descriptor_set(const VulkanParamsBindDescriptorSet& params) -> void {
    vkCmdBindDescriptorSets(
        params.command_buffer,
        VK_PIPELINE_BIND_POINT_GRAPHICS,
        params.pipeline_layout,
        params.set_index,
        1,
        &params.descriptor_set,
        0,
        nullptr
    );
}

auto vk_command_end_recording(VkCommandBuffer command_buffer) -> VulkanResult<void> {
    auto result = vkEndCommandBuffer(command_buffer);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to end recording commands");
    }

    return {};
}

auto vk_command_clear_color_image(VkCommandBuffer command_buffer, VkImage image, const VkClearColorValue& color) -> void {
    auto range = VkImageSubresourceRange {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .levelCount = VK_REMAINING_MIP_LEVELS,
        .layerCount = VK_REMAINING_ARRAY_LAYERS
    };

    vkCmdClearColorImage(command_buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &color, 1, &range);
}

auto vk_command_copy_buffer(const VulkanParamsCopyBuffer& params) -> void {
    const auto region = VkBufferCopy {
        .srcOffset = params.src_offset,
        .dstOffset = params.dst_offset,
        .size = params.size
    };

    vkCmdCopyBuffer(params.command_buffer, params.src_buffer, params.dst_buffer, 1, &region);
}

auto vk_command_copy_buffer_to_image(const VulkanParamsCopyBufferToImage& params) -> void {
    const auto region = VkBufferImageCopy {
        .bufferOffset = params.src_offset,
        .imageSubresource = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .mipLevel = params.mip_level,
            .layerCount = 1
        },
        .imageOffset = {params.dst_offset.x, params.dst_offset.y, 0},
        .imageExtent = {params.extent.width, params.extent.height, 1}
    };

    vkCmdCopyBufferToImage(
        params.command_buffer,
        params.src_buffer,
        params.dst_image,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        1,
        &region
    );
}

auto vk_command_generate_mipmaps(const VulkanParamsGenerateMipmaps& params) -> void {
    auto src = VkOffset3D {
        static_cast<int32_t>(params.extent.width),
        static_cast<int32_t>(params.extent.height),
        1
    };

    for (auto level = 1u; level < params.mip_levels; ++level) {
        vk_command_transition_image_layout({
            .image = params.image,
            .command_buffer = params.command_buffer,
            .old_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .new_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            .src_stage = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .src_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dst_stage = VK_PIPELINE_STAGE_2_BLIT_BIT,
            .dst_access = VK_ACCESS_2_TRANSFER_READ_BIT,
            .base_level = level - 1,
            .level_count = 1
        });

        const auto dst = VkOffset3D {std::max(src.x / 2, 1), std::max(src.y / 2, 1), 1};

        const auto region = VkImageBlit {
            .srcSubresource = {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = level - 1,
                .layerCount = 1
            },
            .srcOffsets = {{}, src},
            .dstSubresource = {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = level,
                .layerCount = 1
            },
            .dstOffsets = {{}, dst}
        };

        vkCmdBlitImage(
            params.command_buffer,
            params.image,
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            params.image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1,
            &region,
            VK_FILTER_LINEAR
        );

        src = dst;
    }
}

auto vk_command_transition_image_layout(const VulkanParamsTransitionImageLayout& params) -> void {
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
