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
} _775;

layout(binding = 7, std140) uniform PointShadowCB
{
    uint pointShadowCount;
    uint _pointShadowPad0;
    uint _pointShadowPad1;
    uint _pointShadowPad2;
    layout(row_major) PointShadowLight PointShadows[4];
} _1286;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1605;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1615;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1668;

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
} _1885;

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
    vec4 _13279;
    do
    {
        vec2 _4730 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4733 = dFdx(i_worldPos);
        vec3 _4736 = dFdy(i_worldPos);
        vec2 _4738 = dFdx(_4730);
        vec2 _4472 = _4738;
        vec2 _4740 = dFdy(_4730);
        vec2 _4473 = _4740;
        uint _4747 = uint(max(i_texInfo.z, 0.0));
        int _4754 = int((_4747 >> 1u) & 15u);
        float _4759 = float((_4747 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4764 = float((_4747 >> 12u) & 127u) * 0.0078740157186985015869140625;
        float _12665;
        vec3 _12668;
        if ((_4747 & 1u) != 0u)
        {
            vec4 _4786 = textureGrad(AlbedoMap, _4730, _4738, _4740);
            vec4 _4485 = _4786;
            _12668 = i_baseColor.xyz * _4786.xyz;
            _12665 = _4485.w;
        }
        else
        {
            _12668 = i_baseColor.xyz;
            _12665 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12665) < i_normalInfo.y))
        {
            discard;
        }
        uint _4816 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4819 = float(_4816 & 1u);
        uint _4822 = (_4816 >> 1u) & 63u;
        vec3 _4825 = normalize(i_normal);
        vec3 _12666;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _4836 = textureGrad(NormalMap, _4730, _4738, _4740);
            vec4 _4492 = _4836;
            vec2 _4841 = (_4836.xy * 2.0) - vec2(1.0);
            vec2 _4493 = _4841;
            vec3 _4495 = vec3(_4493.x, -_4493.y, (_4492.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4841, _4841))) : ((_4492.z * 2.0) - 1.0));
            vec3 _4865 = cross(_4736, _4825);
            vec3 _4868 = cross(_4825, _4733);
            vec3 _4877 = (_4865 * _4472.x) + (_4868 * _4473.x);
            vec3 _4886 = (_4865 * _4472.y) + (_4868 * _4473.y);
            float _4895 = inversesqrt(max(max(dot(_4877, _4877), dot(_4886, _4886)), 9.9999999600419720025001879548654e-13));
            _12666 = normalize(mix(_4825, normalize(((_4877 * (_4495.x * _4895)) + (_4886 * (_4495.y * _4895))) + (_4825 * _4495.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12666 = _4825;
        }
        vec3 _4927 = normalize(i_toCam);
        vec3 _4934 = dFdx(_12666);
        vec3 _4936 = dFdy(_12666);
        float _4956 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4934, _4934) + dot(_4936, _4936))), 0.0, 1.0)), 0.04500000178813934326171875);
        uvec2 _5882 = uvec2(textureSize(AoMap, 0));
        vec4 _5920 = texelFetch(AoMap, ivec3(min(ivec2(gl_FragCoord.xy), (ivec2(int(_5882.x), int(_5882.y)) - ivec2(1))), 0).xy, 0);
        float _5921 = _5920.x;
        float _4967 = max(dot(_12666, _4927), 9.9999997473787516355514526367188e-05);
        vec3 _4971 = mix(vec3(0.039999999105930328369140625), _12668, vec3(i_material.x));
        vec2 _5938 = (clamp(vec2(clamp(_4967, 0.0, 1.0), clamp(_4956, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _5940 = ivec2(_5938);
        ivec2 _5924 = _5940;
        ivec2 _5944 = min((_5940 + ivec2(1)), ivec2(31));
        ivec2 _5925 = _5944;
        vec2 _5926 = _5938 - vec2(_5940);
        vec2 _4510 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_5940, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5925.x, _5924.y, 0).xy, 0).xy), vec2(_5926.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_5924.x, _5925.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5944, 0).xy, 0).xy), vec2(_5926.x)), vec2(_5926.y));
        vec3 _4983 = (_4971 * _4510.x) + vec3(_4510.y);
        float _4991 = 1.0 - clamp(_4510.x + _4510.y, 0.0, 1.0);
        vec3 _4998 = _4971 + ((vec3(1.0) - _4971) * vec3(0.0476190485060214996337890625));
        vec3 _5013 = _4983 + (((_4983 * _4998) * _4991) / max(vec3(1.0) - (_4998 * _4991), vec3(9.9999997473787516355514526367188e-05)));
        float _6031 = _4956 * _4956;
        float _6034 = clamp(1.0 - _6031, 0.0, 1.0);
        vec4 _5055 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4522 = _5055;
        vec3 _4524 = _12666;
        vec3 _6125 = (((((((_1885.Ibl.sh[0].xyz + (_1885.Ibl.sh[1].xyz * _4524.y)) + (_1885.Ibl.sh[2].xyz * _4524.z)) + (_1885.Ibl.sh[3].xyz * _4524.x)) + (_1885.Ibl.sh[4].xyz * (_4524.x * _4524.y))) + (_1885.Ibl.sh[5].xyz * (_4524.y * _4524.z))) + (_1885.Ibl.sh[6].xyz * (((3.0 * _4524.z) * _4524.z) - 1.0))) + (_1885.Ibl.sh[7].xyz * (_4524.x * _4524.z))) + (_1885.Ibl.sh[8].xyz * ((_4524.x * _4524.x) - (_4524.y * _4524.y)));
        vec3 _4526 = normalize(mix(_12666, (_12666 * (2.0 * dot(_12666, _4927))) - _4927, vec3(_6034 * (sqrt(_6034) + _6031))));
        vec3 _6212 = (((((((_1885.Ibl.sh[0].xyz + (_1885.Ibl.sh[1].xyz * _4526.y)) + (_1885.Ibl.sh[2].xyz * _4526.z)) + (_1885.Ibl.sh[3].xyz * _4526.x)) + (_1885.Ibl.sh[4].xyz * (_4526.x * _4526.y))) + (_1885.Ibl.sh[5].xyz * (_4526.y * _4526.z))) + (_1885.Ibl.sh[6].xyz * (((3.0 * _4526.z) * _4526.z) - 1.0))) + (_1885.Ibl.sh[7].xyz * (_4526.x * _4526.z))) + (_1885.Ibl.sh[8].xyz * ((_4526.x * _4526.x) - (_4526.y * _4526.y)));
        vec3 _12777;
        if (_1605.Globals.hasSun != 0u)
        {
            vec3 _12669;
            do
            {
                float _6504 = clamp(dot(_12666, -_1615.SunLight.direction), 0.0, 1.0);
                if (_6504 <= 0.0)
                {
                    _12669 = vec3(0.0);
                    break;
                }
                vec3 _6513 = normalize(_4927 - _1615.SunLight.direction);
                float _6519 = max(dot(_12666, _4927), 9.9999997473787516355514526367188e-05);
                float _6524 = clamp(dot(_12666, _6513), 0.0, 1.0);
                vec3 _6535 = mix(vec3(0.039999999105930328369140625), _12668, vec3(i_material.x));
                float _6579 = clamp(1.0 - clamp(dot(_4927, _6513), 0.0, 1.0), 0.0, 1.0);
                float _6582 = _6579 * _6579;
                vec3 _6593 = _6535 + ((vec3(1.0) - _6535) * ((_6582 * _6582) * _6579));
                float _6601 = max(_4956, 0.04500000178813934326171875);
                float _6604 = _6601 * _6601;
                float _6607 = _6604 * _6604;
                float _6615 = max(((_6524 * _6524) * (_6607 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6629 = max(_4956, 0.04500000178813934326171875);
                float _6636 = ((_6629 * _6629) * _6629) * _6629;
                _12669 = ((((((vec3(1.0) - _6593) * (1.0 - i_material.x)) * _12668) * vec3(0.3183098733425140380859375)) + (_6593 * ((_6607 / ((3.1415927410125732421875 * _6615) * _6615)) * (0.5 / max((_6504 * sqrt(((_6519 * _6519) * (1.0 - _6636)) + _6636)) + (_6519 * sqrt(((_6504 * _6504) * (1.0 - _6636)) + _6636)), 9.9999997473787516355514526367188e-06))))) * (_1615.SunLight.color * _1615.SunLight.intensity)) * _6504;
                break;
            } while(false);
            vec3 _12748;
            if ((_4819 > 0.5) && any(greaterThan(_12669, vec3(0.0))))
            {
                float _12723;
                do
                {
                    if (i_sunFromRt > 0.5)
                    {
                        _12723 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12722;
                    do
                    {
                        uint _12670;
                        _12670 = 0u;
                        uint _6727;
                        for (; (_12670 < _775.Csm.cascadeCount) && (i_viewDepth > _775.Csm.cascades[_12670].splitFar); _12670 = _6727)
                        {
                            _6727 = _12670 + uint(1);
                        }
                        if (_12670 >= _775.Csm.cascadeCount)
                        {
                            _12722 = 1.0;
                            break;
                        }
                        float _12690;
                        do
                        {
                            vec4 _6861 = vec4(i_worldPos + (_12666 * (_775.Csm.normalBias * _775.Csm.cascades[_12670].texelWorldSize)), 1.0) * _775.Csm.cascades[_12670].viewProj;
                            vec3 _6802 = _6861.xyz;
                            if (any(greaterThan(abs(_6861.xy), vec2(1.0))) || (_6802.z > 1.0))
                            {
                                _12690 = 1.0;
                                break;
                            }
                            float _6881 = _6802.z - (_775.Csm.depthBias / _775.Csm.cascades[_12670].depthRange);
                            vec2 _6894 = vec2((_6802.x * 0.5) + 0.5, 0.5 - (_6802.y * 0.5)) * _775.Csm.shadowMapSize;
                            int _6897 = int(_775.Csm.shadowMapSize) - 1;
                            vec2 _6900 = _6894 - vec2(0.5);
                            float _12681;
                            if (_775.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6908 = floor(_6894);
                                vec2 _6810 = _6900 - _6908;
                                float _6811[3] = float[]((0.5 * (0.5 - _6810.x)) * (0.5 - _6810.x), 0.75 - (_6810.x * _6810.x), (0.5 * (0.5 + _6810.x)) * (0.5 + _6810.x));
                                float _6812[3] = float[]((0.5 * (0.5 - _6810.y)) * (0.5 - _6810.y), 0.75 - (_6810.y * _6810.y), (0.5 * (0.5 + _6810.y)) * (0.5 + _6810.y));
                                ivec2 _6978 = clamp(ivec2(_6908) + ivec2(-1), ivec2(0), ivec2(_6897));
                                float _12686;
                                do
                                {
                                    if (_12670 == 0u)
                                    {
                                        _12686 = texelFetch(CsmMap0, ivec3(_6978, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 1u)
                                    {
                                        _12686 = texelFetch(CsmMap1, ivec3(_6978, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 2u)
                                    {
                                        _12686 = texelFetch(CsmMap2, ivec3(_6978, 0).xy, 0).x;
                                        break;
                                    }
                                    _12686 = texelFetch(CsmMap3, ivec3(_6978, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18914 = clamp(ivec2(_6908) + ivec2(0, -1), ivec2(0), ivec2(_6897));
                                float _18975;
                                do
                                {
                                    if (_12670 == 0u)
                                    {
                                        _18975 = texelFetch(CsmMap0, ivec3(_18914, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 1u)
                                    {
                                        _18975 = texelFetch(CsmMap1, ivec3(_18914, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 2u)
                                    {
                                        _18975 = texelFetch(CsmMap2, ivec3(_18914, 0).xy, 0).x;
                                        break;
                                    }
                                    _18975 = texelFetch(CsmMap3, ivec3(_18914, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18994 = clamp(ivec2(_6908) + ivec2(1, -1), ivec2(0), ivec2(_6897));
                                float _19055;
                                do
                                {
                                    if (_12670 == 0u)
                                    {
                                        _19055 = texelFetch(CsmMap0, ivec3(_18994, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 1u)
                                    {
                                        _19055 = texelFetch(CsmMap1, ivec3(_18994, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 2u)
                                    {
                                        _19055 = texelFetch(CsmMap2, ivec3(_18994, 0).xy, 0).x;
                                        break;
                                    }
                                    _19055 = texelFetch(CsmMap3, ivec3(_18994, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19078 = clamp(ivec2(_6908) + ivec2(-1, 0), ivec2(0), ivec2(_6897));
                                float _19139;
                                do
                                {
                                    if (_12670 == 0u)
                                    {
                                        _19139 = texelFetch(CsmMap0, ivec3(_19078, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 1u)
                                    {
                                        _19139 = texelFetch(CsmMap1, ivec3(_19078, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 2u)
                                    {
                                        _19139 = texelFetch(CsmMap2, ivec3(_19078, 0).xy, 0).x;
                                        break;
                                    }
                                    _19139 = texelFetch(CsmMap3, ivec3(_19078, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19156 = clamp(ivec2(_6908), ivec2(0), ivec2(_6897));
                                float _19217;
                                do
                                {
                                    if (_12670 == 0u)
                                    {
                                        _19217 = texelFetch(CsmMap0, ivec3(_19156, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 1u)
                                    {
                                        _19217 = texelFetch(CsmMap1, ivec3(_19156, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 2u)
                                    {
                                        _19217 = texelFetch(CsmMap2, ivec3(_19156, 0).xy, 0).x;
                                        break;
                                    }
                                    _19217 = texelFetch(CsmMap3, ivec3(_19156, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19234 = clamp(ivec2(_6908) + ivec2(1, 0), ivec2(0), ivec2(_6897));
                                float _19295;
                                do
                                {
                                    if (_12670 == 0u)
                                    {
                                        _19295 = texelFetch(CsmMap0, ivec3(_19234, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 1u)
                                    {
                                        _19295 = texelFetch(CsmMap1, ivec3(_19234, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 2u)
                                    {
                                        _19295 = texelFetch(CsmMap2, ivec3(_19234, 0).xy, 0).x;
                                        break;
                                    }
                                    _19295 = texelFetch(CsmMap3, ivec3(_19234, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19321 = clamp(ivec2(_6908) + ivec2(-1, 1), ivec2(0), ivec2(_6897));
                                float _19382;
                                do
                                {
                                    if (_12670 == 0u)
                                    {
                                        _19382 = texelFetch(CsmMap0, ivec3(_19321, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 1u)
                                    {
                                        _19382 = texelFetch(CsmMap1, ivec3(_19321, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 2u)
                                    {
                                        _19382 = texelFetch(CsmMap2, ivec3(_19321, 0).xy, 0).x;
                                        break;
                                    }
                                    _19382 = texelFetch(CsmMap3, ivec3(_19321, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19399 = clamp(ivec2(_6908) + ivec2(0, 1), ivec2(0), ivec2(_6897));
                                float _19460;
                                do
                                {
                                    if (_12670 == 0u)
                                    {
                                        _19460 = texelFetch(CsmMap0, ivec3(_19399, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 1u)
                                    {
                                        _19460 = texelFetch(CsmMap1, ivec3(_19399, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 2u)
                                    {
                                        _19460 = texelFetch(CsmMap2, ivec3(_19399, 0).xy, 0).x;
                                        break;
                                    }
                                    _19460 = texelFetch(CsmMap3, ivec3(_19399, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19477 = clamp(ivec2(_6908) + ivec2(1), ivec2(0), ivec2(_6897));
                                float _19538;
                                do
                                {
                                    if (_12670 == 0u)
                                    {
                                        _19538 = texelFetch(CsmMap0, ivec3(_19477, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 1u)
                                    {
                                        _19538 = texelFetch(CsmMap1, ivec3(_19477, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12670 == 2u)
                                    {
                                        _19538 = texelFetch(CsmMap2, ivec3(_19477, 0).xy, 0).x;
                                        break;
                                    }
                                    _19538 = texelFetch(CsmMap3, ivec3(_19477, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19542 = (((((((((_6811[0] * _6812[0]) * float(_6881 <= _12686)) + ((_6811[1] * _6812[0]) * float(_6881 <= _18975))) + ((_6811[2] * _6812[0]) * float(_6881 <= _19055))) + ((_6811[0] * _6812[1]) * float(_6881 <= _19139))) + ((_6811[1] * _6812[1]) * float(_6881 <= _19217))) + ((_6811[2] * _6812[1]) * float(_6881 <= _19295))) + ((_6811[0] * _6812[2]) * float(_6881 <= _19382))) + ((_6811[1] * _6812[2]) * float(_6881 <= _19460))) + ((_6811[2] * _6812[2]) * float(_6881 <= _19538));
                                _12681 = _19542;
                            }
                            else
                            {
                                float _12683;
                                if (_775.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7009 = floor(_6900);
                                    vec2 _6819 = _6900 - _7009;
                                    ivec2 _7031 = clamp(ivec2(_7009), ivec2(0), ivec2(_6897));
                                    float _12675;
                                    do
                                    {
                                        if (_12670 == 0u)
                                        {
                                            _12675 = texelFetch(CsmMap0, ivec3(_7031, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 1u)
                                        {
                                            _12675 = texelFetch(CsmMap1, ivec3(_7031, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 2u)
                                        {
                                            _12675 = texelFetch(CsmMap2, ivec3(_7031, 0).xy, 0).x;
                                            break;
                                        }
                                        _12675 = texelFetch(CsmMap3, ivec3(_7031, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19558 = clamp(ivec2(_7009) + ivec2(1, 0), ivec2(0), ivec2(_6897));
                                    float _19629;
                                    do
                                    {
                                        if (_12670 == 0u)
                                        {
                                            _19629 = texelFetch(CsmMap0, ivec3(_19558, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 1u)
                                        {
                                            _19629 = texelFetch(CsmMap1, ivec3(_19558, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 2u)
                                        {
                                            _19629 = texelFetch(CsmMap2, ivec3(_19558, 0).xy, 0).x;
                                            break;
                                        }
                                        _19629 = texelFetch(CsmMap3, ivec3(_19558, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19650 = clamp(ivec2(_7009) + ivec2(0, 1), ivec2(0), ivec2(_6897));
                                    float _19721;
                                    do
                                    {
                                        if (_12670 == 0u)
                                        {
                                            _19721 = texelFetch(CsmMap0, ivec3(_19650, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 1u)
                                        {
                                            _19721 = texelFetch(CsmMap1, ivec3(_19650, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 2u)
                                        {
                                            _19721 = texelFetch(CsmMap2, ivec3(_19650, 0).xy, 0).x;
                                            break;
                                        }
                                        _19721 = texelFetch(CsmMap3, ivec3(_19650, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19736 = clamp(ivec2(_7009) + ivec2(1), ivec2(0), ivec2(_6897));
                                    float _19807;
                                    do
                                    {
                                        if (_12670 == 0u)
                                        {
                                            _19807 = texelFetch(CsmMap0, ivec3(_19736, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 1u)
                                        {
                                            _19807 = texelFetch(CsmMap1, ivec3(_19736, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 2u)
                                        {
                                            _19807 = texelFetch(CsmMap2, ivec3(_19736, 0).xy, 0).x;
                                            break;
                                        }
                                        _19807 = texelFetch(CsmMap3, ivec3(_19736, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12683 = (((((1.0 - _6819.x) * (1.0 - _6819.y)) * float(_6881 <= _12675)) + ((_6819.x * (1.0 - _6819.y)) * float(_6881 <= _19629))) + (((1.0 - _6819.x) * _6819.y) * float(_6881 <= _19721))) + ((_6819.x * _6819.y) * float(_6881 <= _19807));
                                }
                                else
                                {
                                    ivec2 _7073 = clamp(ivec2(floor(_6894)), ivec2(0), ivec2(_6897));
                                    float _12671;
                                    do
                                    {
                                        if (_12670 == 0u)
                                        {
                                            _12671 = texelFetch(CsmMap0, ivec3(_7073, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 1u)
                                        {
                                            _12671 = texelFetch(CsmMap1, ivec3(_7073, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12670 == 2u)
                                        {
                                            _12671 = texelFetch(CsmMap2, ivec3(_7073, 0).xy, 0).x;
                                            break;
                                        }
                                        _12671 = texelFetch(CsmMap3, ivec3(_7073, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12683 = float(_6881 <= _12671);
                                }
                                _12681 = _12683;
                            }
                            _12690 = _12681;
                            break;
                        } while(false);
                        float _6760 = _775.Csm.blendFraction * (_775.Csm.cascades[_12670].splitFar - _775.Csm.cascades[_12670].splitNear);
                        float _12721;
                        if ((((_12670 + 1u) < _775.Csm.cascadeCount) && (_6760 > 0.0)) && (i_viewDepth > (_775.Csm.cascades[_12670].splitFar - _6760)))
                        {
                            uint _6788 = _12670 + 1u;
                            float _12720;
                            do
                            {
                                vec4 _7361 = vec4(i_worldPos + (_12666 * (_775.Csm.normalBias * _775.Csm.cascades[_6788].texelWorldSize)), 1.0) * _775.Csm.cascades[_6788].viewProj;
                                vec3 _7302 = _7361.xyz;
                                if (any(greaterThan(abs(_7361.xy), vec2(1.0))) || (_7302.z > 1.0))
                                {
                                    _12720 = 1.0;
                                    break;
                                }
                                float _7381 = _7302.z - (_775.Csm.depthBias / _775.Csm.cascades[_6788].depthRange);
                                vec2 _7394 = vec2((_7302.x * 0.5) + 0.5, 0.5 - (_7302.y * 0.5)) * _775.Csm.shadowMapSize;
                                int _7397 = int(_775.Csm.shadowMapSize) - 1;
                                vec2 _7400 = _7394 - vec2(0.5);
                                float _12711;
                                if (_775.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7408 = floor(_7394);
                                    vec2 _7310 = _7400 - _7408;
                                    float _7311[3] = float[]((0.5 * (0.5 - _7310.x)) * (0.5 - _7310.x), 0.75 - (_7310.x * _7310.x), (0.5 * (0.5 + _7310.x)) * (0.5 + _7310.x));
                                    float _7312[3] = float[]((0.5 * (0.5 - _7310.y)) * (0.5 - _7310.y), 0.75 - (_7310.y * _7310.y), (0.5 * (0.5 + _7310.y)) * (0.5 + _7310.y));
                                    ivec2 _7478 = clamp(ivec2(_7408) + ivec2(-1), ivec2(0), ivec2(_7397));
                                    float _12716;
                                    do
                                    {
                                        if (_6788 == 0u)
                                        {
                                            _12716 = texelFetch(CsmMap0, ivec3(_7478, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 1u)
                                        {
                                            _12716 = texelFetch(CsmMap1, ivec3(_7478, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 2u)
                                        {
                                            _12716 = texelFetch(CsmMap2, ivec3(_7478, 0).xy, 0).x;
                                            break;
                                        }
                                        _12716 = texelFetch(CsmMap3, ivec3(_7478, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _17999 = clamp(ivec2(_7408) + ivec2(0, -1), ivec2(0), ivec2(_7397));
                                    float _18060;
                                    do
                                    {
                                        if (_6788 == 0u)
                                        {
                                            _18060 = texelFetch(CsmMap0, ivec3(_17999, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 1u)
                                        {
                                            _18060 = texelFetch(CsmMap1, ivec3(_17999, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 2u)
                                        {
                                            _18060 = texelFetch(CsmMap2, ivec3(_17999, 0).xy, 0).x;
                                            break;
                                        }
                                        _18060 = texelFetch(CsmMap3, ivec3(_17999, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18079 = clamp(ivec2(_7408) + ivec2(1, -1), ivec2(0), ivec2(_7397));
                                    float _18140;
                                    do
                                    {
                                        if (_6788 == 0u)
                                        {
                                            _18140 = texelFetch(CsmMap0, ivec3(_18079, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 1u)
                                        {
                                            _18140 = texelFetch(CsmMap1, ivec3(_18079, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 2u)
                                        {
                                            _18140 = texelFetch(CsmMap2, ivec3(_18079, 0).xy, 0).x;
                                            break;
                                        }
                                        _18140 = texelFetch(CsmMap3, ivec3(_18079, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18163 = clamp(ivec2(_7408) + ivec2(-1, 0), ivec2(0), ivec2(_7397));
                                    float _18224;
                                    do
                                    {
                                        if (_6788 == 0u)
                                        {
                                            _18224 = texelFetch(CsmMap0, ivec3(_18163, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 1u)
                                        {
                                            _18224 = texelFetch(CsmMap1, ivec3(_18163, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 2u)
                                        {
                                            _18224 = texelFetch(CsmMap2, ivec3(_18163, 0).xy, 0).x;
                                            break;
                                        }
                                        _18224 = texelFetch(CsmMap3, ivec3(_18163, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18241 = clamp(ivec2(_7408), ivec2(0), ivec2(_7397));
                                    float _18302;
                                    do
                                    {
                                        if (_6788 == 0u)
                                        {
                                            _18302 = texelFetch(CsmMap0, ivec3(_18241, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 1u)
                                        {
                                            _18302 = texelFetch(CsmMap1, ivec3(_18241, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 2u)
                                        {
                                            _18302 = texelFetch(CsmMap2, ivec3(_18241, 0).xy, 0).x;
                                            break;
                                        }
                                        _18302 = texelFetch(CsmMap3, ivec3(_18241, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18319 = clamp(ivec2(_7408) + ivec2(1, 0), ivec2(0), ivec2(_7397));
                                    float _18380;
                                    do
                                    {
                                        if (_6788 == 0u)
                                        {
                                            _18380 = texelFetch(CsmMap0, ivec3(_18319, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 1u)
                                        {
                                            _18380 = texelFetch(CsmMap1, ivec3(_18319, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 2u)
                                        {
                                            _18380 = texelFetch(CsmMap2, ivec3(_18319, 0).xy, 0).x;
                                            break;
                                        }
                                        _18380 = texelFetch(CsmMap3, ivec3(_18319, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18406 = clamp(ivec2(_7408) + ivec2(-1, 1), ivec2(0), ivec2(_7397));
                                    float _18467;
                                    do
                                    {
                                        if (_6788 == 0u)
                                        {
                                            _18467 = texelFetch(CsmMap0, ivec3(_18406, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 1u)
                                        {
                                            _18467 = texelFetch(CsmMap1, ivec3(_18406, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 2u)
                                        {
                                            _18467 = texelFetch(CsmMap2, ivec3(_18406, 0).xy, 0).x;
                                            break;
                                        }
                                        _18467 = texelFetch(CsmMap3, ivec3(_18406, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18484 = clamp(ivec2(_7408) + ivec2(0, 1), ivec2(0), ivec2(_7397));
                                    float _18545;
                                    do
                                    {
                                        if (_6788 == 0u)
                                        {
                                            _18545 = texelFetch(CsmMap0, ivec3(_18484, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 1u)
                                        {
                                            _18545 = texelFetch(CsmMap1, ivec3(_18484, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 2u)
                                        {
                                            _18545 = texelFetch(CsmMap2, ivec3(_18484, 0).xy, 0).x;
                                            break;
                                        }
                                        _18545 = texelFetch(CsmMap3, ivec3(_18484, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18562 = clamp(ivec2(_7408) + ivec2(1), ivec2(0), ivec2(_7397));
                                    float _18623;
                                    do
                                    {
                                        if (_6788 == 0u)
                                        {
                                            _18623 = texelFetch(CsmMap0, ivec3(_18562, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 1u)
                                        {
                                            _18623 = texelFetch(CsmMap1, ivec3(_18562, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6788 == 2u)
                                        {
                                            _18623 = texelFetch(CsmMap2, ivec3(_18562, 0).xy, 0).x;
                                            break;
                                        }
                                        _18623 = texelFetch(CsmMap3, ivec3(_18562, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18627 = (((((((((_7311[0] * _7312[0]) * float(_7381 <= _12716)) + ((_7311[1] * _7312[0]) * float(_7381 <= _18060))) + ((_7311[2] * _7312[0]) * float(_7381 <= _18140))) + ((_7311[0] * _7312[1]) * float(_7381 <= _18224))) + ((_7311[1] * _7312[1]) * float(_7381 <= _18302))) + ((_7311[2] * _7312[1]) * float(_7381 <= _18380))) + ((_7311[0] * _7312[2]) * float(_7381 <= _18467))) + ((_7311[1] * _7312[2]) * float(_7381 <= _18545))) + ((_7311[2] * _7312[2]) * float(_7381 <= _18623));
                                    _12711 = _18627;
                                }
                                else
                                {
                                    float _12713;
                                    if (_775.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7509 = floor(_7400);
                                        vec2 _7319 = _7400 - _7509;
                                        ivec2 _7531 = clamp(ivec2(_7509), ivec2(0), ivec2(_7397));
                                        float _12705;
                                        do
                                        {
                                            if (_6788 == 0u)
                                            {
                                                _12705 = texelFetch(CsmMap0, ivec3(_7531, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 1u)
                                            {
                                                _12705 = texelFetch(CsmMap1, ivec3(_7531, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 2u)
                                            {
                                                _12705 = texelFetch(CsmMap2, ivec3(_7531, 0).xy, 0).x;
                                                break;
                                            }
                                            _12705 = texelFetch(CsmMap3, ivec3(_7531, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18643 = clamp(ivec2(_7509) + ivec2(1, 0), ivec2(0), ivec2(_7397));
                                        float _18714;
                                        do
                                        {
                                            if (_6788 == 0u)
                                            {
                                                _18714 = texelFetch(CsmMap0, ivec3(_18643, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 1u)
                                            {
                                                _18714 = texelFetch(CsmMap1, ivec3(_18643, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 2u)
                                            {
                                                _18714 = texelFetch(CsmMap2, ivec3(_18643, 0).xy, 0).x;
                                                break;
                                            }
                                            _18714 = texelFetch(CsmMap3, ivec3(_18643, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18735 = clamp(ivec2(_7509) + ivec2(0, 1), ivec2(0), ivec2(_7397));
                                        float _18806;
                                        do
                                        {
                                            if (_6788 == 0u)
                                            {
                                                _18806 = texelFetch(CsmMap0, ivec3(_18735, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 1u)
                                            {
                                                _18806 = texelFetch(CsmMap1, ivec3(_18735, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 2u)
                                            {
                                                _18806 = texelFetch(CsmMap2, ivec3(_18735, 0).xy, 0).x;
                                                break;
                                            }
                                            _18806 = texelFetch(CsmMap3, ivec3(_18735, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18821 = clamp(ivec2(_7509) + ivec2(1), ivec2(0), ivec2(_7397));
                                        float _18892;
                                        do
                                        {
                                            if (_6788 == 0u)
                                            {
                                                _18892 = texelFetch(CsmMap0, ivec3(_18821, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 1u)
                                            {
                                                _18892 = texelFetch(CsmMap1, ivec3(_18821, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 2u)
                                            {
                                                _18892 = texelFetch(CsmMap2, ivec3(_18821, 0).xy, 0).x;
                                                break;
                                            }
                                            _18892 = texelFetch(CsmMap3, ivec3(_18821, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12713 = (((((1.0 - _7319.x) * (1.0 - _7319.y)) * float(_7381 <= _12705)) + ((_7319.x * (1.0 - _7319.y)) * float(_7381 <= _18714))) + (((1.0 - _7319.x) * _7319.y) * float(_7381 <= _18806))) + ((_7319.x * _7319.y) * float(_7381 <= _18892));
                                    }
                                    else
                                    {
                                        ivec2 _7573 = clamp(ivec2(floor(_7394)), ivec2(0), ivec2(_7397));
                                        float _12701;
                                        do
                                        {
                                            if (_6788 == 0u)
                                            {
                                                _12701 = texelFetch(CsmMap0, ivec3(_7573, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 1u)
                                            {
                                                _12701 = texelFetch(CsmMap1, ivec3(_7573, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6788 == 2u)
                                            {
                                                _12701 = texelFetch(CsmMap2, ivec3(_7573, 0).xy, 0).x;
                                                break;
                                            }
                                            _12701 = texelFetch(CsmMap3, ivec3(_7573, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12713 = float(_7381 <= _12701);
                                    }
                                    _12711 = _12713;
                                }
                                _12720 = _12711;
                                break;
                            } while(false);
                            _12721 = mix(_12690, _12720, clamp((i_viewDepth - (_775.Csm.cascades[_12670].splitFar - _6760)) / _6760, 0.0, 1.0));
                        }
                        else
                        {
                            _12721 = _12690;
                        }
                        _12722 = _12721;
                        break;
                    } while(false);
                    _12723 = _12722;
                    break;
                } while(false);
                _12748 = _12669 * _12723;
            }
            else
            {
                _12748 = _12669;
            }
            _12777 = _12748;
        }
        else
        {
            _12777 = vec3(0.0);
        }
        uvec3 _7802 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1668.ClusterGridData.tileSizePx)), uvec2(_1668.ClusterGridData.gridX - 1u, _1668.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1668.ClusterGridData.zNear)) * _1668.ClusterGridData.sliceScale) + _1668.ClusterGridData.sliceBias), 0.0, float(_1668.ClusterGridData.gridZ - 1u))));
        uint _7868 = (_7802.x + (_7802.y * _1668.ClusterGridData.gridX)) + ((_7802.z * _1668.ClusterGridData.gridX) * _1668.ClusterGridData.gridY);
        vec3 _12776;
        _12776 = _12777;
        mat4 _12345[6];
        mat4 _12365[6];
        vec3 _13371;
        for (uint _12775 = 0u; _12775 < LightGrid_1._data[_7868].count; _12776 = _13371, _12775++)
        {
            uint _6353 = LightGrid_1._data[_7868].offset + _12775;
            if (LightIndexList_1._data[_6353] < _1668.ClusterGridData.numPointLights)
            {
                vec3 _7883 = PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].position - i_worldPos;
                float _7885 = length(_7883);
                vec3 _7890 = _7883 / vec3(max(_7885, 9.9999997473787516355514526367188e-05));
                float _7912 = _7885 / PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].radius;
                float _7915 = _7912 * _7912;
                float _7920 = clamp(1.0 - (_7915 * _7915), 0.0, 1.0);
                vec3 _13313;
                do
                {
                    float _7955 = clamp(dot(_12666, _7890), 0.0, 1.0);
                    if (_7955 <= 0.0)
                    {
                        _13313 = vec3(0.0);
                        break;
                    }
                    vec3 _7964 = normalize(_4927 + _7890);
                    float _7970 = max(dot(_12666, _4927), 9.9999997473787516355514526367188e-05);
                    float _7975 = clamp(dot(_12666, _7964), 0.0, 1.0);
                    vec3 _7986 = mix(vec3(0.039999999105930328369140625), _12668, vec3(i_material.x));
                    float _8030 = clamp(1.0 - clamp(dot(_4927, _7964), 0.0, 1.0), 0.0, 1.0);
                    float _8033 = _8030 * _8030;
                    vec3 _8044 = _7986 + ((vec3(1.0) - _7986) * ((_8033 * _8033) * _8030));
                    float _8052 = max(_4956, 0.04500000178813934326171875);
                    float _8055 = _8052 * _8052;
                    float _8058 = _8055 * _8055;
                    float _8066 = max(((_7975 * _7975) * (_8058 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8080 = max(_4956, 0.04500000178813934326171875);
                    float _8087 = ((_8080 * _8080) * _8080) * _8080;
                    _13313 = ((((((vec3(1.0) - _8044) * (1.0 - i_material.x)) * _12668) * vec3(0.3183098733425140380859375)) + (_8044 * ((_8058 / ((3.1415927410125732421875 * _8066) * _8066)) * (0.5 / max((_7955 * sqrt(((_7970 * _7970) * (1.0 - _8087)) + _8087)) + (_7970 * sqrt(((_7955 * _7955) * (1.0 - _8087)) + _8087)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].intensity) * ((_7920 * _7920) / max(_7885 * _7885, 9.9999997473787516355514526367188e-05)))) * _7955;
                    break;
                } while(false);
                vec3 _13335;
                if (any(greaterThan(_13313, vec3(0.0))))
                {
                    float _13326;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].flags & 8u) == 0u)
                        {
                            _13326 = 1.0;
                            break;
                        }
                        float _13325;
                        do
                        {
                            if (_4819 < 0.5)
                            {
                                _13325 = 1.0;
                                break;
                            }
                            vec4 _12363 = _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].posType;
                            vec4 _12364 = _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].params;
                            _12365[0] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].vp[0u]);
                            _12365[1] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].vp[1u]);
                            _12365[2] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].vp[2u]);
                            _12365[3] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].vp[3u]);
                            _12365[4] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].vp[4u]);
                            _12365[5] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].vp[5u]);
                            float _8198 = length(i_worldPos - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].posType.xyz);
                            float _8208 = dot(_12666, i_worldPos - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].posType.xyz) / max(_8198, 9.9999997473787516355514526367188e-05);
                            vec3 _8226 = i_worldPos + (_12666 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8198) / _12364.z) * sqrt(clamp(1.0 - (_8208 * _8208), 0.0, 1.0)))));
                            vec3 _8231 = _8226 - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex].posType.xyz;
                            vec3 _8142 = _8231;
                            uint _13314;
                            if (_12363.w < 0.5)
                            {
                                vec3 _8144 = abs(_8231);
                                uint _13315;
                                if ((_8144.x >= _8144.y) && (_8144.x >= _8144.z))
                                {
                                    _13315 = (_8142.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13316;
                                    if (_8144.y >= _8144.z)
                                    {
                                        _13316 = (_8142.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13316 = (_8142.z > 0.0) ? 4u : 5u;
                                    }
                                    _13315 = _13316;
                                }
                                _13314 = _13315;
                            }
                            else
                            {
                                _13314 = 0u;
                            }
                            if (_13314 >= uint(_12364.y))
                            {
                                _13325 = 1.0;
                                break;
                            }
                            vec4 _8145 = vec4(_8226, 1.0) * _12365[_13314];
                            if (_8145.w <= _12364.x)
                            {
                                _13325 = 1.0;
                                break;
                            }
                            float _8300 = _8145.x / _8145.w;
                            float _8305 = _8145.y / _8145.w;
                            if ((_12363.w >= 0.5) && ((abs(_8300) > 1.0) || (abs(_8305) > 1.0)))
                            {
                                _13325 = 1.0;
                                break;
                            }
                            int _8325 = int(_12364.z);
                            int _8337 = clamp(int(roundEven((((clamp(_8300, -1.0, 1.0) * 0.5) + 0.5) * float(_8325)) - 0.5)), 0, _8325 - 1);
                            int _8349 = clamp(int(roundEven(((0.5 - (clamp(_8305, -1.0, 1.0) * 0.5)) * float(_8325)) - 0.5)), 0, _8325 - 1);
                            int _8353 = int(_13314) * _8325;
                            int _8357 = (_8353 + _8325) - 1;
                            float _8362 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8145.w);
                            int _8384 = clamp(_8337 + (-1), 0, _8325 - 1);
                            int _8396 = clamp(clamp(_8349 + (-1), 0, _8325 - 1) + _8353, _8353, _8357);
                            float _13321;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 0u)
                                {
                                    _13321 = texelFetch(PointShadowMap0, ivec3(_8384, _8396, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 1u)
                                {
                                    _13321 = texelFetch(PointShadowMap1, ivec3(_8384, _8396, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 2u)
                                {
                                    _13321 = texelFetch(PointShadowMap2, ivec3(_8384, _8396, 0).xy, 0).x;
                                    break;
                                }
                                _13321 = texelFetch(PointShadowMap3, ivec3(_8384, _8396, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17339 = clamp(_8337, 0, _8325 - 1);
                            int _17344 = clamp(clamp(_8349 + (-1), 0, _8325 - 1) + _8353, _8353, _8357);
                            float _17401;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 0u)
                                {
                                    _17401 = texelFetch(PointShadowMap0, ivec3(_17339, _17344, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 1u)
                                {
                                    _17401 = texelFetch(PointShadowMap1, ivec3(_17339, _17344, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 2u)
                                {
                                    _17401 = texelFetch(PointShadowMap2, ivec3(_17339, _17344, 0).xy, 0).x;
                                    break;
                                }
                                _17401 = texelFetch(PointShadowMap3, ivec3(_17339, _17344, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17420 = clamp(_8337 + 1, 0, _8325 - 1);
                            int _17425 = clamp(clamp(_8349 + (-1), 0, _8325 - 1) + _8353, _8353, _8357);
                            float _17482;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 0u)
                                {
                                    _17482 = texelFetch(PointShadowMap0, ivec3(_17420, _17425, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 1u)
                                {
                                    _17482 = texelFetch(PointShadowMap1, ivec3(_17420, _17425, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 2u)
                                {
                                    _17482 = texelFetch(PointShadowMap2, ivec3(_17420, _17425, 0).xy, 0).x;
                                    break;
                                }
                                _17482 = texelFetch(PointShadowMap3, ivec3(_17420, _17425, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17507 = clamp(_8337 + (-1), 0, _8325 - 1);
                            int _17512 = clamp(clamp(_8349, 0, _8325 - 1) + _8353, _8353, _8357);
                            float _17569;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 0u)
                                {
                                    _17569 = texelFetch(PointShadowMap0, ivec3(_17507, _17512, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 1u)
                                {
                                    _17569 = texelFetch(PointShadowMap1, ivec3(_17507, _17512, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 2u)
                                {
                                    _17569 = texelFetch(PointShadowMap2, ivec3(_17507, _17512, 0).xy, 0).x;
                                    break;
                                }
                                _17569 = texelFetch(PointShadowMap3, ivec3(_17507, _17512, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17586 = clamp(_8337, 0, _8325 - 1);
                            int _17591 = clamp(clamp(_8349, 0, _8325 - 1) + _8353, _8353, _8357);
                            float _17648;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 0u)
                                {
                                    _17648 = texelFetch(PointShadowMap0, ivec3(_17586, _17591, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 1u)
                                {
                                    _17648 = texelFetch(PointShadowMap1, ivec3(_17586, _17591, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 2u)
                                {
                                    _17648 = texelFetch(PointShadowMap2, ivec3(_17586, _17591, 0).xy, 0).x;
                                    break;
                                }
                                _17648 = texelFetch(PointShadowMap3, ivec3(_17586, _17591, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17665 = clamp(_8337 + 1, 0, _8325 - 1);
                            int _17670 = clamp(clamp(_8349, 0, _8325 - 1) + _8353, _8353, _8357);
                            float _17727;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 0u)
                                {
                                    _17727 = texelFetch(PointShadowMap0, ivec3(_17665, _17670, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 1u)
                                {
                                    _17727 = texelFetch(PointShadowMap1, ivec3(_17665, _17670, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 2u)
                                {
                                    _17727 = texelFetch(PointShadowMap2, ivec3(_17665, _17670, 0).xy, 0).x;
                                    break;
                                }
                                _17727 = texelFetch(PointShadowMap3, ivec3(_17665, _17670, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17755 = clamp(_8337 + (-1), 0, _8325 - 1);
                            int _17760 = clamp(clamp(_8349 + 1, 0, _8325 - 1) + _8353, _8353, _8357);
                            float _17817;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 0u)
                                {
                                    _17817 = texelFetch(PointShadowMap0, ivec3(_17755, _17760, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 1u)
                                {
                                    _17817 = texelFetch(PointShadowMap1, ivec3(_17755, _17760, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 2u)
                                {
                                    _17817 = texelFetch(PointShadowMap2, ivec3(_17755, _17760, 0).xy, 0).x;
                                    break;
                                }
                                _17817 = texelFetch(PointShadowMap3, ivec3(_17755, _17760, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17834 = clamp(_8337, 0, _8325 - 1);
                            int _17839 = clamp(clamp(_8349 + 1, 0, _8325 - 1) + _8353, _8353, _8357);
                            float _17896;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 0u)
                                {
                                    _17896 = texelFetch(PointShadowMap0, ivec3(_17834, _17839, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 1u)
                                {
                                    _17896 = texelFetch(PointShadowMap1, ivec3(_17834, _17839, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 2u)
                                {
                                    _17896 = texelFetch(PointShadowMap2, ivec3(_17834, _17839, 0).xy, 0).x;
                                    break;
                                }
                                _17896 = texelFetch(PointShadowMap3, ivec3(_17834, _17839, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17913 = clamp(_8337 + 1, 0, _8325 - 1);
                            int _17918 = clamp(clamp(_8349 + 1, 0, _8325 - 1) + _8353, _8353, _8357);
                            float _17975;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 0u)
                                {
                                    _17975 = texelFetch(PointShadowMap0, ivec3(_17913, _17918, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 1u)
                                {
                                    _17975 = texelFetch(PointShadowMap1, ivec3(_17913, _17918, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6353]].shadowIndex == 2u)
                                {
                                    _17975 = texelFetch(PointShadowMap2, ivec3(_17913, _17918, 0).xy, 0).x;
                                    break;
                                }
                                _17975 = texelFetch(PointShadowMap3, ivec3(_17913, _17918, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13325 = ((((((((float(_13321 >= (_8145.w - _8362)) + ((_17401 >= (_8145.w - _8362)) ? 2.0 : 0.0)) + float(_17482 >= (_8145.w - _8362))) + ((_17569 >= (_8145.w - _8362)) ? 2.0 : 0.0)) + ((_17648 >= (_8145.w - _8362)) ? 4.0 : 0.0)) + ((_17727 >= (_8145.w - _8362)) ? 2.0 : 0.0)) + float(_17817 >= (_8145.w - _8362))) + ((_17896 >= (_8145.w - _8362)) ? 2.0 : 0.0)) + float(_17975 >= (_8145.w - _8362))) * 0.0625;
                            break;
                        } while(false);
                        _13326 = _13325;
                        break;
                    } while(false);
                    _13335 = _13313 * _13326;
                }
                else
                {
                    _13335 = _13313;
                }
                _13371 = _12776 + _13335;
            }
            else
            {
                uint _6406 = LightIndexList_1._data[_6353] - _1668.ClusterGridData.numPointLights;
                vec3 _8515 = SpotLightsBuffer_1._data[_6406].position - i_worldPos;
                float _8517 = length(_8515);
                vec3 _8522 = _8515 / vec3(max(_8517, 9.9999997473787516355514526367188e-05));
                float _8556 = _8517 / SpotLightsBuffer_1._data[_6406].radius;
                float _8559 = _8556 * _8556;
                float _8564 = clamp(1.0 - (_8559 * _8559), 0.0, 1.0);
                float _8581 = clamp((dot(-_8522, SpotLightsBuffer_1._data[_6406].direction) * SpotLightsBuffer_1._data[_6406].spotScale) + SpotLightsBuffer_1._data[_6406].spotOffset, 0.0, 1.0);
                vec3 _13280;
                do
                {
                    float _8611 = clamp(dot(_12666, _8522), 0.0, 1.0);
                    if (_8611 <= 0.0)
                    {
                        _13280 = vec3(0.0);
                        break;
                    }
                    vec3 _8620 = normalize(_4927 + _8522);
                    float _8626 = max(dot(_12666, _4927), 9.9999997473787516355514526367188e-05);
                    float _8631 = clamp(dot(_12666, _8620), 0.0, 1.0);
                    vec3 _8642 = mix(vec3(0.039999999105930328369140625), _12668, vec3(i_material.x));
                    float _8686 = clamp(1.0 - clamp(dot(_4927, _8620), 0.0, 1.0), 0.0, 1.0);
                    float _8689 = _8686 * _8686;
                    vec3 _8700 = _8642 + ((vec3(1.0) - _8642) * ((_8689 * _8689) * _8686));
                    float _8708 = max(_4956, 0.04500000178813934326171875);
                    float _8711 = _8708 * _8708;
                    float _8714 = _8711 * _8711;
                    float _8722 = max(((_8631 * _8631) * (_8714 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8736 = max(_4956, 0.04500000178813934326171875);
                    float _8743 = ((_8736 * _8736) * _8736) * _8736;
                    _13280 = ((((((vec3(1.0) - _8700) * (1.0 - i_material.x)) * _12668) * vec3(0.3183098733425140380859375)) + (_8700 * ((_8714 / ((3.1415927410125732421875 * _8722) * _8722)) * (0.5 / max((_8611 * sqrt(((_8626 * _8626) * (1.0 - _8743)) + _8743)) + (_8626 * sqrt(((_8611 * _8611) * (1.0 - _8743)) + _8743)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6406].color * SpotLightsBuffer_1._data[_6406].intensity) * (((_8564 * _8564) / max(_8517 * _8517, 9.9999997473787516355514526367188e-05)) * (_8581 * _8581)))) * _8611;
                    break;
                } while(false);
                vec3 _13302;
                if (any(greaterThan(_13280, vec3(0.0))))
                {
                    uint _6441 = LightIndexList_1._data[_6353] - _1668.ClusterGridData.numPointLights;
                    float _13293;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6353] - _1668.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13293 = 1.0;
                            break;
                        }
                        float _13292;
                        do
                        {
                            if (_4819 < 0.5)
                            {
                                _13292 = 1.0;
                                break;
                            }
                            vec4 _12343 = _1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].posType;
                            vec4 _12344 = _1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].params;
                            _12345[0] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].vp[0u]);
                            _12345[1] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].vp[1u]);
                            _12345[2] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].vp[2u]);
                            _12345[3] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].vp[3u]);
                            _12345[4] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].vp[4u]);
                            _12345[5] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].vp[5u]);
                            float _8854 = length(i_worldPos - _1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].posType.xyz);
                            float _8864 = dot(_12666, i_worldPos - _1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].posType.xyz) / max(_8854, 9.9999997473787516355514526367188e-05);
                            vec3 _8882 = i_worldPos + (_12666 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8854) / _12344.z) * sqrt(clamp(1.0 - (_8864 * _8864), 0.0, 1.0)))));
                            vec3 _8887 = _8882 - _1286.PointShadows[SpotLightsBuffer_1._data[_6441].shadowIndex].posType.xyz;
                            vec3 _8798 = _8887;
                            uint _13281;
                            if (_12343.w < 0.5)
                            {
                                vec3 _8800 = abs(_8887);
                                uint _13282;
                                if ((_8800.x >= _8800.y) && (_8800.x >= _8800.z))
                                {
                                    _13282 = (_8798.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13283;
                                    if (_8800.y >= _8800.z)
                                    {
                                        _13283 = (_8798.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13283 = (_8798.z > 0.0) ? 4u : 5u;
                                    }
                                    _13282 = _13283;
                                }
                                _13281 = _13282;
                            }
                            else
                            {
                                _13281 = 0u;
                            }
                            if (_13281 >= uint(_12344.y))
                            {
                                _13292 = 1.0;
                                break;
                            }
                            vec4 _8801 = vec4(_8882, 1.0) * _12345[_13281];
                            if (_8801.w <= _12344.x)
                            {
                                _13292 = 1.0;
                                break;
                            }
                            float _8956 = _8801.x / _8801.w;
                            float _8961 = _8801.y / _8801.w;
                            if ((_12343.w >= 0.5) && ((abs(_8956) > 1.0) || (abs(_8961) > 1.0)))
                            {
                                _13292 = 1.0;
                                break;
                            }
                            int _8981 = int(_12344.z);
                            int _8993 = clamp(int(roundEven((((clamp(_8956, -1.0, 1.0) * 0.5) + 0.5) * float(_8981)) - 0.5)), 0, _8981 - 1);
                            int _9005 = clamp(int(roundEven(((0.5 - (clamp(_8961, -1.0, 1.0) * 0.5)) * float(_8981)) - 0.5)), 0, _8981 - 1);
                            int _9009 = int(_13281) * _8981;
                            int _9013 = (_9009 + _8981) - 1;
                            float _9018 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8801.w);
                            int _9040 = clamp(_8993 + (-1), 0, _8981 - 1);
                            int _9052 = clamp(clamp(_9005 + (-1), 0, _8981 - 1) + _9009, _9009, _9013);
                            float _13288;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 0u)
                                {
                                    _13288 = texelFetch(PointShadowMap0, ivec3(_9040, _9052, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 1u)
                                {
                                    _13288 = texelFetch(PointShadowMap1, ivec3(_9040, _9052, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 2u)
                                {
                                    _13288 = texelFetch(PointShadowMap2, ivec3(_9040, _9052, 0).xy, 0).x;
                                    break;
                                }
                                _13288 = texelFetch(PointShadowMap3, ivec3(_9040, _9052, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16681 = clamp(_8993, 0, _8981 - 1);
                            int _16686 = clamp(clamp(_9005 + (-1), 0, _8981 - 1) + _9009, _9009, _9013);
                            float _16743;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 0u)
                                {
                                    _16743 = texelFetch(PointShadowMap0, ivec3(_16681, _16686, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 1u)
                                {
                                    _16743 = texelFetch(PointShadowMap1, ivec3(_16681, _16686, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 2u)
                                {
                                    _16743 = texelFetch(PointShadowMap2, ivec3(_16681, _16686, 0).xy, 0).x;
                                    break;
                                }
                                _16743 = texelFetch(PointShadowMap3, ivec3(_16681, _16686, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16762 = clamp(_8993 + 1, 0, _8981 - 1);
                            int _16767 = clamp(clamp(_9005 + (-1), 0, _8981 - 1) + _9009, _9009, _9013);
                            float _16824;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 0u)
                                {
                                    _16824 = texelFetch(PointShadowMap0, ivec3(_16762, _16767, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 1u)
                                {
                                    _16824 = texelFetch(PointShadowMap1, ivec3(_16762, _16767, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 2u)
                                {
                                    _16824 = texelFetch(PointShadowMap2, ivec3(_16762, _16767, 0).xy, 0).x;
                                    break;
                                }
                                _16824 = texelFetch(PointShadowMap3, ivec3(_16762, _16767, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16849 = clamp(_8993 + (-1), 0, _8981 - 1);
                            int _16854 = clamp(clamp(_9005, 0, _8981 - 1) + _9009, _9009, _9013);
                            float _16911;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 0u)
                                {
                                    _16911 = texelFetch(PointShadowMap0, ivec3(_16849, _16854, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 1u)
                                {
                                    _16911 = texelFetch(PointShadowMap1, ivec3(_16849, _16854, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 2u)
                                {
                                    _16911 = texelFetch(PointShadowMap2, ivec3(_16849, _16854, 0).xy, 0).x;
                                    break;
                                }
                                _16911 = texelFetch(PointShadowMap3, ivec3(_16849, _16854, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16928 = clamp(_8993, 0, _8981 - 1);
                            int _16933 = clamp(clamp(_9005, 0, _8981 - 1) + _9009, _9009, _9013);
                            float _16990;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 0u)
                                {
                                    _16990 = texelFetch(PointShadowMap0, ivec3(_16928, _16933, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 1u)
                                {
                                    _16990 = texelFetch(PointShadowMap1, ivec3(_16928, _16933, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 2u)
                                {
                                    _16990 = texelFetch(PointShadowMap2, ivec3(_16928, _16933, 0).xy, 0).x;
                                    break;
                                }
                                _16990 = texelFetch(PointShadowMap3, ivec3(_16928, _16933, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17007 = clamp(_8993 + 1, 0, _8981 - 1);
                            int _17012 = clamp(clamp(_9005, 0, _8981 - 1) + _9009, _9009, _9013);
                            float _17069;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 0u)
                                {
                                    _17069 = texelFetch(PointShadowMap0, ivec3(_17007, _17012, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 1u)
                                {
                                    _17069 = texelFetch(PointShadowMap1, ivec3(_17007, _17012, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 2u)
                                {
                                    _17069 = texelFetch(PointShadowMap2, ivec3(_17007, _17012, 0).xy, 0).x;
                                    break;
                                }
                                _17069 = texelFetch(PointShadowMap3, ivec3(_17007, _17012, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17097 = clamp(_8993 + (-1), 0, _8981 - 1);
                            int _17102 = clamp(clamp(_9005 + 1, 0, _8981 - 1) + _9009, _9009, _9013);
                            float _17159;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 0u)
                                {
                                    _17159 = texelFetch(PointShadowMap0, ivec3(_17097, _17102, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 1u)
                                {
                                    _17159 = texelFetch(PointShadowMap1, ivec3(_17097, _17102, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 2u)
                                {
                                    _17159 = texelFetch(PointShadowMap2, ivec3(_17097, _17102, 0).xy, 0).x;
                                    break;
                                }
                                _17159 = texelFetch(PointShadowMap3, ivec3(_17097, _17102, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17176 = clamp(_8993, 0, _8981 - 1);
                            int _17181 = clamp(clamp(_9005 + 1, 0, _8981 - 1) + _9009, _9009, _9013);
                            float _17238;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 0u)
                                {
                                    _17238 = texelFetch(PointShadowMap0, ivec3(_17176, _17181, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 1u)
                                {
                                    _17238 = texelFetch(PointShadowMap1, ivec3(_17176, _17181, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 2u)
                                {
                                    _17238 = texelFetch(PointShadowMap2, ivec3(_17176, _17181, 0).xy, 0).x;
                                    break;
                                }
                                _17238 = texelFetch(PointShadowMap3, ivec3(_17176, _17181, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17255 = clamp(_8993 + 1, 0, _8981 - 1);
                            int _17260 = clamp(clamp(_9005 + 1, 0, _8981 - 1) + _9009, _9009, _9013);
                            float _17317;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 0u)
                                {
                                    _17317 = texelFetch(PointShadowMap0, ivec3(_17255, _17260, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 1u)
                                {
                                    _17317 = texelFetch(PointShadowMap1, ivec3(_17255, _17260, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6441].shadowIndex == 2u)
                                {
                                    _17317 = texelFetch(PointShadowMap2, ivec3(_17255, _17260, 0).xy, 0).x;
                                    break;
                                }
                                _17317 = texelFetch(PointShadowMap3, ivec3(_17255, _17260, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13292 = ((((((((float(_13288 >= (_8801.w - _9018)) + ((_16743 >= (_8801.w - _9018)) ? 2.0 : 0.0)) + float(_16824 >= (_8801.w - _9018))) + ((_16911 >= (_8801.w - _9018)) ? 2.0 : 0.0)) + ((_16990 >= (_8801.w - _9018)) ? 4.0 : 0.0)) + ((_17069 >= (_8801.w - _9018)) ? 2.0 : 0.0)) + float(_17159 >= (_8801.w - _9018))) + ((_17238 >= (_8801.w - _9018)) ? 2.0 : 0.0)) + float(_17317 >= (_8801.w - _9018))) * 0.0625;
                            break;
                        } while(false);
                        _13293 = _13292;
                        break;
                    } while(false);
                    _13302 = _13280 * _13293;
                }
                else
                {
                    _13302 = _13280;
                }
                _13371 = _12776 + _13302;
            }
        }
        vec3 _5109 = (((((max(vec3(1.0) - _5013, vec3(0.0)) * (1.0 - i_material.x)) * _12668) * mix(max(_6125, vec3(0.0)) * _1885.Ibl.intensity, _5055.xyz, vec3(_4522.w))) * _5921) + ((_5013 * mix(max(_6212, vec3(0.0)) * _1885.Ibl.intensity, _5055.xyz, vec3(_4522.w))) * clamp((pow(_4967 + _5921, exp2(((-16.0) * _4956) - 1.0)) - 1.0) + _5921, 0.0, 1.0))) + _12776;
        vec3 _13127;
        if (_4754 == 0)
        {
            vec3 _13128;
            if (_4822 > 0u)
            {
                vec4 _12487 = SssProfiles_1._data[_4822].p0;
                vec4 _12488 = SssProfiles_1._data[_4822].p1;
                vec4 _12489 = SssProfiles_1._data[_4822].p2;
                vec4 _12490 = SssProfiles_1._data[_4822].p3;
                vec3 _13129;
                if ((_12487.x > 1.5) && (_12490.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5142 = -_1615.SunLight.direction;
                    bvec3 _5143 = bvec3(_1605.Globals.hasSun != 0u);
                    vec3 _5152 = _1615.SunLight.color * _1615.SunLight.intensity;
                    bvec3 _5153 = bvec3(_1605.Globals.hasSun != 0u);
                    vec3 _13126;
                    do
                    {
                        float _9172 = clamp(_12490.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9172 <= 0.001000000047497451305389404296875)
                        {
                            _13126 = _5109;
                            break;
                        }
                        float _9186 = clamp(_12489.w, 0.0, 1.0);
                        float _9205 = clamp(min(clamp((dot(_12666, vec3(_5143.x ? _5142.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5143.y ? _5142.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5143.z ? _5142.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9186) / (1.0 + _9186), 0.0, 1.0), clamp(dot(_5109, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12668 * vec3(_5153.x ? _5152.x : vec3(1.0).x, _5153.y ? _5152.y : vec3(1.0).y, _5153.z ? _5152.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9186 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9213 = mix(SssProfiles_1._data[_4822].p2.xyz, SssProfiles_1._data[_4822].p3.xyz, vec3(_9205 * 2.0));
                        vec3 _9220 = mix(SssProfiles_1._data[_4822].p3.xyz, SssProfiles_1._data[_4822].p4.xyz, vec3((_9205 - 0.5) * 2.0));
                        bvec3 _9221 = bvec3(_9205 < 0.5);
                        vec3 _9222 = vec3(_9221.x ? _9213.x : _9220.x, _9221.y ? _9213.y : _9220.y, _9221.z ? _9213.z : _9220.z);
                        _13126 = mix(_5109, _5109 * (_9222 / vec3(max(dot(_9222, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9172));
                        break;
                    } while(false);
                    _13129 = _13126;
                }
                else
                {
                    vec3 _13130;
                    if (_12487.x > 0.5)
                    {
                        vec3 _5183 = max(SssProfiles_1._data[_4822].p1.xyz, vec3(0.0));
                        float _5186 = max(_12487.z, 0.0);
                        float _5189 = max(_12487.w, 0.00999999977648258209228515625);
                        float _5192 = clamp(_12488.w, 0.0, 1.0);
                        float _5195 = max(_12489.w, 0.5);
                        float _5200 = clamp(_12487.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5203 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13131;
                        if (_5203 > 0.001000000047497451305389404296875)
                        {
                            vec3 _12993;
                            if (_1605.Globals.hasSun != 0u)
                            {
                                float _12916;
                                do
                                {
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12916 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12915;
                                    do
                                    {
                                        uint _12863;
                                        _12863 = 0u;
                                        uint _9302;
                                        for (; (_12863 < _775.Csm.cascadeCount) && (i_viewDepth > _775.Csm.cascades[_12863].splitFar); _12863 = _9302)
                                        {
                                            _9302 = _12863 + uint(1);
                                        }
                                        if (_12863 >= _775.Csm.cascadeCount)
                                        {
                                            _12915 = 1.0;
                                            break;
                                        }
                                        float _12883;
                                        do
                                        {
                                            vec4 _9436 = vec4(i_worldPos + (_12666 * (_775.Csm.normalBias * _775.Csm.cascades[_12863].texelWorldSize)), 1.0) * _775.Csm.cascades[_12863].viewProj;
                                            vec3 _9377 = _9436.xyz;
                                            if (any(greaterThan(abs(_9436.xy), vec2(1.0))) || (_9377.z > 1.0))
                                            {
                                                _12883 = 1.0;
                                                break;
                                            }
                                            float _9456 = _9377.z - (_775.Csm.depthBias / _775.Csm.cascades[_12863].depthRange);
                                            vec2 _9469 = vec2((_9377.x * 0.5) + 0.5, 0.5 - (_9377.y * 0.5)) * _775.Csm.shadowMapSize;
                                            int _9472 = int(_775.Csm.shadowMapSize) - 1;
                                            vec2 _9475 = _9469 - vec2(0.5);
                                            float _12874;
                                            if (_775.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9483 = floor(_9469);
                                                vec2 _9385 = _9475 - _9483;
                                                float _9386[3] = float[]((0.5 * (0.5 - _9385.x)) * (0.5 - _9385.x), 0.75 - (_9385.x * _9385.x), (0.5 * (0.5 + _9385.x)) * (0.5 + _9385.x));
                                                float _9387[3] = float[]((0.5 * (0.5 - _9385.y)) * (0.5 - _9385.y), 0.75 - (_9385.y * _9385.y), (0.5 * (0.5 + _9385.y)) * (0.5 + _9385.y));
                                                ivec2 _9553 = clamp(ivec2(_9483) + ivec2(-1), ivec2(0), ivec2(_9472));
                                                float _12879;
                                                do
                                                {
                                                    if (_12863 == 0u)
                                                    {
                                                        _12879 = texelFetch(CsmMap0, ivec3(_9553, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 1u)
                                                    {
                                                        _12879 = texelFetch(CsmMap1, ivec3(_9553, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 2u)
                                                    {
                                                        _12879 = texelFetch(CsmMap2, ivec3(_9553, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12879 = texelFetch(CsmMap3, ivec3(_9553, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15768 = clamp(ivec2(_9483) + ivec2(0, -1), ivec2(0), ivec2(_9472));
                                                float _15829;
                                                do
                                                {
                                                    if (_12863 == 0u)
                                                    {
                                                        _15829 = texelFetch(CsmMap0, ivec3(_15768, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 1u)
                                                    {
                                                        _15829 = texelFetch(CsmMap1, ivec3(_15768, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 2u)
                                                    {
                                                        _15829 = texelFetch(CsmMap2, ivec3(_15768, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15829 = texelFetch(CsmMap3, ivec3(_15768, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15848 = clamp(ivec2(_9483) + ivec2(1, -1), ivec2(0), ivec2(_9472));
                                                float _15909;
                                                do
                                                {
                                                    if (_12863 == 0u)
                                                    {
                                                        _15909 = texelFetch(CsmMap0, ivec3(_15848, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 1u)
                                                    {
                                                        _15909 = texelFetch(CsmMap1, ivec3(_15848, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 2u)
                                                    {
                                                        _15909 = texelFetch(CsmMap2, ivec3(_15848, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15909 = texelFetch(CsmMap3, ivec3(_15848, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15932 = clamp(ivec2(_9483) + ivec2(-1, 0), ivec2(0), ivec2(_9472));
                                                float _15993;
                                                do
                                                {
                                                    if (_12863 == 0u)
                                                    {
                                                        _15993 = texelFetch(CsmMap0, ivec3(_15932, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 1u)
                                                    {
                                                        _15993 = texelFetch(CsmMap1, ivec3(_15932, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 2u)
                                                    {
                                                        _15993 = texelFetch(CsmMap2, ivec3(_15932, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15993 = texelFetch(CsmMap3, ivec3(_15932, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16010 = clamp(ivec2(_9483), ivec2(0), ivec2(_9472));
                                                float _16071;
                                                do
                                                {
                                                    if (_12863 == 0u)
                                                    {
                                                        _16071 = texelFetch(CsmMap0, ivec3(_16010, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 1u)
                                                    {
                                                        _16071 = texelFetch(CsmMap1, ivec3(_16010, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 2u)
                                                    {
                                                        _16071 = texelFetch(CsmMap2, ivec3(_16010, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16071 = texelFetch(CsmMap3, ivec3(_16010, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16088 = clamp(ivec2(_9483) + ivec2(1, 0), ivec2(0), ivec2(_9472));
                                                float _16149;
                                                do
                                                {
                                                    if (_12863 == 0u)
                                                    {
                                                        _16149 = texelFetch(CsmMap0, ivec3(_16088, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 1u)
                                                    {
                                                        _16149 = texelFetch(CsmMap1, ivec3(_16088, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 2u)
                                                    {
                                                        _16149 = texelFetch(CsmMap2, ivec3(_16088, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16149 = texelFetch(CsmMap3, ivec3(_16088, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16175 = clamp(ivec2(_9483) + ivec2(-1, 1), ivec2(0), ivec2(_9472));
                                                float _16236;
                                                do
                                                {
                                                    if (_12863 == 0u)
                                                    {
                                                        _16236 = texelFetch(CsmMap0, ivec3(_16175, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 1u)
                                                    {
                                                        _16236 = texelFetch(CsmMap1, ivec3(_16175, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 2u)
                                                    {
                                                        _16236 = texelFetch(CsmMap2, ivec3(_16175, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16236 = texelFetch(CsmMap3, ivec3(_16175, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16253 = clamp(ivec2(_9483) + ivec2(0, 1), ivec2(0), ivec2(_9472));
                                                float _16314;
                                                do
                                                {
                                                    if (_12863 == 0u)
                                                    {
                                                        _16314 = texelFetch(CsmMap0, ivec3(_16253, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 1u)
                                                    {
                                                        _16314 = texelFetch(CsmMap1, ivec3(_16253, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 2u)
                                                    {
                                                        _16314 = texelFetch(CsmMap2, ivec3(_16253, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16314 = texelFetch(CsmMap3, ivec3(_16253, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16331 = clamp(ivec2(_9483) + ivec2(1), ivec2(0), ivec2(_9472));
                                                float _16392;
                                                do
                                                {
                                                    if (_12863 == 0u)
                                                    {
                                                        _16392 = texelFetch(CsmMap0, ivec3(_16331, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 1u)
                                                    {
                                                        _16392 = texelFetch(CsmMap1, ivec3(_16331, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12863 == 2u)
                                                    {
                                                        _16392 = texelFetch(CsmMap2, ivec3(_16331, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16392 = texelFetch(CsmMap3, ivec3(_16331, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16396 = (((((((((_9386[0] * _9387[0]) * float(_9456 <= _12879)) + ((_9386[1] * _9387[0]) * float(_9456 <= _15829))) + ((_9386[2] * _9387[0]) * float(_9456 <= _15909))) + ((_9386[0] * _9387[1]) * float(_9456 <= _15993))) + ((_9386[1] * _9387[1]) * float(_9456 <= _16071))) + ((_9386[2] * _9387[1]) * float(_9456 <= _16149))) + ((_9386[0] * _9387[2]) * float(_9456 <= _16236))) + ((_9386[1] * _9387[2]) * float(_9456 <= _16314))) + ((_9386[2] * _9387[2]) * float(_9456 <= _16392));
                                                _12874 = _16396;
                                            }
                                            else
                                            {
                                                float _12876;
                                                if (_775.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9584 = floor(_9475);
                                                    vec2 _9394 = _9475 - _9584;
                                                    ivec2 _9606 = clamp(ivec2(_9584), ivec2(0), ivec2(_9472));
                                                    float _12868;
                                                    do
                                                    {
                                                        if (_12863 == 0u)
                                                        {
                                                            _12868 = texelFetch(CsmMap0, ivec3(_9606, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 1u)
                                                        {
                                                            _12868 = texelFetch(CsmMap1, ivec3(_9606, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 2u)
                                                        {
                                                            _12868 = texelFetch(CsmMap2, ivec3(_9606, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12868 = texelFetch(CsmMap3, ivec3(_9606, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16412 = clamp(ivec2(_9584) + ivec2(1, 0), ivec2(0), ivec2(_9472));
                                                    float _16483;
                                                    do
                                                    {
                                                        if (_12863 == 0u)
                                                        {
                                                            _16483 = texelFetch(CsmMap0, ivec3(_16412, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 1u)
                                                        {
                                                            _16483 = texelFetch(CsmMap1, ivec3(_16412, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 2u)
                                                        {
                                                            _16483 = texelFetch(CsmMap2, ivec3(_16412, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16483 = texelFetch(CsmMap3, ivec3(_16412, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16504 = clamp(ivec2(_9584) + ivec2(0, 1), ivec2(0), ivec2(_9472));
                                                    float _16575;
                                                    do
                                                    {
                                                        if (_12863 == 0u)
                                                        {
                                                            _16575 = texelFetch(CsmMap0, ivec3(_16504, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 1u)
                                                        {
                                                            _16575 = texelFetch(CsmMap1, ivec3(_16504, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 2u)
                                                        {
                                                            _16575 = texelFetch(CsmMap2, ivec3(_16504, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16575 = texelFetch(CsmMap3, ivec3(_16504, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16590 = clamp(ivec2(_9584) + ivec2(1), ivec2(0), ivec2(_9472));
                                                    float _16661;
                                                    do
                                                    {
                                                        if (_12863 == 0u)
                                                        {
                                                            _16661 = texelFetch(CsmMap0, ivec3(_16590, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 1u)
                                                        {
                                                            _16661 = texelFetch(CsmMap1, ivec3(_16590, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 2u)
                                                        {
                                                            _16661 = texelFetch(CsmMap2, ivec3(_16590, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16661 = texelFetch(CsmMap3, ivec3(_16590, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12876 = (((((1.0 - _9394.x) * (1.0 - _9394.y)) * float(_9456 <= _12868)) + ((_9394.x * (1.0 - _9394.y)) * float(_9456 <= _16483))) + (((1.0 - _9394.x) * _9394.y) * float(_9456 <= _16575))) + ((_9394.x * _9394.y) * float(_9456 <= _16661));
                                                }
                                                else
                                                {
                                                    ivec2 _9648 = clamp(ivec2(floor(_9469)), ivec2(0), ivec2(_9472));
                                                    float _12864;
                                                    do
                                                    {
                                                        if (_12863 == 0u)
                                                        {
                                                            _12864 = texelFetch(CsmMap0, ivec3(_9648, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 1u)
                                                        {
                                                            _12864 = texelFetch(CsmMap1, ivec3(_9648, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12863 == 2u)
                                                        {
                                                            _12864 = texelFetch(CsmMap2, ivec3(_9648, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12864 = texelFetch(CsmMap3, ivec3(_9648, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12876 = float(_9456 <= _12864);
                                                }
                                                _12874 = _12876;
                                            }
                                            _12883 = _12874;
                                            break;
                                        } while(false);
                                        float _9335 = _775.Csm.blendFraction * (_775.Csm.cascades[_12863].splitFar - _775.Csm.cascades[_12863].splitNear);
                                        float _12914;
                                        if ((((_12863 + 1u) < _775.Csm.cascadeCount) && (_9335 > 0.0)) && (i_viewDepth > (_775.Csm.cascades[_12863].splitFar - _9335)))
                                        {
                                            uint _9363 = _12863 + 1u;
                                            float _12913;
                                            do
                                            {
                                                vec4 _9936 = vec4(i_worldPos + (_12666 * (_775.Csm.normalBias * _775.Csm.cascades[_9363].texelWorldSize)), 1.0) * _775.Csm.cascades[_9363].viewProj;
                                                vec3 _9877 = _9936.xyz;
                                                if (any(greaterThan(abs(_9936.xy), vec2(1.0))) || (_9877.z > 1.0))
                                                {
                                                    _12913 = 1.0;
                                                    break;
                                                }
                                                float _9956 = _9877.z - (_775.Csm.depthBias / _775.Csm.cascades[_9363].depthRange);
                                                vec2 _9969 = vec2((_9877.x * 0.5) + 0.5, 0.5 - (_9877.y * 0.5)) * _775.Csm.shadowMapSize;
                                                int _9972 = int(_775.Csm.shadowMapSize) - 1;
                                                vec2 _9975 = _9969 - vec2(0.5);
                                                float _12904;
                                                if (_775.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9983 = floor(_9969);
                                                    vec2 _9885 = _9975 - _9983;
                                                    float _9886[3] = float[]((0.5 * (0.5 - _9885.x)) * (0.5 - _9885.x), 0.75 - (_9885.x * _9885.x), (0.5 * (0.5 + _9885.x)) * (0.5 + _9885.x));
                                                    float _9887[3] = float[]((0.5 * (0.5 - _9885.y)) * (0.5 - _9885.y), 0.75 - (_9885.y * _9885.y), (0.5 * (0.5 + _9885.y)) * (0.5 + _9885.y));
                                                    ivec2 _10053 = clamp(ivec2(_9983) + ivec2(-1), ivec2(0), ivec2(_9972));
                                                    float _12909;
                                                    do
                                                    {
                                                        if (_9363 == 0u)
                                                        {
                                                            _12909 = texelFetch(CsmMap0, ivec3(_10053, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 1u)
                                                        {
                                                            _12909 = texelFetch(CsmMap1, ivec3(_10053, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 2u)
                                                        {
                                                            _12909 = texelFetch(CsmMap2, ivec3(_10053, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12909 = texelFetch(CsmMap3, ivec3(_10053, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14853 = clamp(ivec2(_9983) + ivec2(0, -1), ivec2(0), ivec2(_9972));
                                                    float _14914;
                                                    do
                                                    {
                                                        if (_9363 == 0u)
                                                        {
                                                            _14914 = texelFetch(CsmMap0, ivec3(_14853, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 1u)
                                                        {
                                                            _14914 = texelFetch(CsmMap1, ivec3(_14853, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 2u)
                                                        {
                                                            _14914 = texelFetch(CsmMap2, ivec3(_14853, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14914 = texelFetch(CsmMap3, ivec3(_14853, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14933 = clamp(ivec2(_9983) + ivec2(1, -1), ivec2(0), ivec2(_9972));
                                                    float _14994;
                                                    do
                                                    {
                                                        if (_9363 == 0u)
                                                        {
                                                            _14994 = texelFetch(CsmMap0, ivec3(_14933, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 1u)
                                                        {
                                                            _14994 = texelFetch(CsmMap1, ivec3(_14933, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 2u)
                                                        {
                                                            _14994 = texelFetch(CsmMap2, ivec3(_14933, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14994 = texelFetch(CsmMap3, ivec3(_14933, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15017 = clamp(ivec2(_9983) + ivec2(-1, 0), ivec2(0), ivec2(_9972));
                                                    float _15078;
                                                    do
                                                    {
                                                        if (_9363 == 0u)
                                                        {
                                                            _15078 = texelFetch(CsmMap0, ivec3(_15017, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 1u)
                                                        {
                                                            _15078 = texelFetch(CsmMap1, ivec3(_15017, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 2u)
                                                        {
                                                            _15078 = texelFetch(CsmMap2, ivec3(_15017, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15078 = texelFetch(CsmMap3, ivec3(_15017, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15095 = clamp(ivec2(_9983), ivec2(0), ivec2(_9972));
                                                    float _15156;
                                                    do
                                                    {
                                                        if (_9363 == 0u)
                                                        {
                                                            _15156 = texelFetch(CsmMap0, ivec3(_15095, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 1u)
                                                        {
                                                            _15156 = texelFetch(CsmMap1, ivec3(_15095, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 2u)
                                                        {
                                                            _15156 = texelFetch(CsmMap2, ivec3(_15095, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15156 = texelFetch(CsmMap3, ivec3(_15095, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15173 = clamp(ivec2(_9983) + ivec2(1, 0), ivec2(0), ivec2(_9972));
                                                    float _15234;
                                                    do
                                                    {
                                                        if (_9363 == 0u)
                                                        {
                                                            _15234 = texelFetch(CsmMap0, ivec3(_15173, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 1u)
                                                        {
                                                            _15234 = texelFetch(CsmMap1, ivec3(_15173, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 2u)
                                                        {
                                                            _15234 = texelFetch(CsmMap2, ivec3(_15173, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15234 = texelFetch(CsmMap3, ivec3(_15173, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15260 = clamp(ivec2(_9983) + ivec2(-1, 1), ivec2(0), ivec2(_9972));
                                                    float _15321;
                                                    do
                                                    {
                                                        if (_9363 == 0u)
                                                        {
                                                            _15321 = texelFetch(CsmMap0, ivec3(_15260, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 1u)
                                                        {
                                                            _15321 = texelFetch(CsmMap1, ivec3(_15260, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 2u)
                                                        {
                                                            _15321 = texelFetch(CsmMap2, ivec3(_15260, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15321 = texelFetch(CsmMap3, ivec3(_15260, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15338 = clamp(ivec2(_9983) + ivec2(0, 1), ivec2(0), ivec2(_9972));
                                                    float _15399;
                                                    do
                                                    {
                                                        if (_9363 == 0u)
                                                        {
                                                            _15399 = texelFetch(CsmMap0, ivec3(_15338, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 1u)
                                                        {
                                                            _15399 = texelFetch(CsmMap1, ivec3(_15338, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 2u)
                                                        {
                                                            _15399 = texelFetch(CsmMap2, ivec3(_15338, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15399 = texelFetch(CsmMap3, ivec3(_15338, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15416 = clamp(ivec2(_9983) + ivec2(1), ivec2(0), ivec2(_9972));
                                                    float _15477;
                                                    do
                                                    {
                                                        if (_9363 == 0u)
                                                        {
                                                            _15477 = texelFetch(CsmMap0, ivec3(_15416, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 1u)
                                                        {
                                                            _15477 = texelFetch(CsmMap1, ivec3(_15416, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9363 == 2u)
                                                        {
                                                            _15477 = texelFetch(CsmMap2, ivec3(_15416, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15477 = texelFetch(CsmMap3, ivec3(_15416, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15481 = (((((((((_9886[0] * _9887[0]) * float(_9956 <= _12909)) + ((_9886[1] * _9887[0]) * float(_9956 <= _14914))) + ((_9886[2] * _9887[0]) * float(_9956 <= _14994))) + ((_9886[0] * _9887[1]) * float(_9956 <= _15078))) + ((_9886[1] * _9887[1]) * float(_9956 <= _15156))) + ((_9886[2] * _9887[1]) * float(_9956 <= _15234))) + ((_9886[0] * _9887[2]) * float(_9956 <= _15321))) + ((_9886[1] * _9887[2]) * float(_9956 <= _15399))) + ((_9886[2] * _9887[2]) * float(_9956 <= _15477));
                                                    _12904 = _15481;
                                                }
                                                else
                                                {
                                                    float _12906;
                                                    if (_775.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10084 = floor(_9975);
                                                        vec2 _9894 = _9975 - _10084;
                                                        ivec2 _10106 = clamp(ivec2(_10084), ivec2(0), ivec2(_9972));
                                                        float _12898;
                                                        do
                                                        {
                                                            if (_9363 == 0u)
                                                            {
                                                                _12898 = texelFetch(CsmMap0, ivec3(_10106, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 1u)
                                                            {
                                                                _12898 = texelFetch(CsmMap1, ivec3(_10106, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 2u)
                                                            {
                                                                _12898 = texelFetch(CsmMap2, ivec3(_10106, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12898 = texelFetch(CsmMap3, ivec3(_10106, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15497 = clamp(ivec2(_10084) + ivec2(1, 0), ivec2(0), ivec2(_9972));
                                                        float _15568;
                                                        do
                                                        {
                                                            if (_9363 == 0u)
                                                            {
                                                                _15568 = texelFetch(CsmMap0, ivec3(_15497, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 1u)
                                                            {
                                                                _15568 = texelFetch(CsmMap1, ivec3(_15497, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 2u)
                                                            {
                                                                _15568 = texelFetch(CsmMap2, ivec3(_15497, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15568 = texelFetch(CsmMap3, ivec3(_15497, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15589 = clamp(ivec2(_10084) + ivec2(0, 1), ivec2(0), ivec2(_9972));
                                                        float _15660;
                                                        do
                                                        {
                                                            if (_9363 == 0u)
                                                            {
                                                                _15660 = texelFetch(CsmMap0, ivec3(_15589, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 1u)
                                                            {
                                                                _15660 = texelFetch(CsmMap1, ivec3(_15589, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 2u)
                                                            {
                                                                _15660 = texelFetch(CsmMap2, ivec3(_15589, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15660 = texelFetch(CsmMap3, ivec3(_15589, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15675 = clamp(ivec2(_10084) + ivec2(1), ivec2(0), ivec2(_9972));
                                                        float _15746;
                                                        do
                                                        {
                                                            if (_9363 == 0u)
                                                            {
                                                                _15746 = texelFetch(CsmMap0, ivec3(_15675, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 1u)
                                                            {
                                                                _15746 = texelFetch(CsmMap1, ivec3(_15675, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 2u)
                                                            {
                                                                _15746 = texelFetch(CsmMap2, ivec3(_15675, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15746 = texelFetch(CsmMap3, ivec3(_15675, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12906 = (((((1.0 - _9894.x) * (1.0 - _9894.y)) * float(_9956 <= _12898)) + ((_9894.x * (1.0 - _9894.y)) * float(_9956 <= _15568))) + (((1.0 - _9894.x) * _9894.y) * float(_9956 <= _15660))) + ((_9894.x * _9894.y) * float(_9956 <= _15746));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10148 = clamp(ivec2(floor(_9969)), ivec2(0), ivec2(_9972));
                                                        float _12894;
                                                        do
                                                        {
                                                            if (_9363 == 0u)
                                                            {
                                                                _12894 = texelFetch(CsmMap0, ivec3(_10148, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 1u)
                                                            {
                                                                _12894 = texelFetch(CsmMap1, ivec3(_10148, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9363 == 2u)
                                                            {
                                                                _12894 = texelFetch(CsmMap2, ivec3(_10148, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12894 = texelFetch(CsmMap3, ivec3(_10148, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12906 = float(_9956 <= _12894);
                                                    }
                                                    _12904 = _12906;
                                                }
                                                _12913 = _12904;
                                                break;
                                            } while(false);
                                            _12914 = mix(_12883, _12913, clamp((i_viewDepth - (_775.Csm.cascades[_12863].splitFar - _9335)) / _9335, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12914 = _12883;
                                        }
                                        _12915 = _12914;
                                        break;
                                    } while(false);
                                    _12916 = _12915;
                                    break;
                                } while(false);
                                vec3 _5227 = -_1615.SunLight.direction;
                                vec3 _5234 = (_1615.SunLight.color * _1615.SunLight.intensity) * ((_4819 > 0.5) ? _12916 : 1.0);
                                vec3 _12965;
                                if (_5186 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10440 = (_12666 * _5192) - _1615.SunLight.direction;
                                    float _10443 = dot(_10440, _10440);
                                    vec3 _10449 = _10440 * inversesqrt(_10443);
                                    bvec3 _10451 = bvec3(_10443 > 9.9999999392252902907785028219223e-09);
                                    _12965 = ((((_5234 * _12668) * _5183) * pow(clamp(dot(_4927, -vec3(_10451.x ? _10449.x : _5227.x, _10451.y ? _10449.y : _5227.y, _10451.z ? _10449.z : _5227.z)), 0.0, 1.0), max(_5195, 0.5))) * max(_5186, 0.0)) * exp(-max(_5189, 0.0));
                                }
                                else
                                {
                                    _12965 = vec3(0.0);
                                }
                                float _10407 = dot(_12666, _5227);
                                _12993 = _12965 + ((((_5234 * _12668) * _5183) * ((max(0.0, (_10407 + _5200) / (1.0 + _5200)) - max(0.0, _10407)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _12993 = vec3(0.0);
                            }
                            uvec3 _10480 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1668.ClusterGridData.tileSizePx)), uvec2(_1668.ClusterGridData.gridX - 1u, _1668.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1668.ClusterGridData.zNear)) * _1668.ClusterGridData.sliceScale) + _1668.ClusterGridData.sliceBias), 0.0, float(_1668.ClusterGridData.gridZ - 1u))));
                            uint _10546 = (_10480.x + (_10480.y * _1668.ClusterGridData.gridX)) + ((_10480.z * _1668.ClusterGridData.gridX) * _1668.ClusterGridData.gridY);
                            vec3 _12992;
                            _12992 = _12993;
                            mat4 _12295[6];
                            mat4 _12305[6];
                            vec3 _13439;
                            for (uint _12991 = 0u; _12991 < LightGrid_1._data[_10546].count; _12992 = _13439, _12991++)
                            {
                                uint _5303 = LightGrid_1._data[_10546].offset + _12991;
                                if (LightIndexList_1._data[_5303] < _1668.ClusterGridData.numPointLights)
                                {
                                    vec3 _5333 = PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].position - i_worldPos;
                                    float _5335 = length(_5333);
                                    vec3 _5340 = _5333 / vec3(max(_5335, 9.9999997473787516355514526367188e-05));
                                    float _10554 = _5335 / PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].radius;
                                    float _10557 = _10554 * _10554;
                                    float _10562 = clamp(1.0 - (_10557 * _10557), 0.0, 1.0);
                                    float _10570 = (_10562 * _10562) / max(_5335 * _5335, 9.9999997473787516355514526367188e-05);
                                    vec3 _13440;
                                    if (_10570 > 0.0)
                                    {
                                        float _13078;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].flags & 8u) == 0u)
                                            {
                                                _13078 = 1.0;
                                                break;
                                            }
                                            float _13077;
                                            do
                                            {
                                                if (_4819 < 0.5)
                                                {
                                                    _13077 = 1.0;
                                                    break;
                                                }
                                                vec4 _12303 = _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].posType;
                                                vec4 _12304 = _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].params;
                                                _12305[0] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[0u]);
                                                _12305[1] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[1u]);
                                                _12305[2] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[2u]);
                                                _12305[3] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[3u]);
                                                _12305[4] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[4u]);
                                                _12305[5] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[5u]);
                                                float _10654 = length(i_worldPos - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].posType.xyz);
                                                float _10664 = dot(_12666, i_worldPos - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].posType.xyz) / max(_10654, 9.9999997473787516355514526367188e-05);
                                                vec3 _10682 = i_worldPos + (_12666 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10654) / _12304.z) * sqrt(clamp(1.0 - (_10664 * _10664), 0.0, 1.0)))));
                                                vec3 _10687 = _10682 - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].posType.xyz;
                                                vec3 _10598 = _10687;
                                                uint _13066;
                                                if (_12303.w < 0.5)
                                                {
                                                    vec3 _10600 = abs(_10687);
                                                    uint _13067;
                                                    if ((_10600.x >= _10600.y) && (_10600.x >= _10600.z))
                                                    {
                                                        _13067 = (_10598.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13068;
                                                        if (_10600.y >= _10600.z)
                                                        {
                                                            _13068 = (_10598.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13068 = (_10598.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13067 = _13068;
                                                    }
                                                    _13066 = _13067;
                                                }
                                                else
                                                {
                                                    _13066 = 0u;
                                                }
                                                if (_13066 >= uint(_12304.y))
                                                {
                                                    _13077 = 1.0;
                                                    break;
                                                }
                                                vec4 _10601 = vec4(_10682, 1.0) * _12305[_13066];
                                                if (_10601.w <= _12304.x)
                                                {
                                                    _13077 = 1.0;
                                                    break;
                                                }
                                                float _10756 = _10601.x / _10601.w;
                                                float _10761 = _10601.y / _10601.w;
                                                if ((_12303.w >= 0.5) && ((abs(_10756) > 1.0) || (abs(_10761) > 1.0)))
                                                {
                                                    _13077 = 1.0;
                                                    break;
                                                }
                                                int _10781 = int(_12304.z);
                                                int _10793 = clamp(int(roundEven((((clamp(_10756, -1.0, 1.0) * 0.5) + 0.5) * float(_10781)) - 0.5)), 0, _10781 - 1);
                                                int _10805 = clamp(int(roundEven(((0.5 - (clamp(_10761, -1.0, 1.0) * 0.5)) * float(_10781)) - 0.5)), 0, _10781 - 1);
                                                int _10809 = int(_13066) * _10781;
                                                int _10813 = (_10809 + _10781) - 1;
                                                float _10818 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10601.w);
                                                int _10840 = clamp(_10793 + (-1), 0, _10781 - 1);
                                                int _10852 = clamp(clamp(_10805 + (-1), 0, _10781 - 1) + _10809, _10809, _10813);
                                                float _13073;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _13073 = texelFetch(PointShadowMap0, ivec3(_10840, _10852, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _13073 = texelFetch(PointShadowMap1, ivec3(_10840, _10852, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _13073 = texelFetch(PointShadowMap2, ivec3(_10840, _10852, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13073 = texelFetch(PointShadowMap3, ivec3(_10840, _10852, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14193 = clamp(_10793, 0, _10781 - 1);
                                                int _14198 = clamp(clamp(_10805 + (-1), 0, _10781 - 1) + _10809, _10809, _10813);
                                                float _14255;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14255 = texelFetch(PointShadowMap0, ivec3(_14193, _14198, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14255 = texelFetch(PointShadowMap1, ivec3(_14193, _14198, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14255 = texelFetch(PointShadowMap2, ivec3(_14193, _14198, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14255 = texelFetch(PointShadowMap3, ivec3(_14193, _14198, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14274 = clamp(_10793 + 1, 0, _10781 - 1);
                                                int _14279 = clamp(clamp(_10805 + (-1), 0, _10781 - 1) + _10809, _10809, _10813);
                                                float _14336;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14336 = texelFetch(PointShadowMap0, ivec3(_14274, _14279, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14336 = texelFetch(PointShadowMap1, ivec3(_14274, _14279, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14336 = texelFetch(PointShadowMap2, ivec3(_14274, _14279, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14336 = texelFetch(PointShadowMap3, ivec3(_14274, _14279, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14361 = clamp(_10793 + (-1), 0, _10781 - 1);
                                                int _14366 = clamp(clamp(_10805, 0, _10781 - 1) + _10809, _10809, _10813);
                                                float _14423;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14423 = texelFetch(PointShadowMap0, ivec3(_14361, _14366, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14423 = texelFetch(PointShadowMap1, ivec3(_14361, _14366, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14423 = texelFetch(PointShadowMap2, ivec3(_14361, _14366, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14423 = texelFetch(PointShadowMap3, ivec3(_14361, _14366, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14440 = clamp(_10793, 0, _10781 - 1);
                                                int _14445 = clamp(clamp(_10805, 0, _10781 - 1) + _10809, _10809, _10813);
                                                float _14502;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14502 = texelFetch(PointShadowMap0, ivec3(_14440, _14445, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14502 = texelFetch(PointShadowMap1, ivec3(_14440, _14445, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14502 = texelFetch(PointShadowMap2, ivec3(_14440, _14445, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14502 = texelFetch(PointShadowMap3, ivec3(_14440, _14445, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14519 = clamp(_10793 + 1, 0, _10781 - 1);
                                                int _14524 = clamp(clamp(_10805, 0, _10781 - 1) + _10809, _10809, _10813);
                                                float _14581;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14581 = texelFetch(PointShadowMap0, ivec3(_14519, _14524, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14581 = texelFetch(PointShadowMap1, ivec3(_14519, _14524, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14581 = texelFetch(PointShadowMap2, ivec3(_14519, _14524, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14581 = texelFetch(PointShadowMap3, ivec3(_14519, _14524, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14609 = clamp(_10793 + (-1), 0, _10781 - 1);
                                                int _14614 = clamp(clamp(_10805 + 1, 0, _10781 - 1) + _10809, _10809, _10813);
                                                float _14671;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14671 = texelFetch(PointShadowMap0, ivec3(_14609, _14614, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14671 = texelFetch(PointShadowMap1, ivec3(_14609, _14614, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14671 = texelFetch(PointShadowMap2, ivec3(_14609, _14614, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14671 = texelFetch(PointShadowMap3, ivec3(_14609, _14614, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14688 = clamp(_10793, 0, _10781 - 1);
                                                int _14693 = clamp(clamp(_10805 + 1, 0, _10781 - 1) + _10809, _10809, _10813);
                                                float _14750;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14750 = texelFetch(PointShadowMap0, ivec3(_14688, _14693, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14750 = texelFetch(PointShadowMap1, ivec3(_14688, _14693, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14750 = texelFetch(PointShadowMap2, ivec3(_14688, _14693, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14750 = texelFetch(PointShadowMap3, ivec3(_14688, _14693, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14767 = clamp(_10793 + 1, 0, _10781 - 1);
                                                int _14772 = clamp(clamp(_10805 + 1, 0, _10781 - 1) + _10809, _10809, _10813);
                                                float _14829;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14829 = texelFetch(PointShadowMap0, ivec3(_14767, _14772, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14829 = texelFetch(PointShadowMap1, ivec3(_14767, _14772, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14829 = texelFetch(PointShadowMap2, ivec3(_14767, _14772, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14829 = texelFetch(PointShadowMap3, ivec3(_14767, _14772, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13077 = ((((((((float(_13073 >= (_10601.w - _10818)) + ((_14255 >= (_10601.w - _10818)) ? 2.0 : 0.0)) + float(_14336 >= (_10601.w - _10818))) + ((_14423 >= (_10601.w - _10818)) ? 2.0 : 0.0)) + ((_14502 >= (_10601.w - _10818)) ? 4.0 : 0.0)) + ((_14581 >= (_10601.w - _10818)) ? 2.0 : 0.0)) + float(_14671 >= (_10601.w - _10818))) + ((_14750 >= (_10601.w - _10818)) ? 2.0 : 0.0)) + float(_14829 >= (_10601.w - _10818))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13078 = _13077;
                                            break;
                                        } while(false);
                                        vec3 _5371 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].intensity) * _10570) * (((_5186 > 0.001000000047497451305389404296875) && (_4819 > 0.5)) ? _13078 : 1.0);
                                        vec3 _13095;
                                        if (_5186 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11020 = _5340 + (_12666 * _5192);
                                            float _11023 = dot(_11020, _11020);
                                            vec3 _11029 = _11020 * inversesqrt(_11023);
                                            bvec3 _11031 = bvec3(_11023 > 9.9999999392252902907785028219223e-09);
                                            _13095 = ((((_5371 * _12668) * _5183) * pow(clamp(dot(_4927, -vec3(_11031.x ? _11029.x : _5340.x, _11031.y ? _11029.y : _5340.y, _11031.z ? _11029.z : _5340.z)), 0.0, 1.0), max(_5195, 0.5))) * max(_5186, 0.0)) * exp(-max(_5189, 0.0));
                                        }
                                        else
                                        {
                                            _13095 = vec3(0.0);
                                        }
                                        float _10987 = dot(_12666, _5340);
                                        _13440 = _12992 + (_13095 + ((((_5371 * _12668) * _5183) * ((max(0.0, (_10987 + _5200) / (1.0 + _5200)) - max(0.0, _10987)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13440 = _12992;
                                    }
                                    _13439 = _13440;
                                }
                                else
                                {
                                    uint _5390 = LightIndexList_1._data[_5303] - _1668.ClusterGridData.numPointLights;
                                    vec3 _5417 = SpotLightsBuffer_1._data[_5390].position - i_worldPos;
                                    float _5419 = length(_5417);
                                    vec3 _5424 = _5417 / vec3(max(_5419, 9.9999997473787516355514526367188e-05));
                                    float _11063 = _5419 / SpotLightsBuffer_1._data[_5390].radius;
                                    float _11066 = _11063 * _11063;
                                    float _11071 = clamp(1.0 - (_11066 * _11066), 0.0, 1.0);
                                    float _11088 = clamp((dot(-_5424, SpotLightsBuffer_1._data[_5390].direction) * SpotLightsBuffer_1._data[_5390].spotScale) + SpotLightsBuffer_1._data[_5390].spotOffset, 0.0, 1.0);
                                    float _5440 = ((_11071 * _11071) / max(_5419 * _5419, 9.9999997473787516355514526367188e-05)) * (_11088 * _11088);
                                    vec3 _13441;
                                    if (_5440 > 0.0)
                                    {
                                        float _13036;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5390].flags & 8u) == 0u)
                                            {
                                                _13036 = 1.0;
                                                break;
                                            }
                                            float _13035;
                                            do
                                            {
                                                if (_4819 < 0.5)
                                                {
                                                    _13035 = 1.0;
                                                    break;
                                                }
                                                vec4 _12293 = _1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].posType;
                                                vec4 _12294 = _1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].params;
                                                _12295[0] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[0u]);
                                                _12295[1] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[1u]);
                                                _12295[2] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[2u]);
                                                _12295[3] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[3u]);
                                                _12295[4] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[4u]);
                                                _12295[5] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[5u]);
                                                float _11175 = length(i_worldPos - _1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].posType.xyz);
                                                float _11185 = dot(_12666, i_worldPos - _1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].posType.xyz) / max(_11175, 9.9999997473787516355514526367188e-05);
                                                vec3 _11203 = i_worldPos + (_12666 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11175) / _12294.z) * sqrt(clamp(1.0 - (_11185 * _11185), 0.0, 1.0)))));
                                                vec3 _11208 = _11203 - _1286.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].posType.xyz;
                                                vec3 _11119 = _11208;
                                                uint _13024;
                                                if (_12293.w < 0.5)
                                                {
                                                    vec3 _11121 = abs(_11208);
                                                    uint _13025;
                                                    if ((_11121.x >= _11121.y) && (_11121.x >= _11121.z))
                                                    {
                                                        _13025 = (_11119.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13026;
                                                        if (_11121.y >= _11121.z)
                                                        {
                                                            _13026 = (_11119.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13026 = (_11119.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13025 = _13026;
                                                    }
                                                    _13024 = _13025;
                                                }
                                                else
                                                {
                                                    _13024 = 0u;
                                                }
                                                if (_13024 >= uint(_12294.y))
                                                {
                                                    _13035 = 1.0;
                                                    break;
                                                }
                                                vec4 _11122 = vec4(_11203, 1.0) * _12295[_13024];
                                                if (_11122.w <= _12294.x)
                                                {
                                                    _13035 = 1.0;
                                                    break;
                                                }
                                                float _11277 = _11122.x / _11122.w;
                                                float _11282 = _11122.y / _11122.w;
                                                if ((_12293.w >= 0.5) && ((abs(_11277) > 1.0) || (abs(_11282) > 1.0)))
                                                {
                                                    _13035 = 1.0;
                                                    break;
                                                }
                                                int _11302 = int(_12294.z);
                                                int _11314 = clamp(int(roundEven((((clamp(_11277, -1.0, 1.0) * 0.5) + 0.5) * float(_11302)) - 0.5)), 0, _11302 - 1);
                                                int _11326 = clamp(int(roundEven(((0.5 - (clamp(_11282, -1.0, 1.0) * 0.5)) * float(_11302)) - 0.5)), 0, _11302 - 1);
                                                int _11330 = int(_13024) * _11302;
                                                int _11334 = (_11330 + _11302) - 1;
                                                float _11339 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11122.w);
                                                int _11361 = clamp(_11314 + (-1), 0, _11302 - 1);
                                                int _11373 = clamp(clamp(_11326 + (-1), 0, _11302 - 1) + _11330, _11330, _11334);
                                                float _13031;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13031 = texelFetch(PointShadowMap0, ivec3(_11361, _11373, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13031 = texelFetch(PointShadowMap1, ivec3(_11361, _11373, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13031 = texelFetch(PointShadowMap2, ivec3(_11361, _11373, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13031 = texelFetch(PointShadowMap3, ivec3(_11361, _11373, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13535 = clamp(_11314, 0, _11302 - 1);
                                                int _13540 = clamp(clamp(_11326 + (-1), 0, _11302 - 1) + _11330, _11330, _11334);
                                                float _13597;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13597 = texelFetch(PointShadowMap0, ivec3(_13535, _13540, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13597 = texelFetch(PointShadowMap1, ivec3(_13535, _13540, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13597 = texelFetch(PointShadowMap2, ivec3(_13535, _13540, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13597 = texelFetch(PointShadowMap3, ivec3(_13535, _13540, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13616 = clamp(_11314 + 1, 0, _11302 - 1);
                                                int _13621 = clamp(clamp(_11326 + (-1), 0, _11302 - 1) + _11330, _11330, _11334);
                                                float _13678;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13678 = texelFetch(PointShadowMap0, ivec3(_13616, _13621, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13678 = texelFetch(PointShadowMap1, ivec3(_13616, _13621, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13678 = texelFetch(PointShadowMap2, ivec3(_13616, _13621, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13678 = texelFetch(PointShadowMap3, ivec3(_13616, _13621, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13703 = clamp(_11314 + (-1), 0, _11302 - 1);
                                                int _13708 = clamp(clamp(_11326, 0, _11302 - 1) + _11330, _11330, _11334);
                                                float _13765;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13765 = texelFetch(PointShadowMap0, ivec3(_13703, _13708, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13765 = texelFetch(PointShadowMap1, ivec3(_13703, _13708, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13765 = texelFetch(PointShadowMap2, ivec3(_13703, _13708, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13765 = texelFetch(PointShadowMap3, ivec3(_13703, _13708, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13782 = clamp(_11314, 0, _11302 - 1);
                                                int _13787 = clamp(clamp(_11326, 0, _11302 - 1) + _11330, _11330, _11334);
                                                float _13844;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13844 = texelFetch(PointShadowMap0, ivec3(_13782, _13787, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13844 = texelFetch(PointShadowMap1, ivec3(_13782, _13787, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13844 = texelFetch(PointShadowMap2, ivec3(_13782, _13787, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13844 = texelFetch(PointShadowMap3, ivec3(_13782, _13787, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13861 = clamp(_11314 + 1, 0, _11302 - 1);
                                                int _13866 = clamp(clamp(_11326, 0, _11302 - 1) + _11330, _11330, _11334);
                                                float _13923;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13923 = texelFetch(PointShadowMap0, ivec3(_13861, _13866, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13923 = texelFetch(PointShadowMap1, ivec3(_13861, _13866, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13923 = texelFetch(PointShadowMap2, ivec3(_13861, _13866, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13923 = texelFetch(PointShadowMap3, ivec3(_13861, _13866, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13951 = clamp(_11314 + (-1), 0, _11302 - 1);
                                                int _13956 = clamp(clamp(_11326 + 1, 0, _11302 - 1) + _11330, _11330, _11334);
                                                float _14013;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _14013 = texelFetch(PointShadowMap0, ivec3(_13951, _13956, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _14013 = texelFetch(PointShadowMap1, ivec3(_13951, _13956, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _14013 = texelFetch(PointShadowMap2, ivec3(_13951, _13956, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14013 = texelFetch(PointShadowMap3, ivec3(_13951, _13956, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14030 = clamp(_11314, 0, _11302 - 1);
                                                int _14035 = clamp(clamp(_11326 + 1, 0, _11302 - 1) + _11330, _11330, _11334);
                                                float _14092;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _14092 = texelFetch(PointShadowMap0, ivec3(_14030, _14035, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _14092 = texelFetch(PointShadowMap1, ivec3(_14030, _14035, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _14092 = texelFetch(PointShadowMap2, ivec3(_14030, _14035, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14092 = texelFetch(PointShadowMap3, ivec3(_14030, _14035, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14109 = clamp(_11314 + 1, 0, _11302 - 1);
                                                int _14114 = clamp(clamp(_11326 + 1, 0, _11302 - 1) + _11330, _11330, _11334);
                                                float _14171;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _14171 = texelFetch(PointShadowMap0, ivec3(_14109, _14114, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _14171 = texelFetch(PointShadowMap1, ivec3(_14109, _14114, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _14171 = texelFetch(PointShadowMap2, ivec3(_14109, _14114, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14171 = texelFetch(PointShadowMap3, ivec3(_14109, _14114, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13035 = ((((((((float(_13031 >= (_11122.w - _11339)) + ((_13597 >= (_11122.w - _11339)) ? 2.0 : 0.0)) + float(_13678 >= (_11122.w - _11339))) + ((_13765 >= (_11122.w - _11339)) ? 2.0 : 0.0)) + ((_13844 >= (_11122.w - _11339)) ? 4.0 : 0.0)) + ((_13923 >= (_11122.w - _11339)) ? 2.0 : 0.0)) + float(_14013 >= (_11122.w - _11339))) + ((_14092 >= (_11122.w - _11339)) ? 2.0 : 0.0)) + float(_14171 >= (_11122.w - _11339))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13036 = _13035;
                                            break;
                                        } while(false);
                                        vec3 _5467 = ((SpotLightsBuffer_1._data[_5390].color * SpotLightsBuffer_1._data[_5390].intensity) * _5440) * (((_5186 > 0.001000000047497451305389404296875) && (_4819 > 0.5)) ? _13036 : 1.0);
                                        vec3 _13056;
                                        if (_5186 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11541 = _5424 + (_12666 * _5192);
                                            float _11544 = dot(_11541, _11541);
                                            vec3 _11550 = _11541 * inversesqrt(_11544);
                                            bvec3 _11552 = bvec3(_11544 > 9.9999999392252902907785028219223e-09);
                                            _13056 = ((((_5467 * _12668) * _5183) * pow(clamp(dot(_4927, -vec3(_11552.x ? _11550.x : _5424.x, _11552.y ? _11550.y : _5424.y, _11552.z ? _11550.z : _5424.z)), 0.0, 1.0), max(_5195, 0.5))) * max(_5186, 0.0)) * exp(-max(_5189, 0.0));
                                        }
                                        else
                                        {
                                            _13056 = vec3(0.0);
                                        }
                                        float _11508 = dot(_12666, _5424);
                                        _13441 = _12992 + (_13056 + ((((_5467 * _12668) * _5183) * ((max(0.0, (_11508 + _5200) / (1.0 + _5200)) - max(0.0, _11508)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13441 = _12992;
                                    }
                                    _13439 = _13441;
                                }
                            }
                            _13131 = _5109 + (_12992 * _5203);
                        }
                        else
                        {
                            _13131 = _5109;
                        }
                        _13130 = _13131;
                    }
                    else
                    {
                        _13130 = _5109;
                    }
                    _13129 = _13130;
                }
                _13128 = _13129;
            }
            else
            {
                vec3 _13132;
                if (((i_sssH.w > 0.5) || ((_4747 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5512 = -_1615.SunLight.direction;
                    bvec3 _5513 = bvec3(_1605.Globals.hasSun != 0u);
                    vec3 _5522 = _1615.SunLight.color * _1615.SunLight.intensity;
                    bvec3 _5523 = bvec3(_1605.Globals.hasSun != 0u);
                    vec3 _12862;
                    do
                    {
                        float _11596 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11596 <= 0.001000000047497451305389404296875)
                        {
                            _12862 = _5109;
                            break;
                        }
                        float _11610 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11629 = clamp(min(clamp((dot(_12666, vec3(_5513.x ? _5512.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5513.y ? _5512.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5513.z ? _5512.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11610) / (1.0 + _11610), 0.0, 1.0), clamp(dot(_5109, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12668 * vec3(_5523.x ? _5522.x : vec3(1.0).x, _5523.y ? _5522.y : vec3(1.0).y, _5523.z ? _5522.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11610 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11637 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11629 * 2.0));
                        vec3 _11644 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11629 - 0.5) * 2.0));
                        bvec3 _11645 = bvec3(_11629 < 0.5);
                        vec3 _11646 = vec3(_11645.x ? _11637.x : _11644.x, _11645.y ? _11637.y : _11644.y, _11645.z ? _11637.z : _11644.z);
                        _12862 = mix(_5109, _5109 * (_11646 / vec3(max(dot(_11646, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11596));
                        break;
                    } while(false);
                    _13132 = _12862;
                }
                else
                {
                    _13132 = _5109;
                }
                _13128 = _13132;
            }
            _13127 = _13128;
        }
        else
        {
            _13127 = _5109;
        }
        vec3 _5551 = _13127 + i_emissive;
        vec3 _13248;
        if (_4754 == 1)
        {
            _13248 = _12668 + i_emissive;
        }
        else
        {
            vec3 _13249;
            if (_4754 == 2)
            {
                vec3 _5568 = -_1615.SunLight.direction;
                bvec3 _5569 = bvec3(_1605.Globals.hasSun != 0u);
                vec3 _5570 = vec3(_5569.x ? _5568.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5569.y ? _5568.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5569.z ? _5568.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5578 = _1615.SunLight.color * _1615.SunLight.intensity;
                bvec3 _5579 = bvec3(_1605.Globals.hasSun != 0u);
                float _11681 = clamp(dot(_12666, normalize(_4927 + _5570)), 0.0, 1.0);
                float _11699 = ((_11681 * _11681) * (-0.999997437000274658203125)) + 1.0;
                _13249 = _5551 + ((vec3(_5579.x ? _5578.x : vec3(1.0).x, _5579.y ? _5578.y : vec3(1.0).y, _5579.z ? _5578.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11699) * _11699, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12666, _4927), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12666, _5570), 0.0, 1.0));
            }
            else
            {
                vec3 _13250;
                if (_4754 == 3)
                {
                    vec3 _11720 = reflect(-_4927, _12666);
                    vec3 _11751 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11720.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11760 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11720.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11761 = bvec3(_11720.y >= 0.0);
                    vec3 _11769 = mix(vec3(0.07999999821186065673828125), _12668, vec3(0.85000002384185791015625));
                    _13250 = (_5551 * 0.3499999940395355224609375) + ((vec3(_11761.x ? _11751.x : _11760.x, _11761.y ? _11751.y : _11760.y, _11761.z ? _11751.z : _11760.z) * (_11769 + ((vec3(1.0) - _11769) * pow(clamp(1.0 - clamp(dot(_12666, _4927), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4956 * 0.75)));
                }
                else
                {
                    vec3 _13251;
                    if (_4754 == 4)
                    {
                        _13251 = (_12668 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12666, _4927), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13252;
                        if (_4754 == 5)
                        {
                            vec3 _5623 = -_1615.SunLight.direction;
                            bvec3 _5624 = bvec3(_1605.Globals.hasSun != 0u);
                            vec3 _5625 = vec3(_5624.x ? _5623.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5624.y ? _5623.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5624.z ? _5623.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5633 = _1615.SunLight.color * _1615.SunLight.intensity;
                            bvec3 _5634 = bvec3(_1605.Globals.hasSun != 0u);
                            vec3 _5635 = vec3(_5634.x ? _5633.x : vec3(1.0).x, _5634.y ? _5633.y : vec3(1.0).y, _5634.z ? _5633.z : vec3(1.0).z);
                            float _11823 = dot(_12666, _5625);
                            _13252 = ((((_12668 * _5635) * ((_11823 > 0.550000011920928955078125) ? 1.0 : ((_11823 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5635 * ((step(0.959999978542327880859375, clamp(dot(_12666, normalize(_4927 + _5625)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12666, _4927), 0.0, 1.0)) * 0.25)))) * _5921) + i_emissive;
                        }
                        else
                        {
                            vec3 _13253;
                            if (_4754 == 6)
                            {
                                vec3 _11872 = _12668 * 2.2000000476837158203125;
                                bvec3 _11873 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13253 = vec3(_11873.x ? i_emissive.x : _11872.x, _11873.y ? i_emissive.y : _11872.y, _11873.z ? i_emissive.z : _11872.z);
                            }
                            else
                            {
                                _13253 = _5551;
                            }
                            _13252 = _13253;
                        }
                        _13251 = _13252;
                    }
                    _13250 = _13251;
                }
                _13249 = _13250;
            }
            _13248 = _13249;
        }
        float _13265;
        if ((_4747 & 8388608u) != 0u)
        {
            _13265 = i_baseColor.w * _12665;
        }
        else
        {
            _13265 = i_baseColor.w;
        }
        vec3 _13263;
        if (_4759 > 0.0040000001899898052215576171875)
        {
            vec3 _5678 = -_1615.SunLight.direction;
            bvec3 _5679 = bvec3(_1605.Globals.hasSun != 0u);
            vec3 _5680 = vec3(_5679.x ? _5678.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5679.y ? _5678.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5679.z ? _5678.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5688 = _1615.SunLight.color * _1615.SunLight.intensity;
            bvec3 _5689 = bvec3(_1605.Globals.hasSun != 0u);
            float _11894 = clamp(dot(_12666, normalize(_4927 + _5680)), 0.0, 1.0);
            float _11912 = ((_11894 * _11894) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11933 = reflect(-_4927, _12666);
            vec3 _11964 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11933.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11973 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11933.y * (-2.5), 0.0, 1.0)));
            bvec3 _11974 = bvec3(_11933.y >= 0.0);
            _13263 = _13248 + ((((vec3(_5689.x ? _5688.x : vec3(1.0).x, _5689.y ? _5688.y : vec3(1.0).y, _5689.z ? _5688.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11912) * _11912, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12666, _4927), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12666, _5680), 0.0, 1.0)) + ((((vec3(_11974.x ? _11964.x : _11973.x, _11974.y ? _11964.y : _11973.y, _11974.z ? _11964.z : _11973.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12666, _4927), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4967, 5.0)))) * 0.550000011920928955078125)) * _4759);
        }
        else
        {
            _13263 = _13248;
        }
        vec3 _13266;
        float _13276;
        if (_4764 > 0.0040000001899898052215576171875)
        {
            float _5724 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4967, 5.0));
            vec3 _12004 = reflect(-_4927, _12666);
            vec3 _12035 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12004.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12044 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12004.y * (-2.5), 0.0, 1.0)));
            bvec3 _12045 = bvec3(_12004.y >= 0.0);
            vec3 _12053 = mix(vec3(0.07999999821186065673828125), mix(_12668, vec3(1.0), vec3(_5724)), vec3(0.85000002384185791015625));
            _13276 = mix(_13265, clamp((_5724 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4764);
            _13266 = mix(_13263, (((vec3(_12045.x ? _12035.x : _12044.x, _12045.y ? _12035.y : _12044.y, _12045.z ? _12035.z : _12044.z) * (_12053 + ((vec3(1.0) - _12053) * pow(clamp(1.0 - clamp(dot(_12666, _4927), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4956 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13263 * 0.3499999940395355224609375), vec3(_4764));
        }
        else
        {
            _13276 = _13265;
            _13266 = _13263;
        }
        vec3 _13268;
        if (i_fogParams.z > 0.0)
        {
            _13268 = mix(_13266, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13268 = _13266;
        }
        vec3 _13270;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13269;
            if (_1605.Globals.hasSun != 0u)
            {
                _13269 = mix(i_aerialColor.xyz, _1615.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4927, -_1615.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13269 = i_aerialColor.xyz;
            }
            _13270 = mix(_13268, _13269, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13270 = _13268;
        }
        if (_4754 == 1)
        {
            vec3 _12082 = clamp(_13270, vec3(0.0), vec3(1.0));
            _13279 = vec4(mix(pow((_12082 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12082 * vec3(0.077399380505084991455078125), step(_12082, vec3(0.040449999272823333740234375))), _13276);
            break;
        }
        uint _5870 = (_1605.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13272;
        do
        {
            if (_5870 == 1u)
            {
                vec3 _12127 = max(_13270, vec3(0.0));
                vec3 _12145 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12127), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12127), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12127)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12172 = _12145 * _12145;
                vec3 _12175 = _12172 * _12172;
                vec3 _12200 = (((((((_12175 * 15.5) * _12172) - ((_12175 * 40.1399993896484375) * _12145)) + (_12175 * 31.95999908447265625)) - ((_12172 * 6.868000030517578125) * _12145)) + (_12172 * 0.4298000037670135498046875)) + (_12145 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12158 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12200), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12200), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12200)), vec3(0.0), vec3(1.0));
                _13272 = mix(vec3(0.0), pow(max(_12158, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12158));
                break;
            }
            if (_5870 == 2u)
            {
                vec3 _13271;
                do
                {
                    vec3 _12213 = max(_13270, vec3(0.0));
                    vec3 _12203 = _12213;
                    float _12221 = min(_12203.x, min(_12203.y, _12203.z));
                    _12203 = _12213 - vec3((_12221 < 0.07999999821186065673828125) ? (_12221 - ((6.25 * _12221) * _12221)) : 0.039999999105930328369140625);
                    float _12236 = _12203.x;
                    float _12238 = _12203.y;
                    float _12240 = _12203.z;
                    float _12242 = max(_12236, max(_12238, _12240));
                    if (_12242 < 0.7599999904632568359375)
                    {
                        _13271 = _12203;
                        break;
                    }
                    float _12252 = 1.0 - (0.057599999010562896728515625 / (_12242 + (-0.519999980926513671875)));
                    vec3 _12256 = _12203;
                    vec3 _12257 = _12256 * (_12252 / _12242);
                    _12203 = _12257;
                    _13271 = mix(_12257, vec3(_12252), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12242 - _12252)) + 1.0))));
                    break;
                } while(false);
                _13272 = _13271;
                break;
            }
            _13272 = clamp((_13270 * ((_13270 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13270 * ((_13270 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13279 = vec4(_13272, _13276);
        break;
    } while(false);
    _entryPointOutput = _13279;
}

