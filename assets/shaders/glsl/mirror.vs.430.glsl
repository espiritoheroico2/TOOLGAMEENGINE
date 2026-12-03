#version 430

layout(binding = 4, std140) uniform MirrorCB
{
    layout(row_major) mat4 world;
    layout(row_major) mat4 vp;
    layout(row_major) mat4 reflVp;
    vec4 params;
    vec4 eyeFade;
} _32;

layout(location = 0) in vec3 i_pos;
layout(location = 0) out vec4 _entryPointOutput_refl;
layout(location = 1) out vec3 _entryPointOutput_wpos;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main_inner()
{
    vec4 _118 = vec4(i_pos, 1.0) * spvWorkaroundRowMajor(_32.world);
    vec4 _143 = _118 * spvWorkaroundRowMajor(_32.vp);
    _143.z += ((_32.params.y * 1.9999999494757503271102905273438e-05) * _143.w);
    gl_Position = _143;
    _entryPointOutput_refl = _118 * spvWorkaroundRowMajor(_32.reflVp);
    _entryPointOutput_wpos = _118.xyz;
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
