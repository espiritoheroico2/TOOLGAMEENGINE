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
} _105;

layout(binding = 4, std140) uniform FrameBuffer
{
    layout(row_major) mat4 viewProj;
    layout(row_major) mat4 view;
    vec3 cameraPos;
    float _pad0;
    vec4 aerialColor;
    vec4 aerialParams;
    vec4 probeCenter;
    vec4 probeHalf;
} _190;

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
layout(location = 15) flat out vec4 _entryPointOutput_probeC;
layout(location = 16) flat out vec4 _entryPointOutput_probeH;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main_inner()
{
    vec4 _423 = _105.fogParams;
    vec4 _466 = vec4(i_pos, 1.0) * spvWorkaroundRowMajor(_105.world);
    mat3 _427 = mat3(spvWorkaroundRowMajor(_105.world)[0].xyz, spvWorkaroundRowMajor(_105.world)[1].xyz, spvWorkaroundRowMajor(_105.world)[2].xyz);
    float _583 = floor(_423.w + 0.5);
    float _586 = floor(_583 * 0.0009765625);
    gl_Position = _466 * spvWorkaroundRowMajor(_190.viewProj);
    _entryPointOutput_worldPos = _466.xyz;
    _entryPointOutput_normal = normalize(vec3(dot(cross(_427[1], _427[2]), i_normal), dot(cross(_427[2], _427[0]), i_normal), dot(cross(_427[0], _427[1]), i_normal))) * ((dot(_427[0], cross(_427[1], _427[2])) < 0.0) ? (-1.0) : 1.0);
    _entryPointOutput_uv = i_uv;
    _entryPointOutput_toCam = _190.cameraPos - _466.xyz;
    _entryPointOutput_viewDepth = -(_466 * spvWorkaroundRowMajor(_190.view)).z;
    _entryPointOutput_baseColor = _105.baseColor;
    _entryPointOutput_material = vec4(_105.metallic, _105.roughness, _105.receiveShadow, 0.0);
    _entryPointOutput_texInfo = _105.texInfo;
    _entryPointOutput_emissive = _105.emissive.xyz;
    _entryPointOutput_fogColor = _105.fogColor;
    _entryPointOutput_fogParams = _105.fogParams;
    _entryPointOutput_uvXform = vec4(_105._pad1, _105.texInfo.w, _105.emissive.w, _105.fogColor.w);
    _entryPointOutput_normalInfo = vec2(_586 * 0.00195503421127796173095703125, (_583 - (_586 * 1024.0)) * 0.000977517105638980865478515625);
    _entryPointOutput_aerialColor = _190.aerialColor;
    _entryPointOutput_aerialParams = _190.aerialParams;
    _entryPointOutput_probeC = _190.probeCenter;
    _entryPointOutput_probeH = _190.probeHalf;
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
