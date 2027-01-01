/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_frame.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_images.hpp"
#include "renderer/vulkan/vk_materials.hpp"
#include "renderer/vulkan/vk_samplers.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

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

auto VKFrame::GetSceneDescriptorSet(const SceneDescriptorSetParameters& params) -> VulkanResult<VkDescriptorSet> {
    return PrepareDescriptorSet(params.device, params.layout, as_uniform_bytes(params.uniforms));
}

auto VKFrame::GetMaterialDescriptorSet(MaterialDescriptorSetParameters params) -> VulkanResult<VkDescriptorSet> {
    auto key = VKMaterialSetKey {std::move(params.material), &params.layout};
    if (auto it = material_sets.find(key); it != material_sets.end()) {
        return it->second;
    }

    const auto& layout = params.layout;
    const auto& textures = params.material_info.textures;
    auto bindings = std::array<TextureBinding, std::to_underlying(VKTextureMap::Count) - 1> {};
    if (layout.counts.combined_image_samplers > bindings.size()) {
        return vk_error("Material set exceeds the number of supported material maps");
    }

    auto count = std::size_t {0};
    for (const auto& binding : std::span {layout.bindings}.subspan(1)) {
        if (binding.binding >= textures.size() || textures[binding.binding] == nullptr) {
            return vk_error(std::format("Missing material texture for binding {}", binding.binding));
        }

        auto texture = GetTextureDescriptorInfo(params.images, params.samplers, textures[binding.binding]);
        if (!texture.has_value()) {
            return std::unexpected(texture.error());
        }

        bindings[count++] = {
            .binding = binding.binding,
            .image = texture.value()
        };
    }

    auto material_set = PrepareDescriptorSet(
        params.device,
        layout,
        as_uniform_bytes(params.material_info.uniforms),
        std::span {bindings}.first(count)
    );

    if (material_set.has_value()) {
        material_sets.emplace(std::move(key), material_set.value());
    }

    return material_set;
}

auto VKFrame::PrepareDescriptorSet(
    const VulkanDevice& device,
    const VKDescriptorSetLayout& layout,
    std::span<const std::byte> uniforms,
    std::span<const TextureBinding> textures
) -> VulkanResult<VkDescriptorSet> {
    if (layout.counts.uniform_buffers != 1) {
        return vk_error("Descriptor set requires exactly one uniform buffer");
    }

    if (textures.size() != layout.counts.combined_image_samplers) {
        return vk_error("Texture binding count does not match the descriptor set layout");
    }

    auto writes = std::array<VkWriteDescriptorSet, std::to_underlying(VKTextureMap::Count)> {};
    if (1 + textures.size() > writes.size()) {
        return vk_error("Descriptor set exceeds the supported binding count");
    }

    auto descriptor_set = descriptor_allocator.Allocate(device, layout);
    if (!descriptor_set.has_value()) {
        return std::unexpected(descriptor_set.error());
    }

    auto slice = uniform_buffer_allocator.Write(device, uniforms);
    if (!slice.has_value()) {
        return std::unexpected(slice.error());
    }

    const auto buffer_info = VkDescriptorBufferInfo {
        .buffer = slice.value().buffer,
        .offset = slice.value().offset,
        .range = slice.value().size
    };

    writes[0] = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = descriptor_set.value(),
        .dstBinding = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .pBufferInfo = &buffer_info
    };

    auto count = std::size_t {1};
    for (const auto& binding : textures) {
        writes[count++] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = descriptor_set.value(),
            .dstBinding = binding.binding,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &binding.image
        };
    }

    vk_update_descriptor_set(device, std::span {writes}.first(count));

    return descriptor_set;
}

auto VKFrame::GetTextureDescriptorInfo(VKImages& images, VKSamplers& samplers, const std::shared_ptr<Texture>& texture) -> VulkanResult<VkDescriptorImageInfo> {
    auto image = images.GetOrCreateImage(texture, *this);
    if (!image.has_value()) {
        return std::unexpected(image.error());
    }

    auto sampler = samplers.GetOrCreateSampler(*texture);
    if (!sampler.has_value()) {
        return std::unexpected(sampler.error());
    }

    return VkDescriptorImageInfo {
        .sampler = sampler.value(),
        .imageView = image.value()->view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    };
}

auto VKFrame::GetUploadCommandBuffer() -> VkCommandBuffer {
    if (has_uploads) return handles.upload_command_buffer;

    vk_command_begin_debug_label(handles.upload_command_buffer, "Uploads");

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

    return handles.upload_command_buffer;
}

auto VKFrame::EndUploadRecording() -> VulkanResult<void> {
    if (has_uploads) {
        const auto after_uploads_barrier = VkMemoryBarrier2 {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT
        };

        const auto after_uploads_dependency = VkDependencyInfo {
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .memoryBarrierCount = 1,
            .pMemoryBarriers = &after_uploads_barrier
        };

        vkCmdPipelineBarrier2(handles.upload_command_buffer, &after_uploads_dependency);
        vk_command_end_debug_label(handles.upload_command_buffer);
    }

    return vk_command_end_recording(handles.upload_command_buffer);
}

auto VKFrame::Reset(const VulkanDevice& device) -> VulkanResult<void> {
    staging_allocator.Reset(device);
    uniform_buffer_allocator.Reset();

    retained_buffers.clear();
    retained_images.clear();
    has_uploads = false;

    material_sets.clear();
    return descriptor_allocator.Reset(device);
}

auto VKFrame::Destroy(const VulkanDevice& device) -> void {
    vk_destroy_frame(device, handles);
    vk_destroy_image(device, color_attachment);
    vk_destroy_image(device, depth_attachment);

    material_sets.clear();
    descriptor_allocator.Destroy(device);
    staging_allocator.Destroy(device);
    uniform_buffer_allocator.Destroy(device);

    retained_buffers.clear();
    retained_images.clear();

    has_uploads = false;
}

}
