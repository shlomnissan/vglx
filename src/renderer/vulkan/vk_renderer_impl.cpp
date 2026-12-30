/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_renderer_impl.hpp"

#include "vglx/geometries/geometry.hpp"
#include "vglx/materials/material.hpp"
#include "vglx/scene/fog.hpp"
#include "vglx/scene/instanced_mesh.hpp"

#include "core/window_impl.hpp"
#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_materials.hpp"
#include "renderer/vulkan/vk_uniforms.hpp"
#include "utilities/logger.hpp"
#include "utilities/assert.hpp"

#include <algorithm>
#include <bit>
#include <format>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <glslang/Public/ShaderLang.h>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

namespace {

auto get_primitive_topology(Geometry::PrimitiveType primitive) -> VkPrimitiveTopology {
    using enum Geometry::PrimitiveType;
    switch (primitive) {
        case Triangles: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        case Lines: return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
        case LineStrip: return VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
    }
    VGLX_UNREACHABLE();
}

auto get_limits(const VulkanDevice& device, VkSampleCountFlags sample_counts) -> Renderer::Limits {
    const auto& limits = device.device_properties.limits;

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

auto get_viewport(const VulkanDevice& device, VkExtent2D extent, const std::optional<Renderer::Viewport>& requested) -> std::optional<VkViewport> {
    const auto [x, y, width, height] = requested.value_or(Renderer::Viewport {
        .width = static_cast<int>(extent.width),
        .height = static_cast<int>(extent.height)
    });

    const auto viewport = VkViewport {
        .x = static_cast<float>(x),
        .y = static_cast<float>(extent.height) - static_cast<float>(y),
        .width = static_cast<float>(width),
        .height = -static_cast<float>(height),
        .minDepth = 0.0f,
        .maxDepth = 1.0f
    };

    const auto& limits = device.device_properties.limits;
    const auto [max_width, max_height] = limits.maxViewportDimensions;
    const auto [min_bound, max_bound] = limits.viewportBoundsRange;

    if (width <= 0 || height <= 0 ||
        std::cmp_greater(width, max_width) ||
        std::cmp_greater(height, max_height) ||
        viewport.x < min_bound ||
        viewport.x + viewport.width > max_bound ||
        viewport.y > max_bound ||
        viewport.y + viewport.height < min_bound
    ) {
        return std::nullopt;
    }

    return viewport;
}

auto is_out_of_memory(std::optional<VkResult> result) -> bool {
    return result == VK_ERROR_OUT_OF_HOST_MEMORY || result == VK_ERROR_OUT_OF_DEVICE_MEMORY;
}

}

Renderer::Impl::Impl(const Renderer::Parameters& params) : params_(params) {}

auto Renderer::Impl::Initialize(Window::Impl& window) -> std::expected<void, std::string> {
    const auto fail = [this](std::string message) -> std::expected<void, std::string> {
        Destroy();
        return std::unexpected(std::move(message));
    };

    const auto extensions = window.GetRequiredVulkanExtensions();
    if (!extensions.has_value()) return fail(extensions.error());

    auto instance = vk_create_instance(extensions.value());
    if (!instance.has_value()) return fail(instance.error().message);
    instance_ = std::move(instance.value());

    auto surface = window.CreateVulkanSurface(instance_.handle);
    if (!surface.has_value()) return fail(surface.error());
    surface_ = vk_create_surface(surface.value());

    auto device = vk_create_device(instance_, surface_);
    if (!device.has_value()) return fail(device.error().message);
    device_ = std::move(device.value());

    const auto framebuffer_extent = VkExtent2D {
        static_cast<uint32_t>(window.framebuffer_width),
        static_cast<uint32_t>(window.framebuffer_height)
    };

    auto swapchain = vk_create_swapchain({
        .device = device_,
        .surface = surface_,
        .extent = framebuffer_extent,
        .vsync = window.GetVSync()
    });

    if (!swapchain.has_value()) return fail(swapchain.error().message);
    if (!swapchain.value()) {
        return fail("Cannot initialize the Vulkan renderer with a zero-sized framebuffer");
    }
    swapchain_ = std::move(*swapchain.value());
    swapchain_requested_extent_ = framebuffer_extent;

    for (std::size_t i = 0; i < frames_.size(); ++i) {
        auto& frame = frames_[i];
        auto result = frame.Initialize(device_);
        if (!result.has_value()) return fail(result.error().message);

        vk_set_debug_name(device_, VK_OBJECT_TYPE_COMMAND_BUFFER, frame.handles.draw_command_buffer, "Frame[{}] Draw", i);
        vk_set_debug_name(device_, VK_OBJECT_TYPE_COMMAND_BUFFER, frame.handles.upload_command_buffer, "Frame[{}] Upload", i);
    }

    auto result = CreateFrameAttachments();
    if (!result.has_value()) return fail(result.error().message);

    result = programs_.Initialize();
    if (!result.has_value()) {
        return fail(result.error().message);
    }

    result = pipelines_.Initialize();
    if (!result.has_value()) {
        const auto& error = result.error();
        if (!is_out_of_memory(error.result)) return fail(error.message);
        Logger::Log(LogLevel::Warning, "{}. Continuing without a pipeline cache", error.message);
    }

    window_ = &window;

    info_ = get_driver_info(device_);

    Logger::Log(LogLevel::Info, "Vendor: {}", info_.vendor);
    Logger::Log(LogLevel::Info, "Renderer: {}", info_.renderer);
    Logger::Log(LogLevel::Info, "Version: {}", info_.version);
    Logger::Log(LogLevel::Info, "GLSL Version: {}", info_.glsl_version);

    return {};
}

auto Renderer::Impl::CreateFrameAttachments() -> VulkanResult<void> {
    auto depth_format = vk_get_depth_image_format(device_);
    if (!depth_format.has_value()) {
        return std::unexpected(depth_format.error());
    }

    auto supported = vk_get_attachment_sample_counts(device_, swapchain_.format, depth_format.value());
    if (!supported.has_value()) {
        return std::unexpected(supported.error());
    }

    auto samples = VK_SAMPLE_COUNT_1_BIT;
    for (int count = VK_SAMPLE_COUNT_64_BIT; count > 1; count /= 2) {
        if (count <= params_.sample_count && (supported.value() & count) != 0) {
            samples = static_cast<VkSampleCountFlagBits>(count);
            break;
        }
    }

    for (std::size_t i = 0; i < frames_.size(); ++i) {
        auto& frame = frames_[i];
        auto result = frame.CreateColorAttachment(device_, swapchain_.extent, swapchain_.format, samples);
        if (!result.has_value()) return result;

        result = frame.CreateDepthAttachment(device_, swapchain_.extent, depth_format.value(), samples);
        if (!result.has_value()) return result;

        vk_set_debug_name(device_, VK_OBJECT_TYPE_IMAGE, frame.depth_attachment.handle, "Frame[{}] Depth", i);
        vk_set_debug_name(device_, VK_OBJECT_TYPE_IMAGE_VIEW, frame.depth_attachment.view, "Frame[{}] Depth View", i);
        vk_set_debug_name(device_, VK_OBJECT_TYPE_IMAGE, frame.color_attachment.handle, "Frame[{}] MSAA Color", i);
        vk_set_debug_name(device_, VK_OBJECT_TYPE_IMAGE_VIEW, frame.color_attachment.view, "Frame[{}] MSAA Color View", i);
    }

    sample_count_ = samples;
    limits_ = get_limits(device_, supported.value());

    return {};
}

auto Renderer::Impl::RenderScene(VkCommandBuffer command_buffer, Scene* scene, Camera* camera) -> VulkanResult<std::size_t> {
    scene->UpdateTransformHierarchy();
    camera->UpdateViewMatrix();

    auto scene_uniforms = SceneUniforms {
        .view = camera->view_matrix,
        .projection = camera->projection_matrix
    };

    if (scene->fog.has_value()) {
        const auto& fog = scene->fog.value();
        scene_uniforms.fog_color = fog.color;
        scene_uniforms.fog_density = fog.density;
        scene_uniforms.fog_near = fog.near;
        scene_uniforms.fog_far = fog.far;
        scene_uniforms.fog_mode = fog.type == Fog::Type::Linear
            ? SceneUniforms::FogMode::Linear
            : SceneUniforms::FogMode::Exponential;
    }

    auto scene_set = frames_[current_frame_].GetSceneDescriptorSet({
        .device = device_,
        .layout = programs_.scene_layout,
        .uniforms = scene_uniforms
    });

    if (!scene_set.has_value()) {
        return std::unexpected(scene_set.error());
    }

    render_lists_.ProcessScene(scene, camera);

    auto bound_sets = BoundDescriptorSets {};
    auto drawn = std::size_t {0};
    for (const auto& [name, list] : {
        std::pair {"Opaque", render_lists_.Opaque()},
        std::pair {"Transparent", render_lists_.Transparent()}
    }) {
        if (list.empty()) continue;

        vk_command_begin_debug_label(command_buffer, name);
        for (auto* renderable : list) {
            const auto mirrored = renderable->IsCachedWorldTransformMirrored() != camera->view_mirrored;
            vkCmdSetFrontFace(command_buffer, mirrored ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE);

            auto result = RenderObject(command_buffer, *renderable, scene_set.value(), bound_sets);
            if (!result.has_value()) {
                auto error = result.error();
                if (is_out_of_memory(error.result)) {
                    Logger::LogOnce(LogLevel::Warning, "Skipped rendering {}. {}", renderable->DisplayName(), error.message);
                    continue;
                }

                error.message = std::format("Failed to render {}: {}", renderable->DisplayName(), error.message);
                vk_command_end_debug_label(command_buffer);
                return std::unexpected(std::move(error));
            }

            if (result.value()) {
                ++drawn;
            }
        }
        vk_command_end_debug_label(command_buffer);
    }

    return drawn;
}

auto Renderer::Impl::RenderObject(VkCommandBuffer command_buffer, const Renderable& renderable, VkDescriptorSet scene_set, BoundDescriptorSets& bound_sets) -> VulkanResult<bool> {
    const auto handle_resource_error = [&](const VulkanError& error) -> VulkanResult<bool> {
        if (error.result.has_value()) return std::unexpected(error);

        Logger::LogOnce(LogLevel::Error, "Skipped rendering {}. {}", renderable.DisplayName(), error.message);
        return false;
    };

    auto& frame = frames_[current_frame_];
    auto material = renderable.GetMaterial();
    const auto material_info = get_material_info(*material);
    if (!material_info.has_value()) {
        Logger::LogOnce(
            LogLevel::Error,
            "Skipped rendering {}. Unsupported material {}",
            renderable.DisplayName(),
            Material::TypeToString(material->GetType())
        );
        return false;
    }

    const auto geometry = renderable.GetGeometry();

    auto instanced_mesh = static_cast<const InstancedMesh*>(nullptr);
    if (renderable.GetNodeType() == Node::Type::InstancedMesh) {
        instanced_mesh = static_cast<const InstancedMesh*>(&renderable);
    }

    auto instance_count = instanced_mesh != nullptr ? static_cast<uint32_t>(instanced_mesh->GetDrawCount()) : 1u;
    if (instance_count == 0) return false;

    auto vertex_properties = material_info->vertex_properties;
    vertex_properties.use_vertex_color = geometry->GetAttribute(BufferAttribute::kColor) != nullptr;
    vertex_properties.use_instancing = instanced_mesh != nullptr;

    auto fragment_properties = material_info->fragment_properties;
    fragment_properties.use_vertex_color = vertex_properties.use_vertex_color || vertex_properties.use_instancing;

    auto vertex_shader = shaders_.GetShader(ShaderStage::Vertex, material_info->vertex, vertex_properties);
    if (!vertex_shader.has_value()) return handle_resource_error(vertex_shader.error());

    auto fragment_shader = shaders_.GetShader(ShaderStage::Fragment, material_info->fragment, fragment_properties);
    if (!fragment_shader.has_value()) return handle_resource_error(fragment_shader.error());

    auto program = programs_.GetProgram(vertex_shader->get(), fragment_shader->get());
    if (!program.has_value()) return handle_resource_error(program.error());

    const auto& vertex = vertex_shader->get();
    const auto& attrs = vertex.vertex_attributes;

    auto buffers = std::vector<VkBuffer>(attrs.size());
    for (auto i = std::size_t {0}; i < attrs.size(); ++i) {
        const auto input_rate = vertex.vertex_bindings[i].inputRate;
        const auto per_instance = input_rate == VK_VERTEX_INPUT_RATE_INSTANCE && instanced_mesh != nullptr;
        auto attribute = per_instance
            ? instanced_mesh->GetInstanceAttribute(attrs[i].name)
            : geometry->GetAttribute(attrs[i].name);

        if (attribute == nullptr) {
            Logger::LogOnce(
                LogLevel::Error,
                "Skipped rendering {}. Missing vertex attribute {}",
                renderable.DisplayName(),
                attrs[i].name
            );

            return false;
        }

        if (attribute->format != attrs[i].format) {
            Logger::LogOnce(
                LogLevel::Error,
                "Skipped rendering {}. Incompatible format for vertex attribute {}",
                renderable.DisplayName(),
                attrs[i].name
            );
            return false;
        }

        auto buffer = geometry_buffers_.GetVertexAttributeBuffer(*attribute, frame);
        if (!buffer.has_value()) {
            return std::unexpected(buffer.error());
        }

        // skip rendering object if attribute buffer is unavailable
        if (buffer.value() == nullptr) {
            return false;
        }

        buffers[i] = buffer.value()->handle;
    }

    auto index_count = geometry->GetIndexData().size();
    auto index_buffer = std::shared_ptr<VulkanBuffer> {};
    if (index_count > 0) {
        const auto indices = geometry_buffers_.GetIndexBuffer(*geometry, frame);
        if (!indices.has_value()) {
            return std::unexpected(indices.error());
        }

        // skip rendering object if index buffer is unavailable
        if (indices.value() == nullptr) {
            return false;
        }

        index_buffer = indices.value();
    }

    const auto& state = material_info->state;

    auto wireframe = state.wireframe && geometry->primitive == Geometry::PrimitiveType::Triangles;
    if (wireframe && !device_.features.fill_mode_non_solid) {
        Logger::LogOnce(LogLevel::Warning, "Vulkan device does not support wireframe rendering");
        wireframe = false;
    }

    auto pipeline = pipelines_.GetPipeline({
        .program = program.value(),
        .properties = {
            .color_format = swapchain_.format,
            .depth_format = frame.depth_attachment.format,
            .topology = get_primitive_topology(geometry->primitive),
            .polygon_mode = wireframe ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL,
            .cull_mode = state.cull_mode,
            .depth_test = state.depth_test,
            .depth_write = state.depth_write,
            .depth_compare_op = state.depth_compare_op,
            .blend = state.blend,
            .sample_count = sample_count_
        },
        .constants = material_info->constants
    });

    if (!pipeline.has_value()) {
        return std::unexpected(pipeline.error());
    }

    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.value());

