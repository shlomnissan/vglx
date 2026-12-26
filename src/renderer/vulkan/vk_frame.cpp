/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_frame.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <algorithm>
#include <array>

namespace vglx {

namespace {

constexpr auto kMaxUniformBlockSize = 262144u;

constexpr auto kTransientAttachmentAllocation = VmaAllocationCreateInfo {
    .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
    .preferredFlags = VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT
};

}

auto VKFrame::Initialize(const VulkanDevice& device) -> VulkanResult<void> {
    auto frame = vk_create_frame(device);
    if (!frame.has_value()) {
        Destroy(device);
        return std::unexpected(frame.error());
    }

    handles = frame.value();

    const auto& limits = device.device_properties.limits;
    uniform_buffer_allocator.alignment = limits.minUniformBufferOffsetAlignment;
    uniform_buffer_allocator.block_size = std::min(
        limits.maxUniformBufferRange,
        kMaxUniformBlockSize
    );

    return {};
}

auto VKFrame::CreateColorAttachment(const VulkanDevice& device, VkExtent2D extent, VkFormat format, VkSampleCountFlagBits samples) -> VulkanResult<void> {
    if (samples == VK_SAMPLE_COUNT_1_BIT) {
        vk_destroy_image(device, color_attachment);
        return {};
    }

    auto image = vk_create_image({
        .device = device,
        .extent = extent,
        .format = format,
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
        .sample_count = samples,
        .allocation = kTransientAttachmentAllocation
    });

    if (!image.has_value()) {
        return std::unexpected(image.error());
    }

    if (color_attachment.handle != VK_NULL_HANDLE) {
        vk_destroy_image(device, color_attachment);
    }

    color_attachment = image.value();

    return {};
}

auto VKFrame::CreateDepthAttachment(const VulkanDevice& device, VkExtent2D extent, VkFormat format, VkSampleCountFlagBits samples) -> VulkanResult<void> {
    auto image = vk_create_image({
        .device = device,
        .extent = extent,
        .format = format,
        .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
        .sample_count = samples,
        .aspect_flags = VK_IMAGE_ASPECT_DEPTH_BIT,
        .allocation = kTransientAttachmentAllocation
    });

    if (!image.has_value()) {
        return std::unexpected(image.error());
    }

    if (depth_attachment.handle != VK_NULL_HANDLE) {
        vk_destroy_image(device, depth_attachment);
    }

    depth_attachment = image.value();

    return {};
}

auto VKFrame::AllocateUniformSet(const VulkanDevice& device, const VKDescriptorSetLayout& layout, std::span<const std::byte> data) -> VulkanResult<VkDescriptorSet> {
    return AllocateUniformSet(device, layout, std::array {data});
}

auto VKFrame::AllocateUniformSet(const VulkanDevice& device, const VKDescriptorSetLayout& layout, std::span<const std::span<const std::byte>> bindings) -> VulkanResult<VkDescriptorSet> {
    if (bindings.size() != layout.counts.uniform_buffers) {
        return vk_error("Uniform binding count does not match the descriptor set layout");
    }

    auto descriptor_set = descriptor_allocator.Allocate(device, layout);
    if (!descriptor_set.has_value()) {
        return std::unexpected(descriptor_set.error());
    }

    for (auto binding = uint32_t {0}; binding < bindings.size(); ++binding) {
        auto slice = uniform_buffer_allocator.Write(device, bindings[binding]);
        if (!slice.has_value()) {
            return std::unexpected(slice.error());
        }

        const auto buffer_info = VkDescriptorBufferInfo {
            .buffer = slice.value().buffer,
            .offset = slice.value().offset,
            .range = slice.value().size
        };

        vk_update_descriptor_set(device, std::array {
            VkWriteDescriptorSet {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstSet = descriptor_set.value(),
                .dstBinding = binding,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                .pBufferInfo = &buffer_info
            }
        });
    }

    return descriptor_set;
}

auto VKFrame::AllocateTextureSet(const VulkanDevice& device, const VKDescriptorSetLayout& layout, std::span<const TextureBinding> bindings) -> VulkanResult<VkDescriptorSet> {
    if (bindings.size() != layout.counts.combined_image_samplers) {
        return vk_error("Texture binding count does not match the descriptor set layout");
    }

    auto descriptor_set = descriptor_allocator.Allocate(device, layout);
    if (!descriptor_set.has_value()) {
        return std::unexpected(descriptor_set.error());
    }

    for (const auto& binding : bindings) {
        vk_update_descriptor_set(device, std::array {
            VkWriteDescriptorSet {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstSet = descriptor_set.value(),
                .dstBinding = binding.binding,
                .dstArrayElement = binding.array_element,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                .pImageInfo = &binding.image
            }
        });
    }

    return descriptor_set;
}

auto VKFrame::PrepareUploads() -> void {
    if (has_uploads) return;

    const auto before_uploads_barrier = VkMemoryBarrier2 {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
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
    staging_allocator.Reset(device);
    uniform_buffer_allocator.Reset();

    retained_buffers.clear();
    retained_images.clear();
    has_uploads = false;

    return descriptor_allocator.Reset(device);
}

auto VKFrame::Destroy(const VulkanDevice& device) -> void {
    vk_destroy_frame(device, handles);
    vk_destroy_image(device, color_attachment);
    vk_destroy_image(device, depth_attachment);

    descriptor_allocator.Destroy(device);
    staging_allocator.Destroy(device);
    uniform_buffer_allocator.Destroy(device);

    retained_buffers.clear();
    retained_images.clear();

    has_uploads = false;
}

}
