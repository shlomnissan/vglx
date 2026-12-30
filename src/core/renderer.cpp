/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vglx/core/renderer.hpp"

#include "vglx/core/render_target.hpp"
#include "vglx/core/window.hpp"
#include "utilities/assert.hpp"

#include <utility>

#ifdef VGLX_RENDERER_OPENGL
#include "renderer/gl/gl_renderer_impl.hpp"
#endif

#ifdef VGLX_RENDERER_VULKAN
#include "renderer/vulkan/vk_renderer_impl.hpp"
#endif

namespace vglx {

Renderer::Renderer(const Renderer::Parameters& params) : params_(params) {}

auto Renderer::Initialize(Window& window) -> RendererResult {
    if (shutdown_started_) {
        return {
            .status = RendererStatus::InvalidRequest,
            .message = "Renderer shutdown has started"
        };
    }

    if (impl_) {
        return {
            .status = RendererStatus::InvalidRequest,
            .message = "Renderer is already initialized"
        };
    }

    auto impl = std::make_unique<Impl>(params_);
    if (viewport_) {
        impl->SetViewport(*viewport_);
    }

    if (auto result = impl->Initialize(*window.impl_); !result.has_value()) {
        return {
            .status = RendererStatus::InitializationFailed,
            .message = std::move(result.error())
        };
    }

    impl_ = std::move(impl);

    return {.status = RendererStatus::Success};
}

auto Renderer::Shutdown() -> RendererResult {
    auto result = RendererResult {.status = RendererStatus::Success};

    if (!impl_) return result;

    shutdown_started_ = true;

#ifdef VGLX_RENDERER_VULKAN
    result = impl_->Shutdown();
    if (result.status == RendererStatus::ShutdownPending) {
        return result;
    }
#endif

    impl_.reset();

    return result;
}

auto Renderer::Render(Scene* scene, Camera* camera, RenderTarget* target) -> Renderer::RendererResult {
    if (shutdown_started_) {
        return {
            .status = RendererStatus::InvalidRequest,
            .message = "Renderer shutdown has started"
        };
    }

    if (!impl_) {
        return {
            .status = RendererStatus::InvalidRequest,
            .message = "Renderer is not initialized"
        };
    }

    return impl_->Render(scene, camera, target);
}

auto Renderer::SetViewport(const Viewport& viewport) -> void {
    if (impl_) {
        impl_->SetViewport(viewport);
    } else {
        viewport_ = viewport;
    }
}

auto Renderer::SetClearColor(const Color& color) -> void {
    if (impl_) {
        impl_->SetClearColor(color);
    } else {
        params_.clear_color = color;
    }
}

auto Renderer::SetToneMapping(ToneMapping tone_mapping) -> void {
    if (impl_) {
        impl_->SetToneMapping(tone_mapping);
    } else {
        params_.tone_mapping = tone_mapping;
    }
}

auto Renderer::SetExposure(float exposure) -> void {
    if (impl_) {
        impl_->SetExposure(exposure);
    } else {
        params_.exposure = exposure;
    }
}

auto Renderer::SetShadowMap(ShadowMap shadow_map) -> void {
    if (impl_) {
        impl_->SetShadowMap(shadow_map);
    } else {
        params_.shadow_map = shadow_map;
    }
}

auto Renderer::RenderedObjectsPerFrame() const -> size_t {
    return impl_ ? impl_->RenderedObjectsPerFrame() : 0;
}

auto Renderer::GetLimits() const -> Limits {
    return impl_ ? impl_->GetLimits() : Limits {};
}

auto Renderer::GetDriverInfo() const -> DriverInfo {
    return impl_ ? impl_->GetDriverInfo() : DriverInfo {};
}

Renderer::~Renderer() {
    VGLX_ASSERT(!impl_, "Complete Renderer::Shutdown() before destroying the renderer");
}

}
