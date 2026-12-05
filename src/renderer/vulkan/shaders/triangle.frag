#version 450

layout(location = 0) out vec4 oFragColor;

layout(location = 0) in vec3 vColor;

void main() {
    oFragColor = vec4(vColor, 1.0);
}
