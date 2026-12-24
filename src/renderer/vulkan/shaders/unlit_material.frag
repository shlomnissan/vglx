#version 450

layout(location = 0) in float v_ViewDepth;

layout(location = 0) out vec4 o_FragColor;

#ifdef USE_VERTEX_ATTR_UV
    layout(location = 1) in vec2 v_TexCoord;
#endif

#ifdef USE_VERTEX_ATTR_COLOR
    layout(location = 2) in vec3 v_Color;
#endif

layout(std140, set = 0, binding = 0) uniform ub_Scene {
    mat4 u_View;
    mat4 u_Projection;
    vec3 u_FogColor;
    float u_FogDensity;
    float u_FogNear;
    float u_FogFar;
    uint u_FogMode;
};

layout(std140, set = 1, binding = 1) uniform ub_MaterialUniform {
    vec3 u_Color;
    float u_Opacity;
    float u_AlphaTest;
    bool u_Transparent;
    bool u_Fog;
    mat3 u_TextureTransform;
};

#ifdef USE_BASE_COLOR_MAP
    layout(set = 2, binding = 0) uniform sampler2D u_BaseColorMap;
#endif

#ifdef USE_ALPHA_MAP
    layout(set = 2, binding = 1) uniform sampler2D u_AlphaMap;
#endif

layout(constant_id = 0) const bool USE_ALPHA_TEST = false;
layout(constant_id = 1) const bool PREMULTIPLY_ALPHA = false;

float fogFactor(float depth) {
    if (u_FogMode == 1u) {
        return u_FogNear < u_FogFar
            ? smoothstep(u_FogNear, u_FogFar, depth)
            : step(u_FogNear, depth);
    }
    if (u_FogMode == 2u) {
        float d = u_FogDensity * max(depth, 0.0);
        return 1.0 - exp(-d * d);
    }
    return 0.0;
}

void main() {
    vec4 color = vec4(u_Color, u_Opacity);

    #ifdef USE_VERTEX_ATTR_COLOR
        color.rgb *= v_Color;
    #endif

    #ifdef USE_BASE_COLOR_MAP
        color *= texture(u_BaseColorMap, v_TexCoord);
    #endif

    #ifdef USE_ALPHA_MAP
        color.a *= texture(u_AlphaMap, v_TexCoord).r;
    #endif

    if (USE_ALPHA_TEST && color.a < u_AlphaTest) discard;

    if (u_Fog && u_FogMode != 0u) {
        color.rgb = mix(color.rgb, u_FogColor, fogFactor(v_ViewDepth));
    }

    if (PREMULTIPLY_ALPHA) {
        color.rgb *= color.a;
    }

    o_FragColor = vec4(color.rgb, u_Transparent ? color.a : 1.0);
}
