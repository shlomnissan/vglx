/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vk_transfers.hpp"

#include <algorithm>
#include <cassert>
#include <exception>
#include <format>
#include <limits>
#include <utility>

#include <vulkan/vk_enum_string_helper.h>

namespace vglx {

namespace {

auto create_staging_buffer(const VulkanDevice& device, VkDeviceSize size) -> std::expected<VulkanBuffer, VkResult> {
    const auto create_info = VkBufferCreateInfo {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE
    };

    const auto allocation_info = VmaAllocationCreateInfo {
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO
    };

    auto buffer = VulkanBuffer {.size = size};

    const auto result = vmaCreateBuffer(device.allocator, &create_info, &allocation_info, &buffer.handle, &buffer.allocation, nullptr);
    if (result != VK_SUCCESS) {
        return std::unexpected(result);
    }

    return buffer;
}

auto destroy_worker(const VulkanDevice& device, TransferWorker& worker) -> void {
    vk_free_command_buffer(device, device.transfer_command_pool, worker.command_buffer);
    vk_destroy_buffer(device, worker.staging_buffer);

    vkDestroyFence(device.handle, worker.fence, nullptr);

    worker.destination.reset();
}

auto create_worker(const VulkanDevice& device, uint32_t id, VkDeviceSize size) -> std::expected<TransferWorker, VkResult> {
    auto staging_buffer = create_staging_buffer(device, size);
    if (!staging_buffer.has_value()) {
        return std::unexpected(staging_buffer.error());
    }

    const auto command_buffer_info = VkCommandBufferAllocateInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = device.transfer_command_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1
    };

    auto command_buffer = VkCommandBuffer {VK_NULL_HANDLE};
    auto result = vkAllocateCommandBuffers(device.handle, &command_buffer_info, &command_buffer);
    if (result != VK_SUCCESS) {
        vk_destroy_buffer(device, staging_buffer.value());
        return std::unexpected(result);
    }

    const auto fence_info = VkFenceCreateInfo {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO
    };

    auto fence = VkFence {VK_NULL_HANDLE};
    result = vkCreateFence(device.handle, &fence_info, nullptr, &fence);
    if (result != VK_SUCCESS) {
        vk_free_command_buffer(device, device.transfer_command_pool, command_buffer);
        vk_destroy_buffer(device, staging_buffer.value());
        return std::unexpected(result);
    }

    return TransferWorker {
        .staging_buffer = staging_buffer.value(),
        .command_buffer = command_buffer,
        .fence = fence,
        .id = id
    };
}

auto reject_transfer(VkResult result) -> TransferResult {
    return {
        .status = result == VK_ERROR_DEVICE_LOST ? TransferStatus::DeviceLost : TransferStatus::Rejected,
        .error = result
    };
}

}

