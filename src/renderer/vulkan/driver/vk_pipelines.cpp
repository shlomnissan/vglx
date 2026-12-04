/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/driver/vk_driver.hpp"

#include "renderer/shared/shader_compiler.hpp"

#include <array>
#include <format>

#include <vulkan/vk_enum_string_helper.h>

#include "renderer/vulkan/shaders/headers/triangle_vert.h"
#include "renderer/vulkan/shaders/headers/triangle_frag.h"

namespace vglx {

namespace {

auto create_shader_module(const VulkanDevice& device, std::string_view source, ShaderStage stage) -> std::expected<VkShaderModule, std::string> {
    auto byte_code = compile_glsl_to_spirv(source, stage);
    if (!byte_code.has_value()) {
        return std::unexpected(byte_code.error());
    }

    auto create_info = VkShaderModuleCreateInfo {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = byte_code.value().size() * sizeof(uint32_t),
        .pCode = byte_code.value().data()
    };

    auto shader_module = VkShaderModule {VK_NULL_HANDLE};
    auto result = vkCreateShaderModule(device.handle, &create_info, nullptr, &shader_module);
    if (result != VK_SUCCESS) {
        return std::unexpected(std::format("Failed to create shader module: {}", string_VkResult(result)));
    }

    return shader_module;
}

}

auto vk_create_pipeline(const VulkanParamsCreatePipeline& params) -> std::expected<VulkanPipeline, std::string> {
    auto vertex_shader = create_shader_module(params.device, _SHADER_triangle_vert, ShaderStage::Vertex);
    if (!vertex_shader.has_value()) {
        return std::unexpected(vertex_shader.error());
    }

    auto fragment_shader = create_shader_module(params.device, _SHADER_triangle_frag, ShaderStage::Fragment);
    if (!fragment_shader.has_value()) {
        vkDestroyShaderModule(params.device.handle, vertex_shader.value(), nullptr);
        return std::unexpected(fragment_shader.error());
    }

    auto shader_stages = std::array {
        VkPipelineShaderStageCreateInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_VERTEX_BIT,
            .module = vertex_shader.value(),
            .pName = "main"
        },
        VkPipelineShaderStageCreateInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = fragment_shader.value(),
            .pName = "main"
        }
    };

    auto vertex_input = VkPipelineVertexInputStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 0,
        .vertexAttributeDescriptionCount = 0
    };

    auto input_assembly = VkPipelineInputAssemblyStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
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
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_BACK_BIT,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .depthBiasEnable = VK_FALSE,
        .lineWidth = 1.0f
    };

    auto multisample = VkPipelineMultisampleStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        .sampleShadingEnable = VK_FALSE
    };

    auto color_blend_attachment = VkPipelineColorBlendAttachmentState {
        .blendEnable = VK_FALSE,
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
        VK_DYNAMIC_STATE_SCISSOR
    };

    auto dynamic_state = VkPipelineDynamicStateCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = static_cast<uint32_t>(dynamic_states.size()),
        .pDynamicStates = dynamic_states.data()
    };

    auto rendering = VkPipelineRenderingCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &params.color_format
    };

    auto layout_create_info = VkPipelineLayoutCreateInfo {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 0,
        .pushConstantRangeCount = 0
    };

    auto pipeline = VulkanPipeline {};

    auto result = vkCreatePipelineLayout(params.device.handle, &layout_create_info, nullptr, &pipeline.layout);
    if (result != VK_SUCCESS) {
        vkDestroyShaderModule(params.device.handle, vertex_shader.value(), nullptr);
        vkDestroyShaderModule(params.device.handle, fragment_shader.value(), nullptr);
        return std::unexpected(std::format("Failed to create pipeline layout: {}", string_VkResult(result)));
    }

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
        .pColorBlendState = &color_blend,
        .pDynamicState = &dynamic_state,
        .layout = pipeline.layout,
        .renderPass = VK_NULL_HANDLE,
        .subpass = 0,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1
    };

    result = vkCreateGraphicsPipelines(params.device.handle, VK_NULL_HANDLE, 1, &pipeline_create_info, nullptr, &pipeline.handle);

    vkDestroyShaderModule(params.device.handle, vertex_shader.value(), nullptr);
    vkDestroyShaderModule(params.device.handle, fragment_shader.value(), nullptr);

    if (result != VK_SUCCESS) {
        vk_destroy_pipeline(params.device, pipeline);
        return std::unexpected(std::format("Failed to create pipeline: {}", string_VkResult(result)));
    }

    return pipeline;
}

auto vk_destroy_pipeline(const VulkanDevice& device, VulkanPipeline& pipeline) -> void {
    if (pipeline.layout != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(device.handle, pipeline.layout, nullptr);
    }

    if (pipeline.handle != VK_NULL_HANDLE) {
        vkDestroyPipeline(device.handle, pipeline.handle, nullptr);
    }

    pipeline = {};
}

}
