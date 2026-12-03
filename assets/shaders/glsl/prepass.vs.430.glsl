#version 430
#ifdef GL_ARB_shader_draw_parameters
#extension GL_ARB_shader_draw_parameters : enable
#endif

struct InstanceData
{
    mat4 world;
    vec4 mat;
};

layout(binding = 0, std430) readonly buffer Instances
{
    layout(row_major) InstanceData _data[];
} Instances_1;

layout(binding = 6, std140) uniform BatchBuffer
{
    uvec4 batchInfo;
} _84;

layout(binding = 4, std140) uniform FrameBuffer
{
    layout(row_major) mat4 viewProj;
    layout(row_major) mat4 view;
} _117;

layout(location = 0) in vec3 i_pos;
layout(location = 1) in vec3 i_normal;
#ifdef GL_ARB_shader_draw_parameters
#define SPIRV_Cross_BaseInstance gl_BaseInstanceARB
#else
uniform int SPIRV_Cross_BaseInstance;
#endif
layout(location = 0) out vec3 _entryPointOutput_nView;
layout(location = 1) out float _entryPointOutput_depthView;
layout(location = 2) flat out vec3 _entryPointOutput_mat;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main_inner()
{
    uint _229 = _84.batchInfo.x + uint((gl_InstanceID + SPIRV_Cross_BaseInstance));
    vec4 _330 = Instances_1._data[_229].mat;
    vec4 _244 = vec4(i_pos, 1.0) * Instances_1._data[_229].world;
    vec4 _219 = _244 * spvWorkaroundRowMajor(_117.view);
    mat3 _221 = mat3(Instances_1._data[_229].world[0].xyz, Instances_1._data[_229].world[1].xyz, Instances_1._data[_229].world[2].xyz);
    gl_Position = _244 * spvWorkaroundRowMajor(_117.viewProj);
    _entryPointOutput_nView = (normalize(vec3(dot(cross(_221[1], _221[2]), i_normal), dot(cross(_221[2], _221[0]), i_normal), dot(cross(_221[0], _221[1]), i_normal))) * ((dot(_221[0], cross(_221[1], _221[2])) < 0.0) ? (-1.0) : 1.0)) * mat3(spvWorkaroundRowMajor(_117.view)[0].xyz, spvWorkaroundRowMajor(_117.view)[1].xyz, spvWorkaroundRowMajor(_117.view)[2].xyz);
    _entryPointOutput_depthView = -_219.z;
    _entryPointOutput_mat = vec3(Instances_1._data[_229].mat.xy, _330.z);
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
