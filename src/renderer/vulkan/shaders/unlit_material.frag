#version 450

layout(location = 0) out vec4 o_FragColor;

#ifdef VERTEX_ATTR_COLOR
    layout(location = 0) in vec3 v_Color;
#endif

layout(std140, set = 1, binding = 1) uniform ub_MaterialUniform {
    vec3 u_Color;
};

void main() {
    vec3 color = u_Color;

    #ifdef VERTEX_ATTR_COLOR
        color *= v_Color;
    #endif

    o_FragColor = vec4(color, 1.0);
}
