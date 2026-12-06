/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_geometry_buffers.hpp"

#include <span>

namespace vglx {

auto VKGeometryBuffers::GetVertexAttributeBuffer(BufferAttribute& attribute) -> std::expected<VulkanBuffer, std::string> {
    if (attribute.Disposed()) {
        return std::unexpected("Failed to get vertex attribute: buffer attribute is disposed.");
    }

    if (!attribute.IsValid()) {
        return std::unexpected("Failed to get vertex attribute: buffer attribute is invalid.");
    }

    const auto data = std::as_bytes(std::span {attribute.GetData()});
    return GetBuffer(attribute, attribute.GetVersion(), data, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
}

auto VKGeometryBuffers::GetIndexBuffer(Geometry& geometry) -> std::expected<VulkanBuffer, std::string> {
    if (geometry.Disposed()) {
        return std::unexpected("Failed to get index buffer: geometry is disposed.");
    }

    const auto indices = std::span {geometry.GetIndexData()};
    if (indices.empty()) return VulkanBuffer {};

    if (geometry.GetMaxIndex() >= geometry.VertexCount()) {
        return std::unexpected("Failed to get index buffer: index exceeds the geometry's vertex range.");
    }

    return GetBuffer(geometry, geometry.GetIndexVersion(), std::as_bytes(indices), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
}

auto VKGeometryBuffers::GetBuffer(Disposable& owner, uint32_t version, std::span<const std::byte> data, VkBufferUsageFlags usage) -> std::expected<VulkanBuffer, std::string> {
    auto it = cache.find(owner.UUID());
    if (it != cache.end()) {
        if (it->second.version == version) {
            return it->second.buffer;
        }

        if (data.size() <= it->second.buffer.size) {
            auto result = vk_copy_data_to_buffer({
                .device = device,
                .data = data,
                .destination = it->second.buffer,
                .destination_offset = 0u
            });

            if (!result.has_value()) {
                return std::unexpected(result.error());
            }

            it->second.version = version;
            return it->second.buffer;
        }
    }

    auto buffer = vk_create_buffer({
        .device = device,
        .size = data.size(),
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | usage
    });

    if (!buffer.has_value()) return std::unexpected(buffer.error());

    auto result = vk_copy_data_to_buffer({
        .device = device,
        .data = data,
        .destination = buffer.value(),
        .destination_offset = 0u
    });

    if (!result.has_value()) {
        vk_destroy_buffer(device, buffer.value());
        return std::unexpected(result.error());
    }

    auto entry = Entry {.version = version, .buffer = buffer.value()};
    if (it == cache.end()) {
        RegisterEviction(owner, owner.UUID());
        cache.emplace(owner.UUID(), entry);
    } else {
        vk_destroy_buffer(device, it->second.buffer);
        it->second = entry;
    }

    return buffer;
}

auto VKGeometryBuffers::RegisterEviction(Disposable& disposable, const std::string& uuid) -> void {
    disposable.OnDispose([this, alive = std::weak_ptr(alive), uuid](const std::string&) {
        if (alive.expired()) return;
        if (auto it = cache.find(uuid); it != cache.end()) {
            vk_destroy_buffer(device, it->second.buffer);
            cache.erase(it);
        }
    });
}

auto VKGeometryBuffers::Destroy() -> void {
    for (auto& entry : cache) {
        vk_destroy_buffer(device, entry.second.buffer);
    }
    cache.clear();
}

VKGeometryBuffers::~VKGeometryBuffers() {
    Destroy();
}

}
