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
} _197;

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
layout(location = 7) out vec2 _entryPointOutput_rotUv;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main_inner()
{
    uint _433 = _111.flags.x + uint((gl_InstanceID + SPIRV_Cross_BaseInstance));
    uint _456 = ((Quads_1._data[_433].material & 2147483648u) != 0u) ? (Quads_1._data[_433].material & 3u) : 0u;
    vec3 _415 = vec3(0.0, 0.0, 1.0);
    vec2 _416 = i_corner.xy;
    vec2 _417 = i_corner.xy;
    vec3 _741;
    vec3 _744;
    if (_456 == 3u)
    {
        uint _635 = floatBitsToUint(Quads_1._data[_433].temp);
        vec2 _629 = ((vec2(float(_635 & 16383u), float((_635 >> uint(14)) & 16383u)) * vec2(6.10388815402984619140625e-05)) * 2.0) - vec2(1.0);
        vec3 _630 = vec3(_629.x, _629.y, (1.0 - abs(_629.x)) - abs(_629.y));
        if (_630.z < 0.0)
        {
            float _667 = _630.x;
            float _671 = _630.y;
            vec3 _675 = _630;
            vec2 _681 = (vec2(1.0) - abs(_675.yx)) * vec2((_667 >= 0.0) ? 1.0 : (-1.0), (_671 >= 0.0) ? 1.0 : (-1.0));
            _630.x = _681.x;
            _630.y = _681.y;
        }
        vec3 _688 = normalize(_630);
        _415 = _688;
        bvec3 _471 = bvec3(abs(_415.y) < 0.9900000095367431640625);
        vec3 _476 = normalize(cross(vec3(_471.x ? vec3(0.0, 1.0, 0.0).x : vec3(1.0, 0.0, 0.0).x, _471.y ? vec3(0.0, 1.0, 0.0).y : vec3(1.0, 0.0, 0.0).y, _471.z ? vec3(0.0, 1.0, 0.0).z : vec3(1.0, 0.0, 0.0).z), _688));
        _744 = cross(_688, _476);
        _741 = _476;
    }
    else
    {
        vec3 _743;
        vec3 _746;
        if (_111.flags.y == 0u)
        {
            _415 = _197.view[2].xyz;
            _746 = _197.view[1].xyz;
            _743 = _197.view[0].xyz;
        }
        else
        {
            _746 = vec3(0.0, 1.0, 0.0);
            _743 = vec3(1.0, 0.0, 0.0);
        }
        if (_456 == 2u)
        {
            _417.x *= (1.0 + (float((Quads_1._data[_433].material >> uint(10)) & 255u) * 0.0274509824812412261962890625));
        }
        _744 = _746;
        _741 = _743;
    }
    float _515 = cos(Quads_1._data[_433].rot);
    float _518 = sin(Quads_1._data[_433].rot);
    vec3 _550 = Quads_1._data[_433].center + (((_741 * ((_417.x * _515) - (_417.y * _518))) + (_744 * ((_417.x * _518) + (_417.y * _515)))) * (Quads_1._data[_433].size * 0.5));
    gl_Position = vec4(_550, 1.0) * spvWorkaroundRowMajor(_197.viewProj);
    _entryPointOutput_uv = i_corner.xy;
    _entryPointOutput_col = vec4(float(Quads_1._data[_433].color & 255u), float((Quads_1._data[_433].color >> uint(8)) & 255u), float((Quads_1._data[_433].color >> uint(16)) & 255u), float((Quads_1._data[_433].color >> uint(24)) & 255u)) * vec4(0.0039215688593685626983642578125);
    _entryPointOutput_depth = -(vec4(Quads_1._data[_433].center, 1.0) * spvWorkaroundRowMajor(_197.view)).z;
    _entryPointOutput_mat = Quads_1._data[_433].material;
    _entryPointOutput_temp = Quads_1._data[_433].temp;
    _entryPointOutput_worldPos = _550;
    _entryPointOutput_worldNormal = _415;
    _entryPointOutput_rotUv = vec2((_416.x * _515) - (_416.y * _518), (_416.x * _518) + (_416.y * _515));
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
