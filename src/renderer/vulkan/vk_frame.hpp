/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include "renderer/vulkan/vk_host_buffer_allocator.hpp"
#include "renderer/vulkan/vk_descriptor_pool_allocator.hpp"

#include <memory>
#include <vector>

namespace vglx {

struct VKFrame {
    VulkanFrame handles;

    VKHostBufferAllocator buffer_allocator;

    VKDescriptorPoolAllocator descriptor_allocator;

    std::vector<std::shared_ptr<VulkanBuffer>> buffers;

    bool has_uploads {false};

    auto PrepareUploads() -> void;
};

}
