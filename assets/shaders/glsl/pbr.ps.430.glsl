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

struct SssProfileGPU
{
    vec4 p0;
    vec4 p1;
    vec4 p2;
    vec4 p3;
    vec4 p4;
};

float _14838;

layout(binding = 2, std140) uniform CsmCB
{
    CsmData Csm;
} _786;

layout(binding = 7, std140) uniform PointShadowCB
{
    uint pointShadowCount;
    uint _pointShadowPad0;
    uint _pointShadowPad1;
    uint _pointShadowPad2;
    layout(row_major) PointShadowLight PointShadows[4];
} _1297;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1682;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1692;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1743;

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
} _1963;

layout(binding = 22, std430) readonly buffer SssProfiles
{
    SssProfileGPU _data[];
} SssProfiles_1;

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
    vec2 _4742 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
    vec3 _4745 = dFdx(i_worldPos);
    vec3 _4748 = dFdy(i_worldPos);
    vec2 _4750 = dFdx(_4742);
    vec2 _4477 = _4750;
    vec2 _4752 = dFdy(_4742);
    vec2 _4478 = _4752;
    uint _4760 = uint(max(i_texInfo.z, 0.0) + 0.5);
    int _4767 = int((_4760 >> 1u) & 15u);
    float _4772 = float((_4760 >> 5u) & 127u) * 0.0078740157186985015869140625;
    float _4777 = float((_4760 >> 12u) & 127u) * 0.0078740157186985015869140625;
    uint _4790 = ((_4760 & 4194304u) != 0u) ? 0u : i_texFilter;
    float _14420;
    vec3 _14428;
    if ((_4760 & 1u) != 0u)
    {
        vec4 _14417;
        SPIRV_CROSS_BRANCH
        switch (_4790)
        {
            case 0u:
            {
                _14417 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexNearest, _4742, _4750, _4752);
                break;
            }
            case 1u:
            {
                _14417 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexBilinear, _4742, _4750, _4752);
                break;
            }
            case 2u:
            {
                _14417 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexTrilinear, _4742, _4750, _4752);
                break;
            }
            case 3u:
            {
                _14417 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso2, _4742, _4750, _4752);
                break;
            }
            case 4u:
            {
                _14417 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso4, _4742, _4750, _4752);
                break;
            }
            case 5u:
            {
                _14417 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso8, _4742, _4750, _4752);
                break;
            }
            default:
            {
                _14417 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso16, _4742, _4750, _4752);
                break;
            }
        }
        vec4 _4490 = _14417;
        _14428 = i_baseColor.xyz * _14417.xyz;
        _14420 = _4490.w;
    }
    else
    {
        _14428 = i_baseColor.xyz;
        _14420 = 1.0;
    }
    if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _14420) < i_normalInfo.y))
    {
        discard;
    }
    uint _4828 = uint(floor(max(i_material.z, 0.0) + 0.5));
    float _4831 = float(_4828 & 1u);
    uint _4834 = (_4828 >> 1u) & 63u;
    vec3 _4837 = normalize(i_normal);
    vec3 _14426;
    if (i_normalInfo.x > 0.0)
    {
        vec4 _14423;
        SPIRV_CROSS_BRANCH
        switch (_4790)
        {
            case 0u:
            {
                _14423 = textureGrad(SPIRV_Cross_CombinedNormalMapTexNearest, _4742, _4750, _4752);
                break;
            }
            case 1u:
            {
                _14423 = textureGrad(SPIRV_Cross_CombinedNormalMapTexBilinear, _4742, _4750, _4752);
                break;
            }
            case 2u:
            {
                _14423 = textureGrad(SPIRV_Cross_CombinedNormalMapTexTrilinear, _4742, _4750, _4752);
                break;
            }
            case 3u:
            {
                _14423 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso2, _4742, _4750, _4752);
                break;
            }
            case 4u:
            {
                _14423 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso4, _4742, _4750, _4752);
                break;
            }
            case 5u:
            {
                _14423 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso8, _4742, _4750, _4752);
                break;
            }
            default:
            {
                _14423 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso16, _4742, _4750, _4752);
                break;
            }
        }
        vec4 _4502 = _14423;
        vec2 _4852 = (_14423.xy * 2.0) - vec2(1.0);
        vec2 _4508 = _4852;
        vec3 _4510 = vec3(_4508.x, -_4508.y, (_4502.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4852, _4852))) : ((_4502.z * 2.0) - 1.0));
        vec3 _4876 = cross(_4748, _4837);
        vec3 _4879 = cross(_4837, _4745);
        vec3 _4888 = (_4876 * _4477.x) + (_4879 * _4478.x);
        vec3 _4897 = (_4876 * _4477.y) + (_4879 * _4478.y);
        float _4906 = inversesqrt(max(max(dot(_4888, _4888), dot(_4897, _4897)), 9.9999999600419720025001879548654e-13));
        _14426 = normalize(mix(_4837, normalize(((_4888 * (_4510.x * _4906)) + (_4897 * (_4510.y * _4906))) + (_4837 * _4510.z)), vec3(i_normalInfo.x)));
    }
    else
    {
        _14426 = _4837;
    }
    vec3 _4938 = normalize(i_toCam);
    vec3 _4945 = dFdx(_14426);
    vec3 _4947 = dFdy(_14426);
    float _4967 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4945, _4945) + dot(_4947, _4947))), 0.0, 1.0)), 0.04500000178813934326171875);
    vec4 _4986 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    float _4987 = _4986.x;
    float _4992 = max(dot(_14426, _4938), 9.9999997473787516355514526367188e-05);
    vec3 _4996 = mix(vec3(0.039999999105930328369140625), _14428, vec3(i_material.x));
    vec2 _4524 = vec2(textureLod(SPIRV_Cross_CombinedIblBrdfLutTexBilinear, clamp(vec2(clamp(_4992, 0.0, 1.0), clamp(_4967, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)), 0.0).xy);
    vec3 _5008 = (_4996 * _4524.x) + vec3(_4524.y);
    float _5016 = 1.0 - clamp(_4524.x + _4524.y, 0.0, 1.0);
    vec3 _5023 = _4996 + ((vec3(1.0) - _4996) * vec3(0.0476190485060214996337890625));
    vec3 _5038 = _5008 + (((_5008 * _5023) * _5016) / max(vec3(1.0) - (_5023 * _5016), vec3(9.9999997473787516355514526367188e-05)));
    float _6049 = _4967 * _4967;
    float _6052 = clamp(1.0 - _6049, 0.0, 1.0);
    vec4 _5080 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    vec4 _4536 = _5080;
    vec3 _4538 = _14426;
    vec3 _6143 = (((((((_1963.Ibl.sh[0].xyz + (_1963.Ibl.sh[1].xyz * _4538.y)) + (_1963.Ibl.sh[2].xyz * _4538.z)) + (_1963.Ibl.sh[3].xyz * _4538.x)) + (_1963.Ibl.sh[4].xyz * (_4538.x * _4538.y))) + (_1963.Ibl.sh[5].xyz * (_4538.y * _4538.z))) + (_1963.Ibl.sh[6].xyz * (((3.0 * _4538.z) * _4538.z) - 1.0))) + (_1963.Ibl.sh[7].xyz * (_4538.x * _4538.z))) + (_1963.Ibl.sh[8].xyz * ((_4538.x * _4538.x) - (_4538.y * _4538.y)));
    vec3 _4540 = normalize(mix(_14426, (_14426 * (2.0 * dot(_14426, _4938))) - _4938, vec3(_6052 * (sqrt(_6052) + _6049))));
    vec3 _6230 = (((((((_1963.Ibl.sh[0].xyz + (_1963.Ibl.sh[1].xyz * _4540.y)) + (_1963.Ibl.sh[2].xyz * _4540.z)) + (_1963.Ibl.sh[3].xyz * _4540.x)) + (_1963.Ibl.sh[4].xyz * (_4540.x * _4540.y))) + (_1963.Ibl.sh[5].xyz * (_4540.y * _4540.z))) + (_1963.Ibl.sh[6].xyz * (((3.0 * _4540.z) * _4540.z) - 1.0))) + (_1963.Ibl.sh[7].xyz * (_4540.x * _4540.z))) + (_1963.Ibl.sh[8].xyz * ((_4540.x * _4540.x) - (_4540.y * _4540.y)));
    vec3 _14540;
    if (_1682.Globals.hasSun != 0u)
    {
        vec3 _14431;
        do
        {
            float _6522 = clamp(dot(_14426, -_1692.SunLight.direction), 0.0, 1.0);
            if (_6522 <= 0.0)
            {
                _14431 = vec3(0.0);
                break;
            }
            vec3 _6531 = normalize(_4938 - _1692.SunLight.direction);
            float _6537 = max(dot(_14426, _4938), 9.9999997473787516355514526367188e-05);
            float _6542 = clamp(dot(_14426, _6531), 0.0, 1.0);
            vec3 _6553 = mix(vec3(0.039999999105930328369140625), _14428, vec3(i_material.x));
            float _6597 = clamp(1.0 - clamp(dot(_4938, _6531), 0.0, 1.0), 0.0, 1.0);
            float _6600 = _6597 * _6597;
            vec3 _6611 = _6553 + ((vec3(1.0) - _6553) * ((_6600 * _6600) * _6597));
            float _6619 = max(_4967, 0.04500000178813934326171875);
            float _6622 = _6619 * _6619;
            float _6625 = _6622 * _6622;
            float _6633 = max(((_6542 * _6542) * (_6625 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
            float _6647 = max(_4967, 0.04500000178813934326171875);
            float _6654 = ((_6647 * _6647) * _6647) * _6647;
            _14431 = ((((((vec3(1.0) - _6611) * (1.0 - i_material.x)) * _14428) * vec3(0.3183098733425140380859375)) + (_6611 * ((_6625 / ((3.1415927410125732421875 * _6633) * _6633)) * (0.5 / max((_6522 * sqrt(((_6537 * _6537) * (1.0 - _6654)) + _6654)) + (_6537 * sqrt(((_6522 * _6522) * (1.0 - _6654)) + _6654)), 9.9999997473787516355514526367188e-06))))) * (_1692.SunLight.color * _1692.SunLight.intensity)) * _6522;
            break;
        } while(false);
        vec3 _14511;
        if ((_4831 > 0.5) && any(greaterThan(_14431, vec3(0.0))))
        {
            float _14486;
            do
            {
                if (i_sunFromRt > 0.5)
                {
                    _14486 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                    break;
                }
                float _14485;
                do
                {
                    uint _14433;
                    _14433 = 0u;
                    uint _6745;
                    for (; (_14433 < _786.Csm.cascadeCount) && (i_viewDepth > _786.Csm.cascades[_14433].splitFar); _14433 = _6745)
                    {
                        _6745 = _14433 + uint(1);
                    }
                    if (_14433 >= _786.Csm.cascadeCount)
                    {
                        _14485 = 1.0;
                        break;
                    }
                    float _14453;
                    do
                    {
                        vec4 _6879 = vec4(i_worldPos + (_14426 * (_786.Csm.normalBias * _786.Csm.cascades[_14433].texelWorldSize)), 1.0) * _786.Csm.cascades[_14433].viewProj;
                        vec3 _6820 = _6879.xyz;
                        if (any(greaterThan(abs(_6879.xy), vec2(1.0))) || (_6820.z > 1.0))
                        {
                            _14453 = 1.0;
                            break;
                        }
                        float _6899 = _6820.z - (_786.Csm.depthBias / _786.Csm.cascades[_14433].depthRange);
                        vec2 _6912 = vec2((_6820.x * 0.5) + 0.5, 0.5 - (_6820.y * 0.5)) * _786.Csm.shadowMapSize;
                        int _6915 = int(_786.Csm.shadowMapSize) - 1;
                        vec2 _6918 = _6912 - vec2(0.5);
                        float _14444;
                        if (_786.Csm.pcfTaps >= 9u)
                        {
                            vec2 _6926 = floor(_6912);
                            vec2 _6828 = _6918 - _6926;
                            float _6829[3] = float[]((0.5 * (0.5 - _6828.x)) * (0.5 - _6828.x), 0.75 - (_6828.x * _6828.x), (0.5 * (0.5 + _6828.x)) * (0.5 + _6828.x));
                            float _6830[3] = float[]((0.5 * (0.5 - _6828.y)) * (0.5 - _6828.y), 0.75 - (_6828.y * _6828.y), (0.5 * (0.5 + _6828.y)) * (0.5 + _6828.y));
                            ivec2 _6996 = clamp(ivec2(_6926) + ivec2(-1), ivec2(0), ivec2(_6915));
                            float _14449;
                            do
                            {
                                if (_14433 == 0u)
                                {
                                    _14449 = texelFetch(CsmMap0, ivec3(_6996, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 1u)
                                {
                                    _14449 = texelFetch(CsmMap1, ivec3(_6996, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 2u)
                                {
                                    _14449 = texelFetch(CsmMap2, ivec3(_6996, 0).xy, 0).x;
                                    break;
                                }
                                _14449 = texelFetch(CsmMap3, ivec3(_6996, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24153 = clamp(ivec2(_6926) + ivec2(0, -1), ivec2(0), ivec2(_6915));
                            float _24214;
                            do
                            {
                                if (_14433 == 0u)
                                {
                                    _24214 = texelFetch(CsmMap0, ivec3(_24153, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 1u)
                                {
                                    _24214 = texelFetch(CsmMap1, ivec3(_24153, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 2u)
                                {
                                    _24214 = texelFetch(CsmMap2, ivec3(_24153, 0).xy, 0).x;
                                    break;
                                }
                                _24214 = texelFetch(CsmMap3, ivec3(_24153, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24233 = clamp(ivec2(_6926) + ivec2(1, -1), ivec2(0), ivec2(_6915));
                            float _24294;
                            do
                            {
                                if (_14433 == 0u)
                                {
                                    _24294 = texelFetch(CsmMap0, ivec3(_24233, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 1u)
                                {
                                    _24294 = texelFetch(CsmMap1, ivec3(_24233, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 2u)
                                {
                                    _24294 = texelFetch(CsmMap2, ivec3(_24233, 0).xy, 0).x;
                                    break;
                                }
                                _24294 = texelFetch(CsmMap3, ivec3(_24233, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24317 = clamp(ivec2(_6926) + ivec2(-1, 0), ivec2(0), ivec2(_6915));
                            float _24378;
                            do
                            {
                                if (_14433 == 0u)
                                {
                                    _24378 = texelFetch(CsmMap0, ivec3(_24317, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 1u)
                                {
                                    _24378 = texelFetch(CsmMap1, ivec3(_24317, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 2u)
                                {
                                    _24378 = texelFetch(CsmMap2, ivec3(_24317, 0).xy, 0).x;
                                    break;
                                }
                                _24378 = texelFetch(CsmMap3, ivec3(_24317, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24395 = clamp(ivec2(_6926), ivec2(0), ivec2(_6915));
                            float _24456;
                            do
                            {
                                if (_14433 == 0u)
                                {
                                    _24456 = texelFetch(CsmMap0, ivec3(_24395, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 1u)
                                {
                                    _24456 = texelFetch(CsmMap1, ivec3(_24395, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 2u)
                                {
                                    _24456 = texelFetch(CsmMap2, ivec3(_24395, 0).xy, 0).x;
                                    break;
                                }
                                _24456 = texelFetch(CsmMap3, ivec3(_24395, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24473 = clamp(ivec2(_6926) + ivec2(1, 0), ivec2(0), ivec2(_6915));
                            float _24534;
                            do
                            {
                                if (_14433 == 0u)
                                {
                                    _24534 = texelFetch(CsmMap0, ivec3(_24473, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 1u)
                                {
                                    _24534 = texelFetch(CsmMap1, ivec3(_24473, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 2u)
                                {
                                    _24534 = texelFetch(CsmMap2, ivec3(_24473, 0).xy, 0).x;
                                    break;
                                }
                                _24534 = texelFetch(CsmMap3, ivec3(_24473, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24560 = clamp(ivec2(_6926) + ivec2(-1, 1), ivec2(0), ivec2(_6915));
                            float _24621;
                            do
                            {
                                if (_14433 == 0u)
                                {
                                    _24621 = texelFetch(CsmMap0, ivec3(_24560, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 1u)
                                {
                                    _24621 = texelFetch(CsmMap1, ivec3(_24560, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 2u)
                                {
                                    _24621 = texelFetch(CsmMap2, ivec3(_24560, 0).xy, 0).x;
                                    break;
                                }
                                _24621 = texelFetch(CsmMap3, ivec3(_24560, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24638 = clamp(ivec2(_6926) + ivec2(0, 1), ivec2(0), ivec2(_6915));
                            float _24699;
                            do
                            {
                                if (_14433 == 0u)
                                {
                                    _24699 = texelFetch(CsmMap0, ivec3(_24638, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 1u)
                                {
                                    _24699 = texelFetch(CsmMap1, ivec3(_24638, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 2u)
                                {
                                    _24699 = texelFetch(CsmMap2, ivec3(_24638, 0).xy, 0).x;
                                    break;
                                }
                                _24699 = texelFetch(CsmMap3, ivec3(_24638, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24716 = clamp(ivec2(_6926) + ivec2(1), ivec2(0), ivec2(_6915));
                            float _24777;
                            do
                            {
                                if (_14433 == 0u)
                                {
                                    _24777 = texelFetch(CsmMap0, ivec3(_24716, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 1u)
                                {
                                    _24777 = texelFetch(CsmMap1, ivec3(_24716, 0).xy, 0).x;
                                    break;
                                }
                                if (_14433 == 2u)
                                {
                                    _24777 = texelFetch(CsmMap2, ivec3(_24716, 0).xy, 0).x;
                                    break;
                                }
                                _24777 = texelFetch(CsmMap3, ivec3(_24716, 0).xy, 0).x;
                                break;
                            } while(false);
                            float _24781 = (((((((((_6829[0] * _6830[0]) * float(_6899 <= _14449)) + ((_6829[1] * _6830[0]) * float(_6899 <= _24214))) + ((_6829[2] * _6830[0]) * float(_6899 <= _24294))) + ((_6829[0] * _6830[1]) * float(_6899 <= _24378))) + ((_6829[1] * _6830[1]) * float(_6899 <= _24456))) + ((_6829[2] * _6830[1]) * float(_6899 <= _24534))) + ((_6829[0] * _6830[2]) * float(_6899 <= _24621))) + ((_6829[1] * _6830[2]) * float(_6899 <= _24699))) + ((_6829[2] * _6830[2]) * float(_6899 <= _24777));
                            _14444 = _24781;
                        }
                        else
                        {
                            float _14446;
                            if (_786.Csm.pcfTaps >= 4u)
                            {
                                vec2 _7027 = floor(_6918);
                                vec2 _6837 = _6918 - _7027;
                                ivec2 _7049 = clamp(ivec2(_7027), ivec2(0), ivec2(_6915));
                                float _14438;
                                do
                                {
                                    if (_14433 == 0u)
                                    {
                                        _14438 = texelFetch(CsmMap0, ivec3(_7049, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 1u)
                                    {
                                        _14438 = texelFetch(CsmMap1, ivec3(_7049, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 2u)
                                    {
                                        _14438 = texelFetch(CsmMap2, ivec3(_7049, 0).xy, 0).x;
                                        break;
                                    }
                                    _14438 = texelFetch(CsmMap3, ivec3(_7049, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _24797 = clamp(ivec2(_7027) + ivec2(1, 0), ivec2(0), ivec2(_6915));
                                float _24868;
                                do
                                {
                                    if (_14433 == 0u)
                                    {
                                        _24868 = texelFetch(CsmMap0, ivec3(_24797, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 1u)
                                    {
                                        _24868 = texelFetch(CsmMap1, ivec3(_24797, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 2u)
                                    {
                                        _24868 = texelFetch(CsmMap2, ivec3(_24797, 0).xy, 0).x;
                                        break;
                                    }
                                    _24868 = texelFetch(CsmMap3, ivec3(_24797, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _24889 = clamp(ivec2(_7027) + ivec2(0, 1), ivec2(0), ivec2(_6915));
                                float _24960;
                                do
                                {
                                    if (_14433 == 0u)
                                    {
                                        _24960 = texelFetch(CsmMap0, ivec3(_24889, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 1u)
                                    {
                                        _24960 = texelFetch(CsmMap1, ivec3(_24889, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 2u)
                                    {
                                        _24960 = texelFetch(CsmMap2, ivec3(_24889, 0).xy, 0).x;
                                        break;
                                    }
                                    _24960 = texelFetch(CsmMap3, ivec3(_24889, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _24975 = clamp(ivec2(_7027) + ivec2(1), ivec2(0), ivec2(_6915));
                                float _25046;
                                do
                                {
                                    if (_14433 == 0u)
                                    {
                                        _25046 = texelFetch(CsmMap0, ivec3(_24975, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 1u)
                                    {
                                        _25046 = texelFetch(CsmMap1, ivec3(_24975, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 2u)
                                    {
                                        _25046 = texelFetch(CsmMap2, ivec3(_24975, 0).xy, 0).x;
                                        break;
                                    }
                                    _25046 = texelFetch(CsmMap3, ivec3(_24975, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _14446 = (((((1.0 - _6837.x) * (1.0 - _6837.y)) * float(_6899 <= _14438)) + ((_6837.x * (1.0 - _6837.y)) * float(_6899 <= _24868))) + (((1.0 - _6837.x) * _6837.y) * float(_6899 <= _24960))) + ((_6837.x * _6837.y) * float(_6899 <= _25046));
                            }
                            else
                            {
                                ivec2 _7091 = clamp(ivec2(floor(_6912)), ivec2(0), ivec2(_6915));
                                float _14434;
                                do
                                {
                                    if (_14433 == 0u)
                                    {
                                        _14434 = texelFetch(CsmMap0, ivec3(_7091, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 1u)
                                    {
                                        _14434 = texelFetch(CsmMap1, ivec3(_7091, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14433 == 2u)
                                    {
                                        _14434 = texelFetch(CsmMap2, ivec3(_7091, 0).xy, 0).x;
                                        break;
                                    }
                                    _14434 = texelFetch(CsmMap3, ivec3(_7091, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _14446 = float(_6899 <= _14434);
                            }
                            _14444 = _14446;
                        }
                        _14453 = _14444;
                        break;
                    } while(false);
                    float _6778 = _786.Csm.blendFraction * (_786.Csm.cascades[_14433].splitFar - _786.Csm.cascades[_14433].splitNear);
                    float _14484;
                    if ((((_14433 + 1u) < _786.Csm.cascadeCount) && (_6778 > 0.0)) && (i_viewDepth > (_786.Csm.cascades[_14433].splitFar - _6778)))
                    {
                        uint _6806 = _14433 + 1u;
                        float _14483;
                        do
                        {
                            vec4 _7379 = vec4(i_worldPos + (_14426 * (_786.Csm.normalBias * _786.Csm.cascades[_6806].texelWorldSize)), 1.0) * _786.Csm.cascades[_6806].viewProj;
                            vec3 _7320 = _7379.xyz;
                            if (any(greaterThan(abs(_7379.xy), vec2(1.0))) || (_7320.z > 1.0))
                            {
                                _14483 = 1.0;
                                break;
                            }
                            float _7399 = _7320.z - (_786.Csm.depthBias / _786.Csm.cascades[_6806].depthRange);
                            vec2 _7412 = vec2((_7320.x * 0.5) + 0.5, 0.5 - (_7320.y * 0.5)) * _786.Csm.shadowMapSize;
                            int _7415 = int(_786.Csm.shadowMapSize) - 1;
                            vec2 _7418 = _7412 - vec2(0.5);
                            float _14474;
                            if (_786.Csm.pcfTaps >= 9u)
                            {
                                vec2 _7426 = floor(_7412);
                                vec2 _7328 = _7418 - _7426;
                                float _7329[3] = float[]((0.5 * (0.5 - _7328.x)) * (0.5 - _7328.x), 0.75 - (_7328.x * _7328.x), (0.5 * (0.5 + _7328.x)) * (0.5 + _7328.x));
                                float _7330[3] = float[]((0.5 * (0.5 - _7328.y)) * (0.5 - _7328.y), 0.75 - (_7328.y * _7328.y), (0.5 * (0.5 + _7328.y)) * (0.5 + _7328.y));
                                ivec2 _7496 = clamp(ivec2(_7426) + ivec2(-1), ivec2(0), ivec2(_7415));
                                float _14479;
                                do
                                {
                                    if (_6806 == 0u)
                                    {
                                        _14479 = texelFetch(CsmMap0, ivec3(_7496, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 1u)
                                    {
                                        _14479 = texelFetch(CsmMap1, ivec3(_7496, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 2u)
                                    {
                                        _14479 = texelFetch(CsmMap2, ivec3(_7496, 0).xy, 0).x;
                                        break;
                                    }
                                    _14479 = texelFetch(CsmMap3, ivec3(_7496, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23238 = clamp(ivec2(_7426) + ivec2(0, -1), ivec2(0), ivec2(_7415));
                                float _23299;
                                do
                                {
                                    if (_6806 == 0u)
                                    {
                                        _23299 = texelFetch(CsmMap0, ivec3(_23238, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 1u)
                                    {
                                        _23299 = texelFetch(CsmMap1, ivec3(_23238, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 2u)
                                    {
                                        _23299 = texelFetch(CsmMap2, ivec3(_23238, 0).xy, 0).x;
                                        break;
                                    }
                                    _23299 = texelFetch(CsmMap3, ivec3(_23238, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23318 = clamp(ivec2(_7426) + ivec2(1, -1), ivec2(0), ivec2(_7415));
                                float _23379;
                                do
                                {
                                    if (_6806 == 0u)
                                    {
                                        _23379 = texelFetch(CsmMap0, ivec3(_23318, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 1u)
                                    {
                                        _23379 = texelFetch(CsmMap1, ivec3(_23318, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 2u)
                                    {
                                        _23379 = texelFetch(CsmMap2, ivec3(_23318, 0).xy, 0).x;
                                        break;
                                    }
                                    _23379 = texelFetch(CsmMap3, ivec3(_23318, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23402 = clamp(ivec2(_7426) + ivec2(-1, 0), ivec2(0), ivec2(_7415));
                                float _23463;
                                do
                                {
                                    if (_6806 == 0u)
                                    {
                                        _23463 = texelFetch(CsmMap0, ivec3(_23402, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 1u)
                                    {
                                        _23463 = texelFetch(CsmMap1, ivec3(_23402, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 2u)
                                    {
                                        _23463 = texelFetch(CsmMap2, ivec3(_23402, 0).xy, 0).x;
                                        break;
                                    }
                                    _23463 = texelFetch(CsmMap3, ivec3(_23402, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23480 = clamp(ivec2(_7426), ivec2(0), ivec2(_7415));
                                float _23541;
                                do
                                {
                                    if (_6806 == 0u)
                                    {
                                        _23541 = texelFetch(CsmMap0, ivec3(_23480, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 1u)
                                    {
                                        _23541 = texelFetch(CsmMap1, ivec3(_23480, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 2u)
                                    {
                                        _23541 = texelFetch(CsmMap2, ivec3(_23480, 0).xy, 0).x;
                                        break;
                                    }
                                    _23541 = texelFetch(CsmMap3, ivec3(_23480, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23558 = clamp(ivec2(_7426) + ivec2(1, 0), ivec2(0), ivec2(_7415));
                                float _23619;
                                do
                                {
                                    if (_6806 == 0u)
                                    {
                                        _23619 = texelFetch(CsmMap0, ivec3(_23558, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 1u)
                                    {
                                        _23619 = texelFetch(CsmMap1, ivec3(_23558, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 2u)
                                    {
                                        _23619 = texelFetch(CsmMap2, ivec3(_23558, 0).xy, 0).x;
                                        break;
                                    }
                                    _23619 = texelFetch(CsmMap3, ivec3(_23558, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23645 = clamp(ivec2(_7426) + ivec2(-1, 1), ivec2(0), ivec2(_7415));
                                float _23706;
                                do
                                {
                                    if (_6806 == 0u)
                                    {
                                        _23706 = texelFetch(CsmMap0, ivec3(_23645, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 1u)
                                    {
                                        _23706 = texelFetch(CsmMap1, ivec3(_23645, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 2u)
                                    {
                                        _23706 = texelFetch(CsmMap2, ivec3(_23645, 0).xy, 0).x;
                                        break;
                                    }
                                    _23706 = texelFetch(CsmMap3, ivec3(_23645, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23723 = clamp(ivec2(_7426) + ivec2(0, 1), ivec2(0), ivec2(_7415));
                                float _23784;
                                do
                                {
                                    if (_6806 == 0u)
                                    {
                                        _23784 = texelFetch(CsmMap0, ivec3(_23723, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 1u)
                                    {
                                        _23784 = texelFetch(CsmMap1, ivec3(_23723, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 2u)
                                    {
                                        _23784 = texelFetch(CsmMap2, ivec3(_23723, 0).xy, 0).x;
                                        break;
                                    }
                                    _23784 = texelFetch(CsmMap3, ivec3(_23723, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23801 = clamp(ivec2(_7426) + ivec2(1), ivec2(0), ivec2(_7415));
                                float _23862;
                                do
                                {
                                    if (_6806 == 0u)
                                    {
                                        _23862 = texelFetch(CsmMap0, ivec3(_23801, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 1u)
                                    {
                                        _23862 = texelFetch(CsmMap1, ivec3(_23801, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6806 == 2u)
                                    {
                                        _23862 = texelFetch(CsmMap2, ivec3(_23801, 0).xy, 0).x;
                                        break;
                                    }
                                    _23862 = texelFetch(CsmMap3, ivec3(_23801, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _23866 = (((((((((_7329[0] * _7330[0]) * float(_7399 <= _14479)) + ((_7329[1] * _7330[0]) * float(_7399 <= _23299))) + ((_7329[2] * _7330[0]) * float(_7399 <= _23379))) + ((_7329[0] * _7330[1]) * float(_7399 <= _23463))) + ((_7329[1] * _7330[1]) * float(_7399 <= _23541))) + ((_7329[2] * _7330[1]) * float(_7399 <= _23619))) + ((_7329[0] * _7330[2]) * float(_7399 <= _23706))) + ((_7329[1] * _7330[2]) * float(_7399 <= _23784))) + ((_7329[2] * _7330[2]) * float(_7399 <= _23862));
                                _14474 = _23866;
                            }
                            else
                            {
                                float _14476;
                                if (_786.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7527 = floor(_7418);
                                    vec2 _7337 = _7418 - _7527;
                                    ivec2 _7549 = clamp(ivec2(_7527), ivec2(0), ivec2(_7415));
                                    float _14468;
                                    do
                                    {
                                        if (_6806 == 0u)
                                        {
                                            _14468 = texelFetch(CsmMap0, ivec3(_7549, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 1u)
                                        {
                                            _14468 = texelFetch(CsmMap1, ivec3(_7549, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 2u)
                                        {
                                            _14468 = texelFetch(CsmMap2, ivec3(_7549, 0).xy, 0).x;
                                            break;
                                        }
                                        _14468 = texelFetch(CsmMap3, ivec3(_7549, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _23882 = clamp(ivec2(_7527) + ivec2(1, 0), ivec2(0), ivec2(_7415));
                                    float _23953;
                                    do
                                    {
                                        if (_6806 == 0u)
                                        {
                                            _23953 = texelFetch(CsmMap0, ivec3(_23882, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 1u)
                                        {
                                            _23953 = texelFetch(CsmMap1, ivec3(_23882, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 2u)
                                        {
                                            _23953 = texelFetch(CsmMap2, ivec3(_23882, 0).xy, 0).x;
                                            break;
                                        }
                                        _23953 = texelFetch(CsmMap3, ivec3(_23882, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _23974 = clamp(ivec2(_7527) + ivec2(0, 1), ivec2(0), ivec2(_7415));
                                    float _24045;
                                    do
                                    {
                                        if (_6806 == 0u)
                                        {
                                            _24045 = texelFetch(CsmMap0, ivec3(_23974, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 1u)
                                        {
                                            _24045 = texelFetch(CsmMap1, ivec3(_23974, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 2u)
                                        {
                                            _24045 = texelFetch(CsmMap2, ivec3(_23974, 0).xy, 0).x;
                                            break;
                                        }
                                        _24045 = texelFetch(CsmMap3, ivec3(_23974, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _24060 = clamp(ivec2(_7527) + ivec2(1), ivec2(0), ivec2(_7415));
                                    float _24131;
                                    do
                                    {
                                        if (_6806 == 0u)
                                        {
                                            _24131 = texelFetch(CsmMap0, ivec3(_24060, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 1u)
                                        {
                                            _24131 = texelFetch(CsmMap1, ivec3(_24060, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 2u)
                                        {
                                            _24131 = texelFetch(CsmMap2, ivec3(_24060, 0).xy, 0).x;
                                            break;
                                        }
                                        _24131 = texelFetch(CsmMap3, ivec3(_24060, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _14476 = (((((1.0 - _7337.x) * (1.0 - _7337.y)) * float(_7399 <= _14468)) + ((_7337.x * (1.0 - _7337.y)) * float(_7399 <= _23953))) + (((1.0 - _7337.x) * _7337.y) * float(_7399 <= _24045))) + ((_7337.x * _7337.y) * float(_7399 <= _24131));
                                }
                                else
                                {
                                    ivec2 _7591 = clamp(ivec2(floor(_7412)), ivec2(0), ivec2(_7415));
                                    float _14464;
                                    do
                                    {
                                        if (_6806 == 0u)
                                        {
                                            _14464 = texelFetch(CsmMap0, ivec3(_7591, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 1u)
                                        {
                                            _14464 = texelFetch(CsmMap1, ivec3(_7591, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6806 == 2u)
                                        {
                                            _14464 = texelFetch(CsmMap2, ivec3(_7591, 0).xy, 0).x;
                                            break;
                                        }
                                        _14464 = texelFetch(CsmMap3, ivec3(_7591, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _14476 = float(_7399 <= _14464);
                                }
                                _14474 = _14476;
                            }
                            _14483 = _14474;
                            break;
                        } while(false);
                        _14484 = mix(_14453, _14483, clamp((i_viewDepth - (_786.Csm.cascades[_14433].splitFar - _6778)) / _6778, 0.0, 1.0));
                    }
                    else
                    {
                        _14484 = _14453;
                    }
                    _14485 = _14484;
                    break;
                } while(false);
                _14486 = _14485;
                break;
            } while(false);
            _14511 = _14431 * _14486;
        }
        else
        {
            _14511 = _14431;
        }
        _14540 = _14511;
    }
    else
    {
        _14540 = vec3(0.0);
    }
    uvec3 _7820 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1743.ClusterGridData.tileSizePx)), uvec2(_1743.ClusterGridData.gridX - 1u, _1743.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1743.ClusterGridData.zNear)) * _1743.ClusterGridData.sliceScale) + _1743.ClusterGridData.sliceBias), 0.0, float(_1743.ClusterGridData.gridZ - 1u))));
    uint _7886 = (_7820.x + (_7820.y * _1743.ClusterGridData.gridX)) + ((_7820.z * _1743.ClusterGridData.gridX) * _1743.ClusterGridData.gridY);
    vec3 _14539;
    _14539 = _14540;
    mat4 _14073[6];
    mat4 _14083[6];
    mat4 _14103[6];
    mat4 _14113[6];
    vec3 _15607;
    float _16043;
    float _16078;
    float _15362;
    float _15471;
    for (uint _14538 = 0u; _14538 < LightGrid_1._data[_7886].count; _15471 = _16078, _15362 = _16043, _14539 = _15607, _14538++)
    {
        uint _6371 = LightGrid_1._data[_7886].offset + _14538;
        if (LightIndexList_1._data[_6371] < _1743.ClusterGridData.numPointLights)
        {
            vec3 _7901 = PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].position - i_worldPos;
            float _7903 = length(_7901);
            vec3 _7908 = _7901 / vec3(max(_7903, 9.9999997473787516355514526367188e-05));
            float _7930 = _7903 / PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].radius;
            float _7933 = _7930 * _7930;
            float _7938 = clamp(1.0 - (_7933 * _7933), 0.0, 1.0);
            vec3 _15451;
            do
            {
                float _7973 = clamp(dot(_14426, _7908), 0.0, 1.0);
                if (_7973 <= 0.0)
                {
                    _15451 = vec3(0.0);
                    break;
                }
                vec3 _7982 = normalize(_4938 + _7908);
                float _7988 = max(dot(_14426, _4938), 9.9999997473787516355514526367188e-05);
                float _7993 = clamp(dot(_14426, _7982), 0.0, 1.0);
                vec3 _8004 = mix(vec3(0.039999999105930328369140625), _14428, vec3(i_material.x));
                float _8048 = clamp(1.0 - clamp(dot(_4938, _7982), 0.0, 1.0), 0.0, 1.0);
                float _8051 = _8048 * _8048;
                vec3 _8062 = _8004 + ((vec3(1.0) - _8004) * ((_8051 * _8051) * _8048));
                float _8070 = max(_4967, 0.04500000178813934326171875);
                float _8073 = _8070 * _8070;
                float _8076 = _8073 * _8073;
                float _8084 = max(((_7993 * _7993) * (_8076 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _8098 = max(_4967, 0.04500000178813934326171875);
                float _8105 = ((_8098 * _8098) * _8098) * _8098;
                _15451 = ((((((vec3(1.0) - _8062) * (1.0 - i_material.x)) * _14428) * vec3(0.3183098733425140380859375)) + (_8062 * ((_8076 / ((3.1415927410125732421875 * _8084) * _8084)) * (0.5 / max((_7973 * sqrt(((_7988 * _7988) * (1.0 - _8105)) + _8105)) + (_7988 * sqrt(((_7973 * _7973) * (1.0 - _8105)) + _8105)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].intensity) * ((_7938 * _7938) / max(_7903 * _7903, 9.9999997473787516355514526367188e-05)))) * _7973;
                break;
            } while(false);
            vec3 _15538;
            float _16079;
            if (any(greaterThan(_15451, vec3(0.0))))
            {
                float _15518;
                float _16080;
                do
                {
                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex < _1297.pointShadowCount)
                    {
                        float _15517;
                        do
                        {
                            if (_4831 < 0.5)
                            {
                                _15517 = 1.0;
                                break;
                            }
                            vec4 _14111 = _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].posType;
                            vec4 _14112 = _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].params;
                            _14113[0] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].vp[0u]);
                            _14113[1] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].vp[1u]);
                            _14113[2] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].vp[2u]);
                            _14113[3] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].vp[3u]);
                            _14113[4] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].vp[4u]);
                            _14113[5] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].vp[5u]);
                            float _8232 = length(i_worldPos - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].posType.xyz);
                            float _8242 = dot(_14426, i_worldPos - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].posType.xyz) / max(_8232, 9.9999997473787516355514526367188e-05);
                            vec3 _8260 = i_worldPos + (_14426 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8232) / _14112.z) * sqrt(clamp(1.0 - (_8242 * _8242), 0.0, 1.0)))));
                            vec3 _8265 = _8260 - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex].posType.xyz;
                            vec3 _8176 = _8265;
                            uint _15506;
                            if (_14111.w < 0.5)
                            {
                                vec3 _8178 = abs(_8265);
                                uint _15507;
                                if ((_8178.x >= _8178.y) && (_8178.x >= _8178.z))
                                {
                                    _15507 = (_8176.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _15508;
                                    if (_8178.y >= _8178.z)
                                    {
                                        _15508 = (_8176.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _15508 = (_8176.z > 0.0) ? 4u : 5u;
                                    }
                                    _15507 = _15508;
                                }
                                _15506 = _15507;
                            }
                            else
                            {
                                _15506 = 0u;
                            }
                            if (_15506 >= uint(_14112.y))
                            {
                                _15517 = 1.0;
                                break;
                            }
                            vec4 _8179 = vec4(_8260, 1.0) * _14113[_15506];
                            if (_8179.w <= _14112.x)
                            {
                                _15517 = 1.0;
                                break;
                            }
                            float _8334 = _8179.x / _8179.w;
                            float _8339 = _8179.y / _8179.w;
                            if ((_14111.w >= 0.5) && ((abs(_8334) > 1.0) || (abs(_8339) > 1.0)))
                            {
                                _15517 = 1.0;
                                break;
                            }
                            int _8359 = int(_14112.z);
                            int _8371 = clamp(int(roundEven((((clamp(_8334, -1.0, 1.0) * 0.5) + 0.5) * float(_8359)) - 0.5)), 0, _8359 - 1);
                            int _8383 = clamp(int(roundEven(((0.5 - (clamp(_8339, -1.0, 1.0) * 0.5)) * float(_8359)) - 0.5)), 0, _8359 - 1);
                            int _8387 = int(_15506) * _8359;
                            int _8391 = (_8387 + _8359) - 1;
                            float _8396 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8179.w);
                            int _8418 = clamp(_8371 + (-1), 0, _8359 - 1);
                            int _8430 = clamp(clamp(_8383 + (-1), 0, _8359 - 1) + _8387, _8387, _8391);
                            float _15513;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 0u)
                                {
                                    _15513 = texelFetch(PointShadowMap0, ivec3(_8418, _8430, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 1u)
                                {
                                    _15513 = texelFetch(PointShadowMap1, ivec3(_8418, _8430, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 2u)
                                {
                                    _15513 = texelFetch(PointShadowMap2, ivec3(_8418, _8430, 0).xy, 0).x;
                                    break;
                                }
                                _15513 = texelFetch(PointShadowMap3, ivec3(_8418, _8430, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22578 = clamp(_8371, 0, _8359 - 1);
                            int _22583 = clamp(clamp(_8383 + (-1), 0, _8359 - 1) + _8387, _8387, _8391);
                            float _22640;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 0u)
                                {
                                    _22640 = texelFetch(PointShadowMap0, ivec3(_22578, _22583, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 1u)
                                {
                                    _22640 = texelFetch(PointShadowMap1, ivec3(_22578, _22583, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 2u)
                                {
                                    _22640 = texelFetch(PointShadowMap2, ivec3(_22578, _22583, 0).xy, 0).x;
                                    break;
                                }
                                _22640 = texelFetch(PointShadowMap3, ivec3(_22578, _22583, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22659 = clamp(_8371 + 1, 0, _8359 - 1);
                            int _22664 = clamp(clamp(_8383 + (-1), 0, _8359 - 1) + _8387, _8387, _8391);
                            float _22721;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 0u)
                                {
                                    _22721 = texelFetch(PointShadowMap0, ivec3(_22659, _22664, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 1u)
                                {
                                    _22721 = texelFetch(PointShadowMap1, ivec3(_22659, _22664, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 2u)
                                {
                                    _22721 = texelFetch(PointShadowMap2, ivec3(_22659, _22664, 0).xy, 0).x;
                                    break;
                                }
                                _22721 = texelFetch(PointShadowMap3, ivec3(_22659, _22664, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22746 = clamp(_8371 + (-1), 0, _8359 - 1);
                            int _22751 = clamp(clamp(_8383, 0, _8359 - 1) + _8387, _8387, _8391);
                            float _22808;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 0u)
                                {
                                    _22808 = texelFetch(PointShadowMap0, ivec3(_22746, _22751, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 1u)
                                {
                                    _22808 = texelFetch(PointShadowMap1, ivec3(_22746, _22751, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 2u)
                                {
                                    _22808 = texelFetch(PointShadowMap2, ivec3(_22746, _22751, 0).xy, 0).x;
                                    break;
                                }
                                _22808 = texelFetch(PointShadowMap3, ivec3(_22746, _22751, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22825 = clamp(_8371, 0, _8359 - 1);
                            int _22830 = clamp(clamp(_8383, 0, _8359 - 1) + _8387, _8387, _8391);
                            float _22887;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 0u)
                                {
                                    _22887 = texelFetch(PointShadowMap0, ivec3(_22825, _22830, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 1u)
                                {
                                    _22887 = texelFetch(PointShadowMap1, ivec3(_22825, _22830, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 2u)
                                {
                                    _22887 = texelFetch(PointShadowMap2, ivec3(_22825, _22830, 0).xy, 0).x;
                                    break;
                                }
                                _22887 = texelFetch(PointShadowMap3, ivec3(_22825, _22830, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22904 = clamp(_8371 + 1, 0, _8359 - 1);
                            int _22909 = clamp(clamp(_8383, 0, _8359 - 1) + _8387, _8387, _8391);
                            float _22966;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 0u)
                                {
                                    _22966 = texelFetch(PointShadowMap0, ivec3(_22904, _22909, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 1u)
                                {
                                    _22966 = texelFetch(PointShadowMap1, ivec3(_22904, _22909, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 2u)
                                {
                                    _22966 = texelFetch(PointShadowMap2, ivec3(_22904, _22909, 0).xy, 0).x;
                                    break;
                                }
                                _22966 = texelFetch(PointShadowMap3, ivec3(_22904, _22909, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22994 = clamp(_8371 + (-1), 0, _8359 - 1);
                            int _22999 = clamp(clamp(_8383 + 1, 0, _8359 - 1) + _8387, _8387, _8391);
                            float _23056;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 0u)
                                {
                                    _23056 = texelFetch(PointShadowMap0, ivec3(_22994, _22999, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 1u)
                                {
                                    _23056 = texelFetch(PointShadowMap1, ivec3(_22994, _22999, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 2u)
                                {
                                    _23056 = texelFetch(PointShadowMap2, ivec3(_22994, _22999, 0).xy, 0).x;
                                    break;
                                }
                                _23056 = texelFetch(PointShadowMap3, ivec3(_22994, _22999, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _23073 = clamp(_8371, 0, _8359 - 1);
                            int _23078 = clamp(clamp(_8383 + 1, 0, _8359 - 1) + _8387, _8387, _8391);
                            float _23135;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 0u)
                                {
                                    _23135 = texelFetch(PointShadowMap0, ivec3(_23073, _23078, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 1u)
                                {
                                    _23135 = texelFetch(PointShadowMap1, ivec3(_23073, _23078, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 2u)
                                {
                                    _23135 = texelFetch(PointShadowMap2, ivec3(_23073, _23078, 0).xy, 0).x;
                                    break;
                                }
                                _23135 = texelFetch(PointShadowMap3, ivec3(_23073, _23078, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _23152 = clamp(_8371 + 1, 0, _8359 - 1);
                            int _23157 = clamp(clamp(_8383 + 1, 0, _8359 - 1) + _8387, _8387, _8391);
                            float _23214;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 0u)
                                {
                                    _23214 = texelFetch(PointShadowMap0, ivec3(_23152, _23157, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 1u)
                                {
                                    _23214 = texelFetch(PointShadowMap1, ivec3(_23152, _23157, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 2u)
                                {
                                    _23214 = texelFetch(PointShadowMap2, ivec3(_23152, _23157, 0).xy, 0).x;
                                    break;
                                }
                                _23214 = texelFetch(PointShadowMap3, ivec3(_23152, _23157, 0).xy, 0).x;
                                break;
                            } while(false);
                            _15517 = ((((((((float(_15513 >= (_8179.w - _8396)) + ((_22640 >= (_8179.w - _8396)) ? 2.0 : 0.0)) + float(_22721 >= (_8179.w - _8396))) + ((_22808 >= (_8179.w - _8396)) ? 2.0 : 0.0)) + ((_22887 >= (_8179.w - _8396)) ? 4.0 : 0.0)) + ((_22966 >= (_8179.w - _8396)) ? 2.0 : 0.0)) + float(_23056 >= (_8179.w - _8396))) + ((_23135 >= (_8179.w - _8396)) ? 2.0 : 0.0)) + float(_23214 >= (_8179.w - _8396))) * 0.0625;
                            break;
                        } while(false);
                        _16080 = _15471;
                        _15518 = _15517;
                        break;
                    }
                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].shadowIndex == 4294967295u)
                    {
                        float _15467;
                        do
                        {
                            uint _15452;
                            _15452 = 0u;
                            bool _15465;
                            float _15468;
                            SPIRV_CROSS_LOOP
                            for (;;)
                            {
                                if (_15452 < _1297.pointShadowCount)
                                {
                                    if (uint(_1297.PointShadows[_15452].posType.w) != 0u)
                                    {
                                        uint _8576 = _15452 + uint(1);
                                        _15452 = _8576;
                                        continue;
                                    }
                                    vec3 _8562 = _1297.PointShadows[_15452].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_6371]].position;
                                    if (dot(_8562, _8562) > 9.9999999392252902907785028219223e-09)
                                    {
                                        uint _8576 = _15452 + uint(1);
                                        _15452 = _8576;
                                        continue;
                                    }
                                    float _15464;
                                    do
                                    {
                                        if (_4831 < 0.5)
                                        {
                                            _15464 = 1.0;
                                            break;
                                        }
                                        vec4 _14101 = _1297.PointShadows[_15452].posType;
                                        vec4 _14102 = _1297.PointShadows[_15452].params;
                                        _14103[0] = spvWorkaroundRowMajor(_1297.PointShadows[_15452].vp[0u]);
                                        _14103[1] = spvWorkaroundRowMajor(_1297.PointShadows[_15452].vp[1u]);
                                        _14103[2] = spvWorkaroundRowMajor(_1297.PointShadows[_15452].vp[2u]);
                                        _14103[3] = spvWorkaroundRowMajor(_1297.PointShadows[_15452].vp[3u]);
                                        _14103[4] = spvWorkaroundRowMajor(_1297.PointShadows[_15452].vp[4u]);
                                        _14103[5] = spvWorkaroundRowMajor(_1297.PointShadows[_15452].vp[5u]);
                                        float _8644 = length(i_worldPos - _1297.PointShadows[_15452].posType.xyz);
                                        float _8654 = dot(_14426, i_worldPos - _1297.PointShadows[_15452].posType.xyz) / max(_8644, 9.9999997473787516355514526367188e-05);
                                        vec3 _8672 = i_worldPos + (_14426 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8644) / _14102.z) * sqrt(clamp(1.0 - (_8654 * _8654), 0.0, 1.0)))));
                                        vec3 _8677 = _8672 - _1297.PointShadows[_15452].posType.xyz;
                                        vec3 _8588 = _8677;
                                        uint _15453;
                                        if (_14101.w < 0.5)
                                        {
                                            vec3 _8590 = abs(_8677);
                                            uint _15454;
                                            if ((_8590.x >= _8590.y) && (_8590.x >= _8590.z))
                                            {
                                                _15454 = (_8588.x > 0.0) ? 0u : 1u;
                                            }
                                            else
                                            {
                                                uint _15455;
                                                if (_8590.y >= _8590.z)
                                                {
                                                    _15455 = (_8588.y > 0.0) ? 2u : 3u;
                                                }
                                                else
                                                {
                                                    _15455 = (_8588.z > 0.0) ? 4u : 5u;
                                                }
                                                _15454 = _15455;
                                            }
                                            _15453 = _15454;
                                        }
                                        else
                                        {
                                            _15453 = 0u;
                                        }
                                        if (_15453 >= uint(_14102.y))
                                        {
                                            _15464 = 1.0;
                                            break;
                                        }
                                        vec4 _8591 = vec4(_8672, 1.0) * _14103[_15453];
                                        if (_8591.w <= _14102.x)
                                        {
                                            _15464 = 1.0;
                                            break;
                                        }
                                        float _8746 = _8591.x / _8591.w;
                                        float _8751 = _8591.y / _8591.w;
                                        if ((_14101.w >= 0.5) && ((abs(_8746) > 1.0) || (abs(_8751) > 1.0)))
                                        {
                                            _15464 = 1.0;
                                            break;
                                        }
                                        int _8771 = int(_14102.z);
                                        int _8783 = clamp(int(roundEven((((clamp(_8746, -1.0, 1.0) * 0.5) + 0.5) * float(_8771)) - 0.5)), 0, _8771 - 1);
                                        int _8795 = clamp(int(roundEven(((0.5 - (clamp(_8751, -1.0, 1.0) * 0.5)) * float(_8771)) - 0.5)), 0, _8771 - 1);
                                        int _8799 = int(_15453) * _8771;
                                        int _8803 = (_8799 + _8771) - 1;
                                        float _8808 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8591.w);
                                        int _8830 = clamp(_8783 + (-1), 0, _8771 - 1);
                                        int _8842 = clamp(clamp(_8795 + (-1), 0, _8771 - 1) + _8799, _8799, _8803);
                                        float _15460;
                                        do
                                        {
                                            if (_15452 == 0u)
                                            {
                                                _15460 = texelFetch(PointShadowMap0, ivec3(_8830, _8842, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 1u)
                                            {
                                                _15460 = texelFetch(PointShadowMap1, ivec3(_8830, _8842, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 2u)
                                            {
                                                _15460 = texelFetch(PointShadowMap2, ivec3(_8830, _8842, 0).xy, 0).x;
                                                break;
                                            }
                                            _15460 = texelFetch(PointShadowMap3, ivec3(_8830, _8842, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _21920 = clamp(_8783, 0, _8771 - 1);
                                        int _21925 = clamp(clamp(_8795 + (-1), 0, _8771 - 1) + _8799, _8799, _8803);
                                        float _21982;
                                        do
                                        {
                                            if (_15452 == 0u)
                                            {
                                                _21982 = texelFetch(PointShadowMap0, ivec3(_21920, _21925, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 1u)
                                            {
                                                _21982 = texelFetch(PointShadowMap1, ivec3(_21920, _21925, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 2u)
                                            {
                                                _21982 = texelFetch(PointShadowMap2, ivec3(_21920, _21925, 0).xy, 0).x;
                                                break;
                                            }
                                            _21982 = texelFetch(PointShadowMap3, ivec3(_21920, _21925, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22001 = clamp(_8783 + 1, 0, _8771 - 1);
                                        int _22006 = clamp(clamp(_8795 + (-1), 0, _8771 - 1) + _8799, _8799, _8803);
                                        float _22063;
                                        do
                                        {
                                            if (_15452 == 0u)
                                            {
                                                _22063 = texelFetch(PointShadowMap0, ivec3(_22001, _22006, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 1u)
                                            {
                                                _22063 = texelFetch(PointShadowMap1, ivec3(_22001, _22006, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 2u)
                                            {
                                                _22063 = texelFetch(PointShadowMap2, ivec3(_22001, _22006, 0).xy, 0).x;
                                                break;
                                            }
                                            _22063 = texelFetch(PointShadowMap3, ivec3(_22001, _22006, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22088 = clamp(_8783 + (-1), 0, _8771 - 1);
                                        int _22093 = clamp(clamp(_8795, 0, _8771 - 1) + _8799, _8799, _8803);
                                        float _22150;
                                        do
                                        {
                                            if (_15452 == 0u)
                                            {
                                                _22150 = texelFetch(PointShadowMap0, ivec3(_22088, _22093, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 1u)
                                            {
                                                _22150 = texelFetch(PointShadowMap1, ivec3(_22088, _22093, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 2u)
                                            {
                                                _22150 = texelFetch(PointShadowMap2, ivec3(_22088, _22093, 0).xy, 0).x;
                                                break;
                                            }
                                            _22150 = texelFetch(PointShadowMap3, ivec3(_22088, _22093, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22167 = clamp(_8783, 0, _8771 - 1);
                                        int _22172 = clamp(clamp(_8795, 0, _8771 - 1) + _8799, _8799, _8803);
                                        float _22229;
                                        do
                                        {
                                            if (_15452 == 0u)
                                            {
                                                _22229 = texelFetch(PointShadowMap0, ivec3(_22167, _22172, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 1u)
                                            {
                                                _22229 = texelFetch(PointShadowMap1, ivec3(_22167, _22172, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 2u)
                                            {
                                                _22229 = texelFetch(PointShadowMap2, ivec3(_22167, _22172, 0).xy, 0).x;
                                                break;
                                            }
                                            _22229 = texelFetch(PointShadowMap3, ivec3(_22167, _22172, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22246 = clamp(_8783 + 1, 0, _8771 - 1);
                                        int _22251 = clamp(clamp(_8795, 0, _8771 - 1) + _8799, _8799, _8803);
                                        float _22308;
                                        do
                                        {
                                            if (_15452 == 0u)
                                            {
                                                _22308 = texelFetch(PointShadowMap0, ivec3(_22246, _22251, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 1u)
                                            {
                                                _22308 = texelFetch(PointShadowMap1, ivec3(_22246, _22251, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 2u)
                                            {
                                                _22308 = texelFetch(PointShadowMap2, ivec3(_22246, _22251, 0).xy, 0).x;
                                                break;
                                            }
                                            _22308 = texelFetch(PointShadowMap3, ivec3(_22246, _22251, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22336 = clamp(_8783 + (-1), 0, _8771 - 1);
                                        int _22341 = clamp(clamp(_8795 + 1, 0, _8771 - 1) + _8799, _8799, _8803);
                                        float _22398;
                                        do
                                        {
                                            if (_15452 == 0u)
                                            {
                                                _22398 = texelFetch(PointShadowMap0, ivec3(_22336, _22341, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 1u)
                                            {
                                                _22398 = texelFetch(PointShadowMap1, ivec3(_22336, _22341, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 2u)
                                            {
                                                _22398 = texelFetch(PointShadowMap2, ivec3(_22336, _22341, 0).xy, 0).x;
                                                break;
                                            }
                                            _22398 = texelFetch(PointShadowMap3, ivec3(_22336, _22341, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22415 = clamp(_8783, 0, _8771 - 1);
                                        int _22420 = clamp(clamp(_8795 + 1, 0, _8771 - 1) + _8799, _8799, _8803);
                                        float _22477;
                                        do
                                        {
                                            if (_15452 == 0u)
                                            {
                                                _22477 = texelFetch(PointShadowMap0, ivec3(_22415, _22420, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 1u)
                                            {
                                                _22477 = texelFetch(PointShadowMap1, ivec3(_22415, _22420, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 2u)
                                            {
                                                _22477 = texelFetch(PointShadowMap2, ivec3(_22415, _22420, 0).xy, 0).x;
                                                break;
                                            }
                                            _22477 = texelFetch(PointShadowMap3, ivec3(_22415, _22420, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22494 = clamp(_8783 + 1, 0, _8771 - 1);
                                        int _22499 = clamp(clamp(_8795 + 1, 0, _8771 - 1) + _8799, _8799, _8803);
                                        float _22556;
                                        do
                                        {
                                            if (_15452 == 0u)
                                            {
                                                _22556 = texelFetch(PointShadowMap0, ivec3(_22494, _22499, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 1u)
                                            {
                                                _22556 = texelFetch(PointShadowMap1, ivec3(_22494, _22499, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15452 == 2u)
                                            {
                                                _22556 = texelFetch(PointShadowMap2, ivec3(_22494, _22499, 0).xy, 0).x;
                                                break;
                                            }
                                            _22556 = texelFetch(PointShadowMap3, ivec3(_22494, _22499, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _15464 = ((((((((float(_15460 >= (_8591.w - _8808)) + ((_21982 >= (_8591.w - _8808)) ? 2.0 : 0.0)) + float(_22063 >= (_8591.w - _8808))) + ((_22150 >= (_8591.w - _8808)) ? 2.0 : 0.0)) + ((_22229 >= (_8591.w - _8808)) ? 4.0 : 0.0)) + ((_22308 >= (_8591.w - _8808)) ? 2.0 : 0.0)) + float(_22398 >= (_8591.w - _8808))) + ((_22477 >= (_8591.w - _8808)) ? 2.0 : 0.0)) + float(_22556 >= (_8591.w - _8808))) * 0.0625;
                                        break;
                                    } while(false);
                                    _15468 = _15464;
                                    _15465 = true;
                                    break;
                                }
                                else
                                {
                                    _15468 = _15471;
                                    _15465 = false;
                                    break;
                                }
                            }
                            if (_15465)
                            {
                                _15467 = _15468;
                                break;
                            }
                            _15467 = 1.0;
                            break;
                        } while(false);
                        _16080 = _15467;
                        _15518 = _15467;
                        break;
                    }
                    _16080 = _15471;
                    _15518 = 1.0;
                    break;
                } while(false);
                _16079 = _16080;
                _15538 = _15451 * _15518;
            }
            else
            {
                _16079 = _15471;
                _15538 = _15451;
            }
            _16078 = _16079;
            _16043 = _15362;
            _15607 = _14539 + _15538;
        }
        else
        {
            uint _6424 = LightIndexList_1._data[_6371] - _1743.ClusterGridData.numPointLights;
            vec3 _8961 = SpotLightsBuffer_1._data[_6424].position - i_worldPos;
            float _8963 = length(_8961);
            vec3 _8968 = _8961 / vec3(max(_8963, 9.9999997473787516355514526367188e-05));
            float _9002 = _8963 / SpotLightsBuffer_1._data[_6424].radius;
            float _9005 = _9002 * _9002;
            float _9010 = clamp(1.0 - (_9005 * _9005), 0.0, 1.0);
            float _9027 = clamp((dot(-_8968, SpotLightsBuffer_1._data[_6424].direction) * SpotLightsBuffer_1._data[_6424].spotScale) + SpotLightsBuffer_1._data[_6424].spotOffset, 0.0, 1.0);
            vec3 _15342;
            do
            {
                float _9057 = clamp(dot(_14426, _8968), 0.0, 1.0);
                if (_9057 <= 0.0)
                {
                    _15342 = vec3(0.0);
                    break;
                }
                vec3 _9066 = normalize(_4938 + _8968);
                float _9072 = max(dot(_14426, _4938), 9.9999997473787516355514526367188e-05);
                float _9077 = clamp(dot(_14426, _9066), 0.0, 1.0);
                vec3 _9088 = mix(vec3(0.039999999105930328369140625), _14428, vec3(i_material.x));
                float _9132 = clamp(1.0 - clamp(dot(_4938, _9066), 0.0, 1.0), 0.0, 1.0);
                float _9135 = _9132 * _9132;
                vec3 _9146 = _9088 + ((vec3(1.0) - _9088) * ((_9135 * _9135) * _9132));
                float _9154 = max(_4967, 0.04500000178813934326171875);
                float _9157 = _9154 * _9154;
                float _9160 = _9157 * _9157;
                float _9168 = max(((_9077 * _9077) * (_9160 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _9182 = max(_4967, 0.04500000178813934326171875);
                float _9189 = ((_9182 * _9182) * _9182) * _9182;
                _15342 = ((((((vec3(1.0) - _9146) * (1.0 - i_material.x)) * _14428) * vec3(0.3183098733425140380859375)) + (_9146 * ((_9160 / ((3.1415927410125732421875 * _9168) * _9168)) * (0.5 / max((_9057 * sqrt(((_9072 * _9072) * (1.0 - _9189)) + _9189)) + (_9072 * sqrt(((_9057 * _9057) * (1.0 - _9189)) + _9189)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6424].color * SpotLightsBuffer_1._data[_6424].intensity) * (((_9010 * _9010) / max(_8963 * _8963, 9.9999997473787516355514526367188e-05)) * (_9027 * _9027)))) * _9057;
                break;
            } while(false);
            vec3 _15429;
            float _16065;
            if (any(greaterThan(_15342, vec3(0.0))))
            {
                uint _6456 = LightIndexList_1._data[_6371] - _1743.ClusterGridData.numPointLights;
                uint _6459 = LightIndexList_1._data[_6371] - _1743.ClusterGridData.numPointLights;
                float _15409;
                float _16066;
                do
                {
                    if (SpotLightsBuffer_1._data[_6456].shadowIndex < _1297.pointShadowCount)
                    {
                        float _15408;
                        do
                        {
                            if (_4831 < 0.5)
                            {
                                _15408 = 1.0;
                                break;
                            }
                            vec4 _14081 = _1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].posType;
                            vec4 _14082 = _1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].params;
                            _14083[0] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].vp[0u]);
                            _14083[1] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].vp[1u]);
                            _14083[2] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].vp[2u]);
                            _14083[3] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].vp[3u]);
                            _14083[4] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].vp[4u]);
                            _14083[5] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].vp[5u]);
                            float _9316 = length(i_worldPos - _1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].posType.xyz);
                            float _9326 = dot(_14426, i_worldPos - _1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].posType.xyz) / max(_9316, 9.9999997473787516355514526367188e-05);
                            vec3 _9344 = i_worldPos + (_14426 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _9316) / _14082.z) * sqrt(clamp(1.0 - (_9326 * _9326), 0.0, 1.0)))));
                            vec3 _9349 = _9344 - _1297.PointShadows[SpotLightsBuffer_1._data[_6456].shadowIndex].posType.xyz;
                            vec3 _9260 = _9349;
                            uint _15397;
                            if (_14081.w < 0.5)
                            {
                                vec3 _9262 = abs(_9349);
                                uint _15398;
                                if ((_9262.x >= _9262.y) && (_9262.x >= _9262.z))
                                {
                                    _15398 = (_9260.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _15399;
                                    if (_9262.y >= _9262.z)
                                    {
                                        _15399 = (_9260.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _15399 = (_9260.z > 0.0) ? 4u : 5u;
                                    }
                                    _15398 = _15399;
                                }
                                _15397 = _15398;
                            }
                            else
                            {
                                _15397 = 0u;
                            }
                            if (_15397 >= uint(_14082.y))
                            {
                                _15408 = 1.0;
                                break;
                            }
                            vec4 _9263 = vec4(_9344, 1.0) * _14083[_15397];
                            if (_9263.w <= _14082.x)
                            {
                                _15408 = 1.0;
                                break;
                            }
                            float _9418 = _9263.x / _9263.w;
                            float _9423 = _9263.y / _9263.w;
                            if ((_14081.w >= 0.5) && ((abs(_9418) > 1.0) || (abs(_9423) > 1.0)))
                            {
                                _15408 = 1.0;
                                break;
                            }
                            int _9443 = int(_14082.z);
                            int _9455 = clamp(int(roundEven((((clamp(_9418, -1.0, 1.0) * 0.5) + 0.5) * float(_9443)) - 0.5)), 0, _9443 - 1);
                            int _9467 = clamp(int(roundEven(((0.5 - (clamp(_9423, -1.0, 1.0) * 0.5)) * float(_9443)) - 0.5)), 0, _9443 - 1);
                            int _9471 = int(_15397) * _9443;
                            int _9475 = (_9471 + _9443) - 1;
                            float _9480 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _9263.w);
                            int _9502 = clamp(_9455 + (-1), 0, _9443 - 1);
                            int _9514 = clamp(clamp(_9467 + (-1), 0, _9443 - 1) + _9471, _9471, _9475);
                            float _15404;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 0u)
                                {
                                    _15404 = texelFetch(PointShadowMap0, ivec3(_9502, _9514, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 1u)
                                {
                                    _15404 = texelFetch(PointShadowMap1, ivec3(_9502, _9514, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 2u)
                                {
                                    _15404 = texelFetch(PointShadowMap2, ivec3(_9502, _9514, 0).xy, 0).x;
                                    break;
                                }
                                _15404 = texelFetch(PointShadowMap3, ivec3(_9502, _9514, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21262 = clamp(_9455, 0, _9443 - 1);
                            int _21267 = clamp(clamp(_9467 + (-1), 0, _9443 - 1) + _9471, _9471, _9475);
                            float _21324;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 0u)
                                {
                                    _21324 = texelFetch(PointShadowMap0, ivec3(_21262, _21267, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 1u)
                                {
                                    _21324 = texelFetch(PointShadowMap1, ivec3(_21262, _21267, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 2u)
                                {
                                    _21324 = texelFetch(PointShadowMap2, ivec3(_21262, _21267, 0).xy, 0).x;
                                    break;
                                }
                                _21324 = texelFetch(PointShadowMap3, ivec3(_21262, _21267, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21343 = clamp(_9455 + 1, 0, _9443 - 1);
                            int _21348 = clamp(clamp(_9467 + (-1), 0, _9443 - 1) + _9471, _9471, _9475);
                            float _21405;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 0u)
                                {
                                    _21405 = texelFetch(PointShadowMap0, ivec3(_21343, _21348, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 1u)
                                {
                                    _21405 = texelFetch(PointShadowMap1, ivec3(_21343, _21348, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 2u)
                                {
                                    _21405 = texelFetch(PointShadowMap2, ivec3(_21343, _21348, 0).xy, 0).x;
                                    break;
                                }
                                _21405 = texelFetch(PointShadowMap3, ivec3(_21343, _21348, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21430 = clamp(_9455 + (-1), 0, _9443 - 1);
                            int _21435 = clamp(clamp(_9467, 0, _9443 - 1) + _9471, _9471, _9475);
                            float _21492;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 0u)
                                {
                                    _21492 = texelFetch(PointShadowMap0, ivec3(_21430, _21435, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 1u)
                                {
                                    _21492 = texelFetch(PointShadowMap1, ivec3(_21430, _21435, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 2u)
                                {
                                    _21492 = texelFetch(PointShadowMap2, ivec3(_21430, _21435, 0).xy, 0).x;
                                    break;
                                }
                                _21492 = texelFetch(PointShadowMap3, ivec3(_21430, _21435, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21509 = clamp(_9455, 0, _9443 - 1);
                            int _21514 = clamp(clamp(_9467, 0, _9443 - 1) + _9471, _9471, _9475);
                            float _21571;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 0u)
                                {
                                    _21571 = texelFetch(PointShadowMap0, ivec3(_21509, _21514, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 1u)
                                {
                                    _21571 = texelFetch(PointShadowMap1, ivec3(_21509, _21514, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 2u)
                                {
                                    _21571 = texelFetch(PointShadowMap2, ivec3(_21509, _21514, 0).xy, 0).x;
                                    break;
                                }
                                _21571 = texelFetch(PointShadowMap3, ivec3(_21509, _21514, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21588 = clamp(_9455 + 1, 0, _9443 - 1);
                            int _21593 = clamp(clamp(_9467, 0, _9443 - 1) + _9471, _9471, _9475);
                            float _21650;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 0u)
                                {
                                    _21650 = texelFetch(PointShadowMap0, ivec3(_21588, _21593, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 1u)
                                {
                                    _21650 = texelFetch(PointShadowMap1, ivec3(_21588, _21593, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 2u)
                                {
                                    _21650 = texelFetch(PointShadowMap2, ivec3(_21588, _21593, 0).xy, 0).x;
                                    break;
                                }
                                _21650 = texelFetch(PointShadowMap3, ivec3(_21588, _21593, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21678 = clamp(_9455 + (-1), 0, _9443 - 1);
                            int _21683 = clamp(clamp(_9467 + 1, 0, _9443 - 1) + _9471, _9471, _9475);
                            float _21740;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 0u)
                                {
                                    _21740 = texelFetch(PointShadowMap0, ivec3(_21678, _21683, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 1u)
                                {
                                    _21740 = texelFetch(PointShadowMap1, ivec3(_21678, _21683, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 2u)
                                {
                                    _21740 = texelFetch(PointShadowMap2, ivec3(_21678, _21683, 0).xy, 0).x;
                                    break;
                                }
                                _21740 = texelFetch(PointShadowMap3, ivec3(_21678, _21683, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21757 = clamp(_9455, 0, _9443 - 1);
                            int _21762 = clamp(clamp(_9467 + 1, 0, _9443 - 1) + _9471, _9471, _9475);
                            float _21819;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 0u)
                                {
                                    _21819 = texelFetch(PointShadowMap0, ivec3(_21757, _21762, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 1u)
                                {
                                    _21819 = texelFetch(PointShadowMap1, ivec3(_21757, _21762, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 2u)
                                {
                                    _21819 = texelFetch(PointShadowMap2, ivec3(_21757, _21762, 0).xy, 0).x;
                                    break;
                                }
                                _21819 = texelFetch(PointShadowMap3, ivec3(_21757, _21762, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21836 = clamp(_9455 + 1, 0, _9443 - 1);
                            int _21841 = clamp(clamp(_9467 + 1, 0, _9443 - 1) + _9471, _9471, _9475);
                            float _21898;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 0u)
                                {
                                    _21898 = texelFetch(PointShadowMap0, ivec3(_21836, _21841, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 1u)
                                {
                                    _21898 = texelFetch(PointShadowMap1, ivec3(_21836, _21841, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6456].shadowIndex == 2u)
                                {
                                    _21898 = texelFetch(PointShadowMap2, ivec3(_21836, _21841, 0).xy, 0).x;
                                    break;
                                }
                                _21898 = texelFetch(PointShadowMap3, ivec3(_21836, _21841, 0).xy, 0).x;
                                break;
                            } while(false);
                            _15408 = ((((((((float(_15404 >= (_9263.w - _9480)) + ((_21324 >= (_9263.w - _9480)) ? 2.0 : 0.0)) + float(_21405 >= (_9263.w - _9480))) + ((_21492 >= (_9263.w - _9480)) ? 2.0 : 0.0)) + ((_21571 >= (_9263.w - _9480)) ? 4.0 : 0.0)) + ((_21650 >= (_9263.w - _9480)) ? 2.0 : 0.0)) + float(_21740 >= (_9263.w - _9480))) + ((_21819 >= (_9263.w - _9480)) ? 2.0 : 0.0)) + float(_21898 >= (_9263.w - _9480))) * 0.0625;
                            break;
                        } while(false);
                        _16066 = _15362;
                        _15409 = _15408;
                        break;
                    }
                    if (SpotLightsBuffer_1._data[_6456].shadowIndex == 4294967295u)
                    {
                        float _15358;
                        do
                        {
                            uint _15343;
                            _15343 = 0u;
                            bool _15356;
                            float _15359;
                            SPIRV_CROSS_LOOP
                            for (;;)
                            {
                                if (_15343 < _1297.pointShadowCount)
                                {
                                    if (uint(_1297.PointShadows[_15343].posType.w) != 1u)
                                    {
                                        uint _9660 = _15343 + uint(1);
                                        _15343 = _9660;
                                        continue;
                                    }
                                    vec3 _9646 = _1297.PointShadows[_15343].posType.xyz - SpotLightsBuffer_1._data[_6459].position;
                                    if (dot(_9646, _9646) > 9.9999999392252902907785028219223e-09)
                                    {
                                        uint _9660 = _15343 + uint(1);
                                        _15343 = _9660;
                                        continue;
                                    }
                                    float _15355;
                                    do
                                    {
                                        if (_4831 < 0.5)
                                        {
                                            _15355 = 1.0;
                                            break;
                                        }
                                        vec4 _14071 = _1297.PointShadows[_15343].posType;
                                        vec4 _14072 = _1297.PointShadows[_15343].params;
                                        _14073[0] = spvWorkaroundRowMajor(_1297.PointShadows[_15343].vp[0u]);
                                        _14073[1] = spvWorkaroundRowMajor(_1297.PointShadows[_15343].vp[1u]);
                                        _14073[2] = spvWorkaroundRowMajor(_1297.PointShadows[_15343].vp[2u]);
                                        _14073[3] = spvWorkaroundRowMajor(_1297.PointShadows[_15343].vp[3u]);
                                        _14073[4] = spvWorkaroundRowMajor(_1297.PointShadows[_15343].vp[4u]);
                                        _14073[5] = spvWorkaroundRowMajor(_1297.PointShadows[_15343].vp[5u]);
                                        float _9728 = length(i_worldPos - _1297.PointShadows[_15343].posType.xyz);
                                        float _9738 = dot(_14426, i_worldPos - _1297.PointShadows[_15343].posType.xyz) / max(_9728, 9.9999997473787516355514526367188e-05);
                                        vec3 _9756 = i_worldPos + (_14426 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _9728) / _14072.z) * sqrt(clamp(1.0 - (_9738 * _9738), 0.0, 1.0)))));
                                        vec3 _9761 = _9756 - _1297.PointShadows[_15343].posType.xyz;
                                        vec3 _9672 = _9761;
                                        uint _15344;
                                        if (_14071.w < 0.5)
                                        {
                                            vec3 _9674 = abs(_9761);
                                            uint _15345;
                                            if ((_9674.x >= _9674.y) && (_9674.x >= _9674.z))
                                            {
                                                _15345 = (_9672.x > 0.0) ? 0u : 1u;
                                            }
                                            else
                                            {
                                                uint _15346;
                                                if (_9674.y >= _9674.z)
                                                {
                                                    _15346 = (_9672.y > 0.0) ? 2u : 3u;
                                                }
                                                else
                                                {
                                                    _15346 = (_9672.z > 0.0) ? 4u : 5u;
                                                }
                                                _15345 = _15346;
                                            }
                                            _15344 = _15345;
                                        }
                                        else
                                        {
                                            _15344 = 0u;
                                        }
                                        if (_15344 >= uint(_14072.y))
                                        {
                                            _15355 = 1.0;
                                            break;
                                        }
                                        vec4 _9675 = vec4(_9756, 1.0) * _14073[_15344];
                                        if (_9675.w <= _14072.x)
                                        {
                                            _15355 = 1.0;
                                            break;
                                        }
                                        float _9830 = _9675.x / _9675.w;
                                        float _9835 = _9675.y / _9675.w;
                                        if ((_14071.w >= 0.5) && ((abs(_9830) > 1.0) || (abs(_9835) > 1.0)))
                                        {
                                            _15355 = 1.0;
                                            break;
                                        }
                                        int _9855 = int(_14072.z);
                                        int _9867 = clamp(int(roundEven((((clamp(_9830, -1.0, 1.0) * 0.5) + 0.5) * float(_9855)) - 0.5)), 0, _9855 - 1);
                                        int _9879 = clamp(int(roundEven(((0.5 - (clamp(_9835, -1.0, 1.0) * 0.5)) * float(_9855)) - 0.5)), 0, _9855 - 1);
                                        int _9883 = int(_15344) * _9855;
                                        int _9887 = (_9883 + _9855) - 1;
                                        float _9892 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _9675.w);
                                        int _9914 = clamp(_9867 + (-1), 0, _9855 - 1);
                                        int _9926 = clamp(clamp(_9879 + (-1), 0, _9855 - 1) + _9883, _9883, _9887);
                                        float _15351;
                                        do
                                        {
                                            if (_15343 == 0u)
                                            {
                                                _15351 = texelFetch(PointShadowMap0, ivec3(_9914, _9926, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 1u)
                                            {
                                                _15351 = texelFetch(PointShadowMap1, ivec3(_9914, _9926, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 2u)
                                            {
                                                _15351 = texelFetch(PointShadowMap2, ivec3(_9914, _9926, 0).xy, 0).x;
                                                break;
                                            }
                                            _15351 = texelFetch(PointShadowMap3, ivec3(_9914, _9926, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20604 = clamp(_9867, 0, _9855 - 1);
                                        int _20609 = clamp(clamp(_9879 + (-1), 0, _9855 - 1) + _9883, _9883, _9887);
                                        float _20666;
                                        do
                                        {
                                            if (_15343 == 0u)
                                            {
                                                _20666 = texelFetch(PointShadowMap0, ivec3(_20604, _20609, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 1u)
                                            {
                                                _20666 = texelFetch(PointShadowMap1, ivec3(_20604, _20609, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 2u)
                                            {
                                                _20666 = texelFetch(PointShadowMap2, ivec3(_20604, _20609, 0).xy, 0).x;
                                                break;
                                            }
                                            _20666 = texelFetch(PointShadowMap3, ivec3(_20604, _20609, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20685 = clamp(_9867 + 1, 0, _9855 - 1);
                                        int _20690 = clamp(clamp(_9879 + (-1), 0, _9855 - 1) + _9883, _9883, _9887);
                                        float _20747;
                                        do
                                        {
                                            if (_15343 == 0u)
                                            {
                                                _20747 = texelFetch(PointShadowMap0, ivec3(_20685, _20690, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 1u)
                                            {
                                                _20747 = texelFetch(PointShadowMap1, ivec3(_20685, _20690, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 2u)
                                            {
                                                _20747 = texelFetch(PointShadowMap2, ivec3(_20685, _20690, 0).xy, 0).x;
                                                break;
                                            }
                                            _20747 = texelFetch(PointShadowMap3, ivec3(_20685, _20690, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20772 = clamp(_9867 + (-1), 0, _9855 - 1);
                                        int _20777 = clamp(clamp(_9879, 0, _9855 - 1) + _9883, _9883, _9887);
                                        float _20834;
                                        do
                                        {
                                            if (_15343 == 0u)
                                            {
                                                _20834 = texelFetch(PointShadowMap0, ivec3(_20772, _20777, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 1u)
                                            {
                                                _20834 = texelFetch(PointShadowMap1, ivec3(_20772, _20777, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 2u)
                                            {
                                                _20834 = texelFetch(PointShadowMap2, ivec3(_20772, _20777, 0).xy, 0).x;
                                                break;
                                            }
                                            _20834 = texelFetch(PointShadowMap3, ivec3(_20772, _20777, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20851 = clamp(_9867, 0, _9855 - 1);
                                        int _20856 = clamp(clamp(_9879, 0, _9855 - 1) + _9883, _9883, _9887);
                                        float _20913;
                                        do
                                        {
                                            if (_15343 == 0u)
                                            {
                                                _20913 = texelFetch(PointShadowMap0, ivec3(_20851, _20856, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 1u)
                                            {
                                                _20913 = texelFetch(PointShadowMap1, ivec3(_20851, _20856, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 2u)
                                            {
                                                _20913 = texelFetch(PointShadowMap2, ivec3(_20851, _20856, 0).xy, 0).x;
                                                break;
                                            }
                                            _20913 = texelFetch(PointShadowMap3, ivec3(_20851, _20856, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20930 = clamp(_9867 + 1, 0, _9855 - 1);
                                        int _20935 = clamp(clamp(_9879, 0, _9855 - 1) + _9883, _9883, _9887);
                                        float _20992;
                                        do
                                        {
                                            if (_15343 == 0u)
                                            {
                                                _20992 = texelFetch(PointShadowMap0, ivec3(_20930, _20935, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 1u)
                                            {
                                                _20992 = texelFetch(PointShadowMap1, ivec3(_20930, _20935, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 2u)
                                            {
                                                _20992 = texelFetch(PointShadowMap2, ivec3(_20930, _20935, 0).xy, 0).x;
                                                break;
                                            }
                                            _20992 = texelFetch(PointShadowMap3, ivec3(_20930, _20935, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _21020 = clamp(_9867 + (-1), 0, _9855 - 1);
                                        int _21025 = clamp(clamp(_9879 + 1, 0, _9855 - 1) + _9883, _9883, _9887);
                                        float _21082;
                                        do
                                        {
                                            if (_15343 == 0u)
                                            {
                                                _21082 = texelFetch(PointShadowMap0, ivec3(_21020, _21025, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 1u)
                                            {
                                                _21082 = texelFetch(PointShadowMap1, ivec3(_21020, _21025, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 2u)
                                            {
                                                _21082 = texelFetch(PointShadowMap2, ivec3(_21020, _21025, 0).xy, 0).x;
                                                break;
                                            }
                                            _21082 = texelFetch(PointShadowMap3, ivec3(_21020, _21025, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _21099 = clamp(_9867, 0, _9855 - 1);
                                        int _21104 = clamp(clamp(_9879 + 1, 0, _9855 - 1) + _9883, _9883, _9887);
                                        float _21161;
                                        do
                                        {
                                            if (_15343 == 0u)
                                            {
                                                _21161 = texelFetch(PointShadowMap0, ivec3(_21099, _21104, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 1u)
                                            {
                                                _21161 = texelFetch(PointShadowMap1, ivec3(_21099, _21104, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 2u)
                                            {
                                                _21161 = texelFetch(PointShadowMap2, ivec3(_21099, _21104, 0).xy, 0).x;
                                                break;
                                            }
                                            _21161 = texelFetch(PointShadowMap3, ivec3(_21099, _21104, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _21178 = clamp(_9867 + 1, 0, _9855 - 1);
                                        int _21183 = clamp(clamp(_9879 + 1, 0, _9855 - 1) + _9883, _9883, _9887);
                                        float _21240;
                                        do
                                        {
                                            if (_15343 == 0u)
                                            {
                                                _21240 = texelFetch(PointShadowMap0, ivec3(_21178, _21183, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 1u)
                                            {
                                                _21240 = texelFetch(PointShadowMap1, ivec3(_21178, _21183, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15343 == 2u)
                                            {
                                                _21240 = texelFetch(PointShadowMap2, ivec3(_21178, _21183, 0).xy, 0).x;
                                                break;
                                            }
                                            _21240 = texelFetch(PointShadowMap3, ivec3(_21178, _21183, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _15355 = ((((((((float(_15351 >= (_9675.w - _9892)) + ((_20666 >= (_9675.w - _9892)) ? 2.0 : 0.0)) + float(_20747 >= (_9675.w - _9892))) + ((_20834 >= (_9675.w - _9892)) ? 2.0 : 0.0)) + ((_20913 >= (_9675.w - _9892)) ? 4.0 : 0.0)) + ((_20992 >= (_9675.w - _9892)) ? 2.0 : 0.0)) + float(_21082 >= (_9675.w - _9892))) + ((_21161 >= (_9675.w - _9892)) ? 2.0 : 0.0)) + float(_21240 >= (_9675.w - _9892))) * 0.0625;
                                        break;
                                    } while(false);
                                    _15359 = _15355;
                                    _15356 = true;
                                    break;
                                }
                                else
                                {
                                    _15359 = _15362;
                                    _15356 = false;
                                    break;
                                }
                            }
                            if (_15356)
                            {
                                _15358 = _15359;
                                break;
                            }
                            _15358 = 1.0;
                            break;
                        } while(false);
                        _16066 = _15358;
                        _15409 = _15358;
                        break;
                    }
                    _16066 = _15362;
                    _15409 = 1.0;
                    break;
                } while(false);
                _16065 = _16066;
                _15429 = _15342 * _15409;
            }
            else
            {
                _16065 = _15362;
                _15429 = _15342;
            }
            _16078 = _15471;
            _16043 = _16065;
            _15607 = _14539 + _15429;
        }
    }
    vec3 _5134 = (((((max(vec3(1.0) - _5038, vec3(0.0)) * (1.0 - i_material.x)) * _14428) * mix(max(_6143, vec3(0.0)) * _1963.Ibl.intensity, _5080.xyz, vec3(_4536.w))) * _4987) + ((_5038 * mix(max(_6230, vec3(0.0)) * _1963.Ibl.intensity, _5080.xyz, vec3(_4536.w))) * clamp((pow(_4992 + _4987, exp2(((-16.0) * _4967) - 1.0)) - 1.0) + _4987, 0.0, 1.0))) + _14539;
    vec3 _15166;
    if (_4767 == 0)
    {
        vec3 _15167;
        if (_4834 > 0u)
        {
            vec4 _14235 = SssProfiles_1._data[_4834].p0;
            vec4 _14236 = SssProfiles_1._data[_4834].p1;
            vec4 _14237 = SssProfiles_1._data[_4834].p2;
            vec4 _14238 = SssProfiles_1._data[_4834].p3;
            vec3 _15168;
            if ((_14235.x > 1.5) && (_14238.w > 0.001000000047497451305389404296875))
            {
                vec3 _5167 = -_1692.SunLight.direction;
                bvec3 _5168 = bvec3(_1682.Globals.hasSun != 0u);
                vec3 _5177 = _1692.SunLight.color * _1692.SunLight.intensity;
                bvec3 _5178 = bvec3(_1682.Globals.hasSun != 0u);
                vec3 _15165;
                do
                {
                    float _10046 = clamp(_14238.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                    if (_10046 <= 0.001000000047497451305389404296875)
                    {
                        _15165 = _5134;
                        break;
                    }
                    float _10060 = clamp(_14237.w, 0.0, 1.0);
                    float _10079 = clamp(min(clamp((dot(_14426, vec3(_5168.x ? _5167.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5168.y ? _5167.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5168.z ? _5167.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _10060) / (1.0 + _10060), 0.0, 1.0), clamp(dot(_5134, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_14428 * vec3(_5178.x ? _5177.x : vec3(1.0).x, _5178.y ? _5177.y : vec3(1.0).y, _5178.z ? _5177.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_10060 * 0.1500000059604644775390625)), 0.0, 1.0);
                    vec3 _10087 = mix(SssProfiles_1._data[_4834].p2.xyz, SssProfiles_1._data[_4834].p3.xyz, vec3(_10079 * 2.0));
                    vec3 _10094 = mix(SssProfiles_1._data[_4834].p3.xyz, SssProfiles_1._data[_4834].p4.xyz, vec3((_10079 - 0.5) * 2.0));
                    bvec3 _10095 = bvec3(_10079 < 0.5);
                    vec3 _10096 = vec3(_10095.x ? _10087.x : _10094.x, _10095.y ? _10087.y : _10094.y, _10095.z ? _10087.z : _10094.z);
                    _15165 = mix(_5134, _5134 * (_10096 / vec3(max(dot(_10096, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_10046));
                    break;
                } while(false);
                _15168 = _15165;
            }
            else
            {
                vec3 _15169;
                if (_14235.x > 0.5)
                {
                    vec3 _5208 = max(SssProfiles_1._data[_4834].p1.xyz, vec3(0.0));
                    float _5211 = max(_14235.z, 0.0);
                    float _5214 = max(_14235.w, 0.00999999977648258209228515625);
                    float _5217 = clamp(_14236.w, 0.0, 1.0);
                    float _5220 = max(_14237.w, 0.5);
                    float _5225 = clamp(_14235.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                    float _5228 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                    vec3 _15170;
                    if (_5228 > 0.001000000047497451305389404296875)
                    {
                        vec3 _14783;
                        if (_1682.Globals.hasSun != 0u)
                        {
                            float _14706;
                            do
                            {
                                if (i_sunFromRt > 0.5)
                                {
                                    _14706 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                    break;
                                }
                                float _14705;
                                do
                                {
                                    uint _14653;
                                    _14653 = 0u;
                                    uint _10176;
                                    for (; (_14653 < _786.Csm.cascadeCount) && (i_viewDepth > _786.Csm.cascades[_14653].splitFar); _14653 = _10176)
                                    {
                                        _10176 = _14653 + uint(1);
                                    }
                                    if (_14653 >= _786.Csm.cascadeCount)
                                    {
                                        _14705 = 1.0;
                                        break;
                                    }
                                    float _14673;
                                    do
                                    {
                                        vec4 _10310 = vec4(i_worldPos + (_14426 * (_786.Csm.normalBias * _786.Csm.cascades[_14653].texelWorldSize)), 1.0) * _786.Csm.cascades[_14653].viewProj;
                                        vec3 _10251 = _10310.xyz;
                                        if (any(greaterThan(abs(_10310.xy), vec2(1.0))) || (_10251.z > 1.0))
                                        {
                                            _14673 = 1.0;
                                            break;
                                        }
                                        float _10330 = _10251.z - (_786.Csm.depthBias / _786.Csm.cascades[_14653].depthRange);
                                        vec2 _10343 = vec2((_10251.x * 0.5) + 0.5, 0.5 - (_10251.y * 0.5)) * _786.Csm.shadowMapSize;
                                        int _10346 = int(_786.Csm.shadowMapSize) - 1;
                                        vec2 _10349 = _10343 - vec2(0.5);
                                        float _14664;
                                        if (_786.Csm.pcfTaps >= 9u)
                                        {
                                            vec2 _10357 = floor(_10343);
                                            vec2 _10259 = _10349 - _10357;
                                            float _10260[3] = float[]((0.5 * (0.5 - _10259.x)) * (0.5 - _10259.x), 0.75 - (_10259.x * _10259.x), (0.5 * (0.5 + _10259.x)) * (0.5 + _10259.x));
                                            float _10261[3] = float[]((0.5 * (0.5 - _10259.y)) * (0.5 - _10259.y), 0.75 - (_10259.y * _10259.y), (0.5 * (0.5 + _10259.y)) * (0.5 + _10259.y));
                                            ivec2 _10427 = clamp(ivec2(_10357) + ivec2(-1), ivec2(0), ivec2(_10346));
                                            float _14669;
                                            do
                                            {
                                                if (_14653 == 0u)
                                                {
                                                    _14669 = texelFetch(CsmMap0, ivec3(_10427, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 1u)
                                                {
                                                    _14669 = texelFetch(CsmMap1, ivec3(_10427, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 2u)
                                                {
                                                    _14669 = texelFetch(CsmMap2, ivec3(_10427, 0).xy, 0).x;
                                                    break;
                                                }
                                                _14669 = texelFetch(CsmMap3, ivec3(_10427, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _19691 = clamp(ivec2(_10357) + ivec2(0, -1), ivec2(0), ivec2(_10346));
                                            float _19752;
                                            do
                                            {
                                                if (_14653 == 0u)
                                                {
                                                    _19752 = texelFetch(CsmMap0, ivec3(_19691, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 1u)
                                                {
                                                    _19752 = texelFetch(CsmMap1, ivec3(_19691, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 2u)
                                                {
                                                    _19752 = texelFetch(CsmMap2, ivec3(_19691, 0).xy, 0).x;
                                                    break;
                                                }
                                                _19752 = texelFetch(CsmMap3, ivec3(_19691, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _19771 = clamp(ivec2(_10357) + ivec2(1, -1), ivec2(0), ivec2(_10346));
                                            float _19832;
                                            do
                                            {
                                                if (_14653 == 0u)
                                                {
                                                    _19832 = texelFetch(CsmMap0, ivec3(_19771, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 1u)
                                                {
                                                    _19832 = texelFetch(CsmMap1, ivec3(_19771, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 2u)
                                                {
                                                    _19832 = texelFetch(CsmMap2, ivec3(_19771, 0).xy, 0).x;
                                                    break;
                                                }
                                                _19832 = texelFetch(CsmMap3, ivec3(_19771, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _19855 = clamp(ivec2(_10357) + ivec2(-1, 0), ivec2(0), ivec2(_10346));
                                            float _19916;
                                            do
                                            {
                                                if (_14653 == 0u)
                                                {
                                                    _19916 = texelFetch(CsmMap0, ivec3(_19855, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 1u)
                                                {
                                                    _19916 = texelFetch(CsmMap1, ivec3(_19855, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 2u)
                                                {
                                                    _19916 = texelFetch(CsmMap2, ivec3(_19855, 0).xy, 0).x;
                                                    break;
                                                }
                                                _19916 = texelFetch(CsmMap3, ivec3(_19855, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _19933 = clamp(ivec2(_10357), ivec2(0), ivec2(_10346));
                                            float _19994;
                                            do
                                            {
                                                if (_14653 == 0u)
                                                {
                                                    _19994 = texelFetch(CsmMap0, ivec3(_19933, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 1u)
                                                {
                                                    _19994 = texelFetch(CsmMap1, ivec3(_19933, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 2u)
                                                {
                                                    _19994 = texelFetch(CsmMap2, ivec3(_19933, 0).xy, 0).x;
                                                    break;
                                                }
                                                _19994 = texelFetch(CsmMap3, ivec3(_19933, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _20011 = clamp(ivec2(_10357) + ivec2(1, 0), ivec2(0), ivec2(_10346));
                                            float _20072;
                                            do
                                            {
                                                if (_14653 == 0u)
                                                {
                                                    _20072 = texelFetch(CsmMap0, ivec3(_20011, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 1u)
                                                {
                                                    _20072 = texelFetch(CsmMap1, ivec3(_20011, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 2u)
                                                {
                                                    _20072 = texelFetch(CsmMap2, ivec3(_20011, 0).xy, 0).x;
                                                    break;
                                                }
                                                _20072 = texelFetch(CsmMap3, ivec3(_20011, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _20098 = clamp(ivec2(_10357) + ivec2(-1, 1), ivec2(0), ivec2(_10346));
                                            float _20159;
                                            do
                                            {
                                                if (_14653 == 0u)
                                                {
                                                    _20159 = texelFetch(CsmMap0, ivec3(_20098, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 1u)
                                                {
                                                    _20159 = texelFetch(CsmMap1, ivec3(_20098, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 2u)
                                                {
                                                    _20159 = texelFetch(CsmMap2, ivec3(_20098, 0).xy, 0).x;
                                                    break;
                                                }
                                                _20159 = texelFetch(CsmMap3, ivec3(_20098, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _20176 = clamp(ivec2(_10357) + ivec2(0, 1), ivec2(0), ivec2(_10346));
                                            float _20237;
                                            do
                                            {
                                                if (_14653 == 0u)
                                                {
                                                    _20237 = texelFetch(CsmMap0, ivec3(_20176, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 1u)
                                                {
                                                    _20237 = texelFetch(CsmMap1, ivec3(_20176, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 2u)
                                                {
                                                    _20237 = texelFetch(CsmMap2, ivec3(_20176, 0).xy, 0).x;
                                                    break;
                                                }
                                                _20237 = texelFetch(CsmMap3, ivec3(_20176, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _20254 = clamp(ivec2(_10357) + ivec2(1), ivec2(0), ivec2(_10346));
                                            float _20315;
                                            do
                                            {
                                                if (_14653 == 0u)
                                                {
                                                    _20315 = texelFetch(CsmMap0, ivec3(_20254, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 1u)
                                                {
                                                    _20315 = texelFetch(CsmMap1, ivec3(_20254, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14653 == 2u)
                                                {
                                                    _20315 = texelFetch(CsmMap2, ivec3(_20254, 0).xy, 0).x;
                                                    break;
                                                }
                                                _20315 = texelFetch(CsmMap3, ivec3(_20254, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            float _20319 = (((((((((_10260[0] * _10261[0]) * float(_10330 <= _14669)) + ((_10260[1] * _10261[0]) * float(_10330 <= _19752))) + ((_10260[2] * _10261[0]) * float(_10330 <= _19832))) + ((_10260[0] * _10261[1]) * float(_10330 <= _19916))) + ((_10260[1] * _10261[1]) * float(_10330 <= _19994))) + ((_10260[2] * _10261[1]) * float(_10330 <= _20072))) + ((_10260[0] * _10261[2]) * float(_10330 <= _20159))) + ((_10260[1] * _10261[2]) * float(_10330 <= _20237))) + ((_10260[2] * _10261[2]) * float(_10330 <= _20315));
                                            _14664 = _20319;
                                        }
                                        else
                                        {
                                            float _14666;
                                            if (_786.Csm.pcfTaps >= 4u)
                                            {
                                                vec2 _10458 = floor(_10349);
                                                vec2 _10268 = _10349 - _10458;
                                                ivec2 _10480 = clamp(ivec2(_10458), ivec2(0), ivec2(_10346));
                                                float _14658;
                                                do
                                                {
                                                    if (_14653 == 0u)
                                                    {
                                                        _14658 = texelFetch(CsmMap0, ivec3(_10480, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 1u)
                                                    {
                                                        _14658 = texelFetch(CsmMap1, ivec3(_10480, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 2u)
                                                    {
                                                        _14658 = texelFetch(CsmMap2, ivec3(_10480, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14658 = texelFetch(CsmMap3, ivec3(_10480, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _20335 = clamp(ivec2(_10458) + ivec2(1, 0), ivec2(0), ivec2(_10346));
                                                float _20406;
                                                do
                                                {
                                                    if (_14653 == 0u)
                                                    {
                                                        _20406 = texelFetch(CsmMap0, ivec3(_20335, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 1u)
                                                    {
                                                        _20406 = texelFetch(CsmMap1, ivec3(_20335, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 2u)
                                                    {
                                                        _20406 = texelFetch(CsmMap2, ivec3(_20335, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _20406 = texelFetch(CsmMap3, ivec3(_20335, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _20427 = clamp(ivec2(_10458) + ivec2(0, 1), ivec2(0), ivec2(_10346));
                                                float _20498;
                                                do
                                                {
                                                    if (_14653 == 0u)
                                                    {
                                                        _20498 = texelFetch(CsmMap0, ivec3(_20427, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 1u)
                                                    {
                                                        _20498 = texelFetch(CsmMap1, ivec3(_20427, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 2u)
                                                    {
                                                        _20498 = texelFetch(CsmMap2, ivec3(_20427, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _20498 = texelFetch(CsmMap3, ivec3(_20427, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _20513 = clamp(ivec2(_10458) + ivec2(1), ivec2(0), ivec2(_10346));
                                                float _20584;
                                                do
                                                {
                                                    if (_14653 == 0u)
                                                    {
                                                        _20584 = texelFetch(CsmMap0, ivec3(_20513, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 1u)
                                                    {
                                                        _20584 = texelFetch(CsmMap1, ivec3(_20513, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 2u)
                                                    {
                                                        _20584 = texelFetch(CsmMap2, ivec3(_20513, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _20584 = texelFetch(CsmMap3, ivec3(_20513, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _14666 = (((((1.0 - _10268.x) * (1.0 - _10268.y)) * float(_10330 <= _14658)) + ((_10268.x * (1.0 - _10268.y)) * float(_10330 <= _20406))) + (((1.0 - _10268.x) * _10268.y) * float(_10330 <= _20498))) + ((_10268.x * _10268.y) * float(_10330 <= _20584));
                                            }
                                            else
                                            {
                                                ivec2 _10522 = clamp(ivec2(floor(_10343)), ivec2(0), ivec2(_10346));
                                                float _14654;
                                                do
                                                {
                                                    if (_14653 == 0u)
                                                    {
                                                        _14654 = texelFetch(CsmMap0, ivec3(_10522, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 1u)
                                                    {
                                                        _14654 = texelFetch(CsmMap1, ivec3(_10522, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14653 == 2u)
                                                    {
                                                        _14654 = texelFetch(CsmMap2, ivec3(_10522, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14654 = texelFetch(CsmMap3, ivec3(_10522, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _14666 = float(_10330 <= _14654);
                                            }
                                            _14664 = _14666;
                                        }
                                        _14673 = _14664;
                                        break;
                                    } while(false);
                                    float _10209 = _786.Csm.blendFraction * (_786.Csm.cascades[_14653].splitFar - _786.Csm.cascades[_14653].splitNear);
                                    float _14704;
                                    if ((((_14653 + 1u) < _786.Csm.cascadeCount) && (_10209 > 0.0)) && (i_viewDepth > (_786.Csm.cascades[_14653].splitFar - _10209)))
                                    {
                                        uint _10237 = _14653 + 1u;
                                        float _14703;
                                        do
                                        {
                                            vec4 _10810 = vec4(i_worldPos + (_14426 * (_786.Csm.normalBias * _786.Csm.cascades[_10237].texelWorldSize)), 1.0) * _786.Csm.cascades[_10237].viewProj;
                                            vec3 _10751 = _10810.xyz;
                                            if (any(greaterThan(abs(_10810.xy), vec2(1.0))) || (_10751.z > 1.0))
                                            {
                                                _14703 = 1.0;
                                                break;
                                            }
                                            float _10830 = _10751.z - (_786.Csm.depthBias / _786.Csm.cascades[_10237].depthRange);
                                            vec2 _10843 = vec2((_10751.x * 0.5) + 0.5, 0.5 - (_10751.y * 0.5)) * _786.Csm.shadowMapSize;
                                            int _10846 = int(_786.Csm.shadowMapSize) - 1;
                                            vec2 _10849 = _10843 - vec2(0.5);
                                            float _14694;
                                            if (_786.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _10857 = floor(_10843);
                                                vec2 _10759 = _10849 - _10857;
                                                float _10760[3] = float[]((0.5 * (0.5 - _10759.x)) * (0.5 - _10759.x), 0.75 - (_10759.x * _10759.x), (0.5 * (0.5 + _10759.x)) * (0.5 + _10759.x));
                                                float _10761[3] = float[]((0.5 * (0.5 - _10759.y)) * (0.5 - _10759.y), 0.75 - (_10759.y * _10759.y), (0.5 * (0.5 + _10759.y)) * (0.5 + _10759.y));
                                                ivec2 _10927 = clamp(ivec2(_10857) + ivec2(-1), ivec2(0), ivec2(_10846));
                                                float _14699;
                                                do
                                                {
                                                    if (_10237 == 0u)
                                                    {
                                                        _14699 = texelFetch(CsmMap0, ivec3(_10927, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 1u)
                                                    {
                                                        _14699 = texelFetch(CsmMap1, ivec3(_10927, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 2u)
                                                    {
                                                        _14699 = texelFetch(CsmMap2, ivec3(_10927, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14699 = texelFetch(CsmMap3, ivec3(_10927, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _18776 = clamp(ivec2(_10857) + ivec2(0, -1), ivec2(0), ivec2(_10846));
                                                float _18837;
                                                do
                                                {
                                                    if (_10237 == 0u)
                                                    {
                                                        _18837 = texelFetch(CsmMap0, ivec3(_18776, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 1u)
                                                    {
                                                        _18837 = texelFetch(CsmMap1, ivec3(_18776, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 2u)
                                                    {
                                                        _18837 = texelFetch(CsmMap2, ivec3(_18776, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18837 = texelFetch(CsmMap3, ivec3(_18776, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _18856 = clamp(ivec2(_10857) + ivec2(1, -1), ivec2(0), ivec2(_10846));
                                                float _18917;
                                                do
                                                {
                                                    if (_10237 == 0u)
                                                    {
                                                        _18917 = texelFetch(CsmMap0, ivec3(_18856, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 1u)
                                                    {
                                                        _18917 = texelFetch(CsmMap1, ivec3(_18856, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 2u)
                                                    {
                                                        _18917 = texelFetch(CsmMap2, ivec3(_18856, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18917 = texelFetch(CsmMap3, ivec3(_18856, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _18940 = clamp(ivec2(_10857) + ivec2(-1, 0), ivec2(0), ivec2(_10846));
                                                float _19001;
                                                do
                                                {
                                                    if (_10237 == 0u)
                                                    {
                                                        _19001 = texelFetch(CsmMap0, ivec3(_18940, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 1u)
                                                    {
                                                        _19001 = texelFetch(CsmMap1, ivec3(_18940, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 2u)
                                                    {
                                                        _19001 = texelFetch(CsmMap2, ivec3(_18940, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19001 = texelFetch(CsmMap3, ivec3(_18940, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19018 = clamp(ivec2(_10857), ivec2(0), ivec2(_10846));
                                                float _19079;
                                                do
                                                {
                                                    if (_10237 == 0u)
                                                    {
                                                        _19079 = texelFetch(CsmMap0, ivec3(_19018, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 1u)
                                                    {
                                                        _19079 = texelFetch(CsmMap1, ivec3(_19018, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 2u)
                                                    {
                                                        _19079 = texelFetch(CsmMap2, ivec3(_19018, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19079 = texelFetch(CsmMap3, ivec3(_19018, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19096 = clamp(ivec2(_10857) + ivec2(1, 0), ivec2(0), ivec2(_10846));
                                                float _19157;
                                                do
                                                {
                                                    if (_10237 == 0u)
                                                    {
                                                        _19157 = texelFetch(CsmMap0, ivec3(_19096, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 1u)
                                                    {
                                                        _19157 = texelFetch(CsmMap1, ivec3(_19096, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 2u)
                                                    {
                                                        _19157 = texelFetch(CsmMap2, ivec3(_19096, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19157 = texelFetch(CsmMap3, ivec3(_19096, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19183 = clamp(ivec2(_10857) + ivec2(-1, 1), ivec2(0), ivec2(_10846));
                                                float _19244;
                                                do
                                                {
                                                    if (_10237 == 0u)
                                                    {
                                                        _19244 = texelFetch(CsmMap0, ivec3(_19183, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 1u)
                                                    {
                                                        _19244 = texelFetch(CsmMap1, ivec3(_19183, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 2u)
                                                    {
                                                        _19244 = texelFetch(CsmMap2, ivec3(_19183, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19244 = texelFetch(CsmMap3, ivec3(_19183, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19261 = clamp(ivec2(_10857) + ivec2(0, 1), ivec2(0), ivec2(_10846));
                                                float _19322;
                                                do
                                                {
                                                    if (_10237 == 0u)
                                                    {
                                                        _19322 = texelFetch(CsmMap0, ivec3(_19261, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 1u)
                                                    {
                                                        _19322 = texelFetch(CsmMap1, ivec3(_19261, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 2u)
                                                    {
                                                        _19322 = texelFetch(CsmMap2, ivec3(_19261, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19322 = texelFetch(CsmMap3, ivec3(_19261, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19339 = clamp(ivec2(_10857) + ivec2(1), ivec2(0), ivec2(_10846));
                                                float _19400;
                                                do
                                                {
                                                    if (_10237 == 0u)
                                                    {
                                                        _19400 = texelFetch(CsmMap0, ivec3(_19339, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 1u)
                                                    {
                                                        _19400 = texelFetch(CsmMap1, ivec3(_19339, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10237 == 2u)
                                                    {
                                                        _19400 = texelFetch(CsmMap2, ivec3(_19339, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19400 = texelFetch(CsmMap3, ivec3(_19339, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _19404 = (((((((((_10760[0] * _10761[0]) * float(_10830 <= _14699)) + ((_10760[1] * _10761[0]) * float(_10830 <= _18837))) + ((_10760[2] * _10761[0]) * float(_10830 <= _18917))) + ((_10760[0] * _10761[1]) * float(_10830 <= _19001))) + ((_10760[1] * _10761[1]) * float(_10830 <= _19079))) + ((_10760[2] * _10761[1]) * float(_10830 <= _19157))) + ((_10760[0] * _10761[2]) * float(_10830 <= _19244))) + ((_10760[1] * _10761[2]) * float(_10830 <= _19322))) + ((_10760[2] * _10761[2]) * float(_10830 <= _19400));
                                                _14694 = _19404;
                                            }
                                            else
                                            {
                                                float _14696;
                                                if (_786.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _10958 = floor(_10849);
                                                    vec2 _10768 = _10849 - _10958;
                                                    ivec2 _10980 = clamp(ivec2(_10958), ivec2(0), ivec2(_10846));
                                                    float _14688;
                                                    do
                                                    {
                                                        if (_10237 == 0u)
                                                        {
                                                            _14688 = texelFetch(CsmMap0, ivec3(_10980, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 1u)
                                                        {
                                                            _14688 = texelFetch(CsmMap1, ivec3(_10980, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 2u)
                                                        {
                                                            _14688 = texelFetch(CsmMap2, ivec3(_10980, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14688 = texelFetch(CsmMap3, ivec3(_10980, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _19420 = clamp(ivec2(_10958) + ivec2(1, 0), ivec2(0), ivec2(_10846));
                                                    float _19491;
                                                    do
                                                    {
                                                        if (_10237 == 0u)
                                                        {
                                                            _19491 = texelFetch(CsmMap0, ivec3(_19420, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 1u)
                                                        {
                                                            _19491 = texelFetch(CsmMap1, ivec3(_19420, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 2u)
                                                        {
                                                            _19491 = texelFetch(CsmMap2, ivec3(_19420, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _19491 = texelFetch(CsmMap3, ivec3(_19420, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _19512 = clamp(ivec2(_10958) + ivec2(0, 1), ivec2(0), ivec2(_10846));
                                                    float _19583;
                                                    do
                                                    {
                                                        if (_10237 == 0u)
                                                        {
                                                            _19583 = texelFetch(CsmMap0, ivec3(_19512, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 1u)
                                                        {
                                                            _19583 = texelFetch(CsmMap1, ivec3(_19512, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 2u)
                                                        {
                                                            _19583 = texelFetch(CsmMap2, ivec3(_19512, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _19583 = texelFetch(CsmMap3, ivec3(_19512, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _19598 = clamp(ivec2(_10958) + ivec2(1), ivec2(0), ivec2(_10846));
                                                    float _19669;
                                                    do
                                                    {
                                                        if (_10237 == 0u)
                                                        {
                                                            _19669 = texelFetch(CsmMap0, ivec3(_19598, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 1u)
                                                        {
                                                            _19669 = texelFetch(CsmMap1, ivec3(_19598, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 2u)
                                                        {
                                                            _19669 = texelFetch(CsmMap2, ivec3(_19598, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _19669 = texelFetch(CsmMap3, ivec3(_19598, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _14696 = (((((1.0 - _10768.x) * (1.0 - _10768.y)) * float(_10830 <= _14688)) + ((_10768.x * (1.0 - _10768.y)) * float(_10830 <= _19491))) + (((1.0 - _10768.x) * _10768.y) * float(_10830 <= _19583))) + ((_10768.x * _10768.y) * float(_10830 <= _19669));
                                                }
                                                else
                                                {
                                                    ivec2 _11022 = clamp(ivec2(floor(_10843)), ivec2(0), ivec2(_10846));
                                                    float _14684;
                                                    do
                                                    {
                                                        if (_10237 == 0u)
                                                        {
                                                            _14684 = texelFetch(CsmMap0, ivec3(_11022, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 1u)
                                                        {
                                                            _14684 = texelFetch(CsmMap1, ivec3(_11022, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10237 == 2u)
                                                        {
                                                            _14684 = texelFetch(CsmMap2, ivec3(_11022, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14684 = texelFetch(CsmMap3, ivec3(_11022, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _14696 = float(_10830 <= _14684);
                                                }
                                                _14694 = _14696;
                                            }
                                            _14703 = _14694;
                                            break;
                                        } while(false);
                                        _14704 = mix(_14673, _14703, clamp((i_viewDepth - (_786.Csm.cascades[_14653].splitFar - _10209)) / _10209, 0.0, 1.0));
                                    }
                                    else
                                    {
                                        _14704 = _14673;
                                    }
                                    _14705 = _14704;
                                    break;
                                } while(false);
                                _14706 = _14705;
                                break;
                            } while(false);
                            vec3 _5250 = -_1692.SunLight.direction;
                            vec3 _5257 = (_1692.SunLight.color * _1692.SunLight.intensity) * ((_4831 > 0.5) ? _14706 : 1.0);
                            vec3 _14755;
                            if (_5211 > 0.001000000047497451305389404296875)
                            {
                                vec3 _11314 = (_14426 * _5217) - _1692.SunLight.direction;
                                float _11317 = dot(_11314, _11314);
                                vec3 _11323 = _11314 * inversesqrt(_11317);
                                bvec3 _11325 = bvec3(_11317 > 9.9999999392252902907785028219223e-09);
                                _14755 = ((((_5257 * _14428) * _5208) * pow(clamp(dot(_4938, -vec3(_11325.x ? _11323.x : _5250.x, _11325.y ? _11323.y : _5250.y, _11325.z ? _11323.z : _5250.z)), 0.0, 1.0), max(_5220, 0.5))) * max(_5211, 0.0)) * exp(-max(_5214, 0.0));
                            }
                            else
                            {
                                _14755 = vec3(0.0);
                            }
                            float _11281 = dot(_14426, _5250);
                            _14783 = _14755 + ((((_5257 * _14428) * _5208) * ((max(0.0, (_11281 + _5225) / (1.0 + _5225)) - max(0.0, _11281)) * 0.3183098733425140380859375)) * 0.5);
                        }
                        else
                        {
                            _14783 = vec3(0.0);
                        }
                        uvec3 _11354 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1743.ClusterGridData.tileSizePx)), uvec2(_1743.ClusterGridData.gridX - 1u, _1743.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1743.ClusterGridData.zNear)) * _1743.ClusterGridData.sliceScale) + _1743.ClusterGridData.sliceBias), 0.0, float(_1743.ClusterGridData.gridZ - 1u))));
                        uint _11420 = (_11354.x + (_11354.y * _1743.ClusterGridData.gridX)) + ((_11354.z * _1743.ClusterGridData.gridX) * _1743.ClusterGridData.gridY);
                        vec3 _14782;
                        _14782 = _14783;
                        mat4 _14003[6];
                        mat4 _14013[6];
                        mat4 _14023[6];
                        mat4 _14033[6];
                        vec3 _15784;
                        float _15880;
                        float _15964;
                        float _14832;
                        float _14988;
                        for (uint _14781 = 0u; _14781 < LightGrid_1._data[_11420].count; _14988 = _15964, _14832 = _15880, _14782 = _15784, _14781++)
                        {
                            uint _5326 = LightGrid_1._data[_11420].offset + _14781;
                            if (LightIndexList_1._data[_5326] < _1743.ClusterGridData.numPointLights)
                            {
                                vec3 _5356 = PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].position - i_worldPos;
                                float _5358 = length(_5356);
                                vec3 _5363 = _5356 / vec3(max(_5358, 9.9999997473787516355514526367188e-05));
                                float _11428 = _5358 / PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].radius;
                                float _11431 = _11428 * _11428;
                                float _11436 = clamp(1.0 - (_11431 * _11431), 0.0, 1.0);
                                float _11444 = (_11436 * _11436) / max(_5358 * _5358, 9.9999997473787516355514526367188e-05);
                                vec3 _15785;
                                float _15965;
                                if (_11444 > 0.0)
                                {
                                    float _15062;
                                    float _15967;
                                    do
                                    {
                                        if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex < _1297.pointShadowCount)
                                        {
                                            float _15061;
                                            do
                                            {
                                                if (_4831 < 0.5)
                                                {
                                                    _15061 = 1.0;
                                                    break;
                                                }
                                                vec4 _14031 = _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].posType;
                                                vec4 _14032 = _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].params;
                                                _14033[0] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].vp[0u]);
                                                _14033[1] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].vp[1u]);
                                                _14033[2] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].vp[2u]);
                                                _14033[3] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].vp[3u]);
                                                _14033[4] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].vp[4u]);
                                                _14033[5] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].vp[5u]);
                                                float _11544 = length(i_worldPos - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].posType.xyz);
                                                float _11554 = dot(_14426, i_worldPos - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].posType.xyz) / max(_11544, 9.9999997473787516355514526367188e-05);
                                                vec3 _11572 = i_worldPos + (_14426 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11544) / _14032.z) * sqrt(clamp(1.0 - (_11554 * _11554), 0.0, 1.0)))));
                                                vec3 _11577 = _11572 - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex].posType.xyz;
                                                vec3 _11488 = _11577;
                                                uint _15050;
                                                if (_14031.w < 0.5)
                                                {
                                                    vec3 _11490 = abs(_11577);
                                                    uint _15051;
                                                    if ((_11490.x >= _11490.y) && (_11490.x >= _11490.z))
                                                    {
                                                        _15051 = (_11488.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _15052;
                                                        if (_11490.y >= _11490.z)
                                                        {
                                                            _15052 = (_11488.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _15052 = (_11488.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _15051 = _15052;
                                                    }
                                                    _15050 = _15051;
                                                }
                                                else
                                                {
                                                    _15050 = 0u;
                                                }
                                                if (_15050 >= uint(_14032.y))
                                                {
                                                    _15061 = 1.0;
                                                    break;
                                                }
                                                vec4 _11491 = vec4(_11572, 1.0) * _14033[_15050];
                                                if (_11491.w <= _14032.x)
                                                {
                                                    _15061 = 1.0;
                                                    break;
                                                }
                                                float _11646 = _11491.x / _11491.w;
                                                float _11651 = _11491.y / _11491.w;
                                                if ((_14031.w >= 0.5) && ((abs(_11646) > 1.0) || (abs(_11651) > 1.0)))
                                                {
                                                    _15061 = 1.0;
                                                    break;
                                                }
                                                int _11671 = int(_14032.z);
                                                int _11683 = clamp(int(roundEven((((clamp(_11646, -1.0, 1.0) * 0.5) + 0.5) * float(_11671)) - 0.5)), 0, _11671 - 1);
                                                int _11695 = clamp(int(roundEven(((0.5 - (clamp(_11651, -1.0, 1.0) * 0.5)) * float(_11671)) - 0.5)), 0, _11671 - 1);
                                                int _11699 = int(_15050) * _11671;
                                                int _11703 = (_11699 + _11671) - 1;
                                                float _11708 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11491.w);
                                                int _11730 = clamp(_11683 + (-1), 0, _11671 - 1);
                                                int _11742 = clamp(clamp(_11695 + (-1), 0, _11671 - 1) + _11699, _11699, _11703);
                                                float _15057;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 0u)
                                                    {
                                                        _15057 = texelFetch(PointShadowMap0, ivec3(_11730, _11742, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 1u)
                                                    {
                                                        _15057 = texelFetch(PointShadowMap1, ivec3(_11730, _11742, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 2u)
                                                    {
                                                        _15057 = texelFetch(PointShadowMap2, ivec3(_11730, _11742, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15057 = texelFetch(PointShadowMap3, ivec3(_11730, _11742, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18116 = clamp(_11683, 0, _11671 - 1);
                                                int _18121 = clamp(clamp(_11695 + (-1), 0, _11671 - 1) + _11699, _11699, _11703);
                                                float _18178;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 0u)
                                                    {
                                                        _18178 = texelFetch(PointShadowMap0, ivec3(_18116, _18121, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 1u)
                                                    {
                                                        _18178 = texelFetch(PointShadowMap1, ivec3(_18116, _18121, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 2u)
                                                    {
                                                        _18178 = texelFetch(PointShadowMap2, ivec3(_18116, _18121, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18178 = texelFetch(PointShadowMap3, ivec3(_18116, _18121, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18197 = clamp(_11683 + 1, 0, _11671 - 1);
                                                int _18202 = clamp(clamp(_11695 + (-1), 0, _11671 - 1) + _11699, _11699, _11703);
                                                float _18259;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 0u)
                                                    {
                                                        _18259 = texelFetch(PointShadowMap0, ivec3(_18197, _18202, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 1u)
                                                    {
                                                        _18259 = texelFetch(PointShadowMap1, ivec3(_18197, _18202, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 2u)
                                                    {
                                                        _18259 = texelFetch(PointShadowMap2, ivec3(_18197, _18202, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18259 = texelFetch(PointShadowMap3, ivec3(_18197, _18202, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18284 = clamp(_11683 + (-1), 0, _11671 - 1);
                                                int _18289 = clamp(clamp(_11695, 0, _11671 - 1) + _11699, _11699, _11703);
                                                float _18346;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 0u)
                                                    {
                                                        _18346 = texelFetch(PointShadowMap0, ivec3(_18284, _18289, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 1u)
                                                    {
                                                        _18346 = texelFetch(PointShadowMap1, ivec3(_18284, _18289, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 2u)
                                                    {
                                                        _18346 = texelFetch(PointShadowMap2, ivec3(_18284, _18289, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18346 = texelFetch(PointShadowMap3, ivec3(_18284, _18289, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18363 = clamp(_11683, 0, _11671 - 1);
                                                int _18368 = clamp(clamp(_11695, 0, _11671 - 1) + _11699, _11699, _11703);
                                                float _18425;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 0u)
                                                    {
                                                        _18425 = texelFetch(PointShadowMap0, ivec3(_18363, _18368, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 1u)
                                                    {
                                                        _18425 = texelFetch(PointShadowMap1, ivec3(_18363, _18368, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 2u)
                                                    {
                                                        _18425 = texelFetch(PointShadowMap2, ivec3(_18363, _18368, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18425 = texelFetch(PointShadowMap3, ivec3(_18363, _18368, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18442 = clamp(_11683 + 1, 0, _11671 - 1);
                                                int _18447 = clamp(clamp(_11695, 0, _11671 - 1) + _11699, _11699, _11703);
                                                float _18504;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 0u)
                                                    {
                                                        _18504 = texelFetch(PointShadowMap0, ivec3(_18442, _18447, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 1u)
                                                    {
                                                        _18504 = texelFetch(PointShadowMap1, ivec3(_18442, _18447, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 2u)
                                                    {
                                                        _18504 = texelFetch(PointShadowMap2, ivec3(_18442, _18447, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18504 = texelFetch(PointShadowMap3, ivec3(_18442, _18447, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18532 = clamp(_11683 + (-1), 0, _11671 - 1);
                                                int _18537 = clamp(clamp(_11695 + 1, 0, _11671 - 1) + _11699, _11699, _11703);
                                                float _18594;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 0u)
                                                    {
                                                        _18594 = texelFetch(PointShadowMap0, ivec3(_18532, _18537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 1u)
                                                    {
                                                        _18594 = texelFetch(PointShadowMap1, ivec3(_18532, _18537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 2u)
                                                    {
                                                        _18594 = texelFetch(PointShadowMap2, ivec3(_18532, _18537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18594 = texelFetch(PointShadowMap3, ivec3(_18532, _18537, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18611 = clamp(_11683, 0, _11671 - 1);
                                                int _18616 = clamp(clamp(_11695 + 1, 0, _11671 - 1) + _11699, _11699, _11703);
                                                float _18673;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 0u)
                                                    {
                                                        _18673 = texelFetch(PointShadowMap0, ivec3(_18611, _18616, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 1u)
                                                    {
                                                        _18673 = texelFetch(PointShadowMap1, ivec3(_18611, _18616, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 2u)
                                                    {
                                                        _18673 = texelFetch(PointShadowMap2, ivec3(_18611, _18616, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18673 = texelFetch(PointShadowMap3, ivec3(_18611, _18616, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18690 = clamp(_11683 + 1, 0, _11671 - 1);
                                                int _18695 = clamp(clamp(_11695 + 1, 0, _11671 - 1) + _11699, _11699, _11703);
                                                float _18752;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 0u)
                                                    {
                                                        _18752 = texelFetch(PointShadowMap0, ivec3(_18690, _18695, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 1u)
                                                    {
                                                        _18752 = texelFetch(PointShadowMap1, ivec3(_18690, _18695, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 2u)
                                                    {
                                                        _18752 = texelFetch(PointShadowMap2, ivec3(_18690, _18695, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18752 = texelFetch(PointShadowMap3, ivec3(_18690, _18695, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _15061 = ((((((((float(_15057 >= (_11491.w - _11708)) + ((_18178 >= (_11491.w - _11708)) ? 2.0 : 0.0)) + float(_18259 >= (_11491.w - _11708))) + ((_18346 >= (_11491.w - _11708)) ? 2.0 : 0.0)) + ((_18425 >= (_11491.w - _11708)) ? 4.0 : 0.0)) + ((_18504 >= (_11491.w - _11708)) ? 2.0 : 0.0)) + float(_18594 >= (_11491.w - _11708))) + ((_18673 >= (_11491.w - _11708)) ? 2.0 : 0.0)) + float(_18752 >= (_11491.w - _11708))) * 0.0625;
                                                break;
                                            } while(false);
                                            _15967 = _14988;
                                            _15062 = _15061;
                                            break;
                                        }
                                        if (PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].shadowIndex == 4294967295u)
                                        {
                                            float _14985;
                                            do
                                            {
                                                uint _14970;
                                                _14970 = 0u;
                                                bool _14983;
                                                float _14986;
                                                SPIRV_CROSS_LOOP
                                                for (;;)
                                                {
                                                    if (_14970 < _1297.pointShadowCount)
                                                    {
                                                        if (uint(_1297.PointShadows[_14970].posType.w) != 0u)
                                                        {
                                                            uint _11888 = _14970 + uint(1);
                                                            _14970 = _11888;
                                                            continue;
                                                        }
                                                        vec3 _11874 = _1297.PointShadows[_14970].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].position;
                                                        if (dot(_11874, _11874) > 9.9999999392252902907785028219223e-09)
                                                        {
                                                            uint _11888 = _14970 + uint(1);
                                                            _14970 = _11888;
                                                            continue;
                                                        }
                                                        float _14982;
                                                        do
                                                        {
                                                            if (_4831 < 0.5)
                                                            {
                                                                _14982 = 1.0;
                                                                break;
                                                            }
                                                            vec4 _14021 = _1297.PointShadows[_14970].posType;
                                                            vec4 _14022 = _1297.PointShadows[_14970].params;
                                                            _14023[0] = spvWorkaroundRowMajor(_1297.PointShadows[_14970].vp[0u]);
                                                            _14023[1] = spvWorkaroundRowMajor(_1297.PointShadows[_14970].vp[1u]);
                                                            _14023[2] = spvWorkaroundRowMajor(_1297.PointShadows[_14970].vp[2u]);
                                                            _14023[3] = spvWorkaroundRowMajor(_1297.PointShadows[_14970].vp[3u]);
                                                            _14023[4] = spvWorkaroundRowMajor(_1297.PointShadows[_14970].vp[4u]);
                                                            _14023[5] = spvWorkaroundRowMajor(_1297.PointShadows[_14970].vp[5u]);
                                                            float _11956 = length(i_worldPos - _1297.PointShadows[_14970].posType.xyz);
                                                            float _11966 = dot(_14426, i_worldPos - _1297.PointShadows[_14970].posType.xyz) / max(_11956, 9.9999997473787516355514526367188e-05);
                                                            vec3 _11984 = i_worldPos + (_14426 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11956) / _14022.z) * sqrt(clamp(1.0 - (_11966 * _11966), 0.0, 1.0)))));
                                                            vec3 _11989 = _11984 - _1297.PointShadows[_14970].posType.xyz;
                                                            vec3 _11900 = _11989;
                                                            uint _14971;
                                                            if (_14021.w < 0.5)
                                                            {
                                                                vec3 _11902 = abs(_11989);
                                                                uint _14972;
                                                                if ((_11902.x >= _11902.y) && (_11902.x >= _11902.z))
                                                                {
                                                                    _14972 = (_11900.x > 0.0) ? 0u : 1u;
                                                                }
                                                                else
                                                                {
                                                                    uint _14973;
                                                                    if (_11902.y >= _11902.z)
                                                                    {
                                                                        _14973 = (_11900.y > 0.0) ? 2u : 3u;
                                                                    }
                                                                    else
                                                                    {
                                                                        _14973 = (_11900.z > 0.0) ? 4u : 5u;
                                                                    }
                                                                    _14972 = _14973;
                                                                }
                                                                _14971 = _14972;
                                                            }
                                                            else
                                                            {
                                                                _14971 = 0u;
                                                            }
                                                            if (_14971 >= uint(_14022.y))
                                                            {
                                                                _14982 = 1.0;
                                                                break;
                                                            }
                                                            vec4 _11903 = vec4(_11984, 1.0) * _14023[_14971];
                                                            if (_11903.w <= _14022.x)
                                                            {
                                                                _14982 = 1.0;
                                                                break;
                                                            }
                                                            float _12058 = _11903.x / _11903.w;
                                                            float _12063 = _11903.y / _11903.w;
                                                            if ((_14021.w >= 0.5) && ((abs(_12058) > 1.0) || (abs(_12063) > 1.0)))
                                                            {
                                                                _14982 = 1.0;
                                                                break;
                                                            }
                                                            int _12083 = int(_14022.z);
                                                            int _12095 = clamp(int(roundEven((((clamp(_12058, -1.0, 1.0) * 0.5) + 0.5) * float(_12083)) - 0.5)), 0, _12083 - 1);
                                                            int _12107 = clamp(int(roundEven(((0.5 - (clamp(_12063, -1.0, 1.0) * 0.5)) * float(_12083)) - 0.5)), 0, _12083 - 1);
                                                            int _12111 = int(_14971) * _12083;
                                                            int _12115 = (_12111 + _12083) - 1;
                                                            float _12120 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11903.w);
                                                            int _12142 = clamp(_12095 + (-1), 0, _12083 - 1);
                                                            int _12154 = clamp(clamp(_12107 + (-1), 0, _12083 - 1) + _12111, _12111, _12115);
                                                            float _14978;
                                                            do
                                                            {
                                                                if (_14970 == 0u)
                                                                {
                                                                    _14978 = texelFetch(PointShadowMap0, ivec3(_12142, _12154, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 1u)
                                                                {
                                                                    _14978 = texelFetch(PointShadowMap1, ivec3(_12142, _12154, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 2u)
                                                                {
                                                                    _14978 = texelFetch(PointShadowMap2, ivec3(_12142, _12154, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _14978 = texelFetch(PointShadowMap3, ivec3(_12142, _12154, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17458 = clamp(_12095, 0, _12083 - 1);
                                                            int _17463 = clamp(clamp(_12107 + (-1), 0, _12083 - 1) + _12111, _12111, _12115);
                                                            float _17520;
                                                            do
                                                            {
                                                                if (_14970 == 0u)
                                                                {
                                                                    _17520 = texelFetch(PointShadowMap0, ivec3(_17458, _17463, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 1u)
                                                                {
                                                                    _17520 = texelFetch(PointShadowMap1, ivec3(_17458, _17463, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 2u)
                                                                {
                                                                    _17520 = texelFetch(PointShadowMap2, ivec3(_17458, _17463, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17520 = texelFetch(PointShadowMap3, ivec3(_17458, _17463, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17539 = clamp(_12095 + 1, 0, _12083 - 1);
                                                            int _17544 = clamp(clamp(_12107 + (-1), 0, _12083 - 1) + _12111, _12111, _12115);
                                                            float _17601;
                                                            do
                                                            {
                                                                if (_14970 == 0u)
                                                                {
                                                                    _17601 = texelFetch(PointShadowMap0, ivec3(_17539, _17544, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 1u)
                                                                {
                                                                    _17601 = texelFetch(PointShadowMap1, ivec3(_17539, _17544, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 2u)
                                                                {
                                                                    _17601 = texelFetch(PointShadowMap2, ivec3(_17539, _17544, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17601 = texelFetch(PointShadowMap3, ivec3(_17539, _17544, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17626 = clamp(_12095 + (-1), 0, _12083 - 1);
                                                            int _17631 = clamp(clamp(_12107, 0, _12083 - 1) + _12111, _12111, _12115);
                                                            float _17688;
                                                            do
                                                            {
                                                                if (_14970 == 0u)
                                                                {
                                                                    _17688 = texelFetch(PointShadowMap0, ivec3(_17626, _17631, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 1u)
                                                                {
                                                                    _17688 = texelFetch(PointShadowMap1, ivec3(_17626, _17631, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 2u)
                                                                {
                                                                    _17688 = texelFetch(PointShadowMap2, ivec3(_17626, _17631, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17688 = texelFetch(PointShadowMap3, ivec3(_17626, _17631, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17705 = clamp(_12095, 0, _12083 - 1);
                                                            int _17710 = clamp(clamp(_12107, 0, _12083 - 1) + _12111, _12111, _12115);
                                                            float _17767;
                                                            do
                                                            {
                                                                if (_14970 == 0u)
                                                                {
                                                                    _17767 = texelFetch(PointShadowMap0, ivec3(_17705, _17710, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 1u)
                                                                {
                                                                    _17767 = texelFetch(PointShadowMap1, ivec3(_17705, _17710, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 2u)
                                                                {
                                                                    _17767 = texelFetch(PointShadowMap2, ivec3(_17705, _17710, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17767 = texelFetch(PointShadowMap3, ivec3(_17705, _17710, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17784 = clamp(_12095 + 1, 0, _12083 - 1);
                                                            int _17789 = clamp(clamp(_12107, 0, _12083 - 1) + _12111, _12111, _12115);
                                                            float _17846;
                                                            do
                                                            {
                                                                if (_14970 == 0u)
                                                                {
                                                                    _17846 = texelFetch(PointShadowMap0, ivec3(_17784, _17789, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 1u)
                                                                {
                                                                    _17846 = texelFetch(PointShadowMap1, ivec3(_17784, _17789, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 2u)
                                                                {
                                                                    _17846 = texelFetch(PointShadowMap2, ivec3(_17784, _17789, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17846 = texelFetch(PointShadowMap3, ivec3(_17784, _17789, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17874 = clamp(_12095 + (-1), 0, _12083 - 1);
                                                            int _17879 = clamp(clamp(_12107 + 1, 0, _12083 - 1) + _12111, _12111, _12115);
                                                            float _17936;
                                                            do
                                                            {
                                                                if (_14970 == 0u)
                                                                {
                                                                    _17936 = texelFetch(PointShadowMap0, ivec3(_17874, _17879, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 1u)
                                                                {
                                                                    _17936 = texelFetch(PointShadowMap1, ivec3(_17874, _17879, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 2u)
                                                                {
                                                                    _17936 = texelFetch(PointShadowMap2, ivec3(_17874, _17879, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17936 = texelFetch(PointShadowMap3, ivec3(_17874, _17879, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17953 = clamp(_12095, 0, _12083 - 1);
                                                            int _17958 = clamp(clamp(_12107 + 1, 0, _12083 - 1) + _12111, _12111, _12115);
                                                            float _18015;
                                                            do
                                                            {
                                                                if (_14970 == 0u)
                                                                {
                                                                    _18015 = texelFetch(PointShadowMap0, ivec3(_17953, _17958, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 1u)
                                                                {
                                                                    _18015 = texelFetch(PointShadowMap1, ivec3(_17953, _17958, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 2u)
                                                                {
                                                                    _18015 = texelFetch(PointShadowMap2, ivec3(_17953, _17958, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _18015 = texelFetch(PointShadowMap3, ivec3(_17953, _17958, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _18032 = clamp(_12095 + 1, 0, _12083 - 1);
                                                            int _18037 = clamp(clamp(_12107 + 1, 0, _12083 - 1) + _12111, _12111, _12115);
                                                            float _18094;
                                                            do
                                                            {
                                                                if (_14970 == 0u)
                                                                {
                                                                    _18094 = texelFetch(PointShadowMap0, ivec3(_18032, _18037, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 1u)
                                                                {
                                                                    _18094 = texelFetch(PointShadowMap1, ivec3(_18032, _18037, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14970 == 2u)
                                                                {
                                                                    _18094 = texelFetch(PointShadowMap2, ivec3(_18032, _18037, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _18094 = texelFetch(PointShadowMap3, ivec3(_18032, _18037, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            _14982 = ((((((((float(_14978 >= (_11903.w - _12120)) + ((_17520 >= (_11903.w - _12120)) ? 2.0 : 0.0)) + float(_17601 >= (_11903.w - _12120))) + ((_17688 >= (_11903.w - _12120)) ? 2.0 : 0.0)) + ((_17767 >= (_11903.w - _12120)) ? 4.0 : 0.0)) + ((_17846 >= (_11903.w - _12120)) ? 2.0 : 0.0)) + float(_17936 >= (_11903.w - _12120))) + ((_18015 >= (_11903.w - _12120)) ? 2.0 : 0.0)) + float(_18094 >= (_11903.w - _12120))) * 0.0625;
                                                            break;
                                                        } while(false);
                                                        _14986 = _14982;
                                                        _14983 = true;
                                                        break;
                                                    }
                                                    else
                                                    {
                                                        _14986 = _14988;
                                                        _14983 = false;
                                                        break;
                                                    }
                                                }
                                                if (_14983)
                                                {
                                                    _14985 = _14986;
                                                    break;
                                                }
                                                _14985 = 1.0;
                                                break;
                                            } while(false);
                                            _15967 = _14985;
                                            _15062 = _14985;
                                            break;
                                        }
                                        _15967 = _14988;
                                        _15062 = 1.0;
                                        break;
                                    } while(false);
                                    vec3 _5394 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5326]].intensity) * _11444) * (((_5211 > 0.001000000047497451305389404296875) && (_4831 > 0.5)) ? _15062 : 1.0);
                                    vec3 _15101;
                                    if (_5211 > 0.001000000047497451305389404296875)
                                    {
                                        vec3 _12322 = _5363 + (_14426 * _5217);
                                        float _12325 = dot(_12322, _12322);
                                        vec3 _12331 = _12322 * inversesqrt(_12325);
                                        bvec3 _12333 = bvec3(_12325 > 9.9999999392252902907785028219223e-09);
                                        _15101 = ((((_5394 * _14428) * _5208) * pow(clamp(dot(_4938, -vec3(_12333.x ? _12331.x : _5363.x, _12333.y ? _12331.y : _5363.y, _12333.z ? _12331.z : _5363.z)), 0.0, 1.0), max(_5220, 0.5))) * max(_5211, 0.0)) * exp(-max(_5214, 0.0));
                                    }
                                    else
                                    {
                                        _15101 = vec3(0.0);
                                    }
                                    float _12289 = dot(_14426, _5363);
                                    _15965 = _15967;
                                    _15785 = _14782 + (_15101 + ((((_5394 * _14428) * _5208) * ((max(0.0, (_12289 + _5225) / (1.0 + _5225)) - max(0.0, _12289)) * 0.3183098733425140380859375)) * 0.5));
                                }
                                else
                                {
                                    _15965 = _14988;
                                    _15785 = _14782;
                                }
                                _15964 = _15965;
                                _15880 = _14832;
                                _15784 = _15785;
                            }
                            else
                            {
                                uint _5413 = LightIndexList_1._data[_5326] - _1743.ClusterGridData.numPointLights;
                                vec3 _5440 = SpotLightsBuffer_1._data[_5413].position - i_worldPos;
                                float _5442 = length(_5440);
                                vec3 _5447 = _5440 / vec3(max(_5442, 9.9999997473787516355514526367188e-05));
                                float _12365 = _5442 / SpotLightsBuffer_1._data[_5413].radius;
                                float _12368 = _12365 * _12365;
                                float _12373 = clamp(1.0 - (_12368 * _12368), 0.0, 1.0);
                                float _12390 = clamp((dot(-_5447, SpotLightsBuffer_1._data[_5413].direction) * SpotLightsBuffer_1._data[_5413].spotScale) + SpotLightsBuffer_1._data[_5413].spotOffset, 0.0, 1.0);
                                float _5463 = ((_12373 * _12373) / max(_5442 * _5442, 9.9999997473787516355514526367188e-05)) * (_12390 * _12390);
                                vec3 _15786;
                                float _15902;
                                if (_5463 > 0.0)
                                {
                                    float _14907;
                                    float _15904;
                                    do
                                    {
                                        if (SpotLightsBuffer_1._data[_5413].shadowIndex < _1297.pointShadowCount)
                                        {
                                            float _14906;
                                            do
                                            {
                                                if (_4831 < 0.5)
                                                {
                                                    _14906 = 1.0;
                                                    break;
                                                }
                                                vec4 _14011 = _1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].posType;
                                                vec4 _14012 = _1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].params;
                                                _14013[0] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].vp[0u]);
                                                _14013[1] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].vp[1u]);
                                                _14013[2] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].vp[2u]);
                                                _14013[3] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].vp[3u]);
                                                _14013[4] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].vp[4u]);
                                                _14013[5] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].vp[5u]);
                                                float _12493 = length(i_worldPos - _1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].posType.xyz);
                                                float _12503 = dot(_14426, i_worldPos - _1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].posType.xyz) / max(_12493, 9.9999997473787516355514526367188e-05);
                                                vec3 _12521 = i_worldPos + (_14426 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _12493) / _14012.z) * sqrt(clamp(1.0 - (_12503 * _12503), 0.0, 1.0)))));
                                                vec3 _12526 = _12521 - _1297.PointShadows[SpotLightsBuffer_1._data[_5413].shadowIndex].posType.xyz;
                                                vec3 _12437 = _12526;
                                                uint _14895;
                                                if (_14011.w < 0.5)
                                                {
                                                    vec3 _12439 = abs(_12526);
                                                    uint _14896;
                                                    if ((_12439.x >= _12439.y) && (_12439.x >= _12439.z))
                                                    {
                                                        _14896 = (_12437.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _14897;
                                                        if (_12439.y >= _12439.z)
                                                        {
                                                            _14897 = (_12437.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _14897 = (_12437.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _14896 = _14897;
                                                    }
                                                    _14895 = _14896;
                                                }
                                                else
                                                {
                                                    _14895 = 0u;
                                                }
                                                if (_14895 >= uint(_14012.y))
                                                {
                                                    _14906 = 1.0;
                                                    break;
                                                }
                                                vec4 _12440 = vec4(_12521, 1.0) * _14013[_14895];
                                                if (_12440.w <= _14012.x)
                                                {
                                                    _14906 = 1.0;
                                                    break;
                                                }
                                                float _12595 = _12440.x / _12440.w;
                                                float _12600 = _12440.y / _12440.w;
                                                if ((_14011.w >= 0.5) && ((abs(_12595) > 1.0) || (abs(_12600) > 1.0)))
                                                {
                                                    _14906 = 1.0;
                                                    break;
                                                }
                                                int _12620 = int(_14012.z);
                                                int _12632 = clamp(int(roundEven((((clamp(_12595, -1.0, 1.0) * 0.5) + 0.5) * float(_12620)) - 0.5)), 0, _12620 - 1);
                                                int _12644 = clamp(int(roundEven(((0.5 - (clamp(_12600, -1.0, 1.0) * 0.5)) * float(_12620)) - 0.5)), 0, _12620 - 1);
                                                int _12648 = int(_14895) * _12620;
                                                int _12652 = (_12648 + _12620) - 1;
                                                float _12657 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _12440.w);
                                                int _12679 = clamp(_12632 + (-1), 0, _12620 - 1);
                                                int _12691 = clamp(clamp(_12644 + (-1), 0, _12620 - 1) + _12648, _12648, _12652);
                                                float _14902;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 0u)
                                                    {
                                                        _14902 = texelFetch(PointShadowMap0, ivec3(_12679, _12691, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 1u)
                                                    {
                                                        _14902 = texelFetch(PointShadowMap1, ivec3(_12679, _12691, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 2u)
                                                    {
                                                        _14902 = texelFetch(PointShadowMap2, ivec3(_12679, _12691, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14902 = texelFetch(PointShadowMap3, ivec3(_12679, _12691, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _16800 = clamp(_12632, 0, _12620 - 1);
                                                int _16805 = clamp(clamp(_12644 + (-1), 0, _12620 - 1) + _12648, _12648, _12652);
                                                float _16862;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 0u)
                                                    {
                                                        _16862 = texelFetch(PointShadowMap0, ivec3(_16800, _16805, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 1u)
                                                    {
                                                        _16862 = texelFetch(PointShadowMap1, ivec3(_16800, _16805, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 2u)
                                                    {
                                                        _16862 = texelFetch(PointShadowMap2, ivec3(_16800, _16805, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16862 = texelFetch(PointShadowMap3, ivec3(_16800, _16805, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _16881 = clamp(_12632 + 1, 0, _12620 - 1);
                                                int _16886 = clamp(clamp(_12644 + (-1), 0, _12620 - 1) + _12648, _12648, _12652);
                                                float _16943;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 0u)
                                                    {
                                                        _16943 = texelFetch(PointShadowMap0, ivec3(_16881, _16886, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 1u)
                                                    {
                                                        _16943 = texelFetch(PointShadowMap1, ivec3(_16881, _16886, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 2u)
                                                    {
                                                        _16943 = texelFetch(PointShadowMap2, ivec3(_16881, _16886, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16943 = texelFetch(PointShadowMap3, ivec3(_16881, _16886, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _16968 = clamp(_12632 + (-1), 0, _12620 - 1);
                                                int _16973 = clamp(clamp(_12644, 0, _12620 - 1) + _12648, _12648, _12652);
                                                float _17030;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 0u)
                                                    {
                                                        _17030 = texelFetch(PointShadowMap0, ivec3(_16968, _16973, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 1u)
                                                    {
                                                        _17030 = texelFetch(PointShadowMap1, ivec3(_16968, _16973, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 2u)
                                                    {
                                                        _17030 = texelFetch(PointShadowMap2, ivec3(_16968, _16973, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17030 = texelFetch(PointShadowMap3, ivec3(_16968, _16973, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17047 = clamp(_12632, 0, _12620 - 1);
                                                int _17052 = clamp(clamp(_12644, 0, _12620 - 1) + _12648, _12648, _12652);
                                                float _17109;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 0u)
                                                    {
                                                        _17109 = texelFetch(PointShadowMap0, ivec3(_17047, _17052, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 1u)
                                                    {
                                                        _17109 = texelFetch(PointShadowMap1, ivec3(_17047, _17052, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 2u)
                                                    {
                                                        _17109 = texelFetch(PointShadowMap2, ivec3(_17047, _17052, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17109 = texelFetch(PointShadowMap3, ivec3(_17047, _17052, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17126 = clamp(_12632 + 1, 0, _12620 - 1);
                                                int _17131 = clamp(clamp(_12644, 0, _12620 - 1) + _12648, _12648, _12652);
                                                float _17188;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 0u)
                                                    {
                                                        _17188 = texelFetch(PointShadowMap0, ivec3(_17126, _17131, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 1u)
                                                    {
                                                        _17188 = texelFetch(PointShadowMap1, ivec3(_17126, _17131, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 2u)
                                                    {
                                                        _17188 = texelFetch(PointShadowMap2, ivec3(_17126, _17131, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17188 = texelFetch(PointShadowMap3, ivec3(_17126, _17131, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17216 = clamp(_12632 + (-1), 0, _12620 - 1);
                                                int _17221 = clamp(clamp(_12644 + 1, 0, _12620 - 1) + _12648, _12648, _12652);
                                                float _17278;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 0u)
                                                    {
                                                        _17278 = texelFetch(PointShadowMap0, ivec3(_17216, _17221, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 1u)
                                                    {
                                                        _17278 = texelFetch(PointShadowMap1, ivec3(_17216, _17221, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 2u)
                                                    {
                                                        _17278 = texelFetch(PointShadowMap2, ivec3(_17216, _17221, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17278 = texelFetch(PointShadowMap3, ivec3(_17216, _17221, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17295 = clamp(_12632, 0, _12620 - 1);
                                                int _17300 = clamp(clamp(_12644 + 1, 0, _12620 - 1) + _12648, _12648, _12652);
                                                float _17357;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 0u)
                                                    {
                                                        _17357 = texelFetch(PointShadowMap0, ivec3(_17295, _17300, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 1u)
                                                    {
                                                        _17357 = texelFetch(PointShadowMap1, ivec3(_17295, _17300, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 2u)
                                                    {
                                                        _17357 = texelFetch(PointShadowMap2, ivec3(_17295, _17300, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17357 = texelFetch(PointShadowMap3, ivec3(_17295, _17300, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17374 = clamp(_12632 + 1, 0, _12620 - 1);
                                                int _17379 = clamp(clamp(_12644 + 1, 0, _12620 - 1) + _12648, _12648, _12652);
                                                float _17436;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 0u)
                                                    {
                                                        _17436 = texelFetch(PointShadowMap0, ivec3(_17374, _17379, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 1u)
                                                    {
                                                        _17436 = texelFetch(PointShadowMap1, ivec3(_17374, _17379, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5413].shadowIndex == 2u)
                                                    {
                                                        _17436 = texelFetch(PointShadowMap2, ivec3(_17374, _17379, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17436 = texelFetch(PointShadowMap3, ivec3(_17374, _17379, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _14906 = ((((((((float(_14902 >= (_12440.w - _12657)) + ((_16862 >= (_12440.w - _12657)) ? 2.0 : 0.0)) + float(_16943 >= (_12440.w - _12657))) + ((_17030 >= (_12440.w - _12657)) ? 2.0 : 0.0)) + ((_17109 >= (_12440.w - _12657)) ? 4.0 : 0.0)) + ((_17188 >= (_12440.w - _12657)) ? 2.0 : 0.0)) + float(_17278 >= (_12440.w - _12657))) + ((_17357 >= (_12440.w - _12657)) ? 2.0 : 0.0)) + float(_17436 >= (_12440.w - _12657))) * 0.0625;
                                                break;
                                            } while(false);
                                            _15904 = _14832;
                                            _14907 = _14906;
                                            break;
                                        }
                                        if (SpotLightsBuffer_1._data[_5413].shadowIndex == 4294967295u)
                                        {
                                            float _14829;
                                            do
                                            {
                                                uint _14814;
                                                _14814 = 0u;
                                                bool _14827;
                                                float _14830;
                                                SPIRV_CROSS_LOOP
                                                for (;;)
                                                {
                                                    if (_14814 < _1297.pointShadowCount)
                                                    {
                                                        if (uint(_1297.PointShadows[_14814].posType.w) != 1u)
                                                        {
                                                            uint _12837 = _14814 + uint(1);
                                                            _14814 = _12837;
                                                            continue;
                                                        }
                                                        vec3 _12823 = _1297.PointShadows[_14814].posType.xyz - SpotLightsBuffer_1._data[_5413].position;
                                                        if (dot(_12823, _12823) > 9.9999999392252902907785028219223e-09)
                                                        {
                                                            uint _12837 = _14814 + uint(1);
                                                            _14814 = _12837;
                                                            continue;
                                                        }
                                                        float _14826;
                                                        do
                                                        {
                                                            if (_4831 < 0.5)
                                                            {
                                                                _14826 = 1.0;
                                                                break;
                                                            }
                                                            vec4 _14001 = _1297.PointShadows[_14814].posType;
                                                            vec4 _14002 = _1297.PointShadows[_14814].params;
                                                            _14003[0] = spvWorkaroundRowMajor(_1297.PointShadows[_14814].vp[0u]);
                                                            _14003[1] = spvWorkaroundRowMajor(_1297.PointShadows[_14814].vp[1u]);
                                                            _14003[2] = spvWorkaroundRowMajor(_1297.PointShadows[_14814].vp[2u]);
                                                            _14003[3] = spvWorkaroundRowMajor(_1297.PointShadows[_14814].vp[3u]);
                                                            _14003[4] = spvWorkaroundRowMajor(_1297.PointShadows[_14814].vp[4u]);
                                                            _14003[5] = spvWorkaroundRowMajor(_1297.PointShadows[_14814].vp[5u]);
                                                            float _12905 = length(i_worldPos - _1297.PointShadows[_14814].posType.xyz);
                                                            float _12915 = dot(_14426, i_worldPos - _1297.PointShadows[_14814].posType.xyz) / max(_12905, 9.9999997473787516355514526367188e-05);
                                                            vec3 _12933 = i_worldPos + (_14426 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _12905) / _14002.z) * sqrt(clamp(1.0 - (_12915 * _12915), 0.0, 1.0)))));
                                                            vec3 _12938 = _12933 - _1297.PointShadows[_14814].posType.xyz;
                                                            vec3 _12849 = _12938;
                                                            uint _14815;
                                                            if (_14001.w < 0.5)
                                                            {
                                                                vec3 _12851 = abs(_12938);
                                                                uint _14816;
                                                                if ((_12851.x >= _12851.y) && (_12851.x >= _12851.z))
                                                                {
                                                                    _14816 = (_12849.x > 0.0) ? 0u : 1u;
                                                                }
                                                                else
                                                                {
                                                                    uint _14817;
                                                                    if (_12851.y >= _12851.z)
                                                                    {
                                                                        _14817 = (_12849.y > 0.0) ? 2u : 3u;
                                                                    }
                                                                    else
                                                                    {
                                                                        _14817 = (_12849.z > 0.0) ? 4u : 5u;
                                                                    }
                                                                    _14816 = _14817;
                                                                }
                                                                _14815 = _14816;
                                                            }
                                                            else
                                                            {
                                                                _14815 = 0u;
                                                            }
                                                            if (_14815 >= uint(_14002.y))
                                                            {
                                                                _14826 = 1.0;
                                                                break;
                                                            }
                                                            vec4 _12852 = vec4(_12933, 1.0) * _14003[_14815];
                                                            if (_12852.w <= _14002.x)
                                                            {
                                                                _14826 = 1.0;
                                                                break;
                                                            }
                                                            float _13007 = _12852.x / _12852.w;
                                                            float _13012 = _12852.y / _12852.w;
                                                            if ((_14001.w >= 0.5) && ((abs(_13007) > 1.0) || (abs(_13012) > 1.0)))
                                                            {
                                                                _14826 = 1.0;
                                                                break;
                                                            }
                                                            int _13032 = int(_14002.z);
                                                            int _13044 = clamp(int(roundEven((((clamp(_13007, -1.0, 1.0) * 0.5) + 0.5) * float(_13032)) - 0.5)), 0, _13032 - 1);
                                                            int _13056 = clamp(int(roundEven(((0.5 - (clamp(_13012, -1.0, 1.0) * 0.5)) * float(_13032)) - 0.5)), 0, _13032 - 1);
                                                            int _13060 = int(_14815) * _13032;
                                                            int _13064 = (_13060 + _13032) - 1;
                                                            float _13069 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _12852.w);
                                                            int _13091 = clamp(_13044 + (-1), 0, _13032 - 1);
                                                            int _13103 = clamp(clamp(_13056 + (-1), 0, _13032 - 1) + _13060, _13060, _13064);
                                                            float _14822;
                                                            do
                                                            {
                                                                if (_14814 == 0u)
                                                                {
                                                                    _14822 = texelFetch(PointShadowMap0, ivec3(_13091, _13103, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 1u)
                                                                {
                                                                    _14822 = texelFetch(PointShadowMap1, ivec3(_13091, _13103, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 2u)
                                                                {
                                                                    _14822 = texelFetch(PointShadowMap2, ivec3(_13091, _13103, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _14822 = texelFetch(PointShadowMap3, ivec3(_13091, _13103, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16142 = clamp(_13044, 0, _13032 - 1);
                                                            int _16147 = clamp(clamp(_13056 + (-1), 0, _13032 - 1) + _13060, _13060, _13064);
                                                            float _16204;
                                                            do
                                                            {
                                                                if (_14814 == 0u)
                                                                {
                                                                    _16204 = texelFetch(PointShadowMap0, ivec3(_16142, _16147, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 1u)
                                                                {
                                                                    _16204 = texelFetch(PointShadowMap1, ivec3(_16142, _16147, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 2u)
                                                                {
                                                                    _16204 = texelFetch(PointShadowMap2, ivec3(_16142, _16147, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16204 = texelFetch(PointShadowMap3, ivec3(_16142, _16147, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16223 = clamp(_13044 + 1, 0, _13032 - 1);
                                                            int _16228 = clamp(clamp(_13056 + (-1), 0, _13032 - 1) + _13060, _13060, _13064);
                                                            float _16285;
                                                            do
                                                            {
                                                                if (_14814 == 0u)
                                                                {
                                                                    _16285 = texelFetch(PointShadowMap0, ivec3(_16223, _16228, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 1u)
                                                                {
                                                                    _16285 = texelFetch(PointShadowMap1, ivec3(_16223, _16228, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 2u)
                                                                {
                                                                    _16285 = texelFetch(PointShadowMap2, ivec3(_16223, _16228, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16285 = texelFetch(PointShadowMap3, ivec3(_16223, _16228, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16310 = clamp(_13044 + (-1), 0, _13032 - 1);
                                                            int _16315 = clamp(clamp(_13056, 0, _13032 - 1) + _13060, _13060, _13064);
                                                            float _16372;
                                                            do
                                                            {
                                                                if (_14814 == 0u)
                                                                {
                                                                    _16372 = texelFetch(PointShadowMap0, ivec3(_16310, _16315, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 1u)
                                                                {
                                                                    _16372 = texelFetch(PointShadowMap1, ivec3(_16310, _16315, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 2u)
                                                                {
                                                                    _16372 = texelFetch(PointShadowMap2, ivec3(_16310, _16315, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16372 = texelFetch(PointShadowMap3, ivec3(_16310, _16315, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16389 = clamp(_13044, 0, _13032 - 1);
                                                            int _16394 = clamp(clamp(_13056, 0, _13032 - 1) + _13060, _13060, _13064);
                                                            float _16451;
                                                            do
                                                            {
                                                                if (_14814 == 0u)
                                                                {
                                                                    _16451 = texelFetch(PointShadowMap0, ivec3(_16389, _16394, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 1u)
                                                                {
                                                                    _16451 = texelFetch(PointShadowMap1, ivec3(_16389, _16394, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 2u)
                                                                {
                                                                    _16451 = texelFetch(PointShadowMap2, ivec3(_16389, _16394, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16451 = texelFetch(PointShadowMap3, ivec3(_16389, _16394, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16468 = clamp(_13044 + 1, 0, _13032 - 1);
                                                            int _16473 = clamp(clamp(_13056, 0, _13032 - 1) + _13060, _13060, _13064);
                                                            float _16530;
                                                            do
                                                            {
                                                                if (_14814 == 0u)
                                                                {
                                                                    _16530 = texelFetch(PointShadowMap0, ivec3(_16468, _16473, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 1u)
                                                                {
                                                                    _16530 = texelFetch(PointShadowMap1, ivec3(_16468, _16473, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 2u)
                                                                {
                                                                    _16530 = texelFetch(PointShadowMap2, ivec3(_16468, _16473, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16530 = texelFetch(PointShadowMap3, ivec3(_16468, _16473, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16558 = clamp(_13044 + (-1), 0, _13032 - 1);
                                                            int _16563 = clamp(clamp(_13056 + 1, 0, _13032 - 1) + _13060, _13060, _13064);
                                                            float _16620;
                                                            do
                                                            {
                                                                if (_14814 == 0u)
                                                                {
                                                                    _16620 = texelFetch(PointShadowMap0, ivec3(_16558, _16563, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 1u)
                                                                {
                                                                    _16620 = texelFetch(PointShadowMap1, ivec3(_16558, _16563, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 2u)
                                                                {
                                                                    _16620 = texelFetch(PointShadowMap2, ivec3(_16558, _16563, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16620 = texelFetch(PointShadowMap3, ivec3(_16558, _16563, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16637 = clamp(_13044, 0, _13032 - 1);
                                                            int _16642 = clamp(clamp(_13056 + 1, 0, _13032 - 1) + _13060, _13060, _13064);
                                                            float _16699;
                                                            do
                                                            {
                                                                if (_14814 == 0u)
                                                                {
                                                                    _16699 = texelFetch(PointShadowMap0, ivec3(_16637, _16642, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 1u)
                                                                {
                                                                    _16699 = texelFetch(PointShadowMap1, ivec3(_16637, _16642, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 2u)
                                                                {
                                                                    _16699 = texelFetch(PointShadowMap2, ivec3(_16637, _16642, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16699 = texelFetch(PointShadowMap3, ivec3(_16637, _16642, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16716 = clamp(_13044 + 1, 0, _13032 - 1);
                                                            int _16721 = clamp(clamp(_13056 + 1, 0, _13032 - 1) + _13060, _13060, _13064);
                                                            float _16778;
                                                            do
                                                            {
                                                                if (_14814 == 0u)
                                                                {
                                                                    _16778 = texelFetch(PointShadowMap0, ivec3(_16716, _16721, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 1u)
                                                                {
                                                                    _16778 = texelFetch(PointShadowMap1, ivec3(_16716, _16721, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14814 == 2u)
                                                                {
                                                                    _16778 = texelFetch(PointShadowMap2, ivec3(_16716, _16721, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16778 = texelFetch(PointShadowMap3, ivec3(_16716, _16721, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            _14826 = ((((((((float(_14822 >= (_12852.w - _13069)) + ((_16204 >= (_12852.w - _13069)) ? 2.0 : 0.0)) + float(_16285 >= (_12852.w - _13069))) + ((_16372 >= (_12852.w - _13069)) ? 2.0 : 0.0)) + ((_16451 >= (_12852.w - _13069)) ? 4.0 : 0.0)) + ((_16530 >= (_12852.w - _13069)) ? 2.0 : 0.0)) + float(_16620 >= (_12852.w - _13069))) + ((_16699 >= (_12852.w - _13069)) ? 2.0 : 0.0)) + float(_16778 >= (_12852.w - _13069))) * 0.0625;
                                                            break;
                                                        } while(false);
                                                        _14830 = _14826;
                                                        _14827 = true;
                                                        break;
                                                    }
                                                    else
                                                    {
                                                        _14830 = _14832;
                                                        _14827 = false;
                                                        break;
                                                    }
                                                }
                                                if (_14827)
                                                {
                                                    _14829 = _14830;
                                                    break;
                                                }
                                                _14829 = 1.0;
                                                break;
                                            } while(false);
                                            _15904 = _14829;
                                            _14907 = _14829;
                                            break;
                                        }
                                        _15904 = _14832;
                                        _14907 = 1.0;
                                        break;
                                    } while(false);
                                    vec3 _5490 = ((SpotLightsBuffer_1._data[_5413].color * SpotLightsBuffer_1._data[_5413].intensity) * _5463) * (((_5211 > 0.001000000047497451305389404296875) && (_4831 > 0.5)) ? _14907 : 1.0);
                                    vec3 _14949;
                                    if (_5211 > 0.001000000047497451305389404296875)
                                    {
                                        vec3 _13271 = _5447 + (_14426 * _5217);
                                        float _13274 = dot(_13271, _13271);
                                        vec3 _13280 = _13271 * inversesqrt(_13274);
                                        bvec3 _13282 = bvec3(_13274 > 9.9999999392252902907785028219223e-09);
                                        _14949 = ((((_5490 * _14428) * _5208) * pow(clamp(dot(_4938, -vec3(_13282.x ? _13280.x : _5447.x, _13282.y ? _13280.y : _5447.y, _13282.z ? _13280.z : _5447.z)), 0.0, 1.0), max(_5220, 0.5))) * max(_5211, 0.0)) * exp(-max(_5214, 0.0));
                                    }
                                    else
                                    {
                                        _14949 = vec3(0.0);
                                    }
                                    float _13238 = dot(_14426, _5447);
                                    _15902 = _15904;
                                    _15786 = _14782 + (_14949 + ((((_5490 * _14428) * _5208) * ((max(0.0, (_13238 + _5225) / (1.0 + _5225)) - max(0.0, _13238)) * 0.3183098733425140380859375)) * 0.5));
                                }
                                else
                                {
                                    _15902 = _14832;
                                    _15786 = _14782;
                                }
                                _15964 = _14988;
                                _15880 = _15902;
                                _15784 = _15786;
                            }
                        }
                        _15170 = _5134 + (_14782 * _5228);
                    }
                    else
                    {
                        _15170 = _5134;
                    }
                    _15169 = _15170;
                }
                else
                {
                    _15169 = _5134;
                }
                _15168 = _15169;
            }
            _15167 = _15168;
        }
        else
        {
            vec3 _15171;
            if (((i_sssH.w > 0.5) || ((_4760 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
            {
                vec3 _5535 = -_1692.SunLight.direction;
                bvec3 _5536 = bvec3(_1682.Globals.hasSun != 0u);
                vec3 _5545 = _1692.SunLight.color * _1692.SunLight.intensity;
                bvec3 _5546 = bvec3(_1682.Globals.hasSun != 0u);
                vec3 _14625;
                do
                {
                    float _13326 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                    if (_13326 <= 0.001000000047497451305389404296875)
                    {
                        _14625 = _5134;
                        break;
                    }
                    float _13340 = clamp(i_sssS.w, 0.0, 1.0);
                    float _13359 = clamp(min(clamp((dot(_14426, vec3(_5536.x ? _5535.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5536.y ? _5535.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5536.z ? _5535.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _13340) / (1.0 + _13340), 0.0, 1.0), clamp(dot(_5134, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_14428 * vec3(_5546.x ? _5545.x : vec3(1.0).x, _5546.y ? _5545.y : vec3(1.0).y, _5546.z ? _5545.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_13340 * 0.1500000059604644775390625)), 0.0, 1.0);
                    vec3 _13367 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_13359 * 2.0));
                    vec3 _13374 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_13359 - 0.5) * 2.0));
                    bvec3 _13375 = bvec3(_13359 < 0.5);
                    vec3 _13376 = vec3(_13375.x ? _13367.x : _13374.x, _13375.y ? _13367.y : _13374.y, _13375.z ? _13367.z : _13374.z);
                    _14625 = mix(_5134, _5134 * (_13376 / vec3(max(dot(_13376, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_13326));
                    break;
                } while(false);
                _15171 = _14625;
            }
            else
            {
                _15171 = _5134;
            }
            _15167 = _15171;
        }
        _15166 = _15167;
    }
    else
    {
        _15166 = _5134;
    }
    vec3 _5574 = _15166 + i_emissive;
    vec3 _15311;
    if (_4767 == 1)
    {
        _15311 = _14428 + i_emissive;
    }
    else
    {
        vec3 _15312;
        if (_4767 == 2)
        {
            vec3 _5591 = -_1692.SunLight.direction;
            bvec3 _5592 = bvec3(_1682.Globals.hasSun != 0u);
            vec3 _5593 = vec3(_5592.x ? _5591.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5592.y ? _5591.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5592.z ? _5591.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5601 = _1692.SunLight.color * _1692.SunLight.intensity;
            bvec3 _5602 = bvec3(_1682.Globals.hasSun != 0u);
            float _13411 = clamp(dot(_14426, normalize(_4938 + _5593)), 0.0, 1.0);
            float _13429 = ((_13411 * _13411) * (-0.999997437000274658203125)) + 1.0;
            _15312 = _5574 + ((vec3(_5602.x ? _5601.x : vec3(1.0).x, _5602.y ? _5601.y : vec3(1.0).y, _5602.z ? _5601.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _13429) * _13429, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_14426, _4938), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_14426, _5593), 0.0, 1.0));
        }
        else
        {
            vec3 _15313;
            if (_4767 == 3)
            {
                vec3 _13450 = reflect(-_4938, _14426);
                vec3 _13481 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_13450.y, 0.0, 1.0), 0.64999997615814208984375)));
                vec3 _13490 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_13450.y * (-2.5), 0.0, 1.0)));
                bvec3 _13491 = bvec3(_13450.y >= 0.0);
                vec3 _13499 = mix(vec3(0.07999999821186065673828125), _14428, vec3(0.85000002384185791015625));
                _15313 = (_5574 * 0.3499999940395355224609375) + ((vec3(_13491.x ? _13481.x : _13490.x, _13491.y ? _13481.y : _13490.y, _13491.z ? _13481.z : _13490.z) * (_13499 + ((vec3(1.0) - _13499) * pow(clamp(1.0 - clamp(dot(_14426, _4938), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4967 * 0.75)));
            }
            else
            {
                vec3 _15314;
                if (_4767 == 4)
                {
                    _15314 = (_14428 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_14426, _4938), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                }
                else
                {
                    vec3 _15315;
                    if (_4767 == 5)
                    {
                        vec3 _5646 = -_1692.SunLight.direction;
                        bvec3 _5647 = bvec3(_1682.Globals.hasSun != 0u);
                        vec3 _5648 = vec3(_5647.x ? _5646.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5647.y ? _5646.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5647.z ? _5646.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                        vec3 _5656 = _1692.SunLight.color * _1692.SunLight.intensity;
                        bvec3 _5657 = bvec3(_1682.Globals.hasSun != 0u);
                        vec3 _5658 = vec3(_5657.x ? _5656.x : vec3(1.0).x, _5657.y ? _5656.y : vec3(1.0).y, _5657.z ? _5656.z : vec3(1.0).z);
                        float _13553 = dot(_14426, _5648);
                        _15315 = ((((_14428 * _5658) * ((_13553 > 0.550000011920928955078125) ? 1.0 : ((_13553 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5658 * ((step(0.959999978542327880859375, clamp(dot(_14426, normalize(_4938 + _5648)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_14426, _4938), 0.0, 1.0)) * 0.25)))) * _4987) + i_emissive;
                    }
                    else
                    {
                        vec3 _15316;
                        if (_4767 == 6)
                        {
                            vec3 _13602 = _14428 * 2.2000000476837158203125;
                            bvec3 _13603 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                            _15316 = vec3(_13603.x ? i_emissive.x : _13602.x, _13603.y ? i_emissive.y : _13602.y, _13603.z ? i_emissive.z : _13602.z);
                        }
                        else
                        {
                            _15316 = _5574;
                        }
                        _15315 = _15316;
                    }
                    _15314 = _15315;
                }
                _15313 = _15314;
            }
            _15312 = _15313;
        }
        _15311 = _15312;
    }
    float _15328;
    if ((_4760 & 8388608u) != 0u)
    {
        _15328 = i_baseColor.w * _14420;
    }
    else
    {
        _15328 = i_baseColor.w;
    }
    vec3 _15326;
    if (_4772 > 0.0040000001899898052215576171875)
    {
        vec3 _5701 = -_1692.SunLight.direction;
        bvec3 _5702 = bvec3(_1682.Globals.hasSun != 0u);
        vec3 _5703 = vec3(_5702.x ? _5701.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5702.y ? _5701.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5702.z ? _5701.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
        vec3 _5711 = _1692.SunLight.color * _1692.SunLight.intensity;
        bvec3 _5712 = bvec3(_1682.Globals.hasSun != 0u);
        float _13624 = clamp(dot(_14426, normalize(_4938 + _5703)), 0.0, 1.0);
        float _13642 = ((_13624 * _13624) * (-0.999997437000274658203125)) + 1.0;
        vec3 _13663 = reflect(-_4938, _14426);
        vec3 _13694 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_13663.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _13703 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_13663.y * (-2.5), 0.0, 1.0)));
        bvec3 _13704 = bvec3(_13663.y >= 0.0);
        _15326 = _15311 + ((((vec3(_5712.x ? _5711.x : vec3(1.0).x, _5712.y ? _5711.y : vec3(1.0).y, _5712.z ? _5711.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _13642) * _13642, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_14426, _4938), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_14426, _5703), 0.0, 1.0)) + ((((vec3(_13704.x ? _13694.x : _13703.x, _13704.y ? _13694.y : _13703.y, _13704.z ? _13694.z : _13703.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_14426, _4938), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4992, 5.0)))) * 0.550000011920928955078125)) * _4772);
    }
    else
    {
        _15326 = _15311;
    }
    vec3 _15329;
    float _15339;
    if (_4777 > 0.0040000001899898052215576171875)
    {
        float _5747 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4992, 5.0));
        vec3 _13734 = reflect(-_4938, _14426);
        vec3 _13765 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_13734.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _13774 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_13734.y * (-2.5), 0.0, 1.0)));
        bvec3 _13775 = bvec3(_13734.y >= 0.0);
        vec3 _13783 = mix(vec3(0.07999999821186065673828125), mix(_14428, vec3(1.0), vec3(_5747)), vec3(0.85000002384185791015625));
        _15339 = mix(_15328, clamp((_5747 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4777);
        _15329 = mix(_15326, (((vec3(_13775.x ? _13765.x : _13774.x, _13775.y ? _13765.y : _13774.y, _13775.z ? _13765.z : _13774.z) * (_13783 + ((vec3(1.0) - _13783) * pow(clamp(1.0 - clamp(dot(_14426, _4938), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4967 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_15326 * 0.3499999940395355224609375), vec3(_4777));
    }
    else
    {
        _15339 = _15328;
        _15329 = _15326;
    }
    vec3 _15331;
    if (i_fogParams.z > 0.0)
    {
        _15331 = mix(_15329, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
    }
    else
    {
        _15331 = _15329;
    }
    vec3 _15333;
    if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
    {
        vec3 _15332;
        if (_1682.Globals.hasSun != 0u)
        {
            _15332 = mix(i_aerialColor.xyz, _1692.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4938, -_1692.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
        }
        else
        {
            _15332 = i_aerialColor.xyz;
        }
        _15333 = mix(_15331, _15332, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
    }
    else
    {
        _15333 = _15331;
    }
    uint _5882 = (_1682.Globals.qualityFlags >> 8u) & 255u;
    vec3 _15335;
    do
    {
        if (_5882 == 1u)
        {
            vec3 _13835 = max(_15333, vec3(0.0));
            vec3 _13853 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _13835), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _13835), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _13835)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
            vec3 _13880 = _13853 * _13853;
            vec3 _13883 = _13880 * _13880;
            vec3 _13908 = (((((((_13883 * 15.5) * _13880) - ((_13883 * 40.1399993896484375) * _13853)) + (_13883 * 31.95999908447265625)) - ((_13880 * 6.868000030517578125) * _13853)) + (_13880 * 0.4298000037670135498046875)) + (_13853 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
            vec3 _13866 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _13908), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _13908), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _13908)), vec3(0.0), vec3(1.0));
            _15335 = mix(vec3(0.0), pow(max(_13866, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _13866));
            break;
        }
        if (_5882 == 2u)
        {
            vec3 _15334;
            do
            {
                vec3 _13921 = max(_15333, vec3(0.0));
                vec3 _13911 = _13921;
                float _13929 = min(_13911.x, min(_13911.y, _13911.z));
                _13911 = _13921 - vec3((_13929 < 0.07999999821186065673828125) ? (_13929 - ((6.25 * _13929) * _13929)) : 0.039999999105930328369140625);
                float _13944 = _13911.x;
                float _13946 = _13911.y;
                float _13948 = _13911.z;
                float _13950 = max(_13944, max(_13946, _13948));
                if (_13950 < 0.7599999904632568359375)
                {
                    _15334 = _13911;
                    break;
                }
                float _13960 = 1.0 - (0.057599999010562896728515625 / (_13950 + (-0.519999980926513671875)));
                vec3 _13964 = _13911;
                vec3 _13965 = _13964 * (_13960 / _13950);
                _13911 = _13965;
                _15334 = mix(_13965, vec3(_13960), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_13950 - _13960)) + 1.0))));
                break;
            } while(false);
            _15335 = _15334;
            break;
        }
        _15335 = clamp((_15333 * ((_15333 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_15333 * ((_15333 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
        break;
    } while(false);
    _entryPointOutput = vec4(_15335, _15339);
}

