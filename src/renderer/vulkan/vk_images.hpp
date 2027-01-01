/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include <cstdint>
#include <memory>
#include <unordered_map>

namespace vglx {

struct Image;
struct VKFrame;

class DynamicTexture2D;
class Texture;
class Texture2D;

struct VKImages {
    struct Entry {
        std::weak_ptr<Texture> texture;
        std::weak_ptr<Image> source;
        uint32_t mip_levels;
        std::shared_ptr<VulkanImage> image;
    };

    const VulkanDevice& device;

    std::unordered_map<const Texture*, Entry> cache {};

    explicit VKImages(const VulkanDevice& device) : device(device) {}

    VKImages(const VKImages&) = delete;
    VKImages(VKImages&&) = delete;

    auto operator=(const VKImages&) -> VKImages& = delete;
    auto operator=(VKImages&&) -> VKImages& = delete;

    auto GetOrCreateImage(const std::shared_ptr<Texture>& texture, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanImage>>;

    auto GetOrCreateStaticImage(const std::shared_ptr<Texture2D>& texture, VkFormat format, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanImage>>;

    auto GetOrCreateDynamicImage(const std::shared_ptr<DynamicTexture2D>& texture, VkFormat format, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanImage>>;

    auto Collect() -> void;

    auto Destroy() -> void;

    ~VKImages();
};

}
