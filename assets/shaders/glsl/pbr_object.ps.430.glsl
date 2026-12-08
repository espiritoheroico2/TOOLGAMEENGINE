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

float _8680;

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
    vec2 _3611 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
    vec3 _3614 = dFdx(i_worldPos);
    vec3 _3617 = dFdy(i_worldPos);
    vec2 _3619 = dFdx(_3611);
    vec2 _3463 = _3619;
    vec2 _3621 = dFdy(_3611);
    vec2 _3464 = _3621;
    uint _3629 = uint(max(i_texInfo.z, 0.0) + 0.5);
    int _3636 = int((_3629 >> 1u) & 15u);
    float _3641 = float((_3629 >> 5u) & 127u) * 0.0078740157186985015869140625;
    float _3646 = float((_3629 >> 12u) & 127u) * 0.0078740157186985015869140625;
    uint _3656 = ((_3629 & 4194304u) != 0u) ? 0u : i_texFilter;
    float _8422;
    vec3 _8430;
    if ((_3629 & 1u) != 0u)
    {
        vec4 _8419;
        SPIRV_CROSS_BRANCH
        switch (_3656)
        {
            case 0u:
            {
                _8419 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexNearest, _3611, _3619, _3621);
                break;
            }
            case 1u:
            {
                _8419 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexBilinear, _3611, _3619, _3621);
                break;
            }
            case 2u:
            {
                _8419 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexTrilinear, _3611, _3619, _3621);
                break;
            }
            case 3u:
            {
                _8419 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso2, _3611, _3619, _3621);
                break;
            }
            case 4u:
            {
                _8419 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso4, _3611, _3619, _3621);
                break;
            }
            case 5u:
            {
                _8419 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso8, _3611, _3619, _3621);
                break;
            }
            default:
            {
                _8419 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso16, _3611, _3619, _3621);
                break;
            }
        }
        vec4 _3475 = _8419;
        _8430 = i_baseColor.xyz * _8419.xyz;
        _8422 = _3475.w;
    }
    else
    {
        _8430 = i_baseColor.xyz;
        _8422 = 1.0;
    }
    if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _8422) < i_normalInfo.y))
    {
        discard;
    }
    vec3 _3693 = normalize(i_normal);
    vec3 _8428;
    if (i_normalInfo.x > 0.0)
    {
        vec4 _8425;
        SPIRV_CROSS_BRANCH
        switch (_3656)
        {
            case 0u:
            {
                _8425 = textureGrad(SPIRV_Cross_CombinedNormalMapTexNearest, _3611, _3619, _3621);
                break;
            }
            case 1u:
            {
                _8425 = textureGrad(SPIRV_Cross_CombinedNormalMapTexBilinear, _3611, _3619, _3621);
                break;
            }
            case 2u:
            {
                _8425 = textureGrad(SPIRV_Cross_CombinedNormalMapTexTrilinear, _3611, _3619, _3621);
                break;
            }
            case 3u:
            {
                _8425 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso2, _3611, _3619, _3621);
                break;
            }
            case 4u:
            {
                _8425 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso4, _3611, _3619, _3621);
                break;
            }
            case 5u:
            {
                _8425 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso8, _3611, _3619, _3621);
                break;
            }
            default:
            {
                _8425 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso16, _3611, _3619, _3621);
                break;
            }
        }
        vec4 _3485 = _8425;
        vec2 _3708 = (_8425.xy * 2.0) - vec2(1.0);
        vec2 _3491 = _3708;
        vec3 _3493 = vec3(_3491.x, -_3491.y, (_3485.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_3708, _3708))) : ((_3485.z * 2.0) - 1.0));
        vec3 _3732 = cross(_3617, _3693);
        vec3 _3735 = cross(_3693, _3614);
        vec3 _3744 = (_3732 * _3463.x) + (_3735 * _3464.x);
        vec3 _3753 = (_3732 * _3463.y) + (_3735 * _3464.y);
        float _3762 = inversesqrt(max(max(dot(_3744, _3744), dot(_3753, _3753)), 9.9999999600419720025001879548654e-13));
        _8428 = normalize(mix(_3693, normalize(((_3744 * (_3493.x * _3762)) + (_3753 * (_3493.y * _3762))) + (_3693 * _3493.z)), vec3(i_normalInfo.x)));
    }
    else
    {
        _8428 = _3693;
    }
    vec3 _3794 = normalize(i_toCam);
    float _3801 = max(i_material.y, 0.04500000178813934326171875);
    vec4 _3820 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    float _3821 = _3820.x;
    float _3826 = max(dot(_8428, _3794), 9.9999997473787516355514526367188e-05);
    float _4498 = clamp((clamp(_3826, 0.0, 1.0) * 32.0) - 0.5, 0.0, 31.0);
    float _4503 = clamp((clamp(_3801, 0.0, 1.0) * 32.0) - 0.5, 0.0, 31.0);
    int _4505 = int(_4498);
    int _4507 = int(_4503);
    int _4510 = min((_4505 + 1), 31);
    int _4513 = min((_4507 + 1), 31);
    float _4517 = _4498 - float(_4505);
    vec2 _3504 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_4505, _4507, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_4510, _4507, 0).xy, 0).xy), vec2(_4517)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_4505, _4513, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_4510, _4513, 0).xy, 0).xy), vec2(_4517)), vec2(_4503 - float(_4507)));
    vec3 _3842 = (mix(vec3(0.039999999105930328369140625), _8430, vec3(i_material.x)) * _3504.x) + vec3(_3504.y);
    float _4593 = _3801 * _3801;
    float _4596 = clamp(1.0 - _4593, 0.0, 1.0);
    vec4 _3884 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    vec4 _3511 = _3884;
    vec3 _3513 = _8428;
    vec3 _4687 = (((((((_1823.Ibl.sh[0].xyz + (_1823.Ibl.sh[1].xyz * _3513.y)) + (_1823.Ibl.sh[2].xyz * _3513.z)) + (_1823.Ibl.sh[3].xyz * _3513.x)) + (_1823.Ibl.sh[4].xyz * (_3513.x * _3513.y))) + (_1823.Ibl.sh[5].xyz * (_3513.y * _3513.z))) + (_1823.Ibl.sh[6].xyz * (((3.0 * _3513.z) * _3513.z) - 1.0))) + (_1823.Ibl.sh[7].xyz * (_3513.x * _3513.z))) + (_1823.Ibl.sh[8].xyz * ((_3513.x * _3513.x) - (_3513.y * _3513.y)));
    vec3 _3514 = normalize(mix(_8428, (_8428 * (2.0 * dot(_8428, _3794))) - _3794, vec3(_4596 * (sqrt(_4596) + _4593))));
    vec3 _4774 = (((((((_1823.Ibl.sh[0].xyz + (_1823.Ibl.sh[1].xyz * _3514.y)) + (_1823.Ibl.sh[2].xyz * _3514.z)) + (_1823.Ibl.sh[3].xyz * _3514.x)) + (_1823.Ibl.sh[4].xyz * (_3514.x * _3514.y))) + (_1823.Ibl.sh[5].xyz * (_3514.y * _3514.z))) + (_1823.Ibl.sh[6].xyz * (((3.0 * _3514.z) * _3514.z) - 1.0))) + (_1823.Ibl.sh[7].xyz * (_3514.x * _3514.z))) + (_1823.Ibl.sh[8].xyz * ((_3514.x * _3514.x) - (_3514.y * _3514.y)));
    vec3 _8540;
    if (_1568.Globals.hasSun != 0u)
    {
        vec3 _8433;
        do
        {
            float _5041 = clamp(dot(_8428, -_1578.SunLight.direction), 0.0, 1.0);
            if (_5041 <= 0.0)
            {
                _8433 = vec3(0.0);
                break;
            }
            vec3 _5050 = normalize(_3794 - _1578.SunLight.direction);
            float _5056 = max(dot(_8428, _3794), 9.9999997473787516355514526367188e-05);
            float _5061 = clamp(dot(_8428, _5050), 0.0, 1.0);
            vec3 _5072 = mix(vec3(0.039999999105930328369140625), _8430, vec3(i_material.x));
            float _5116 = clamp(1.0 - clamp(dot(_3794, _5050), 0.0, 1.0), 0.0, 1.0);
            float _5119 = _5116 * _5116;
            vec3 _5130 = _5072 + ((vec3(1.0) - _5072) * ((_5119 * _5119) * _5116));
            float _5138 = max(_3801, 0.04500000178813934326171875);
            float _5141 = _5138 * _5138;
            float _5144 = _5141 * _5141;
            float _5152 = max(((_5061 * _5061) * (_5144 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
            float _5166 = max(_3801, 0.04500000178813934326171875);
            float _5173 = ((_5166 * _5166) * _5166) * _5166;
            _8433 = ((((((vec3(1.0) - _5130) * (1.0 - i_material.x)) * _8430) * vec3(0.3183098733425140380859375)) + (_5130 * ((_5144 / ((3.1415927410125732421875 * _5152) * _5152)) * (0.5 / max((_5041 * sqrt(((_5056 * _5056) * (1.0 - _5173)) + _5173)) + (_5056 * sqrt(((_5041 * _5041) * (1.0 - _5173)) + _5173)), 9.9999997473787516355514526367188e-06))))) * (_1578.SunLight.color * _1578.SunLight.intensity)) * _5041;
            break;
        } while(false);
        float _8488;
        do
        {
            if (i_sunFromRt > 0.5)
            {
                _8488 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                break;
            }
            float _8487;
            do
            {
                uint _8435;
                _8435 = 0u;
                uint _5264;
                for (; (_8435 < _722.Csm.cascadeCount) && (i_viewDepth > _722.Csm.cascades[_8435].splitFar); _8435 = _5264)
                {
                    _5264 = _8435 + uint(1);
                }
                if (_8435 >= _722.Csm.cascadeCount)
                {
                    _8487 = 1.0;
                    break;
                }
                float _8455;
                do
                {
                    vec4 _5398 = vec4(i_worldPos + (_8428 * (_722.Csm.normalBias * _722.Csm.cascades[_8435].texelWorldSize)), 1.0) * _722.Csm.cascades[_8435].viewProj;
                    vec3 _5339 = _5398.xyz;
                    if (any(greaterThan(abs(_5398.xy), vec2(1.0))) || (_5339.z > 1.0))
                    {
                        _8455 = 1.0;
                        break;
                    }
                    float _5418 = _5339.z - (_722.Csm.depthBias / _722.Csm.cascades[_8435].depthRange);
                    vec2 _5431 = vec2((_5339.x * 0.5) + 0.5, 0.5 - (_5339.y * 0.5)) * _722.Csm.shadowMapSize;
                    int _5434 = int(_722.Csm.shadowMapSize) - 1;
                    vec2 _5437 = _5431 - vec2(0.5);
                    float _8446;
                    if (_722.Csm.pcfTaps >= 9u)
                    {
                        vec2 _5445 = floor(_5431);
                        vec2 _5347 = _5437 - _5445;
                        float _5348[3] = float[]((0.5 * (0.5 - _5347.x)) * (0.5 - _5347.x), 0.75 - (_5347.x * _5347.x), (0.5 * (0.5 + _5347.x)) * (0.5 + _5347.x));
                        float _5349[3] = float[]((0.5 * (0.5 - _5347.y)) * (0.5 - _5347.y), 0.75 - (_5347.y * _5347.y), (0.5 * (0.5 + _5347.y)) * (0.5 + _5347.y));
                        ivec2 _5515 = clamp(ivec2(_5445) + ivec2(-1), ivec2(0), ivec2(_5434));
                        float _8451;
                        do
                        {
                            if (_8435 == 0u)
                            {
                                _8451 = texelFetch(CsmMap0, ivec3(_5515, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 1u)
                            {
                                _8451 = texelFetch(CsmMap1, ivec3(_5515, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 2u)
                            {
                                _8451 = texelFetch(CsmMap2, ivec3(_5515, 0).xy, 0).x;
                                break;
                            }
                            _8451 = texelFetch(CsmMap3, ivec3(_5515, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11136 = clamp(ivec2(_5445) + ivec2(0, -1), ivec2(0), ivec2(_5434));
                        float _11197;
                        do
                        {
                            if (_8435 == 0u)
                            {
                                _11197 = texelFetch(CsmMap0, ivec3(_11136, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 1u)
                            {
                                _11197 = texelFetch(CsmMap1, ivec3(_11136, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 2u)
                            {
                                _11197 = texelFetch(CsmMap2, ivec3(_11136, 0).xy, 0).x;
                                break;
                            }
                            _11197 = texelFetch(CsmMap3, ivec3(_11136, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11216 = clamp(ivec2(_5445) + ivec2(1, -1), ivec2(0), ivec2(_5434));
                        float _11277;
                        do
                        {
                            if (_8435 == 0u)
                            {
                                _11277 = texelFetch(CsmMap0, ivec3(_11216, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 1u)
                            {
                                _11277 = texelFetch(CsmMap1, ivec3(_11216, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 2u)
                            {
                                _11277 = texelFetch(CsmMap2, ivec3(_11216, 0).xy, 0).x;
                                break;
                            }
                            _11277 = texelFetch(CsmMap3, ivec3(_11216, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11300 = clamp(ivec2(_5445) + ivec2(-1, 0), ivec2(0), ivec2(_5434));
                        float _11361;
                        do
                        {
                            if (_8435 == 0u)
                            {
                                _11361 = texelFetch(CsmMap0, ivec3(_11300, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 1u)
                            {
                                _11361 = texelFetch(CsmMap1, ivec3(_11300, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 2u)
                            {
                                _11361 = texelFetch(CsmMap2, ivec3(_11300, 0).xy, 0).x;
                                break;
                            }
                            _11361 = texelFetch(CsmMap3, ivec3(_11300, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11378 = clamp(ivec2(_5445), ivec2(0), ivec2(_5434));
                        float _11439;
                        do
                        {
                            if (_8435 == 0u)
                            {
                                _11439 = texelFetch(CsmMap0, ivec3(_11378, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 1u)
                            {
                                _11439 = texelFetch(CsmMap1, ivec3(_11378, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 2u)
                            {
                                _11439 = texelFetch(CsmMap2, ivec3(_11378, 0).xy, 0).x;
                                break;
                            }
                            _11439 = texelFetch(CsmMap3, ivec3(_11378, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11456 = clamp(ivec2(_5445) + ivec2(1, 0), ivec2(0), ivec2(_5434));
                        float _11517;
                        do
                        {
                            if (_8435 == 0u)
                            {
                                _11517 = texelFetch(CsmMap0, ivec3(_11456, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 1u)
                            {
                                _11517 = texelFetch(CsmMap1, ivec3(_11456, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 2u)
                            {
                                _11517 = texelFetch(CsmMap2, ivec3(_11456, 0).xy, 0).x;
                                break;
                            }
                            _11517 = texelFetch(CsmMap3, ivec3(_11456, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11543 = clamp(ivec2(_5445) + ivec2(-1, 1), ivec2(0), ivec2(_5434));
                        float _11604;
                        do
                        {
                            if (_8435 == 0u)
                            {
                                _11604 = texelFetch(CsmMap0, ivec3(_11543, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 1u)
                            {
                                _11604 = texelFetch(CsmMap1, ivec3(_11543, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 2u)
                            {
                                _11604 = texelFetch(CsmMap2, ivec3(_11543, 0).xy, 0).x;
                                break;
                            }
                            _11604 = texelFetch(CsmMap3, ivec3(_11543, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11621 = clamp(ivec2(_5445) + ivec2(0, 1), ivec2(0), ivec2(_5434));
                        float _11682;
                        do
                        {
                            if (_8435 == 0u)
                            {
                                _11682 = texelFetch(CsmMap0, ivec3(_11621, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 1u)
                            {
                                _11682 = texelFetch(CsmMap1, ivec3(_11621, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 2u)
                            {
                                _11682 = texelFetch(CsmMap2, ivec3(_11621, 0).xy, 0).x;
                                break;
                            }
                            _11682 = texelFetch(CsmMap3, ivec3(_11621, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11699 = clamp(ivec2(_5445) + ivec2(1), ivec2(0), ivec2(_5434));
                        float _11760;
                        do
                        {
                            if (_8435 == 0u)
                            {
                                _11760 = texelFetch(CsmMap0, ivec3(_11699, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 1u)
                            {
                                _11760 = texelFetch(CsmMap1, ivec3(_11699, 0).xy, 0).x;
                                break;
                            }
                            if (_8435 == 2u)
                            {
                                _11760 = texelFetch(CsmMap2, ivec3(_11699, 0).xy, 0).x;
                                break;
                            }
                            _11760 = texelFetch(CsmMap3, ivec3(_11699, 0).xy, 0).x;
                            break;
                        } while(false);
                        float _11764 = (((((((((_5348[0] * _5349[0]) * float(_5418 <= _8451)) + ((_5348[1] * _5349[0]) * float(_5418 <= _11197))) + ((_5348[2] * _5349[0]) * float(_5418 <= _11277))) + ((_5348[0] * _5349[1]) * float(_5418 <= _11361))) + ((_5348[1] * _5349[1]) * float(_5418 <= _11439))) + ((_5348[2] * _5349[1]) * float(_5418 <= _11517))) + ((_5348[0] * _5349[2]) * float(_5418 <= _11604))) + ((_5348[1] * _5349[2]) * float(_5418 <= _11682))) + ((_5348[2] * _5349[2]) * float(_5418 <= _11760));
                        _8446 = _11764;
                    }
                    else
                    {
                        float _8448;
                        if (_722.Csm.pcfTaps >= 4u)
                        {
                            vec2 _5546 = floor(_5437);
                            vec2 _5356 = _5437 - _5546;
                            ivec2 _5568 = clamp(ivec2(_5546), ivec2(0), ivec2(_5434));
                            float _8440;
                            do
                            {
                                if (_8435 == 0u)
                                {
                                    _8440 = texelFetch(CsmMap0, ivec3(_5568, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 1u)
                                {
                                    _8440 = texelFetch(CsmMap1, ivec3(_5568, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 2u)
                                {
                                    _8440 = texelFetch(CsmMap2, ivec3(_5568, 0).xy, 0).x;
                                    break;
                                }
                                _8440 = texelFetch(CsmMap3, ivec3(_5568, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _11780 = clamp(ivec2(_5546) + ivec2(1, 0), ivec2(0), ivec2(_5434));
                            float _11851;
                            do
                            {
                                if (_8435 == 0u)
                                {
                                    _11851 = texelFetch(CsmMap0, ivec3(_11780, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 1u)
                                {
                                    _11851 = texelFetch(CsmMap1, ivec3(_11780, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 2u)
                                {
                                    _11851 = texelFetch(CsmMap2, ivec3(_11780, 0).xy, 0).x;
                                    break;
                                }
                                _11851 = texelFetch(CsmMap3, ivec3(_11780, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _11872 = clamp(ivec2(_5546) + ivec2(0, 1), ivec2(0), ivec2(_5434));
                            float _11943;
                            do
                            {
                                if (_8435 == 0u)
                                {
                                    _11943 = texelFetch(CsmMap0, ivec3(_11872, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 1u)
                                {
                                    _11943 = texelFetch(CsmMap1, ivec3(_11872, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 2u)
                                {
                                    _11943 = texelFetch(CsmMap2, ivec3(_11872, 0).xy, 0).x;
                                    break;
                                }
                                _11943 = texelFetch(CsmMap3, ivec3(_11872, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _11958 = clamp(ivec2(_5546) + ivec2(1), ivec2(0), ivec2(_5434));
                            float _12029;
                            do
                            {
                                if (_8435 == 0u)
                                {
                                    _12029 = texelFetch(CsmMap0, ivec3(_11958, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 1u)
                                {
                                    _12029 = texelFetch(CsmMap1, ivec3(_11958, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 2u)
                                {
                                    _12029 = texelFetch(CsmMap2, ivec3(_11958, 0).xy, 0).x;
                                    break;
                                }
                                _12029 = texelFetch(CsmMap3, ivec3(_11958, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8448 = (((((1.0 - _5356.x) * (1.0 - _5356.y)) * float(_5418 <= _8440)) + ((_5356.x * (1.0 - _5356.y)) * float(_5418 <= _11851))) + (((1.0 - _5356.x) * _5356.y) * float(_5418 <= _11943))) + ((_5356.x * _5356.y) * float(_5418 <= _12029));
                        }
                        else
                        {
                            ivec2 _5610 = clamp(ivec2(floor(_5431)), ivec2(0), ivec2(_5434));
                            float _8436;
                            do
                            {
                                if (_8435 == 0u)
                                {
                                    _8436 = texelFetch(CsmMap0, ivec3(_5610, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 1u)
                                {
                                    _8436 = texelFetch(CsmMap1, ivec3(_5610, 0).xy, 0).x;
                                    break;
                                }
                                if (_8435 == 2u)
                                {
                                    _8436 = texelFetch(CsmMap2, ivec3(_5610, 0).xy, 0).x;
                                    break;
                                }
                                _8436 = texelFetch(CsmMap3, ivec3(_5610, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8448 = float(_5418 <= _8436);
                        }
                        _8446 = _8448;
                    }
                    _8455 = _8446;
                    break;
                } while(false);
                float _5297 = _722.Csm.blendFraction * (_722.Csm.cascades[_8435].splitFar - _722.Csm.cascades[_8435].splitNear);
                float _8486;
                if ((((_8435 + 1u) < _722.Csm.cascadeCount) && (_5297 > 0.0)) && (i_viewDepth > (_722.Csm.cascades[_8435].splitFar - _5297)))
                {
                    uint _5325 = _8435 + 1u;
                    float _8485;
                    do
                    {
                        vec4 _5898 = vec4(i_worldPos + (_8428 * (_722.Csm.normalBias * _722.Csm.cascades[_5325].texelWorldSize)), 1.0) * _722.Csm.cascades[_5325].viewProj;
                        vec3 _5839 = _5898.xyz;
                        if (any(greaterThan(abs(_5898.xy), vec2(1.0))) || (_5839.z > 1.0))
                        {
                            _8485 = 1.0;
                            break;
                        }
                        float _5918 = _5839.z - (_722.Csm.depthBias / _722.Csm.cascades[_5325].depthRange);
                        vec2 _5931 = vec2((_5839.x * 0.5) + 0.5, 0.5 - (_5839.y * 0.5)) * _722.Csm.shadowMapSize;
                        int _5934 = int(_722.Csm.shadowMapSize) - 1;
                        vec2 _5937 = _5931 - vec2(0.5);
                        float _8476;
                        if (_722.Csm.pcfTaps >= 9u)
                        {
                            vec2 _5945 = floor(_5931);
                            vec2 _5847 = _5937 - _5945;
                            float _5848[3] = float[]((0.5 * (0.5 - _5847.x)) * (0.5 - _5847.x), 0.75 - (_5847.x * _5847.x), (0.5 * (0.5 + _5847.x)) * (0.5 + _5847.x));
                            float _5849[3] = float[]((0.5 * (0.5 - _5847.y)) * (0.5 - _5847.y), 0.75 - (_5847.y * _5847.y), (0.5 * (0.5 + _5847.y)) * (0.5 + _5847.y));
                            ivec2 _6015 = clamp(ivec2(_5945) + ivec2(-1), ivec2(0), ivec2(_5934));
                            float _8481;
                            do
                            {
                                if (_5325 == 0u)
                                {
                                    _8481 = texelFetch(CsmMap0, ivec3(_6015, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 1u)
                                {
                                    _8481 = texelFetch(CsmMap1, ivec3(_6015, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 2u)
                                {
                                    _8481 = texelFetch(CsmMap2, ivec3(_6015, 0).xy, 0).x;
                                    break;
                                }
                                _8481 = texelFetch(CsmMap3, ivec3(_6015, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10221 = clamp(ivec2(_5945) + ivec2(0, -1), ivec2(0), ivec2(_5934));
                            float _10282;
                            do
                            {
                                if (_5325 == 0u)
                                {
                                    _10282 = texelFetch(CsmMap0, ivec3(_10221, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 1u)
                                {
                                    _10282 = texelFetch(CsmMap1, ivec3(_10221, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 2u)
                                {
                                    _10282 = texelFetch(CsmMap2, ivec3(_10221, 0).xy, 0).x;
                                    break;
                                }
                                _10282 = texelFetch(CsmMap3, ivec3(_10221, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10301 = clamp(ivec2(_5945) + ivec2(1, -1), ivec2(0), ivec2(_5934));
                            float _10362;
                            do
                            {
                                if (_5325 == 0u)
                                {
                                    _10362 = texelFetch(CsmMap0, ivec3(_10301, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 1u)
                                {
                                    _10362 = texelFetch(CsmMap1, ivec3(_10301, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 2u)
                                {
                                    _10362 = texelFetch(CsmMap2, ivec3(_10301, 0).xy, 0).x;
                                    break;
                                }
                                _10362 = texelFetch(CsmMap3, ivec3(_10301, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10385 = clamp(ivec2(_5945) + ivec2(-1, 0), ivec2(0), ivec2(_5934));
                            float _10446;
                            do
                            {
                                if (_5325 == 0u)
                                {
                                    _10446 = texelFetch(CsmMap0, ivec3(_10385, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 1u)
                                {
                                    _10446 = texelFetch(CsmMap1, ivec3(_10385, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 2u)
                                {
                                    _10446 = texelFetch(CsmMap2, ivec3(_10385, 0).xy, 0).x;
                                    break;
                                }
                                _10446 = texelFetch(CsmMap3, ivec3(_10385, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10463 = clamp(ivec2(_5945), ivec2(0), ivec2(_5934));
                            float _10524;
                            do
                            {
                                if (_5325 == 0u)
                                {
                                    _10524 = texelFetch(CsmMap0, ivec3(_10463, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 1u)
                                {
                                    _10524 = texelFetch(CsmMap1, ivec3(_10463, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 2u)
                                {
                                    _10524 = texelFetch(CsmMap2, ivec3(_10463, 0).xy, 0).x;
                                    break;
                                }
                                _10524 = texelFetch(CsmMap3, ivec3(_10463, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10541 = clamp(ivec2(_5945) + ivec2(1, 0), ivec2(0), ivec2(_5934));
                            float _10602;
                            do
                            {
                                if (_5325 == 0u)
                                {
                                    _10602 = texelFetch(CsmMap0, ivec3(_10541, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 1u)
                                {
                                    _10602 = texelFetch(CsmMap1, ivec3(_10541, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 2u)
                                {
                                    _10602 = texelFetch(CsmMap2, ivec3(_10541, 0).xy, 0).x;
                                    break;
                                }
                                _10602 = texelFetch(CsmMap3, ivec3(_10541, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10628 = clamp(ivec2(_5945) + ivec2(-1, 1), ivec2(0), ivec2(_5934));
                            float _10689;
                            do
                            {
                                if (_5325 == 0u)
                                {
                                    _10689 = texelFetch(CsmMap0, ivec3(_10628, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 1u)
                                {
                                    _10689 = texelFetch(CsmMap1, ivec3(_10628, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 2u)
                                {
                                    _10689 = texelFetch(CsmMap2, ivec3(_10628, 0).xy, 0).x;
                                    break;
                                }
                                _10689 = texelFetch(CsmMap3, ivec3(_10628, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10706 = clamp(ivec2(_5945) + ivec2(0, 1), ivec2(0), ivec2(_5934));
                            float _10767;
                            do
                            {
                                if (_5325 == 0u)
                                {
                                    _10767 = texelFetch(CsmMap0, ivec3(_10706, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 1u)
                                {
                                    _10767 = texelFetch(CsmMap1, ivec3(_10706, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 2u)
                                {
                                    _10767 = texelFetch(CsmMap2, ivec3(_10706, 0).xy, 0).x;
                                    break;
                                }
                                _10767 = texelFetch(CsmMap3, ivec3(_10706, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10784 = clamp(ivec2(_5945) + ivec2(1), ivec2(0), ivec2(_5934));
                            float _10845;
                            do
                            {
                                if (_5325 == 0u)
                                {
                                    _10845 = texelFetch(CsmMap0, ivec3(_10784, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 1u)
                                {
                                    _10845 = texelFetch(CsmMap1, ivec3(_10784, 0).xy, 0).x;
                                    break;
                                }
                                if (_5325 == 2u)
                                {
                                    _10845 = texelFetch(CsmMap2, ivec3(_10784, 0).xy, 0).x;
                                    break;
                                }
                                _10845 = texelFetch(CsmMap3, ivec3(_10784, 0).xy, 0).x;
                                break;
                            } while(false);
                            float _10849 = (((((((((_5848[0] * _5849[0]) * float(_5918 <= _8481)) + ((_5848[1] * _5849[0]) * float(_5918 <= _10282))) + ((_5848[2] * _5849[0]) * float(_5918 <= _10362))) + ((_5848[0] * _5849[1]) * float(_5918 <= _10446))) + ((_5848[1] * _5849[1]) * float(_5918 <= _10524))) + ((_5848[2] * _5849[1]) * float(_5918 <= _10602))) + ((_5848[0] * _5849[2]) * float(_5918 <= _10689))) + ((_5848[1] * _5849[2]) * float(_5918 <= _10767))) + ((_5848[2] * _5849[2]) * float(_5918 <= _10845));
                            _8476 = _10849;
                        }
                        else
                        {
                            float _8478;
                            if (_722.Csm.pcfTaps >= 4u)
                            {
                                vec2 _6046 = floor(_5937);
                                vec2 _5856 = _5937 - _6046;
                                ivec2 _6068 = clamp(ivec2(_6046), ivec2(0), ivec2(_5934));
                                float _8470;
                                do
                                {
                                    if (_5325 == 0u)
                                    {
                                        _8470 = texelFetch(CsmMap0, ivec3(_6068, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 1u)
                                    {
                                        _8470 = texelFetch(CsmMap1, ivec3(_6068, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 2u)
                                    {
                                        _8470 = texelFetch(CsmMap2, ivec3(_6068, 0).xy, 0).x;
                                        break;
                                    }
                                    _8470 = texelFetch(CsmMap3, ivec3(_6068, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _10865 = clamp(ivec2(_6046) + ivec2(1, 0), ivec2(0), ivec2(_5934));
                                float _10936;
                                do
                                {
                                    if (_5325 == 0u)
                                    {
                                        _10936 = texelFetch(CsmMap0, ivec3(_10865, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 1u)
                                    {
                                        _10936 = texelFetch(CsmMap1, ivec3(_10865, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 2u)
                                    {
                                        _10936 = texelFetch(CsmMap2, ivec3(_10865, 0).xy, 0).x;
                                        break;
                                    }
                                    _10936 = texelFetch(CsmMap3, ivec3(_10865, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _10957 = clamp(ivec2(_6046) + ivec2(0, 1), ivec2(0), ivec2(_5934));
                                float _11028;
                                do
                                {
                                    if (_5325 == 0u)
                                    {
                                        _11028 = texelFetch(CsmMap0, ivec3(_10957, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 1u)
                                    {
                                        _11028 = texelFetch(CsmMap1, ivec3(_10957, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 2u)
                                    {
                                        _11028 = texelFetch(CsmMap2, ivec3(_10957, 0).xy, 0).x;
                                        break;
                                    }
                                    _11028 = texelFetch(CsmMap3, ivec3(_10957, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _11043 = clamp(ivec2(_6046) + ivec2(1), ivec2(0), ivec2(_5934));
                                float _11114;
                                do
                                {
                                    if (_5325 == 0u)
                                    {
                                        _11114 = texelFetch(CsmMap0, ivec3(_11043, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 1u)
                                    {
                                        _11114 = texelFetch(CsmMap1, ivec3(_11043, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 2u)
                                    {
                                        _11114 = texelFetch(CsmMap2, ivec3(_11043, 0).xy, 0).x;
                                        break;
                                    }
                                    _11114 = texelFetch(CsmMap3, ivec3(_11043, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _8478 = (((((1.0 - _5856.x) * (1.0 - _5856.y)) * float(_5918 <= _8470)) + ((_5856.x * (1.0 - _5856.y)) * float(_5918 <= _10936))) + (((1.0 - _5856.x) * _5856.y) * float(_5918 <= _11028))) + ((_5856.x * _5856.y) * float(_5918 <= _11114));
                            }
                            else
                            {
                                ivec2 _6110 = clamp(ivec2(floor(_5931)), ivec2(0), ivec2(_5934));
                                float _8466;
                                do
                                {
                                    if (_5325 == 0u)
                                    {
                                        _8466 = texelFetch(CsmMap0, ivec3(_6110, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 1u)
                                    {
                                        _8466 = texelFetch(CsmMap1, ivec3(_6110, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_5325 == 2u)
                                    {
                                        _8466 = texelFetch(CsmMap2, ivec3(_6110, 0).xy, 0).x;
                                        break;
                                    }
                                    _8466 = texelFetch(CsmMap3, ivec3(_6110, 0).xy, 0).x;
                                    break;
                                } while(false);
                                _8478 = float(_5918 <= _8466);
                            }
                            _8476 = _8478;
                        }
                        _8485 = _8476;
                        break;
                    } while(false);
                    _8486 = mix(_8455, _8485, clamp((i_viewDepth - (_722.Csm.cascades[_8435].splitFar - _5297)) / _5297, 0.0, 1.0));
                }
                else
                {
                    _8486 = _8455;
                }
                _8487 = _8486;
                break;
            } while(false);
            _8488 = _8487;
            break;
        } while(false);
        _8540 = _8433 * ((i_material.z > 0.5) ? _8488 : 1.0);
    }
    else
    {
        _8540 = vec3(0.0);
    }
    uvec3 _6339 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1623.ClusterGridData.tileSizePx)), uvec2(_1623.ClusterGridData.gridX - 1u, _1623.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1623.ClusterGridData.zNear)) * _1623.ClusterGridData.sliceScale) + _1623.ClusterGridData.sliceBias), 0.0, float(_1623.ClusterGridData.gridZ - 1u))));
    uint _6405 = (_6339.x + (_6339.y * _1623.ClusterGridData.gridX)) + ((_6339.z * _1623.ClusterGridData.gridX) * _1623.ClusterGridData.gridY);
    vec3 _8539;
    _8539 = _8540;
    mat4 _8156[6];
    mat4 _8176[6];
    vec3 _8835;
    float _8913;
    float _8931;
    float _8676;
    float _8752;
    for (uint _8538 = 0u; _8538 < LightGrid_1._data[_6405].count; _8752 = _8931, _8676 = _8913, _8539 = _8835, _8538++)
    {
        uint _4908 = LightGrid_1._data[_6405].offset + _8538;
        if (LightIndexList_1._data[_4908] < _1623.ClusterGridData.numPointLights)
        {
            vec3 _6420 = PointLightsBuffer_1._data[LightIndexList_1._data[_4908]].position - i_worldPos;
            float _6422 = length(_6420);
            vec3 _6427 = _6420 / vec3(max(_6422, 9.9999997473787516355514526367188e-05));
            float _6449 = _6422 / PointLightsBuffer_1._data[LightIndexList_1._data[_4908]].radius;
            float _6452 = _6449 * _6449;
            float _6457 = clamp(1.0 - (_6452 * _6452), 0.0, 1.0);
            vec3 _8732;
            do
            {
                float _6492 = clamp(dot(_8428, _6427), 0.0, 1.0);
                if (_6492 <= 0.0)
                {
                    _8732 = vec3(0.0);
                    break;
                }
                vec3 _6501 = normalize(_3794 + _6427);
                float _6507 = max(dot(_8428, _3794), 9.9999997473787516355514526367188e-05);
                float _6512 = clamp(dot(_8428, _6501), 0.0, 1.0);
                vec3 _6523 = mix(vec3(0.039999999105930328369140625), _8430, vec3(i_material.x));
                float _6567 = clamp(1.0 - clamp(dot(_3794, _6501), 0.0, 1.0), 0.0, 1.0);
                float _6570 = _6567 * _6567;
                vec3 _6581 = _6523 + ((vec3(1.0) - _6523) * ((_6570 * _6570) * _6567));
                float _6589 = max(_3801, 0.04500000178813934326171875);
                float _6592 = _6589 * _6589;
                float _6595 = _6592 * _6592;
                float _6603 = max(((_6512 * _6512) * (_6595 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6617 = max(_3801, 0.04500000178813934326171875);
                float _6624 = ((_6617 * _6617) * _6617) * _6617;
                _8732 = ((((((vec3(1.0) - _6581) * (1.0 - i_material.x)) * _8430) * vec3(0.3183098733425140380859375)) + (_6581 * ((_6595 / ((3.1415927410125732421875 * _6603) * _6603)) * (0.5 / max((_6492 * sqrt(((_6507 * _6507) * (1.0 - _6624)) + _6624)) + (_6507 * sqrt(((_6492 * _6492) * (1.0 - _6624)) + _6624)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_4908]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_4908]].intensity) * ((_6457 * _6457) / max(_6422 * _6422, 9.9999997473787516355514526367188e-05)))) * _6492;
                break;
            } while(false);
            float _8748;
            do
            {
                uint _8733;
                _8733 = 0u;
                bool _8746;
                float _8749;
                SPIRV_CROSS_LOOP
                for (;;)
                {
                    if (_8733 < _1233.pointShadowCount)
                    {
                        if (uint(_1233.PointShadows[_8733].posType.w) != 0u)
                        {
                            uint _6697 = _8733 + uint(1);
                            _8733 = _6697;
                            continue;
                        }
                        vec3 _6683 = _1233.PointShadows[_8733].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_4908]].position;
                        if (dot(_6683, _6683) > 9.9999999392252902907785028219223e-09)
                        {
                            uint _6697 = _8733 + uint(1);
                            _8733 = _6697;
                            continue;
                        }
                        float _8745;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _8745 = 1.0;
                                break;
                            }
                            vec4 _8174 = _1233.PointShadows[_8733].posType;
                            vec4 _8175 = _1233.PointShadows[_8733].params;
                            _8176[0] = spvWorkaroundRowMajor(_1233.PointShadows[_8733].vp[0u]);
                            _8176[1] = spvWorkaroundRowMajor(_1233.PointShadows[_8733].vp[1u]);
                            _8176[2] = spvWorkaroundRowMajor(_1233.PointShadows[_8733].vp[2u]);
                            _8176[3] = spvWorkaroundRowMajor(_1233.PointShadows[_8733].vp[3u]);
                            _8176[4] = spvWorkaroundRowMajor(_1233.PointShadows[_8733].vp[4u]);
                            _8176[5] = spvWorkaroundRowMajor(_1233.PointShadows[_8733].vp[5u]);
                            float _6762 = length(i_worldPos - _1233.PointShadows[_8733].posType.xyz);
                            float _6772 = dot(_8428, i_worldPos - _1233.PointShadows[_8733].posType.xyz) / max(_6762, 9.9999997473787516355514526367188e-05);
                            vec3 _6790 = i_worldPos + (_8428 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _6762) / _8175.z) * sqrt(clamp(1.0 - (_6772 * _6772), 0.0, 1.0)))));
                            vec3 _6795 = _6790 - _1233.PointShadows[_8733].posType.xyz;
                            vec3 _6709 = _6795;
                            uint _8734;
                            if (_8174.w < 0.5)
                            {
                                vec3 _6711 = abs(_6795);
                                uint _8735;
                                if ((_6711.x >= _6711.y) && (_6711.x >= _6711.z))
                                {
                                    _8735 = (_6709.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _8736;
                                    if (_6711.y >= _6711.z)
                                    {
                                        _8736 = (_6709.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _8736 = (_6709.z > 0.0) ? 4u : 5u;
                                    }
                                    _8735 = _8736;
                                }
                                _8734 = _8735;
                            }
                            else
                            {
                                _8734 = 0u;
                            }
                            if (_8734 >= uint(_8175.y))
                            {
                                _8745 = 1.0;
                                break;
                            }
                            vec4 _6712 = vec4(_6790, 1.0) * _8176[_8734];
                            if (_6712.w <= _8175.x)
                            {
                                _8745 = 1.0;
                                break;
                            }
                            float _6864 = _6712.x / _6712.w;
                            float _6869 = _6712.y / _6712.w;
                            if ((_8174.w >= 0.5) && ((abs(_6864) > 1.0) || (abs(_6869) > 1.0)))
                            {
                                _8745 = 1.0;
                                break;
                            }
                            int _6889 = int(_8175.z);
                            int _6901 = clamp(int(roundEven((((clamp(_6864, -1.0, 1.0) * 0.5) + 0.5) * float(_6889)) - 0.5)), 0, _6889 - 1);
                            int _6913 = clamp(int(roundEven(((0.5 - (clamp(_6869, -1.0, 1.0) * 0.5)) * float(_6889)) - 0.5)), 0, _6889 - 1);
                            int _6917 = int(_8734) * _6889;
                            int _6921 = (_6917 + _6889) - 1;
                            float _6926 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _6712.w);
                            int _6942 = clamp(_6901 + (-1), 0, _6889 - 1);
                            int _6954 = clamp(clamp(_6913 + (-1), 0, _6889 - 1) + _6917, _6917, _6921);
                            float _8741;
                            do
                            {
                                if (_8733 == 0u)
                                {
                                    _8741 = texelFetch(PointShadowMap0, ivec3(_6942, _6954, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 1u)
                                {
                                    _8741 = texelFetch(PointShadowMap1, ivec3(_6942, _6954, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 2u)
                                {
                                    _8741 = texelFetch(PointShadowMap2, ivec3(_6942, _6954, 0).xy, 0).x;
                                    break;
                                }
                                _8741 = texelFetch(PointShadowMap3, ivec3(_6942, _6954, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9595 = clamp(_6901, 0, _6889 - 1);
                            int _9600 = clamp(clamp(_6913 + (-1), 0, _6889 - 1) + _6917, _6917, _6921);
                            float _9657;
                            do
                            {
                                if (_8733 == 0u)
                                {
                                    _9657 = texelFetch(PointShadowMap0, ivec3(_9595, _9600, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 1u)
                                {
                                    _9657 = texelFetch(PointShadowMap1, ivec3(_9595, _9600, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 2u)
                                {
                                    _9657 = texelFetch(PointShadowMap2, ivec3(_9595, _9600, 0).xy, 0).x;
                                    break;
                                }
                                _9657 = texelFetch(PointShadowMap3, ivec3(_9595, _9600, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9672 = clamp(_6901 + 1, 0, _6889 - 1);
                            int _9677 = clamp(clamp(_6913 + (-1), 0, _6889 - 1) + _6917, _6917, _6921);
                            float _9734;
                            do
                            {
                                if (_8733 == 0u)
                                {
                                    _9734 = texelFetch(PointShadowMap0, ivec3(_9672, _9677, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 1u)
                                {
                                    _9734 = texelFetch(PointShadowMap1, ivec3(_9672, _9677, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 2u)
                                {
                                    _9734 = texelFetch(PointShadowMap2, ivec3(_9672, _9677, 0).xy, 0).x;
                                    break;
                                }
                                _9734 = texelFetch(PointShadowMap3, ivec3(_9672, _9677, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9753 = clamp(_6901 + (-1), 0, _6889 - 1);
                            int _9758 = clamp(clamp(_6913, 0, _6889 - 1) + _6917, _6917, _6921);
                            float _9815;
                            do
                            {
                                if (_8733 == 0u)
                                {
                                    _9815 = texelFetch(PointShadowMap0, ivec3(_9753, _9758, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 1u)
                                {
                                    _9815 = texelFetch(PointShadowMap1, ivec3(_9753, _9758, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 2u)
                                {
                                    _9815 = texelFetch(PointShadowMap2, ivec3(_9753, _9758, 0).xy, 0).x;
                                    break;
                                }
                                _9815 = texelFetch(PointShadowMap3, ivec3(_9753, _9758, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9828 = clamp(_6901, 0, _6889 - 1);
                            int _9833 = clamp(clamp(_6913, 0, _6889 - 1) + _6917, _6917, _6921);
                            float _9890;
                            do
                            {
                                if (_8733 == 0u)
                                {
                                    _9890 = texelFetch(PointShadowMap0, ivec3(_9828, _9833, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 1u)
                                {
                                    _9890 = texelFetch(PointShadowMap1, ivec3(_9828, _9833, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 2u)
                                {
                                    _9890 = texelFetch(PointShadowMap2, ivec3(_9828, _9833, 0).xy, 0).x;
                                    break;
                                }
                                _9890 = texelFetch(PointShadowMap3, ivec3(_9828, _9833, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9903 = clamp(_6901 + 1, 0, _6889 - 1);
                            int _9908 = clamp(clamp(_6913, 0, _6889 - 1) + _6917, _6917, _6921);
                            float _9965;
                            do
                            {
                                if (_8733 == 0u)
                                {
                                    _9965 = texelFetch(PointShadowMap0, ivec3(_9903, _9908, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 1u)
                                {
                                    _9965 = texelFetch(PointShadowMap1, ivec3(_9903, _9908, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 2u)
                                {
                                    _9965 = texelFetch(PointShadowMap2, ivec3(_9903, _9908, 0).xy, 0).x;
                                    break;
                                }
                                _9965 = texelFetch(PointShadowMap3, ivec3(_9903, _9908, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9987 = clamp(_6901 + (-1), 0, _6889 - 1);
                            int _9992 = clamp(clamp(_6913 + 1, 0, _6889 - 1) + _6917, _6917, _6921);
                            float _10049;
                            do
                            {
                                if (_8733 == 0u)
                                {
                                    _10049 = texelFetch(PointShadowMap0, ivec3(_9987, _9992, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 1u)
                                {
                                    _10049 = texelFetch(PointShadowMap1, ivec3(_9987, _9992, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 2u)
                                {
                                    _10049 = texelFetch(PointShadowMap2, ivec3(_9987, _9992, 0).xy, 0).x;
                                    break;
                                }
                                _10049 = texelFetch(PointShadowMap3, ivec3(_9987, _9992, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _10062 = clamp(_6901, 0, _6889 - 1);
                            int _10067 = clamp(clamp(_6913 + 1, 0, _6889 - 1) + _6917, _6917, _6921);
                            float _10124;
                            do
                            {
                                if (_8733 == 0u)
                                {
                                    _10124 = texelFetch(PointShadowMap0, ivec3(_10062, _10067, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 1u)
                                {
                                    _10124 = texelFetch(PointShadowMap1, ivec3(_10062, _10067, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 2u)
                                {
                                    _10124 = texelFetch(PointShadowMap2, ivec3(_10062, _10067, 0).xy, 0).x;
                                    break;
                                }
                                _10124 = texelFetch(PointShadowMap3, ivec3(_10062, _10067, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _10137 = clamp(_6901 + 1, 0, _6889 - 1);
                            int _10142 = clamp(clamp(_6913 + 1, 0, _6889 - 1) + _6917, _6917, _6921);
                            float _10199;
                            do
                            {
                                if (_8733 == 0u)
                                {
                                    _10199 = texelFetch(PointShadowMap0, ivec3(_10137, _10142, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 1u)
                                {
                                    _10199 = texelFetch(PointShadowMap1, ivec3(_10137, _10142, 0).xy, 0).x;
                                    break;
                                }
                                if (_8733 == 2u)
                                {
                                    _10199 = texelFetch(PointShadowMap2, ivec3(_10137, _10142, 0).xy, 0).x;
                                    break;
                                }
                                _10199 = texelFetch(PointShadowMap3, ivec3(_10137, _10142, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8745 = ((((((((float(_8741 >= (_6712.w - _6926)) + float(_9657 >= (_6712.w - _6926))) + float(_9734 >= (_6712.w - _6926))) + float(_9815 >= (_6712.w - _6926))) + float(_9890 >= (_6712.w - _6926))) + float(_9965 >= (_6712.w - _6926))) + float(_10049 >= (_6712.w - _6926))) + float(_10124 >= (_6712.w - _6926))) + float(_10199 >= (_6712.w - _6926))) * 0.111111111938953399658203125;
                            break;
                        } while(false);
                        _8749 = _8745;
                        _8746 = true;
                        break;
                    }
                    else
                    {
                        _8749 = _8752;
                        _8746 = false;
                        break;
                    }
                }
                if (_8746)
                {
                    _8748 = _8749;
                    break;
                }
                _8748 = 1.0;
                break;
            } while(false);
            _8931 = _8748;
            _8913 = _8676;
            _8835 = _8539 + (_8732 * _8748);
        }
        else
        {
            uint _4953 = LightIndexList_1._data[_4908] - _1623.ClusterGridData.numPointLights;
            vec3 _7068 = SpotLightsBuffer_1._data[_4953].position - i_worldPos;
            float _7070 = length(_7068);
            vec3 _7075 = _7068 / vec3(max(_7070, 9.9999997473787516355514526367188e-05));
            float _7109 = _7070 / SpotLightsBuffer_1._data[_4953].radius;
            float _7112 = _7109 * _7109;
            float _7117 = clamp(1.0 - (_7112 * _7112), 0.0, 1.0);
            float _7134 = clamp((dot(-_7075, SpotLightsBuffer_1._data[_4953].direction) * SpotLightsBuffer_1._data[_4953].spotScale) + SpotLightsBuffer_1._data[_4953].spotOffset, 0.0, 1.0);
            vec3 _8656;
            do
            {
                float _7164 = clamp(dot(_8428, _7075), 0.0, 1.0);
                if (_7164 <= 0.0)
                {
                    _8656 = vec3(0.0);
                    break;
                }
                vec3 _7173 = normalize(_3794 + _7075);
                float _7179 = max(dot(_8428, _3794), 9.9999997473787516355514526367188e-05);
                float _7184 = clamp(dot(_8428, _7173), 0.0, 1.0);
                vec3 _7195 = mix(vec3(0.039999999105930328369140625), _8430, vec3(i_material.x));
                float _7239 = clamp(1.0 - clamp(dot(_3794, _7173), 0.0, 1.0), 0.0, 1.0);
                float _7242 = _7239 * _7239;
                vec3 _7253 = _7195 + ((vec3(1.0) - _7195) * ((_7242 * _7242) * _7239));
                float _7261 = max(_3801, 0.04500000178813934326171875);
                float _7264 = _7261 * _7261;
                float _7267 = _7264 * _7264;
                float _7275 = max(((_7184 * _7184) * (_7267 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _7289 = max(_3801, 0.04500000178813934326171875);
                float _7296 = ((_7289 * _7289) * _7289) * _7289;
                _8656 = ((((((vec3(1.0) - _7253) * (1.0 - i_material.x)) * _8430) * vec3(0.3183098733425140380859375)) + (_7253 * ((_7267 / ((3.1415927410125732421875 * _7275) * _7275)) * (0.5 / max((_7164 * sqrt(((_7179 * _7179) * (1.0 - _7296)) + _7296)) + (_7179 * sqrt(((_7164 * _7164) * (1.0 - _7296)) + _7296)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_4953].color * SpotLightsBuffer_1._data[_4953].intensity) * (((_7117 * _7117) / max(_7070 * _7070, 9.9999997473787516355514526367188e-05)) * (_7134 * _7134)))) * _7164;
                break;
            } while(false);
            uint _4981 = LightIndexList_1._data[_4908] - _1623.ClusterGridData.numPointLights;
            float _8672;
            do
            {
                uint _8657;
                _8657 = 0u;
                bool _8670;
                float _8673;
                SPIRV_CROSS_LOOP
                for (;;)
                {
                    if (_8657 < _1233.pointShadowCount)
                    {
                        if (uint(_1233.PointShadows[_8657].posType.w) != 1u)
                        {
                            uint _7369 = _8657 + uint(1);
                            _8657 = _7369;
                            continue;
                        }
                        vec3 _7355 = _1233.PointShadows[_8657].posType.xyz - SpotLightsBuffer_1._data[_4981].position;
                        if (dot(_7355, _7355) > 9.9999999392252902907785028219223e-09)
                        {
                            uint _7369 = _8657 + uint(1);
                            _8657 = _7369;
                            continue;
                        }
                        float _8669;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _8669 = 1.0;
                                break;
                            }
                            vec4 _8154 = _1233.PointShadows[_8657].posType;
                            vec4 _8155 = _1233.PointShadows[_8657].params;
                            _8156[0] = spvWorkaroundRowMajor(_1233.PointShadows[_8657].vp[0u]);
                            _8156[1] = spvWorkaroundRowMajor(_1233.PointShadows[_8657].vp[1u]);
                            _8156[2] = spvWorkaroundRowMajor(_1233.PointShadows[_8657].vp[2u]);
                            _8156[3] = spvWorkaroundRowMajor(_1233.PointShadows[_8657].vp[3u]);
                            _8156[4] = spvWorkaroundRowMajor(_1233.PointShadows[_8657].vp[4u]);
                            _8156[5] = spvWorkaroundRowMajor(_1233.PointShadows[_8657].vp[5u]);
                            float _7434 = length(i_worldPos - _1233.PointShadows[_8657].posType.xyz);
                            float _7444 = dot(_8428, i_worldPos - _1233.PointShadows[_8657].posType.xyz) / max(_7434, 9.9999997473787516355514526367188e-05);
                            vec3 _7462 = i_worldPos + (_8428 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _7434) / _8155.z) * sqrt(clamp(1.0 - (_7444 * _7444), 0.0, 1.0)))));
                            vec3 _7467 = _7462 - _1233.PointShadows[_8657].posType.xyz;
                            vec3 _7381 = _7467;
                            uint _8658;
                            if (_8154.w < 0.5)
                            {
                                vec3 _7383 = abs(_7467);
                                uint _8659;
                                if ((_7383.x >= _7383.y) && (_7383.x >= _7383.z))
                                {
                                    _8659 = (_7381.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _8660;
                                    if (_7383.y >= _7383.z)
                                    {
                                        _8660 = (_7381.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _8660 = (_7381.z > 0.0) ? 4u : 5u;
                                    }
                                    _8659 = _8660;
                                }
                                _8658 = _8659;
                            }
                            else
                            {
                                _8658 = 0u;
                            }
                            if (_8658 >= uint(_8155.y))
                            {
                                _8669 = 1.0;
                                break;
                            }
                            vec4 _7384 = vec4(_7462, 1.0) * _8156[_8658];
                            if (_7384.w <= _8155.x)
                            {
                                _8669 = 1.0;
                                break;
                            }
                            float _7536 = _7384.x / _7384.w;
                            float _7541 = _7384.y / _7384.w;
                            if ((_8154.w >= 0.5) && ((abs(_7536) > 1.0) || (abs(_7541) > 1.0)))
                            {
                                _8669 = 1.0;
                                break;
                            }
                            int _7561 = int(_8155.z);
                            int _7573 = clamp(int(roundEven((((clamp(_7536, -1.0, 1.0) * 0.5) + 0.5) * float(_7561)) - 0.5)), 0, _7561 - 1);
                            int _7585 = clamp(int(roundEven(((0.5 - (clamp(_7541, -1.0, 1.0) * 0.5)) * float(_7561)) - 0.5)), 0, _7561 - 1);
                            int _7589 = int(_8658) * _7561;
                            int _7593 = (_7589 + _7561) - 1;
                            float _7598 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _7384.w);
                            int _7614 = clamp(_7573 + (-1), 0, _7561 - 1);
                            int _7626 = clamp(clamp(_7585 + (-1), 0, _7561 - 1) + _7589, _7589, _7593);
                            float _8665;
                            do
                            {
                                if (_8657 == 0u)
                                {
                                    _8665 = texelFetch(PointShadowMap0, ivec3(_7614, _7626, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 1u)
                                {
                                    _8665 = texelFetch(PointShadowMap1, ivec3(_7614, _7626, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 2u)
                                {
                                    _8665 = texelFetch(PointShadowMap2, ivec3(_7614, _7626, 0).xy, 0).x;
                                    break;
                                }
                                _8665 = texelFetch(PointShadowMap3, ivec3(_7614, _7626, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8973 = clamp(_7573, 0, _7561 - 1);
                            int _8978 = clamp(clamp(_7585 + (-1), 0, _7561 - 1) + _7589, _7589, _7593);
                            float _9035;
                            do
                            {
                                if (_8657 == 0u)
                                {
                                    _9035 = texelFetch(PointShadowMap0, ivec3(_8973, _8978, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 1u)
                                {
                                    _9035 = texelFetch(PointShadowMap1, ivec3(_8973, _8978, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 2u)
                                {
                                    _9035 = texelFetch(PointShadowMap2, ivec3(_8973, _8978, 0).xy, 0).x;
                                    break;
                                }
                                _9035 = texelFetch(PointShadowMap3, ivec3(_8973, _8978, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9050 = clamp(_7573 + 1, 0, _7561 - 1);
                            int _9055 = clamp(clamp(_7585 + (-1), 0, _7561 - 1) + _7589, _7589, _7593);
                            float _9112;
                            do
                            {
                                if (_8657 == 0u)
                                {
                                    _9112 = texelFetch(PointShadowMap0, ivec3(_9050, _9055, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 1u)
                                {
                                    _9112 = texelFetch(PointShadowMap1, ivec3(_9050, _9055, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 2u)
                                {
                                    _9112 = texelFetch(PointShadowMap2, ivec3(_9050, _9055, 0).xy, 0).x;
                                    break;
                                }
                                _9112 = texelFetch(PointShadowMap3, ivec3(_9050, _9055, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9131 = clamp(_7573 + (-1), 0, _7561 - 1);
                            int _9136 = clamp(clamp(_7585, 0, _7561 - 1) + _7589, _7589, _7593);
                            float _9193;
                            do
                            {
                                if (_8657 == 0u)
                                {
                                    _9193 = texelFetch(PointShadowMap0, ivec3(_9131, _9136, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 1u)
                                {
                                    _9193 = texelFetch(PointShadowMap1, ivec3(_9131, _9136, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 2u)
                                {
                                    _9193 = texelFetch(PointShadowMap2, ivec3(_9131, _9136, 0).xy, 0).x;
                                    break;
                                }
                                _9193 = texelFetch(PointShadowMap3, ivec3(_9131, _9136, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9206 = clamp(_7573, 0, _7561 - 1);
                            int _9211 = clamp(clamp(_7585, 0, _7561 - 1) + _7589, _7589, _7593);
                            float _9268;
                            do
                            {
                                if (_8657 == 0u)
                                {
                                    _9268 = texelFetch(PointShadowMap0, ivec3(_9206, _9211, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 1u)
                                {
                                    _9268 = texelFetch(PointShadowMap1, ivec3(_9206, _9211, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 2u)
                                {
                                    _9268 = texelFetch(PointShadowMap2, ivec3(_9206, _9211, 0).xy, 0).x;
                                    break;
                                }
                                _9268 = texelFetch(PointShadowMap3, ivec3(_9206, _9211, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9281 = clamp(_7573 + 1, 0, _7561 - 1);
                            int _9286 = clamp(clamp(_7585, 0, _7561 - 1) + _7589, _7589, _7593);
                            float _9343;
                            do
                            {
                                if (_8657 == 0u)
                                {
                                    _9343 = texelFetch(PointShadowMap0, ivec3(_9281, _9286, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 1u)
                                {
                                    _9343 = texelFetch(PointShadowMap1, ivec3(_9281, _9286, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 2u)
                                {
                                    _9343 = texelFetch(PointShadowMap2, ivec3(_9281, _9286, 0).xy, 0).x;
                                    break;
                                }
                                _9343 = texelFetch(PointShadowMap3, ivec3(_9281, _9286, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9365 = clamp(_7573 + (-1), 0, _7561 - 1);
                            int _9370 = clamp(clamp(_7585 + 1, 0, _7561 - 1) + _7589, _7589, _7593);
                            float _9427;
                            do
                            {
                                if (_8657 == 0u)
                                {
                                    _9427 = texelFetch(PointShadowMap0, ivec3(_9365, _9370, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 1u)
                                {
                                    _9427 = texelFetch(PointShadowMap1, ivec3(_9365, _9370, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 2u)
                                {
                                    _9427 = texelFetch(PointShadowMap2, ivec3(_9365, _9370, 0).xy, 0).x;
                                    break;
                                }
                                _9427 = texelFetch(PointShadowMap3, ivec3(_9365, _9370, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9440 = clamp(_7573, 0, _7561 - 1);
                            int _9445 = clamp(clamp(_7585 + 1, 0, _7561 - 1) + _7589, _7589, _7593);
                            float _9502;
                            do
                            {
                                if (_8657 == 0u)
                                {
                                    _9502 = texelFetch(PointShadowMap0, ivec3(_9440, _9445, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 1u)
                                {
                                    _9502 = texelFetch(PointShadowMap1, ivec3(_9440, _9445, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 2u)
                                {
                                    _9502 = texelFetch(PointShadowMap2, ivec3(_9440, _9445, 0).xy, 0).x;
                                    break;
                                }
                                _9502 = texelFetch(PointShadowMap3, ivec3(_9440, _9445, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9515 = clamp(_7573 + 1, 0, _7561 - 1);
                            int _9520 = clamp(clamp(_7585 + 1, 0, _7561 - 1) + _7589, _7589, _7593);
                            float _9577;
                            do
                            {
                                if (_8657 == 0u)
                                {
                                    _9577 = texelFetch(PointShadowMap0, ivec3(_9515, _9520, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 1u)
                                {
                                    _9577 = texelFetch(PointShadowMap1, ivec3(_9515, _9520, 0).xy, 0).x;
                                    break;
                                }
                                if (_8657 == 2u)
                                {
                                    _9577 = texelFetch(PointShadowMap2, ivec3(_9515, _9520, 0).xy, 0).x;
                                    break;
                                }
                                _9577 = texelFetch(PointShadowMap3, ivec3(_9515, _9520, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8669 = ((((((((float(_8665 >= (_7384.w - _7598)) + float(_9035 >= (_7384.w - _7598))) + float(_9112 >= (_7384.w - _7598))) + float(_9193 >= (_7384.w - _7598))) + float(_9268 >= (_7384.w - _7598))) + float(_9343 >= (_7384.w - _7598))) + float(_9427 >= (_7384.w - _7598))) + float(_9502 >= (_7384.w - _7598))) + float(_9577 >= (_7384.w - _7598))) * 0.111111111938953399658203125;
                            break;
                        } while(false);
                        _8673 = _8669;
                        _8670 = true;
                        break;
                    }
                    else
                    {
                        _8673 = _8676;
                        _8670 = false;
                        break;
                    }
                }
                if (_8670)
                {
                    _8672 = _8673;
                    break;
                }
                _8672 = 1.0;
                break;
            } while(false);
            _8931 = _8752;
            _8913 = _8672;
            _8835 = _8539 + (_8656 * _8672);
        }
    }
    vec3 _3930 = ((((((vec3(1.0) - min(_3842, vec3(1.0))) * (1.0 - i_material.x)) * _8430) * mix(max(_4687, vec3(0.0)), _3884.xyz, vec3(_3511.w))) * _3821) + ((_3842 * mix(max(_4774, vec3(0.0)), _3884.xyz, vec3(_3511.w))) * clamp((pow(_3826 + _3821, exp2(((-16.0) * _3801) - 1.0)) - 1.0) + _3821, 0.0, 1.0))) + _8539;
    vec3 _8622;
    if ((((i_sssH.w > 0.5) || ((_3629 & 2097152u) != 0u)) && (_3636 == 0)) && (i_sssN.w > 0.001000000047497451305389404296875))
    {
        vec3 _3949 = -_1578.SunLight.direction;
        bvec3 _3950 = bvec3(_1568.Globals.hasSun != 0u);
        vec3 _3959 = _1578.SunLight.color * _1578.SunLight.intensity;
        bvec3 _3960 = bvec3(_1568.Globals.hasSun != 0u);
        float _3971 = clamp(i_sssS.w, 0.0, 1.0);
        float _3990 = clamp(min(clamp((dot(_8428, vec3(_3950.x ? _3949.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _3950.y ? _3949.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _3950.z ? _3949.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _3971) / (1.0 + _3971), 0.0, 1.0), clamp(dot(_3930, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_8430 * vec3(_3960.x ? _3959.x : vec3(1.0).x, _3960.y ? _3959.y : vec3(1.0).y, _3960.z ? _3959.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_3971 * 0.1500000059604644775390625)), 0.0, 1.0);
        vec3 _4002 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_3990 * 2.0));
        vec3 _4013 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_3990 - 0.5) * 2.0));
        bvec3 _4014 = bvec3(_3990 < 0.5);
        vec3 _4015 = vec3(_4014.x ? _4002.x : _4013.x, _4014.y ? _4002.y : _4013.y, _4014.z ? _4002.z : _4013.z);
        _8622 = mix(_3930, _3930 * (_4015 / vec3(max(dot(_4015, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(clamp(i_sssN.w, 0.0, 1.0) * (1.0 - i_material.x)));
    }
    else
    {
        _8622 = _3930;
    }
    vec3 _4039 = _8622 + i_emissive;
    vec3 _8631;
    if (_3636 == 1)
    {
        _8631 = _8430 + i_emissive;
    }
    else
    {
        vec3 _8632;
        if (_3636 == 2)
        {
            vec3 _4056 = -_1578.SunLight.direction;
            bvec3 _4057 = bvec3(_1568.Globals.hasSun != 0u);
            vec3 _4058 = vec3(_4057.x ? _4056.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4057.y ? _4056.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4057.z ? _4056.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _4066 = _1578.SunLight.color * _1578.SunLight.intensity;
            bvec3 _4067 = bvec3(_1568.Globals.hasSun != 0u);
            float _7740 = clamp(dot(_8428, normalize(_3794 + _4058)), 0.0, 1.0);
            float _7758 = ((_7740 * _7740) * (-0.999997437000274658203125)) + 1.0;
            _8632 = _4039 + ((vec3(_4067.x ? _4066.x : vec3(1.0).x, _4067.y ? _4066.y : vec3(1.0).y, _4067.z ? _4066.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _7758) * _7758, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_8428, _3794), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_8428, _4058), 0.0, 1.0));
        }
        else
        {
            vec3 _8633;
            if (_3636 == 3)
            {
                vec3 _7779 = reflect(-_3794, _8428);
                vec3 _7810 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7779.y, 0.0, 1.0), 0.64999997615814208984375)));
                vec3 _7819 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7779.y * (-2.5), 0.0, 1.0)));
                bvec3 _7820 = bvec3(_7779.y >= 0.0);
                vec3 _7828 = mix(vec3(0.07999999821186065673828125), _8430, vec3(0.85000002384185791015625));
                _8633 = (_4039 * 0.3499999940395355224609375) + ((vec3(_7820.x ? _7810.x : _7819.x, _7820.y ? _7810.y : _7819.y, _7820.z ? _7810.z : _7819.z) * (_7828 + ((vec3(1.0) - _7828) * pow(clamp(1.0 - clamp(dot(_8428, _3794), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_3801 * 0.75)));
            }
            else
            {
                vec3 _8634;
                if (_3636 == 4)
                {
                    _8634 = (_8430 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_8428, _3794), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                }
                else
                {
                    vec3 _8635;
                    if (_3636 == 5)
                    {
                        vec3 _4111 = -_1578.SunLight.direction;
                        bvec3 _4112 = bvec3(_1568.Globals.hasSun != 0u);
                        vec3 _4113 = vec3(_4112.x ? _4111.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4112.y ? _4111.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4112.z ? _4111.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                        vec3 _4121 = _1578.SunLight.color * _1578.SunLight.intensity;
                        bvec3 _4122 = bvec3(_1568.Globals.hasSun != 0u);
                        vec3 _4123 = vec3(_4122.x ? _4121.x : vec3(1.0).x, _4122.y ? _4121.y : vec3(1.0).y, _4122.z ? _4121.z : vec3(1.0).z);
                        float _7882 = dot(_8428, _4113);
                        _8635 = ((((_8430 * _4123) * ((_7882 > 0.550000011920928955078125) ? 1.0 : ((_7882 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_4123 * ((step(0.959999978542327880859375, clamp(dot(_8428, normalize(_3794 + _4113)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_8428, _3794), 0.0, 1.0)) * 0.25)))) * _3821) + i_emissive;
                    }
                    else
                    {
                        vec3 _8636;
                        if (_3636 == 6)
                        {
                            vec3 _7931 = _8430 * 2.2000000476837158203125;
                            bvec3 _7932 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                            _8636 = vec3(_7932.x ? i_emissive.x : _7931.x, _7932.y ? i_emissive.y : _7931.y, _7932.z ? i_emissive.z : _7931.z);
                        }
                        else
                        {
                            _8636 = _4039;
                        }
                        _8635 = _8636;
                    }
                    _8634 = _8635;
                }
                _8633 = _8634;
            }
            _8632 = _8633;
        }
        _8631 = _8632;
    }
    vec3 _8645;
    if (_3641 > 0.0040000001899898052215576171875)
    {
        vec3 _4160 = -_1578.SunLight.direction;
        bvec3 _4161 = bvec3(_1568.Globals.hasSun != 0u);
        vec3 _4162 = vec3(_4161.x ? _4160.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _4161.y ? _4160.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _4161.z ? _4160.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
        vec3 _4170 = _1578.SunLight.color * _1578.SunLight.intensity;
        bvec3 _4171 = bvec3(_1568.Globals.hasSun != 0u);
        float _7953 = clamp(dot(_8428, normalize(_3794 + _4162)), 0.0, 1.0);
        float _7971 = ((_7953 * _7953) * (-0.999997437000274658203125)) + 1.0;
        vec3 _7992 = reflect(-_3794, _8428);
        vec3 _8023 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7992.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _8032 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7992.y * (-2.5), 0.0, 1.0)));
        bvec3 _8033 = bvec3(_7992.y >= 0.0);
        _8645 = _8631 + ((((vec3(_4171.x ? _4170.x : vec3(1.0).x, _4171.y ? _4170.y : vec3(1.0).y, _4171.z ? _4170.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _7971) * _7971, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_8428, _3794), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_8428, _4162), 0.0, 1.0)) + ((((vec3(_8033.x ? _8023.x : _8032.x, _8033.y ? _8023.y : _8032.y, _8033.z ? _8023.z : _8032.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_8428, _3794), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _3826, 5.0)))) * 0.550000011920928955078125)) * _3641);
    }
    else
    {
        _8645 = _8631;
    }
    vec3 _8647;
    float _8654;
    if (_3646 > 0.0040000001899898052215576171875)
    {
        float _4206 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _3826, 5.0));
        vec3 _8063 = reflect(-_3794, _8428);
        vec3 _8094 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_8063.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _8103 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_8063.y * (-2.5), 0.0, 1.0)));
        bvec3 _8104 = bvec3(_8063.y >= 0.0);
        vec3 _8112 = mix(vec3(0.07999999821186065673828125), mix(_8430, vec3(1.0), vec3(_4206)), vec3(0.85000002384185791015625));
        _8654 = mix(i_baseColor.w, clamp((_4206 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _3646);
        _8647 = mix(_8645, (((vec3(_8104.x ? _8094.x : _8103.x, _8104.y ? _8094.y : _8103.y, _8104.z ? _8094.z : _8103.z) * (_8112 + ((vec3(1.0) - _8112) * pow(clamp(1.0 - clamp(dot(_8428, _3794), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_3801 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_8645 * 0.3499999940395355224609375), vec3(_3646));
    }
    else
    {
        _8654 = i_baseColor.w;
        _8647 = _8645;
    }
    vec3 _8649;
    if (i_fogParams.z > 0.0)
    {
        _8649 = mix(_8647, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
    }
    else
    {
        _8649 = _8647;
    }
    vec3 _8651;
    if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
    {
        vec3 _8650;
        if (_1568.Globals.hasSun != 0u)
        {
            _8650 = mix(i_aerialColor.xyz, _1578.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_3794, -_1578.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
        }
        else
        {
            _8650 = i_aerialColor.xyz;
        }
        _8651 = mix(_8649, _8650, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
    }
    else
    {
        _8651 = _8649;
    }
    _entryPointOutput = vec4(clamp((_8651 * ((_8651 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_8651 * ((_8651 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0)), _8654);
}

