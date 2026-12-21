/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vglx/math/matrix4.hpp"

namespace vglx {

struct SceneUniforms {
    alignas(16) Matrix4 view {1.0f};
    alignas(16) Matrix4 projection {1.0f};
};

struct DrawUniforms {
    alignas(16) Matrix4 model {1.0f};
};

}
