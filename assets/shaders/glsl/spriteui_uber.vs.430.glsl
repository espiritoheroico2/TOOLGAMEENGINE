#version 430

struct UIPrimitiveGPU {
    vec4 transformRow0;
    vec4 transformRow1;
    vec4 uvRect;
    vec4 cornerRadii;
    vec4 fillColor0;
    vec4 fillColor1;
    vec4 borderColor;
    uvec4 meta;
};

layout(binding = 0, std140) uniform UberParams {
    vec4 viewportAndSrgb;
    vec4 scaleAndMsdf;
    vec4 cursorAndCounts;
} u_params;

layout(std430, binding = 0) readonly buffer UIPrimitives {
    UIPrimitiveGPU items[];
} b_primitives;

layout(location = 0) in vec2 a_local;
layout(location = 1) in uint a_primIdx;

layout(location = 0) out vec2 v_uv;
layout(location = 1) out vec2 v_localUV;
layout(location = 2) flat out vec4 v_fill0;
layout(location = 3) flat out vec4 v_fill1;
layout(location = 4) flat out vec4 v_borderCol;
layout(location = 5) flat out vec4 v_cornerRadii;
layout(location = 6) flat out vec4 v_boxParams;
layout(location = 7) flat out uvec4 v_meta;

void main() {
    UIPrimitiveGPU p = b_primitives.items[a_primIdx];
    vec2 sc = vec2(u_params.viewportAndSrgb.z, u_params.scaleAndMsdf.x);
    float dpiScale = max(0.01, 0.5 * (sc.x + sc.y));
    vec2 worldLogical = vec2(
        dot(p.transformRow0.xy, a_local) + p.transformRow0.z,
        dot(p.transformRow1.xy, a_local) + p.transformRow1.z
    );
    vec2 fbPos = worldLogical * sc;
    vec2 vp = max(u_params.viewportAndSrgb.xy, vec2(1.0));
    vec2 ndc = vec2(fbPos.x / vp.x * 2.0 - 1.0, 1.0 - fbPos.y / vp.y * 2.0);

    float sx = length(vec2(p.transformRow0.x, p.transformRow1.x)) * sc.x;
    float sy = length(vec2(p.transformRow0.y, p.transformRow1.y)) * sc.y;

    gl_Position = vec4(ndc, 0.0, 1.0);
    gl_Position.y = -gl_Position.y;
    v_uv = p.uvRect.xy + a_local * p.uvRect.zw;
    v_localUV = a_local;
    v_fill0 = p.fillColor0;
    v_fill1 = p.fillColor1;
    v_borderCol = p.borderColor;
    v_cornerRadii = p.cornerRadii * dpiScale;
    v_boxParams = vec4(sx * 0.5, sy * 0.5, max(0.0, p.transformRow1.w * dpiScale), dpiScale);
    v_meta = p.meta;
}
