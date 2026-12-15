/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vglx/math/matrix4.hpp"

#include "renderer/vulkan/driver/vk_types.hpp"

#include "renderer/vulkan/vk_host_buffer_allocator.hpp"
#include "renderer/vulkan/vk_descriptor_pool_allocator.hpp"

#include <memory>
#include <vector>

namespace vglx {

struct VKFrame {
    struct Camera {
        alignas(16) Matrix4 view {1.0f};
        alignas(16) Matrix4 projection {1.0f};
    };

    auto Initialize(const VulkanDevice& device) -> VulkanResult<void>;

    VulkanFrame handles;

    VKHostBufferAllocator buffer_allocator;

    VKDescriptorPoolAllocator descriptor_allocator;

    VulkanBuffer camera_buffer;

    std::vector<std::shared_ptr<VulkanBuffer>> buffers;

    bool has_uploads {false};

    auto PrepareUploads() -> void;

    auto Destroy(const VulkanDevice& device) -> void;
};

}
