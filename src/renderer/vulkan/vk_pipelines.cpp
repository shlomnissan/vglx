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

auto VKPipelines::GetPipeline(const VKPipelineProperties& properties) -> VulkanResult<VulkanPipeline> {
    auto it = std::ranges::find(cache, properties, &std::pair<VKPipelineProperties, VulkanPipeline>::first);
    if (it != cache.end()) {
        return it->second;
    }

    auto pipeline = vk_create_pipeline({
        .device = device,
        .program = *properties.program,
        .color_format = properties.color_format,
        .sample_count = properties.sample_count
    });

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
