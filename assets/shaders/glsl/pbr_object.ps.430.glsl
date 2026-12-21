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

float _14835;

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
    vec2 _4739 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
    vec3 _4742 = dFdx(i_worldPos);
    vec3 _4745 = dFdy(i_worldPos);
    vec2 _4747 = dFdx(_4739);
    vec2 _4474 = _4747;
    vec2 _4749 = dFdy(_4739);
    vec2 _4475 = _4749;
    uint _4757 = uint(max(i_texInfo.z, 0.0) + 0.5);
    int _4764 = int((_4757 >> 1u) & 15u);
    float _4769 = float((_4757 >> 5u) & 127u) * 0.0078740157186985015869140625;
    float _4774 = float((_4757 >> 12u) & 127u) * 0.0078740157186985015869140625;
    uint _4787 = ((_4757 & 4194304u) != 0u) ? 0u : i_texFilter;
    float _14417;
    vec3 _14425;
    if ((_4757 & 1u) != 0u)
    {
        vec4 _14414;
        SPIRV_CROSS_BRANCH
        switch (_4787)
        {
            case 0u:
            {
                _14414 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexNearest, _4739, _4747, _4749);
                break;
            }
            case 1u:
            {
                _14414 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexBilinear, _4739, _4747, _4749);
                break;
            }
            case 2u:
            {
                _14414 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexTrilinear, _4739, _4747, _4749);
                break;
            }
            case 3u:
            {
                _14414 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso2, _4739, _4747, _4749);
                break;
            }
            case 4u:
            {
                _14414 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso4, _4739, _4747, _4749);
                break;
            }
            case 5u:
            {
                _14414 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso8, _4739, _4747, _4749);
                break;
            }
            default:
            {
                _14414 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso16, _4739, _4747, _4749);
                break;
            }
        }
        vec4 _4487 = _14414;
        _14425 = i_baseColor.xyz * _14414.xyz;
        _14417 = _4487.w;
    }
    else
    {
        _14425 = i_baseColor.xyz;
        _14417 = 1.0;
    }
    if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _14417) < i_normalInfo.y))
    {
        discard;
    }
    uint _4825 = uint(floor(max(i_material.z, 0.0) + 0.5));
    float _4828 = float(_4825 & 1u);
    uint _4831 = (_4825 >> 1u) & 63u;
    vec3 _4834 = normalize(i_normal);
    vec3 _14423;
    if (i_normalInfo.x > 0.0)
    {
        vec4 _14420;
        SPIRV_CROSS_BRANCH
        switch (_4787)
        {
            case 0u:
            {
                _14420 = textureGrad(SPIRV_Cross_CombinedNormalMapTexNearest, _4739, _4747, _4749);
                break;
            }
            case 1u:
            {
                _14420 = textureGrad(SPIRV_Cross_CombinedNormalMapTexBilinear, _4739, _4747, _4749);
                break;
            }
            case 2u:
            {
                _14420 = textureGrad(SPIRV_Cross_CombinedNormalMapTexTrilinear, _4739, _4747, _4749);
                break;
            }
            case 3u:
            {
                _14420 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso2, _4739, _4747, _4749);
                break;
            }
            case 4u:
            {
                _14420 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso4, _4739, _4747, _4749);
                break;
            }
            case 5u:
            {
                _14420 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso8, _4739, _4747, _4749);
                break;
            }
            default:
            {
                _14420 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso16, _4739, _4747, _4749);
                break;
            }
        }
        vec4 _4499 = _14420;
        vec2 _4849 = (_14420.xy * 2.0) - vec2(1.0);
        vec2 _4505 = _4849;
        vec3 _4507 = vec3(_4505.x, -_4505.y, (_4499.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4849, _4849))) : ((_4499.z * 2.0) - 1.0));
        vec3 _4873 = cross(_4745, _4834);
        vec3 _4876 = cross(_4834, _4742);
        vec3 _4885 = (_4873 * _4474.x) + (_4876 * _4475.x);
        vec3 _4894 = (_4873 * _4474.y) + (_4876 * _4475.y);
        float _4903 = inversesqrt(max(max(dot(_4885, _4885), dot(_4894, _4894)), 9.9999999600419720025001879548654e-13));
        _14423 = normalize(mix(_4834, normalize(((_4885 * (_4507.x * _4903)) + (_4894 * (_4507.y * _4903))) + (_4834 * _4507.z)), vec3(i_normalInfo.x)));
    }
    else
    {
        _14423 = _4834;
    }
    vec3 _4935 = normalize(i_toCam);
    vec3 _4942 = dFdx(_14423);
    vec3 _4944 = dFdy(_14423);
    float _4964 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4942, _4942) + dot(_4944, _4944))), 0.0, 1.0)), 0.04500000178813934326171875);
    vec4 _4983 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    float _4984 = _4983.x;
    float _4989 = max(dot(_14423, _4935), 9.9999997473787516355514526367188e-05);
    vec3 _4993 = mix(vec3(0.039999999105930328369140625), _14425, vec3(i_material.x));
    vec2 _4521 = vec2(textureLod(SPIRV_Cross_CombinedIblBrdfLutTexBilinear, clamp(vec2(clamp(_4989, 0.0, 1.0), clamp(_4964, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)), 0.0).xy);
    vec3 _5005 = (_4993 * _4521.x) + vec3(_4521.y);
    float _5013 = 1.0 - clamp(_4521.x + _4521.y, 0.0, 1.0);
    vec3 _5020 = _4993 + ((vec3(1.0) - _4993) * vec3(0.0476190485060214996337890625));
    vec3 _5035 = _5005 + (((_5005 * _5020) * _5013) / max(vec3(1.0) - (_5020 * _5013), vec3(9.9999997473787516355514526367188e-05)));
    float _6046 = _4964 * _4964;
    float _6049 = clamp(1.0 - _6046, 0.0, 1.0);
    vec4 _5077 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    vec4 _4533 = _5077;
    vec3 _4535 = _14423;
    vec3 _6140 = (((((((_1963.Ibl.sh[0].xyz + (_1963.Ibl.sh[1].xyz * _4535.y)) + (_1963.Ibl.sh[2].xyz * _4535.z)) + (_1963.Ibl.sh[3].xyz * _4535.x)) + (_1963.Ibl.sh[4].xyz * (_4535.x * _4535.y))) + (_1963.Ibl.sh[5].xyz * (_4535.y * _4535.z))) + (_1963.Ibl.sh[6].xyz * (((3.0 * _4535.z) * _4535.z) - 1.0))) + (_1963.Ibl.sh[7].xyz * (_4535.x * _4535.z))) + (_1963.Ibl.sh[8].xyz * ((_4535.x * _4535.x) - (_4535.y * _4535.y)));
    vec3 _4537 = normalize(mix(_14423, (_14423 * (2.0 * dot(_14423, _4935))) - _4935, vec3(_6049 * (sqrt(_6049) + _6046))));
    vec3 _6227 = (((((((_1963.Ibl.sh[0].xyz + (_1963.Ibl.sh[1].xyz * _4537.y)) + (_1963.Ibl.sh[2].xyz * _4537.z)) + (_1963.Ibl.sh[3].xyz * _4537.x)) + (_1963.Ibl.sh[4].xyz * (_4537.x * _4537.y))) + (_1963.Ibl.sh[5].xyz * (_4537.y * _4537.z))) + (_1963.Ibl.sh[6].xyz * (((3.0 * _4537.z) * _4537.z) - 1.0))) + (_1963.Ibl.sh[7].xyz * (_4537.x * _4537.z))) + (_1963.Ibl.sh[8].xyz * ((_4537.x * _4537.x) - (_4537.y * _4537.y)));
    vec3 _14537;
    if (_1682.Globals.hasSun != 0u)
    {
        vec3 _14428;
        do
        {
            float _6519 = clamp(dot(_14423, -_1692.SunLight.direction), 0.0, 1.0);
            if (_6519 <= 0.0)
            {
                _14428 = vec3(0.0);
                break;
            }
            vec3 _6528 = normalize(_4935 - _1692.SunLight.direction);
            float _6534 = max(dot(_14423, _4935), 9.9999997473787516355514526367188e-05);
            float _6539 = clamp(dot(_14423, _6528), 0.0, 1.0);
            vec3 _6550 = mix(vec3(0.039999999105930328369140625), _14425, vec3(i_material.x));
            float _6594 = clamp(1.0 - clamp(dot(_4935, _6528), 0.0, 1.0), 0.0, 1.0);
            float _6597 = _6594 * _6594;
            vec3 _6608 = _6550 + ((vec3(1.0) - _6550) * ((_6597 * _6597) * _6594));
            float _6616 = max(_4964, 0.04500000178813934326171875);
            float _6619 = _6616 * _6616;
            float _6622 = _6619 * _6619;
            float _6630 = max(((_6539 * _6539) * (_6622 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
            float _6644 = max(_4964, 0.04500000178813934326171875);
            float _6651 = ((_6644 * _6644) * _6644) * _6644;
            _14428 = ((((((vec3(1.0) - _6608) * (1.0 - i_material.x)) * _14425) * vec3(0.3183098733425140380859375)) + (_6608 * ((_6622 / ((3.1415927410125732421875 * _6630) * _6630)) * (0.5 / max((_6519 * sqrt(((_6534 * _6534) * (1.0 - _6651)) + _6651)) + (_6534 * sqrt(((_6519 * _6519) * (1.0 - _6651)) + _6651)), 9.9999997473787516355514526367188e-06))))) * (_1692.SunLight.color * _1692.SunLight.intensity)) * _6519;
            break;
        } while(false);
        vec3 _14508;
        if ((_4828 > 0.5) && any(greaterThan(_14428, vec3(0.0))))
        {
            float _14483;
            do
            {
                if (i_sunFromRt > 0.5)
                {
                    _14483 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                    break;
                }
                float _14482;
                do
                {
                    uint _14430;
                    _14430 = 0u;
                    uint _6742;
                    for (; (_14430 < _786.Csm.cascadeCount) && (i_viewDepth > _786.Csm.cascades[_14430].splitFar); _14430 = _6742)
                    {
                        _6742 = _14430 + uint(1);
                    }
                    if (_14430 >= _786.Csm.cascadeCount)
                    {
                        _14482 = 1.0;
                        break;
                    }
                    float _14450;
                    do
                    {
                        vec4 _6876 = vec4(i_worldPos + (_14423 * (_786.Csm.normalBias * _786.Csm.cascades[_14430].texelWorldSize)), 1.0) * _786.Csm.cascades[_14430].viewProj;
                        vec3 _6817 = _6876.xyz;
                        if (any(greaterThan(abs(_6876.xy), vec2(1.0))) || (_6817.z > 1.0))
                        {
                            _14450 = 1.0;
                            break;
                        }
                        float _6896 = _6817.z - (_786.Csm.depthBias / _786.Csm.cascades[_14430].depthRange);
                        vec2 _6909 = vec2((_6817.x * 0.5) + 0.5, 0.5 - (_6817.y * 0.5)) * _786.Csm.shadowMapSize;
                        int _6912 = int(_786.Csm.shadowMapSize) - 1;
                        vec2 _6915 = _6909 - vec2(0.5);
                        float _14441;
                        if (_786.Csm.pcfTaps >= 9u)
                        {
                            vec2 _6923 = floor(_6909);
                            vec2 _6825 = _6915 - _6923;
                            float _6826[3] = float[]((0.5 * (0.5 - _6825.x)) * (0.5 - _6825.x), 0.75 - (_6825.x * _6825.x), (0.5 * (0.5 + _6825.x)) * (0.5 + _6825.x));
                            float _6827[3] = float[]((0.5 * (0.5 - _6825.y)) * (0.5 - _6825.y), 0.75 - (_6825.y * _6825.y), (0.5 * (0.5 + _6825.y)) * (0.5 + _6825.y));
                            ivec2 _6993 = clamp(ivec2(_6923) + ivec2(-1), ivec2(0), ivec2(_6912));
                            float _14446;
                            do
                            {
                                if (_14430 == 0u)
                                {
                                    _14446 = texelFetch(CsmMap0, ivec3(_6993, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 1u)
                                {
                                    _14446 = texelFetch(CsmMap1, ivec3(_6993, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 2u)
                                {
                                    _14446 = texelFetch(CsmMap2, ivec3(_6993, 0).xy, 0).x;
                                    break;
                                }
                                _14446 = texelFetch(CsmMap3, ivec3(_6993, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24150 = clamp(ivec2(_6923) + ivec2(0, -1), ivec2(0), ivec2(_6912));
                            float _24211;
                            do
                            {
                                if (_14430 == 0u)
                                {
                                    _24211 = texelFetch(CsmMap0, ivec3(_24150, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 1u)
                                {
                                    _24211 = texelFetch(CsmMap1, ivec3(_24150, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 2u)
                                {
                                    _24211 = texelFetch(CsmMap2, ivec3(_24150, 0).xy, 0).x;
                                    break;
                                }
                                _24211 = texelFetch(CsmMap3, ivec3(_24150, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24230 = clamp(ivec2(_6923) + ivec2(1, -1), ivec2(0), ivec2(_6912));
                            float _24291;
                            do
                            {
                                if (_14430 == 0u)
                                {
                                    _24291 = texelFetch(CsmMap0, ivec3(_24230, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 1u)
                                {
                                    _24291 = texelFetch(CsmMap1, ivec3(_24230, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 2u)
                                {
                                    _24291 = texelFetch(CsmMap2, ivec3(_24230, 0).xy, 0).x;
                                    break;
                                }
                                _24291 = texelFetch(CsmMap3, ivec3(_24230, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24314 = clamp(ivec2(_6923) + ivec2(-1, 0), ivec2(0), ivec2(_6912));
                            float _24375;
                            do
                            {
                                if (_14430 == 0u)
                                {
                                    _24375 = texelFetch(CsmMap0, ivec3(_24314, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 1u)
                                {
                                    _24375 = texelFetch(CsmMap1, ivec3(_24314, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 2u)
                                {
                                    _24375 = texelFetch(CsmMap2, ivec3(_24314, 0).xy, 0).x;
                                    break;
                                }
                                _24375 = texelFetch(CsmMap3, ivec3(_24314, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24392 = clamp(ivec2(_6923), ivec2(0), ivec2(_6912));
                            float _24453;
                            do
                            {
                                if (_14430 == 0u)
                                {
                                    _24453 = texelFetch(CsmMap0, ivec3(_24392, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 1u)
                                {
                                    _24453 = texelFetch(CsmMap1, ivec3(_24392, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 2u)
                                {
                                    _24453 = texelFetch(CsmMap2, ivec3(_24392, 0).xy, 0).x;
                                    break;
                                }
                                _24453 = texelFetch(CsmMap3, ivec3(_24392, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24470 = clamp(ivec2(_6923) + ivec2(1, 0), ivec2(0), ivec2(_6912));
                            float _24531;
                            do
                            {
                                if (_14430 == 0u)
                                {
                                    _24531 = texelFetch(CsmMap0, ivec3(_24470, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 1u)
                                {
                                    _24531 = texelFetch(CsmMap1, ivec3(_24470, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 2u)
                                {
                                    _24531 = texelFetch(CsmMap2, ivec3(_24470, 0).xy, 0).x;
                                    break;
                                }
                                _24531 = texelFetch(CsmMap3, ivec3(_24470, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24557 = clamp(ivec2(_6923) + ivec2(-1, 1), ivec2(0), ivec2(_6912));
                            float _24618;
                            do
                            {
                                if (_14430 == 0u)
                                {
                                    _24618 = texelFetch(CsmMap0, ivec3(_24557, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 1u)
                                {
                                    _24618 = texelFetch(CsmMap1, ivec3(_24557, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 2u)
                                {
                                    _24618 = texelFetch(CsmMap2, ivec3(_24557, 0).xy, 0).x;
                                    break;
                                }
                                _24618 = texelFetch(CsmMap3, ivec3(_24557, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24635 = clamp(ivec2(_6923) + ivec2(0, 1), ivec2(0), ivec2(_6912));
                            float _24696;
                            do
                            {
                                if (_14430 == 0u)
                                {
                                    _24696 = texelFetch(CsmMap0, ivec3(_24635, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 1u)
                                {
                                    _24696 = texelFetch(CsmMap1, ivec3(_24635, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 2u)
                                {
                                    _24696 = texelFetch(CsmMap2, ivec3(_24635, 0).xy, 0).x;
                                    break;
                                }
                                _24696 = texelFetch(CsmMap3, ivec3(_24635, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _24713 = clamp(ivec2(_6923) + ivec2(1), ivec2(0), ivec2(_6912));
                            float _24774;
                            do
                            {
                                if (_14430 == 0u)
                                {
                                    _24774 = texelFetch(CsmMap0, ivec3(_24713, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 1u)
                                {
                                    _24774 = texelFetch(CsmMap1, ivec3(_24713, 0).xy, 0).x;
                                    break;
                                }
                                if (_14430 == 2u)
                                {
                                    _24774 = texelFetch(CsmMap2, ivec3(_24713, 0).xy, 0).x;
                                    break;
                                }
                                _24774 = texelFetch(CsmMap3, ivec3(_24713, 0).xy, 0).x;
                                break;
                            } while(false);
                            float _24778 = (((((((((_6826[0] * _6827[0]) * float(_6896 <= _14446)) + ((_6826[1] * _6827[0]) * float(_6896 <= _24211))) + ((_6826[2] * _6827[0]) * float(_6896 <= _24291))) + ((_6826[0] * _6827[1]) * float(_6896 <= _24375))) + ((_6826[1] * _6827[1]) * float(_6896 <= _24453))) + ((_6826[2] * _6827[1]) * float(_6896 <= _24531))) + ((_6826[0] * _6827[2]) * float(_6896 <= _24618))) + ((_6826[1] * _6827[2]) * float(_6896 <= _24696))) + ((_6826[2] * _6827[2]) * float(_6896 <= _24774));
                            _14441 = _24778;
                        }
                        else
                        {
                            float _14443;
                            if (_786.Csm.pcfTaps >= 4u)
                            {
                                vec2 _7024 = floor(_6915);
                                vec2 _6834 = _6915 - _7024;
                                ivec2 _7046 = clamp(ivec2(_7024), ivec2(0), ivec2(_6912));
                                float _14435;
                                do
                                {
                                    if (_14430 == 0u)
                                    {
                                        _14435 = texelFetch(CsmMap0, ivec3(_7046, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 1u)
                                    {
                                        _14435 = texelFetch(CsmMap1, ivec3(_7046, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 2u)
                                    {
                                        _14435 = texelFetch(CsmMap2, ivec3(_7046, 0).xy, 0).x;
                                        break;
                                    }
                                    _14435 = texelFetch(CsmMap3, ivec3(_7046, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _24794 = clamp(ivec2(_7024) + ivec2(1, 0), ivec2(0), ivec2(_6912));
                                float _24865;
                                do
                                {
                                    if (_14430 == 0u)
                                    {
                                        _24865 = texelFetch(CsmMap0, ivec3(_24794, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 1u)
                                    {
                                        _24865 = texelFetch(CsmMap1, ivec3(_24794, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 2u)
                                    {
                                        _24865 = texelFetch(CsmMap2, ivec3(_24794, 0).xy, 0).x;
                                        break;
                                    }
                                    _24865 = texelFetch(CsmMap3, ivec3(_24794, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _24886 = clamp(ivec2(_7024) + ivec2(0, 1), ivec2(0), ivec2(_6912));
                                float _24957;
                                do
                                {
                                    if (_14430 == 0u)
                                    {
                                        _24957 = texelFetch(CsmMap0, ivec3(_24886, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 1u)
                                    {
                                        _24957 = texelFetch(CsmMap1, ivec3(_24886, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 2u)
                                    {
                                        _24957 = texelFetch(CsmMap2, ivec3(_24886, 0).xy, 0).x;
                                        break;
                                    }
                                    _24957 = texelFetch(CsmMap3, ivec3(_24886, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _24972 = clamp(ivec2(_7024) + ivec2(1), ivec2(0), ivec2(_6912));
                                float _25043;
                                do
                                {
                                    if (_14430 == 0u)
                                    {
                                        _25043 = texelFetch(CsmMap0, ivec3(_24972, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 1u)
                                    {
                                        _25043 = texelFetch(CsmMap1, ivec3(_24972, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 2u)
                                    {
                                        _25043 = texelFetch(CsmMap2, ivec3(_24972, 0).xy, 0).x;
                                        break;
                                    }
                                    _25043 = texelFetch(CsmMap3, ivec3(_24972, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _14443 = (((((1.0 - _6834.x) * (1.0 - _6834.y)) * float(_6896 <= _14435)) + ((_6834.x * (1.0 - _6834.y)) * float(_6896 <= _24865))) + (((1.0 - _6834.x) * _6834.y) * float(_6896 <= _24957))) + ((_6834.x * _6834.y) * float(_6896 <= _25043));
                            }
                            else
                            {
                                ivec2 _7088 = clamp(ivec2(floor(_6909)), ivec2(0), ivec2(_6912));
                                float _14431;
                                do
                                {
                                    if (_14430 == 0u)
                                    {
                                        _14431 = texelFetch(CsmMap0, ivec3(_7088, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 1u)
                                    {
                                        _14431 = texelFetch(CsmMap1, ivec3(_7088, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_14430 == 2u)
                                    {
                                        _14431 = texelFetch(CsmMap2, ivec3(_7088, 0).xy, 0).x;
                                        break;
                                    }
                                    _14431 = texelFetch(CsmMap3, ivec3(_7088, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _14443 = float(_6896 <= _14431);
                            }
                            _14441 = _14443;
                        }
                        _14450 = _14441;
                        break;
                    } while(false);
                    float _6775 = _786.Csm.blendFraction * (_786.Csm.cascades[_14430].splitFar - _786.Csm.cascades[_14430].splitNear);
                    float _14481;
                    if ((((_14430 + 1u) < _786.Csm.cascadeCount) && (_6775 > 0.0)) && (i_viewDepth > (_786.Csm.cascades[_14430].splitFar - _6775)))
                    {
                        uint _6803 = _14430 + 1u;
                        float _14480;
                        do
                        {
                            vec4 _7376 = vec4(i_worldPos + (_14423 * (_786.Csm.normalBias * _786.Csm.cascades[_6803].texelWorldSize)), 1.0) * _786.Csm.cascades[_6803].viewProj;
                            vec3 _7317 = _7376.xyz;
                            if (any(greaterThan(abs(_7376.xy), vec2(1.0))) || (_7317.z > 1.0))
                            {
                                _14480 = 1.0;
                                break;
                            }
                            float _7396 = _7317.z - (_786.Csm.depthBias / _786.Csm.cascades[_6803].depthRange);
                            vec2 _7409 = vec2((_7317.x * 0.5) + 0.5, 0.5 - (_7317.y * 0.5)) * _786.Csm.shadowMapSize;
                            int _7412 = int(_786.Csm.shadowMapSize) - 1;
                            vec2 _7415 = _7409 - vec2(0.5);
                            float _14471;
                            if (_786.Csm.pcfTaps >= 9u)
                            {
                                vec2 _7423 = floor(_7409);
                                vec2 _7325 = _7415 - _7423;
                                float _7326[3] = float[]((0.5 * (0.5 - _7325.x)) * (0.5 - _7325.x), 0.75 - (_7325.x * _7325.x), (0.5 * (0.5 + _7325.x)) * (0.5 + _7325.x));
                                float _7327[3] = float[]((0.5 * (0.5 - _7325.y)) * (0.5 - _7325.y), 0.75 - (_7325.y * _7325.y), (0.5 * (0.5 + _7325.y)) * (0.5 + _7325.y));
                                ivec2 _7493 = clamp(ivec2(_7423) + ivec2(-1), ivec2(0), ivec2(_7412));
                                float _14476;
                                do
                                {
                                    if (_6803 == 0u)
                                    {
                                        _14476 = texelFetch(CsmMap0, ivec3(_7493, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 1u)
                                    {
                                        _14476 = texelFetch(CsmMap1, ivec3(_7493, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 2u)
                                    {
                                        _14476 = texelFetch(CsmMap2, ivec3(_7493, 0).xy, 0).x;
                                        break;
                                    }
                                    _14476 = texelFetch(CsmMap3, ivec3(_7493, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23235 = clamp(ivec2(_7423) + ivec2(0, -1), ivec2(0), ivec2(_7412));
                                float _23296;
                                do
                                {
                                    if (_6803 == 0u)
                                    {
                                        _23296 = texelFetch(CsmMap0, ivec3(_23235, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 1u)
                                    {
                                        _23296 = texelFetch(CsmMap1, ivec3(_23235, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 2u)
                                    {
                                        _23296 = texelFetch(CsmMap2, ivec3(_23235, 0).xy, 0).x;
                                        break;
                                    }
                                    _23296 = texelFetch(CsmMap3, ivec3(_23235, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23315 = clamp(ivec2(_7423) + ivec2(1, -1), ivec2(0), ivec2(_7412));
                                float _23376;
                                do
                                {
                                    if (_6803 == 0u)
                                    {
                                        _23376 = texelFetch(CsmMap0, ivec3(_23315, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 1u)
                                    {
                                        _23376 = texelFetch(CsmMap1, ivec3(_23315, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 2u)
                                    {
                                        _23376 = texelFetch(CsmMap2, ivec3(_23315, 0).xy, 0).x;
                                        break;
                                    }
                                    _23376 = texelFetch(CsmMap3, ivec3(_23315, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23399 = clamp(ivec2(_7423) + ivec2(-1, 0), ivec2(0), ivec2(_7412));
                                float _23460;
                                do
                                {
                                    if (_6803 == 0u)
                                    {
                                        _23460 = texelFetch(CsmMap0, ivec3(_23399, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 1u)
                                    {
                                        _23460 = texelFetch(CsmMap1, ivec3(_23399, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 2u)
                                    {
                                        _23460 = texelFetch(CsmMap2, ivec3(_23399, 0).xy, 0).x;
                                        break;
                                    }
                                    _23460 = texelFetch(CsmMap3, ivec3(_23399, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23477 = clamp(ivec2(_7423), ivec2(0), ivec2(_7412));
                                float _23538;
                                do
                                {
                                    if (_6803 == 0u)
                                    {
                                        _23538 = texelFetch(CsmMap0, ivec3(_23477, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 1u)
                                    {
                                        _23538 = texelFetch(CsmMap1, ivec3(_23477, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 2u)
                                    {
                                        _23538 = texelFetch(CsmMap2, ivec3(_23477, 0).xy, 0).x;
                                        break;
                                    }
                                    _23538 = texelFetch(CsmMap3, ivec3(_23477, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23555 = clamp(ivec2(_7423) + ivec2(1, 0), ivec2(0), ivec2(_7412));
                                float _23616;
                                do
                                {
                                    if (_6803 == 0u)
                                    {
                                        _23616 = texelFetch(CsmMap0, ivec3(_23555, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 1u)
                                    {
                                        _23616 = texelFetch(CsmMap1, ivec3(_23555, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 2u)
                                    {
                                        _23616 = texelFetch(CsmMap2, ivec3(_23555, 0).xy, 0).x;
                                        break;
                                    }
                                    _23616 = texelFetch(CsmMap3, ivec3(_23555, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23642 = clamp(ivec2(_7423) + ivec2(-1, 1), ivec2(0), ivec2(_7412));
                                float _23703;
                                do
                                {
                                    if (_6803 == 0u)
                                    {
                                        _23703 = texelFetch(CsmMap0, ivec3(_23642, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 1u)
                                    {
                                        _23703 = texelFetch(CsmMap1, ivec3(_23642, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 2u)
                                    {
                                        _23703 = texelFetch(CsmMap2, ivec3(_23642, 0).xy, 0).x;
                                        break;
                                    }
                                    _23703 = texelFetch(CsmMap3, ivec3(_23642, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23720 = clamp(ivec2(_7423) + ivec2(0, 1), ivec2(0), ivec2(_7412));
                                float _23781;
                                do
                                {
                                    if (_6803 == 0u)
                                    {
                                        _23781 = texelFetch(CsmMap0, ivec3(_23720, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 1u)
                                    {
                                        _23781 = texelFetch(CsmMap1, ivec3(_23720, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 2u)
                                    {
                                        _23781 = texelFetch(CsmMap2, ivec3(_23720, 0).xy, 0).x;
                                        break;
                                    }
                                    _23781 = texelFetch(CsmMap3, ivec3(_23720, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _23798 = clamp(ivec2(_7423) + ivec2(1), ivec2(0), ivec2(_7412));
                                float _23859;
                                do
                                {
                                    if (_6803 == 0u)
                                    {
                                        _23859 = texelFetch(CsmMap0, ivec3(_23798, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 1u)
                                    {
                                        _23859 = texelFetch(CsmMap1, ivec3(_23798, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_6803 == 2u)
                                    {
                                        _23859 = texelFetch(CsmMap2, ivec3(_23798, 0).xy, 0).x;
                                        break;
                                    }
                                    _23859 = texelFetch(CsmMap3, ivec3(_23798, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _23863 = (((((((((_7326[0] * _7327[0]) * float(_7396 <= _14476)) + ((_7326[1] * _7327[0]) * float(_7396 <= _23296))) + ((_7326[2] * _7327[0]) * float(_7396 <= _23376))) + ((_7326[0] * _7327[1]) * float(_7396 <= _23460))) + ((_7326[1] * _7327[1]) * float(_7396 <= _23538))) + ((_7326[2] * _7327[1]) * float(_7396 <= _23616))) + ((_7326[0] * _7327[2]) * float(_7396 <= _23703))) + ((_7326[1] * _7327[2]) * float(_7396 <= _23781))) + ((_7326[2] * _7327[2]) * float(_7396 <= _23859));
                                _14471 = _23863;
                            }
                            else
                            {
                                float _14473;
                                if (_786.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7524 = floor(_7415);
                                    vec2 _7334 = _7415 - _7524;
                                    ivec2 _7546 = clamp(ivec2(_7524), ivec2(0), ivec2(_7412));
                                    float _14465;
                                    do
                                    {
                                        if (_6803 == 0u)
                                        {
                                            _14465 = texelFetch(CsmMap0, ivec3(_7546, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 1u)
                                        {
                                            _14465 = texelFetch(CsmMap1, ivec3(_7546, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 2u)
                                        {
                                            _14465 = texelFetch(CsmMap2, ivec3(_7546, 0).xy, 0).x;
                                            break;
                                        }
                                        _14465 = texelFetch(CsmMap3, ivec3(_7546, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _23879 = clamp(ivec2(_7524) + ivec2(1, 0), ivec2(0), ivec2(_7412));
                                    float _23950;
                                    do
                                    {
                                        if (_6803 == 0u)
                                        {
                                            _23950 = texelFetch(CsmMap0, ivec3(_23879, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 1u)
                                        {
                                            _23950 = texelFetch(CsmMap1, ivec3(_23879, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 2u)
                                        {
                                            _23950 = texelFetch(CsmMap2, ivec3(_23879, 0).xy, 0).x;
                                            break;
                                        }
                                        _23950 = texelFetch(CsmMap3, ivec3(_23879, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _23971 = clamp(ivec2(_7524) + ivec2(0, 1), ivec2(0), ivec2(_7412));
                                    float _24042;
                                    do
                                    {
                                        if (_6803 == 0u)
                                        {
                                            _24042 = texelFetch(CsmMap0, ivec3(_23971, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 1u)
                                        {
                                            _24042 = texelFetch(CsmMap1, ivec3(_23971, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 2u)
                                        {
                                            _24042 = texelFetch(CsmMap2, ivec3(_23971, 0).xy, 0).x;
                                            break;
                                        }
                                        _24042 = texelFetch(CsmMap3, ivec3(_23971, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _24057 = clamp(ivec2(_7524) + ivec2(1), ivec2(0), ivec2(_7412));
                                    float _24128;
                                    do
                                    {
                                        if (_6803 == 0u)
                                        {
                                            _24128 = texelFetch(CsmMap0, ivec3(_24057, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 1u)
                                        {
                                            _24128 = texelFetch(CsmMap1, ivec3(_24057, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 2u)
                                        {
                                            _24128 = texelFetch(CsmMap2, ivec3(_24057, 0).xy, 0).x;
                                            break;
                                        }
                                        _24128 = texelFetch(CsmMap3, ivec3(_24057, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _14473 = (((((1.0 - _7334.x) * (1.0 - _7334.y)) * float(_7396 <= _14465)) + ((_7334.x * (1.0 - _7334.y)) * float(_7396 <= _23950))) + (((1.0 - _7334.x) * _7334.y) * float(_7396 <= _24042))) + ((_7334.x * _7334.y) * float(_7396 <= _24128));
                                }
                                else
                                {
                                    ivec2 _7588 = clamp(ivec2(floor(_7409)), ivec2(0), ivec2(_7412));
                                    float _14461;
                                    do
                                    {
                                        if (_6803 == 0u)
                                        {
                                            _14461 = texelFetch(CsmMap0, ivec3(_7588, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 1u)
                                        {
                                            _14461 = texelFetch(CsmMap1, ivec3(_7588, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6803 == 2u)
                                        {
                                            _14461 = texelFetch(CsmMap2, ivec3(_7588, 0).xy, 0).x;
                                            break;
                                        }
                                        _14461 = texelFetch(CsmMap3, ivec3(_7588, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _14473 = float(_7396 <= _14461);
                                }
                                _14471 = _14473;
                            }
                            _14480 = _14471;
                            break;
                        } while(false);
                        _14481 = mix(_14450, _14480, clamp((i_viewDepth - (_786.Csm.cascades[_14430].splitFar - _6775)) / _6775, 0.0, 1.0));
                    }
                    else
                    {
                        _14481 = _14450;
                    }
                    _14482 = _14481;
                    break;
                } while(false);
                _14483 = _14482;
                break;
            } while(false);
            _14508 = _14428 * _14483;
        }
        else
        {
            _14508 = _14428;
        }
        _14537 = _14508;
    }
    else
    {
        _14537 = vec3(0.0);
    }
    uvec3 _7817 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1743.ClusterGridData.tileSizePx)), uvec2(_1743.ClusterGridData.gridX - 1u, _1743.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1743.ClusterGridData.zNear)) * _1743.ClusterGridData.sliceScale) + _1743.ClusterGridData.sliceBias), 0.0, float(_1743.ClusterGridData.gridZ - 1u))));
    uint _7883 = (_7817.x + (_7817.y * _1743.ClusterGridData.gridX)) + ((_7817.z * _1743.ClusterGridData.gridX) * _1743.ClusterGridData.gridY);
    vec3 _14536;
    _14536 = _14537;
    mat4 _14070[6];
    mat4 _14080[6];
    mat4 _14100[6];
    mat4 _14110[6];
    vec3 _15604;
    float _16040;
    float _16075;
    float _15359;
    float _15468;
    for (uint _14535 = 0u; _14535 < LightGrid_1._data[_7883].count; _15468 = _16075, _15359 = _16040, _14536 = _15604, _14535++)
    {
        uint _6368 = LightGrid_1._data[_7883].offset + _14535;
        if (LightIndexList_1._data[_6368] < _1743.ClusterGridData.numPointLights)
        {
            vec3 _7898 = PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].position - i_worldPos;
            float _7900 = length(_7898);
            vec3 _7905 = _7898 / vec3(max(_7900, 9.9999997473787516355514526367188e-05));
            float _7927 = _7900 / PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].radius;
            float _7930 = _7927 * _7927;
            float _7935 = clamp(1.0 - (_7930 * _7930), 0.0, 1.0);
            vec3 _15448;
            do
            {
                float _7970 = clamp(dot(_14423, _7905), 0.0, 1.0);
                if (_7970 <= 0.0)
                {
                    _15448 = vec3(0.0);
                    break;
                }
                vec3 _7979 = normalize(_4935 + _7905);
                float _7985 = max(dot(_14423, _4935), 9.9999997473787516355514526367188e-05);
                float _7990 = clamp(dot(_14423, _7979), 0.0, 1.0);
                vec3 _8001 = mix(vec3(0.039999999105930328369140625), _14425, vec3(i_material.x));
                float _8045 = clamp(1.0 - clamp(dot(_4935, _7979), 0.0, 1.0), 0.0, 1.0);
                float _8048 = _8045 * _8045;
                vec3 _8059 = _8001 + ((vec3(1.0) - _8001) * ((_8048 * _8048) * _8045));
                float _8067 = max(_4964, 0.04500000178813934326171875);
                float _8070 = _8067 * _8067;
                float _8073 = _8070 * _8070;
                float _8081 = max(((_7990 * _7990) * (_8073 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _8095 = max(_4964, 0.04500000178813934326171875);
                float _8102 = ((_8095 * _8095) * _8095) * _8095;
                _15448 = ((((((vec3(1.0) - _8059) * (1.0 - i_material.x)) * _14425) * vec3(0.3183098733425140380859375)) + (_8059 * ((_8073 / ((3.1415927410125732421875 * _8081) * _8081)) * (0.5 / max((_7970 * sqrt(((_7985 * _7985) * (1.0 - _8102)) + _8102)) + (_7985 * sqrt(((_7970 * _7970) * (1.0 - _8102)) + _8102)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].intensity) * ((_7935 * _7935) / max(_7900 * _7900, 9.9999997473787516355514526367188e-05)))) * _7970;
                break;
            } while(false);
            vec3 _15535;
            float _16076;
            if (any(greaterThan(_15448, vec3(0.0))))
            {
                float _15515;
                float _16077;
                do
                {
                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex < _1297.pointShadowCount)
                    {
                        float _15514;
                        do
                        {
                            if (_4828 < 0.5)
                            {
                                _15514 = 1.0;
                                break;
                            }
                            vec4 _14108 = _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].posType;
                            vec4 _14109 = _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].params;
                            _14110[0] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].vp[0u]);
                            _14110[1] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].vp[1u]);
                            _14110[2] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].vp[2u]);
                            _14110[3] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].vp[3u]);
                            _14110[4] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].vp[4u]);
                            _14110[5] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].vp[5u]);
                            float _8229 = length(i_worldPos - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].posType.xyz);
                            float _8239 = dot(_14423, i_worldPos - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].posType.xyz) / max(_8229, 9.9999997473787516355514526367188e-05);
                            vec3 _8257 = i_worldPos + (_14423 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8229) / _14109.z) * sqrt(clamp(1.0 - (_8239 * _8239), 0.0, 1.0)))));
                            vec3 _8262 = _8257 - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex].posType.xyz;
                            vec3 _8173 = _8262;
                            uint _15503;
                            if (_14108.w < 0.5)
                            {
                                vec3 _8175 = abs(_8262);
                                uint _15504;
                                if ((_8175.x >= _8175.y) && (_8175.x >= _8175.z))
                                {
                                    _15504 = (_8173.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _15505;
                                    if (_8175.y >= _8175.z)
                                    {
                                        _15505 = (_8173.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _15505 = (_8173.z > 0.0) ? 4u : 5u;
                                    }
                                    _15504 = _15505;
                                }
                                _15503 = _15504;
                            }
                            else
                            {
                                _15503 = 0u;
                            }
                            if (_15503 >= uint(_14109.y))
                            {
                                _15514 = 1.0;
                                break;
                            }
                            vec4 _8176 = vec4(_8257, 1.0) * _14110[_15503];
                            if (_8176.w <= _14109.x)
                            {
                                _15514 = 1.0;
                                break;
                            }
                            float _8331 = _8176.x / _8176.w;
                            float _8336 = _8176.y / _8176.w;
                            if ((_14108.w >= 0.5) && ((abs(_8331) > 1.0) || (abs(_8336) > 1.0)))
                            {
                                _15514 = 1.0;
                                break;
                            }
                            int _8356 = int(_14109.z);
                            int _8368 = clamp(int(roundEven((((clamp(_8331, -1.0, 1.0) * 0.5) + 0.5) * float(_8356)) - 0.5)), 0, _8356 - 1);
                            int _8380 = clamp(int(roundEven(((0.5 - (clamp(_8336, -1.0, 1.0) * 0.5)) * float(_8356)) - 0.5)), 0, _8356 - 1);
                            int _8384 = int(_15503) * _8356;
                            int _8388 = (_8384 + _8356) - 1;
                            float _8393 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8176.w);
                            int _8415 = clamp(_8368 + (-1), 0, _8356 - 1);
                            int _8427 = clamp(clamp(_8380 + (-1), 0, _8356 - 1) + _8384, _8384, _8388);
                            float _15510;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 0u)
                                {
                                    _15510 = texelFetch(PointShadowMap0, ivec3(_8415, _8427, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 1u)
                                {
                                    _15510 = texelFetch(PointShadowMap1, ivec3(_8415, _8427, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 2u)
                                {
                                    _15510 = texelFetch(PointShadowMap2, ivec3(_8415, _8427, 0).xy, 0).x;
                                    break;
                                }
                                _15510 = texelFetch(PointShadowMap3, ivec3(_8415, _8427, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22575 = clamp(_8368, 0, _8356 - 1);
                            int _22580 = clamp(clamp(_8380 + (-1), 0, _8356 - 1) + _8384, _8384, _8388);
                            float _22637;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 0u)
                                {
                                    _22637 = texelFetch(PointShadowMap0, ivec3(_22575, _22580, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 1u)
                                {
                                    _22637 = texelFetch(PointShadowMap1, ivec3(_22575, _22580, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 2u)
                                {
                                    _22637 = texelFetch(PointShadowMap2, ivec3(_22575, _22580, 0).xy, 0).x;
                                    break;
                                }
                                _22637 = texelFetch(PointShadowMap3, ivec3(_22575, _22580, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22656 = clamp(_8368 + 1, 0, _8356 - 1);
                            int _22661 = clamp(clamp(_8380 + (-1), 0, _8356 - 1) + _8384, _8384, _8388);
                            float _22718;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 0u)
                                {
                                    _22718 = texelFetch(PointShadowMap0, ivec3(_22656, _22661, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 1u)
                                {
                                    _22718 = texelFetch(PointShadowMap1, ivec3(_22656, _22661, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 2u)
                                {
                                    _22718 = texelFetch(PointShadowMap2, ivec3(_22656, _22661, 0).xy, 0).x;
                                    break;
                                }
                                _22718 = texelFetch(PointShadowMap3, ivec3(_22656, _22661, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22743 = clamp(_8368 + (-1), 0, _8356 - 1);
                            int _22748 = clamp(clamp(_8380, 0, _8356 - 1) + _8384, _8384, _8388);
                            float _22805;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 0u)
                                {
                                    _22805 = texelFetch(PointShadowMap0, ivec3(_22743, _22748, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 1u)
                                {
                                    _22805 = texelFetch(PointShadowMap1, ivec3(_22743, _22748, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 2u)
                                {
                                    _22805 = texelFetch(PointShadowMap2, ivec3(_22743, _22748, 0).xy, 0).x;
                                    break;
                                }
                                _22805 = texelFetch(PointShadowMap3, ivec3(_22743, _22748, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22822 = clamp(_8368, 0, _8356 - 1);
                            int _22827 = clamp(clamp(_8380, 0, _8356 - 1) + _8384, _8384, _8388);
                            float _22884;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 0u)
                                {
                                    _22884 = texelFetch(PointShadowMap0, ivec3(_22822, _22827, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 1u)
                                {
                                    _22884 = texelFetch(PointShadowMap1, ivec3(_22822, _22827, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 2u)
                                {
                                    _22884 = texelFetch(PointShadowMap2, ivec3(_22822, _22827, 0).xy, 0).x;
                                    break;
                                }
                                _22884 = texelFetch(PointShadowMap3, ivec3(_22822, _22827, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22901 = clamp(_8368 + 1, 0, _8356 - 1);
                            int _22906 = clamp(clamp(_8380, 0, _8356 - 1) + _8384, _8384, _8388);
                            float _22963;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 0u)
                                {
                                    _22963 = texelFetch(PointShadowMap0, ivec3(_22901, _22906, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 1u)
                                {
                                    _22963 = texelFetch(PointShadowMap1, ivec3(_22901, _22906, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 2u)
                                {
                                    _22963 = texelFetch(PointShadowMap2, ivec3(_22901, _22906, 0).xy, 0).x;
                                    break;
                                }
                                _22963 = texelFetch(PointShadowMap3, ivec3(_22901, _22906, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _22991 = clamp(_8368 + (-1), 0, _8356 - 1);
                            int _22996 = clamp(clamp(_8380 + 1, 0, _8356 - 1) + _8384, _8384, _8388);
                            float _23053;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 0u)
                                {
                                    _23053 = texelFetch(PointShadowMap0, ivec3(_22991, _22996, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 1u)
                                {
                                    _23053 = texelFetch(PointShadowMap1, ivec3(_22991, _22996, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 2u)
                                {
                                    _23053 = texelFetch(PointShadowMap2, ivec3(_22991, _22996, 0).xy, 0).x;
                                    break;
                                }
                                _23053 = texelFetch(PointShadowMap3, ivec3(_22991, _22996, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _23070 = clamp(_8368, 0, _8356 - 1);
                            int _23075 = clamp(clamp(_8380 + 1, 0, _8356 - 1) + _8384, _8384, _8388);
                            float _23132;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 0u)
                                {
                                    _23132 = texelFetch(PointShadowMap0, ivec3(_23070, _23075, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 1u)
                                {
                                    _23132 = texelFetch(PointShadowMap1, ivec3(_23070, _23075, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 2u)
                                {
                                    _23132 = texelFetch(PointShadowMap2, ivec3(_23070, _23075, 0).xy, 0).x;
                                    break;
                                }
                                _23132 = texelFetch(PointShadowMap3, ivec3(_23070, _23075, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _23149 = clamp(_8368 + 1, 0, _8356 - 1);
                            int _23154 = clamp(clamp(_8380 + 1, 0, _8356 - 1) + _8384, _8384, _8388);
                            float _23211;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 0u)
                                {
                                    _23211 = texelFetch(PointShadowMap0, ivec3(_23149, _23154, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 1u)
                                {
                                    _23211 = texelFetch(PointShadowMap1, ivec3(_23149, _23154, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 2u)
                                {
                                    _23211 = texelFetch(PointShadowMap2, ivec3(_23149, _23154, 0).xy, 0).x;
                                    break;
                                }
                                _23211 = texelFetch(PointShadowMap3, ivec3(_23149, _23154, 0).xy, 0).x;
                                break;
                            } while(false);
                            _15514 = ((((((((float(_15510 >= (_8176.w - _8393)) + ((_22637 >= (_8176.w - _8393)) ? 2.0 : 0.0)) + float(_22718 >= (_8176.w - _8393))) + ((_22805 >= (_8176.w - _8393)) ? 2.0 : 0.0)) + ((_22884 >= (_8176.w - _8393)) ? 4.0 : 0.0)) + ((_22963 >= (_8176.w - _8393)) ? 2.0 : 0.0)) + float(_23053 >= (_8176.w - _8393))) + ((_23132 >= (_8176.w - _8393)) ? 2.0 : 0.0)) + float(_23211 >= (_8176.w - _8393))) * 0.0625;
                            break;
                        } while(false);
                        _16077 = _15468;
                        _15515 = _15514;
                        break;
                    }
                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].shadowIndex == 4294967295u)
                    {
                        float _15464;
                        do
                        {
                            uint _15449;
                            _15449 = 0u;
                            bool _15462;
                            float _15465;
                            SPIRV_CROSS_LOOP
                            for (;;)
                            {
                                if (_15449 < _1297.pointShadowCount)
                                {
                                    if (uint(_1297.PointShadows[_15449].posType.w) != 0u)
                                    {
                                        uint _8573 = _15449 + uint(1);
                                        _15449 = _8573;
                                        continue;
                                    }
                                    vec3 _8559 = _1297.PointShadows[_15449].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_6368]].position;
                                    if (dot(_8559, _8559) > 9.9999999392252902907785028219223e-09)
                                    {
                                        uint _8573 = _15449 + uint(1);
                                        _15449 = _8573;
                                        continue;
                                    }
                                    float _15461;
                                    do
                                    {
                                        if (_4828 < 0.5)
                                        {
                                            _15461 = 1.0;
                                            break;
                                        }
                                        vec4 _14098 = _1297.PointShadows[_15449].posType;
                                        vec4 _14099 = _1297.PointShadows[_15449].params;
                                        _14100[0] = spvWorkaroundRowMajor(_1297.PointShadows[_15449].vp[0u]);
                                        _14100[1] = spvWorkaroundRowMajor(_1297.PointShadows[_15449].vp[1u]);
                                        _14100[2] = spvWorkaroundRowMajor(_1297.PointShadows[_15449].vp[2u]);
                                        _14100[3] = spvWorkaroundRowMajor(_1297.PointShadows[_15449].vp[3u]);
                                        _14100[4] = spvWorkaroundRowMajor(_1297.PointShadows[_15449].vp[4u]);
                                        _14100[5] = spvWorkaroundRowMajor(_1297.PointShadows[_15449].vp[5u]);
                                        float _8641 = length(i_worldPos - _1297.PointShadows[_15449].posType.xyz);
                                        float _8651 = dot(_14423, i_worldPos - _1297.PointShadows[_15449].posType.xyz) / max(_8641, 9.9999997473787516355514526367188e-05);
                                        vec3 _8669 = i_worldPos + (_14423 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8641) / _14099.z) * sqrt(clamp(1.0 - (_8651 * _8651), 0.0, 1.0)))));
                                        vec3 _8674 = _8669 - _1297.PointShadows[_15449].posType.xyz;
                                        vec3 _8585 = _8674;
                                        uint _15450;
                                        if (_14098.w < 0.5)
                                        {
                                            vec3 _8587 = abs(_8674);
                                            uint _15451;
                                            if ((_8587.x >= _8587.y) && (_8587.x >= _8587.z))
                                            {
                                                _15451 = (_8585.x > 0.0) ? 0u : 1u;
                                            }
                                            else
                                            {
                                                uint _15452;
                                                if (_8587.y >= _8587.z)
                                                {
                                                    _15452 = (_8585.y > 0.0) ? 2u : 3u;
                                                }
                                                else
                                                {
                                                    _15452 = (_8585.z > 0.0) ? 4u : 5u;
                                                }
                                                _15451 = _15452;
                                            }
                                            _15450 = _15451;
                                        }
                                        else
                                        {
                                            _15450 = 0u;
                                        }
                                        if (_15450 >= uint(_14099.y))
                                        {
                                            _15461 = 1.0;
                                            break;
                                        }
                                        vec4 _8588 = vec4(_8669, 1.0) * _14100[_15450];
                                        if (_8588.w <= _14099.x)
                                        {
                                            _15461 = 1.0;
                                            break;
                                        }
                                        float _8743 = _8588.x / _8588.w;
                                        float _8748 = _8588.y / _8588.w;
                                        if ((_14098.w >= 0.5) && ((abs(_8743) > 1.0) || (abs(_8748) > 1.0)))
                                        {
                                            _15461 = 1.0;
                                            break;
                                        }
                                        int _8768 = int(_14099.z);
                                        int _8780 = clamp(int(roundEven((((clamp(_8743, -1.0, 1.0) * 0.5) + 0.5) * float(_8768)) - 0.5)), 0, _8768 - 1);
                                        int _8792 = clamp(int(roundEven(((0.5 - (clamp(_8748, -1.0, 1.0) * 0.5)) * float(_8768)) - 0.5)), 0, _8768 - 1);
                                        int _8796 = int(_15450) * _8768;
                                        int _8800 = (_8796 + _8768) - 1;
                                        float _8805 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8588.w);
                                        int _8827 = clamp(_8780 + (-1), 0, _8768 - 1);
                                        int _8839 = clamp(clamp(_8792 + (-1), 0, _8768 - 1) + _8796, _8796, _8800);
                                        float _15457;
                                        do
                                        {
                                            if (_15449 == 0u)
                                            {
                                                _15457 = texelFetch(PointShadowMap0, ivec3(_8827, _8839, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 1u)
                                            {
                                                _15457 = texelFetch(PointShadowMap1, ivec3(_8827, _8839, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 2u)
                                            {
                                                _15457 = texelFetch(PointShadowMap2, ivec3(_8827, _8839, 0).xy, 0).x;
                                                break;
                                            }
                                            _15457 = texelFetch(PointShadowMap3, ivec3(_8827, _8839, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _21917 = clamp(_8780, 0, _8768 - 1);
                                        int _21922 = clamp(clamp(_8792 + (-1), 0, _8768 - 1) + _8796, _8796, _8800);
                                        float _21979;
                                        do
                                        {
                                            if (_15449 == 0u)
                                            {
                                                _21979 = texelFetch(PointShadowMap0, ivec3(_21917, _21922, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 1u)
                                            {
                                                _21979 = texelFetch(PointShadowMap1, ivec3(_21917, _21922, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 2u)
                                            {
                                                _21979 = texelFetch(PointShadowMap2, ivec3(_21917, _21922, 0).xy, 0).x;
                                                break;
                                            }
                                            _21979 = texelFetch(PointShadowMap3, ivec3(_21917, _21922, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _21998 = clamp(_8780 + 1, 0, _8768 - 1);
                                        int _22003 = clamp(clamp(_8792 + (-1), 0, _8768 - 1) + _8796, _8796, _8800);
                                        float _22060;
                                        do
                                        {
                                            if (_15449 == 0u)
                                            {
                                                _22060 = texelFetch(PointShadowMap0, ivec3(_21998, _22003, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 1u)
                                            {
                                                _22060 = texelFetch(PointShadowMap1, ivec3(_21998, _22003, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 2u)
                                            {
                                                _22060 = texelFetch(PointShadowMap2, ivec3(_21998, _22003, 0).xy, 0).x;
                                                break;
                                            }
                                            _22060 = texelFetch(PointShadowMap3, ivec3(_21998, _22003, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22085 = clamp(_8780 + (-1), 0, _8768 - 1);
                                        int _22090 = clamp(clamp(_8792, 0, _8768 - 1) + _8796, _8796, _8800);
                                        float _22147;
                                        do
                                        {
                                            if (_15449 == 0u)
                                            {
                                                _22147 = texelFetch(PointShadowMap0, ivec3(_22085, _22090, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 1u)
                                            {
                                                _22147 = texelFetch(PointShadowMap1, ivec3(_22085, _22090, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 2u)
                                            {
                                                _22147 = texelFetch(PointShadowMap2, ivec3(_22085, _22090, 0).xy, 0).x;
                                                break;
                                            }
                                            _22147 = texelFetch(PointShadowMap3, ivec3(_22085, _22090, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22164 = clamp(_8780, 0, _8768 - 1);
                                        int _22169 = clamp(clamp(_8792, 0, _8768 - 1) + _8796, _8796, _8800);
                                        float _22226;
                                        do
                                        {
                                            if (_15449 == 0u)
                                            {
                                                _22226 = texelFetch(PointShadowMap0, ivec3(_22164, _22169, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 1u)
                                            {
                                                _22226 = texelFetch(PointShadowMap1, ivec3(_22164, _22169, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 2u)
                                            {
                                                _22226 = texelFetch(PointShadowMap2, ivec3(_22164, _22169, 0).xy, 0).x;
                                                break;
                                            }
                                            _22226 = texelFetch(PointShadowMap3, ivec3(_22164, _22169, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22243 = clamp(_8780 + 1, 0, _8768 - 1);
                                        int _22248 = clamp(clamp(_8792, 0, _8768 - 1) + _8796, _8796, _8800);
                                        float _22305;
                                        do
                                        {
                                            if (_15449 == 0u)
                                            {
                                                _22305 = texelFetch(PointShadowMap0, ivec3(_22243, _22248, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 1u)
                                            {
                                                _22305 = texelFetch(PointShadowMap1, ivec3(_22243, _22248, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 2u)
                                            {
                                                _22305 = texelFetch(PointShadowMap2, ivec3(_22243, _22248, 0).xy, 0).x;
                                                break;
                                            }
                                            _22305 = texelFetch(PointShadowMap3, ivec3(_22243, _22248, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22333 = clamp(_8780 + (-1), 0, _8768 - 1);
                                        int _22338 = clamp(clamp(_8792 + 1, 0, _8768 - 1) + _8796, _8796, _8800);
                                        float _22395;
                                        do
                                        {
                                            if (_15449 == 0u)
                                            {
                                                _22395 = texelFetch(PointShadowMap0, ivec3(_22333, _22338, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 1u)
                                            {
                                                _22395 = texelFetch(PointShadowMap1, ivec3(_22333, _22338, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 2u)
                                            {
                                                _22395 = texelFetch(PointShadowMap2, ivec3(_22333, _22338, 0).xy, 0).x;
                                                break;
                                            }
                                            _22395 = texelFetch(PointShadowMap3, ivec3(_22333, _22338, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22412 = clamp(_8780, 0, _8768 - 1);
                                        int _22417 = clamp(clamp(_8792 + 1, 0, _8768 - 1) + _8796, _8796, _8800);
                                        float _22474;
                                        do
                                        {
                                            if (_15449 == 0u)
                                            {
                                                _22474 = texelFetch(PointShadowMap0, ivec3(_22412, _22417, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 1u)
                                            {
                                                _22474 = texelFetch(PointShadowMap1, ivec3(_22412, _22417, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 2u)
                                            {
                                                _22474 = texelFetch(PointShadowMap2, ivec3(_22412, _22417, 0).xy, 0).x;
                                                break;
                                            }
                                            _22474 = texelFetch(PointShadowMap3, ivec3(_22412, _22417, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _22491 = clamp(_8780 + 1, 0, _8768 - 1);
                                        int _22496 = clamp(clamp(_8792 + 1, 0, _8768 - 1) + _8796, _8796, _8800);
                                        float _22553;
                                        do
                                        {
                                            if (_15449 == 0u)
                                            {
                                                _22553 = texelFetch(PointShadowMap0, ivec3(_22491, _22496, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 1u)
                                            {
                                                _22553 = texelFetch(PointShadowMap1, ivec3(_22491, _22496, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15449 == 2u)
                                            {
                                                _22553 = texelFetch(PointShadowMap2, ivec3(_22491, _22496, 0).xy, 0).x;
                                                break;
                                            }
                                            _22553 = texelFetch(PointShadowMap3, ivec3(_22491, _22496, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _15461 = ((((((((float(_15457 >= (_8588.w - _8805)) + ((_21979 >= (_8588.w - _8805)) ? 2.0 : 0.0)) + float(_22060 >= (_8588.w - _8805))) + ((_22147 >= (_8588.w - _8805)) ? 2.0 : 0.0)) + ((_22226 >= (_8588.w - _8805)) ? 4.0 : 0.0)) + ((_22305 >= (_8588.w - _8805)) ? 2.0 : 0.0)) + float(_22395 >= (_8588.w - _8805))) + ((_22474 >= (_8588.w - _8805)) ? 2.0 : 0.0)) + float(_22553 >= (_8588.w - _8805))) * 0.0625;
                                        break;
                                    } while(false);
                                    _15465 = _15461;
                                    _15462 = true;
                                    break;
                                }
                                else
                                {
                                    _15465 = _15468;
                                    _15462 = false;
                                    break;
                                }
                            }
                            if (_15462)
                            {
                                _15464 = _15465;
                                break;
                            }
                            _15464 = 1.0;
                            break;
                        } while(false);
                        _16077 = _15464;
                        _15515 = _15464;
                        break;
                    }
                    _16077 = _15468;
                    _15515 = 1.0;
                    break;
                } while(false);
                _16076 = _16077;
                _15535 = _15448 * _15515;
            }
            else
            {
                _16076 = _15468;
                _15535 = _15448;
            }
            _16075 = _16076;
            _16040 = _15359;
            _15604 = _14536 + _15535;
        }
        else
        {
            uint _6421 = LightIndexList_1._data[_6368] - _1743.ClusterGridData.numPointLights;
            vec3 _8958 = SpotLightsBuffer_1._data[_6421].position - i_worldPos;
            float _8960 = length(_8958);
            vec3 _8965 = _8958 / vec3(max(_8960, 9.9999997473787516355514526367188e-05));
            float _8999 = _8960 / SpotLightsBuffer_1._data[_6421].radius;
            float _9002 = _8999 * _8999;
            float _9007 = clamp(1.0 - (_9002 * _9002), 0.0, 1.0);
            float _9024 = clamp((dot(-_8965, SpotLightsBuffer_1._data[_6421].direction) * SpotLightsBuffer_1._data[_6421].spotScale) + SpotLightsBuffer_1._data[_6421].spotOffset, 0.0, 1.0);
            vec3 _15339;
            do
            {
                float _9054 = clamp(dot(_14423, _8965), 0.0, 1.0);
                if (_9054 <= 0.0)
                {
                    _15339 = vec3(0.0);
                    break;
                }
                vec3 _9063 = normalize(_4935 + _8965);
                float _9069 = max(dot(_14423, _4935), 9.9999997473787516355514526367188e-05);
                float _9074 = clamp(dot(_14423, _9063), 0.0, 1.0);
                vec3 _9085 = mix(vec3(0.039999999105930328369140625), _14425, vec3(i_material.x));
                float _9129 = clamp(1.0 - clamp(dot(_4935, _9063), 0.0, 1.0), 0.0, 1.0);
                float _9132 = _9129 * _9129;
                vec3 _9143 = _9085 + ((vec3(1.0) - _9085) * ((_9132 * _9132) * _9129));
                float _9151 = max(_4964, 0.04500000178813934326171875);
                float _9154 = _9151 * _9151;
                float _9157 = _9154 * _9154;
                float _9165 = max(((_9074 * _9074) * (_9157 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _9179 = max(_4964, 0.04500000178813934326171875);
                float _9186 = ((_9179 * _9179) * _9179) * _9179;
                _15339 = ((((((vec3(1.0) - _9143) * (1.0 - i_material.x)) * _14425) * vec3(0.3183098733425140380859375)) + (_9143 * ((_9157 / ((3.1415927410125732421875 * _9165) * _9165)) * (0.5 / max((_9054 * sqrt(((_9069 * _9069) * (1.0 - _9186)) + _9186)) + (_9069 * sqrt(((_9054 * _9054) * (1.0 - _9186)) + _9186)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6421].color * SpotLightsBuffer_1._data[_6421].intensity) * (((_9007 * _9007) / max(_8960 * _8960, 9.9999997473787516355514526367188e-05)) * (_9024 * _9024)))) * _9054;
                break;
            } while(false);
            vec3 _15426;
            float _16062;
            if (any(greaterThan(_15339, vec3(0.0))))
            {
                uint _6453 = LightIndexList_1._data[_6368] - _1743.ClusterGridData.numPointLights;
                uint _6456 = LightIndexList_1._data[_6368] - _1743.ClusterGridData.numPointLights;
                float _15406;
                float _16063;
                do
                {
                    if (SpotLightsBuffer_1._data[_6453].shadowIndex < _1297.pointShadowCount)
                    {
                        float _15405;
                        do
                        {
                            if (_4828 < 0.5)
                            {
                                _15405 = 1.0;
                                break;
                            }
                            vec4 _14078 = _1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].posType;
                            vec4 _14079 = _1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].params;
                            _14080[0] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].vp[0u]);
                            _14080[1] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].vp[1u]);
                            _14080[2] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].vp[2u]);
                            _14080[3] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].vp[3u]);
                            _14080[4] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].vp[4u]);
                            _14080[5] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].vp[5u]);
                            float _9313 = length(i_worldPos - _1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].posType.xyz);
                            float _9323 = dot(_14423, i_worldPos - _1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].posType.xyz) / max(_9313, 9.9999997473787516355514526367188e-05);
                            vec3 _9341 = i_worldPos + (_14423 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _9313) / _14079.z) * sqrt(clamp(1.0 - (_9323 * _9323), 0.0, 1.0)))));
                            vec3 _9346 = _9341 - _1297.PointShadows[SpotLightsBuffer_1._data[_6453].shadowIndex].posType.xyz;
                            vec3 _9257 = _9346;
                            uint _15394;
                            if (_14078.w < 0.5)
                            {
                                vec3 _9259 = abs(_9346);
                                uint _15395;
                                if ((_9259.x >= _9259.y) && (_9259.x >= _9259.z))
                                {
                                    _15395 = (_9257.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _15396;
                                    if (_9259.y >= _9259.z)
                                    {
                                        _15396 = (_9257.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _15396 = (_9257.z > 0.0) ? 4u : 5u;
                                    }
                                    _15395 = _15396;
                                }
                                _15394 = _15395;
                            }
                            else
                            {
                                _15394 = 0u;
                            }
                            if (_15394 >= uint(_14079.y))
                            {
                                _15405 = 1.0;
                                break;
                            }
                            vec4 _9260 = vec4(_9341, 1.0) * _14080[_15394];
                            if (_9260.w <= _14079.x)
                            {
                                _15405 = 1.0;
                                break;
                            }
                            float _9415 = _9260.x / _9260.w;
                            float _9420 = _9260.y / _9260.w;
                            if ((_14078.w >= 0.5) && ((abs(_9415) > 1.0) || (abs(_9420) > 1.0)))
                            {
                                _15405 = 1.0;
                                break;
                            }
                            int _9440 = int(_14079.z);
                            int _9452 = clamp(int(roundEven((((clamp(_9415, -1.0, 1.0) * 0.5) + 0.5) * float(_9440)) - 0.5)), 0, _9440 - 1);
                            int _9464 = clamp(int(roundEven(((0.5 - (clamp(_9420, -1.0, 1.0) * 0.5)) * float(_9440)) - 0.5)), 0, _9440 - 1);
                            int _9468 = int(_15394) * _9440;
                            int _9472 = (_9468 + _9440) - 1;
                            float _9477 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _9260.w);
                            int _9499 = clamp(_9452 + (-1), 0, _9440 - 1);
                            int _9511 = clamp(clamp(_9464 + (-1), 0, _9440 - 1) + _9468, _9468, _9472);
                            float _15401;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 0u)
                                {
                                    _15401 = texelFetch(PointShadowMap0, ivec3(_9499, _9511, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 1u)
                                {
                                    _15401 = texelFetch(PointShadowMap1, ivec3(_9499, _9511, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 2u)
                                {
                                    _15401 = texelFetch(PointShadowMap2, ivec3(_9499, _9511, 0).xy, 0).x;
                                    break;
                                }
                                _15401 = texelFetch(PointShadowMap3, ivec3(_9499, _9511, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21259 = clamp(_9452, 0, _9440 - 1);
                            int _21264 = clamp(clamp(_9464 + (-1), 0, _9440 - 1) + _9468, _9468, _9472);
                            float _21321;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 0u)
                                {
                                    _21321 = texelFetch(PointShadowMap0, ivec3(_21259, _21264, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 1u)
                                {
                                    _21321 = texelFetch(PointShadowMap1, ivec3(_21259, _21264, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 2u)
                                {
                                    _21321 = texelFetch(PointShadowMap2, ivec3(_21259, _21264, 0).xy, 0).x;
                                    break;
                                }
                                _21321 = texelFetch(PointShadowMap3, ivec3(_21259, _21264, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21340 = clamp(_9452 + 1, 0, _9440 - 1);
                            int _21345 = clamp(clamp(_9464 + (-1), 0, _9440 - 1) + _9468, _9468, _9472);
                            float _21402;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 0u)
                                {
                                    _21402 = texelFetch(PointShadowMap0, ivec3(_21340, _21345, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 1u)
                                {
                                    _21402 = texelFetch(PointShadowMap1, ivec3(_21340, _21345, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 2u)
                                {
                                    _21402 = texelFetch(PointShadowMap2, ivec3(_21340, _21345, 0).xy, 0).x;
                                    break;
                                }
                                _21402 = texelFetch(PointShadowMap3, ivec3(_21340, _21345, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21427 = clamp(_9452 + (-1), 0, _9440 - 1);
                            int _21432 = clamp(clamp(_9464, 0, _9440 - 1) + _9468, _9468, _9472);
                            float _21489;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 0u)
                                {
                                    _21489 = texelFetch(PointShadowMap0, ivec3(_21427, _21432, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 1u)
                                {
                                    _21489 = texelFetch(PointShadowMap1, ivec3(_21427, _21432, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 2u)
                                {
                                    _21489 = texelFetch(PointShadowMap2, ivec3(_21427, _21432, 0).xy, 0).x;
                                    break;
                                }
                                _21489 = texelFetch(PointShadowMap3, ivec3(_21427, _21432, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21506 = clamp(_9452, 0, _9440 - 1);
                            int _21511 = clamp(clamp(_9464, 0, _9440 - 1) + _9468, _9468, _9472);
                            float _21568;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 0u)
                                {
                                    _21568 = texelFetch(PointShadowMap0, ivec3(_21506, _21511, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 1u)
                                {
                                    _21568 = texelFetch(PointShadowMap1, ivec3(_21506, _21511, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 2u)
                                {
                                    _21568 = texelFetch(PointShadowMap2, ivec3(_21506, _21511, 0).xy, 0).x;
                                    break;
                                }
                                _21568 = texelFetch(PointShadowMap3, ivec3(_21506, _21511, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21585 = clamp(_9452 + 1, 0, _9440 - 1);
                            int _21590 = clamp(clamp(_9464, 0, _9440 - 1) + _9468, _9468, _9472);
                            float _21647;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 0u)
                                {
                                    _21647 = texelFetch(PointShadowMap0, ivec3(_21585, _21590, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 1u)
                                {
                                    _21647 = texelFetch(PointShadowMap1, ivec3(_21585, _21590, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 2u)
                                {
                                    _21647 = texelFetch(PointShadowMap2, ivec3(_21585, _21590, 0).xy, 0).x;
                                    break;
                                }
                                _21647 = texelFetch(PointShadowMap3, ivec3(_21585, _21590, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21675 = clamp(_9452 + (-1), 0, _9440 - 1);
                            int _21680 = clamp(clamp(_9464 + 1, 0, _9440 - 1) + _9468, _9468, _9472);
                            float _21737;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 0u)
                                {
                                    _21737 = texelFetch(PointShadowMap0, ivec3(_21675, _21680, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 1u)
                                {
                                    _21737 = texelFetch(PointShadowMap1, ivec3(_21675, _21680, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 2u)
                                {
                                    _21737 = texelFetch(PointShadowMap2, ivec3(_21675, _21680, 0).xy, 0).x;
                                    break;
                                }
                                _21737 = texelFetch(PointShadowMap3, ivec3(_21675, _21680, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21754 = clamp(_9452, 0, _9440 - 1);
                            int _21759 = clamp(clamp(_9464 + 1, 0, _9440 - 1) + _9468, _9468, _9472);
                            float _21816;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 0u)
                                {
                                    _21816 = texelFetch(PointShadowMap0, ivec3(_21754, _21759, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 1u)
                                {
                                    _21816 = texelFetch(PointShadowMap1, ivec3(_21754, _21759, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 2u)
                                {
                                    _21816 = texelFetch(PointShadowMap2, ivec3(_21754, _21759, 0).xy, 0).x;
                                    break;
                                }
                                _21816 = texelFetch(PointShadowMap3, ivec3(_21754, _21759, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _21833 = clamp(_9452 + 1, 0, _9440 - 1);
                            int _21838 = clamp(clamp(_9464 + 1, 0, _9440 - 1) + _9468, _9468, _9472);
                            float _21895;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 0u)
                                {
                                    _21895 = texelFetch(PointShadowMap0, ivec3(_21833, _21838, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 1u)
                                {
                                    _21895 = texelFetch(PointShadowMap1, ivec3(_21833, _21838, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6453].shadowIndex == 2u)
                                {
                                    _21895 = texelFetch(PointShadowMap2, ivec3(_21833, _21838, 0).xy, 0).x;
                                    break;
                                }
                                _21895 = texelFetch(PointShadowMap3, ivec3(_21833, _21838, 0).xy, 0).x;
                                break;
                            } while(false);
                            _15405 = ((((((((float(_15401 >= (_9260.w - _9477)) + ((_21321 >= (_9260.w - _9477)) ? 2.0 : 0.0)) + float(_21402 >= (_9260.w - _9477))) + ((_21489 >= (_9260.w - _9477)) ? 2.0 : 0.0)) + ((_21568 >= (_9260.w - _9477)) ? 4.0 : 0.0)) + ((_21647 >= (_9260.w - _9477)) ? 2.0 : 0.0)) + float(_21737 >= (_9260.w - _9477))) + ((_21816 >= (_9260.w - _9477)) ? 2.0 : 0.0)) + float(_21895 >= (_9260.w - _9477))) * 0.0625;
                            break;
                        } while(false);
                        _16063 = _15359;
                        _15406 = _15405;
                        break;
                    }
                    if (SpotLightsBuffer_1._data[_6453].shadowIndex == 4294967295u)
                    {
                        float _15355;
                        do
                        {
                            uint _15340;
                            _15340 = 0u;
                            bool _15353;
                            float _15356;
                            SPIRV_CROSS_LOOP
                            for (;;)
                            {
                                if (_15340 < _1297.pointShadowCount)
                                {
                                    if (uint(_1297.PointShadows[_15340].posType.w) != 1u)
                                    {
                                        uint _9657 = _15340 + uint(1);
                                        _15340 = _9657;
                                        continue;
                                    }
                                    vec3 _9643 = _1297.PointShadows[_15340].posType.xyz - SpotLightsBuffer_1._data[_6456].position;
                                    if (dot(_9643, _9643) > 9.9999999392252902907785028219223e-09)
                                    {
                                        uint _9657 = _15340 + uint(1);
                                        _15340 = _9657;
                                        continue;
                                    }
                                    float _15352;
                                    do
                                    {
                                        if (_4828 < 0.5)
                                        {
                                            _15352 = 1.0;
                                            break;
                                        }
                                        vec4 _14068 = _1297.PointShadows[_15340].posType;
                                        vec4 _14069 = _1297.PointShadows[_15340].params;
                                        _14070[0] = spvWorkaroundRowMajor(_1297.PointShadows[_15340].vp[0u]);
                                        _14070[1] = spvWorkaroundRowMajor(_1297.PointShadows[_15340].vp[1u]);
                                        _14070[2] = spvWorkaroundRowMajor(_1297.PointShadows[_15340].vp[2u]);
                                        _14070[3] = spvWorkaroundRowMajor(_1297.PointShadows[_15340].vp[3u]);
                                        _14070[4] = spvWorkaroundRowMajor(_1297.PointShadows[_15340].vp[4u]);
                                        _14070[5] = spvWorkaroundRowMajor(_1297.PointShadows[_15340].vp[5u]);
                                        float _9725 = length(i_worldPos - _1297.PointShadows[_15340].posType.xyz);
                                        float _9735 = dot(_14423, i_worldPos - _1297.PointShadows[_15340].posType.xyz) / max(_9725, 9.9999997473787516355514526367188e-05);
                                        vec3 _9753 = i_worldPos + (_14423 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _9725) / _14069.z) * sqrt(clamp(1.0 - (_9735 * _9735), 0.0, 1.0)))));
                                        vec3 _9758 = _9753 - _1297.PointShadows[_15340].posType.xyz;
                                        vec3 _9669 = _9758;
                                        uint _15341;
                                        if (_14068.w < 0.5)
                                        {
                                            vec3 _9671 = abs(_9758);
                                            uint _15342;
                                            if ((_9671.x >= _9671.y) && (_9671.x >= _9671.z))
                                            {
                                                _15342 = (_9669.x > 0.0) ? 0u : 1u;
                                            }
                                            else
                                            {
                                                uint _15343;
                                                if (_9671.y >= _9671.z)
                                                {
                                                    _15343 = (_9669.y > 0.0) ? 2u : 3u;
                                                }
                                                else
                                                {
                                                    _15343 = (_9669.z > 0.0) ? 4u : 5u;
                                                }
                                                _15342 = _15343;
                                            }
                                            _15341 = _15342;
                                        }
                                        else
                                        {
                                            _15341 = 0u;
                                        }
                                        if (_15341 >= uint(_14069.y))
                                        {
                                            _15352 = 1.0;
                                            break;
                                        }
                                        vec4 _9672 = vec4(_9753, 1.0) * _14070[_15341];
                                        if (_9672.w <= _14069.x)
                                        {
                                            _15352 = 1.0;
                                            break;
                                        }
                                        float _9827 = _9672.x / _9672.w;
                                        float _9832 = _9672.y / _9672.w;
                                        if ((_14068.w >= 0.5) && ((abs(_9827) > 1.0) || (abs(_9832) > 1.0)))
                                        {
                                            _15352 = 1.0;
                                            break;
                                        }
                                        int _9852 = int(_14069.z);
                                        int _9864 = clamp(int(roundEven((((clamp(_9827, -1.0, 1.0) * 0.5) + 0.5) * float(_9852)) - 0.5)), 0, _9852 - 1);
                                        int _9876 = clamp(int(roundEven(((0.5 - (clamp(_9832, -1.0, 1.0) * 0.5)) * float(_9852)) - 0.5)), 0, _9852 - 1);
                                        int _9880 = int(_15341) * _9852;
                                        int _9884 = (_9880 + _9852) - 1;
                                        float _9889 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _9672.w);
                                        int _9911 = clamp(_9864 + (-1), 0, _9852 - 1);
                                        int _9923 = clamp(clamp(_9876 + (-1), 0, _9852 - 1) + _9880, _9880, _9884);
                                        float _15348;
                                        do
                                        {
                                            if (_15340 == 0u)
                                            {
                                                _15348 = texelFetch(PointShadowMap0, ivec3(_9911, _9923, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 1u)
                                            {
                                                _15348 = texelFetch(PointShadowMap1, ivec3(_9911, _9923, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 2u)
                                            {
                                                _15348 = texelFetch(PointShadowMap2, ivec3(_9911, _9923, 0).xy, 0).x;
                                                break;
                                            }
                                            _15348 = texelFetch(PointShadowMap3, ivec3(_9911, _9923, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20601 = clamp(_9864, 0, _9852 - 1);
                                        int _20606 = clamp(clamp(_9876 + (-1), 0, _9852 - 1) + _9880, _9880, _9884);
                                        float _20663;
                                        do
                                        {
                                            if (_15340 == 0u)
                                            {
                                                _20663 = texelFetch(PointShadowMap0, ivec3(_20601, _20606, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 1u)
                                            {
                                                _20663 = texelFetch(PointShadowMap1, ivec3(_20601, _20606, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 2u)
                                            {
                                                _20663 = texelFetch(PointShadowMap2, ivec3(_20601, _20606, 0).xy, 0).x;
                                                break;
                                            }
                                            _20663 = texelFetch(PointShadowMap3, ivec3(_20601, _20606, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20682 = clamp(_9864 + 1, 0, _9852 - 1);
                                        int _20687 = clamp(clamp(_9876 + (-1), 0, _9852 - 1) + _9880, _9880, _9884);
                                        float _20744;
                                        do
                                        {
                                            if (_15340 == 0u)
                                            {
                                                _20744 = texelFetch(PointShadowMap0, ivec3(_20682, _20687, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 1u)
                                            {
                                                _20744 = texelFetch(PointShadowMap1, ivec3(_20682, _20687, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 2u)
                                            {
                                                _20744 = texelFetch(PointShadowMap2, ivec3(_20682, _20687, 0).xy, 0).x;
                                                break;
                                            }
                                            _20744 = texelFetch(PointShadowMap3, ivec3(_20682, _20687, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20769 = clamp(_9864 + (-1), 0, _9852 - 1);
                                        int _20774 = clamp(clamp(_9876, 0, _9852 - 1) + _9880, _9880, _9884);
                                        float _20831;
                                        do
                                        {
                                            if (_15340 == 0u)
                                            {
                                                _20831 = texelFetch(PointShadowMap0, ivec3(_20769, _20774, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 1u)
                                            {
                                                _20831 = texelFetch(PointShadowMap1, ivec3(_20769, _20774, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 2u)
                                            {
                                                _20831 = texelFetch(PointShadowMap2, ivec3(_20769, _20774, 0).xy, 0).x;
                                                break;
                                            }
                                            _20831 = texelFetch(PointShadowMap3, ivec3(_20769, _20774, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20848 = clamp(_9864, 0, _9852 - 1);
                                        int _20853 = clamp(clamp(_9876, 0, _9852 - 1) + _9880, _9880, _9884);
                                        float _20910;
                                        do
                                        {
                                            if (_15340 == 0u)
                                            {
                                                _20910 = texelFetch(PointShadowMap0, ivec3(_20848, _20853, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 1u)
                                            {
                                                _20910 = texelFetch(PointShadowMap1, ivec3(_20848, _20853, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 2u)
                                            {
                                                _20910 = texelFetch(PointShadowMap2, ivec3(_20848, _20853, 0).xy, 0).x;
                                                break;
                                            }
                                            _20910 = texelFetch(PointShadowMap3, ivec3(_20848, _20853, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _20927 = clamp(_9864 + 1, 0, _9852 - 1);
                                        int _20932 = clamp(clamp(_9876, 0, _9852 - 1) + _9880, _9880, _9884);
                                        float _20989;
                                        do
                                        {
                                            if (_15340 == 0u)
                                            {
                                                _20989 = texelFetch(PointShadowMap0, ivec3(_20927, _20932, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 1u)
                                            {
                                                _20989 = texelFetch(PointShadowMap1, ivec3(_20927, _20932, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 2u)
                                            {
                                                _20989 = texelFetch(PointShadowMap2, ivec3(_20927, _20932, 0).xy, 0).x;
                                                break;
                                            }
                                            _20989 = texelFetch(PointShadowMap3, ivec3(_20927, _20932, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _21017 = clamp(_9864 + (-1), 0, _9852 - 1);
                                        int _21022 = clamp(clamp(_9876 + 1, 0, _9852 - 1) + _9880, _9880, _9884);
                                        float _21079;
                                        do
                                        {
                                            if (_15340 == 0u)
                                            {
                                                _21079 = texelFetch(PointShadowMap0, ivec3(_21017, _21022, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 1u)
                                            {
                                                _21079 = texelFetch(PointShadowMap1, ivec3(_21017, _21022, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 2u)
                                            {
                                                _21079 = texelFetch(PointShadowMap2, ivec3(_21017, _21022, 0).xy, 0).x;
                                                break;
                                            }
                                            _21079 = texelFetch(PointShadowMap3, ivec3(_21017, _21022, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _21096 = clamp(_9864, 0, _9852 - 1);
                                        int _21101 = clamp(clamp(_9876 + 1, 0, _9852 - 1) + _9880, _9880, _9884);
                                        float _21158;
                                        do
                                        {
                                            if (_15340 == 0u)
                                            {
                                                _21158 = texelFetch(PointShadowMap0, ivec3(_21096, _21101, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 1u)
                                            {
                                                _21158 = texelFetch(PointShadowMap1, ivec3(_21096, _21101, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 2u)
                                            {
                                                _21158 = texelFetch(PointShadowMap2, ivec3(_21096, _21101, 0).xy, 0).x;
                                                break;
                                            }
                                            _21158 = texelFetch(PointShadowMap3, ivec3(_21096, _21101, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _21175 = clamp(_9864 + 1, 0, _9852 - 1);
                                        int _21180 = clamp(clamp(_9876 + 1, 0, _9852 - 1) + _9880, _9880, _9884);
                                        float _21237;
                                        do
                                        {
                                            if (_15340 == 0u)
                                            {
                                                _21237 = texelFetch(PointShadowMap0, ivec3(_21175, _21180, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 1u)
                                            {
                                                _21237 = texelFetch(PointShadowMap1, ivec3(_21175, _21180, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_15340 == 2u)
                                            {
                                                _21237 = texelFetch(PointShadowMap2, ivec3(_21175, _21180, 0).xy, 0).x;
                                                break;
                                            }
                                            _21237 = texelFetch(PointShadowMap3, ivec3(_21175, _21180, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _15352 = ((((((((float(_15348 >= (_9672.w - _9889)) + ((_20663 >= (_9672.w - _9889)) ? 2.0 : 0.0)) + float(_20744 >= (_9672.w - _9889))) + ((_20831 >= (_9672.w - _9889)) ? 2.0 : 0.0)) + ((_20910 >= (_9672.w - _9889)) ? 4.0 : 0.0)) + ((_20989 >= (_9672.w - _9889)) ? 2.0 : 0.0)) + float(_21079 >= (_9672.w - _9889))) + ((_21158 >= (_9672.w - _9889)) ? 2.0 : 0.0)) + float(_21237 >= (_9672.w - _9889))) * 0.0625;
                                        break;
                                    } while(false);
                                    _15356 = _15352;
                                    _15353 = true;
                                    break;
                                }
                                else
                                {
                                    _15356 = _15359;
                                    _15353 = false;
                                    break;
                                }
                            }
                            if (_15353)
                            {
                                _15355 = _15356;
                                break;
                            }
                            _15355 = 1.0;
                            break;
                        } while(false);
                        _16063 = _15355;
                        _15406 = _15355;
                        break;
                    }
                    _16063 = _15359;
                    _15406 = 1.0;
                    break;
                } while(false);
                _16062 = _16063;
                _15426 = _15339 * _15406;
            }
            else
            {
                _16062 = _15359;
                _15426 = _15339;
            }
            _16075 = _15468;
            _16040 = _16062;
            _15604 = _14536 + _15426;
        }
    }
    vec3 _5131 = (((((max(vec3(1.0) - _5035, vec3(0.0)) * (1.0 - i_material.x)) * _14425) * mix(max(_6140, vec3(0.0)) * _1963.Ibl.intensity, _5077.xyz, vec3(_4533.w))) * _4984) + ((_5035 * mix(max(_6227, vec3(0.0)) * _1963.Ibl.intensity, _5077.xyz, vec3(_4533.w))) * clamp((pow(_4989 + _4984, exp2(((-16.0) * _4964) - 1.0)) - 1.0) + _4984, 0.0, 1.0))) + _14536;
    vec3 _15163;
    if (_4764 == 0)
    {
        vec3 _15164;
        if (_4831 > 0u)
        {
            vec4 _14232 = SssProfiles_1._data[_4831].p0;
            vec4 _14233 = SssProfiles_1._data[_4831].p1;
            vec4 _14234 = SssProfiles_1._data[_4831].p2;
            vec4 _14235 = SssProfiles_1._data[_4831].p3;
            vec3 _15165;
            if ((_14232.x > 1.5) && (_14235.w > 0.001000000047497451305389404296875))
            {
                vec3 _5164 = -_1692.SunLight.direction;
                bvec3 _5165 = bvec3(_1682.Globals.hasSun != 0u);
                vec3 _5174 = _1692.SunLight.color * _1692.SunLight.intensity;
                bvec3 _5175 = bvec3(_1682.Globals.hasSun != 0u);
                vec3 _15162;
                do
                {
                    float _10043 = clamp(_14235.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                    if (_10043 <= 0.001000000047497451305389404296875)
                    {
                        _15162 = _5131;
                        break;
                    }
                    float _10057 = clamp(_14234.w, 0.0, 1.0);
                    float _10076 = clamp(min(clamp((dot(_14423, vec3(_5165.x ? _5164.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5165.y ? _5164.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5165.z ? _5164.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _10057) / (1.0 + _10057), 0.0, 1.0), clamp(dot(_5131, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_14425 * vec3(_5175.x ? _5174.x : vec3(1.0).x, _5175.y ? _5174.y : vec3(1.0).y, _5175.z ? _5174.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_10057 * 0.1500000059604644775390625)), 0.0, 1.0);
                    vec3 _10084 = mix(SssProfiles_1._data[_4831].p2.xyz, SssProfiles_1._data[_4831].p3.xyz, vec3(_10076 * 2.0));
                    vec3 _10091 = mix(SssProfiles_1._data[_4831].p3.xyz, SssProfiles_1._data[_4831].p4.xyz, vec3((_10076 - 0.5) * 2.0));
                    bvec3 _10092 = bvec3(_10076 < 0.5);
                    vec3 _10093 = vec3(_10092.x ? _10084.x : _10091.x, _10092.y ? _10084.y : _10091.y, _10092.z ? _10084.z : _10091.z);
                    _15162 = mix(_5131, _5131 * (_10093 / vec3(max(dot(_10093, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_10043));
                    break;
                } while(false);
                _15165 = _15162;
            }
            else
            {
                vec3 _15166;
                if (_14232.x > 0.5)
                {
                    vec3 _5205 = max(SssProfiles_1._data[_4831].p1.xyz, vec3(0.0));
                    float _5208 = max(_14232.z, 0.0);
                    float _5211 = max(_14232.w, 0.00999999977648258209228515625);
                    float _5214 = clamp(_14233.w, 0.0, 1.0);
                    float _5217 = max(_14234.w, 0.5);
                    float _5222 = clamp(_14232.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                    float _5225 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                    vec3 _15167;
                    if (_5225 > 0.001000000047497451305389404296875)
                    {
                        vec3 _14780;
                        if (_1682.Globals.hasSun != 0u)
                        {
                            float _14703;
                            do
                            {
                                if (i_sunFromRt > 0.5)
                                {
                                    _14703 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                    break;
                                }
                                float _14702;
                                do
                                {
                                    uint _14650;
                                    _14650 = 0u;
                                    uint _10173;
                                    for (; (_14650 < _786.Csm.cascadeCount) && (i_viewDepth > _786.Csm.cascades[_14650].splitFar); _14650 = _10173)
                                    {
                                        _10173 = _14650 + uint(1);
                                    }
                                    if (_14650 >= _786.Csm.cascadeCount)
                                    {
                                        _14702 = 1.0;
                                        break;
                                    }
                                    float _14670;
                                    do
                                    {
                                        vec4 _10307 = vec4(i_worldPos + (_14423 * (_786.Csm.normalBias * _786.Csm.cascades[_14650].texelWorldSize)), 1.0) * _786.Csm.cascades[_14650].viewProj;
                                        vec3 _10248 = _10307.xyz;
                                        if (any(greaterThan(abs(_10307.xy), vec2(1.0))) || (_10248.z > 1.0))
                                        {
                                            _14670 = 1.0;
                                            break;
                                        }
                                        float _10327 = _10248.z - (_786.Csm.depthBias / _786.Csm.cascades[_14650].depthRange);
                                        vec2 _10340 = vec2((_10248.x * 0.5) + 0.5, 0.5 - (_10248.y * 0.5)) * _786.Csm.shadowMapSize;
                                        int _10343 = int(_786.Csm.shadowMapSize) - 1;
                                        vec2 _10346 = _10340 - vec2(0.5);
                                        float _14661;
                                        if (_786.Csm.pcfTaps >= 9u)
                                        {
                                            vec2 _10354 = floor(_10340);
                                            vec2 _10256 = _10346 - _10354;
                                            float _10257[3] = float[]((0.5 * (0.5 - _10256.x)) * (0.5 - _10256.x), 0.75 - (_10256.x * _10256.x), (0.5 * (0.5 + _10256.x)) * (0.5 + _10256.x));
                                            float _10258[3] = float[]((0.5 * (0.5 - _10256.y)) * (0.5 - _10256.y), 0.75 - (_10256.y * _10256.y), (0.5 * (0.5 + _10256.y)) * (0.5 + _10256.y));
                                            ivec2 _10424 = clamp(ivec2(_10354) + ivec2(-1), ivec2(0), ivec2(_10343));
                                            float _14666;
                                            do
                                            {
                                                if (_14650 == 0u)
                                                {
                                                    _14666 = texelFetch(CsmMap0, ivec3(_10424, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 1u)
                                                {
                                                    _14666 = texelFetch(CsmMap1, ivec3(_10424, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 2u)
                                                {
                                                    _14666 = texelFetch(CsmMap2, ivec3(_10424, 0).xy, 0).x;
                                                    break;
                                                }
                                                _14666 = texelFetch(CsmMap3, ivec3(_10424, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _19688 = clamp(ivec2(_10354) + ivec2(0, -1), ivec2(0), ivec2(_10343));
                                            float _19749;
                                            do
                                            {
                                                if (_14650 == 0u)
                                                {
                                                    _19749 = texelFetch(CsmMap0, ivec3(_19688, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 1u)
                                                {
                                                    _19749 = texelFetch(CsmMap1, ivec3(_19688, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 2u)
                                                {
                                                    _19749 = texelFetch(CsmMap2, ivec3(_19688, 0).xy, 0).x;
                                                    break;
                                                }
                                                _19749 = texelFetch(CsmMap3, ivec3(_19688, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _19768 = clamp(ivec2(_10354) + ivec2(1, -1), ivec2(0), ivec2(_10343));
                                            float _19829;
                                            do
                                            {
                                                if (_14650 == 0u)
                                                {
                                                    _19829 = texelFetch(CsmMap0, ivec3(_19768, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 1u)
                                                {
                                                    _19829 = texelFetch(CsmMap1, ivec3(_19768, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 2u)
                                                {
                                                    _19829 = texelFetch(CsmMap2, ivec3(_19768, 0).xy, 0).x;
                                                    break;
                                                }
                                                _19829 = texelFetch(CsmMap3, ivec3(_19768, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _19852 = clamp(ivec2(_10354) + ivec2(-1, 0), ivec2(0), ivec2(_10343));
                                            float _19913;
                                            do
                                            {
                                                if (_14650 == 0u)
                                                {
                                                    _19913 = texelFetch(CsmMap0, ivec3(_19852, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 1u)
                                                {
                                                    _19913 = texelFetch(CsmMap1, ivec3(_19852, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 2u)
                                                {
                                                    _19913 = texelFetch(CsmMap2, ivec3(_19852, 0).xy, 0).x;
                                                    break;
                                                }
                                                _19913 = texelFetch(CsmMap3, ivec3(_19852, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _19930 = clamp(ivec2(_10354), ivec2(0), ivec2(_10343));
                                            float _19991;
                                            do
                                            {
                                                if (_14650 == 0u)
                                                {
                                                    _19991 = texelFetch(CsmMap0, ivec3(_19930, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 1u)
                                                {
                                                    _19991 = texelFetch(CsmMap1, ivec3(_19930, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 2u)
                                                {
                                                    _19991 = texelFetch(CsmMap2, ivec3(_19930, 0).xy, 0).x;
                                                    break;
                                                }
                                                _19991 = texelFetch(CsmMap3, ivec3(_19930, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _20008 = clamp(ivec2(_10354) + ivec2(1, 0), ivec2(0), ivec2(_10343));
                                            float _20069;
                                            do
                                            {
                                                if (_14650 == 0u)
                                                {
                                                    _20069 = texelFetch(CsmMap0, ivec3(_20008, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 1u)
                                                {
                                                    _20069 = texelFetch(CsmMap1, ivec3(_20008, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 2u)
                                                {
                                                    _20069 = texelFetch(CsmMap2, ivec3(_20008, 0).xy, 0).x;
                                                    break;
                                                }
                                                _20069 = texelFetch(CsmMap3, ivec3(_20008, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _20095 = clamp(ivec2(_10354) + ivec2(-1, 1), ivec2(0), ivec2(_10343));
                                            float _20156;
                                            do
                                            {
                                                if (_14650 == 0u)
                                                {
                                                    _20156 = texelFetch(CsmMap0, ivec3(_20095, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 1u)
                                                {
                                                    _20156 = texelFetch(CsmMap1, ivec3(_20095, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 2u)
                                                {
                                                    _20156 = texelFetch(CsmMap2, ivec3(_20095, 0).xy, 0).x;
                                                    break;
                                                }
                                                _20156 = texelFetch(CsmMap3, ivec3(_20095, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _20173 = clamp(ivec2(_10354) + ivec2(0, 1), ivec2(0), ivec2(_10343));
                                            float _20234;
                                            do
                                            {
                                                if (_14650 == 0u)
                                                {
                                                    _20234 = texelFetch(CsmMap0, ivec3(_20173, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 1u)
                                                {
                                                    _20234 = texelFetch(CsmMap1, ivec3(_20173, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 2u)
                                                {
                                                    _20234 = texelFetch(CsmMap2, ivec3(_20173, 0).xy, 0).x;
                                                    break;
                                                }
                                                _20234 = texelFetch(CsmMap3, ivec3(_20173, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            ivec2 _20251 = clamp(ivec2(_10354) + ivec2(1), ivec2(0), ivec2(_10343));
                                            float _20312;
                                            do
                                            {
                                                if (_14650 == 0u)
                                                {
                                                    _20312 = texelFetch(CsmMap0, ivec3(_20251, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 1u)
                                                {
                                                    _20312 = texelFetch(CsmMap1, ivec3(_20251, 0).xy, 0).x;
                                                    break;
                                                }
                                                if (_14650 == 2u)
                                                {
                                                    _20312 = texelFetch(CsmMap2, ivec3(_20251, 0).xy, 0).x;
                                                    break;
                                                }
                                                _20312 = texelFetch(CsmMap3, ivec3(_20251, 0).xy, 0).x;
                                                break;
                                            } while(false);
                                            float _20316 = (((((((((_10257[0] * _10258[0]) * float(_10327 <= _14666)) + ((_10257[1] * _10258[0]) * float(_10327 <= _19749))) + ((_10257[2] * _10258[0]) * float(_10327 <= _19829))) + ((_10257[0] * _10258[1]) * float(_10327 <= _19913))) + ((_10257[1] * _10258[1]) * float(_10327 <= _19991))) + ((_10257[2] * _10258[1]) * float(_10327 <= _20069))) + ((_10257[0] * _10258[2]) * float(_10327 <= _20156))) + ((_10257[1] * _10258[2]) * float(_10327 <= _20234))) + ((_10257[2] * _10258[2]) * float(_10327 <= _20312));
                                            _14661 = _20316;
                                        }
                                        else
                                        {
                                            float _14663;
                                            if (_786.Csm.pcfTaps >= 4u)
                                            {
                                                vec2 _10455 = floor(_10346);
                                                vec2 _10265 = _10346 - _10455;
                                                ivec2 _10477 = clamp(ivec2(_10455), ivec2(0), ivec2(_10343));
                                                float _14655;
                                                do
                                                {
                                                    if (_14650 == 0u)
                                                    {
                                                        _14655 = texelFetch(CsmMap0, ivec3(_10477, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 1u)
                                                    {
                                                        _14655 = texelFetch(CsmMap1, ivec3(_10477, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 2u)
                                                    {
                                                        _14655 = texelFetch(CsmMap2, ivec3(_10477, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14655 = texelFetch(CsmMap3, ivec3(_10477, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _20332 = clamp(ivec2(_10455) + ivec2(1, 0), ivec2(0), ivec2(_10343));
                                                float _20403;
                                                do
                                                {
                                                    if (_14650 == 0u)
                                                    {
                                                        _20403 = texelFetch(CsmMap0, ivec3(_20332, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 1u)
                                                    {
                                                        _20403 = texelFetch(CsmMap1, ivec3(_20332, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 2u)
                                                    {
                                                        _20403 = texelFetch(CsmMap2, ivec3(_20332, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _20403 = texelFetch(CsmMap3, ivec3(_20332, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _20424 = clamp(ivec2(_10455) + ivec2(0, 1), ivec2(0), ivec2(_10343));
                                                float _20495;
                                                do
                                                {
                                                    if (_14650 == 0u)
                                                    {
                                                        _20495 = texelFetch(CsmMap0, ivec3(_20424, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 1u)
                                                    {
                                                        _20495 = texelFetch(CsmMap1, ivec3(_20424, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 2u)
                                                    {
                                                        _20495 = texelFetch(CsmMap2, ivec3(_20424, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _20495 = texelFetch(CsmMap3, ivec3(_20424, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _20510 = clamp(ivec2(_10455) + ivec2(1), ivec2(0), ivec2(_10343));
                                                float _20581;
                                                do
                                                {
                                                    if (_14650 == 0u)
                                                    {
                                                        _20581 = texelFetch(CsmMap0, ivec3(_20510, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 1u)
                                                    {
                                                        _20581 = texelFetch(CsmMap1, ivec3(_20510, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 2u)
                                                    {
                                                        _20581 = texelFetch(CsmMap2, ivec3(_20510, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _20581 = texelFetch(CsmMap3, ivec3(_20510, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _14663 = (((((1.0 - _10265.x) * (1.0 - _10265.y)) * float(_10327 <= _14655)) + ((_10265.x * (1.0 - _10265.y)) * float(_10327 <= _20403))) + (((1.0 - _10265.x) * _10265.y) * float(_10327 <= _20495))) + ((_10265.x * _10265.y) * float(_10327 <= _20581));
                                            }
                                            else
                                            {
                                                ivec2 _10519 = clamp(ivec2(floor(_10340)), ivec2(0), ivec2(_10343));
                                                float _14651;
                                                do
                                                {
                                                    if (_14650 == 0u)
                                                    {
                                                        _14651 = texelFetch(CsmMap0, ivec3(_10519, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 1u)
                                                    {
                                                        _14651 = texelFetch(CsmMap1, ivec3(_10519, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_14650 == 2u)
                                                    {
                                                        _14651 = texelFetch(CsmMap2, ivec3(_10519, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14651 = texelFetch(CsmMap3, ivec3(_10519, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _14663 = float(_10327 <= _14651);
                                            }
                                            _14661 = _14663;
                                        }
                                        _14670 = _14661;
                                        break;
                                    } while(false);
                                    float _10206 = _786.Csm.blendFraction * (_786.Csm.cascades[_14650].splitFar - _786.Csm.cascades[_14650].splitNear);
                                    float _14701;
                                    if ((((_14650 + 1u) < _786.Csm.cascadeCount) && (_10206 > 0.0)) && (i_viewDepth > (_786.Csm.cascades[_14650].splitFar - _10206)))
                                    {
                                        uint _10234 = _14650 + 1u;
                                        float _14700;
                                        do
                                        {
                                            vec4 _10807 = vec4(i_worldPos + (_14423 * (_786.Csm.normalBias * _786.Csm.cascades[_10234].texelWorldSize)), 1.0) * _786.Csm.cascades[_10234].viewProj;
                                            vec3 _10748 = _10807.xyz;
                                            if (any(greaterThan(abs(_10807.xy), vec2(1.0))) || (_10748.z > 1.0))
                                            {
                                                _14700 = 1.0;
                                                break;
                                            }
                                            float _10827 = _10748.z - (_786.Csm.depthBias / _786.Csm.cascades[_10234].depthRange);
                                            vec2 _10840 = vec2((_10748.x * 0.5) + 0.5, 0.5 - (_10748.y * 0.5)) * _786.Csm.shadowMapSize;
                                            int _10843 = int(_786.Csm.shadowMapSize) - 1;
                                            vec2 _10846 = _10840 - vec2(0.5);
                                            float _14691;
                                            if (_786.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _10854 = floor(_10840);
                                                vec2 _10756 = _10846 - _10854;
                                                float _10757[3] = float[]((0.5 * (0.5 - _10756.x)) * (0.5 - _10756.x), 0.75 - (_10756.x * _10756.x), (0.5 * (0.5 + _10756.x)) * (0.5 + _10756.x));
                                                float _10758[3] = float[]((0.5 * (0.5 - _10756.y)) * (0.5 - _10756.y), 0.75 - (_10756.y * _10756.y), (0.5 * (0.5 + _10756.y)) * (0.5 + _10756.y));
                                                ivec2 _10924 = clamp(ivec2(_10854) + ivec2(-1), ivec2(0), ivec2(_10843));
                                                float _14696;
                                                do
                                                {
                                                    if (_10234 == 0u)
                                                    {
                                                        _14696 = texelFetch(CsmMap0, ivec3(_10924, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 1u)
                                                    {
                                                        _14696 = texelFetch(CsmMap1, ivec3(_10924, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 2u)
                                                    {
                                                        _14696 = texelFetch(CsmMap2, ivec3(_10924, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14696 = texelFetch(CsmMap3, ivec3(_10924, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _18773 = clamp(ivec2(_10854) + ivec2(0, -1), ivec2(0), ivec2(_10843));
                                                float _18834;
                                                do
                                                {
                                                    if (_10234 == 0u)
                                                    {
                                                        _18834 = texelFetch(CsmMap0, ivec3(_18773, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 1u)
                                                    {
                                                        _18834 = texelFetch(CsmMap1, ivec3(_18773, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 2u)
                                                    {
                                                        _18834 = texelFetch(CsmMap2, ivec3(_18773, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18834 = texelFetch(CsmMap3, ivec3(_18773, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _18853 = clamp(ivec2(_10854) + ivec2(1, -1), ivec2(0), ivec2(_10843));
                                                float _18914;
                                                do
                                                {
                                                    if (_10234 == 0u)
                                                    {
                                                        _18914 = texelFetch(CsmMap0, ivec3(_18853, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 1u)
                                                    {
                                                        _18914 = texelFetch(CsmMap1, ivec3(_18853, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 2u)
                                                    {
                                                        _18914 = texelFetch(CsmMap2, ivec3(_18853, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18914 = texelFetch(CsmMap3, ivec3(_18853, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _18937 = clamp(ivec2(_10854) + ivec2(-1, 0), ivec2(0), ivec2(_10843));
                                                float _18998;
                                                do
                                                {
                                                    if (_10234 == 0u)
                                                    {
                                                        _18998 = texelFetch(CsmMap0, ivec3(_18937, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 1u)
                                                    {
                                                        _18998 = texelFetch(CsmMap1, ivec3(_18937, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 2u)
                                                    {
                                                        _18998 = texelFetch(CsmMap2, ivec3(_18937, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18998 = texelFetch(CsmMap3, ivec3(_18937, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19015 = clamp(ivec2(_10854), ivec2(0), ivec2(_10843));
                                                float _19076;
                                                do
                                                {
                                                    if (_10234 == 0u)
                                                    {
                                                        _19076 = texelFetch(CsmMap0, ivec3(_19015, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 1u)
                                                    {
                                                        _19076 = texelFetch(CsmMap1, ivec3(_19015, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 2u)
                                                    {
                                                        _19076 = texelFetch(CsmMap2, ivec3(_19015, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19076 = texelFetch(CsmMap3, ivec3(_19015, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19093 = clamp(ivec2(_10854) + ivec2(1, 0), ivec2(0), ivec2(_10843));
                                                float _19154;
                                                do
                                                {
                                                    if (_10234 == 0u)
                                                    {
                                                        _19154 = texelFetch(CsmMap0, ivec3(_19093, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 1u)
                                                    {
                                                        _19154 = texelFetch(CsmMap1, ivec3(_19093, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 2u)
                                                    {
                                                        _19154 = texelFetch(CsmMap2, ivec3(_19093, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19154 = texelFetch(CsmMap3, ivec3(_19093, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19180 = clamp(ivec2(_10854) + ivec2(-1, 1), ivec2(0), ivec2(_10843));
                                                float _19241;
                                                do
                                                {
                                                    if (_10234 == 0u)
                                                    {
                                                        _19241 = texelFetch(CsmMap0, ivec3(_19180, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 1u)
                                                    {
                                                        _19241 = texelFetch(CsmMap1, ivec3(_19180, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 2u)
                                                    {
                                                        _19241 = texelFetch(CsmMap2, ivec3(_19180, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19241 = texelFetch(CsmMap3, ivec3(_19180, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19258 = clamp(ivec2(_10854) + ivec2(0, 1), ivec2(0), ivec2(_10843));
                                                float _19319;
                                                do
                                                {
                                                    if (_10234 == 0u)
                                                    {
                                                        _19319 = texelFetch(CsmMap0, ivec3(_19258, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 1u)
                                                    {
                                                        _19319 = texelFetch(CsmMap1, ivec3(_19258, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 2u)
                                                    {
                                                        _19319 = texelFetch(CsmMap2, ivec3(_19258, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19319 = texelFetch(CsmMap3, ivec3(_19258, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _19336 = clamp(ivec2(_10854) + ivec2(1), ivec2(0), ivec2(_10843));
                                                float _19397;
                                                do
                                                {
                                                    if (_10234 == 0u)
                                                    {
                                                        _19397 = texelFetch(CsmMap0, ivec3(_19336, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 1u)
                                                    {
                                                        _19397 = texelFetch(CsmMap1, ivec3(_19336, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_10234 == 2u)
                                                    {
                                                        _19397 = texelFetch(CsmMap2, ivec3(_19336, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _19397 = texelFetch(CsmMap3, ivec3(_19336, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _19401 = (((((((((_10757[0] * _10758[0]) * float(_10827 <= _14696)) + ((_10757[1] * _10758[0]) * float(_10827 <= _18834))) + ((_10757[2] * _10758[0]) * float(_10827 <= _18914))) + ((_10757[0] * _10758[1]) * float(_10827 <= _18998))) + ((_10757[1] * _10758[1]) * float(_10827 <= _19076))) + ((_10757[2] * _10758[1]) * float(_10827 <= _19154))) + ((_10757[0] * _10758[2]) * float(_10827 <= _19241))) + ((_10757[1] * _10758[2]) * float(_10827 <= _19319))) + ((_10757[2] * _10758[2]) * float(_10827 <= _19397));
                                                _14691 = _19401;
                                            }
                                            else
                                            {
                                                float _14693;
                                                if (_786.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _10955 = floor(_10846);
                                                    vec2 _10765 = _10846 - _10955;
                                                    ivec2 _10977 = clamp(ivec2(_10955), ivec2(0), ivec2(_10843));
                                                    float _14685;
                                                    do
                                                    {
                                                        if (_10234 == 0u)
                                                        {
                                                            _14685 = texelFetch(CsmMap0, ivec3(_10977, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 1u)
                                                        {
                                                            _14685 = texelFetch(CsmMap1, ivec3(_10977, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 2u)
                                                        {
                                                            _14685 = texelFetch(CsmMap2, ivec3(_10977, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14685 = texelFetch(CsmMap3, ivec3(_10977, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _19417 = clamp(ivec2(_10955) + ivec2(1, 0), ivec2(0), ivec2(_10843));
                                                    float _19488;
                                                    do
                                                    {
                                                        if (_10234 == 0u)
                                                        {
                                                            _19488 = texelFetch(CsmMap0, ivec3(_19417, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 1u)
                                                        {
                                                            _19488 = texelFetch(CsmMap1, ivec3(_19417, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 2u)
                                                        {
                                                            _19488 = texelFetch(CsmMap2, ivec3(_19417, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _19488 = texelFetch(CsmMap3, ivec3(_19417, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _19509 = clamp(ivec2(_10955) + ivec2(0, 1), ivec2(0), ivec2(_10843));
                                                    float _19580;
                                                    do
                                                    {
                                                        if (_10234 == 0u)
                                                        {
                                                            _19580 = texelFetch(CsmMap0, ivec3(_19509, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 1u)
                                                        {
                                                            _19580 = texelFetch(CsmMap1, ivec3(_19509, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 2u)
                                                        {
                                                            _19580 = texelFetch(CsmMap2, ivec3(_19509, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _19580 = texelFetch(CsmMap3, ivec3(_19509, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _19595 = clamp(ivec2(_10955) + ivec2(1), ivec2(0), ivec2(_10843));
                                                    float _19666;
                                                    do
                                                    {
                                                        if (_10234 == 0u)
                                                        {
                                                            _19666 = texelFetch(CsmMap0, ivec3(_19595, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 1u)
                                                        {
                                                            _19666 = texelFetch(CsmMap1, ivec3(_19595, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 2u)
                                                        {
                                                            _19666 = texelFetch(CsmMap2, ivec3(_19595, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _19666 = texelFetch(CsmMap3, ivec3(_19595, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _14693 = (((((1.0 - _10765.x) * (1.0 - _10765.y)) * float(_10827 <= _14685)) + ((_10765.x * (1.0 - _10765.y)) * float(_10827 <= _19488))) + (((1.0 - _10765.x) * _10765.y) * float(_10827 <= _19580))) + ((_10765.x * _10765.y) * float(_10827 <= _19666));
                                                }
                                                else
                                                {
                                                    ivec2 _11019 = clamp(ivec2(floor(_10840)), ivec2(0), ivec2(_10843));
                                                    float _14681;
                                                    do
                                                    {
                                                        if (_10234 == 0u)
                                                        {
                                                            _14681 = texelFetch(CsmMap0, ivec3(_11019, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 1u)
                                                        {
                                                            _14681 = texelFetch(CsmMap1, ivec3(_11019, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_10234 == 2u)
                                                        {
                                                            _14681 = texelFetch(CsmMap2, ivec3(_11019, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14681 = texelFetch(CsmMap3, ivec3(_11019, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _14693 = float(_10827 <= _14681);
                                                }
                                                _14691 = _14693;
                                            }
                                            _14700 = _14691;
                                            break;
                                        } while(false);
                                        _14701 = mix(_14670, _14700, clamp((i_viewDepth - (_786.Csm.cascades[_14650].splitFar - _10206)) / _10206, 0.0, 1.0));
                                    }
                                    else
                                    {
                                        _14701 = _14670;
                                    }
                                    _14702 = _14701;
                                    break;
                                } while(false);
                                _14703 = _14702;
                                break;
                            } while(false);
                            vec3 _5247 = -_1692.SunLight.direction;
                            vec3 _5254 = (_1692.SunLight.color * _1692.SunLight.intensity) * ((_4828 > 0.5) ? _14703 : 1.0);
                            vec3 _14752;
                            if (_5208 > 0.001000000047497451305389404296875)
                            {
                                vec3 _11311 = (_14423 * _5214) - _1692.SunLight.direction;
                                float _11314 = dot(_11311, _11311);
                                vec3 _11320 = _11311 * inversesqrt(_11314);
                                bvec3 _11322 = bvec3(_11314 > 9.9999999392252902907785028219223e-09);
                                _14752 = ((((_5254 * _14425) * _5205) * pow(clamp(dot(_4935, -vec3(_11322.x ? _11320.x : _5247.x, _11322.y ? _11320.y : _5247.y, _11322.z ? _11320.z : _5247.z)), 0.0, 1.0), max(_5217, 0.5))) * max(_5208, 0.0)) * exp(-max(_5211, 0.0));
                            }
                            else
                            {
                                _14752 = vec3(0.0);
                            }
                            float _11278 = dot(_14423, _5247);
                            _14780 = _14752 + ((((_5254 * _14425) * _5205) * ((max(0.0, (_11278 + _5222) / (1.0 + _5222)) - max(0.0, _11278)) * 0.3183098733425140380859375)) * 0.5);
                        }
                        else
                        {
                            _14780 = vec3(0.0);
                        }
                        uvec3 _11351 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1743.ClusterGridData.tileSizePx)), uvec2(_1743.ClusterGridData.gridX - 1u, _1743.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1743.ClusterGridData.zNear)) * _1743.ClusterGridData.sliceScale) + _1743.ClusterGridData.sliceBias), 0.0, float(_1743.ClusterGridData.gridZ - 1u))));
                        uint _11417 = (_11351.x + (_11351.y * _1743.ClusterGridData.gridX)) + ((_11351.z * _1743.ClusterGridData.gridX) * _1743.ClusterGridData.gridY);
                        vec3 _14779;
                        _14779 = _14780;
                        mat4 _14000[6];
                        mat4 _14010[6];
                        mat4 _14020[6];
                        mat4 _14030[6];
                        vec3 _15781;
                        float _15877;
                        float _15961;
                        float _14829;
                        float _14985;
                        for (uint _14778 = 0u; _14778 < LightGrid_1._data[_11417].count; _14985 = _15961, _14829 = _15877, _14779 = _15781, _14778++)
                        {
                            uint _5323 = LightGrid_1._data[_11417].offset + _14778;
                            if (LightIndexList_1._data[_5323] < _1743.ClusterGridData.numPointLights)
                            {
                                vec3 _5353 = PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].position - i_worldPos;
                                float _5355 = length(_5353);
                                vec3 _5360 = _5353 / vec3(max(_5355, 9.9999997473787516355514526367188e-05));
                                float _11425 = _5355 / PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].radius;
                                float _11428 = _11425 * _11425;
                                float _11433 = clamp(1.0 - (_11428 * _11428), 0.0, 1.0);
                                float _11441 = (_11433 * _11433) / max(_5355 * _5355, 9.9999997473787516355514526367188e-05);
                                vec3 _15782;
                                float _15962;
                                if (_11441 > 0.0)
                                {
                                    float _15059;
                                    float _15964;
                                    do
                                    {
                                        if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex < _1297.pointShadowCount)
                                        {
                                            float _15058;
                                            do
                                            {
                                                if (_4828 < 0.5)
                                                {
                                                    _15058 = 1.0;
                                                    break;
                                                }
                                                vec4 _14028 = _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].posType;
                                                vec4 _14029 = _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].params;
                                                _14030[0] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].vp[0u]);
                                                _14030[1] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].vp[1u]);
                                                _14030[2] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].vp[2u]);
                                                _14030[3] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].vp[3u]);
                                                _14030[4] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].vp[4u]);
                                                _14030[5] = spvWorkaroundRowMajor(_1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].vp[5u]);
                                                float _11541 = length(i_worldPos - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].posType.xyz);
                                                float _11551 = dot(_14423, i_worldPos - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].posType.xyz) / max(_11541, 9.9999997473787516355514526367188e-05);
                                                vec3 _11569 = i_worldPos + (_14423 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11541) / _14029.z) * sqrt(clamp(1.0 - (_11551 * _11551), 0.0, 1.0)))));
                                                vec3 _11574 = _11569 - _1297.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex].posType.xyz;
                                                vec3 _11485 = _11574;
                                                uint _15047;
                                                if (_14028.w < 0.5)
                                                {
                                                    vec3 _11487 = abs(_11574);
                                                    uint _15048;
                                                    if ((_11487.x >= _11487.y) && (_11487.x >= _11487.z))
                                                    {
                                                        _15048 = (_11485.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _15049;
                                                        if (_11487.y >= _11487.z)
                                                        {
                                                            _15049 = (_11485.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _15049 = (_11485.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _15048 = _15049;
                                                    }
                                                    _15047 = _15048;
                                                }
                                                else
                                                {
                                                    _15047 = 0u;
                                                }
                                                if (_15047 >= uint(_14029.y))
                                                {
                                                    _15058 = 1.0;
                                                    break;
                                                }
                                                vec4 _11488 = vec4(_11569, 1.0) * _14030[_15047];
                                                if (_11488.w <= _14029.x)
                                                {
                                                    _15058 = 1.0;
                                                    break;
                                                }
                                                float _11643 = _11488.x / _11488.w;
                                                float _11648 = _11488.y / _11488.w;
                                                if ((_14028.w >= 0.5) && ((abs(_11643) > 1.0) || (abs(_11648) > 1.0)))
                                                {
                                                    _15058 = 1.0;
                                                    break;
                                                }
                                                int _11668 = int(_14029.z);
                                                int _11680 = clamp(int(roundEven((((clamp(_11643, -1.0, 1.0) * 0.5) + 0.5) * float(_11668)) - 0.5)), 0, _11668 - 1);
                                                int _11692 = clamp(int(roundEven(((0.5 - (clamp(_11648, -1.0, 1.0) * 0.5)) * float(_11668)) - 0.5)), 0, _11668 - 1);
                                                int _11696 = int(_15047) * _11668;
                                                int _11700 = (_11696 + _11668) - 1;
                                                float _11705 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11488.w);
                                                int _11727 = clamp(_11680 + (-1), 0, _11668 - 1);
                                                int _11739 = clamp(clamp(_11692 + (-1), 0, _11668 - 1) + _11696, _11696, _11700);
                                                float _15054;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 0u)
                                                    {
                                                        _15054 = texelFetch(PointShadowMap0, ivec3(_11727, _11739, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 1u)
                                                    {
                                                        _15054 = texelFetch(PointShadowMap1, ivec3(_11727, _11739, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 2u)
                                                    {
                                                        _15054 = texelFetch(PointShadowMap2, ivec3(_11727, _11739, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15054 = texelFetch(PointShadowMap3, ivec3(_11727, _11739, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18113 = clamp(_11680, 0, _11668 - 1);
                                                int _18118 = clamp(clamp(_11692 + (-1), 0, _11668 - 1) + _11696, _11696, _11700);
                                                float _18175;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 0u)
                                                    {
                                                        _18175 = texelFetch(PointShadowMap0, ivec3(_18113, _18118, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 1u)
                                                    {
                                                        _18175 = texelFetch(PointShadowMap1, ivec3(_18113, _18118, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 2u)
                                                    {
                                                        _18175 = texelFetch(PointShadowMap2, ivec3(_18113, _18118, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18175 = texelFetch(PointShadowMap3, ivec3(_18113, _18118, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18194 = clamp(_11680 + 1, 0, _11668 - 1);
                                                int _18199 = clamp(clamp(_11692 + (-1), 0, _11668 - 1) + _11696, _11696, _11700);
                                                float _18256;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 0u)
                                                    {
                                                        _18256 = texelFetch(PointShadowMap0, ivec3(_18194, _18199, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 1u)
                                                    {
                                                        _18256 = texelFetch(PointShadowMap1, ivec3(_18194, _18199, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 2u)
                                                    {
                                                        _18256 = texelFetch(PointShadowMap2, ivec3(_18194, _18199, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18256 = texelFetch(PointShadowMap3, ivec3(_18194, _18199, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18281 = clamp(_11680 + (-1), 0, _11668 - 1);
                                                int _18286 = clamp(clamp(_11692, 0, _11668 - 1) + _11696, _11696, _11700);
                                                float _18343;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 0u)
                                                    {
                                                        _18343 = texelFetch(PointShadowMap0, ivec3(_18281, _18286, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 1u)
                                                    {
                                                        _18343 = texelFetch(PointShadowMap1, ivec3(_18281, _18286, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 2u)
                                                    {
                                                        _18343 = texelFetch(PointShadowMap2, ivec3(_18281, _18286, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18343 = texelFetch(PointShadowMap3, ivec3(_18281, _18286, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18360 = clamp(_11680, 0, _11668 - 1);
                                                int _18365 = clamp(clamp(_11692, 0, _11668 - 1) + _11696, _11696, _11700);
                                                float _18422;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 0u)
                                                    {
                                                        _18422 = texelFetch(PointShadowMap0, ivec3(_18360, _18365, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 1u)
                                                    {
                                                        _18422 = texelFetch(PointShadowMap1, ivec3(_18360, _18365, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 2u)
                                                    {
                                                        _18422 = texelFetch(PointShadowMap2, ivec3(_18360, _18365, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18422 = texelFetch(PointShadowMap3, ivec3(_18360, _18365, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18439 = clamp(_11680 + 1, 0, _11668 - 1);
                                                int _18444 = clamp(clamp(_11692, 0, _11668 - 1) + _11696, _11696, _11700);
                                                float _18501;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 0u)
                                                    {
                                                        _18501 = texelFetch(PointShadowMap0, ivec3(_18439, _18444, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 1u)
                                                    {
                                                        _18501 = texelFetch(PointShadowMap1, ivec3(_18439, _18444, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 2u)
                                                    {
                                                        _18501 = texelFetch(PointShadowMap2, ivec3(_18439, _18444, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18501 = texelFetch(PointShadowMap3, ivec3(_18439, _18444, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18529 = clamp(_11680 + (-1), 0, _11668 - 1);
                                                int _18534 = clamp(clamp(_11692 + 1, 0, _11668 - 1) + _11696, _11696, _11700);
                                                float _18591;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 0u)
                                                    {
                                                        _18591 = texelFetch(PointShadowMap0, ivec3(_18529, _18534, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 1u)
                                                    {
                                                        _18591 = texelFetch(PointShadowMap1, ivec3(_18529, _18534, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 2u)
                                                    {
                                                        _18591 = texelFetch(PointShadowMap2, ivec3(_18529, _18534, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18591 = texelFetch(PointShadowMap3, ivec3(_18529, _18534, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18608 = clamp(_11680, 0, _11668 - 1);
                                                int _18613 = clamp(clamp(_11692 + 1, 0, _11668 - 1) + _11696, _11696, _11700);
                                                float _18670;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 0u)
                                                    {
                                                        _18670 = texelFetch(PointShadowMap0, ivec3(_18608, _18613, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 1u)
                                                    {
                                                        _18670 = texelFetch(PointShadowMap1, ivec3(_18608, _18613, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 2u)
                                                    {
                                                        _18670 = texelFetch(PointShadowMap2, ivec3(_18608, _18613, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18670 = texelFetch(PointShadowMap3, ivec3(_18608, _18613, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _18687 = clamp(_11680 + 1, 0, _11668 - 1);
                                                int _18692 = clamp(clamp(_11692 + 1, 0, _11668 - 1) + _11696, _11696, _11700);
                                                float _18749;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 0u)
                                                    {
                                                        _18749 = texelFetch(PointShadowMap0, ivec3(_18687, _18692, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 1u)
                                                    {
                                                        _18749 = texelFetch(PointShadowMap1, ivec3(_18687, _18692, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 2u)
                                                    {
                                                        _18749 = texelFetch(PointShadowMap2, ivec3(_18687, _18692, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _18749 = texelFetch(PointShadowMap3, ivec3(_18687, _18692, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _15058 = ((((((((float(_15054 >= (_11488.w - _11705)) + ((_18175 >= (_11488.w - _11705)) ? 2.0 : 0.0)) + float(_18256 >= (_11488.w - _11705))) + ((_18343 >= (_11488.w - _11705)) ? 2.0 : 0.0)) + ((_18422 >= (_11488.w - _11705)) ? 4.0 : 0.0)) + ((_18501 >= (_11488.w - _11705)) ? 2.0 : 0.0)) + float(_18591 >= (_11488.w - _11705))) + ((_18670 >= (_11488.w - _11705)) ? 2.0 : 0.0)) + float(_18749 >= (_11488.w - _11705))) * 0.0625;
                                                break;
                                            } while(false);
                                            _15964 = _14985;
                                            _15059 = _15058;
                                            break;
                                        }
                                        if (PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].shadowIndex == 4294967295u)
                                        {
                                            float _14982;
                                            do
                                            {
                                                uint _14967;
                                                _14967 = 0u;
                                                bool _14980;
                                                float _14983;
                                                SPIRV_CROSS_LOOP
                                                for (;;)
                                                {
                                                    if (_14967 < _1297.pointShadowCount)
                                                    {
                                                        if (uint(_1297.PointShadows[_14967].posType.w) != 0u)
                                                        {
                                                            uint _11885 = _14967 + uint(1);
                                                            _14967 = _11885;
                                                            continue;
                                                        }
                                                        vec3 _11871 = _1297.PointShadows[_14967].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].position;
                                                        if (dot(_11871, _11871) > 9.9999999392252902907785028219223e-09)
                                                        {
                                                            uint _11885 = _14967 + uint(1);
                                                            _14967 = _11885;
                                                            continue;
                                                        }
                                                        float _14979;
                                                        do
                                                        {
                                                            if (_4828 < 0.5)
                                                            {
                                                                _14979 = 1.0;
                                                                break;
                                                            }
                                                            vec4 _14018 = _1297.PointShadows[_14967].posType;
                                                            vec4 _14019 = _1297.PointShadows[_14967].params;
                                                            _14020[0] = spvWorkaroundRowMajor(_1297.PointShadows[_14967].vp[0u]);
                                                            _14020[1] = spvWorkaroundRowMajor(_1297.PointShadows[_14967].vp[1u]);
                                                            _14020[2] = spvWorkaroundRowMajor(_1297.PointShadows[_14967].vp[2u]);
                                                            _14020[3] = spvWorkaroundRowMajor(_1297.PointShadows[_14967].vp[3u]);
                                                            _14020[4] = spvWorkaroundRowMajor(_1297.PointShadows[_14967].vp[4u]);
                                                            _14020[5] = spvWorkaroundRowMajor(_1297.PointShadows[_14967].vp[5u]);
                                                            float _11953 = length(i_worldPos - _1297.PointShadows[_14967].posType.xyz);
                                                            float _11963 = dot(_14423, i_worldPos - _1297.PointShadows[_14967].posType.xyz) / max(_11953, 9.9999997473787516355514526367188e-05);
                                                            vec3 _11981 = i_worldPos + (_14423 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11953) / _14019.z) * sqrt(clamp(1.0 - (_11963 * _11963), 0.0, 1.0)))));
                                                            vec3 _11986 = _11981 - _1297.PointShadows[_14967].posType.xyz;
                                                            vec3 _11897 = _11986;
                                                            uint _14968;
                                                            if (_14018.w < 0.5)
                                                            {
                                                                vec3 _11899 = abs(_11986);
                                                                uint _14969;
                                                                if ((_11899.x >= _11899.y) && (_11899.x >= _11899.z))
                                                                {
                                                                    _14969 = (_11897.x > 0.0) ? 0u : 1u;
                                                                }
                                                                else
                                                                {
                                                                    uint _14970;
                                                                    if (_11899.y >= _11899.z)
                                                                    {
                                                                        _14970 = (_11897.y > 0.0) ? 2u : 3u;
                                                                    }
                                                                    else
                                                                    {
                                                                        _14970 = (_11897.z > 0.0) ? 4u : 5u;
                                                                    }
                                                                    _14969 = _14970;
                                                                }
                                                                _14968 = _14969;
                                                            }
                                                            else
                                                            {
                                                                _14968 = 0u;
                                                            }
                                                            if (_14968 >= uint(_14019.y))
                                                            {
                                                                _14979 = 1.0;
                                                                break;
                                                            }
                                                            vec4 _11900 = vec4(_11981, 1.0) * _14020[_14968];
                                                            if (_11900.w <= _14019.x)
                                                            {
                                                                _14979 = 1.0;
                                                                break;
                                                            }
                                                            float _12055 = _11900.x / _11900.w;
                                                            float _12060 = _11900.y / _11900.w;
                                                            if ((_14018.w >= 0.5) && ((abs(_12055) > 1.0) || (abs(_12060) > 1.0)))
                                                            {
                                                                _14979 = 1.0;
                                                                break;
                                                            }
                                                            int _12080 = int(_14019.z);
                                                            int _12092 = clamp(int(roundEven((((clamp(_12055, -1.0, 1.0) * 0.5) + 0.5) * float(_12080)) - 0.5)), 0, _12080 - 1);
                                                            int _12104 = clamp(int(roundEven(((0.5 - (clamp(_12060, -1.0, 1.0) * 0.5)) * float(_12080)) - 0.5)), 0, _12080 - 1);
                                                            int _12108 = int(_14968) * _12080;
                                                            int _12112 = (_12108 + _12080) - 1;
                                                            float _12117 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11900.w);
                                                            int _12139 = clamp(_12092 + (-1), 0, _12080 - 1);
                                                            int _12151 = clamp(clamp(_12104 + (-1), 0, _12080 - 1) + _12108, _12108, _12112);
                                                            float _14975;
                                                            do
                                                            {
                                                                if (_14967 == 0u)
                                                                {
                                                                    _14975 = texelFetch(PointShadowMap0, ivec3(_12139, _12151, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 1u)
                                                                {
                                                                    _14975 = texelFetch(PointShadowMap1, ivec3(_12139, _12151, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 2u)
                                                                {
                                                                    _14975 = texelFetch(PointShadowMap2, ivec3(_12139, _12151, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _14975 = texelFetch(PointShadowMap3, ivec3(_12139, _12151, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17455 = clamp(_12092, 0, _12080 - 1);
                                                            int _17460 = clamp(clamp(_12104 + (-1), 0, _12080 - 1) + _12108, _12108, _12112);
                                                            float _17517;
                                                            do
                                                            {
                                                                if (_14967 == 0u)
                                                                {
                                                                    _17517 = texelFetch(PointShadowMap0, ivec3(_17455, _17460, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 1u)
                                                                {
                                                                    _17517 = texelFetch(PointShadowMap1, ivec3(_17455, _17460, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 2u)
                                                                {
                                                                    _17517 = texelFetch(PointShadowMap2, ivec3(_17455, _17460, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17517 = texelFetch(PointShadowMap3, ivec3(_17455, _17460, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17536 = clamp(_12092 + 1, 0, _12080 - 1);
                                                            int _17541 = clamp(clamp(_12104 + (-1), 0, _12080 - 1) + _12108, _12108, _12112);
                                                            float _17598;
                                                            do
                                                            {
                                                                if (_14967 == 0u)
                                                                {
                                                                    _17598 = texelFetch(PointShadowMap0, ivec3(_17536, _17541, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 1u)
                                                                {
                                                                    _17598 = texelFetch(PointShadowMap1, ivec3(_17536, _17541, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 2u)
                                                                {
                                                                    _17598 = texelFetch(PointShadowMap2, ivec3(_17536, _17541, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17598 = texelFetch(PointShadowMap3, ivec3(_17536, _17541, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17623 = clamp(_12092 + (-1), 0, _12080 - 1);
                                                            int _17628 = clamp(clamp(_12104, 0, _12080 - 1) + _12108, _12108, _12112);
                                                            float _17685;
                                                            do
                                                            {
                                                                if (_14967 == 0u)
                                                                {
                                                                    _17685 = texelFetch(PointShadowMap0, ivec3(_17623, _17628, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 1u)
                                                                {
                                                                    _17685 = texelFetch(PointShadowMap1, ivec3(_17623, _17628, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 2u)
                                                                {
                                                                    _17685 = texelFetch(PointShadowMap2, ivec3(_17623, _17628, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17685 = texelFetch(PointShadowMap3, ivec3(_17623, _17628, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17702 = clamp(_12092, 0, _12080 - 1);
                                                            int _17707 = clamp(clamp(_12104, 0, _12080 - 1) + _12108, _12108, _12112);
                                                            float _17764;
                                                            do
                                                            {
                                                                if (_14967 == 0u)
                                                                {
                                                                    _17764 = texelFetch(PointShadowMap0, ivec3(_17702, _17707, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 1u)
                                                                {
                                                                    _17764 = texelFetch(PointShadowMap1, ivec3(_17702, _17707, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 2u)
                                                                {
                                                                    _17764 = texelFetch(PointShadowMap2, ivec3(_17702, _17707, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17764 = texelFetch(PointShadowMap3, ivec3(_17702, _17707, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17781 = clamp(_12092 + 1, 0, _12080 - 1);
                                                            int _17786 = clamp(clamp(_12104, 0, _12080 - 1) + _12108, _12108, _12112);
                                                            float _17843;
                                                            do
                                                            {
                                                                if (_14967 == 0u)
                                                                {
                                                                    _17843 = texelFetch(PointShadowMap0, ivec3(_17781, _17786, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 1u)
                                                                {
                                                                    _17843 = texelFetch(PointShadowMap1, ivec3(_17781, _17786, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 2u)
                                                                {
                                                                    _17843 = texelFetch(PointShadowMap2, ivec3(_17781, _17786, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17843 = texelFetch(PointShadowMap3, ivec3(_17781, _17786, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17871 = clamp(_12092 + (-1), 0, _12080 - 1);
                                                            int _17876 = clamp(clamp(_12104 + 1, 0, _12080 - 1) + _12108, _12108, _12112);
                                                            float _17933;
                                                            do
                                                            {
                                                                if (_14967 == 0u)
                                                                {
                                                                    _17933 = texelFetch(PointShadowMap0, ivec3(_17871, _17876, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 1u)
                                                                {
                                                                    _17933 = texelFetch(PointShadowMap1, ivec3(_17871, _17876, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 2u)
                                                                {
                                                                    _17933 = texelFetch(PointShadowMap2, ivec3(_17871, _17876, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _17933 = texelFetch(PointShadowMap3, ivec3(_17871, _17876, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _17950 = clamp(_12092, 0, _12080 - 1);
                                                            int _17955 = clamp(clamp(_12104 + 1, 0, _12080 - 1) + _12108, _12108, _12112);
                                                            float _18012;
                                                            do
                                                            {
                                                                if (_14967 == 0u)
                                                                {
                                                                    _18012 = texelFetch(PointShadowMap0, ivec3(_17950, _17955, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 1u)
                                                                {
                                                                    _18012 = texelFetch(PointShadowMap1, ivec3(_17950, _17955, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 2u)
                                                                {
                                                                    _18012 = texelFetch(PointShadowMap2, ivec3(_17950, _17955, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _18012 = texelFetch(PointShadowMap3, ivec3(_17950, _17955, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _18029 = clamp(_12092 + 1, 0, _12080 - 1);
                                                            int _18034 = clamp(clamp(_12104 + 1, 0, _12080 - 1) + _12108, _12108, _12112);
                                                            float _18091;
                                                            do
                                                            {
                                                                if (_14967 == 0u)
                                                                {
                                                                    _18091 = texelFetch(PointShadowMap0, ivec3(_18029, _18034, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 1u)
                                                                {
                                                                    _18091 = texelFetch(PointShadowMap1, ivec3(_18029, _18034, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14967 == 2u)
                                                                {
                                                                    _18091 = texelFetch(PointShadowMap2, ivec3(_18029, _18034, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _18091 = texelFetch(PointShadowMap3, ivec3(_18029, _18034, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            _14979 = ((((((((float(_14975 >= (_11900.w - _12117)) + ((_17517 >= (_11900.w - _12117)) ? 2.0 : 0.0)) + float(_17598 >= (_11900.w - _12117))) + ((_17685 >= (_11900.w - _12117)) ? 2.0 : 0.0)) + ((_17764 >= (_11900.w - _12117)) ? 4.0 : 0.0)) + ((_17843 >= (_11900.w - _12117)) ? 2.0 : 0.0)) + float(_17933 >= (_11900.w - _12117))) + ((_18012 >= (_11900.w - _12117)) ? 2.0 : 0.0)) + float(_18091 >= (_11900.w - _12117))) * 0.0625;
                                                            break;
                                                        } while(false);
                                                        _14983 = _14979;
                                                        _14980 = true;
                                                        break;
                                                    }
                                                    else
                                                    {
                                                        _14983 = _14985;
                                                        _14980 = false;
                                                        break;
                                                    }
                                                }
                                                if (_14980)
                                                {
                                                    _14982 = _14983;
                                                    break;
                                                }
                                                _14982 = 1.0;
                                                break;
                                            } while(false);
                                            _15964 = _14982;
                                            _15059 = _14982;
                                            break;
                                        }
                                        _15964 = _14985;
                                        _15059 = 1.0;
                                        break;
                                    } while(false);
                                    vec3 _5391 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5323]].intensity) * _11441) * (((_5208 > 0.001000000047497451305389404296875) && (_4828 > 0.5)) ? _15059 : 1.0);
                                    vec3 _15098;
                                    if (_5208 > 0.001000000047497451305389404296875)
                                    {
                                        vec3 _12319 = _5360 + (_14423 * _5214);
                                        float _12322 = dot(_12319, _12319);
                                        vec3 _12328 = _12319 * inversesqrt(_12322);
                                        bvec3 _12330 = bvec3(_12322 > 9.9999999392252902907785028219223e-09);
                                        _15098 = ((((_5391 * _14425) * _5205) * pow(clamp(dot(_4935, -vec3(_12330.x ? _12328.x : _5360.x, _12330.y ? _12328.y : _5360.y, _12330.z ? _12328.z : _5360.z)), 0.0, 1.0), max(_5217, 0.5))) * max(_5208, 0.0)) * exp(-max(_5211, 0.0));
                                    }
                                    else
                                    {
                                        _15098 = vec3(0.0);
                                    }
                                    float _12286 = dot(_14423, _5360);
                                    _15962 = _15964;
                                    _15782 = _14779 + (_15098 + ((((_5391 * _14425) * _5205) * ((max(0.0, (_12286 + _5222) / (1.0 + _5222)) - max(0.0, _12286)) * 0.3183098733425140380859375)) * 0.5));
                                }
                                else
                                {
                                    _15962 = _14985;
                                    _15782 = _14779;
                                }
                                _15961 = _15962;
                                _15877 = _14829;
                                _15781 = _15782;
                            }
                            else
                            {
                                uint _5410 = LightIndexList_1._data[_5323] - _1743.ClusterGridData.numPointLights;
                                vec3 _5437 = SpotLightsBuffer_1._data[_5410].position - i_worldPos;
                                float _5439 = length(_5437);
                                vec3 _5444 = _5437 / vec3(max(_5439, 9.9999997473787516355514526367188e-05));
                                float _12362 = _5439 / SpotLightsBuffer_1._data[_5410].radius;
                                float _12365 = _12362 * _12362;
                                float _12370 = clamp(1.0 - (_12365 * _12365), 0.0, 1.0);
                                float _12387 = clamp((dot(-_5444, SpotLightsBuffer_1._data[_5410].direction) * SpotLightsBuffer_1._data[_5410].spotScale) + SpotLightsBuffer_1._data[_5410].spotOffset, 0.0, 1.0);
                                float _5460 = ((_12370 * _12370) / max(_5439 * _5439, 9.9999997473787516355514526367188e-05)) * (_12387 * _12387);
                                vec3 _15783;
                                float _15899;
                                if (_5460 > 0.0)
                                {
                                    float _14904;
                                    float _15901;
                                    do
                                    {
                                        if (SpotLightsBuffer_1._data[_5410].shadowIndex < _1297.pointShadowCount)
                                        {
                                            float _14903;
                                            do
                                            {
                                                if (_4828 < 0.5)
                                                {
                                                    _14903 = 1.0;
                                                    break;
                                                }
                                                vec4 _14008 = _1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].posType;
                                                vec4 _14009 = _1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].params;
                                                _14010[0] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].vp[0u]);
                                                _14010[1] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].vp[1u]);
                                                _14010[2] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].vp[2u]);
                                                _14010[3] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].vp[3u]);
                                                _14010[4] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].vp[4u]);
                                                _14010[5] = spvWorkaroundRowMajor(_1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].vp[5u]);
                                                float _12490 = length(i_worldPos - _1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].posType.xyz);
                                                float _12500 = dot(_14423, i_worldPos - _1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].posType.xyz) / max(_12490, 9.9999997473787516355514526367188e-05);
                                                vec3 _12518 = i_worldPos + (_14423 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _12490) / _14009.z) * sqrt(clamp(1.0 - (_12500 * _12500), 0.0, 1.0)))));
                                                vec3 _12523 = _12518 - _1297.PointShadows[SpotLightsBuffer_1._data[_5410].shadowIndex].posType.xyz;
                                                vec3 _12434 = _12523;
                                                uint _14892;
                                                if (_14008.w < 0.5)
                                                {
                                                    vec3 _12436 = abs(_12523);
                                                    uint _14893;
                                                    if ((_12436.x >= _12436.y) && (_12436.x >= _12436.z))
                                                    {
                                                        _14893 = (_12434.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _14894;
                                                        if (_12436.y >= _12436.z)
                                                        {
                                                            _14894 = (_12434.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _14894 = (_12434.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _14893 = _14894;
                                                    }
                                                    _14892 = _14893;
                                                }
                                                else
                                                {
                                                    _14892 = 0u;
                                                }
                                                if (_14892 >= uint(_14009.y))
                                                {
                                                    _14903 = 1.0;
                                                    break;
                                                }
                                                vec4 _12437 = vec4(_12518, 1.0) * _14010[_14892];
                                                if (_12437.w <= _14009.x)
                                                {
                                                    _14903 = 1.0;
                                                    break;
                                                }
                                                float _12592 = _12437.x / _12437.w;
                                                float _12597 = _12437.y / _12437.w;
                                                if ((_14008.w >= 0.5) && ((abs(_12592) > 1.0) || (abs(_12597) > 1.0)))
                                                {
                                                    _14903 = 1.0;
                                                    break;
                                                }
                                                int _12617 = int(_14009.z);
                                                int _12629 = clamp(int(roundEven((((clamp(_12592, -1.0, 1.0) * 0.5) + 0.5) * float(_12617)) - 0.5)), 0, _12617 - 1);
                                                int _12641 = clamp(int(roundEven(((0.5 - (clamp(_12597, -1.0, 1.0) * 0.5)) * float(_12617)) - 0.5)), 0, _12617 - 1);
                                                int _12645 = int(_14892) * _12617;
                                                int _12649 = (_12645 + _12617) - 1;
                                                float _12654 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _12437.w);
                                                int _12676 = clamp(_12629 + (-1), 0, _12617 - 1);
                                                int _12688 = clamp(clamp(_12641 + (-1), 0, _12617 - 1) + _12645, _12645, _12649);
                                                float _14899;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 0u)
                                                    {
                                                        _14899 = texelFetch(PointShadowMap0, ivec3(_12676, _12688, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 1u)
                                                    {
                                                        _14899 = texelFetch(PointShadowMap1, ivec3(_12676, _12688, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 2u)
                                                    {
                                                        _14899 = texelFetch(PointShadowMap2, ivec3(_12676, _12688, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14899 = texelFetch(PointShadowMap3, ivec3(_12676, _12688, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _16797 = clamp(_12629, 0, _12617 - 1);
                                                int _16802 = clamp(clamp(_12641 + (-1), 0, _12617 - 1) + _12645, _12645, _12649);
                                                float _16859;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 0u)
                                                    {
                                                        _16859 = texelFetch(PointShadowMap0, ivec3(_16797, _16802, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 1u)
                                                    {
                                                        _16859 = texelFetch(PointShadowMap1, ivec3(_16797, _16802, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 2u)
                                                    {
                                                        _16859 = texelFetch(PointShadowMap2, ivec3(_16797, _16802, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16859 = texelFetch(PointShadowMap3, ivec3(_16797, _16802, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _16878 = clamp(_12629 + 1, 0, _12617 - 1);
                                                int _16883 = clamp(clamp(_12641 + (-1), 0, _12617 - 1) + _12645, _12645, _12649);
                                                float _16940;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 0u)
                                                    {
                                                        _16940 = texelFetch(PointShadowMap0, ivec3(_16878, _16883, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 1u)
                                                    {
                                                        _16940 = texelFetch(PointShadowMap1, ivec3(_16878, _16883, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 2u)
                                                    {
                                                        _16940 = texelFetch(PointShadowMap2, ivec3(_16878, _16883, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16940 = texelFetch(PointShadowMap3, ivec3(_16878, _16883, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _16965 = clamp(_12629 + (-1), 0, _12617 - 1);
                                                int _16970 = clamp(clamp(_12641, 0, _12617 - 1) + _12645, _12645, _12649);
                                                float _17027;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 0u)
                                                    {
                                                        _17027 = texelFetch(PointShadowMap0, ivec3(_16965, _16970, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 1u)
                                                    {
                                                        _17027 = texelFetch(PointShadowMap1, ivec3(_16965, _16970, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 2u)
                                                    {
                                                        _17027 = texelFetch(PointShadowMap2, ivec3(_16965, _16970, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17027 = texelFetch(PointShadowMap3, ivec3(_16965, _16970, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17044 = clamp(_12629, 0, _12617 - 1);
                                                int _17049 = clamp(clamp(_12641, 0, _12617 - 1) + _12645, _12645, _12649);
                                                float _17106;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 0u)
                                                    {
                                                        _17106 = texelFetch(PointShadowMap0, ivec3(_17044, _17049, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 1u)
                                                    {
                                                        _17106 = texelFetch(PointShadowMap1, ivec3(_17044, _17049, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 2u)
                                                    {
                                                        _17106 = texelFetch(PointShadowMap2, ivec3(_17044, _17049, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17106 = texelFetch(PointShadowMap3, ivec3(_17044, _17049, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17123 = clamp(_12629 + 1, 0, _12617 - 1);
                                                int _17128 = clamp(clamp(_12641, 0, _12617 - 1) + _12645, _12645, _12649);
                                                float _17185;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 0u)
                                                    {
                                                        _17185 = texelFetch(PointShadowMap0, ivec3(_17123, _17128, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 1u)
                                                    {
                                                        _17185 = texelFetch(PointShadowMap1, ivec3(_17123, _17128, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 2u)
                                                    {
                                                        _17185 = texelFetch(PointShadowMap2, ivec3(_17123, _17128, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17185 = texelFetch(PointShadowMap3, ivec3(_17123, _17128, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17213 = clamp(_12629 + (-1), 0, _12617 - 1);
                                                int _17218 = clamp(clamp(_12641 + 1, 0, _12617 - 1) + _12645, _12645, _12649);
                                                float _17275;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 0u)
                                                    {
                                                        _17275 = texelFetch(PointShadowMap0, ivec3(_17213, _17218, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 1u)
                                                    {
                                                        _17275 = texelFetch(PointShadowMap1, ivec3(_17213, _17218, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 2u)
                                                    {
                                                        _17275 = texelFetch(PointShadowMap2, ivec3(_17213, _17218, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17275 = texelFetch(PointShadowMap3, ivec3(_17213, _17218, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17292 = clamp(_12629, 0, _12617 - 1);
                                                int _17297 = clamp(clamp(_12641 + 1, 0, _12617 - 1) + _12645, _12645, _12649);
                                                float _17354;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 0u)
                                                    {
                                                        _17354 = texelFetch(PointShadowMap0, ivec3(_17292, _17297, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 1u)
                                                    {
                                                        _17354 = texelFetch(PointShadowMap1, ivec3(_17292, _17297, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 2u)
                                                    {
                                                        _17354 = texelFetch(PointShadowMap2, ivec3(_17292, _17297, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17354 = texelFetch(PointShadowMap3, ivec3(_17292, _17297, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _17371 = clamp(_12629 + 1, 0, _12617 - 1);
                                                int _17376 = clamp(clamp(_12641 + 1, 0, _12617 - 1) + _12645, _12645, _12649);
                                                float _17433;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 0u)
                                                    {
                                                        _17433 = texelFetch(PointShadowMap0, ivec3(_17371, _17376, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 1u)
                                                    {
                                                        _17433 = texelFetch(PointShadowMap1, ivec3(_17371, _17376, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5410].shadowIndex == 2u)
                                                    {
                                                        _17433 = texelFetch(PointShadowMap2, ivec3(_17371, _17376, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _17433 = texelFetch(PointShadowMap3, ivec3(_17371, _17376, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _14903 = ((((((((float(_14899 >= (_12437.w - _12654)) + ((_16859 >= (_12437.w - _12654)) ? 2.0 : 0.0)) + float(_16940 >= (_12437.w - _12654))) + ((_17027 >= (_12437.w - _12654)) ? 2.0 : 0.0)) + ((_17106 >= (_12437.w - _12654)) ? 4.0 : 0.0)) + ((_17185 >= (_12437.w - _12654)) ? 2.0 : 0.0)) + float(_17275 >= (_12437.w - _12654))) + ((_17354 >= (_12437.w - _12654)) ? 2.0 : 0.0)) + float(_17433 >= (_12437.w - _12654))) * 0.0625;
                                                break;
                                            } while(false);
                                            _15901 = _14829;
                                            _14904 = _14903;
                                            break;
                                        }
                                        if (SpotLightsBuffer_1._data[_5410].shadowIndex == 4294967295u)
                                        {
                                            float _14826;
                                            do
                                            {
                                                uint _14811;
                                                _14811 = 0u;
                                                bool _14824;
                                                float _14827;
                                                SPIRV_CROSS_LOOP
                                                for (;;)
                                                {
                                                    if (_14811 < _1297.pointShadowCount)
                                                    {
                                                        if (uint(_1297.PointShadows[_14811].posType.w) != 1u)
                                                        {
                                                            uint _12834 = _14811 + uint(1);
                                                            _14811 = _12834;
                                                            continue;
                                                        }
                                                        vec3 _12820 = _1297.PointShadows[_14811].posType.xyz - SpotLightsBuffer_1._data[_5410].position;
                                                        if (dot(_12820, _12820) > 9.9999999392252902907785028219223e-09)
                                                        {
                                                            uint _12834 = _14811 + uint(1);
                                                            _14811 = _12834;
                                                            continue;
                                                        }
                                                        float _14823;
                                                        do
                                                        {
                                                            if (_4828 < 0.5)
                                                            {
                                                                _14823 = 1.0;
                                                                break;
                                                            }
                                                            vec4 _13998 = _1297.PointShadows[_14811].posType;
                                                            vec4 _13999 = _1297.PointShadows[_14811].params;
                                                            _14000[0] = spvWorkaroundRowMajor(_1297.PointShadows[_14811].vp[0u]);
                                                            _14000[1] = spvWorkaroundRowMajor(_1297.PointShadows[_14811].vp[1u]);
                                                            _14000[2] = spvWorkaroundRowMajor(_1297.PointShadows[_14811].vp[2u]);
                                                            _14000[3] = spvWorkaroundRowMajor(_1297.PointShadows[_14811].vp[3u]);
                                                            _14000[4] = spvWorkaroundRowMajor(_1297.PointShadows[_14811].vp[4u]);
                                                            _14000[5] = spvWorkaroundRowMajor(_1297.PointShadows[_14811].vp[5u]);
                                                            float _12902 = length(i_worldPos - _1297.PointShadows[_14811].posType.xyz);
                                                            float _12912 = dot(_14423, i_worldPos - _1297.PointShadows[_14811].posType.xyz) / max(_12902, 9.9999997473787516355514526367188e-05);
                                                            vec3 _12930 = i_worldPos + (_14423 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _12902) / _13999.z) * sqrt(clamp(1.0 - (_12912 * _12912), 0.0, 1.0)))));
                                                            vec3 _12935 = _12930 - _1297.PointShadows[_14811].posType.xyz;
                                                            vec3 _12846 = _12935;
                                                            uint _14812;
                                                            if (_13998.w < 0.5)
                                                            {
                                                                vec3 _12848 = abs(_12935);
                                                                uint _14813;
                                                                if ((_12848.x >= _12848.y) && (_12848.x >= _12848.z))
                                                                {
                                                                    _14813 = (_12846.x > 0.0) ? 0u : 1u;
                                                                }
                                                                else
                                                                {
                                                                    uint _14814;
                                                                    if (_12848.y >= _12848.z)
                                                                    {
                                                                        _14814 = (_12846.y > 0.0) ? 2u : 3u;
                                                                    }
                                                                    else
                                                                    {
                                                                        _14814 = (_12846.z > 0.0) ? 4u : 5u;
                                                                    }
                                                                    _14813 = _14814;
                                                                }
                                                                _14812 = _14813;
                                                            }
                                                            else
                                                            {
                                                                _14812 = 0u;
                                                            }
                                                            if (_14812 >= uint(_13999.y))
                                                            {
                                                                _14823 = 1.0;
                                                                break;
                                                            }
                                                            vec4 _12849 = vec4(_12930, 1.0) * _14000[_14812];
                                                            if (_12849.w <= _13999.x)
                                                            {
                                                                _14823 = 1.0;
                                                                break;
                                                            }
                                                            float _13004 = _12849.x / _12849.w;
                                                            float _13009 = _12849.y / _12849.w;
                                                            if ((_13998.w >= 0.5) && ((abs(_13004) > 1.0) || (abs(_13009) > 1.0)))
                                                            {
                                                                _14823 = 1.0;
                                                                break;
                                                            }
                                                            int _13029 = int(_13999.z);
                                                            int _13041 = clamp(int(roundEven((((clamp(_13004, -1.0, 1.0) * 0.5) + 0.5) * float(_13029)) - 0.5)), 0, _13029 - 1);
                                                            int _13053 = clamp(int(roundEven(((0.5 - (clamp(_13009, -1.0, 1.0) * 0.5)) * float(_13029)) - 0.5)), 0, _13029 - 1);
                                                            int _13057 = int(_14812) * _13029;
                                                            int _13061 = (_13057 + _13029) - 1;
                                                            float _13066 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _12849.w);
                                                            int _13088 = clamp(_13041 + (-1), 0, _13029 - 1);
                                                            int _13100 = clamp(clamp(_13053 + (-1), 0, _13029 - 1) + _13057, _13057, _13061);
                                                            float _14819;
                                                            do
                                                            {
                                                                if (_14811 == 0u)
                                                                {
                                                                    _14819 = texelFetch(PointShadowMap0, ivec3(_13088, _13100, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 1u)
                                                                {
                                                                    _14819 = texelFetch(PointShadowMap1, ivec3(_13088, _13100, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 2u)
                                                                {
                                                                    _14819 = texelFetch(PointShadowMap2, ivec3(_13088, _13100, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _14819 = texelFetch(PointShadowMap3, ivec3(_13088, _13100, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16139 = clamp(_13041, 0, _13029 - 1);
                                                            int _16144 = clamp(clamp(_13053 + (-1), 0, _13029 - 1) + _13057, _13057, _13061);
                                                            float _16201;
                                                            do
                                                            {
                                                                if (_14811 == 0u)
                                                                {
                                                                    _16201 = texelFetch(PointShadowMap0, ivec3(_16139, _16144, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 1u)
                                                                {
                                                                    _16201 = texelFetch(PointShadowMap1, ivec3(_16139, _16144, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 2u)
                                                                {
                                                                    _16201 = texelFetch(PointShadowMap2, ivec3(_16139, _16144, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16201 = texelFetch(PointShadowMap3, ivec3(_16139, _16144, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16220 = clamp(_13041 + 1, 0, _13029 - 1);
                                                            int _16225 = clamp(clamp(_13053 + (-1), 0, _13029 - 1) + _13057, _13057, _13061);
                                                            float _16282;
                                                            do
                                                            {
                                                                if (_14811 == 0u)
                                                                {
                                                                    _16282 = texelFetch(PointShadowMap0, ivec3(_16220, _16225, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 1u)
                                                                {
                                                                    _16282 = texelFetch(PointShadowMap1, ivec3(_16220, _16225, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 2u)
                                                                {
                                                                    _16282 = texelFetch(PointShadowMap2, ivec3(_16220, _16225, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16282 = texelFetch(PointShadowMap3, ivec3(_16220, _16225, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16307 = clamp(_13041 + (-1), 0, _13029 - 1);
                                                            int _16312 = clamp(clamp(_13053, 0, _13029 - 1) + _13057, _13057, _13061);
                                                            float _16369;
                                                            do
                                                            {
                                                                if (_14811 == 0u)
                                                                {
                                                                    _16369 = texelFetch(PointShadowMap0, ivec3(_16307, _16312, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 1u)
                                                                {
                                                                    _16369 = texelFetch(PointShadowMap1, ivec3(_16307, _16312, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 2u)
                                                                {
                                                                    _16369 = texelFetch(PointShadowMap2, ivec3(_16307, _16312, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16369 = texelFetch(PointShadowMap3, ivec3(_16307, _16312, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16386 = clamp(_13041, 0, _13029 - 1);
                                                            int _16391 = clamp(clamp(_13053, 0, _13029 - 1) + _13057, _13057, _13061);
                                                            float _16448;
                                                            do
                                                            {
                                                                if (_14811 == 0u)
                                                                {
                                                                    _16448 = texelFetch(PointShadowMap0, ivec3(_16386, _16391, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 1u)
                                                                {
                                                                    _16448 = texelFetch(PointShadowMap1, ivec3(_16386, _16391, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 2u)
                                                                {
                                                                    _16448 = texelFetch(PointShadowMap2, ivec3(_16386, _16391, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16448 = texelFetch(PointShadowMap3, ivec3(_16386, _16391, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16465 = clamp(_13041 + 1, 0, _13029 - 1);
                                                            int _16470 = clamp(clamp(_13053, 0, _13029 - 1) + _13057, _13057, _13061);
                                                            float _16527;
                                                            do
                                                            {
                                                                if (_14811 == 0u)
                                                                {
                                                                    _16527 = texelFetch(PointShadowMap0, ivec3(_16465, _16470, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 1u)
                                                                {
                                                                    _16527 = texelFetch(PointShadowMap1, ivec3(_16465, _16470, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 2u)
                                                                {
                                                                    _16527 = texelFetch(PointShadowMap2, ivec3(_16465, _16470, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16527 = texelFetch(PointShadowMap3, ivec3(_16465, _16470, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16555 = clamp(_13041 + (-1), 0, _13029 - 1);
                                                            int _16560 = clamp(clamp(_13053 + 1, 0, _13029 - 1) + _13057, _13057, _13061);
                                                            float _16617;
                                                            do
                                                            {
                                                                if (_14811 == 0u)
                                                                {
                                                                    _16617 = texelFetch(PointShadowMap0, ivec3(_16555, _16560, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 1u)
                                                                {
                                                                    _16617 = texelFetch(PointShadowMap1, ivec3(_16555, _16560, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 2u)
                                                                {
                                                                    _16617 = texelFetch(PointShadowMap2, ivec3(_16555, _16560, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16617 = texelFetch(PointShadowMap3, ivec3(_16555, _16560, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16634 = clamp(_13041, 0, _13029 - 1);
                                                            int _16639 = clamp(clamp(_13053 + 1, 0, _13029 - 1) + _13057, _13057, _13061);
                                                            float _16696;
                                                            do
                                                            {
                                                                if (_14811 == 0u)
                                                                {
                                                                    _16696 = texelFetch(PointShadowMap0, ivec3(_16634, _16639, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 1u)
                                                                {
                                                                    _16696 = texelFetch(PointShadowMap1, ivec3(_16634, _16639, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 2u)
                                                                {
                                                                    _16696 = texelFetch(PointShadowMap2, ivec3(_16634, _16639, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16696 = texelFetch(PointShadowMap3, ivec3(_16634, _16639, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            int _16713 = clamp(_13041 + 1, 0, _13029 - 1);
                                                            int _16718 = clamp(clamp(_13053 + 1, 0, _13029 - 1) + _13057, _13057, _13061);
                                                            float _16775;
                                                            do
                                                            {
                                                                if (_14811 == 0u)
                                                                {
                                                                    _16775 = texelFetch(PointShadowMap0, ivec3(_16713, _16718, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 1u)
                                                                {
                                                                    _16775 = texelFetch(PointShadowMap1, ivec3(_16713, _16718, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                if (_14811 == 2u)
                                                                {
                                                                    _16775 = texelFetch(PointShadowMap2, ivec3(_16713, _16718, 0).xy, 0).x;
                                                                    break;
                                                                }
                                                                _16775 = texelFetch(PointShadowMap3, ivec3(_16713, _16718, 0).xy, 0).x;
                                                                break;
                                                            } while(false);
                                                            _14823 = ((((((((float(_14819 >= (_12849.w - _13066)) + ((_16201 >= (_12849.w - _13066)) ? 2.0 : 0.0)) + float(_16282 >= (_12849.w - _13066))) + ((_16369 >= (_12849.w - _13066)) ? 2.0 : 0.0)) + ((_16448 >= (_12849.w - _13066)) ? 4.0 : 0.0)) + ((_16527 >= (_12849.w - _13066)) ? 2.0 : 0.0)) + float(_16617 >= (_12849.w - _13066))) + ((_16696 >= (_12849.w - _13066)) ? 2.0 : 0.0)) + float(_16775 >= (_12849.w - _13066))) * 0.0625;
                                                            break;
                                                        } while(false);
                                                        _14827 = _14823;
                                                        _14824 = true;
                                                        break;
                                                    }
                                                    else
                                                    {
                                                        _14827 = _14829;
                                                        _14824 = false;
                                                        break;
                                                    }
                                                }
                                                if (_14824)
                                                {
                                                    _14826 = _14827;
                                                    break;
                                                }
                                                _14826 = 1.0;
                                                break;
                                            } while(false);
                                            _15901 = _14826;
                                            _14904 = _14826;
                                            break;
                                        }
                                        _15901 = _14829;
                                        _14904 = 1.0;
                                        break;
                                    } while(false);
                                    vec3 _5487 = ((SpotLightsBuffer_1._data[_5410].color * SpotLightsBuffer_1._data[_5410].intensity) * _5460) * (((_5208 > 0.001000000047497451305389404296875) && (_4828 > 0.5)) ? _14904 : 1.0);
                                    vec3 _14946;
                                    if (_5208 > 0.001000000047497451305389404296875)
                                    {
                                        vec3 _13268 = _5444 + (_14423 * _5214);
                                        float _13271 = dot(_13268, _13268);
                                        vec3 _13277 = _13268 * inversesqrt(_13271);
                                        bvec3 _13279 = bvec3(_13271 > 9.9999999392252902907785028219223e-09);
                                        _14946 = ((((_5487 * _14425) * _5205) * pow(clamp(dot(_4935, -vec3(_13279.x ? _13277.x : _5444.x, _13279.y ? _13277.y : _5444.y, _13279.z ? _13277.z : _5444.z)), 0.0, 1.0), max(_5217, 0.5))) * max(_5208, 0.0)) * exp(-max(_5211, 0.0));
                                    }
                                    else
                                    {
                                        _14946 = vec3(0.0);
                                    }
                                    float _13235 = dot(_14423, _5444);
                                    _15899 = _15901;
                                    _15783 = _14779 + (_14946 + ((((_5487 * _14425) * _5205) * ((max(0.0, (_13235 + _5222) / (1.0 + _5222)) - max(0.0, _13235)) * 0.3183098733425140380859375)) * 0.5));
                                }
                                else
                                {
                                    _15899 = _14829;
                                    _15783 = _14779;
                                }
                                _15961 = _14985;
                                _15877 = _15899;
                                _15781 = _15783;
                            }
                        }
                        _15167 = _5131 + (_14779 * _5225);
                    }
                    else
                    {
                        _15167 = _5131;
                    }
                    _15166 = _15167;
                }
                else
                {
                    _15166 = _5131;
                }
                _15165 = _15166;
            }
            _15164 = _15165;
        }
        else
        {
            vec3 _15168;
            if (((i_sssH.w > 0.5) || ((_4757 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
            {
                vec3 _5532 = -_1692.SunLight.direction;
                bvec3 _5533 = bvec3(_1682.Globals.hasSun != 0u);
                vec3 _5542 = _1692.SunLight.color * _1692.SunLight.intensity;
                bvec3 _5543 = bvec3(_1682.Globals.hasSun != 0u);
                vec3 _14622;
                do
                {
                    float _13323 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                    if (_13323 <= 0.001000000047497451305389404296875)
                    {
                        _14622 = _5131;
                        break;
                    }
                    float _13337 = clamp(i_sssS.w, 0.0, 1.0);
                    float _13356 = clamp(min(clamp((dot(_14423, vec3(_5533.x ? _5532.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5533.y ? _5532.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5533.z ? _5532.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _13337) / (1.0 + _13337), 0.0, 1.0), clamp(dot(_5131, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_14425 * vec3(_5543.x ? _5542.x : vec3(1.0).x, _5543.y ? _5542.y : vec3(1.0).y, _5543.z ? _5542.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_13337 * 0.1500000059604644775390625)), 0.0, 1.0);
                    vec3 _13364 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_13356 * 2.0));
                    vec3 _13371 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_13356 - 0.5) * 2.0));
                    bvec3 _13372 = bvec3(_13356 < 0.5);
                    vec3 _13373 = vec3(_13372.x ? _13364.x : _13371.x, _13372.y ? _13364.y : _13371.y, _13372.z ? _13364.z : _13371.z);
                    _14622 = mix(_5131, _5131 * (_13373 / vec3(max(dot(_13373, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_13323));
                    break;
                } while(false);
                _15168 = _14622;
            }
            else
            {
                _15168 = _5131;
            }
            _15164 = _15168;
        }
        _15163 = _15164;
    }
    else
    {
        _15163 = _5131;
    }
    vec3 _5571 = _15163 + i_emissive;
    vec3 _15308;
    if (_4764 == 1)
    {
        _15308 = _14425 + i_emissive;
    }
    else
    {
        vec3 _15309;
        if (_4764 == 2)
        {
            vec3 _5588 = -_1692.SunLight.direction;
            bvec3 _5589 = bvec3(_1682.Globals.hasSun != 0u);
            vec3 _5590 = vec3(_5589.x ? _5588.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5589.y ? _5588.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5589.z ? _5588.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5598 = _1692.SunLight.color * _1692.SunLight.intensity;
            bvec3 _5599 = bvec3(_1682.Globals.hasSun != 0u);
            float _13408 = clamp(dot(_14423, normalize(_4935 + _5590)), 0.0, 1.0);
            float _13426 = ((_13408 * _13408) * (-0.999997437000274658203125)) + 1.0;
            _15309 = _5571 + ((vec3(_5599.x ? _5598.x : vec3(1.0).x, _5599.y ? _5598.y : vec3(1.0).y, _5599.z ? _5598.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _13426) * _13426, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_14423, _4935), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_14423, _5590), 0.0, 1.0));
        }
        else
        {
            vec3 _15310;
            if (_4764 == 3)
            {
                vec3 _13447 = reflect(-_4935, _14423);
                vec3 _13478 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_13447.y, 0.0, 1.0), 0.64999997615814208984375)));
                vec3 _13487 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_13447.y * (-2.5), 0.0, 1.0)));
                bvec3 _13488 = bvec3(_13447.y >= 0.0);
                vec3 _13496 = mix(vec3(0.07999999821186065673828125), _14425, vec3(0.85000002384185791015625));
                _15310 = (_5571 * 0.3499999940395355224609375) + ((vec3(_13488.x ? _13478.x : _13487.x, _13488.y ? _13478.y : _13487.y, _13488.z ? _13478.z : _13487.z) * (_13496 + ((vec3(1.0) - _13496) * pow(clamp(1.0 - clamp(dot(_14423, _4935), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4964 * 0.75)));
            }
            else
            {
                vec3 _15311;
                if (_4764 == 4)
                {
                    _15311 = (_14425 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_14423, _4935), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                }
                else
                {
                    vec3 _15312;
                    if (_4764 == 5)
                    {
                        vec3 _5643 = -_1692.SunLight.direction;
                        bvec3 _5644 = bvec3(_1682.Globals.hasSun != 0u);
                        vec3 _5645 = vec3(_5644.x ? _5643.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5644.y ? _5643.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5644.z ? _5643.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                        vec3 _5653 = _1692.SunLight.color * _1692.SunLight.intensity;
                        bvec3 _5654 = bvec3(_1682.Globals.hasSun != 0u);
                        vec3 _5655 = vec3(_5654.x ? _5653.x : vec3(1.0).x, _5654.y ? _5653.y : vec3(1.0).y, _5654.z ? _5653.z : vec3(1.0).z);
                        float _13550 = dot(_14423, _5645);
                        _15312 = ((((_14425 * _5655) * ((_13550 > 0.550000011920928955078125) ? 1.0 : ((_13550 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5655 * ((step(0.959999978542327880859375, clamp(dot(_14423, normalize(_4935 + _5645)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_14423, _4935), 0.0, 1.0)) * 0.25)))) * _4984) + i_emissive;
                    }
                    else
                    {
                        vec3 _15313;
                        if (_4764 == 6)
                        {
                            vec3 _13599 = _14425 * 2.2000000476837158203125;
                            bvec3 _13600 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                            _15313 = vec3(_13600.x ? i_emissive.x : _13599.x, _13600.y ? i_emissive.y : _13599.y, _13600.z ? i_emissive.z : _13599.z);
                        }
                        else
                        {
                            _15313 = _5571;
                        }
                        _15312 = _15313;
                    }
                    _15311 = _15312;
                }
                _15310 = _15311;
            }
            _15309 = _15310;
        }
        _15308 = _15309;
    }
    float _15325;
    if ((_4757 & 8388608u) != 0u)
    {
        _15325 = i_baseColor.w * _14417;
    }
    else
    {
        _15325 = i_baseColor.w;
    }
    vec3 _15323;
    if (_4769 > 0.0040000001899898052215576171875)
    {
        vec3 _5698 = -_1692.SunLight.direction;
        bvec3 _5699 = bvec3(_1682.Globals.hasSun != 0u);
        vec3 _5700 = vec3(_5699.x ? _5698.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5699.y ? _5698.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5699.z ? _5698.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
        vec3 _5708 = _1692.SunLight.color * _1692.SunLight.intensity;
        bvec3 _5709 = bvec3(_1682.Globals.hasSun != 0u);
        float _13621 = clamp(dot(_14423, normalize(_4935 + _5700)), 0.0, 1.0);
        float _13639 = ((_13621 * _13621) * (-0.999997437000274658203125)) + 1.0;
        vec3 _13660 = reflect(-_4935, _14423);
        vec3 _13691 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_13660.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _13700 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_13660.y * (-2.5), 0.0, 1.0)));
        bvec3 _13701 = bvec3(_13660.y >= 0.0);
        _15323 = _15308 + ((((vec3(_5709.x ? _5708.x : vec3(1.0).x, _5709.y ? _5708.y : vec3(1.0).y, _5709.z ? _5708.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _13639) * _13639, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_14423, _4935), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_14423, _5700), 0.0, 1.0)) + ((((vec3(_13701.x ? _13691.x : _13700.x, _13701.y ? _13691.y : _13700.y, _13701.z ? _13691.z : _13700.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_14423, _4935), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4989, 5.0)))) * 0.550000011920928955078125)) * _4769);
    }
    else
    {
        _15323 = _15308;
    }
    vec3 _15326;
    float _15336;
    if (_4774 > 0.0040000001899898052215576171875)
    {
        float _5744 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4989, 5.0));
        vec3 _13731 = reflect(-_4935, _14423);
        vec3 _13762 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_13731.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _13771 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_13731.y * (-2.5), 0.0, 1.0)));
        bvec3 _13772 = bvec3(_13731.y >= 0.0);
        vec3 _13780 = mix(vec3(0.07999999821186065673828125), mix(_14425, vec3(1.0), vec3(_5744)), vec3(0.85000002384185791015625));
        _15336 = mix(_15325, clamp((_5744 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4774);
        _15326 = mix(_15323, (((vec3(_13772.x ? _13762.x : _13771.x, _13772.y ? _13762.y : _13771.y, _13772.z ? _13762.z : _13771.z) * (_13780 + ((vec3(1.0) - _13780) * pow(clamp(1.0 - clamp(dot(_14423, _4935), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4964 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_15323 * 0.3499999940395355224609375), vec3(_4774));
    }
    else
    {
        _15336 = _15325;
        _15326 = _15323;
    }
    vec3 _15328;
    if (i_fogParams.z > 0.0)
    {
        _15328 = mix(_15326, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
    }
    else
    {
        _15328 = _15326;
    }
    vec3 _15330;
    if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
    {
        vec3 _15329;
        if (_1682.Globals.hasSun != 0u)
        {
            _15329 = mix(i_aerialColor.xyz, _1692.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4935, -_1692.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
        }
        else
        {
            _15329 = i_aerialColor.xyz;
        }
        _15330 = mix(_15328, _15329, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
    }
    else
    {
        _15330 = _15328;
    }
    uint _5879 = (_1682.Globals.qualityFlags >> 8u) & 255u;
    vec3 _15332;
    do
    {
        if (_5879 == 1u)
        {
            vec3 _13832 = max(_15330, vec3(0.0));
            vec3 _13850 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _13832), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _13832), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _13832)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
            vec3 _13877 = _13850 * _13850;
            vec3 _13880 = _13877 * _13877;
            vec3 _13905 = (((((((_13880 * 15.5) * _13877) - ((_13880 * 40.1399993896484375) * _13850)) + (_13880 * 31.95999908447265625)) - ((_13877 * 6.868000030517578125) * _13850)) + (_13877 * 0.4298000037670135498046875)) + (_13850 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
            vec3 _13863 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _13905), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _13905), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _13905)), vec3(0.0), vec3(1.0));
            _15332 = mix(vec3(0.0), pow(max(_13863, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _13863));
            break;
        }
        if (_5879 == 2u)
        {
            vec3 _15331;
            do
            {
                vec3 _13918 = max(_15330, vec3(0.0));
                vec3 _13908 = _13918;
                float _13926 = min(_13908.x, min(_13908.y, _13908.z));
                _13908 = _13918 - vec3((_13926 < 0.07999999821186065673828125) ? (_13926 - ((6.25 * _13926) * _13926)) : 0.039999999105930328369140625);
                float _13941 = _13908.x;
                float _13943 = _13908.y;
                float _13945 = _13908.z;
                float _13947 = max(_13941, max(_13943, _13945));
                if (_13947 < 0.7599999904632568359375)
                {
                    _15331 = _13908;
                    break;
                }
                float _13957 = 1.0 - (0.057599999010562896728515625 / (_13947 + (-0.519999980926513671875)));
                vec3 _13961 = _13908;
                vec3 _13962 = _13961 * (_13957 / _13947);
                _13908 = _13962;
                _15331 = mix(_13962, vec3(_13957), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_13947 - _13957)) + 1.0))));
                break;
            } while(false);
            _15332 = _15331;
            break;
        }
        _15332 = clamp((_15330 * ((_15330 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_15330 * ((_15330 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
        break;
    } while(false);
    _entryPointOutput = vec4(_15332, _15336);
}

