/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_descriptor_pool_allocator.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

namespace vglx {

auto VKDescriptorPoolAllocator::Allocate(const VulkanDevice& device, VkDescriptorSetLayout set_layout) -> VulkanResult<VkDescriptorSet> {
    return vk_error("Not implemented");
}

auto VKDescriptorPoolAllocator::Reset(const VulkanDevice& device) -> VulkanResult<void> {
    return vk_reset_descriptor_pool(device, pool);
}

auto VKDescriptorPoolAllocator::Destroy(const VulkanDevice& device) -> void {
    vk_destroy_descriptor_pool(device, pool);
    pool = VK_NULL_HANDLE;
}

}
