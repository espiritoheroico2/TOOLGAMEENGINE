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
    vec4 _2160;
    do
    {
        ivec2 _1122 = ivec2(gl_FragCoord.xy);
        ivec2 _1131 = min((_1122 * ivec2(2)), (ivec2(_170.Size) - ivec2(1)));
        vec4 _1143 = texelFetch(GBuf, ivec3(_1131, 0).xy, 0);
        float _1144 = _1143.w;
        if (_1144 <= 0.0)
        {
            _2160 = vec4(0.0);
            break;
        }
        if (((uint(texelFetch(GBuf, ivec3(_1131, 0).xy, 0).z + 0.5) >> 6u) & 1u) == 0u)
        {
            _2160 = vec4(0.0);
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
            _2160 = vec4(0.0);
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
            _2160 = vec4(0.0);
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
            _2160 = vec4(0.0);
            break;
        }
        uint _1344 = uint(min(float(clamp(_170.Steps, 1u, 64u)), ceil(_1331)));
        float _1854 = fract(52.98291778564453125 * fract(dot(vec2(_1122), vec2(0.067110560834407806396484375, 0.005837149918079376220703125))));
        uint _2098;
        float _2103;
        _2103 = 0.0;
        _2098 = 1u;
        float _1362;
        bool _2126;
        ivec2 _2137;
        float _2148;
        SPIRV_CROSS_LOOP
        for (;;)
        {
            if (_2098 <= _1344)
            {
                _1362 = clamp(((float(_2098) - 1.0) + _1854) / float(_1344), 0.0, 1.0);
                bool _2099;
                float _2100;
                float _2101;
                do
                {
                    vec2 _1865 = mix(_1810, _1847, vec2(_1362));
                    if (any(lessThan(_1865, vec2(0.0))) || any(greaterThanEqual(_1865, vec2(_170.Size))))
                    {
                        _2101 = 0.0;
                        _2100 = 0.0;
                        _2099 = false;
                        break;
                    }
                    _2101 = texelFetch(GBuf, ivec3(ivec2(_1865), 0).xy, 0).w;
                    _2100 = 1.0 / mix(_1780, _1817, _1362);
                    _2099 = true;
                    break;
                } while(false);
                if (!_2099)
                {
                    _2148 = 0.0;
                    _2137 = ivec2(0);
                    _2126 = false;
                    break;
                }
                if (_2101 <= 0.0)
                {
                    uint _1463 = _2098 + uint(1);
                    _2103 = _1362;
                    _2098 = _1463;
                    continue;
                }
                if ((_2100 > _2101) && (_2100 < ((_2101 + _170.Thickness) + (0.014999999664723873138427734375 * _2101))))
                {
                    float _1404 = 0.5 * (_2103 + _1362);
                    bool _2112;
                    float _2113;
                    float _2114;
                    do
                    {
                        vec2 _1910 = mix(_1810, _1847, vec2(_1404));
                        if (any(lessThan(_1910, vec2(0.0))) || any(greaterThanEqual(_1910, vec2(_170.Size))))
                        {
                            _2114 = 0.0;
                            _2113 = 0.0;
                            _2112 = false;
                            break;
                        }
                        _2114 = texelFetch(GBuf, ivec3(ivec2(_1910), 0).xy, 0).w;
                        _2113 = 1.0 / mix(_1780, _1817, _1404);
                        _2112 = true;
                        break;
                    } while(false);
                    float _2162;
                    float _2164;
                    if ((_2112 && (_2114 > 0.0)) && (_2113 > _2114))
                    {
                        _2164 = _2103;
                        _2162 = _1404;
                    }
                    else
                    {
                        _2164 = _1404;
                        _2162 = _1362;
                    }
                    float _2179 = 0.5 * (_2164 + _2162);
                    float _2208;
                    float _2209;
                    bool _2210;
                    do
                    {
                        vec2 _2182 = mix(_1810, _1847, vec2(_2179));
                        if (any(lessThan(_2182, vec2(0.0))) || any(greaterThanEqual(_2182, vec2(_170.Size))))
                        {
                            _2208 = 0.0;
                            _2209 = 0.0;
                            _2210 = false;
                            break;
                        }
                        _2208 = texelFetch(GBuf, ivec3(ivec2(_2182), 0).xy, 0).w;
                        _2209 = 1.0 / mix(_1780, _1817, _2179);
                        _2210 = true;
                        break;
                    } while(false);
                    float _2218;
                    float _2219;
                    if ((_2210 && (_2208 > 0.0)) && (_2209 > _2208))
                    {
                        _2218 = _2164;
                        _2219 = _2179;
                    }
                    else
                    {
                        _2218 = _2179;
                        _2219 = _2162;
                    }
                    float _2230 = 0.5 * (_2218 + _2219);
                    float _2259;
                    float _2260;
                    bool _2261;
                    do
                    {
                        vec2 _2233 = mix(_1810, _1847, vec2(_2230));
                        if (any(lessThan(_2233, vec2(0.0))) || any(greaterThanEqual(_2233, vec2(_170.Size))))
                        {
                            _2259 = 0.0;
                            _2260 = 0.0;
                            _2261 = false;
                            break;
                        }
                        _2259 = texelFetch(GBuf, ivec3(ivec2(_2233), 0).xy, 0).w;
                        _2260 = 1.0 / mix(_1780, _1817, _2230);
                        _2261 = true;
                        break;
                    } while(false);
                    float _2269;
                    float _2270;
                    if ((_2261 && (_2259 > 0.0)) && (_2260 > _2259))
                    {
                        _2269 = _2218;
                        _2270 = _2230;
                    }
                    else
                    {
                        _2269 = _2230;
                        _2270 = _2219;
                    }
                    float _2281 = 0.5 * (_2269 + _2270);
                    float _2310;
                    float _2311;
                    bool _2312;
                    do
                    {
                        vec2 _2284 = mix(_1810, _1847, vec2(_2281));
                        if (any(lessThan(_2284, vec2(0.0))) || any(greaterThanEqual(_2284, vec2(_170.Size))))
                        {
                            _2310 = 0.0;
                            _2311 = 0.0;
                            _2312 = false;
                            break;
                        }
                        _2310 = texelFetch(GBuf, ivec3(ivec2(_2284), 0).xy, 0).w;
                        _2311 = 1.0 / mix(_1780, _1817, _2281);
                        _2312 = true;
                        break;
                    } while(false);
                    float _2320;
                    float _2321;
                    if ((_2312 && (_2310 > 0.0)) && (_2311 > _2310))
                    {
                        _2320 = _2269;
                        _2321 = _2281;
                    }
                    else
                    {
                        _2320 = _2281;
                        _2321 = _2270;
                    }
                    float _2332 = 0.5 * (_2320 + _2321);
                    float _2361;
                    float _2362;
                    bool _2363;
                    do
                    {
                        vec2 _2335 = mix(_1810, _1847, vec2(_2332));
                        if (any(lessThan(_2335, vec2(0.0))) || any(greaterThanEqual(_2335, vec2(_170.Size))))
                        {
                            _2361 = 0.0;
                            _2362 = 0.0;
                            _2363 = false;
                            break;
                        }
                        _2361 = texelFetch(GBuf, ivec3(ivec2(_2335), 0).xy, 0).w;
                        _2362 = 1.0 / mix(_1780, _1817, _2332);
                        _2363 = true;
                        break;
                    } while(false);
                    float _2371;
                    float _2372;
                    if ((_2363 && (_2361 > 0.0)) && (_2362 > _2361))
                    {
                        _2371 = _2320;
                        _2372 = _2332;
                    }
                    else
                    {
                        _2371 = _2332;
                        _2372 = _2321;
                    }
                    float _2383 = 0.5 * (_2371 + _2372);
                    float _2412;
                    float _2413;
                    bool _2414;
                    do
                    {
                        vec2 _2386 = mix(_1810, _1847, vec2(_2383));
                        if (any(lessThan(_2386, vec2(0.0))) || any(greaterThanEqual(_2386, vec2(_170.Size))))
                        {
                            _2412 = 0.0;
                            _2413 = 0.0;
                            _2414 = false;
                            break;
                        }
                        _2412 = texelFetch(GBuf, ivec3(ivec2(_2386), 0).xy, 0).w;
                        _2413 = 1.0 / mix(_1780, _1817, _2383);
                        _2414 = true;
                        break;
                    } while(false);
                    float _2423;
                    if ((_2414 && (_2412 > 0.0)) && (_2413 > _2412))
                    {
                        _2423 = _2383;
                    }
                    else
                    {
                        _2423 = _2372;
                    }
                    bool _2106;
                    ivec2 _2107;
                    float _2108;
                    do
                    {
                        vec2 _1955 = mix(_1810, _1847, vec2(_2423));
                        if (any(lessThan(_1955, vec2(0.0))) || any(greaterThanEqual(_1955, vec2(_170.Size))))
                        {
                            _2108 = 0.0;
                            _2107 = ivec2(0);
                            _2106 = false;
                            break;
                        }
                        ivec2 _1974 = ivec2(_1955);
                        _2108 = texelFetch(GBuf, ivec3(_1974, 0).xy, 0).w;
                        _2107 = _1974;
                        _2106 = true;
                        break;
                    } while(false);
                    if (_2106 && (_2108 > 0.0))
                    {
                        vec2 _2008 = (texelFetch(GBuf, ivec3(_2107, 0).xy, 0).xy * 2.0) - vec2(1.0);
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
                        if ((dot(normalize(_2010), _1030) < 0.0) && (((uint(texelFetch(GBuf, ivec3(_2107, 0).xy, 0).z + 0.5) >> 6u) & 2u) != 0u))
                        {
                            _2148 = _2423;
                            _2137 = _2107;
                            _2126 = true;
                            break;
                        }
                    }
                }
                uint _1463 = _2098 + uint(1);
                _2103 = _1362;
                _2098 = _1463;
                continue;
            }
            else
            {
                _2148 = 0.0;
                _2137 = ivec2(0);
                _2126 = false;
                break;
            }
        }
        if (!_2126)
        {
            _2160 = vec4(0.0);
            break;
        }
        vec2 _1103 = (vec2(_2137) + vec2(0.5)) * _170.InvSize;
        float _2073 = clamp(min(min(_1103.x, 1.0 - _1103.x), min(_1103.y, 1.0 - _1103.y)) * 10.0, 0.0, 1.0);
        float _2084 = clamp((_2148 - 0.60000002384185791015625) * 2.5, 0.0, 1.0);
        vec3 _1508 = texelFetch(Src, ivec3(_2137, 0).xy, 0).xyz;
        vec3 _2159;
        if ((_1185 > 0.07999999821186065673828125) && (_170.Blur > 0.00999999977648258209228515625))
        {
            ivec2 _1520 = ivec2(_170.Size) - ivec2(1);
            _2159 = mix(_1508, ((((_1508 + texelFetch(Src, ivec3(clamp(_2137 + ivec2(-1, 0), ivec2(0), _1520), 0).xy, 0).xyz) + texelFetch(Src, ivec3(clamp(_2137 + ivec2(1, 0), ivec2(0), _1520), 0).xy, 0).xyz) + texelFetch(Src, ivec3(clamp(_2137 + ivec2(0, -1), ivec2(0), _1520), 0).xy, 0).xyz) + texelFetch(Src, ivec3(clamp(_2137 + ivec2(0, 1), ivec2(0), _1520), 0).xy, 0).xyz) * 0.20000000298023223876953125, vec3(clamp((_1185 - 0.07999999821186065673828125) * 2.5, 0.0, 1.0) * clamp(_170.Blur, 0.0, 1.0)));
        }
        else
        {
            _2159 = _1508;
        }
        float _1624 = (_1217 * ((_2073 * _2073) * (3.0 - (2.0 * _2073)))) * (1.0 - ((_2084 * _2084) * (3.0 - (2.0 * _2084))));
        _2160 = vec4(_2159 * _1624, _1624);
        break;
    } while(false);
    _entryPointOutput = _2160;
}

