#version 430
invariant gl_Position;   // mesma posicao do prepasso (depth igual, early-Z)

struct InstanceData
{
    mat4 world;
    vec4 mat;
};

layout(binding = 0, std430) readonly buffer Instances
{
    layout(row_major) InstanceData _data[];
} Instances_1;

layout(binding = 4, std140) uniform FrameBuffer
{
    layout(row_major) mat4 viewProj;
    layout(row_major) mat4 view;
} _108;

layout(location = 0) in vec3 i_pos;
layout(location = 1) in vec3 i_normal;
layout(location = 3) in uint i_iid;
layout(location = 0) out vec3 _entryPointOutput_nView;
layout(location = 1) out float _entryPointOutput_depthView;
layout(location = 2) flat out vec3 _entryPointOutput_mat;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main_inner()
{
    vec4 _318 = Instances_1._data[i_iid].mat;
    vec4 _232 = vec4(i_pos, 1.0) * Instances_1._data[i_iid].world;
    vec4 _210 = _232 * spvWorkaroundRowMajor(_108.view);
    mat3 _212 = mat3(Instances_1._data[i_iid].world[0].xyz, Instances_1._data[i_iid].world[1].xyz, Instances_1._data[i_iid].world[2].xyz);
    gl_Position = _232 * spvWorkaroundRowMajor(_108.viewProj);
    _entryPointOutput_nView = (normalize(vec3(dot(cross(_212[1], _212[2]), i_normal), dot(cross(_212[2], _212[0]), i_normal), dot(cross(_212[0], _212[1]), i_normal))) * ((dot(_212[0], cross(_212[1], _212[2])) < 0.0) ? (-1.0) : 1.0)) * mat3(spvWorkaroundRowMajor(_108.view)[0].xyz, spvWorkaroundRowMajor(_108.view)[1].xyz, spvWorkaroundRowMajor(_108.view)[2].xyz);
    _entryPointOutput_depthView = -_210.z;
    _entryPointOutput_mat = vec3(Instances_1._data[i_iid].mat.xy, _318.z);
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
