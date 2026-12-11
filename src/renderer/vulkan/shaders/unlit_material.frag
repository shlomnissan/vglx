#version 450

layout(location = 0) out vec4 o_FragColor;

#ifdef VERTEX_ATTR_COLOR
    layout(location = 0) in vec3 v_Color;
#endif

void main() {
    vec3 color = vec3(1.0, 1.0, 1.0);

    #ifdef VERTEX_ATTR_COLOR
        color *= v_Color;
    #endif

    o_FragColor = vec4(color, 1.0);
}