    vkCmdSetDepthBiasEnable(command_buffer, state.depth_bias);
    if (state.depth_bias) {
        vkCmdSetDepthBias(command_buffer, state.depth_bias_constant_factor, 0.0f, state.depth_bias_slope_factor);
    }

    VkDescriptorSet material_set {VK_NULL_HANDLE};

    if (const auto* layout = program.value()->material_layout) {
        auto result = frame.GetMaterialDescriptorSet({
            .device = device_,
            .images = images_,
            .samplers = samplers_,
            .material = std::move(material),
            .layout = *layout,
            .material_info = *material_info
        });

        if (!result.has_value()) {
            return handle_resource_error(result.error());
        }

        material_set = result.value();
    }

    if (program.value()->uses_scene_layout && scene_set != bound_sets.scene) {
        vk_command_bind_descriptor_set({
            .command_buffer = command_buffer,
            .pipeline_layout = program.value()->pipeline_layout,
            .descriptor_set = scene_set,
            .set_index = 0
        });
        bound_sets.scene = scene_set;
    }

    if (material_set != VK_NULL_HANDLE && material_set != bound_sets.material) {
        vk_command_bind_descriptor_set({
            .command_buffer = command_buffer,
            .pipeline_layout = program.value()->pipeline_layout,
            .descriptor_set = material_set,
            .set_index = 1
        });
        bound_sets.material = material_set;
    }

