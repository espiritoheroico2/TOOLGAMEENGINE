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

float _1907;
ivec2 _1927;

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
} _170;

uniform sampler2D Src;
uniform sampler2D GBuf;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec4 _2001;
    do
    {
        ivec2 _1008 = ivec2(gl_FragCoord.xy);
        vec4 _1020 = texelFetch(Src, ivec3(_1008, 0).xy, 0);
        vec4 _1033 = texelFetch(GBuf, ivec3(_1008, 0).xy, 0);
        float _1034 = _1033.w;
        if (_1034 <= 0.0)
        {
            _2001 = vec4(_1020.xyz, 1.0);
            break;
        }
        if (((uint(texelFetch(GBuf, ivec3(_1008, 0).xy, 0).z + 0.5) >> 6u) & 1u) == 0u)
        {
            _2001 = vec4(_1020.xyz, 1.0);
            break;
        }
        vec2 _1456 = (((vec2(_1008) + vec2(0.5)) * _170.InvSize) * 2.0) - vec2(1.0);
        _1456.y = -_1456.y;
        vec3 _1489 = vec3((_1456.x * _1034) / _170.Proj00, (_1456.y * _1034) / _170.Proj11, -_1034);
        vec2 _1508 = (texelFetch(GBuf, ivec3(_1008, 0).xy, 0).xy * 2.0) - vec2(1.0);
        vec2 _1490 = _1508;
        vec3 _1510 = vec3(_1508, (1.0 - abs(_1490.x)) - abs(_1490.y));
        if (_1510.z < 0.0)
        {
            vec3 _1529 = _1510;
            float _1535 = _1510.x;
            float _1539 = _1510.y;
            vec2 _1543 = (vec2(1.0) - abs(_1529.yx)) * vec2((_1535 >= 0.0) ? 1.0 : (-1.0), (_1539 >= 0.0) ? 1.0 : (-1.0));
            _1510.x = _1543.x;
            _1510.y = _1543.y;
        }
        vec3 _1550 = normalize(_1510);
        vec3 _910 = _1550;
        vec3 _1062 = normalize(-_1489);
        uint _1081 = uint(texelFetch(GBuf, ivec3(_1008, 0).xy, 0).z + 0.5);
        float _1085 = float(_1081 & 15u) * 0.066666670143604278564453125;
        float _1092 = mix(0.039999999105930328369140625, 1.0, float((_1081 >> 4u) & 3u) * 0.3333333432674407958984375);
        float _1554 = clamp((_1085 - 0.25) * 1.66666662693023681640625, 0.0, 1.0);
        float _1111 = ((_1092 + ((1.0 - _1092) * pow(1.0 - clamp(dot(_1550, _1062), 0.0, 1.0), 5.0))) * (1.0 - ((_1554 * _1554) * (3.0 - (2.0 * _1554))))) * _170.Strength;
        if (_1111 <= 9.9999997473787516355514526367188e-05)
        {
            _2001 = vec4(_1020.xyz, 1.0);
            break;
        }
        vec3 _1124 = reflect(-_1062, _1550);
        vec3 _923 = _1124;
        if (_1085 > 0.0199999995529651641845703125)
        {
            bvec3 _1144 = bvec3(abs(_910.y) < 0.9900000095367431640625);
            vec3 _1148 = normalize(cross(vec3(_1144.x ? vec3(0.0, 1.0, 0.0).x : vec3(1.0, 0.0, 0.0).x, _1144.y ? vec3(0.0, 1.0, 0.0).y : vec3(1.0, 0.0, 0.0).y, _1144.z ? vec3(0.0, 1.0, 0.0).z : vec3(1.0, 0.0, 0.0).z), _1550));
            float _1155 = 6.283185482025146484375 * fract(52.98291778564453125 * fract(dot(vec2(_1008).yx + vec2(31.700000762939453125), vec2(0.067110560834407806396484375, 0.005837149918079376220703125))));
            vec3 _1174 = normalize(_1124 + (((((_1148 * cos(_1155)) + (cross(_1550, _1148) * sin(_1155))) * sqrt(fract(52.98291778564453125 * fract(dot(vec2(_1008) + vec2(0.5), vec2(0.067110560834407806396484375, 0.005837149918079376220703125)))))) * _1085) * _1085));
            if (dot(_1174, _1550) > 0.0500000007450580596923828125)
            {
                _923 = _1174;
            }
        }
        vec3 _1189 = _1489 + (_1550 * (0.00999999977648258209228515625 + (0.0030000000260770320892333984375 * _1034)));
        vec3 _933 = _1189;
        float _1899;
        if (_923.z > 0.0)
        {
            _1899 = min(_170.MaxDist, ((-0.0500000007450580596923828125) - _933.z) / _923.z);
        }
        else
        {
            _1899 = _170.MaxDist;
        }
        if (_1899 <= 0.0)
        {
            _2001 = vec4(_1020.xyz, 1.0);
            break;
        }
        vec3 _938 = _1189;
        float _1582 = (-1.0) / _938.z;
        vec2 _1576 = vec2(_938.x * _170.Proj00, _938.y * _170.Proj11) * _1582;
        vec2 _1612 = vec2(((_1576.x * 0.5) + 0.5) * float(_170.Size.x), (0.5 - (_1576.y * 0.5)) * float(_170.Size.y));
        vec3 _942 = _1189 + (_923 * _1899);
        float _1619 = (-1.0) / _942.z;
        vec2 _1613 = vec2(_942.x * _170.Proj00, _942.y * _170.Proj11) * _1619;
        vec2 _1649 = vec2(((_1613.x * 0.5) + 0.5) * float(_170.Size.x), (0.5 - (_1613.y * 0.5)) * float(_170.Size.y));
        vec2 _944 = _1649 - _1612;
        float _1234 = max(abs(_944.x), abs(_944.y));
        if (_1234 < 1.0)
        {
            _2001 = vec4(_1020.xyz, 1.0);
            break;
        }
        uint _1252 = uint(min(float(clamp(_170.Steps, 1u, 64u)), ceil(_1234)));
        float _1656 = fract(52.98291778564453125 * fract(dot(vec2(_1008), vec2(0.067110560834407806396484375, 0.005837149918079376220703125))));
        uint _1900;
        float _1903;
        float _1910;
        float _1916;
        ivec2 _1923;
        float _1932;
        float _1944;
        float _1952;
        _1952 = _1907;
        _1944 = _1907;
        _1932 = _1907;
        _1923 = _1927;
        _1916 = 0.0;
        _1910 = _1907;
        _1903 = _1907;
        _1900 = 1u;
        float _1270;
        float _1902;
        float _1909;
        bool _1968;
        ivec2 _1979;
        float _1990;
        ivec2 _2021;
        float _2027;
        float _2035;
        float _2041;
        SPIRV_CROSS_LOOP
        for (;;)
        {
            if (_1900 <= _1252)
            {
                _1270 = clamp(((float(_1900) - 1.0) + _1656) / float(_1252), 0.0, 1.0);
                bool _1901;
                do
                {
                    vec2 _1667 = mix(_1612, _1649, vec2(_1270));
                    if (any(lessThan(_1667, vec2(0.0))) || any(greaterThanEqual(_1667, vec2(_170.Size))))
                    {
                        _1909 = _1910;
                        _1902 = _1903;
                        _1901 = false;
                        break;
                    }
                    _1909 = texelFetch(GBuf, ivec3(ivec2(_1667), 0).xy, 0).w;
                    _1902 = 1.0 / mix(_1582, _1619, _1270);
                    _1901 = true;
                    break;
                } while(false);
                if (!_1901)
                {
                    _1990 = 0.0;
                    _1979 = ivec2(0);
                    _1968 = false;
                    break;
                }
                if (_1909 <= 0.0)
                {
                    _2041 = _1952;
                    _2035 = _1944;
                    _2027 = _1932;
                    _2021 = _1923;
                    uint _1371 = _1900 + uint(1);
                    _1952 = _2041;
                    _1944 = _2035;
                    _1932 = _2027;
                    _1923 = _2021;
                    _1916 = _1270;
                    _1910 = _1909;
                    _1903 = _1902;
                    _1900 = _1371;
                    continue;
                }
                ivec2 _2022;
                float _2028;
                float _2036;
                float _2042;
                if ((_1902 > _1909) && (_1902 < ((_1909 + _170.Thickness) + (0.0199999995529651641845703125 * _1909))))
                {
                    float _1312 = 0.5 * (_1916 + _1270);
                    bool _1940;
                    float _1941;
                    float _1949;
                    do
                    {
                        vec2 _1712 = mix(_1612, _1649, vec2(_1312));
                        if (any(lessThan(_1712, vec2(0.0))) || any(greaterThanEqual(_1712, vec2(_170.Size))))
                        {
                            _1949 = _1952;
                            _1941 = _1944;
                            _1940 = false;
                            break;
                        }
                        _1949 = texelFetch(GBuf, ivec3(ivec2(_1712), 0).xy, 0).w;
                        _1941 = 1.0 / mix(_1582, _1619, _1312);
                        _1940 = true;
                        break;
                    } while(false);
                    float _2019;
                    float _2033;
                    if ((_1940 && (_1949 > 0.0)) && (_1941 > _1949))
                    {
                        _2033 = _1916;
                        _2019 = _1312;
                    }
                    else
                    {
                        _2033 = _1312;
                        _2019 = _1270;
                    }
                    float _2060 = 0.5 * (_2033 + _2019);
                    float _2089;
                    float _2090;
                    bool _2091;
                    do
                    {
                        vec2 _2063 = mix(_1612, _1649, vec2(_2060));
                        if (any(lessThan(_2063, vec2(0.0))) || any(greaterThanEqual(_2063, vec2(_170.Size))))
                        {
                            _2089 = _1949;
                            _2090 = _1941;
                            _2091 = false;
                            break;
                        }
                        _2089 = texelFetch(GBuf, ivec3(ivec2(_2063), 0).xy, 0).w;
                        _2090 = 1.0 / mix(_1582, _1619, _2060);
                        _2091 = true;
                        break;
                    } while(false);
                    float _2099;
                    float _2100;
                    if ((_2091 && (_2089 > 0.0)) && (_2090 > _2089))
                    {
                        _2099 = _2033;
                        _2100 = _2060;
                    }
                    else
                    {
                        _2099 = _2060;
                        _2100 = _2019;
                    }
                    float _2113 = 0.5 * (_2099 + _2100);
                    float _2142;
                    float _2143;
                    bool _2144;
                    do
                    {
                        vec2 _2116 = mix(_1612, _1649, vec2(_2113));
                        if (any(lessThan(_2116, vec2(0.0))) || any(greaterThanEqual(_2116, vec2(_170.Size))))
                        {
                            _2142 = _2089;
                            _2143 = _2090;
                            _2144 = false;
                            break;
                        }
                        _2142 = texelFetch(GBuf, ivec3(ivec2(_2116), 0).xy, 0).w;
                        _2143 = 1.0 / mix(_1582, _1619, _2113);
                        _2144 = true;
                        break;
                    } while(false);
                    float _2152;
                    float _2153;
                    if ((_2144 && (_2142 > 0.0)) && (_2143 > _2142))
                    {
                        _2152 = _2099;
                        _2153 = _2113;
                    }
                    else
                    {
                        _2152 = _2113;
                        _2153 = _2100;
                    }
                    float _2166 = 0.5 * (_2152 + _2153);
                    float _2195;
                    float _2196;
                    bool _2197;
                    do
                    {
                        vec2 _2169 = mix(_1612, _1649, vec2(_2166));
                        if (any(lessThan(_2169, vec2(0.0))) || any(greaterThanEqual(_2169, vec2(_170.Size))))
                        {
                            _2195 = _2142;
                            _2196 = _2143;
                            _2197 = false;
                            break;
                        }
                        _2195 = texelFetch(GBuf, ivec3(ivec2(_2169), 0).xy, 0).w;
                        _2196 = 1.0 / mix(_1582, _1619, _2166);
                        _2197 = true;
                        break;
                    } while(false);
                    float _2205;
                    float _2206;
                    if ((_2197 && (_2195 > 0.0)) && (_2196 > _2195))
                    {
                        _2205 = _2152;
                        _2206 = _2166;
                    }
                    else
                    {
                        _2205 = _2166;
                        _2206 = _2153;
                    }
                    float _2219 = 0.5 * (_2205 + _2206);
                    float _2248;
                    float _2249;
                    bool _2250;
                    do
                    {
                        vec2 _2222 = mix(_1612, _1649, vec2(_2219));
                        if (any(lessThan(_2222, vec2(0.0))) || any(greaterThanEqual(_2222, vec2(_170.Size))))
                        {
                            _2248 = _2195;
                            _2249 = _2196;
                            _2250 = false;
                            break;
                        }
                        _2248 = texelFetch(GBuf, ivec3(ivec2(_2222), 0).xy, 0).w;
                        _2249 = 1.0 / mix(_1582, _1619, _2219);
                        _2250 = true;
                        break;
                    } while(false);
                    float _2258;
                    float _2259;
                    if ((_2250 && (_2248 > 0.0)) && (_2249 > _2248))
                    {
                        _2258 = _2205;
                        _2259 = _2219;
                    }
                    else
                    {
                        _2258 = _2219;
                        _2259 = _2206;
                    }
                    float _2272 = 0.5 * (_2258 + _2259);
                    float _2301;
                    float _2302;
                    bool _2303;
                    do
                    {
                        vec2 _2275 = mix(_1612, _1649, vec2(_2272));
                        if (any(lessThan(_2275, vec2(0.0))) || any(greaterThanEqual(_2275, vec2(_170.Size))))
                        {
                            _2301 = _2248;
                            _2302 = _2249;
                            _2303 = false;
                            break;
                        }
                        _2301 = texelFetch(GBuf, ivec3(ivec2(_2275), 0).xy, 0).w;
                        _2302 = 1.0 / mix(_1582, _1619, _2272);
                        _2303 = true;
                        break;
                    } while(false);
                    float _2312;
                    if ((_2303 && (_2301 > 0.0)) && (_2302 > _2301))
                    {
                        _2312 = _2272;
                    }
                    else
                    {
                        _2312 = _2259;
                    }
                    bool _1919;
                    ivec2 _1920;
                    float _1929;
                    do
                    {
                        vec2 _1757 = mix(_1612, _1649, vec2(_2312));
                        if (any(lessThan(_1757, vec2(0.0))) || any(greaterThanEqual(_1757, vec2(_170.Size))))
                        {
                            _1929 = _1932;
                            _1920 = _1923;
                            _1919 = false;
                            break;
                        }
                        ivec2 _1776 = ivec2(_1757);
                        _1929 = texelFetch(GBuf, ivec3(_1776, 0).xy, 0).w;
                        _1920 = _1776;
                        _1919 = true;
                        break;
                    } while(false);
                    if (_1919 && (_1929 > 0.0))
                    {
                        vec2 _1810 = (texelFetch(GBuf, ivec3(_1920, 0).xy, 0).xy * 2.0) - vec2(1.0);
                        vec2 _1792 = _1810;
                        vec3 _1812 = vec3(_1810, (1.0 - abs(_1792.x)) - abs(_1792.y));
                        if (_1812.z < 0.0)
                        {
                            vec3 _1831 = _1812;
                            float _1837 = _1812.x;
                            float _1841 = _1812.y;
                            vec2 _1845 = (vec2(1.0) - abs(_1831.yx)) * vec2((_1837 >= 0.0) ? 1.0 : (-1.0), (_1841 >= 0.0) ? 1.0 : (-1.0));
                            _1812.x = _1845.x;
                            _1812.y = _1845.y;
                        }
                        if ((dot(normalize(_1812), _923) < 0.0) && (((uint(texelFetch(GBuf, ivec3(_1920, 0).xy, 0).z + 0.5) >> 6u) & 2u) != 0u))
                        {
                            _1990 = _2312;
                            _1979 = _1920;
                            _1968 = true;
                            break;
                        }
                    }
                    _2042 = _2301;
                    _2036 = _2302;
                    _2028 = _1929;
                    _2022 = _1920;
                }
                else
                {
                    _2042 = _1952;
                    _2036 = _1944;
                    _2028 = _1932;
                    _2022 = _1923;
                }
                _2041 = _2042;
                _2035 = _2036;
                _2027 = _2028;
                _2021 = _2022;
                uint _1371 = _1900 + uint(1);
                _1952 = _2041;
                _1944 = _2035;
                _1932 = _2027;
                _1923 = _2021;
                _1916 = _1270;
                _1910 = _1909;
                _1903 = _1902;
                _1900 = _1371;
                continue;
            }
            else
            {
                _1990 = 0.0;
                _1979 = ivec2(0);
                _1968 = false;
                break;
            }
        }
        if (!_1968)
        {
            _2001 = vec4(_1020.xyz, 1.0);
            break;
        }
        vec2 _996 = (vec2(_1979) + vec2(0.5)) * _170.InvSize;
        float _1875 = clamp(min(min(_996.x, 1.0 - _996.x), min(_996.y, 1.0 - _996.y)) * 10.0, 0.0, 1.0);
        float _1886 = clamp((_1990 - 0.60000002384185791015625) * 2.5, 0.0, 1.0);
        _2001 = vec4(mix(_1020.xyz, texelFetch(Src, ivec3(_1979, 0).xy, 0).xyz, vec3((_1111 * ((_1875 * _1875) * (3.0 - (2.0 * _1875)))) * (1.0 - ((_1886 * _1886) * (3.0 - (2.0 * _1886)))))), 1.0);
        break;
    } while(false);
    _entryPointOutput = _2001;
}

