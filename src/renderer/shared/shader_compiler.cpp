/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/shared/shader_compiler.hpp"

#include <format>
#include <limits>

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <SPIRV/GlslangToSpv.h>

namespace vglx {

namespace {

struct GlslangProcess {
    bool initialized {glslang::InitializeProcess()};

    ~GlslangProcess() {
        if (initialized) glslang::FinalizeProcess();
    }
};

}

auto compile_glsl_to_spirv(std::string_view source, ShaderStage stage) -> std::expected<std::vector<uint32_t>, std::string> {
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

}
