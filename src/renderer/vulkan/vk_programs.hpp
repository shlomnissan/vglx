/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vglx/math/matrix4.hpp"

#include "renderer/vulkan/driver/vk_types.hpp"
#include "renderer/vulkan/vk_shaders.hpp"

#include <cstdint>
#include <deque>
#include <vector>

namespace vglx {

struct VKProgramKey {
    const VKShader* vertex;
    const VKShader* fragment;

    auto operator==(const VKProgramKey&) const -> bool = default;
};

struct VKDescriptorCounts {
    uint32_t uniform_buffers {0};
    uint32_t storage_buffers {0};
    uint32_t combined_image_samplers {0};

    auto operator==(const VKDescriptorCounts&) const -> bool = default;
};

struct VKDescriptorSetLayout {
    VkDescriptorSetLayout handle {VK_NULL_HANDLE};
    VKDescriptorCounts counts {};
    std::vector<VkDescriptorSetLayoutBinding> bindings {};
};

struct VKProgram {
    static constexpr auto kModelPushConstantRange = VkPushConstantRange {
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = sizeof(Matrix4)
    };

    VKProgramKey shaders;

    VkPipelineLayout pipeline_layout {VK_NULL_HANDLE};
    const VKDescriptorSetLayout* texture_layout {nullptr};

    bool uses_scene_layout {false};
    bool uses_material_layout {false};
};

struct VKPrograms {
    const VulkanDevice& device;

    std::deque<VKProgram> cache {};

    VKDescriptorSetLayout scene_layout {};
    VKDescriptorSetLayout material_layout {};
    std::deque<VKDescriptorSetLayout> texture_layouts {};

    explicit VKPrograms(const VulkanDevice& device) : device(device) {}

    VKPrograms(const VKPrograms&) = delete;
    VKPrograms(VKPrograms&&) = delete;

    auto operator=(const VKPrograms&) -> VKPrograms& = delete;
    auto operator=(VKPrograms&&) -> VKPrograms& = delete;

    auto Initialize() -> VulkanResult<void>;

    auto GetProgram(const VKShader& vertex, const VKShader& fragment) -> VulkanResult<const VKProgram*>;

    auto GetTextureLayout(std::vector<VkDescriptorSetLayoutBinding> bindings) -> VulkanResult<const VKDescriptorSetLayout*>;

    auto Destroy() -> void;

    ~VKPrograms();
};

}
