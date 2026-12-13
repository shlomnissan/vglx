/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_programs.hpp"

#include <algorithm>

namespace vglx {

auto VKPrograms::GetProgram(const VKShader& vertex, const VKShader& fragment) -> const VKProgram& {
    auto key = VKProgramKey {&vertex, &fragment};

    if (auto it = std::ranges::find(cache, key, &VKProgram::shaders); it != cache.end()) {
        return *it;
    }

    return cache.emplace_back(key);
}

auto VKPrograms::Destroy() -> void {
    cache.clear();
}

}
