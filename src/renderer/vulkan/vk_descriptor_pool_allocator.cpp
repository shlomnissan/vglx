/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_descriptor_pool_allocator.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <array>

namespace vglx {

auto VKDescriptorPoolAllocator::Allocate(const VulkanDevice& device, VkDescriptorSetLayout set_layout) -> VulkanResult<VkDescriptorSet> {
    if (pool == VK_NULL_HANDLE) {
        auto result = vk_create_descriptor_pool({
            .device = device,
            .max_sets = 1,
            .pool_sizes = std::array {
                VkDescriptorPoolSize {
                    .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                    .descriptorCount = 1,
                }
            }
        });

        if (!result.has_value()) {
            return std::unexpected(result.error());
        }

        pool = result.value();
    }

    auto result = vk_allocate_descriptor_set({
        .device = device,
        .pool = pool,
        .set_layout = set_layout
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
