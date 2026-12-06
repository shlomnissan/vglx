/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_renderer_impl.hpp"

#include "core/window_impl.hpp"
#include "utilities/logger.hpp"

#include <algorithm>
#include <bit>
#include <format>
#include <span>
#include <utility>

#include <glslang/Public/ShaderLang.h>
#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

namespace {

auto get_limits(const VulkanDevice& device) -> Renderer::Limits {
    const auto& limits = device.device_properties.limits;

    const auto sample_counts = limits.framebufferColorSampleCounts &
                               limits.framebufferDepthSampleCounts &
                               limits.framebufferStencilSampleCounts;

    const auto texture_units = std::min({
        limits.maxPerStageDescriptorSamplers, limits.maxPerStageDescriptorSampledImages,
        limits.maxDescriptorSetSamplers, limits.maxDescriptorSetSampledImages,
        limits.maxPerStageResources
    });

    return {
        .max_anisotropy = device.features.sampler_anisotropy ? limits.maxSamplerAnisotropy : 1.0f,
        .max_samples = std::bit_floor(sample_counts),
        .max_texture_units = texture_units,
        .max_texture_size = limits.maxImageDimension2D,
        .max_cube_map_size = limits.maxImageDimensionCube,
        .max_renderbuffer_size = std::min({
            limits.maxImageDimension2D, limits.maxFramebufferWidth, limits.maxFramebufferHeight
        })
    };
}

auto get_driver_info(const VulkanDevice& device) -> Renderer::DriverInfo {
    const auto version = device.device_properties.apiVersion;

    return {
        .vendor = device.driver_properties.driverName,
        .renderer = device.device_properties.deviceName,
        .version = std::format(
            "Vulkan {}.{}.{}",
            VK_API_VERSION_MAJOR(version),
            VK_API_VERSION_MINOR(version),
            VK_API_VERSION_PATCH(version)
        ),
        .glsl_version = glslang::GetGlslVersionString()
    };
}

}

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

    for (auto i = std::size_t {0}; i < kMaxFramesInFlight; ++i) {
        auto frame = vk_create_frame(device_);
        if (frame.has_value()) {
            frames_[i] = std::move(frame.value());
        } else {
            for (auto j = std::size_t {0}; j < i; ++j) {
                vk_destroy_frame(device_, frames_[j]);
            }
            vk_destroy_swapchain(device_, swapchain_);
            vk_destroy_device(device_);
            vk_destroy_surface(instance_, surface_);
            vk_destroy_instance(instance_);
            return std::unexpected(frame.error());
        }
    }

    window_ = &window;

    limits_ = get_limits(device_);
    info_ = get_driver_info(device_);

    Logger::Log(LogLevel::Info, "Vendor: {}", info_.vendor);
    Logger::Log(LogLevel::Info, "Renderer: {}", info_.renderer);
    Logger::Log(LogLevel::Info, "Version: {}", info_.version);
    Logger::Log(LogLevel::Info, "GLSL Version: {}", info_.glsl_version);

    //
    // TEST PASS (skips error handling)
    //

    auto vertex_positions = std::array {0.0f, 0.5f, 0.0f, -0.5f, -0.5f, 0.0f, 0.5f, -0.5f, 0.0f};
    auto vertex_colors = std::array {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};

    test_pipeline_ = vk_create_pipeline({.device = device_, .color_format = swapchain_.format}).value();

    test_position_buffer_ = vk_create_buffer({
        .device = device_,
        .size = vertex_positions.size() * sizeof(float),
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT
    }).value();

    test_color_buffer_ = vk_create_buffer({
        .device = device_,
        .size = vertex_colors.size() * sizeof(float),
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT
    }).value();

    vk_copy_data_to_buffer({
        .device = device_,
        .data = std::as_bytes(std::span{vertex_positions}),
        .destination = test_position_buffer_,
        .destination_offset = 0
    });

    vk_copy_data_to_buffer({
        .device = device_,
        .data = std::as_bytes(std::span{vertex_colors}),
        .destination = test_color_buffer_,
        .destination_offset = 0
    });

    //
    //
    //

    return {};
}

auto Renderer::Impl::Clear(RenderTarget* target) -> void {}

auto Renderer::Impl::RenderObjects(const VulkanFrame& frame, Scene* scene, Camera* camera) -> void {
    auto cmd = frame.command_buffer;

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, test_pipeline_.handle);

    const std::array buffers = {test_position_buffer_.handle, test_color_buffer_.handle};
    const std::array<VkDeviceSize, 2> offsets = {0, 0};

    vkCmdBindVertexBuffers(cmd, 0, 2, buffers.data(), offsets.data());

    vkCmdDraw(cmd, 3, 1, 0, 0);
}

