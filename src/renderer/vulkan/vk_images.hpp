/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include <memory>
#include <vector>

namespace vglx {

struct Image;
struct VKFrame;

struct VKImages {
    struct Entry {
        std::weak_ptr<Image> source;
        std::shared_ptr<VulkanImage> image;
    };

    const VulkanDevice& device;

    std::vector<Entry> cache {};

    explicit VKImages(const VulkanDevice& device) : device(device) {}

    VKImages(const VKImages&) = delete;
    VKImages(VKImages&&) = delete;

    auto operator=(const VKImages&) -> VKImages& = delete;
    auto operator=(VKImages&&) -> VKImages& = delete;

    auto GetOrUploadImage(const std::shared_ptr<Image>& source, VkFormat format, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanImage>>;

    auto Destroy() -> void;

    ~VKImages();
};

}
