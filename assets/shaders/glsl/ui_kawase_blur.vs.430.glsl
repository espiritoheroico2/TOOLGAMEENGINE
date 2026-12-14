#version 430

layout(binding = 0, std140) uniform KawaseParams {
    vec4 texelSizeAndOffset;
} u_kp;

layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;

layout(location = 0) out vec2 v_uv;

void main() {
    gl_Position = vec4(a_pos.x * 2.0 - 1.0, 1.0 - a_pos.y * 2.0, 0.0, 1.0);
    gl_Position.y = -gl_Position.y;
    v_uv = a_uv;
}
