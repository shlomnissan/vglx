/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include <vector>

namespace vglx {

class Texture;

struct VKSamplers {
    struct Entry {
        VulkanSamplerProperties properties;
        VkSampler sampler {VK_NULL_HANDLE};
    };

    const VulkanDevice& device;

    std::vector<Entry> cache {};

    explicit VKSamplers(const VulkanDevice& device) : device(device) {}

    VKSamplers(const VKSamplers&) = delete;
    VKSamplers(VKSamplers&&) = delete;

    auto operator=(const VKSamplers&) -> VKSamplers& = delete;
    auto operator=(VKSamplers&&) -> VKSamplers& = delete;

    auto GetOrCreateSampler(const Texture& texture) -> VulkanResult<VkSampler>;

    auto Destroy() -> void;

    ~VKSamplers();
};

}
