/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_images.hpp"

#include "vglx/textures/dynamic_texture_2d.hpp"
#include "vglx/textures/texture_2d.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_frame.hpp"

#include <algorithm>
#include <bit>
#include <span>
#include <variant>

namespace vglx {

namespace {

constexpr auto kBytesPerPixel = 4;

auto matches_texture(const VKImages::Entry& entry, const Texture& texture, VkFormat format, uint32_t mip_levels, const std::shared_ptr<Image>& source = {}) -> bool {
    return entry.texture.lock().get() == &texture &&
           entry.source.lock() == source &&
           entry.image->format == format &&
           entry.mip_levels == mip_levels;
}

auto create_sampled_image(const VulkanParamsCreateImage& params) -> VulkanResult<std::shared_ptr<VulkanImage>> {
    auto image = vk_create_image(params);

    if (!image.has_value()) {
        return std::unexpected(image.error());
    }

    return std::shared_ptr<VulkanImage> {
        new VulkanImage {image.value()},
        [device = &params.device](VulkanImage* image) {
            vk_destroy_image(*device, *image);
            delete image;
        }
    };
}

}

auto VKImages::GetOrCreateImage(const std::shared_ptr<Texture>& texture, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanImage>> {
    if (texture->Disposed()) {
        return vk_error("Cannot use a disposed texture");
    }

    if (texture->format != Texture::Format::RGBA8 && texture->format != Texture::Format::SRGBA8) {
        return vk_error("Vulkan textures require RGBA8 or SRGBA8");
    }

    const auto srgb = texture->format == Texture::Format::SRGBA8 || texture->color_space == Texture::ColorSpace::sRGB;
    const auto format = srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;

    switch (texture->GetType()) {
        case Texture::Type::Texture2D:
            return GetOrCreateStaticImage(std::static_pointer_cast<Texture2D>(texture), format, frame);
        case Texture::Type::DynamicTexture2D:
            return GetOrCreateDynamicImage(std::static_pointer_cast<DynamicTexture2D>(texture), format, frame);
        default:
            return vk_error("Unsupported Vulkan texture type");
    }
}

auto VKImages::GetOrCreateStaticImage(const std::shared_ptr<Texture2D>& texture, VkFormat format, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanImage>> {
    const auto& source = texture->image;
    if (!source) return vk_error("Missing texture image");

    auto mip_levels = uint32_t {1u};
    if (texture->generate_mipmaps) {
        mip_levels = static_cast<uint32_t>(std::bit_width(std::max(source->width, source->height)));
    }

    const auto it = cache.find(texture.get());
    if (it != cache.end() && matches_texture(it->second, *texture, format, mip_levels, source)) {
        frame.retained_images.emplace_back(it->second.image);
        return it->second.image;
    }

    const auto limit = device.device_properties.limits.maxImageDimension2D;
    if (source->width == 0 || source->height == 0 || source->width > limit || source->height > limit) {
        return vk_error("Invalid texture image dimensions");
    }

    const auto pixel_count = VkDeviceSize {source->width} * source->height;
    const auto* pixels = std::get_if<std::vector<uint8_t>>(&source->data);
    if (!pixels || pixels->size() % kBytesPerPixel != 0 || pixels->size() / kBytesPerPixel != pixel_count) {
        return vk_error("Expected tightly packed RGBA8 pixel data");
    }

    auto extent = VkExtent2D {source->width, source->height};
    auto usage = VkImageUsageFlags {VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT};

    if (mip_levels > 1) {
        usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }

    auto image = create_sampled_image({
        .device = device,
        .extent = extent,
        .format = format,
        .usage = usage,
        .mip_levels = mip_levels
    });

    if (!image.has_value()) {
        return std::unexpected(image.error());
    }

    const auto& shared_image = image.value();

    auto slice = frame.staging_allocator.WriteContiguous(
        device,
        std::as_bytes(std::span {*pixels}),
        kBytesPerPixel
    );

    if (!slice.has_value()) {
        return std::unexpected(slice.error());
    }

    frame.retained_images.emplace_back(shared_image);

    const auto command_buffer = frame.GetUploadCommandBuffer();

    vk_command_transition_image_layout({
        .image = shared_image->handle,
        .command_buffer = command_buffer,
        .new_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .dst_stage = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
        .dst_access = VK_ACCESS_2_TRANSFER_WRITE_BIT
    });

    vk_command_copy_buffer_to_image({
        .command_buffer = command_buffer,
        .src_buffer = slice->buffer,
        .dst_image = shared_image->handle,
        .src_offset = slice->offset,
        .extent = extent
    });

    if (mip_levels > 1) {
        vk_command_generate_mipmaps({
            .command_buffer = command_buffer,
            .image = shared_image->handle,
            .extent = extent,
            .mip_levels = mip_levels
        });

        vk_command_transition_image_layout({
            .image = shared_image->handle,
            .command_buffer = command_buffer,
            .old_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            .new_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            .src_stage = VK_PIPELINE_STAGE_2_BLIT_BIT,
            .src_access = VK_ACCESS_2_TRANSFER_READ_BIT,
            .dst_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
            .dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
            .level_count = mip_levels - 1
        });
    }

    vk_command_transition_image_layout({
        .image = shared_image->handle,
        .command_buffer = command_buffer,
        .old_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .new_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        .src_stage = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
        .src_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dst_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        .dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
        .base_level = mip_levels - 1
    });

    cache.insert_or_assign(texture.get(), Entry {
        .texture = texture,
        .source = source,
        .mip_levels = mip_levels,
        .image = shared_image
    });

    return shared_image;
}

auto VKImages::GetOrCreateDynamicImage(const std::shared_ptr<DynamicTexture2D>& texture, VkFormat format, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanImage>> {
    const auto it = cache.find(texture.get());
    if (it != cache.end() && matches_texture(it->second, *texture, format, texture->mips)) {
        frame.retained_images.emplace_back(it->second.image);
        return it->second.image;
    }

    if (!texture->ValidateMipChain()) {
        return vk_error("Invalid dynamic texture mip chain");
    }

    const auto extent = VkExtent2D {
        static_cast<uint32_t>(texture->width),
        static_cast<uint32_t>(texture->height)
    };

    const auto limit = device.device_properties.limits.maxImageDimension2D;
    if (extent.width > limit || extent.height > limit) {
        return vk_error("Invalid texture image dimensions");
    }

    auto image = create_sampled_image({
        .device = device,
        .extent = extent,
        .format = format,
        .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
        .mip_levels = texture->mips
    });

    if (!image.has_value()) {
        return std::unexpected(image.error());
    }

    const auto& shared_image = image.value();
    const auto command_buffer = frame.GetUploadCommandBuffer();

    vk_command_transition_image_layout({
        .image = shared_image->handle,
        .command_buffer = command_buffer,
        .new_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .dst_stage = VK_PIPELINE_STAGE_2_CLEAR_BIT,
        .dst_access = VK_ACCESS_2_TRANSFER_WRITE_BIT
    });

    vk_command_clear_color_image(command_buffer, shared_image->handle, {});

    vk_command_transition_image_layout({
        .image = shared_image->handle,
        .command_buffer = command_buffer,
        .old_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .new_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        .src_stage = VK_PIPELINE_STAGE_2_CLEAR_BIT,
        .src_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dst_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        .dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT
    });

    frame.retained_images.emplace_back(shared_image);

    cache.insert_or_assign(texture.get(), Entry {
        .texture = texture,
        .source = {},
        .mip_levels = texture->mips,
        .image = shared_image
    });

    return shared_image;
}

auto VKImages::Collect() -> void {
    std::erase_if(cache, [](const auto& entry) {
        const auto texture = entry.second.texture.lock();
        return !texture || texture->Disposed() ||
               (texture->GetType() == Texture::Type::Texture2D && entry.second.source.expired());
    });
}

auto VKImages::Destroy() -> void {
    cache.clear();
}

VKImages::~VKImages() {
    Destroy();
}

}
