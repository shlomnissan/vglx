/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_shaders.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "utilities/assert.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <SPIRV/GlslangToSpv.h>
#include <spirv_reflect.h>

#include "renderer/vulkan/shaders/headers/unlit_material_vert.h"
#include "renderer/vulkan/shaders/headers/unlit_material_frag.h"

namespace vglx {

namespace {

struct GlslangProcess {
    bool initialized {glslang::InitializeProcess()};

    ~GlslangProcess() {
        if (initialized) glslang::FinalizeProcess();
    }
};

auto compile_glsl_to_spirv(ShaderStage stage, const VKShaderProperties& properties, std::string_view source) -> std::expected<std::vector<uint32_t>, std::string> {
    if (source.empty()) {
        return std::unexpected("Failed to compile shader: source is empty");
    }

    if (source.size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
        return std::unexpected("Failed to compile shader: source is too large");
    }

    auto language = EShLanguage {};
    switch (stage) {
        case ShaderStage::Vertex: language = EShLangVertex; break;
        case ShaderStage::Fragment: language = EShLangFragment; break;
        default: return std::unexpected("Failed to compile shader: unsupported shader stage");
    }

    static const auto process = GlslangProcess {};
    if (!process.initialized) {
        return std::unexpected("Failed to initialize glslang");
    }

    auto shader = glslang::TShader {language};
    auto data = source.data();
    auto length = static_cast<int>(source.size());

    shader.setStringsWithLengths(&data, &length, 1);
    shader.setEnvInput(glslang::EShSourceGlsl, language, glslang::EShClientVulkan, 100);
    shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_3);
    shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_6);

    auto preamble = std::string {};
    if (properties.use_vertex_color) preamble += "#define USE_VERTEX_ATTR_COLOR\n";
    if (properties.use_vertex_uv) preamble += "#define USE_VERTEX_ATTR_UV\n";
    if (properties.use_instancing) preamble += "#define USE_INSTANCING\n";
    if (properties.use_base_color_map) preamble += "#define USE_BASE_COLOR_MAP\n";
    if (properties.use_alpha_map) preamble += "#define USE_ALPHA_MAP\n";

    shader.setPreamble(preamble.c_str());

    auto messages = static_cast<EShMessages>(EShMsgSpvRules | EShMsgVulkanRules);
    if (!shader.parse(GetDefaultResources(), 450, false, messages)) {
        return std::unexpected(std::format("Failed to compile shader: {}", shader.getInfoLog()));
    }

    auto program = glslang::TProgram {};
    program.addShader(&shader);
    if (!program.link(messages)) {
        return std::unexpected(std::format("Failed to link shader: {}", program.getInfoLog()));
    }

    auto spirv = std::vector<uint32_t> {};
    glslang::GlslangToSpv(*program.getIntermediate(language), spirv);
    if (spirv.empty()) {
        return std::unexpected("Failed to generate SPIR-V");
    }

    return spirv;
}

auto vertex_attribute_format(const SpvReflectInterfaceVariable& input) -> std::optional<BufferAttribute::Format> {
    using enum BufferAttribute::Format;

    const auto& type = *input.type_description;
    if (!(type.type_flags & SPV_REFLECT_TYPE_FLAG_FLOAT) || input.numeric.scalar.width != 32) {
        return std::nullopt;
    }

    switch (type.op) {
        case SpvOpTypeFloat: return Float32x1;
        case SpvOpTypeVector:
            switch (input.numeric.vector.component_count) {
                case 2: return Float32x2;
                case 3: return Float32x3;
                case 4: return Float32x4;
            }
            break;
        case SpvOpTypeMatrix:
            if (input.numeric.matrix.column_count == 4 && input.numeric.matrix.row_count == 4) {
                return Float32x16;
            }
            break;
        default: break;
    }
    return std::nullopt;
}

struct VertexInputFormat {
    VkFormat format;
    uint32_t column_size;
    uint32_t column_count {1};
};

auto get_vertex_input_format(BufferAttribute::Format format) -> VertexInputFormat {
    using enum BufferAttribute::Format;
    switch (format) {
        case Float32x1: return {VK_FORMAT_R32_SFLOAT, sizeof(float)};
        case Float32x2: return {VK_FORMAT_R32G32_SFLOAT, 2 * sizeof(float)};
        case Float32x3: return {VK_FORMAT_R32G32B32_SFLOAT, 3 * sizeof(float)};
        case Float32x4: return {VK_FORMAT_R32G32B32A32_SFLOAT, 4 * sizeof(float)};
        case Float32x16: return {VK_FORMAT_R32G32B32A32_SFLOAT, 4 * sizeof(float), 4};
        default: VGLX_UNREACHABLE();
    }
}

auto fail(std::string_view message) -> std::unexpected<std::string> {
    return std::unexpected(std::format("Failed to reflect SPIR-V: {}", message));
}

