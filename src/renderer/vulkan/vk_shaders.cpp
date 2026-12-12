/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_shaders.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <optional>
#include <span>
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

    if (properties.use_vertex_color) {
        shader.setPreamble("#define VERTEX_ATTR_COLOR\n");
    }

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

auto vertex_attribute_type(const SpvReflectInterfaceVariable& input) -> std::optional<VKShaderVertexAttribute::Type> {
    using Type = VKShaderVertexAttribute::Type;

    const auto& type = *input.type_description;
    if (!(type.type_flags & SPV_REFLECT_TYPE_FLAG_FLOAT) || input.numeric.scalar.width != 32) {
        return std::nullopt;
    }

    switch (type.op) {
        case SpvOpTypeFloat: return Type::Float;
        case SpvOpTypeVector:
            switch (input.numeric.vector.component_count) {
                case 2: return Type::Vector2;
                case 3: return Type::Vector3;
                case 4: return Type::Vector4;
            }
            break;
        case SpvOpTypeMatrix:
            if (input.numeric.matrix.column_count == 3 && input.numeric.matrix.row_count == 3) {
                return Type::Matrix3;
            }
            if (input.numeric.matrix.column_count == 4 && input.numeric.matrix.row_count == 4) {
                return Type::Matrix4;
            }
            break;
        default: break;
    }
    return std::nullopt;
}

auto reflect_vertex_input(std::span<const uint32_t> byte_code, VKShader& shader) -> std::expected<void, std::string> {
    const auto fail = [](std::string_view message) {
        return std::unexpected(std::format("Failed to reflect SPIR-V vertex shader: {}", message));
    };

    const auto module = spv_reflect::ShaderModule {
        byte_code.size_bytes(),
        byte_code.data(),
        SPV_REFLECT_MODULE_FLAG_NO_COPY
    };

    if (module.GetResult() != SPV_REFLECT_RESULT_SUCCESS) {
        return fail(std::format("reflection error {}", static_cast<int>(module.GetResult())));
    }

    const auto* entry = spvReflectGetEntryPoint(&module.GetShaderModule(), "main");
    if (entry == nullptr) {
        return fail("missing entry point 'main'");
    }

    auto attributes = std::vector<VKShaderVertexAttribute> {};
    attributes.reserve(entry->input_variable_count);

    for (const auto* input : std::span {entry->input_variables, entry->input_variable_count}) {
        if (input->decoration_flags & SPV_REFLECT_DECORATION_BUILT_IN) continue;

        if (input->name == nullptr || input->name[0] == '\0') {
            return fail(std::format("unnamed vertex input at location {}", input->location));
        }

        if (input->location == UINT32_MAX) {
            return fail(std::format("vertex input {} has no location", input->name));
        }

        if (input->component != UINT32_MAX && input->component != 0) {
            return fail(std::format("vertex input {} unsupported component {}", input->name, input->component));
        }

        const auto type = vertex_attribute_type(*input);
        if (!type.has_value()) {
            return fail(std::format("vertex input '{}' at location {} has an unsupported type", input->name, input->location));
        }

        attributes.push_back({.name = input->name, .location = input->location, .type = *type});
    }

    std::ranges::sort(attributes, {}, &VKShaderVertexAttribute::location);
    shader.vertex_attributes = std::move(attributes);

    return {};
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
    if (stage == ShaderStage::Vertex) {
        auto result = reflect_vertex_input(byte_code.value(), shader);
        if (!result.has_value()) return vk_error(result.error());
    }

    auto handle = vk_create_shader_module(device, byte_code.value());
    if (!handle.has_value()) {
        return std::unexpected(handle.error());
    }

    shader.handle = handle.value();
    cache.emplace_back(key, std::move(shader));

    return std::cref(cache.back().second);
}

auto VKShaders::GetProgram(const VKShaderProperties& properties) -> VulkanResult<VKProgram> {
    auto vertex_shader = GetShader(ShaderStage::Vertex, properties);
    if (!vertex_shader.has_value()) {
        return std::unexpected(vertex_shader.error());
    }

    auto fragment_shader = GetShader(ShaderStage::Fragment, properties);
    if (!fragment_shader.has_value()) {
        return std::unexpected(fragment_shader.error());
    }

    return VKProgram {
        .vertex = vertex_shader->get(),
        .fragment = fragment_shader->get()
    };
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
