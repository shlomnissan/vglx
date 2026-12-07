#version 450

layout(location = 0) out vec4 o_FragColor;

layout(location = 0) in vec3 v_Color;

void main() {
    o_FragColor = vec4(v_Color, 1.0);
}
