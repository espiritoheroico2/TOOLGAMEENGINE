#version 430
#ifdef GL_ARB_shader_draw_parameters
#extension GL_ARB_shader_draw_parameters : enable
#endif

struct QuadInstance
{
    vec3 center;
    float size;
    float rot;
    uint color;
    uint material;
    float temp;
};

layout(binding = 0, std430) readonly buffer Quads
{
    QuadInstance _data[];
} Quads_1;

layout(binding = 6, std140) uniform PartBuffer
{
    uvec4 flags;
    vec4 soft;
} _31;

layout(binding = 4, std140) uniform FrameBuffer
{
    layout(row_major) mat4 viewProj;
    layout(row_major) mat4 view;
    vec3 camPos;
    float pad0;
} _78;

layout(location = 0) in vec3 i_corner;
#ifdef GL_ARB_shader_draw_parameters
#define SPIRV_Cross_BaseInstance gl_BaseInstanceARB
#else
uniform int SPIRV_Cross_BaseInstance;
#endif
layout(location = 0) out vec2 _entryPointOutput_uv;
layout(location = 1) out vec4 _entryPointOutput_col;
layout(location = 2) out float _entryPointOutput_depth;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main_inner()
{
    uint _241 = _31.flags.x + uint((gl_InstanceID + SPIRV_Cross_BaseInstance));
    vec3 _387;
    vec3 _388;
    if (_31.flags.y == 0u)
    {
        _388 = _78.view[1].xyz;
        _387 = _78.view[0].xyz;
    }
    else
    {
        _388 = vec3(0.0, 1.0, 0.0);
        _387 = vec3(1.0, 0.0, 0.0);
    }
    float _269 = cos(Quads_1._data[_241].rot);
    float _272 = sin(Quads_1._data[_241].rot);
    vec2 _230 = i_corner.xy;
    gl_Position = vec4(Quads_1._data[_241].center + (((_387 * ((_230.x * _269) - (_230.y * _272))) + (_388 * ((_230.x * _272) + (_230.y * _269)))) * (Quads_1._data[_241].size * 0.5)), 1.0) * spvWorkaroundRowMajor(_78.viewProj);
    _entryPointOutput_uv = i_corner.xy;
    _entryPointOutput_col = vec4(float(Quads_1._data[_241].color & 255u), float((Quads_1._data[_241].color >> uint(8)) & 255u), float((Quads_1._data[_241].color >> uint(16)) & 255u), float((Quads_1._data[_241].color >> uint(24)) & 255u)) * vec4(0.0039215688593685626983642578125);
    _entryPointOutput_depth = -(vec4(Quads_1._data[_241].center, 1.0) * spvWorkaroundRowMajor(_78.view)).z;
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