auto reflect_vertex_input(const SpvReflectEntryPoint& entry, VKShader& shader) -> std::expected<void, std::string> {
    auto attributes = std::vector<VKShaderVertexAttribute> {};
    attributes.reserve(entry.input_variable_count);

    for (const auto* input : std::span {entry.input_variables, entry.input_variable_count}) {
        if (input->decoration_flags & SPV_REFLECT_DECORATION_BUILT_IN) continue;

        if (input->name == nullptr || input->name[0] == '\0') {
            return fail(std::format("unnamed vertex input at location {}", input->location));
        }

        if (input->component != UINT32_MAX && input->component != 0) {
            return fail(std::format("vertex input {} unsupported component {}", input->name, input->component));
        }

        const auto format = vertex_attribute_format(*input);
        if (!format.has_value()) {
            return fail(std::format("vertex input '{}' at location {} has an unsupported type", input->name, input->location));
        }

        attributes.push_back({.name = input->name, .location = input->location, .format = *format});
    }

    std::ranges::sort(attributes, {}, &VKShaderVertexAttribute::location);
    shader.vertex_attributes = std::move(attributes);
    shader.vertex_bindings.reserve(shader.vertex_attributes.size());
    shader.vertex_descriptions.reserve(shader.vertex_attributes.size());

    for (const auto& attribute : shader.vertex_attributes) {
        const auto binding = static_cast<uint32_t>(shader.vertex_bindings.size());
        const auto [format, column_size, column_count] = get_vertex_input_format(attribute.format);
        const auto per_instance = attribute.name == BufferAttribute::kInstanceTransform ||
                                  attribute.name == BufferAttribute::kInstanceColor;

        shader.vertex_bindings.push_back({
            .binding = binding,
            .stride = column_size * column_count,
            .inputRate = per_instance ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX
        });

        for (auto column = uint32_t {0}; column < column_count; ++column) {
            shader.vertex_descriptions.push_back({
                .location = attribute.location + column,
                .binding = binding,
                .format = format,
                .offset = column * column_size
            });
        }
    }

    return {};
}

auto reflect_descriptor_bindings(const SpvReflectEntryPoint& entry, VKShader& shader) -> std::expected<void, std::string> {
    shader.descriptor_bindings.reserve(entry.used_uniform_count);

    for (const auto& set : std::span {entry.descriptor_sets, entry.descriptor_set_count}) {
        for (const auto* binding : std::span {set.bindings, set.binding_count}) {
            if (binding->count == 0) {
                return fail(std::format(
                    "runtime-sized descriptor arrays are unsupported (set {}, binding {})",
                    set.set,
                    binding->binding
                ));
            }

            shader.descriptor_bindings.push_back({
                .set = set.set,
                .binding = binding->binding,
                .count = binding->count,
                .type = static_cast<VkDescriptorType>(binding->descriptor_type),
                .stages = static_cast<VkShaderStageFlags>(entry.shader_stage)
            });
        }
    }

    return {};
}

auto reflect_spirv(std::span<const uint32_t> byte_code, VKShader& shader) -> std::expected<void, std::string> {
    const auto module = spv_reflect::ShaderModule {
        byte_code.size_bytes(),
        byte_code.data(),
        SPV_REFLECT_MODULE_FLAG_NO_COPY
    };

    if (module.GetResult() != SPV_REFLECT_RESULT_SUCCESS) {
        return fail(std::format("error {}", static_cast<int>(module.GetResult())));
    }

    const auto* entry = spvReflectGetEntryPoint(&module.GetShaderModule(), "main");
    if (entry == nullptr) {
        return fail("missing entry point 'main'");
    }

    if (entry->shader_stage == SPV_REFLECT_SHADER_STAGE_VERTEX_BIT) {
        auto result = reflect_vertex_input(*entry, shader);
        if (!result.has_value()) return result;
    }

    return reflect_descriptor_bindings(*entry, shader);
}

}

auto VKShaders::GetShader(ShaderStage stage, const VKShaderProperties& properties) -> VulkanResult<std::reference_wrapper<const VKShader>> {
    auto key = VKShaderKey {stage, properties};

    if (auto it = std::ranges::find(cache, key, &std::pair<VKShaderKey, VKShader>::first); it != cache.end()) {
        return std::cref(it->second);
    }

    auto source = stage == ShaderStage::Vertex
        ? _SHADER_unlit_material_vert
        : _SHADER_unlit_material_frag;

    auto byte_code = compile_glsl_to_spirv(stage, properties, source);
    if (!byte_code.has_value()) {
        return vk_error(byte_code.error());
    }

    auto shader = VKShader {};
    auto result = reflect_spirv(byte_code.value(), shader);
    if (!result.has_value()) {
        return vk_error(result.error());
    }

    auto handle = vk_create_shader_module(device, byte_code.value());
    if (!handle.has_value()) {
        return std::unexpected(handle.error());
    }

    shader.handle = handle.value();
    cache.emplace_back(key, std::move(shader));

    return std::cref(cache.back().second);
}

auto VKShaders::Destroy() -> void {
    for (const auto& [key, shader] : cache) {
        vkDestroyShaderModule(device.handle, shader.handle, nullptr);
    }
    cache.clear();
}

VKShaders::~VKShaders() {
    Destroy();
}

}
