/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"

#include "renderer/vulkan/vk_programs.hpp"

#include <array>

namespace vglx {

auto vk_create_pipeline(const VulkanParamsCreatePipeline& params) -> VulkanResult<VkPipeline> {
    const auto& properties = params.properties;
    const auto& program = *properties.program;
    auto shader_stages = std::array {
        VkPipelineShaderStageCreateInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_VERTEX_BIT,
            .module = program.shaders.vertex->handle,
            .pName = "main"
        },
        VkPipelineShaderStageCreateInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = program.shaders.fragment->handle,
            .pName = "main",
            .pSpecializationInfo = params.fragment_constants
        }
    };

    const auto& vertex_input_bindings = program.shaders.vertex->vertex_bindings;
    const auto& vertex_input_attributes = program.shaders.vertex->vertex_descriptions;

    auto vertex_input = VkPipelineVertexInputStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = static_cast<uint32_t>(vertex_input_bindings.size()),
        .pVertexBindingDescriptions = vertex_input_bindings.data(),
        .vertexAttributeDescriptionCount = static_cast<uint32_t>(vertex_input_attributes.size()),
        .pVertexAttributeDescriptions = vertex_input_attributes.data()
    };

    auto input_assembly = VkPipelineInputAssemblyStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = properties.topology,
        .primitiveRestartEnable = VK_FALSE
    };

    auto viewport = VkPipelineViewportStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .scissorCount = 1
    };

    auto rasterization = VkPipelineRasterizationStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .depthClampEnable = VK_FALSE,
        .rasterizerDiscardEnable = VK_FALSE,
        .polygonMode = properties.polygon_mode,
        .cullMode = properties.cull_mode,
        .lineWidth = 1.0f
    };

    auto multisample = VkPipelineMultisampleStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = properties.sample_count,
        .sampleShadingEnable = VK_FALSE
    };

    auto depth_stencil = VkPipelineDepthStencilStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = properties.depth_test,
        .depthWriteEnable = properties.depth_write,
        .depthCompareOp = properties.depth_compare_op
    };

    auto color_blend_attachment = VkPipelineColorBlendAttachmentState {
        .blendEnable = properties.blend.enabled,
        .srcColorBlendFactor = properties.blend.src_color,
        .dstColorBlendFactor = properties.blend.dst_color,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = properties.blend.src_alpha,
        .dstAlphaBlendFactor = properties.blend.dst_alpha,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT |
            VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT |
            VK_COLOR_COMPONENT_A_BIT
    };

    auto color_blend = VkPipelineColorBlendStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .logicOpEnable = VK_FALSE,
        .attachmentCount = 1,
        .pAttachments = &color_blend_attachment
    };

    auto dynamic_states = std::array {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
        VK_DYNAMIC_STATE_FRONT_FACE,
        VK_DYNAMIC_STATE_DEPTH_BIAS_ENABLE,
        VK_DYNAMIC_STATE_DEPTH_BIAS
    };

    auto dynamic_state = VkPipelineDynamicStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = static_cast<uint32_t>(dynamic_states.size()),
        .pDynamicStates = dynamic_states.data()
    };

    auto rendering = VkPipelineRenderingCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &properties.color_format,
        .depthAttachmentFormat = properties.depth_format
    };

    auto pipeline = VkPipeline {VK_NULL_HANDLE};

    auto pipeline_create_info = VkGraphicsPipelineCreateInfo {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering,
        .stageCount = static_cast<uint32_t>(shader_stages.size()),
        .pStages = shader_stages.data(),
        .pVertexInputState = &vertex_input,
        .pInputAssemblyState = &input_assembly,
        .pViewportState = &viewport,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisample,
        .pDepthStencilState = &depth_stencil,
        .pColorBlendState = &color_blend,
        .pDynamicState = &dynamic_state,
        .layout = program.pipeline_layout,
        .renderPass = VK_NULL_HANDLE,
        .subpass = 0,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1
    };

    auto result = vkCreateGraphicsPipelines(
        params.device.handle,
        params.pipeline_cache,
        1,
        &pipeline_create_info,
        nullptr,
        &pipeline
    );

    if (result != VK_SUCCESS) {
        vk_destroy_pipeline(params.device, pipeline);
        return vk_error(result, "Failed to create pipeline");
    }

    return pipeline;
}

auto vk_create_pipeline_cache(const VulkanDevice& device) -> VulkanResult<VkPipelineCache> {
    auto create_info = VkPipelineCacheCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO
    };

    auto pipeline_cache = VkPipelineCache {VK_NULL_HANDLE};
    auto result = vkCreatePipelineCache(device.handle, &create_info, nullptr, &pipeline_cache);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create pipeline cache");
    }

    return pipeline_cache;
}

auto vk_create_pipeline_layout(const VulkanParamsCreatePipelineLayout& params) -> VulkanResult<VkPipelineLayout> {
    auto create_info = VkPipelineLayoutCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = static_cast<uint32_t>(params.set_layouts.size()),
        .pSetLayouts = params.set_layouts.data(),
        .pushConstantRangeCount = static_cast<uint32_t>(params.push_constants.size()),
        .pPushConstantRanges = params.push_constants.data()
    };

    auto pipeline_layout = VkPipelineLayout {VK_NULL_HANDLE};
    auto result = vkCreatePipelineLayout(params.device.handle, &create_info, nullptr, &pipeline_layout);
    if (result != VK_SUCCESS) {
        return vk_error(result, "Failed to create pipeline layout");
    }

    return pipeline_layout;
}

auto vk_destroy_pipeline_layout(const VulkanDevice& device, VkPipelineLayout pipeline_layout) -> void {
    if (pipeline_layout != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(device.handle, pipeline_layout, nullptr);
    }
}

auto vk_destroy_pipeline(const VulkanDevice& device, VkPipeline pipeline) -> void {
    if (pipeline != VK_NULL_HANDLE) {
        vkDestroyPipeline(device.handle, pipeline, nullptr);
    }
}

auto vk_destroy_pipeline_cache(const VulkanDevice& device, VkPipelineCache pipeline_cache) -> void {
    if (pipeline_cache != VK_NULL_HANDLE) {
        vkDestroyPipelineCache(device.handle, pipeline_cache, nullptr);
    }
}

}
