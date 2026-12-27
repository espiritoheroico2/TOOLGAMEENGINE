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

float _2105;
ivec2 _2125;

layout(binding = 4, std140) uniform SsrCB
{
    float Proj00;
    float Proj11;
    vec2 InvSize;
    uvec2 Size;
    uint Steps;
    float MaxDist;
    float Thickness;
    float Strength;
    float RoughCutoff;
    float Blur;
} _170;

uniform sampler2D GBuf;
uniform sampler2D Src;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec4 _2200;
    do
    {
        ivec2 _1122 = ivec2(gl_FragCoord.xy);
        ivec2 _1131 = min((_1122 * ivec2(2)), (ivec2(_170.Size) - ivec2(1)));
        vec4 _1143 = texelFetch(GBuf, ivec3(_1131, 0).xy, 0);
        float _1144 = _1143.w;
        if (_1144 <= 0.0)
        {
            _2200 = vec4(0.0);
            break;
        }
        if (((uint(texelFetch(GBuf, ivec3(_1131, 0).xy, 0).z + 0.5) >> 6u) & 1u) == 0u)
        {
            _2200 = vec4(0.0);
            break;
        }
        vec2 _1654 = (((vec2(_1131) + vec2(0.5)) * _170.InvSize) * 2.0) - vec2(1.0);
        _1654.y = -_1654.y;
        vec3 _1687 = vec3((_1654.x * _1144) / _170.Proj00, (_1654.y * _1144) / _170.Proj11, -_1144);
        vec2 _1706 = (texelFetch(GBuf, ivec3(_1131, 0).xy, 0).xy * 2.0) - vec2(1.0);
        vec2 _1688 = _1706;
        vec3 _1708 = vec3(_1706, (1.0 - abs(_1688.x)) - abs(_1688.y));
        if (_1708.z < 0.0)
        {
            vec3 _1727 = _1708;
            float _1733 = _1708.x;
            float _1737 = _1708.y;
            vec2 _1741 = (vec2(1.0) - abs(_1727.yx)) * vec2((_1733 >= 0.0) ? 1.0 : (-1.0), (_1737 >= 0.0) ? 1.0 : (-1.0));
            _1708.x = _1741.x;
            _1708.y = _1741.y;
        }
        vec3 _1748 = normalize(_1708);
        vec3 _1016 = _1748;
        vec3 _1162 = normalize(-_1687);
        uint _1181 = uint(texelFetch(GBuf, ivec3(_1131, 0).xy, 0).z + 0.5);
        float _1184 = float(_1181 & 15u);
        float _1185 = _1184 * 0.066666670143604278564453125;
        float _1192 = mix(0.039999999105930328369140625, 1.0, float((_1181 >> 4u) & 3u) * 0.3333333432674407958984375);
        float _1752 = clamp((_1185 - 0.1500000059604644775390625) / max(0.0500000007450580596923828125, _170.RoughCutoff - 0.1500000059604644775390625), 0.0, 1.0);
        float _1217 = ((_1192 + ((1.0 - _1192) * pow(clamp(1.0 - clamp(dot(_1748, _1162), 0.0, 1.0), 0.0, 1.0), 5.0))) * (1.0 - ((_1752 * _1752) * (3.0 - (2.0 * _1752))))) * _170.Strength;
        if (_1217 <= 9.9999997473787516355514526367188e-05)
        {
            _2200 = vec4(0.0);
            break;
        }
        vec3 _1225 = reflect(-_1162, _1748);
        vec3 _1030 = _1225;
        if (_1185 > 0.0199999995529651641845703125)
        {
            bvec3 _1245 = bvec3(abs(_1016.y) < 0.9900000095367431640625);
            vec3 _1249 = normalize(cross(vec3(_1245.x ? vec3(0.0, 1.0, 0.0).x : vec3(1.0, 0.0, 0.0).x, _1245.y ? vec3(0.0, 1.0, 0.0).y : vec3(1.0, 0.0, 0.0).y, _1245.z ? vec3(0.0, 1.0, 0.0).z : vec3(1.0, 0.0, 0.0).z), _1748));
            float _1256 = 6.283185482025146484375 * fract(52.98291778564453125 * fract(dot(vec2(_1122).yx + vec2(31.700000762939453125), vec2(0.067110560834407806396484375, 0.005837149918079376220703125))));
            vec3 _1276 = normalize(_1225 + ((((_1249 * cos(_1256)) + (cross(_1748, _1249) * sin(_1256))) * sqrt(fract(52.98291778564453125 * fract(dot(vec2(_1122) + vec2(0.5), vec2(0.067110560834407806396484375, 0.005837149918079376220703125)))))) * ((_1184 * _1184) * 0.00200000009499490261077880859375)));
            if (dot(_1276, _1748) > 0.0500000007450580596923828125)
            {
                _1030 = _1276;
            }
        }
        vec3 _1291 = _1687 + (_1748 * (0.014999999664723873138427734375 + (0.0040000001899898052215576171875 * _1144)));
        vec3 _1040 = _1291;
        float _2097;
        if (_1030.z > 0.0)
        {
            _2097 = min(_170.MaxDist, ((-0.1500000059604644775390625) - _1040.z) / _1030.z);
        }
        else
        {
            _2097 = _170.MaxDist;
        }
        if (_2097 <= 0.0)
        {
            _2200 = vec4(0.0);
            break;
        }
        vec3 _1045 = _1291;
        float _1780 = (-1.0) / _1045.z;
        vec2 _1774 = vec2(_1045.x * _170.Proj00, _1045.y * _170.Proj11) * _1780;
        vec2 _1810 = vec2(((_1774.x * 0.5) + 0.5) * float(_170.Size.x), (0.5 - (_1774.y * 0.5)) * float(_170.Size.y));
        vec3 _1049 = _1291 + (_1030 * _2097);
        float _1817 = (-1.0) / _1049.z;
        vec2 _1811 = vec2(_1049.x * _170.Proj00, _1049.y * _170.Proj11) * _1817;
        vec2 _1847 = vec2(((_1811.x * 0.5) + 0.5) * float(_170.Size.x), (0.5 - (_1811.y * 0.5)) * float(_170.Size.y));
        vec2 _1051 = _1847 - _1810;
        float _1331 = max(abs(_1051.x), abs(_1051.y));
        if (_1331 < 1.0)
        {
            _2200 = vec4(0.0);
            break;
        }
        uint _1344 = uint(min(float(clamp(_170.Steps, 1u, 64u)), ceil(_1331)));
        float _1854 = fract(52.98291778564453125 * fract(dot(vec2(_1122), vec2(0.067110560834407806396484375, 0.005837149918079376220703125))));
        uint _2098;
        float _2101;
        float _2108;
        float _2114;
        ivec2 _2121;
        float _2130;
        float _2142;
        float _2150;
        _2150 = _2105;
        _2142 = _2105;
        _2130 = _2105;
        _2121 = _2125;
        _2114 = 0.0;
        _2108 = _2105;
        _2101 = _2105;
        _2098 = 1u;
        float _1362;
        float _2100;
        float _2107;
        bool _2166;
        ivec2 _2177;
        float _2188;
        ivec2 _2220;
        float _2226;
        float _2234;
        float _2240;
        SPIRV_CROSS_LOOP
        for (;;)
        {
            if (_2098 <= _1344)
            {
                _1362 = clamp(((float(_2098) - 1.0) + _1854) / float(_1344), 0.0, 1.0);
                bool _2099;
                do
                {
                    vec2 _1865 = mix(_1810, _1847, vec2(_1362));
                    if (any(lessThan(_1865, vec2(0.0))) || any(greaterThanEqual(_1865, vec2(_170.Size))))
                    {
                        _2107 = _2108;
                        _2100 = _2101;
                        _2099 = false;
                        break;
                    }
                    _2107 = texelFetch(GBuf, ivec3(ivec2(_1865), 0).xy, 0).w;
                    _2100 = 1.0 / mix(_1780, _1817, _1362);
                    _2099 = true;
                    break;
                } while(false);
                if (!_2099)
                {
                    _2188 = 0.0;
                    _2177 = ivec2(0);
                    _2166 = false;
                    break;
                }
                if (_2107 <= 0.0)
                {
                    _2240 = _2150;
                    _2234 = _2142;
                    _2226 = _2130;
                    _2220 = _2121;
                    uint _1463 = _2098 + uint(1);
                    _2150 = _2240;
                    _2142 = _2234;
                    _2130 = _2226;
                    _2121 = _2220;
                    _2114 = _1362;
                    _2108 = _2107;
                    _2101 = _2100;
                    _2098 = _1463;
                    continue;
                }
                ivec2 _2221;
                float _2227;
                float _2235;
                float _2241;
                if ((_2100 > _2107) && (_2100 < ((_2107 + _170.Thickness) + (0.014999999664723873138427734375 * _2107))))
                {
                    float _1404 = 0.5 * (_2114 + _1362);
                    bool _2138;
                    float _2139;
                    float _2147;
                    do
                    {
                        vec2 _1910 = mix(_1810, _1847, vec2(_1404));
                        if (any(lessThan(_1910, vec2(0.0))) || any(greaterThanEqual(_1910, vec2(_170.Size))))
                        {
                            _2147 = _2150;
                            _2139 = _2142;
                            _2138 = false;
                            break;
                        }
                        _2147 = texelFetch(GBuf, ivec3(ivec2(_1910), 0).xy, 0).w;
                        _2139 = 1.0 / mix(_1780, _1817, _1404);
                        _2138 = true;
                        break;
                    } while(false);
                    float _2218;
                    float _2232;
                    if ((_2138 && (_2147 > 0.0)) && (_2139 > _2147))
                    {
                        _2232 = _2114;
                        _2218 = _1404;
                    }
                    else
                    {
                        _2232 = _1404;
                        _2218 = _1362;
                    }
                    float _2261 = 0.5 * (_2232 + _2218);
                    float _2290;
                    float _2291;
                    bool _2292;
                    do
                    {
                        vec2 _2264 = mix(_1810, _1847, vec2(_2261));
                        if (any(lessThan(_2264, vec2(0.0))) || any(greaterThanEqual(_2264, vec2(_170.Size))))
                        {
                            _2290 = _2147;
                            _2291 = _2139;
                            _2292 = false;
                            break;
                        }
                        _2290 = texelFetch(GBuf, ivec3(ivec2(_2264), 0).xy, 0).w;
                        _2291 = 1.0 / mix(_1780, _1817, _2261);
                        _2292 = true;
                        break;
                    } while(false);
                    float _2300;
                    float _2301;
                    if ((_2292 && (_2290 > 0.0)) && (_2291 > _2290))
                    {
                        _2300 = _2232;
                        _2301 = _2261;
                    }
                    else
                    {
                        _2300 = _2261;
                        _2301 = _2218;
                    }
                    float _2314 = 0.5 * (_2300 + _2301);
                    float _2343;
                    float _2344;
                    bool _2345;
                    do
                    {
                        vec2 _2317 = mix(_1810, _1847, vec2(_2314));
                        if (any(lessThan(_2317, vec2(0.0))) || any(greaterThanEqual(_2317, vec2(_170.Size))))
                        {
                            _2343 = _2290;
                            _2344 = _2291;
                            _2345 = false;
                            break;
                        }
                        _2343 = texelFetch(GBuf, ivec3(ivec2(_2317), 0).xy, 0).w;
                        _2344 = 1.0 / mix(_1780, _1817, _2314);
                        _2345 = true;
                        break;
                    } while(false);
                    float _2353;
                    float _2354;
                    if ((_2345 && (_2343 > 0.0)) && (_2344 > _2343))
                    {
                        _2353 = _2300;
                        _2354 = _2314;
                    }
                    else
                    {
                        _2353 = _2314;
                        _2354 = _2301;
                    }
                    float _2367 = 0.5 * (_2353 + _2354);
                    float _2396;
                    float _2397;
                    bool _2398;
                    do
                    {
                        vec2 _2370 = mix(_1810, _1847, vec2(_2367));
                        if (any(lessThan(_2370, vec2(0.0))) || any(greaterThanEqual(_2370, vec2(_170.Size))))
                        {
                            _2396 = _2343;
                            _2397 = _2344;
                            _2398 = false;
                            break;
                        }
                        _2396 = texelFetch(GBuf, ivec3(ivec2(_2370), 0).xy, 0).w;
                        _2397 = 1.0 / mix(_1780, _1817, _2367);
                        _2398 = true;
                        break;
                    } while(false);
                    float _2406;
                    float _2407;
                    if ((_2398 && (_2396 > 0.0)) && (_2397 > _2396))
                    {
                        _2406 = _2353;
                        _2407 = _2367;
                    }
                    else
                    {
                        _2406 = _2367;
                        _2407 = _2354;
                    }
                    float _2420 = 0.5 * (_2406 + _2407);
                    float _2449;
                    float _2450;
                    bool _2451;
                    do
                    {
                        vec2 _2423 = mix(_1810, _1847, vec2(_2420));
                        if (any(lessThan(_2423, vec2(0.0))) || any(greaterThanEqual(_2423, vec2(_170.Size))))
                        {
                            _2449 = _2396;
                            _2450 = _2397;
                            _2451 = false;
                            break;
                        }
                        _2449 = texelFetch(GBuf, ivec3(ivec2(_2423), 0).xy, 0).w;
                        _2450 = 1.0 / mix(_1780, _1817, _2420);
                        _2451 = true;
                        break;
                    } while(false);
                    float _2459;
                    float _2460;
                    if ((_2451 && (_2449 > 0.0)) && (_2450 > _2449))
                    {
                        _2459 = _2406;
                        _2460 = _2420;
                    }
                    else
                    {
                        _2459 = _2420;
                        _2460 = _2407;
                    }
                    float _2473 = 0.5 * (_2459 + _2460);
                    float _2502;
                    float _2503;
                    bool _2504;
                    do
                    {
                        vec2 _2476 = mix(_1810, _1847, vec2(_2473));
                        if (any(lessThan(_2476, vec2(0.0))) || any(greaterThanEqual(_2476, vec2(_170.Size))))
                        {
                            _2502 = _2449;
                            _2503 = _2450;
                            _2504 = false;
                            break;
                        }
                        _2502 = texelFetch(GBuf, ivec3(ivec2(_2476), 0).xy, 0).w;
                        _2503 = 1.0 / mix(_1780, _1817, _2473);
                        _2504 = true;
                        break;
                    } while(false);
                    float _2513;
                    if ((_2504 && (_2502 > 0.0)) && (_2503 > _2502))
                    {
                        _2513 = _2473;
                    }
                    else
                    {
                        _2513 = _2460;
                    }
                    bool _2117;
                    ivec2 _2118;
                    float _2127;
                    do
                    {
                        vec2 _1955 = mix(_1810, _1847, vec2(_2513));
                        if (any(lessThan(_1955, vec2(0.0))) || any(greaterThanEqual(_1955, vec2(_170.Size))))
                        {
                            _2127 = _2130;
                            _2118 = _2121;
                            _2117 = false;
                            break;
                        }
                        ivec2 _1974 = ivec2(_1955);
                        _2127 = texelFetch(GBuf, ivec3(_1974, 0).xy, 0).w;
                        _2118 = _1974;
                        _2117 = true;
                        break;
                    } while(false);
                    if (_2117 && (_2127 > 0.0))
                    {
                        vec2 _2008 = (texelFetch(GBuf, ivec3(_2118, 0).xy, 0).xy * 2.0) - vec2(1.0);
                        vec2 _1990 = _2008;
                        vec3 _2010 = vec3(_2008, (1.0 - abs(_1990.x)) - abs(_1990.y));
                        if (_2010.z < 0.0)
                        {
                            vec3 _2029 = _2010;
                            float _2035 = _2010.x;
                            float _2039 = _2010.y;
                            vec2 _2043 = (vec2(1.0) - abs(_2029.yx)) * vec2((_2035 >= 0.0) ? 1.0 : (-1.0), (_2039 >= 0.0) ? 1.0 : (-1.0));
                            _2010.x = _2043.x;
                            _2010.y = _2043.y;
                        }
                        if ((dot(normalize(_2010), _1030) < 0.0) && (((uint(texelFetch(GBuf, ivec3(_2118, 0).xy, 0).z + 0.5) >> 6u) & 2u) != 0u))
                        {
                            _2188 = _2513;
                            _2177 = _2118;
                            _2166 = true;
                            break;
                        }
                    }
                    _2241 = _2502;
                    _2235 = _2503;
                    _2227 = _2127;
                    _2221 = _2118;
                }
                else
                {
                    _2241 = _2150;
                    _2235 = _2142;
                    _2227 = _2130;
                    _2221 = _2121;
                }
                _2240 = _2241;
                _2234 = _2235;
                _2226 = _2227;
                _2220 = _2221;
                uint _1463 = _2098 + uint(1);
                _2150 = _2240;
                _2142 = _2234;
                _2130 = _2226;
                _2121 = _2220;
                _2114 = _1362;
                _2108 = _2107;
                _2101 = _2100;
                _2098 = _1463;
                continue;
            }
            else
            {
                _2188 = 0.0;
                _2177 = ivec2(0);
                _2166 = false;
                break;
            }
        }
        if (!_2166)
        {
            _2200 = vec4(0.0);
            break;
        }
        vec2 _1103 = (vec2(_2177) + vec2(0.5)) * _170.InvSize;
        float _2073 = clamp(min(min(_1103.x, 1.0 - _1103.x), min(_1103.y, 1.0 - _1103.y)) * 10.0, 0.0, 1.0);
        float _2084 = clamp((_2188 - 0.60000002384185791015625) * 2.5, 0.0, 1.0);
        vec3 _1508 = texelFetch(Src, ivec3(_2177, 0).xy, 0).xyz;
        vec3 _2199;
        if ((_1185 > 0.07999999821186065673828125) && (_170.Blur > 0.00999999977648258209228515625))
        {
            ivec2 _1520 = ivec2(_170.Size) - ivec2(1);
            _2199 = mix(_1508, ((((_1508 + texelFetch(Src, ivec3(clamp(_2177 + ivec2(-1, 0), ivec2(0), _1520), 0).xy, 0).xyz) + texelFetch(Src, ivec3(clamp(_2177 + ivec2(1, 0), ivec2(0), _1520), 0).xy, 0).xyz) + texelFetch(Src, ivec3(clamp(_2177 + ivec2(0, -1), ivec2(0), _1520), 0).xy, 0).xyz) + texelFetch(Src, ivec3(clamp(_2177 + ivec2(0, 1), ivec2(0), _1520), 0).xy, 0).xyz) * 0.20000000298023223876953125, vec3(clamp((_1185 - 0.07999999821186065673828125) * 2.5, 0.0, 1.0) * clamp(_170.Blur, 0.0, 1.0)));
        }
        else
        {
            _2199 = _1508;
        }
        float _1624 = (_1217 * ((_2073 * _2073) * (3.0 - (2.0 * _2073)))) * (1.0 - ((_2084 * _2084) * (3.0 - (2.0 * _2084))));
        _2200 = vec4(_2199 * _1624, _1624);
        break;
    } while(false);
    _entryPointOutput = _2200;
}

