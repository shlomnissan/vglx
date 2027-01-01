/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include "renderer/vulkan/driver/vk_types.hpp"

#include "renderer/vulkan/vk_descriptor_pool_allocator.hpp"
#include "renderer/vulkan/vk_materials.hpp"
#include "renderer/vulkan/vk_staging_buffer_allocator.hpp"
#include "renderer/vulkan/vk_uniform_buffer_allocator.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace vglx {

struct VKImages;
struct VKSamplers;

struct VKFrame {
    struct SceneDescriptorSetParameters {
        const VulkanDevice& device;
        const VKDescriptorSetLayout& layout;
        const SceneUniforms& uniforms;
    };

    struct MaterialDescriptorSetParameters {
        const VulkanDevice& device;
        VKImages& images;
        VKSamplers& samplers;
        std::shared_ptr<const Material> material;
        const VKDescriptorSetLayout& layout;
        const VKMaterialInfo& material_info;
    };

    struct TextureBinding {
        uint32_t binding;
        VkDescriptorImageInfo image;
    };

    VulkanFrame handles;

    VulkanImage color_attachment;

    VulkanImage depth_attachment;

    VKStagingBufferAllocator staging_allocator;
    VKDescriptorPoolAllocator descriptor_allocator;
    VKUniformBufferAllocator uniform_buffer_allocator;

    VKMaterialSets material_sets;

    std::vector<std::shared_ptr<VulkanBuffer>> retained_buffers;
    std::vector<std::shared_ptr<VulkanImage>> retained_images;

    bool has_uploads {false};

    auto Initialize(const VulkanDevice& device) -> VulkanResult<void>;

    auto CreateColorAttachment(const VulkanDevice& device, VkExtent2D extent, VkFormat format, VkSampleCountFlagBits samples) -> VulkanResult<void>;

    auto CreateDepthAttachment(const VulkanDevice& device, VkExtent2D extent, VkFormat format, VkSampleCountFlagBits samples) -> VulkanResult<void>;

    auto GetSceneDescriptorSet(const SceneDescriptorSetParameters& params) -> VulkanResult<VkDescriptorSet>;

    auto GetMaterialDescriptorSet(MaterialDescriptorSetParameters params) -> VulkanResult<VkDescriptorSet>;

    auto PrepareDescriptorSet(
        const VulkanDevice& device,
        const VKDescriptorSetLayout& layout,
        std::span<const std::byte> uniforms,
        std::span<const TextureBinding> textures = {}
    ) -> VulkanResult<VkDescriptorSet>;

    auto GetTextureDescriptorInfo(VKImages& images, VKSamplers& samplers, const std::shared_ptr<Texture>& texture) -> VulkanResult<VkDescriptorImageInfo>;

    auto GetUploadCommandBuffer() -> VkCommandBuffer;

    auto EndUploadRecording() -> VulkanResult<void>;

    auto Reset(const VulkanDevice& device) -> VulkanResult<void>;

    auto Destroy(const VulkanDevice& device) -> void;
};

}
