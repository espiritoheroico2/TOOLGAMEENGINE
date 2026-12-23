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
} _188;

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
    uint _423 = _111.flags.x + uint((gl_InstanceID + SPIRV_Cross_BaseInstance));
    uint _440 = Quads_1._data[_423].material & 3u;
    vec3 _405 = vec3(0.0, 0.0, 1.0);
    vec2 _406 = i_corner.xy;
    vec2 _407 = i_corner.xy;
    vec3 _725;
    vec3 _728;
    if (_440 == 3u)
    {
        uint _619 = floatBitsToUint(Quads_1._data[_423].temp);
        vec2 _613 = ((vec2(float(_619 & 16383u), float((_619 >> uint(14)) & 16383u)) * vec2(6.10388815402984619140625e-05)) * 2.0) - vec2(1.0);
        vec3 _614 = vec3(_613.x, _613.y, (1.0 - abs(_613.x)) - abs(_613.y));
        if (_614.z < 0.0)
        {
            float _651 = _614.x;
            float _655 = _614.y;
            vec3 _659 = _614;
            vec2 _665 = (vec2(1.0) - abs(_659.yx)) * vec2((_651 >= 0.0) ? 1.0 : (-1.0), (_655 >= 0.0) ? 1.0 : (-1.0));
            _614.x = _665.x;
            _614.y = _665.y;
        }
        vec3 _672 = normalize(_614);
        _405 = _672;
        bvec3 _455 = bvec3(abs(_405.y) < 0.9900000095367431640625);
        vec3 _460 = normalize(cross(vec3(_455.x ? vec3(0.0, 1.0, 0.0).x : vec3(1.0, 0.0, 0.0).x, _455.y ? vec3(0.0, 1.0, 0.0).y : vec3(1.0, 0.0, 0.0).y, _455.z ? vec3(0.0, 1.0, 0.0).z : vec3(1.0, 0.0, 0.0).z), _672));
        _728 = cross(_672, _460);
        _725 = _460;
    }
    else
    {
        vec3 _727;
        vec3 _730;
        if (_111.flags.y == 0u)
        {
            _405 = _188.view[2].xyz;
            _730 = _188.view[1].xyz;
            _727 = _188.view[0].xyz;
        }
        else
        {
            _730 = vec3(0.0, 1.0, 0.0);
            _727 = vec3(1.0, 0.0, 0.0);
        }
        if (_440 == 2u)
        {
            _407.x *= (1.0 + (float((Quads_1._data[_423].material >> uint(10)) & 255u) * 0.0274509824812412261962890625));
        }
        _728 = _730;
        _725 = _727;
    }
    float _499 = cos(Quads_1._data[_423].rot);
    float _502 = sin(Quads_1._data[_423].rot);
    vec3 _534 = Quads_1._data[_423].center + (((_725 * ((_407.x * _499) - (_407.y * _502))) + (_728 * ((_407.x * _502) + (_407.y * _499)))) * (Quads_1._data[_423].size * 0.5));
    gl_Position = vec4(_534, 1.0) * spvWorkaroundRowMajor(_188.viewProj);
    _entryPointOutput_uv = i_corner.xy;
    _entryPointOutput_col = vec4(float(Quads_1._data[_423].color & 255u), float((Quads_1._data[_423].color >> uint(8)) & 255u), float((Quads_1._data[_423].color >> uint(16)) & 255u), float((Quads_1._data[_423].color >> uint(24)) & 255u)) * vec4(0.0039215688593685626983642578125);
    _entryPointOutput_depth = -(vec4(Quads_1._data[_423].center, 1.0) * spvWorkaroundRowMajor(_188.view)).z;
    _entryPointOutput_mat = Quads_1._data[_423].material;
    _entryPointOutput_temp = Quads_1._data[_423].temp;
    _entryPointOutput_worldPos = _534;
    _entryPointOutput_worldNormal = _405;
    _entryPointOutput_rotUv = vec2((_406.x * _499) - (_406.y * _502), (_406.x * _502) + (_406.y * _499));
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
