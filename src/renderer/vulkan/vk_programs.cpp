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

    // temporary set layout
    auto set_layout = vk_create_descriptor_set_layout(device, std::array {
        VkDescriptorSetLayoutBinding {
            .binding = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_VERTEX_BIT
        }
    });

    if (!set_layout.has_value()) {
        return std::unexpected(set_layout.error());
    }

    auto& program = cache.emplace_back(key);
    program.set_layouts.push_back(set_layout.value());

    return &program;
}

auto VKPrograms::Destroy() -> void {
    for (const auto& program : cache) {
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