auto VKTransfers::Transfer(const TransferParameters& params) -> TransferResult {
    assert(params.destination && params.destination->handle != VK_NULL_HANDLE);

    const auto size = params.data.size_bytes();
    assert(params.destination_offset <= params.destination->size && size <= params.destination->size - params.destination_offset);

    if (params.data.empty()) {
        return {.status = TransferStatus::Completed};
    }

    auto id = GetSuitableWorker(size);
    if (!id.has_value()) {
        auto worker = create_worker(device, static_cast<uint32_t>(workers.size()), size);
        if (!worker.has_value()) {
            return reject_transfer(worker.error());
        }

        id = worker->id;
        workers.push_back(std::move(worker.value()));
    }

    auto& worker = workers[id.value()];

    const auto reject = [&](VkResult result) -> TransferResult {
        ReleaseWorker(worker);
        return reject_transfer(result);
    };

    auto result = vmaCopyMemoryToAllocation(device.allocator, params.data.data(), worker.staging_buffer.allocation, 0, size);
    if (result != VK_SUCCESS) {
        return reject(result);
    }

    result = vkResetCommandBuffer(worker.command_buffer, 0);
    if (result != VK_SUCCESS) {
        return reject(result);
    }

    result = vkResetFences(device.handle, 1, &worker.fence);
    if (result != VK_SUCCESS) {
        return reject(result);
    }

    const auto begin_info = VkCommandBufferBeginInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
    };

    result = vkBeginCommandBuffer(worker.command_buffer, &begin_info);
    if (result != VK_SUCCESS) {
        return reject(result);
    }

    const auto before_copy_barrier = VkBufferMemoryBarrier2 {
        .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
        .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = params.destination->handle,
        .offset = params.destination_offset,
        .size = size
    };

    const auto before_dependency = VkDependencyInfo {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .bufferMemoryBarrierCount = 1,
        .pBufferMemoryBarriers = &before_copy_barrier
    };

    vkCmdPipelineBarrier2(worker.command_buffer, &before_dependency);

    const auto region = VkBufferCopy {.dstOffset = params.destination_offset, .size = size};
    vkCmdCopyBuffer(worker.command_buffer, worker.staging_buffer.handle, params.destination->handle, 1, &region);

    const auto after_copy_barrier = VkBufferMemoryBarrier2 {
        .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
        .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = params.destination->handle,
        .offset = params.destination_offset,
        .size = size
    };

    const auto after_dependency = VkDependencyInfo {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .bufferMemoryBarrierCount = 1,
        .pBufferMemoryBarriers = &after_copy_barrier
    };

    vkCmdPipelineBarrier2(worker.command_buffer, &after_dependency);

    result = vkEndCommandBuffer(worker.command_buffer);
    if (result != VK_SUCCESS) {
        return reject(result);
    }

    const auto command_buffer_submit_info = VkCommandBufferSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = worker.command_buffer
    };

    const auto submit_info = VkSubmitInfo2 {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &command_buffer_submit_info
    };

    worker.destination = params.destination;
    worker.pending = true;

    result = vkQueueSubmit2(device.graphics.handle, 1, &submit_info, worker.fence);
    if (result == VK_ERROR_OUT_OF_HOST_MEMORY || result == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
        return reject(result);
    }

    if (result == VK_ERROR_DEVICE_LOST) return reject_transfer(result);

    ++worker.generation;

    if (result != VK_SUCCESS) {
        return FinishTransfer(worker, result);
    }

    result = vkWaitForFences(device.handle, 1, &worker.fence, VK_TRUE, std::numeric_limits<uint64_t>::max());

    return FinishTransfer(worker, result);
}

auto VKTransfers::Check(const TransferTicket& ticket) -> TransferResult {
    auto& worker = workers[ticket.worker_id];
    if (ticket.generation < worker.generation || !worker.pending) {
        return {.status = TransferStatus::Completed};
    }

    const auto result = vkGetFenceStatus(device.handle, worker.fence);

    return FinishTransfer(worker, result);
}

auto VKTransfers::Collect() -> std::expected<void, std::string> {
    for (auto& worker : workers) {
        if (!worker.pending) continue;

        const auto result = Check({worker.id, worker.generation});
        if (result.status == TransferStatus::DeviceLost) {
            return std::unexpected(std::format("Failed to collect transfers: {}", string_VkResult(result.error.value())));
        }
    }

    return {};
}

auto VKTransfers::GetSuitableWorker(VkDeviceSize size) -> std::optional<uint32_t> {
    auto it = std::ranges::lower_bound(available_workers, size, {}, [&](uint32_t id) {
        return workers[id].staging_buffer.size;
    });

    if (it == available_workers.end()) {
        return std::nullopt;
    }

    auto id = *it;
    available_workers.erase(it);

    return id;
}

auto VKTransfers::ReleaseWorker(TransferWorker& worker) -> void {
    worker.pending = false;
    worker.destination.reset();

    auto it = std::ranges::lower_bound(available_workers, worker.staging_buffer.size, {}, [&](uint32_t id) {
        return workers[id].staging_buffer.size;
    });

    available_workers.insert(it, worker.id);
}

auto VKTransfers::FinishTransfer(TransferWorker& worker, VkResult result) -> TransferResult {
    if (result == VK_SUCCESS) {
        ReleaseWorker(worker);
        return {.status = TransferStatus::Completed};
    }

    if (result == VK_ERROR_DEVICE_LOST) {
        return reject_transfer(result);
    }

    return {
        .status = TransferStatus::Pending,
        .ticket = TransferTicket {worker.id, worker.generation},
        .error = result < VK_SUCCESS ? std::optional<VkResult> {result} : std::nullopt
    };
}

auto VKTransfers::Destroy() -> void {
    if (std::ranges::any_of(workers, &TransferWorker::pending)) {
        const auto result = vkQueueWaitIdle(device.graphics.handle);
        if (result != VK_SUCCESS && result != VK_ERROR_DEVICE_LOST) {
            std::terminate();
        }
    }

    for (auto& worker : workers) destroy_worker(device, worker);

    workers.clear();
    available_workers.clear();
}

VKTransfers::~VKTransfers() {
    Destroy();
}

}
