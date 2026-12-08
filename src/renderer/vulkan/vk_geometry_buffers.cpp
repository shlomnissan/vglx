/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_geometry_buffers.hpp"

#include <format>
#include <span>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

auto VKGeometryBuffers::GetVertexAttributeBuffer(BufferAttribute& attribute) -> std::expected<std::shared_ptr<VulkanBuffer>, std::string> {
    if (attribute.Disposed()) {
        return std::unexpected("Failed to get vertex attribute: buffer attribute is disposed.");
    }

    if (!attribute.IsValid()) {
        return std::unexpected("Failed to get vertex attribute: buffer attribute is invalid.");
    }

    const auto data = std::as_bytes(std::span {attribute.GetData()});
    return GetBuffer(attribute, attribute.GetVersion(), data, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
}

auto VKGeometryBuffers::GetIndexBuffer(Geometry& geometry) -> std::expected<std::shared_ptr<VulkanBuffer>, std::string> {
    if (geometry.Disposed()) {
        return std::unexpected("Failed to get index buffer: geometry is disposed.");
    }

    const auto indices = std::span {geometry.GetIndexData()};
    if (indices.empty()) return std::shared_ptr<VulkanBuffer> {};

    if (geometry.GetMaxIndex() >= geometry.VertexCount()) {
        return std::unexpected("Failed to get index buffer: index exceeds the geometry's vertex range.");
    }

    return GetBuffer(geometry, geometry.GetIndexVersion(), std::as_bytes(indices), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
}

auto VKGeometryBuffers::GetBuffer(Disposable& owner, uint32_t version, std::span<const std::byte> data, VkBufferUsageFlags usage) -> std::expected<std::shared_ptr<VulkanBuffer>, std::string> {
    auto it = cache.find(owner.UUID());
    if (it != cache.end()) {
        if (it->second.ticket.has_value()) {
            const auto result = transfers.Check(it->second.ticket.value());
            if (result.status == TransferStatus::DeviceLost) {
                return std::unexpected(std::format("Failed to complete buffer transfer: {}", string_VkResult(result.error.value())));
            }

            if (result.status == TransferStatus::Pending) {
                return nullptr;
            }

            it->second.ticket.reset();
        }

        if (it->second.version == version) {
            return it->second.buffer;
        }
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

    const auto result = transfers.Transfer({
        .data = data,
        .destination = shared_buffer
    });

    if (result.status == TransferStatus::DeviceLost) {
        return std::unexpected(std::format("Failed to transfer buffer data: {}", string_VkResult(result.error.value())));
    }

    if (result.status == TransferStatus::Rejected) return nullptr;

    auto entry = Entry {.version = version, .buffer = shared_buffer, .ticket = result.ticket};
    if (it == cache.end()) {
        RegisterEviction(owner, owner.UUID());
        cache.emplace(owner.UUID(), entry);
    } else {
        it->second = entry;
    }

    return result.status == TransferStatus::Completed ? shared_buffer : nullptr;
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
