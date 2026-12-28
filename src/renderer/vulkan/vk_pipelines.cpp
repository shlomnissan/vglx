/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_pipelines.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_programs.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace vglx {

auto VKPipelines::Initialize() -> VulkanResult<void> {
    auto result = vk_create_pipeline_cache(device);
    if (!result.has_value()) {
        return std::unexpected(result.error());
    }

    pipeline_cache = result.value();

    return {};
}

auto VKPipelines::GetPipeline(const VKPipelineKey& key) -> VulkanResult<VkPipeline> {
    auto it = std::ranges::find(cache, key, &std::pair<VKPipelineKey, VkPipeline>::first);
    if (it != cache.end()) {
        return it->second;
    }

    constexpr auto entries = std::array {
        VkSpecializationMapEntry {
            .constantID = 0,
            .offset = offsetof(VKShaderConstants, use_alpha_test),
            .size = sizeof(VkBool32)
        },
        VkSpecializationMapEntry {
            .constantID = 1,
            .offset = offsetof(VKShaderConstants, premultiply_alpha),
            .size = sizeof(VkBool32)
        }
    };

    const auto specialization = VkSpecializationInfo {
        .mapEntryCount = static_cast<uint32_t>(entries.size()),
        .pMapEntries = entries.data(),
        .dataSize = sizeof(key.constants),
        .pData = &key.constants
    };

    const auto& program = *key.program;
    const auto& vertex = *program.shaders.vertex;
    auto pipeline = vk_create_pipeline({
        .device = device,
        .properties = key.properties,
        .vertex_module = vertex.handle,
        .fragment_module = program.shaders.fragment->handle,
        .pipeline_layout = program.pipeline_layout,
        .vertex_bindings = vertex.vertex_bindings,
        .vertex_attributes = vertex.vertex_descriptions,
        .fragment_constants = &specialization,
        .pipeline_cache = pipeline_cache
    });

    if (pipeline.has_value()) {
        cache.emplace_back(key, pipeline.value());
    }

    return pipeline;
}

auto VKPipelines::Destroy() -> void {
    for (auto& [key, pipeline] : cache) {
        vk_destroy_pipeline(device, pipeline);
    }

    cache.clear();

    vk_destroy_pipeline_cache(device, pipeline_cache);

    pipeline_cache = VK_NULL_HANDLE;
}

VKPipelines::~VKPipelines() {
    Destroy();
}

}
