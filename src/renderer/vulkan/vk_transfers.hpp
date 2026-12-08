/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_driver.hpp"

#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace vglx {

struct TransferWorker {
    VulkanBuffer staging_buffer {};
    VkCommandBuffer command_buffer {VK_NULL_HANDLE};
    VkFence fence {VK_NULL_HANDLE};
    std::shared_ptr<VulkanBuffer> destination {};
    uint32_t id {0};
    uint64_t generation {0};
    bool pending {false};
};

enum class TransferStatus {
    Completed,
    Pending,
    Rejected,
    DeviceLost
};

struct TransferTicket {
    uint32_t worker_id {0};
    uint64_t generation {0};
};

struct TransferResult {
    TransferStatus status;
    std::optional<TransferTicket> ticket {std::nullopt};
    std::optional<VkResult> error {std::nullopt};
};

struct TransferParameters {
    std::span<const std::byte> data;
    std::shared_ptr<VulkanBuffer> destination;
    VkDeviceSize destination_offset {0};
};

struct VKTransfers {
    const VulkanDevice& device;

    std::vector<TransferWorker> workers {};

    std::vector<uint32_t> available_workers {};

    explicit VKTransfers(const VulkanDevice& device) : device(device) {};

    VKTransfers(const VKTransfers&) = delete;
    VKTransfers(VKTransfers&&) = delete;

    auto operator=(const VKTransfers&) -> VKTransfers& = delete;
    auto operator=(VKTransfers&&) -> VKTransfers&& = delete;

    auto Transfer(const TransferParameters& params) -> TransferResult;

    auto Check(const TransferTicket& ticket) -> TransferResult;

    auto Collect() -> std::expected<void, std::string>;

    auto GetSuitableWorker(VkDeviceSize size) -> std::optional<uint32_t>;

    auto ReleaseWorker(TransferWorker& worker) -> void;

    auto FinishTransfer(TransferWorker& worker, VkResult result) -> TransferResult;

    auto Destroy() -> void;

    ~VKTransfers();
};

}
