/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_geometry_buffers.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_frame.hpp"
#include "utilities/logger.hpp"

#include <span>

namespace vglx {

auto VKGeometryBuffers::GetVertexAttributeBuffer(BufferAttribute& attribute, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanBuffer>> {
    if (attribute.Disposed()) {
        Logger::LogOnce(
            LogLevel::Error,
            "Failed to get vertex buffer for attribute {} ({}). The attribute has been disposed",
            attribute.name,
            attribute.UUID()
        );

        return nullptr;
    }

    if (!attribute.IsValid()) {
        Logger::LogOnce(
            LogLevel::Error,
            "Failed to get vertex buffer for attribute {} ({}). Invalid attribute, missing name or data",
            attribute.name,
            attribute.UUID()
        );

        return nullptr;
    }

    const auto data = std::as_bytes(std::span {attribute.GetData()});
    return GetOrUploadBuffer(attribute, attribute.GetVersion(), data, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, frame);
}

auto VKGeometryBuffers::GetIndexBuffer(Geometry& geometry, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanBuffer>> {
    if (geometry.Disposed()) {
        Logger::LogOnce(
            LogLevel::Error,
            "Failed to get index buffer for geometry {}. The geometry has been disposed",
            geometry.DisplayName()
        );

        return nullptr;
    }

    const auto indices = std::span {geometry.GetIndexData()};
    if (indices.empty()) return std::shared_ptr<VulkanBuffer> {};

    if (geometry.GetMaxIndex() >= geometry.VertexCount()) {
        Logger::LogOnce(
            LogLevel::Error,
            "Invalid index buffer for geometry {}. Max index element exceeds vertex count",
            geometry.DisplayName()
        );

        return nullptr;
    }

    return GetOrUploadBuffer(geometry, geometry.GetIndexVersion(), std::as_bytes(indices), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, frame);
}

auto VKGeometryBuffers::GetOrUploadBuffer(Disposable& owner, uint32_t version, std::span<const std::byte> data, VkBufferUsageFlags usage, VKFrame& frame) -> VulkanResult<std::shared_ptr<VulkanBuffer>> {
    auto it = cache.find(owner.UUID());
    if (it != cache.end() && it->second.version == version) {
        frame.retained_buffers.emplace_back(it->second.buffer);
        return it->second.buffer;
    }

    auto shared_buffer = std::shared_ptr<VulkanBuffer> {};
    if (it != cache.end() && data.size() <= it->second.buffer->size) {
        shared_buffer = it->second.buffer;
    } else {
        auto buffer = vk_create_buffer({
            .device = device,
            .size = data.size(),
            .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | usage
        });

        if (!buffer.has_value()) {
            if (buffer.error().result == VK_ERROR_OUT_OF_HOST_MEMORY || buffer.error().result == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
                Logger::LogOnce(LogLevel::Warning, "Skipped buffer upload for {}. {}", owner.DisplayName(), buffer.error().message);
                return nullptr;
            }

            return std::unexpected(buffer.error());
        }

        shared_buffer = std::shared_ptr<VulkanBuffer> {
            new VulkanBuffer {buffer.value()},
            [device = &device](VulkanBuffer* buffer) {
                vk_destroy_buffer(*device, *buffer);
                delete buffer;
            }
        };
    }

    auto slices = frame.staging_allocator.Write(device, data, 1);
    if (!slices.has_value()) {
        if (slices.error().result == VK_ERROR_OUT_OF_HOST_MEMORY || slices.error().result == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
            Logger::LogOnce(LogLevel::Warning, "Skipped buffer upload for {}. {}", owner.DisplayName(), slices.error().message);
            return nullptr;
        }

        return std::unexpected(slices.error());
    }

    const auto command_buffer = frame.GetUploadCommandBuffer();

    auto dst_offset = VkDeviceSize {0};
    for (const auto& slice : slices.value()) {
        vk_command_copy_buffer({
            .command_buffer = command_buffer,
            .src_buffer = slice.buffer,
            .dst_buffer = shared_buffer->handle,
            .src_offset = slice.offset,
            .dst_offset = dst_offset,
            .size = slice.size
        });
        dst_offset += slice.size;
    }

    auto entry = Entry {.version = version, .buffer = shared_buffer};
    if (it == cache.end()) {
        RegisterEviction(owner, owner.UUID());
        cache.emplace(owner.UUID(), entry);
    } else {
        it->second = entry;
    }

    frame.retained_buffers.emplace_back(shared_buffer);

    return shared_buffer;
}

auto VKGeometryBuffers::RegisterEviction(Disposable& disposable, const std::string& uuid) -> void {
    disposable.OnDispose([this, alive = std::weak_ptr(alive), uuid](const std::string&) {
        if (alive.expired()) return;
        if (auto it = cache.find(uuid); it != cache.end()) {
            cache.erase(it);
        }
    });
}

auto VKGeometryBuffers::Destroy() -> void {
    cache.clear();
}

VKGeometryBuffers::~VKGeometryBuffers() {
    Destroy();
}

}
