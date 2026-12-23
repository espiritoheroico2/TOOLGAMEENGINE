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

layout(binding = 2, std140) uniform CsmCB
{
    CsmData Csm;
} _780;

layout(binding = 7, std140) uniform PointShadowCB
{
    uint pointShadowCount;
    uint _pointShadowPad0;
    uint _pointShadowPad1;
    uint _pointShadowPad2;
    layout(row_major) PointShadowLight PointShadows[4];
} _1291;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1610;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1620;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1673;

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
} _1890;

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
    vec4 _13303;
    do
    {
        vec2 _4717 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4720 = dFdx(i_worldPos);
        vec3 _4723 = dFdy(i_worldPos);
        vec2 _4725 = dFdx(_4717);
        vec2 _4450 = _4725;
        vec2 _4727 = dFdy(_4717);
        vec2 _4451 = _4727;
        uint _4735 = uint(max(i_texInfo.z, 0.0) + 0.5);
        int _4742 = int((_4735 >> 1u) & 15u);
        float _4747 = float((_4735 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4752 = float((_4735 >> 12u) & 127u) * 0.0078740157186985015869140625;
        uint _4765 = ((_4735 & 4194304u) != 0u) ? 0u : i_texFilter;
        float _12680;
        vec3 _12688;
        if ((_4735 & 1u) != 0u)
        {
            vec4 _12677;
            SPIRV_CROSS_BRANCH
            switch (_4765)
            {
                case 0u:
                {
                    _12677 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexNearest, _4717, _4725, _4727);
                    break;
                }
                case 1u:
                {
                    _12677 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexBilinear, _4717, _4725, _4727);
                    break;
                }
                case 2u:
                {
                    _12677 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexTrilinear, _4717, _4725, _4727);
                    break;
                }
                case 3u:
                {
                    _12677 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso2, _4717, _4725, _4727);
                    break;
                }
                case 4u:
                {
                    _12677 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso4, _4717, _4725, _4727);
                    break;
                }
                case 5u:
                {
                    _12677 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso8, _4717, _4725, _4727);
                    break;
                }
                default:
                {
                    _12677 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso16, _4717, _4725, _4727);
                    break;
                }
            }
            vec4 _4463 = _12677;
            _12688 = i_baseColor.xyz * _12677.xyz;
            _12680 = _4463.w;
        }
        else
        {
            _12688 = i_baseColor.xyz;
            _12680 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12680) < i_normalInfo.y))
        {
            discard;
        }
        uint _4803 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4806 = float(_4803 & 1u);
        uint _4809 = (_4803 >> 1u) & 63u;
        vec3 _4812 = normalize(i_normal);
        vec3 _12686;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _12683;
            SPIRV_CROSS_BRANCH
            switch (_4765)
            {
                case 0u:
                {
                    _12683 = textureGrad(SPIRV_Cross_CombinedNormalMapTexNearest, _4717, _4725, _4727);
                    break;
                }
                case 1u:
                {
                    _12683 = textureGrad(SPIRV_Cross_CombinedNormalMapTexBilinear, _4717, _4725, _4727);
                    break;
                }
                case 2u:
                {
                    _12683 = textureGrad(SPIRV_Cross_CombinedNormalMapTexTrilinear, _4717, _4725, _4727);
                    break;
                }
                case 3u:
                {
                    _12683 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso2, _4717, _4725, _4727);
                    break;
                }
                case 4u:
                {
                    _12683 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso4, _4717, _4725, _4727);
                    break;
                }
                case 5u:
                {
                    _12683 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso8, _4717, _4725, _4727);
                    break;
                }
                default:
                {
                    _12683 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso16, _4717, _4725, _4727);
                    break;
                }
            }
            vec4 _4475 = _12683;
            vec2 _4827 = (_12683.xy * 2.0) - vec2(1.0);
            vec2 _4481 = _4827;
            vec3 _4483 = vec3(_4481.x, -_4481.y, (_4475.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4827, _4827))) : ((_4475.z * 2.0) - 1.0));
            vec3 _4851 = cross(_4723, _4812);
            vec3 _4854 = cross(_4812, _4720);
            vec3 _4863 = (_4851 * _4450.x) + (_4854 * _4451.x);
            vec3 _4872 = (_4851 * _4450.y) + (_4854 * _4451.y);
            float _4881 = inversesqrt(max(max(dot(_4863, _4863), dot(_4872, _4872)), 9.9999999600419720025001879548654e-13));
            _12686 = normalize(mix(_4812, normalize(((_4863 * (_4483.x * _4881)) + (_4872 * (_4483.y * _4881))) + (_4812 * _4483.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12686 = _4812;
        }
        vec3 _4913 = normalize(i_toCam);
        vec3 _4920 = dFdx(_12686);
        vec3 _4922 = dFdy(_12686);
        float _4942 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4920, _4920) + dot(_4922, _4922))), 0.0, 1.0)), 0.04500000178813934326171875);
        vec4 _4961 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        float _4962 = _4961.x;
        float _4967 = max(dot(_12686, _4913), 9.9999997473787516355514526367188e-05);
        vec3 _4971 = mix(vec3(0.039999999105930328369140625), _12688, vec3(i_material.x));
        vec2 _4497 = vec2(textureLod(SPIRV_Cross_CombinedIblBrdfLutTexBilinear, clamp(vec2(clamp(_4967, 0.0, 1.0), clamp(_4942, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)), 0.0).xy);
        vec3 _4983 = (_4971 * _4497.x) + vec3(_4497.y);
        float _4991 = 1.0 - clamp(_4497.x + _4497.y, 0.0, 1.0);
        vec3 _4998 = _4971 + ((vec3(1.0) - _4971) * vec3(0.0476190485060214996337890625));
        vec3 _5013 = _4983 + (((_4983 * _4998) * _4991) / max(vec3(1.0) - (_4998 * _4991), vec3(9.9999997473787516355514526367188e-05)));
        float _6039 = _4942 * _4942;
        float _6042 = clamp(1.0 - _6039, 0.0, 1.0);
        vec4 _5055 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4509 = _5055;
        vec3 _4511 = _12686;
        vec3 _6133 = (((((((_1890.Ibl.sh[0].xyz + (_1890.Ibl.sh[1].xyz * _4511.y)) + (_1890.Ibl.sh[2].xyz * _4511.z)) + (_1890.Ibl.sh[3].xyz * _4511.x)) + (_1890.Ibl.sh[4].xyz * (_4511.x * _4511.y))) + (_1890.Ibl.sh[5].xyz * (_4511.y * _4511.z))) + (_1890.Ibl.sh[6].xyz * (((3.0 * _4511.z) * _4511.z) - 1.0))) + (_1890.Ibl.sh[7].xyz * (_4511.x * _4511.z))) + (_1890.Ibl.sh[8].xyz * ((_4511.x * _4511.x) - (_4511.y * _4511.y)));
        vec3 _4513 = normalize(mix(_12686, (_12686 * (2.0 * dot(_12686, _4913))) - _4913, vec3(_6042 * (sqrt(_6042) + _6039))));
        vec3 _6220 = (((((((_1890.Ibl.sh[0].xyz + (_1890.Ibl.sh[1].xyz * _4513.y)) + (_1890.Ibl.sh[2].xyz * _4513.z)) + (_1890.Ibl.sh[3].xyz * _4513.x)) + (_1890.Ibl.sh[4].xyz * (_4513.x * _4513.y))) + (_1890.Ibl.sh[5].xyz * (_4513.y * _4513.z))) + (_1890.Ibl.sh[6].xyz * (((3.0 * _4513.z) * _4513.z) - 1.0))) + (_1890.Ibl.sh[7].xyz * (_4513.x * _4513.z))) + (_1890.Ibl.sh[8].xyz * ((_4513.x * _4513.x) - (_4513.y * _4513.y)));
        vec3 _12799;
        if (_1610.Globals.hasSun != 0u)
        {
            vec3 _12691;
            do
            {
                float _6512 = clamp(dot(_12686, -_1620.SunLight.direction), 0.0, 1.0);
                if (_6512 <= 0.0)
                {
                    _12691 = vec3(0.0);
                    break;
                }
                vec3 _6521 = normalize(_4913 - _1620.SunLight.direction);
                float _6527 = max(dot(_12686, _4913), 9.9999997473787516355514526367188e-05);
                float _6532 = clamp(dot(_12686, _6521), 0.0, 1.0);
                vec3 _6543 = mix(vec3(0.039999999105930328369140625), _12688, vec3(i_material.x));
                float _6587 = clamp(1.0 - clamp(dot(_4913, _6521), 0.0, 1.0), 0.0, 1.0);
                float _6590 = _6587 * _6587;
                vec3 _6601 = _6543 + ((vec3(1.0) - _6543) * ((_6590 * _6590) * _6587));
                float _6609 = max(_4942, 0.04500000178813934326171875);
                float _6612 = _6609 * _6609;
                float _6615 = _6612 * _6612;
                float _6623 = max(((_6532 * _6532) * (_6615 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6637 = max(_4942, 0.04500000178813934326171875);
                float _6644 = ((_6637 * _6637) * _6637) * _6637;
                _12691 = ((((((vec3(1.0) - _6601) * (1.0 - i_material.x)) * _12688) * vec3(0.3183098733425140380859375)) + (_6601 * ((_6615 / ((3.1415927410125732421875 * _6623) * _6623)) * (0.5 / max((_6512 * sqrt(((_6527 * _6527) * (1.0 - _6644)) + _6644)) + (_6527 * sqrt(((_6512 * _6512) * (1.0 - _6644)) + _6644)), 9.9999997473787516355514526367188e-06))))) * (_1620.SunLight.color * _1620.SunLight.intensity)) * _6512;
                break;
            } while(false);
            vec3 _12770;
            if ((_4806 > 0.5) && any(greaterThan(_12691, vec3(0.0))))
            {
                float _12745;
                do
                {
                    if (i_sunFromRt > 0.5)
                    {
                        _12745 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12744;
                    do
                    {
                        uint _12692;
                        _12692 = 0u;
                        uint _6735;
                        for (; (_12692 < _780.Csm.cascadeCount) && (i_viewDepth > _780.Csm.cascades[_12692].splitFar); _12692 = _6735)
                        {
                            _6735 = _12692 + uint(1);
                        }
                        if (_12692 >= _780.Csm.cascadeCount)
                        {
                            _12744 = 1.0;
                            break;
                        }
                        float _12712;
                        do
                        {
                            vec4 _6869 = vec4(i_worldPos + (_12686 * (_780.Csm.normalBias * _780.Csm.cascades[_12692].texelWorldSize)), 1.0) * _780.Csm.cascades[_12692].viewProj;
                            vec3 _6810 = _6869.xyz;
                            if (any(greaterThan(abs(_6869.xy), vec2(1.0))) || (_6810.z > 1.0))
                            {
                                _12712 = 1.0;
                                break;
                            }
                            float _6889 = _6810.z - (_780.Csm.depthBias / _780.Csm.cascades[_12692].depthRange);
                            vec2 _6902 = vec2((_6810.x * 0.5) + 0.5, 0.5 - (_6810.y * 0.5)) * _780.Csm.shadowMapSize;
                            int _6905 = int(_780.Csm.shadowMapSize) - 1;
                            vec2 _6908 = _6902 - vec2(0.5);
                            float _12703;
                            if (_780.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6916 = floor(_6902);
                                vec2 _6818 = _6908 - _6916;
                                float _6819[3] = float[]((0.5 * (0.5 - _6818.x)) * (0.5 - _6818.x), 0.75 - (_6818.x * _6818.x), (0.5 * (0.5 + _6818.x)) * (0.5 + _6818.x));
                                float _6820[3] = float[]((0.5 * (0.5 - _6818.y)) * (0.5 - _6818.y), 0.75 - (_6818.y * _6818.y), (0.5 * (0.5 + _6818.y)) * (0.5 + _6818.y));
                                ivec2 _6986 = clamp(ivec2(_6916) + ivec2(-1), ivec2(0), ivec2(_6905));
                                float _12708;
                                do
                                {
                                    if (_12692 == 0u)
                                    {
                                        _12708 = texelFetch(CsmMap0, ivec3(_6986, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 1u)
                                    {
                                        _12708 = texelFetch(CsmMap1, ivec3(_6986, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 2u)
                                    {
                                        _12708 = texelFetch(CsmMap2, ivec3(_6986, 0).xy, 0).x;
                                        break;
                                    }
                                    _12708 = texelFetch(CsmMap3, ivec3(_6986, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18936 = clamp(ivec2(_6916) + ivec2(0, -1), ivec2(0), ivec2(_6905));
                                float _18997;
                                do
                                {
                                    if (_12692 == 0u)
                                    {
                                        _18997 = texelFetch(CsmMap0, ivec3(_18936, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 1u)
                                    {
                                        _18997 = texelFetch(CsmMap1, ivec3(_18936, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 2u)
                                    {
                                        _18997 = texelFetch(CsmMap2, ivec3(_18936, 0).xy, 0).x;
                                        break;
                                    }
                                    _18997 = texelFetch(CsmMap3, ivec3(_18936, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19016 = clamp(ivec2(_6916) + ivec2(1, -1), ivec2(0), ivec2(_6905));
                                float _19077;
                                do
                                {
                                    if (_12692 == 0u)
                                    {
                                        _19077 = texelFetch(CsmMap0, ivec3(_19016, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 1u)
                                    {
                                        _19077 = texelFetch(CsmMap1, ivec3(_19016, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 2u)
                                    {
                                        _19077 = texelFetch(CsmMap2, ivec3(_19016, 0).xy, 0).x;
                                        break;
                                    }
                                    _19077 = texelFetch(CsmMap3, ivec3(_19016, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19100 = clamp(ivec2(_6916) + ivec2(-1, 0), ivec2(0), ivec2(_6905));
                                float _19161;
                                do
                                {
                                    if (_12692 == 0u)
                                    {
                                        _19161 = texelFetch(CsmMap0, ivec3(_19100, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 1u)
                                    {
                                        _19161 = texelFetch(CsmMap1, ivec3(_19100, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 2u)
                                    {
                                        _19161 = texelFetch(CsmMap2, ivec3(_19100, 0).xy, 0).x;
                                        break;
                                    }
                                    _19161 = texelFetch(CsmMap3, ivec3(_19100, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19178 = clamp(ivec2(_6916), ivec2(0), ivec2(_6905));
                                float _19239;
                                do
                                {
                                    if (_12692 == 0u)
                                    {
                                        _19239 = texelFetch(CsmMap0, ivec3(_19178, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 1u)
                                    {
                                        _19239 = texelFetch(CsmMap1, ivec3(_19178, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 2u)
                                    {
                                        _19239 = texelFetch(CsmMap2, ivec3(_19178, 0).xy, 0).x;
                                        break;
                                    }
                                    _19239 = texelFetch(CsmMap3, ivec3(_19178, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19256 = clamp(ivec2(_6916) + ivec2(1, 0), ivec2(0), ivec2(_6905));
                                float _19317;
                                do
                                {
                                    if (_12692 == 0u)
                                    {
                                        _19317 = texelFetch(CsmMap0, ivec3(_19256, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 1u)
                                    {
                                        _19317 = texelFetch(CsmMap1, ivec3(_19256, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 2u)
                                    {
                                        _19317 = texelFetch(CsmMap2, ivec3(_19256, 0).xy, 0).x;
                                        break;
                                    }
                                    _19317 = texelFetch(CsmMap3, ivec3(_19256, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19343 = clamp(ivec2(_6916) + ivec2(-1, 1), ivec2(0), ivec2(_6905));
                                float _19404;
                                do
                                {
                                    if (_12692 == 0u)
                                    {
                                        _19404 = texelFetch(CsmMap0, ivec3(_19343, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 1u)
                                    {
                                        _19404 = texelFetch(CsmMap1, ivec3(_19343, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 2u)
                                    {
                                        _19404 = texelFetch(CsmMap2, ivec3(_19343, 0).xy, 0).x;
                                        break;
                                    }
                                    _19404 = texelFetch(CsmMap3, ivec3(_19343, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19421 = clamp(ivec2(_6916) + ivec2(0, 1), ivec2(0), ivec2(_6905));
                                float _19482;
                                do
                                {
                                    if (_12692 == 0u)
                                    {
                                        _19482 = texelFetch(CsmMap0, ivec3(_19421, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 1u)
                                    {
                                        _19482 = texelFetch(CsmMap1, ivec3(_19421, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 2u)
                                    {
                                        _19482 = texelFetch(CsmMap2, ivec3(_19421, 0).xy, 0).x;
                                        break;
                                    }
                                    _19482 = texelFetch(CsmMap3, ivec3(_19421, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19499 = clamp(ivec2(_6916) + ivec2(1), ivec2(0), ivec2(_6905));
                                float _19560;
                                do
                                {
                                    if (_12692 == 0u)
                                    {
                                        _19560 = texelFetch(CsmMap0, ivec3(_19499, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 1u)
                                    {
                                        _19560 = texelFetch(CsmMap1, ivec3(_19499, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12692 == 2u)
                                    {
                                        _19560 = texelFetch(CsmMap2, ivec3(_19499, 0).xy, 0).x;
                                        break;
                                    }
                                    _19560 = texelFetch(CsmMap3, ivec3(_19499, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19564 = (((((((((_6819[0] * _6820[0]) * float(_6889 <= _12708)) + ((_6819[1] * _6820[0]) * float(_6889 <= _18997))) + ((_6819[2] * _6820[0]) * float(_6889 <= _19077))) + ((_6819[0] * _6820[1]) * float(_6889 <= _19161))) + ((_6819[1] * _6820[1]) * float(_6889 <= _19239))) + ((_6819[2] * _6820[1]) * float(_6889 <= _19317))) + ((_6819[0] * _6820[2]) * float(_6889 <= _19404))) + ((_6819[1] * _6820[2]) * float(_6889 <= _19482))) + ((_6819[2] * _6820[2]) * float(_6889 <= _19560));
                                _12703 = _19564;
                            }
                            else
                            {
                                float _12705;
                                if (_780.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7017 = floor(_6908);
                                    vec2 _6827 = _6908 - _7017;
                                    ivec2 _7039 = clamp(ivec2(_7017), ivec2(0), ivec2(_6905));
                                    float _12697;
                                    do
                                    {
                                        if (_12692 == 0u)
                                        {
                                            _12697 = texelFetch(CsmMap0, ivec3(_7039, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 1u)
                                        {
                                            _12697 = texelFetch(CsmMap1, ivec3(_7039, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 2u)
                                        {
                                            _12697 = texelFetch(CsmMap2, ivec3(_7039, 0).xy, 0).x;
                                            break;
                                        }
                                        _12697 = texelFetch(CsmMap3, ivec3(_7039, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19580 = clamp(ivec2(_7017) + ivec2(1, 0), ivec2(0), ivec2(_6905));
                                    float _19651;
                                    do
                                    {
                                        if (_12692 == 0u)
                                        {
                                            _19651 = texelFetch(CsmMap0, ivec3(_19580, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 1u)
                                        {
                                            _19651 = texelFetch(CsmMap1, ivec3(_19580, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 2u)
                                        {
                                            _19651 = texelFetch(CsmMap2, ivec3(_19580, 0).xy, 0).x;
                                            break;
                                        }
                                        _19651 = texelFetch(CsmMap3, ivec3(_19580, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19672 = clamp(ivec2(_7017) + ivec2(0, 1), ivec2(0), ivec2(_6905));
                                    float _19743;
                                    do
                                    {
                                        if (_12692 == 0u)
                                        {
                                            _19743 = texelFetch(CsmMap0, ivec3(_19672, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 1u)
                                        {
                                            _19743 = texelFetch(CsmMap1, ivec3(_19672, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 2u)
                                        {
                                            _19743 = texelFetch(CsmMap2, ivec3(_19672, 0).xy, 0).x;
                                            break;
                                        }
                                        _19743 = texelFetch(CsmMap3, ivec3(_19672, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19758 = clamp(ivec2(_7017) + ivec2(1), ivec2(0), ivec2(_6905));
                                    float _19829;
                                    do
                                    {
                                        if (_12692 == 0u)
                                        {
                                            _19829 = texelFetch(CsmMap0, ivec3(_19758, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 1u)
                                        {
                                            _19829 = texelFetch(CsmMap1, ivec3(_19758, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 2u)
                                        {
                                            _19829 = texelFetch(CsmMap2, ivec3(_19758, 0).xy, 0).x;
                                            break;
                                        }
                                        _19829 = texelFetch(CsmMap3, ivec3(_19758, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12705 = (((((1.0 - _6827.x) * (1.0 - _6827.y)) * float(_6889 <= _12697)) + ((_6827.x * (1.0 - _6827.y)) * float(_6889 <= _19651))) + (((1.0 - _6827.x) * _6827.y) * float(_6889 <= _19743))) + ((_6827.x * _6827.y) * float(_6889 <= _19829));
                                }
                                else
                                {
                                    ivec2 _7081 = clamp(ivec2(floor(_6902)), ivec2(0), ivec2(_6905));
                                    float _12693;
                                    do
                                    {
                                        if (_12692 == 0u)
                                        {
                                            _12693 = texelFetch(CsmMap0, ivec3(_7081, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 1u)
                                        {
                                            _12693 = texelFetch(CsmMap1, ivec3(_7081, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12692 == 2u)
                                        {
                                            _12693 = texelFetch(CsmMap2, ivec3(_7081, 0).xy, 0).x;
                                            break;
                                        }
                                        _12693 = texelFetch(CsmMap3, ivec3(_7081, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12705 = float(_6889 <= _12693);
                                }
                                _12703 = _12705;
                            }
                            _12712 = _12703;
                            break;
                        } while(false);
                        float _6768 = _780.Csm.blendFraction * (_780.Csm.cascades[_12692].splitFar - _780.Csm.cascades[_12692].splitNear);
                        float _12743;
                        if ((((_12692 + 1u) < _780.Csm.cascadeCount) && (_6768 > 0.0)) && (i_viewDepth > (_780.Csm.cascades[_12692].splitFar - _6768)))
                        {
                            uint _6796 = _12692 + 1u;
                            float _12742;
                            do
                            {
                                vec4 _7369 = vec4(i_worldPos + (_12686 * (_780.Csm.normalBias * _780.Csm.cascades[_6796].texelWorldSize)), 1.0) * _780.Csm.cascades[_6796].viewProj;
                                vec3 _7310 = _7369.xyz;
                                if (any(greaterThan(abs(_7369.xy), vec2(1.0))) || (_7310.z > 1.0))
                                {
                                    _12742 = 1.0;
                                    break;
                                }
                                float _7389 = _7310.z - (_780.Csm.depthBias / _780.Csm.cascades[_6796].depthRange);
                                vec2 _7402 = vec2((_7310.x * 0.5) + 0.5, 0.5 - (_7310.y * 0.5)) * _780.Csm.shadowMapSize;
                                int _7405 = int(_780.Csm.shadowMapSize) - 1;
                                vec2 _7408 = _7402 - vec2(0.5);
                                float _12733;
                                if (_780.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7416 = floor(_7402);
                                    vec2 _7318 = _7408 - _7416;
                                    float _7319[3] = float[]((0.5 * (0.5 - _7318.x)) * (0.5 - _7318.x), 0.75 - (_7318.x * _7318.x), (0.5 * (0.5 + _7318.x)) * (0.5 + _7318.x));
                                    float _7320[3] = float[]((0.5 * (0.5 - _7318.y)) * (0.5 - _7318.y), 0.75 - (_7318.y * _7318.y), (0.5 * (0.5 + _7318.y)) * (0.5 + _7318.y));
                                    ivec2 _7486 = clamp(ivec2(_7416) + ivec2(-1), ivec2(0), ivec2(_7405));
                                    float _12738;
                                    do
                                    {
                                        if (_6796 == 0u)
                                        {
                                            _12738 = texelFetch(CsmMap0, ivec3(_7486, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 1u)
                                        {
                                            _12738 = texelFetch(CsmMap1, ivec3(_7486, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 2u)
                                        {
                                            _12738 = texelFetch(CsmMap2, ivec3(_7486, 0).xy, 0).x;
                                            break;
                                        }
                                        _12738 = texelFetch(CsmMap3, ivec3(_7486, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18021 = clamp(ivec2(_7416) + ivec2(0, -1), ivec2(0), ivec2(_7405));
                                    float _18082;
                                    do
                                    {
                                        if (_6796 == 0u)
                                        {
                                            _18082 = texelFetch(CsmMap0, ivec3(_18021, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 1u)
                                        {
                                            _18082 = texelFetch(CsmMap1, ivec3(_18021, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 2u)
                                        {
                                            _18082 = texelFetch(CsmMap2, ivec3(_18021, 0).xy, 0).x;
                                            break;
                                        }
                                        _18082 = texelFetch(CsmMap3, ivec3(_18021, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18101 = clamp(ivec2(_7416) + ivec2(1, -1), ivec2(0), ivec2(_7405));
                                    float _18162;
                                    do
                                    {
                                        if (_6796 == 0u)
                                        {
                                            _18162 = texelFetch(CsmMap0, ivec3(_18101, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 1u)
                                        {
                                            _18162 = texelFetch(CsmMap1, ivec3(_18101, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 2u)
                                        {
                                            _18162 = texelFetch(CsmMap2, ivec3(_18101, 0).xy, 0).x;
                                            break;
                                        }
                                        _18162 = texelFetch(CsmMap3, ivec3(_18101, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18185 = clamp(ivec2(_7416) + ivec2(-1, 0), ivec2(0), ivec2(_7405));
                                    float _18246;
                                    do
                                    {
                                        if (_6796 == 0u)
                                        {
                                            _18246 = texelFetch(CsmMap0, ivec3(_18185, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 1u)
                                        {
                                            _18246 = texelFetch(CsmMap1, ivec3(_18185, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 2u)
                                        {
                                            _18246 = texelFetch(CsmMap2, ivec3(_18185, 0).xy, 0).x;
                                            break;
                                        }
                                        _18246 = texelFetch(CsmMap3, ivec3(_18185, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18263 = clamp(ivec2(_7416), ivec2(0), ivec2(_7405));
                                    float _18324;
                                    do
                                    {
                                        if (_6796 == 0u)
                                        {
                                            _18324 = texelFetch(CsmMap0, ivec3(_18263, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 1u)
                                        {
                                            _18324 = texelFetch(CsmMap1, ivec3(_18263, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 2u)
                                        {
                                            _18324 = texelFetch(CsmMap2, ivec3(_18263, 0).xy, 0).x;
                                            break;
                                        }
                                        _18324 = texelFetch(CsmMap3, ivec3(_18263, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18341 = clamp(ivec2(_7416) + ivec2(1, 0), ivec2(0), ivec2(_7405));
                                    float _18402;
                                    do
                                    {
                                        if (_6796 == 0u)
                                        {
                                            _18402 = texelFetch(CsmMap0, ivec3(_18341, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 1u)
                                        {
                                            _18402 = texelFetch(CsmMap1, ivec3(_18341, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 2u)
                                        {
                                            _18402 = texelFetch(CsmMap2, ivec3(_18341, 0).xy, 0).x;
                                            break;
                                        }
                                        _18402 = texelFetch(CsmMap3, ivec3(_18341, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18428 = clamp(ivec2(_7416) + ivec2(-1, 1), ivec2(0), ivec2(_7405));
                                    float _18489;
                                    do
                                    {
                                        if (_6796 == 0u)
                                        {
                                            _18489 = texelFetch(CsmMap0, ivec3(_18428, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 1u)
                                        {
                                            _18489 = texelFetch(CsmMap1, ivec3(_18428, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 2u)
                                        {
                                            _18489 = texelFetch(CsmMap2, ivec3(_18428, 0).xy, 0).x;
                                            break;
                                        }
                                        _18489 = texelFetch(CsmMap3, ivec3(_18428, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18506 = clamp(ivec2(_7416) + ivec2(0, 1), ivec2(0), ivec2(_7405));
                                    float _18567;
                                    do
                                    {
                                        if (_6796 == 0u)
                                        {
                                            _18567 = texelFetch(CsmMap0, ivec3(_18506, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 1u)
                                        {
                                            _18567 = texelFetch(CsmMap1, ivec3(_18506, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 2u)
                                        {
                                            _18567 = texelFetch(CsmMap2, ivec3(_18506, 0).xy, 0).x;
                                            break;
                                        }
                                        _18567 = texelFetch(CsmMap3, ivec3(_18506, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18584 = clamp(ivec2(_7416) + ivec2(1), ivec2(0), ivec2(_7405));
                                    float _18645;
                                    do
                                    {
                                        if (_6796 == 0u)
                                        {
                                            _18645 = texelFetch(CsmMap0, ivec3(_18584, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 1u)
                                        {
                                            _18645 = texelFetch(CsmMap1, ivec3(_18584, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6796 == 2u)
                                        {
                                            _18645 = texelFetch(CsmMap2, ivec3(_18584, 0).xy, 0).x;
                                            break;
                                        }
                                        _18645 = texelFetch(CsmMap3, ivec3(_18584, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18649 = (((((((((_7319[0] * _7320[0]) * float(_7389 <= _12738)) + ((_7319[1] * _7320[0]) * float(_7389 <= _18082))) + ((_7319[2] * _7320[0]) * float(_7389 <= _18162))) + ((_7319[0] * _7320[1]) * float(_7389 <= _18246))) + ((_7319[1] * _7320[1]) * float(_7389 <= _18324))) + ((_7319[2] * _7320[1]) * float(_7389 <= _18402))) + ((_7319[0] * _7320[2]) * float(_7389 <= _18489))) + ((_7319[1] * _7320[2]) * float(_7389 <= _18567))) + ((_7319[2] * _7320[2]) * float(_7389 <= _18645));
                                    _12733 = _18649;
                                }
                                else
                                {
                                    float _12735;
                                    if (_780.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7517 = floor(_7408);
                                        vec2 _7327 = _7408 - _7517;
                                        ivec2 _7539 = clamp(ivec2(_7517), ivec2(0), ivec2(_7405));
                                        float _12727;
                                        do
                                        {
                                            if (_6796 == 0u)
                                            {
                                                _12727 = texelFetch(CsmMap0, ivec3(_7539, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 1u)
                                            {
                                                _12727 = texelFetch(CsmMap1, ivec3(_7539, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 2u)
                                            {
                                                _12727 = texelFetch(CsmMap2, ivec3(_7539, 0).xy, 0).x;
                                                break;
                                            }
                                            _12727 = texelFetch(CsmMap3, ivec3(_7539, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18665 = clamp(ivec2(_7517) + ivec2(1, 0), ivec2(0), ivec2(_7405));
                                        float _18736;
                                        do
                                        {
                                            if (_6796 == 0u)
                                            {
                                                _18736 = texelFetch(CsmMap0, ivec3(_18665, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 1u)
                                            {
                                                _18736 = texelFetch(CsmMap1, ivec3(_18665, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 2u)
                                            {
                                                _18736 = texelFetch(CsmMap2, ivec3(_18665, 0).xy, 0).x;
                                                break;
                                            }
                                            _18736 = texelFetch(CsmMap3, ivec3(_18665, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18757 = clamp(ivec2(_7517) + ivec2(0, 1), ivec2(0), ivec2(_7405));
                                        float _18828;
                                        do
                                        {
                                            if (_6796 == 0u)
                                            {
                                                _18828 = texelFetch(CsmMap0, ivec3(_18757, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 1u)
                                            {
                                                _18828 = texelFetch(CsmMap1, ivec3(_18757, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 2u)
                                            {
                                                _18828 = texelFetch(CsmMap2, ivec3(_18757, 0).xy, 0).x;
                                                break;
                                            }
                                            _18828 = texelFetch(CsmMap3, ivec3(_18757, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18843 = clamp(ivec2(_7517) + ivec2(1), ivec2(0), ivec2(_7405));
                                        float _18914;
                                        do
                                        {
                                            if (_6796 == 0u)
                                            {
                                                _18914 = texelFetch(CsmMap0, ivec3(_18843, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 1u)
                                            {
                                                _18914 = texelFetch(CsmMap1, ivec3(_18843, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 2u)
                                            {
                                                _18914 = texelFetch(CsmMap2, ivec3(_18843, 0).xy, 0).x;
                                                break;
                                            }
                                            _18914 = texelFetch(CsmMap3, ivec3(_18843, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12735 = (((((1.0 - _7327.x) * (1.0 - _7327.y)) * float(_7389 <= _12727)) + ((_7327.x * (1.0 - _7327.y)) * float(_7389 <= _18736))) + (((1.0 - _7327.x) * _7327.y) * float(_7389 <= _18828))) + ((_7327.x * _7327.y) * float(_7389 <= _18914));
                                    }
                                    else
                                    {
                                        ivec2 _7581 = clamp(ivec2(floor(_7402)), ivec2(0), ivec2(_7405));
                                        float _12723;
                                        do
                                        {
                                            if (_6796 == 0u)
                                            {
                                                _12723 = texelFetch(CsmMap0, ivec3(_7581, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 1u)
                                            {
                                                _12723 = texelFetch(CsmMap1, ivec3(_7581, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6796 == 2u)
                                            {
                                                _12723 = texelFetch(CsmMap2, ivec3(_7581, 0).xy, 0).x;
                                                break;
                                            }
                                            _12723 = texelFetch(CsmMap3, ivec3(_7581, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12735 = float(_7389 <= _12723);
                                    }
                                    _12733 = _12735;
                                }
                                _12742 = _12733;
                                break;
                            } while(false);
                            _12743 = mix(_12712, _12742, clamp((i_viewDepth - (_780.Csm.cascades[_12692].splitFar - _6768)) / _6768, 0.0, 1.0));
                        }
                        else
                        {
                            _12743 = _12712;
                        }
                        _12744 = _12743;
                        break;
                    } while(false);
                    _12745 = _12744;
                    break;
                } while(false);
                _12770 = _12691 * _12745;
            }
            else
            {
                _12770 = _12691;
            }
            _12799 = _12770;
        }
        else
        {
            _12799 = vec3(0.0);
        }
        uvec3 _7810 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1673.ClusterGridData.tileSizePx)), uvec2(_1673.ClusterGridData.gridX - 1u, _1673.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1673.ClusterGridData.zNear)) * _1673.ClusterGridData.sliceScale) + _1673.ClusterGridData.sliceBias), 0.0, float(_1673.ClusterGridData.gridZ - 1u))));
        uint _7876 = (_7810.x + (_7810.y * _1673.ClusterGridData.gridX)) + ((_7810.z * _1673.ClusterGridData.gridX) * _1673.ClusterGridData.gridY);
        vec3 _12798;
        _12798 = _12799;
        mat4 _12353[6];
        mat4 _12373[6];
        vec3 _13395;
        for (uint _12797 = 0u; _12797 < LightGrid_1._data[_7876].count; _12798 = _13395, _12797++)
        {
            uint _6361 = LightGrid_1._data[_7876].offset + _12797;
            if (LightIndexList_1._data[_6361] < _1673.ClusterGridData.numPointLights)
            {
                vec3 _7891 = PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].position - i_worldPos;
                float _7893 = length(_7891);
                vec3 _7898 = _7891 / vec3(max(_7893, 9.9999997473787516355514526367188e-05));
                float _7920 = _7893 / PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].radius;
                float _7923 = _7920 * _7920;
                float _7928 = clamp(1.0 - (_7923 * _7923), 0.0, 1.0);
                vec3 _13337;
                do
                {
                    float _7963 = clamp(dot(_12686, _7898), 0.0, 1.0);
                    if (_7963 <= 0.0)
                    {
                        _13337 = vec3(0.0);
                        break;
                    }
                    vec3 _7972 = normalize(_4913 + _7898);
                    float _7978 = max(dot(_12686, _4913), 9.9999997473787516355514526367188e-05);
                    float _7983 = clamp(dot(_12686, _7972), 0.0, 1.0);
                    vec3 _7994 = mix(vec3(0.039999999105930328369140625), _12688, vec3(i_material.x));
                    float _8038 = clamp(1.0 - clamp(dot(_4913, _7972), 0.0, 1.0), 0.0, 1.0);
                    float _8041 = _8038 * _8038;
                    vec3 _8052 = _7994 + ((vec3(1.0) - _7994) * ((_8041 * _8041) * _8038));
                    float _8060 = max(_4942, 0.04500000178813934326171875);
                    float _8063 = _8060 * _8060;
                    float _8066 = _8063 * _8063;
                    float _8074 = max(((_7983 * _7983) * (_8066 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8088 = max(_4942, 0.04500000178813934326171875);
                    float _8095 = ((_8088 * _8088) * _8088) * _8088;
                    _13337 = ((((((vec3(1.0) - _8052) * (1.0 - i_material.x)) * _12688) * vec3(0.3183098733425140380859375)) + (_8052 * ((_8066 / ((3.1415927410125732421875 * _8074) * _8074)) * (0.5 / max((_7963 * sqrt(((_7978 * _7978) * (1.0 - _8095)) + _8095)) + (_7978 * sqrt(((_7963 * _7963) * (1.0 - _8095)) + _8095)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].intensity) * ((_7928 * _7928) / max(_7893 * _7893, 9.9999997473787516355514526367188e-05)))) * _7963;
                    break;
                } while(false);
                vec3 _13359;
                if (any(greaterThan(_13337, vec3(0.0))))
                {
                    float _13350;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].flags & 8u) == 0u)
                        {
                            _13350 = 1.0;
                            break;
                        }
                        float _13349;
                        do
                        {
                            if (_4806 < 0.5)
                            {
                                _13349 = 1.0;
                                break;
                            }
                            vec4 _12371 = _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].posType;
                            vec4 _12372 = _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].params;
                            _12373[0] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].vp[0u]);
                            _12373[1] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].vp[1u]);
                            _12373[2] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].vp[2u]);
                            _12373[3] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].vp[3u]);
                            _12373[4] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].vp[4u]);
                            _12373[5] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].vp[5u]);
                            float _8206 = length(i_worldPos - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].posType.xyz);
                            float _8216 = dot(_12686, i_worldPos - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].posType.xyz) / max(_8206, 9.9999997473787516355514526367188e-05);
                            vec3 _8234 = i_worldPos + (_12686 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8206) / _12372.z) * sqrt(clamp(1.0 - (_8216 * _8216), 0.0, 1.0)))));
                            vec3 _8239 = _8234 - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex].posType.xyz;
                            vec3 _8150 = _8239;
                            uint _13338;
                            if (_12371.w < 0.5)
                            {
                                vec3 _8152 = abs(_8239);
                                uint _13339;
                                if ((_8152.x >= _8152.y) && (_8152.x >= _8152.z))
                                {
                                    _13339 = (_8150.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13340;
                                    if (_8152.y >= _8152.z)
                                    {
                                        _13340 = (_8150.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13340 = (_8150.z > 0.0) ? 4u : 5u;
                                    }
                                    _13339 = _13340;
                                }
                                _13338 = _13339;
                            }
                            else
                            {
                                _13338 = 0u;
                            }
                            if (_13338 >= uint(_12372.y))
                            {
                                _13349 = 1.0;
                                break;
                            }
                            vec4 _8153 = vec4(_8234, 1.0) * _12373[_13338];
                            if (_8153.w <= _12372.x)
                            {
                                _13349 = 1.0;
                                break;
                            }
                            float _8308 = _8153.x / _8153.w;
                            float _8313 = _8153.y / _8153.w;
                            if ((_12371.w >= 0.5) && ((abs(_8308) > 1.0) || (abs(_8313) > 1.0)))
                            {
                                _13349 = 1.0;
                                break;
                            }
                            int _8333 = int(_12372.z);
                            int _8345 = clamp(int(roundEven((((clamp(_8308, -1.0, 1.0) * 0.5) + 0.5) * float(_8333)) - 0.5)), 0, _8333 - 1);
                            int _8357 = clamp(int(roundEven(((0.5 - (clamp(_8313, -1.0, 1.0) * 0.5)) * float(_8333)) - 0.5)), 0, _8333 - 1);
                            int _8361 = int(_13338) * _8333;
                            int _8365 = (_8361 + _8333) - 1;
                            float _8370 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8153.w);
                            int _8392 = clamp(_8345 + (-1), 0, _8333 - 1);
                            int _8404 = clamp(clamp(_8357 + (-1), 0, _8333 - 1) + _8361, _8361, _8365);
                            float _13345;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 0u)
                                {
                                    _13345 = texelFetch(PointShadowMap0, ivec3(_8392, _8404, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 1u)
                                {
                                    _13345 = texelFetch(PointShadowMap1, ivec3(_8392, _8404, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 2u)
                                {
                                    _13345 = texelFetch(PointShadowMap2, ivec3(_8392, _8404, 0).xy, 0).x;
                                    break;
                                }
                                _13345 = texelFetch(PointShadowMap3, ivec3(_8392, _8404, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17361 = clamp(_8345, 0, _8333 - 1);
                            int _17366 = clamp(clamp(_8357 + (-1), 0, _8333 - 1) + _8361, _8361, _8365);
                            float _17423;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 0u)
                                {
                                    _17423 = texelFetch(PointShadowMap0, ivec3(_17361, _17366, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 1u)
                                {
                                    _17423 = texelFetch(PointShadowMap1, ivec3(_17361, _17366, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 2u)
                                {
                                    _17423 = texelFetch(PointShadowMap2, ivec3(_17361, _17366, 0).xy, 0).x;
                                    break;
                                }
                                _17423 = texelFetch(PointShadowMap3, ivec3(_17361, _17366, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17442 = clamp(_8345 + 1, 0, _8333 - 1);
                            int _17447 = clamp(clamp(_8357 + (-1), 0, _8333 - 1) + _8361, _8361, _8365);
                            float _17504;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 0u)
                                {
                                    _17504 = texelFetch(PointShadowMap0, ivec3(_17442, _17447, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 1u)
                                {
                                    _17504 = texelFetch(PointShadowMap1, ivec3(_17442, _17447, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 2u)
                                {
                                    _17504 = texelFetch(PointShadowMap2, ivec3(_17442, _17447, 0).xy, 0).x;
                                    break;
                                }
                                _17504 = texelFetch(PointShadowMap3, ivec3(_17442, _17447, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17529 = clamp(_8345 + (-1), 0, _8333 - 1);
                            int _17534 = clamp(clamp(_8357, 0, _8333 - 1) + _8361, _8361, _8365);
                            float _17591;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 0u)
                                {
                                    _17591 = texelFetch(PointShadowMap0, ivec3(_17529, _17534, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 1u)
                                {
                                    _17591 = texelFetch(PointShadowMap1, ivec3(_17529, _17534, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 2u)
                                {
                                    _17591 = texelFetch(PointShadowMap2, ivec3(_17529, _17534, 0).xy, 0).x;
                                    break;
                                }
                                _17591 = texelFetch(PointShadowMap3, ivec3(_17529, _17534, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17608 = clamp(_8345, 0, _8333 - 1);
                            int _17613 = clamp(clamp(_8357, 0, _8333 - 1) + _8361, _8361, _8365);
                            float _17670;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 0u)
                                {
                                    _17670 = texelFetch(PointShadowMap0, ivec3(_17608, _17613, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 1u)
                                {
                                    _17670 = texelFetch(PointShadowMap1, ivec3(_17608, _17613, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 2u)
                                {
                                    _17670 = texelFetch(PointShadowMap2, ivec3(_17608, _17613, 0).xy, 0).x;
                                    break;
                                }
                                _17670 = texelFetch(PointShadowMap3, ivec3(_17608, _17613, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17687 = clamp(_8345 + 1, 0, _8333 - 1);
                            int _17692 = clamp(clamp(_8357, 0, _8333 - 1) + _8361, _8361, _8365);
                            float _17749;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 0u)
                                {
                                    _17749 = texelFetch(PointShadowMap0, ivec3(_17687, _17692, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 1u)
                                {
                                    _17749 = texelFetch(PointShadowMap1, ivec3(_17687, _17692, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 2u)
                                {
                                    _17749 = texelFetch(PointShadowMap2, ivec3(_17687, _17692, 0).xy, 0).x;
                                    break;
                                }
                                _17749 = texelFetch(PointShadowMap3, ivec3(_17687, _17692, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17777 = clamp(_8345 + (-1), 0, _8333 - 1);
                            int _17782 = clamp(clamp(_8357 + 1, 0, _8333 - 1) + _8361, _8361, _8365);
                            float _17839;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 0u)
                                {
                                    _17839 = texelFetch(PointShadowMap0, ivec3(_17777, _17782, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 1u)
                                {
                                    _17839 = texelFetch(PointShadowMap1, ivec3(_17777, _17782, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 2u)
                                {
                                    _17839 = texelFetch(PointShadowMap2, ivec3(_17777, _17782, 0).xy, 0).x;
                                    break;
                                }
                                _17839 = texelFetch(PointShadowMap3, ivec3(_17777, _17782, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17856 = clamp(_8345, 0, _8333 - 1);
                            int _17861 = clamp(clamp(_8357 + 1, 0, _8333 - 1) + _8361, _8361, _8365);
                            float _17918;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 0u)
                                {
                                    _17918 = texelFetch(PointShadowMap0, ivec3(_17856, _17861, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 1u)
                                {
                                    _17918 = texelFetch(PointShadowMap1, ivec3(_17856, _17861, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 2u)
                                {
                                    _17918 = texelFetch(PointShadowMap2, ivec3(_17856, _17861, 0).xy, 0).x;
                                    break;
                                }
                                _17918 = texelFetch(PointShadowMap3, ivec3(_17856, _17861, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17935 = clamp(_8345 + 1, 0, _8333 - 1);
                            int _17940 = clamp(clamp(_8357 + 1, 0, _8333 - 1) + _8361, _8361, _8365);
                            float _17997;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 0u)
                                {
                                    _17997 = texelFetch(PointShadowMap0, ivec3(_17935, _17940, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 1u)
                                {
                                    _17997 = texelFetch(PointShadowMap1, ivec3(_17935, _17940, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6361]].shadowIndex == 2u)
                                {
                                    _17997 = texelFetch(PointShadowMap2, ivec3(_17935, _17940, 0).xy, 0).x;
                                    break;
                                }
                                _17997 = texelFetch(PointShadowMap3, ivec3(_17935, _17940, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13349 = ((((((((float(_13345 >= (_8153.w - _8370)) + ((_17423 >= (_8153.w - _8370)) ? 2.0 : 0.0)) + float(_17504 >= (_8153.w - _8370))) + ((_17591 >= (_8153.w - _8370)) ? 2.0 : 0.0)) + ((_17670 >= (_8153.w - _8370)) ? 4.0 : 0.0)) + ((_17749 >= (_8153.w - _8370)) ? 2.0 : 0.0)) + float(_17839 >= (_8153.w - _8370))) + ((_17918 >= (_8153.w - _8370)) ? 2.0 : 0.0)) + float(_17997 >= (_8153.w - _8370))) * 0.0625;
                            break;
                        } while(false);
                        _13350 = _13349;
                        break;
                    } while(false);
                    _13359 = _13337 * _13350;
                }
                else
                {
                    _13359 = _13337;
                }
                _13395 = _12798 + _13359;
            }
            else
            {
                uint _6414 = LightIndexList_1._data[_6361] - _1673.ClusterGridData.numPointLights;
                vec3 _8523 = SpotLightsBuffer_1._data[_6414].position - i_worldPos;
                float _8525 = length(_8523);
                vec3 _8530 = _8523 / vec3(max(_8525, 9.9999997473787516355514526367188e-05));
                float _8564 = _8525 / SpotLightsBuffer_1._data[_6414].radius;
                float _8567 = _8564 * _8564;
                float _8572 = clamp(1.0 - (_8567 * _8567), 0.0, 1.0);
                float _8589 = clamp((dot(-_8530, SpotLightsBuffer_1._data[_6414].direction) * SpotLightsBuffer_1._data[_6414].spotScale) + SpotLightsBuffer_1._data[_6414].spotOffset, 0.0, 1.0);
                vec3 _13304;
                do
                {
                    float _8619 = clamp(dot(_12686, _8530), 0.0, 1.0);
                    if (_8619 <= 0.0)
                    {
                        _13304 = vec3(0.0);
                        break;
                    }
                    vec3 _8628 = normalize(_4913 + _8530);
                    float _8634 = max(dot(_12686, _4913), 9.9999997473787516355514526367188e-05);
                    float _8639 = clamp(dot(_12686, _8628), 0.0, 1.0);
                    vec3 _8650 = mix(vec3(0.039999999105930328369140625), _12688, vec3(i_material.x));
                    float _8694 = clamp(1.0 - clamp(dot(_4913, _8628), 0.0, 1.0), 0.0, 1.0);
                    float _8697 = _8694 * _8694;
                    vec3 _8708 = _8650 + ((vec3(1.0) - _8650) * ((_8697 * _8697) * _8694));
                    float _8716 = max(_4942, 0.04500000178813934326171875);
                    float _8719 = _8716 * _8716;
                    float _8722 = _8719 * _8719;
                    float _8730 = max(((_8639 * _8639) * (_8722 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8744 = max(_4942, 0.04500000178813934326171875);
                    float _8751 = ((_8744 * _8744) * _8744) * _8744;
                    _13304 = ((((((vec3(1.0) - _8708) * (1.0 - i_material.x)) * _12688) * vec3(0.3183098733425140380859375)) + (_8708 * ((_8722 / ((3.1415927410125732421875 * _8730) * _8730)) * (0.5 / max((_8619 * sqrt(((_8634 * _8634) * (1.0 - _8751)) + _8751)) + (_8634 * sqrt(((_8619 * _8619) * (1.0 - _8751)) + _8751)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6414].color * SpotLightsBuffer_1._data[_6414].intensity) * (((_8572 * _8572) / max(_8525 * _8525, 9.9999997473787516355514526367188e-05)) * (_8589 * _8589)))) * _8619;
                    break;
                } while(false);
                vec3 _13326;
                if (any(greaterThan(_13304, vec3(0.0))))
                {
                    uint _6449 = LightIndexList_1._data[_6361] - _1673.ClusterGridData.numPointLights;
                    float _13317;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6361] - _1673.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13317 = 1.0;
                            break;
                        }
                        float _13316;
                        do
                        {
                            if (_4806 < 0.5)
                            {
                                _13316 = 1.0;
                                break;
                            }
                            vec4 _12351 = _1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].posType;
                            vec4 _12352 = _1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].params;
                            _12353[0] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].vp[0u]);
                            _12353[1] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].vp[1u]);
                            _12353[2] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].vp[2u]);
                            _12353[3] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].vp[3u]);
                            _12353[4] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].vp[4u]);
                            _12353[5] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].vp[5u]);
                            float _8862 = length(i_worldPos - _1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].posType.xyz);
                            float _8872 = dot(_12686, i_worldPos - _1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].posType.xyz) / max(_8862, 9.9999997473787516355514526367188e-05);
                            vec3 _8890 = i_worldPos + (_12686 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8862) / _12352.z) * sqrt(clamp(1.0 - (_8872 * _8872), 0.0, 1.0)))));
                            vec3 _8895 = _8890 - _1291.PointShadows[SpotLightsBuffer_1._data[_6449].shadowIndex].posType.xyz;
                            vec3 _8806 = _8895;
                            uint _13305;
                            if (_12351.w < 0.5)
                            {
                                vec3 _8808 = abs(_8895);
                                uint _13306;
                                if ((_8808.x >= _8808.y) && (_8808.x >= _8808.z))
                                {
                                    _13306 = (_8806.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13307;
                                    if (_8808.y >= _8808.z)
                                    {
                                        _13307 = (_8806.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13307 = (_8806.z > 0.0) ? 4u : 5u;
                                    }
                                    _13306 = _13307;
                                }
                                _13305 = _13306;
                            }
                            else
                            {
                                _13305 = 0u;
                            }
                            if (_13305 >= uint(_12352.y))
                            {
                                _13316 = 1.0;
                                break;
                            }
                            vec4 _8809 = vec4(_8890, 1.0) * _12353[_13305];
                            if (_8809.w <= _12352.x)
                            {
                                _13316 = 1.0;
                                break;
                            }
                            float _8964 = _8809.x / _8809.w;
                            float _8969 = _8809.y / _8809.w;
                            if ((_12351.w >= 0.5) && ((abs(_8964) > 1.0) || (abs(_8969) > 1.0)))
                            {
                                _13316 = 1.0;
                                break;
                            }
                            int _8989 = int(_12352.z);
                            int _9001 = clamp(int(roundEven((((clamp(_8964, -1.0, 1.0) * 0.5) + 0.5) * float(_8989)) - 0.5)), 0, _8989 - 1);
                            int _9013 = clamp(int(roundEven(((0.5 - (clamp(_8969, -1.0, 1.0) * 0.5)) * float(_8989)) - 0.5)), 0, _8989 - 1);
                            int _9017 = int(_13305) * _8989;
                            int _9021 = (_9017 + _8989) - 1;
                            float _9026 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8809.w);
                            int _9048 = clamp(_9001 + (-1), 0, _8989 - 1);
                            int _9060 = clamp(clamp(_9013 + (-1), 0, _8989 - 1) + _9017, _9017, _9021);
                            float _13312;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 0u)
                                {
                                    _13312 = texelFetch(PointShadowMap0, ivec3(_9048, _9060, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 1u)
                                {
                                    _13312 = texelFetch(PointShadowMap1, ivec3(_9048, _9060, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 2u)
                                {
                                    _13312 = texelFetch(PointShadowMap2, ivec3(_9048, _9060, 0).xy, 0).x;
                                    break;
                                }
                                _13312 = texelFetch(PointShadowMap3, ivec3(_9048, _9060, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16703 = clamp(_9001, 0, _8989 - 1);
                            int _16708 = clamp(clamp(_9013 + (-1), 0, _8989 - 1) + _9017, _9017, _9021);
                            float _16765;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 0u)
                                {
                                    _16765 = texelFetch(PointShadowMap0, ivec3(_16703, _16708, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 1u)
                                {
                                    _16765 = texelFetch(PointShadowMap1, ivec3(_16703, _16708, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 2u)
                                {
                                    _16765 = texelFetch(PointShadowMap2, ivec3(_16703, _16708, 0).xy, 0).x;
                                    break;
                                }
                                _16765 = texelFetch(PointShadowMap3, ivec3(_16703, _16708, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16784 = clamp(_9001 + 1, 0, _8989 - 1);
                            int _16789 = clamp(clamp(_9013 + (-1), 0, _8989 - 1) + _9017, _9017, _9021);
                            float _16846;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 0u)
                                {
                                    _16846 = texelFetch(PointShadowMap0, ivec3(_16784, _16789, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 1u)
                                {
                                    _16846 = texelFetch(PointShadowMap1, ivec3(_16784, _16789, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 2u)
                                {
                                    _16846 = texelFetch(PointShadowMap2, ivec3(_16784, _16789, 0).xy, 0).x;
                                    break;
                                }
                                _16846 = texelFetch(PointShadowMap3, ivec3(_16784, _16789, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16871 = clamp(_9001 + (-1), 0, _8989 - 1);
                            int _16876 = clamp(clamp(_9013, 0, _8989 - 1) + _9017, _9017, _9021);
                            float _16933;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 0u)
                                {
                                    _16933 = texelFetch(PointShadowMap0, ivec3(_16871, _16876, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 1u)
                                {
                                    _16933 = texelFetch(PointShadowMap1, ivec3(_16871, _16876, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 2u)
                                {
                                    _16933 = texelFetch(PointShadowMap2, ivec3(_16871, _16876, 0).xy, 0).x;
                                    break;
                                }
                                _16933 = texelFetch(PointShadowMap3, ivec3(_16871, _16876, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16950 = clamp(_9001, 0, _8989 - 1);
                            int _16955 = clamp(clamp(_9013, 0, _8989 - 1) + _9017, _9017, _9021);
                            float _17012;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 0u)
                                {
                                    _17012 = texelFetch(PointShadowMap0, ivec3(_16950, _16955, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 1u)
                                {
                                    _17012 = texelFetch(PointShadowMap1, ivec3(_16950, _16955, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 2u)
                                {
                                    _17012 = texelFetch(PointShadowMap2, ivec3(_16950, _16955, 0).xy, 0).x;
                                    break;
                                }
                                _17012 = texelFetch(PointShadowMap3, ivec3(_16950, _16955, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17029 = clamp(_9001 + 1, 0, _8989 - 1);
                            int _17034 = clamp(clamp(_9013, 0, _8989 - 1) + _9017, _9017, _9021);
                            float _17091;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 0u)
                                {
                                    _17091 = texelFetch(PointShadowMap0, ivec3(_17029, _17034, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 1u)
                                {
                                    _17091 = texelFetch(PointShadowMap1, ivec3(_17029, _17034, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 2u)
                                {
                                    _17091 = texelFetch(PointShadowMap2, ivec3(_17029, _17034, 0).xy, 0).x;
                                    break;
                                }
                                _17091 = texelFetch(PointShadowMap3, ivec3(_17029, _17034, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17119 = clamp(_9001 + (-1), 0, _8989 - 1);
                            int _17124 = clamp(clamp(_9013 + 1, 0, _8989 - 1) + _9017, _9017, _9021);
                            float _17181;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 0u)
                                {
                                    _17181 = texelFetch(PointShadowMap0, ivec3(_17119, _17124, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 1u)
                                {
                                    _17181 = texelFetch(PointShadowMap1, ivec3(_17119, _17124, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 2u)
                                {
                                    _17181 = texelFetch(PointShadowMap2, ivec3(_17119, _17124, 0).xy, 0).x;
                                    break;
                                }
                                _17181 = texelFetch(PointShadowMap3, ivec3(_17119, _17124, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17198 = clamp(_9001, 0, _8989 - 1);
                            int _17203 = clamp(clamp(_9013 + 1, 0, _8989 - 1) + _9017, _9017, _9021);
                            float _17260;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 0u)
                                {
                                    _17260 = texelFetch(PointShadowMap0, ivec3(_17198, _17203, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 1u)
                                {
                                    _17260 = texelFetch(PointShadowMap1, ivec3(_17198, _17203, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 2u)
                                {
                                    _17260 = texelFetch(PointShadowMap2, ivec3(_17198, _17203, 0).xy, 0).x;
                                    break;
                                }
                                _17260 = texelFetch(PointShadowMap3, ivec3(_17198, _17203, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17277 = clamp(_9001 + 1, 0, _8989 - 1);
                            int _17282 = clamp(clamp(_9013 + 1, 0, _8989 - 1) + _9017, _9017, _9021);
                            float _17339;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 0u)
                                {
                                    _17339 = texelFetch(PointShadowMap0, ivec3(_17277, _17282, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 1u)
                                {
                                    _17339 = texelFetch(PointShadowMap1, ivec3(_17277, _17282, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6449].shadowIndex == 2u)
                                {
                                    _17339 = texelFetch(PointShadowMap2, ivec3(_17277, _17282, 0).xy, 0).x;
                                    break;
                                }
                                _17339 = texelFetch(PointShadowMap3, ivec3(_17277, _17282, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13316 = ((((((((float(_13312 >= (_8809.w - _9026)) + ((_16765 >= (_8809.w - _9026)) ? 2.0 : 0.0)) + float(_16846 >= (_8809.w - _9026))) + ((_16933 >= (_8809.w - _9026)) ? 2.0 : 0.0)) + ((_17012 >= (_8809.w - _9026)) ? 4.0 : 0.0)) + ((_17091 >= (_8809.w - _9026)) ? 2.0 : 0.0)) + float(_17181 >= (_8809.w - _9026))) + ((_17260 >= (_8809.w - _9026)) ? 2.0 : 0.0)) + float(_17339 >= (_8809.w - _9026))) * 0.0625;
                            break;
                        } while(false);
                        _13317 = _13316;
                        break;
                    } while(false);
                    _13326 = _13304 * _13317;
                }
                else
                {
                    _13326 = _13304;
                }
                _13395 = _12798 + _13326;
            }
        }
        vec3 _5109 = (((((max(vec3(1.0) - _5013, vec3(0.0)) * (1.0 - i_material.x)) * _12688) * mix(max(_6133, vec3(0.0)) * _1890.Ibl.intensity, _5055.xyz, vec3(_4509.w))) * _4962) + ((_5013 * mix(max(_6220, vec3(0.0)) * _1890.Ibl.intensity, _5055.xyz, vec3(_4509.w))) * clamp((pow(_4967 + _4962, exp2(((-16.0) * _4942) - 1.0)) - 1.0) + _4962, 0.0, 1.0))) + _12798;
        vec3 _13149;
        if (_4742 == 0)
        {
            vec3 _13150;
            if (_4809 > 0u)
            {
                vec4 _12495 = SssProfiles_1._data[_4809].p0;
                vec4 _12496 = SssProfiles_1._data[_4809].p1;
                vec4 _12497 = SssProfiles_1._data[_4809].p2;
                vec4 _12498 = SssProfiles_1._data[_4809].p3;
                vec3 _13151;
                if ((_12495.x > 1.5) && (_12498.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5142 = -_1620.SunLight.direction;
                    bvec3 _5143 = bvec3(_1610.Globals.hasSun != 0u);
                    vec3 _5152 = _1620.SunLight.color * _1620.SunLight.intensity;
                    bvec3 _5153 = bvec3(_1610.Globals.hasSun != 0u);
                    vec3 _13148;
                    do
                    {
                        float _9180 = clamp(_12498.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9180 <= 0.001000000047497451305389404296875)
                        {
                            _13148 = _5109;
                            break;
                        }
                        float _9194 = clamp(_12497.w, 0.0, 1.0);
                        float _9213 = clamp(min(clamp((dot(_12686, vec3(_5143.x ? _5142.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5143.y ? _5142.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5143.z ? _5142.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9194) / (1.0 + _9194), 0.0, 1.0), clamp(dot(_5109, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12688 * vec3(_5153.x ? _5152.x : vec3(1.0).x, _5153.y ? _5152.y : vec3(1.0).y, _5153.z ? _5152.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9194 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9221 = mix(SssProfiles_1._data[_4809].p2.xyz, SssProfiles_1._data[_4809].p3.xyz, vec3(_9213 * 2.0));
                        vec3 _9228 = mix(SssProfiles_1._data[_4809].p3.xyz, SssProfiles_1._data[_4809].p4.xyz, vec3((_9213 - 0.5) * 2.0));
                        bvec3 _9229 = bvec3(_9213 < 0.5);
                        vec3 _9230 = vec3(_9229.x ? _9221.x : _9228.x, _9229.y ? _9221.y : _9228.y, _9229.z ? _9221.z : _9228.z);
                        _13148 = mix(_5109, _5109 * (_9230 / vec3(max(dot(_9230, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9180));
                        break;
                    } while(false);
                    _13151 = _13148;
                }
                else
                {
                    vec3 _13152;
                    if (_12495.x > 0.5)
                    {
                        vec3 _5183 = max(SssProfiles_1._data[_4809].p1.xyz, vec3(0.0));
                        float _5186 = max(_12495.z, 0.0);
                        float _5189 = max(_12495.w, 0.00999999977648258209228515625);
                        float _5192 = clamp(_12496.w, 0.0, 1.0);
                        float _5195 = max(_12497.w, 0.5);
                        float _5200 = clamp(_12495.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5203 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13153;
                        if (_5203 > 0.001000000047497451305389404296875)
                        {
                            vec3 _13015;
                            if (_1610.Globals.hasSun != 0u)
                            {
                                float _12938;
                                do
                                {
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12938 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12937;
                                    do
                                    {
                                        uint _12885;
                                        _12885 = 0u;
                                        uint _9310;
                                        for (; (_12885 < _780.Csm.cascadeCount) && (i_viewDepth > _780.Csm.cascades[_12885].splitFar); _12885 = _9310)
                                        {
                                            _9310 = _12885 + uint(1);
                                        }
                                        if (_12885 >= _780.Csm.cascadeCount)
                                        {
                                            _12937 = 1.0;
                                            break;
                                        }
                                        float _12905;
                                        do
                                        {
                                            vec4 _9444 = vec4(i_worldPos + (_12686 * (_780.Csm.normalBias * _780.Csm.cascades[_12885].texelWorldSize)), 1.0) * _780.Csm.cascades[_12885].viewProj;
                                            vec3 _9385 = _9444.xyz;
                                            if (any(greaterThan(abs(_9444.xy), vec2(1.0))) || (_9385.z > 1.0))
                                            {
                                                _12905 = 1.0;
                                                break;
                                            }
                                            float _9464 = _9385.z - (_780.Csm.depthBias / _780.Csm.cascades[_12885].depthRange);
                                            vec2 _9477 = vec2((_9385.x * 0.5) + 0.5, 0.5 - (_9385.y * 0.5)) * _780.Csm.shadowMapSize;
                                            int _9480 = int(_780.Csm.shadowMapSize) - 1;
                                            vec2 _9483 = _9477 - vec2(0.5);
                                            float _12896;
                                            if (_780.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9491 = floor(_9477);
                                                vec2 _9393 = _9483 - _9491;
                                                float _9394[3] = float[]((0.5 * (0.5 - _9393.x)) * (0.5 - _9393.x), 0.75 - (_9393.x * _9393.x), (0.5 * (0.5 + _9393.x)) * (0.5 + _9393.x));
                                                float _9395[3] = float[]((0.5 * (0.5 - _9393.y)) * (0.5 - _9393.y), 0.75 - (_9393.y * _9393.y), (0.5 * (0.5 + _9393.y)) * (0.5 + _9393.y));
                                                ivec2 _9561 = clamp(ivec2(_9491) + ivec2(-1), ivec2(0), ivec2(_9480));
                                                float _12901;
                                                do
                                                {
                                                    if (_12885 == 0u)
                                                    {
                                                        _12901 = texelFetch(CsmMap0, ivec3(_9561, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 1u)
                                                    {
                                                        _12901 = texelFetch(CsmMap1, ivec3(_9561, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 2u)
                                                    {
                                                        _12901 = texelFetch(CsmMap2, ivec3(_9561, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12901 = texelFetch(CsmMap3, ivec3(_9561, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15790 = clamp(ivec2(_9491) + ivec2(0, -1), ivec2(0), ivec2(_9480));
                                                float _15851;
                                                do
                                                {
                                                    if (_12885 == 0u)
                                                    {
                                                        _15851 = texelFetch(CsmMap0, ivec3(_15790, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 1u)
                                                    {
                                                        _15851 = texelFetch(CsmMap1, ivec3(_15790, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 2u)
                                                    {
                                                        _15851 = texelFetch(CsmMap2, ivec3(_15790, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15851 = texelFetch(CsmMap3, ivec3(_15790, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15870 = clamp(ivec2(_9491) + ivec2(1, -1), ivec2(0), ivec2(_9480));
                                                float _15931;
                                                do
                                                {
                                                    if (_12885 == 0u)
                                                    {
                                                        _15931 = texelFetch(CsmMap0, ivec3(_15870, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 1u)
                                                    {
                                                        _15931 = texelFetch(CsmMap1, ivec3(_15870, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 2u)
                                                    {
                                                        _15931 = texelFetch(CsmMap2, ivec3(_15870, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15931 = texelFetch(CsmMap3, ivec3(_15870, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15954 = clamp(ivec2(_9491) + ivec2(-1, 0), ivec2(0), ivec2(_9480));
                                                float _16015;
                                                do
                                                {
                                                    if (_12885 == 0u)
                                                    {
                                                        _16015 = texelFetch(CsmMap0, ivec3(_15954, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 1u)
                                                    {
                                                        _16015 = texelFetch(CsmMap1, ivec3(_15954, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 2u)
                                                    {
                                                        _16015 = texelFetch(CsmMap2, ivec3(_15954, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16015 = texelFetch(CsmMap3, ivec3(_15954, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16032 = clamp(ivec2(_9491), ivec2(0), ivec2(_9480));
                                                float _16093;
                                                do
                                                {
                                                    if (_12885 == 0u)
                                                    {
                                                        _16093 = texelFetch(CsmMap0, ivec3(_16032, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 1u)
                                                    {
                                                        _16093 = texelFetch(CsmMap1, ivec3(_16032, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 2u)
                                                    {
                                                        _16093 = texelFetch(CsmMap2, ivec3(_16032, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16093 = texelFetch(CsmMap3, ivec3(_16032, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16110 = clamp(ivec2(_9491) + ivec2(1, 0), ivec2(0), ivec2(_9480));
                                                float _16171;
                                                do
                                                {
                                                    if (_12885 == 0u)
                                                    {
                                                        _16171 = texelFetch(CsmMap0, ivec3(_16110, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 1u)
                                                    {
                                                        _16171 = texelFetch(CsmMap1, ivec3(_16110, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 2u)
                                                    {
                                                        _16171 = texelFetch(CsmMap2, ivec3(_16110, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16171 = texelFetch(CsmMap3, ivec3(_16110, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16197 = clamp(ivec2(_9491) + ivec2(-1, 1), ivec2(0), ivec2(_9480));
                                                float _16258;
                                                do
                                                {
                                                    if (_12885 == 0u)
                                                    {
                                                        _16258 = texelFetch(CsmMap0, ivec3(_16197, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 1u)
                                                    {
                                                        _16258 = texelFetch(CsmMap1, ivec3(_16197, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 2u)
                                                    {
                                                        _16258 = texelFetch(CsmMap2, ivec3(_16197, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16258 = texelFetch(CsmMap3, ivec3(_16197, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16275 = clamp(ivec2(_9491) + ivec2(0, 1), ivec2(0), ivec2(_9480));
                                                float _16336;
                                                do
                                                {
                                                    if (_12885 == 0u)
                                                    {
                                                        _16336 = texelFetch(CsmMap0, ivec3(_16275, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 1u)
                                                    {
                                                        _16336 = texelFetch(CsmMap1, ivec3(_16275, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 2u)
                                                    {
                                                        _16336 = texelFetch(CsmMap2, ivec3(_16275, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16336 = texelFetch(CsmMap3, ivec3(_16275, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16353 = clamp(ivec2(_9491) + ivec2(1), ivec2(0), ivec2(_9480));
                                                float _16414;
                                                do
                                                {
                                                    if (_12885 == 0u)
                                                    {
                                                        _16414 = texelFetch(CsmMap0, ivec3(_16353, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 1u)
                                                    {
                                                        _16414 = texelFetch(CsmMap1, ivec3(_16353, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12885 == 2u)
                                                    {
                                                        _16414 = texelFetch(CsmMap2, ivec3(_16353, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16414 = texelFetch(CsmMap3, ivec3(_16353, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16418 = (((((((((_9394[0] * _9395[0]) * float(_9464 <= _12901)) + ((_9394[1] * _9395[0]) * float(_9464 <= _15851))) + ((_9394[2] * _9395[0]) * float(_9464 <= _15931))) + ((_9394[0] * _9395[1]) * float(_9464 <= _16015))) + ((_9394[1] * _9395[1]) * float(_9464 <= _16093))) + ((_9394[2] * _9395[1]) * float(_9464 <= _16171))) + ((_9394[0] * _9395[2]) * float(_9464 <= _16258))) + ((_9394[1] * _9395[2]) * float(_9464 <= _16336))) + ((_9394[2] * _9395[2]) * float(_9464 <= _16414));
                                                _12896 = _16418;
                                            }
                                            else
                                            {
                                                float _12898;
                                                if (_780.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9592 = floor(_9483);
                                                    vec2 _9402 = _9483 - _9592;
                                                    ivec2 _9614 = clamp(ivec2(_9592), ivec2(0), ivec2(_9480));
                                                    float _12890;
                                                    do
                                                    {
                                                        if (_12885 == 0u)
                                                        {
                                                            _12890 = texelFetch(CsmMap0, ivec3(_9614, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 1u)
                                                        {
                                                            _12890 = texelFetch(CsmMap1, ivec3(_9614, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 2u)
                                                        {
                                                            _12890 = texelFetch(CsmMap2, ivec3(_9614, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12890 = texelFetch(CsmMap3, ivec3(_9614, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16434 = clamp(ivec2(_9592) + ivec2(1, 0), ivec2(0), ivec2(_9480));
                                                    float _16505;
                                                    do
                                                    {
                                                        if (_12885 == 0u)
                                                        {
                                                            _16505 = texelFetch(CsmMap0, ivec3(_16434, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 1u)
                                                        {
                                                            _16505 = texelFetch(CsmMap1, ivec3(_16434, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 2u)
                                                        {
                                                            _16505 = texelFetch(CsmMap2, ivec3(_16434, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16505 = texelFetch(CsmMap3, ivec3(_16434, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16526 = clamp(ivec2(_9592) + ivec2(0, 1), ivec2(0), ivec2(_9480));
                                                    float _16597;
                                                    do
                                                    {
                                                        if (_12885 == 0u)
                                                        {
                                                            _16597 = texelFetch(CsmMap0, ivec3(_16526, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 1u)
                                                        {
                                                            _16597 = texelFetch(CsmMap1, ivec3(_16526, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 2u)
                                                        {
                                                            _16597 = texelFetch(CsmMap2, ivec3(_16526, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16597 = texelFetch(CsmMap3, ivec3(_16526, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16612 = clamp(ivec2(_9592) + ivec2(1), ivec2(0), ivec2(_9480));
                                                    float _16683;
                                                    do
                                                    {
                                                        if (_12885 == 0u)
                                                        {
                                                            _16683 = texelFetch(CsmMap0, ivec3(_16612, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 1u)
                                                        {
                                                            _16683 = texelFetch(CsmMap1, ivec3(_16612, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 2u)
                                                        {
                                                            _16683 = texelFetch(CsmMap2, ivec3(_16612, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16683 = texelFetch(CsmMap3, ivec3(_16612, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12898 = (((((1.0 - _9402.x) * (1.0 - _9402.y)) * float(_9464 <= _12890)) + ((_9402.x * (1.0 - _9402.y)) * float(_9464 <= _16505))) + (((1.0 - _9402.x) * _9402.y) * float(_9464 <= _16597))) + ((_9402.x * _9402.y) * float(_9464 <= _16683));
                                                }
                                                else
                                                {
                                                    ivec2 _9656 = clamp(ivec2(floor(_9477)), ivec2(0), ivec2(_9480));
                                                    float _12886;
                                                    do
                                                    {
                                                        if (_12885 == 0u)
                                                        {
                                                            _12886 = texelFetch(CsmMap0, ivec3(_9656, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 1u)
                                                        {
                                                            _12886 = texelFetch(CsmMap1, ivec3(_9656, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12885 == 2u)
                                                        {
                                                            _12886 = texelFetch(CsmMap2, ivec3(_9656, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12886 = texelFetch(CsmMap3, ivec3(_9656, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12898 = float(_9464 <= _12886);
                                                }
                                                _12896 = _12898;
                                            }
                                            _12905 = _12896;
                                            break;
                                        } while(false);
                                        float _9343 = _780.Csm.blendFraction * (_780.Csm.cascades[_12885].splitFar - _780.Csm.cascades[_12885].splitNear);
                                        float _12936;
                                        if ((((_12885 + 1u) < _780.Csm.cascadeCount) && (_9343 > 0.0)) && (i_viewDepth > (_780.Csm.cascades[_12885].splitFar - _9343)))
                                        {
                                            uint _9371 = _12885 + 1u;
                                            float _12935;
                                            do
                                            {
                                                vec4 _9944 = vec4(i_worldPos + (_12686 * (_780.Csm.normalBias * _780.Csm.cascades[_9371].texelWorldSize)), 1.0) * _780.Csm.cascades[_9371].viewProj;
                                                vec3 _9885 = _9944.xyz;
                                                if (any(greaterThan(abs(_9944.xy), vec2(1.0))) || (_9885.z > 1.0))
                                                {
                                                    _12935 = 1.0;
                                                    break;
                                                }
                                                float _9964 = _9885.z - (_780.Csm.depthBias / _780.Csm.cascades[_9371].depthRange);
                                                vec2 _9977 = vec2((_9885.x * 0.5) + 0.5, 0.5 - (_9885.y * 0.5)) * _780.Csm.shadowMapSize;
                                                int _9980 = int(_780.Csm.shadowMapSize) - 1;
                                                vec2 _9983 = _9977 - vec2(0.5);
                                                float _12926;
                                                if (_780.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9991 = floor(_9977);
                                                    vec2 _9893 = _9983 - _9991;
                                                    float _9894[3] = float[]((0.5 * (0.5 - _9893.x)) * (0.5 - _9893.x), 0.75 - (_9893.x * _9893.x), (0.5 * (0.5 + _9893.x)) * (0.5 + _9893.x));
                                                    float _9895[3] = float[]((0.5 * (0.5 - _9893.y)) * (0.5 - _9893.y), 0.75 - (_9893.y * _9893.y), (0.5 * (0.5 + _9893.y)) * (0.5 + _9893.y));
                                                    ivec2 _10061 = clamp(ivec2(_9991) + ivec2(-1), ivec2(0), ivec2(_9980));
                                                    float _12931;
                                                    do
                                                    {
                                                        if (_9371 == 0u)
                                                        {
                                                            _12931 = texelFetch(CsmMap0, ivec3(_10061, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 1u)
                                                        {
                                                            _12931 = texelFetch(CsmMap1, ivec3(_10061, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 2u)
                                                        {
                                                            _12931 = texelFetch(CsmMap2, ivec3(_10061, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12931 = texelFetch(CsmMap3, ivec3(_10061, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14875 = clamp(ivec2(_9991) + ivec2(0, -1), ivec2(0), ivec2(_9980));
                                                    float _14936;
                                                    do
                                                    {
                                                        if (_9371 == 0u)
                                                        {
                                                            _14936 = texelFetch(CsmMap0, ivec3(_14875, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 1u)
                                                        {
                                                            _14936 = texelFetch(CsmMap1, ivec3(_14875, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 2u)
                                                        {
                                                            _14936 = texelFetch(CsmMap2, ivec3(_14875, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14936 = texelFetch(CsmMap3, ivec3(_14875, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14955 = clamp(ivec2(_9991) + ivec2(1, -1), ivec2(0), ivec2(_9980));
                                                    float _15016;
                                                    do
                                                    {
                                                        if (_9371 == 0u)
                                                        {
                                                            _15016 = texelFetch(CsmMap0, ivec3(_14955, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 1u)
                                                        {
                                                            _15016 = texelFetch(CsmMap1, ivec3(_14955, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 2u)
                                                        {
                                                            _15016 = texelFetch(CsmMap2, ivec3(_14955, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15016 = texelFetch(CsmMap3, ivec3(_14955, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15039 = clamp(ivec2(_9991) + ivec2(-1, 0), ivec2(0), ivec2(_9980));
                                                    float _15100;
                                                    do
                                                    {
                                                        if (_9371 == 0u)
                                                        {
                                                            _15100 = texelFetch(CsmMap0, ivec3(_15039, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 1u)
                                                        {
                                                            _15100 = texelFetch(CsmMap1, ivec3(_15039, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 2u)
                                                        {
                                                            _15100 = texelFetch(CsmMap2, ivec3(_15039, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15100 = texelFetch(CsmMap3, ivec3(_15039, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15117 = clamp(ivec2(_9991), ivec2(0), ivec2(_9980));
                                                    float _15178;
                                                    do
                                                    {
                                                        if (_9371 == 0u)
                                                        {
                                                            _15178 = texelFetch(CsmMap0, ivec3(_15117, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 1u)
                                                        {
                                                            _15178 = texelFetch(CsmMap1, ivec3(_15117, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 2u)
                                                        {
                                                            _15178 = texelFetch(CsmMap2, ivec3(_15117, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15178 = texelFetch(CsmMap3, ivec3(_15117, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15195 = clamp(ivec2(_9991) + ivec2(1, 0), ivec2(0), ivec2(_9980));
                                                    float _15256;
                                                    do
                                                    {
                                                        if (_9371 == 0u)
                                                        {
                                                            _15256 = texelFetch(CsmMap0, ivec3(_15195, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 1u)
                                                        {
                                                            _15256 = texelFetch(CsmMap1, ivec3(_15195, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 2u)
                                                        {
                                                            _15256 = texelFetch(CsmMap2, ivec3(_15195, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15256 = texelFetch(CsmMap3, ivec3(_15195, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15282 = clamp(ivec2(_9991) + ivec2(-1, 1), ivec2(0), ivec2(_9980));
                                                    float _15343;
                                                    do
                                                    {
                                                        if (_9371 == 0u)
                                                        {
                                                            _15343 = texelFetch(CsmMap0, ivec3(_15282, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 1u)
                                                        {
                                                            _15343 = texelFetch(CsmMap1, ivec3(_15282, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 2u)
                                                        {
                                                            _15343 = texelFetch(CsmMap2, ivec3(_15282, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15343 = texelFetch(CsmMap3, ivec3(_15282, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15360 = clamp(ivec2(_9991) + ivec2(0, 1), ivec2(0), ivec2(_9980));
                                                    float _15421;
                                                    do
                                                    {
                                                        if (_9371 == 0u)
                                                        {
                                                            _15421 = texelFetch(CsmMap0, ivec3(_15360, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 1u)
                                                        {
                                                            _15421 = texelFetch(CsmMap1, ivec3(_15360, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 2u)
                                                        {
                                                            _15421 = texelFetch(CsmMap2, ivec3(_15360, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15421 = texelFetch(CsmMap3, ivec3(_15360, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15438 = clamp(ivec2(_9991) + ivec2(1), ivec2(0), ivec2(_9980));
                                                    float _15499;
                                                    do
                                                    {
                                                        if (_9371 == 0u)
                                                        {
                                                            _15499 = texelFetch(CsmMap0, ivec3(_15438, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 1u)
                                                        {
                                                            _15499 = texelFetch(CsmMap1, ivec3(_15438, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9371 == 2u)
                                                        {
                                                            _15499 = texelFetch(CsmMap2, ivec3(_15438, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15499 = texelFetch(CsmMap3, ivec3(_15438, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15503 = (((((((((_9894[0] * _9895[0]) * float(_9964 <= _12931)) + ((_9894[1] * _9895[0]) * float(_9964 <= _14936))) + ((_9894[2] * _9895[0]) * float(_9964 <= _15016))) + ((_9894[0] * _9895[1]) * float(_9964 <= _15100))) + ((_9894[1] * _9895[1]) * float(_9964 <= _15178))) + ((_9894[2] * _9895[1]) * float(_9964 <= _15256))) + ((_9894[0] * _9895[2]) * float(_9964 <= _15343))) + ((_9894[1] * _9895[2]) * float(_9964 <= _15421))) + ((_9894[2] * _9895[2]) * float(_9964 <= _15499));
                                                    _12926 = _15503;
                                                }
                                                else
                                                {
                                                    float _12928;
                                                    if (_780.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10092 = floor(_9983);
                                                        vec2 _9902 = _9983 - _10092;
                                                        ivec2 _10114 = clamp(ivec2(_10092), ivec2(0), ivec2(_9980));
                                                        float _12920;
                                                        do
                                                        {
                                                            if (_9371 == 0u)
                                                            {
                                                                _12920 = texelFetch(CsmMap0, ivec3(_10114, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 1u)
                                                            {
                                                                _12920 = texelFetch(CsmMap1, ivec3(_10114, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 2u)
                                                            {
                                                                _12920 = texelFetch(CsmMap2, ivec3(_10114, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12920 = texelFetch(CsmMap3, ivec3(_10114, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15519 = clamp(ivec2(_10092) + ivec2(1, 0), ivec2(0), ivec2(_9980));
                                                        float _15590;
                                                        do
                                                        {
                                                            if (_9371 == 0u)
                                                            {
                                                                _15590 = texelFetch(CsmMap0, ivec3(_15519, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 1u)
                                                            {
                                                                _15590 = texelFetch(CsmMap1, ivec3(_15519, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 2u)
                                                            {
                                                                _15590 = texelFetch(CsmMap2, ivec3(_15519, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15590 = texelFetch(CsmMap3, ivec3(_15519, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15611 = clamp(ivec2(_10092) + ivec2(0, 1), ivec2(0), ivec2(_9980));
                                                        float _15682;
                                                        do
                                                        {
                                                            if (_9371 == 0u)
                                                            {
                                                                _15682 = texelFetch(CsmMap0, ivec3(_15611, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 1u)
                                                            {
                                                                _15682 = texelFetch(CsmMap1, ivec3(_15611, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 2u)
                                                            {
                                                                _15682 = texelFetch(CsmMap2, ivec3(_15611, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15682 = texelFetch(CsmMap3, ivec3(_15611, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15697 = clamp(ivec2(_10092) + ivec2(1), ivec2(0), ivec2(_9980));
                                                        float _15768;
                                                        do
                                                        {
                                                            if (_9371 == 0u)
                                                            {
                                                                _15768 = texelFetch(CsmMap0, ivec3(_15697, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 1u)
                                                            {
                                                                _15768 = texelFetch(CsmMap1, ivec3(_15697, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 2u)
                                                            {
                                                                _15768 = texelFetch(CsmMap2, ivec3(_15697, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15768 = texelFetch(CsmMap3, ivec3(_15697, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12928 = (((((1.0 - _9902.x) * (1.0 - _9902.y)) * float(_9964 <= _12920)) + ((_9902.x * (1.0 - _9902.y)) * float(_9964 <= _15590))) + (((1.0 - _9902.x) * _9902.y) * float(_9964 <= _15682))) + ((_9902.x * _9902.y) * float(_9964 <= _15768));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10156 = clamp(ivec2(floor(_9977)), ivec2(0), ivec2(_9980));
                                                        float _12916;
                                                        do
                                                        {
                                                            if (_9371 == 0u)
                                                            {
                                                                _12916 = texelFetch(CsmMap0, ivec3(_10156, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 1u)
                                                            {
                                                                _12916 = texelFetch(CsmMap1, ivec3(_10156, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9371 == 2u)
                                                            {
                                                                _12916 = texelFetch(CsmMap2, ivec3(_10156, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12916 = texelFetch(CsmMap3, ivec3(_10156, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12928 = float(_9964 <= _12916);
                                                    }
                                                    _12926 = _12928;
                                                }
                                                _12935 = _12926;
                                                break;
                                            } while(false);
                                            _12936 = mix(_12905, _12935, clamp((i_viewDepth - (_780.Csm.cascades[_12885].splitFar - _9343)) / _9343, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12936 = _12905;
                                        }
                                        _12937 = _12936;
                                        break;
                                    } while(false);
                                    _12938 = _12937;
                                    break;
                                } while(false);
                                vec3 _5227 = -_1620.SunLight.direction;
                                vec3 _5234 = (_1620.SunLight.color * _1620.SunLight.intensity) * ((_4806 > 0.5) ? _12938 : 1.0);
                                vec3 _12987;
                                if (_5186 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10448 = (_12686 * _5192) - _1620.SunLight.direction;
                                    float _10451 = dot(_10448, _10448);
                                    vec3 _10457 = _10448 * inversesqrt(_10451);
                                    bvec3 _10459 = bvec3(_10451 > 9.9999999392252902907785028219223e-09);
                                    _12987 = ((((_5234 * _12688) * _5183) * pow(clamp(dot(_4913, -vec3(_10459.x ? _10457.x : _5227.x, _10459.y ? _10457.y : _5227.y, _10459.z ? _10457.z : _5227.z)), 0.0, 1.0), max(_5195, 0.5))) * max(_5186, 0.0)) * exp(-max(_5189, 0.0));
                                }
                                else
                                {
                                    _12987 = vec3(0.0);
                                }
                                float _10415 = dot(_12686, _5227);
                                _13015 = _12987 + ((((_5234 * _12688) * _5183) * ((max(0.0, (_10415 + _5200) / (1.0 + _5200)) - max(0.0, _10415)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _13015 = vec3(0.0);
                            }
                            uvec3 _10488 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1673.ClusterGridData.tileSizePx)), uvec2(_1673.ClusterGridData.gridX - 1u, _1673.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1673.ClusterGridData.zNear)) * _1673.ClusterGridData.sliceScale) + _1673.ClusterGridData.sliceBias), 0.0, float(_1673.ClusterGridData.gridZ - 1u))));
                            uint _10554 = (_10488.x + (_10488.y * _1673.ClusterGridData.gridX)) + ((_10488.z * _1673.ClusterGridData.gridX) * _1673.ClusterGridData.gridY);
                            vec3 _13014;
                            _13014 = _13015;
                            mat4 _12303[6];
                            mat4 _12313[6];
                            vec3 _13463;
                            for (uint _13013 = 0u; _13013 < LightGrid_1._data[_10554].count; _13014 = _13463, _13013++)
                            {
                                uint _5303 = LightGrid_1._data[_10554].offset + _13013;
                                if (LightIndexList_1._data[_5303] < _1673.ClusterGridData.numPointLights)
                                {
                                    vec3 _5333 = PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].position - i_worldPos;
                                    float _5335 = length(_5333);
                                    vec3 _5340 = _5333 / vec3(max(_5335, 9.9999997473787516355514526367188e-05));
                                    float _10562 = _5335 / PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].radius;
                                    float _10565 = _10562 * _10562;
                                    float _10570 = clamp(1.0 - (_10565 * _10565), 0.0, 1.0);
                                    float _10578 = (_10570 * _10570) / max(_5335 * _5335, 9.9999997473787516355514526367188e-05);
                                    vec3 _13464;
                                    if (_10578 > 0.0)
                                    {
                                        float _13100;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].flags & 8u) == 0u)
                                            {
                                                _13100 = 1.0;
                                                break;
                                            }
                                            float _13099;
                                            do
                                            {
                                                if (_4806 < 0.5)
                                                {
                                                    _13099 = 1.0;
                                                    break;
                                                }
                                                vec4 _12311 = _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].posType;
                                                vec4 _12312 = _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].params;
                                                _12313[0] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[0u]);
                                                _12313[1] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[1u]);
                                                _12313[2] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[2u]);
                                                _12313[3] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[3u]);
                                                _12313[4] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[4u]);
                                                _12313[5] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].vp[5u]);
                                                float _10662 = length(i_worldPos - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].posType.xyz);
                                                float _10672 = dot(_12686, i_worldPos - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].posType.xyz) / max(_10662, 9.9999997473787516355514526367188e-05);
                                                vec3 _10690 = i_worldPos + (_12686 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10662) / _12312.z) * sqrt(clamp(1.0 - (_10672 * _10672), 0.0, 1.0)))));
                                                vec3 _10695 = _10690 - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex].posType.xyz;
                                                vec3 _10606 = _10695;
                                                uint _13088;
                                                if (_12311.w < 0.5)
                                                {
                                                    vec3 _10608 = abs(_10695);
                                                    uint _13089;
                                                    if ((_10608.x >= _10608.y) && (_10608.x >= _10608.z))
                                                    {
                                                        _13089 = (_10606.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13090;
                                                        if (_10608.y >= _10608.z)
                                                        {
                                                            _13090 = (_10606.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13090 = (_10606.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13089 = _13090;
                                                    }
                                                    _13088 = _13089;
                                                }
                                                else
                                                {
                                                    _13088 = 0u;
                                                }
                                                if (_13088 >= uint(_12312.y))
                                                {
                                                    _13099 = 1.0;
                                                    break;
                                                }
                                                vec4 _10609 = vec4(_10690, 1.0) * _12313[_13088];
                                                if (_10609.w <= _12312.x)
                                                {
                                                    _13099 = 1.0;
                                                    break;
                                                }
                                                float _10764 = _10609.x / _10609.w;
                                                float _10769 = _10609.y / _10609.w;
                                                if ((_12311.w >= 0.5) && ((abs(_10764) > 1.0) || (abs(_10769) > 1.0)))
                                                {
                                                    _13099 = 1.0;
                                                    break;
                                                }
                                                int _10789 = int(_12312.z);
                                                int _10801 = clamp(int(roundEven((((clamp(_10764, -1.0, 1.0) * 0.5) + 0.5) * float(_10789)) - 0.5)), 0, _10789 - 1);
                                                int _10813 = clamp(int(roundEven(((0.5 - (clamp(_10769, -1.0, 1.0) * 0.5)) * float(_10789)) - 0.5)), 0, _10789 - 1);
                                                int _10817 = int(_13088) * _10789;
                                                int _10821 = (_10817 + _10789) - 1;
                                                float _10826 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10609.w);
                                                int _10848 = clamp(_10801 + (-1), 0, _10789 - 1);
                                                int _10860 = clamp(clamp(_10813 + (-1), 0, _10789 - 1) + _10817, _10817, _10821);
                                                float _13095;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _13095 = texelFetch(PointShadowMap0, ivec3(_10848, _10860, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _13095 = texelFetch(PointShadowMap1, ivec3(_10848, _10860, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _13095 = texelFetch(PointShadowMap2, ivec3(_10848, _10860, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13095 = texelFetch(PointShadowMap3, ivec3(_10848, _10860, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14215 = clamp(_10801, 0, _10789 - 1);
                                                int _14220 = clamp(clamp(_10813 + (-1), 0, _10789 - 1) + _10817, _10817, _10821);
                                                float _14277;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14277 = texelFetch(PointShadowMap0, ivec3(_14215, _14220, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14277 = texelFetch(PointShadowMap1, ivec3(_14215, _14220, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14277 = texelFetch(PointShadowMap2, ivec3(_14215, _14220, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14277 = texelFetch(PointShadowMap3, ivec3(_14215, _14220, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14296 = clamp(_10801 + 1, 0, _10789 - 1);
                                                int _14301 = clamp(clamp(_10813 + (-1), 0, _10789 - 1) + _10817, _10817, _10821);
                                                float _14358;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14358 = texelFetch(PointShadowMap0, ivec3(_14296, _14301, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14358 = texelFetch(PointShadowMap1, ivec3(_14296, _14301, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14358 = texelFetch(PointShadowMap2, ivec3(_14296, _14301, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14358 = texelFetch(PointShadowMap3, ivec3(_14296, _14301, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14383 = clamp(_10801 + (-1), 0, _10789 - 1);
                                                int _14388 = clamp(clamp(_10813, 0, _10789 - 1) + _10817, _10817, _10821);
                                                float _14445;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14445 = texelFetch(PointShadowMap0, ivec3(_14383, _14388, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14445 = texelFetch(PointShadowMap1, ivec3(_14383, _14388, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14445 = texelFetch(PointShadowMap2, ivec3(_14383, _14388, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14445 = texelFetch(PointShadowMap3, ivec3(_14383, _14388, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14462 = clamp(_10801, 0, _10789 - 1);
                                                int _14467 = clamp(clamp(_10813, 0, _10789 - 1) + _10817, _10817, _10821);
                                                float _14524;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14524 = texelFetch(PointShadowMap0, ivec3(_14462, _14467, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14524 = texelFetch(PointShadowMap1, ivec3(_14462, _14467, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14524 = texelFetch(PointShadowMap2, ivec3(_14462, _14467, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14524 = texelFetch(PointShadowMap3, ivec3(_14462, _14467, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14541 = clamp(_10801 + 1, 0, _10789 - 1);
                                                int _14546 = clamp(clamp(_10813, 0, _10789 - 1) + _10817, _10817, _10821);
                                                float _14603;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14603 = texelFetch(PointShadowMap0, ivec3(_14541, _14546, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14603 = texelFetch(PointShadowMap1, ivec3(_14541, _14546, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14603 = texelFetch(PointShadowMap2, ivec3(_14541, _14546, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14603 = texelFetch(PointShadowMap3, ivec3(_14541, _14546, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14631 = clamp(_10801 + (-1), 0, _10789 - 1);
                                                int _14636 = clamp(clamp(_10813 + 1, 0, _10789 - 1) + _10817, _10817, _10821);
                                                float _14693;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14693 = texelFetch(PointShadowMap0, ivec3(_14631, _14636, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14693 = texelFetch(PointShadowMap1, ivec3(_14631, _14636, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14693 = texelFetch(PointShadowMap2, ivec3(_14631, _14636, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14693 = texelFetch(PointShadowMap3, ivec3(_14631, _14636, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14710 = clamp(_10801, 0, _10789 - 1);
                                                int _14715 = clamp(clamp(_10813 + 1, 0, _10789 - 1) + _10817, _10817, _10821);
                                                float _14772;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14772 = texelFetch(PointShadowMap0, ivec3(_14710, _14715, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14772 = texelFetch(PointShadowMap1, ivec3(_14710, _14715, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14772 = texelFetch(PointShadowMap2, ivec3(_14710, _14715, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14772 = texelFetch(PointShadowMap3, ivec3(_14710, _14715, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14789 = clamp(_10801 + 1, 0, _10789 - 1);
                                                int _14794 = clamp(clamp(_10813 + 1, 0, _10789 - 1) + _10817, _10817, _10821);
                                                float _14851;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 0u)
                                                    {
                                                        _14851 = texelFetch(PointShadowMap0, ivec3(_14789, _14794, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 1u)
                                                    {
                                                        _14851 = texelFetch(PointShadowMap1, ivec3(_14789, _14794, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].shadowIndex == 2u)
                                                    {
                                                        _14851 = texelFetch(PointShadowMap2, ivec3(_14789, _14794, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14851 = texelFetch(PointShadowMap3, ivec3(_14789, _14794, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13099 = ((((((((float(_13095 >= (_10609.w - _10826)) + ((_14277 >= (_10609.w - _10826)) ? 2.0 : 0.0)) + float(_14358 >= (_10609.w - _10826))) + ((_14445 >= (_10609.w - _10826)) ? 2.0 : 0.0)) + ((_14524 >= (_10609.w - _10826)) ? 4.0 : 0.0)) + ((_14603 >= (_10609.w - _10826)) ? 2.0 : 0.0)) + float(_14693 >= (_10609.w - _10826))) + ((_14772 >= (_10609.w - _10826)) ? 2.0 : 0.0)) + float(_14851 >= (_10609.w - _10826))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13100 = _13099;
                                            break;
                                        } while(false);
                                        vec3 _5371 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5303]].intensity) * _10578) * (((_5186 > 0.001000000047497451305389404296875) && (_4806 > 0.5)) ? _13100 : 1.0);
                                        vec3 _13117;
                                        if (_5186 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11028 = _5340 + (_12686 * _5192);
                                            float _11031 = dot(_11028, _11028);
                                            vec3 _11037 = _11028 * inversesqrt(_11031);
                                            bvec3 _11039 = bvec3(_11031 > 9.9999999392252902907785028219223e-09);
                                            _13117 = ((((_5371 * _12688) * _5183) * pow(clamp(dot(_4913, -vec3(_11039.x ? _11037.x : _5340.x, _11039.y ? _11037.y : _5340.y, _11039.z ? _11037.z : _5340.z)), 0.0, 1.0), max(_5195, 0.5))) * max(_5186, 0.0)) * exp(-max(_5189, 0.0));
                                        }
                                        else
                                        {
                                            _13117 = vec3(0.0);
                                        }
                                        float _10995 = dot(_12686, _5340);
                                        _13464 = _13014 + (_13117 + ((((_5371 * _12688) * _5183) * ((max(0.0, (_10995 + _5200) / (1.0 + _5200)) - max(0.0, _10995)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13464 = _13014;
                                    }
                                    _13463 = _13464;
                                }
                                else
                                {
                                    uint _5390 = LightIndexList_1._data[_5303] - _1673.ClusterGridData.numPointLights;
                                    vec3 _5417 = SpotLightsBuffer_1._data[_5390].position - i_worldPos;
                                    float _5419 = length(_5417);
                                    vec3 _5424 = _5417 / vec3(max(_5419, 9.9999997473787516355514526367188e-05));
                                    float _11071 = _5419 / SpotLightsBuffer_1._data[_5390].radius;
                                    float _11074 = _11071 * _11071;
                                    float _11079 = clamp(1.0 - (_11074 * _11074), 0.0, 1.0);
                                    float _11096 = clamp((dot(-_5424, SpotLightsBuffer_1._data[_5390].direction) * SpotLightsBuffer_1._data[_5390].spotScale) + SpotLightsBuffer_1._data[_5390].spotOffset, 0.0, 1.0);
                                    float _5440 = ((_11079 * _11079) / max(_5419 * _5419, 9.9999997473787516355514526367188e-05)) * (_11096 * _11096);
                                    vec3 _13465;
                                    if (_5440 > 0.0)
                                    {
                                        float _13058;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5390].flags & 8u) == 0u)
                                            {
                                                _13058 = 1.0;
                                                break;
                                            }
                                            float _13057;
                                            do
                                            {
                                                if (_4806 < 0.5)
                                                {
                                                    _13057 = 1.0;
                                                    break;
                                                }
                                                vec4 _12301 = _1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].posType;
                                                vec4 _12302 = _1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].params;
                                                _12303[0] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[0u]);
                                                _12303[1] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[1u]);
                                                _12303[2] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[2u]);
                                                _12303[3] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[3u]);
                                                _12303[4] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[4u]);
                                                _12303[5] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].vp[5u]);
                                                float _11183 = length(i_worldPos - _1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].posType.xyz);
                                                float _11193 = dot(_12686, i_worldPos - _1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].posType.xyz) / max(_11183, 9.9999997473787516355514526367188e-05);
                                                vec3 _11211 = i_worldPos + (_12686 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11183) / _12302.z) * sqrt(clamp(1.0 - (_11193 * _11193), 0.0, 1.0)))));
                                                vec3 _11216 = _11211 - _1291.PointShadows[SpotLightsBuffer_1._data[_5390].shadowIndex].posType.xyz;
                                                vec3 _11127 = _11216;
                                                uint _13046;
                                                if (_12301.w < 0.5)
                                                {
                                                    vec3 _11129 = abs(_11216);
                                                    uint _13047;
                                                    if ((_11129.x >= _11129.y) && (_11129.x >= _11129.z))
                                                    {
                                                        _13047 = (_11127.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13048;
                                                        if (_11129.y >= _11129.z)
                                                        {
                                                            _13048 = (_11127.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13048 = (_11127.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13047 = _13048;
                                                    }
                                                    _13046 = _13047;
                                                }
                                                else
                                                {
                                                    _13046 = 0u;
                                                }
                                                if (_13046 >= uint(_12302.y))
                                                {
                                                    _13057 = 1.0;
                                                    break;
                                                }
                                                vec4 _11130 = vec4(_11211, 1.0) * _12303[_13046];
                                                if (_11130.w <= _12302.x)
                                                {
                                                    _13057 = 1.0;
                                                    break;
                                                }
                                                float _11285 = _11130.x / _11130.w;
                                                float _11290 = _11130.y / _11130.w;
                                                if ((_12301.w >= 0.5) && ((abs(_11285) > 1.0) || (abs(_11290) > 1.0)))
                                                {
                                                    _13057 = 1.0;
                                                    break;
                                                }
                                                int _11310 = int(_12302.z);
                                                int _11322 = clamp(int(roundEven((((clamp(_11285, -1.0, 1.0) * 0.5) + 0.5) * float(_11310)) - 0.5)), 0, _11310 - 1);
                                                int _11334 = clamp(int(roundEven(((0.5 - (clamp(_11290, -1.0, 1.0) * 0.5)) * float(_11310)) - 0.5)), 0, _11310 - 1);
                                                int _11338 = int(_13046) * _11310;
                                                int _11342 = (_11338 + _11310) - 1;
                                                float _11347 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11130.w);
                                                int _11369 = clamp(_11322 + (-1), 0, _11310 - 1);
                                                int _11381 = clamp(clamp(_11334 + (-1), 0, _11310 - 1) + _11338, _11338, _11342);
                                                float _13053;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13053 = texelFetch(PointShadowMap0, ivec3(_11369, _11381, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13053 = texelFetch(PointShadowMap1, ivec3(_11369, _11381, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13053 = texelFetch(PointShadowMap2, ivec3(_11369, _11381, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13053 = texelFetch(PointShadowMap3, ivec3(_11369, _11381, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13557 = clamp(_11322, 0, _11310 - 1);
                                                int _13562 = clamp(clamp(_11334 + (-1), 0, _11310 - 1) + _11338, _11338, _11342);
                                                float _13619;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13619 = texelFetch(PointShadowMap0, ivec3(_13557, _13562, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13619 = texelFetch(PointShadowMap1, ivec3(_13557, _13562, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13619 = texelFetch(PointShadowMap2, ivec3(_13557, _13562, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13619 = texelFetch(PointShadowMap3, ivec3(_13557, _13562, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13638 = clamp(_11322 + 1, 0, _11310 - 1);
                                                int _13643 = clamp(clamp(_11334 + (-1), 0, _11310 - 1) + _11338, _11338, _11342);
                                                float _13700;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13700 = texelFetch(PointShadowMap0, ivec3(_13638, _13643, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13700 = texelFetch(PointShadowMap1, ivec3(_13638, _13643, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13700 = texelFetch(PointShadowMap2, ivec3(_13638, _13643, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13700 = texelFetch(PointShadowMap3, ivec3(_13638, _13643, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13725 = clamp(_11322 + (-1), 0, _11310 - 1);
                                                int _13730 = clamp(clamp(_11334, 0, _11310 - 1) + _11338, _11338, _11342);
                                                float _13787;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13787 = texelFetch(PointShadowMap0, ivec3(_13725, _13730, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13787 = texelFetch(PointShadowMap1, ivec3(_13725, _13730, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13787 = texelFetch(PointShadowMap2, ivec3(_13725, _13730, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13787 = texelFetch(PointShadowMap3, ivec3(_13725, _13730, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13804 = clamp(_11322, 0, _11310 - 1);
                                                int _13809 = clamp(clamp(_11334, 0, _11310 - 1) + _11338, _11338, _11342);
                                                float _13866;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13866 = texelFetch(PointShadowMap0, ivec3(_13804, _13809, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13866 = texelFetch(PointShadowMap1, ivec3(_13804, _13809, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13866 = texelFetch(PointShadowMap2, ivec3(_13804, _13809, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13866 = texelFetch(PointShadowMap3, ivec3(_13804, _13809, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13883 = clamp(_11322 + 1, 0, _11310 - 1);
                                                int _13888 = clamp(clamp(_11334, 0, _11310 - 1) + _11338, _11338, _11342);
                                                float _13945;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _13945 = texelFetch(PointShadowMap0, ivec3(_13883, _13888, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _13945 = texelFetch(PointShadowMap1, ivec3(_13883, _13888, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _13945 = texelFetch(PointShadowMap2, ivec3(_13883, _13888, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13945 = texelFetch(PointShadowMap3, ivec3(_13883, _13888, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13973 = clamp(_11322 + (-1), 0, _11310 - 1);
                                                int _13978 = clamp(clamp(_11334 + 1, 0, _11310 - 1) + _11338, _11338, _11342);
                                                float _14035;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _14035 = texelFetch(PointShadowMap0, ivec3(_13973, _13978, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _14035 = texelFetch(PointShadowMap1, ivec3(_13973, _13978, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _14035 = texelFetch(PointShadowMap2, ivec3(_13973, _13978, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14035 = texelFetch(PointShadowMap3, ivec3(_13973, _13978, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14052 = clamp(_11322, 0, _11310 - 1);
                                                int _14057 = clamp(clamp(_11334 + 1, 0, _11310 - 1) + _11338, _11338, _11342);
                                                float _14114;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _14114 = texelFetch(PointShadowMap0, ivec3(_14052, _14057, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _14114 = texelFetch(PointShadowMap1, ivec3(_14052, _14057, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _14114 = texelFetch(PointShadowMap2, ivec3(_14052, _14057, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14114 = texelFetch(PointShadowMap3, ivec3(_14052, _14057, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14131 = clamp(_11322 + 1, 0, _11310 - 1);
                                                int _14136 = clamp(clamp(_11334 + 1, 0, _11310 - 1) + _11338, _11338, _11342);
                                                float _14193;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 0u)
                                                    {
                                                        _14193 = texelFetch(PointShadowMap0, ivec3(_14131, _14136, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 1u)
                                                    {
                                                        _14193 = texelFetch(PointShadowMap1, ivec3(_14131, _14136, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5390].shadowIndex == 2u)
                                                    {
                                                        _14193 = texelFetch(PointShadowMap2, ivec3(_14131, _14136, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14193 = texelFetch(PointShadowMap3, ivec3(_14131, _14136, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13057 = ((((((((float(_13053 >= (_11130.w - _11347)) + ((_13619 >= (_11130.w - _11347)) ? 2.0 : 0.0)) + float(_13700 >= (_11130.w - _11347))) + ((_13787 >= (_11130.w - _11347)) ? 2.0 : 0.0)) + ((_13866 >= (_11130.w - _11347)) ? 4.0 : 0.0)) + ((_13945 >= (_11130.w - _11347)) ? 2.0 : 0.0)) + float(_14035 >= (_11130.w - _11347))) + ((_14114 >= (_11130.w - _11347)) ? 2.0 : 0.0)) + float(_14193 >= (_11130.w - _11347))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13058 = _13057;
                                            break;
                                        } while(false);
                                        vec3 _5467 = ((SpotLightsBuffer_1._data[_5390].color * SpotLightsBuffer_1._data[_5390].intensity) * _5440) * (((_5186 > 0.001000000047497451305389404296875) && (_4806 > 0.5)) ? _13058 : 1.0);
                                        vec3 _13078;
                                        if (_5186 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11549 = _5424 + (_12686 * _5192);
                                            float _11552 = dot(_11549, _11549);
                                            vec3 _11558 = _11549 * inversesqrt(_11552);
                                            bvec3 _11560 = bvec3(_11552 > 9.9999999392252902907785028219223e-09);
                                            _13078 = ((((_5467 * _12688) * _5183) * pow(clamp(dot(_4913, -vec3(_11560.x ? _11558.x : _5424.x, _11560.y ? _11558.y : _5424.y, _11560.z ? _11558.z : _5424.z)), 0.0, 1.0), max(_5195, 0.5))) * max(_5186, 0.0)) * exp(-max(_5189, 0.0));
                                        }
                                        else
                                        {
                                            _13078 = vec3(0.0);
                                        }
                                        float _11516 = dot(_12686, _5424);
                                        _13465 = _13014 + (_13078 + ((((_5467 * _12688) * _5183) * ((max(0.0, (_11516 + _5200) / (1.0 + _5200)) - max(0.0, _11516)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13465 = _13014;
                                    }
                                    _13463 = _13465;
                                }
                            }
                            _13153 = _5109 + (_13014 * _5203);
                        }
                        else
                        {
                            _13153 = _5109;
                        }
                        _13152 = _13153;
                    }
                    else
                    {
                        _13152 = _5109;
                    }
                    _13151 = _13152;
                }
                _13150 = _13151;
            }
            else
            {
                vec3 _13154;
                if (((i_sssH.w > 0.5) || ((_4735 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5512 = -_1620.SunLight.direction;
                    bvec3 _5513 = bvec3(_1610.Globals.hasSun != 0u);
                    vec3 _5522 = _1620.SunLight.color * _1620.SunLight.intensity;
                    bvec3 _5523 = bvec3(_1610.Globals.hasSun != 0u);
                    vec3 _12884;
                    do
                    {
                        float _11604 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11604 <= 0.001000000047497451305389404296875)
                        {
                            _12884 = _5109;
                            break;
                        }
                        float _11618 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11637 = clamp(min(clamp((dot(_12686, vec3(_5513.x ? _5512.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5513.y ? _5512.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5513.z ? _5512.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11618) / (1.0 + _11618), 0.0, 1.0), clamp(dot(_5109, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12688 * vec3(_5523.x ? _5522.x : vec3(1.0).x, _5523.y ? _5522.y : vec3(1.0).y, _5523.z ? _5522.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11618 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11645 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11637 * 2.0));
                        vec3 _11652 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11637 - 0.5) * 2.0));
                        bvec3 _11653 = bvec3(_11637 < 0.5);
                        vec3 _11654 = vec3(_11653.x ? _11645.x : _11652.x, _11653.y ? _11645.y : _11652.y, _11653.z ? _11645.z : _11652.z);
                        _12884 = mix(_5109, _5109 * (_11654 / vec3(max(dot(_11654, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11604));
                        break;
                    } while(false);
                    _13154 = _12884;
                }
                else
                {
                    _13154 = _5109;
                }
                _13150 = _13154;
            }
            _13149 = _13150;
        }
        else
        {
            _13149 = _5109;
        }
        vec3 _5551 = _13149 + i_emissive;
        vec3 _13272;
        if (_4742 == 1)
        {
            _13272 = _12688 + i_emissive;
        }
        else
        {
            vec3 _13273;
            if (_4742 == 2)
            {
                vec3 _5568 = -_1620.SunLight.direction;
                bvec3 _5569 = bvec3(_1610.Globals.hasSun != 0u);
                vec3 _5570 = vec3(_5569.x ? _5568.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5569.y ? _5568.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5569.z ? _5568.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5578 = _1620.SunLight.color * _1620.SunLight.intensity;
                bvec3 _5579 = bvec3(_1610.Globals.hasSun != 0u);
                float _11689 = clamp(dot(_12686, normalize(_4913 + _5570)), 0.0, 1.0);
                float _11707 = ((_11689 * _11689) * (-0.999997437000274658203125)) + 1.0;
                _13273 = _5551 + ((vec3(_5579.x ? _5578.x : vec3(1.0).x, _5579.y ? _5578.y : vec3(1.0).y, _5579.z ? _5578.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11707) * _11707, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12686, _4913), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12686, _5570), 0.0, 1.0));
            }
            else
            {
                vec3 _13274;
                if (_4742 == 3)
                {
                    vec3 _11728 = reflect(-_4913, _12686);
                    vec3 _11759 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11728.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11768 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11728.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11769 = bvec3(_11728.y >= 0.0);
                    vec3 _11777 = mix(vec3(0.07999999821186065673828125), _12688, vec3(0.85000002384185791015625));
                    _13274 = (_5551 * 0.3499999940395355224609375) + ((vec3(_11769.x ? _11759.x : _11768.x, _11769.y ? _11759.y : _11768.y, _11769.z ? _11759.z : _11768.z) * (_11777 + ((vec3(1.0) - _11777) * pow(clamp(1.0 - clamp(dot(_12686, _4913), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4942 * 0.75)));
                }
                else
                {
                    vec3 _13275;
                    if (_4742 == 4)
                    {
                        _13275 = (_12688 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12686, _4913), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13276;
                        if (_4742 == 5)
                        {
                            vec3 _5623 = -_1620.SunLight.direction;
                            bvec3 _5624 = bvec3(_1610.Globals.hasSun != 0u);
                            vec3 _5625 = vec3(_5624.x ? _5623.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5624.y ? _5623.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5624.z ? _5623.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5633 = _1620.SunLight.color * _1620.SunLight.intensity;
                            bvec3 _5634 = bvec3(_1610.Globals.hasSun != 0u);
                            vec3 _5635 = vec3(_5634.x ? _5633.x : vec3(1.0).x, _5634.y ? _5633.y : vec3(1.0).y, _5634.z ? _5633.z : vec3(1.0).z);
                            float _11831 = dot(_12686, _5625);
                            _13276 = ((((_12688 * _5635) * ((_11831 > 0.550000011920928955078125) ? 1.0 : ((_11831 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5635 * ((step(0.959999978542327880859375, clamp(dot(_12686, normalize(_4913 + _5625)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12686, _4913), 0.0, 1.0)) * 0.25)))) * _4962) + i_emissive;
                        }
                        else
                        {
                            vec3 _13277;
                            if (_4742 == 6)
                            {
                                vec3 _11880 = _12688 * 2.2000000476837158203125;
                                bvec3 _11881 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13277 = vec3(_11881.x ? i_emissive.x : _11880.x, _11881.y ? i_emissive.y : _11880.y, _11881.z ? i_emissive.z : _11880.z);
                            }
                            else
                            {
                                _13277 = _5551;
                            }
                            _13276 = _13277;
                        }
                        _13275 = _13276;
                    }
                    _13274 = _13275;
                }
                _13273 = _13274;
            }
            _13272 = _13273;
        }
        float _13289;
        if ((_4735 & 8388608u) != 0u)
        {
            _13289 = i_baseColor.w * _12680;
        }
        else
        {
            _13289 = i_baseColor.w;
        }
        vec3 _13287;
        if (_4747 > 0.0040000001899898052215576171875)
        {
            vec3 _5678 = -_1620.SunLight.direction;
            bvec3 _5679 = bvec3(_1610.Globals.hasSun != 0u);
            vec3 _5680 = vec3(_5679.x ? _5678.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5679.y ? _5678.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5679.z ? _5678.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5688 = _1620.SunLight.color * _1620.SunLight.intensity;
            bvec3 _5689 = bvec3(_1610.Globals.hasSun != 0u);
            float _11902 = clamp(dot(_12686, normalize(_4913 + _5680)), 0.0, 1.0);
            float _11920 = ((_11902 * _11902) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11941 = reflect(-_4913, _12686);
            vec3 _11972 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11941.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11981 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11941.y * (-2.5), 0.0, 1.0)));
            bvec3 _11982 = bvec3(_11941.y >= 0.0);
            _13287 = _13272 + ((((vec3(_5689.x ? _5688.x : vec3(1.0).x, _5689.y ? _5688.y : vec3(1.0).y, _5689.z ? _5688.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11920) * _11920, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12686, _4913), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12686, _5680), 0.0, 1.0)) + ((((vec3(_11982.x ? _11972.x : _11981.x, _11982.y ? _11972.y : _11981.y, _11982.z ? _11972.z : _11981.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12686, _4913), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4967, 5.0)))) * 0.550000011920928955078125)) * _4747);
        }
        else
        {
            _13287 = _13272;
        }
        vec3 _13290;
        float _13300;
        if (_4752 > 0.0040000001899898052215576171875)
        {
            float _5724 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4967, 5.0));
            vec3 _12012 = reflect(-_4913, _12686);
            vec3 _12043 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12012.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12052 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12012.y * (-2.5), 0.0, 1.0)));
            bvec3 _12053 = bvec3(_12012.y >= 0.0);
            vec3 _12061 = mix(vec3(0.07999999821186065673828125), mix(_12688, vec3(1.0), vec3(_5724)), vec3(0.85000002384185791015625));
            _13300 = mix(_13289, clamp((_5724 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4752);
            _13290 = mix(_13287, (((vec3(_12053.x ? _12043.x : _12052.x, _12053.y ? _12043.y : _12052.y, _12053.z ? _12043.z : _12052.z) * (_12061 + ((vec3(1.0) - _12061) * pow(clamp(1.0 - clamp(dot(_12686, _4913), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4942 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13287 * 0.3499999940395355224609375), vec3(_4752));
        }
        else
        {
            _13300 = _13289;
            _13290 = _13287;
        }
        vec3 _13292;
        if (i_fogParams.z > 0.0)
        {
            _13292 = mix(_13290, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13292 = _13290;
        }
        vec3 _13294;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13293;
            if (_1610.Globals.hasSun != 0u)
            {
                _13293 = mix(i_aerialColor.xyz, _1620.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4913, -_1620.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13293 = i_aerialColor.xyz;
            }
            _13294 = mix(_13292, _13293, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13294 = _13292;
        }
        if (_4742 == 1)
        {
            vec3 _12090 = clamp(_13294, vec3(0.0), vec3(1.0));
            _13303 = vec4(mix(pow((_12090 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12090 * vec3(0.077399380505084991455078125), step(_12090, vec3(0.040449999272823333740234375))), _13300);
            break;
        }
        uint _5870 = (_1610.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13296;
        do
        {
            if (_5870 == 1u)
            {
                vec3 _12135 = max(_13294, vec3(0.0));
                vec3 _12153 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12135), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12135), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12135)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12180 = _12153 * _12153;
                vec3 _12183 = _12180 * _12180;
                vec3 _12208 = (((((((_12183 * 15.5) * _12180) - ((_12183 * 40.1399993896484375) * _12153)) + (_12183 * 31.95999908447265625)) - ((_12180 * 6.868000030517578125) * _12153)) + (_12180 * 0.4298000037670135498046875)) + (_12153 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12166 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12208), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12208), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12208)), vec3(0.0), vec3(1.0));
                _13296 = mix(vec3(0.0), pow(max(_12166, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12166));
                break;
            }
            if (_5870 == 2u)
            {
                vec3 _13295;
                do
                {
                    vec3 _12221 = max(_13294, vec3(0.0));
                    vec3 _12211 = _12221;
                    float _12229 = min(_12211.x, min(_12211.y, _12211.z));
                    _12211 = _12221 - vec3((_12229 < 0.07999999821186065673828125) ? (_12229 - ((6.25 * _12229) * _12229)) : 0.039999999105930328369140625);
                    float _12244 = _12211.x;
                    float _12246 = _12211.y;
                    float _12248 = _12211.z;
                    float _12250 = max(_12244, max(_12246, _12248));
                    if (_12250 < 0.7599999904632568359375)
                    {
                        _13295 = _12211;
                        break;
                    }
                    float _12260 = 1.0 - (0.057599999010562896728515625 / (_12250 + (-0.519999980926513671875)));
                    vec3 _12264 = _12211;
                    vec3 _12265 = _12264 * (_12260 / _12250);
                    _12211 = _12265;
                    _13295 = mix(_12265, vec3(_12260), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12250 - _12260)) + 1.0))));
                    break;
                } while(false);
                _13296 = _13295;
                break;
            }
            _13296 = clamp((_13294 * ((_13294 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13294 * ((_13294 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13303 = vec4(_13296, _13300);
        break;
    } while(false);
    _entryPointOutput = _13303;
}

