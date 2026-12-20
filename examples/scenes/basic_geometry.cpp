/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "example_runner.hpp"

auto main() -> int {
    using vglx::BufferAttribute;

    auto camera = vglx::PerspectiveCamera::Create({
        .aspect = static_cast<float>(kWindowWidth) / static_cast<float>(kWindowHeight)
    });

    auto triangle = vglx::Geometry::Create();

    triangle->AddAttribute(BufferAttribute::Create({
        .name = BufferAttribute::kPosition,
        .format = BufferAttribute::Format::Float32x3
    }, {
        -0.2f,  0.35f, 0.0f,
        -0.6f, -0.35f, 0.0f,
         0.2f, -0.35f, 0.0f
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
        -0.2f,  0.25f, -0.15f,
        -0.2f, -0.45f, -0.15f,
         0.5f, -0.45f, -0.15f,
         0.5f,  0.25f, -0.15f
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

    scene->Add(vglx::OrbitControls::Create(camera.get(), {.radius = 1.5f}));

    return run_example(scene.get(), camera.get(), {.window_title = "Basic Geometry"});
}
