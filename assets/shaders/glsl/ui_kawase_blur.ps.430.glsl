#version 430

layout(binding = 0, std140) uniform KawaseParams {
    vec4 texelSizeAndOffset;
} u_kp;

uniform sampler2D srcTex;

layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;

void main() {
    vec2 hp = u_kp.texelSizeAndOffset.xy * u_kp.texelSizeAndOffset.z;
    if (u_kp.texelSizeAndOffset.w > 0.5) {
        vec4 s = texture(srcTex, v_uv) * 4.0;
        s += texture(srcTex, v_uv - hp);
        s += texture(srcTex, v_uv + hp);
        s += texture(srcTex, v_uv + vec2(hp.x, -hp.y));
        s += texture(srcTex, v_uv - vec2(hp.x, -hp.y));
        o_color = s / 8.0;
        return;
    }
    vec4 s = texture(srcTex, v_uv + vec2(-hp.x * 2.0, 0.0));
    s += texture(srcTex, v_uv + vec2(-hp.x, hp.y)) * 2.0;
    s += texture(srcTex, v_uv + vec2(0.0, hp.y * 2.0));
    s += texture(srcTex, v_uv + vec2(hp.x, hp.y)) * 2.0;
    s += texture(srcTex, v_uv + vec2(hp.x * 2.0, 0.0));
    s += texture(srcTex, v_uv + vec2(hp.x, -hp.y)) * 2.0;
    s += texture(srcTex, v_uv + vec2(0.0, -hp.y * 2.0));
    s += texture(srcTex, v_uv + vec2(-hp.x, -hp.y)) * 2.0;
    o_color = s / 12.0;
}
