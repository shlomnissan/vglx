/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"
#include "renderer/vulkan/vk_host_buffer_allocator.hpp"

#include <memory>
#include <vector>

namespace vglx {

struct VKFrame {
    VulkanFrame handles;
    VKHostBufferAllocator allocator;
    std::vector<std::shared_ptr<VulkanBuffer>> buffers;
    std::vector<VulkanPipeline> pipelines;

    bool has_uploads {false};

    auto PrepareUploads() -> void;

    auto DestroyPipelines(const VulkanDevice& device) -> void;
};

}
