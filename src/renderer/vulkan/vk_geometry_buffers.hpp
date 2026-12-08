/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "vglx/core/disposable.hpp"
#include "vglx/geometries/buffer_attribute.hpp"
#include "vglx/geometries/geometry.hpp"

#include "renderer/vulkan/driver/vk_driver.hpp"
#include "renderer/vulkan/vk_transfers.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>

namespace vglx {

struct VKGeometryBuffers {
    struct Entry {
        uint32_t version;
        std::shared_ptr<VulkanBuffer> buffer;
        std::optional<TransferTicket> ticket {std::nullopt};
    };

    std::unordered_map<std::string, Entry> cache {};

    std::shared_ptr<bool> alive { std::make_shared<bool>(true) };

    const VulkanDevice& device;

    VKTransfers& transfers;

    VKGeometryBuffers(const VulkanDevice& device, VKTransfers& transfers) : device(device), transfers(transfers) {};

    VKGeometryBuffers(const VKGeometryBuffers&) = delete;
    VKGeometryBuffers(VKGeometryBuffers&&) = delete;

    auto operator=(const VKGeometryBuffers&) -> VKGeometryBuffers& = delete;
    auto operator=(VKGeometryBuffers&&) -> VKGeometryBuffers& = delete;

    auto GetVertexAttributeBuffer(BufferAttribute& attribute) -> std::expected<std::shared_ptr<VulkanBuffer>, std::string>;

    auto GetIndexBuffer(Geometry& geometry) -> std::expected<std::shared_ptr<VulkanBuffer>, std::string>;

    auto GetBuffer(Disposable& owner, uint32_t version, std::span<const std::byte> data, VkBufferUsageFlags usage) -> std::expected<std::shared_ptr<VulkanBuffer>, std::string>;

    auto RegisterEviction(Disposable& disposable, const std::string& uuid) -> void;

    auto Destroy() -> void;

    ~VKGeometryBuffers();
};

}
