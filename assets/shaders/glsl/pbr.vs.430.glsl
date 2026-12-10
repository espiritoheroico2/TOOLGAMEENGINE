#version 430
invariant gl_Position;   // mesma posicao do prepasso (depth igual, early-Z)

struct InstanceData
{
    mat4 world;
    vec4 baseColor;
    float metallic;
    float roughness;
    float receiveShadow;
    float _pad1;
    vec4 texInfo;
    vec4 emissive;
    vec4 fogColor;
    vec4 fogParams;
};

layout(binding = 17, std430) readonly buffer Instances
{
    layout(row_major) InstanceData _data[];
} Instances_1;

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
} _220;

layout(location = 0) in vec3 i_pos;
layout(location = 1) in vec3 i_normal;
layout(location = 2) in vec2 i_uv;
layout(location = 3) in uint i_iid;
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
    vec4 _701 = Instances_1._data[i_iid].texInfo;
    vec4 _702 = Instances_1._data[i_iid].emissive;
    vec4 _703 = Instances_1._data[i_iid].fogColor;
    vec4 _486 = Instances_1._data[i_iid].fogParams;
    vec4 _553 = vec4(i_pos, 1.0) * Instances_1._data[i_iid].world;
    mat3 _490 = mat3(Instances_1._data[i_iid].world[0].xyz, Instances_1._data[i_iid].world[1].xyz, Instances_1._data[i_iid].world[2].xyz);
    float _682 = floor(_486.w + 0.5);
    float _685 = floor(_682 * 0.0009765625);
    gl_Position = _553 * spvWorkaroundRowMajor(_220.viewProj);
    _entryPointOutput_worldPos = _553.xyz;
    _entryPointOutput_normal = normalize(vec3(dot(cross(_490[1], _490[2]), i_normal), dot(cross(_490[2], _490[0]), i_normal), dot(cross(_490[0], _490[1]), i_normal))) * ((dot(_490[0], cross(_490[1], _490[2])) < 0.0) ? (-1.0) : 1.0);
    _entryPointOutput_uv = i_uv;
    _entryPointOutput_toCam = _220.cameraPos - _553.xyz;
    _entryPointOutput_viewDepth = -(_553 * spvWorkaroundRowMajor(_220.view)).z;
    _entryPointOutput_baseColor = Instances_1._data[i_iid].baseColor;
    _entryPointOutput_material = vec4(Instances_1._data[i_iid].metallic, Instances_1._data[i_iid].roughness, Instances_1._data[i_iid].receiveShadow, 0.0);
    _entryPointOutput_texInfo = Instances_1._data[i_iid].texInfo;
    _entryPointOutput_emissive = Instances_1._data[i_iid].emissive.xyz;
    _entryPointOutput_fogColor = Instances_1._data[i_iid].fogColor;
    _entryPointOutput_fogParams = Instances_1._data[i_iid].fogParams;
    _entryPointOutput_uvXform = vec4(Instances_1._data[i_iid]._pad1, _701.w, _702.w, _703.w);
    _entryPointOutput_normalInfo = vec2(_685 * 0.00195503421127796173095703125, (_682 - (_685 * 1024.0)) * 0.000977517105638980865478515625);
    _entryPointOutput_aerialColor = _220.aerialColor;
    _entryPointOutput_aerialParams = _220.aerialParams;
    _entryPointOutput_sssS = _220.sssShadow;
    _entryPointOutput_sssN = _220.sssNeutral;
    _entryPointOutput_sssH = _220.sssHighlight;
    _entryPointOutput_sunFromRt = _220.sunRt;
    _entryPointOutput_texFilter = uint(max(_220.probeHalf.w, 0.0) + 0.5);
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