    constexpr auto range = VKProgram::kModelPushConstantRange;

    vkCmdPushConstants(
        command_buffer,
        program.value()->pipeline_layout,
        range.stageFlags,
        range.offset,
        range.size,
        &renderable.GetCachedWorldTransform()
    );

    const auto offsets = std::vector<VkDeviceSize>(attrs.size());
    vkCmdBindVertexBuffers(command_buffer, 0, buffers.size(), buffers.data(), offsets.data());

    if (index_buffer != nullptr) {
        vkCmdBindIndexBuffer(command_buffer, index_buffer->handle, 0, VK_INDEX_TYPE_UINT32);
        vkCmdDrawIndexed(command_buffer, static_cast<uint32_t>(index_count), instance_count, 0, 0, 0);
    } else {
        vkCmdDraw(command_buffer, geometry->VertexCount(), instance_count, 0, 0);
    }

    return true;
}

auto Renderer::Impl::Render(Scene* scene, Camera* camera, RenderTarget* target) -> Renderer::RendererResult {
    const auto fail = [this](std::string message) -> RendererResult {
        fatal_error_ = std::move(message);
        return {.status = RendererStatus::Fatal, .message = *fatal_error_};
    };

    const auto invalid = [this](std::string message) -> RendererResult {
        return {.status = RendererStatus::InvalidRequest, .message = std::move(message)};
    };

    const auto skip = [](std::string message) -> RendererResult {
        return {.status = RendererStatus::Skipped, .message = std::move(message)};
    };

    if (fatal_error_) {
        return fail(*fatal_error_);
    }

    if (target != nullptr) {
        return invalid("Vulkan renderer doesn't support render targets yet");
    }

    if (scene == nullptr || camera == nullptr) {
        return invalid("Vulkan rendering requires a scene and camera");
    }

    const auto framebuffer_extent = VkExtent2D {
        static_cast<uint32_t>(window_->framebuffer_width),
        static_cast<uint32_t>(window_->framebuffer_height)
    };

    if (framebuffer_extent.width == 0 || framebuffer_extent.height == 0) {
        return skip("Framebuffer has zero extent");
    }

    if (framebuffer_extent.width != swapchain_requested_extent_.width ||
        framebuffer_extent.height != swapchain_requested_extent_.height) {
        recreate_swapchain_ = true;
    }

    auto& frame = frames_[current_frame_].handles;

    auto result = vkWaitForFences(device_.handle, 1, &frame.in_flight, VK_TRUE, UINT64_MAX);
    if (result != VK_SUCCESS) {
        const auto message = std::format("Failed to wait for frame in-flight: {}", string_VkResult(result));
        return is_out_of_memory(result) ? skip(message) : fail(message);
    }

    if (auto result = frames_[current_frame_].Reset(device_); !result.has_value()) {
        return fail(result.error().message);
    }

    images_.Collect();

    if (recreate_swapchain_) {
        auto swapchain = vk_create_swapchain({
            .device = device_,
            .surface = surface_,
            .extent = framebuffer_extent,
            .vsync = window_->GetVSync(),
            .old_swapchain = swapchain_.handle
        });

        if (!swapchain.has_value()) return fail(swapchain.error().message);
        if (!swapchain.value()) {
            return {
                .status = RendererStatus::Recovering,
                .message = "Waiting for a nonzero surface extent to recreate the swapchain"
            };
        }

        vk_destroy_swapchain(device_, swapchain_);
        swapchain_ = std::move(*swapchain.value());
        swapchain_requested_extent_ = framebuffer_extent;

        auto attachments = CreateFrameAttachments();
        if (!attachments.has_value()) return fail(attachments.error().message);

        recreate_swapchain_ = false;
    }

    const auto viewport = get_viewport(device_, swapchain_.extent, viewport_);
    if (!viewport.has_value()) {
        return {
            .status = RendererStatus::InvalidRequest,
            .message = "Invalid viewport dimensions or bounds"
        };
    }

    auto next_image = vk_acquire_next_image(device_, swapchain_, frame);
    if (!next_image.has_value()) {
        const auto& error = next_image.error();
        return is_out_of_memory(error.result) ? skip(error.message) : fail(error.message);
    }

    if (!next_image.value().has_value()) {
        recreate_swapchain_ = true;
        return {
            .status = RendererStatus::Recovering,
            .message = "Swapchain is out of date, recreation scheduled"
        };
    }

    auto command_result = vk_command_begin_recording(frame.upload_command_buffer);
    if (!command_result.has_value()) {
        return fail(command_result.error().message);
    }

    command_result = vk_command_begin_recording(frame.draw_command_buffer);
    if (!command_result.has_value()) {
        return fail(command_result.error().message);
    }

    auto& image = swapchain_.images[*next_image.value()];
    const auto& frame_color = frames_[current_frame_].color_attachment;
    const auto use_msaa = sample_count_ != VK_SAMPLE_COUNT_1_BIT;
    auto command_buffer = frame.draw_command_buffer;

    vk_command_transition_image_layout({
        .image = image.handle,
        .command_buffer = command_buffer,
        .new_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .src_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .src_access = VK_ACCESS_2_NONE,
        .dst_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dst_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT
    });

    if (use_msaa) {
        vk_command_transition_image_layout({
            .image = frame_color.handle,
            .command_buffer = command_buffer,
            .new_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .dst_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            .dst_access = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT
        });
    }

    vk_command_transition_image_layout({
        .image = frames_[current_frame_].depth_attachment.handle,
        .command_buffer = command_buffer,
        .old_layout = VK_IMAGE_LAYOUT_UNDEFINED,
        .new_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        .dst_stage = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
        .dst_access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
        .aspect_mask = VK_IMAGE_ASPECT_DEPTH_BIT
    });

    auto color_attachment = VkRenderingAttachmentInfo {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = use_msaa ? frame_color.view : image.view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .resolveMode = use_msaa ? VK_RESOLVE_MODE_AVERAGE_BIT : VK_RESOLVE_MODE_NONE,
        .resolveImageView = use_msaa ? image.view : VK_NULL_HANDLE,
        .resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = use_msaa ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {
            .color = {.float32 = {
                params_.clear_color.r,
                params_.clear_color.g,
                params_.clear_color.b,
                1.0f
            }}
        }
    };

    auto depth_attachment = VkRenderingAttachmentInfo {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = frames_[current_frame_].depth_attachment.view,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .clearValue = {.depthStencil = {.depth = 0.0f}}
    };

    auto rendering_info = VkRenderingInfo {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {
            .offset = {0, 0},
            .extent = swapchain_.extent
        },
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color_attachment,
        .pDepthAttachment = &depth_attachment
    };

    vk_command_begin_debug_label(command_buffer, "Scene");
    vkCmdBeginRendering(command_buffer, &rendering_info);

    vkCmdSetViewport(command_buffer, 0, 1, &viewport.value());
    vkCmdSetScissor(command_buffer, 0, 1, &rendering_info.renderArea);

    const auto drawn = RenderScene(command_buffer, scene, camera);
    vkCmdEndRendering(command_buffer);
    vk_command_end_debug_label(command_buffer);

    if (!drawn.has_value() && !is_out_of_memory(drawn.error().result)) {
        return fail(drawn.error().message);
    }

    vk_command_transition_image_layout({
        .image = image.handle,
        .command_buffer = command_buffer,
        .old_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .new_layout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        .src_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .src_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
        .dst_stage = VK_PIPELINE_STAGE_2_NONE,
        .dst_access = VK_ACCESS_2_NONE
    });

    command_result = vk_command_end_recording(frame.draw_command_buffer);
    if (!command_result.has_value()) {
        return fail(command_result.error().message);
    }

    command_result = frames_[current_frame_].EndUploadRecording();
    if (!command_result.has_value()) {
        return fail(command_result.error().message);
    }

    result = vkResetFences(device_.handle, 1, &frame.in_flight);
    if (result != VK_SUCCESS) {
        return fail(std::format("Failed to reset frame-in-flight fence: {}", string_VkResult(result)));
    }

    command_result = vk_command_submit_frame(device_, frame, image);

    if (!command_result.has_value()) {
        return fail(command_result.error().message);
    }

    rendered_objects_per_frame_ = drawn.value_or(0);

    auto presentation_result = vk_present(device_, swapchain_, *next_image.value());
    if (!presentation_result.has_value()) {
        return fail(presentation_result.error().message);
    }

    current_frame_ = (current_frame_ + 1) % kMaxFramesInFlight;

    if (presentation_result.value() != VulkanPresentationResult::Presented) {
        recreate_swapchain_ = true;
        return {
            .status = RendererStatus::Recovering,
            .message = presentation_result.value() == VulkanPresentationResult::Suboptimal
                ? "Swapchain is suboptimal, recreation scheduled"
                : "Swapchain is out of date, recreation scheduled"
        };
    }

    if (!drawn.has_value()) {
        return skip(drawn.error().message);
    }

    return {.status = RendererStatus::Success};
}

