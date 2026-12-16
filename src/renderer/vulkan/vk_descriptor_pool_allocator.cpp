/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_descriptor_pool_allocator.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_programs.hpp"

#include <vector>

namespace vglx {

auto VKDescriptorPoolAllocator::Allocate(const VulkanDevice& device, const VKDescriptorSetLayout& set_layout) -> VulkanResult<VkDescriptorSet> {
    if (pool == VK_NULL_HANDLE) {
        auto pool_sizes = std::vector<VkDescriptorPoolSize> {};

        const auto& counts = set_layout.counts;

        if (counts.uniform_buffers > 0) {
            pool_sizes.push_back({VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, counts.uniform_buffers});
        }

        if (counts.storage_buffers > 0) {
            pool_sizes.push_back({VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, counts.storage_buffers});
        }

        if (counts.combined_image_samplers > 0) {
            pool_sizes.push_back({VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, counts.combined_image_samplers});
        }

        auto result = vk_create_descriptor_pool({
            .device = device,
            .max_sets = 1,
            .pool_sizes = pool_sizes
        });

        if (!result.has_value()) {
            return std::unexpected(result.error());
        }

        pool = result.value();
    }

    auto result = vk_allocate_descriptor_set({
        .device = device,
        .pool = pool,
        .set_layout = set_layout.handle
    });

    return result;
}

auto VKDescriptorPoolAllocator::Reset(const VulkanDevice& device) -> VulkanResult<void> {
    return vk_reset_descriptor_pool(device, pool);
}

auto VKDescriptorPoolAllocator::Destroy(const VulkanDevice& device) -> void {
    vk_destroy_descriptor_pool(device, pool);
    pool = VK_NULL_HANDLE;
}

}
