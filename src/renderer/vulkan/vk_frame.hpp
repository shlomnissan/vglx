/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vglx/math/matrix4.hpp"

#include "renderer/vulkan/driver/vk_types.hpp"

#include "renderer/vulkan/vk_descriptor_pool_allocator.hpp"
#include "renderer/vulkan/vk_staging_buffer_allocator.hpp"
#include "renderer/vulkan/vk_uniform_buffer_allocator.hpp"
#include "renderer/vulkan/vk_uniforms.hpp"

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace vglx {

struct VKFrame {
    VulkanFrame handles;

    VulkanImage color_attachment;

    VulkanImage depth_attachment;

    VKStagingBufferAllocator staging_allocator;

    VKDescriptorPoolAllocator descriptor_allocator;

    VKUniformBufferAllocator uniform_buffer_allocator;

    VkDescriptorSet scene_descriptor_set {VK_NULL_HANDLE};

    std::vector<std::shared_ptr<VulkanBuffer>> retained_buffers;

    bool has_uploads {false};

    auto Initialize(const VulkanDevice& device) -> VulkanResult<void>;

    auto CreateColorAttachment(const VulkanDevice& device, VkExtent2D extent, VkFormat format, VkSampleCountFlagBits samples) -> VulkanResult<void>;

    auto CreateDepthAttachment(const VulkanDevice& device, VkExtent2D extent, VkFormat format, VkSampleCountFlagBits samples) -> VulkanResult<void>;

    auto UpdateSceneUniforms(const VulkanDevice& device, const VKDescriptorSetLayout& layout, const SceneUniforms& data) -> VulkanResult<void>;

    auto PrepareUploads() -> void;

    auto Reset(const VulkanDevice& device) -> VulkanResult<void>;

    auto Destroy(const VulkanDevice& device) -> void;
};

}
