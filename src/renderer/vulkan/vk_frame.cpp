/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_frame.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <array>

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

    const auto& limits = device.device_properties.limits;
    uniform_buffer_allocator.alignment = limits.minUniformBufferOffsetAlignment;
    uniform_buffer_allocator.block_size = limits.maxUniformBufferRange;

    return {};
}

auto VKFrame::GetCameraDescriptorSet(const VulkanDevice& device, const VKDescriptorSetLayout& set_layout) -> VulkanResult<VkDescriptorSet> {
    if (camera_descriptor_set != VK_NULL_HANDLE) {
        return camera_descriptor_set;
    }

    auto descriptor_set = descriptor_allocator.Allocate(device, set_layout);
    if (!descriptor_set.has_value()) {
        return std::unexpected(descriptor_set.error());
    }

    camera_descriptor_set = descriptor_set.value();

    const auto buffer_info = VkDescriptorBufferInfo {
        .buffer = camera_buffer.handle,
        .offset = 0,
        .range = sizeof(Camera)
    };

    vk_update_descriptor_set(device, std::array {
        VkWriteDescriptorSet {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = camera_descriptor_set,
            .dstBinding = 0,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .pBufferInfo = &buffer_info
        }
    });

    return camera_descriptor_set;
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

auto VKFrame::Reset(const VulkanDevice& device) -> VulkanResult<void> {
    staging_allocator.Reset();
    uniform_buffer_allocator.Reset();

    retained_buffers.clear();
    has_uploads = false;

    auto result = descriptor_allocator.Reset(device);
    if (!result.has_value()) {
        return std::unexpected(result.error());
    }

    camera_descriptor_set = VK_NULL_HANDLE;

    return {};
}

auto VKFrame::Destroy(const VulkanDevice& device) -> void {
    vk_destroy_frame(device, handles);
    vk_destroy_buffer(device, camera_buffer);

    staging_allocator.Destroy(device);
    uniform_buffer_allocator.Destroy(device);

    retained_buffers.clear();

    descriptor_allocator.Destroy(device);
    camera_descriptor_set = VK_NULL_HANDLE;

    has_uploads = false;
}

}
