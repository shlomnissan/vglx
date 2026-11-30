/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_renderer_impl.hpp"

#include "core/window_impl.hpp"

#include <format>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

Renderer::Impl::Impl(const Renderer::Parameters& params) : params_(params) {}

auto Renderer::Impl::Initialize(Window::Impl& window) -> std::expected<void, std::string> {
    if (window_ != nullptr) {
        return std::unexpected("Vulkan renderer is already initialized");
    }

    const auto extensions = window.GetRequiredVulkanExtensions();
    if (!extensions.has_value()) {
        return std::unexpected(extensions.error());
    }

    auto instance = vk_create_instance(extensions.value());
    if (instance.has_value()) {
        instance_ = std::move(instance.value());
    } else {
        return std::unexpected(instance.error());
    }

    auto surface = window.CreateVulkanSurface(instance_.handle);
    if (surface.has_value()) {
        surface_ = vk_create_surface(surface.value());
    } else {
        vk_destroy_instance(instance_);
        return std::unexpected(surface.error());
    }

    auto device = vk_create_device(instance_, surface_);
    if (device.has_value()) {
        device_ = std::move(device.value());
    } else {
        vk_destroy_surface(instance_, surface_);
        vk_destroy_instance(instance_);
        return std::unexpected(device.error());
    }

    auto swapchain = vk_create_swapchain({
        .device = device_,
        .surface = surface_,
        .extent = {
            static_cast<uint32_t>(window.framebuffer_width),
            static_cast<uint32_t>(window.framebuffer_height)
        },
        .vsync = window.GetVSync()
    });

    if (swapchain.has_value() && swapchain.value()) {
        swapchain_ = std::move(*swapchain.value());
    } else {
        vk_destroy_device(device_);
        vk_destroy_surface(instance_, surface_);
        vk_destroy_instance(instance_);
        return std::unexpected(!swapchain.has_value()
            ? swapchain.error()
            : "Cannot initialize the Vulkan renderer with a zero-sized framebuffer"
        );
    }

    auto frame = vk_create_frame(device_);
    if (frame.has_value()) {
        frame_ = std::move(frame.value());
    } else {
        vk_destroy_swapchain(device_, swapchain_);
        vk_destroy_device(device_);
        vk_destroy_surface(instance_, surface_);
        vk_destroy_instance(instance_);
        return std::unexpected(frame.error());
    }

    window_ = &window;

    return {};
}

auto Renderer::Impl::Clear(RenderTarget* target) -> void {}

auto Renderer::Impl::Render(Scene* scene, Camera* camera, RenderTarget* target) -> std::expected<void, std::string> {
    if (window_ == nullptr) {
        return std::unexpected("Vulkan renderer is not initialized");
    }

    if (target != nullptr) {
        return std::unexpected("Vulkan renderer doesn't support render targets yet");
    }

    if (window_->framebuffer_width == 0 || window_->framebuffer_height == 0) {
        return {};
    }

    auto result = vkWaitForFences(device_.handle, 1, &frame_.in_flight, VK_TRUE, UINT64_MAX);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to wait for frame in-flight: {}", string_VkResult(result)));
    }

    auto next_image = vk_acquire_next_image(device_, swapchain_, frame_);
    if (!next_image.has_value()) {
        return std::unexpected(next_image.error());
    }

    if (!next_image.value().has_value()) {
        result = vkDeviceWaitIdle(device_.handle);
        if (result != VK_SUCCESS) {
            return std::unexpected(std::format("Failed to wait on device during swapchain recreation: {}", string_VkResult(result)));
        }

        auto swapchain = vk_create_swapchain({
            .device = device_,
            .surface = surface_,
            .extent = {
                static_cast<uint32_t>(window_->framebuffer_width),
                static_cast<uint32_t>(window_->framebuffer_height)
            },
            .vsync = window_->GetVSync(),
            .old_swapchain = swapchain_.handle
        });

        if (!swapchain.has_value()) return std::unexpected(swapchain.error());
        if (!swapchain.value()) return {};

        vk_destroy_swapchain(device_, swapchain_);

        swapchain_ = std::move(*swapchain.value());

        return {};
    }

    result = vkResetCommandBuffer(frame_.command_buffer, 0);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to reset graphics command buffer: {}", string_VkResult(result)));
    }

    auto begin_info = VkCommandBufferBeginInfo {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    result = vkBeginCommandBuffer(frame_.command_buffer, &begin_info);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to begin recording command: {}", string_VkResult(result)));
    }

    // next: record the clear and layout transitions

    result = vkEndCommandBuffer(frame_.command_buffer);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to end recording commands: {}", string_VkResult(result)));
    }

    auto submit_wait_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = frame_.image_available,
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT
    };

    auto submit_signal_info = VkSemaphoreSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = swapchain_.images[*next_image.value()].render_finished,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
    };

    auto submit_command_buffer_info = VkCommandBufferSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = frame_.command_buffer
    };

    auto submit_info = VkSubmitInfo2 {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1u,
        .pWaitSemaphoreInfos = &submit_wait_info,
        .commandBufferInfoCount = 1u,
        .pCommandBufferInfos = &submit_command_buffer_info,
        .signalSemaphoreInfoCount = 1u,
        .pSignalSemaphoreInfos = &submit_signal_info
    };

    result = vkResetFences(device_.handle, 1, &frame_.in_flight);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to reset frame-in-flight fence: {}", string_VkResult(result)));
    }

    result = vkQueueSubmit2(device_.graphics.handle, 1, &submit_info, frame_.in_flight);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to submit graphics command buffer: {}", string_VkResult(result)));
    }

    // next: present image

    return {};
}

auto Renderer::Impl::SetViewport(const Viewport& viewport) -> void {}

auto Renderer::Impl::SetClearColor(const Color& color) -> void {
    params_.clear_color = color;
}

auto Renderer::Impl::SetAutoClear(bool auto_clear) -> void {}

auto Renderer::Impl::SetToneMapping(ToneMapping tone_mapping) -> void {}

auto Renderer::Impl::SetExposure(float exposure) -> void {}

auto Renderer::Impl::SetShadowMap(ShadowMap shadow_map) -> void {}

Renderer::Impl::~Impl() {
    if (device_.handle != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device_.handle);
        vk_destroy_frame(device_, frame_);
    }

    if (swapchain_.handle != VK_NULL_HANDLE) {
        vk_destroy_swapchain(device_, swapchain_);
    }

    vk_destroy_device(device_);
    vk_destroy_surface(instance_, surface_);
    vk_destroy_instance(instance_);
}

}
