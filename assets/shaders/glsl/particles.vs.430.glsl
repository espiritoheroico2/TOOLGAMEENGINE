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
} _247;

layout(binding = 4, std140) uniform FrameBuffer
{
    layout(row_major) mat4 viewProj;
    layout(row_major) mat4 view;
    vec3 camPos;
    float pad0;
} _255;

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
    vec2 _1384;
    vec3 _1385;
    vec3 _1386;
    float _1387;
    uint _1388;
    float _1389;
    vec4 _1390;
    vec2 _1391;
    vec4 _1392;
    do
    {
        uint _715 = _247.flags.x + uint((gl_InstanceID + SPIRV_Cross_BaseInstance));
        if ((Quads_1._data[_715].material >> uint(31)) != 0u)
        {
            uint _739 = _247.flags.x + uint((gl_InstanceID + SPIRV_Cross_BaseInstance));
            vec2 _692 = i_corner.xy;
            bool _943 = Quads_1._data[_739].temp > 0.5;
            uint _948 = _943 ? (_739 + 1u) : _739;
            bool _951 = _692.x > 0.0;
            uint _955 = _951 ? _948 : _739;
            vec3 _976 = Quads_1._data[_948].center - Quads_1._data[_739].center;
            vec3 _1166 = _976 / vec3(max(length(_976), 9.9999999747524270787835121154785e-07));
            vec3 _1380;
            if (_951)
            {
                vec3 _1381;
                if (_943 && (Quads_1._data[_948].temp > 0.5))
                {
                    vec3 _993 = Quads_1._data[_948 + 1u].center - Quads_1._data[_955].center;
                    _1381 = _1166 + (_993 / vec3(max(length(_993), 9.9999999747524270787835121154785e-07)));
                }
                else
                {
                    _1381 = _1166;
                }
                _1380 = _1381;
            }
            else
            {
                vec3 _1382;
                if (_739 > 0u)
                {
                    uint _1003 = _739 - 1u;
                    vec3 _1383;
                    if (((Quads_1._data[_1003].material >> uint(31)) != 0u) && (Quads_1._data[_1003].temp > 0.5))
                    {
                        vec3 _1031 = Quads_1._data[_955].center - Quads_1._data[_1003].center;
                        _1383 = _1166 + (_1031 / vec3(max(length(_1031), 9.9999999747524270787835121154785e-07)));
                    }
                    else
                    {
                        _1383 = _1166;
                    }
                    _1382 = _1383;
                }
                else
                {
                    _1382 = _1166;
                }
                _1380 = _1382;
            }
            vec3 _1045 = _255.camPos - Quads_1._data[_955].center;
            bvec3 _1046 = bvec3(_247.flags.y == 0u);
            vec3 _1047 = vec3(_1046.x ? _1045.x : vec3(0.0, 0.0, 1.0).x, _1046.y ? _1045.y : vec3(0.0, 0.0, 1.0).y, _1046.z ? _1045.z : vec3(0.0, 0.0, 1.0).z);
            vec3 _1050 = cross(_1380, _1047);
            float _1052 = length(_1050);
            vec3 _1058 = _1050 / vec3(_1052);
            bvec3 _1062 = bvec3(_1052 > 9.9999999747524270787835121154785e-07);
            float _1075 = max(Quads_1._data[_955].size, max((_247.flags.y == 0u) ? (length(_1047) * 0.00150000001303851604461669921875) : 0.0, 9.9999997473787516355514526367188e-06));
            vec3 _1085 = Quads_1._data[_955].center + (vec3(_1062.x ? _1058.x : _255.view[0].xyz.x, _1062.y ? _1058.y : _255.view[0].xyz.y, _1062.z ? _1058.z : _255.view[0].xyz.z) * ((_692.y * _1075) * 0.5));
            vec4 _1266 = vec4(float(Quads_1._data[_955].color & 255u), float((Quads_1._data[_955].color >> uint(8)) & 255u), float((Quads_1._data[_955].color >> uint(16)) & 255u), float((Quads_1._data[_955].color >> uint(24)) & 255u)) * vec4(0.0039215688593685626983642578125);
            _1266.w *= clamp(Quads_1._data[_955].size / _1075, 0.0, 1.0);
            _1392 = vec4(_1085, 1.0) * spvWorkaroundRowMajor(_255.viewProj);
            _1391 = vec2(0.0, _692.y);
            _1390 = _1266;
            _1389 = -(vec4(Quads_1._data[_955].center, 1.0) * spvWorkaroundRowMajor(_255.view)).z;
            _1388 = Quads_1._data[_955].material;
            _1387 = 0.0;
            _1386 = _1085;
            _1385 = _1047 / vec3(max(length(_1047), 9.9999999747524270787835121154785e-07));
            _1384 = vec2(Quads_1._data[_955].rot, _692.y);
            break;
        }
        uint _747 = Quads_1._data[_715].material & 3u;
        vec3 _696 = vec3(0.0, 0.0, 1.0);
        vec2 _697 = i_corner.xy;
        vec2 _698 = i_corner.xy;
        vec3 _1374;
        vec3 _1377;
        if (_747 == 3u)
        {
            uint _1198 = floatBitsToUint(Quads_1._data[_715].temp);
            vec2 _1192 = ((vec2(float(_1198 & 16383u), float((_1198 >> uint(14)) & 16383u)) * vec2(6.10388815402984619140625e-05)) * 2.0) - vec2(1.0);
            vec3 _1193 = vec3(_1192.x, _1192.y, (1.0 - abs(_1192.x)) - abs(_1192.y));
            if (_1193.z < 0.0)
            {
                float _1230 = _1193.x;
                float _1234 = _1193.y;
                vec3 _1238 = _1193;
                vec2 _1244 = (vec2(1.0) - abs(_1238.yx)) * vec2((_1230 >= 0.0) ? 1.0 : (-1.0), (_1234 >= 0.0) ? 1.0 : (-1.0));
                _1193.x = _1244.x;
                _1193.y = _1244.y;
            }
            vec3 _1251 = normalize(_1193);
            _696 = _1251;
            bvec3 _762 = bvec3(abs(_696.y) < 0.9900000095367431640625);
            vec3 _767 = normalize(cross(vec3(_762.x ? vec3(0.0, 1.0, 0.0).x : vec3(1.0, 0.0, 0.0).x, _762.y ? vec3(0.0, 1.0, 0.0).y : vec3(1.0, 0.0, 0.0).y, _762.z ? vec3(0.0, 1.0, 0.0).z : vec3(1.0, 0.0, 0.0).z), _1251));
            _1377 = cross(_1251, _767);
            _1374 = _767;
        }
        else
        {
            vec3 _1376;
            vec3 _1379;
            if (_247.flags.y == 0u)
            {
                _696 = _255.view[2].xyz;
                _1379 = _255.view[1].xyz;
                _1376 = _255.view[0].xyz;
            }
            else
            {
                _1379 = vec3(0.0, 1.0, 0.0);
                _1376 = vec3(1.0, 0.0, 0.0);
            }
            if (_747 == 2u)
            {
                _698.x *= (1.0 + (float((Quads_1._data[_715].material >> uint(10)) & 255u) * 0.0274509824812412261962890625));
            }
            _1377 = _1379;
            _1374 = _1376;
        }
        float _806 = cos(Quads_1._data[_715].rot);
        float _809 = sin(Quads_1._data[_715].rot);
        vec3 _841 = Quads_1._data[_715].center + (((_1374 * ((_698.x * _806) - (_698.y * _809))) + (_1377 * ((_698.x * _809) + (_698.y * _806)))) * (Quads_1._data[_715].size * 0.5));
        _1392 = vec4(_841, 1.0) * spvWorkaroundRowMajor(_255.viewProj);
        _1391 = i_corner.xy;
        _1390 = vec4(float(Quads_1._data[_715].color & 255u), float((Quads_1._data[_715].color >> uint(8)) & 255u), float((Quads_1._data[_715].color >> uint(16)) & 255u), float((Quads_1._data[_715].color >> uint(24)) & 255u)) * vec4(0.0039215688593685626983642578125);
        _1389 = -(vec4(Quads_1._data[_715].center, 1.0) * spvWorkaroundRowMajor(_255.view)).z;
        _1388 = Quads_1._data[_715].material;
        _1387 = Quads_1._data[_715].temp;
        _1386 = _841;
        _1385 = _696;
        _1384 = vec2((_697.x * _806) - (_697.y * _809), (_697.x * _809) + (_697.y * _806));
        break;
    } while(false);
    gl_Position = _1392;
    _entryPointOutput_uv = _1391;
    _entryPointOutput_col = _1390;
    _entryPointOutput_depth = _1389;
    _entryPointOutput_mat = _1388;
    _entryPointOutput_temp = _1387;
    _entryPointOutput_worldPos = _1386;
    _entryPointOutput_worldNormal = _1385;
    _entryPointOutput_rotUv = _1384;
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
