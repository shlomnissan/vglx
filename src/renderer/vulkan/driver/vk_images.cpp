#include "renderer/vulkan/driver/vk_driver.hpp"

#include <array>
#include <utility>

namespace vglx {

auto vk_create_image(const VulkanParamsCreateImage& params) -> VulkanResult<VulkanImage> {
    auto create_info = VkImageCreateInfo {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = params.format,
        .extent = {params.extent.width, params.extent.height, 1},
        .mipLevels = params.mip_levels,
        .arrayLayers = 1,
        .samples = params.sample_count,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = params.usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
    };

    auto image = VulkanImage {.format = params.format};

    auto result = vmaCreateImage(
        params.device.allocator,
        &create_info,
        &params.allocation,
        &image.handle,
        &image.allocation,
        nullptr
    );

    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to allocate image data");
    }

    auto image_view = vk_create_image_view({
        .device = params.device,
        .image = image.handle,
        .format = params.format,
        .aspect_flags = params.aspect_flags,
        .mip_levels = params.mip_levels
    });

    if (!image_view.has_value()) {
        vk_destroy_image(params.device, image);
        return std::unexpected(image_view.error());
    }

    image.view = image_view.value();

    return image;
}

auto vk_create_image_view(const VulkanParamsCreateImageView& params) -> VulkanResult<VkImageView> {
    auto create_info = VkImageViewCreateInfo {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = params.image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = params.format,
        .subresourceRange = {
            .aspectMask = params.aspect_flags,
            .baseMipLevel = 0,
            .levelCount = params.mip_levels,
            .baseArrayLayer = 0,
            .layerCount = 1
        }
    };

    auto image_view = VkImageView {VK_NULL_HANDLE};
    auto result = vkCreateImageView(params.device.handle, &create_info, nullptr, &image_view);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create image view");
    }

    return image_view;
}

auto vk_create_sampler(const VulkanDevice& device, const VulkanSamplerProperties& properties) -> VulkanResult<VkSampler> {
    const auto create_info = VkSamplerCreateInfo {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = properties.mag_filter,
        .minFilter = properties.min_filter,
        .mipmapMode = properties.mipmap_mode,
        .addressModeU = properties.address_mode_u,
        .addressModeV = properties.address_mode_v,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .anisotropyEnable = properties.max_anisotropy > 1.0f,
        .maxAnisotropy = properties.max_anisotropy,
        .maxLod = properties.max_lod
    };

    auto sampler = VkSampler {VK_NULL_HANDLE};
    const auto result = vkCreateSampler(device.handle, &create_info, nullptr, &sampler);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create sampler");
    }

    return sampler;
}

auto vk_destroy_image(const VulkanDevice& device, VulkanImage& image) -> void {
    vk_destroy_image_view(device, image.view);
    if (image.handle && image.allocation) {
        vmaDestroyImage(device.allocator, image.handle, image.allocation);
    }

    image = {};
}

auto vk_destroy_image_view(const VulkanDevice& device, VkImageView image_view) -> void {
    if (image_view != VK_NULL_HANDLE) {
        vkDestroyImageView(device.handle, image_view, nullptr);
    }
}

auto vk_destroy_sampler(const VulkanDevice& device, VkSampler sampler) -> void {
    if (sampler != VK_NULL_HANDLE) {
        vkDestroySampler(device.handle, sampler, nullptr);
    }
}

auto vk_get_depth_image_format(const VulkanDevice& device) -> VulkanResult<VkFormat> {
    auto candidates = std::array {
        VK_FORMAT_D32_SFLOAT,
        VK_FORMAT_X8_D24_UNORM_PACK32
    };

    for (auto format : candidates) {
        auto properties = VkFormatProperties {};
        vkGetPhysicalDeviceFormatProperties(device.adapter, format, &properties);
        if ((properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0) {
            return format;
        }
    }

    return vk_error("Depth image formats are not supported");
}

auto vk_get_attachment_sample_counts(const VulkanDevice& device, VkFormat color_format, VkFormat depth_format) -> VulkanResult<VkSampleCountFlags> {
    auto supported = ~VkSampleCountFlags {0};

    for (auto [format, usage] : {
        std::pair {color_format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT},
        std::pair {depth_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT}
    }) {
        auto properties = VkImageFormatProperties {};
        auto result = vkGetPhysicalDeviceImageFormatProperties(
            device.adapter,
            format,
            VK_IMAGE_TYPE_2D,
            VK_IMAGE_TILING_OPTIMAL,
            usage | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
            0,
            &properties
        );

        if (result == VK_ERROR_FORMAT_NOT_SUPPORTED) {
            return VK_SAMPLE_COUNT_1_BIT;
        }

        if (result != VK_SUCCESS) {
            return vk_error(result, "Failed to query attachment sample counts");
        }

        supported &= properties.sampleCounts;
    }

    return supported;
}

}
