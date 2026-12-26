/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_renderer_impl.hpp"

#include "vglx/geometries/geometry.hpp"
#include "vglx/materials/unlit_material.hpp"
#include "vglx/scene/fog.hpp"
#include "vglx/scene/instanced_mesh.hpp"
#include "vglx/textures/texture_2d.hpp"

#include "core/window_impl.hpp"
#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_uniforms.hpp"
#include "utilities/logger.hpp"
#include "utilities/assert.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <exception>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include <glslang/Public/ShaderLang.h>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

namespace {

using MaterialUniforms = std::variant<UnlitMaterialUniforms>;

auto get_material_uniforms(Material& material) -> std::optional<MaterialUniforms> {
    if (material.GetType() == Material::Type::UnlitMaterial) {
        auto& m = static_cast<UnlitMaterial&>(material);
        return UnlitMaterialUniforms {
            .color = m.color,
            .opacity = m.opacity,
            .alpha_test = m.alpha_test,
            .transparent = m.transparent,
            .fog = m.fog,
            .uv_transform = UniformMatrix3 {m.uv_transform.Get()}
        };
    }

    return std::nullopt;
}

auto get_material_texture(const Material& material, VKTextureMap texture_map) -> Texture* {
    if (material.GetType() == Material::Type::UnlitMaterial) {
        const auto& m = static_cast<const UnlitMaterial&>(material);
        if (texture_map == VKTextureMap::BaseColorMap) return m.texture_map.get();
        if (texture_map == VKTextureMap::AlphaMap) return m.alpha_map.get();
    }

    return nullptr;
}

auto get_blend_state(Material::Blending blending) -> VulkanBlendState {
    using enum Material::Blending;
    switch (blending) {
        case None: return {};
        case Normal: return {
            true,
            VK_BLEND_FACTOR_SRC_ALPHA,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA
        };
        case Additive: return {
            true,
            VK_BLEND_FACTOR_SRC_ALPHA,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE
        };
        case Subtractive: return {
            true,
            VK_BLEND_FACTOR_ZERO,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA
        };
        case Multiply: return {
            true,
            VK_BLEND_FACTOR_DST_COLOR,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA
        };
    }
    VGLX_UNREACHABLE();
}

auto get_cull_mode(Material::Side side) -> VkCullModeFlags {
    using enum Material::Side;
    switch (side) {
        case Front: return VK_CULL_MODE_BACK_BIT;
        case Back: return VK_CULL_MODE_FRONT_BIT;
        case TwoSided: return VK_CULL_MODE_NONE;
    }
    VGLX_UNREACHABLE();
}

auto get_depth_compare_op(Material::Depth depth) -> VkCompareOp {
    using enum Material::Depth;
    switch (depth) {
        case Less: return VK_COMPARE_OP_LESS;
        case Equal: return VK_COMPARE_OP_EQUAL;
        case LessEqual: return VK_COMPARE_OP_LESS_OR_EQUAL;
        case Greater: return VK_COMPARE_OP_GREATER;
        case GreaterEqual: return VK_COMPARE_OP_GREATER_OR_EQUAL;
        case Always: return VK_COMPARE_OP_ALWAYS;
        case Never: return VK_COMPARE_OP_NEVER;
    }
    VGLX_UNREACHABLE();
}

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

auto handle_texture_error(const Renderable& renderable, const VulkanError& error) -> VulkanResult<bool> {
    const auto out_of_memory = error.result == VK_ERROR_OUT_OF_HOST_MEMORY || error.result == VK_ERROR_OUT_OF_DEVICE_MEMORY;
    if (error.result.has_value() && !out_of_memory) {
        return std::unexpected(error);
    }

    Logger::LogOnce(
        out_of_memory ? LogLevel::Warning : LogLevel::Error,
        "Skipped rendering {}. {}",
        renderable.DisplayName(),
        error.message
    );

    return false;
}

}

Renderer::Impl::Impl(const Renderer::Parameters& params) : params_(params) {}

