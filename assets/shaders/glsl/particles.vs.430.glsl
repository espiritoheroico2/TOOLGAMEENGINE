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
    vec4 sunDirIntensity;
    vec4 sunColor;
    vec4 ambientColor;
} _111;

layout(binding = 4, std140) uniform FrameBuffer
{
    layout(row_major) mat4 viewProj;
    layout(row_major) mat4 view;
    vec3 camPos;
    float pad0;
} _186;

layout(location = 0) in vec3 i_corner;
#ifdef GL_ARB_shader_draw_parameters
#define SPIRV_Cross_BaseInstance gl_BaseInstanceARB
#else
uniform int SPIRV_Cross_BaseInstance;
#endif
layout(location = 0) out vec2 _entryPointOutput_uv;
layout(location = 1) out vec4 _entryPointOutput_col;
layout(location = 2) out float _entryPointOutput_depth;
layout(location = 3) flat out uint _entryPointOutput_mat;
layout(location = 4) flat out float _entryPointOutput_temp;
layout(location = 5) out vec3 _entryPointOutput_worldPos;
layout(location = 6) out vec3 _entryPointOutput_worldNormal;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main_inner()
{
    uint _399 = _111.flags.x + uint((gl_InstanceID + SPIRV_Cross_BaseInstance));
    uint _416 = Quads_1._data[_399].material & 3u;
    vec3 _382 = vec3(0.0, 0.0, 1.0);
    vec2 _383 = i_corner.xy;
    vec3 _678;
    vec3 _681;
    if (_416 == 3u)
    {
        uint _576 = floatBitsToUint(Quads_1._data[_399].temp);
        vec2 _570 = ((vec2(float(_576 & 16383u), float((_576 >> uint(14)) & 16383u)) * vec2(6.10388815402984619140625e-05)) * 2.0) - vec2(1.0);
        vec3 _571 = vec3(_570.x, _570.y, (1.0 - abs(_570.x)) - abs(_570.y));
        if (_571.z < 0.0)
        {
            float _608 = _571.x;
            float _612 = _571.y;
            vec3 _616 = _571;
            vec2 _622 = (vec2(1.0) - abs(_616.yx)) * vec2((_608 >= 0.0) ? 1.0 : (-1.0), (_612 >= 0.0) ? 1.0 : (-1.0));
            _571.x = _622.x;
            _571.y = _622.y;
        }
        vec3 _629 = normalize(_571);
        _382 = _629;
        bvec3 _430 = bvec3(abs(_382.y) < 0.9900000095367431640625);
        vec3 _435 = normalize(cross(vec3(_430.x ? vec3(0.0, 1.0, 0.0).x : vec3(1.0, 0.0, 0.0).x, _430.y ? vec3(0.0, 1.0, 0.0).y : vec3(1.0, 0.0, 0.0).y, _430.z ? vec3(0.0, 1.0, 0.0).z : vec3(1.0, 0.0, 0.0).z), _629));
        _681 = cross(_629, _435);
        _678 = _435;
    }
    else
    {
        vec3 _680;
        vec3 _683;
        if (_111.flags.y == 0u)
        {
            _382 = _186.view[2].xyz;
            _683 = _186.view[1].xyz;
            _680 = _186.view[0].xyz;
        }
        else
        {
            _683 = vec3(0.0, 1.0, 0.0);
            _680 = vec3(1.0, 0.0, 0.0);
        }
        if (_416 == 2u)
        {
            _383.x *= (1.0 + (float((Quads_1._data[_399].material >> uint(10)) & 255u) * 0.0274509824812412261962890625));
        }
        _681 = _683;
        _678 = _680;
    }
    float _474 = cos(Quads_1._data[_399].rot);
    float _477 = sin(Quads_1._data[_399].rot);
    vec3 _509 = Quads_1._data[_399].center + (((_678 * ((_383.x * _474) - (_383.y * _477))) + (_681 * ((_383.x * _477) + (_383.y * _474)))) * (Quads_1._data[_399].size * 0.5));
    gl_Position = vec4(_509, 1.0) * spvWorkaroundRowMajor(_186.viewProj);
    _entryPointOutput_uv = i_corner.xy;
    _entryPointOutput_col = vec4(float(Quads_1._data[_399].color & 255u), float((Quads_1._data[_399].color >> uint(8)) & 255u), float((Quads_1._data[_399].color >> uint(16)) & 255u), float((Quads_1._data[_399].color >> uint(24)) & 255u)) * vec4(0.0039215688593685626983642578125);
    _entryPointOutput_depth = -(vec4(Quads_1._data[_399].center, 1.0) * spvWorkaroundRowMajor(_186.view)).z;
    _entryPointOutput_mat = Quads_1._data[_399].material;
    _entryPointOutput_temp = Quads_1._data[_399].temp;
    _entryPointOutput_worldPos = _509;
    _entryPointOutput_worldNormal = _382;
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
