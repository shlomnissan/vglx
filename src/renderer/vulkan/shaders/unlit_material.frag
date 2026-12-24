#version 450

layout(location = 0) out vec4 o_FragColor;

#ifdef USE_VERTEX_ATTR_UV
    layout(location = 1) in vec2 v_TexCoord;
#endif

#ifdef USE_VERTEX_ATTR_COLOR
    layout(location = 2) in vec3 v_Color;
#endif

layout(std140, set = 1, binding = 1) uniform ub_MaterialUniform {
    vec3 u_Color;
    float u_Opacity;
    mat3 u_TextureTransform;
};

#ifdef USE_BASE_COLOR_MAP
    layout(set = 2, binding = 0) uniform sampler2D u_BaseColorMap;
#endif

void main() {
    vec3 color = u_Color;

    #ifdef USE_VERTEX_ATTR_COLOR
        color *= v_Color;
    #endif

    #ifdef USE_BASE_COLOR_MAP
        color *= texture(u_BaseColorMap, v_TexCoord).rgb;
    #endif

    o_FragColor = vec4(color, u_Opacity);
}
