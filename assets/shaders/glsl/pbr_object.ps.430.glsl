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

float _10097;

layout(binding = 2, std140) uniform CsmCB
{
    CsmData Csm;
} _745;

layout(binding = 7, std140) uniform PointShadowCB
{
    uint pointShadowCount;
    uint _pointShadowPad0;
    uint _pointShadowPad1;
    uint _pointShadowPad2;
    layout(row_major) PointShadowLight PointShadows[4];
} _1256;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1641;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1651;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1702;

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
} _1922;

uniform sampler2D SPIRV_Cross_CombinedAlbedoMapTexAniso8;
uniform sampler2D SPIRV_Cross_CombinedAlbedoMapTexAniso4;
uniform sampler2D SPIRV_Cross_CombinedAlbedoMapTexAniso2;
uniform sampler2D SPIRV_Cross_CombinedAlbedoMapTexTrilinear;
uniform sampler2D SPIRV_Cross_CombinedAlbedoMapTexBilinear;
uniform sampler2D SPIRV_Cross_CombinedAlbedoMapTexNearest;
uniform sampler2D SPIRV_Cross_CombinedAlbedoMapTexAniso16;
uniform sampler2D SPIRV_Cross_CombinedNormalMapTexAniso8;
uniform sampler2D SPIRV_Cross_CombinedNormalMapTexAniso4;
uniform sampler2D SPIRV_Cross_CombinedNormalMapTexAniso2;
uniform sampler2D SPIRV_Cross_CombinedNormalMapTexTrilinear;
uniform sampler2D SPIRV_Cross_CombinedNormalMapTexBilinear;
uniform sampler2D SPIRV_Cross_CombinedNormalMapTexNearest;
uniform sampler2D SPIRV_Cross_CombinedNormalMapTexAniso16;
uniform sampler2D AoMap;
uniform sampler2D SPIRV_Cross_CombinedIblBrdfLutTexBilinear;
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
layout(location = 19) flat in uint i_texFilter;
layout(location = 0) out vec4 _entryPointOutput;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main()
{
    vec2 _3948 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
    vec3 _3951 = dFdx(i_worldPos);
    vec3 _3954 = dFdy(i_worldPos);
    vec2 _3956 = dFdx(_3948);
    vec2 _3787 = _3956;
    vec2 _3958 = dFdy(_3948);
    vec2 _3788 = _3958;
    uint _3966 = uint(max(i_texInfo.z, 0.0) + 0.5);
    int _3973 = int((_3966 >> 1u) & 15u);
    float _3978 = float((_3966 >> 5u) & 127u) * 0.0078740157186985015869140625;
    float _3983 = float((_3966 >> 12u) & 127u) * 0.0078740157186985015869140625;
    uint _3996 = ((_3966 & 4194304u) != 0u) ? 0u : i_texFilter;
    float _9788;
    vec3 _9796;
    if ((_3966 & 1u) != 0u)
    {
        vec4 _9785;
        SPIRV_CROSS_BRANCH
        switch (_3996)
        {
            case 0u:
            {
                _9785 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexNearest, _3948, _3956, _3958);
                break;
            }
            case 1u:
            {
                _9785 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexBilinear, _3948, _3956, _3958);
                break;
            }
            case 2u:
            {
                _9785 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexTrilinear, _3948, _3956, _3958);
                break;
            }
            case 3u:
            {
                _9785 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso2, _3948, _3956, _3958);
                break;
            }
            case 4u:
            {
                _9785 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso4, _3948, _3956, _3958);
                break;
            }
            case 5u:
            {
                _9785 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso8, _3948, _3956, _3958);
                break;
            }
            default:
            {
                _9785 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso16, _3948, _3956, _3958);
                break;
            }
        }
        vec4 _3800 = _9785;
        _9796 = i_baseColor.xyz * _9785.xyz;
        _9788 = _3800.w;
    }
    else
    {
        _9796 = i_baseColor.xyz;
        _9788 = 1.0;
    }
    if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _9788) < i_normalInfo.y))
    {
        discard;
    }
    vec3 _4033 = normalize(i_normal);
    vec3 _9794;
    if (i_normalInfo.x > 0.0)
    {
        vec4 _9791;
        SPIRV_CROSS_BRANCH
        switch (_3996)
        {
            case 0u:
            {
                _9791 = textureGrad(SPIRV_Cross_CombinedNormalMapTexNearest, _3948, _3956, _3958);
                break;
            }
            case 1u:
            {
                _9791 = textureGrad(SPIRV_Cross_CombinedNormalMapTexBilinear, _3948, _3956, _3958);
                break;
            }
            case 2u:
            {
                _9791 = textureGrad(SPIRV_Cross_CombinedNormalMapTexTrilinear, _3948, _3956, _3958);
                break;
            }
            case 3u:
            {
                _9791 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso2, _3948, _3956, _3958);
                break;
            }
            case 4u:
            {
                _9791 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso4, _3948, _3956, _3958);
                break;
            }
            case 5u:
            {
                _9791 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso8, _3948, _3956, _3958);
                break;
            }
            default:
            {
                _9791 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso16, _3948, _3956, _3958);
                break;
            }
        }
        vec4 _3810 = _9791;
        vec2 _4048 = (_9791.xy * 2.0) - vec2(1.0);
        vec2 _3816 = _4048;
        vec3 _3818 = vec3(_3816.x, -_3816.y, (_3810.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4048, _4048))) : ((_3810.z * 2.0) - 1.0));
        vec3 _4072 = cross(_3954, _4033);
        vec3 _4075 = cross(_4033, _3951);
        vec3 _4084 = (_4072 * _3787.x) + (_4075 * _3788.x);
        vec3 _4093 = (_4072 * _3787.y) + (_4075 * _3788.y);
        float _4102 = inversesqrt(max(max(dot(_4084, _4084), dot(_4093, _4093)), 9.9999999600419720025001879548654e-13));
        _9794 = normalize(mix(_4033, normalize(((_4084 * (_3818.x * _4102)) + (_4093 * (_3818.y * _4102))) + (_4033 * _3818.z)), vec3(i_normalInfo.x)));
    }
    else
    {
        _9794 = _4033;
    }
    vec3 _4134 = normalize(i_toCam);
    vec3 _4141 = dFdx(_9794);
    vec3 _4143 = dFdy(_9794);
    float _4163 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4141, _4141) + dot(_4143, _4143))), 0.0, 1.0)), 0.04500000178813934326171875);
    vec4 _4182 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    float _4183 = _4182.x;
    float _4188 = max(dot(_9794, _4134), 9.9999997473787516355514526367188e-05);
    vec3 _4192 = mix(vec3(0.039999999105930328369140625), _9796, vec3(i_material.x));
    vec2 _3832 = vec2(textureLod(SPIRV_Cross_CombinedIblBrdfLutTexBilinear, clamp(vec2(clamp(_4188, 0.0, 1.0), clamp(_4163, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)), 0.0).xy);
    vec3 _4204 = (_4192 * _3832.x) + vec3(_3832.y);
    float _4212 = 1.0 - clamp(_3832.x + _3832.y, 0.0, 1.0);
    vec3 _4219 = _4192 + ((vec3(1.0) - _4192) * vec3(0.0476190485060214996337890625));
    vec3 _4234 = _4204 + (((_4204 * _4219) * _4212) / max(vec3(1.0) - (_4219 * _4212), vec3(9.9999997473787516355514526367188e-05)));
    float _4914 = _4163 * _4163;
    float _4917 = clamp(1.0 - _4914, 0.0, 1.0);
    vec4 _4276 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    vec4 _3844 = _4276;
    vec3 _3846 = _9794;
    vec3 _5008 = (((((((_1922.Ibl.sh[0].xyz + (_1922.Ibl.sh[1].xyz * _3846.y)) + (_1922.Ibl.sh[2].xyz * _3846.z)) + (_1922.Ibl.sh[3].xyz * _3846.x)) + (_1922.Ibl.sh[4].xyz * (_3846.x * _3846.y))) + (_1922.Ibl.sh[5].xyz * (_3846.y * _3846.z))) + (_1922.Ibl.sh[6].xyz * (((3.0 * _3846.z) * _3846.z) - 1.0))) + (_1922.Ibl.sh[7].xyz * (_3846.x * _3846.z))) + (_1922.Ibl.sh[8].xyz * ((_3846.x * _3846.x) - (_3846.y * _3846.y)));
    vec3 _3848 = normalize(mix(_9794, (_9794 * (2.0 * dot(_9794, _4134))) - _4134, vec3(_4917 * (sqrt(_4917) + _4914))));
    vec3 _5095 = (((((((_1922.Ibl.sh[0].xyz + (_1922.Ibl.sh[1].xyz * _3848.y)) + (_1922.Ibl.sh[2].xyz * _3848.z)) + (_1922.Ibl.sh[3].xyz * _3848.x)) + (_1922.Ibl.sh[4].xyz * (_3848.x * _3848.y))) + (_1922.Ibl.sh[5].xyz * (_3848.y * _3848.z))) + (_1922.Ibl.sh[6].xyz * (((3.0 * _3848.z) * _3848.z) - 1.0))) + (_1922.Ibl.sh[7].xyz * (_3848.x * _3848.z))) + (_1922.Ibl.sh[8].xyz * ((_3848.x * _3848.x) - (_3848.y * _3848.y)));
    vec3 _9908;
    if (_1641.Globals.hasSun != 0u)
    {
        vec3 _9799;
        do
        {
            float _5387 = clamp(dot(_9794, -_1651.SunLight.direction), 0.0, 1.0);
            if (_5387 <= 0.0)
            {
                _9799 = vec3(0.0);
                break;
            }
            vec3 _5396 = normalize(_4134 - _1651.SunLight.direction);
            float _5402 = max(dot(_9794, _4134), 9.9999997473787516355514526367188e-05);
            float _5407 = clamp(dot(_9794, _5396), 0.0, 1.0);
            vec3 _5418 = mix(vec3(0.039999999105930328369140625), _9796, vec3(i_material.x));
            float _5462 = clamp(1.0 - clamp(dot(_4134, _5396), 0.0, 1.0), 0.0, 1.0);
            float _5465 = _5462 * _5462;
            vec3 _5476 = _5418 + ((vec3(1.0) - _5418) * ((_5465 * _5465) * _5462));
            float _5484 = max(_4163, 0.04500000178813934326171875);
            float _5487 = _5484 * _5484;
            float _5490 = _5487 * _5487;
            float _5498 = max(((_5407 * _5407) * (_5490 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
            float _5512 = max(_4163, 0.04500000178813934326171875);
            float _5519 = ((_5512 * _5512) * _5512) * _5512;
            _9799 = ((((((vec3(1.0) - _5476) * (1.0 - i_material.x)) * _9796) * vec3(0.3183098733425140380859375)) + (_5476 * ((_5490 / ((3.1415927410125732421875 * _5498) * _5498)) * (0.5 / max((_5387 * sqrt(((_5402 * _5402) * (1.0 - _5519)) + _5519)) + (_5402 * sqrt(((_5387 * _5387) * (1.0 - _5519)) + _5519)), 9.9999997473787516355514526367188e-06))))) * (_1651.SunLight.color * _1651.SunLight.intensity)) * _5387;
            break;
        } while(false);
        vec3 _9879;
        if ((i_material.z > 0.5) && any(greaterThan(_9799, vec3(0.0))))
        {
            float _9854;
            do
            {
                if (i_sunFromRt > 0.5)
                {
                    _9854 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                    break;
                }
                float _9853;
                do
                {
                    uint _9801;
                    _9801 = 0u;
                    uint _5610;
                    for (; (_9801 < _745.Csm.cascadeCount) && (i_viewDepth > _745.Csm.cascades[_9801].splitFar); _9801 = _5610)
                    {
                        _5610 = _9801 + uint(1);
                    }
                    if (_9801 >= _745.Csm.cascadeCount)
                    {
                        _9853 = 1.0;
                        break;
                    }
                    float _9821;
                    do
                    {
                        vec4 _5744 = vec4(i_worldPos + (_9794 * (_745.Csm.normalBias * _745.Csm.cascades[_9801].texelWorldSize)), 1.0) * _745.Csm.cascades[_9801].viewProj;
                        vec3 _5685 = _5744.xyz;
                        if (any(greaterThan(abs(_5744.xy), vec2(1.0))) || (_5685.z > 1.0))
                        {
                            _9821 = 1.0;
                            break;
                        }
                        float _5764 = _5685.z - (_745.Csm.depthBias / _745.Csm.cascades[_9801].depthRange);
                        vec2 _5777 = vec2((_5685.x * 0.5) + 0.5, 0.5 - (_5685.y * 0.5)) * _745.Csm.shadowMapSize;
                        int _5780 = int(_745.Csm.shadowMapSize) - 1;
                        vec2 _5783 = _5777 - vec2(0.5);
                        float _9812;
                        if (_745.Csm.pcfTaps >= 9u)
                        {
                            vec2 _5791 = floor(_5777);
                            vec2 _5693 = _5783 - _5791;
                            float _5694[3] = float[]((0.5 * (0.5 - _5693.x)) * (0.5 - _5693.x), 0.75 - (_5693.x * _5693.x), (0.5 * (0.5 + _5693.x)) * (0.5 + _5693.x));
                            float _5695[3] = float[]((0.5 * (0.5 - _5693.y)) * (0.5 - _5693.y), 0.75 - (_5693.y * _5693.y), (0.5 * (0.5 + _5693.y)) * (0.5 + _5693.y));
                            ivec2 _5861 = clamp(ivec2(_5791) + ivec2(-1), ivec2(0), ivec2(_5780));
                            float _9817;
                            do
                            {
                                if (_9801 == 0u)
                                {
                                    _9817 = texelFetch(CsmMap0, ivec3(_5861, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 1u)
                                {
                                    _9817 = texelFetch(CsmMap1, ivec3(_5861, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 2u)
                                {
                                    _9817 = texelFetch(CsmMap2, ivec3(_5861, 0).xy, 0).x;
                                    break;
                                }
                                _9817 = texelFetch(CsmMap3, ivec3(_5861, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14162 = clamp(ivec2(_5791) + ivec2(0, -1), ivec2(0), ivec2(_5780));
                            float _14223;
                            do
                            {
                                if (_9801 == 0u)
                                {
                                    _14223 = texelFetch(CsmMap0, ivec3(_14162, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 1u)
                                {
                                    _14223 = texelFetch(CsmMap1, ivec3(_14162, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 2u)
                                {
                                    _14223 = texelFetch(CsmMap2, ivec3(_14162, 0).xy, 0).x;
                                    break;
                                }
                                _14223 = texelFetch(CsmMap3, ivec3(_14162, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14242 = clamp(ivec2(_5791) + ivec2(1, -1), ivec2(0), ivec2(_5780));
                            float _14303;
                            do
                            {
                                if (_9801 == 0u)
                                {
                                    _14303 = texelFetch(CsmMap0, ivec3(_14242, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 1u)
                                {
                                    _14303 = texelFetch(CsmMap1, ivec3(_14242, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 2u)
                                {
                                    _14303 = texelFetch(CsmMap2, ivec3(_14242, 0).xy, 0).x;
                                    break;
                                }
                                _14303 = texelFetch(CsmMap3, ivec3(_14242, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14326 = clamp(ivec2(_5791) + ivec2(-1, 0), ivec2(0), ivec2(_5780));
                            float _14387;
                            do
                            {
                                if (_9801 == 0u)
                                {
                                    _14387 = texelFetch(CsmMap0, ivec3(_14326, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 1u)
                                {
                                    _14387 = texelFetch(CsmMap1, ivec3(_14326, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 2u)
                                {
                                    _14387 = texelFetch(CsmMap2, ivec3(_14326, 0).xy, 0).x;
                                    break;
                                }
                                _14387 = texelFetch(CsmMap3, ivec3(_14326, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14404 = clamp(ivec2(_5791), ivec2(0), ivec2(_5780));
                            float _14465;
                            do
                            {
                                if (_9801 == 0u)
                                {
                                    _14465 = texelFetch(CsmMap0, ivec3(_14404, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 1u)
                                {
                                    _14465 = texelFetch(CsmMap1, ivec3(_14404, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 2u)
                                {
                                    _14465 = texelFetch(CsmMap2, ivec3(_14404, 0).xy, 0).x;
                                    break;
                                }
                                _14465 = texelFetch(CsmMap3, ivec3(_14404, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14482 = clamp(ivec2(_5791) + ivec2(1, 0), ivec2(0), ivec2(_5780));
                            float _14543;
                            do
                            {
                                if (_9801 == 0u)
                                {
                                    _14543 = texelFetch(CsmMap0, ivec3(_14482, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 1u)
                                {
                                    _14543 = texelFetch(CsmMap1, ivec3(_14482, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 2u)
                                {
                                    _14543 = texelFetch(CsmMap2, ivec3(_14482, 0).xy, 0).x;
                                    break;
                                }
                                _14543 = texelFetch(CsmMap3, ivec3(_14482, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14569 = clamp(ivec2(_5791) + ivec2(-1, 1), ivec2(0), ivec2(_5780));
                            float _14630;
                            do
                            {
                                if (_9801 == 0u)
                                {
                                    _14630 = texelFetch(CsmMap0, ivec3(_14569, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 1u)
                                {
                                    _14630 = texelFetch(CsmMap1, ivec3(_14569, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 2u)
                                {
                                    _14630 = texelFetch(CsmMap2, ivec3(_14569, 0).xy, 0).x;
                                    break;
                                }
                                _14630 = texelFetch(CsmMap3, ivec3(_14569, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14647 = clamp(ivec2(_5791) + ivec2(0, 1), ivec2(0), ivec2(_5780));
                            float _14708;
                            do
                            {
                                if (_9801 == 0u)
                                {
                                    _14708 = texelFetch(CsmMap0, ivec3(_14647, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 1u)
                                {
                                    _14708 = texelFetch(CsmMap1, ivec3(_14647, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 2u)
                                {
                                    _14708 = texelFetch(CsmMap2, ivec3(_14647, 0).xy, 0).x;
                                    break;
                                }
                                _14708 = texelFetch(CsmMap3, ivec3(_14647, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14725 = clamp(ivec2(_5791) + ivec2(1), ivec2(0), ivec2(_5780));
                            float _14786;
                            do
                            {
                                if (_9801 == 0u)
                                {
                                    _14786 = texelFetch(CsmMap0, ivec3(_14725, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 1u)
                                {
                                    _14786 = texelFetch(CsmMap1, ivec3(_14725, 0).xy, 0).x;
                                    break;
                                }
                                if (_9801 == 2u)
                                {
                                    _14786 = texelFetch(CsmMap2, ivec3(_14725, 0).xy, 0).x;
                                    break;
                                }
                                _14786 = texelFetch(CsmMap3, ivec3(_14725, 0).xy, 0).x;
                                break;
                            } while(false);
                            float _14790 = (((((((((_5694[0] * _5695[0]) * float(_5764 <= _9817)) + ((_5694[1] * _5695[0]) * float(_5764 <= _14223))) + ((_5694[2] * _5695[0]) * float(_5764 <= _14303))) + ((_5694[0] * _5695[1]) * float(_5764 <= _14387))) + ((_5694[1] * _5695[1]) * float(_5764 <= _14465))) + ((_5694[2] * _5695[1]) * float(_5764 <= _14543))) + ((_5694[0] * _5695[2]) * float(_5764 <= _14630))) + ((_5694[1] * _5695[2]) * float(_5764 <= _14708))) + ((_5694[2] * _5695[2]) * float(_5764 <= _14786));
                            _9812 = _14790;
                        }
                        else
                        {
                            float _9814;
                            if (_745.Csm.pcfTaps >= 4u)
                            {
                                vec2 _5892 = floor(_5783);
                                vec2 _5702 = _5783 - _5892;
                                ivec2 _5914 = clamp(ivec2(_5892), ivec2(0), ivec2(_5780));
                                float _9806;
                                do
                                {
                                    if (_9801 == 0u)
                                    {
                                        _9806 = texelFetch(CsmMap0, ivec3(_5914, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 1u)
                                    {
                                        _9806 = texelFetch(CsmMap1, ivec3(_5914, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 2u)
                                    {
                                        _9806 = texelFetch(CsmMap2, ivec3(_5914, 0).xy, 0).x;
                                        break;
                                    }
                                    _9806 = texelFetch(CsmMap3, ivec3(_5914, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _14806 = clamp(ivec2(_5892) + ivec2(1, 0), ivec2(0), ivec2(_5780));
                                float _14877;
                                do
                                {
                                    if (_9801 == 0u)
                                    {
                                        _14877 = texelFetch(CsmMap0, ivec3(_14806, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 1u)
                                    {
                                        _14877 = texelFetch(CsmMap1, ivec3(_14806, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 2u)
                                    {
                                        _14877 = texelFetch(CsmMap2, ivec3(_14806, 0).xy, 0).x;
                                        break;
                                    }
                                    _14877 = texelFetch(CsmMap3, ivec3(_14806, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _14898 = clamp(ivec2(_5892) + ivec2(0, 1), ivec2(0), ivec2(_5780));
                                float _14969;
                                do
                                {
                                    if (_9801 == 0u)
                                    {
                                        _14969 = texelFetch(CsmMap0, ivec3(_14898, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 1u)
                                    {
                                        _14969 = texelFetch(CsmMap1, ivec3(_14898, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 2u)
                                    {
                                        _14969 = texelFetch(CsmMap2, ivec3(_14898, 0).xy, 0).x;
                                        break;
                                    }
                                    _14969 = texelFetch(CsmMap3, ivec3(_14898, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _14984 = clamp(ivec2(_5892) + ivec2(1), ivec2(0), ivec2(_5780));
                                float _15055;
                                do
                                {
                                    if (_9801 == 0u)
                                    {
                                        _15055 = texelFetch(CsmMap0, ivec3(_14984, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 1u)
                                    {
                                        _15055 = texelFetch(CsmMap1, ivec3(_14984, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 2u)
                                    {
                                        _15055 = texelFetch(CsmMap2, ivec3(_14984, 0).xy, 0).x;
                                        break;
                                    }
                                    _15055 = texelFetch(CsmMap3, ivec3(_14984, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _9814 = (((((1.0 - _5702.x) * (1.0 - _5702.y)) * float(_5764 <= _9806)) + ((_5702.x * (1.0 - _5702.y)) * float(_5764 <= _14877))) + (((1.0 - _5702.x) * _5702.y) * float(_5764 <= _14969))) + ((_5702.x * _5702.y) * float(_5764 <= _15055));
                            }
                            else
                            {
                                ivec2 _5956 = clamp(ivec2(floor(_5777)), ivec2(0), ivec2(_5780));
                                float _9802;
                                do
                                {
                                    if (_9801 == 0u)
                                    {
                                        _9802 = texelFetch(CsmMap0, ivec3(_5956, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 1u)
                                    {
                                        _9802 = texelFetch(CsmMap1, ivec3(_5956, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9801 == 2u)
                                    {
                                        _9802 = texelFetch(CsmMap2, ivec3(_5956, 0).xy, 0).x;
                                        break;
                                    }
                                    _9802 = texelFetch(CsmMap3, ivec3(_5956, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _9814 = float(_5764 <= _9802);
                            }
                            _9812 = _9814;
                        }
                        _9821 = _9812;
                        break;
                    } while(false);
                    float _5643 = _745.Csm.blendFraction * (_745.Csm.cascades[_9801].splitFar - _745.Csm.cascades[_9801].splitNear);
                    float _9852;
                    if ((((_9801 + 1u) < _745.Csm.cascadeCount) && (_5643 > 0.0)) && (i_viewDepth > (_745.Csm.cascades[_9801].splitFar - _5643)))
                    {
                        uint _5671 = _9801 + 1u;
                        float _9851;
                        do
                        {
                            vec4 _6244 = vec4(i_worldPos + (_9794 * (_745.Csm.normalBias * _745.Csm.cascades[_5671].texelWorldSize)), 1.0) * _745.Csm.cascades[_5671].viewProj;
                            vec3 _6185 = _6244.xyz;
                            if (any(greaterThan(abs(_6244.xy), vec2(1.0))) || (_6185.z > 1.0))
                            {
                                _9851 = 1.0;
                                break;
                            }
                            float _6264 = _6185.z - (_745.Csm.depthBias / _745.Csm.cascades[_5671].depthRange);
                            vec2 _6277 = vec2((_6185.x * 0.5) + 0.5, 0.5 - (_6185.y * 0.5)) * _745.Csm.shadowMapSize;
                            int _6280 = int(_745.Csm.shadowMapSize) - 1;
                            vec2 _6283 = _6277 - vec2(0.5);
                            float _9842;
                            if (_745.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6291 = floor(_6277);
                                vec2 _6193 = _6283 - _6291;
                                float _6194[3] = float[]((0.5 * (0.5 - _6193.x)) * (0.5 - _6193.x), 0.75 - (_6193.x * _6193.x), (0.5 * (0.5 + _6193.x)) * (0.5 + _6193.x));
                                float _6195[3] = float[]((0.5 * (0.5 - _6193.y)) * (0.5 - _6193.y), 0.75 - (_6193.y * _6193.y), (0.5 * (0.5 + _6193.y)) * (0.5 + _6193.y));
                                ivec2 _6361 = clamp(ivec2(_6291) + ivec2(-1), ivec2(0), ivec2(_6280));
                                float _9847;
                                do
                                {
                                    if (_5671 == 0u)
                                    {
                                        _9847 = texelFetch(CsmMap0, ivec3(_6361, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 1u)
                                    {
                                        _9847 = texelFetch(CsmMap1, ivec3(_6361, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 2u)
                                    {
                                        _9847 = texelFetch(CsmMap2, ivec3(_6361, 0).xy, 0).x;
                                        break;
                                    }
                                    _9847 = texelFetch(CsmMap3, ivec3(_6361, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13247 = clamp(ivec2(_6291) + ivec2(0, -1), ivec2(0), ivec2(_6280));
                                float _13308;
                                do
                                {
                                    if (_5671 == 0u)
                                    {
                                        _13308 = texelFetch(CsmMap0, ivec3(_13247, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 1u)
                                    {
                                        _13308 = texelFetch(CsmMap1, ivec3(_13247, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 2u)
                                    {
                                        _13308 = texelFetch(CsmMap2, ivec3(_13247, 0).xy, 0).x;
                                        break;
                                    }
                                    _13308 = texelFetch(CsmMap3, ivec3(_13247, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13327 = clamp(ivec2(_6291) + ivec2(1, -1), ivec2(0), ivec2(_6280));
                                float _13388;
                                do
                                {
                                    if (_5671 == 0u)
                                    {
                                        _13388 = texelFetch(CsmMap0, ivec3(_13327, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 1u)
                                    {
                                        _13388 = texelFetch(CsmMap1, ivec3(_13327, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 2u)
                                    {
                                        _13388 = texelFetch(CsmMap2, ivec3(_13327, 0).xy, 0).x;
                                        break;
                                    }
                                    _13388 = texelFetch(CsmMap3, ivec3(_13327, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13411 = clamp(ivec2(_6291) + ivec2(-1, 0), ivec2(0), ivec2(_6280));
                                float _13472;
                                do
                                {
                                    if (_5671 == 0u)
                                    {
                                        _13472 = texelFetch(CsmMap0, ivec3(_13411, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 1u)
                                    {
                                        _13472 = texelFetch(CsmMap1, ivec3(_13411, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 2u)
                                    {
                                        _13472 = texelFetch(CsmMap2, ivec3(_13411, 0).xy, 0).x;
                                        break;
                                    }
                                    _13472 = texelFetch(CsmMap3, ivec3(_13411, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13489 = clamp(ivec2(_6291), ivec2(0), ivec2(_6280));
                                float _13550;
                                do
                                {
                                    if (_5671 == 0u)
                                    {
                                        _13550 = texelFetch(CsmMap0, ivec3(_13489, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 1u)
                                    {
                                        _13550 = texelFetch(CsmMap1, ivec3(_13489, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 2u)
                                    {
                                        _13550 = texelFetch(CsmMap2, ivec3(_13489, 0).xy, 0).x;
                                        break;
                                    }
                                    _13550 = texelFetch(CsmMap3, ivec3(_13489, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13567 = clamp(ivec2(_6291) + ivec2(1, 0), ivec2(0), ivec2(_6280));
                                float _13628;
                                do
                                {
                                    if (_5671 == 0u)
                                    {
                                        _13628 = texelFetch(CsmMap0, ivec3(_13567, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 1u)
                                    {
                                        _13628 = texelFetch(CsmMap1, ivec3(_13567, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 2u)
                                    {
                                        _13628 = texelFetch(CsmMap2, ivec3(_13567, 0).xy, 0).x;
                                        break;
                                    }
                                    _13628 = texelFetch(CsmMap3, ivec3(_13567, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13654 = clamp(ivec2(_6291) + ivec2(-1, 1), ivec2(0), ivec2(_6280));
                                float _13715;
                                do
                                {
                                    if (_5671 == 0u)
                                    {
                                        _13715 = texelFetch(CsmMap0, ivec3(_13654, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 1u)
                                    {
                                        _13715 = texelFetch(CsmMap1, ivec3(_13654, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 2u)
                                    {
                                        _13715 = texelFetch(CsmMap2, ivec3(_13654, 0).xy, 0).x;
                                        break;
                                    }
                                    _13715 = texelFetch(CsmMap3, ivec3(_13654, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13732 = clamp(ivec2(_6291) + ivec2(0, 1), ivec2(0), ivec2(_6280));
                                float _13793;
                                do
                                {
                                    if (_5671 == 0u)
                                    {
                                        _13793 = texelFetch(CsmMap0, ivec3(_13732, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 1u)
                                    {
                                        _13793 = texelFetch(CsmMap1, ivec3(_13732, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 2u)
                                    {
                                        _13793 = texelFetch(CsmMap2, ivec3(_13732, 0).xy, 0).x;
                                        break;
                                    }
                                    _13793 = texelFetch(CsmMap3, ivec3(_13732, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13810 = clamp(ivec2(_6291) + ivec2(1), ivec2(0), ivec2(_6280));
                                float _13871;
                                do
                                {
                                    if (_5671 == 0u)
                                    {
                                        _13871 = texelFetch(CsmMap0, ivec3(_13810, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 1u)
                                    {
                                        _13871 = texelFetch(CsmMap1, ivec3(_13810, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5671 == 2u)
                                    {
                                        _13871 = texelFetch(CsmMap2, ivec3(_13810, 0).xy, 0).x;
                                        break;
                                    }
                                    _13871 = texelFetch(CsmMap3, ivec3(_13810, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _13875 = (((((((((_6194[0] * _6195[0]) * float(_6264 <= _9847)) + ((_6194[1] * _6195[0]) * float(_6264 <= _13308))) + ((_6194[2] * _6195[0]) * float(_6264 <= _13388))) + ((_6194[0] * _6195[1]) * float(_6264 <= _13472))) + ((_6194[1] * _6195[1]) * float(_6264 <= _13550))) + ((_6194[2] * _6195[1]) * float(_6264 <= _13628))) + ((_6194[0] * _6195[2]) * float(_6264 <= _13715))) + ((_6194[1] * _6195[2]) * float(_6264 <= _13793))) + ((_6194[2] * _6195[2]) * float(_6264 <= _13871));
                                _9842 = _13875;
                            }
                            else
                            {
                                float _9844;
                                if (_745.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _6392 = floor(_6283);
                                    vec2 _6202 = _6283 - _6392;
                                    ivec2 _6414 = clamp(ivec2(_6392), ivec2(0), ivec2(_6280));
                                    float _9836;
                                    do
                                    {
                                        if (_5671 == 0u)
                                        {
                                            _9836 = texelFetch(CsmMap0, ivec3(_6414, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 1u)
                                        {
                                            _9836 = texelFetch(CsmMap1, ivec3(_6414, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 2u)
                                        {
                                            _9836 = texelFetch(CsmMap2, ivec3(_6414, 0).xy, 0).x;
                                            break;
                                        }
                                        _9836 = texelFetch(CsmMap3, ivec3(_6414, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _13891 = clamp(ivec2(_6392) + ivec2(1, 0), ivec2(0), ivec2(_6280));
                                    float _13962;
                                    do
                                    {
                                        if (_5671 == 0u)
                                        {
                                            _13962 = texelFetch(CsmMap0, ivec3(_13891, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 1u)
                                        {
                                            _13962 = texelFetch(CsmMap1, ivec3(_13891, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 2u)
                                        {
                                            _13962 = texelFetch(CsmMap2, ivec3(_13891, 0).xy, 0).x;
                                            break;
                                        }
                                        _13962 = texelFetch(CsmMap3, ivec3(_13891, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _13983 = clamp(ivec2(_6392) + ivec2(0, 1), ivec2(0), ivec2(_6280));
                                    float _14054;
                                    do
                                    {
                                        if (_5671 == 0u)
                                        {
                                            _14054 = texelFetch(CsmMap0, ivec3(_13983, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 1u)
                                        {
                                            _14054 = texelFetch(CsmMap1, ivec3(_13983, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 2u)
                                        {
                                            _14054 = texelFetch(CsmMap2, ivec3(_13983, 0).xy, 0).x;
                                            break;
                                        }
                                        _14054 = texelFetch(CsmMap3, ivec3(_13983, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _14069 = clamp(ivec2(_6392) + ivec2(1), ivec2(0), ivec2(_6280));
                                    float _14140;
                                    do
                                    {
                                        if (_5671 == 0u)
                                        {
                                            _14140 = texelFetch(CsmMap0, ivec3(_14069, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 1u)
                                        {
                                            _14140 = texelFetch(CsmMap1, ivec3(_14069, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 2u)
                                        {
                                            _14140 = texelFetch(CsmMap2, ivec3(_14069, 0).xy, 0).x;
                                            break;
                                        }
                                        _14140 = texelFetch(CsmMap3, ivec3(_14069, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _9844 = (((((1.0 - _6202.x) * (1.0 - _6202.y)) * float(_6264 <= _9836)) + ((_6202.x * (1.0 - _6202.y)) * float(_6264 <= _13962))) + (((1.0 - _6202.x) * _6202.y) * float(_6264 <= _14054))) + ((_6202.x * _6202.y) * float(_6264 <= _14140));
                                }
                                else
                                {
                                    ivec2 _6456 = clamp(ivec2(floor(_6277)), ivec2(0), ivec2(_6280));
                                    float _9832;
                                    do
                                    {
                                        if (_5671 == 0u)
                                        {
                                            _9832 = texelFetch(CsmMap0, ivec3(_6456, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 1u)
                                        {
                                            _9832 = texelFetch(CsmMap1, ivec3(_6456, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5671 == 2u)
                                        {
                                            _9832 = texelFetch(CsmMap2, ivec3(_6456, 0).xy, 0).x;
                                            break;
                                        }
                                        _9832 = texelFetch(CsmMap3, ivec3(_6456, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _9844 = float(_6264 <= _9832);
                                }
                                _9842 = _9844;
                            }
                            _9851 = _9842;
                            break;
                        } while(false);
                        _9852 = mix(_9821, _9851, clamp((i_viewDepth - (_745.Csm.cascades[_9801].splitFar - _5643)) / _5643, 0.0, 1.0));
                    }
                    else
                    {
                        _9852 = _9821;
                    }
                    _9853 = _9852;
                    break;
                } while(false);
                _9854 = _9853;
                break;
            } while(false);
            _9879 = _9799 * _9854;
        }
        else
        {
            _9879 = _9799;
        }
        _9908 = _9879;
    }
    else
    {
        _9908 = vec3(0.0);
    }
    uvec3 _6685 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1702.ClusterGridData.tileSizePx)), uvec2(_1702.ClusterGridData.gridX - 1u, _1702.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1702.ClusterGridData.zNear)) * _1702.ClusterGridData.sliceScale) + _1702.ClusterGridData.sliceBias), 0.0, float(_1702.ClusterGridData.gridZ - 1u))));
    uint _6751 = (_6685.x + (_6685.y * _1702.ClusterGridData.gridX)) + ((_6685.z * _1702.ClusterGridData.gridX) * _1702.ClusterGridData.gridY);
    vec3 _9907;
    _9907 = _9908;
    mat4 _9502[6];
    mat4 _9512[6];
    mat4 _9532[6];
    mat4 _9542[6];
    vec3 _10339;
    float _10514;
    float _10549;
    float _10093;
    float _10203;
    for (uint _9906 = 0u; _9906 < LightGrid_1._data[_6751].count; _10203 = _10549, _10093 = _10514, _9907 = _10339, _9906++)
    {
        uint _5236 = LightGrid_1._data[_6751].offset + _9906;
        if (LightIndexList_1._data[_5236] < _1702.ClusterGridData.numPointLights)
        {
            vec3 _6766 = PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].position - i_worldPos;
            float _6768 = length(_6766);
            vec3 _6773 = _6766 / vec3(max(_6768, 9.9999997473787516355514526367188e-05));
            float _6795 = _6768 / PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].radius;
            float _6798 = _6795 * _6795;
            float _6803 = clamp(1.0 - (_6798 * _6798), 0.0, 1.0);
            vec3 _10183;
            do
            {
                float _6838 = clamp(dot(_9794, _6773), 0.0, 1.0);
                if (_6838 <= 0.0)
                {
                    _10183 = vec3(0.0);
                    break;
                }
                vec3 _6847 = normalize(_4134 + _6773);
                float _6853 = max(dot(_9794, _4134), 9.9999997473787516355514526367188e-05);
                float _6858 = clamp(dot(_9794, _6847), 0.0, 1.0);
                vec3 _6869 = mix(vec3(0.039999999105930328369140625), _9796, vec3(i_material.x));
                float _6913 = clamp(1.0 - clamp(dot(_4134, _6847), 0.0, 1.0), 0.0, 1.0);
                float _6916 = _6913 * _6913;
                vec3 _6927 = _6869 + ((vec3(1.0) - _6869) * ((_6916 * _6916) * _6913));
                float _6935 = max(_4163, 0.04500000178813934326171875);
                float _6938 = _6935 * _6935;
                float _6941 = _6938 * _6938;
                float _6949 = max(((_6858 * _6858) * (_6941 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6963 = max(_4163, 0.04500000178813934326171875);
                float _6970 = ((_6963 * _6963) * _6963) * _6963;
                _10183 = ((((((vec3(1.0) - _6927) * (1.0 - i_material.x)) * _9796) * vec3(0.3183098733425140380859375)) + (_6927 * ((_6941 / ((3.1415927410125732421875 * _6949) * _6949)) * (0.5 / max((_6838 * sqrt(((_6853 * _6853) * (1.0 - _6970)) + _6970)) + (_6853 * sqrt(((_6838 * _6838) * (1.0 - _6970)) + _6970)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].intensity) * ((_6803 * _6803) / max(_6768 * _6768, 9.9999997473787516355514526367188e-05)))) * _6838;
                break;
            } while(false);
            vec3 _10270;
            float _10550;
            if (any(greaterThan(_10183, vec3(0.0))))
            {
                float _10250;
                float _10551;
                do
                {
                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex < _1256.pointShadowCount)
                    {
                        float _10249;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _10249 = 1.0;
                                break;
                            }
                            vec4 _9540 = _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].posType;
                            vec4 _9541 = _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].params;
                            _9542[0] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].vp[0u]);
                            _9542[1] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].vp[1u]);
                            _9542[2] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].vp[2u]);
                            _9542[3] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].vp[3u]);
                            _9542[4] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].vp[4u]);
                            _9542[5] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].vp[5u]);
                            float _7097 = length(i_worldPos - _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].posType.xyz);
                            float _7107 = dot(_9794, i_worldPos - _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].posType.xyz) / max(_7097, 9.9999997473787516355514526367188e-05);
                            vec3 _7125 = i_worldPos + (_9794 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _7097) / _9541.z) * sqrt(clamp(1.0 - (_7107 * _7107), 0.0, 1.0)))));
                            vec3 _7130 = _7125 - _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex].posType.xyz;
                            vec3 _7041 = _7130;
                            uint _10238;
                            if (_9540.w < 0.5)
                            {
                                vec3 _7043 = abs(_7130);
                                uint _10239;
                                if ((_7043.x >= _7043.y) && (_7043.x >= _7043.z))
                                {
                                    _10239 = (_7041.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _10240;
                                    if (_7043.y >= _7043.z)
                                    {
                                        _10240 = (_7041.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _10240 = (_7041.z > 0.0) ? 4u : 5u;
                                    }
                                    _10239 = _10240;
                                }
                                _10238 = _10239;
                            }
                            else
                            {
                                _10238 = 0u;
                            }
                            if (_10238 >= uint(_9541.y))
                            {
                                _10249 = 1.0;
                                break;
                            }
                            vec4 _7044 = vec4(_7125, 1.0) * _9542[_10238];
                            if (_7044.w <= _9541.x)
                            {
                                _10249 = 1.0;
                                break;
                            }
                            float _7199 = _7044.x / _7044.w;
                            float _7204 = _7044.y / _7044.w;
                            if ((_9540.w >= 0.5) && ((abs(_7199) > 1.0) || (abs(_7204) > 1.0)))
                            {
                                _10249 = 1.0;
                                break;
                            }
                            int _7224 = int(_9541.z);
                            int _7236 = clamp(int(roundEven((((clamp(_7199, -1.0, 1.0) * 0.5) + 0.5) * float(_7224)) - 0.5)), 0, _7224 - 1);
                            int _7248 = clamp(int(roundEven(((0.5 - (clamp(_7204, -1.0, 1.0) * 0.5)) * float(_7224)) - 0.5)), 0, _7224 - 1);
                            int _7252 = int(_10238) * _7224;
                            int _7256 = (_7252 + _7224) - 1;
                            float _7261 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _7044.w);
                            int _7283 = clamp(_7236 + (-1), 0, _7224 - 1);
                            int _7295 = clamp(clamp(_7248 + (-1), 0, _7224 - 1) + _7252, _7252, _7256);
                            float _10245;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 0u)
                                {
                                    _10245 = texelFetch(PointShadowMap0, ivec3(_7283, _7295, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 1u)
                                {
                                    _10245 = texelFetch(PointShadowMap1, ivec3(_7283, _7295, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 2u)
                                {
                                    _10245 = texelFetch(PointShadowMap2, ivec3(_7283, _7295, 0).xy, 0).x;
                                    break;
                                }
                                _10245 = texelFetch(PointShadowMap3, ivec3(_7283, _7295, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12587 = clamp(_7236, 0, _7224 - 1);
                            int _12592 = clamp(clamp(_7248 + (-1), 0, _7224 - 1) + _7252, _7252, _7256);
                            float _12649;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 0u)
                                {
                                    _12649 = texelFetch(PointShadowMap0, ivec3(_12587, _12592, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 1u)
                                {
                                    _12649 = texelFetch(PointShadowMap1, ivec3(_12587, _12592, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 2u)
                                {
                                    _12649 = texelFetch(PointShadowMap2, ivec3(_12587, _12592, 0).xy, 0).x;
                                    break;
                                }
                                _12649 = texelFetch(PointShadowMap3, ivec3(_12587, _12592, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12668 = clamp(_7236 + 1, 0, _7224 - 1);
                            int _12673 = clamp(clamp(_7248 + (-1), 0, _7224 - 1) + _7252, _7252, _7256);
                            float _12730;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 0u)
                                {
                                    _12730 = texelFetch(PointShadowMap0, ivec3(_12668, _12673, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 1u)
                                {
                                    _12730 = texelFetch(PointShadowMap1, ivec3(_12668, _12673, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 2u)
                                {
                                    _12730 = texelFetch(PointShadowMap2, ivec3(_12668, _12673, 0).xy, 0).x;
                                    break;
                                }
                                _12730 = texelFetch(PointShadowMap3, ivec3(_12668, _12673, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12755 = clamp(_7236 + (-1), 0, _7224 - 1);
                            int _12760 = clamp(clamp(_7248, 0, _7224 - 1) + _7252, _7252, _7256);
                            float _12817;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 0u)
                                {
                                    _12817 = texelFetch(PointShadowMap0, ivec3(_12755, _12760, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 1u)
                                {
                                    _12817 = texelFetch(PointShadowMap1, ivec3(_12755, _12760, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 2u)
                                {
                                    _12817 = texelFetch(PointShadowMap2, ivec3(_12755, _12760, 0).xy, 0).x;
                                    break;
                                }
                                _12817 = texelFetch(PointShadowMap3, ivec3(_12755, _12760, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12834 = clamp(_7236, 0, _7224 - 1);
                            int _12839 = clamp(clamp(_7248, 0, _7224 - 1) + _7252, _7252, _7256);
                            float _12896;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 0u)
                                {
                                    _12896 = texelFetch(PointShadowMap0, ivec3(_12834, _12839, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 1u)
                                {
                                    _12896 = texelFetch(PointShadowMap1, ivec3(_12834, _12839, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 2u)
                                {
                                    _12896 = texelFetch(PointShadowMap2, ivec3(_12834, _12839, 0).xy, 0).x;
                                    break;
                                }
                                _12896 = texelFetch(PointShadowMap3, ivec3(_12834, _12839, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12913 = clamp(_7236 + 1, 0, _7224 - 1);
                            int _12918 = clamp(clamp(_7248, 0, _7224 - 1) + _7252, _7252, _7256);
                            float _12975;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 0u)
                                {
                                    _12975 = texelFetch(PointShadowMap0, ivec3(_12913, _12918, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 1u)
                                {
                                    _12975 = texelFetch(PointShadowMap1, ivec3(_12913, _12918, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 2u)
                                {
                                    _12975 = texelFetch(PointShadowMap2, ivec3(_12913, _12918, 0).xy, 0).x;
                                    break;
                                }
                                _12975 = texelFetch(PointShadowMap3, ivec3(_12913, _12918, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _13003 = clamp(_7236 + (-1), 0, _7224 - 1);
                            int _13008 = clamp(clamp(_7248 + 1, 0, _7224 - 1) + _7252, _7252, _7256);
                            float _13065;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 0u)
                                {
                                    _13065 = texelFetch(PointShadowMap0, ivec3(_13003, _13008, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 1u)
                                {
                                    _13065 = texelFetch(PointShadowMap1, ivec3(_13003, _13008, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 2u)
                                {
                                    _13065 = texelFetch(PointShadowMap2, ivec3(_13003, _13008, 0).xy, 0).x;
                                    break;
                                }
                                _13065 = texelFetch(PointShadowMap3, ivec3(_13003, _13008, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _13082 = clamp(_7236, 0, _7224 - 1);
                            int _13087 = clamp(clamp(_7248 + 1, 0, _7224 - 1) + _7252, _7252, _7256);
                            float _13144;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 0u)
                                {
                                    _13144 = texelFetch(PointShadowMap0, ivec3(_13082, _13087, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 1u)
                                {
                                    _13144 = texelFetch(PointShadowMap1, ivec3(_13082, _13087, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 2u)
                                {
                                    _13144 = texelFetch(PointShadowMap2, ivec3(_13082, _13087, 0).xy, 0).x;
                                    break;
                                }
                                _13144 = texelFetch(PointShadowMap3, ivec3(_13082, _13087, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _13161 = clamp(_7236 + 1, 0, _7224 - 1);
                            int _13166 = clamp(clamp(_7248 + 1, 0, _7224 - 1) + _7252, _7252, _7256);
                            float _13223;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 0u)
                                {
                                    _13223 = texelFetch(PointShadowMap0, ivec3(_13161, _13166, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 1u)
                                {
                                    _13223 = texelFetch(PointShadowMap1, ivec3(_13161, _13166, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 2u)
                                {
                                    _13223 = texelFetch(PointShadowMap2, ivec3(_13161, _13166, 0).xy, 0).x;
                                    break;
                                }
                                _13223 = texelFetch(PointShadowMap3, ivec3(_13161, _13166, 0).xy, 0).x;
                                break;
                            } while(false);
                            _10249 = ((((((((float(_10245 >= (_7044.w - _7261)) + ((_12649 >= (_7044.w - _7261)) ? 2.0 : 0.0)) + float(_12730 >= (_7044.w - _7261))) + ((_12817 >= (_7044.w - _7261)) ? 2.0 : 0.0)) + ((_12896 >= (_7044.w - _7261)) ? 4.0 : 0.0)) + ((_12975 >= (_7044.w - _7261)) ? 2.0 : 0.0)) + float(_13065 >= (_7044.w - _7261))) + ((_13144 >= (_7044.w - _7261)) ? 2.0 : 0.0)) + float(_13223 >= (_7044.w - _7261))) * 0.0625;
                            break;
                        } while(false);
                        _10551 = _10203;
                        _10250 = _10249;
                        break;
                    }
                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].shadowIndex == 4294967295u)
                    {
                        float _10199;
                        do
                        {
                            uint _10184;
                            _10184 = 0u;
                            bool _10197;
                            float _10200;
                            SPIRV_CROSS_LOOP
                            for (;;)
                            {
                                if (_10184 < _1256.pointShadowCount)
                                {
                                    if (uint(_1256.PointShadows[_10184].posType.w) != 0u)
                                    {
                                        uint _7441 = _10184 + uint(1);
                                        _10184 = _7441;
                                        continue;
                                    }
                                    vec3 _7427 = _1256.PointShadows[_10184].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_5236]].position;
                                    if (dot(_7427, _7427) > 9.9999999392252902907785028219223e-09)
                                    {
                                        uint _7441 = _10184 + uint(1);
                                        _10184 = _7441;
                                        continue;
                                    }
                                    float _10196;
                                    do
                                    {
                                        if (i_material.z < 0.5)
                                        {
                                            _10196 = 1.0;
                                            break;
                                        }
                                        vec4 _9530 = _1256.PointShadows[_10184].posType;
                                        vec4 _9531 = _1256.PointShadows[_10184].params;
                                        _9532[0] = spvWorkaroundRowMajor(_1256.PointShadows[_10184].vp[0u]);
                                        _9532[1] = spvWorkaroundRowMajor(_1256.PointShadows[_10184].vp[1u]);
                                        _9532[2] = spvWorkaroundRowMajor(_1256.PointShadows[_10184].vp[2u]);
                                        _9532[3] = spvWorkaroundRowMajor(_1256.PointShadows[_10184].vp[3u]);
                                        _9532[4] = spvWorkaroundRowMajor(_1256.PointShadows[_10184].vp[4u]);
                                        _9532[5] = spvWorkaroundRowMajor(_1256.PointShadows[_10184].vp[5u]);
                                        float _7509 = length(i_worldPos - _1256.PointShadows[_10184].posType.xyz);
                                        float _7519 = dot(_9794, i_worldPos - _1256.PointShadows[_10184].posType.xyz) / max(_7509, 9.9999997473787516355514526367188e-05);
                                        vec3 _7537 = i_worldPos + (_9794 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _7509) / _9531.z) * sqrt(clamp(1.0 - (_7519 * _7519), 0.0, 1.0)))));
                                        vec3 _7542 = _7537 - _1256.PointShadows[_10184].posType.xyz;
                                        vec3 _7453 = _7542;
                                        uint _10185;
                                        if (_9530.w < 0.5)
                                        {
                                            vec3 _7455 = abs(_7542);
                                            uint _10186;
                                            if ((_7455.x >= _7455.y) && (_7455.x >= _7455.z))
                                            {
                                                _10186 = (_7453.x > 0.0) ? 0u : 1u;
                                            }
                                            else
                                            {
                                                uint _10187;
                                                if (_7455.y >= _7455.z)
                                                {
                                                    _10187 = (_7453.y > 0.0) ? 2u : 3u;
                                                }
                                                else
                                                {
                                                    _10187 = (_7453.z > 0.0) ? 4u : 5u;
                                                }
                                                _10186 = _10187;
                                            }
                                            _10185 = _10186;
                                        }
                                        else
                                        {
                                            _10185 = 0u;
                                        }
                                        if (_10185 >= uint(_9531.y))
                                        {
                                            _10196 = 1.0;
                                            break;
                                        }
                                        vec4 _7456 = vec4(_7537, 1.0) * _9532[_10185];
                                        if (_7456.w <= _9531.x)
                                        {
                                            _10196 = 1.0;
                                            break;
                                        }
                                        float _7611 = _7456.x / _7456.w;
                                        float _7616 = _7456.y / _7456.w;
                                        if ((_9530.w >= 0.5) && ((abs(_7611) > 1.0) || (abs(_7616) > 1.0)))
                                        {
                                            _10196 = 1.0;
                                            break;
                                        }
                                        int _7636 = int(_9531.z);
                                        int _7648 = clamp(int(roundEven((((clamp(_7611, -1.0, 1.0) * 0.5) + 0.5) * float(_7636)) - 0.5)), 0, _7636 - 1);
                                        int _7660 = clamp(int(roundEven(((0.5 - (clamp(_7616, -1.0, 1.0) * 0.5)) * float(_7636)) - 0.5)), 0, _7636 - 1);
                                        int _7664 = int(_10185) * _7636;
                                        int _7668 = (_7664 + _7636) - 1;
                                        float _7673 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _7456.w);
                                        int _7695 = clamp(_7648 + (-1), 0, _7636 - 1);
                                        int _7707 = clamp(clamp(_7660 + (-1), 0, _7636 - 1) + _7664, _7664, _7668);
                                        float _10192;
                                        do
                                        {
                                            if (_10184 == 0u)
                                            {
                                                _10192 = texelFetch(PointShadowMap0, ivec3(_7695, _7707, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 1u)
                                            {
                                                _10192 = texelFetch(PointShadowMap1, ivec3(_7695, _7707, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 2u)
                                            {
                                                _10192 = texelFetch(PointShadowMap2, ivec3(_7695, _7707, 0).xy, 0).x;
                                                break;
                                            }
                                            _10192 = texelFetch(PointShadowMap3, ivec3(_7695, _7707, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _11929 = clamp(_7648, 0, _7636 - 1);
                                        int _11934 = clamp(clamp(_7660 + (-1), 0, _7636 - 1) + _7664, _7664, _7668);
                                        float _11991;
                                        do
                                        {
                                            if (_10184 == 0u)
                                            {
                                                _11991 = texelFetch(PointShadowMap0, ivec3(_11929, _11934, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 1u)
                                            {
                                                _11991 = texelFetch(PointShadowMap1, ivec3(_11929, _11934, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 2u)
                                            {
                                                _11991 = texelFetch(PointShadowMap2, ivec3(_11929, _11934, 0).xy, 0).x;
                                                break;
                                            }
                                            _11991 = texelFetch(PointShadowMap3, ivec3(_11929, _11934, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12010 = clamp(_7648 + 1, 0, _7636 - 1);
                                        int _12015 = clamp(clamp(_7660 + (-1), 0, _7636 - 1) + _7664, _7664, _7668);
                                        float _12072;
                                        do
                                        {
                                            if (_10184 == 0u)
                                            {
                                                _12072 = texelFetch(PointShadowMap0, ivec3(_12010, _12015, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 1u)
                                            {
                                                _12072 = texelFetch(PointShadowMap1, ivec3(_12010, _12015, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 2u)
                                            {
                                                _12072 = texelFetch(PointShadowMap2, ivec3(_12010, _12015, 0).xy, 0).x;
                                                break;
                                            }
                                            _12072 = texelFetch(PointShadowMap3, ivec3(_12010, _12015, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12097 = clamp(_7648 + (-1), 0, _7636 - 1);
                                        int _12102 = clamp(clamp(_7660, 0, _7636 - 1) + _7664, _7664, _7668);
                                        float _12159;
                                        do
                                        {
                                            if (_10184 == 0u)
                                            {
                                                _12159 = texelFetch(PointShadowMap0, ivec3(_12097, _12102, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 1u)
                                            {
                                                _12159 = texelFetch(PointShadowMap1, ivec3(_12097, _12102, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 2u)
                                            {
                                                _12159 = texelFetch(PointShadowMap2, ivec3(_12097, _12102, 0).xy, 0).x;
                                                break;
                                            }
                                            _12159 = texelFetch(PointShadowMap3, ivec3(_12097, _12102, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12176 = clamp(_7648, 0, _7636 - 1);
                                        int _12181 = clamp(clamp(_7660, 0, _7636 - 1) + _7664, _7664, _7668);
                                        float _12238;
                                        do
                                        {
                                            if (_10184 == 0u)
                                            {
                                                _12238 = texelFetch(PointShadowMap0, ivec3(_12176, _12181, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 1u)
                                            {
                                                _12238 = texelFetch(PointShadowMap1, ivec3(_12176, _12181, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 2u)
                                            {
                                                _12238 = texelFetch(PointShadowMap2, ivec3(_12176, _12181, 0).xy, 0).x;
                                                break;
                                            }
                                            _12238 = texelFetch(PointShadowMap3, ivec3(_12176, _12181, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12255 = clamp(_7648 + 1, 0, _7636 - 1);
                                        int _12260 = clamp(clamp(_7660, 0, _7636 - 1) + _7664, _7664, _7668);
                                        float _12317;
                                        do
                                        {
                                            if (_10184 == 0u)
                                            {
                                                _12317 = texelFetch(PointShadowMap0, ivec3(_12255, _12260, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 1u)
                                            {
                                                _12317 = texelFetch(PointShadowMap1, ivec3(_12255, _12260, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 2u)
                                            {
                                                _12317 = texelFetch(PointShadowMap2, ivec3(_12255, _12260, 0).xy, 0).x;
                                                break;
                                            }
                                            _12317 = texelFetch(PointShadowMap3, ivec3(_12255, _12260, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12345 = clamp(_7648 + (-1), 0, _7636 - 1);
                                        int _12350 = clamp(clamp(_7660 + 1, 0, _7636 - 1) + _7664, _7664, _7668);
                                        float _12407;
                                        do
                                        {
                                            if (_10184 == 0u)
                                            {
                                                _12407 = texelFetch(PointShadowMap0, ivec3(_12345, _12350, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 1u)
                                            {
                                                _12407 = texelFetch(PointShadowMap1, ivec3(_12345, _12350, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 2u)
                                            {
                                                _12407 = texelFetch(PointShadowMap2, ivec3(_12345, _12350, 0).xy, 0).x;
                                                break;
                                            }
                                            _12407 = texelFetch(PointShadowMap3, ivec3(_12345, _12350, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12424 = clamp(_7648, 0, _7636 - 1);
                                        int _12429 = clamp(clamp(_7660 + 1, 0, _7636 - 1) + _7664, _7664, _7668);
                                        float _12486;
                                        do
                                        {
                                            if (_10184 == 0u)
                                            {
                                                _12486 = texelFetch(PointShadowMap0, ivec3(_12424, _12429, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 1u)
                                            {
                                                _12486 = texelFetch(PointShadowMap1, ivec3(_12424, _12429, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 2u)
                                            {
                                                _12486 = texelFetch(PointShadowMap2, ivec3(_12424, _12429, 0).xy, 0).x;
                                                break;
                                            }
                                            _12486 = texelFetch(PointShadowMap3, ivec3(_12424, _12429, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12503 = clamp(_7648 + 1, 0, _7636 - 1);
                                        int _12508 = clamp(clamp(_7660 + 1, 0, _7636 - 1) + _7664, _7664, _7668);
                                        float _12565;
                                        do
                                        {
                                            if (_10184 == 0u)
                                            {
                                                _12565 = texelFetch(PointShadowMap0, ivec3(_12503, _12508, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 1u)
                                            {
                                                _12565 = texelFetch(PointShadowMap1, ivec3(_12503, _12508, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10184 == 2u)
                                            {
                                                _12565 = texelFetch(PointShadowMap2, ivec3(_12503, _12508, 0).xy, 0).x;
                                                break;
                                            }
                                            _12565 = texelFetch(PointShadowMap3, ivec3(_12503, _12508, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _10196 = ((((((((float(_10192 >= (_7456.w - _7673)) + ((_11991 >= (_7456.w - _7673)) ? 2.0 : 0.0)) + float(_12072 >= (_7456.w - _7673))) + ((_12159 >= (_7456.w - _7673)) ? 2.0 : 0.0)) + ((_12238 >= (_7456.w - _7673)) ? 4.0 : 0.0)) + ((_12317 >= (_7456.w - _7673)) ? 2.0 : 0.0)) + float(_12407 >= (_7456.w - _7673))) + ((_12486 >= (_7456.w - _7673)) ? 2.0 : 0.0)) + float(_12565 >= (_7456.w - _7673))) * 0.0625;
                                        break;
                                    } while(false);
                                    _10200 = _10196;
                                    _10197 = true;
                                    break;
                                }
                                else
                                {
                                    _10200 = _10203;
                                    _10197 = false;
                                    break;
                                }
                            }
                            if (_10197)
                            {
                                _10199 = _10200;
                                break;
                            }
                            _10199 = 1.0;
                            break;
                        } while(false);
                        _10551 = _10199;
                        _10250 = _10199;
                        break;
                    }
                    _10551 = _10203;
                    _10250 = 1.0;
                    break;
                } while(false);
                _10550 = _10551;
                _10270 = _10183 * _10250;
            }
            else
            {
                _10550 = _10203;
                _10270 = _10183;
            }
            _10549 = _10550;
            _10514 = _10093;
            _10339 = _9907 + _10270;
        }
        else
        {
            uint _5289 = LightIndexList_1._data[_5236] - _1702.ClusterGridData.numPointLights;
            vec3 _7826 = SpotLightsBuffer_1._data[_5289].position - i_worldPos;
            float _7828 = length(_7826);
            vec3 _7833 = _7826 / vec3(max(_7828, 9.9999997473787516355514526367188e-05));
            float _7867 = _7828 / SpotLightsBuffer_1._data[_5289].radius;
            float _7870 = _7867 * _7867;
            float _7875 = clamp(1.0 - (_7870 * _7870), 0.0, 1.0);
            float _7892 = clamp((dot(-_7833, SpotLightsBuffer_1._data[_5289].direction) * SpotLightsBuffer_1._data[_5289].spotScale) + SpotLightsBuffer_1._data[_5289].spotOffset, 0.0, 1.0);
            vec3 _10073;
            do
            {
                float _7922 = clamp(dot(_9794, _7833), 0.0, 1.0);
                if (_7922 <= 0.0)
                {
                    _10073 = vec3(0.0);
                    break;
                }
                vec3 _7931 = normalize(_4134 + _7833);
                float _7937 = max(dot(_9794, _4134), 9.9999997473787516355514526367188e-05);
                float _7942 = clamp(dot(_9794, _7931), 0.0, 1.0);
                vec3 _7953 = mix(vec3(0.039999999105930328369140625), _9796, vec3(i_material.x));
                float _7997 = clamp(1.0 - clamp(dot(_4134, _7931), 0.0, 1.0), 0.0, 1.0);
                float _8000 = _7997 * _7997;
                vec3 _8011 = _7953 + ((vec3(1.0) - _7953) * ((_8000 * _8000) * _7997));
                float _8019 = max(_4163, 0.04500000178813934326171875);
                float _8022 = _8019 * _8019;
                float _8025 = _8022 * _8022;
                float _8033 = max(((_7942 * _7942) * (_8025 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _8047 = max(_4163, 0.04500000178813934326171875);
                float _8054 = ((_8047 * _8047) * _8047) * _8047;
                _10073 = ((((((vec3(1.0) - _8011) * (1.0 - i_material.x)) * _9796) * vec3(0.3183098733425140380859375)) + (_8011 * ((_8025 / ((3.1415927410125732421875 * _8033) * _8033)) * (0.5 / max((_7922 * sqrt(((_7937 * _7937) * (1.0 - _8054)) + _8054)) + (_7937 * sqrt(((_7922 * _7922) * (1.0 - _8054)) + _8054)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_5289].color * SpotLightsBuffer_1._data[_5289].intensity) * (((_7875 * _7875) / max(_7828 * _7828, 9.9999997473787516355514526367188e-05)) * (_7892 * _7892)))) * _7922;
                break;
            } while(false);
            vec3 _10161;
            float _10536;
            if (any(greaterThan(_10073, vec3(0.0))))
            {
                uint _5321 = LightIndexList_1._data[_5236] - _1702.ClusterGridData.numPointLights;
                uint _5324 = LightIndexList_1._data[_5236] - _1702.ClusterGridData.numPointLights;
                float _10141;
                float _10537;
                do
                {
                    if (SpotLightsBuffer_1._data[_5321].shadowIndex < _1256.pointShadowCount)
                    {
                        float _10140;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _10140 = 1.0;
                                break;
                            }
                            vec4 _9510 = _1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].posType;
                            vec4 _9511 = _1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].params;
                            _9512[0] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].vp[0u]);
                            _9512[1] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].vp[1u]);
                            _9512[2] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].vp[2u]);
                            _9512[3] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].vp[3u]);
                            _9512[4] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].vp[4u]);
                            _9512[5] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].vp[5u]);
                            float _8181 = length(i_worldPos - _1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].posType.xyz);
                            float _8191 = dot(_9794, i_worldPos - _1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].posType.xyz) / max(_8181, 9.9999997473787516355514526367188e-05);
                            vec3 _8209 = i_worldPos + (_9794 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8181) / _9511.z) * sqrt(clamp(1.0 - (_8191 * _8191), 0.0, 1.0)))));
                            vec3 _8214 = _8209 - _1256.PointShadows[SpotLightsBuffer_1._data[_5321].shadowIndex].posType.xyz;
                            vec3 _8125 = _8214;
                            uint _10129;
                            if (_9510.w < 0.5)
                            {
                                vec3 _8127 = abs(_8214);
                                uint _10130;
                                if ((_8127.x >= _8127.y) && (_8127.x >= _8127.z))
                                {
                                    _10130 = (_8125.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _10131;
                                    if (_8127.y >= _8127.z)
                                    {
                                        _10131 = (_8125.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _10131 = (_8125.z > 0.0) ? 4u : 5u;
                                    }
                                    _10130 = _10131;
                                }
                                _10129 = _10130;
                            }
                            else
                            {
                                _10129 = 0u;
                            }
                            if (_10129 >= uint(_9511.y))
                            {
                                _10140 = 1.0;
                                break;
                            }
                            vec4 _8128 = vec4(_8209, 1.0) * _9512[_10129];
                            if (_8128.w <= _9511.x)
                            {
                                _10140 = 1.0;
                                break;
                            }
                            float _8283 = _8128.x / _8128.w;
                            float _8288 = _8128.y / _8128.w;
                            if ((_9510.w >= 0.5) && ((abs(_8283) > 1.0) || (abs(_8288) > 1.0)))
                            {
                                _10140 = 1.0;
                                break;
                            }
                            int _8308 = int(_9511.z);
                            int _8320 = clamp(int(roundEven((((clamp(_8283, -1.0, 1.0) * 0.5) + 0.5) * float(_8308)) - 0.5)), 0, _8308 - 1);
                            int _8332 = clamp(int(roundEven(((0.5 - (clamp(_8288, -1.0, 1.0) * 0.5)) * float(_8308)) - 0.5)), 0, _8308 - 1);
                            int _8336 = int(_10129) * _8308;
                            int _8340 = (_8336 + _8308) - 1;
                            float _8345 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8128.w);
                            int _8367 = clamp(_8320 + (-1), 0, _8308 - 1);
                            int _8379 = clamp(clamp(_8332 + (-1), 0, _8308 - 1) + _8336, _8336, _8340);
                            float _10136;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 0u)
                                {
                                    _10136 = texelFetch(PointShadowMap0, ivec3(_8367, _8379, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 1u)
                                {
                                    _10136 = texelFetch(PointShadowMap1, ivec3(_8367, _8379, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 2u)
                                {
                                    _10136 = texelFetch(PointShadowMap2, ivec3(_8367, _8379, 0).xy, 0).x;
                                    break;
                                }
                                _10136 = texelFetch(PointShadowMap3, ivec3(_8367, _8379, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11271 = clamp(_8320, 0, _8308 - 1);
                            int _11276 = clamp(clamp(_8332 + (-1), 0, _8308 - 1) + _8336, _8336, _8340);
                            float _11333;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 0u)
                                {
                                    _11333 = texelFetch(PointShadowMap0, ivec3(_11271, _11276, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 1u)
                                {
                                    _11333 = texelFetch(PointShadowMap1, ivec3(_11271, _11276, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 2u)
                                {
                                    _11333 = texelFetch(PointShadowMap2, ivec3(_11271, _11276, 0).xy, 0).x;
                                    break;
                                }
                                _11333 = texelFetch(PointShadowMap3, ivec3(_11271, _11276, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11352 = clamp(_8320 + 1, 0, _8308 - 1);
                            int _11357 = clamp(clamp(_8332 + (-1), 0, _8308 - 1) + _8336, _8336, _8340);
                            float _11414;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 0u)
                                {
                                    _11414 = texelFetch(PointShadowMap0, ivec3(_11352, _11357, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 1u)
                                {
                                    _11414 = texelFetch(PointShadowMap1, ivec3(_11352, _11357, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 2u)
                                {
                                    _11414 = texelFetch(PointShadowMap2, ivec3(_11352, _11357, 0).xy, 0).x;
                                    break;
                                }
                                _11414 = texelFetch(PointShadowMap3, ivec3(_11352, _11357, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11439 = clamp(_8320 + (-1), 0, _8308 - 1);
                            int _11444 = clamp(clamp(_8332, 0, _8308 - 1) + _8336, _8336, _8340);
                            float _11501;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 0u)
                                {
                                    _11501 = texelFetch(PointShadowMap0, ivec3(_11439, _11444, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 1u)
                                {
                                    _11501 = texelFetch(PointShadowMap1, ivec3(_11439, _11444, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 2u)
                                {
                                    _11501 = texelFetch(PointShadowMap2, ivec3(_11439, _11444, 0).xy, 0).x;
                                    break;
                                }
                                _11501 = texelFetch(PointShadowMap3, ivec3(_11439, _11444, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11518 = clamp(_8320, 0, _8308 - 1);
                            int _11523 = clamp(clamp(_8332, 0, _8308 - 1) + _8336, _8336, _8340);
                            float _11580;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 0u)
                                {
                                    _11580 = texelFetch(PointShadowMap0, ivec3(_11518, _11523, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 1u)
                                {
                                    _11580 = texelFetch(PointShadowMap1, ivec3(_11518, _11523, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 2u)
                                {
                                    _11580 = texelFetch(PointShadowMap2, ivec3(_11518, _11523, 0).xy, 0).x;
                                    break;
                                }
                                _11580 = texelFetch(PointShadowMap3, ivec3(_11518, _11523, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11597 = clamp(_8320 + 1, 0, _8308 - 1);
                            int _11602 = clamp(clamp(_8332, 0, _8308 - 1) + _8336, _8336, _8340);
                            float _11659;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 0u)
                                {
                                    _11659 = texelFetch(PointShadowMap0, ivec3(_11597, _11602, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 1u)
                                {
                                    _11659 = texelFetch(PointShadowMap1, ivec3(_11597, _11602, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 2u)
                                {
                                    _11659 = texelFetch(PointShadowMap2, ivec3(_11597, _11602, 0).xy, 0).x;
                                    break;
                                }
                                _11659 = texelFetch(PointShadowMap3, ivec3(_11597, _11602, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11687 = clamp(_8320 + (-1), 0, _8308 - 1);
                            int _11692 = clamp(clamp(_8332 + 1, 0, _8308 - 1) + _8336, _8336, _8340);
                            float _11749;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 0u)
                                {
                                    _11749 = texelFetch(PointShadowMap0, ivec3(_11687, _11692, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 1u)
                                {
                                    _11749 = texelFetch(PointShadowMap1, ivec3(_11687, _11692, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 2u)
                                {
                                    _11749 = texelFetch(PointShadowMap2, ivec3(_11687, _11692, 0).xy, 0).x;
                                    break;
                                }
                                _11749 = texelFetch(PointShadowMap3, ivec3(_11687, _11692, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11766 = clamp(_8320, 0, _8308 - 1);
                            int _11771 = clamp(clamp(_8332 + 1, 0, _8308 - 1) + _8336, _8336, _8340);
                            float _11828;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 0u)
                                {
                                    _11828 = texelFetch(PointShadowMap0, ivec3(_11766, _11771, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 1u)
                                {
                                    _11828 = texelFetch(PointShadowMap1, ivec3(_11766, _11771, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 2u)
                                {
                                    _11828 = texelFetch(PointShadowMap2, ivec3(_11766, _11771, 0).xy, 0).x;
                                    break;
                                }
                                _11828 = texelFetch(PointShadowMap3, ivec3(_11766, _11771, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11845 = clamp(_8320 + 1, 0, _8308 - 1);
                            int _11850 = clamp(clamp(_8332 + 1, 0, _8308 - 1) + _8336, _8336, _8340);
                            float _11907;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 0u)
                                {
                                    _11907 = texelFetch(PointShadowMap0, ivec3(_11845, _11850, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 1u)
                                {
                                    _11907 = texelFetch(PointShadowMap1, ivec3(_11845, _11850, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5321].shadowIndex == 2u)
                                {
                                    _11907 = texelFetch(PointShadowMap2, ivec3(_11845, _11850, 0).xy, 0).x;
                                    break;
                                }
                                _11907 = texelFetch(PointShadowMap3, ivec3(_11845, _11850, 0).xy, 0).x;
                                break;
                            } while(false);
                            _10140 = ((((((((float(_10136 >= (_8128.w - _8345)) + ((_11333 >= (_8128.w - _8345)) ? 2.0 : 0.0)) + float(_11414 >= (_8128.w - _8345))) + ((_11501 >= (_8128.w - _8345)) ? 2.0 : 0.0)) + ((_11580 >= (_8128.w - _8345)) ? 4.0 : 0.0)) + ((_11659 >= (_8128.w - _8345)) ? 2.0 : 0.0)) + float(_11749 >= (_8128.w - _8345))) + ((_11828 >= (_8128.w - _8345)) ? 2.0 : 0.0)) + float(_11907 >= (_8128.w - _8345))) * 0.0625;
                            break;
                        } while(false);
                        _10537 = _10093;
                        _10141 = _10140;
                        break;
                    }
                    if (SpotLightsBuffer_1._data[_5321].shadowIndex == 4294967295u)
                    {
                        float _10089;
                        do
                        {
                            uint _10074;
                            _10074 = 0u;
                            bool _10087;
                            float _10090;
                            SPIRV_CROSS_LOOP
                            for (;;)
                            {
                                if (_10074 < _1256.pointShadowCount)
                                {
                                    if (uint(_1256.PointShadows[_10074].posType.w) != 1u)
                                    {
                                        uint _8525 = _10074 + uint(1);
                                        _10074 = _8525;
                                        continue;
                                    }
                                    vec3 _8511 = _1256.PointShadows[_10074].posType.xyz - SpotLightsBuffer_1._data[_5324].position;
                                    if (dot(_8511, _8511) > 9.9999999392252902907785028219223e-09)
                                    {
                                        uint _8525 = _10074 + uint(1);
                                        _10074 = _8525;
                                        continue;
                                    }
                                    float _10086;
                                    do
                                    {
                                        if (i_material.z < 0.5)
                                        {
                                            _10086 = 1.0;
                                            break;
                                        }
                                        vec4 _9500 = _1256.PointShadows[_10074].posType;
                                        vec4 _9501 = _1256.PointShadows[_10074].params;
                                        _9502[0] = spvWorkaroundRowMajor(_1256.PointShadows[_10074].vp[0u]);
                                        _9502[1] = spvWorkaroundRowMajor(_1256.PointShadows[_10074].vp[1u]);
                                        _9502[2] = spvWorkaroundRowMajor(_1256.PointShadows[_10074].vp[2u]);
                                        _9502[3] = spvWorkaroundRowMajor(_1256.PointShadows[_10074].vp[3u]);
                                        _9502[4] = spvWorkaroundRowMajor(_1256.PointShadows[_10074].vp[4u]);
                                        _9502[5] = spvWorkaroundRowMajor(_1256.PointShadows[_10074].vp[5u]);
                                        float _8593 = length(i_worldPos - _1256.PointShadows[_10074].posType.xyz);
                                        float _8603 = dot(_9794, i_worldPos - _1256.PointShadows[_10074].posType.xyz) / max(_8593, 9.9999997473787516355514526367188e-05);
                                        vec3 _8621 = i_worldPos + (_9794 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8593) / _9501.z) * sqrt(clamp(1.0 - (_8603 * _8603), 0.0, 1.0)))));
                                        vec3 _8626 = _8621 - _1256.PointShadows[_10074].posType.xyz;
                                        vec3 _8537 = _8626;
                                        uint _10075;
                                        if (_9500.w < 0.5)
                                        {
                                            vec3 _8539 = abs(_8626);
                                            uint _10076;
                                            if ((_8539.x >= _8539.y) && (_8539.x >= _8539.z))
                                            {
                                                _10076 = (_8537.x > 0.0) ? 0u : 1u;
                                            }
                                            else
                                            {
                                                uint _10077;
                                                if (_8539.y >= _8539.z)
                                                {
                                                    _10077 = (_8537.y > 0.0) ? 2u : 3u;
                                                }
                                                else
                                                {
                                                    _10077 = (_8537.z > 0.0) ? 4u : 5u;
                                                }
                                                _10076 = _10077;
                                            }
                                            _10075 = _10076;
                                        }
                                        else
                                        {
                                            _10075 = 0u;
                                        }
                                        if (_10075 >= uint(_9501.y))
                                        {
                                            _10086 = 1.0;
                                            break;
                                        }
                                        vec4 _8540 = vec4(_8621, 1.0) * _9502[_10075];
                                        if (_8540.w <= _9501.x)
                                        {
                                            _10086 = 1.0;
                                            break;
                                        }
                                        float _8695 = _8540.x / _8540.w;
                                        float _8700 = _8540.y / _8540.w;
                                        if ((_9500.w >= 0.5) && ((abs(_8695) > 1.0) || (abs(_8700) > 1.0)))
                                        {
                                            _10086 = 1.0;
                                            break;
                                        }
                                        int _8720 = int(_9501.z);
                                        int _8732 = clamp(int(roundEven((((clamp(_8695, -1.0, 1.0) * 0.5) + 0.5) * float(_8720)) - 0.5)), 0, _8720 - 1);
                                        int _8744 = clamp(int(roundEven(((0.5 - (clamp(_8700, -1.0, 1.0) * 0.5)) * float(_8720)) - 0.5)), 0, _8720 - 1);
                                        int _8748 = int(_10075) * _8720;
                                        int _8752 = (_8748 + _8720) - 1;
                                        float _8757 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8540.w);
                                        int _8779 = clamp(_8732 + (-1), 0, _8720 - 1);
                                        int _8791 = clamp(clamp(_8744 + (-1), 0, _8720 - 1) + _8748, _8748, _8752);
                                        float _10082;
                                        do
                                        {
                                            if (_10074 == 0u)
                                            {
                                                _10082 = texelFetch(PointShadowMap0, ivec3(_8779, _8791, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 1u)
                                            {
                                                _10082 = texelFetch(PointShadowMap1, ivec3(_8779, _8791, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 2u)
                                            {
                                                _10082 = texelFetch(PointShadowMap2, ivec3(_8779, _8791, 0).xy, 0).x;
                                                break;
                                            }
                                            _10082 = texelFetch(PointShadowMap3, ivec3(_8779, _8791, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10613 = clamp(_8732, 0, _8720 - 1);
                                        int _10618 = clamp(clamp(_8744 + (-1), 0, _8720 - 1) + _8748, _8748, _8752);
                                        float _10675;
                                        do
                                        {
                                            if (_10074 == 0u)
                                            {
                                                _10675 = texelFetch(PointShadowMap0, ivec3(_10613, _10618, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 1u)
                                            {
                                                _10675 = texelFetch(PointShadowMap1, ivec3(_10613, _10618, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 2u)
                                            {
                                                _10675 = texelFetch(PointShadowMap2, ivec3(_10613, _10618, 0).xy, 0).x;
                                                break;
                                            }
                                            _10675 = texelFetch(PointShadowMap3, ivec3(_10613, _10618, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10694 = clamp(_8732 + 1, 0, _8720 - 1);
                                        int _10699 = clamp(clamp(_8744 + (-1), 0, _8720 - 1) + _8748, _8748, _8752);
                                        float _10756;
                                        do
                                        {
                                            if (_10074 == 0u)
                                            {
                                                _10756 = texelFetch(PointShadowMap0, ivec3(_10694, _10699, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 1u)
                                            {
                                                _10756 = texelFetch(PointShadowMap1, ivec3(_10694, _10699, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 2u)
                                            {
                                                _10756 = texelFetch(PointShadowMap2, ivec3(_10694, _10699, 0).xy, 0).x;
                                                break;
                                            }
                                            _10756 = texelFetch(PointShadowMap3, ivec3(_10694, _10699, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10781 = clamp(_8732 + (-1), 0, _8720 - 1);
                                        int _10786 = clamp(clamp(_8744, 0, _8720 - 1) + _8748, _8748, _8752);
                                        float _10843;
                                        do
                                        {
                                            if (_10074 == 0u)
                                            {
                                                _10843 = texelFetch(PointShadowMap0, ivec3(_10781, _10786, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 1u)
                                            {
                                                _10843 = texelFetch(PointShadowMap1, ivec3(_10781, _10786, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 2u)
                                            {
                                                _10843 = texelFetch(PointShadowMap2, ivec3(_10781, _10786, 0).xy, 0).x;
                                                break;
                                            }
                                            _10843 = texelFetch(PointShadowMap3, ivec3(_10781, _10786, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10860 = clamp(_8732, 0, _8720 - 1);
                                        int _10865 = clamp(clamp(_8744, 0, _8720 - 1) + _8748, _8748, _8752);
                                        float _10922;
                                        do
                                        {
                                            if (_10074 == 0u)
                                            {
                                                _10922 = texelFetch(PointShadowMap0, ivec3(_10860, _10865, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 1u)
                                            {
                                                _10922 = texelFetch(PointShadowMap1, ivec3(_10860, _10865, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 2u)
                                            {
                                                _10922 = texelFetch(PointShadowMap2, ivec3(_10860, _10865, 0).xy, 0).x;
                                                break;
                                            }
                                            _10922 = texelFetch(PointShadowMap3, ivec3(_10860, _10865, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10939 = clamp(_8732 + 1, 0, _8720 - 1);
                                        int _10944 = clamp(clamp(_8744, 0, _8720 - 1) + _8748, _8748, _8752);
                                        float _11001;
                                        do
                                        {
                                            if (_10074 == 0u)
                                            {
                                                _11001 = texelFetch(PointShadowMap0, ivec3(_10939, _10944, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 1u)
                                            {
                                                _11001 = texelFetch(PointShadowMap1, ivec3(_10939, _10944, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 2u)
                                            {
                                                _11001 = texelFetch(PointShadowMap2, ivec3(_10939, _10944, 0).xy, 0).x;
                                                break;
                                            }
                                            _11001 = texelFetch(PointShadowMap3, ivec3(_10939, _10944, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _11029 = clamp(_8732 + (-1), 0, _8720 - 1);
                                        int _11034 = clamp(clamp(_8744 + 1, 0, _8720 - 1) + _8748, _8748, _8752);
                                        float _11091;
                                        do
                                        {
                                            if (_10074 == 0u)
                                            {
                                                _11091 = texelFetch(PointShadowMap0, ivec3(_11029, _11034, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 1u)
                                            {
                                                _11091 = texelFetch(PointShadowMap1, ivec3(_11029, _11034, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 2u)
                                            {
                                                _11091 = texelFetch(PointShadowMap2, ivec3(_11029, _11034, 0).xy, 0).x;
                                                break;
                                            }
                                            _11091 = texelFetch(PointShadowMap3, ivec3(_11029, _11034, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _11108 = clamp(_8732, 0, _8720 - 1);
                                        int _11113 = clamp(clamp(_8744 + 1, 0, _8720 - 1) + _8748, _8748, _8752);
                                        float _11170;
                                        do
                                        {
                                            if (_10074 == 0u)
                                            {
                                                _11170 = texelFetch(PointShadowMap0, ivec3(_11108, _11113, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 1u)
                                            {
                                                _11170 = texelFetch(PointShadowMap1, ivec3(_11108, _11113, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 2u)
                                            {
                                                _11170 = texelFetch(PointShadowMap2, ivec3(_11108, _11113, 0).xy, 0).x;
                                                break;
                                            }
                                            _11170 = texelFetch(PointShadowMap3, ivec3(_11108, _11113, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _11187 = clamp(_8732 + 1, 0, _8720 - 1);
                                        int _11192 = clamp(clamp(_8744 + 1, 0, _8720 - 1) + _8748, _8748, _8752);
                                        float _11249;
                                        do
                                        {
                                            if (_10074 == 0u)
                                            {
                                                _11249 = texelFetch(PointShadowMap0, ivec3(_11187, _11192, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 1u)
                                            {
                                                _11249 = texelFetch(PointShadowMap1, ivec3(_11187, _11192, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10074 == 2u)
                                            {
                                                _11249 = texelFetch(PointShadowMap2, ivec3(_11187, _11192, 0).xy, 0).x;
                                                break;
                                            }
                                            _11249 = texelFetch(PointShadowMap3, ivec3(_11187, _11192, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _10086 = ((((((((float(_10082 >= (_8540.w - _8757)) + ((_10675 >= (_8540.w - _8757)) ? 2.0 : 0.0)) + float(_10756 >= (_8540.w - _8757))) + ((_10843 >= (_8540.w - _8757)) ? 2.0 : 0.0)) + ((_10922 >= (_8540.w - _8757)) ? 4.0 : 0.0)) + ((_11001 >= (_8540.w - _8757)) ? 2.0 : 0.0)) + float(_11091 >= (_8540.w - _8757))) + ((_11170 >= (_8540.w - _8757)) ? 2.0 : 0.0)) + float(_11249 >= (_8540.w - _8757))) * 0.0625;
                                        break;
                                    } while(false);
                                    _10090 = _10086;
                                    _10087 = true;
                                    break;
                                }
                                else
                                {
                                    _10090 = _10093;
                                    _10087 = false;
                                    break;
                                }
                            }
                            if (_10087)
                            {
                                _10089 = _10090;
                                break;
                            }
                            _10089 = 1.0;
                            break;
                        } while(false);
                        _10537 = _10089;
                        _10141 = _10089;
                        break;
                    }
                    _10537 = _10093;
                    _10141 = 1.0;
                    break;
                } while(false);
                _10536 = _10537;
                _10161 = _10073 * _10141;
            }
            else
            {
                _10536 = _10093;
                _10161 = _10073;
            }
            _10549 = _10203;
            _10514 = _10536;
            _10339 = _9907 + _10161;
        }
    }
    vec3 _4330 = (((((max(vec3(1.0) - _4234, vec3(0.0)) * (1.0 - i_material.x)) * _9796) * mix(max(_5008, vec3(0.0)) * _1922.Ibl.intensity, _4276.xyz, vec3(_3844.w))) * _4183) + ((_4234 * mix(max(_5095, vec3(0.0)) * _1922.Ibl.intensity, _4276.xyz, vec3(_3844.w))) * clamp((pow(_4188 + _4183, exp2(((-16.0) * _4163) - 1.0)) - 1.0) + _4183, 0.0, 1.0))) + _9907;
    vec3 _9993;
    if ((((i_sssH.w > 0.5) || ((_3966 & 2097152u) != 0u)) && (_3973 == 0)) && (i_sssN.w > 0.001000000047497451305389404296875))
    {
        vec3 _4349 = -_1651.SunLight.direction;
        bvec3 _4350 = bvec3(_1641.Globals.hasSun != 0u);
        vec3 _4359 = _1651.SunLight.color * _1651.SunLight.intensity;
        bvec3 _4360 = bvec3(_1641.Globals.hasSun != 0u);
        float _4371 = clamp(i_sssS.w, 0.0, 1.0);
        float _4390 = clamp(min(clamp((dot(_9794, vec3(_4350.x ? _4349.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4350.y ? _4349.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4350.z ? _4349.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _4371) / (1.0 + _4371), 0.0, 1.0), clamp(dot(_4330, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_9796 * vec3(_4360.x ? _4359.x : vec3(1.0).x, _4360.y ? _4359.y : vec3(1.0).y, _4360.z ? _4359.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_4371 * 0.1500000059604644775390625)), 0.0, 1.0);
        vec3 _4402 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_4390 * 2.0));
        vec3 _4413 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_4390 - 0.5) * 2.0));
        bvec3 _4414 = bvec3(_4390 < 0.5);
        vec3 _4415 = vec3(_4414.x ? _4402.x : _4413.x, _4414.y ? _4402.y : _4413.y, _4414.z ? _4402.z : _4413.z);
        _9993 = mix(_4330, _4330 * (_4415 / vec3(max(dot(_4415, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(clamp(i_sssN.w, 0.0, 1.0) * (1.0 - i_material.x)));
    }
    else
    {
        _9993 = _4330;
    }
    vec3 _4439 = _9993 + i_emissive;
    vec3 _10042;
    if (_3973 == 1)
    {
        _10042 = _9796 + i_emissive;
    }
    else
    {
        vec3 _10043;
        if (_3973 == 2)
        {
            vec3 _4456 = -_1651.SunLight.direction;
            bvec3 _4457 = bvec3(_1641.Globals.hasSun != 0u);
            vec3 _4458 = vec3(_4457.x ? _4456.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4457.y ? _4456.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4457.z ? _4456.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _4466 = _1651.SunLight.color * _1651.SunLight.intensity;
            bvec3 _4467 = bvec3(_1641.Globals.hasSun != 0u);
            float _8910 = clamp(dot(_9794, normalize(_4134 + _4458)), 0.0, 1.0);
            float _8928 = ((_8910 * _8910) * (-0.999997437000274658203125)) + 1.0;
            _10043 = _4439 + ((vec3(_4467.x ? _4466.x : vec3(1.0).x, _4467.y ? _4466.y : vec3(1.0).y, _4467.z ? _4466.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _8928) * _8928, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_9794, _4134), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_9794, _4458), 0.0, 1.0));
        }
        else
        {
            vec3 _10044;
            if (_3973 == 3)
            {
                vec3 _8949 = reflect(-_4134, _9794);
                vec3 _8980 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_8949.y, 0.0, 1.0), 0.64999997615814208984375)));
                vec3 _8989 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_8949.y * (-2.5), 0.0, 1.0)));
                bvec3 _8990 = bvec3(_8949.y >= 0.0);
                vec3 _8998 = mix(vec3(0.07999999821186065673828125), _9796, vec3(0.85000002384185791015625));
                _10044 = (_4439 * 0.3499999940395355224609375) + ((vec3(_8990.x ? _8980.x : _8989.x, _8990.y ? _8980.y : _8989.y, _8990.z ? _8980.z : _8989.z) * (_8998 + ((vec3(1.0) - _8998) * pow(clamp(1.0 - clamp(dot(_9794, _4134), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4163 * 0.75)));
            }
            else
            {
                vec3 _10045;
                if (_3973 == 4)
                {
                    _10045 = (_9796 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_9794, _4134), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                }
                else
                {
                    vec3 _10046;
                    if (_3973 == 5)
                    {
                        vec3 _4511 = -_1651.SunLight.direction;
                        bvec3 _4512 = bvec3(_1641.Globals.hasSun != 0u);
                        vec3 _4513 = vec3(_4512.x ? _4511.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4512.y ? _4511.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4512.z ? _4511.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                        vec3 _4521 = _1651.SunLight.color * _1651.SunLight.intensity;
                        bvec3 _4522 = bvec3(_1641.Globals.hasSun != 0u);
                        vec3 _4523 = vec3(_4522.x ? _4521.x : vec3(1.0).x, _4522.y ? _4521.y : vec3(1.0).y, _4522.z ? _4521.z : vec3(1.0).z);
                        float _9052 = dot(_9794, _4513);
                        _10046 = ((((_9796 * _4523) * ((_9052 > 0.550000011920928955078125) ? 1.0 : ((_9052 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_4523 * ((step(0.959999978542327880859375, clamp(dot(_9794, normalize(_4134 + _4513)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_9794, _4134), 0.0, 1.0)) * 0.25)))) * _4183) + i_emissive;
                    }
                    else
                    {
                        vec3 _10047;
                        if (_3973 == 6)
                        {
                            vec3 _9101 = _9796 * 2.2000000476837158203125;
                            bvec3 _9102 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                            _10047 = vec3(_9102.x ? i_emissive.x : _9101.x, _9102.y ? i_emissive.y : _9101.y, _9102.z ? i_emissive.z : _9101.z);
                        }
                        else
                        {
                            _10047 = _4439;
                        }
                        _10046 = _10047;
                    }
                    _10045 = _10046;
                }
                _10044 = _10045;
            }
            _10043 = _10044;
        }
        _10042 = _10043;
    }
    float _10059;
    if ((_3966 & 8388608u) != 0u)
    {
        _10059 = i_baseColor.w * _9788;
    }
    else
    {
        _10059 = i_baseColor.w;
    }
    vec3 _10057;
    if (_3978 > 0.0040000001899898052215576171875)
    {
        vec3 _4566 = -_1651.SunLight.direction;
        bvec3 _4567 = bvec3(_1641.Globals.hasSun != 0u);
        vec3 _4568 = vec3(_4567.x ? _4566.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4567.y ? _4566.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4567.z ? _4566.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
        vec3 _4576 = _1651.SunLight.color * _1651.SunLight.intensity;
        bvec3 _4577 = bvec3(_1641.Globals.hasSun != 0u);
        float _9123 = clamp(dot(_9794, normalize(_4134 + _4568)), 0.0, 1.0);
        float _9141 = ((_9123 * _9123) * (-0.999997437000274658203125)) + 1.0;
        vec3 _9162 = reflect(-_4134, _9794);
        vec3 _9193 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_9162.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _9202 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_9162.y * (-2.5), 0.0, 1.0)));
        bvec3 _9203 = bvec3(_9162.y >= 0.0);
        _10057 = _10042 + ((((vec3(_4577.x ? _4576.x : vec3(1.0).x, _4577.y ? _4576.y : vec3(1.0).y, _4577.z ? _4576.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _9141) * _9141, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_9794, _4134), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_9794, _4568), 0.0, 1.0)) + ((((vec3(_9203.x ? _9193.x : _9202.x, _9203.y ? _9193.y : _9202.y, _9203.z ? _9193.z : _9202.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_9794, _4134), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4188, 5.0)))) * 0.550000011920928955078125)) * _3978);
    }
    else
    {
        _10057 = _10042;
    }
    vec3 _10060;
    float _10070;
    if (_3983 > 0.0040000001899898052215576171875)
    {
        float _4612 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4188, 5.0));
        vec3 _9233 = reflect(-_4134, _9794);
        vec3 _9264 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_9233.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _9273 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_9233.y * (-2.5), 0.0, 1.0)));
        bvec3 _9274 = bvec3(_9233.y >= 0.0);
        vec3 _9282 = mix(vec3(0.07999999821186065673828125), mix(_9796, vec3(1.0), vec3(_4612)), vec3(0.85000002384185791015625));
        _10070 = mix(_10059, clamp((_4612 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _3983);
        _10060 = mix(_10057, (((vec3(_9274.x ? _9264.x : _9273.x, _9274.y ? _9264.y : _9273.y, _9274.z ? _9264.z : _9273.z) * (_9282 + ((vec3(1.0) - _9282) * pow(clamp(1.0 - clamp(dot(_9794, _4134), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4163 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_10057 * 0.3499999940395355224609375), vec3(_3983));
    }
    else
    {
        _10070 = _10059;
        _10060 = _10057;
    }
    vec3 _10062;
    if (i_fogParams.z > 0.0)
    {
        _10062 = mix(_10060, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
    }
    else
    {
        _10062 = _10060;
    }
    vec3 _10064;
    if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
    {
        vec3 _10063;
        if (_1641.Globals.hasSun != 0u)
        {
            _10063 = mix(i_aerialColor.xyz, _1651.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4134, -_1651.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
        }
        else
        {
            _10063 = i_aerialColor.xyz;
        }
        _10064 = mix(_10062, _10063, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
    }
    else
    {
        _10064 = _10062;
    }
    uint _4747 = (_1641.Globals.qualityFlags >> 8u) & 255u;
    vec3 _10066;
    do
    {
        if (_4747 == 1u)
        {
            vec3 _9334 = max(_10064, vec3(0.0));
            vec3 _9352 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _9334), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _9334), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _9334)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
            vec3 _9379 = _9352 * _9352;
            vec3 _9382 = _9379 * _9379;
            vec3 _9407 = (((((((_9382 * 15.5) * _9379) - ((_9382 * 40.1399993896484375) * _9352)) + (_9382 * 31.95999908447265625)) - ((_9379 * 6.868000030517578125) * _9352)) + (_9379 * 0.4298000037670135498046875)) + (_9352 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
            vec3 _9365 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _9407), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _9407), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _9407)), vec3(0.0), vec3(1.0));
            _10066 = mix(vec3(0.0), pow(max(_9365, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _9365));
            break;
        }
        if (_4747 == 2u)
        {
            vec3 _10065;
            do
            {
                vec3 _9420 = max(_10064, vec3(0.0));
                vec3 _9410 = _9420;
                float _9428 = min(_9410.x, min(_9410.y, _9410.z));
                _9410 = _9420 - vec3((_9428 < 0.07999999821186065673828125) ? (_9428 - ((6.25 * _9428) * _9428)) : 0.039999999105930328369140625);
                float _9443 = _9410.x;
                float _9445 = _9410.y;
                float _9447 = _9410.z;
                float _9449 = max(_9443, max(_9445, _9447));
                if (_9449 < 0.7599999904632568359375)
                {
                    _10065 = _9410;
                    break;
                }
                float _9459 = 1.0 - (0.057599999010562896728515625 / (_9449 + (-0.519999980926513671875)));
                vec3 _9463 = _9410;
                vec3 _9464 = _9463 * (_9459 / _9449);
                _9410 = _9464;
                _10065 = mix(_9464, vec3(_9459), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_9449 - _9459)) + 1.0))));
                break;
            } while(false);
            _10066 = _10065;
            break;
        }
        _10066 = clamp((_10064 * ((_10064 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_10064 * ((_10064 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
        break;
    } while(false);
    _entryPointOutput = vec4(_10066, _10070);
}

