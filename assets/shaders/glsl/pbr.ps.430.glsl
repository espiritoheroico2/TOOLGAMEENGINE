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

float _8683;

layout(binding = 2, std140) uniform CsmCB
{
    CsmData Csm;
} _722;

layout(binding = 7, std140) uniform PointShadowCB
{
    uint pointShadowCount;
    uint _pointShadowPad0;
    uint _pointShadowPad1;
    uint _pointShadowPad2;
    layout(row_major) PointShadowLight PointShadows[4];
} _1233;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1568;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1578;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1623;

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
} _1823;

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
layout(location = 19) flat in uint i_texFilter;
layout(location = 0) out vec4 _entryPointOutput;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main()
{
    vec2 _3614 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
    vec3 _3617 = dFdx(i_worldPos);
    vec3 _3620 = dFdy(i_worldPos);
    vec2 _3622 = dFdx(_3614);
    vec2 _3466 = _3622;
    vec2 _3624 = dFdy(_3614);
    vec2 _3467 = _3624;
    uint _3632 = uint(max(i_texInfo.z, 0.0) + 0.5);
    int _3639 = int((_3632 >> 1u) & 15u);
    float _3644 = float((_3632 >> 5u) & 127u) * 0.0078740157186985015869140625;
    float _3649 = float((_3632 >> 12u) & 127u) * 0.0078740157186985015869140625;
    uint _3659 = ((_3632 & 4194304u) != 0u) ? 0u : i_texFilter;
    float _8425;
    vec3 _8433;
    if ((_3632 & 1u) != 0u)
    {
        vec4 _8422;
        SPIRV_CROSS_BRANCH
        switch (_3659)
        {
            case 0u:
            {
                _8422 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexNearest, _3614, _3622, _3624);
                break;
            }
            case 1u:
            {
                _8422 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexBilinear, _3614, _3622, _3624);
                break;
            }
            case 2u:
            {
                _8422 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexTrilinear, _3614, _3622, _3624);
                break;
            }
            case 3u:
            {
                _8422 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso2, _3614, _3622, _3624);
                break;
            }
            case 4u:
            {
                _8422 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso4, _3614, _3622, _3624);
                break;
            }
            case 5u:
            {
                _8422 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso8, _3614, _3622, _3624);
                break;
            }
            default:
            {
                _8422 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso16, _3614, _3622, _3624);
                break;
            }
        }
        vec4 _3478 = _8422;
        _8433 = i_baseColor.xyz * _8422.xyz;
        _8425 = _3478.w;
    }
    else
    {
        _8433 = i_baseColor.xyz;
        _8425 = 1.0;
    }
    if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _8425) < i_normalInfo.y))
    {
        discard;
    }
    vec3 _3696 = normalize(i_normal);
    vec3 _8431;
    if (i_normalInfo.x > 0.0)
    {
        vec4 _8428;
        SPIRV_CROSS_BRANCH
        switch (_3659)
        {
            case 0u:
            {
                _8428 = textureGrad(SPIRV_Cross_CombinedNormalMapTexNearest, _3614, _3622, _3624);
                break;
            }
            case 1u:
            {
                _8428 = textureGrad(SPIRV_Cross_CombinedNormalMapTexBilinear, _3614, _3622, _3624);
                break;
            }
            case 2u:
            {
                _8428 = textureGrad(SPIRV_Cross_CombinedNormalMapTexTrilinear, _3614, _3622, _3624);
                break;
            }
            case 3u:
            {
                _8428 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso2, _3614, _3622, _3624);
                break;
            }
            case 4u:
            {
                _8428 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso4, _3614, _3622, _3624);
                break;
            }
            case 5u:
            {
                _8428 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso8, _3614, _3622, _3624);
                break;
            }
            default:
            {
                _8428 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso16, _3614, _3622, _3624);
                break;
            }
        }
        vec4 _3488 = _8428;
        vec2 _3711 = (_8428.xy * 2.0) - vec2(1.0);
        vec2 _3494 = _3711;
        vec3 _3496 = vec3(_3494.x, -_3494.y, (_3488.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_3711, _3711))) : ((_3488.z * 2.0) - 1.0));
        vec3 _3735 = cross(_3620, _3696);
        vec3 _3738 = cross(_3696, _3617);
        vec3 _3747 = (_3735 * _3466.x) + (_3738 * _3467.x);
        vec3 _3756 = (_3735 * _3466.y) + (_3738 * _3467.y);
        float _3765 = inversesqrt(max(max(dot(_3747, _3747), dot(_3756, _3756)), 9.9999999600419720025001879548654e-13));
        _8431 = normalize(mix(_3696, normalize(((_3747 * (_3496.x * _3765)) + (_3756 * (_3496.y * _3765))) + (_3696 * _3496.z)), vec3(i_normalInfo.x)));
    }
    else
    {
        _8431 = _3696;
    }
    vec3 _3797 = normalize(i_toCam);
    float _3804 = max(i_material.y, 0.04500000178813934326171875);
    vec4 _3823 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    float _3824 = _3823.x;
    float _3829 = max(dot(_8431, _3797), 9.9999997473787516355514526367188e-05);
    float _4501 = clamp((clamp(_3829, 0.0, 1.0) * 32.0) - 0.5, 0.0, 31.0);
    float _4506 = clamp((clamp(_3804, 0.0, 1.0) * 32.0) - 0.5, 0.0, 31.0);
    int _4508 = int(_4501);
    int _4510 = int(_4506);
    int _4513 = min((_4508 + 1), 31);
    int _4516 = min((_4510 + 1), 31);
    float _4520 = _4501 - float(_4508);
    vec2 _3507 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_4508, _4510, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_4513, _4510, 0).xy, 0).xy), vec2(_4520)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_4508, _4516, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_4513, _4516, 0).xy, 0).xy), vec2(_4520)), vec2(_4506 - float(_4510)));
    vec3 _3845 = (mix(vec3(0.039999999105930328369140625), _8433, vec3(i_material.x)) * _3507.x) + vec3(_3507.y);
    float _4596 = _3804 * _3804;
    float _4599 = clamp(1.0 - _4596, 0.0, 1.0);
    vec4 _3887 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    vec4 _3514 = _3887;
    vec3 _3516 = _8431;
    vec3 _4690 = (((((((_1823.Ibl.sh[0].xyz + (_1823.Ibl.sh[1].xyz * _3516.y)) + (_1823.Ibl.sh[2].xyz * _3516.z)) + (_1823.Ibl.sh[3].xyz * _3516.x)) + (_1823.Ibl.sh[4].xyz * (_3516.x * _3516.y))) + (_1823.Ibl.sh[5].xyz * (_3516.y * _3516.z))) + (_1823.Ibl.sh[6].xyz * (((3.0 * _3516.z) * _3516.z) - 1.0))) + (_1823.Ibl.sh[7].xyz * (_3516.x * _3516.z))) + (_1823.Ibl.sh[8].xyz * ((_3516.x * _3516.x) - (_3516.y * _3516.y)));
    vec3 _3517 = normalize(mix(_8431, (_8431 * (2.0 * dot(_8431, _3797))) - _3797, vec3(_4599 * (sqrt(_4599) + _4596))));
    vec3 _4777 = (((((((_1823.Ibl.sh[0].xyz + (_1823.Ibl.sh[1].xyz * _3517.y)) + (_1823.Ibl.sh[2].xyz * _3517.z)) + (_1823.Ibl.sh[3].xyz * _3517.x)) + (_1823.Ibl.sh[4].xyz * (_3517.x * _3517.y))) + (_1823.Ibl.sh[5].xyz * (_3517.y * _3517.z))) + (_1823.Ibl.sh[6].xyz * (((3.0 * _3517.z) * _3517.z) - 1.0))) + (_1823.Ibl.sh[7].xyz * (_3517.x * _3517.z))) + (_1823.Ibl.sh[8].xyz * ((_3517.x * _3517.x) - (_3517.y * _3517.y)));
    vec3 _8543;
    if (_1568.Globals.hasSun != 0u)
    {
        vec3 _8436;
        do
        {
            float _5044 = clamp(dot(_8431, -_1578.SunLight.direction), 0.0, 1.0);
            if (_5044 <= 0.0)
            {
                _8436 = vec3(0.0);
                break;
            }
            vec3 _5053 = normalize(_3797 - _1578.SunLight.direction);
            float _5059 = max(dot(_8431, _3797), 9.9999997473787516355514526367188e-05);
            float _5064 = clamp(dot(_8431, _5053), 0.0, 1.0);
            vec3 _5075 = mix(vec3(0.039999999105930328369140625), _8433, vec3(i_material.x));
            float _5119 = clamp(1.0 - clamp(dot(_3797, _5053), 0.0, 1.0), 0.0, 1.0);
            float _5122 = _5119 * _5119;
            vec3 _5133 = _5075 + ((vec3(1.0) - _5075) * ((_5122 * _5122) * _5119));
            float _5141 = max(_3804, 0.04500000178813934326171875);
            float _5144 = _5141 * _5141;
            float _5147 = _5144 * _5144;
            float _5155 = max(((_5064 * _5064) * (_5147 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
            float _5169 = max(_3804, 0.04500000178813934326171875);
            float _5176 = ((_5169 * _5169) * _5169) * _5169;
            _8436 = ((((((vec3(1.0) - _5133) * (1.0 - i_material.x)) * _8433) * vec3(0.3183098733425140380859375)) + (_5133 * ((_5147 / ((3.1415927410125732421875 * _5155) * _5155)) * (0.5 / max((_5044 * sqrt(((_5059 * _5059) * (1.0 - _5176)) + _5176)) + (_5059 * sqrt(((_5044 * _5044) * (1.0 - _5176)) + _5176)), 9.9999997473787516355514526367188e-06))))) * (_1578.SunLight.color * _1578.SunLight.intensity)) * _5044;
            break;
        } while(false);
        float _8491;
        do
        {
            if (i_sunFromRt > 0.5)
            {
                _8491 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                break;
            }
            float _8490;
            do
            {
                uint _8438;
                _8438 = 0u;
                uint _5267;
                for (; (_8438 < _722.Csm.cascadeCount) && (i_viewDepth > _722.Csm.cascades[_8438].splitFar); _8438 = _5267)
                {
                    _5267 = _8438 + uint(1);
                }
                if (_8438 >= _722.Csm.cascadeCount)
                {
                    _8490 = 1.0;
                    break;
                }
                float _8458;
                do
                {
                    vec4 _5401 = vec4(i_worldPos + (_8431 * (_722.Csm.normalBias * _722.Csm.cascades[_8438].texelWorldSize)), 1.0) * _722.Csm.cascades[_8438].viewProj;
                    vec3 _5342 = _5401.xyz;
                    if (any(greaterThan(abs(_5401.xy), vec2(1.0))) || (_5342.z > 1.0))
                    {
                        _8458 = 1.0;
                        break;
                    }
                    float _5421 = _5342.z - (_722.Csm.depthBias / _722.Csm.cascades[_8438].depthRange);
                    vec2 _5434 = vec2((_5342.x * 0.5) + 0.5, 0.5 - (_5342.y * 0.5)) * _722.Csm.shadowMapSize;
                    int _5437 = int(_722.Csm.shadowMapSize) - 1;
                    vec2 _5440 = _5434 - vec2(0.5);
                    float _8449;
                    if (_722.Csm.pcfTaps >= 9u)
                    {
                        vec2 _5448 = floor(_5434);
                        vec2 _5350 = _5440 - _5448;
                        float _5351[3] = float[]((0.5 * (0.5 - _5350.x)) * (0.5 - _5350.x), 0.75 - (_5350.x * _5350.x), (0.5 * (0.5 + _5350.x)) * (0.5 + _5350.x));
                        float _5352[3] = float[]((0.5 * (0.5 - _5350.y)) * (0.5 - _5350.y), 0.75 - (_5350.y * _5350.y), (0.5 * (0.5 + _5350.y)) * (0.5 + _5350.y));
                        ivec2 _5518 = clamp(ivec2(_5448) + ivec2(-1), ivec2(0), ivec2(_5437));
                        float _8454;
                        do
                        {
                            if (_8438 == 0u)
                            {
                                _8454 = texelFetch(CsmMap0, ivec3(_5518, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 1u)
                            {
                                _8454 = texelFetch(CsmMap1, ivec3(_5518, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 2u)
                            {
                                _8454 = texelFetch(CsmMap2, ivec3(_5518, 0).xy, 0).x;
                                break;
                            }
                            _8454 = texelFetch(CsmMap3, ivec3(_5518, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11139 = clamp(ivec2(_5448) + ivec2(0, -1), ivec2(0), ivec2(_5437));
                        float _11200;
                        do
                        {
                            if (_8438 == 0u)
                            {
                                _11200 = texelFetch(CsmMap0, ivec3(_11139, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 1u)
                            {
                                _11200 = texelFetch(CsmMap1, ivec3(_11139, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 2u)
                            {
                                _11200 = texelFetch(CsmMap2, ivec3(_11139, 0).xy, 0).x;
                                break;
                            }
                            _11200 = texelFetch(CsmMap3, ivec3(_11139, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11219 = clamp(ivec2(_5448) + ivec2(1, -1), ivec2(0), ivec2(_5437));
                        float _11280;
                        do
                        {
                            if (_8438 == 0u)
                            {
                                _11280 = texelFetch(CsmMap0, ivec3(_11219, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 1u)
                            {
                                _11280 = texelFetch(CsmMap1, ivec3(_11219, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 2u)
                            {
                                _11280 = texelFetch(CsmMap2, ivec3(_11219, 0).xy, 0).x;
                                break;
                            }
                            _11280 = texelFetch(CsmMap3, ivec3(_11219, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11303 = clamp(ivec2(_5448) + ivec2(-1, 0), ivec2(0), ivec2(_5437));
                        float _11364;
                        do
                        {
                            if (_8438 == 0u)
                            {
                                _11364 = texelFetch(CsmMap0, ivec3(_11303, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 1u)
                            {
                                _11364 = texelFetch(CsmMap1, ivec3(_11303, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 2u)
                            {
                                _11364 = texelFetch(CsmMap2, ivec3(_11303, 0).xy, 0).x;
                                break;
                            }
                            _11364 = texelFetch(CsmMap3, ivec3(_11303, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11381 = clamp(ivec2(_5448), ivec2(0), ivec2(_5437));
                        float _11442;
                        do
                        {
                            if (_8438 == 0u)
                            {
                                _11442 = texelFetch(CsmMap0, ivec3(_11381, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 1u)
                            {
                                _11442 = texelFetch(CsmMap1, ivec3(_11381, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 2u)
                            {
                                _11442 = texelFetch(CsmMap2, ivec3(_11381, 0).xy, 0).x;
                                break;
                            }
                            _11442 = texelFetch(CsmMap3, ivec3(_11381, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11459 = clamp(ivec2(_5448) + ivec2(1, 0), ivec2(0), ivec2(_5437));
                        float _11520;
                        do
                        {
                            if (_8438 == 0u)
                            {
                                _11520 = texelFetch(CsmMap0, ivec3(_11459, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 1u)
                            {
                                _11520 = texelFetch(CsmMap1, ivec3(_11459, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 2u)
                            {
                                _11520 = texelFetch(CsmMap2, ivec3(_11459, 0).xy, 0).x;
                                break;
                            }
                            _11520 = texelFetch(CsmMap3, ivec3(_11459, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11546 = clamp(ivec2(_5448) + ivec2(-1, 1), ivec2(0), ivec2(_5437));
                        float _11607;
                        do
                        {
                            if (_8438 == 0u)
                            {
                                _11607 = texelFetch(CsmMap0, ivec3(_11546, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 1u)
                            {
                                _11607 = texelFetch(CsmMap1, ivec3(_11546, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 2u)
                            {
                                _11607 = texelFetch(CsmMap2, ivec3(_11546, 0).xy, 0).x;
                                break;
                            }
                            _11607 = texelFetch(CsmMap3, ivec3(_11546, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11624 = clamp(ivec2(_5448) + ivec2(0, 1), ivec2(0), ivec2(_5437));
                        float _11685;
                        do
                        {
                            if (_8438 == 0u)
                            {
                                _11685 = texelFetch(CsmMap0, ivec3(_11624, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 1u)
                            {
                                _11685 = texelFetch(CsmMap1, ivec3(_11624, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 2u)
                            {
                                _11685 = texelFetch(CsmMap2, ivec3(_11624, 0).xy, 0).x;
                                break;
                            }
                            _11685 = texelFetch(CsmMap3, ivec3(_11624, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11702 = clamp(ivec2(_5448) + ivec2(1), ivec2(0), ivec2(_5437));
                        float _11763;
                        do
                        {
                            if (_8438 == 0u)
                            {
                                _11763 = texelFetch(CsmMap0, ivec3(_11702, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 1u)
                            {
                                _11763 = texelFetch(CsmMap1, ivec3(_11702, 0).xy, 0).x;
                                break;
                            }
                            if (_8438 == 2u)
                            {
                                _11763 = texelFetch(CsmMap2, ivec3(_11702, 0).xy, 0).x;
                                break;
                            }
                            _11763 = texelFetch(CsmMap3, ivec3(_11702, 0).xy, 0).x;
                            break;
                        } while(false);
                        float _11767 = (((((((((_5351[0] * _5352[0]) * float(_5421 <= _8454)) + ((_5351[1] * _5352[0]) * float(_5421 <= _11200))) + ((_5351[2] * _5352[0]) * float(_5421 <= _11280))) + ((_5351[0] * _5352[1]) * float(_5421 <= _11364))) + ((_5351[1] * _5352[1]) * float(_5421 <= _11442))) + ((_5351[2] * _5352[1]) * float(_5421 <= _11520))) + ((_5351[0] * _5352[2]) * float(_5421 <= _11607))) + ((_5351[1] * _5352[2]) * float(_5421 <= _11685))) + ((_5351[2] * _5352[2]) * float(_5421 <= _11763));
                        _8449 = _11767;
                    }
                    else
                    {
                        float _8451;
                        if (_722.Csm.pcfTaps >= 4u)
                        {
                            vec2 _5549 = floor(_5440);
                            vec2 _5359 = _5440 - _5549;
                            ivec2 _5571 = clamp(ivec2(_5549), ivec2(0), ivec2(_5437));
                            float _8443;
                            do
                            {
                                if (_8438 == 0u)
                                {
                                    _8443 = texelFetch(CsmMap0, ivec3(_5571, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 1u)
                                {
                                    _8443 = texelFetch(CsmMap1, ivec3(_5571, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 2u)
                                {
                                    _8443 = texelFetch(CsmMap2, ivec3(_5571, 0).xy, 0).x;
                                    break;
                                }
                                _8443 = texelFetch(CsmMap3, ivec3(_5571, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _11783 = clamp(ivec2(_5549) + ivec2(1, 0), ivec2(0), ivec2(_5437));
                            float _11854;
                            do
                            {
                                if (_8438 == 0u)
                                {
                                    _11854 = texelFetch(CsmMap0, ivec3(_11783, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 1u)
                                {
                                    _11854 = texelFetch(CsmMap1, ivec3(_11783, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 2u)
                                {
                                    _11854 = texelFetch(CsmMap2, ivec3(_11783, 0).xy, 0).x;
                                    break;
                                }
                                _11854 = texelFetch(CsmMap3, ivec3(_11783, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _11875 = clamp(ivec2(_5549) + ivec2(0, 1), ivec2(0), ivec2(_5437));
                            float _11946;
                            do
                            {
                                if (_8438 == 0u)
                                {
                                    _11946 = texelFetch(CsmMap0, ivec3(_11875, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 1u)
                                {
                                    _11946 = texelFetch(CsmMap1, ivec3(_11875, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 2u)
                                {
                                    _11946 = texelFetch(CsmMap2, ivec3(_11875, 0).xy, 0).x;
                                    break;
                                }
                                _11946 = texelFetch(CsmMap3, ivec3(_11875, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _11961 = clamp(ivec2(_5549) + ivec2(1), ivec2(0), ivec2(_5437));
                            float _12032;
                            do
                            {
                                if (_8438 == 0u)
                                {
                                    _12032 = texelFetch(CsmMap0, ivec3(_11961, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 1u)
                                {
                                    _12032 = texelFetch(CsmMap1, ivec3(_11961, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 2u)
                                {
                                    _12032 = texelFetch(CsmMap2, ivec3(_11961, 0).xy, 0).x;
                                    break;
                                }
                                _12032 = texelFetch(CsmMap3, ivec3(_11961, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8451 = (((((1.0 - _5359.x) * (1.0 - _5359.y)) * float(_5421 <= _8443)) + ((_5359.x * (1.0 - _5359.y)) * float(_5421 <= _11854))) + (((1.0 - _5359.x) * _5359.y) * float(_5421 <= _11946))) + ((_5359.x * _5359.y) * float(_5421 <= _12032));
                        }
                        else
                        {
                            ivec2 _5613 = clamp(ivec2(floor(_5434)), ivec2(0), ivec2(_5437));
                            float _8439;
                            do
                            {
                                if (_8438 == 0u)
                                {
                                    _8439 = texelFetch(CsmMap0, ivec3(_5613, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 1u)
                                {
                                    _8439 = texelFetch(CsmMap1, ivec3(_5613, 0).xy, 0).x;
                                    break;
                                }
                                if (_8438 == 2u)
                                {
                                    _8439 = texelFetch(CsmMap2, ivec3(_5613, 0).xy, 0).x;
                                    break;
                                }
                                _8439 = texelFetch(CsmMap3, ivec3(_5613, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8451 = float(_5421 <= _8439);
                        }
                        _8449 = _8451;
                    }
                    _8458 = _8449;
                    break;
                } while(false);
                float _5300 = _722.Csm.blendFraction * (_722.Csm.cascades[_8438].splitFar - _722.Csm.cascades[_8438].splitNear);
                float _8489;
                if ((((_8438 + 1u) < _722.Csm.cascadeCount) && (_5300 > 0.0)) && (i_viewDepth > (_722.Csm.cascades[_8438].splitFar - _5300)))
                {
                    uint _5328 = _8438 + 1u;
                    float _8488;
                    do
                    {
                        vec4 _5901 = vec4(i_worldPos + (_8431 * (_722.Csm.normalBias * _722.Csm.cascades[_5328].texelWorldSize)), 1.0) * _722.Csm.cascades[_5328].viewProj;
                        vec3 _5842 = _5901.xyz;
                        if (any(greaterThan(abs(_5901.xy), vec2(1.0))) || (_5842.z > 1.0))
                        {
                            _8488 = 1.0;
                            break;
                        }
                        float _5921 = _5842.z - (_722.Csm.depthBias / _722.Csm.cascades[_5328].depthRange);
                        vec2 _5934 = vec2((_5842.x * 0.5) + 0.5, 0.5 - (_5842.y * 0.5)) * _722.Csm.shadowMapSize;
                        int _5937 = int(_722.Csm.shadowMapSize) - 1;
                        vec2 _5940 = _5934 - vec2(0.5);
                        float _8479;
                        if (_722.Csm.pcfTaps >= 9u)
                        {
                            vec2 _5948 = floor(_5934);
                            vec2 _5850 = _5940 - _5948;
                            float _5851[3] = float[]((0.5 * (0.5 - _5850.x)) * (0.5 - _5850.x), 0.75 - (_5850.x * _5850.x), (0.5 * (0.5 + _5850.x)) * (0.5 + _5850.x));
                            float _5852[3] = float[]((0.5 * (0.5 - _5850.y)) * (0.5 - _5850.y), 0.75 - (_5850.y * _5850.y), (0.5 * (0.5 + _5850.y)) * (0.5 + _5850.y));
                            ivec2 _6018 = clamp(ivec2(_5948) + ivec2(-1), ivec2(0), ivec2(_5937));
                            float _8484;
                            do
                            {
                                if (_5328 == 0u)
                                {
                                    _8484 = texelFetch(CsmMap0, ivec3(_6018, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 1u)
                                {
                                    _8484 = texelFetch(CsmMap1, ivec3(_6018, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 2u)
                                {
                                    _8484 = texelFetch(CsmMap2, ivec3(_6018, 0).xy, 0).x;
                                    break;
                                }
                                _8484 = texelFetch(CsmMap3, ivec3(_6018, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10224 = clamp(ivec2(_5948) + ivec2(0, -1), ivec2(0), ivec2(_5937));
                            float _10285;
                            do
                            {
                                if (_5328 == 0u)
                                {
                                    _10285 = texelFetch(CsmMap0, ivec3(_10224, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 1u)
                                {
                                    _10285 = texelFetch(CsmMap1, ivec3(_10224, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 2u)
                                {
                                    _10285 = texelFetch(CsmMap2, ivec3(_10224, 0).xy, 0).x;
                                    break;
                                }
                                _10285 = texelFetch(CsmMap3, ivec3(_10224, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10304 = clamp(ivec2(_5948) + ivec2(1, -1), ivec2(0), ivec2(_5937));
                            float _10365;
                            do
                            {
                                if (_5328 == 0u)
                                {
                                    _10365 = texelFetch(CsmMap0, ivec3(_10304, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 1u)
                                {
                                    _10365 = texelFetch(CsmMap1, ivec3(_10304, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 2u)
                                {
                                    _10365 = texelFetch(CsmMap2, ivec3(_10304, 0).xy, 0).x;
                                    break;
                                }
                                _10365 = texelFetch(CsmMap3, ivec3(_10304, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10388 = clamp(ivec2(_5948) + ivec2(-1, 0), ivec2(0), ivec2(_5937));
                            float _10449;
                            do
                            {
                                if (_5328 == 0u)
                                {
                                    _10449 = texelFetch(CsmMap0, ivec3(_10388, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 1u)
                                {
                                    _10449 = texelFetch(CsmMap1, ivec3(_10388, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 2u)
                                {
                                    _10449 = texelFetch(CsmMap2, ivec3(_10388, 0).xy, 0).x;
                                    break;
                                }
                                _10449 = texelFetch(CsmMap3, ivec3(_10388, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10466 = clamp(ivec2(_5948), ivec2(0), ivec2(_5937));
                            float _10527;
                            do
                            {
                                if (_5328 == 0u)
                                {
                                    _10527 = texelFetch(CsmMap0, ivec3(_10466, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 1u)
                                {
                                    _10527 = texelFetch(CsmMap1, ivec3(_10466, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 2u)
                                {
                                    _10527 = texelFetch(CsmMap2, ivec3(_10466, 0).xy, 0).x;
                                    break;
                                }
                                _10527 = texelFetch(CsmMap3, ivec3(_10466, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10544 = clamp(ivec2(_5948) + ivec2(1, 0), ivec2(0), ivec2(_5937));
                            float _10605;
                            do
                            {
                                if (_5328 == 0u)
                                {
                                    _10605 = texelFetch(CsmMap0, ivec3(_10544, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 1u)
                                {
                                    _10605 = texelFetch(CsmMap1, ivec3(_10544, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 2u)
                                {
                                    _10605 = texelFetch(CsmMap2, ivec3(_10544, 0).xy, 0).x;
                                    break;
                                }
                                _10605 = texelFetch(CsmMap3, ivec3(_10544, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10631 = clamp(ivec2(_5948) + ivec2(-1, 1), ivec2(0), ivec2(_5937));
                            float _10692;
                            do
                            {
                                if (_5328 == 0u)
                                {
                                    _10692 = texelFetch(CsmMap0, ivec3(_10631, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 1u)
                                {
                                    _10692 = texelFetch(CsmMap1, ivec3(_10631, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 2u)
                                {
                                    _10692 = texelFetch(CsmMap2, ivec3(_10631, 0).xy, 0).x;
                                    break;
                                }
                                _10692 = texelFetch(CsmMap3, ivec3(_10631, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10709 = clamp(ivec2(_5948) + ivec2(0, 1), ivec2(0), ivec2(_5937));
                            float _10770;
                            do
                            {
                                if (_5328 == 0u)
                                {
                                    _10770 = texelFetch(CsmMap0, ivec3(_10709, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 1u)
                                {
                                    _10770 = texelFetch(CsmMap1, ivec3(_10709, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 2u)
                                {
                                    _10770 = texelFetch(CsmMap2, ivec3(_10709, 0).xy, 0).x;
                                    break;
                                }
                                _10770 = texelFetch(CsmMap3, ivec3(_10709, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10787 = clamp(ivec2(_5948) + ivec2(1), ivec2(0), ivec2(_5937));
                            float _10848;
                            do
                            {
                                if (_5328 == 0u)
                                {
                                    _10848 = texelFetch(CsmMap0, ivec3(_10787, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 1u)
                                {
                                    _10848 = texelFetch(CsmMap1, ivec3(_10787, 0).xy, 0).x;
                                    break;
                                }
                                if (_5328 == 2u)
                                {
                                    _10848 = texelFetch(CsmMap2, ivec3(_10787, 0).xy, 0).x;
                                    break;
                                }
                                _10848 = texelFetch(CsmMap3, ivec3(_10787, 0).xy, 0).x;
                                break;
                            } while(false);
                            float _10852 = (((((((((_5851[0] * _5852[0]) * float(_5921 <= _8484)) + ((_5851[1] * _5852[0]) * float(_5921 <= _10285))) + ((_5851[2] * _5852[0]) * float(_5921 <= _10365))) + ((_5851[0] * _5852[1]) * float(_5921 <= _10449))) + ((_5851[1] * _5852[1]) * float(_5921 <= _10527))) + ((_5851[2] * _5852[1]) * float(_5921 <= _10605))) + ((_5851[0] * _5852[2]) * float(_5921 <= _10692))) + ((_5851[1] * _5852[2]) * float(_5921 <= _10770))) + ((_5851[2] * _5852[2]) * float(_5921 <= _10848));
                            _8479 = _10852;
                        }
                        else
                        {
                            float _8481;
                            if (_722.Csm.pcfTaps >= 4u)
                            {
                                vec2 _6049 = floor(_5940);
                                vec2 _5859 = _5940 - _6049;
                                ivec2 _6071 = clamp(ivec2(_6049), ivec2(0), ivec2(_5937));
                                float _8473;
                                do
                                {
                                    if (_5328 == 0u)
                                    {
                                        _8473 = texelFetch(CsmMap0, ivec3(_6071, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 1u)
                                    {
                                        _8473 = texelFetch(CsmMap1, ivec3(_6071, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 2u)
                                    {
                                        _8473 = texelFetch(CsmMap2, ivec3(_6071, 0).xy, 0).x;
                                        break;
                                    }
                                    _8473 = texelFetch(CsmMap3, ivec3(_6071, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _10868 = clamp(ivec2(_6049) + ivec2(1, 0), ivec2(0), ivec2(_5937));
                                float _10939;
                                do
                                {
                                    if (_5328 == 0u)
                                    {
                                        _10939 = texelFetch(CsmMap0, ivec3(_10868, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 1u)
                                    {
                                        _10939 = texelFetch(CsmMap1, ivec3(_10868, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 2u)
                                    {
                                        _10939 = texelFetch(CsmMap2, ivec3(_10868, 0).xy, 0).x;
                                        break;
                                    }
                                    _10939 = texelFetch(CsmMap3, ivec3(_10868, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _10960 = clamp(ivec2(_6049) + ivec2(0, 1), ivec2(0), ivec2(_5937));
                                float _11031;
                                do
                                {
                                    if (_5328 == 0u)
                                    {
                                        _11031 = texelFetch(CsmMap0, ivec3(_10960, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 1u)
                                    {
                                        _11031 = texelFetch(CsmMap1, ivec3(_10960, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 2u)
                                    {
                                        _11031 = texelFetch(CsmMap2, ivec3(_10960, 0).xy, 0).x;
                                        break;
                                    }
                                    _11031 = texelFetch(CsmMap3, ivec3(_10960, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _11046 = clamp(ivec2(_6049) + ivec2(1), ivec2(0), ivec2(_5937));
                                float _11117;
                                do
                                {
                                    if (_5328 == 0u)
                                    {
                                        _11117 = texelFetch(CsmMap0, ivec3(_11046, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 1u)
                                    {
                                        _11117 = texelFetch(CsmMap1, ivec3(_11046, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 2u)
                                    {
                                        _11117 = texelFetch(CsmMap2, ivec3(_11046, 0).xy, 0).x;
                                        break;
                                    }
                                    _11117 = texelFetch(CsmMap3, ivec3(_11046, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _8481 = (((((1.0 - _5859.x) * (1.0 - _5859.y)) * float(_5921 <= _8473)) + ((_5859.x * (1.0 - _5859.y)) * float(_5921 <= _10939))) + (((1.0 - _5859.x) * _5859.y) * float(_5921 <= _11031))) + ((_5859.x * _5859.y) * float(_5921 <= _11117));
                            }
                            else
                            {
                                ivec2 _6113 = clamp(ivec2(floor(_5934)), ivec2(0), ivec2(_5937));
                                float _8469;
                                do
                                {
                                    if (_5328 == 0u)
                                    {
                                        _8469 = texelFetch(CsmMap0, ivec3(_6113, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 1u)
                                    {
                                        _8469 = texelFetch(CsmMap1, ivec3(_6113, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5328 == 2u)
                                    {
                                        _8469 = texelFetch(CsmMap2, ivec3(_6113, 0).xy, 0).x;
                                        break;
                                    }
                                    _8469 = texelFetch(CsmMap3, ivec3(_6113, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _8481 = float(_5921 <= _8469);
                            }
                            _8479 = _8481;
                        }
                        _8488 = _8479;
                        break;
                    } while(false);
                    _8489 = mix(_8458, _8488, clamp((i_viewDepth - (_722.Csm.cascades[_8438].splitFar - _5300)) / _5300, 0.0, 1.0));
                }
                else
                {
                    _8489 = _8458;
                }
                _8490 = _8489;
                break;
            } while(false);
            _8491 = _8490;
            break;
        } while(false);
        _8543 = _8436 * ((i_material.z > 0.5) ? _8491 : 1.0);
    }
    else
    {
        _8543 = vec3(0.0);
    }
    uvec3 _6342 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1623.ClusterGridData.tileSizePx)), uvec2(_1623.ClusterGridData.gridX - 1u, _1623.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1623.ClusterGridData.zNear)) * _1623.ClusterGridData.sliceScale) + _1623.ClusterGridData.sliceBias), 0.0, float(_1623.ClusterGridData.gridZ - 1u))));
    uint _6408 = (_6342.x + (_6342.y * _1623.ClusterGridData.gridX)) + ((_6342.z * _1623.ClusterGridData.gridX) * _1623.ClusterGridData.gridY);
    vec3 _8542;
    _8542 = _8543;
    mat4 _8159[6];
    mat4 _8179[6];
    vec3 _8838;
    float _8916;
    float _8934;
    float _8679;
    float _8755;
    for (uint _8541 = 0u; _8541 < LightGrid_1._data[_6408].count; _8755 = _8934, _8679 = _8916, _8542 = _8838, _8541++)
    {
        uint _4911 = LightGrid_1._data[_6408].offset + _8541;
        if (LightIndexList_1._data[_4911] < _1623.ClusterGridData.numPointLights)
        {
            vec3 _6423 = PointLightsBuffer_1._data[LightIndexList_1._data[_4911]].position - i_worldPos;
            float _6425 = length(_6423);
            vec3 _6430 = _6423 / vec3(max(_6425, 9.9999997473787516355514526367188e-05));
            float _6452 = _6425 / PointLightsBuffer_1._data[LightIndexList_1._data[_4911]].radius;
            float _6455 = _6452 * _6452;
            float _6460 = clamp(1.0 - (_6455 * _6455), 0.0, 1.0);
            vec3 _8735;
            do
            {
                float _6495 = clamp(dot(_8431, _6430), 0.0, 1.0);
                if (_6495 <= 0.0)
                {
                    _8735 = vec3(0.0);
                    break;
                }
                vec3 _6504 = normalize(_3797 + _6430);
                float _6510 = max(dot(_8431, _3797), 9.9999997473787516355514526367188e-05);
                float _6515 = clamp(dot(_8431, _6504), 0.0, 1.0);
                vec3 _6526 = mix(vec3(0.039999999105930328369140625), _8433, vec3(i_material.x));
                float _6570 = clamp(1.0 - clamp(dot(_3797, _6504), 0.0, 1.0), 0.0, 1.0);
                float _6573 = _6570 * _6570;
                vec3 _6584 = _6526 + ((vec3(1.0) - _6526) * ((_6573 * _6573) * _6570));
                float _6592 = max(_3804, 0.04500000178813934326171875);
                float _6595 = _6592 * _6592;
                float _6598 = _6595 * _6595;
                float _6606 = max(((_6515 * _6515) * (_6598 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6620 = max(_3804, 0.04500000178813934326171875);
                float _6627 = ((_6620 * _6620) * _6620) * _6620;
                _8735 = ((((((vec3(1.0) - _6584) * (1.0 - i_material.x)) * _8433) * vec3(0.3183098733425140380859375)) + (_6584 * ((_6598 / ((3.1415927410125732421875 * _6606) * _6606)) * (0.5 / max((_6495 * sqrt(((_6510 * _6510) * (1.0 - _6627)) + _6627)) + (_6510 * sqrt(((_6495 * _6495) * (1.0 - _6627)) + _6627)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_4911]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_4911]].intensity) * ((_6460 * _6460) / max(_6425 * _6425, 9.9999997473787516355514526367188e-05)))) * _6495;
                break;
            } while(false);
            float _8751;
            do
            {
                uint _8736;
                _8736 = 0u;
                bool _8749;
                float _8752;
                SPIRV_CROSS_LOOP
                for (;;)
                {
                    if (_8736 < _1233.pointShadowCount)
                    {
                        if (uint(_1233.PointShadows[_8736].posType.w) != 0u)
                        {
                            uint _6700 = _8736 + uint(1);
                            _8736 = _6700;
                            continue;
                        }
                        vec3 _6686 = _1233.PointShadows[_8736].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_4911]].position;
                        if (dot(_6686, _6686) > 9.9999999392252902907785028219223e-09)
                        {
                            uint _6700 = _8736 + uint(1);
                            _8736 = _6700;
                            continue;
                        }
                        float _8748;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _8748 = 1.0;
                                break;
                            }
                            vec4 _8177 = _1233.PointShadows[_8736].posType;
                            vec4 _8178 = _1233.PointShadows[_8736].params;
                            _8179[0] = spvWorkaroundRowMajor(_1233.PointShadows[_8736].vp[0u]);
                            _8179[1] = spvWorkaroundRowMajor(_1233.PointShadows[_8736].vp[1u]);
                            _8179[2] = spvWorkaroundRowMajor(_1233.PointShadows[_8736].vp[2u]);
                            _8179[3] = spvWorkaroundRowMajor(_1233.PointShadows[_8736].vp[3u]);
                            _8179[4] = spvWorkaroundRowMajor(_1233.PointShadows[_8736].vp[4u]);
                            _8179[5] = spvWorkaroundRowMajor(_1233.PointShadows[_8736].vp[5u]);
                            float _6765 = length(i_worldPos - _1233.PointShadows[_8736].posType.xyz);
                            float _6775 = dot(_8431, i_worldPos - _1233.PointShadows[_8736].posType.xyz) / max(_6765, 9.9999997473787516355514526367188e-05);
                            vec3 _6793 = i_worldPos + (_8431 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _6765) / _8178.z) * sqrt(clamp(1.0 - (_6775 * _6775), 0.0, 1.0)))));
                            vec3 _6798 = _6793 - _1233.PointShadows[_8736].posType.xyz;
                            vec3 _6712 = _6798;
                            uint _8737;
                            if (_8177.w < 0.5)
                            {
                                vec3 _6714 = abs(_6798);
                                uint _8738;
                                if ((_6714.x >= _6714.y) && (_6714.x >= _6714.z))
                                {
                                    _8738 = (_6712.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _8739;
                                    if (_6714.y >= _6714.z)
                                    {
                                        _8739 = (_6712.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _8739 = (_6712.z > 0.0) ? 4u : 5u;
                                    }
                                    _8738 = _8739;
                                }
                                _8737 = _8738;
                            }
                            else
                            {
                                _8737 = 0u;
                            }
                            if (_8737 >= uint(_8178.y))
                            {
                                _8748 = 1.0;
                                break;
                            }
                            vec4 _6715 = vec4(_6793, 1.0) * _8179[_8737];
                            if (_6715.w <= _8178.x)
                            {
                                _8748 = 1.0;
                                break;
                            }
                            float _6867 = _6715.x / _6715.w;
                            float _6872 = _6715.y / _6715.w;
                            if ((_8177.w >= 0.5) && ((abs(_6867) > 1.0) || (abs(_6872) > 1.0)))
                            {
                                _8748 = 1.0;
                                break;
                            }
                            int _6892 = int(_8178.z);
                            int _6904 = clamp(int(roundEven((((clamp(_6867, -1.0, 1.0) * 0.5) + 0.5) * float(_6892)) - 0.5)), 0, _6892 - 1);
                            int _6916 = clamp(int(roundEven(((0.5 - (clamp(_6872, -1.0, 1.0) * 0.5)) * float(_6892)) - 0.5)), 0, _6892 - 1);
                            int _6920 = int(_8737) * _6892;
                            int _6924 = (_6920 + _6892) - 1;
                            float _6929 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _6715.w);
                            int _6945 = clamp(_6904 + (-1), 0, _6892 - 1);
                            int _6957 = clamp(clamp(_6916 + (-1), 0, _6892 - 1) + _6920, _6920, _6924);
                            float _8744;
                            do
                            {
                                if (_8736 == 0u)
                                {
                                    _8744 = texelFetch(PointShadowMap0, ivec3(_6945, _6957, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 1u)
                                {
                                    _8744 = texelFetch(PointShadowMap1, ivec3(_6945, _6957, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 2u)
                                {
                                    _8744 = texelFetch(PointShadowMap2, ivec3(_6945, _6957, 0).xy, 0).x;
                                    break;
                                }
                                _8744 = texelFetch(PointShadowMap3, ivec3(_6945, _6957, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9598 = clamp(_6904, 0, _6892 - 1);
                            int _9603 = clamp(clamp(_6916 + (-1), 0, _6892 - 1) + _6920, _6920, _6924);
                            float _9660;
                            do
                            {
                                if (_8736 == 0u)
                                {
                                    _9660 = texelFetch(PointShadowMap0, ivec3(_9598, _9603, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 1u)
                                {
                                    _9660 = texelFetch(PointShadowMap1, ivec3(_9598, _9603, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 2u)
                                {
                                    _9660 = texelFetch(PointShadowMap2, ivec3(_9598, _9603, 0).xy, 0).x;
                                    break;
                                }
                                _9660 = texelFetch(PointShadowMap3, ivec3(_9598, _9603, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9675 = clamp(_6904 + 1, 0, _6892 - 1);
                            int _9680 = clamp(clamp(_6916 + (-1), 0, _6892 - 1) + _6920, _6920, _6924);
                            float _9737;
                            do
                            {
                                if (_8736 == 0u)
                                {
                                    _9737 = texelFetch(PointShadowMap0, ivec3(_9675, _9680, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 1u)
                                {
                                    _9737 = texelFetch(PointShadowMap1, ivec3(_9675, _9680, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 2u)
                                {
                                    _9737 = texelFetch(PointShadowMap2, ivec3(_9675, _9680, 0).xy, 0).x;
                                    break;
                                }
                                _9737 = texelFetch(PointShadowMap3, ivec3(_9675, _9680, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9756 = clamp(_6904 + (-1), 0, _6892 - 1);
                            int _9761 = clamp(clamp(_6916, 0, _6892 - 1) + _6920, _6920, _6924);
                            float _9818;
                            do
                            {
                                if (_8736 == 0u)
                                {
                                    _9818 = texelFetch(PointShadowMap0, ivec3(_9756, _9761, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 1u)
                                {
                                    _9818 = texelFetch(PointShadowMap1, ivec3(_9756, _9761, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 2u)
                                {
                                    _9818 = texelFetch(PointShadowMap2, ivec3(_9756, _9761, 0).xy, 0).x;
                                    break;
                                }
                                _9818 = texelFetch(PointShadowMap3, ivec3(_9756, _9761, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9831 = clamp(_6904, 0, _6892 - 1);
                            int _9836 = clamp(clamp(_6916, 0, _6892 - 1) + _6920, _6920, _6924);
                            float _9893;
                            do
                            {
                                if (_8736 == 0u)
                                {
                                    _9893 = texelFetch(PointShadowMap0, ivec3(_9831, _9836, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 1u)
                                {
                                    _9893 = texelFetch(PointShadowMap1, ivec3(_9831, _9836, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 2u)
                                {
                                    _9893 = texelFetch(PointShadowMap2, ivec3(_9831, _9836, 0).xy, 0).x;
                                    break;
                                }
                                _9893 = texelFetch(PointShadowMap3, ivec3(_9831, _9836, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9906 = clamp(_6904 + 1, 0, _6892 - 1);
                            int _9911 = clamp(clamp(_6916, 0, _6892 - 1) + _6920, _6920, _6924);
                            float _9968;
                            do
                            {
                                if (_8736 == 0u)
                                {
                                    _9968 = texelFetch(PointShadowMap0, ivec3(_9906, _9911, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 1u)
                                {
                                    _9968 = texelFetch(PointShadowMap1, ivec3(_9906, _9911, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 2u)
                                {
                                    _9968 = texelFetch(PointShadowMap2, ivec3(_9906, _9911, 0).xy, 0).x;
                                    break;
                                }
                                _9968 = texelFetch(PointShadowMap3, ivec3(_9906, _9911, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9990 = clamp(_6904 + (-1), 0, _6892 - 1);
                            int _9995 = clamp(clamp(_6916 + 1, 0, _6892 - 1) + _6920, _6920, _6924);
                            float _10052;
                            do
                            {
                                if (_8736 == 0u)
                                {
                                    _10052 = texelFetch(PointShadowMap0, ivec3(_9990, _9995, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 1u)
                                {
                                    _10052 = texelFetch(PointShadowMap1, ivec3(_9990, _9995, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 2u)
                                {
                                    _10052 = texelFetch(PointShadowMap2, ivec3(_9990, _9995, 0).xy, 0).x;
                                    break;
                                }
                                _10052 = texelFetch(PointShadowMap3, ivec3(_9990, _9995, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _10065 = clamp(_6904, 0, _6892 - 1);
                            int _10070 = clamp(clamp(_6916 + 1, 0, _6892 - 1) + _6920, _6920, _6924);
                            float _10127;
                            do
                            {
                                if (_8736 == 0u)
                                {
                                    _10127 = texelFetch(PointShadowMap0, ivec3(_10065, _10070, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 1u)
                                {
                                    _10127 = texelFetch(PointShadowMap1, ivec3(_10065, _10070, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 2u)
                                {
                                    _10127 = texelFetch(PointShadowMap2, ivec3(_10065, _10070, 0).xy, 0).x;
                                    break;
                                }
                                _10127 = texelFetch(PointShadowMap3, ivec3(_10065, _10070, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _10140 = clamp(_6904 + 1, 0, _6892 - 1);
                            int _10145 = clamp(clamp(_6916 + 1, 0, _6892 - 1) + _6920, _6920, _6924);
                            float _10202;
                            do
                            {
                                if (_8736 == 0u)
                                {
                                    _10202 = texelFetch(PointShadowMap0, ivec3(_10140, _10145, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 1u)
                                {
                                    _10202 = texelFetch(PointShadowMap1, ivec3(_10140, _10145, 0).xy, 0).x;
                                    break;
                                }
                                if (_8736 == 2u)
                                {
                                    _10202 = texelFetch(PointShadowMap2, ivec3(_10140, _10145, 0).xy, 0).x;
                                    break;
                                }
                                _10202 = texelFetch(PointShadowMap3, ivec3(_10140, _10145, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8748 = ((((((((float(_8744 >= (_6715.w - _6929)) + float(_9660 >= (_6715.w - _6929))) + float(_9737 >= (_6715.w - _6929))) + float(_9818 >= (_6715.w - _6929))) + float(_9893 >= (_6715.w - _6929))) + float(_9968 >= (_6715.w - _6929))) + float(_10052 >= (_6715.w - _6929))) + float(_10127 >= (_6715.w - _6929))) + float(_10202 >= (_6715.w - _6929))) * 0.111111111938953399658203125;
                            break;
                        } while(false);
                        _8752 = _8748;
                        _8749 = true;
                        break;
                    }
                    else
                    {
                        _8752 = _8755;
                        _8749 = false;
                        break;
                    }
                }
                if (_8749)
                {
                    _8751 = _8752;
                    break;
                }
                _8751 = 1.0;
                break;
            } while(false);
            _8934 = _8751;
            _8916 = _8679;
            _8838 = _8542 + (_8735 * _8751);
        }
        else
        {
            uint _4956 = LightIndexList_1._data[_4911] - _1623.ClusterGridData.numPointLights;
            vec3 _7071 = SpotLightsBuffer_1._data[_4956].position - i_worldPos;
            float _7073 = length(_7071);
            vec3 _7078 = _7071 / vec3(max(_7073, 9.9999997473787516355514526367188e-05));
            float _7112 = _7073 / SpotLightsBuffer_1._data[_4956].radius;
            float _7115 = _7112 * _7112;
            float _7120 = clamp(1.0 - (_7115 * _7115), 0.0, 1.0);
            float _7137 = clamp((dot(-_7078, SpotLightsBuffer_1._data[_4956].direction) * SpotLightsBuffer_1._data[_4956].spotScale) + SpotLightsBuffer_1._data[_4956].spotOffset, 0.0, 1.0);
            vec3 _8659;
            do
            {
                float _7167 = clamp(dot(_8431, _7078), 0.0, 1.0);
                if (_7167 <= 0.0)
                {
                    _8659 = vec3(0.0);
                    break;
                }
                vec3 _7176 = normalize(_3797 + _7078);
                float _7182 = max(dot(_8431, _3797), 9.9999997473787516355514526367188e-05);
                float _7187 = clamp(dot(_8431, _7176), 0.0, 1.0);
                vec3 _7198 = mix(vec3(0.039999999105930328369140625), _8433, vec3(i_material.x));
                float _7242 = clamp(1.0 - clamp(dot(_3797, _7176), 0.0, 1.0), 0.0, 1.0);
                float _7245 = _7242 * _7242;
                vec3 _7256 = _7198 + ((vec3(1.0) - _7198) * ((_7245 * _7245) * _7242));
                float _7264 = max(_3804, 0.04500000178813934326171875);
                float _7267 = _7264 * _7264;
                float _7270 = _7267 * _7267;
                float _7278 = max(((_7187 * _7187) * (_7270 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _7292 = max(_3804, 0.04500000178813934326171875);
                float _7299 = ((_7292 * _7292) * _7292) * _7292;
                _8659 = ((((((vec3(1.0) - _7256) * (1.0 - i_material.x)) * _8433) * vec3(0.3183098733425140380859375)) + (_7256 * ((_7270 / ((3.1415927410125732421875 * _7278) * _7278)) * (0.5 / max((_7167 * sqrt(((_7182 * _7182) * (1.0 - _7299)) + _7299)) + (_7182 * sqrt(((_7167 * _7167) * (1.0 - _7299)) + _7299)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_4956].color * SpotLightsBuffer_1._data[_4956].intensity) * (((_7120 * _7120) / max(_7073 * _7073, 9.9999997473787516355514526367188e-05)) * (_7137 * _7137)))) * _7167;
                break;
            } while(false);
            uint _4984 = LightIndexList_1._data[_4911] - _1623.ClusterGridData.numPointLights;
            float _8675;
            do
            {
                uint _8660;
                _8660 = 0u;
                bool _8673;
                float _8676;
                SPIRV_CROSS_LOOP
                for (;;)
                {
                    if (_8660 < _1233.pointShadowCount)
                    {
                        if (uint(_1233.PointShadows[_8660].posType.w) != 1u)
                        {
                            uint _7372 = _8660 + uint(1);
                            _8660 = _7372;
                            continue;
                        }
                        vec3 _7358 = _1233.PointShadows[_8660].posType.xyz - SpotLightsBuffer_1._data[_4984].position;
                        if (dot(_7358, _7358) > 9.9999999392252902907785028219223e-09)
                        {
                            uint _7372 = _8660 + uint(1);
                            _8660 = _7372;
                            continue;
                        }
                        float _8672;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _8672 = 1.0;
                                break;
                            }
                            vec4 _8157 = _1233.PointShadows[_8660].posType;
                            vec4 _8158 = _1233.PointShadows[_8660].params;
                            _8159[0] = spvWorkaroundRowMajor(_1233.PointShadows[_8660].vp[0u]);
                            _8159[1] = spvWorkaroundRowMajor(_1233.PointShadows[_8660].vp[1u]);
                            _8159[2] = spvWorkaroundRowMajor(_1233.PointShadows[_8660].vp[2u]);
                            _8159[3] = spvWorkaroundRowMajor(_1233.PointShadows[_8660].vp[3u]);
                            _8159[4] = spvWorkaroundRowMajor(_1233.PointShadows[_8660].vp[4u]);
                            _8159[5] = spvWorkaroundRowMajor(_1233.PointShadows[_8660].vp[5u]);
                            float _7437 = length(i_worldPos - _1233.PointShadows[_8660].posType.xyz);
                            float _7447 = dot(_8431, i_worldPos - _1233.PointShadows[_8660].posType.xyz) / max(_7437, 9.9999997473787516355514526367188e-05);
                            vec3 _7465 = i_worldPos + (_8431 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _7437) / _8158.z) * sqrt(clamp(1.0 - (_7447 * _7447), 0.0, 1.0)))));
                            vec3 _7470 = _7465 - _1233.PointShadows[_8660].posType.xyz;
                            vec3 _7384 = _7470;
                            uint _8661;
                            if (_8157.w < 0.5)
                            {
                                vec3 _7386 = abs(_7470);
                                uint _8662;
                                if ((_7386.x >= _7386.y) && (_7386.x >= _7386.z))
                                {
                                    _8662 = (_7384.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _8663;
                                    if (_7386.y >= _7386.z)
                                    {
                                        _8663 = (_7384.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _8663 = (_7384.z > 0.0) ? 4u : 5u;
                                    }
                                    _8662 = _8663;
                                }
                                _8661 = _8662;
                            }
                            else
                            {
                                _8661 = 0u;
                            }
                            if (_8661 >= uint(_8158.y))
                            {
                                _8672 = 1.0;
                                break;
                            }
                            vec4 _7387 = vec4(_7465, 1.0) * _8159[_8661];
                            if (_7387.w <= _8158.x)
                            {
                                _8672 = 1.0;
                                break;
                            }
                            float _7539 = _7387.x / _7387.w;
                            float _7544 = _7387.y / _7387.w;
                            if ((_8157.w >= 0.5) && ((abs(_7539) > 1.0) || (abs(_7544) > 1.0)))
                            {
                                _8672 = 1.0;
                                break;
                            }
                            int _7564 = int(_8158.z);
                            int _7576 = clamp(int(roundEven((((clamp(_7539, -1.0, 1.0) * 0.5) + 0.5) * float(_7564)) - 0.5)), 0, _7564 - 1);
                            int _7588 = clamp(int(roundEven(((0.5 - (clamp(_7544, -1.0, 1.0) * 0.5)) * float(_7564)) - 0.5)), 0, _7564 - 1);
                            int _7592 = int(_8661) * _7564;
                            int _7596 = (_7592 + _7564) - 1;
                            float _7601 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _7387.w);
                            int _7617 = clamp(_7576 + (-1), 0, _7564 - 1);
                            int _7629 = clamp(clamp(_7588 + (-1), 0, _7564 - 1) + _7592, _7592, _7596);
                            float _8668;
                            do
                            {
                                if (_8660 == 0u)
                                {
                                    _8668 = texelFetch(PointShadowMap0, ivec3(_7617, _7629, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 1u)
                                {
                                    _8668 = texelFetch(PointShadowMap1, ivec3(_7617, _7629, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 2u)
                                {
                                    _8668 = texelFetch(PointShadowMap2, ivec3(_7617, _7629, 0).xy, 0).x;
                                    break;
                                }
                                _8668 = texelFetch(PointShadowMap3, ivec3(_7617, _7629, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8976 = clamp(_7576, 0, _7564 - 1);
                            int _8981 = clamp(clamp(_7588 + (-1), 0, _7564 - 1) + _7592, _7592, _7596);
                            float _9038;
                            do
                            {
                                if (_8660 == 0u)
                                {
                                    _9038 = texelFetch(PointShadowMap0, ivec3(_8976, _8981, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 1u)
                                {
                                    _9038 = texelFetch(PointShadowMap1, ivec3(_8976, _8981, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 2u)
                                {
                                    _9038 = texelFetch(PointShadowMap2, ivec3(_8976, _8981, 0).xy, 0).x;
                                    break;
                                }
                                _9038 = texelFetch(PointShadowMap3, ivec3(_8976, _8981, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9053 = clamp(_7576 + 1, 0, _7564 - 1);
                            int _9058 = clamp(clamp(_7588 + (-1), 0, _7564 - 1) + _7592, _7592, _7596);
                            float _9115;
                            do
                            {
                                if (_8660 == 0u)
                                {
                                    _9115 = texelFetch(PointShadowMap0, ivec3(_9053, _9058, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 1u)
                                {
                                    _9115 = texelFetch(PointShadowMap1, ivec3(_9053, _9058, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 2u)
                                {
                                    _9115 = texelFetch(PointShadowMap2, ivec3(_9053, _9058, 0).xy, 0).x;
                                    break;
                                }
                                _9115 = texelFetch(PointShadowMap3, ivec3(_9053, _9058, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9134 = clamp(_7576 + (-1), 0, _7564 - 1);
                            int _9139 = clamp(clamp(_7588, 0, _7564 - 1) + _7592, _7592, _7596);
                            float _9196;
                            do
                            {
                                if (_8660 == 0u)
                                {
                                    _9196 = texelFetch(PointShadowMap0, ivec3(_9134, _9139, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 1u)
                                {
                                    _9196 = texelFetch(PointShadowMap1, ivec3(_9134, _9139, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 2u)
                                {
                                    _9196 = texelFetch(PointShadowMap2, ivec3(_9134, _9139, 0).xy, 0).x;
                                    break;
                                }
                                _9196 = texelFetch(PointShadowMap3, ivec3(_9134, _9139, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9209 = clamp(_7576, 0, _7564 - 1);
                            int _9214 = clamp(clamp(_7588, 0, _7564 - 1) + _7592, _7592, _7596);
                            float _9271;
                            do
                            {
                                if (_8660 == 0u)
                                {
                                    _9271 = texelFetch(PointShadowMap0, ivec3(_9209, _9214, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 1u)
                                {
                                    _9271 = texelFetch(PointShadowMap1, ivec3(_9209, _9214, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 2u)
                                {
                                    _9271 = texelFetch(PointShadowMap2, ivec3(_9209, _9214, 0).xy, 0).x;
                                    break;
                                }
                                _9271 = texelFetch(PointShadowMap3, ivec3(_9209, _9214, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9284 = clamp(_7576 + 1, 0, _7564 - 1);
                            int _9289 = clamp(clamp(_7588, 0, _7564 - 1) + _7592, _7592, _7596);
                            float _9346;
                            do
                            {
                                if (_8660 == 0u)
                                {
                                    _9346 = texelFetch(PointShadowMap0, ivec3(_9284, _9289, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 1u)
                                {
                                    _9346 = texelFetch(PointShadowMap1, ivec3(_9284, _9289, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 2u)
                                {
                                    _9346 = texelFetch(PointShadowMap2, ivec3(_9284, _9289, 0).xy, 0).x;
                                    break;
                                }
                                _9346 = texelFetch(PointShadowMap3, ivec3(_9284, _9289, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9368 = clamp(_7576 + (-1), 0, _7564 - 1);
                            int _9373 = clamp(clamp(_7588 + 1, 0, _7564 - 1) + _7592, _7592, _7596);
                            float _9430;
                            do
                            {
                                if (_8660 == 0u)
                                {
                                    _9430 = texelFetch(PointShadowMap0, ivec3(_9368, _9373, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 1u)
                                {
                                    _9430 = texelFetch(PointShadowMap1, ivec3(_9368, _9373, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 2u)
                                {
                                    _9430 = texelFetch(PointShadowMap2, ivec3(_9368, _9373, 0).xy, 0).x;
                                    break;
                                }
                                _9430 = texelFetch(PointShadowMap3, ivec3(_9368, _9373, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9443 = clamp(_7576, 0, _7564 - 1);
                            int _9448 = clamp(clamp(_7588 + 1, 0, _7564 - 1) + _7592, _7592, _7596);
                            float _9505;
                            do
                            {
                                if (_8660 == 0u)
                                {
                                    _9505 = texelFetch(PointShadowMap0, ivec3(_9443, _9448, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 1u)
                                {
                                    _9505 = texelFetch(PointShadowMap1, ivec3(_9443, _9448, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 2u)
                                {
                                    _9505 = texelFetch(PointShadowMap2, ivec3(_9443, _9448, 0).xy, 0).x;
                                    break;
                                }
                                _9505 = texelFetch(PointShadowMap3, ivec3(_9443, _9448, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9518 = clamp(_7576 + 1, 0, _7564 - 1);
                            int _9523 = clamp(clamp(_7588 + 1, 0, _7564 - 1) + _7592, _7592, _7596);
                            float _9580;
                            do
                            {
                                if (_8660 == 0u)
                                {
                                    _9580 = texelFetch(PointShadowMap0, ivec3(_9518, _9523, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 1u)
                                {
                                    _9580 = texelFetch(PointShadowMap1, ivec3(_9518, _9523, 0).xy, 0).x;
                                    break;
                                }
                                if (_8660 == 2u)
                                {
                                    _9580 = texelFetch(PointShadowMap2, ivec3(_9518, _9523, 0).xy, 0).x;
                                    break;
                                }
                                _9580 = texelFetch(PointShadowMap3, ivec3(_9518, _9523, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8672 = ((((((((float(_8668 >= (_7387.w - _7601)) + float(_9038 >= (_7387.w - _7601))) + float(_9115 >= (_7387.w - _7601))) + float(_9196 >= (_7387.w - _7601))) + float(_9271 >= (_7387.w - _7601))) + float(_9346 >= (_7387.w - _7601))) + float(_9430 >= (_7387.w - _7601))) + float(_9505 >= (_7387.w - _7601))) + float(_9580 >= (_7387.w - _7601))) * 0.111111111938953399658203125;
                            break;
                        } while(false);
                        _8676 = _8672;
                        _8673 = true;
                        break;
                    }
                    else
                    {
                        _8676 = _8679;
                        _8673 = false;
                        break;
                    }
                }
                if (_8673)
                {
                    _8675 = _8676;
                    break;
                }
                _8675 = 1.0;
                break;
            } while(false);
            _8934 = _8755;
            _8916 = _8675;
            _8838 = _8542 + (_8659 * _8675);
        }
    }
    vec3 _3933 = ((((((vec3(1.0) - min(_3845, vec3(1.0))) * (1.0 - i_material.x)) * _8433) * mix(max(_4690, vec3(0.0)), _3887.xyz, vec3(_3514.w))) * _3824) + ((_3845 * mix(max(_4777, vec3(0.0)), _3887.xyz, vec3(_3514.w))) * clamp((pow(_3829 + _3824, exp2(((-16.0) * _3804) - 1.0)) - 1.0) + _3824, 0.0, 1.0))) + _8542;
    vec3 _8625;
    if ((((i_sssH.w > 0.5) || ((_3632 & 2097152u) != 0u)) && (_3639 == 0)) && (i_sssN.w > 0.001000000047497451305389404296875))
    {
        vec3 _3952 = -_1578.SunLight.direction;
        bvec3 _3953 = bvec3(_1568.Globals.hasSun != 0u);
        vec3 _3962 = _1578.SunLight.color * _1578.SunLight.intensity;
        bvec3 _3963 = bvec3(_1568.Globals.hasSun != 0u);
        float _3974 = clamp(i_sssS.w, 0.0, 1.0);
        float _3993 = clamp(min(clamp((dot(_8431, vec3(_3953.x ? _3952.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _3953.y ? _3952.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _3953.z ? _3952.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _3974) / (1.0 + _3974), 0.0, 1.0), clamp(dot(_3933, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_8433 * vec3(_3963.x ? _3962.x : vec3(1.0).x, _3963.y ? _3962.y : vec3(1.0).y, _3963.z ? _3962.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_3974 * 0.1500000059604644775390625)), 0.0, 1.0);
        vec3 _4005 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_3993 * 2.0));
        vec3 _4016 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_3993 - 0.5) * 2.0));
        bvec3 _4017 = bvec3(_3993 < 0.5);
        vec3 _4018 = vec3(_4017.x ? _4005.x : _4016.x, _4017.y ? _4005.y : _4016.y, _4017.z ? _4005.z : _4016.z);
        _8625 = mix(_3933, _3933 * (_4018 / vec3(max(dot(_4018, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(clamp(i_sssN.w, 0.0, 1.0) * (1.0 - i_material.x)));
    }
    else
    {
        _8625 = _3933;
    }
    vec3 _4042 = _8625 + i_emissive;
    vec3 _8634;
    if (_3639 == 1)
    {
        _8634 = _8433 + i_emissive;
    }
    else
    {
        vec3 _8635;
        if (_3639 == 2)
        {
            vec3 _4059 = -_1578.SunLight.direction;
            bvec3 _4060 = bvec3(_1568.Globals.hasSun != 0u);
            vec3 _4061 = vec3(_4060.x ? _4059.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4060.y ? _4059.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4060.z ? _4059.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _4069 = _1578.SunLight.color * _1578.SunLight.intensity;
            bvec3 _4070 = bvec3(_1568.Globals.hasSun != 0u);
            float _7743 = clamp(dot(_8431, normalize(_3797 + _4061)), 0.0, 1.0);
            float _7761 = ((_7743 * _7743) * (-0.999997437000274658203125)) + 1.0;
            _8635 = _4042 + ((vec3(_4070.x ? _4069.x : vec3(1.0).x, _4070.y ? _4069.y : vec3(1.0).y, _4070.z ? _4069.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _7761) * _7761, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_8431, _3797), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_8431, _4061), 0.0, 1.0));
        }
        else
        {
            vec3 _8636;
            if (_3639 == 3)
            {
                vec3 _7782 = reflect(-_3797, _8431);
                vec3 _7813 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7782.y, 0.0, 1.0), 0.64999997615814208984375)));
                vec3 _7822 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7782.y * (-2.5), 0.0, 1.0)));
                bvec3 _7823 = bvec3(_7782.y >= 0.0);
                vec3 _7831 = mix(vec3(0.07999999821186065673828125), _8433, vec3(0.85000002384185791015625));
                _8636 = (_4042 * 0.3499999940395355224609375) + ((vec3(_7823.x ? _7813.x : _7822.x, _7823.y ? _7813.y : _7822.y, _7823.z ? _7813.z : _7822.z) * (_7831 + ((vec3(1.0) - _7831) * pow(clamp(1.0 - clamp(dot(_8431, _3797), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_3804 * 0.75)));
            }
            else
            {
                vec3 _8637;
                if (_3639 == 4)
                {
                    _8637 = (_8433 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_8431, _3797), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                }
                else
                {
                    vec3 _8638;
                    if (_3639 == 5)
                    {
                        vec3 _4114 = -_1578.SunLight.direction;
                        bvec3 _4115 = bvec3(_1568.Globals.hasSun != 0u);
                        vec3 _4116 = vec3(_4115.x ? _4114.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4115.y ? _4114.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4115.z ? _4114.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                        vec3 _4124 = _1578.SunLight.color * _1578.SunLight.intensity;
                        bvec3 _4125 = bvec3(_1568.Globals.hasSun != 0u);
                        vec3 _4126 = vec3(_4125.x ? _4124.x : vec3(1.0).x, _4125.y ? _4124.y : vec3(1.0).y, _4125.z ? _4124.z : vec3(1.0).z);
                        float _7885 = dot(_8431, _4116);
                        _8638 = ((((_8433 * _4126) * ((_7885 > 0.550000011920928955078125) ? 1.0 : ((_7885 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_4126 * ((step(0.959999978542327880859375, clamp(dot(_8431, normalize(_3797 + _4116)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_8431, _3797), 0.0, 1.0)) * 0.25)))) * _3824) + i_emissive;
                    }
                    else
                    {
                        vec3 _8639;
                        if (_3639 == 6)
                        {
                            vec3 _7934 = _8433 * 2.2000000476837158203125;
                            bvec3 _7935 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                            _8639 = vec3(_7935.x ? i_emissive.x : _7934.x, _7935.y ? i_emissive.y : _7934.y, _7935.z ? i_emissive.z : _7934.z);
                        }
                        else
                        {
                            _8639 = _4042;
                        }
                        _8638 = _8639;
                    }
                    _8637 = _8638;
                }
                _8636 = _8637;
            }
            _8635 = _8636;
        }
        _8634 = _8635;
    }
    vec3 _8648;
    if (_3644 > 0.0040000001899898052215576171875)
    {
        vec3 _4163 = -_1578.SunLight.direction;
        bvec3 _4164 = bvec3(_1568.Globals.hasSun != 0u);
        vec3 _4165 = vec3(_4164.x ? _4163.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4164.y ? _4163.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4164.z ? _4163.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
        vec3 _4173 = _1578.SunLight.color * _1578.SunLight.intensity;
        bvec3 _4174 = bvec3(_1568.Globals.hasSun != 0u);
        float _7956 = clamp(dot(_8431, normalize(_3797 + _4165)), 0.0, 1.0);
        float _7974 = ((_7956 * _7956) * (-0.999997437000274658203125)) + 1.0;
        vec3 _7995 = reflect(-_3797, _8431);
        vec3 _8026 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7995.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _8035 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7995.y * (-2.5), 0.0, 1.0)));
        bvec3 _8036 = bvec3(_7995.y >= 0.0);
        _8648 = _8634 + ((((vec3(_4174.x ? _4173.x : vec3(1.0).x, _4174.y ? _4173.y : vec3(1.0).y, _4174.z ? _4173.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _7974) * _7974, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_8431, _3797), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_8431, _4165), 0.0, 1.0)) + ((((vec3(_8036.x ? _8026.x : _8035.x, _8036.y ? _8026.y : _8035.y, _8036.z ? _8026.z : _8035.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_8431, _3797), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _3829, 5.0)))) * 0.550000011920928955078125)) * _3644);
    }
    else
    {
        _8648 = _8634;
    }
    vec3 _8650;
    float _8657;
    if (_3649 > 0.0040000001899898052215576171875)
    {
        float _4209 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _3829, 5.0));
        vec3 _8066 = reflect(-_3797, _8431);
        vec3 _8097 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_8066.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _8106 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_8066.y * (-2.5), 0.0, 1.0)));
        bvec3 _8107 = bvec3(_8066.y >= 0.0);
        vec3 _8115 = mix(vec3(0.07999999821186065673828125), mix(_8433, vec3(1.0), vec3(_4209)), vec3(0.85000002384185791015625));
        _8657 = mix(i_baseColor.w, clamp((_4209 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _3649);
        _8650 = mix(_8648, (((vec3(_8107.x ? _8097.x : _8106.x, _8107.y ? _8097.y : _8106.y, _8107.z ? _8097.z : _8106.z) * (_8115 + ((vec3(1.0) - _8115) * pow(clamp(1.0 - clamp(dot(_8431, _3797), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_3804 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_8648 * 0.3499999940395355224609375), vec3(_3649));
    }
    else
    {
        _8657 = i_baseColor.w;
        _8650 = _8648;
    }
    vec3 _8652;
    if (i_fogParams.z > 0.0)
    {
        _8652 = mix(_8650, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
    }
    else
    {
        _8652 = _8650;
    }
    vec3 _8654;
    if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
    {
        vec3 _8653;
        if (_1568.Globals.hasSun != 0u)
        {
            _8653 = mix(i_aerialColor.xyz, _1578.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_3797, -_1578.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
        }
        else
        {
            _8653 = i_aerialColor.xyz;
        }
        _8654 = mix(_8652, _8653, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
    }
    else
    {
        _8654 = _8652;
    }
    _entryPointOutput = vec4(clamp((_8654 * ((_8654 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_8654 * ((_8654 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0)), _8657);
}

