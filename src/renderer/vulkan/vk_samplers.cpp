/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_samplers.hpp"

#include "vglx/textures/texture.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "utilities/assert.hpp"

#include <algorithm>

namespace vglx {

namespace {

struct MinFilter {
    VkFilter filter;
    VkSamplerMipmapMode mipmap_mode;
    bool use_mipmaps;
};

auto to_vk_min_filter(Texture::MinFilter filter) -> MinFilter {
    using enum Texture::MinFilter;

    switch (filter) {
        case Nearest: return {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, false};
        case Linear: return {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, false};
        case NearestMipmapNearest: return {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, true};
        case LinearMipmapNearest: return {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, true};
        case NearestMipmapLinear: return {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_LINEAR, true};
        case LinearMipmapLinear: return {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, true};
    }

    VGLX_UNREACHABLE();
}

auto to_vk_wrap(Texture::Wrapping wrap) -> VkSamplerAddressMode {
    using enum Texture::Wrapping;

    switch (wrap) {
        case Repeat: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case ClampToEdge: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case MirroredRepeat: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    }

    VGLX_UNREACHABLE();
}

}

auto VKSamplers::GetOrCreateSampler(const Texture& texture) -> VulkanResult<VkSampler> {
    const auto min_filter = to_vk_min_filter(texture.min_filter);
    const auto cube = texture.GetType() == Texture::Type::CubeTexture;
    const auto& limits = device.device_properties.limits;

    auto anisotropy = 1.0f;
    if (device.features.sampler_anisotropy && min_filter.use_mipmaps && texture.anisotropy > 1.0f) {
        anisotropy = std::min(texture.anisotropy, limits.maxSamplerAnisotropy);
    }

    const auto properties = VulkanSamplerProperties {
        .min_filter = min_filter.filter,
        .mag_filter = texture.mag_filter == Texture::MagFilter::Nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR,
        .mipmap_mode = min_filter.mipmap_mode,
        .address_mode_u = cube ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : to_vk_wrap(texture.wrap_s),
        .address_mode_v = cube ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : to_vk_wrap(texture.wrap_t),
        .max_anisotropy = anisotropy,
        .max_lod = min_filter.use_mipmaps ? VK_LOD_CLAMP_NONE : 0.25f
    };

    auto it = std::ranges::find(cache, properties, &Entry::properties);
    if (it != cache.end()) return it->sampler;

    if (cache.size() >= limits.maxSamplerAllocationCount) {
        return vk_error("Sampler allocation limit reached");
    }

    auto& entry = cache.emplace_back(Entry {.properties = properties});
    auto sampler = vk_create_sampler(device, properties);
    if (!sampler.has_value()) {
        cache.pop_back();
        return std::unexpected(sampler.error());
    }

    entry.sampler = sampler.value();

    return sampler;
}

auto VKSamplers::Destroy() -> void {
    for (const auto& entry : cache) {
        vk_destroy_sampler(device, entry.sampler);
    }
    cache.clear();
}

VKSamplers::~VKSamplers() {
    Destroy();
}

}
