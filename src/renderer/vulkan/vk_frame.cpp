/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_frame.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

namespace vglx {

auto VKFrame::Initialize(const VulkanDevice& device) -> VulkanResult<void> {
    auto result = vk_create_buffer({
        .device = device,
        .size = sizeof(Camera),
        .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
        .allocation = {
            .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO
        }
    });

    if (!result.has_value()) {
        return std::unexpected(result.error());
    }

    camera_buffer = result.value();

    auto frame = vk_create_frame(device);
    if (!frame.has_value()) {
        Destroy(device);
        return std::unexpected(frame.error());
    }
    handles = frame.value();

    return {};
}

auto VKFrame::PrepareUploads() -> void {
    if (has_uploads) return;

    const auto before_uploads_barrier = VkMemoryBarrier2 {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
        .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT
    };

    const auto before_uploads_dependency = VkDependencyInfo {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = 1,
        .pMemoryBarriers = &before_uploads_barrier
    };

    vkCmdPipelineBarrier2(handles.upload_command_buffer, &before_uploads_dependency);

    has_uploads = true;
}

auto VKFrame::Destroy(const VulkanDevice& device) -> void {
    vk_destroy_frame(device, handles);
    vk_destroy_buffer(device, camera_buffer);

    buffer_allocator.Destroy(device);
    buffers.clear();

    descriptor_allocator.Destroy(device);

    has_uploads = false;
}

}
