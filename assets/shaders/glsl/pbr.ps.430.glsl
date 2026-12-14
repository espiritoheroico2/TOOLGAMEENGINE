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

float _10100;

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
    vec2 _3951 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
    vec3 _3954 = dFdx(i_worldPos);
    vec3 _3957 = dFdy(i_worldPos);
    vec2 _3959 = dFdx(_3951);
    vec2 _3790 = _3959;
    vec2 _3961 = dFdy(_3951);
    vec2 _3791 = _3961;
    uint _3969 = uint(max(i_texInfo.z, 0.0) + 0.5);
    int _3976 = int((_3969 >> 1u) & 15u);
    float _3981 = float((_3969 >> 5u) & 127u) * 0.0078740157186985015869140625;
    float _3986 = float((_3969 >> 12u) & 127u) * 0.0078740157186985015869140625;
    uint _3999 = ((_3969 & 4194304u) != 0u) ? 0u : i_texFilter;
    float _9791;
    vec3 _9799;
    if ((_3969 & 1u) != 0u)
    {
        vec4 _9788;
        SPIRV_CROSS_BRANCH
        switch (_3999)
        {
            case 0u:
            {
                _9788 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexNearest, _3951, _3959, _3961);
                break;
            }
            case 1u:
            {
                _9788 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexBilinear, _3951, _3959, _3961);
                break;
            }
            case 2u:
            {
                _9788 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexTrilinear, _3951, _3959, _3961);
                break;
            }
            case 3u:
            {
                _9788 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso2, _3951, _3959, _3961);
                break;
            }
            case 4u:
            {
                _9788 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso4, _3951, _3959, _3961);
                break;
            }
            case 5u:
            {
                _9788 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso8, _3951, _3959, _3961);
                break;
            }
            default:
            {
                _9788 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso16, _3951, _3959, _3961);
                break;
            }
        }
        vec4 _3803 = _9788;
        _9799 = i_baseColor.xyz * _9788.xyz;
        _9791 = _3803.w;
    }
    else
    {
        _9799 = i_baseColor.xyz;
        _9791 = 1.0;
    }
    if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _9791) < i_normalInfo.y))
    {
        discard;
    }
    vec3 _4036 = normalize(i_normal);
    vec3 _9797;
    if (i_normalInfo.x > 0.0)
    {
        vec4 _9794;
        SPIRV_CROSS_BRANCH
        switch (_3999)
        {
            case 0u:
            {
                _9794 = textureGrad(SPIRV_Cross_CombinedNormalMapTexNearest, _3951, _3959, _3961);
                break;
            }
            case 1u:
            {
                _9794 = textureGrad(SPIRV_Cross_CombinedNormalMapTexBilinear, _3951, _3959, _3961);
                break;
            }
            case 2u:
            {
                _9794 = textureGrad(SPIRV_Cross_CombinedNormalMapTexTrilinear, _3951, _3959, _3961);
                break;
            }
            case 3u:
            {
                _9794 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso2, _3951, _3959, _3961);
                break;
            }
            case 4u:
            {
                _9794 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso4, _3951, _3959, _3961);
                break;
            }
            case 5u:
            {
                _9794 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso8, _3951, _3959, _3961);
                break;
            }
            default:
            {
                _9794 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso16, _3951, _3959, _3961);
                break;
            }
        }
        vec4 _3813 = _9794;
        vec2 _4051 = (_9794.xy * 2.0) - vec2(1.0);
        vec2 _3819 = _4051;
        vec3 _3821 = vec3(_3819.x, -_3819.y, (_3813.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4051, _4051))) : ((_3813.z * 2.0) - 1.0));
        vec3 _4075 = cross(_3957, _4036);
        vec3 _4078 = cross(_4036, _3954);
        vec3 _4087 = (_4075 * _3790.x) + (_4078 * _3791.x);
        vec3 _4096 = (_4075 * _3790.y) + (_4078 * _3791.y);
        float _4105 = inversesqrt(max(max(dot(_4087, _4087), dot(_4096, _4096)), 9.9999999600419720025001879548654e-13));
        _9797 = normalize(mix(_4036, normalize(((_4087 * (_3821.x * _4105)) + (_4096 * (_3821.y * _4105))) + (_4036 * _3821.z)), vec3(i_normalInfo.x)));
    }
    else
    {
        _9797 = _4036;
    }
    vec3 _4137 = normalize(i_toCam);
    vec3 _4144 = dFdx(_9797);
    vec3 _4146 = dFdy(_9797);
    float _4166 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4144, _4144) + dot(_4146, _4146))), 0.0, 1.0)), 0.04500000178813934326171875);
    vec4 _4185 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    float _4186 = _4185.x;
    float _4191 = max(dot(_9797, _4137), 9.9999997473787516355514526367188e-05);
    vec3 _4195 = mix(vec3(0.039999999105930328369140625), _9799, vec3(i_material.x));
    vec2 _3835 = vec2(textureLod(SPIRV_Cross_CombinedIblBrdfLutTexBilinear, clamp(vec2(clamp(_4191, 0.0, 1.0), clamp(_4166, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)), 0.0).xy);
    vec3 _4207 = (_4195 * _3835.x) + vec3(_3835.y);
    float _4215 = 1.0 - clamp(_3835.x + _3835.y, 0.0, 1.0);
    vec3 _4222 = _4195 + ((vec3(1.0) - _4195) * vec3(0.0476190485060214996337890625));
    vec3 _4237 = _4207 + (((_4207 * _4222) * _4215) / max(vec3(1.0) - (_4222 * _4215), vec3(9.9999997473787516355514526367188e-05)));
    float _4917 = _4166 * _4166;
    float _4920 = clamp(1.0 - _4917, 0.0, 1.0);
    vec4 _4279 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    vec4 _3847 = _4279;
    vec3 _3849 = _9797;
    vec3 _5011 = (((((((_1922.Ibl.sh[0].xyz + (_1922.Ibl.sh[1].xyz * _3849.y)) + (_1922.Ibl.sh[2].xyz * _3849.z)) + (_1922.Ibl.sh[3].xyz * _3849.x)) + (_1922.Ibl.sh[4].xyz * (_3849.x * _3849.y))) + (_1922.Ibl.sh[5].xyz * (_3849.y * _3849.z))) + (_1922.Ibl.sh[6].xyz * (((3.0 * _3849.z) * _3849.z) - 1.0))) + (_1922.Ibl.sh[7].xyz * (_3849.x * _3849.z))) + (_1922.Ibl.sh[8].xyz * ((_3849.x * _3849.x) - (_3849.y * _3849.y)));
    vec3 _3851 = normalize(mix(_9797, (_9797 * (2.0 * dot(_9797, _4137))) - _4137, vec3(_4920 * (sqrt(_4920) + _4917))));
    vec3 _5098 = (((((((_1922.Ibl.sh[0].xyz + (_1922.Ibl.sh[1].xyz * _3851.y)) + (_1922.Ibl.sh[2].xyz * _3851.z)) + (_1922.Ibl.sh[3].xyz * _3851.x)) + (_1922.Ibl.sh[4].xyz * (_3851.x * _3851.y))) + (_1922.Ibl.sh[5].xyz * (_3851.y * _3851.z))) + (_1922.Ibl.sh[6].xyz * (((3.0 * _3851.z) * _3851.z) - 1.0))) + (_1922.Ibl.sh[7].xyz * (_3851.x * _3851.z))) + (_1922.Ibl.sh[8].xyz * ((_3851.x * _3851.x) - (_3851.y * _3851.y)));
    vec3 _9911;
    if (_1641.Globals.hasSun != 0u)
    {
        vec3 _9802;
        do
        {
            float _5390 = clamp(dot(_9797, -_1651.SunLight.direction), 0.0, 1.0);
            if (_5390 <= 0.0)
            {
                _9802 = vec3(0.0);
                break;
            }
            vec3 _5399 = normalize(_4137 - _1651.SunLight.direction);
            float _5405 = max(dot(_9797, _4137), 9.9999997473787516355514526367188e-05);
            float _5410 = clamp(dot(_9797, _5399), 0.0, 1.0);
            vec3 _5421 = mix(vec3(0.039999999105930328369140625), _9799, vec3(i_material.x));
            float _5465 = clamp(1.0 - clamp(dot(_4137, _5399), 0.0, 1.0), 0.0, 1.0);
            float _5468 = _5465 * _5465;
            vec3 _5479 = _5421 + ((vec3(1.0) - _5421) * ((_5468 * _5468) * _5465));
            float _5487 = max(_4166, 0.04500000178813934326171875);
            float _5490 = _5487 * _5487;
            float _5493 = _5490 * _5490;
            float _5501 = max(((_5410 * _5410) * (_5493 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
            float _5515 = max(_4166, 0.04500000178813934326171875);
            float _5522 = ((_5515 * _5515) * _5515) * _5515;
            _9802 = ((((((vec3(1.0) - _5479) * (1.0 - i_material.x)) * _9799) * vec3(0.3183098733425140380859375)) + (_5479 * ((_5493 / ((3.1415927410125732421875 * _5501) * _5501)) * (0.5 / max((_5390 * sqrt(((_5405 * _5405) * (1.0 - _5522)) + _5522)) + (_5405 * sqrt(((_5390 * _5390) * (1.0 - _5522)) + _5522)), 9.9999997473787516355514526367188e-06))))) * (_1651.SunLight.color * _1651.SunLight.intensity)) * _5390;
            break;
        } while(false);
        vec3 _9882;
        if ((i_material.z > 0.5) && any(greaterThan(_9802, vec3(0.0))))
        {
            float _9857;
            do
            {
                if (i_sunFromRt > 0.5)
                {
                    _9857 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                    break;
                }
                float _9856;
                do
                {
                    uint _9804;
                    _9804 = 0u;
                    uint _5613;
                    for (; (_9804 < _745.Csm.cascadeCount) && (i_viewDepth > _745.Csm.cascades[_9804].splitFar); _9804 = _5613)
                    {
                        _5613 = _9804 + uint(1);
                    }
                    if (_9804 >= _745.Csm.cascadeCount)
                    {
                        _9856 = 1.0;
                        break;
                    }
                    float _9824;
                    do
                    {
                        vec4 _5747 = vec4(i_worldPos + (_9797 * (_745.Csm.normalBias * _745.Csm.cascades[_9804].texelWorldSize)), 1.0) * _745.Csm.cascades[_9804].viewProj;
                        vec3 _5688 = _5747.xyz;
                        if (any(greaterThan(abs(_5747.xy), vec2(1.0))) || (_5688.z > 1.0))
                        {
                            _9824 = 1.0;
                            break;
                        }
                        float _5767 = _5688.z - (_745.Csm.depthBias / _745.Csm.cascades[_9804].depthRange);
                        vec2 _5780 = vec2((_5688.x * 0.5) + 0.5, 0.5 - (_5688.y * 0.5)) * _745.Csm.shadowMapSize;
                        int _5783 = int(_745.Csm.shadowMapSize) - 1;
                        vec2 _5786 = _5780 - vec2(0.5);
                        float _9815;
                        if (_745.Csm.pcfTaps >= 9u)
                        {
                            vec2 _5794 = floor(_5780);
                            vec2 _5696 = _5786 - _5794;
                            float _5697[3] = float[]((0.5 * (0.5 - _5696.x)) * (0.5 - _5696.x), 0.75 - (_5696.x * _5696.x), (0.5 * (0.5 + _5696.x)) * (0.5 + _5696.x));
                            float _5698[3] = float[]((0.5 * (0.5 - _5696.y)) * (0.5 - _5696.y), 0.75 - (_5696.y * _5696.y), (0.5 * (0.5 + _5696.y)) * (0.5 + _5696.y));
                            ivec2 _5864 = clamp(ivec2(_5794) + ivec2(-1), ivec2(0), ivec2(_5783));
                            float _9820;
                            do
                            {
                                if (_9804 == 0u)
                                {
                                    _9820 = texelFetch(CsmMap0, ivec3(_5864, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 1u)
                                {
                                    _9820 = texelFetch(CsmMap1, ivec3(_5864, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 2u)
                                {
                                    _9820 = texelFetch(CsmMap2, ivec3(_5864, 0).xy, 0).x;
                                    break;
                                }
                                _9820 = texelFetch(CsmMap3, ivec3(_5864, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14165 = clamp(ivec2(_5794) + ivec2(0, -1), ivec2(0), ivec2(_5783));
                            float _14226;
                            do
                            {
                                if (_9804 == 0u)
                                {
                                    _14226 = texelFetch(CsmMap0, ivec3(_14165, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 1u)
                                {
                                    _14226 = texelFetch(CsmMap1, ivec3(_14165, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 2u)
                                {
                                    _14226 = texelFetch(CsmMap2, ivec3(_14165, 0).xy, 0).x;
                                    break;
                                }
                                _14226 = texelFetch(CsmMap3, ivec3(_14165, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14245 = clamp(ivec2(_5794) + ivec2(1, -1), ivec2(0), ivec2(_5783));
                            float _14306;
                            do
                            {
                                if (_9804 == 0u)
                                {
                                    _14306 = texelFetch(CsmMap0, ivec3(_14245, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 1u)
                                {
                                    _14306 = texelFetch(CsmMap1, ivec3(_14245, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 2u)
                                {
                                    _14306 = texelFetch(CsmMap2, ivec3(_14245, 0).xy, 0).x;
                                    break;
                                }
                                _14306 = texelFetch(CsmMap3, ivec3(_14245, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14329 = clamp(ivec2(_5794) + ivec2(-1, 0), ivec2(0), ivec2(_5783));
                            float _14390;
                            do
                            {
                                if (_9804 == 0u)
                                {
                                    _14390 = texelFetch(CsmMap0, ivec3(_14329, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 1u)
                                {
                                    _14390 = texelFetch(CsmMap1, ivec3(_14329, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 2u)
                                {
                                    _14390 = texelFetch(CsmMap2, ivec3(_14329, 0).xy, 0).x;
                                    break;
                                }
                                _14390 = texelFetch(CsmMap3, ivec3(_14329, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14407 = clamp(ivec2(_5794), ivec2(0), ivec2(_5783));
                            float _14468;
                            do
                            {
                                if (_9804 == 0u)
                                {
                                    _14468 = texelFetch(CsmMap0, ivec3(_14407, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 1u)
                                {
                                    _14468 = texelFetch(CsmMap1, ivec3(_14407, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 2u)
                                {
                                    _14468 = texelFetch(CsmMap2, ivec3(_14407, 0).xy, 0).x;
                                    break;
                                }
                                _14468 = texelFetch(CsmMap3, ivec3(_14407, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14485 = clamp(ivec2(_5794) + ivec2(1, 0), ivec2(0), ivec2(_5783));
                            float _14546;
                            do
                            {
                                if (_9804 == 0u)
                                {
                                    _14546 = texelFetch(CsmMap0, ivec3(_14485, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 1u)
                                {
                                    _14546 = texelFetch(CsmMap1, ivec3(_14485, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 2u)
                                {
                                    _14546 = texelFetch(CsmMap2, ivec3(_14485, 0).xy, 0).x;
                                    break;
                                }
                                _14546 = texelFetch(CsmMap3, ivec3(_14485, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14572 = clamp(ivec2(_5794) + ivec2(-1, 1), ivec2(0), ivec2(_5783));
                            float _14633;
                            do
                            {
                                if (_9804 == 0u)
                                {
                                    _14633 = texelFetch(CsmMap0, ivec3(_14572, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 1u)
                                {
                                    _14633 = texelFetch(CsmMap1, ivec3(_14572, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 2u)
                                {
                                    _14633 = texelFetch(CsmMap2, ivec3(_14572, 0).xy, 0).x;
                                    break;
                                }
                                _14633 = texelFetch(CsmMap3, ivec3(_14572, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14650 = clamp(ivec2(_5794) + ivec2(0, 1), ivec2(0), ivec2(_5783));
                            float _14711;
                            do
                            {
                                if (_9804 == 0u)
                                {
                                    _14711 = texelFetch(CsmMap0, ivec3(_14650, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 1u)
                                {
                                    _14711 = texelFetch(CsmMap1, ivec3(_14650, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 2u)
                                {
                                    _14711 = texelFetch(CsmMap2, ivec3(_14650, 0).xy, 0).x;
                                    break;
                                }
                                _14711 = texelFetch(CsmMap3, ivec3(_14650, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _14728 = clamp(ivec2(_5794) + ivec2(1), ivec2(0), ivec2(_5783));
                            float _14789;
                            do
                            {
                                if (_9804 == 0u)
                                {
                                    _14789 = texelFetch(CsmMap0, ivec3(_14728, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 1u)
                                {
                                    _14789 = texelFetch(CsmMap1, ivec3(_14728, 0).xy, 0).x;
                                    break;
                                }
                                if (_9804 == 2u)
                                {
                                    _14789 = texelFetch(CsmMap2, ivec3(_14728, 0).xy, 0).x;
                                    break;
                                }
                                _14789 = texelFetch(CsmMap3, ivec3(_14728, 0).xy, 0).x;
                                break;
                            } while(false);
                            float _14793 = (((((((((_5697[0] * _5698[0]) * float(_5767 <= _9820)) + ((_5697[1] * _5698[0]) * float(_5767 <= _14226))) + ((_5697[2] * _5698[0]) * float(_5767 <= _14306))) + ((_5697[0] * _5698[1]) * float(_5767 <= _14390))) + ((_5697[1] * _5698[1]) * float(_5767 <= _14468))) + ((_5697[2] * _5698[1]) * float(_5767 <= _14546))) + ((_5697[0] * _5698[2]) * float(_5767 <= _14633))) + ((_5697[1] * _5698[2]) * float(_5767 <= _14711))) + ((_5697[2] * _5698[2]) * float(_5767 <= _14789));
                            _9815 = _14793;
                        }
                        else
                        {
                            float _9817;
                            if (_745.Csm.pcfTaps >= 4u)
                            {
                                vec2 _5895 = floor(_5786);
                                vec2 _5705 = _5786 - _5895;
                                ivec2 _5917 = clamp(ivec2(_5895), ivec2(0), ivec2(_5783));
                                float _9809;
                                do
                                {
                                    if (_9804 == 0u)
                                    {
                                        _9809 = texelFetch(CsmMap0, ivec3(_5917, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 1u)
                                    {
                                        _9809 = texelFetch(CsmMap1, ivec3(_5917, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 2u)
                                    {
                                        _9809 = texelFetch(CsmMap2, ivec3(_5917, 0).xy, 0).x;
                                        break;
                                    }
                                    _9809 = texelFetch(CsmMap3, ivec3(_5917, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _14809 = clamp(ivec2(_5895) + ivec2(1, 0), ivec2(0), ivec2(_5783));
                                float _14880;
                                do
                                {
                                    if (_9804 == 0u)
                                    {
                                        _14880 = texelFetch(CsmMap0, ivec3(_14809, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 1u)
                                    {
                                        _14880 = texelFetch(CsmMap1, ivec3(_14809, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 2u)
                                    {
                                        _14880 = texelFetch(CsmMap2, ivec3(_14809, 0).xy, 0).x;
                                        break;
                                    }
                                    _14880 = texelFetch(CsmMap3, ivec3(_14809, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _14901 = clamp(ivec2(_5895) + ivec2(0, 1), ivec2(0), ivec2(_5783));
                                float _14972;
                                do
                                {
                                    if (_9804 == 0u)
                                    {
                                        _14972 = texelFetch(CsmMap0, ivec3(_14901, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 1u)
                                    {
                                        _14972 = texelFetch(CsmMap1, ivec3(_14901, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 2u)
                                    {
                                        _14972 = texelFetch(CsmMap2, ivec3(_14901, 0).xy, 0).x;
                                        break;
                                    }
                                    _14972 = texelFetch(CsmMap3, ivec3(_14901, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _14987 = clamp(ivec2(_5895) + ivec2(1), ivec2(0), ivec2(_5783));
                                float _15058;
                                do
                                {
                                    if (_9804 == 0u)
                                    {
                                        _15058 = texelFetch(CsmMap0, ivec3(_14987, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 1u)
                                    {
                                        _15058 = texelFetch(CsmMap1, ivec3(_14987, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 2u)
                                    {
                                        _15058 = texelFetch(CsmMap2, ivec3(_14987, 0).xy, 0).x;
                                        break;
                                    }
                                    _15058 = texelFetch(CsmMap3, ivec3(_14987, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _9817 = (((((1.0 - _5705.x) * (1.0 - _5705.y)) * float(_5767 <= _9809)) + ((_5705.x * (1.0 - _5705.y)) * float(_5767 <= _14880))) + (((1.0 - _5705.x) * _5705.y) * float(_5767 <= _14972))) + ((_5705.x * _5705.y) * float(_5767 <= _15058));
                            }
                            else
                            {
                                ivec2 _5959 = clamp(ivec2(floor(_5780)), ivec2(0), ivec2(_5783));
                                float _9805;
                                do
                                {
                                    if (_9804 == 0u)
                                    {
                                        _9805 = texelFetch(CsmMap0, ivec3(_5959, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 1u)
                                    {
                                        _9805 = texelFetch(CsmMap1, ivec3(_5959, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_9804 == 2u)
                                    {
                                        _9805 = texelFetch(CsmMap2, ivec3(_5959, 0).xy, 0).x;
                                        break;
                                    }
                                    _9805 = texelFetch(CsmMap3, ivec3(_5959, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _9817 = float(_5767 <= _9805);
                            }
                            _9815 = _9817;
                        }
                        _9824 = _9815;
                        break;
                    } while(false);
                    float _5646 = _745.Csm.blendFraction * (_745.Csm.cascades[_9804].splitFar - _745.Csm.cascades[_9804].splitNear);
                    float _9855;
                    if ((((_9804 + 1u) < _745.Csm.cascadeCount) && (_5646 > 0.0)) && (i_viewDepth > (_745.Csm.cascades[_9804].splitFar - _5646)))
                    {
                        uint _5674 = _9804 + 1u;
                        float _9854;
                        do
                        {
                            vec4 _6247 = vec4(i_worldPos + (_9797 * (_745.Csm.normalBias * _745.Csm.cascades[_5674].texelWorldSize)), 1.0) * _745.Csm.cascades[_5674].viewProj;
                            vec3 _6188 = _6247.xyz;
                            if (any(greaterThan(abs(_6247.xy), vec2(1.0))) || (_6188.z > 1.0))
                            {
                                _9854 = 1.0;
                                break;
                            }
                            float _6267 = _6188.z - (_745.Csm.depthBias / _745.Csm.cascades[_5674].depthRange);
                            vec2 _6280 = vec2((_6188.x * 0.5) + 0.5, 0.5 - (_6188.y * 0.5)) * _745.Csm.shadowMapSize;
                            int _6283 = int(_745.Csm.shadowMapSize) - 1;
                            vec2 _6286 = _6280 - vec2(0.5);
                            float _9845;
                            if (_745.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6294 = floor(_6280);
                                vec2 _6196 = _6286 - _6294;
                                float _6197[3] = float[]((0.5 * (0.5 - _6196.x)) * (0.5 - _6196.x), 0.75 - (_6196.x * _6196.x), (0.5 * (0.5 + _6196.x)) * (0.5 + _6196.x));
                                float _6198[3] = float[]((0.5 * (0.5 - _6196.y)) * (0.5 - _6196.y), 0.75 - (_6196.y * _6196.y), (0.5 * (0.5 + _6196.y)) * (0.5 + _6196.y));
                                ivec2 _6364 = clamp(ivec2(_6294) + ivec2(-1), ivec2(0), ivec2(_6283));
                                float _9850;
                                do
                                {
                                    if (_5674 == 0u)
                                    {
                                        _9850 = texelFetch(CsmMap0, ivec3(_6364, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 1u)
                                    {
                                        _9850 = texelFetch(CsmMap1, ivec3(_6364, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 2u)
                                    {
                                        _9850 = texelFetch(CsmMap2, ivec3(_6364, 0).xy, 0).x;
                                        break;
                                    }
                                    _9850 = texelFetch(CsmMap3, ivec3(_6364, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13250 = clamp(ivec2(_6294) + ivec2(0, -1), ivec2(0), ivec2(_6283));
                                float _13311;
                                do
                                {
                                    if (_5674 == 0u)
                                    {
                                        _13311 = texelFetch(CsmMap0, ivec3(_13250, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 1u)
                                    {
                                        _13311 = texelFetch(CsmMap1, ivec3(_13250, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 2u)
                                    {
                                        _13311 = texelFetch(CsmMap2, ivec3(_13250, 0).xy, 0).x;
                                        break;
                                    }
                                    _13311 = texelFetch(CsmMap3, ivec3(_13250, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13330 = clamp(ivec2(_6294) + ivec2(1, -1), ivec2(0), ivec2(_6283));
                                float _13391;
                                do
                                {
                                    if (_5674 == 0u)
                                    {
                                        _13391 = texelFetch(CsmMap0, ivec3(_13330, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 1u)
                                    {
                                        _13391 = texelFetch(CsmMap1, ivec3(_13330, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 2u)
                                    {
                                        _13391 = texelFetch(CsmMap2, ivec3(_13330, 0).xy, 0).x;
                                        break;
                                    }
                                    _13391 = texelFetch(CsmMap3, ivec3(_13330, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13414 = clamp(ivec2(_6294) + ivec2(-1, 0), ivec2(0), ivec2(_6283));
                                float _13475;
                                do
                                {
                                    if (_5674 == 0u)
                                    {
                                        _13475 = texelFetch(CsmMap0, ivec3(_13414, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 1u)
                                    {
                                        _13475 = texelFetch(CsmMap1, ivec3(_13414, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 2u)
                                    {
                                        _13475 = texelFetch(CsmMap2, ivec3(_13414, 0).xy, 0).x;
                                        break;
                                    }
                                    _13475 = texelFetch(CsmMap3, ivec3(_13414, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13492 = clamp(ivec2(_6294), ivec2(0), ivec2(_6283));
                                float _13553;
                                do
                                {
                                    if (_5674 == 0u)
                                    {
                                        _13553 = texelFetch(CsmMap0, ivec3(_13492, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 1u)
                                    {
                                        _13553 = texelFetch(CsmMap1, ivec3(_13492, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 2u)
                                    {
                                        _13553 = texelFetch(CsmMap2, ivec3(_13492, 0).xy, 0).x;
                                        break;
                                    }
                                    _13553 = texelFetch(CsmMap3, ivec3(_13492, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13570 = clamp(ivec2(_6294) + ivec2(1, 0), ivec2(0), ivec2(_6283));
                                float _13631;
                                do
                                {
                                    if (_5674 == 0u)
                                    {
                                        _13631 = texelFetch(CsmMap0, ivec3(_13570, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 1u)
                                    {
                                        _13631 = texelFetch(CsmMap1, ivec3(_13570, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 2u)
                                    {
                                        _13631 = texelFetch(CsmMap2, ivec3(_13570, 0).xy, 0).x;
                                        break;
                                    }
                                    _13631 = texelFetch(CsmMap3, ivec3(_13570, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13657 = clamp(ivec2(_6294) + ivec2(-1, 1), ivec2(0), ivec2(_6283));
                                float _13718;
                                do
                                {
                                    if (_5674 == 0u)
                                    {
                                        _13718 = texelFetch(CsmMap0, ivec3(_13657, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 1u)
                                    {
                                        _13718 = texelFetch(CsmMap1, ivec3(_13657, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 2u)
                                    {
                                        _13718 = texelFetch(CsmMap2, ivec3(_13657, 0).xy, 0).x;
                                        break;
                                    }
                                    _13718 = texelFetch(CsmMap3, ivec3(_13657, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13735 = clamp(ivec2(_6294) + ivec2(0, 1), ivec2(0), ivec2(_6283));
                                float _13796;
                                do
                                {
                                    if (_5674 == 0u)
                                    {
                                        _13796 = texelFetch(CsmMap0, ivec3(_13735, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 1u)
                                    {
                                        _13796 = texelFetch(CsmMap1, ivec3(_13735, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 2u)
                                    {
                                        _13796 = texelFetch(CsmMap2, ivec3(_13735, 0).xy, 0).x;
                                        break;
                                    }
                                    _13796 = texelFetch(CsmMap3, ivec3(_13735, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _13813 = clamp(ivec2(_6294) + ivec2(1), ivec2(0), ivec2(_6283));
                                float _13874;
                                do
                                {
                                    if (_5674 == 0u)
                                    {
                                        _13874 = texelFetch(CsmMap0, ivec3(_13813, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 1u)
                                    {
                                        _13874 = texelFetch(CsmMap1, ivec3(_13813, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5674 == 2u)
                                    {
                                        _13874 = texelFetch(CsmMap2, ivec3(_13813, 0).xy, 0).x;
                                        break;
                                    }
                                    _13874 = texelFetch(CsmMap3, ivec3(_13813, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _13878 = (((((((((_6197[0] * _6198[0]) * float(_6267 <= _9850)) + ((_6197[1] * _6198[0]) * float(_6267 <= _13311))) + ((_6197[2] * _6198[0]) * float(_6267 <= _13391))) + ((_6197[0] * _6198[1]) * float(_6267 <= _13475))) + ((_6197[1] * _6198[1]) * float(_6267 <= _13553))) + ((_6197[2] * _6198[1]) * float(_6267 <= _13631))) + ((_6197[0] * _6198[2]) * float(_6267 <= _13718))) + ((_6197[1] * _6198[2]) * float(_6267 <= _13796))) + ((_6197[2] * _6198[2]) * float(_6267 <= _13874));
                                _9845 = _13878;
                            }
                            else
                            {
                                float _9847;
                                if (_745.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _6395 = floor(_6286);
                                    vec2 _6205 = _6286 - _6395;
                                    ivec2 _6417 = clamp(ivec2(_6395), ivec2(0), ivec2(_6283));
                                    float _9839;
                                    do
                                    {
                                        if (_5674 == 0u)
                                        {
                                            _9839 = texelFetch(CsmMap0, ivec3(_6417, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 1u)
                                        {
                                            _9839 = texelFetch(CsmMap1, ivec3(_6417, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 2u)
                                        {
                                            _9839 = texelFetch(CsmMap2, ivec3(_6417, 0).xy, 0).x;
                                            break;
                                        }
                                        _9839 = texelFetch(CsmMap3, ivec3(_6417, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _13894 = clamp(ivec2(_6395) + ivec2(1, 0), ivec2(0), ivec2(_6283));
                                    float _13965;
                                    do
                                    {
                                        if (_5674 == 0u)
                                        {
                                            _13965 = texelFetch(CsmMap0, ivec3(_13894, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 1u)
                                        {
                                            _13965 = texelFetch(CsmMap1, ivec3(_13894, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 2u)
                                        {
                                            _13965 = texelFetch(CsmMap2, ivec3(_13894, 0).xy, 0).x;
                                            break;
                                        }
                                        _13965 = texelFetch(CsmMap3, ivec3(_13894, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _13986 = clamp(ivec2(_6395) + ivec2(0, 1), ivec2(0), ivec2(_6283));
                                    float _14057;
                                    do
                                    {
                                        if (_5674 == 0u)
                                        {
                                            _14057 = texelFetch(CsmMap0, ivec3(_13986, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 1u)
                                        {
                                            _14057 = texelFetch(CsmMap1, ivec3(_13986, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 2u)
                                        {
                                            _14057 = texelFetch(CsmMap2, ivec3(_13986, 0).xy, 0).x;
                                            break;
                                        }
                                        _14057 = texelFetch(CsmMap3, ivec3(_13986, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _14072 = clamp(ivec2(_6395) + ivec2(1), ivec2(0), ivec2(_6283));
                                    float _14143;
                                    do
                                    {
                                        if (_5674 == 0u)
                                        {
                                            _14143 = texelFetch(CsmMap0, ivec3(_14072, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 1u)
                                        {
                                            _14143 = texelFetch(CsmMap1, ivec3(_14072, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 2u)
                                        {
                                            _14143 = texelFetch(CsmMap2, ivec3(_14072, 0).xy, 0).x;
                                            break;
                                        }
                                        _14143 = texelFetch(CsmMap3, ivec3(_14072, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _9847 = (((((1.0 - _6205.x) * (1.0 - _6205.y)) * float(_6267 <= _9839)) + ((_6205.x * (1.0 - _6205.y)) * float(_6267 <= _13965))) + (((1.0 - _6205.x) * _6205.y) * float(_6267 <= _14057))) + ((_6205.x * _6205.y) * float(_6267 <= _14143));
                                }
                                else
                                {
                                    ivec2 _6459 = clamp(ivec2(floor(_6280)), ivec2(0), ivec2(_6283));
                                    float _9835;
                                    do
                                    {
                                        if (_5674 == 0u)
                                        {
                                            _9835 = texelFetch(CsmMap0, ivec3(_6459, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 1u)
                                        {
                                            _9835 = texelFetch(CsmMap1, ivec3(_6459, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_5674 == 2u)
                                        {
                                            _9835 = texelFetch(CsmMap2, ivec3(_6459, 0).xy, 0).x;
                                            break;
                                        }
                                        _9835 = texelFetch(CsmMap3, ivec3(_6459, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _9847 = float(_6267 <= _9835);
                                }
                                _9845 = _9847;
                            }
                            _9854 = _9845;
                            break;
                        } while(false);
                        _9855 = mix(_9824, _9854, clamp((i_viewDepth - (_745.Csm.cascades[_9804].splitFar - _5646)) / _5646, 0.0, 1.0));
                    }
                    else
                    {
                        _9855 = _9824;
                    }
                    _9856 = _9855;
                    break;
                } while(false);
                _9857 = _9856;
                break;
            } while(false);
            _9882 = _9802 * _9857;
        }
        else
        {
            _9882 = _9802;
        }
        _9911 = _9882;
    }
    else
    {
        _9911 = vec3(0.0);
    }
    uvec3 _6688 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1702.ClusterGridData.tileSizePx)), uvec2(_1702.ClusterGridData.gridX - 1u, _1702.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1702.ClusterGridData.zNear)) * _1702.ClusterGridData.sliceScale) + _1702.ClusterGridData.sliceBias), 0.0, float(_1702.ClusterGridData.gridZ - 1u))));
    uint _6754 = (_6688.x + (_6688.y * _1702.ClusterGridData.gridX)) + ((_6688.z * _1702.ClusterGridData.gridX) * _1702.ClusterGridData.gridY);
    vec3 _9910;
    _9910 = _9911;
    mat4 _9505[6];
    mat4 _9515[6];
    mat4 _9535[6];
    mat4 _9545[6];
    vec3 _10342;
    float _10517;
    float _10552;
    float _10096;
    float _10206;
    for (uint _9909 = 0u; _9909 < LightGrid_1._data[_6754].count; _10206 = _10552, _10096 = _10517, _9910 = _10342, _9909++)
    {
        uint _5239 = LightGrid_1._data[_6754].offset + _9909;
        if (LightIndexList_1._data[_5239] < _1702.ClusterGridData.numPointLights)
        {
            vec3 _6769 = PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].position - i_worldPos;
            float _6771 = length(_6769);
            vec3 _6776 = _6769 / vec3(max(_6771, 9.9999997473787516355514526367188e-05));
            float _6798 = _6771 / PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].radius;
            float _6801 = _6798 * _6798;
            float _6806 = clamp(1.0 - (_6801 * _6801), 0.0, 1.0);
            vec3 _10186;
            do
            {
                float _6841 = clamp(dot(_9797, _6776), 0.0, 1.0);
                if (_6841 <= 0.0)
                {
                    _10186 = vec3(0.0);
                    break;
                }
                vec3 _6850 = normalize(_4137 + _6776);
                float _6856 = max(dot(_9797, _4137), 9.9999997473787516355514526367188e-05);
                float _6861 = clamp(dot(_9797, _6850), 0.0, 1.0);
                vec3 _6872 = mix(vec3(0.039999999105930328369140625), _9799, vec3(i_material.x));
                float _6916 = clamp(1.0 - clamp(dot(_4137, _6850), 0.0, 1.0), 0.0, 1.0);
                float _6919 = _6916 * _6916;
                vec3 _6930 = _6872 + ((vec3(1.0) - _6872) * ((_6919 * _6919) * _6916));
                float _6938 = max(_4166, 0.04500000178813934326171875);
                float _6941 = _6938 * _6938;
                float _6944 = _6941 * _6941;
                float _6952 = max(((_6861 * _6861) * (_6944 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6966 = max(_4166, 0.04500000178813934326171875);
                float _6973 = ((_6966 * _6966) * _6966) * _6966;
                _10186 = ((((((vec3(1.0) - _6930) * (1.0 - i_material.x)) * _9799) * vec3(0.3183098733425140380859375)) + (_6930 * ((_6944 / ((3.1415927410125732421875 * _6952) * _6952)) * (0.5 / max((_6841 * sqrt(((_6856 * _6856) * (1.0 - _6973)) + _6973)) + (_6856 * sqrt(((_6841 * _6841) * (1.0 - _6973)) + _6973)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].intensity) * ((_6806 * _6806) / max(_6771 * _6771, 9.9999997473787516355514526367188e-05)))) * _6841;
                break;
            } while(false);
            vec3 _10273;
            float _10553;
            if (any(greaterThan(_10186, vec3(0.0))))
            {
                float _10253;
                float _10554;
                do
                {
                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex < _1256.pointShadowCount)
                    {
                        float _10252;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _10252 = 1.0;
                                break;
                            }
                            vec4 _9543 = _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].posType;
                            vec4 _9544 = _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].params;
                            _9545[0] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].vp[0u]);
                            _9545[1] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].vp[1u]);
                            _9545[2] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].vp[2u]);
                            _9545[3] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].vp[3u]);
                            _9545[4] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].vp[4u]);
                            _9545[5] = spvWorkaroundRowMajor(_1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].vp[5u]);
                            float _7100 = length(i_worldPos - _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].posType.xyz);
                            float _7110 = dot(_9797, i_worldPos - _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].posType.xyz) / max(_7100, 9.9999997473787516355514526367188e-05);
                            vec3 _7128 = i_worldPos + (_9797 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _7100) / _9544.z) * sqrt(clamp(1.0 - (_7110 * _7110), 0.0, 1.0)))));
                            vec3 _7133 = _7128 - _1256.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex].posType.xyz;
                            vec3 _7044 = _7133;
                            uint _10241;
                            if (_9543.w < 0.5)
                            {
                                vec3 _7046 = abs(_7133);
                                uint _10242;
                                if ((_7046.x >= _7046.y) && (_7046.x >= _7046.z))
                                {
                                    _10242 = (_7044.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _10243;
                                    if (_7046.y >= _7046.z)
                                    {
                                        _10243 = (_7044.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _10243 = (_7044.z > 0.0) ? 4u : 5u;
                                    }
                                    _10242 = _10243;
                                }
                                _10241 = _10242;
                            }
                            else
                            {
                                _10241 = 0u;
                            }
                            if (_10241 >= uint(_9544.y))
                            {
                                _10252 = 1.0;
                                break;
                            }
                            vec4 _7047 = vec4(_7128, 1.0) * _9545[_10241];
                            if (_7047.w <= _9544.x)
                            {
                                _10252 = 1.0;
                                break;
                            }
                            float _7202 = _7047.x / _7047.w;
                            float _7207 = _7047.y / _7047.w;
                            if ((_9543.w >= 0.5) && ((abs(_7202) > 1.0) || (abs(_7207) > 1.0)))
                            {
                                _10252 = 1.0;
                                break;
                            }
                            int _7227 = int(_9544.z);
                            int _7239 = clamp(int(roundEven((((clamp(_7202, -1.0, 1.0) * 0.5) + 0.5) * float(_7227)) - 0.5)), 0, _7227 - 1);
                            int _7251 = clamp(int(roundEven(((0.5 - (clamp(_7207, -1.0, 1.0) * 0.5)) * float(_7227)) - 0.5)), 0, _7227 - 1);
                            int _7255 = int(_10241) * _7227;
                            int _7259 = (_7255 + _7227) - 1;
                            float _7264 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _7047.w);
                            int _7286 = clamp(_7239 + (-1), 0, _7227 - 1);
                            int _7298 = clamp(clamp(_7251 + (-1), 0, _7227 - 1) + _7255, _7255, _7259);
                            float _10248;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 0u)
                                {
                                    _10248 = texelFetch(PointShadowMap0, ivec3(_7286, _7298, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 1u)
                                {
                                    _10248 = texelFetch(PointShadowMap1, ivec3(_7286, _7298, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 2u)
                                {
                                    _10248 = texelFetch(PointShadowMap2, ivec3(_7286, _7298, 0).xy, 0).x;
                                    break;
                                }
                                _10248 = texelFetch(PointShadowMap3, ivec3(_7286, _7298, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12590 = clamp(_7239, 0, _7227 - 1);
                            int _12595 = clamp(clamp(_7251 + (-1), 0, _7227 - 1) + _7255, _7255, _7259);
                            float _12652;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 0u)
                                {
                                    _12652 = texelFetch(PointShadowMap0, ivec3(_12590, _12595, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 1u)
                                {
                                    _12652 = texelFetch(PointShadowMap1, ivec3(_12590, _12595, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 2u)
                                {
                                    _12652 = texelFetch(PointShadowMap2, ivec3(_12590, _12595, 0).xy, 0).x;
                                    break;
                                }
                                _12652 = texelFetch(PointShadowMap3, ivec3(_12590, _12595, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12671 = clamp(_7239 + 1, 0, _7227 - 1);
                            int _12676 = clamp(clamp(_7251 + (-1), 0, _7227 - 1) + _7255, _7255, _7259);
                            float _12733;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 0u)
                                {
                                    _12733 = texelFetch(PointShadowMap0, ivec3(_12671, _12676, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 1u)
                                {
                                    _12733 = texelFetch(PointShadowMap1, ivec3(_12671, _12676, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 2u)
                                {
                                    _12733 = texelFetch(PointShadowMap2, ivec3(_12671, _12676, 0).xy, 0).x;
                                    break;
                                }
                                _12733 = texelFetch(PointShadowMap3, ivec3(_12671, _12676, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12758 = clamp(_7239 + (-1), 0, _7227 - 1);
                            int _12763 = clamp(clamp(_7251, 0, _7227 - 1) + _7255, _7255, _7259);
                            float _12820;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 0u)
                                {
                                    _12820 = texelFetch(PointShadowMap0, ivec3(_12758, _12763, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 1u)
                                {
                                    _12820 = texelFetch(PointShadowMap1, ivec3(_12758, _12763, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 2u)
                                {
                                    _12820 = texelFetch(PointShadowMap2, ivec3(_12758, _12763, 0).xy, 0).x;
                                    break;
                                }
                                _12820 = texelFetch(PointShadowMap3, ivec3(_12758, _12763, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12837 = clamp(_7239, 0, _7227 - 1);
                            int _12842 = clamp(clamp(_7251, 0, _7227 - 1) + _7255, _7255, _7259);
                            float _12899;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 0u)
                                {
                                    _12899 = texelFetch(PointShadowMap0, ivec3(_12837, _12842, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 1u)
                                {
                                    _12899 = texelFetch(PointShadowMap1, ivec3(_12837, _12842, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 2u)
                                {
                                    _12899 = texelFetch(PointShadowMap2, ivec3(_12837, _12842, 0).xy, 0).x;
                                    break;
                                }
                                _12899 = texelFetch(PointShadowMap3, ivec3(_12837, _12842, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _12916 = clamp(_7239 + 1, 0, _7227 - 1);
                            int _12921 = clamp(clamp(_7251, 0, _7227 - 1) + _7255, _7255, _7259);
                            float _12978;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 0u)
                                {
                                    _12978 = texelFetch(PointShadowMap0, ivec3(_12916, _12921, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 1u)
                                {
                                    _12978 = texelFetch(PointShadowMap1, ivec3(_12916, _12921, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 2u)
                                {
                                    _12978 = texelFetch(PointShadowMap2, ivec3(_12916, _12921, 0).xy, 0).x;
                                    break;
                                }
                                _12978 = texelFetch(PointShadowMap3, ivec3(_12916, _12921, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _13006 = clamp(_7239 + (-1), 0, _7227 - 1);
                            int _13011 = clamp(clamp(_7251 + 1, 0, _7227 - 1) + _7255, _7255, _7259);
                            float _13068;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 0u)
                                {
                                    _13068 = texelFetch(PointShadowMap0, ivec3(_13006, _13011, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 1u)
                                {
                                    _13068 = texelFetch(PointShadowMap1, ivec3(_13006, _13011, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 2u)
                                {
                                    _13068 = texelFetch(PointShadowMap2, ivec3(_13006, _13011, 0).xy, 0).x;
                                    break;
                                }
                                _13068 = texelFetch(PointShadowMap3, ivec3(_13006, _13011, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _13085 = clamp(_7239, 0, _7227 - 1);
                            int _13090 = clamp(clamp(_7251 + 1, 0, _7227 - 1) + _7255, _7255, _7259);
                            float _13147;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 0u)
                                {
                                    _13147 = texelFetch(PointShadowMap0, ivec3(_13085, _13090, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 1u)
                                {
                                    _13147 = texelFetch(PointShadowMap1, ivec3(_13085, _13090, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 2u)
                                {
                                    _13147 = texelFetch(PointShadowMap2, ivec3(_13085, _13090, 0).xy, 0).x;
                                    break;
                                }
                                _13147 = texelFetch(PointShadowMap3, ivec3(_13085, _13090, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _13164 = clamp(_7239 + 1, 0, _7227 - 1);
                            int _13169 = clamp(clamp(_7251 + 1, 0, _7227 - 1) + _7255, _7255, _7259);
                            float _13226;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 0u)
                                {
                                    _13226 = texelFetch(PointShadowMap0, ivec3(_13164, _13169, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 1u)
                                {
                                    _13226 = texelFetch(PointShadowMap1, ivec3(_13164, _13169, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 2u)
                                {
                                    _13226 = texelFetch(PointShadowMap2, ivec3(_13164, _13169, 0).xy, 0).x;
                                    break;
                                }
                                _13226 = texelFetch(PointShadowMap3, ivec3(_13164, _13169, 0).xy, 0).x;
                                break;
                            } while(false);
                            _10252 = ((((((((float(_10248 >= (_7047.w - _7264)) + ((_12652 >= (_7047.w - _7264)) ? 2.0 : 0.0)) + float(_12733 >= (_7047.w - _7264))) + ((_12820 >= (_7047.w - _7264)) ? 2.0 : 0.0)) + ((_12899 >= (_7047.w - _7264)) ? 4.0 : 0.0)) + ((_12978 >= (_7047.w - _7264)) ? 2.0 : 0.0)) + float(_13068 >= (_7047.w - _7264))) + ((_13147 >= (_7047.w - _7264)) ? 2.0 : 0.0)) + float(_13226 >= (_7047.w - _7264))) * 0.0625;
                            break;
                        } while(false);
                        _10554 = _10206;
                        _10253 = _10252;
                        break;
                    }
                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].shadowIndex == 4294967295u)
                    {
                        float _10202;
                        do
                        {
                            uint _10187;
                            _10187 = 0u;
                            bool _10200;
                            float _10203;
                            SPIRV_CROSS_LOOP
                            for (;;)
                            {
                                if (_10187 < _1256.pointShadowCount)
                                {
                                    if (uint(_1256.PointShadows[_10187].posType.w) != 0u)
                                    {
                                        uint _7444 = _10187 + uint(1);
                                        _10187 = _7444;
                                        continue;
                                    }
                                    vec3 _7430 = _1256.PointShadows[_10187].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_5239]].position;
                                    if (dot(_7430, _7430) > 9.9999999392252902907785028219223e-09)
                                    {
                                        uint _7444 = _10187 + uint(1);
                                        _10187 = _7444;
                                        continue;
                                    }
                                    float _10199;
                                    do
                                    {
                                        if (i_material.z < 0.5)
                                        {
                                            _10199 = 1.0;
                                            break;
                                        }
                                        vec4 _9533 = _1256.PointShadows[_10187].posType;
                                        vec4 _9534 = _1256.PointShadows[_10187].params;
                                        _9535[0] = spvWorkaroundRowMajor(_1256.PointShadows[_10187].vp[0u]);
                                        _9535[1] = spvWorkaroundRowMajor(_1256.PointShadows[_10187].vp[1u]);
                                        _9535[2] = spvWorkaroundRowMajor(_1256.PointShadows[_10187].vp[2u]);
                                        _9535[3] = spvWorkaroundRowMajor(_1256.PointShadows[_10187].vp[3u]);
                                        _9535[4] = spvWorkaroundRowMajor(_1256.PointShadows[_10187].vp[4u]);
                                        _9535[5] = spvWorkaroundRowMajor(_1256.PointShadows[_10187].vp[5u]);
                                        float _7512 = length(i_worldPos - _1256.PointShadows[_10187].posType.xyz);
                                        float _7522 = dot(_9797, i_worldPos - _1256.PointShadows[_10187].posType.xyz) / max(_7512, 9.9999997473787516355514526367188e-05);
                                        vec3 _7540 = i_worldPos + (_9797 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _7512) / _9534.z) * sqrt(clamp(1.0 - (_7522 * _7522), 0.0, 1.0)))));
                                        vec3 _7545 = _7540 - _1256.PointShadows[_10187].posType.xyz;
                                        vec3 _7456 = _7545;
                                        uint _10188;
                                        if (_9533.w < 0.5)
                                        {
                                            vec3 _7458 = abs(_7545);
                                            uint _10189;
                                            if ((_7458.x >= _7458.y) && (_7458.x >= _7458.z))
                                            {
                                                _10189 = (_7456.x > 0.0) ? 0u : 1u;
                                            }
                                            else
                                            {
                                                uint _10190;
                                                if (_7458.y >= _7458.z)
                                                {
                                                    _10190 = (_7456.y > 0.0) ? 2u : 3u;
                                                }
                                                else
                                                {
                                                    _10190 = (_7456.z > 0.0) ? 4u : 5u;
                                                }
                                                _10189 = _10190;
                                            }
                                            _10188 = _10189;
                                        }
                                        else
                                        {
                                            _10188 = 0u;
                                        }
                                        if (_10188 >= uint(_9534.y))
                                        {
                                            _10199 = 1.0;
                                            break;
                                        }
                                        vec4 _7459 = vec4(_7540, 1.0) * _9535[_10188];
                                        if (_7459.w <= _9534.x)
                                        {
                                            _10199 = 1.0;
                                            break;
                                        }
                                        float _7614 = _7459.x / _7459.w;
                                        float _7619 = _7459.y / _7459.w;
                                        if ((_9533.w >= 0.5) && ((abs(_7614) > 1.0) || (abs(_7619) > 1.0)))
                                        {
                                            _10199 = 1.0;
                                            break;
                                        }
                                        int _7639 = int(_9534.z);
                                        int _7651 = clamp(int(roundEven((((clamp(_7614, -1.0, 1.0) * 0.5) + 0.5) * float(_7639)) - 0.5)), 0, _7639 - 1);
                                        int _7663 = clamp(int(roundEven(((0.5 - (clamp(_7619, -1.0, 1.0) * 0.5)) * float(_7639)) - 0.5)), 0, _7639 - 1);
                                        int _7667 = int(_10188) * _7639;
                                        int _7671 = (_7667 + _7639) - 1;
                                        float _7676 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _7459.w);
                                        int _7698 = clamp(_7651 + (-1), 0, _7639 - 1);
                                        int _7710 = clamp(clamp(_7663 + (-1), 0, _7639 - 1) + _7667, _7667, _7671);
                                        float _10195;
                                        do
                                        {
                                            if (_10187 == 0u)
                                            {
                                                _10195 = texelFetch(PointShadowMap0, ivec3(_7698, _7710, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 1u)
                                            {
                                                _10195 = texelFetch(PointShadowMap1, ivec3(_7698, _7710, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 2u)
                                            {
                                                _10195 = texelFetch(PointShadowMap2, ivec3(_7698, _7710, 0).xy, 0).x;
                                                break;
                                            }
                                            _10195 = texelFetch(PointShadowMap3, ivec3(_7698, _7710, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _11932 = clamp(_7651, 0, _7639 - 1);
                                        int _11937 = clamp(clamp(_7663 + (-1), 0, _7639 - 1) + _7667, _7667, _7671);
                                        float _11994;
                                        do
                                        {
                                            if (_10187 == 0u)
                                            {
                                                _11994 = texelFetch(PointShadowMap0, ivec3(_11932, _11937, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 1u)
                                            {
                                                _11994 = texelFetch(PointShadowMap1, ivec3(_11932, _11937, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 2u)
                                            {
                                                _11994 = texelFetch(PointShadowMap2, ivec3(_11932, _11937, 0).xy, 0).x;
                                                break;
                                            }
                                            _11994 = texelFetch(PointShadowMap3, ivec3(_11932, _11937, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12013 = clamp(_7651 + 1, 0, _7639 - 1);
                                        int _12018 = clamp(clamp(_7663 + (-1), 0, _7639 - 1) + _7667, _7667, _7671);
                                        float _12075;
                                        do
                                        {
                                            if (_10187 == 0u)
                                            {
                                                _12075 = texelFetch(PointShadowMap0, ivec3(_12013, _12018, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 1u)
                                            {
                                                _12075 = texelFetch(PointShadowMap1, ivec3(_12013, _12018, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 2u)
                                            {
                                                _12075 = texelFetch(PointShadowMap2, ivec3(_12013, _12018, 0).xy, 0).x;
                                                break;
                                            }
                                            _12075 = texelFetch(PointShadowMap3, ivec3(_12013, _12018, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12100 = clamp(_7651 + (-1), 0, _7639 - 1);
                                        int _12105 = clamp(clamp(_7663, 0, _7639 - 1) + _7667, _7667, _7671);
                                        float _12162;
                                        do
                                        {
                                            if (_10187 == 0u)
                                            {
                                                _12162 = texelFetch(PointShadowMap0, ivec3(_12100, _12105, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 1u)
                                            {
                                                _12162 = texelFetch(PointShadowMap1, ivec3(_12100, _12105, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 2u)
                                            {
                                                _12162 = texelFetch(PointShadowMap2, ivec3(_12100, _12105, 0).xy, 0).x;
                                                break;
                                            }
                                            _12162 = texelFetch(PointShadowMap3, ivec3(_12100, _12105, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12179 = clamp(_7651, 0, _7639 - 1);
                                        int _12184 = clamp(clamp(_7663, 0, _7639 - 1) + _7667, _7667, _7671);
                                        float _12241;
                                        do
                                        {
                                            if (_10187 == 0u)
                                            {
                                                _12241 = texelFetch(PointShadowMap0, ivec3(_12179, _12184, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 1u)
                                            {
                                                _12241 = texelFetch(PointShadowMap1, ivec3(_12179, _12184, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 2u)
                                            {
                                                _12241 = texelFetch(PointShadowMap2, ivec3(_12179, _12184, 0).xy, 0).x;
                                                break;
                                            }
                                            _12241 = texelFetch(PointShadowMap3, ivec3(_12179, _12184, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12258 = clamp(_7651 + 1, 0, _7639 - 1);
                                        int _12263 = clamp(clamp(_7663, 0, _7639 - 1) + _7667, _7667, _7671);
                                        float _12320;
                                        do
                                        {
                                            if (_10187 == 0u)
                                            {
                                                _12320 = texelFetch(PointShadowMap0, ivec3(_12258, _12263, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 1u)
                                            {
                                                _12320 = texelFetch(PointShadowMap1, ivec3(_12258, _12263, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 2u)
                                            {
                                                _12320 = texelFetch(PointShadowMap2, ivec3(_12258, _12263, 0).xy, 0).x;
                                                break;
                                            }
                                            _12320 = texelFetch(PointShadowMap3, ivec3(_12258, _12263, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12348 = clamp(_7651 + (-1), 0, _7639 - 1);
                                        int _12353 = clamp(clamp(_7663 + 1, 0, _7639 - 1) + _7667, _7667, _7671);
                                        float _12410;
                                        do
                                        {
                                            if (_10187 == 0u)
                                            {
                                                _12410 = texelFetch(PointShadowMap0, ivec3(_12348, _12353, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 1u)
                                            {
                                                _12410 = texelFetch(PointShadowMap1, ivec3(_12348, _12353, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 2u)
                                            {
                                                _12410 = texelFetch(PointShadowMap2, ivec3(_12348, _12353, 0).xy, 0).x;
                                                break;
                                            }
                                            _12410 = texelFetch(PointShadowMap3, ivec3(_12348, _12353, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12427 = clamp(_7651, 0, _7639 - 1);
                                        int _12432 = clamp(clamp(_7663 + 1, 0, _7639 - 1) + _7667, _7667, _7671);
                                        float _12489;
                                        do
                                        {
                                            if (_10187 == 0u)
                                            {
                                                _12489 = texelFetch(PointShadowMap0, ivec3(_12427, _12432, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 1u)
                                            {
                                                _12489 = texelFetch(PointShadowMap1, ivec3(_12427, _12432, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 2u)
                                            {
                                                _12489 = texelFetch(PointShadowMap2, ivec3(_12427, _12432, 0).xy, 0).x;
                                                break;
                                            }
                                            _12489 = texelFetch(PointShadowMap3, ivec3(_12427, _12432, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _12506 = clamp(_7651 + 1, 0, _7639 - 1);
                                        int _12511 = clamp(clamp(_7663 + 1, 0, _7639 - 1) + _7667, _7667, _7671);
                                        float _12568;
                                        do
                                        {
                                            if (_10187 == 0u)
                                            {
                                                _12568 = texelFetch(PointShadowMap0, ivec3(_12506, _12511, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 1u)
                                            {
                                                _12568 = texelFetch(PointShadowMap1, ivec3(_12506, _12511, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10187 == 2u)
                                            {
                                                _12568 = texelFetch(PointShadowMap2, ivec3(_12506, _12511, 0).xy, 0).x;
                                                break;
                                            }
                                            _12568 = texelFetch(PointShadowMap3, ivec3(_12506, _12511, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _10199 = ((((((((float(_10195 >= (_7459.w - _7676)) + ((_11994 >= (_7459.w - _7676)) ? 2.0 : 0.0)) + float(_12075 >= (_7459.w - _7676))) + ((_12162 >= (_7459.w - _7676)) ? 2.0 : 0.0)) + ((_12241 >= (_7459.w - _7676)) ? 4.0 : 0.0)) + ((_12320 >= (_7459.w - _7676)) ? 2.0 : 0.0)) + float(_12410 >= (_7459.w - _7676))) + ((_12489 >= (_7459.w - _7676)) ? 2.0 : 0.0)) + float(_12568 >= (_7459.w - _7676))) * 0.0625;
                                        break;
                                    } while(false);
                                    _10203 = _10199;
                                    _10200 = true;
                                    break;
                                }
                                else
                                {
                                    _10203 = _10206;
                                    _10200 = false;
                                    break;
                                }
                            }
                            if (_10200)
                            {
                                _10202 = _10203;
                                break;
                            }
                            _10202 = 1.0;
                            break;
                        } while(false);
                        _10554 = _10202;
                        _10253 = _10202;
                        break;
                    }
                    _10554 = _10206;
                    _10253 = 1.0;
                    break;
                } while(false);
                _10553 = _10554;
                _10273 = _10186 * _10253;
            }
            else
            {
                _10553 = _10206;
                _10273 = _10186;
            }
            _10552 = _10553;
            _10517 = _10096;
            _10342 = _9910 + _10273;
        }
        else
        {
            uint _5292 = LightIndexList_1._data[_5239] - _1702.ClusterGridData.numPointLights;
            vec3 _7829 = SpotLightsBuffer_1._data[_5292].position - i_worldPos;
            float _7831 = length(_7829);
            vec3 _7836 = _7829 / vec3(max(_7831, 9.9999997473787516355514526367188e-05));
            float _7870 = _7831 / SpotLightsBuffer_1._data[_5292].radius;
            float _7873 = _7870 * _7870;
            float _7878 = clamp(1.0 - (_7873 * _7873), 0.0, 1.0);
            float _7895 = clamp((dot(-_7836, SpotLightsBuffer_1._data[_5292].direction) * SpotLightsBuffer_1._data[_5292].spotScale) + SpotLightsBuffer_1._data[_5292].spotOffset, 0.0, 1.0);
            vec3 _10076;
            do
            {
                float _7925 = clamp(dot(_9797, _7836), 0.0, 1.0);
                if (_7925 <= 0.0)
                {
                    _10076 = vec3(0.0);
                    break;
                }
                vec3 _7934 = normalize(_4137 + _7836);
                float _7940 = max(dot(_9797, _4137), 9.9999997473787516355514526367188e-05);
                float _7945 = clamp(dot(_9797, _7934), 0.0, 1.0);
                vec3 _7956 = mix(vec3(0.039999999105930328369140625), _9799, vec3(i_material.x));
                float _8000 = clamp(1.0 - clamp(dot(_4137, _7934), 0.0, 1.0), 0.0, 1.0);
                float _8003 = _8000 * _8000;
                vec3 _8014 = _7956 + ((vec3(1.0) - _7956) * ((_8003 * _8003) * _8000));
                float _8022 = max(_4166, 0.04500000178813934326171875);
                float _8025 = _8022 * _8022;
                float _8028 = _8025 * _8025;
                float _8036 = max(((_7945 * _7945) * (_8028 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _8050 = max(_4166, 0.04500000178813934326171875);
                float _8057 = ((_8050 * _8050) * _8050) * _8050;
                _10076 = ((((((vec3(1.0) - _8014) * (1.0 - i_material.x)) * _9799) * vec3(0.3183098733425140380859375)) + (_8014 * ((_8028 / ((3.1415927410125732421875 * _8036) * _8036)) * (0.5 / max((_7925 * sqrt(((_7940 * _7940) * (1.0 - _8057)) + _8057)) + (_7940 * sqrt(((_7925 * _7925) * (1.0 - _8057)) + _8057)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_5292].color * SpotLightsBuffer_1._data[_5292].intensity) * (((_7878 * _7878) / max(_7831 * _7831, 9.9999997473787516355514526367188e-05)) * (_7895 * _7895)))) * _7925;
                break;
            } while(false);
            vec3 _10164;
            float _10539;
            if (any(greaterThan(_10076, vec3(0.0))))
            {
                uint _5324 = LightIndexList_1._data[_5239] - _1702.ClusterGridData.numPointLights;
                uint _5327 = LightIndexList_1._data[_5239] - _1702.ClusterGridData.numPointLights;
                float _10144;
                float _10540;
                do
                {
                    if (SpotLightsBuffer_1._data[_5324].shadowIndex < _1256.pointShadowCount)
                    {
                        float _10143;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _10143 = 1.0;
                                break;
                            }
                            vec4 _9513 = _1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].posType;
                            vec4 _9514 = _1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].params;
                            _9515[0] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].vp[0u]);
                            _9515[1] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].vp[1u]);
                            _9515[2] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].vp[2u]);
                            _9515[3] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].vp[3u]);
                            _9515[4] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].vp[4u]);
                            _9515[5] = spvWorkaroundRowMajor(_1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].vp[5u]);
                            float _8184 = length(i_worldPos - _1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].posType.xyz);
                            float _8194 = dot(_9797, i_worldPos - _1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].posType.xyz) / max(_8184, 9.9999997473787516355514526367188e-05);
                            vec3 _8212 = i_worldPos + (_9797 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8184) / _9514.z) * sqrt(clamp(1.0 - (_8194 * _8194), 0.0, 1.0)))));
                            vec3 _8217 = _8212 - _1256.PointShadows[SpotLightsBuffer_1._data[_5324].shadowIndex].posType.xyz;
                            vec3 _8128 = _8217;
                            uint _10132;
                            if (_9513.w < 0.5)
                            {
                                vec3 _8130 = abs(_8217);
                                uint _10133;
                                if ((_8130.x >= _8130.y) && (_8130.x >= _8130.z))
                                {
                                    _10133 = (_8128.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _10134;
                                    if (_8130.y >= _8130.z)
                                    {
                                        _10134 = (_8128.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _10134 = (_8128.z > 0.0) ? 4u : 5u;
                                    }
                                    _10133 = _10134;
                                }
                                _10132 = _10133;
                            }
                            else
                            {
                                _10132 = 0u;
                            }
                            if (_10132 >= uint(_9514.y))
                            {
                                _10143 = 1.0;
                                break;
                            }
                            vec4 _8131 = vec4(_8212, 1.0) * _9515[_10132];
                            if (_8131.w <= _9514.x)
                            {
                                _10143 = 1.0;
                                break;
                            }
                            float _8286 = _8131.x / _8131.w;
                            float _8291 = _8131.y / _8131.w;
                            if ((_9513.w >= 0.5) && ((abs(_8286) > 1.0) || (abs(_8291) > 1.0)))
                            {
                                _10143 = 1.0;
                                break;
                            }
                            int _8311 = int(_9514.z);
                            int _8323 = clamp(int(roundEven((((clamp(_8286, -1.0, 1.0) * 0.5) + 0.5) * float(_8311)) - 0.5)), 0, _8311 - 1);
                            int _8335 = clamp(int(roundEven(((0.5 - (clamp(_8291, -1.0, 1.0) * 0.5)) * float(_8311)) - 0.5)), 0, _8311 - 1);
                            int _8339 = int(_10132) * _8311;
                            int _8343 = (_8339 + _8311) - 1;
                            float _8348 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8131.w);
                            int _8370 = clamp(_8323 + (-1), 0, _8311 - 1);
                            int _8382 = clamp(clamp(_8335 + (-1), 0, _8311 - 1) + _8339, _8339, _8343);
                            float _10139;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 0u)
                                {
                                    _10139 = texelFetch(PointShadowMap0, ivec3(_8370, _8382, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 1u)
                                {
                                    _10139 = texelFetch(PointShadowMap1, ivec3(_8370, _8382, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 2u)
                                {
                                    _10139 = texelFetch(PointShadowMap2, ivec3(_8370, _8382, 0).xy, 0).x;
                                    break;
                                }
                                _10139 = texelFetch(PointShadowMap3, ivec3(_8370, _8382, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11274 = clamp(_8323, 0, _8311 - 1);
                            int _11279 = clamp(clamp(_8335 + (-1), 0, _8311 - 1) + _8339, _8339, _8343);
                            float _11336;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 0u)
                                {
                                    _11336 = texelFetch(PointShadowMap0, ivec3(_11274, _11279, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 1u)
                                {
                                    _11336 = texelFetch(PointShadowMap1, ivec3(_11274, _11279, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 2u)
                                {
                                    _11336 = texelFetch(PointShadowMap2, ivec3(_11274, _11279, 0).xy, 0).x;
                                    break;
                                }
                                _11336 = texelFetch(PointShadowMap3, ivec3(_11274, _11279, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11355 = clamp(_8323 + 1, 0, _8311 - 1);
                            int _11360 = clamp(clamp(_8335 + (-1), 0, _8311 - 1) + _8339, _8339, _8343);
                            float _11417;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 0u)
                                {
                                    _11417 = texelFetch(PointShadowMap0, ivec3(_11355, _11360, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 1u)
                                {
                                    _11417 = texelFetch(PointShadowMap1, ivec3(_11355, _11360, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 2u)
                                {
                                    _11417 = texelFetch(PointShadowMap2, ivec3(_11355, _11360, 0).xy, 0).x;
                                    break;
                                }
                                _11417 = texelFetch(PointShadowMap3, ivec3(_11355, _11360, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11442 = clamp(_8323 + (-1), 0, _8311 - 1);
                            int _11447 = clamp(clamp(_8335, 0, _8311 - 1) + _8339, _8339, _8343);
                            float _11504;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 0u)
                                {
                                    _11504 = texelFetch(PointShadowMap0, ivec3(_11442, _11447, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 1u)
                                {
                                    _11504 = texelFetch(PointShadowMap1, ivec3(_11442, _11447, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 2u)
                                {
                                    _11504 = texelFetch(PointShadowMap2, ivec3(_11442, _11447, 0).xy, 0).x;
                                    break;
                                }
                                _11504 = texelFetch(PointShadowMap3, ivec3(_11442, _11447, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11521 = clamp(_8323, 0, _8311 - 1);
                            int _11526 = clamp(clamp(_8335, 0, _8311 - 1) + _8339, _8339, _8343);
                            float _11583;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 0u)
                                {
                                    _11583 = texelFetch(PointShadowMap0, ivec3(_11521, _11526, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 1u)
                                {
                                    _11583 = texelFetch(PointShadowMap1, ivec3(_11521, _11526, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 2u)
                                {
                                    _11583 = texelFetch(PointShadowMap2, ivec3(_11521, _11526, 0).xy, 0).x;
                                    break;
                                }
                                _11583 = texelFetch(PointShadowMap3, ivec3(_11521, _11526, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11600 = clamp(_8323 + 1, 0, _8311 - 1);
                            int _11605 = clamp(clamp(_8335, 0, _8311 - 1) + _8339, _8339, _8343);
                            float _11662;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 0u)
                                {
                                    _11662 = texelFetch(PointShadowMap0, ivec3(_11600, _11605, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 1u)
                                {
                                    _11662 = texelFetch(PointShadowMap1, ivec3(_11600, _11605, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 2u)
                                {
                                    _11662 = texelFetch(PointShadowMap2, ivec3(_11600, _11605, 0).xy, 0).x;
                                    break;
                                }
                                _11662 = texelFetch(PointShadowMap3, ivec3(_11600, _11605, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11690 = clamp(_8323 + (-1), 0, _8311 - 1);
                            int _11695 = clamp(clamp(_8335 + 1, 0, _8311 - 1) + _8339, _8339, _8343);
                            float _11752;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 0u)
                                {
                                    _11752 = texelFetch(PointShadowMap0, ivec3(_11690, _11695, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 1u)
                                {
                                    _11752 = texelFetch(PointShadowMap1, ivec3(_11690, _11695, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 2u)
                                {
                                    _11752 = texelFetch(PointShadowMap2, ivec3(_11690, _11695, 0).xy, 0).x;
                                    break;
                                }
                                _11752 = texelFetch(PointShadowMap3, ivec3(_11690, _11695, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11769 = clamp(_8323, 0, _8311 - 1);
                            int _11774 = clamp(clamp(_8335 + 1, 0, _8311 - 1) + _8339, _8339, _8343);
                            float _11831;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 0u)
                                {
                                    _11831 = texelFetch(PointShadowMap0, ivec3(_11769, _11774, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 1u)
                                {
                                    _11831 = texelFetch(PointShadowMap1, ivec3(_11769, _11774, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 2u)
                                {
                                    _11831 = texelFetch(PointShadowMap2, ivec3(_11769, _11774, 0).xy, 0).x;
                                    break;
                                }
                                _11831 = texelFetch(PointShadowMap3, ivec3(_11769, _11774, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _11848 = clamp(_8323 + 1, 0, _8311 - 1);
                            int _11853 = clamp(clamp(_8335 + 1, 0, _8311 - 1) + _8339, _8339, _8343);
                            float _11910;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 0u)
                                {
                                    _11910 = texelFetch(PointShadowMap0, ivec3(_11848, _11853, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 1u)
                                {
                                    _11910 = texelFetch(PointShadowMap1, ivec3(_11848, _11853, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_5324].shadowIndex == 2u)
                                {
                                    _11910 = texelFetch(PointShadowMap2, ivec3(_11848, _11853, 0).xy, 0).x;
                                    break;
                                }
                                _11910 = texelFetch(PointShadowMap3, ivec3(_11848, _11853, 0).xy, 0).x;
                                break;
                            } while(false);
                            _10143 = ((((((((float(_10139 >= (_8131.w - _8348)) + ((_11336 >= (_8131.w - _8348)) ? 2.0 : 0.0)) + float(_11417 >= (_8131.w - _8348))) + ((_11504 >= (_8131.w - _8348)) ? 2.0 : 0.0)) + ((_11583 >= (_8131.w - _8348)) ? 4.0 : 0.0)) + ((_11662 >= (_8131.w - _8348)) ? 2.0 : 0.0)) + float(_11752 >= (_8131.w - _8348))) + ((_11831 >= (_8131.w - _8348)) ? 2.0 : 0.0)) + float(_11910 >= (_8131.w - _8348))) * 0.0625;
                            break;
                        } while(false);
                        _10540 = _10096;
                        _10144 = _10143;
                        break;
                    }
                    if (SpotLightsBuffer_1._data[_5324].shadowIndex == 4294967295u)
                    {
                        float _10092;
                        do
                        {
                            uint _10077;
                            _10077 = 0u;
                            bool _10090;
                            float _10093;
                            SPIRV_CROSS_LOOP
                            for (;;)
                            {
                                if (_10077 < _1256.pointShadowCount)
                                {
                                    if (uint(_1256.PointShadows[_10077].posType.w) != 1u)
                                    {
                                        uint _8528 = _10077 + uint(1);
                                        _10077 = _8528;
                                        continue;
                                    }
                                    vec3 _8514 = _1256.PointShadows[_10077].posType.xyz - SpotLightsBuffer_1._data[_5327].position;
                                    if (dot(_8514, _8514) > 9.9999999392252902907785028219223e-09)
                                    {
                                        uint _8528 = _10077 + uint(1);
                                        _10077 = _8528;
                                        continue;
                                    }
                                    float _10089;
                                    do
                                    {
                                        if (i_material.z < 0.5)
                                        {
                                            _10089 = 1.0;
                                            break;
                                        }
                                        vec4 _9503 = _1256.PointShadows[_10077].posType;
                                        vec4 _9504 = _1256.PointShadows[_10077].params;
                                        _9505[0] = spvWorkaroundRowMajor(_1256.PointShadows[_10077].vp[0u]);
                                        _9505[1] = spvWorkaroundRowMajor(_1256.PointShadows[_10077].vp[1u]);
                                        _9505[2] = spvWorkaroundRowMajor(_1256.PointShadows[_10077].vp[2u]);
                                        _9505[3] = spvWorkaroundRowMajor(_1256.PointShadows[_10077].vp[3u]);
                                        _9505[4] = spvWorkaroundRowMajor(_1256.PointShadows[_10077].vp[4u]);
                                        _9505[5] = spvWorkaroundRowMajor(_1256.PointShadows[_10077].vp[5u]);
                                        float _8596 = length(i_worldPos - _1256.PointShadows[_10077].posType.xyz);
                                        float _8606 = dot(_9797, i_worldPos - _1256.PointShadows[_10077].posType.xyz) / max(_8596, 9.9999997473787516355514526367188e-05);
                                        vec3 _8624 = i_worldPos + (_9797 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8596) / _9504.z) * sqrt(clamp(1.0 - (_8606 * _8606), 0.0, 1.0)))));
                                        vec3 _8629 = _8624 - _1256.PointShadows[_10077].posType.xyz;
                                        vec3 _8540 = _8629;
                                        uint _10078;
                                        if (_9503.w < 0.5)
                                        {
                                            vec3 _8542 = abs(_8629);
                                            uint _10079;
                                            if ((_8542.x >= _8542.y) && (_8542.x >= _8542.z))
                                            {
                                                _10079 = (_8540.x > 0.0) ? 0u : 1u;
                                            }
                                            else
                                            {
                                                uint _10080;
                                                if (_8542.y >= _8542.z)
                                                {
                                                    _10080 = (_8540.y > 0.0) ? 2u : 3u;
                                                }
                                                else
                                                {
                                                    _10080 = (_8540.z > 0.0) ? 4u : 5u;
                                                }
                                                _10079 = _10080;
                                            }
                                            _10078 = _10079;
                                        }
                                        else
                                        {
                                            _10078 = 0u;
                                        }
                                        if (_10078 >= uint(_9504.y))
                                        {
                                            _10089 = 1.0;
                                            break;
                                        }
                                        vec4 _8543 = vec4(_8624, 1.0) * _9505[_10078];
                                        if (_8543.w <= _9504.x)
                                        {
                                            _10089 = 1.0;
                                            break;
                                        }
                                        float _8698 = _8543.x / _8543.w;
                                        float _8703 = _8543.y / _8543.w;
                                        if ((_9503.w >= 0.5) && ((abs(_8698) > 1.0) || (abs(_8703) > 1.0)))
                                        {
                                            _10089 = 1.0;
                                            break;
                                        }
                                        int _8723 = int(_9504.z);
                                        int _8735 = clamp(int(roundEven((((clamp(_8698, -1.0, 1.0) * 0.5) + 0.5) * float(_8723)) - 0.5)), 0, _8723 - 1);
                                        int _8747 = clamp(int(roundEven(((0.5 - (clamp(_8703, -1.0, 1.0) * 0.5)) * float(_8723)) - 0.5)), 0, _8723 - 1);
                                        int _8751 = int(_10078) * _8723;
                                        int _8755 = (_8751 + _8723) - 1;
                                        float _8760 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8543.w);
                                        int _8782 = clamp(_8735 + (-1), 0, _8723 - 1);
                                        int _8794 = clamp(clamp(_8747 + (-1), 0, _8723 - 1) + _8751, _8751, _8755);
                                        float _10085;
                                        do
                                        {
                                            if (_10077 == 0u)
                                            {
                                                _10085 = texelFetch(PointShadowMap0, ivec3(_8782, _8794, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 1u)
                                            {
                                                _10085 = texelFetch(PointShadowMap1, ivec3(_8782, _8794, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 2u)
                                            {
                                                _10085 = texelFetch(PointShadowMap2, ivec3(_8782, _8794, 0).xy, 0).x;
                                                break;
                                            }
                                            _10085 = texelFetch(PointShadowMap3, ivec3(_8782, _8794, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10616 = clamp(_8735, 0, _8723 - 1);
                                        int _10621 = clamp(clamp(_8747 + (-1), 0, _8723 - 1) + _8751, _8751, _8755);
                                        float _10678;
                                        do
                                        {
                                            if (_10077 == 0u)
                                            {
                                                _10678 = texelFetch(PointShadowMap0, ivec3(_10616, _10621, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 1u)
                                            {
                                                _10678 = texelFetch(PointShadowMap1, ivec3(_10616, _10621, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 2u)
                                            {
                                                _10678 = texelFetch(PointShadowMap2, ivec3(_10616, _10621, 0).xy, 0).x;
                                                break;
                                            }
                                            _10678 = texelFetch(PointShadowMap3, ivec3(_10616, _10621, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10697 = clamp(_8735 + 1, 0, _8723 - 1);
                                        int _10702 = clamp(clamp(_8747 + (-1), 0, _8723 - 1) + _8751, _8751, _8755);
                                        float _10759;
                                        do
                                        {
                                            if (_10077 == 0u)
                                            {
                                                _10759 = texelFetch(PointShadowMap0, ivec3(_10697, _10702, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 1u)
                                            {
                                                _10759 = texelFetch(PointShadowMap1, ivec3(_10697, _10702, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 2u)
                                            {
                                                _10759 = texelFetch(PointShadowMap2, ivec3(_10697, _10702, 0).xy, 0).x;
                                                break;
                                            }
                                            _10759 = texelFetch(PointShadowMap3, ivec3(_10697, _10702, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10784 = clamp(_8735 + (-1), 0, _8723 - 1);
                                        int _10789 = clamp(clamp(_8747, 0, _8723 - 1) + _8751, _8751, _8755);
                                        float _10846;
                                        do
                                        {
                                            if (_10077 == 0u)
                                            {
                                                _10846 = texelFetch(PointShadowMap0, ivec3(_10784, _10789, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 1u)
                                            {
                                                _10846 = texelFetch(PointShadowMap1, ivec3(_10784, _10789, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 2u)
                                            {
                                                _10846 = texelFetch(PointShadowMap2, ivec3(_10784, _10789, 0).xy, 0).x;
                                                break;
                                            }
                                            _10846 = texelFetch(PointShadowMap3, ivec3(_10784, _10789, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10863 = clamp(_8735, 0, _8723 - 1);
                                        int _10868 = clamp(clamp(_8747, 0, _8723 - 1) + _8751, _8751, _8755);
                                        float _10925;
                                        do
                                        {
                                            if (_10077 == 0u)
                                            {
                                                _10925 = texelFetch(PointShadowMap0, ivec3(_10863, _10868, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 1u)
                                            {
                                                _10925 = texelFetch(PointShadowMap1, ivec3(_10863, _10868, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 2u)
                                            {
                                                _10925 = texelFetch(PointShadowMap2, ivec3(_10863, _10868, 0).xy, 0).x;
                                                break;
                                            }
                                            _10925 = texelFetch(PointShadowMap3, ivec3(_10863, _10868, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _10942 = clamp(_8735 + 1, 0, _8723 - 1);
                                        int _10947 = clamp(clamp(_8747, 0, _8723 - 1) + _8751, _8751, _8755);
                                        float _11004;
                                        do
                                        {
                                            if (_10077 == 0u)
                                            {
                                                _11004 = texelFetch(PointShadowMap0, ivec3(_10942, _10947, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 1u)
                                            {
                                                _11004 = texelFetch(PointShadowMap1, ivec3(_10942, _10947, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 2u)
                                            {
                                                _11004 = texelFetch(PointShadowMap2, ivec3(_10942, _10947, 0).xy, 0).x;
                                                break;
                                            }
                                            _11004 = texelFetch(PointShadowMap3, ivec3(_10942, _10947, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _11032 = clamp(_8735 + (-1), 0, _8723 - 1);
                                        int _11037 = clamp(clamp(_8747 + 1, 0, _8723 - 1) + _8751, _8751, _8755);
                                        float _11094;
                                        do
                                        {
                                            if (_10077 == 0u)
                                            {
                                                _11094 = texelFetch(PointShadowMap0, ivec3(_11032, _11037, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 1u)
                                            {
                                                _11094 = texelFetch(PointShadowMap1, ivec3(_11032, _11037, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 2u)
                                            {
                                                _11094 = texelFetch(PointShadowMap2, ivec3(_11032, _11037, 0).xy, 0).x;
                                                break;
                                            }
                                            _11094 = texelFetch(PointShadowMap3, ivec3(_11032, _11037, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _11111 = clamp(_8735, 0, _8723 - 1);
                                        int _11116 = clamp(clamp(_8747 + 1, 0, _8723 - 1) + _8751, _8751, _8755);
                                        float _11173;
                                        do
                                        {
                                            if (_10077 == 0u)
                                            {
                                                _11173 = texelFetch(PointShadowMap0, ivec3(_11111, _11116, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 1u)
                                            {
                                                _11173 = texelFetch(PointShadowMap1, ivec3(_11111, _11116, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 2u)
                                            {
                                                _11173 = texelFetch(PointShadowMap2, ivec3(_11111, _11116, 0).xy, 0).x;
                                                break;
                                            }
                                            _11173 = texelFetch(PointShadowMap3, ivec3(_11111, _11116, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        int _11190 = clamp(_8735 + 1, 0, _8723 - 1);
                                        int _11195 = clamp(clamp(_8747 + 1, 0, _8723 - 1) + _8751, _8751, _8755);
                                        float _11252;
                                        do
                                        {
                                            if (_10077 == 0u)
                                            {
                                                _11252 = texelFetch(PointShadowMap0, ivec3(_11190, _11195, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 1u)
                                            {
                                                _11252 = texelFetch(PointShadowMap1, ivec3(_11190, _11195, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_10077 == 2u)
                                            {
                                                _11252 = texelFetch(PointShadowMap2, ivec3(_11190, _11195, 0).xy, 0).x;
                                                break;
                                            }
                                            _11252 = texelFetch(PointShadowMap3, ivec3(_11190, _11195, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _10089 = ((((((((float(_10085 >= (_8543.w - _8760)) + ((_10678 >= (_8543.w - _8760)) ? 2.0 : 0.0)) + float(_10759 >= (_8543.w - _8760))) + ((_10846 >= (_8543.w - _8760)) ? 2.0 : 0.0)) + ((_10925 >= (_8543.w - _8760)) ? 4.0 : 0.0)) + ((_11004 >= (_8543.w - _8760)) ? 2.0 : 0.0)) + float(_11094 >= (_8543.w - _8760))) + ((_11173 >= (_8543.w - _8760)) ? 2.0 : 0.0)) + float(_11252 >= (_8543.w - _8760))) * 0.0625;
                                        break;
                                    } while(false);
                                    _10093 = _10089;
                                    _10090 = true;
                                    break;
                                }
                                else
                                {
                                    _10093 = _10096;
                                    _10090 = false;
                                    break;
                                }
                            }
                            if (_10090)
                            {
                                _10092 = _10093;
                                break;
                            }
                            _10092 = 1.0;
                            break;
                        } while(false);
                        _10540 = _10092;
                        _10144 = _10092;
                        break;
                    }
                    _10540 = _10096;
                    _10144 = 1.0;
                    break;
                } while(false);
                _10539 = _10540;
                _10164 = _10076 * _10144;
            }
            else
            {
                _10539 = _10096;
                _10164 = _10076;
            }
            _10552 = _10206;
            _10517 = _10539;
            _10342 = _9910 + _10164;
        }
    }
    vec3 _4333 = (((((max(vec3(1.0) - _4237, vec3(0.0)) * (1.0 - i_material.x)) * _9799) * mix(max(_5011, vec3(0.0)) * _1922.Ibl.intensity, _4279.xyz, vec3(_3847.w))) * _4186) + ((_4237 * mix(max(_5098, vec3(0.0)) * _1922.Ibl.intensity, _4279.xyz, vec3(_3847.w))) * clamp((pow(_4191 + _4186, exp2(((-16.0) * _4166) - 1.0)) - 1.0) + _4186, 0.0, 1.0))) + _9910;
    vec3 _9996;
    if ((((i_sssH.w > 0.5) || ((_3969 & 2097152u) != 0u)) && (_3976 == 0)) && (i_sssN.w > 0.001000000047497451305389404296875))
    {
        vec3 _4352 = -_1651.SunLight.direction;
        bvec3 _4353 = bvec3(_1641.Globals.hasSun != 0u);
        vec3 _4362 = _1651.SunLight.color * _1651.SunLight.intensity;
        bvec3 _4363 = bvec3(_1641.Globals.hasSun != 0u);
        float _4374 = clamp(i_sssS.w, 0.0, 1.0);
        float _4393 = clamp(min(clamp((dot(_9797, vec3(_4353.x ? _4352.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4353.y ? _4352.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4353.z ? _4352.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _4374) / (1.0 + _4374), 0.0, 1.0), clamp(dot(_4333, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_9799 * vec3(_4363.x ? _4362.x : vec3(1.0).x, _4363.y ? _4362.y : vec3(1.0).y, _4363.z ? _4362.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_4374 * 0.1500000059604644775390625)), 0.0, 1.0);
        vec3 _4405 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_4393 * 2.0));
        vec3 _4416 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_4393 - 0.5) * 2.0));
        bvec3 _4417 = bvec3(_4393 < 0.5);
        vec3 _4418 = vec3(_4417.x ? _4405.x : _4416.x, _4417.y ? _4405.y : _4416.y, _4417.z ? _4405.z : _4416.z);
        _9996 = mix(_4333, _4333 * (_4418 / vec3(max(dot(_4418, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(clamp(i_sssN.w, 0.0, 1.0) * (1.0 - i_material.x)));
    }
    else
    {
        _9996 = _4333;
    }
    vec3 _4442 = _9996 + i_emissive;
    vec3 _10045;
    if (_3976 == 1)
    {
        _10045 = _9799 + i_emissive;
    }
    else
    {
        vec3 _10046;
        if (_3976 == 2)
        {
            vec3 _4459 = -_1651.SunLight.direction;
            bvec3 _4460 = bvec3(_1641.Globals.hasSun != 0u);
            vec3 _4461 = vec3(_4460.x ? _4459.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4460.y ? _4459.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4460.z ? _4459.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _4469 = _1651.SunLight.color * _1651.SunLight.intensity;
            bvec3 _4470 = bvec3(_1641.Globals.hasSun != 0u);
            float _8913 = clamp(dot(_9797, normalize(_4137 + _4461)), 0.0, 1.0);
            float _8931 = ((_8913 * _8913) * (-0.999997437000274658203125)) + 1.0;
            _10046 = _4442 + ((vec3(_4470.x ? _4469.x : vec3(1.0).x, _4470.y ? _4469.y : vec3(1.0).y, _4470.z ? _4469.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _8931) * _8931, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_9797, _4137), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_9797, _4461), 0.0, 1.0));
        }
        else
        {
            vec3 _10047;
            if (_3976 == 3)
            {
                vec3 _8952 = reflect(-_4137, _9797);
                vec3 _8983 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_8952.y, 0.0, 1.0), 0.64999997615814208984375)));
                vec3 _8992 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_8952.y * (-2.5), 0.0, 1.0)));
                bvec3 _8993 = bvec3(_8952.y >= 0.0);
                vec3 _9001 = mix(vec3(0.07999999821186065673828125), _9799, vec3(0.85000002384185791015625));
                _10047 = (_4442 * 0.3499999940395355224609375) + ((vec3(_8993.x ? _8983.x : _8992.x, _8993.y ? _8983.y : _8992.y, _8993.z ? _8983.z : _8992.z) * (_9001 + ((vec3(1.0) - _9001) * pow(clamp(1.0 - clamp(dot(_9797, _4137), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4166 * 0.75)));
            }
            else
            {
                vec3 _10048;
                if (_3976 == 4)
                {
                    _10048 = (_9799 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_9797, _4137), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                }
                else
                {
                    vec3 _10049;
                    if (_3976 == 5)
                    {
                        vec3 _4514 = -_1651.SunLight.direction;
                        bvec3 _4515 = bvec3(_1641.Globals.hasSun != 0u);
                        vec3 _4516 = vec3(_4515.x ? _4514.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4515.y ? _4514.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4515.z ? _4514.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                        vec3 _4524 = _1651.SunLight.color * _1651.SunLight.intensity;
                        bvec3 _4525 = bvec3(_1641.Globals.hasSun != 0u);
                        vec3 _4526 = vec3(_4525.x ? _4524.x : vec3(1.0).x, _4525.y ? _4524.y : vec3(1.0).y, _4525.z ? _4524.z : vec3(1.0).z);
                        float _9055 = dot(_9797, _4516);
                        _10049 = ((((_9799 * _4526) * ((_9055 > 0.550000011920928955078125) ? 1.0 : ((_9055 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_4526 * ((step(0.959999978542327880859375, clamp(dot(_9797, normalize(_4137 + _4516)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_9797, _4137), 0.0, 1.0)) * 0.25)))) * _4186) + i_emissive;
                    }
                    else
                    {
                        vec3 _10050;
                        if (_3976 == 6)
                        {
                            vec3 _9104 = _9799 * 2.2000000476837158203125;
                            bvec3 _9105 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                            _10050 = vec3(_9105.x ? i_emissive.x : _9104.x, _9105.y ? i_emissive.y : _9104.y, _9105.z ? i_emissive.z : _9104.z);
                        }
                        else
                        {
                            _10050 = _4442;
                        }
                        _10049 = _10050;
                    }
                    _10048 = _10049;
                }
                _10047 = _10048;
            }
            _10046 = _10047;
        }
        _10045 = _10046;
    }
    float _10062;
    if ((_3969 & 8388608u) != 0u)
    {
        _10062 = i_baseColor.w * _9791;
    }
    else
    {
        _10062 = i_baseColor.w;
    }
    vec3 _10060;
    if (_3981 > 0.0040000001899898052215576171875)
    {
        vec3 _4569 = -_1651.SunLight.direction;
        bvec3 _4570 = bvec3(_1641.Globals.hasSun != 0u);
        vec3 _4571 = vec3(_4570.x ? _4569.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4570.y ? _4569.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4570.z ? _4569.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
        vec3 _4579 = _1651.SunLight.color * _1651.SunLight.intensity;
        bvec3 _4580 = bvec3(_1641.Globals.hasSun != 0u);
        float _9126 = clamp(dot(_9797, normalize(_4137 + _4571)), 0.0, 1.0);
        float _9144 = ((_9126 * _9126) * (-0.999997437000274658203125)) + 1.0;
        vec3 _9165 = reflect(-_4137, _9797);
        vec3 _9196 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_9165.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _9205 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_9165.y * (-2.5), 0.0, 1.0)));
        bvec3 _9206 = bvec3(_9165.y >= 0.0);
        _10060 = _10045 + ((((vec3(_4580.x ? _4579.x : vec3(1.0).x, _4580.y ? _4579.y : vec3(1.0).y, _4580.z ? _4579.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _9144) * _9144, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_9797, _4137), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_9797, _4571), 0.0, 1.0)) + ((((vec3(_9206.x ? _9196.x : _9205.x, _9206.y ? _9196.y : _9205.y, _9206.z ? _9196.z : _9205.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_9797, _4137), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4191, 5.0)))) * 0.550000011920928955078125)) * _3981);
    }
    else
    {
        _10060 = _10045;
    }
    vec3 _10063;
    float _10073;
    if (_3986 > 0.0040000001899898052215576171875)
    {
        float _4615 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4191, 5.0));
        vec3 _9236 = reflect(-_4137, _9797);
        vec3 _9267 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_9236.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _9276 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_9236.y * (-2.5), 0.0, 1.0)));
        bvec3 _9277 = bvec3(_9236.y >= 0.0);
        vec3 _9285 = mix(vec3(0.07999999821186065673828125), mix(_9799, vec3(1.0), vec3(_4615)), vec3(0.85000002384185791015625));
        _10073 = mix(_10062, clamp((_4615 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _3986);
        _10063 = mix(_10060, (((vec3(_9277.x ? _9267.x : _9276.x, _9277.y ? _9267.y : _9276.y, _9277.z ? _9267.z : _9276.z) * (_9285 + ((vec3(1.0) - _9285) * pow(clamp(1.0 - clamp(dot(_9797, _4137), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4166 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_10060 * 0.3499999940395355224609375), vec3(_3986));
    }
    else
    {
        _10073 = _10062;
        _10063 = _10060;
    }
    vec3 _10065;
    if (i_fogParams.z > 0.0)
    {
        _10065 = mix(_10063, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
    }
    else
    {
        _10065 = _10063;
    }
    vec3 _10067;
    if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
    {
        vec3 _10066;
        if (_1641.Globals.hasSun != 0u)
        {
            _10066 = mix(i_aerialColor.xyz, _1651.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4137, -_1651.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
        }
        else
        {
            _10066 = i_aerialColor.xyz;
        }
        _10067 = mix(_10065, _10066, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
    }
    else
    {
        _10067 = _10065;
    }
    uint _4750 = (_1641.Globals.qualityFlags >> 8u) & 255u;
    vec3 _10069;
    do
    {
        if (_4750 == 1u)
        {
            vec3 _9337 = max(_10067, vec3(0.0));
            vec3 _9355 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _9337), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _9337), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _9337)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
            vec3 _9382 = _9355 * _9355;
            vec3 _9385 = _9382 * _9382;
            vec3 _9410 = (((((((_9385 * 15.5) * _9382) - ((_9385 * 40.1399993896484375) * _9355)) + (_9385 * 31.95999908447265625)) - ((_9382 * 6.868000030517578125) * _9355)) + (_9382 * 0.4298000037670135498046875)) + (_9355 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
            vec3 _9368 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _9410), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _9410), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _9410)), vec3(0.0), vec3(1.0));
            _10069 = mix(vec3(0.0), pow(max(_9368, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _9368));
            break;
        }
        if (_4750 == 2u)
        {
            vec3 _10068;
            do
            {
                vec3 _9423 = max(_10067, vec3(0.0));
                vec3 _9413 = _9423;
                float _9431 = min(_9413.x, min(_9413.y, _9413.z));
                _9413 = _9423 - vec3((_9431 < 0.07999999821186065673828125) ? (_9431 - ((6.25 * _9431) * _9431)) : 0.039999999105930328369140625);
                float _9446 = _9413.x;
                float _9448 = _9413.y;
                float _9450 = _9413.z;
                float _9452 = max(_9446, max(_9448, _9450));
                if (_9452 < 0.7599999904632568359375)
                {
                    _10068 = _9413;
                    break;
                }
                float _9462 = 1.0 - (0.057599999010562896728515625 / (_9452 + (-0.519999980926513671875)));
                vec3 _9466 = _9413;
                vec3 _9467 = _9466 * (_9462 / _9452);
                _9413 = _9467;
                _10068 = mix(_9467, vec3(_9462), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_9452 - _9462)) + 1.0))));
                break;
            } while(false);
            _10069 = _10068;
            break;
        }
        _10069 = clamp((_10067 * ((_10067 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_10067 * ((_10067 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
        break;
    } while(false);
    _entryPointOutput = vec4(_10069, _10073);
}

