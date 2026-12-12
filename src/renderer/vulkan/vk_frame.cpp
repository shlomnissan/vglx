/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_frame.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

namespace vglx {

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

auto VKFrame::DestroyPipelines(const VulkanDevice& device) -> void {
    for (auto& pipeline : pipelines) {
        vk_destroy_pipeline(device, pipeline);
    }
    pipelines.clear();
}

}
