/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "example_runner.hpp"

struct ClipSpaceCamera : vglx::Camera {
    auto OnResize(int, int) -> void override {}
};

auto main() -> int {
    using vglx::BufferAttribute;

    auto geometry = vglx::Geometry::Create();

    geometry->AddAttribute(BufferAttribute::Create({
        .name = BufferAttribute::kPosition,
        .format = BufferAttribute::Format::Float32x3
    }, {
         0.0f,  0.5f, 0.0f,
        -0.5f, -0.5f, 0.0f,
         0.5f, -0.5f, 0.0f
    }));

    geometry->AddAttribute(BufferAttribute::Create({
        .name = BufferAttribute::kColor,
        .format = BufferAttribute::Format::Float32x3
    }, {
        1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 1.0f
    }));

    auto scene = ExampleScene::Create();
    scene->Add(vglx::Mesh::Create(geometry, vglx::UnlitMaterial::Create()));

    auto camera = ClipSpaceCamera {};
    return run_example(scene.get(), &camera, {.window_title = "Triangle"});
}
