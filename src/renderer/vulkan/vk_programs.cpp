/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_programs.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <algorithm>
#include <array>

namespace vglx {

auto VKPrograms::GetProgram(const VKShader& vertex, const VKShader& fragment) -> VulkanResult<const VKProgram*> {
    auto key = VKProgramKey {&vertex, &fragment};

    if (auto it = std::ranges::find(cache, key, &VKProgram::shaders); it != cache.end()) {
        return &*it;
    }

    auto temp_set_layout = vk_create_descriptor_set_layout(device, std::array {
        VkDescriptorSetLayoutBinding {
            .binding = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_VERTEX_BIT
        }
    });

    if (!temp_set_layout.has_value()) {
        return std::unexpected(temp_set_layout.error());
    }

    auto temp_set_layouts = std::vector {temp_set_layout.value()};

    auto temp_pipeline_layout = vk_create_pipeline_layout({
        .device = device,
        .set_layouts = temp_set_layouts,
        .push_constants = {}
    });

    if (!temp_pipeline_layout.has_value()) {
        vk_destroy_descriptor_set_layout(device, temp_set_layout.value());
        return std::unexpected(temp_pipeline_layout.error());
    }

    auto& program = cache.emplace_back(
        key,
        std::move(temp_set_layouts),
        temp_pipeline_layout.value()
    );

    return &program;
}

auto VKPrograms::Destroy() -> void {
    for (const auto& program : cache) {
        vk_destroy_pipeline_layout(device, program.pipeline_layout);
        for (auto set_layout : program.set_layouts) {
            vk_destroy_descriptor_set_layout(device, set_layout);
        }
    }
    cache.clear();
}

VKPrograms::~VKPrograms() {
    Destroy();
}

}
