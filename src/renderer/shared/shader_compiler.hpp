/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace vglx {

enum class ShaderStage { Vertex, Fragment };

auto compile_glsl_to_spirv(std::string_view source, ShaderStage stage) -> std::expected<std::vector<uint32_t>, std::string>;

}
