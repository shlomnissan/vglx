/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_pipelines.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <algorithm>

namespace vglx {

auto VKPipelines::GetPipeline(const VulkanPipelineProperties& properties) -> VulkanResult<VkPipeline> {
    auto it = std::ranges::find(cache, properties, &std::pair<VulkanPipelineProperties, VkPipeline>::first);
    if (it != cache.end()) {
        return it->second;
    }

    auto pipeline = vk_create_pipeline(device, properties);

    if (pipeline.has_value()) {
        cache.emplace_back(properties, pipeline.value());
    }

    return pipeline;
}

auto VKPipelines::Destroy() -> void {
    for (auto& [key, pipeline] : cache) {
        vk_destroy_pipeline(device, pipeline);
    }
    cache.clear();
}

VKPipelines::~VKPipelines() {
    Destroy();
}

}
