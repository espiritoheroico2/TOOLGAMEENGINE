#version 430

struct CsmCascade
{
    mat4 viewProj;
    float splitNear;
    float splitFar;
    float texelWorldSize;
    float depthRange;
};

struct CsmData
{
    CsmCascade cascades[4];
    uint cascadeCount;
    float shadowMapSize;
    float depthBias;
    float normalBias;
    float blendFraction;
    uint pcfTaps;
    vec2 _pad;
};

struct PointShadowLight
{
    vec4 posType;
    vec4 params;
    mat4 vp[6];
};

struct GlobalLighting
{
    uint numPointLights;
    uint numSpotLights;
    uint hasSun;
    uint qualityFlags;
    vec3 cameraPosition;
    float preExposure;
};

struct DirectionalLight
{
    vec3 direction;
    float intensity;
    vec3 color;
    uint flags;
};

struct ClusterCell
{
    uint offset;
    uint count;
};

struct ClusterGrid
{
    uint gridX;
    uint gridY;
    uint gridZ;
    uint tileSizePx;
    float zNear;
    float zFar;
    float sliceScale;
    float sliceBias;
    vec2 projScale;
    vec2 screenSize;
    uint numPointLights;
    uint numSpotLights;
    uint maxLightsPerCluster;
    uint maxIndices;
};

struct PointLight
{
    vec3 position;
    float radius;
    vec3 color;
    float intensity;
    uint flags;
    uint layerMask;
    uint shadowIndex;
    float cullRadius;
};

struct SpotLight
{
    vec3 position;
    float radius;
    vec3 color;
    float intensity;
    vec3 direction;
    float spotScale;
    float spotOffset;
    uint flags;
    uint layerMask;
    uint shadowIndex;
};

struct IblData
{
    vec4 sh[9];
    float intensity;
    float specularMaxMip;
    uint flags;
    float _pad;
};

struct SssProfileGPU
{
    vec4 p0;
    vec4 p1;
    vec4 p2;
    vec4 p3;
    vec4 p4;
};

layout(binding = 2, std140) uniform CsmCB
{
    CsmData Csm;
} _784;

layout(binding = 7, std140) uniform PointShadowCB
{
    uint pointShadowCount;
    uint _pointShadowPad0;
    uint _pointShadowPad1;
    uint _pointShadowPad2;
    layout(row_major) PointShadowLight PointShadows[4];
} _1301;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1620;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1630;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1683;

layout(binding = 9, std430) readonly buffer LightIndexList
{
    uint _data[];
} LightIndexList_1;

layout(binding = 1, std430) readonly buffer PointLightsBuffer
{
    PointLight _data[];
} PointLightsBuffer_1;

layout(binding = 2, std430) readonly buffer SpotLightsBuffer
{
    SpotLight _data[];
} SpotLightsBuffer_1;

layout(binding = 3, std140) uniform IblCB
{
    IblData Ibl;
} _1900;

layout(binding = 22, std430) readonly buffer SssProfiles
{
    SssProfileGPU _data[];
} SssProfiles_1;

uniform sampler2D AlbedoMap;
uniform sampler2D NormalMap;
uniform sampler2D AoMap;
uniform sampler2D IblBrdfLut;
uniform sampler2D GiMap;
uniform sampler2D SunVisMap;
uniform sampler2D CsmMap0;
uniform sampler2D CsmMap1;
uniform sampler2D CsmMap2;
uniform sampler2D CsmMap3;
uniform sampler2D PointShadowMap0;
uniform sampler2D PointShadowMap1;
uniform sampler2D PointShadowMap2;
uniform sampler2D PointShadowMap3;

