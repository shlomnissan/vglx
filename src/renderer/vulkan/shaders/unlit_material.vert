#version 450

layout(location = 0) in vec3 a_Position;

#ifdef VERTEX_ATTR_COLOR
    layout(location = 1) in vec3 a_Color;
    layout(location = 0) out vec3 v_Color;
#endif

layout(std140, set = 0, binding = 0) uniform ub_Camera {
    mat4 u_View;
    mat4 u_Projection;
};

void main() {
    #ifdef VERTEX_ATTR_COLOR
        v_Color = a_Color;
    #endif

    gl_Position = u_Projection * u_View * vec4(a_Position, 1.0);
}
