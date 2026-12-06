/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vglx/core/renderer.hpp"
#include "vglx/core/window.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_geometry_buffers.hpp"

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>

namespace vglx {

class Renderer::Impl {
public:
    static constexpr uint8_t kMaxFramesInFlight = 2;

    explicit Impl(const Renderer::Parameters& params);

    Impl(const Impl&) = delete;
    Impl(Impl&&) = delete;

    auto operator=(const Impl&) -> Impl& = delete;
    auto operator=(Impl&&) -> Impl& = delete;

    [[nodiscard]] auto Initialize(Window::Impl& window) -> std::expected<void, std::string>;

    auto Render(Scene* scene, Camera* camera, RenderTarget* target = nullptr) -> Renderer::RenderResult;

    auto Clear(RenderTarget* target = nullptr) -> void;

    auto SetViewport(const Viewport& viewport) -> void;

    auto SetClearColor(const Color& color) -> void;

    auto SetAutoClear(bool auto_clear) -> void;

    auto SetToneMapping(ToneMapping tone_mapping) -> void;

    auto SetExposure(float exposure) -> void;

    auto SetShadowMap(ShadowMap shadow_map) -> void;

    [[nodiscard]] auto RenderedObjectsPerFrame() const {
        return std::size_t {0};
    }

    [[nodiscard]] auto GetLimits() const -> const Renderer::Limits& {
        return limits_;
    }

    [[nodiscard]] auto GetDriverInfo() const -> const Renderer::DriverInfo& {
        return info_;
    }

    ~Impl();

private:
    Renderer::Parameters params_;

    Window::Impl* window_ {nullptr};

    VulkanInstance instance_;
    VulkanSurface surface_;
    VulkanDevice device_;
    VulkanSwapchain swapchain_;

    VKGeometryBuffers geometry_buffers_ {device_};

    VulkanPipeline test_pipeline_;
    VulkanBuffer test_position_buffer_;
    VulkanBuffer test_color_buffer_;

    std::array<VulkanFrame, kMaxFramesInFlight> frames_;

    Renderer::Limits limits_;
    Renderer::DriverInfo info_;

    bool recreate_swapchain_ {false};

    std::optional<std::string> fatal_error_;

    uint8_t current_frame_ {0};

    auto RenderObjects(const VulkanFrame& frame, Scene* scene, Camera* camera) -> void;
};

}
