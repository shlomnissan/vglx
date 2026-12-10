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

    auto triangle = vglx::Geometry::Create();

    triangle->AddAttribute(BufferAttribute::Create({
        .name = BufferAttribute::kPosition,
        .format = BufferAttribute::Format::Float32x3
    }, {
        -0.50f,  0.5f, 0.0f,
        -0.85f, -0.5f, 0.0f,
        -0.15f, -0.5f, 0.0f
    }));

    triangle->AddAttribute(BufferAttribute::Create({
        .name = BufferAttribute::kColor,
        .format = BufferAttribute::Format::Float32x3
    }, {
        1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 1.0f
    }));

    auto quad = vglx::Geometry::Create();

    quad->AddAttribute(BufferAttribute::Create({
        .name = BufferAttribute::kPosition,
        .format = BufferAttribute::Format::Float32x3
    }, {
        0.15f,  0.5f, 0.0f,
        0.15f, -0.5f, 0.0f,
        0.85f, -0.5f, 0.0f,
        0.85f,  0.5f, 0.0f
    }));

    quad->AddAttribute(BufferAttribute::Create({
        .name = BufferAttribute::kColor,
        .format = BufferAttribute::Format::Float32x3
    }, {
        1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 1.0f,
        1.0f, 1.0f, 0.0f
    }));

    quad->SetIndices({0, 1, 2, 0, 2, 3});

    auto scene = ExampleScene::Create();
    auto material = vglx::UnlitMaterial::Create();
    scene->Add(vglx::Mesh::Create(triangle, material));
    scene->Add(vglx::Mesh::Create(quad, material));

    auto camera = ClipSpaceCamera {};

    return run_example(scene.get(), &camera, {.window_title = "Basic Geometry"});
}
