#version 430
#if defined(GL_EXT_control_flow_attributes)
#extension GL_EXT_control_flow_attributes : require
#define SPIRV_CROSS_FLATTEN [[flatten]]
#define SPIRV_CROSS_BRANCH [[dont_flatten]]
#define SPIRV_CROSS_UNROLL [[unroll]]
#define SPIRV_CROSS_LOOP [[dont_unroll]]
#else
#define SPIRV_CROSS_FLATTEN
#define SPIRV_CROSS_BRANCH
#define SPIRV_CROSS_UNROLL
#define SPIRV_CROSS_LOOP
#endif

layout(binding = 4, std140) uniform GtaoCB
{
    float Proj00;
    float Proj11;
    vec2 InvSize;
    uvec2 Size;
    uvec2 HalfSize;
    float Radius;
    float Bias;
    float BiasPerMeter;
    float Power;
    float FadeStart;
    float FadeEnd;
    float BlurDepthRel;
    float Falloff;
    uint Slices;
    uint Steps;
    vec2 MinMaxRadiusPx;
    vec4 DenoisePad;
} _75;

uniform sampler2D GBuf;

layout(location = 0) out float _entryPointOutput;

void main()
{
    float _1547;
    do
    {
        ivec2 _811 = ivec2(gl_FragCoord.xy);
        ivec2 _1081 = clamp(_811 * ivec2(2), ivec2(0), ivec2(_75.Size) - ivec2(1));
        vec4 _1095 = texelFetch(GBuf, ivec3(_1081, 0).xy, 0);
        float _1096 = _1095.w;
        if (_1096 <= 0.0)
        {
            _1547 = 1.0;
            break;
        }
        vec2 _1097 = (((vec2(_1081) + vec2(0.5)) * _75.InvSize) * 2.0) - vec2(1.0);
        _1097.y = -_1097.y;
        vec3 _1130 = vec3((_1097.x * _1096) / _75.Proj00, (_1097.y * _1096) / _75.Proj11, -_1096);
        vec2 _1149 = (texelFetch(GBuf, ivec3(_1081, 0).xy, 0).xy * 2.0) - vec2(1.0);
        vec2 _1131 = _1149;
        vec3 _1151 = vec3(_1149, (1.0 - abs(_1131.x)) - abs(_1131.y));
        if (_1151.z < 0.0)
        {
            vec3 _1170 = _1151;
            float _1176 = _1151.x;
            float _1180 = _1151.y;
            vec2 _1184 = (vec2(1.0) - abs(_1170.yx)) * vec2((_1176 >= 0.0) ? 1.0 : (-1.0), (_1180 >= 0.0) ? 1.0 : (-1.0));
            _1151.x = _1184.x;
            _1151.y = _1184.y;
        }
        vec3 _1191 = normalize(_1151);
        vec3 _827 = normalize(-_1130);
        float _834 = _75.Bias + (_75.BiasPerMeter * _1096);
        float _851 = clamp((((_75.Radius * _75.Proj11) * 0.5) * float(_75.Size.y)) / _1096, _75.MinMaxRadiusPx.x, _75.MinMaxRadiusPx.y);
        ivec2 _759 = _811;
        uint _1203 = uint(_759.y);
        uint _1207 = (uint(_759.x) & 3u) ^ (_1203 & 3u);
        uint _1221 = ((((_1207 & 1u) << uint(3)) | ((_1203 & 1u) << uint(2))) | (_1207 & 2u)) | ((_1203 & 2u) >> uint(1));
        float _857 = (float(_1221) + 0.5) * 0.0625;
        float _864 = (float(((_1221 * 7u) + 5u) & 15u) + 0.5) * 0.0625;
        uint _867 = clamp(_75.Slices, 1u, 4u);
        uint _870 = clamp(_75.Steps, 2u, 6u);
        float _872 = float(_867);
        float _876 = 1.0 / float(_870);
        float _1532;
        float _1533;
        _1533 = 0.0;
        _1532 = 0.0;
        float _1024;
        float _1035;
        SPIRV_CROSS_LOOP
        for (uint _1531 = 0u; _1531 < _867; _1533 = _1035, _1532 = _1024, _1531++)
        {
            float _889 = 3.1415927410125732421875 * ((float(_1531) + _857) / _872);
            float _891 = cos(_889);
            float _893 = sin(_889);
            vec2 _900 = vec2(_891, -_893);
            vec3 _904 = normalize(cross(vec3(_891, _893, 0.0), _827));
            vec3 _914 = _1191 - (_904 * dot(_1191, _904));
            float _916 = length(_914);
            float _1534;
            if (_916 > 9.9999997473787516355514526367188e-06)
            {
                vec3 _923 = _914 / vec3(_916);
                _1534 = atan(dot(_923, cross(_827, _904)), dot(_923, _827));
            }
            else
            {
                _1534 = 0.0;
            }
            vec2 _938 = vec2(cos(_1534 - 1.57079637050628662109375), cos(_1534 + 1.57079637050628662109375));
            vec2 _780 = _938;
            vec2 _781 = _938;
            SPIRV_CROSS_LOOP
            for (uint _1535 = 0u; _1535 < _870; _1535++)
            {
                float _951 = (float(_1535) + _864) * _876;
                ivec2 _965 = ivec2(roundEven(_900 * max((_951 * _951) * _851, float(_1535 + 1u))));
                ivec2 _970 = _1081 - _965;
                float _1543;
                do
                {
                    if (any(lessThan(_970, ivec2(0))) || any(greaterThanEqual(_970, ivec2(_75.Size))))
                    {
                        _1543 = _780.x;
                        break;
                    }
                    vec4 _1320 = texelFetch(GBuf, ivec3(_970, 0).xy, 0);
                    float _1321 = _1320.w;
                    if (_1321 <= 0.0)
                    {
                        _1543 = _780.x;
                        break;
                    }
                    vec2 _1322 = (((vec2(_970) + vec2(0.5)) * _75.InvSize) * 2.0) - vec2(1.0);
                    _1322.y = -_1322.y;
                    vec3 _1260 = vec3((_1322.x * _1321) / _75.Proj00, (_1322.y * _1321) / _75.Proj11, -_1321) - _1130;
                    float _1262 = length(_1260);
                    if (_1262 <= 9.9999997473787516355514526367188e-05)
                    {
                        _1543 = _780.x;
                        break;
                    }
                    float _1272 = dot(_1260, _1191) - _834;
                    if (_1272 <= 0.0)
                    {
                        _1543 = _780.x;
                        break;
                    }
                    _1543 = mix(_780.x, dot(_1260, _827) / _1262, clamp((_75.Radius - _1262) / max(_75.Falloff * _75.Radius, 9.9999997473787516355514526367188e-05), 0.0, 1.0) * clamp(_1272 / (0.100000001490116119384765625 * _1262), 0.0, 1.0));
                    break;
                } while(false);
                _781.x = max(_781.x, _1543);
                ivec2 _984 = _1081 + _965;
                float _1544;
                do
                {
                    if (any(lessThan(_984, ivec2(0))) || any(greaterThanEqual(_984, ivec2(_75.Size))))
                    {
                        _1544 = _780.y;
                        break;
                    }
                    vec4 _1454 = texelFetch(GBuf, ivec3(_984, 0).xy, 0);
                    float _1455 = _1454.w;
                    if (_1455 <= 0.0)
                    {
                        _1544 = _780.y;
                        break;
                    }
                    vec2 _1456 = (((vec2(_984) + vec2(0.5)) * _75.InvSize) * 2.0) - vec2(1.0);
                    _1456.y = -_1456.y;
                    vec3 _1394 = vec3((_1456.x * _1455) / _75.Proj00, (_1456.y * _1455) / _75.Proj11, -_1455) - _1130;
                    float _1396 = length(_1394);
                    if (_1396 <= 9.9999997473787516355514526367188e-05)
                    {
                        _1544 = _780.y;
                        break;
                    }
                    float _1406 = dot(_1394, _1191) - _834;
                    if (_1406 <= 0.0)
                    {
                        _1544 = _780.y;
                        break;
                    }
                    _1544 = mix(_780.y, dot(_1394, _827) / _1396, clamp((_75.Radius - _1396) / max(_75.Falloff * _75.Radius, 9.9999997473787516355514526367188e-05), 0.0, 1.0) * clamp(_1406 / (0.100000001490116119384765625 * _1396), 0.0, 1.0));
                    break;
                } while(false);
                _781.y = max(_781.y, _1544);
            }
            vec2 _798 = acos(clamp(_781, vec2(-1.0), vec2(1.0)));
            _798.x = _1534 + max((-_798.x) - _1534, -1.57079637050628662109375);
            _798.y = _1534 + min(_798.y - _1534, 1.57079637050628662109375);
            vec2 _1490 = (vec2(cos(_1534)) + ((_798 * 2.0) * sin(_1534))) - cos((_798 * 2.0) - vec2(_1534));
            _1024 = _1532 + (_916 * ((_1490.x + _1490.y) * 0.25));
            _1035 = _1533 + (_916 * (cos(_1534) + (_1534 * sin(_1534))));
        }
        float _1044 = clamp(_1532 / max(_1533, 9.9999997473787516355514526367188e-05), 0.0, 1.0);
        float _1518 = clamp((_1096 - _75.FadeStart) / max(_75.FadeEnd - _75.FadeStart, 0.001000000047497451305389404296875), 0.0, 1.0);
        _1547 = mix((_75.Power == 1.0) ? _1044 : pow(_1044, _75.Power), 1.0, (_1518 * _1518) * (3.0 - (2.0 * _1518)));
        break;
    } while(false);
    _entryPointOutput = _1547;
}

