/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/vulkan/vk_materials.hpp"

#include "vglx/materials/unlit_material.hpp"

#include "utilities/assert.hpp"

#include "renderer/vulkan/shaders/headers/unlit_material_vert.h"
#include "renderer/vulkan/shaders/headers/unlit_material_frag.h"

namespace vglx {

namespace {

auto get_blend_state(Material::Blending blending) -> VulkanBlendState {
    using enum Material::Blending;

    switch (blending) {
        case None: return {};
        case Normal: return {
            true,
            VK_BLEND_FACTOR_SRC_ALPHA,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA
        };
        case Additive: return {
            true,
            VK_BLEND_FACTOR_SRC_ALPHA,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE
        };
        case Subtractive: return {
            true,
            VK_BLEND_FACTOR_ZERO,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA
        };
        case Multiply: return {
            true,
            VK_BLEND_FACTOR_DST_COLOR,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA
        };
    }

    VGLX_UNREACHABLE();
}

auto get_cull_mode(Material::Side side) -> VkCullModeFlags {
    using enum Material::Side;

    switch (side) {
        case Front: return VK_CULL_MODE_BACK_BIT;
        case Back: return VK_CULL_MODE_FRONT_BIT;
        case TwoSided: return VK_CULL_MODE_NONE;
    }

    VGLX_UNREACHABLE();
}

auto get_depth_compare_op(Material::Depth depth) -> VkCompareOp {
    using enum Material::Depth;

    switch (depth) {
        case Less: return VK_COMPARE_OP_LESS;
        case Equal: return VK_COMPARE_OP_EQUAL;
        case LessEqual: return VK_COMPARE_OP_LESS_OR_EQUAL;
        case Greater: return VK_COMPARE_OP_GREATER;
        case GreaterEqual: return VK_COMPARE_OP_GREATER_OR_EQUAL;
        case Always: return VK_COMPARE_OP_ALWAYS;
        case Never: return VK_COMPARE_OP_NEVER;
    }

    VGLX_UNREACHABLE();
}

auto get_material_state(const Material& material, Material::Blending blending) -> VKMaterialState {
    return {
        .blend = get_blend_state(blending),
        .cull_mode = get_cull_mode(material.side),
        .depth_compare_op = material.depth_test ? get_depth_compare_op(material.depth) : VK_COMPARE_OP_ALWAYS,
        .depth_test = material.depth_test,
        .depth_write = material.depth_test && !material.transparent,
        .wireframe = material.wireframe
    };
}

auto get_unlit_material(const UnlitMaterial& material) -> VKMaterialInfo {
    static const auto vertex = std::string_view {_SHADER_unlit_material_vert};
    static const auto fragment = std::string_view {_SHADER_unlit_material_frag};

    const auto blending = material.transparent ? material.blending : Material::Blending::None;

    const auto premultiply_alpha =
        blending == Material::Blending::Multiply ||
        blending == Material::Blending::Subtractive;

    return {
        .vertex = vertex,
        .fragment = fragment,
        .state = get_material_state(material, blending),
        .constants = {
            .use_alpha_test = material.alpha_test > 0.0f,
            .premultiply_alpha = premultiply_alpha
        }
    };
}

}

auto get_material_info(const Material& material) -> std::optional<VKMaterialInfo> {
    if (material.GetType() == Material::Type::UnlitMaterial) {
        return get_unlit_material(static_cast<const UnlitMaterial&>(material));
    }

    return std::nullopt;
}

}
