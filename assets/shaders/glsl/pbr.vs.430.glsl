#version 430
#ifdef GL_ARB_shader_draw_parameters
#extension GL_ARB_shader_draw_parameters : enable
#endif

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

layout(binding = 6, std140) uniform BatchBuffer
{
    uvec4 batchInfo;
} _113;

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
} _227;

layout(location = 0) in vec3 i_pos;
layout(location = 1) in vec3 i_normal;
layout(location = 2) in vec2 i_uv;
#ifdef GL_ARB_shader_draw_parameters
#define SPIRV_Cross_BaseInstance gl_BaseInstanceARB
#else
uniform int SPIRV_Cross_BaseInstance;
#endif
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
    uint _481 = _113.batchInfo.x + uint((gl_InstanceID + SPIRV_Cross_BaseInstance));
    vec4 _674 = Instances_1._data[_481].texInfo;
    vec4 _675 = Instances_1._data[_481].emissive;
    vec4 _676 = Instances_1._data[_481].fogColor;
    vec4 _468 = Instances_1._data[_481].fogParams;
    vec4 _538 = vec4(i_pos, 1.0) * Instances_1._data[_481].world;
    mat3 _472 = mat3(Instances_1._data[_481].world[0].xyz, Instances_1._data[_481].world[1].xyz, Instances_1._data[_481].world[2].xyz);
    float _655 = floor(_468.w + 0.5);
    float _658 = floor(_655 * 0.0009765625);
    gl_Position = _538 * spvWorkaroundRowMajor(_227.viewProj);
    _entryPointOutput_worldPos = _538.xyz;
    _entryPointOutput_normal = normalize(vec3(dot(cross(_472[1], _472[2]), i_normal), dot(cross(_472[2], _472[0]), i_normal), dot(cross(_472[0], _472[1]), i_normal))) * ((dot(_472[0], cross(_472[1], _472[2])) < 0.0) ? (-1.0) : 1.0);
    _entryPointOutput_uv = i_uv;
    _entryPointOutput_toCam = _227.cameraPos - _538.xyz;
    _entryPointOutput_viewDepth = -(_538 * spvWorkaroundRowMajor(_227.view)).z;
    _entryPointOutput_baseColor = Instances_1._data[_481].baseColor;
    _entryPointOutput_material = vec4(Instances_1._data[_481].metallic, Instances_1._data[_481].roughness, Instances_1._data[_481].receiveShadow, 0.0);
    _entryPointOutput_texInfo = Instances_1._data[_481].texInfo;
    _entryPointOutput_emissive = Instances_1._data[_481].emissive.xyz;
    _entryPointOutput_fogColor = Instances_1._data[_481].fogColor;
    _entryPointOutput_fogParams = Instances_1._data[_481].fogParams;
    _entryPointOutput_uvXform = vec4(Instances_1._data[_481]._pad1, _674.w, _675.w, _676.w);
    _entryPointOutput_normalInfo = vec2(_658 * 0.00195503421127796173095703125, (_655 - (_658 * 1024.0)) * 0.000977517105638980865478515625);
    _entryPointOutput_aerialColor = _227.aerialColor;
    _entryPointOutput_aerialParams = _227.aerialParams;
    _entryPointOutput_probeC = _227.probeCenter;
    _entryPointOutput_probeH = _227.probeHalf;
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