layout(location = 0) in vec3 i_worldPos;
layout(location = 1) in vec3 i_normal;
layout(location = 2) in vec2 i_uv;
layout(location = 3) in vec3 i_toCam;
layout(location = 4) in float i_viewDepth;
layout(location = 5) flat in vec4 i_baseColor;
layout(location = 6) flat in vec4 i_material;
layout(location = 7) flat in vec4 i_texInfo;
layout(location = 8) flat in vec3 i_emissive;
layout(location = 9) flat in vec4 i_fogColor;
layout(location = 10) flat in vec4 i_fogParams;
layout(location = 11) flat in vec4 i_uvXform;
layout(location = 12) flat in vec2 i_normalInfo;
layout(location = 13) flat in vec4 i_aerialColor;
layout(location = 14) flat in vec4 i_aerialParams;
layout(location = 15) flat in vec4 i_sssS;
layout(location = 16) flat in vec4 i_sssN;
layout(location = 17) flat in vec4 i_sssH;
layout(location = 18) flat in float i_sunFromRt;
layout(location = 0) out vec4 _entryPointOutput;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main()
{
    vec4 _13573;
    do
    {
        vec2 _4875 = vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0);
        vec2 _4883 = (i_uv * _4875) + i_uvXform.zw;
        vec3 _4886 = dFdx(i_worldPos);
        vec3 _4889 = dFdy(i_worldPos);
        vec2 _4619 = dFdx(_4883);
        vec2 _4620 = dFdy(_4883);
        uint _4900 = uint(max(i_texInfo.z, 0.0));
        int _4907 = int((_4900 >> 1u) & 15u);
        float _4912 = float((_4900 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4917 = float((_4900 >> 12u) & 127u) * 0.0078740157186985015869140625;
        uint _4936 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _12958;
        vec2 _12959;
        vec3 _12962;
        if ((_4900 & 1u) != 0u)
        {
            vec2 _12956;
            if ((_4936 & 128u) != 0u)
            {
                vec2 _6071 = min(i_uvXform.zw, i_uvXform.zw + _4875) * i_texInfo.xy;
                vec2 _6054 = _6071;
                vec2 _6078 = max(i_uvXform.zw, i_uvXform.zw + _4875) * i_texInfo.xy;
                vec2 _6055 = _6078;
                vec2 _6056 = max(abs(_4619), abs(_4620)) * i_texInfo.xy;
                float _6091 = max(max(_6056.x, _6056.y), 9.9999999747524270787835121154785e-07);
                float _6114 = clamp(exp2(ceil(log2(_6091))), 1.0, max(1.0, exp2(floor(log2(max(min(_6055.x - _6054.x, _6055.y - _6054.y), 1.0)))) * 0.5));
                float _6118 = min(1.0, _6114 / _6091);
                vec2 _6150 = (_6071 + _6078) * 0.5;
                _4619 *= _6118;
                _4620 *= _6118;
                _12956 = clamp(_4883 * i_texInfo.xy, min((ceil((_6071 / vec2(_6114)) - vec2(0.001000000047497451305389404296875)) + vec2(0.5)) * _6114, _6150), max((floor((_6078 / vec2(_6114)) + vec2(0.001000000047497451305389404296875)) - vec2(0.5)) * _6114, _6150)) / i_texInfo.xy;
            }
            else
            {
                _12956 = _4883;
            }
            vec4 _4964 = textureGrad(AlbedoMap, _12956, _4619, _4620);
            vec4 _4639 = _4964;
            _12962 = i_baseColor.xyz * _4964.xyz;
            _12959 = _12956;
            _12958 = _4639.w;
        }
        else
        {
            _12962 = i_baseColor.xyz;
            _12959 = _4883;
            _12958 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12958) < i_normalInfo.y))
        {
            discard;
        }
        float _4991 = float(_4936 & 1u);
        uint _4994 = (_4936 >> 1u) & 63u;
        vec3 _4997 = normalize(i_normal);
        vec3 _12960;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _5008 = textureGrad(NormalMap, _12959, _4619, _4620);
            vec4 _4645 = _5008;
            vec2 _5013 = (_5008.xy * 2.0) - vec2(1.0);
            vec2 _4646 = _5013;
            vec3 _4648 = vec3(_4646.x, -_4646.y, (_4645.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_5013, _5013))) : ((_4645.z * 2.0) - 1.0));
            vec3 _5037 = cross(_4889, _4997);
            vec3 _5040 = cross(_4997, _4886);
            vec3 _5049 = (_5037 * _4619.x) + (_5040 * _4620.x);
            vec3 _5058 = (_5037 * _4619.y) + (_5040 * _4620.y);
            float _5067 = inversesqrt(max(max(dot(_5049, _5049), dot(_5058, _5058)), 9.9999999600419720025001879548654e-13));
            _12960 = normalize(mix(_4997, normalize(((_5049 * (_4648.x * _5067)) + (_5058 * (_4648.y * _5067))) + (_4997 * _4648.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12960 = _4997;
        }
        vec3 _5099 = normalize(i_toCam);
        vec3 _5106 = dFdx(_12960);
        vec3 _5108 = dFdy(_12960);
        float _5128 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_5106, _5106) + dot(_5108, _5108))), 0.0, 1.0)), 0.04500000178813934326171875);
        uvec2 _6165 = uvec2(textureSize(AoMap, 0));
        vec4 _6203 = texelFetch(AoMap, ivec3(min(ivec2(gl_FragCoord.xy), (ivec2(int(_6165.x), int(_6165.y)) - ivec2(1))), 0).xy, 0);
        float _6204 = _6203.x;
        float _5139 = max(dot(_12960, _5099), 9.9999997473787516355514526367188e-05);
        vec3 _5143 = mix(vec3(0.039999999105930328369140625), _12962, vec3(i_material.x));
        vec2 _6221 = (clamp(vec2(clamp(_5139, 0.0, 1.0), clamp(_5128, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _6223 = ivec2(_6221);
        ivec2 _6207 = _6223;
        ivec2 _6227 = min((_6223 + ivec2(1)), ivec2(31));
        ivec2 _6208 = _6227;
        vec2 _6209 = _6221 - vec2(_6223);
        vec2 _4663 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_6223, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_6208.x, _6207.y, 0).xy, 0).xy), vec2(_6209.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_6207.x, _6208.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_6227, 0).xy, 0).xy), vec2(_6209.x)), vec2(_6209.y));
        vec3 _5155 = (_5143 * _4663.x) + vec3(_4663.y);
        float _5163 = 1.0 - clamp(_4663.x + _4663.y, 0.0, 1.0);
        vec3 _5170 = _5143 + ((vec3(1.0) - _5143) * vec3(0.0476190485060214996337890625));
        vec3 _5185 = _5155 + (((_5155 * _5170) * _5163) / max(vec3(1.0) - (_5170 * _5163), vec3(9.9999997473787516355514526367188e-05)));
        float _6314 = _5128 * _5128;
        float _6317 = clamp(1.0 - _6314, 0.0, 1.0);
        vec4 _5227 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4675 = _5227;
        vec3 _4677 = _12960;
        vec3 _6408 = (((((((_1900.Ibl.sh[0].xyz + (_1900.Ibl.sh[1].xyz * _4677.y)) + (_1900.Ibl.sh[2].xyz * _4677.z)) + (_1900.Ibl.sh[3].xyz * _4677.x)) + (_1900.Ibl.sh[4].xyz * (_4677.x * _4677.y))) + (_1900.Ibl.sh[5].xyz * (_4677.y * _4677.z))) + (_1900.Ibl.sh[6].xyz * (((3.0 * _4677.z) * _4677.z) - 1.0))) + (_1900.Ibl.sh[7].xyz * (_4677.x * _4677.z))) + (_1900.Ibl.sh[8].xyz * ((_4677.x * _4677.x) - (_4677.y * _4677.y)));
        vec3 _4679 = normalize(mix(_12960, (_12960 * (2.0 * dot(_12960, _5099))) - _5099, vec3(_6317 * (sqrt(_6317) + _6314))));
        vec3 _6495 = (((((((_1900.Ibl.sh[0].xyz + (_1900.Ibl.sh[1].xyz * _4679.y)) + (_1900.Ibl.sh[2].xyz * _4679.z)) + (_1900.Ibl.sh[3].xyz * _4679.x)) + (_1900.Ibl.sh[4].xyz * (_4679.x * _4679.y))) + (_1900.Ibl.sh[5].xyz * (_4679.y * _4679.z))) + (_1900.Ibl.sh[6].xyz * (((3.0 * _4679.z) * _4679.z) - 1.0))) + (_1900.Ibl.sh[7].xyz * (_4679.x * _4679.z))) + (_1900.Ibl.sh[8].xyz * ((_4679.x * _4679.x) - (_4679.y * _4679.y)));
        vec3 _13071;
        if (_1620.Globals.hasSun != 0u)
        {
            vec3 _12963;
            do
            {
                float _6787 = clamp(dot(_12960, -_1630.SunLight.direction), 0.0, 1.0);
                if (_6787 <= 0.0)
                {
                    _12963 = vec3(0.0);
                    break;
                }
                vec3 _6796 = normalize(_5099 - _1630.SunLight.direction);
                float _6802 = max(dot(_12960, _5099), 9.9999997473787516355514526367188e-05);
                float _6807 = clamp(dot(_12960, _6796), 0.0, 1.0);
                vec3 _6818 = mix(vec3(0.039999999105930328369140625), _12962, vec3(i_material.x));
                float _6862 = clamp(1.0 - clamp(dot(_5099, _6796), 0.0, 1.0), 0.0, 1.0);
                float _6865 = _6862 * _6862;
                vec3 _6876 = _6818 + ((vec3(1.0) - _6818) * ((_6865 * _6865) * _6862));
                float _6884 = max(_5128, 0.04500000178813934326171875);
                float _6887 = _6884 * _6884;
                float _6890 = _6887 * _6887;
                float _6898 = max(((_6807 * _6807) * (_6890 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6912 = max(_5128, 0.04500000178813934326171875);
                float _6919 = ((_6912 * _6912) * _6912) * _6912;
                _12963 = ((((((vec3(1.0) - _6876) * (1.0 - i_material.x)) * _12962) * vec3(0.3183098733425140380859375)) + (_6876 * ((_6890 / ((3.1415927410125732421875 * _6898) * _6898)) * (0.5 / max((_6787 * sqrt(((_6802 * _6802) * (1.0 - _6919)) + _6919)) + (_6802 * sqrt(((_6787 * _6787) * (1.0 - _6919)) + _6919)), 9.9999997473787516355514526367188e-06))))) * (_1630.SunLight.color * _1630.SunLight.intensity)) * _6787;
                break;
            } while(false);
            vec3 _13042;
            if ((_4991 > 0.5) && any(greaterThan(_12963, vec3(0.0))))
            {
                float _13017;
                do
                {
                    if (i_sunFromRt > 1.5)
                    {
                        _13017 = 1.0;
                        break;
                    }
                    if (i_sunFromRt > 0.5)
                    {
                        _13017 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _13016;
                    do
                    {
                        uint _12964;
                        _12964 = 0u;
                        uint _7014;
                        for (; (_12964 < _784.Csm.cascadeCount) && (i_viewDepth > _784.Csm.cascades[_12964].splitFar); _12964 = _7014)
                        {
                            _7014 = _12964 + uint(1);
                        }
                        if (_12964 >= _784.Csm.cascadeCount)
                        {
                            _13016 = 1.0;
                            break;
                        }
                        float _12984;
                        do
                        {
                            vec4 _7148 = vec4(i_worldPos + (_12960 * (_784.Csm.normalBias * _784.Csm.cascades[_12964].texelWorldSize)), 1.0) * _784.Csm.cascades[_12964].viewProj;
                            vec3 _7089 = _7148.xyz;
                            if (any(greaterThan(abs(_7148.xy), vec2(1.0))) || (_7089.z > 1.0))
                            {
                                _12984 = 1.0;
                                break;
                            }
                            float _7168 = _7089.z - (_784.Csm.depthBias / _784.Csm.cascades[_12964].depthRange);
                            vec2 _7181 = vec2((_7089.x * 0.5) + 0.5, 0.5 - (_7089.y * 0.5)) * _784.Csm.shadowMapSize;
                            int _7184 = int(_784.Csm.shadowMapSize) - 1;
                            vec2 _7187 = _7181 - vec2(0.5);
                            float _12975;
                            if (_784.Csm.pcfTaps >= 9u)
                            {
                                vec2 _7195 = floor(_7181);
                                vec2 _7097 = _7187 - _7195;
                                float _7098[3] = float[]((0.5 * (0.5 - _7097.x)) * (0.5 - _7097.x), 0.75 - (_7097.x * _7097.x), (0.5 * (0.5 + _7097.x)) * (0.5 + _7097.x));
                                float _7099[3] = float[]((0.5 * (0.5 - _7097.y)) * (0.5 - _7097.y), 0.75 - (_7097.y * _7097.y), (0.5 * (0.5 + _7097.y)) * (0.5 + _7097.y));
                                ivec2 _7265 = clamp(ivec2(_7195) + ivec2(-1), ivec2(0), ivec2(_7184));
                                float _12980;
                                do
                                {
                                    if (_12964 == 0u)
                                    {
                                        _12980 = texelFetch(CsmMap0, ivec3(_7265, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 1u)
                                    {
                                        _12980 = texelFetch(CsmMap1, ivec3(_7265, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 2u)
                                    {
                                        _12980 = texelFetch(CsmMap2, ivec3(_7265, 0).xy, 0).x;
                                        break;
                                    }
                                    _12980 = texelFetch(CsmMap3, ivec3(_7265, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19209 = clamp(ivec2(_7195) + ivec2(0, -1), ivec2(0), ivec2(_7184));
                                float _19270;
                                do
                                {
                                    if (_12964 == 0u)
                                    {
                                        _19270 = texelFetch(CsmMap0, ivec3(_19209, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 1u)
                                    {
                                        _19270 = texelFetch(CsmMap1, ivec3(_19209, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 2u)
                                    {
                                        _19270 = texelFetch(CsmMap2, ivec3(_19209, 0).xy, 0).x;
                                        break;
                                    }
                                    _19270 = texelFetch(CsmMap3, ivec3(_19209, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19289 = clamp(ivec2(_7195) + ivec2(1, -1), ivec2(0), ivec2(_7184));
                                float _19350;
                                do
                                {
                                    if (_12964 == 0u)
                                    {
                                        _19350 = texelFetch(CsmMap0, ivec3(_19289, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 1u)
                                    {
                                        _19350 = texelFetch(CsmMap1, ivec3(_19289, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 2u)
                                    {
                                        _19350 = texelFetch(CsmMap2, ivec3(_19289, 0).xy, 0).x;
                                        break;
                                    }
                                    _19350 = texelFetch(CsmMap3, ivec3(_19289, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19373 = clamp(ivec2(_7195) + ivec2(-1, 0), ivec2(0), ivec2(_7184));
                                float _19434;
                                do
                                {
                                    if (_12964 == 0u)
                                    {
                                        _19434 = texelFetch(CsmMap0, ivec3(_19373, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 1u)
                                    {
                                        _19434 = texelFetch(CsmMap1, ivec3(_19373, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 2u)
                                    {
                                        _19434 = texelFetch(CsmMap2, ivec3(_19373, 0).xy, 0).x;
                                        break;
                                    }
                                    _19434 = texelFetch(CsmMap3, ivec3(_19373, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19451 = clamp(ivec2(_7195), ivec2(0), ivec2(_7184));
                                float _19512;
                                do
                                {
                                    if (_12964 == 0u)
                                    {
                                        _19512 = texelFetch(CsmMap0, ivec3(_19451, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 1u)
                                    {
                                        _19512 = texelFetch(CsmMap1, ivec3(_19451, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 2u)
                                    {
                                        _19512 = texelFetch(CsmMap2, ivec3(_19451, 0).xy, 0).x;
                                        break;
                                    }
                                    _19512 = texelFetch(CsmMap3, ivec3(_19451, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19529 = clamp(ivec2(_7195) + ivec2(1, 0), ivec2(0), ivec2(_7184));
                                float _19590;
                                do
                                {
                                    if (_12964 == 0u)
                                    {
                                        _19590 = texelFetch(CsmMap0, ivec3(_19529, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 1u)
                                    {
                                        _19590 = texelFetch(CsmMap1, ivec3(_19529, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 2u)
                                    {
                                        _19590 = texelFetch(CsmMap2, ivec3(_19529, 0).xy, 0).x;
                                        break;
                                    }
                                    _19590 = texelFetch(CsmMap3, ivec3(_19529, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19616 = clamp(ivec2(_7195) + ivec2(-1, 1), ivec2(0), ivec2(_7184));
                                float _19677;
                                do
                                {
                                    if (_12964 == 0u)
                                    {
                                        _19677 = texelFetch(CsmMap0, ivec3(_19616, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 1u)
                                    {
                                        _19677 = texelFetch(CsmMap1, ivec3(_19616, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 2u)
                                    {
                                        _19677 = texelFetch(CsmMap2, ivec3(_19616, 0).xy, 0).x;
                                        break;
                                    }
                                    _19677 = texelFetch(CsmMap3, ivec3(_19616, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19694 = clamp(ivec2(_7195) + ivec2(0, 1), ivec2(0), ivec2(_7184));
                                float _19755;
                                do
                                {
                                    if (_12964 == 0u)
                                    {
                                        _19755 = texelFetch(CsmMap0, ivec3(_19694, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 1u)
                                    {
                                        _19755 = texelFetch(CsmMap1, ivec3(_19694, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 2u)
                                    {
                                        _19755 = texelFetch(CsmMap2, ivec3(_19694, 0).xy, 0).x;
                                        break;
                                    }
                                    _19755 = texelFetch(CsmMap3, ivec3(_19694, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19772 = clamp(ivec2(_7195) + ivec2(1), ivec2(0), ivec2(_7184));
                                float _19833;
                                do
                                {
                                    if (_12964 == 0u)
                                    {
                                        _19833 = texelFetch(CsmMap0, ivec3(_19772, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 1u)
                                    {
                                        _19833 = texelFetch(CsmMap1, ivec3(_19772, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12964 == 2u)
                                    {
                                        _19833 = texelFetch(CsmMap2, ivec3(_19772, 0).xy, 0).x;
                                        break;
                                    }
                                    _19833 = texelFetch(CsmMap3, ivec3(_19772, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19837 = (((((((((_7098[0] * _7099[0]) * float(_7168 <= _12980)) + ((_7098[1] * _7099[0]) * float(_7168 <= _19270))) + ((_7098[2] * _7099[0]) * float(_7168 <= _19350))) + ((_7098[0] * _7099[1]) * float(_7168 <= _19434))) + ((_7098[1] * _7099[1]) * float(_7168 <= _19512))) + ((_7098[2] * _7099[1]) * float(_7168 <= _19590))) + ((_7098[0] * _7099[2]) * float(_7168 <= _19677))) + ((_7098[1] * _7099[2]) * float(_7168 <= _19755))) + ((_7098[2] * _7099[2]) * float(_7168 <= _19833));
                                _12975 = _19837;
                            }
                            else
                            {
                                float _12977;
                                if (_784.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7296 = floor(_7187);
                                    vec2 _7106 = _7187 - _7296;
                                    ivec2 _7318 = clamp(ivec2(_7296), ivec2(0), ivec2(_7184));
                                    float _12969;
                                    do
                                    {
                                        if (_12964 == 0u)
                                        {
                                            _12969 = texelFetch(CsmMap0, ivec3(_7318, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 1u)
                                        {
                                            _12969 = texelFetch(CsmMap1, ivec3(_7318, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 2u)
                                        {
                                            _12969 = texelFetch(CsmMap2, ivec3(_7318, 0).xy, 0).x;
                                            break;
                                        }
                                        _12969 = texelFetch(CsmMap3, ivec3(_7318, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19853 = clamp(ivec2(_7296) + ivec2(1, 0), ivec2(0), ivec2(_7184));
                                    float _19924;
                                    do
                                    {
                                        if (_12964 == 0u)
                                        {
                                            _19924 = texelFetch(CsmMap0, ivec3(_19853, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 1u)
                                        {
                                            _19924 = texelFetch(CsmMap1, ivec3(_19853, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 2u)
                                        {
                                            _19924 = texelFetch(CsmMap2, ivec3(_19853, 0).xy, 0).x;
                                            break;
                                        }
                                        _19924 = texelFetch(CsmMap3, ivec3(_19853, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19945 = clamp(ivec2(_7296) + ivec2(0, 1), ivec2(0), ivec2(_7184));
                                    float _20016;
                                    do
                                    {
                                        if (_12964 == 0u)
                                        {
                                            _20016 = texelFetch(CsmMap0, ivec3(_19945, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 1u)
                                        {
                                            _20016 = texelFetch(CsmMap1, ivec3(_19945, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 2u)
                                        {
                                            _20016 = texelFetch(CsmMap2, ivec3(_19945, 0).xy, 0).x;
                                            break;
                                        }
                                        _20016 = texelFetch(CsmMap3, ivec3(_19945, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _20031 = clamp(ivec2(_7296) + ivec2(1), ivec2(0), ivec2(_7184));
                                    float _20102;
                                    do
                                    {
                                        if (_12964 == 0u)
                                        {
                                            _20102 = texelFetch(CsmMap0, ivec3(_20031, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 1u)
                                        {
                                            _20102 = texelFetch(CsmMap1, ivec3(_20031, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 2u)
                                        {
                                            _20102 = texelFetch(CsmMap2, ivec3(_20031, 0).xy, 0).x;
                                            break;
                                        }
                                        _20102 = texelFetch(CsmMap3, ivec3(_20031, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12977 = (((((1.0 - _7106.x) * (1.0 - _7106.y)) * float(_7168 <= _12969)) + ((_7106.x * (1.0 - _7106.y)) * float(_7168 <= _19924))) + (((1.0 - _7106.x) * _7106.y) * float(_7168 <= _20016))) + ((_7106.x * _7106.y) * float(_7168 <= _20102));
                                }
                                else
                                {
                                    ivec2 _7360 = clamp(ivec2(floor(_7181)), ivec2(0), ivec2(_7184));
                                    float _12965;
                                    do
                                    {
                                        if (_12964 == 0u)
                                        {
                                            _12965 = texelFetch(CsmMap0, ivec3(_7360, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 1u)
                                        {
                                            _12965 = texelFetch(CsmMap1, ivec3(_7360, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12964 == 2u)
                                        {
                                            _12965 = texelFetch(CsmMap2, ivec3(_7360, 0).xy, 0).x;
                                            break;
                                        }
                                        _12965 = texelFetch(CsmMap3, ivec3(_7360, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12977 = float(_7168 <= _12965);
                                }
                                _12975 = _12977;
                            }
                            _12984 = _12975;
                            break;
                        } while(false);
                        float _7047 = _784.Csm.blendFraction * (_784.Csm.cascades[_12964].splitFar - _784.Csm.cascades[_12964].splitNear);
                        float _13015;
                        if ((((_12964 + 1u) < _784.Csm.cascadeCount) && (_7047 > 0.0)) && (i_viewDepth > (_784.Csm.cascades[_12964].splitFar - _7047)))
                        {
                            uint _7075 = _12964 + 1u;
                            float _13014;
                            do
                            {
                                vec4 _7648 = vec4(i_worldPos + (_12960 * (_784.Csm.normalBias * _784.Csm.cascades[_7075].texelWorldSize)), 1.0) * _784.Csm.cascades[_7075].viewProj;
                                vec3 _7589 = _7648.xyz;
                                if (any(greaterThan(abs(_7648.xy), vec2(1.0))) || (_7589.z > 1.0))
                                {
                                    _13014 = 1.0;
                                    break;
                                }
                                float _7668 = _7589.z - (_784.Csm.depthBias / _784.Csm.cascades[_7075].depthRange);
                                vec2 _7681 = vec2((_7589.x * 0.5) + 0.5, 0.5 - (_7589.y * 0.5)) * _784.Csm.shadowMapSize;
                                int _7684 = int(_784.Csm.shadowMapSize) - 1;
                                vec2 _7687 = _7681 - vec2(0.5);
                                float _13005;
                                if (_784.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7695 = floor(_7681);
                                    vec2 _7597 = _7687 - _7695;
                                    float _7598[3] = float[]((0.5 * (0.5 - _7597.x)) * (0.5 - _7597.x), 0.75 - (_7597.x * _7597.x), (0.5 * (0.5 + _7597.x)) * (0.5 + _7597.x));
                                    float _7599[3] = float[]((0.5 * (0.5 - _7597.y)) * (0.5 - _7597.y), 0.75 - (_7597.y * _7597.y), (0.5 * (0.5 + _7597.y)) * (0.5 + _7597.y));
                                    ivec2 _7765 = clamp(ivec2(_7695) + ivec2(-1), ivec2(0), ivec2(_7684));
                                    float _13010;
                                    do
                                    {
                                        if (_7075 == 0u)
                                        {
                                            _13010 = texelFetch(CsmMap0, ivec3(_7765, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 1u)
                                        {
                                            _13010 = texelFetch(CsmMap1, ivec3(_7765, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 2u)
                                        {
                                            _13010 = texelFetch(CsmMap2, ivec3(_7765, 0).xy, 0).x;
                                            break;
                                        }
                                        _13010 = texelFetch(CsmMap3, ivec3(_7765, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18294 = clamp(ivec2(_7695) + ivec2(0, -1), ivec2(0), ivec2(_7684));
                                    float _18355;
                                    do
                                    {
                                        if (_7075 == 0u)
                                        {
                                            _18355 = texelFetch(CsmMap0, ivec3(_18294, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 1u)
                                        {
                                            _18355 = texelFetch(CsmMap1, ivec3(_18294, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 2u)
                                        {
                                            _18355 = texelFetch(CsmMap2, ivec3(_18294, 0).xy, 0).x;
                                            break;
                                        }
                                        _18355 = texelFetch(CsmMap3, ivec3(_18294, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18374 = clamp(ivec2(_7695) + ivec2(1, -1), ivec2(0), ivec2(_7684));
                                    float _18435;
                                    do
                                    {
                                        if (_7075 == 0u)
                                        {
                                            _18435 = texelFetch(CsmMap0, ivec3(_18374, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 1u)
                                        {
                                            _18435 = texelFetch(CsmMap1, ivec3(_18374, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 2u)
                                        {
                                            _18435 = texelFetch(CsmMap2, ivec3(_18374, 0).xy, 0).x;
                                            break;
                                        }
                                        _18435 = texelFetch(CsmMap3, ivec3(_18374, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18458 = clamp(ivec2(_7695) + ivec2(-1, 0), ivec2(0), ivec2(_7684));
                                    float _18519;
                                    do
                                    {
                                        if (_7075 == 0u)
                                        {
                                            _18519 = texelFetch(CsmMap0, ivec3(_18458, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 1u)
                                        {
                                            _18519 = texelFetch(CsmMap1, ivec3(_18458, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 2u)
                                        {
                                            _18519 = texelFetch(CsmMap2, ivec3(_18458, 0).xy, 0).x;
                                            break;
                                        }
                                        _18519 = texelFetch(CsmMap3, ivec3(_18458, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18536 = clamp(ivec2(_7695), ivec2(0), ivec2(_7684));
                                    float _18597;
                                    do
                                    {
                                        if (_7075 == 0u)
                                        {
                                            _18597 = texelFetch(CsmMap0, ivec3(_18536, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 1u)
                                        {
                                            _18597 = texelFetch(CsmMap1, ivec3(_18536, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 2u)
                                        {
                                            _18597 = texelFetch(CsmMap2, ivec3(_18536, 0).xy, 0).x;
                                            break;
                                        }
                                        _18597 = texelFetch(CsmMap3, ivec3(_18536, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18614 = clamp(ivec2(_7695) + ivec2(1, 0), ivec2(0), ivec2(_7684));
                                    float _18675;
                                    do
                                    {
                                        if (_7075 == 0u)
                                        {
                                            _18675 = texelFetch(CsmMap0, ivec3(_18614, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 1u)
                                        {
                                            _18675 = texelFetch(CsmMap1, ivec3(_18614, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 2u)
                                        {
                                            _18675 = texelFetch(CsmMap2, ivec3(_18614, 0).xy, 0).x;
                                            break;
                                        }
                                        _18675 = texelFetch(CsmMap3, ivec3(_18614, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18701 = clamp(ivec2(_7695) + ivec2(-1, 1), ivec2(0), ivec2(_7684));
                                    float _18762;
                                    do
                                    {
                                        if (_7075 == 0u)
                                        {
                                            _18762 = texelFetch(CsmMap0, ivec3(_18701, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 1u)
                                        {
                                            _18762 = texelFetch(CsmMap1, ivec3(_18701, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 2u)
                                        {
                                            _18762 = texelFetch(CsmMap2, ivec3(_18701, 0).xy, 0).x;
                                            break;
                                        }
                                        _18762 = texelFetch(CsmMap3, ivec3(_18701, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18779 = clamp(ivec2(_7695) + ivec2(0, 1), ivec2(0), ivec2(_7684));
                                    float _18840;
                                    do
                                    {
                                        if (_7075 == 0u)
                                        {
                                            _18840 = texelFetch(CsmMap0, ivec3(_18779, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 1u)
                                        {
                                            _18840 = texelFetch(CsmMap1, ivec3(_18779, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 2u)
                                        {
                                            _18840 = texelFetch(CsmMap2, ivec3(_18779, 0).xy, 0).x;
                                            break;
                                        }
                                        _18840 = texelFetch(CsmMap3, ivec3(_18779, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18857 = clamp(ivec2(_7695) + ivec2(1), ivec2(0), ivec2(_7684));
                                    float _18918;
                                    do
                                    {
                                        if (_7075 == 0u)
                                        {
                                            _18918 = texelFetch(CsmMap0, ivec3(_18857, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 1u)
                                        {
                                            _18918 = texelFetch(CsmMap1, ivec3(_18857, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7075 == 2u)
                                        {
                                            _18918 = texelFetch(CsmMap2, ivec3(_18857, 0).xy, 0).x;
                                            break;
                                        }
                                        _18918 = texelFetch(CsmMap3, ivec3(_18857, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18922 = (((((((((_7598[0] * _7599[0]) * float(_7668 <= _13010)) + ((_7598[1] * _7599[0]) * float(_7668 <= _18355))) + ((_7598[2] * _7599[0]) * float(_7668 <= _18435))) + ((_7598[0] * _7599[1]) * float(_7668 <= _18519))) + ((_7598[1] * _7599[1]) * float(_7668 <= _18597))) + ((_7598[2] * _7599[1]) * float(_7668 <= _18675))) + ((_7598[0] * _7599[2]) * float(_7668 <= _18762))) + ((_7598[1] * _7599[2]) * float(_7668 <= _18840))) + ((_7598[2] * _7599[2]) * float(_7668 <= _18918));
                                    _13005 = _18922;
                                }
                                else
                                {
                                    float _13007;
                                    if (_784.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7796 = floor(_7687);
                                        vec2 _7606 = _7687 - _7796;
                                        ivec2 _7818 = clamp(ivec2(_7796), ivec2(0), ivec2(_7684));
                                        float _12999;
                                        do
                                        {
                                            if (_7075 == 0u)
                                            {
                                                _12999 = texelFetch(CsmMap0, ivec3(_7818, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 1u)
                                            {
                                                _12999 = texelFetch(CsmMap1, ivec3(_7818, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 2u)
                                            {
                                                _12999 = texelFetch(CsmMap2, ivec3(_7818, 0).xy, 0).x;
                                                break;
                                            }
                                            _12999 = texelFetch(CsmMap3, ivec3(_7818, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18938 = clamp(ivec2(_7796) + ivec2(1, 0), ivec2(0), ivec2(_7684));
                                        float _19009;
                                        do
                                        {
                                            if (_7075 == 0u)
                                            {
                                                _19009 = texelFetch(CsmMap0, ivec3(_18938, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 1u)
                                            {
                                                _19009 = texelFetch(CsmMap1, ivec3(_18938, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 2u)
                                            {
                                                _19009 = texelFetch(CsmMap2, ivec3(_18938, 0).xy, 0).x;
                                                break;
                                            }
                                            _19009 = texelFetch(CsmMap3, ivec3(_18938, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19030 = clamp(ivec2(_7796) + ivec2(0, 1), ivec2(0), ivec2(_7684));
                                        float _19101;
                                        do
                                        {
                                            if (_7075 == 0u)
                                            {
                                                _19101 = texelFetch(CsmMap0, ivec3(_19030, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 1u)
                                            {
                                                _19101 = texelFetch(CsmMap1, ivec3(_19030, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 2u)
                                            {
                                                _19101 = texelFetch(CsmMap2, ivec3(_19030, 0).xy, 0).x;
                                                break;
                                            }
                                            _19101 = texelFetch(CsmMap3, ivec3(_19030, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19116 = clamp(ivec2(_7796) + ivec2(1), ivec2(0), ivec2(_7684));
                                        float _19187;
                                        do
                                        {
                                            if (_7075 == 0u)
                                            {
                                                _19187 = texelFetch(CsmMap0, ivec3(_19116, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 1u)
                                            {
                                                _19187 = texelFetch(CsmMap1, ivec3(_19116, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 2u)
                                            {
                                                _19187 = texelFetch(CsmMap2, ivec3(_19116, 0).xy, 0).x;
                                                break;
                                            }
                                            _19187 = texelFetch(CsmMap3, ivec3(_19116, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _13007 = (((((1.0 - _7606.x) * (1.0 - _7606.y)) * float(_7668 <= _12999)) + ((_7606.x * (1.0 - _7606.y)) * float(_7668 <= _19009))) + (((1.0 - _7606.x) * _7606.y) * float(_7668 <= _19101))) + ((_7606.x * _7606.y) * float(_7668 <= _19187));
                                    }
                                    else
                                    {
                                        ivec2 _7860 = clamp(ivec2(floor(_7681)), ivec2(0), ivec2(_7684));
                                        float _12995;
                                        do
                                        {
                                            if (_7075 == 0u)
                                            {
                                                _12995 = texelFetch(CsmMap0, ivec3(_7860, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 1u)
                                            {
                                                _12995 = texelFetch(CsmMap1, ivec3(_7860, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7075 == 2u)
                                            {
                                                _12995 = texelFetch(CsmMap2, ivec3(_7860, 0).xy, 0).x;
                                                break;
                                            }
                                            _12995 = texelFetch(CsmMap3, ivec3(_7860, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _13007 = float(_7668 <= _12995);
                                    }
                                    _13005 = _13007;
                                }
                                _13014 = _13005;
                                break;
                            } while(false);
                            _13015 = mix(_12984, _13014, clamp((i_viewDepth - (_784.Csm.cascades[_12964].splitFar - _7047)) / _7047, 0.0, 1.0));
                        }
                        else
                        {
                            _13015 = _12984;
                        }
                        _13016 = _13015;
                        break;
                    } while(false);
                    _13017 = _13016;
                    break;
                } while(false);
                _13042 = _12963 * _13017;
            }
            else
            {
                _13042 = _12963;
            }
            _13071 = _13042;
        }
        else
        {
            _13071 = vec3(0.0);
        }
        uvec3 _8089 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1683.ClusterGridData.tileSizePx)), uvec2(_1683.ClusterGridData.gridX - 1u, _1683.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1683.ClusterGridData.zNear)) * _1683.ClusterGridData.sliceScale) + _1683.ClusterGridData.sliceBias), 0.0, float(_1683.ClusterGridData.gridZ - 1u))));
        uint _8155 = (_8089.x + (_8089.y * _1683.ClusterGridData.gridX)) + ((_8089.z * _1683.ClusterGridData.gridX) * _1683.ClusterGridData.gridY);
        vec3 _13070;
        _13070 = _13071;
        mat4 _12636[6];
        mat4 _12656[6];
        vec3 _13665;
        for (uint _13069 = 0u; _13069 < LightGrid_1._data[_8155].count; _13070 = _13665, _13069++)
        {
            uint _6636 = LightGrid_1._data[_8155].offset + _13069;
            if (LightIndexList_1._data[_6636] < _1683.ClusterGridData.numPointLights)
            {
                vec3 _8170 = PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].position - i_worldPos;
                float _8172 = length(_8170);
                vec3 _8177 = _8170 / vec3(max(_8172, 9.9999997473787516355514526367188e-05));
                float _8199 = _8172 / PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].radius;
                float _8202 = _8199 * _8199;
                float _8207 = clamp(1.0 - (_8202 * _8202), 0.0, 1.0);
                vec3 _13607;
                do
                {
                    float _8242 = clamp(dot(_12960, _8177), 0.0, 1.0);
                    if (_8242 <= 0.0)
                    {
                        _13607 = vec3(0.0);
                        break;
                    }
                    vec3 _8251 = normalize(_5099 + _8177);
                    float _8257 = max(dot(_12960, _5099), 9.9999997473787516355514526367188e-05);
                    float _8262 = clamp(dot(_12960, _8251), 0.0, 1.0);
                    vec3 _8273 = mix(vec3(0.039999999105930328369140625), _12962, vec3(i_material.x));
                    float _8317 = clamp(1.0 - clamp(dot(_5099, _8251), 0.0, 1.0), 0.0, 1.0);
                    float _8320 = _8317 * _8317;
                    vec3 _8331 = _8273 + ((vec3(1.0) - _8273) * ((_8320 * _8320) * _8317));
                    float _8339 = max(_5128, 0.04500000178813934326171875);
                    float _8342 = _8339 * _8339;
                    float _8345 = _8342 * _8342;
                    float _8353 = max(((_8262 * _8262) * (_8345 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8367 = max(_5128, 0.04500000178813934326171875);
                    float _8374 = ((_8367 * _8367) * _8367) * _8367;
                    _13607 = ((((((vec3(1.0) - _8331) * (1.0 - i_material.x)) * _12962) * vec3(0.3183098733425140380859375)) + (_8331 * ((_8345 / ((3.1415927410125732421875 * _8353) * _8353)) * (0.5 / max((_8242 * sqrt(((_8257 * _8257) * (1.0 - _8374)) + _8374)) + (_8257 * sqrt(((_8242 * _8242) * (1.0 - _8374)) + _8374)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].intensity) * ((_8207 * _8207) / max(_8172 * _8172, 9.9999997473787516355514526367188e-05)))) * _8242;
                    break;
                } while(false);
                vec3 _13629;
                if (any(greaterThan(_13607, vec3(0.0))))
                {
                    float _13620;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].flags & 8u) == 0u)
                        {
                            _13620 = 1.0;
                            break;
                        }
                        float _13619;
                        do
                        {
                            if (_4991 < 0.5)
                            {
                                _13619 = 1.0;
                                break;
                            }
                            vec4 _12654 = _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].posType;
                            vec4 _12655 = _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].params;
                            _12656[0] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].vp[0u]);
                            _12656[1] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].vp[1u]);
                            _12656[2] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].vp[2u]);
                            _12656[3] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].vp[3u]);
                            _12656[4] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].vp[4u]);
                            _12656[5] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].vp[5u]);
                            float _8485 = length(i_worldPos - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].posType.xyz);
                            float _8495 = dot(_12960, i_worldPos - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].posType.xyz) / max(_8485, 9.9999997473787516355514526367188e-05);
                            vec3 _8513 = i_worldPos + (_12960 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8485) / _12655.z) * sqrt(clamp(1.0 - (_8495 * _8495), 0.0, 1.0)))));
                            vec3 _8518 = _8513 - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex].posType.xyz;
                            vec3 _8429 = _8518;
                            uint _13608;
                            if (_12654.w < 0.5)
                            {
                                vec3 _8431 = abs(_8518);
                                uint _13609;
                                if ((_8431.x >= _8431.y) && (_8431.x >= _8431.z))
                                {
                                    _13609 = (_8429.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13610;
                                    if (_8431.y >= _8431.z)
                                    {
                                        _13610 = (_8429.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13610 = (_8429.z > 0.0) ? 4u : 5u;
                                    }
                                    _13609 = _13610;
                                }
                                _13608 = _13609;
                            }
                            else
                            {
                                _13608 = 0u;
                            }
                            if (_13608 >= uint(_12655.y))
                            {
                                _13619 = 1.0;
                                break;
                            }
                            vec4 _8432 = vec4(_8513, 1.0) * _12656[_13608];
                            if (_8432.w <= _12655.x)
                            {
                                _13619 = 1.0;
                                break;
                            }
                            float _8587 = _8432.x / _8432.w;
                            float _8592 = _8432.y / _8432.w;
                            if ((_12654.w >= 0.5) && ((abs(_8587) > 1.0) || (abs(_8592) > 1.0)))
                            {
                                _13619 = 1.0;
                                break;
                            }
                            int _8612 = int(_12655.z);
                            int _8624 = clamp(int(roundEven((((clamp(_8587, -1.0, 1.0) * 0.5) + 0.5) * float(_8612)) - 0.5)), 0, _8612 - 1);
                            int _8636 = clamp(int(roundEven(((0.5 - (clamp(_8592, -1.0, 1.0) * 0.5)) * float(_8612)) - 0.5)), 0, _8612 - 1);
                            int _8640 = int(_13608) * _8612;
                            int _8644 = (_8640 + _8612) - 1;
                            float _8649 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8432.w);
                            int _8671 = clamp(_8624 + (-1), 0, _8612 - 1);
                            int _8683 = clamp(clamp(_8636 + (-1), 0, _8612 - 1) + _8640, _8640, _8644);
                            float _13615;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 0u)
                                {
                                    _13615 = texelFetch(PointShadowMap0, ivec3(_8671, _8683, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 1u)
                                {
                                    _13615 = texelFetch(PointShadowMap1, ivec3(_8671, _8683, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 2u)
                                {
                                    _13615 = texelFetch(PointShadowMap2, ivec3(_8671, _8683, 0).xy, 0).x;
                                    break;
                                }
                                _13615 = texelFetch(PointShadowMap3, ivec3(_8671, _8683, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17634 = clamp(_8624, 0, _8612 - 1);
                            int _17639 = clamp(clamp(_8636 + (-1), 0, _8612 - 1) + _8640, _8640, _8644);
                            float _17696;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 0u)
                                {
                                    _17696 = texelFetch(PointShadowMap0, ivec3(_17634, _17639, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 1u)
                                {
                                    _17696 = texelFetch(PointShadowMap1, ivec3(_17634, _17639, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 2u)
                                {
                                    _17696 = texelFetch(PointShadowMap2, ivec3(_17634, _17639, 0).xy, 0).x;
                                    break;
                                }
                                _17696 = texelFetch(PointShadowMap3, ivec3(_17634, _17639, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17715 = clamp(_8624 + 1, 0, _8612 - 1);
                            int _17720 = clamp(clamp(_8636 + (-1), 0, _8612 - 1) + _8640, _8640, _8644);
                            float _17777;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 0u)
                                {
                                    _17777 = texelFetch(PointShadowMap0, ivec3(_17715, _17720, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 1u)
                                {
                                    _17777 = texelFetch(PointShadowMap1, ivec3(_17715, _17720, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 2u)
                                {
                                    _17777 = texelFetch(PointShadowMap2, ivec3(_17715, _17720, 0).xy, 0).x;
                                    break;
                                }
                                _17777 = texelFetch(PointShadowMap3, ivec3(_17715, _17720, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17802 = clamp(_8624 + (-1), 0, _8612 - 1);
                            int _17807 = clamp(clamp(_8636, 0, _8612 - 1) + _8640, _8640, _8644);
                            float _17864;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 0u)
                                {
                                    _17864 = texelFetch(PointShadowMap0, ivec3(_17802, _17807, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 1u)
                                {
                                    _17864 = texelFetch(PointShadowMap1, ivec3(_17802, _17807, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 2u)
                                {
                                    _17864 = texelFetch(PointShadowMap2, ivec3(_17802, _17807, 0).xy, 0).x;
                                    break;
                                }
                                _17864 = texelFetch(PointShadowMap3, ivec3(_17802, _17807, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17881 = clamp(_8624, 0, _8612 - 1);
                            int _17886 = clamp(clamp(_8636, 0, _8612 - 1) + _8640, _8640, _8644);
                            float _17943;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 0u)
                                {
                                    _17943 = texelFetch(PointShadowMap0, ivec3(_17881, _17886, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 1u)
                                {
                                    _17943 = texelFetch(PointShadowMap1, ivec3(_17881, _17886, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 2u)
                                {
                                    _17943 = texelFetch(PointShadowMap2, ivec3(_17881, _17886, 0).xy, 0).x;
                                    break;
                                }
                                _17943 = texelFetch(PointShadowMap3, ivec3(_17881, _17886, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17960 = clamp(_8624 + 1, 0, _8612 - 1);
                            int _17965 = clamp(clamp(_8636, 0, _8612 - 1) + _8640, _8640, _8644);
                            float _18022;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 0u)
                                {
                                    _18022 = texelFetch(PointShadowMap0, ivec3(_17960, _17965, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 1u)
                                {
                                    _18022 = texelFetch(PointShadowMap1, ivec3(_17960, _17965, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 2u)
                                {
                                    _18022 = texelFetch(PointShadowMap2, ivec3(_17960, _17965, 0).xy, 0).x;
                                    break;
                                }
                                _18022 = texelFetch(PointShadowMap3, ivec3(_17960, _17965, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18050 = clamp(_8624 + (-1), 0, _8612 - 1);
                            int _18055 = clamp(clamp(_8636 + 1, 0, _8612 - 1) + _8640, _8640, _8644);
                            float _18112;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 0u)
                                {
                                    _18112 = texelFetch(PointShadowMap0, ivec3(_18050, _18055, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 1u)
                                {
                                    _18112 = texelFetch(PointShadowMap1, ivec3(_18050, _18055, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 2u)
                                {
                                    _18112 = texelFetch(PointShadowMap2, ivec3(_18050, _18055, 0).xy, 0).x;
                                    break;
                                }
                                _18112 = texelFetch(PointShadowMap3, ivec3(_18050, _18055, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18129 = clamp(_8624, 0, _8612 - 1);
                            int _18134 = clamp(clamp(_8636 + 1, 0, _8612 - 1) + _8640, _8640, _8644);
                            float _18191;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 0u)
                                {
                                    _18191 = texelFetch(PointShadowMap0, ivec3(_18129, _18134, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 1u)
                                {
                                    _18191 = texelFetch(PointShadowMap1, ivec3(_18129, _18134, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 2u)
                                {
                                    _18191 = texelFetch(PointShadowMap2, ivec3(_18129, _18134, 0).xy, 0).x;
                                    break;
                                }
                                _18191 = texelFetch(PointShadowMap3, ivec3(_18129, _18134, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18208 = clamp(_8624 + 1, 0, _8612 - 1);
                            int _18213 = clamp(clamp(_8636 + 1, 0, _8612 - 1) + _8640, _8640, _8644);
                            float _18270;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 0u)
                                {
                                    _18270 = texelFetch(PointShadowMap0, ivec3(_18208, _18213, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 1u)
                                {
                                    _18270 = texelFetch(PointShadowMap1, ivec3(_18208, _18213, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6636]].shadowIndex == 2u)
                                {
                                    _18270 = texelFetch(PointShadowMap2, ivec3(_18208, _18213, 0).xy, 0).x;
                                    break;
                                }
                                _18270 = texelFetch(PointShadowMap3, ivec3(_18208, _18213, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13619 = ((((((((float(_13615 >= (_8432.w - _8649)) + ((_17696 >= (_8432.w - _8649)) ? 2.0 : 0.0)) + float(_17777 >= (_8432.w - _8649))) + ((_17864 >= (_8432.w - _8649)) ? 2.0 : 0.0)) + ((_17943 >= (_8432.w - _8649)) ? 4.0 : 0.0)) + ((_18022 >= (_8432.w - _8649)) ? 2.0 : 0.0)) + float(_18112 >= (_8432.w - _8649))) + ((_18191 >= (_8432.w - _8649)) ? 2.0 : 0.0)) + float(_18270 >= (_8432.w - _8649))) * 0.0625;
                            break;
                        } while(false);
                        _13620 = _13619;
                        break;
                    } while(false);
                    _13629 = _13607 * _13620;
                }
                else
                {
                    _13629 = _13607;
                }
                _13665 = _13070 + _13629;
            }
            else
            {
                uint _6689 = LightIndexList_1._data[_6636] - _1683.ClusterGridData.numPointLights;
                vec3 _8802 = SpotLightsBuffer_1._data[_6689].position - i_worldPos;
                float _8804 = length(_8802);
                vec3 _8809 = _8802 / vec3(max(_8804, 9.9999997473787516355514526367188e-05));
                float _8843 = _8804 / SpotLightsBuffer_1._data[_6689].radius;
                float _8846 = _8843 * _8843;
                float _8851 = clamp(1.0 - (_8846 * _8846), 0.0, 1.0);
                float _8868 = clamp((dot(-_8809, SpotLightsBuffer_1._data[_6689].direction) * SpotLightsBuffer_1._data[_6689].spotScale) + SpotLightsBuffer_1._data[_6689].spotOffset, 0.0, 1.0);
                vec3 _13574;
                do
                {
                    float _8898 = clamp(dot(_12960, _8809), 0.0, 1.0);
                    if (_8898 <= 0.0)
                    {
                        _13574 = vec3(0.0);
                        break;
                    }
                    vec3 _8907 = normalize(_5099 + _8809);
                    float _8913 = max(dot(_12960, _5099), 9.9999997473787516355514526367188e-05);
                    float _8918 = clamp(dot(_12960, _8907), 0.0, 1.0);
                    vec3 _8929 = mix(vec3(0.039999999105930328369140625), _12962, vec3(i_material.x));
                    float _8973 = clamp(1.0 - clamp(dot(_5099, _8907), 0.0, 1.0), 0.0, 1.0);
                    float _8976 = _8973 * _8973;
                    vec3 _8987 = _8929 + ((vec3(1.0) - _8929) * ((_8976 * _8976) * _8973));
                    float _8995 = max(_5128, 0.04500000178813934326171875);
                    float _8998 = _8995 * _8995;
                    float _9001 = _8998 * _8998;
                    float _9009 = max(((_8918 * _8918) * (_9001 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _9023 = max(_5128, 0.04500000178813934326171875);
                    float _9030 = ((_9023 * _9023) * _9023) * _9023;
                    _13574 = ((((((vec3(1.0) - _8987) * (1.0 - i_material.x)) * _12962) * vec3(0.3183098733425140380859375)) + (_8987 * ((_9001 / ((3.1415927410125732421875 * _9009) * _9009)) * (0.5 / max((_8898 * sqrt(((_8913 * _8913) * (1.0 - _9030)) + _9030)) + (_8913 * sqrt(((_8898 * _8898) * (1.0 - _9030)) + _9030)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6689].color * SpotLightsBuffer_1._data[_6689].intensity) * (((_8851 * _8851) / max(_8804 * _8804, 9.9999997473787516355514526367188e-05)) * (_8868 * _8868)))) * _8898;
                    break;
                } while(false);
                vec3 _13596;
                if (any(greaterThan(_13574, vec3(0.0))))
                {
                    uint _6724 = LightIndexList_1._data[_6636] - _1683.ClusterGridData.numPointLights;
                    float _13587;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6636] - _1683.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13587 = 1.0;
                            break;
                        }
                        float _13586;
                        do
                        {
                            if (_4991 < 0.5)
                            {
                                _13586 = 1.0;
                                break;
                            }
                            vec4 _12634 = _1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].posType;
                            vec4 _12635 = _1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].params;
                            _12636[0] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].vp[0u]);
                            _12636[1] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].vp[1u]);
                            _12636[2] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].vp[2u]);
                            _12636[3] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].vp[3u]);
                            _12636[4] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].vp[4u]);
                            _12636[5] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].vp[5u]);
                            float _9141 = length(i_worldPos - _1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].posType.xyz);
                            float _9151 = dot(_12960, i_worldPos - _1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].posType.xyz) / max(_9141, 9.9999997473787516355514526367188e-05);
                            vec3 _9169 = i_worldPos + (_12960 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _9141) / _12635.z) * sqrt(clamp(1.0 - (_9151 * _9151), 0.0, 1.0)))));
                            vec3 _9174 = _9169 - _1301.PointShadows[SpotLightsBuffer_1._data[_6724].shadowIndex].posType.xyz;
                            vec3 _9085 = _9174;
                            uint _13575;
                            if (_12634.w < 0.5)
                            {
                                vec3 _9087 = abs(_9174);
                                uint _13576;
                                if ((_9087.x >= _9087.y) && (_9087.x >= _9087.z))
                                {
                                    _13576 = (_9085.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13577;
                                    if (_9087.y >= _9087.z)
                                    {
                                        _13577 = (_9085.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13577 = (_9085.z > 0.0) ? 4u : 5u;
                                    }
                                    _13576 = _13577;
                                }
                                _13575 = _13576;
                            }
                            else
                            {
                                _13575 = 0u;
                            }
                            if (_13575 >= uint(_12635.y))
                            {
                                _13586 = 1.0;
                                break;
                            }
                            vec4 _9088 = vec4(_9169, 1.0) * _12636[_13575];
                            if (_9088.w <= _12635.x)
                            {
                                _13586 = 1.0;
                                break;
                            }
                            float _9243 = _9088.x / _9088.w;
                            float _9248 = _9088.y / _9088.w;
                            if ((_12634.w >= 0.5) && ((abs(_9243) > 1.0) || (abs(_9248) > 1.0)))
                            {
                                _13586 = 1.0;
                                break;
                            }
                            int _9268 = int(_12635.z);
                            int _9280 = clamp(int(roundEven((((clamp(_9243, -1.0, 1.0) * 0.5) + 0.5) * float(_9268)) - 0.5)), 0, _9268 - 1);
                            int _9292 = clamp(int(roundEven(((0.5 - (clamp(_9248, -1.0, 1.0) * 0.5)) * float(_9268)) - 0.5)), 0, _9268 - 1);
                            int _9296 = int(_13575) * _9268;
                            int _9300 = (_9296 + _9268) - 1;
                            float _9305 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _9088.w);
                            int _9327 = clamp(_9280 + (-1), 0, _9268 - 1);
                            int _9339 = clamp(clamp(_9292 + (-1), 0, _9268 - 1) + _9296, _9296, _9300);
                            float _13582;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 0u)
                                {
                                    _13582 = texelFetch(PointShadowMap0, ivec3(_9327, _9339, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 1u)
                                {
                                    _13582 = texelFetch(PointShadowMap1, ivec3(_9327, _9339, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 2u)
                                {
                                    _13582 = texelFetch(PointShadowMap2, ivec3(_9327, _9339, 0).xy, 0).x;
                                    break;
                                }
                                _13582 = texelFetch(PointShadowMap3, ivec3(_9327, _9339, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16976 = clamp(_9280, 0, _9268 - 1);
                            int _16981 = clamp(clamp(_9292 + (-1), 0, _9268 - 1) + _9296, _9296, _9300);
                            float _17038;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 0u)
                                {
                                    _17038 = texelFetch(PointShadowMap0, ivec3(_16976, _16981, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 1u)
                                {
                                    _17038 = texelFetch(PointShadowMap1, ivec3(_16976, _16981, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 2u)
                                {
                                    _17038 = texelFetch(PointShadowMap2, ivec3(_16976, _16981, 0).xy, 0).x;
                                    break;
                                }
                                _17038 = texelFetch(PointShadowMap3, ivec3(_16976, _16981, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17057 = clamp(_9280 + 1, 0, _9268 - 1);
                            int _17062 = clamp(clamp(_9292 + (-1), 0, _9268 - 1) + _9296, _9296, _9300);
                            float _17119;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 0u)
                                {
                                    _17119 = texelFetch(PointShadowMap0, ivec3(_17057, _17062, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 1u)
                                {
                                    _17119 = texelFetch(PointShadowMap1, ivec3(_17057, _17062, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 2u)
                                {
                                    _17119 = texelFetch(PointShadowMap2, ivec3(_17057, _17062, 0).xy, 0).x;
                                    break;
                                }
                                _17119 = texelFetch(PointShadowMap3, ivec3(_17057, _17062, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17144 = clamp(_9280 + (-1), 0, _9268 - 1);
                            int _17149 = clamp(clamp(_9292, 0, _9268 - 1) + _9296, _9296, _9300);
                            float _17206;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 0u)
                                {
                                    _17206 = texelFetch(PointShadowMap0, ivec3(_17144, _17149, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 1u)
                                {
                                    _17206 = texelFetch(PointShadowMap1, ivec3(_17144, _17149, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 2u)
                                {
                                    _17206 = texelFetch(PointShadowMap2, ivec3(_17144, _17149, 0).xy, 0).x;
                                    break;
                                }
                                _17206 = texelFetch(PointShadowMap3, ivec3(_17144, _17149, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17223 = clamp(_9280, 0, _9268 - 1);
                            int _17228 = clamp(clamp(_9292, 0, _9268 - 1) + _9296, _9296, _9300);
                            float _17285;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 0u)
                                {
                                    _17285 = texelFetch(PointShadowMap0, ivec3(_17223, _17228, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 1u)
                                {
                                    _17285 = texelFetch(PointShadowMap1, ivec3(_17223, _17228, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 2u)
                                {
                                    _17285 = texelFetch(PointShadowMap2, ivec3(_17223, _17228, 0).xy, 0).x;
                                    break;
                                }
                                _17285 = texelFetch(PointShadowMap3, ivec3(_17223, _17228, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17302 = clamp(_9280 + 1, 0, _9268 - 1);
                            int _17307 = clamp(clamp(_9292, 0, _9268 - 1) + _9296, _9296, _9300);
                            float _17364;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 0u)
                                {
                                    _17364 = texelFetch(PointShadowMap0, ivec3(_17302, _17307, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 1u)
                                {
                                    _17364 = texelFetch(PointShadowMap1, ivec3(_17302, _17307, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 2u)
                                {
                                    _17364 = texelFetch(PointShadowMap2, ivec3(_17302, _17307, 0).xy, 0).x;
                                    break;
                                }
                                _17364 = texelFetch(PointShadowMap3, ivec3(_17302, _17307, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17392 = clamp(_9280 + (-1), 0, _9268 - 1);
                            int _17397 = clamp(clamp(_9292 + 1, 0, _9268 - 1) + _9296, _9296, _9300);
                            float _17454;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 0u)
                                {
                                    _17454 = texelFetch(PointShadowMap0, ivec3(_17392, _17397, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 1u)
                                {
                                    _17454 = texelFetch(PointShadowMap1, ivec3(_17392, _17397, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 2u)
                                {
                                    _17454 = texelFetch(PointShadowMap2, ivec3(_17392, _17397, 0).xy, 0).x;
                                    break;
                                }
                                _17454 = texelFetch(PointShadowMap3, ivec3(_17392, _17397, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17471 = clamp(_9280, 0, _9268 - 1);
                            int _17476 = clamp(clamp(_9292 + 1, 0, _9268 - 1) + _9296, _9296, _9300);
                            float _17533;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 0u)
                                {
                                    _17533 = texelFetch(PointShadowMap0, ivec3(_17471, _17476, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 1u)
                                {
                                    _17533 = texelFetch(PointShadowMap1, ivec3(_17471, _17476, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 2u)
                                {
                                    _17533 = texelFetch(PointShadowMap2, ivec3(_17471, _17476, 0).xy, 0).x;
                                    break;
                                }
                                _17533 = texelFetch(PointShadowMap3, ivec3(_17471, _17476, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17550 = clamp(_9280 + 1, 0, _9268 - 1);
                            int _17555 = clamp(clamp(_9292 + 1, 0, _9268 - 1) + _9296, _9296, _9300);
                            float _17612;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 0u)
                                {
                                    _17612 = texelFetch(PointShadowMap0, ivec3(_17550, _17555, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 1u)
                                {
                                    _17612 = texelFetch(PointShadowMap1, ivec3(_17550, _17555, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6724].shadowIndex == 2u)
                                {
                                    _17612 = texelFetch(PointShadowMap2, ivec3(_17550, _17555, 0).xy, 0).x;
                                    break;
                                }
                                _17612 = texelFetch(PointShadowMap3, ivec3(_17550, _17555, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13586 = ((((((((float(_13582 >= (_9088.w - _9305)) + ((_17038 >= (_9088.w - _9305)) ? 2.0 : 0.0)) + float(_17119 >= (_9088.w - _9305))) + ((_17206 >= (_9088.w - _9305)) ? 2.0 : 0.0)) + ((_17285 >= (_9088.w - _9305)) ? 4.0 : 0.0)) + ((_17364 >= (_9088.w - _9305)) ? 2.0 : 0.0)) + float(_17454 >= (_9088.w - _9305))) + ((_17533 >= (_9088.w - _9305)) ? 2.0 : 0.0)) + float(_17612 >= (_9088.w - _9305))) * 0.0625;
                            break;
                        } while(false);
                        _13587 = _13586;
                        break;
                    } while(false);
                    _13596 = _13574 * _13587;
                }
                else
                {
                    _13596 = _13574;
                }
                _13665 = _13070 + _13596;
            }
        }
        vec3 _5281 = (((((max(vec3(1.0) - _5185, vec3(0.0)) * (1.0 - i_material.x)) * _12962) * mix(max(_6408, vec3(0.0)) * _1900.Ibl.intensity, _5227.xyz, vec3(_4675.w))) * _6204) + ((_5185 * mix(max(_6495, vec3(0.0)) * _1900.Ibl.intensity, _5227.xyz, vec3(_4675.w))) * clamp((pow(_5139 + _6204, exp2(((-16.0) * _5128) - 1.0)) - 1.0) + _6204, 0.0, 1.0))) + _13070;
        vec3 _13421;
        if (_4907 == 0)
        {
            vec3 _13422;
            if (_4994 > 0u)
            {
                vec4 _12778 = SssProfiles_1._data[_4994].p0;
                vec4 _12779 = SssProfiles_1._data[_4994].p1;
                vec4 _12780 = SssProfiles_1._data[_4994].p2;
                vec4 _12781 = SssProfiles_1._data[_4994].p3;
                vec3 _13423;
                if ((_12778.x > 1.5) && (_12781.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5314 = -_1630.SunLight.direction;
                    bvec3 _5315 = bvec3(_1620.Globals.hasSun != 0u);
                    vec3 _5324 = _1630.SunLight.color * _1630.SunLight.intensity;
                    bvec3 _5325 = bvec3(_1620.Globals.hasSun != 0u);
                    vec3 _13420;
                    do
                    {
                        float _9459 = clamp(_12781.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9459 <= 0.001000000047497451305389404296875)
                        {
                            _13420 = _5281;
                            break;
                        }
                        float _9473 = clamp(_12780.w, 0.0, 1.0);
                        float _9492 = clamp(min(clamp((dot(_12960, vec3(_5315.x ? _5314.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5315.y ? _5314.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5315.z ? _5314.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9473) / (1.0 + _9473), 0.0, 1.0), clamp(dot(_5281, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12962 * vec3(_5325.x ? _5324.x : vec3(1.0).x, _5325.y ? _5324.y : vec3(1.0).y, _5325.z ? _5324.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9473 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9500 = mix(SssProfiles_1._data[_4994].p2.xyz, SssProfiles_1._data[_4994].p3.xyz, vec3(_9492 * 2.0));
                        vec3 _9507 = mix(SssProfiles_1._data[_4994].p3.xyz, SssProfiles_1._data[_4994].p4.xyz, vec3((_9492 - 0.5) * 2.0));
                        bvec3 _9508 = bvec3(_9492 < 0.5);
                        vec3 _9509 = vec3(_9508.x ? _9500.x : _9507.x, _9508.y ? _9500.y : _9507.y, _9508.z ? _9500.z : _9507.z);
                        _13420 = mix(_5281, _5281 * (_9509 / vec3(max(dot(_9509, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9459));
                        break;
                    } while(false);
                    _13423 = _13420;
                }
                else
                {
                    vec3 _13424;
                    if (_12778.x > 0.5)
                    {
                        vec3 _5355 = max(SssProfiles_1._data[_4994].p1.xyz, vec3(0.0));
                        float _5358 = max(_12778.z, 0.0);
                        float _5361 = max(_12778.w, 0.00999999977648258209228515625);
                        float _5364 = clamp(_12779.w, 0.0, 1.0);
                        float _5367 = max(_12780.w, 0.5);
                        float _5372 = clamp(_12778.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5375 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13425;
                        if (_5375 > 0.001000000047497451305389404296875)
                        {
                            vec3 _13287;
                            if (_1620.Globals.hasSun != 0u)
                            {
                                float _13210;
                                do
                                {
                                    if (i_sunFromRt > 1.5)
                                    {
                                        _13210 = 1.0;
                                        break;
                                    }
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _13210 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _13209;
                                    do
                                    {
                                        uint _13157;
                                        _13157 = 0u;
                                        uint _9593;
                                        for (; (_13157 < _784.Csm.cascadeCount) && (i_viewDepth > _784.Csm.cascades[_13157].splitFar); _13157 = _9593)
                                        {
                                            _9593 = _13157 + uint(1);
                                        }
                                        if (_13157 >= _784.Csm.cascadeCount)
                                        {
                                            _13209 = 1.0;
                                            break;
                                        }
                                        float _13177;
                                        do
                                        {
                                            vec4 _9727 = vec4(i_worldPos + (_12960 * (_784.Csm.normalBias * _784.Csm.cascades[_13157].texelWorldSize)), 1.0) * _784.Csm.cascades[_13157].viewProj;
                                            vec3 _9668 = _9727.xyz;
                                            if (any(greaterThan(abs(_9727.xy), vec2(1.0))) || (_9668.z > 1.0))
                                            {
                                                _13177 = 1.0;
                                                break;
                                            }
                                            float _9747 = _9668.z - (_784.Csm.depthBias / _784.Csm.cascades[_13157].depthRange);
                                            vec2 _9760 = vec2((_9668.x * 0.5) + 0.5, 0.5 - (_9668.y * 0.5)) * _784.Csm.shadowMapSize;
                                            int _9763 = int(_784.Csm.shadowMapSize) - 1;
                                            vec2 _9766 = _9760 - vec2(0.5);
                                            float _13168;
                                            if (_784.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9774 = floor(_9760);
                                                vec2 _9676 = _9766 - _9774;
                                                float _9677[3] = float[]((0.5 * (0.5 - _9676.x)) * (0.5 - _9676.x), 0.75 - (_9676.x * _9676.x), (0.5 * (0.5 + _9676.x)) * (0.5 + _9676.x));
                                                float _9678[3] = float[]((0.5 * (0.5 - _9676.y)) * (0.5 - _9676.y), 0.75 - (_9676.y * _9676.y), (0.5 * (0.5 + _9676.y)) * (0.5 + _9676.y));
                                                ivec2 _9844 = clamp(ivec2(_9774) + ivec2(-1), ivec2(0), ivec2(_9763));
                                                float _13173;
                                                do
                                                {
                                                    if (_13157 == 0u)
                                                    {
                                                        _13173 = texelFetch(CsmMap0, ivec3(_9844, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 1u)
                                                    {
                                                        _13173 = texelFetch(CsmMap1, ivec3(_9844, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 2u)
                                                    {
                                                        _13173 = texelFetch(CsmMap2, ivec3(_9844, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13173 = texelFetch(CsmMap3, ivec3(_9844, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16063 = clamp(ivec2(_9774) + ivec2(0, -1), ivec2(0), ivec2(_9763));
                                                float _16124;
                                                do
                                                {
                                                    if (_13157 == 0u)
                                                    {
                                                        _16124 = texelFetch(CsmMap0, ivec3(_16063, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 1u)
                                                    {
                                                        _16124 = texelFetch(CsmMap1, ivec3(_16063, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 2u)
                                                    {
                                                        _16124 = texelFetch(CsmMap2, ivec3(_16063, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16124 = texelFetch(CsmMap3, ivec3(_16063, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16143 = clamp(ivec2(_9774) + ivec2(1, -1), ivec2(0), ivec2(_9763));
                                                float _16204;
                                                do
                                                {
                                                    if (_13157 == 0u)
                                                    {
                                                        _16204 = texelFetch(CsmMap0, ivec3(_16143, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 1u)
                                                    {
                                                        _16204 = texelFetch(CsmMap1, ivec3(_16143, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 2u)
                                                    {
                                                        _16204 = texelFetch(CsmMap2, ivec3(_16143, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16204 = texelFetch(CsmMap3, ivec3(_16143, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16227 = clamp(ivec2(_9774) + ivec2(-1, 0), ivec2(0), ivec2(_9763));
                                                float _16288;
                                                do
                                                {
                                                    if (_13157 == 0u)
                                                    {
                                                        _16288 = texelFetch(CsmMap0, ivec3(_16227, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 1u)
                                                    {
                                                        _16288 = texelFetch(CsmMap1, ivec3(_16227, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 2u)
                                                    {
                                                        _16288 = texelFetch(CsmMap2, ivec3(_16227, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16288 = texelFetch(CsmMap3, ivec3(_16227, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16305 = clamp(ivec2(_9774), ivec2(0), ivec2(_9763));
                                                float _16366;
                                                do
                                                {
                                                    if (_13157 == 0u)
                                                    {
                                                        _16366 = texelFetch(CsmMap0, ivec3(_16305, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 1u)
                                                    {
                                                        _16366 = texelFetch(CsmMap1, ivec3(_16305, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 2u)
                                                    {
                                                        _16366 = texelFetch(CsmMap2, ivec3(_16305, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16366 = texelFetch(CsmMap3, ivec3(_16305, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16383 = clamp(ivec2(_9774) + ivec2(1, 0), ivec2(0), ivec2(_9763));
                                                float _16444;
                                                do
                                                {
                                                    if (_13157 == 0u)
                                                    {
                                                        _16444 = texelFetch(CsmMap0, ivec3(_16383, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 1u)
                                                    {
                                                        _16444 = texelFetch(CsmMap1, ivec3(_16383, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 2u)
                                                    {
                                                        _16444 = texelFetch(CsmMap2, ivec3(_16383, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16444 = texelFetch(CsmMap3, ivec3(_16383, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16470 = clamp(ivec2(_9774) + ivec2(-1, 1), ivec2(0), ivec2(_9763));
                                                float _16531;
                                                do
                                                {
                                                    if (_13157 == 0u)
                                                    {
                                                        _16531 = texelFetch(CsmMap0, ivec3(_16470, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 1u)
                                                    {
                                                        _16531 = texelFetch(CsmMap1, ivec3(_16470, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 2u)
                                                    {
                                                        _16531 = texelFetch(CsmMap2, ivec3(_16470, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16531 = texelFetch(CsmMap3, ivec3(_16470, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16548 = clamp(ivec2(_9774) + ivec2(0, 1), ivec2(0), ivec2(_9763));
                                                float _16609;
                                                do
                                                {
                                                    if (_13157 == 0u)
                                                    {
                                                        _16609 = texelFetch(CsmMap0, ivec3(_16548, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 1u)
                                                    {
                                                        _16609 = texelFetch(CsmMap1, ivec3(_16548, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 2u)
                                                    {
                                                        _16609 = texelFetch(CsmMap2, ivec3(_16548, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16609 = texelFetch(CsmMap3, ivec3(_16548, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16626 = clamp(ivec2(_9774) + ivec2(1), ivec2(0), ivec2(_9763));
                                                float _16687;
                                                do
                                                {
                                                    if (_13157 == 0u)
                                                    {
                                                        _16687 = texelFetch(CsmMap0, ivec3(_16626, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 1u)
                                                    {
                                                        _16687 = texelFetch(CsmMap1, ivec3(_16626, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13157 == 2u)
                                                    {
                                                        _16687 = texelFetch(CsmMap2, ivec3(_16626, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16687 = texelFetch(CsmMap3, ivec3(_16626, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16691 = (((((((((_9677[0] * _9678[0]) * float(_9747 <= _13173)) + ((_9677[1] * _9678[0]) * float(_9747 <= _16124))) + ((_9677[2] * _9678[0]) * float(_9747 <= _16204))) + ((_9677[0] * _9678[1]) * float(_9747 <= _16288))) + ((_9677[1] * _9678[1]) * float(_9747 <= _16366))) + ((_9677[2] * _9678[1]) * float(_9747 <= _16444))) + ((_9677[0] * _9678[2]) * float(_9747 <= _16531))) + ((_9677[1] * _9678[2]) * float(_9747 <= _16609))) + ((_9677[2] * _9678[2]) * float(_9747 <= _16687));
                                                _13168 = _16691;
                                            }
                                            else
                                            {
                                                float _13170;
                                                if (_784.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9875 = floor(_9766);
                                                    vec2 _9685 = _9766 - _9875;
                                                    ivec2 _9897 = clamp(ivec2(_9875), ivec2(0), ivec2(_9763));
                                                    float _13162;
                                                    do
                                                    {
                                                        if (_13157 == 0u)
                                                        {
                                                            _13162 = texelFetch(CsmMap0, ivec3(_9897, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 1u)
                                                        {
                                                            _13162 = texelFetch(CsmMap1, ivec3(_9897, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 2u)
                                                        {
                                                            _13162 = texelFetch(CsmMap2, ivec3(_9897, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13162 = texelFetch(CsmMap3, ivec3(_9897, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16707 = clamp(ivec2(_9875) + ivec2(1, 0), ivec2(0), ivec2(_9763));
                                                    float _16778;
                                                    do
                                                    {
                                                        if (_13157 == 0u)
                                                        {
                                                            _16778 = texelFetch(CsmMap0, ivec3(_16707, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 1u)
                                                        {
                                                            _16778 = texelFetch(CsmMap1, ivec3(_16707, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 2u)
                                                        {
                                                            _16778 = texelFetch(CsmMap2, ivec3(_16707, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16778 = texelFetch(CsmMap3, ivec3(_16707, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16799 = clamp(ivec2(_9875) + ivec2(0, 1), ivec2(0), ivec2(_9763));
                                                    float _16870;
                                                    do
                                                    {
                                                        if (_13157 == 0u)
                                                        {
                                                            _16870 = texelFetch(CsmMap0, ivec3(_16799, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 1u)
                                                        {
                                                            _16870 = texelFetch(CsmMap1, ivec3(_16799, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 2u)
                                                        {
                                                            _16870 = texelFetch(CsmMap2, ivec3(_16799, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16870 = texelFetch(CsmMap3, ivec3(_16799, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16885 = clamp(ivec2(_9875) + ivec2(1), ivec2(0), ivec2(_9763));
                                                    float _16956;
                                                    do
                                                    {
                                                        if (_13157 == 0u)
                                                        {
                                                            _16956 = texelFetch(CsmMap0, ivec3(_16885, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 1u)
                                                        {
                                                            _16956 = texelFetch(CsmMap1, ivec3(_16885, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 2u)
                                                        {
                                                            _16956 = texelFetch(CsmMap2, ivec3(_16885, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16956 = texelFetch(CsmMap3, ivec3(_16885, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _13170 = (((((1.0 - _9685.x) * (1.0 - _9685.y)) * float(_9747 <= _13162)) + ((_9685.x * (1.0 - _9685.y)) * float(_9747 <= _16778))) + (((1.0 - _9685.x) * _9685.y) * float(_9747 <= _16870))) + ((_9685.x * _9685.y) * float(_9747 <= _16956));
                                                }
                                                else
                                                {
                                                    ivec2 _9939 = clamp(ivec2(floor(_9760)), ivec2(0), ivec2(_9763));
                                                    float _13158;
                                                    do
                                                    {
                                                        if (_13157 == 0u)
                                                        {
                                                            _13158 = texelFetch(CsmMap0, ivec3(_9939, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 1u)
                                                        {
                                                            _13158 = texelFetch(CsmMap1, ivec3(_9939, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13157 == 2u)
                                                        {
                                                            _13158 = texelFetch(CsmMap2, ivec3(_9939, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13158 = texelFetch(CsmMap3, ivec3(_9939, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _13170 = float(_9747 <= _13158);
                                                }
                                                _13168 = _13170;
                                            }
                                            _13177 = _13168;
                                            break;
                                        } while(false);
                                        float _9626 = _784.Csm.blendFraction * (_784.Csm.cascades[_13157].splitFar - _784.Csm.cascades[_13157].splitNear);
                                        float _13208;
                                        if ((((_13157 + 1u) < _784.Csm.cascadeCount) && (_9626 > 0.0)) && (i_viewDepth > (_784.Csm.cascades[_13157].splitFar - _9626)))
                                        {
                                            uint _9654 = _13157 + 1u;
                                            float _13207;
                                            do
                                            {
                                                vec4 _10227 = vec4(i_worldPos + (_12960 * (_784.Csm.normalBias * _784.Csm.cascades[_9654].texelWorldSize)), 1.0) * _784.Csm.cascades[_9654].viewProj;
                                                vec3 _10168 = _10227.xyz;
                                                if (any(greaterThan(abs(_10227.xy), vec2(1.0))) || (_10168.z > 1.0))
                                                {
                                                    _13207 = 1.0;
                                                    break;
                                                }
                                                float _10247 = _10168.z - (_784.Csm.depthBias / _784.Csm.cascades[_9654].depthRange);
                                                vec2 _10260 = vec2((_10168.x * 0.5) + 0.5, 0.5 - (_10168.y * 0.5)) * _784.Csm.shadowMapSize;
                                                int _10263 = int(_784.Csm.shadowMapSize) - 1;
                                                vec2 _10266 = _10260 - vec2(0.5);
                                                float _13198;
                                                if (_784.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _10274 = floor(_10260);
                                                    vec2 _10176 = _10266 - _10274;
                                                    float _10177[3] = float[]((0.5 * (0.5 - _10176.x)) * (0.5 - _10176.x), 0.75 - (_10176.x * _10176.x), (0.5 * (0.5 + _10176.x)) * (0.5 + _10176.x));
                                                    float _10178[3] = float[]((0.5 * (0.5 - _10176.y)) * (0.5 - _10176.y), 0.75 - (_10176.y * _10176.y), (0.5 * (0.5 + _10176.y)) * (0.5 + _10176.y));
                                                    ivec2 _10344 = clamp(ivec2(_10274) + ivec2(-1), ivec2(0), ivec2(_10263));
                                                    float _13203;
                                                    do
                                                    {
                                                        if (_9654 == 0u)
                                                        {
                                                            _13203 = texelFetch(CsmMap0, ivec3(_10344, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 1u)
                                                        {
                                                            _13203 = texelFetch(CsmMap1, ivec3(_10344, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 2u)
                                                        {
                                                            _13203 = texelFetch(CsmMap2, ivec3(_10344, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13203 = texelFetch(CsmMap3, ivec3(_10344, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15148 = clamp(ivec2(_10274) + ivec2(0, -1), ivec2(0), ivec2(_10263));
                                                    float _15209;
                                                    do
                                                    {
                                                        if (_9654 == 0u)
                                                        {
                                                            _15209 = texelFetch(CsmMap0, ivec3(_15148, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 1u)
                                                        {
                                                            _15209 = texelFetch(CsmMap1, ivec3(_15148, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 2u)
                                                        {
                                                            _15209 = texelFetch(CsmMap2, ivec3(_15148, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15209 = texelFetch(CsmMap3, ivec3(_15148, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15228 = clamp(ivec2(_10274) + ivec2(1, -1), ivec2(0), ivec2(_10263));
                                                    float _15289;
                                                    do
                                                    {
                                                        if (_9654 == 0u)
                                                        {
                                                            _15289 = texelFetch(CsmMap0, ivec3(_15228, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 1u)
                                                        {
                                                            _15289 = texelFetch(CsmMap1, ivec3(_15228, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 2u)
                                                        {
                                                            _15289 = texelFetch(CsmMap2, ivec3(_15228, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15289 = texelFetch(CsmMap3, ivec3(_15228, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15312 = clamp(ivec2(_10274) + ivec2(-1, 0), ivec2(0), ivec2(_10263));
                                                    float _15373;
                                                    do
                                                    {
                                                        if (_9654 == 0u)
                                                        {
                                                            _15373 = texelFetch(CsmMap0, ivec3(_15312, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 1u)
                                                        {
                                                            _15373 = texelFetch(CsmMap1, ivec3(_15312, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 2u)
                                                        {
                                                            _15373 = texelFetch(CsmMap2, ivec3(_15312, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15373 = texelFetch(CsmMap3, ivec3(_15312, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15390 = clamp(ivec2(_10274), ivec2(0), ivec2(_10263));
                                                    float _15451;
                                                    do
                                                    {
                                                        if (_9654 == 0u)
                                                        {
                                                            _15451 = texelFetch(CsmMap0, ivec3(_15390, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 1u)
                                                        {
                                                            _15451 = texelFetch(CsmMap1, ivec3(_15390, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 2u)
                                                        {
                                                            _15451 = texelFetch(CsmMap2, ivec3(_15390, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15451 = texelFetch(CsmMap3, ivec3(_15390, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15468 = clamp(ivec2(_10274) + ivec2(1, 0), ivec2(0), ivec2(_10263));
                                                    float _15529;
                                                    do
                                                    {
                                                        if (_9654 == 0u)
                                                        {
                                                            _15529 = texelFetch(CsmMap0, ivec3(_15468, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 1u)
                                                        {
                                                            _15529 = texelFetch(CsmMap1, ivec3(_15468, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 2u)
                                                        {
                                                            _15529 = texelFetch(CsmMap2, ivec3(_15468, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15529 = texelFetch(CsmMap3, ivec3(_15468, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15555 = clamp(ivec2(_10274) + ivec2(-1, 1), ivec2(0), ivec2(_10263));
                                                    float _15616;
                                                    do
                                                    {
                                                        if (_9654 == 0u)
                                                        {
                                                            _15616 = texelFetch(CsmMap0, ivec3(_15555, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 1u)
                                                        {
                                                            _15616 = texelFetch(CsmMap1, ivec3(_15555, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 2u)
                                                        {
                                                            _15616 = texelFetch(CsmMap2, ivec3(_15555, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15616 = texelFetch(CsmMap3, ivec3(_15555, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15633 = clamp(ivec2(_10274) + ivec2(0, 1), ivec2(0), ivec2(_10263));
                                                    float _15694;
                                                    do
                                                    {
                                                        if (_9654 == 0u)
                                                        {
                                                            _15694 = texelFetch(CsmMap0, ivec3(_15633, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 1u)
                                                        {
                                                            _15694 = texelFetch(CsmMap1, ivec3(_15633, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 2u)
                                                        {
                                                            _15694 = texelFetch(CsmMap2, ivec3(_15633, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15694 = texelFetch(CsmMap3, ivec3(_15633, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15711 = clamp(ivec2(_10274) + ivec2(1), ivec2(0), ivec2(_10263));
                                                    float _15772;
                                                    do
                                                    {
                                                        if (_9654 == 0u)
                                                        {
                                                            _15772 = texelFetch(CsmMap0, ivec3(_15711, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 1u)
                                                        {
                                                            _15772 = texelFetch(CsmMap1, ivec3(_15711, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9654 == 2u)
                                                        {
                                                            _15772 = texelFetch(CsmMap2, ivec3(_15711, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15772 = texelFetch(CsmMap3, ivec3(_15711, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15776 = (((((((((_10177[0] * _10178[0]) * float(_10247 <= _13203)) + ((_10177[1] * _10178[0]) * float(_10247 <= _15209))) + ((_10177[2] * _10178[0]) * float(_10247 <= _15289))) + ((_10177[0] * _10178[1]) * float(_10247 <= _15373))) + ((_10177[1] * _10178[1]) * float(_10247 <= _15451))) + ((_10177[2] * _10178[1]) * float(_10247 <= _15529))) + ((_10177[0] * _10178[2]) * float(_10247 <= _15616))) + ((_10177[1] * _10178[2]) * float(_10247 <= _15694))) + ((_10177[2] * _10178[2]) * float(_10247 <= _15772));
                                                    _13198 = _15776;
                                                }
                                                else
                                                {
                                                    float _13200;
                                                    if (_784.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10375 = floor(_10266);
                                                        vec2 _10185 = _10266 - _10375;
                                                        ivec2 _10397 = clamp(ivec2(_10375), ivec2(0), ivec2(_10263));
                                                        float _13192;
                                                        do
                                                        {
                                                            if (_9654 == 0u)
                                                            {
                                                                _13192 = texelFetch(CsmMap0, ivec3(_10397, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 1u)
                                                            {
                                                                _13192 = texelFetch(CsmMap1, ivec3(_10397, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 2u)
                                                            {
                                                                _13192 = texelFetch(CsmMap2, ivec3(_10397, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _13192 = texelFetch(CsmMap3, ivec3(_10397, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15792 = clamp(ivec2(_10375) + ivec2(1, 0), ivec2(0), ivec2(_10263));
                                                        float _15863;
                                                        do
                                                        {
                                                            if (_9654 == 0u)
                                                            {
                                                                _15863 = texelFetch(CsmMap0, ivec3(_15792, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 1u)
                                                            {
                                                                _15863 = texelFetch(CsmMap1, ivec3(_15792, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 2u)
                                                            {
                                                                _15863 = texelFetch(CsmMap2, ivec3(_15792, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15863 = texelFetch(CsmMap3, ivec3(_15792, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15884 = clamp(ivec2(_10375) + ivec2(0, 1), ivec2(0), ivec2(_10263));
                                                        float _15955;
                                                        do
                                                        {
                                                            if (_9654 == 0u)
                                                            {
                                                                _15955 = texelFetch(CsmMap0, ivec3(_15884, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 1u)
                                                            {
                                                                _15955 = texelFetch(CsmMap1, ivec3(_15884, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 2u)
                                                            {
                                                                _15955 = texelFetch(CsmMap2, ivec3(_15884, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15955 = texelFetch(CsmMap3, ivec3(_15884, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15970 = clamp(ivec2(_10375) + ivec2(1), ivec2(0), ivec2(_10263));
                                                        float _16041;
                                                        do
                                                        {
                                                            if (_9654 == 0u)
                                                            {
                                                                _16041 = texelFetch(CsmMap0, ivec3(_15970, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 1u)
                                                            {
                                                                _16041 = texelFetch(CsmMap1, ivec3(_15970, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 2u)
                                                            {
                                                                _16041 = texelFetch(CsmMap2, ivec3(_15970, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _16041 = texelFetch(CsmMap3, ivec3(_15970, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _13200 = (((((1.0 - _10185.x) * (1.0 - _10185.y)) * float(_10247 <= _13192)) + ((_10185.x * (1.0 - _10185.y)) * float(_10247 <= _15863))) + (((1.0 - _10185.x) * _10185.y) * float(_10247 <= _15955))) + ((_10185.x * _10185.y) * float(_10247 <= _16041));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10439 = clamp(ivec2(floor(_10260)), ivec2(0), ivec2(_10263));
                                                        float _13188;
                                                        do
                                                        {
                                                            if (_9654 == 0u)
                                                            {
                                                                _13188 = texelFetch(CsmMap0, ivec3(_10439, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 1u)
                                                            {
                                                                _13188 = texelFetch(CsmMap1, ivec3(_10439, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9654 == 2u)
                                                            {
                                                                _13188 = texelFetch(CsmMap2, ivec3(_10439, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _13188 = texelFetch(CsmMap3, ivec3(_10439, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _13200 = float(_10247 <= _13188);
                                                    }
                                                    _13198 = _13200;
                                                }
                                                _13207 = _13198;
                                                break;
                                            } while(false);
                                            _13208 = mix(_13177, _13207, clamp((i_viewDepth - (_784.Csm.cascades[_13157].splitFar - _9626)) / _9626, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _13208 = _13177;
                                        }
                                        _13209 = _13208;
                                        break;
                                    } while(false);
                                    _13210 = _13209;
                                    break;
                                } while(false);
                                vec3 _5399 = -_1630.SunLight.direction;
                                vec3 _5406 = (_1630.SunLight.color * _1630.SunLight.intensity) * ((_4991 > 0.5) ? _13210 : 1.0);
                                vec3 _13259;
                                if (_5358 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10731 = (_12960 * _5364) - _1630.SunLight.direction;
                                    float _10734 = dot(_10731, _10731);
                                    vec3 _10740 = _10731 * inversesqrt(_10734);
                                    bvec3 _10742 = bvec3(_10734 > 9.9999999392252902907785028219223e-09);
                                    _13259 = ((((_5406 * _12962) * _5355) * pow(clamp(dot(_5099, -vec3(_10742.x ? _10740.x : _5399.x, _10742.y ? _10740.y : _5399.y, _10742.z ? _10740.z : _5399.z)), 0.0, 1.0), max(_5367, 0.5))) * max(_5358, 0.0)) * exp(-max(_5361, 0.0));
                                }
                                else
                                {
                                    _13259 = vec3(0.0);
                                }
                                float _10698 = dot(_12960, _5399);
                                _13287 = _13259 + ((((_5406 * _12962) * _5355) * ((max(0.0, (_10698 + _5372) / (1.0 + _5372)) - max(0.0, _10698)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _13287 = vec3(0.0);
                            }
                            uvec3 _10771 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1683.ClusterGridData.tileSizePx)), uvec2(_1683.ClusterGridData.gridX - 1u, _1683.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1683.ClusterGridData.zNear)) * _1683.ClusterGridData.sliceScale) + _1683.ClusterGridData.sliceBias), 0.0, float(_1683.ClusterGridData.gridZ - 1u))));
                            uint _10837 = (_10771.x + (_10771.y * _1683.ClusterGridData.gridX)) + ((_10771.z * _1683.ClusterGridData.gridX) * _1683.ClusterGridData.gridY);
                            vec3 _13286;
                            _13286 = _13287;
                            mat4 _12586[6];
                            mat4 _12596[6];
                            vec3 _13733;
                            for (uint _13285 = 0u; _13285 < LightGrid_1._data[_10837].count; _13286 = _13733, _13285++)
                            {
                                uint _5475 = LightGrid_1._data[_10837].offset + _13285;
                                if (LightIndexList_1._data[_5475] < _1683.ClusterGridData.numPointLights)
                                {
                                    vec3 _5505 = PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].position - i_worldPos;
                                    float _5507 = length(_5505);
                                    vec3 _5512 = _5505 / vec3(max(_5507, 9.9999997473787516355514526367188e-05));
                                    float _10845 = _5507 / PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].radius;
                                    float _10848 = _10845 * _10845;
                                    float _10853 = clamp(1.0 - (_10848 * _10848), 0.0, 1.0);
                                    float _10861 = (_10853 * _10853) / max(_5507 * _5507, 9.9999997473787516355514526367188e-05);
                                    vec3 _13734;
                                    if (_10861 > 0.0)
                                    {
                                        float _13372;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].flags & 8u) == 0u)
                                            {
                                                _13372 = 1.0;
                                                break;
                                            }
                                            float _13371;
                                            do
                                            {
                                                if (_4991 < 0.5)
                                                {
                                                    _13371 = 1.0;
                                                    break;
                                                }
                                                vec4 _12594 = _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].posType;
                                                vec4 _12595 = _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].params;
                                                _12596[0] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].vp[0u]);
                                                _12596[1] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].vp[1u]);
                                                _12596[2] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].vp[2u]);
                                                _12596[3] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].vp[3u]);
                                                _12596[4] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].vp[4u]);
                                                _12596[5] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].vp[5u]);
                                                float _10945 = length(i_worldPos - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].posType.xyz);
                                                float _10955 = dot(_12960, i_worldPos - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].posType.xyz) / max(_10945, 9.9999997473787516355514526367188e-05);
                                                vec3 _10973 = i_worldPos + (_12960 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10945) / _12595.z) * sqrt(clamp(1.0 - (_10955 * _10955), 0.0, 1.0)))));
                                                vec3 _10978 = _10973 - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex].posType.xyz;
                                                vec3 _10889 = _10978;
                                                uint _13360;
                                                if (_12594.w < 0.5)
                                                {
                                                    vec3 _10891 = abs(_10978);
                                                    uint _13361;
                                                    if ((_10891.x >= _10891.y) && (_10891.x >= _10891.z))
                                                    {
                                                        _13361 = (_10889.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13362;
                                                        if (_10891.y >= _10891.z)
                                                        {
                                                            _13362 = (_10889.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13362 = (_10889.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13361 = _13362;
                                                    }
                                                    _13360 = _13361;
                                                }
                                                else
                                                {
                                                    _13360 = 0u;
                                                }
                                                if (_13360 >= uint(_12595.y))
                                                {
                                                    _13371 = 1.0;
                                                    break;
                                                }
                                                vec4 _10892 = vec4(_10973, 1.0) * _12596[_13360];
                                                if (_10892.w <= _12595.x)
                                                {
                                                    _13371 = 1.0;
                                                    break;
                                                }
                                                float _11047 = _10892.x / _10892.w;
                                                float _11052 = _10892.y / _10892.w;
                                                if ((_12594.w >= 0.5) && ((abs(_11047) > 1.0) || (abs(_11052) > 1.0)))
                                                {
                                                    _13371 = 1.0;
                                                    break;
                                                }
                                                int _11072 = int(_12595.z);
                                                int _11084 = clamp(int(roundEven((((clamp(_11047, -1.0, 1.0) * 0.5) + 0.5) * float(_11072)) - 0.5)), 0, _11072 - 1);
                                                int _11096 = clamp(int(roundEven(((0.5 - (clamp(_11052, -1.0, 1.0) * 0.5)) * float(_11072)) - 0.5)), 0, _11072 - 1);
                                                int _11100 = int(_13360) * _11072;
                                                int _11104 = (_11100 + _11072) - 1;
                                                float _11109 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10892.w);
                                                int _11131 = clamp(_11084 + (-1), 0, _11072 - 1);
                                                int _11143 = clamp(clamp(_11096 + (-1), 0, _11072 - 1) + _11100, _11100, _11104);
                                                float _13367;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 0u)
                                                    {
                                                        _13367 = texelFetch(PointShadowMap0, ivec3(_11131, _11143, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 1u)
                                                    {
                                                        _13367 = texelFetch(PointShadowMap1, ivec3(_11131, _11143, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 2u)
                                                    {
                                                        _13367 = texelFetch(PointShadowMap2, ivec3(_11131, _11143, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13367 = texelFetch(PointShadowMap3, ivec3(_11131, _11143, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14488 = clamp(_11084, 0, _11072 - 1);
                                                int _14493 = clamp(clamp(_11096 + (-1), 0, _11072 - 1) + _11100, _11100, _11104);
                                                float _14550;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 0u)
                                                    {
                                                        _14550 = texelFetch(PointShadowMap0, ivec3(_14488, _14493, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 1u)
                                                    {
                                                        _14550 = texelFetch(PointShadowMap1, ivec3(_14488, _14493, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 2u)
                                                    {
                                                        _14550 = texelFetch(PointShadowMap2, ivec3(_14488, _14493, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14550 = texelFetch(PointShadowMap3, ivec3(_14488, _14493, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14569 = clamp(_11084 + 1, 0, _11072 - 1);
                                                int _14574 = clamp(clamp(_11096 + (-1), 0, _11072 - 1) + _11100, _11100, _11104);
                                                float _14631;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 0u)
                                                    {
                                                        _14631 = texelFetch(PointShadowMap0, ivec3(_14569, _14574, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 1u)
                                                    {
                                                        _14631 = texelFetch(PointShadowMap1, ivec3(_14569, _14574, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 2u)
                                                    {
                                                        _14631 = texelFetch(PointShadowMap2, ivec3(_14569, _14574, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14631 = texelFetch(PointShadowMap3, ivec3(_14569, _14574, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14656 = clamp(_11084 + (-1), 0, _11072 - 1);
                                                int _14661 = clamp(clamp(_11096, 0, _11072 - 1) + _11100, _11100, _11104);
                                                float _14718;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 0u)
                                                    {
                                                        _14718 = texelFetch(PointShadowMap0, ivec3(_14656, _14661, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 1u)
                                                    {
                                                        _14718 = texelFetch(PointShadowMap1, ivec3(_14656, _14661, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 2u)
                                                    {
                                                        _14718 = texelFetch(PointShadowMap2, ivec3(_14656, _14661, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14718 = texelFetch(PointShadowMap3, ivec3(_14656, _14661, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14735 = clamp(_11084, 0, _11072 - 1);
                                                int _14740 = clamp(clamp(_11096, 0, _11072 - 1) + _11100, _11100, _11104);
                                                float _14797;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 0u)
                                                    {
                                                        _14797 = texelFetch(PointShadowMap0, ivec3(_14735, _14740, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 1u)
                                                    {
                                                        _14797 = texelFetch(PointShadowMap1, ivec3(_14735, _14740, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 2u)
                                                    {
                                                        _14797 = texelFetch(PointShadowMap2, ivec3(_14735, _14740, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14797 = texelFetch(PointShadowMap3, ivec3(_14735, _14740, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14814 = clamp(_11084 + 1, 0, _11072 - 1);
                                                int _14819 = clamp(clamp(_11096, 0, _11072 - 1) + _11100, _11100, _11104);
                                                float _14876;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 0u)
                                                    {
                                                        _14876 = texelFetch(PointShadowMap0, ivec3(_14814, _14819, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 1u)
                                                    {
                                                        _14876 = texelFetch(PointShadowMap1, ivec3(_14814, _14819, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 2u)
                                                    {
                                                        _14876 = texelFetch(PointShadowMap2, ivec3(_14814, _14819, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14876 = texelFetch(PointShadowMap3, ivec3(_14814, _14819, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14904 = clamp(_11084 + (-1), 0, _11072 - 1);
                                                int _14909 = clamp(clamp(_11096 + 1, 0, _11072 - 1) + _11100, _11100, _11104);
                                                float _14966;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 0u)
                                                    {
                                                        _14966 = texelFetch(PointShadowMap0, ivec3(_14904, _14909, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 1u)
                                                    {
                                                        _14966 = texelFetch(PointShadowMap1, ivec3(_14904, _14909, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 2u)
                                                    {
                                                        _14966 = texelFetch(PointShadowMap2, ivec3(_14904, _14909, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14966 = texelFetch(PointShadowMap3, ivec3(_14904, _14909, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14983 = clamp(_11084, 0, _11072 - 1);
                                                int _14988 = clamp(clamp(_11096 + 1, 0, _11072 - 1) + _11100, _11100, _11104);
                                                float _15045;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 0u)
                                                    {
                                                        _15045 = texelFetch(PointShadowMap0, ivec3(_14983, _14988, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 1u)
                                                    {
                                                        _15045 = texelFetch(PointShadowMap1, ivec3(_14983, _14988, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 2u)
                                                    {
                                                        _15045 = texelFetch(PointShadowMap2, ivec3(_14983, _14988, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15045 = texelFetch(PointShadowMap3, ivec3(_14983, _14988, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _15062 = clamp(_11084 + 1, 0, _11072 - 1);
                                                int _15067 = clamp(clamp(_11096 + 1, 0, _11072 - 1) + _11100, _11100, _11104);
                                                float _15124;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 0u)
                                                    {
                                                        _15124 = texelFetch(PointShadowMap0, ivec3(_15062, _15067, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 1u)
                                                    {
                                                        _15124 = texelFetch(PointShadowMap1, ivec3(_15062, _15067, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].shadowIndex == 2u)
                                                    {
                                                        _15124 = texelFetch(PointShadowMap2, ivec3(_15062, _15067, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15124 = texelFetch(PointShadowMap3, ivec3(_15062, _15067, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13371 = ((((((((float(_13367 >= (_10892.w - _11109)) + ((_14550 >= (_10892.w - _11109)) ? 2.0 : 0.0)) + float(_14631 >= (_10892.w - _11109))) + ((_14718 >= (_10892.w - _11109)) ? 2.0 : 0.0)) + ((_14797 >= (_10892.w - _11109)) ? 4.0 : 0.0)) + ((_14876 >= (_10892.w - _11109)) ? 2.0 : 0.0)) + float(_14966 >= (_10892.w - _11109))) + ((_15045 >= (_10892.w - _11109)) ? 2.0 : 0.0)) + float(_15124 >= (_10892.w - _11109))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13372 = _13371;
                                            break;
                                        } while(false);
                                        vec3 _5543 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5475]].intensity) * _10861) * (((_5358 > 0.001000000047497451305389404296875) && (_4991 > 0.5)) ? _13372 : 1.0);
                                        vec3 _13389;
                                        if (_5358 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11311 = _5512 + (_12960 * _5364);
                                            float _11314 = dot(_11311, _11311);
                                            vec3 _11320 = _11311 * inversesqrt(_11314);
                                            bvec3 _11322 = bvec3(_11314 > 9.9999999392252902907785028219223e-09);
                                            _13389 = ((((_5543 * _12962) * _5355) * pow(clamp(dot(_5099, -vec3(_11322.x ? _11320.x : _5512.x, _11322.y ? _11320.y : _5512.y, _11322.z ? _11320.z : _5512.z)), 0.0, 1.0), max(_5367, 0.5))) * max(_5358, 0.0)) * exp(-max(_5361, 0.0));
                                        }
                                        else
                                        {
                                            _13389 = vec3(0.0);
                                        }
                                        float _11278 = dot(_12960, _5512);
                                        _13734 = _13286 + (_13389 + ((((_5543 * _12962) * _5355) * ((max(0.0, (_11278 + _5372) / (1.0 + _5372)) - max(0.0, _11278)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13734 = _13286;
                                    }
                                    _13733 = _13734;
                                }
                                else
                                {
                                    uint _5562 = LightIndexList_1._data[_5475] - _1683.ClusterGridData.numPointLights;
                                    vec3 _5589 = SpotLightsBuffer_1._data[_5562].position - i_worldPos;
                                    float _5591 = length(_5589);
                                    vec3 _5596 = _5589 / vec3(max(_5591, 9.9999997473787516355514526367188e-05));
                                    float _11354 = _5591 / SpotLightsBuffer_1._data[_5562].radius;
                                    float _11357 = _11354 * _11354;
                                    float _11362 = clamp(1.0 - (_11357 * _11357), 0.0, 1.0);
                                    float _11379 = clamp((dot(-_5596, SpotLightsBuffer_1._data[_5562].direction) * SpotLightsBuffer_1._data[_5562].spotScale) + SpotLightsBuffer_1._data[_5562].spotOffset, 0.0, 1.0);
                                    float _5612 = ((_11362 * _11362) / max(_5591 * _5591, 9.9999997473787516355514526367188e-05)) * (_11379 * _11379);
                                    vec3 _13735;
                                    if (_5612 > 0.0)
                                    {
                                        float _13330;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5562].flags & 8u) == 0u)
                                            {
                                                _13330 = 1.0;
                                                break;
                                            }
                                            float _13329;
                                            do
                                            {
                                                if (_4991 < 0.5)
                                                {
                                                    _13329 = 1.0;
                                                    break;
                                                }
                                                vec4 _12584 = _1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].posType;
                                                vec4 _12585 = _1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].params;
                                                _12586[0] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].vp[0u]);
                                                _12586[1] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].vp[1u]);
                                                _12586[2] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].vp[2u]);
                                                _12586[3] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].vp[3u]);
                                                _12586[4] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].vp[4u]);
                                                _12586[5] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].vp[5u]);
                                                float _11466 = length(i_worldPos - _1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].posType.xyz);
                                                float _11476 = dot(_12960, i_worldPos - _1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].posType.xyz) / max(_11466, 9.9999997473787516355514526367188e-05);
                                                vec3 _11494 = i_worldPos + (_12960 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11466) / _12585.z) * sqrt(clamp(1.0 - (_11476 * _11476), 0.0, 1.0)))));
                                                vec3 _11499 = _11494 - _1301.PointShadows[SpotLightsBuffer_1._data[_5562].shadowIndex].posType.xyz;
                                                vec3 _11410 = _11499;
                                                uint _13318;
                                                if (_12584.w < 0.5)
                                                {
                                                    vec3 _11412 = abs(_11499);
                                                    uint _13319;
                                                    if ((_11412.x >= _11412.y) && (_11412.x >= _11412.z))
                                                    {
                                                        _13319 = (_11410.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13320;
                                                        if (_11412.y >= _11412.z)
                                                        {
                                                            _13320 = (_11410.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13320 = (_11410.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13319 = _13320;
                                                    }
                                                    _13318 = _13319;
                                                }
                                                else
                                                {
                                                    _13318 = 0u;
                                                }
                                                if (_13318 >= uint(_12585.y))
                                                {
                                                    _13329 = 1.0;
                                                    break;
                                                }
                                                vec4 _11413 = vec4(_11494, 1.0) * _12586[_13318];
                                                if (_11413.w <= _12585.x)
                                                {
                                                    _13329 = 1.0;
                                                    break;
                                                }
                                                float _11568 = _11413.x / _11413.w;
                                                float _11573 = _11413.y / _11413.w;
                                                if ((_12584.w >= 0.5) && ((abs(_11568) > 1.0) || (abs(_11573) > 1.0)))
                                                {
                                                    _13329 = 1.0;
                                                    break;
                                                }
                                                int _11593 = int(_12585.z);
                                                int _11605 = clamp(int(roundEven((((clamp(_11568, -1.0, 1.0) * 0.5) + 0.5) * float(_11593)) - 0.5)), 0, _11593 - 1);
                                                int _11617 = clamp(int(roundEven(((0.5 - (clamp(_11573, -1.0, 1.0) * 0.5)) * float(_11593)) - 0.5)), 0, _11593 - 1);
                                                int _11621 = int(_13318) * _11593;
                                                int _11625 = (_11621 + _11593) - 1;
                                                float _11630 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11413.w);
                                                int _11652 = clamp(_11605 + (-1), 0, _11593 - 1);
                                                int _11664 = clamp(clamp(_11617 + (-1), 0, _11593 - 1) + _11621, _11621, _11625);
                                                float _13325;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 0u)
                                                    {
                                                        _13325 = texelFetch(PointShadowMap0, ivec3(_11652, _11664, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 1u)
                                                    {
                                                        _13325 = texelFetch(PointShadowMap1, ivec3(_11652, _11664, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 2u)
                                                    {
                                                        _13325 = texelFetch(PointShadowMap2, ivec3(_11652, _11664, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13325 = texelFetch(PointShadowMap3, ivec3(_11652, _11664, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13830 = clamp(_11605, 0, _11593 - 1);
                                                int _13835 = clamp(clamp(_11617 + (-1), 0, _11593 - 1) + _11621, _11621, _11625);
                                                float _13892;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 0u)
                                                    {
                                                        _13892 = texelFetch(PointShadowMap0, ivec3(_13830, _13835, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 1u)
                                                    {
                                                        _13892 = texelFetch(PointShadowMap1, ivec3(_13830, _13835, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 2u)
                                                    {
                                                        _13892 = texelFetch(PointShadowMap2, ivec3(_13830, _13835, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13892 = texelFetch(PointShadowMap3, ivec3(_13830, _13835, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13911 = clamp(_11605 + 1, 0, _11593 - 1);
                                                int _13916 = clamp(clamp(_11617 + (-1), 0, _11593 - 1) + _11621, _11621, _11625);
                                                float _13973;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 0u)
                                                    {
                                                        _13973 = texelFetch(PointShadowMap0, ivec3(_13911, _13916, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 1u)
                                                    {
                                                        _13973 = texelFetch(PointShadowMap1, ivec3(_13911, _13916, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 2u)
                                                    {
                                                        _13973 = texelFetch(PointShadowMap2, ivec3(_13911, _13916, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13973 = texelFetch(PointShadowMap3, ivec3(_13911, _13916, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13998 = clamp(_11605 + (-1), 0, _11593 - 1);
                                                int _14003 = clamp(clamp(_11617, 0, _11593 - 1) + _11621, _11621, _11625);
                                                float _14060;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 0u)
                                                    {
                                                        _14060 = texelFetch(PointShadowMap0, ivec3(_13998, _14003, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 1u)
                                                    {
                                                        _14060 = texelFetch(PointShadowMap1, ivec3(_13998, _14003, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 2u)
                                                    {
                                                        _14060 = texelFetch(PointShadowMap2, ivec3(_13998, _14003, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14060 = texelFetch(PointShadowMap3, ivec3(_13998, _14003, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14077 = clamp(_11605, 0, _11593 - 1);
                                                int _14082 = clamp(clamp(_11617, 0, _11593 - 1) + _11621, _11621, _11625);
                                                float _14139;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 0u)
                                                    {
                                                        _14139 = texelFetch(PointShadowMap0, ivec3(_14077, _14082, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 1u)
                                                    {
                                                        _14139 = texelFetch(PointShadowMap1, ivec3(_14077, _14082, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 2u)
                                                    {
                                                        _14139 = texelFetch(PointShadowMap2, ivec3(_14077, _14082, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14139 = texelFetch(PointShadowMap3, ivec3(_14077, _14082, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14156 = clamp(_11605 + 1, 0, _11593 - 1);
                                                int _14161 = clamp(clamp(_11617, 0, _11593 - 1) + _11621, _11621, _11625);
                                                float _14218;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 0u)
                                                    {
                                                        _14218 = texelFetch(PointShadowMap0, ivec3(_14156, _14161, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 1u)
                                                    {
                                                        _14218 = texelFetch(PointShadowMap1, ivec3(_14156, _14161, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 2u)
                                                    {
                                                        _14218 = texelFetch(PointShadowMap2, ivec3(_14156, _14161, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14218 = texelFetch(PointShadowMap3, ivec3(_14156, _14161, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14246 = clamp(_11605 + (-1), 0, _11593 - 1);
                                                int _14251 = clamp(clamp(_11617 + 1, 0, _11593 - 1) + _11621, _11621, _11625);
                                                float _14308;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 0u)
                                                    {
                                                        _14308 = texelFetch(PointShadowMap0, ivec3(_14246, _14251, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 1u)
                                                    {
                                                        _14308 = texelFetch(PointShadowMap1, ivec3(_14246, _14251, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 2u)
                                                    {
                                                        _14308 = texelFetch(PointShadowMap2, ivec3(_14246, _14251, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14308 = texelFetch(PointShadowMap3, ivec3(_14246, _14251, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14325 = clamp(_11605, 0, _11593 - 1);
                                                int _14330 = clamp(clamp(_11617 + 1, 0, _11593 - 1) + _11621, _11621, _11625);
                                                float _14387;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 0u)
                                                    {
                                                        _14387 = texelFetch(PointShadowMap0, ivec3(_14325, _14330, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 1u)
                                                    {
                                                        _14387 = texelFetch(PointShadowMap1, ivec3(_14325, _14330, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 2u)
                                                    {
                                                        _14387 = texelFetch(PointShadowMap2, ivec3(_14325, _14330, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14387 = texelFetch(PointShadowMap3, ivec3(_14325, _14330, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14404 = clamp(_11605 + 1, 0, _11593 - 1);
                                                int _14409 = clamp(clamp(_11617 + 1, 0, _11593 - 1) + _11621, _11621, _11625);
                                                float _14466;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 0u)
                                                    {
                                                        _14466 = texelFetch(PointShadowMap0, ivec3(_14404, _14409, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 1u)
                                                    {
                                                        _14466 = texelFetch(PointShadowMap1, ivec3(_14404, _14409, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5562].shadowIndex == 2u)
                                                    {
                                                        _14466 = texelFetch(PointShadowMap2, ivec3(_14404, _14409, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14466 = texelFetch(PointShadowMap3, ivec3(_14404, _14409, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13329 = ((((((((float(_13325 >= (_11413.w - _11630)) + ((_13892 >= (_11413.w - _11630)) ? 2.0 : 0.0)) + float(_13973 >= (_11413.w - _11630))) + ((_14060 >= (_11413.w - _11630)) ? 2.0 : 0.0)) + ((_14139 >= (_11413.w - _11630)) ? 4.0 : 0.0)) + ((_14218 >= (_11413.w - _11630)) ? 2.0 : 0.0)) + float(_14308 >= (_11413.w - _11630))) + ((_14387 >= (_11413.w - _11630)) ? 2.0 : 0.0)) + float(_14466 >= (_11413.w - _11630))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13330 = _13329;
                                            break;
                                        } while(false);
                                        vec3 _5639 = ((SpotLightsBuffer_1._data[_5562].color * SpotLightsBuffer_1._data[_5562].intensity) * _5612) * (((_5358 > 0.001000000047497451305389404296875) && (_4991 > 0.5)) ? _13330 : 1.0);
                                        vec3 _13350;
                                        if (_5358 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11832 = _5596 + (_12960 * _5364);
                                            float _11835 = dot(_11832, _11832);
                                            vec3 _11841 = _11832 * inversesqrt(_11835);
                                            bvec3 _11843 = bvec3(_11835 > 9.9999999392252902907785028219223e-09);
                                            _13350 = ((((_5639 * _12962) * _5355) * pow(clamp(dot(_5099, -vec3(_11843.x ? _11841.x : _5596.x, _11843.y ? _11841.y : _5596.y, _11843.z ? _11841.z : _5596.z)), 0.0, 1.0), max(_5367, 0.5))) * max(_5358, 0.0)) * exp(-max(_5361, 0.0));
                                        }
                                        else
                                        {
                                            _13350 = vec3(0.0);
                                        }
                                        float _11799 = dot(_12960, _5596);
                                        _13735 = _13286 + (_13350 + ((((_5639 * _12962) * _5355) * ((max(0.0, (_11799 + _5372) / (1.0 + _5372)) - max(0.0, _11799)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13735 = _13286;
                                    }
                                    _13733 = _13735;
                                }
                            }
                            _13425 = _5281 + (_13286 * _5375);
                        }
                        else
                        {
                            _13425 = _5281;
                        }
                        _13424 = _13425;
                    }
                    else
                    {
                        _13424 = _5281;
                    }
                    _13423 = _13424;
                }
                _13422 = _13423;
            }
            else
            {
                vec3 _13426;
                if (((i_sssH.w > 0.5) || ((_4900 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5684 = -_1630.SunLight.direction;
                    bvec3 _5685 = bvec3(_1620.Globals.hasSun != 0u);
                    vec3 _5694 = _1630.SunLight.color * _1630.SunLight.intensity;
                    bvec3 _5695 = bvec3(_1620.Globals.hasSun != 0u);
                    vec3 _13156;
                    do
                    {
                        float _11887 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11887 <= 0.001000000047497451305389404296875)
                        {
                            _13156 = _5281;
                            break;
                        }
                        float _11901 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11920 = clamp(min(clamp((dot(_12960, vec3(_5685.x ? _5684.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5685.y ? _5684.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5685.z ? _5684.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11901) / (1.0 + _11901), 0.0, 1.0), clamp(dot(_5281, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12962 * vec3(_5695.x ? _5694.x : vec3(1.0).x, _5695.y ? _5694.y : vec3(1.0).y, _5695.z ? _5694.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11901 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11928 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11920 * 2.0));
                        vec3 _11935 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11920 - 0.5) * 2.0));
                        bvec3 _11936 = bvec3(_11920 < 0.5);
                        vec3 _11937 = vec3(_11936.x ? _11928.x : _11935.x, _11936.y ? _11928.y : _11935.y, _11936.z ? _11928.z : _11935.z);
                        _13156 = mix(_5281, _5281 * (_11937 / vec3(max(dot(_11937, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11887));
                        break;
                    } while(false);
                    _13426 = _13156;
                }
                else
                {
                    _13426 = _5281;
                }
                _13422 = _13426;
            }
            _13421 = _13422;
        }
        else
        {
            _13421 = _5281;
        }
        vec3 _5723 = _13421 + i_emissive;
        vec3 _13542;
        if (_4907 == 1)
        {
            _13542 = _12962 + i_emissive;
        }
        else
        {
            vec3 _13543;
            if (_4907 == 2)
            {
                vec3 _5740 = -_1630.SunLight.direction;
                bvec3 _5741 = bvec3(_1620.Globals.hasSun != 0u);
                vec3 _5742 = vec3(_5741.x ? _5740.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5741.y ? _5740.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5741.z ? _5740.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5750 = _1630.SunLight.color * _1630.SunLight.intensity;
                bvec3 _5751 = bvec3(_1620.Globals.hasSun != 0u);
                float _11972 = clamp(dot(_12960, normalize(_5099 + _5742)), 0.0, 1.0);
                float _11990 = ((_11972 * _11972) * (-0.999997437000274658203125)) + 1.0;
                _13543 = _5723 + ((vec3(_5751.x ? _5750.x : vec3(1.0).x, _5751.y ? _5750.y : vec3(1.0).y, _5751.z ? _5750.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11990) * _11990, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12960, _5099), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12960, _5742), 0.0, 1.0));
            }
            else
            {
                vec3 _13544;
                if (_4907 == 3)
                {
                    vec3 _12011 = reflect(-_5099, _12960);
                    vec3 _12042 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12011.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _12051 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12011.y * (-2.5), 0.0, 1.0)));
                    bvec3 _12052 = bvec3(_12011.y >= 0.0);
                    vec3 _12060 = mix(vec3(0.07999999821186065673828125), _12962, vec3(0.85000002384185791015625));
                    _13544 = (_5723 * 0.3499999940395355224609375) + ((vec3(_12052.x ? _12042.x : _12051.x, _12052.y ? _12042.y : _12051.y, _12052.z ? _12042.z : _12051.z) * (_12060 + ((vec3(1.0) - _12060) * pow(clamp(1.0 - clamp(dot(_12960, _5099), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_5128 * 0.75)));
                }
                else
                {
                    vec3 _13545;
                    if (_4907 == 4)
                    {
                        _13545 = (_12962 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12960, _5099), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13546;
                        if (_4907 == 5)
                        {
                            vec3 _5795 = -_1630.SunLight.direction;
                            bvec3 _5796 = bvec3(_1620.Globals.hasSun != 0u);
                            vec3 _5797 = vec3(_5796.x ? _5795.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5796.y ? _5795.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5796.z ? _5795.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5805 = _1630.SunLight.color * _1630.SunLight.intensity;
                            bvec3 _5806 = bvec3(_1620.Globals.hasSun != 0u);
                            vec3 _5807 = vec3(_5806.x ? _5805.x : vec3(1.0).x, _5806.y ? _5805.y : vec3(1.0).y, _5806.z ? _5805.z : vec3(1.0).z);
                            float _12114 = dot(_12960, _5797);
                            _13546 = ((((_12962 * _5807) * ((_12114 > 0.550000011920928955078125) ? 1.0 : ((_12114 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5807 * ((step(0.959999978542327880859375, clamp(dot(_12960, normalize(_5099 + _5797)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12960, _5099), 0.0, 1.0)) * 0.25)))) * _6204) + i_emissive;
                        }
                        else
                        {
                            vec3 _13547;
                            if (_4907 == 6)
                            {
                                vec3 _12163 = _12962 * 2.2000000476837158203125;
                                bvec3 _12164 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13547 = vec3(_12164.x ? i_emissive.x : _12163.x, _12164.y ? i_emissive.y : _12163.y, _12164.z ? i_emissive.z : _12163.z);
                            }
                            else
                            {
                                _13547 = _5723;
                            }
                            _13546 = _13547;
                        }
                        _13545 = _13546;
                    }
                    _13544 = _13545;
                }
                _13543 = _13544;
            }
            _13542 = _13543;
        }
        float _13559;
        if ((_4900 & 8388608u) != 0u)
        {
            _13559 = i_baseColor.w * _12958;
        }
        else
        {
            _13559 = i_baseColor.w;
        }
        vec3 _13557;
        if (_4912 > 0.0040000001899898052215576171875)
        {
            vec3 _5850 = -_1630.SunLight.direction;
            bvec3 _5851 = bvec3(_1620.Globals.hasSun != 0u);
            vec3 _5852 = vec3(_5851.x ? _5850.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5851.y ? _5850.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5851.z ? _5850.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5860 = _1630.SunLight.color * _1630.SunLight.intensity;
            bvec3 _5861 = bvec3(_1620.Globals.hasSun != 0u);
            float _12185 = clamp(dot(_12960, normalize(_5099 + _5852)), 0.0, 1.0);
            float _12203 = ((_12185 * _12185) * (-0.999997437000274658203125)) + 1.0;
            vec3 _12224 = reflect(-_5099, _12960);
            vec3 _12255 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12224.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12264 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12224.y * (-2.5), 0.0, 1.0)));
            bvec3 _12265 = bvec3(_12224.y >= 0.0);
            _13557 = _13542 + ((((vec3(_5861.x ? _5860.x : vec3(1.0).x, _5861.y ? _5860.y : vec3(1.0).y, _5861.z ? _5860.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _12203) * _12203, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12960, _5099), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12960, _5852), 0.0, 1.0)) + ((((vec3(_12265.x ? _12255.x : _12264.x, _12265.y ? _12255.y : _12264.y, _12265.z ? _12255.z : _12264.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12960, _5099), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _5139, 5.0)))) * 0.550000011920928955078125)) * _4912);
        }
        else
        {
            _13557 = _13542;
        }
        vec3 _13560;
        float _13570;
        if (_4917 > 0.0040000001899898052215576171875)
        {
            float _5896 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _5139, 5.0));
            vec3 _12295 = reflect(-_5099, _12960);
            vec3 _12326 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12295.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12335 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12295.y * (-2.5), 0.0, 1.0)));
            bvec3 _12336 = bvec3(_12295.y >= 0.0);
            vec3 _12344 = mix(vec3(0.07999999821186065673828125), mix(_12962, vec3(1.0), vec3(_5896)), vec3(0.85000002384185791015625));
            _13570 = mix(_13559, clamp((_5896 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4917);
            _13560 = mix(_13557, (((vec3(_12336.x ? _12326.x : _12335.x, _12336.y ? _12326.y : _12335.y, _12336.z ? _12326.z : _12335.z) * (_12344 + ((vec3(1.0) - _12344) * pow(clamp(1.0 - clamp(dot(_12960, _5099), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_5128 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13557 * 0.3499999940395355224609375), vec3(_4917));
        }
        else
        {
            _13570 = _13559;
            _13560 = _13557;
        }
        vec3 _13562;
        if (i_fogParams.z > 0.0)
        {
            _13562 = mix(_13560, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13562 = _13560;
        }
        vec3 _13564;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13563;
            if (_1620.Globals.hasSun != 0u)
            {
                _13563 = mix(i_aerialColor.xyz, _1630.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_5099, -_1630.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13563 = i_aerialColor.xyz;
            }
            _13564 = mix(_13562, _13563, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13564 = _13562;
        }
        if (_4907 == 1)
        {
            vec3 _12373 = clamp(_13564, vec3(0.0), vec3(1.0));
            _13573 = vec4(mix(pow((_12373 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12373 * vec3(0.077399380505084991455078125), step(_12373, vec3(0.040449999272823333740234375))), _13570);
            break;
        }
        uint _6042 = (_1620.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13566;
        do
        {
            if (_6042 == 1u)
            {
                vec3 _12418 = max(_13564, vec3(0.0));
                vec3 _12436 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12418), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12418), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12418)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12463 = _12436 * _12436;
                vec3 _12466 = _12463 * _12463;
                vec3 _12491 = (((((((_12466 * 15.5) * _12463) - ((_12466 * 40.1399993896484375) * _12436)) + (_12466 * 31.95999908447265625)) - ((_12463 * 6.868000030517578125) * _12436)) + (_12463 * 0.4298000037670135498046875)) + (_12436 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12449 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12491), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12491), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12491)), vec3(0.0), vec3(1.0));
                _13566 = mix(vec3(0.0), pow(max(_12449, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12449));
                break;
            }
            if (_6042 == 2u)
            {
                vec3 _13565;
                do
                {
                    vec3 _12504 = max(_13564, vec3(0.0));
                    vec3 _12494 = _12504;
                    float _12512 = min(_12494.x, min(_12494.y, _12494.z));
                    _12494 = _12504 - vec3((_12512 < 0.07999999821186065673828125) ? (_12512 - ((6.25 * _12512) * _12512)) : 0.039999999105930328369140625);
                    float _12527 = _12494.x;
                    float _12529 = _12494.y;
                    float _12531 = _12494.z;
                    float _12533 = max(_12527, max(_12529, _12531));
                    if (_12533 < 0.7599999904632568359375)
                    {
                        _13565 = _12494;
                        break;
                    }
                    float _12543 = 1.0 - (0.057599999010562896728515625 / (_12533 + (-0.519999980926513671875)));
                    vec3 _12547 = _12494;
                    vec3 _12548 = _12547 * (_12543 / _12533);
                    _12494 = _12548;
                    _13565 = mix(_12548, vec3(_12543), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12533 - _12543)) + 1.0))));
                    break;
                } while(false);
                _13566 = _13565;
                break;
            }
            _13566 = clamp((_13564 * ((_13564 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13564 * ((_13564 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13573 = vec4(_13566, _13570);
        break;
    } while(false);
    _entryPointOutput = _13573;
}

