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

#include <memory>
#include <vector>

namespace vglx {

struct VKDescriptorSetLayout;

struct VKFrame {
    struct Camera {
        alignas(16) Matrix4 view {1.0f};
        alignas(16) Matrix4 projection {1.0f};
    };

    auto Initialize(const VulkanDevice& device) -> VulkanResult<void>;

    VulkanFrame handles;

    VKStagingBufferAllocator staging_allocator;

    VKDescriptorPoolAllocator descriptor_allocator;

    VKUniformBufferAllocator uniform_buffer_allocator;

    VulkanBuffer camera_buffer;

    VkDescriptorSet camera_descriptor_set {VK_NULL_HANDLE};

    std::vector<std::shared_ptr<VulkanBuffer>> retained_buffers;

    bool has_uploads {false};

    auto GetCameraDescriptorSet(const VulkanDevice& device, const VKDescriptorSetLayout& set_layout) -> VulkanResult<VkDescriptorSet>;

    auto PrepareUploads() -> void;

    auto Reset(const VulkanDevice& device) -> VulkanResult<void>;

    auto Destroy(const VulkanDevice& device) -> void;
};

}
