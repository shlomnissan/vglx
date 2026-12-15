/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"

namespace vglx {

auto vk_allocate_descriptor_set(const VulkanParamsAllocateDescriptorSet& params) -> VulkanResult<VkDescriptorSet> {
    auto allocate_info = VkDescriptorSetAllocateInfo {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = params.pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &params.set_layout
    };

    auto descriptor_set = VkDescriptorSet {VK_NULL_HANDLE};
    auto result = vkAllocateDescriptorSets(params.device.handle, &allocate_info, &descriptor_set);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to allocate descriptor set");
    }

    return descriptor_set;
}

auto vk_create_descriptor_pool(const VulkanParamsCreateDescriptorPool& params) -> VulkanResult<VkDescriptorPool> {
    auto create_info = VkDescriptorPoolCreateInfo {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = params.max_sets,
        .poolSizeCount = static_cast<uint32_t>(params.pool_sizes.size()),
        .pPoolSizes = params.pool_sizes.data()
    };

    auto descriptor_pool = VkDescriptorPool {VK_NULL_HANDLE};
    auto result = vkCreateDescriptorPool(params.device.handle, &create_info, nullptr, &descriptor_pool);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create descriptor pool");
    }

    return descriptor_pool;
}

auto vk_create_descriptor_set_layout(const VulkanDevice& device, std::span<const VkDescriptorSetLayoutBinding> bindings) -> VulkanResult<VkDescriptorSetLayout> {
    auto create_info = VkDescriptorSetLayoutCreateInfo {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data()
    };

    auto set_layout = VkDescriptorSetLayout {VK_NULL_HANDLE};
    auto result = vkCreateDescriptorSetLayout(device.handle, &create_info, nullptr, &set_layout);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create descriptor set layout");
    }

    return set_layout;
}

auto vk_destroy_descriptor_set_layout(const VulkanDevice& device, VkDescriptorSetLayout set_layout) -> void {
    if (set_layout != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(device.handle, set_layout, nullptr);
    }
}

auto vk_destroy_descriptor_pool(const VulkanDevice& device, VkDescriptorPool descriptor_pool) -> void {
    if (descriptor_pool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(device.handle, descriptor_pool, nullptr);
    }
}

auto vk_reset_descriptor_pool(const VulkanDevice& device, VkDescriptorPool descriptor_pool) -> VulkanResult<void> {
    if (descriptor_pool != VK_NULL_HANDLE) {
        auto result = vkResetDescriptorPool(device.handle, descriptor_pool, 0);
        if (result != VK_SUCCESS) {
            return vk_error(result, "Failed to reset descriptor pool");
        }
    }

    return {};
}

auto vk_update_descriptor_set(const VulkanDevice& device, std::span<const VkWriteDescriptorSet> writes) -> void {
    vkUpdateDescriptorSets(device.handle, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
}

}
