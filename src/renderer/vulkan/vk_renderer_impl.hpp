/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vglx/core/renderer.hpp"
#include "vglx/core/window.hpp"

#include "core/render_lists.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_geometry_buffers.hpp"
#include "renderer/vulkan/vk_host_buffer_allocator.hpp"
#include "renderer/vulkan/vk_transfers.hpp"

#include <array>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <vector>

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
        return rendered_objects_per_frame_;
    }

    [[nodiscard]] auto GetLimits() const -> const Renderer::Limits& {
        return limits_;
    }

    [[nodiscard]] auto GetDriverInfo() const -> const Renderer::DriverInfo& {
        return info_;
    }

    ~Impl();

private:
    struct FrameResources {
        VKHostBufferAllocator allocator;
        std::vector<std::shared_ptr<VulkanBuffer>> buffers;
    };

    Renderer::Parameters params_;

    Window::Impl* window_ {nullptr};

    VulkanInstance instance_;
    VulkanSurface surface_;
    VulkanDevice device_;
    VulkanSwapchain swapchain_;
    VkExtent2D swapchain_requested_extent_ {};
    VKTransfers transfers_ {device_};
    VKGeometryBuffers geometry_buffers_ {device_, transfers_};
    VulkanPipeline test_pipeline_;

    RenderLists render_lists_;

    std::array<VulkanFrame, kMaxFramesInFlight> frames_;
    std::array<FrameResources, kMaxFramesInFlight> frame_resources_;

    Renderer::Limits limits_;
    Renderer::DriverInfo info_;

    std::optional<std::string> fatal_error_;

    std::size_t rendered_objects_per_frame_ {0};

    uint8_t current_frame_ {0};

    bool recreate_swapchain_ {false};

    auto RenderScene(VkCommandBuffer cmd, Scene* scene, Camera* camera) -> std::expected<std::size_t, std::string>;

    auto RenderObject(VkCommandBuffer cmd, const Renderable& renderable) -> std::expected<bool, std::string>;

    auto Destroy() -> void;
};

}
