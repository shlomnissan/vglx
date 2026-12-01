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

    auto command_result = vk_begin_command_buffer(frame_.command_buffer);
    if (!command_result.has_value()) {
        return std::unexpected(command_result.error());
    }

    // record commands

    command_result = vk_end_command_buffer(frame_.command_buffer);
    if (!command_result.has_value()) {
        return std::unexpected(command_result.error());
    }

    command_result = vk_submit_frame({
        .device = device_,
        .frame = frame_,
        .image = swapchain_.images[*next_image.value()]
    });

    if (!command_result.has_value()) {
        return std::unexpected(command_result.error());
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
