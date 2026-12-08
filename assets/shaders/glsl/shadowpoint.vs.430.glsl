#version 430

struct ShadowInstance
{
    mat4 world;
};

layout(binding = 0, std430) readonly buffer Instances
{
    layout(row_major) ShadowInstance _data[];
} Instances_1;

layout(binding = 0, std140) uniform ShadowBuffer
{
    layout(row_major) mat4 lightViewProj;
} _48;

layout(location = 0) in vec3 i_pos;
layout(location = 1) in uint i_iid;
layout(location = 0) out float _entryPointOutput_depth;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main_inner()
{
    vec4 _110 = (vec4(i_pos, 1.0) * Instances_1._data[i_iid].world) * spvWorkaroundRowMajor(_48.lightViewProj);
    vec4 _116 = _110;
    gl_Position = _110;
    _entryPointOutput_depth = _116.w;
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
