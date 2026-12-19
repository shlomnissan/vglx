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
#include <format>
#include <utility>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

namespace {

struct DescriptorSetInfo {
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    VKDescriptorCounts counts {};
};

auto get_descriptor_sets(const VKProgramKey& shaders, uint32_t max_sets) -> VulkanResult<std::vector<DescriptorSetInfo>> {
    auto sets = std::vector<DescriptorSetInfo> {};

    for (const auto* shader : {shaders.vertex, shaders.fragment}) {
        for (const auto& binding : shader->descriptor_bindings) {
            if (binding.set >= max_sets) {
                return vk_error(std::format("Descriptor set {} exceeds the device limit of {} sets", binding.set, max_sets));
            }

            if (binding.set >= sets.size()) sets.resize(binding.set + 1);

            auto& set = sets[binding.set];
            auto it = std::ranges::find(set.bindings, binding.binding, &VkDescriptorSetLayoutBinding::binding);
            if (it != set.bindings.end()) {
                if (it->descriptorType != binding.type || it->descriptorCount != binding.count) {
                    return vk_error(std::format("Incompatible descriptors at set {}, binding {}", binding.set, binding.binding));
                }

                it->stageFlags |= binding.stages;

                continue;
            }

            switch (binding.type) {
                case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
                    set.counts.uniform_buffers += binding.count;
                    break;
                case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:
                    set.counts.storage_buffers += binding.count;
                    break;
                case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:
                    set.counts.combined_image_samplers += binding.count;
                    break;
                default:
                    return vk_error(std::format(
                        "Unsupported descriptor type {} at set {}, binding {}",
                        string_VkDescriptorType(binding.type), binding.set, binding.binding
                    ));
            }

            set.bindings.push_back({
                .binding = binding.binding,
                .descriptorType = binding.type,
                .descriptorCount = binding.count,
                .stageFlags = binding.stages
            });
        }
    }

    return sets;
}

auto validate_scene_layout(const DescriptorSetInfo& set) -> VulkanResult<void> {
    if (set.bindings.size() != 1) {
        return vk_error("Scene uniform set 0 requires exactly one binding");
    }

    const auto& binding = set.bindings.front();
    if (binding.binding != 0 ||
        binding.descriptorType != VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ||
        binding.descriptorCount != 1) {
        return vk_error("Scene uniform set 0 requires a single uniform buffer at binding 0");
    }

    return {};
}

auto destroy_program(const VulkanDevice& device, const VKProgram& program) -> void {
    vk_destroy_pipeline_layout(device, program.pipeline_layout);
    for (const auto& set_layout : program.owned_set_layouts) {
        vk_destroy_descriptor_set_layout(device, set_layout.handle);
    }
}

}

auto VKPrograms::Initialize() -> VulkanResult<void> {
    auto result = vk_create_descriptor_set_layout(device, std::array {
        VkDescriptorSetLayoutBinding {
            .binding = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT
        }
    });

    if (!result.has_value()) {
        return std::unexpected(result.error());
    }

    scene_layout = VKDescriptorSetLayout {
        .handle = result.value(),
        .counts = {.uniform_buffers = 1}
    };

    return {};
}

auto VKPrograms::GetProgram(const VKShader& vertex, const VKShader& fragment) -> VulkanResult<const VKProgram*> {
    auto key = VKProgramKey {&vertex, &fragment};

    if (auto it = std::ranges::find(cache, key, &VKProgram::shaders); it != cache.end()) {
        return &*it;
    }

    auto sets = get_descriptor_sets(key, device.device_properties.limits.maxBoundDescriptorSets);
    if (!sets.has_value()) {
        return std::unexpected(sets.error());
    }

    auto program = VKProgram {.shaders = key};

    if (!sets->empty() && !sets->front().bindings.empty()) {
        auto& scene = sets->front();
        auto result = validate_scene_layout(scene);
        if (!result.has_value()) {
            return std::unexpected(result.error());
        }

        program.uses_scene_layout = true;
    }

    auto handles = std::vector<VkDescriptorSetLayout> {};
    program.owned_set_layouts.reserve(sets->size() - (program.uses_scene_layout ? 1 : 0));
    handles.reserve(sets->size());

    for (auto i = std::size_t {0}; i < sets.value().size(); ++i) {
        if (i == 0 && program.uses_scene_layout) {
            handles.push_back(scene_layout.handle);
        } else {
            const auto& set = sets.value()[i];
            auto layout = vk_create_descriptor_set_layout(device, set.bindings);
            if (!layout.has_value()) {
                destroy_program(device, program);
                return std::unexpected(layout.error());
            }

            program.owned_set_layouts.push_back({
                .handle = layout.value(),
                .counts = set.counts
            });

            handles.push_back(layout.value());
        }
    }

    auto pipeline_layout = vk_create_pipeline_layout({
        .device = device,
        .set_layouts = handles,
        .push_constants = {}
    });

    if (!pipeline_layout.has_value()) {
        destroy_program(device, program);
        return std::unexpected(pipeline_layout.error());
    }

    program.pipeline_layout = pipeline_layout.value();

    return &cache.emplace_back(std::move(program));
}

auto VKPrograms::Destroy() -> void {
    vk_destroy_descriptor_set_layout(device, scene_layout.handle);
    scene_layout.handle = VK_NULL_HANDLE;

    for (const auto& program : cache) {
        destroy_program(device, program);
    }

    cache.clear();
}

VKPrograms::~VKPrograms() {
    Destroy();
}

}
