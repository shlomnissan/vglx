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

#include "renderer/vulkan/driver/vk_types.hpp"
#include "renderer/vulkan/vk_frame.hpp"
#include "renderer/vulkan/vk_geometry_buffers.hpp"
#include "renderer/vulkan/vk_images.hpp"
#include "renderer/vulkan/vk_pipelines.hpp"
#include "renderer/vulkan/vk_programs.hpp"
#include "renderer/vulkan/vk_samplers.hpp"
#include "renderer/vulkan/vk_shaders.hpp"

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>

namespace vglx {

enum class VKTextureMap : uint32_t {
    BaseColorMap = 0,
    AlphaMap = 1,
    Count
};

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

    auto SetViewport(const Viewport& viewport) -> void;

    auto SetClearColor(const Color& color) -> void;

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
    Renderer::Parameters params_;

    Window::Impl* window_ {nullptr};

    VulkanDevice device_;
    VulkanInstance instance_;
    VulkanSurface surface_;
    VulkanSwapchain swapchain_;
    VkExtent2D swapchain_requested_extent_ {};
    VkSampleCountFlagBits sample_count_ {VK_SAMPLE_COUNT_1_BIT};
    VKGeometryBuffers geometry_buffers_ {device_};
    VKImages images_ {device_};
    VKSamplers samplers_ {device_};
    VKShaders shaders_ {device_};
    VKPrograms programs_ {device_};
    VKPipelines pipelines_ {device_};

    RenderLists render_lists_;

    std::array<VKFrame, kMaxFramesInFlight> frames_;

    Renderer::Limits limits_;
    Renderer::DriverInfo info_;

    std::optional<Viewport> viewport_;
    std::optional<std::string> fatal_error_;

    std::size_t rendered_objects_per_frame_ {0};

    uint8_t current_frame_ {0};

    bool recreate_swapchain_ {false};

    auto CreateFrameAttachments() -> VulkanResult<void>;

    auto RenderScene(VkCommandBuffer cmd, Scene* scene, Camera* camera) -> VulkanResult<std::size_t>;

    auto RenderObject(VkCommandBuffer cmd, const Renderable& renderable, VkDescriptorSet scene_set) -> VulkanResult<bool>;

    auto BindTextures(VkCommandBuffer cmd, const VKProgram& program, const Material& material) -> VulkanResult<void>;

    auto GetTexture(const Material& material, VKTextureMap texture_map) -> VulkanResult<VkDescriptorImageInfo>;

    auto Destroy() -> void;
};

}
