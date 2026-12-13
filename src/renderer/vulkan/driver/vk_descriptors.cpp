/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"

namespace vglx {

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

}
