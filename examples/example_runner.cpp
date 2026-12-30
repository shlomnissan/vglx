/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "example_runner.hpp"

#include <cstdlib>
#include <print>

using enum vglx::Renderer::RendererStatus;

auto run_example(ExampleScene* scene, vglx::Camera* camera, const ExampleSettings& settings) -> int {
    auto window = vglx::Window {{
        .title = settings.window_title,
        .width = kWindowWidth,
        .height = kWindowHeight,
        .vsync = true
    }};

    if (auto result = window.Initialize(); !result.has_value()) {
        std::println(stderr, "{}", result.error());
        return 1;
    }

    auto renderer = vglx::Renderer {{
        .sample_count = kSampleCount,
        .clear_color = settings.clear_color,
        .tone_mapping = settings.tone_mapping,
        .exposure = settings.exposure,
        .shadow_map = settings.shadow_map
    }};

    if (auto result = renderer.Initialize(window); result.status != Success) {
        std::println(stderr, "{}", result.message);
        return 1;
    }

    window.OnResize([&](const vglx::ResizeParameters& params){
        camera->Resize(params.window_width, params.window_height);
        scene->canvas.Resize(params.window_width, params.window_height);
    });

    auto timer = vglx::FrameTimer {true};

    #ifdef VGLX_EXAMPLES_ENABLE_UI
        auto stats = vglx::Stats {};
    #endif

    auto exit_code = 0;

    while(!window.ShouldClose()) {
        window.PollEvents();
        scene->Advance(timer.Tick());

    #ifdef VGLX_EXAMPLES_ENABLE_UI
        stats.BeforeRender();
    #endif
        const auto result = renderer.Render(scene, camera);
        if (result.status == Fatal || result.status == InvalidRequest) {
            std::println(stderr, "{}", result.message);
            exit_code = 1;
            break;
        }

    #ifdef VGLX_EXAMPLES_ENABLE_UI
        stats.AfterRender(renderer.RenderedObjectsPerFrame());

        window.BeginUIFrame();
        stats.Draw();
        scene->OnDrawUI();
        window.EndUIFrame();
    #endif

        window.SwapBuffers();
    }

    if (auto result = renderer.Shutdown(); result.status != Success) {
        std::println(stderr, "{}", result.message);
        if (result.status == ShutdownPending) {
            std::exit(EXIT_FAILURE);
        }
        return 1;
    }

    return exit_code;
}
