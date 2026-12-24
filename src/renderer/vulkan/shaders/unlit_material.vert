#version 450

layout(location = 0) in vec3 a_Position;

layout(location = 0) out float v_ViewDepth;

#ifdef USE_VERTEX_ATTR_UV
    layout(location = 1) in vec2 a_TexCoord;
    layout(location = 1) out vec2 v_TexCoord;
#endif

#ifdef USE_VERTEX_ATTR_COLOR
    layout(location = 2) in vec3 a_Color;
    layout(location = 2) out vec3 v_Color;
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

layout(std140, set = 1, binding = 0) uniform ub_Draw {
    mat4 u_Model;
};

layout(std140, set = 1, binding = 1) uniform ub_MaterialUniform {
    vec3 u_Color;
    float u_Opacity;
    float u_AlphaTest;
    bool u_Transparent;
    bool u_Fog;
    mat3 u_TextureTransform;
};

void main() {
    #ifdef USE_VERTEX_ATTR_COLOR
        v_Color = a_Color;
    #endif

    #ifdef USE_VERTEX_ATTR_UV
        v_TexCoord = (u_TextureTransform * vec3(a_TexCoord, 1.0)).xy;
    #endif

    vec4 view_position = u_View * u_Model * vec4(a_Position, 1.0);
    v_ViewDepth = -view_position.z;

    gl_Position = u_Projection * view_position;
}
