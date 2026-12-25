/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_images.hpp"

#include "vglx/textures/image.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_frame.hpp"

#include <span>
#include <variant>

namespace vglx {

namespace {

constexpr auto kBytesPerPixel = 4;

}

auto VKImages::GetOrUploadImage(const std::shared_ptr<Image>& source, VkFormat format, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanImage>> {
    if (!source) return vk_error("Missing texture image");

    const auto key = Key { source.get(), format };

    auto it = cache.find(key);
    if (it != cache.end() && !it->second.source.expired()) {
        frame.retained_images.emplace_back(it->second.image);
        return it->second.image;
    }

    if (format != VK_FORMAT_R8G8B8A8_UNORM && format != VK_FORMAT_R8G8B8A8_SRGB) {
        return vk_error("Texture upload requires an RGBA8 format");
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

    auto shared_image = std::shared_ptr<VulkanImage> {
        new VulkanImage {},
        [device = &device](VulkanImage* image) {
            vk_destroy_image(*device, *image);
            delete image;
        }
    };

    auto image = vk_create_image({
        .device = device,
        .extent = {source->width, source->height},
        .format = format,
        .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
    });

    if (!image.has_value()) {
        return std::unexpected(image.error());
    }

    *shared_image = image.value();

    auto slice = frame.staging_allocator.WriteContiguous(
        device,
        std::as_bytes(std::span {*pixels}),
        kBytesPerPixel
    );

    if (!slice.has_value()) {
        return std::unexpected(slice.error());
    }

    frame.retained_images.emplace_back(shared_image);
    frame.PrepareUploads();

    vk_command_transition_image_layout({
        .image = shared_image->handle,
        .command_buffer = frame.handles.upload_command_buffer,
        .new_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .dst_stage = VK_PIPELINE_STAGE_2_COPY_BIT,
        .dst_access = VK_ACCESS_2_TRANSFER_WRITE_BIT
    });

    vk_command_copy_buffer_to_image({
        .command_buffer = frame.handles.upload_command_buffer,
        .src_buffer = slice->buffer,
        .dst_image = shared_image->handle,
        .src_offset = slice->offset,
        .extent = {source->width, source->height}
    });

    vk_command_transition_image_layout({
        .image = shared_image->handle,
        .command_buffer = frame.handles.upload_command_buffer,
        .old_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .new_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        .src_stage = VK_PIPELINE_STAGE_2_COPY_BIT,
        .src_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dst_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        .dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT
    });

    cache.insert_or_assign(key, Entry {.source = source, .image = shared_image});

    return shared_image;
}

auto VKImages::Collect() -> void {
    std::erase_if(cache, [](const auto& entry) {
        return entry.second.source.expired();
    });
}

auto VKImages::Destroy() -> void {
    cache.clear();
}

VKImages::~VKImages() {
    Destroy();
}

}
