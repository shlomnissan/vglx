/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/vk_shaders.hpp"

#include <deque>

namespace vglx {

struct VKProgramKey {
    const VKShader* vertex;
    const VKShader* fragment;

    auto operator==(const VKProgramKey&) const -> bool = default;
};

struct VKProgram {
    VKProgramKey shaders;
};

struct VKPrograms {
    std::deque<VKProgram> cache {};

    VKPrograms() = default;

    VKPrograms(const VKPrograms&) = delete;
    VKPrograms(VKPrograms&&) = delete;

    auto operator=(const VKPrograms&) -> VKPrograms& = delete;
    auto operator=(VKPrograms&&) -> VKPrograms& = delete;

    auto GetProgram(const VKShader& vertex, const VKShader& fragment) -> const VKProgram&;

    auto Destroy() -> void;
};

}