auto Renderer::Impl::Render(Scene* scene, Camera* camera, RenderTarget* target) -> Renderer::RenderResult {
    if (fatal_error_) {
        return {.status = RenderStatus::Fatal, .message = *fatal_error_};
    }

    if (window_ == nullptr) {
        return {.status = RenderStatus::InvalidRequest, .message = "Vulkan renderer is not initialized"};
    }

    if (target != nullptr) {
        return {.status = RenderStatus::InvalidRequest, .message = "Vulkan renderer doesn't support render targets yet"};
    }

    if (window_->framebuffer_width == 0 || window_->framebuffer_height == 0) {
        return {.status = RenderStatus::Skipped, .message = "Framebuffer has zero extent"};
    }

    const auto fail = [this](std::string message) -> RenderResult {
        fatal_error_ = std::move(message);
        return {.status = RenderStatus::Fatal, .message = *fatal_error_};
    };

    const auto& frame = frames_[current_frame_];

    auto result = vkWaitForFences(device_.handle, 1, &frame.in_flight, VK_TRUE, UINT64_MAX);
    if (result != VK_SUCCESS) {
        return fail(std::format("Failed to wait for frame in-flight: {}", string_VkResult(result)));
    }

    if (recreate_swapchain_) {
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

        if (!swapchain.has_value()) return fail(swapchain.error());
        if (!swapchain.value()) {
            return {.status = RenderStatus::Recovering, .message = "Waiting for a nonzero surface extent to recreate the swapchain"};
        }

        vk_destroy_swapchain(device_, swapchain_);
        swapchain_ = std::move(*swapchain.value());

        recreate_swapchain_ = false;

        return {.status = RenderStatus::Skipped, .message = "Swapchain recreated; rendering will resume on the next call"};
    }

    auto next_image = vk_acquire_next_image(device_, swapchain_, frame);
    if (!next_image.has_value()) {
        return fail(next_image.error());
    }

    if (!next_image.value().has_value()) {
        recreate_swapchain_ = true;
        return {.status = RenderStatus::Recovering, .message = "Swapchain is out of date; recreation scheduled"};
    }

    auto& image = swapchain_.images[*next_image.value()];

    auto command_result = vk_cmd_begin_recording(frame.command_buffer);
    if (!command_result.has_value()) {
        return fail(command_result.error());
    }

    vk_cmd_transition_image_layout({
        .image = image.handle,
        .command_buffer = frame.command_buffer,
        .new_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .src_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .src_access = VK_ACCESS_2_NONE,
        .dst_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dst_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT
    });

    auto attachment = VkRenderingAttachmentInfo {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = image.view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {
            .color = {.float32 = {
                params_.clear_color.r,
                params_.clear_color.g,
                params_.clear_color.b,
                1.0f
            }}
        }
    };

    auto rendering_info = VkRenderingInfo {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {
            .offset = {0, 0},
            .extent = swapchain_.extent
        },
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &attachment
    };

    vkCmdBeginRendering(frame.command_buffer, &rendering_info);

    auto& extent = swapchain_.extent;
    auto vw = static_cast<float>(extent.width);
    auto vh = static_cast<float>(extent.height);
    auto viewport = VkViewport {
        .x = 0.0f,
        .y = vh,
        .width = vw,
        .height = -vh,
        .minDepth = 0.0f,
        .maxDepth = 1.0f
    };

    auto scissor = VkRect2D {.offset = {0, 0}, .extent = extent};

    vkCmdSetViewport(frame.command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(frame.command_buffer, 0, 1, &scissor);

    RenderObjects(frame, scene, camera);

    vkCmdEndRendering(frame.command_buffer);

    vk_cmd_transition_image_layout({
        .image = image.handle,
        .command_buffer = frame.command_buffer,
        .old_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .new_layout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        .src_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .src_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
        .dst_stage = VK_PIPELINE_STAGE_2_NONE,
        .dst_access = VK_ACCESS_2_NONE
    });

    command_result = vk_cmd_end_recording(frame.command_buffer);
    if (!command_result.has_value()) {
        return fail(command_result.error());
    }

    result = vkResetFences(device_.handle, 1, &frame.in_flight);
    if (result != VK_SUCCESS) {
        return fail(std::format("Failed to reset frame-in-flight fence: {}", string_VkResult(result)));
    }

    command_result = vk_submit_command_buffer({
        .queue = device_.graphics.handle,
        .command_buffer = frame.command_buffer,
        .wait_semaphore = frame.image_available,
        .wait_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .signal_semaphore = image.render_finished,
        .fence = frame.in_flight
    });

    if (!command_result.has_value()) {
        return fail(command_result.error());
    }

    auto presentation_result = vk_present(device_, swapchain_, *next_image.value());
    if (!presentation_result.has_value()) {
        return fail(presentation_result.error());
    }

    current_frame_ = (current_frame_ + 1) % kMaxFramesInFlight;

    if (presentation_result.value() != VulkanPresentationResult::Presented) {
        recreate_swapchain_ = true;
        return {
            .status = RenderStatus::Recovering,
            .message = presentation_result.value() == VulkanPresentationResult::Suboptimal
                ? "Swapchain is suboptimal, recreation scheduled"
                : "Swapchain is out of date, recreation scheduled"
        };
    }

    return {.status = RenderStatus::Success};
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
        geometry_buffers_.Destroy();
        for (auto i = std::size_t {0}; i < kMaxFramesInFlight; ++i) {
            vk_destroy_frame(device_, frames_[i]);
        }
    }

    //
    // TEST PASS
    //

    vk_destroy_buffer(device_, test_position_buffer_);
    vk_destroy_buffer(device_, test_color_buffer_);
    vk_destroy_pipeline(device_, test_pipeline_);

    //
    //
    //

    if (swapchain_.handle != VK_NULL_HANDLE) {
        vk_destroy_swapchain(device_, swapchain_);
    }

    vk_destroy_device(device_);
    vk_destroy_surface(instance_, surface_);
    vk_destroy_instance(instance_);
}

}