auto Renderer::Impl::Initialize(Window::Impl& window) -> std::expected<void, std::string> {
    if (window_ != nullptr) {
        return std::unexpected("Vulkan renderer is already initialized");
    }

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

    for (auto& frame : frames_) {
        auto result = frame.Initialize(device_);
        if (!result.has_value()) return fail(result.error().message);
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
        if (error.result != VK_ERROR_OUT_OF_HOST_MEMORY && error.result != VK_ERROR_OUT_OF_DEVICE_MEMORY) {
            return fail(error.message);
        }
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

    for (auto& frame : frames_) {
        auto result = frame.CreateColorAttachment(device_, swapchain_.extent, swapchain_.format, samples);
        if (!result.has_value()) return result;

        result = frame.CreateDepthAttachment(device_, swapchain_.extent, depth_format.value(), samples);
        if (!result.has_value()) return result;
    }

    sample_count_ = samples;
    limits_ = get_limits(device_, supported.value());

    return {};
}

auto Renderer::Impl::RenderScene(VkCommandBuffer cmd, Scene* scene, Camera* camera) -> VulkanResult<std::size_t> {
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

    auto scene_set = frames_[current_frame_].AllocateUniformSet(
        device_,
        programs_.scene_layout,
        as_uniform_bytes(scene_uniforms)
    );

    if (!scene_set.has_value()) {
        return std::unexpected(scene_set.error());
    }

    render_lists_.ProcessScene(scene, camera);

    auto drawn = std::size_t {0};
    for (const auto list : {render_lists_.Opaque(), render_lists_.Transparent()}) {
        for (auto* renderable : list) {
            const auto mirrored = renderable->IsCachedWorldTransformMirrored() != camera->view_mirrored;
            vkCmdSetFrontFace(cmd, mirrored ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE);

            auto result = RenderObject(cmd, *renderable, scene_set.value());
            if (!result.has_value()) {
                auto error = result.error();
                error.message = std::format("Failed to render {}: {}", renderable->DisplayName(), error.message);
                return std::unexpected(std::move(error));
            }

            if (result.value()) {
                ++drawn;
            }
        }
    }

    return drawn;
}

auto Renderer::Impl::RenderObject(VkCommandBuffer cmd, const Renderable& renderable, VkDescriptorSet scene_set) -> VulkanResult<bool> {
    auto& frame = frames_[current_frame_];
    const auto material = renderable.GetMaterial();
    const auto material_uniforms = get_material_uniforms(*material);
    if (!material_uniforms.has_value()) {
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

    const auto use_alpha_test = material->alpha_test > 0.0f;
    const auto use_base_color_map = get_material_texture(*material, VKTextureMap::BaseColorMap) != nullptr;
    const auto use_alpha_map = (material->transparent || use_alpha_test) && get_material_texture(*material, VKTextureMap::AlphaMap) != nullptr;
    const auto use_vertex_color = geometry->GetAttribute(BufferAttribute::kColor) != nullptr;
    const auto use_vertex_uv = use_base_color_map || use_alpha_map;

    auto vertex_shader = shaders_.GetShader(ShaderStage::Vertex, VKShaderProperties {
        .material = material->GetType(),
        .use_vertex_color = use_vertex_color,
        .use_vertex_uv = use_vertex_uv,
        .use_instancing = instanced_mesh != nullptr
    });

    if (!vertex_shader.has_value()) return std::unexpected(vertex_shader.error());

    auto fragment_shader = shaders_.GetShader(ShaderStage::Fragment, VKShaderProperties {
        .material = material->GetType(),
        .use_vertex_color = use_vertex_color || instanced_mesh != nullptr,
        .use_vertex_uv = use_vertex_uv,
        .use_base_color_map = use_base_color_map,
        .use_alpha_map = use_alpha_map
    });

    if (!fragment_shader.has_value()) return std::unexpected(fragment_shader.error());

    auto program = programs_.GetProgram(vertex_shader->get(), fragment_shader->get());
    if (!program.has_value()) return std::unexpected(program.error());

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

    const auto blending = material->transparent ? material->blending : Material::Blending::None;
    const auto premultiply_alpha = blending == Material::Blending::Multiply || blending == Material::Blending::Subtractive;

    auto wireframe = material->wireframe && geometry->primitive == Geometry::PrimitiveType::Triangles;
    if (wireframe && !device_.features.fill_mode_non_solid) {
        Logger::LogOnce(LogLevel::Warning, "Vulkan device does not support wireframe rendering");
        wireframe = false;
    }

    auto pipeline = pipelines_.GetPipeline({
        .properties = {
            .program = program.value(),
            .color_format = swapchain_.format,
            .depth_format = frame.depth_attachment.format,
            .topology = get_primitive_topology(geometry->primitive),
            .polygon_mode = wireframe ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL,
            .cull_mode = get_cull_mode(material->side),
            .depth_test = material->depth_test,
            .depth_write = material->depth_test && !material->transparent,
            .depth_compare_op = material->depth_test ? get_depth_compare_op(material->depth) : VK_COMPARE_OP_ALWAYS,
            .blend = get_blend_state(blending),
            .sample_count = sample_count_
        },
        .constants = {
            .use_alpha_test = use_alpha_test,
            .premultiply_alpha = premultiply_alpha
        }
    });

    if (!pipeline.has_value()) {
        return std::unexpected(pipeline.error());
    }

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.value());

    const auto depth_bias = material->HasDepthBias();
    vkCmdSetDepthBiasEnable(cmd, depth_bias);
    if (depth_bias) {
        vkCmdSetDepthBias(cmd,material->polygon_offset_units, 0.0f, material->polygon_offset_factor);
    }

    if (program.value()->uses_scene_layout) {
        vk_command_bind_descriptor_set({
            .command_buffer = cmd,
            .pipeline_layout = program.value()->pipeline_layout,
            .descriptor_set = scene_set,
            .set_index = 0
        });
    }

    if (program.value()->uses_draw_layout) {
        const auto draw_uniforms = DrawUniforms {
            .model = renderable.GetCachedWorldTransform()
        };

        const auto material_bytes = std::visit([](const auto& uniforms) {
            return as_uniform_bytes(uniforms);
        }, *material_uniforms);

        auto draw_set = frame.AllocateUniformSet(device_, programs_.draw_layout, std::array {
            as_uniform_bytes(draw_uniforms),
            material_bytes
        });

        if (!draw_set.has_value()) {
            return std::unexpected(draw_set.error());
        }

        vk_command_bind_descriptor_set({
            .command_buffer = cmd,
            .pipeline_layout = program.value()->pipeline_layout,
            .descriptor_set = draw_set.value(),
            .set_index = 1
        });
    }

    if (program.value()->texture_layout != nullptr) {
        auto result = BindTextures(cmd, *program.value(), *material);
        if (!result.has_value()) {
            return handle_texture_error(renderable, result.error());
        }
    }

    const auto offsets = std::vector<VkDeviceSize>(attrs.size());
    vkCmdBindVertexBuffers(cmd, 0, buffers.size(), buffers.data(), offsets.data());

    if (index_buffer != nullptr) {
        vkCmdBindIndexBuffer(cmd, index_buffer->handle, 0, VK_INDEX_TYPE_UINT32);
        vkCmdDrawIndexed(cmd, static_cast<uint32_t>(index_count), instance_count, 0, 0, 0);
    } else {
        vkCmdDraw(cmd, geometry->VertexCount(), instance_count, 0, 0);
    }

    return true;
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

    if (scene == nullptr || camera == nullptr) {
        return {.status = RenderStatus::InvalidRequest, .message = "Vulkan rendering requires a scene and camera"};
    }

    const auto fail = [this](std::string message) -> RenderResult {
        fatal_error_ = std::move(message);
        return {.status = RenderStatus::Fatal, .message = *fatal_error_};
    };

    const auto framebuffer_extent = VkExtent2D {
        static_cast<uint32_t>(window_->framebuffer_width),
        static_cast<uint32_t>(window_->framebuffer_height)
    };

    if (framebuffer_extent.width == 0 || framebuffer_extent.height == 0) {
        return {.status = RenderStatus::Skipped, .message = "Framebuffer has zero extent"};
    }

    if (framebuffer_extent.width != swapchain_requested_extent_.width ||
        framebuffer_extent.height != swapchain_requested_extent_.height) {
        recreate_swapchain_ = true;
    }

    auto& frame = frames_[current_frame_].handles;

    auto result = vkWaitForFences(device_.handle, 1, &frame.in_flight, VK_TRUE, UINT64_MAX);
    if (result != VK_SUCCESS) {
        return fail(std::format("Failed to wait for frame in-flight: {}", string_VkResult(result)));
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
            return {.status = RenderStatus::Recovering, .message = "Waiting for a nonzero surface extent to recreate the swapchain"};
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
        return {.status = RenderStatus::InvalidRequest, .message = "Invalid viewport dimensions or bounds"};
    }

    auto next_image = vk_acquire_next_image(device_, swapchain_, frame);
    if (!next_image.has_value()) {
        return fail(next_image.error().message);
    }

    if (!next_image.value().has_value()) {
        recreate_swapchain_ = true;
        return {.status = RenderStatus::Recovering, .message = "Swapchain is out of date; recreation scheduled"};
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
        .clearValue = {.depthStencil = {.depth = 1.0f}}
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

    vkCmdBeginRendering(command_buffer, &rendering_info);

    vkCmdSetViewport(command_buffer, 0, 1, &viewport.value());
    vkCmdSetScissor(command_buffer, 0, 1, &rendering_info.renderArea);

    const auto drawn = RenderScene(command_buffer, scene, camera);
    if (!drawn.has_value()) {
        return fail(drawn.error().message);
    }

    vkCmdEndRendering(command_buffer);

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

    if (frames_[current_frame_].has_uploads) {
        const auto after_uploads_barrier = VkMemoryBarrier2 {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT
        };

        const auto after_uploads_dependency = VkDependencyInfo {
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .memoryBarrierCount = 1,
            .pMemoryBarriers = &after_uploads_barrier
        };

        vkCmdPipelineBarrier2(frame.upload_command_buffer, &after_uploads_dependency);
    }

    command_result = vk_command_end_recording(frame.upload_command_buffer);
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

    rendered_objects_per_frame_ = drawn.value();

    auto presentation_result = vk_present(device_, swapchain_, *next_image.value());
    if (!presentation_result.has_value()) {
        return fail(presentation_result.error().message);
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

auto Renderer::Impl::BindTextures(VkCommandBuffer cmd, const VKProgram& program, const Material& material) -> VulkanResult<void> {
    const auto& layout = *program.texture_layout;
    auto bindings = std::array<VKFrame::TextureBinding, std::to_underlying(VKTextureMap::Count)> {};
    if (layout.bindings.size() > bindings.size()) {
        return vk_error("Texture set exceeds the number of supported material maps");
    }

    auto count = std::size_t {0};
    for (const auto& binding : layout.bindings) {
        if (binding.descriptorCount != 1) {
            return vk_error(std::format("Texture arrays are unsupported at binding {}", binding.binding));
        }

        auto texture = GetTexture(material, static_cast<VKTextureMap>(binding.binding));
        if (!texture.has_value()) {
            return std::unexpected(texture.error());
        }

        bindings[count++] = {
            .binding = binding.binding,
            .image = texture.value()
        };
    }

    auto& frame = frames_[current_frame_];
    auto texture_set = frame.AllocateTextureSet(device_, layout, std::span {bindings}.first(count));
    if (!texture_set.has_value()) {
        return std::unexpected(texture_set.error());
    }

    vk_command_bind_descriptor_set({
        .command_buffer = cmd,
        .pipeline_layout = program.pipeline_layout,
        .descriptor_set = texture_set.value(),
        .set_index = 2
    });

    return {};
}

auto Renderer::Impl::GetTexture(const Material& material, VKTextureMap texture_map) -> VulkanResult<VkDescriptorImageInfo> {
    auto* texture = get_material_texture(material, texture_map);
    if (texture == nullptr) {
        return vk_error(std::format("Missing material texture for binding {}", std::to_underlying(texture_map)));
    }

    if (texture->Disposed()) {
        return vk_error("Cannot use a disposed texture");
    }

    if (texture->GetType() != Texture::Type::Texture2D) {
        return vk_error("Material map requires a Texture2D");
    }

    if (texture->format != Texture::Format::RGBA8 && texture->format != Texture::Format::SRGBA8) {
        return vk_error("Material map requires an RGBA8 texture");
    }

    const auto format = texture->color_space == Texture::ColorSpace::sRGB
        ? VK_FORMAT_R8G8B8A8_SRGB
        : VK_FORMAT_R8G8B8A8_UNORM;

    auto image = images_.GetOrUploadImage({
        .frame = frames_[current_frame_],
        .format = format,
        .source = static_cast<const Texture2D&>(*texture).image,
        .generate_mipmaps = texture->generate_mipmaps
    });

    if (!image.has_value()) {
        return std::unexpected(image.error());
    }

    auto sampler = samplers_.GetOrCreateSampler(*texture);
    if (!sampler.has_value()) {
        return std::unexpected(sampler.error());
    }

    return VkDescriptorImageInfo {
        .sampler = sampler.value(),
        .imageView = image.value()->view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    };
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

auto Renderer::Impl::Destroy() -> void {
    if (device_.handle != VK_NULL_HANDLE) {
        const auto result = vkDeviceWaitIdle(device_.handle);
        if (result != VK_SUCCESS && result != VK_ERROR_DEVICE_LOST) {
            std::terminate();
        }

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

Renderer::Impl::~Impl() {
    Destroy();
}

}
