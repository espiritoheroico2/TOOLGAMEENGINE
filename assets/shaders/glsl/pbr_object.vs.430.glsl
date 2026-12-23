#version 430

layout(binding = 6, std140) uniform ObjectBuffer
{
    layout(row_major) mat4 world;
    vec4 baseColor;
    float metallic;
    float roughness;
    float receiveShadow;
    float _pad1;
    vec4 texInfo;
    vec4 emissive;
    vec4 fogColor;
    vec4 fogParams;
} _106;

layout(binding = 4, std140) uniform FrameBuffer
{
    layout(row_major) mat4 viewProj;
    layout(row_major) mat4 view;
    vec3 cameraPos;
    float sunRt;
    vec4 aerialColor;
    vec4 aerialParams;
    vec4 probeCenter;
    vec4 probeHalf;
    vec4 sssShadow;
    vec4 sssNeutral;
    vec4 sssHighlight;
} _191;

layout(location = 0) in vec3 i_pos;
layout(location = 1) in vec3 i_normal;
layout(location = 2) in vec2 i_uv;
layout(location = 0) out vec3 _entryPointOutput_worldPos;
layout(location = 1) out vec3 _entryPointOutput_normal;
layout(location = 2) out vec2 _entryPointOutput_uv;
layout(location = 3) out vec3 _entryPointOutput_toCam;
layout(location = 4) out float _entryPointOutput_viewDepth;
layout(location = 5) flat out vec4 _entryPointOutput_baseColor;
layout(location = 6) flat out vec4 _entryPointOutput_material;
layout(location = 7) flat out vec4 _entryPointOutput_texInfo;
layout(location = 8) flat out vec3 _entryPointOutput_emissive;
layout(location = 9) flat out vec4 _entryPointOutput_fogColor;
layout(location = 10) flat out vec4 _entryPointOutput_fogParams;
layout(location = 11) flat out vec4 _entryPointOutput_uvXform;
layout(location = 12) flat out vec2 _entryPointOutput_normalInfo;
layout(location = 13) flat out vec4 _entryPointOutput_aerialColor;
layout(location = 14) flat out vec4 _entryPointOutput_aerialParams;
layout(location = 15) flat out vec4 _entryPointOutput_sssS;
layout(location = 16) flat out vec4 _entryPointOutput_sssN;
layout(location = 17) flat out vec4 _entryPointOutput_sssH;
layout(location = 18) flat out float _entryPointOutput_sunFromRt;
layout(location = 19) flat out uint _entryPointOutput_texFilter;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main_inner()
{
    vec4 _455 = _106.fogParams;
    precise vec4 _499 = vec4(i_pos, 1.0) * spvWorkaroundRowMajor(_106.world);
    mat3 _459 = mat3(spvWorkaroundRowMajor(_106.world)[0].xyz, spvWorkaroundRowMajor(_106.world)[1].xyz, spvWorkaroundRowMajor(_106.world)[2].xyz);
    precise vec4 _521 = _499 * spvWorkaroundRowMajor(_191.viewProj);
    float _629 = floor(_455.w + 0.5);
    float _632 = floor(_629 * 0.0009765625);
    gl_Position = _521;
    _entryPointOutput_worldPos = _499.xyz;
    _entryPointOutput_normal = normalize(vec3(dot(cross(_459[1], _459[2]), i_normal), dot(cross(_459[2], _459[0]), i_normal), dot(cross(_459[0], _459[1]), i_normal))) * ((dot(_459[0], cross(_459[1], _459[2])) < 0.0) ? (-1.0) : 1.0);
    _entryPointOutput_uv = i_uv;
    _entryPointOutput_toCam = _191.cameraPos - _499.xyz;
    _entryPointOutput_viewDepth = -(_499 * spvWorkaroundRowMajor(_191.view)).z;
    _entryPointOutput_baseColor = _106.baseColor;
    _entryPointOutput_material = vec4(_106.metallic, _106.roughness, _106.receiveShadow, 0.0);
    _entryPointOutput_texInfo = _106.texInfo;
    _entryPointOutput_emissive = _106.emissive.xyz;
    _entryPointOutput_fogColor = _106.fogColor;
    _entryPointOutput_fogParams = _106.fogParams;
    _entryPointOutput_uvXform = vec4(_106._pad1, _106.texInfo.w, _106.emissive.w, _106.fogColor.w);
    _entryPointOutput_normalInfo = vec2(_632 * 0.00195503421127796173095703125, (_629 - (_632 * 1024.0)) * 0.000977517105638980865478515625);
    _entryPointOutput_aerialColor = _191.aerialColor;
    _entryPointOutput_aerialParams = _191.aerialParams;
    _entryPointOutput_sssS = _191.sssShadow;
    _entryPointOutput_sssN = _191.sssNeutral;
    _entryPointOutput_sssH = _191.sssHighlight;
    _entryPointOutput_sunFromRt = _191.sunRt;
    _entryPointOutput_texFilter = uint(max(_191.probeHalf.w, 0.0) + 0.5);
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
