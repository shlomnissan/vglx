/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_descriptor_pool_allocator.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

#include "utilities/assert.hpp"

#include <algorithm>

namespace vglx {

namespace {

constexpr uint32_t kSetsPerPool = 64;

auto create_pool(const VulkanDevice& device, const VKDescriptorCounts& counts) -> VulkanResult<VkDescriptorPool> {
    auto pool_sizes = std::vector<VkDescriptorPoolSize> {};

    if (counts.uniform_buffers > 0) {
        pool_sizes.push_back({VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, counts.uniform_buffers * kSetsPerPool});
    }

    if (counts.storage_buffers > 0) {
        pool_sizes.push_back({VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, counts.storage_buffers * kSetsPerPool});
    }

    if (counts.combined_image_samplers > 0) {
        pool_sizes.push_back({VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, counts.combined_image_samplers * kSetsPerPool});
    }

    return vk_create_descriptor_pool({
        .device = device,
        .max_sets = kSetsPerPool,
        .pool_sizes = pool_sizes
    });
}

}

auto VKDescriptorPoolAllocator::Allocate(const VulkanDevice& device, const VKDescriptorSetLayout& set_layout) -> VulkanResult<VkDescriptorSet> {
    auto it = std::ranges::find(groups, set_layout.counts, &PoolGroup::counts);
    auto& group = it == groups.end() ? groups.emplace_back(set_layout.counts) : *it;
    const auto idx = group.allocated / kSetsPerPool;

    if (idx == group.pools.size()) {
        auto pool = create_pool(device, group.counts);
        if (!pool.has_value()) {
            return std::unexpected(pool.error());
        }
        group.pools.push_back(pool.value());
    }

    VGLX_ASSERT(idx < group.pools.size(), "Unexpected pool group size");

    auto result = vk_allocate_descriptor_set({
        .device = device,
        .pool = group.pools[idx],
        .set_layout = set_layout.handle
    });

    if (result.has_value()) {
        ++group.allocated;
    }

    return result;
}

auto VKDescriptorPoolAllocator::Reset(const VulkanDevice& device) -> VulkanResult<void> {
    for (auto& group : groups) {
        while (group.allocated > 0) {
            const auto idx = (group.allocated - 1) / kSetsPerPool;
            auto result = vk_reset_descriptor_pool(device, group.pools[idx]);
            if (!result.has_value()) {
                return result;
            }
            group.allocated = idx * kSetsPerPool;
        }
    }

    return {};
}

auto VKDescriptorPoolAllocator::Destroy(const VulkanDevice& device) -> void {
    for (const auto& group : groups) {
        for (auto pool : group.pools) {
            vk_destroy_descriptor_pool(device, pool);
        }
    }

    groups.clear();
}

}