auto Renderer::Impl::SetViewport(const Viewport& viewport) -> void {
    viewport_ = viewport;
}

auto Renderer::Impl::SetClearColor(const Color& color) -> void {
    params_.clear_color = color;
}

auto Renderer::Impl::SetToneMapping(ToneMapping tone_mapping) -> void {}

auto Renderer::Impl::SetExposure(float exposure) -> void {}

auto Renderer::Impl::SetShadowMap(ShadowMap shadow_map) -> void {}

auto Renderer::Impl::Shutdown() -> RendererResult {
    const auto result = vkDeviceWaitIdle(device_.handle);
    if (result != VK_SUCCESS &&
         result != VK_ERROR_DEVICE_LOST) {
        return
        {
            .status = RendererStatus::ShutdownPending,
            .message = std::format("Failed to wait for the device during shutdown: {}", string_VkResult(result))
        };
    }

    Destroy();

    if (result == VK_ERROR_DEVICE_LOST) {
        return {
            .status = RendererStatus::Fatal,
            .message = "Device lost during shutdown (VK_ERROR_DEVICE_LOST)"
        };
    }

    return {.status = RendererStatus::Success};
}

auto Renderer::Impl::Destroy() -> void {
    if (device_.handle != VK_NULL_HANDLE) {
        geometry_buffers_.Destroy();
        samplers_.Destroy();
        images_.Destroy();
        pipelines_.Destroy();
        programs_.Destroy();
        shaders_.Destroy();

        for (auto& frame : frames_) {
            frame.Destroy(device_);
        }
    }

    if (swapchain_.handle != VK_NULL_HANDLE) {
        vk_destroy_swapchain(device_, swapchain_);
    }

    vk_destroy_device(device_);
    vk_destroy_surface(instance_, surface_);
    vk_destroy_instance(instance_);

    swapchain_requested_extent_ = {};
    window_ = nullptr;
}

}
