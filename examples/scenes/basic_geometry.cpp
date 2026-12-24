/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include <memory>
#include <print>

#include "example_runner.hpp"

struct Scene : public ExampleScene {
    vglx::Mesh* quad_mesh {nullptr};

    Scene() {
        using vglx::BufferAttribute;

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
            -0.35f,  0.35f, 0.0f,
            -0.35f, -0.35f, 0.0f,
             0.35f, -0.35f, 0.0f,
             0.35f,  0.35f, 0.0f
        }));

        quad->AddAttribute(BufferAttribute::Create({
            .name = BufferAttribute::kTexCoord,
            .format = BufferAttribute::Format::Float32x2
        }, {
            0.0f, 1.0f,
            0.0f, 0.0f,
            1.0f, 0.0f,
            1.0f, 1.0f
        }));

        quad->SetIndices({0, 1, 2, 0, 2, 3});

        auto texture = vglx::LoadTexture(ASSETS_DIR "/textures/checker.png");
        if (!texture.has_value()) {
            std::println(stderr, "{}", texture.error());
        }

        auto quad_material = vglx::UnlitMaterial::Create({.texture_map = texture.value_or(nullptr)});
        quad_material->side = vglx::Material::Side::TwoSided;

        quad_mesh = Add(vglx::Mesh::Create(quad, quad_material));
        quad_mesh->transform.SetPosition({0.15f, -0.1f, -0.15f});

        auto triangle_material = vglx::UnlitMaterial::Create();
        triangle_material->side = vglx::Material::Side::TwoSided;
        triangle_material->transparent = true;
        triangle_material->opacity = 0.7f;

        Add(vglx::Mesh::Create(triangle, triangle_material));
    }

    auto OnUpdate(float dt) -> void override {
        quad_mesh->transform.Rotate(vglx::Vector3::UnitZ(), dt);
    }
};

auto main() -> int {
    auto camera = vglx::PerspectiveCamera::Create({
        .aspect = static_cast<float>(kWindowWidth) / static_cast<float>(kWindowHeight)
    });

    auto scene = std::make_unique<Scene>();
    scene->Add(vglx::OrbitControls::Create(camera.get(), {.radius = 1.5f}));

    return run_example(scene.get(), camera.get(), {.window_title = "Basic Geometry"});
}
