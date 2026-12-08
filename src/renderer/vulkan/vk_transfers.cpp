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
#include <limits>
#include <utility>

namespace vglx {

namespace {

auto destroy_worker(const VulkanDevice& device, TransferWorker& worker) -> void {
    vk_free_command_buffer(device, device.transfer_command_pool, worker.command_buffer);
    vk_destroy_buffer(device, worker.staging_buffer);

    vk_destroy_fence(device, worker.fence);

    worker.destination.reset();
}

auto create_worker(const VulkanDevice& device, uint32_t id, VkDeviceSize size) -> VulkanResult<TransferWorker> {
    auto staging_buffer = vk_create_buffer({
        .device = device,
        .size = size,
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        .allocation = {
            .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO
        }
    });

    if (!staging_buffer.has_value()) {
        return std::unexpected(staging_buffer.error());
    }

    auto command_buffer = vk_allocate_command_buffer(device, device.transfer_command_pool);
    if (!command_buffer.has_value()) {
        vk_destroy_buffer(device, staging_buffer.value());
        return std::unexpected(command_buffer.error());
    }

    auto fence = vk_create_fence(device);
    if (!fence.has_value()) {
        vk_free_command_buffer(device, device.transfer_command_pool, command_buffer.value());
        vk_destroy_buffer(device, staging_buffer.value());
        return std::unexpected(fence.error());
    }

    return TransferWorker {
        .staging_buffer = staging_buffer.value(),
        .command_buffer = command_buffer.value(),
        .fence = fence.value(),
        .id = id
    };
}

auto reject_transfer(VulkanError error) -> TransferResult {
    return {
        .status = error.result == VK_ERROR_DEVICE_LOST ? TransferStatus::DeviceLost : TransferStatus::Rejected,
        .error = std::move(error)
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

    const auto reject = [&](VulkanError error) -> TransferResult {
        ReleaseWorker(worker);
        return reject_transfer(std::move(error));
    };

    auto result = vmaCopyMemoryToAllocation(device.allocator, params.data.data(), worker.staging_buffer.allocation, 0, size);
    if (result != VK_SUCCESS) {
        return reject(vk_error(result, "Failed to copy data to staging buffer").error());
    }

    result = vkResetCommandBuffer(worker.command_buffer, 0);
    if (result != VK_SUCCESS) {
        return reject(vk_error(result, "Failed to reset transfer command buffer").error());
    }

    result = vkResetFences(device.handle, 1, &worker.fence);
    if (result != VK_SUCCESS) {
        return reject(vk_error(result, "Failed to reset transfer fence").error());
    }

    auto command_result = vk_cmd_begin_recording(worker.command_buffer, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    if (!command_result.has_value()) {
        return reject(command_result.error());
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

    command_result = vk_cmd_end_recording(worker.command_buffer);
    if (!command_result.has_value()) {
        return reject(command_result.error());
    }

    worker.destination = params.destination;
    worker.pending = true;

    command_result = vk_submit_command_buffer({
        .queue = device.graphics.handle,
        .command_buffer = worker.command_buffer,
        .fence = worker.fence
    });

    if (!command_result.has_value()) {
        const auto& error = command_result.error();
        if (error.result == VK_ERROR_OUT_OF_HOST_MEMORY || error.result == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
            return reject(error);
        }

        if (error.result == VK_ERROR_DEVICE_LOST) return reject_transfer(error);
    }

    ++worker.generation;

    if (!command_result.has_value()) {
        return {
            .status = TransferStatus::Pending,
            .ticket = TransferTicket {worker.id, worker.generation},
            .error = command_result.error()
        };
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

auto VKTransfers::Collect() -> VulkanResult<void> {
    for (auto& worker : workers) {
        if (!worker.pending) continue;

        const auto result = Check({worker.id, worker.generation});
        if (result.status == TransferStatus::DeviceLost) {
            return std::unexpected(result.error.value());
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

    auto error = std::optional<VulkanError> {std::nullopt};
    if (result < VK_SUCCESS) {
        error = vk_error(result, "Failed to complete buffer transfer").error();
    }

    if (result == VK_ERROR_DEVICE_LOST) {
        return reject_transfer(std::move(error.value()));
    }

    return {
        .status = TransferStatus::Pending,
        .ticket = TransferTicket {worker.id, worker.generation},
        .error = std::move(error)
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
