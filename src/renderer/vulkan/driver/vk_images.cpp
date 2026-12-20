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
        .mipLevels = 1,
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
        .aspect_flags = params.aspect_flags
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
            usage,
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
