/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include "renderer/vulkan/vk_descriptor_pool_allocator.hpp"
#include "renderer/vulkan/vk_staging_buffer_allocator.hpp"
#include "renderer/vulkan/vk_uniform_buffer_allocator.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace vglx {

struct VKFrame {
    struct TextureBinding {
        uint32_t binding;
        VkDescriptorImageInfo image;
        uint32_t array_element {0};
    };

    VulkanFrame handles;

    VulkanImage color_attachment;

    VulkanImage depth_attachment;

    VKStagingBufferAllocator staging_allocator;

    VKDescriptorPoolAllocator descriptor_allocator;

    VKUniformBufferAllocator uniform_buffer_allocator;

    std::vector<std::shared_ptr<VulkanBuffer>> retained_buffers;
    std::vector<std::shared_ptr<VulkanImage>> retained_images;

    bool has_uploads {false};

    auto Initialize(const VulkanDevice& device) -> VulkanResult<void>;

    auto CreateColorAttachment(const VulkanDevice& device, VkExtent2D extent, VkFormat format, VkSampleCountFlagBits samples) -> VulkanResult<void>;

    auto CreateDepthAttachment(const VulkanDevice& device, VkExtent2D extent, VkFormat format, VkSampleCountFlagBits samples) -> VulkanResult<void>;

    auto AllocateUniformSet(const VulkanDevice& device, const VKDescriptorSetLayout& layout, std::span<const std::byte> data) -> VulkanResult<VkDescriptorSet>;

    auto AllocateUniformSet(const VulkanDevice& device, const VKDescriptorSetLayout& layout, std::span<const std::span<const std::byte>> bindings) -> VulkanResult<VkDescriptorSet>;

    auto AllocateTextureSet(const VulkanDevice& device, const VKDescriptorSetLayout& layout, std::span<const TextureBinding> bindings) -> VulkanResult<VkDescriptorSet>;

    auto PrepareUploads() -> void;

    auto Reset(const VulkanDevice& device) -> VulkanResult<void>;

    auto Destroy(const VulkanDevice& device) -> void;
};

}
