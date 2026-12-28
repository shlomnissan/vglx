/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"
#include "utilities/hash.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>

namespace vglx {

struct Image;
struct VKFrame;

class Texture;

struct VKImages {
    struct Key {
        const Image* source;
        VkFormat format;
        uint32_t mip_levels;

        auto operator==(const Key&) const -> bool = default;
    };

    struct KeyHash {
        auto operator()(const Key& key) const -> std::size_t {
            auto hash = std::size_t {0};
            HashCombine(hash, key.source);
            HashCombine(hash, key.format);
            HashCombine(hash, key.mip_levels);
            return hash;
        }
    };

    struct Entry {
        std::weak_ptr<Image> source;
        std::shared_ptr<VulkanImage> image;
    };

    const VulkanDevice& device;

    std::unordered_map<Key, Entry, KeyHash> cache {};

    explicit VKImages(const VulkanDevice& device) : device(device) {}

    VKImages(const VKImages&) = delete;
    VKImages(VKImages&&) = delete;

    auto operator=(const VKImages&) -> VKImages& = delete;
    auto operator=(VKImages&&) -> VKImages& = delete;

    auto GetOrUploadImage(const Texture& texture, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanImage>>;

    auto Collect() -> void;

    auto Destroy() -> void;

    ~VKImages();
};

}
