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

float _2103;
ivec2 _2123;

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
    vec4 _2198;
    do
    {
        ivec2 _1121 = ivec2(gl_FragCoord.xy);
        ivec2 _1130 = min((_1121 * ivec2(2)), (ivec2(_170.Size) - ivec2(1)));
        vec4 _1142 = texelFetch(GBuf, ivec3(_1130, 0).xy, 0);
        float _1143 = _1142.w;
        if (_1143 <= 0.0)
        {
            _2198 = vec4(0.0);
            break;
        }
        if (((uint(texelFetch(GBuf, ivec3(_1130, 0).xy, 0).z + 0.5) >> 6u) & 1u) == 0u)
        {
            _2198 = vec4(0.0);
            break;
        }
        vec2 _1652 = (((vec2(_1130) + vec2(0.5)) * _170.InvSize) * 2.0) - vec2(1.0);
        _1652.y = -_1652.y;
        vec3 _1685 = vec3((_1652.x * _1143) / _170.Proj00, (_1652.y * _1143) / _170.Proj11, -_1143);
        vec2 _1704 = (texelFetch(GBuf, ivec3(_1130, 0).xy, 0).xy * 2.0) - vec2(1.0);
        vec2 _1686 = _1704;
        vec3 _1706 = vec3(_1704, (1.0 - abs(_1686.x)) - abs(_1686.y));
        if (_1706.z < 0.0)
        {
            vec3 _1725 = _1706;
            float _1731 = _1706.x;
            float _1735 = _1706.y;
            vec2 _1739 = (vec2(1.0) - abs(_1725.yx)) * vec2((_1731 >= 0.0) ? 1.0 : (-1.0), (_1735 >= 0.0) ? 1.0 : (-1.0));
            _1706.x = _1739.x;
            _1706.y = _1739.y;
        }
        vec3 _1746 = normalize(_1706);
        vec3 _1015 = _1746;
        vec3 _1161 = normalize(-_1685);
        uint _1180 = uint(texelFetch(GBuf, ivec3(_1130, 0).xy, 0).z + 0.5);
        float _1183 = float(_1180 & 15u);
        float _1184 = _1183 * 0.066666670143604278564453125;
        float _1191 = mix(0.039999999105930328369140625, 1.0, float((_1180 >> 4u) & 3u) * 0.3333333432674407958984375);
        float _1750 = clamp((_1184 - 0.1500000059604644775390625) / max(0.0500000007450580596923828125, _170.RoughCutoff - 0.1500000059604644775390625), 0.0, 1.0);
        float _1215 = ((_1191 + ((1.0 - _1191) * pow(1.0 - clamp(dot(_1746, _1161), 0.0, 1.0), 5.0))) * (1.0 - ((_1750 * _1750) * (3.0 - (2.0 * _1750))))) * _170.Strength;
        if (_1215 <= 9.9999997473787516355514526367188e-05)
        {
            _2198 = vec4(0.0);
            break;
        }
        vec3 _1223 = reflect(-_1161, _1746);
        vec3 _1029 = _1223;
        if (_1184 > 0.0199999995529651641845703125)
        {
            bvec3 _1243 = bvec3(abs(_1015.y) < 0.9900000095367431640625);
            vec3 _1247 = normalize(cross(vec3(_1243.x ? vec3(0.0, 1.0, 0.0).x : vec3(1.0, 0.0, 0.0).x, _1243.y ? vec3(0.0, 1.0, 0.0).y : vec3(1.0, 0.0, 0.0).y, _1243.z ? vec3(0.0, 1.0, 0.0).z : vec3(1.0, 0.0, 0.0).z), _1746));
            float _1254 = 6.283185482025146484375 * fract(52.98291778564453125 * fract(dot(vec2(_1121).yx + vec2(31.700000762939453125), vec2(0.067110560834407806396484375, 0.005837149918079376220703125))));
            vec3 _1274 = normalize(_1223 + ((((_1247 * cos(_1254)) + (cross(_1746, _1247) * sin(_1254))) * sqrt(fract(52.98291778564453125 * fract(dot(vec2(_1121) + vec2(0.5), vec2(0.067110560834407806396484375, 0.005837149918079376220703125)))))) * ((_1183 * _1183) * 0.00200000009499490261077880859375)));
            if (dot(_1274, _1746) > 0.0500000007450580596923828125)
            {
                _1029 = _1274;
            }
        }
        vec3 _1289 = _1685 + (_1746 * (0.014999999664723873138427734375 + (0.0040000001899898052215576171875 * _1143)));
        vec3 _1039 = _1289;
        float _2095;
        if (_1029.z > 0.0)
        {
            _2095 = min(_170.MaxDist, ((-0.1500000059604644775390625) - _1039.z) / _1029.z);
        }
        else
        {
            _2095 = _170.MaxDist;
        }
        if (_2095 <= 0.0)
        {
            _2198 = vec4(0.0);
            break;
        }
        vec3 _1044 = _1289;
        float _1778 = (-1.0) / _1044.z;
        vec2 _1772 = vec2(_1044.x * _170.Proj00, _1044.y * _170.Proj11) * _1778;
        vec2 _1808 = vec2(((_1772.x * 0.5) + 0.5) * float(_170.Size.x), (0.5 - (_1772.y * 0.5)) * float(_170.Size.y));
        vec3 _1048 = _1289 + (_1029 * _2095);
        float _1815 = (-1.0) / _1048.z;
        vec2 _1809 = vec2(_1048.x * _170.Proj00, _1048.y * _170.Proj11) * _1815;
        vec2 _1845 = vec2(((_1809.x * 0.5) + 0.5) * float(_170.Size.x), (0.5 - (_1809.y * 0.5)) * float(_170.Size.y));
        vec2 _1050 = _1845 - _1808;
        float _1329 = max(abs(_1050.x), abs(_1050.y));
        if (_1329 < 1.0)
        {
            _2198 = vec4(0.0);
            break;
        }
        uint _1342 = uint(min(float(clamp(_170.Steps, 1u, 64u)), ceil(_1329)));
        float _1852 = fract(52.98291778564453125 * fract(dot(vec2(_1121), vec2(0.067110560834407806396484375, 0.005837149918079376220703125))));
        uint _2096;
        float _2099;
        float _2106;
        float _2112;
        ivec2 _2119;
        float _2128;
        float _2140;
        float _2148;
        _2148 = _2103;
        _2140 = _2103;
        _2128 = _2103;
        _2119 = _2123;
        _2112 = 0.0;
        _2106 = _2103;
        _2099 = _2103;
        _2096 = 1u;
        float _1360;
        float _2098;
        float _2105;
        bool _2164;
        ivec2 _2175;
        float _2186;
        ivec2 _2218;
        float _2224;
        float _2232;
        float _2238;
        SPIRV_CROSS_LOOP
        for (;;)
        {
            if (_2096 <= _1342)
            {
                _1360 = clamp(((float(_2096) - 1.0) + _1852) / float(_1342), 0.0, 1.0);
                bool _2097;
                do
                {
                    vec2 _1863 = mix(_1808, _1845, vec2(_1360));
                    if (any(lessThan(_1863, vec2(0.0))) || any(greaterThanEqual(_1863, vec2(_170.Size))))
                    {
                        _2105 = _2106;
                        _2098 = _2099;
                        _2097 = false;
                        break;
                    }
                    _2105 = texelFetch(GBuf, ivec3(ivec2(_1863), 0).xy, 0).w;
                    _2098 = 1.0 / mix(_1778, _1815, _1360);
                    _2097 = true;
                    break;
                } while(false);
                if (!_2097)
                {
                    _2186 = 0.0;
                    _2175 = ivec2(0);
                    _2164 = false;
                    break;
                }
                if (_2105 <= 0.0)
                {
                    _2238 = _2148;
                    _2232 = _2140;
                    _2224 = _2128;
                    _2218 = _2119;
                    uint _1461 = _2096 + uint(1);
                    _2148 = _2238;
                    _2140 = _2232;
                    _2128 = _2224;
                    _2119 = _2218;
                    _2112 = _1360;
                    _2106 = _2105;
                    _2099 = _2098;
                    _2096 = _1461;
                    continue;
                }
                ivec2 _2219;
                float _2225;
                float _2233;
                float _2239;
                if ((_2098 > _2105) && (_2098 < ((_2105 + _170.Thickness) + (0.014999999664723873138427734375 * _2105))))
                {
                    float _1402 = 0.5 * (_2112 + _1360);
                    bool _2136;
                    float _2137;
                    float _2145;
                    do
                    {
                        vec2 _1908 = mix(_1808, _1845, vec2(_1402));
                        if (any(lessThan(_1908, vec2(0.0))) || any(greaterThanEqual(_1908, vec2(_170.Size))))
                        {
                            _2145 = _2148;
                            _2137 = _2140;
                            _2136 = false;
                            break;
                        }
                        _2145 = texelFetch(GBuf, ivec3(ivec2(_1908), 0).xy, 0).w;
                        _2137 = 1.0 / mix(_1778, _1815, _1402);
                        _2136 = true;
                        break;
                    } while(false);
                    float _2216;
                    float _2230;
                    if ((_2136 && (_2145 > 0.0)) && (_2137 > _2145))
                    {
                        _2230 = _2112;
                        _2216 = _1402;
                    }
                    else
                    {
                        _2230 = _1402;
                        _2216 = _1360;
                    }
                    float _2259 = 0.5 * (_2230 + _2216);
                    float _2288;
                    float _2289;
                    bool _2290;
                    do
                    {
                        vec2 _2262 = mix(_1808, _1845, vec2(_2259));
                        if (any(lessThan(_2262, vec2(0.0))) || any(greaterThanEqual(_2262, vec2(_170.Size))))
                        {
                            _2288 = _2145;
                            _2289 = _2137;
                            _2290 = false;
                            break;
                        }
                        _2288 = texelFetch(GBuf, ivec3(ivec2(_2262), 0).xy, 0).w;
                        _2289 = 1.0 / mix(_1778, _1815, _2259);
                        _2290 = true;
                        break;
                    } while(false);
                    float _2298;
                    float _2299;
                    if ((_2290 && (_2288 > 0.0)) && (_2289 > _2288))
                    {
                        _2298 = _2230;
                        _2299 = _2259;
                    }
                    else
                    {
                        _2298 = _2259;
                        _2299 = _2216;
                    }
                    float _2312 = 0.5 * (_2298 + _2299);
                    float _2341;
                    float _2342;
                    bool _2343;
                    do
                    {
                        vec2 _2315 = mix(_1808, _1845, vec2(_2312));
                        if (any(lessThan(_2315, vec2(0.0))) || any(greaterThanEqual(_2315, vec2(_170.Size))))
                        {
                            _2341 = _2288;
                            _2342 = _2289;
                            _2343 = false;
                            break;
                        }
                        _2341 = texelFetch(GBuf, ivec3(ivec2(_2315), 0).xy, 0).w;
                        _2342 = 1.0 / mix(_1778, _1815, _2312);
                        _2343 = true;
                        break;
                    } while(false);
                    float _2351;
                    float _2352;
                    if ((_2343 && (_2341 > 0.0)) && (_2342 > _2341))
                    {
                        _2351 = _2298;
                        _2352 = _2312;
                    }
                    else
                    {
                        _2351 = _2312;
                        _2352 = _2299;
                    }
                    float _2365 = 0.5 * (_2351 + _2352);
                    float _2394;
                    float _2395;
                    bool _2396;
                    do
                    {
                        vec2 _2368 = mix(_1808, _1845, vec2(_2365));
                        if (any(lessThan(_2368, vec2(0.0))) || any(greaterThanEqual(_2368, vec2(_170.Size))))
                        {
                            _2394 = _2341;
                            _2395 = _2342;
                            _2396 = false;
                            break;
                        }
                        _2394 = texelFetch(GBuf, ivec3(ivec2(_2368), 0).xy, 0).w;
                        _2395 = 1.0 / mix(_1778, _1815, _2365);
                        _2396 = true;
                        break;
                    } while(false);
                    float _2404;
                    float _2405;
                    if ((_2396 && (_2394 > 0.0)) && (_2395 > _2394))
                    {
                        _2404 = _2351;
                        _2405 = _2365;
                    }
                    else
                    {
                        _2404 = _2365;
                        _2405 = _2352;
                    }
                    float _2418 = 0.5 * (_2404 + _2405);
                    float _2447;
                    float _2448;
                    bool _2449;
                    do
                    {
                        vec2 _2421 = mix(_1808, _1845, vec2(_2418));
                        if (any(lessThan(_2421, vec2(0.0))) || any(greaterThanEqual(_2421, vec2(_170.Size))))
                        {
                            _2447 = _2394;
                            _2448 = _2395;
                            _2449 = false;
                            break;
                        }
                        _2447 = texelFetch(GBuf, ivec3(ivec2(_2421), 0).xy, 0).w;
                        _2448 = 1.0 / mix(_1778, _1815, _2418);
                        _2449 = true;
                        break;
                    } while(false);
                    float _2457;
                    float _2458;
                    if ((_2449 && (_2447 > 0.0)) && (_2448 > _2447))
                    {
                        _2457 = _2404;
                        _2458 = _2418;
                    }
                    else
                    {
                        _2457 = _2418;
                        _2458 = _2405;
                    }
                    float _2471 = 0.5 * (_2457 + _2458);
                    float _2500;
                    float _2501;
                    bool _2502;
                    do
                    {
                        vec2 _2474 = mix(_1808, _1845, vec2(_2471));
                        if (any(lessThan(_2474, vec2(0.0))) || any(greaterThanEqual(_2474, vec2(_170.Size))))
                        {
                            _2500 = _2447;
                            _2501 = _2448;
                            _2502 = false;
                            break;
                        }
                        _2500 = texelFetch(GBuf, ivec3(ivec2(_2474), 0).xy, 0).w;
                        _2501 = 1.0 / mix(_1778, _1815, _2471);
                        _2502 = true;
                        break;
                    } while(false);
                    float _2511;
                    if ((_2502 && (_2500 > 0.0)) && (_2501 > _2500))
                    {
                        _2511 = _2471;
                    }
                    else
                    {
                        _2511 = _2458;
                    }
                    bool _2115;
                    ivec2 _2116;
                    float _2125;
                    do
                    {
                        vec2 _1953 = mix(_1808, _1845, vec2(_2511));
                        if (any(lessThan(_1953, vec2(0.0))) || any(greaterThanEqual(_1953, vec2(_170.Size))))
                        {
                            _2125 = _2128;
                            _2116 = _2119;
                            _2115 = false;
                            break;
                        }
                        ivec2 _1972 = ivec2(_1953);
                        _2125 = texelFetch(GBuf, ivec3(_1972, 0).xy, 0).w;
                        _2116 = _1972;
                        _2115 = true;
                        break;
                    } while(false);
                    if (_2115 && (_2125 > 0.0))
                    {
                        vec2 _2006 = (texelFetch(GBuf, ivec3(_2116, 0).xy, 0).xy * 2.0) - vec2(1.0);
                        vec2 _1988 = _2006;
                        vec3 _2008 = vec3(_2006, (1.0 - abs(_1988.x)) - abs(_1988.y));
                        if (_2008.z < 0.0)
                        {
                            vec3 _2027 = _2008;
                            float _2033 = _2008.x;
                            float _2037 = _2008.y;
                            vec2 _2041 = (vec2(1.0) - abs(_2027.yx)) * vec2((_2033 >= 0.0) ? 1.0 : (-1.0), (_2037 >= 0.0) ? 1.0 : (-1.0));
                            _2008.x = _2041.x;
                            _2008.y = _2041.y;
                        }
                        if ((dot(normalize(_2008), _1029) < 0.0) && (((uint(texelFetch(GBuf, ivec3(_2116, 0).xy, 0).z + 0.5) >> 6u) & 2u) != 0u))
                        {
                            _2186 = _2511;
                            _2175 = _2116;
                            _2164 = true;
                            break;
                        }
                    }
                    _2239 = _2500;
                    _2233 = _2501;
                    _2225 = _2125;
                    _2219 = _2116;
                }
                else
                {
                    _2239 = _2148;
                    _2233 = _2140;
                    _2225 = _2128;
                    _2219 = _2119;
                }
                _2238 = _2239;
                _2232 = _2233;
                _2224 = _2225;
                _2218 = _2219;
                uint _1461 = _2096 + uint(1);
                _2148 = _2238;
                _2140 = _2232;
                _2128 = _2224;
                _2119 = _2218;
                _2112 = _1360;
                _2106 = _2105;
                _2099 = _2098;
                _2096 = _1461;
                continue;
            }
            else
            {
                _2186 = 0.0;
                _2175 = ivec2(0);
                _2164 = false;
                break;
            }
        }
        if (!_2164)
        {
            _2198 = vec4(0.0);
            break;
        }
        vec2 _1102 = (vec2(_2175) + vec2(0.5)) * _170.InvSize;
        float _2071 = clamp(min(min(_1102.x, 1.0 - _1102.x), min(_1102.y, 1.0 - _1102.y)) * 10.0, 0.0, 1.0);
        float _2082 = clamp((_2186 - 0.60000002384185791015625) * 2.5, 0.0, 1.0);
        vec3 _1506 = texelFetch(Src, ivec3(_2175, 0).xy, 0).xyz;
        vec3 _2197;
        if ((_1184 > 0.07999999821186065673828125) && (_170.Blur > 0.00999999977648258209228515625))
        {
            ivec2 _1518 = ivec2(_170.Size) - ivec2(1);
            _2197 = mix(_1506, ((((_1506 + texelFetch(Src, ivec3(clamp(_2175 + ivec2(-1, 0), ivec2(0), _1518), 0).xy, 0).xyz) + texelFetch(Src, ivec3(clamp(_2175 + ivec2(1, 0), ivec2(0), _1518), 0).xy, 0).xyz) + texelFetch(Src, ivec3(clamp(_2175 + ivec2(0, -1), ivec2(0), _1518), 0).xy, 0).xyz) + texelFetch(Src, ivec3(clamp(_2175 + ivec2(0, 1), ivec2(0), _1518), 0).xy, 0).xyz) * 0.20000000298023223876953125, vec3(clamp((_1184 - 0.07999999821186065673828125) * 2.5, 0.0, 1.0) * clamp(_170.Blur, 0.0, 1.0)));
        }
        else
        {
            _2197 = _1506;
        }
        float _1622 = (_1215 * ((_2071 * _2071) * (3.0 - (2.0 * _2071)))) * (1.0 - ((_2082 * _2082) * (3.0 - (2.0 * _2082))));
        _2198 = vec4(_2197 * _1622, _1622);
        break;
    } while(false);
    _entryPointOutput = _2198;
}

