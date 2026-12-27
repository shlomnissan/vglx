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
#include <cstddef>
#include <format>
#include <span>
#include <utility>
#include <vector>

namespace vglx {

namespace {

constexpr std::size_t kSceneDescriptorSetIndex = 0;
constexpr std::size_t kMaterialDescriptorSetIndex = 1;

struct DescriptorSetInfo {
    std::vector<VkDescriptorSetLayoutBinding> bindings;
};

auto get_descriptor_sets(const VKProgramKey& shaders, uint32_t max_sets) -> VulkanResult<std::vector<DescriptorSetInfo>> {
    auto sets = std::vector<DescriptorSetInfo> {};

    for (const auto* shader : {shaders.vertex, shaders.fragment}) {
        for (const auto& binding : shader->descriptor_bindings) {
            if (binding.set >= max_sets) {
                return vk_error(std::format("Descriptor set {} exceeds the device limit of {} sets", binding.set, max_sets));
            }

            if (binding.set > kMaterialDescriptorSetIndex) {
                return vk_error(std::format("Unsupported descriptor set {}", binding.set));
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

auto is_uniform_binding(const VkDescriptorSetLayoutBinding& binding) -> bool {
    return binding.binding == 0 &&
           binding.descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER &&
           binding.descriptorCount == 1;
}

auto validate_scene_layout(const DescriptorSetInfo& set) -> VulkanResult<void> {
    if (set.bindings.size() != 1 || !is_uniform_binding(set.bindings.front())) {
        return vk_error("Scene set requires a single uniform buffer at binding 0");
    }

    return {};
}

auto create_descriptor_set_layout(const VulkanDevice& device, std::vector<VkDescriptorSetLayoutBinding> bindings) -> VulkanResult<VKDescriptorSetLayout> {
    auto counts = VKDescriptorCounts {};
    for (const auto& binding : bindings) {
        switch (binding.descriptorType) {
            case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
                counts.uniform_buffers += binding.descriptorCount;
                break;
            case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:
                counts.storage_buffers += binding.descriptorCount;
                break;
            case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:
                counts.combined_image_samplers += binding.descriptorCount;
                break;
            default:
                return vk_error(std::format("Unsupported descriptor type at binding {}", binding.binding));
        }
    }

    auto layout = vk_create_descriptor_set_layout(device, bindings);
    if (!layout.has_value()) {
        return std::unexpected(layout.error());
    }

    return VKDescriptorSetLayout {
        .handle = layout.value(),
        .counts = counts,
        .bindings = std::move(bindings)
    };
}

}

auto VKPrograms::Initialize() -> VulkanResult<void> {
    constexpr auto uniform_binding = VkDescriptorSetLayoutBinding {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT
    };

    auto scene = create_descriptor_set_layout(device, {uniform_binding});
    if (!scene.has_value()) {
        Destroy();
        return std::unexpected(scene.error());
    }

    scene_layout = std::move(scene.value());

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

    auto handles = std::vector<VkDescriptorSetLayout> {};
    handles.reserve(sets->size());

    for (auto i = std::size_t {0}; i < sets.value().size(); ++i) {
        auto& set = sets.value()[i];
        if (i == kSceneDescriptorSetIndex) {
            if (!set.bindings.empty()) {
                auto result = validate_scene_layout(set);
                if (!result.has_value()) {
                    return std::unexpected(result.error());
                }
                program.uses_scene_layout = true;
            }
            handles.push_back(scene_layout.handle);
        } else if (i == kMaterialDescriptorSetIndex) {
            auto layout = GetMaterialLayout(std::move(set.bindings));
            if (!layout.has_value()) {
                return std::unexpected(layout.error());
            }

            program.material_layout = layout.value();
            handles.push_back(program.material_layout->handle);
        }
    }

    auto pipeline_layout = vk_create_pipeline_layout({
        .device = device,
        .set_layouts = handles,
        .push_constants = std::array {VKProgram::kModelPushConstantRange}
    });

    if (!pipeline_layout.has_value()) {
        return std::unexpected(pipeline_layout.error());
    }

    program.pipeline_layout = pipeline_layout.value();

    return &cache.emplace_back(std::move(program));
}

auto VKPrograms::GetMaterialLayout(std::vector<VkDescriptorSetLayoutBinding> bindings) -> VulkanResult<const VKDescriptorSetLayout*> {
    std::ranges::sort(bindings, {}, &VkDescriptorSetLayoutBinding::binding);

    for (const auto& layout : material_layouts) {
        const auto matches = std::ranges::equal(layout.bindings, bindings, [](const auto& a, const auto& b) {
            return a.binding == b.binding &&
                   a.descriptorType == b.descriptorType &&
                   a.descriptorCount == b.descriptorCount &&
                   a.stageFlags == b.stageFlags;
        });

        if (matches) return &layout;
    }

    if (bindings.empty() || !is_uniform_binding(bindings.front())) {
        return vk_error("Material set requires a single uniform buffer at binding 0");
    }

    for (const auto& binding : std::span {bindings}.subspan(1)) {
        if (binding.descriptorType != VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER || binding.descriptorCount != 1) {
            return vk_error(std::format("Material set requires a single combined image sampler at binding {}", binding.binding));
        }
    }

    auto layout = create_descriptor_set_layout(device, std::move(bindings));
    if (!layout.has_value()) {
        return std::unexpected(layout.error());
    }

    return &material_layouts.emplace_back(std::move(layout.value()));
}

auto VKPrograms::Destroy() -> void {
    for (const auto& program : cache) {
        vk_destroy_pipeline_layout(device, program.pipeline_layout);
    }

    cache.clear();

    vk_destroy_descriptor_set_layout(device, scene_layout.handle);
    for (const auto& layout : material_layouts) {
        vk_destroy_descriptor_set_layout(device, layout.handle);
    }

    scene_layout = {};
    material_layouts.clear();
}

VKPrograms::~VKPrograms() {
    Destroy();
}

}
