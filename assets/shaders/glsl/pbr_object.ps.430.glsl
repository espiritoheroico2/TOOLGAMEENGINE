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
    vec4 _13300;
    do
    {
        vec2 _4714 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4717 = dFdx(i_worldPos);
        vec3 _4720 = dFdy(i_worldPos);
        vec2 _4722 = dFdx(_4714);
        vec2 _4447 = _4722;
        vec2 _4724 = dFdy(_4714);
        vec2 _4448 = _4724;
        uint _4732 = uint(max(i_texInfo.z, 0.0) + 0.5);
        int _4739 = int((_4732 >> 1u) & 15u);
        float _4744 = float((_4732 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4749 = float((_4732 >> 12u) & 127u) * 0.0078740157186985015869140625;
        uint _4762 = ((_4732 & 4194304u) != 0u) ? 0u : i_texFilter;
        float _12677;
        vec3 _12685;
        if ((_4732 & 1u) != 0u)
        {
            vec4 _12674;
            SPIRV_CROSS_BRANCH
            switch (_4762)
            {
                case 0u:
                {
                    _12674 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexNearest, _4714, _4722, _4724);
                    break;
                }
                case 1u:
                {
                    _12674 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexBilinear, _4714, _4722, _4724);
                    break;
                }
                case 2u:
                {
                    _12674 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexTrilinear, _4714, _4722, _4724);
                    break;
                }
                case 3u:
                {
                    _12674 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso2, _4714, _4722, _4724);
                    break;
                }
                case 4u:
                {
                    _12674 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso4, _4714, _4722, _4724);
                    break;
                }
                case 5u:
                {
                    _12674 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso8, _4714, _4722, _4724);
                    break;
                }
                default:
                {
                    _12674 = textureGrad(SPIRV_Cross_CombinedAlbedoMapTexAniso16, _4714, _4722, _4724);
                    break;
                }
            }
            vec4 _4460 = _12674;
            _12685 = i_baseColor.xyz * _12674.xyz;
            _12677 = _4460.w;
        }
        else
        {
            _12685 = i_baseColor.xyz;
            _12677 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12677) < i_normalInfo.y))
        {
            discard;
        }
        uint _4800 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4803 = float(_4800 & 1u);
        uint _4806 = (_4800 >> 1u) & 63u;
        vec3 _4809 = normalize(i_normal);
        vec3 _12683;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _12680;
            SPIRV_CROSS_BRANCH
            switch (_4762)
            {
                case 0u:
                {
                    _12680 = textureGrad(SPIRV_Cross_CombinedNormalMapTexNearest, _4714, _4722, _4724);
                    break;
                }
                case 1u:
                {
                    _12680 = textureGrad(SPIRV_Cross_CombinedNormalMapTexBilinear, _4714, _4722, _4724);
                    break;
                }
                case 2u:
                {
                    _12680 = textureGrad(SPIRV_Cross_CombinedNormalMapTexTrilinear, _4714, _4722, _4724);
                    break;
                }
                case 3u:
                {
                    _12680 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso2, _4714, _4722, _4724);
                    break;
                }
                case 4u:
                {
                    _12680 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso4, _4714, _4722, _4724);
                    break;
                }
                case 5u:
                {
                    _12680 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso8, _4714, _4722, _4724);
                    break;
                }
                default:
                {
                    _12680 = textureGrad(SPIRV_Cross_CombinedNormalMapTexAniso16, _4714, _4722, _4724);
                    break;
                }
            }
            vec4 _4472 = _12680;
            vec2 _4824 = (_12680.xy * 2.0) - vec2(1.0);
            vec2 _4478 = _4824;
            vec3 _4480 = vec3(_4478.x, -_4478.y, (_4472.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4824, _4824))) : ((_4472.z * 2.0) - 1.0));
            vec3 _4848 = cross(_4720, _4809);
            vec3 _4851 = cross(_4809, _4717);
            vec3 _4860 = (_4848 * _4447.x) + (_4851 * _4448.x);
            vec3 _4869 = (_4848 * _4447.y) + (_4851 * _4448.y);
            float _4878 = inversesqrt(max(max(dot(_4860, _4860), dot(_4869, _4869)), 9.9999999600419720025001879548654e-13));
            _12683 = normalize(mix(_4809, normalize(((_4860 * (_4480.x * _4878)) + (_4869 * (_4480.y * _4878))) + (_4809 * _4480.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12683 = _4809;
        }
        vec3 _4910 = normalize(i_toCam);
        vec3 _4917 = dFdx(_12683);
        vec3 _4919 = dFdy(_12683);
        float _4939 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4917, _4917) + dot(_4919, _4919))), 0.0, 1.0)), 0.04500000178813934326171875);
        vec4 _4958 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        float _4959 = _4958.x;
        float _4964 = max(dot(_12683, _4910), 9.9999997473787516355514526367188e-05);
        vec3 _4968 = mix(vec3(0.039999999105930328369140625), _12685, vec3(i_material.x));
        vec2 _4494 = vec2(textureLod(SPIRV_Cross_CombinedIblBrdfLutTexBilinear, clamp(vec2(clamp(_4964, 0.0, 1.0), clamp(_4939, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)), 0.0).xy);
        vec3 _4980 = (_4968 * _4494.x) + vec3(_4494.y);
        float _4988 = 1.0 - clamp(_4494.x + _4494.y, 0.0, 1.0);
        vec3 _4995 = _4968 + ((vec3(1.0) - _4968) * vec3(0.0476190485060214996337890625));
        vec3 _5010 = _4980 + (((_4980 * _4995) * _4988) / max(vec3(1.0) - (_4995 * _4988), vec3(9.9999997473787516355514526367188e-05)));
        float _6036 = _4939 * _4939;
        float _6039 = clamp(1.0 - _6036, 0.0, 1.0);
        vec4 _5052 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4506 = _5052;
        vec3 _4508 = _12683;
        vec3 _6130 = (((((((_1890.Ibl.sh[0].xyz + (_1890.Ibl.sh[1].xyz * _4508.y)) + (_1890.Ibl.sh[2].xyz * _4508.z)) + (_1890.Ibl.sh[3].xyz * _4508.x)) + (_1890.Ibl.sh[4].xyz * (_4508.x * _4508.y))) + (_1890.Ibl.sh[5].xyz * (_4508.y * _4508.z))) + (_1890.Ibl.sh[6].xyz * (((3.0 * _4508.z) * _4508.z) - 1.0))) + (_1890.Ibl.sh[7].xyz * (_4508.x * _4508.z))) + (_1890.Ibl.sh[8].xyz * ((_4508.x * _4508.x) - (_4508.y * _4508.y)));
        vec3 _4510 = normalize(mix(_12683, (_12683 * (2.0 * dot(_12683, _4910))) - _4910, vec3(_6039 * (sqrt(_6039) + _6036))));
        vec3 _6217 = (((((((_1890.Ibl.sh[0].xyz + (_1890.Ibl.sh[1].xyz * _4510.y)) + (_1890.Ibl.sh[2].xyz * _4510.z)) + (_1890.Ibl.sh[3].xyz * _4510.x)) + (_1890.Ibl.sh[4].xyz * (_4510.x * _4510.y))) + (_1890.Ibl.sh[5].xyz * (_4510.y * _4510.z))) + (_1890.Ibl.sh[6].xyz * (((3.0 * _4510.z) * _4510.z) - 1.0))) + (_1890.Ibl.sh[7].xyz * (_4510.x * _4510.z))) + (_1890.Ibl.sh[8].xyz * ((_4510.x * _4510.x) - (_4510.y * _4510.y)));
        vec3 _12796;
        if (_1610.Globals.hasSun != 0u)
        {
            vec3 _12688;
            do
            {
                float _6509 = clamp(dot(_12683, -_1620.SunLight.direction), 0.0, 1.0);
                if (_6509 <= 0.0)
                {
                    _12688 = vec3(0.0);
                    break;
                }
                vec3 _6518 = normalize(_4910 - _1620.SunLight.direction);
                float _6524 = max(dot(_12683, _4910), 9.9999997473787516355514526367188e-05);
                float _6529 = clamp(dot(_12683, _6518), 0.0, 1.0);
                vec3 _6540 = mix(vec3(0.039999999105930328369140625), _12685, vec3(i_material.x));
                float _6584 = clamp(1.0 - clamp(dot(_4910, _6518), 0.0, 1.0), 0.0, 1.0);
                float _6587 = _6584 * _6584;
                vec3 _6598 = _6540 + ((vec3(1.0) - _6540) * ((_6587 * _6587) * _6584));
                float _6606 = max(_4939, 0.04500000178813934326171875);
                float _6609 = _6606 * _6606;
                float _6612 = _6609 * _6609;
                float _6620 = max(((_6529 * _6529) * (_6612 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6634 = max(_4939, 0.04500000178813934326171875);
                float _6641 = ((_6634 * _6634) * _6634) * _6634;
                _12688 = ((((((vec3(1.0) - _6598) * (1.0 - i_material.x)) * _12685) * vec3(0.3183098733425140380859375)) + (_6598 * ((_6612 / ((3.1415927410125732421875 * _6620) * _6620)) * (0.5 / max((_6509 * sqrt(((_6524 * _6524) * (1.0 - _6641)) + _6641)) + (_6524 * sqrt(((_6509 * _6509) * (1.0 - _6641)) + _6641)), 9.9999997473787516355514526367188e-06))))) * (_1620.SunLight.color * _1620.SunLight.intensity)) * _6509;
                break;
            } while(false);
            vec3 _12767;
            if ((_4803 > 0.5) && any(greaterThan(_12688, vec3(0.0))))
            {
                float _12742;
                do
                {
                    if (i_sunFromRt > 0.5)
                    {
                        _12742 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12741;
                    do
                    {
                        uint _12689;
                        _12689 = 0u;
                        uint _6732;
                        for (; (_12689 < _780.Csm.cascadeCount) && (i_viewDepth > _780.Csm.cascades[_12689].splitFar); _12689 = _6732)
                        {
                            _6732 = _12689 + uint(1);
                        }
                        if (_12689 >= _780.Csm.cascadeCount)
                        {
                            _12741 = 1.0;
                            break;
                        }
                        float _12709;
                        do
                        {
                            vec4 _6866 = vec4(i_worldPos + (_12683 * (_780.Csm.normalBias * _780.Csm.cascades[_12689].texelWorldSize)), 1.0) * _780.Csm.cascades[_12689].viewProj;
                            vec3 _6807 = _6866.xyz;
                            if (any(greaterThan(abs(_6866.xy), vec2(1.0))) || (_6807.z > 1.0))
                            {
                                _12709 = 1.0;
                                break;
                            }
                            float _6886 = _6807.z - (_780.Csm.depthBias / _780.Csm.cascades[_12689].depthRange);
                            vec2 _6899 = vec2((_6807.x * 0.5) + 0.5, 0.5 - (_6807.y * 0.5)) * _780.Csm.shadowMapSize;
                            int _6902 = int(_780.Csm.shadowMapSize) - 1;
                            vec2 _6905 = _6899 - vec2(0.5);
                            float _12700;
                            if (_780.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6913 = floor(_6899);
                                vec2 _6815 = _6905 - _6913;
                                float _6816[3] = float[]((0.5 * (0.5 - _6815.x)) * (0.5 - _6815.x), 0.75 - (_6815.x * _6815.x), (0.5 * (0.5 + _6815.x)) * (0.5 + _6815.x));
                                float _6817[3] = float[]((0.5 * (0.5 - _6815.y)) * (0.5 - _6815.y), 0.75 - (_6815.y * _6815.y), (0.5 * (0.5 + _6815.y)) * (0.5 + _6815.y));
                                ivec2 _6983 = clamp(ivec2(_6913) + ivec2(-1), ivec2(0), ivec2(_6902));
                                float _12705;
                                do
                                {
                                    if (_12689 == 0u)
                                    {
                                        _12705 = texelFetch(CsmMap0, ivec3(_6983, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 1u)
                                    {
                                        _12705 = texelFetch(CsmMap1, ivec3(_6983, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 2u)
                                    {
                                        _12705 = texelFetch(CsmMap2, ivec3(_6983, 0).xy, 0).x;
                                        break;
                                    }
                                    _12705 = texelFetch(CsmMap3, ivec3(_6983, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18933 = clamp(ivec2(_6913) + ivec2(0, -1), ivec2(0), ivec2(_6902));
                                float _18994;
                                do
                                {
                                    if (_12689 == 0u)
                                    {
                                        _18994 = texelFetch(CsmMap0, ivec3(_18933, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 1u)
                                    {
                                        _18994 = texelFetch(CsmMap1, ivec3(_18933, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 2u)
                                    {
                                        _18994 = texelFetch(CsmMap2, ivec3(_18933, 0).xy, 0).x;
                                        break;
                                    }
                                    _18994 = texelFetch(CsmMap3, ivec3(_18933, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19013 = clamp(ivec2(_6913) + ivec2(1, -1), ivec2(0), ivec2(_6902));
                                float _19074;
                                do
                                {
                                    if (_12689 == 0u)
                                    {
                                        _19074 = texelFetch(CsmMap0, ivec3(_19013, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 1u)
                                    {
                                        _19074 = texelFetch(CsmMap1, ivec3(_19013, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 2u)
                                    {
                                        _19074 = texelFetch(CsmMap2, ivec3(_19013, 0).xy, 0).x;
                                        break;
                                    }
                                    _19074 = texelFetch(CsmMap3, ivec3(_19013, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19097 = clamp(ivec2(_6913) + ivec2(-1, 0), ivec2(0), ivec2(_6902));
                                float _19158;
                                do
                                {
                                    if (_12689 == 0u)
                                    {
                                        _19158 = texelFetch(CsmMap0, ivec3(_19097, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 1u)
                                    {
                                        _19158 = texelFetch(CsmMap1, ivec3(_19097, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 2u)
                                    {
                                        _19158 = texelFetch(CsmMap2, ivec3(_19097, 0).xy, 0).x;
                                        break;
                                    }
                                    _19158 = texelFetch(CsmMap3, ivec3(_19097, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19175 = clamp(ivec2(_6913), ivec2(0), ivec2(_6902));
                                float _19236;
                                do
                                {
                                    if (_12689 == 0u)
                                    {
                                        _19236 = texelFetch(CsmMap0, ivec3(_19175, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 1u)
                                    {
                                        _19236 = texelFetch(CsmMap1, ivec3(_19175, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 2u)
                                    {
                                        _19236 = texelFetch(CsmMap2, ivec3(_19175, 0).xy, 0).x;
                                        break;
                                    }
                                    _19236 = texelFetch(CsmMap3, ivec3(_19175, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19253 = clamp(ivec2(_6913) + ivec2(1, 0), ivec2(0), ivec2(_6902));
                                float _19314;
                                do
                                {
                                    if (_12689 == 0u)
                                    {
                                        _19314 = texelFetch(CsmMap0, ivec3(_19253, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 1u)
                                    {
                                        _19314 = texelFetch(CsmMap1, ivec3(_19253, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 2u)
                                    {
                                        _19314 = texelFetch(CsmMap2, ivec3(_19253, 0).xy, 0).x;
                                        break;
                                    }
                                    _19314 = texelFetch(CsmMap3, ivec3(_19253, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19340 = clamp(ivec2(_6913) + ivec2(-1, 1), ivec2(0), ivec2(_6902));
                                float _19401;
                                do
                                {
                                    if (_12689 == 0u)
                                    {
                                        _19401 = texelFetch(CsmMap0, ivec3(_19340, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 1u)
                                    {
                                        _19401 = texelFetch(CsmMap1, ivec3(_19340, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 2u)
                                    {
                                        _19401 = texelFetch(CsmMap2, ivec3(_19340, 0).xy, 0).x;
                                        break;
                                    }
                                    _19401 = texelFetch(CsmMap3, ivec3(_19340, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19418 = clamp(ivec2(_6913) + ivec2(0, 1), ivec2(0), ivec2(_6902));
                                float _19479;
                                do
                                {
                                    if (_12689 == 0u)
                                    {
                                        _19479 = texelFetch(CsmMap0, ivec3(_19418, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 1u)
                                    {
                                        _19479 = texelFetch(CsmMap1, ivec3(_19418, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 2u)
                                    {
                                        _19479 = texelFetch(CsmMap2, ivec3(_19418, 0).xy, 0).x;
                                        break;
                                    }
                                    _19479 = texelFetch(CsmMap3, ivec3(_19418, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19496 = clamp(ivec2(_6913) + ivec2(1), ivec2(0), ivec2(_6902));
                                float _19557;
                                do
                                {
                                    if (_12689 == 0u)
                                    {
                                        _19557 = texelFetch(CsmMap0, ivec3(_19496, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 1u)
                                    {
                                        _19557 = texelFetch(CsmMap1, ivec3(_19496, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12689 == 2u)
                                    {
                                        _19557 = texelFetch(CsmMap2, ivec3(_19496, 0).xy, 0).x;
                                        break;
                                    }
                                    _19557 = texelFetch(CsmMap3, ivec3(_19496, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19561 = (((((((((_6816[0] * _6817[0]) * float(_6886 <= _12705)) + ((_6816[1] * _6817[0]) * float(_6886 <= _18994))) + ((_6816[2] * _6817[0]) * float(_6886 <= _19074))) + ((_6816[0] * _6817[1]) * float(_6886 <= _19158))) + ((_6816[1] * _6817[1]) * float(_6886 <= _19236))) + ((_6816[2] * _6817[1]) * float(_6886 <= _19314))) + ((_6816[0] * _6817[2]) * float(_6886 <= _19401))) + ((_6816[1] * _6817[2]) * float(_6886 <= _19479))) + ((_6816[2] * _6817[2]) * float(_6886 <= _19557));
                                _12700 = _19561;
                            }
                            else
                            {
                                float _12702;
                                if (_780.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7014 = floor(_6905);
                                    vec2 _6824 = _6905 - _7014;
                                    ivec2 _7036 = clamp(ivec2(_7014), ivec2(0), ivec2(_6902));
                                    float _12694;
                                    do
                                    {
                                        if (_12689 == 0u)
                                        {
                                            _12694 = texelFetch(CsmMap0, ivec3(_7036, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 1u)
                                        {
                                            _12694 = texelFetch(CsmMap1, ivec3(_7036, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 2u)
                                        {
                                            _12694 = texelFetch(CsmMap2, ivec3(_7036, 0).xy, 0).x;
                                            break;
                                        }
                                        _12694 = texelFetch(CsmMap3, ivec3(_7036, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19577 = clamp(ivec2(_7014) + ivec2(1, 0), ivec2(0), ivec2(_6902));
                                    float _19648;
                                    do
                                    {
                                        if (_12689 == 0u)
                                        {
                                            _19648 = texelFetch(CsmMap0, ivec3(_19577, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 1u)
                                        {
                                            _19648 = texelFetch(CsmMap1, ivec3(_19577, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 2u)
                                        {
                                            _19648 = texelFetch(CsmMap2, ivec3(_19577, 0).xy, 0).x;
                                            break;
                                        }
                                        _19648 = texelFetch(CsmMap3, ivec3(_19577, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19669 = clamp(ivec2(_7014) + ivec2(0, 1), ivec2(0), ivec2(_6902));
                                    float _19740;
                                    do
                                    {
                                        if (_12689 == 0u)
                                        {
                                            _19740 = texelFetch(CsmMap0, ivec3(_19669, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 1u)
                                        {
                                            _19740 = texelFetch(CsmMap1, ivec3(_19669, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 2u)
                                        {
                                            _19740 = texelFetch(CsmMap2, ivec3(_19669, 0).xy, 0).x;
                                            break;
                                        }
                                        _19740 = texelFetch(CsmMap3, ivec3(_19669, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19755 = clamp(ivec2(_7014) + ivec2(1), ivec2(0), ivec2(_6902));
                                    float _19826;
                                    do
                                    {
                                        if (_12689 == 0u)
                                        {
                                            _19826 = texelFetch(CsmMap0, ivec3(_19755, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 1u)
                                        {
                                            _19826 = texelFetch(CsmMap1, ivec3(_19755, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 2u)
                                        {
                                            _19826 = texelFetch(CsmMap2, ivec3(_19755, 0).xy, 0).x;
                                            break;
                                        }
                                        _19826 = texelFetch(CsmMap3, ivec3(_19755, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12702 = (((((1.0 - _6824.x) * (1.0 - _6824.y)) * float(_6886 <= _12694)) + ((_6824.x * (1.0 - _6824.y)) * float(_6886 <= _19648))) + (((1.0 - _6824.x) * _6824.y) * float(_6886 <= _19740))) + ((_6824.x * _6824.y) * float(_6886 <= _19826));
                                }
                                else
                                {
                                    ivec2 _7078 = clamp(ivec2(floor(_6899)), ivec2(0), ivec2(_6902));
                                    float _12690;
                                    do
                                    {
                                        if (_12689 == 0u)
                                        {
                                            _12690 = texelFetch(CsmMap0, ivec3(_7078, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 1u)
                                        {
                                            _12690 = texelFetch(CsmMap1, ivec3(_7078, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12689 == 2u)
                                        {
                                            _12690 = texelFetch(CsmMap2, ivec3(_7078, 0).xy, 0).x;
                                            break;
                                        }
                                        _12690 = texelFetch(CsmMap3, ivec3(_7078, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12702 = float(_6886 <= _12690);
                                }
                                _12700 = _12702;
                            }
                            _12709 = _12700;
                            break;
                        } while(false);
                        float _6765 = _780.Csm.blendFraction * (_780.Csm.cascades[_12689].splitFar - _780.Csm.cascades[_12689].splitNear);
                        float _12740;
                        if ((((_12689 + 1u) < _780.Csm.cascadeCount) && (_6765 > 0.0)) && (i_viewDepth > (_780.Csm.cascades[_12689].splitFar - _6765)))
                        {
                            uint _6793 = _12689 + 1u;
                            float _12739;
                            do
                            {
                                vec4 _7366 = vec4(i_worldPos + (_12683 * (_780.Csm.normalBias * _780.Csm.cascades[_6793].texelWorldSize)), 1.0) * _780.Csm.cascades[_6793].viewProj;
                                vec3 _7307 = _7366.xyz;
                                if (any(greaterThan(abs(_7366.xy), vec2(1.0))) || (_7307.z > 1.0))
                                {
                                    _12739 = 1.0;
                                    break;
                                }
                                float _7386 = _7307.z - (_780.Csm.depthBias / _780.Csm.cascades[_6793].depthRange);
                                vec2 _7399 = vec2((_7307.x * 0.5) + 0.5, 0.5 - (_7307.y * 0.5)) * _780.Csm.shadowMapSize;
                                int _7402 = int(_780.Csm.shadowMapSize) - 1;
                                vec2 _7405 = _7399 - vec2(0.5);
                                float _12730;
                                if (_780.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7413 = floor(_7399);
                                    vec2 _7315 = _7405 - _7413;
                                    float _7316[3] = float[]((0.5 * (0.5 - _7315.x)) * (0.5 - _7315.x), 0.75 - (_7315.x * _7315.x), (0.5 * (0.5 + _7315.x)) * (0.5 + _7315.x));
                                    float _7317[3] = float[]((0.5 * (0.5 - _7315.y)) * (0.5 - _7315.y), 0.75 - (_7315.y * _7315.y), (0.5 * (0.5 + _7315.y)) * (0.5 + _7315.y));
                                    ivec2 _7483 = clamp(ivec2(_7413) + ivec2(-1), ivec2(0), ivec2(_7402));
                                    float _12735;
                                    do
                                    {
                                        if (_6793 == 0u)
                                        {
                                            _12735 = texelFetch(CsmMap0, ivec3(_7483, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 1u)
                                        {
                                            _12735 = texelFetch(CsmMap1, ivec3(_7483, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 2u)
                                        {
                                            _12735 = texelFetch(CsmMap2, ivec3(_7483, 0).xy, 0).x;
                                            break;
                                        }
                                        _12735 = texelFetch(CsmMap3, ivec3(_7483, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18018 = clamp(ivec2(_7413) + ivec2(0, -1), ivec2(0), ivec2(_7402));
                                    float _18079;
                                    do
                                    {
                                        if (_6793 == 0u)
                                        {
                                            _18079 = texelFetch(CsmMap0, ivec3(_18018, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 1u)
                                        {
                                            _18079 = texelFetch(CsmMap1, ivec3(_18018, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 2u)
                                        {
                                            _18079 = texelFetch(CsmMap2, ivec3(_18018, 0).xy, 0).x;
                                            break;
                                        }
                                        _18079 = texelFetch(CsmMap3, ivec3(_18018, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18098 = clamp(ivec2(_7413) + ivec2(1, -1), ivec2(0), ivec2(_7402));
                                    float _18159;
                                    do
                                    {
                                        if (_6793 == 0u)
                                        {
                                            _18159 = texelFetch(CsmMap0, ivec3(_18098, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 1u)
                                        {
                                            _18159 = texelFetch(CsmMap1, ivec3(_18098, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 2u)
                                        {
                                            _18159 = texelFetch(CsmMap2, ivec3(_18098, 0).xy, 0).x;
                                            break;
                                        }
                                        _18159 = texelFetch(CsmMap3, ivec3(_18098, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18182 = clamp(ivec2(_7413) + ivec2(-1, 0), ivec2(0), ivec2(_7402));
                                    float _18243;
                                    do
                                    {
                                        if (_6793 == 0u)
                                        {
                                            _18243 = texelFetch(CsmMap0, ivec3(_18182, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 1u)
                                        {
                                            _18243 = texelFetch(CsmMap1, ivec3(_18182, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 2u)
                                        {
                                            _18243 = texelFetch(CsmMap2, ivec3(_18182, 0).xy, 0).x;
                                            break;
                                        }
                                        _18243 = texelFetch(CsmMap3, ivec3(_18182, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18260 = clamp(ivec2(_7413), ivec2(0), ivec2(_7402));
                                    float _18321;
                                    do
                                    {
                                        if (_6793 == 0u)
                                        {
                                            _18321 = texelFetch(CsmMap0, ivec3(_18260, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 1u)
                                        {
                                            _18321 = texelFetch(CsmMap1, ivec3(_18260, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 2u)
                                        {
                                            _18321 = texelFetch(CsmMap2, ivec3(_18260, 0).xy, 0).x;
                                            break;
                                        }
                                        _18321 = texelFetch(CsmMap3, ivec3(_18260, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18338 = clamp(ivec2(_7413) + ivec2(1, 0), ivec2(0), ivec2(_7402));
                                    float _18399;
                                    do
                                    {
                                        if (_6793 == 0u)
                                        {
                                            _18399 = texelFetch(CsmMap0, ivec3(_18338, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 1u)
                                        {
                                            _18399 = texelFetch(CsmMap1, ivec3(_18338, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 2u)
                                        {
                                            _18399 = texelFetch(CsmMap2, ivec3(_18338, 0).xy, 0).x;
                                            break;
                                        }
                                        _18399 = texelFetch(CsmMap3, ivec3(_18338, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18425 = clamp(ivec2(_7413) + ivec2(-1, 1), ivec2(0), ivec2(_7402));
                                    float _18486;
                                    do
                                    {
                                        if (_6793 == 0u)
                                        {
                                            _18486 = texelFetch(CsmMap0, ivec3(_18425, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 1u)
                                        {
                                            _18486 = texelFetch(CsmMap1, ivec3(_18425, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 2u)
                                        {
                                            _18486 = texelFetch(CsmMap2, ivec3(_18425, 0).xy, 0).x;
                                            break;
                                        }
                                        _18486 = texelFetch(CsmMap3, ivec3(_18425, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18503 = clamp(ivec2(_7413) + ivec2(0, 1), ivec2(0), ivec2(_7402));
                                    float _18564;
                                    do
                                    {
                                        if (_6793 == 0u)
                                        {
                                            _18564 = texelFetch(CsmMap0, ivec3(_18503, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 1u)
                                        {
                                            _18564 = texelFetch(CsmMap1, ivec3(_18503, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 2u)
                                        {
                                            _18564 = texelFetch(CsmMap2, ivec3(_18503, 0).xy, 0).x;
                                            break;
                                        }
                                        _18564 = texelFetch(CsmMap3, ivec3(_18503, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18581 = clamp(ivec2(_7413) + ivec2(1), ivec2(0), ivec2(_7402));
                                    float _18642;
                                    do
                                    {
                                        if (_6793 == 0u)
                                        {
                                            _18642 = texelFetch(CsmMap0, ivec3(_18581, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 1u)
                                        {
                                            _18642 = texelFetch(CsmMap1, ivec3(_18581, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6793 == 2u)
                                        {
                                            _18642 = texelFetch(CsmMap2, ivec3(_18581, 0).xy, 0).x;
                                            break;
                                        }
                                        _18642 = texelFetch(CsmMap3, ivec3(_18581, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18646 = (((((((((_7316[0] * _7317[0]) * float(_7386 <= _12735)) + ((_7316[1] * _7317[0]) * float(_7386 <= _18079))) + ((_7316[2] * _7317[0]) * float(_7386 <= _18159))) + ((_7316[0] * _7317[1]) * float(_7386 <= _18243))) + ((_7316[1] * _7317[1]) * float(_7386 <= _18321))) + ((_7316[2] * _7317[1]) * float(_7386 <= _18399))) + ((_7316[0] * _7317[2]) * float(_7386 <= _18486))) + ((_7316[1] * _7317[2]) * float(_7386 <= _18564))) + ((_7316[2] * _7317[2]) * float(_7386 <= _18642));
                                    _12730 = _18646;
                                }
                                else
                                {
                                    float _12732;
                                    if (_780.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7514 = floor(_7405);
                                        vec2 _7324 = _7405 - _7514;
                                        ivec2 _7536 = clamp(ivec2(_7514), ivec2(0), ivec2(_7402));
                                        float _12724;
                                        do
                                        {
                                            if (_6793 == 0u)
                                            {
                                                _12724 = texelFetch(CsmMap0, ivec3(_7536, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 1u)
                                            {
                                                _12724 = texelFetch(CsmMap1, ivec3(_7536, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 2u)
                                            {
                                                _12724 = texelFetch(CsmMap2, ivec3(_7536, 0).xy, 0).x;
                                                break;
                                            }
                                            _12724 = texelFetch(CsmMap3, ivec3(_7536, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18662 = clamp(ivec2(_7514) + ivec2(1, 0), ivec2(0), ivec2(_7402));
                                        float _18733;
                                        do
                                        {
                                            if (_6793 == 0u)
                                            {
                                                _18733 = texelFetch(CsmMap0, ivec3(_18662, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 1u)
                                            {
                                                _18733 = texelFetch(CsmMap1, ivec3(_18662, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 2u)
                                            {
                                                _18733 = texelFetch(CsmMap2, ivec3(_18662, 0).xy, 0).x;
                                                break;
                                            }
                                            _18733 = texelFetch(CsmMap3, ivec3(_18662, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18754 = clamp(ivec2(_7514) + ivec2(0, 1), ivec2(0), ivec2(_7402));
                                        float _18825;
                                        do
                                        {
                                            if (_6793 == 0u)
                                            {
                                                _18825 = texelFetch(CsmMap0, ivec3(_18754, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 1u)
                                            {
                                                _18825 = texelFetch(CsmMap1, ivec3(_18754, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 2u)
                                            {
                                                _18825 = texelFetch(CsmMap2, ivec3(_18754, 0).xy, 0).x;
                                                break;
                                            }
                                            _18825 = texelFetch(CsmMap3, ivec3(_18754, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18840 = clamp(ivec2(_7514) + ivec2(1), ivec2(0), ivec2(_7402));
                                        float _18911;
                                        do
                                        {
                                            if (_6793 == 0u)
                                            {
                                                _18911 = texelFetch(CsmMap0, ivec3(_18840, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 1u)
                                            {
                                                _18911 = texelFetch(CsmMap1, ivec3(_18840, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 2u)
                                            {
                                                _18911 = texelFetch(CsmMap2, ivec3(_18840, 0).xy, 0).x;
                                                break;
                                            }
                                            _18911 = texelFetch(CsmMap3, ivec3(_18840, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12732 = (((((1.0 - _7324.x) * (1.0 - _7324.y)) * float(_7386 <= _12724)) + ((_7324.x * (1.0 - _7324.y)) * float(_7386 <= _18733))) + (((1.0 - _7324.x) * _7324.y) * float(_7386 <= _18825))) + ((_7324.x * _7324.y) * float(_7386 <= _18911));
                                    }
                                    else
                                    {
                                        ivec2 _7578 = clamp(ivec2(floor(_7399)), ivec2(0), ivec2(_7402));
                                        float _12720;
                                        do
                                        {
                                            if (_6793 == 0u)
                                            {
                                                _12720 = texelFetch(CsmMap0, ivec3(_7578, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 1u)
                                            {
                                                _12720 = texelFetch(CsmMap1, ivec3(_7578, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6793 == 2u)
                                            {
                                                _12720 = texelFetch(CsmMap2, ivec3(_7578, 0).xy, 0).x;
                                                break;
                                            }
                                            _12720 = texelFetch(CsmMap3, ivec3(_7578, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12732 = float(_7386 <= _12720);
                                    }
                                    _12730 = _12732;
                                }
                                _12739 = _12730;
                                break;
                            } while(false);
                            _12740 = mix(_12709, _12739, clamp((i_viewDepth - (_780.Csm.cascades[_12689].splitFar - _6765)) / _6765, 0.0, 1.0));
                        }
                        else
                        {
                            _12740 = _12709;
                        }
                        _12741 = _12740;
                        break;
                    } while(false);
                    _12742 = _12741;
                    break;
                } while(false);
                _12767 = _12688 * _12742;
            }
            else
            {
                _12767 = _12688;
            }
            _12796 = _12767;
        }
        else
        {
            _12796 = vec3(0.0);
        }
        uvec3 _7807 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1673.ClusterGridData.tileSizePx)), uvec2(_1673.ClusterGridData.gridX - 1u, _1673.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1673.ClusterGridData.zNear)) * _1673.ClusterGridData.sliceScale) + _1673.ClusterGridData.sliceBias), 0.0, float(_1673.ClusterGridData.gridZ - 1u))));
        uint _7873 = (_7807.x + (_7807.y * _1673.ClusterGridData.gridX)) + ((_7807.z * _1673.ClusterGridData.gridX) * _1673.ClusterGridData.gridY);
        vec3 _12795;
        _12795 = _12796;
        mat4 _12350[6];
        mat4 _12370[6];
        vec3 _13392;
        for (uint _12794 = 0u; _12794 < LightGrid_1._data[_7873].count; _12795 = _13392, _12794++)
        {
            uint _6358 = LightGrid_1._data[_7873].offset + _12794;
            if (LightIndexList_1._data[_6358] < _1673.ClusterGridData.numPointLights)
            {
                vec3 _7888 = PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].position - i_worldPos;
                float _7890 = length(_7888);
                vec3 _7895 = _7888 / vec3(max(_7890, 9.9999997473787516355514526367188e-05));
                float _7917 = _7890 / PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].radius;
                float _7920 = _7917 * _7917;
                float _7925 = clamp(1.0 - (_7920 * _7920), 0.0, 1.0);
                vec3 _13334;
                do
                {
                    float _7960 = clamp(dot(_12683, _7895), 0.0, 1.0);
                    if (_7960 <= 0.0)
                    {
                        _13334 = vec3(0.0);
                        break;
                    }
                    vec3 _7969 = normalize(_4910 + _7895);
                    float _7975 = max(dot(_12683, _4910), 9.9999997473787516355514526367188e-05);
                    float _7980 = clamp(dot(_12683, _7969), 0.0, 1.0);
                    vec3 _7991 = mix(vec3(0.039999999105930328369140625), _12685, vec3(i_material.x));
                    float _8035 = clamp(1.0 - clamp(dot(_4910, _7969), 0.0, 1.0), 0.0, 1.0);
                    float _8038 = _8035 * _8035;
                    vec3 _8049 = _7991 + ((vec3(1.0) - _7991) * ((_8038 * _8038) * _8035));
                    float _8057 = max(_4939, 0.04500000178813934326171875);
                    float _8060 = _8057 * _8057;
                    float _8063 = _8060 * _8060;
                    float _8071 = max(((_7980 * _7980) * (_8063 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8085 = max(_4939, 0.04500000178813934326171875);
                    float _8092 = ((_8085 * _8085) * _8085) * _8085;
                    _13334 = ((((((vec3(1.0) - _8049) * (1.0 - i_material.x)) * _12685) * vec3(0.3183098733425140380859375)) + (_8049 * ((_8063 / ((3.1415927410125732421875 * _8071) * _8071)) * (0.5 / max((_7960 * sqrt(((_7975 * _7975) * (1.0 - _8092)) + _8092)) + (_7975 * sqrt(((_7960 * _7960) * (1.0 - _8092)) + _8092)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].intensity) * ((_7925 * _7925) / max(_7890 * _7890, 9.9999997473787516355514526367188e-05)))) * _7960;
                    break;
                } while(false);
                vec3 _13356;
                if (any(greaterThan(_13334, vec3(0.0))))
                {
                    float _13347;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].flags & 8u) == 0u)
                        {
                            _13347 = 1.0;
                            break;
                        }
                        float _13346;
                        do
                        {
                            if (_4803 < 0.5)
                            {
                                _13346 = 1.0;
                                break;
                            }
                            vec4 _12368 = _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].posType;
                            vec4 _12369 = _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].params;
                            _12370[0] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[0u]);
                            _12370[1] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[1u]);
                            _12370[2] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[2u]);
                            _12370[3] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[3u]);
                            _12370[4] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[4u]);
                            _12370[5] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[5u]);
                            float _8203 = length(i_worldPos - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].posType.xyz);
                            float _8213 = dot(_12683, i_worldPos - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].posType.xyz) / max(_8203, 9.9999997473787516355514526367188e-05);
                            vec3 _8231 = i_worldPos + (_12683 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8203) / _12369.z) * sqrt(clamp(1.0 - (_8213 * _8213), 0.0, 1.0)))));
                            vec3 _8236 = _8231 - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].posType.xyz;
                            vec3 _8147 = _8236;
                            uint _13335;
                            if (_12368.w < 0.5)
                            {
                                vec3 _8149 = abs(_8236);
                                uint _13336;
                                if ((_8149.x >= _8149.y) && (_8149.x >= _8149.z))
                                {
                                    _13336 = (_8147.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13337;
                                    if (_8149.y >= _8149.z)
                                    {
                                        _13337 = (_8147.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13337 = (_8147.z > 0.0) ? 4u : 5u;
                                    }
                                    _13336 = _13337;
                                }
                                _13335 = _13336;
                            }
                            else
                            {
                                _13335 = 0u;
                            }
                            if (_13335 >= uint(_12369.y))
                            {
                                _13346 = 1.0;
                                break;
                            }
                            vec4 _8150 = vec4(_8231, 1.0) * _12370[_13335];
                            if (_8150.w <= _12369.x)
                            {
                                _13346 = 1.0;
                                break;
                            }
                            float _8305 = _8150.x / _8150.w;
                            float _8310 = _8150.y / _8150.w;
                            if ((_12368.w >= 0.5) && ((abs(_8305) > 1.0) || (abs(_8310) > 1.0)))
                            {
                                _13346 = 1.0;
                                break;
                            }
                            int _8330 = int(_12369.z);
                            int _8342 = clamp(int(roundEven((((clamp(_8305, -1.0, 1.0) * 0.5) + 0.5) * float(_8330)) - 0.5)), 0, _8330 - 1);
                            int _8354 = clamp(int(roundEven(((0.5 - (clamp(_8310, -1.0, 1.0) * 0.5)) * float(_8330)) - 0.5)), 0, _8330 - 1);
                            int _8358 = int(_13335) * _8330;
                            int _8362 = (_8358 + _8330) - 1;
                            float _8367 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8150.w);
                            int _8389 = clamp(_8342 + (-1), 0, _8330 - 1);
                            int _8401 = clamp(clamp(_8354 + (-1), 0, _8330 - 1) + _8358, _8358, _8362);
                            float _13342;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _13342 = texelFetch(PointShadowMap0, ivec3(_8389, _8401, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _13342 = texelFetch(PointShadowMap1, ivec3(_8389, _8401, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _13342 = texelFetch(PointShadowMap2, ivec3(_8389, _8401, 0).xy, 0).x;
                                    break;
                                }
                                _13342 = texelFetch(PointShadowMap3, ivec3(_8389, _8401, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17358 = clamp(_8342, 0, _8330 - 1);
                            int _17363 = clamp(clamp(_8354 + (-1), 0, _8330 - 1) + _8358, _8358, _8362);
                            float _17420;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17420 = texelFetch(PointShadowMap0, ivec3(_17358, _17363, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17420 = texelFetch(PointShadowMap1, ivec3(_17358, _17363, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17420 = texelFetch(PointShadowMap2, ivec3(_17358, _17363, 0).xy, 0).x;
                                    break;
                                }
                                _17420 = texelFetch(PointShadowMap3, ivec3(_17358, _17363, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17439 = clamp(_8342 + 1, 0, _8330 - 1);
                            int _17444 = clamp(clamp(_8354 + (-1), 0, _8330 - 1) + _8358, _8358, _8362);
                            float _17501;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17501 = texelFetch(PointShadowMap0, ivec3(_17439, _17444, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17501 = texelFetch(PointShadowMap1, ivec3(_17439, _17444, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17501 = texelFetch(PointShadowMap2, ivec3(_17439, _17444, 0).xy, 0).x;
                                    break;
                                }
                                _17501 = texelFetch(PointShadowMap3, ivec3(_17439, _17444, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17526 = clamp(_8342 + (-1), 0, _8330 - 1);
                            int _17531 = clamp(clamp(_8354, 0, _8330 - 1) + _8358, _8358, _8362);
                            float _17588;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17588 = texelFetch(PointShadowMap0, ivec3(_17526, _17531, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17588 = texelFetch(PointShadowMap1, ivec3(_17526, _17531, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17588 = texelFetch(PointShadowMap2, ivec3(_17526, _17531, 0).xy, 0).x;
                                    break;
                                }
                                _17588 = texelFetch(PointShadowMap3, ivec3(_17526, _17531, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17605 = clamp(_8342, 0, _8330 - 1);
                            int _17610 = clamp(clamp(_8354, 0, _8330 - 1) + _8358, _8358, _8362);
                            float _17667;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17667 = texelFetch(PointShadowMap0, ivec3(_17605, _17610, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17667 = texelFetch(PointShadowMap1, ivec3(_17605, _17610, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17667 = texelFetch(PointShadowMap2, ivec3(_17605, _17610, 0).xy, 0).x;
                                    break;
                                }
                                _17667 = texelFetch(PointShadowMap3, ivec3(_17605, _17610, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17684 = clamp(_8342 + 1, 0, _8330 - 1);
                            int _17689 = clamp(clamp(_8354, 0, _8330 - 1) + _8358, _8358, _8362);
                            float _17746;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17746 = texelFetch(PointShadowMap0, ivec3(_17684, _17689, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17746 = texelFetch(PointShadowMap1, ivec3(_17684, _17689, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17746 = texelFetch(PointShadowMap2, ivec3(_17684, _17689, 0).xy, 0).x;
                                    break;
                                }
                                _17746 = texelFetch(PointShadowMap3, ivec3(_17684, _17689, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17774 = clamp(_8342 + (-1), 0, _8330 - 1);
                            int _17779 = clamp(clamp(_8354 + 1, 0, _8330 - 1) + _8358, _8358, _8362);
                            float _17836;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17836 = texelFetch(PointShadowMap0, ivec3(_17774, _17779, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17836 = texelFetch(PointShadowMap1, ivec3(_17774, _17779, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17836 = texelFetch(PointShadowMap2, ivec3(_17774, _17779, 0).xy, 0).x;
                                    break;
                                }
                                _17836 = texelFetch(PointShadowMap3, ivec3(_17774, _17779, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17853 = clamp(_8342, 0, _8330 - 1);
                            int _17858 = clamp(clamp(_8354 + 1, 0, _8330 - 1) + _8358, _8358, _8362);
                            float _17915;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17915 = texelFetch(PointShadowMap0, ivec3(_17853, _17858, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17915 = texelFetch(PointShadowMap1, ivec3(_17853, _17858, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17915 = texelFetch(PointShadowMap2, ivec3(_17853, _17858, 0).xy, 0).x;
                                    break;
                                }
                                _17915 = texelFetch(PointShadowMap3, ivec3(_17853, _17858, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17932 = clamp(_8342 + 1, 0, _8330 - 1);
                            int _17937 = clamp(clamp(_8354 + 1, 0, _8330 - 1) + _8358, _8358, _8362);
                            float _17994;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17994 = texelFetch(PointShadowMap0, ivec3(_17932, _17937, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17994 = texelFetch(PointShadowMap1, ivec3(_17932, _17937, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17994 = texelFetch(PointShadowMap2, ivec3(_17932, _17937, 0).xy, 0).x;
                                    break;
                                }
                                _17994 = texelFetch(PointShadowMap3, ivec3(_17932, _17937, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13346 = ((((((((float(_13342 >= (_8150.w - _8367)) + ((_17420 >= (_8150.w - _8367)) ? 2.0 : 0.0)) + float(_17501 >= (_8150.w - _8367))) + ((_17588 >= (_8150.w - _8367)) ? 2.0 : 0.0)) + ((_17667 >= (_8150.w - _8367)) ? 4.0 : 0.0)) + ((_17746 >= (_8150.w - _8367)) ? 2.0 : 0.0)) + float(_17836 >= (_8150.w - _8367))) + ((_17915 >= (_8150.w - _8367)) ? 2.0 : 0.0)) + float(_17994 >= (_8150.w - _8367))) * 0.0625;
                            break;
                        } while(false);
                        _13347 = _13346;
                        break;
                    } while(false);
                    _13356 = _13334 * _13347;
                }
                else
                {
                    _13356 = _13334;
                }
                _13392 = _12795 + _13356;
            }
            else
            {
                uint _6411 = LightIndexList_1._data[_6358] - _1673.ClusterGridData.numPointLights;
                vec3 _8520 = SpotLightsBuffer_1._data[_6411].position - i_worldPos;
                float _8522 = length(_8520);
                vec3 _8527 = _8520 / vec3(max(_8522, 9.9999997473787516355514526367188e-05));
                float _8561 = _8522 / SpotLightsBuffer_1._data[_6411].radius;
                float _8564 = _8561 * _8561;
                float _8569 = clamp(1.0 - (_8564 * _8564), 0.0, 1.0);
                float _8586 = clamp((dot(-_8527, SpotLightsBuffer_1._data[_6411].direction) * SpotLightsBuffer_1._data[_6411].spotScale) + SpotLightsBuffer_1._data[_6411].spotOffset, 0.0, 1.0);
                vec3 _13301;
                do
                {
                    float _8616 = clamp(dot(_12683, _8527), 0.0, 1.0);
                    if (_8616 <= 0.0)
                    {
                        _13301 = vec3(0.0);
                        break;
                    }
                    vec3 _8625 = normalize(_4910 + _8527);
                    float _8631 = max(dot(_12683, _4910), 9.9999997473787516355514526367188e-05);
                    float _8636 = clamp(dot(_12683, _8625), 0.0, 1.0);
                    vec3 _8647 = mix(vec3(0.039999999105930328369140625), _12685, vec3(i_material.x));
                    float _8691 = clamp(1.0 - clamp(dot(_4910, _8625), 0.0, 1.0), 0.0, 1.0);
                    float _8694 = _8691 * _8691;
                    vec3 _8705 = _8647 + ((vec3(1.0) - _8647) * ((_8694 * _8694) * _8691));
                    float _8713 = max(_4939, 0.04500000178813934326171875);
                    float _8716 = _8713 * _8713;
                    float _8719 = _8716 * _8716;
                    float _8727 = max(((_8636 * _8636) * (_8719 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8741 = max(_4939, 0.04500000178813934326171875);
                    float _8748 = ((_8741 * _8741) * _8741) * _8741;
                    _13301 = ((((((vec3(1.0) - _8705) * (1.0 - i_material.x)) * _12685) * vec3(0.3183098733425140380859375)) + (_8705 * ((_8719 / ((3.1415927410125732421875 * _8727) * _8727)) * (0.5 / max((_8616 * sqrt(((_8631 * _8631) * (1.0 - _8748)) + _8748)) + (_8631 * sqrt(((_8616 * _8616) * (1.0 - _8748)) + _8748)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6411].color * SpotLightsBuffer_1._data[_6411].intensity) * (((_8569 * _8569) / max(_8522 * _8522, 9.9999997473787516355514526367188e-05)) * (_8586 * _8586)))) * _8616;
                    break;
                } while(false);
                vec3 _13323;
                if (any(greaterThan(_13301, vec3(0.0))))
                {
                    uint _6446 = LightIndexList_1._data[_6358] - _1673.ClusterGridData.numPointLights;
                    float _13314;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6358] - _1673.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13314 = 1.0;
                            break;
                        }
                        float _13313;
                        do
                        {
                            if (_4803 < 0.5)
                            {
                                _13313 = 1.0;
                                break;
                            }
                            vec4 _12348 = _1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].posType;
                            vec4 _12349 = _1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].params;
                            _12350[0] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[0u]);
                            _12350[1] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[1u]);
                            _12350[2] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[2u]);
                            _12350[3] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[3u]);
                            _12350[4] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[4u]);
                            _12350[5] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[5u]);
                            float _8859 = length(i_worldPos - _1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].posType.xyz);
                            float _8869 = dot(_12683, i_worldPos - _1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].posType.xyz) / max(_8859, 9.9999997473787516355514526367188e-05);
                            vec3 _8887 = i_worldPos + (_12683 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8859) / _12349.z) * sqrt(clamp(1.0 - (_8869 * _8869), 0.0, 1.0)))));
                            vec3 _8892 = _8887 - _1291.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].posType.xyz;
                            vec3 _8803 = _8892;
                            uint _13302;
                            if (_12348.w < 0.5)
                            {
                                vec3 _8805 = abs(_8892);
                                uint _13303;
                                if ((_8805.x >= _8805.y) && (_8805.x >= _8805.z))
                                {
                                    _13303 = (_8803.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13304;
                                    if (_8805.y >= _8805.z)
                                    {
                                        _13304 = (_8803.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13304 = (_8803.z > 0.0) ? 4u : 5u;
                                    }
                                    _13303 = _13304;
                                }
                                _13302 = _13303;
                            }
                            else
                            {
                                _13302 = 0u;
                            }
                            if (_13302 >= uint(_12349.y))
                            {
                                _13313 = 1.0;
                                break;
                            }
                            vec4 _8806 = vec4(_8887, 1.0) * _12350[_13302];
                            if (_8806.w <= _12349.x)
                            {
                                _13313 = 1.0;
                                break;
                            }
                            float _8961 = _8806.x / _8806.w;
                            float _8966 = _8806.y / _8806.w;
                            if ((_12348.w >= 0.5) && ((abs(_8961) > 1.0) || (abs(_8966) > 1.0)))
                            {
                                _13313 = 1.0;
                                break;
                            }
                            int _8986 = int(_12349.z);
                            int _8998 = clamp(int(roundEven((((clamp(_8961, -1.0, 1.0) * 0.5) + 0.5) * float(_8986)) - 0.5)), 0, _8986 - 1);
                            int _9010 = clamp(int(roundEven(((0.5 - (clamp(_8966, -1.0, 1.0) * 0.5)) * float(_8986)) - 0.5)), 0, _8986 - 1);
                            int _9014 = int(_13302) * _8986;
                            int _9018 = (_9014 + _8986) - 1;
                            float _9023 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8806.w);
                            int _9045 = clamp(_8998 + (-1), 0, _8986 - 1);
                            int _9057 = clamp(clamp(_9010 + (-1), 0, _8986 - 1) + _9014, _9014, _9018);
                            float _13309;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _13309 = texelFetch(PointShadowMap0, ivec3(_9045, _9057, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _13309 = texelFetch(PointShadowMap1, ivec3(_9045, _9057, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _13309 = texelFetch(PointShadowMap2, ivec3(_9045, _9057, 0).xy, 0).x;
                                    break;
                                }
                                _13309 = texelFetch(PointShadowMap3, ivec3(_9045, _9057, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16700 = clamp(_8998, 0, _8986 - 1);
                            int _16705 = clamp(clamp(_9010 + (-1), 0, _8986 - 1) + _9014, _9014, _9018);
                            float _16762;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _16762 = texelFetch(PointShadowMap0, ivec3(_16700, _16705, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _16762 = texelFetch(PointShadowMap1, ivec3(_16700, _16705, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _16762 = texelFetch(PointShadowMap2, ivec3(_16700, _16705, 0).xy, 0).x;
                                    break;
                                }
                                _16762 = texelFetch(PointShadowMap3, ivec3(_16700, _16705, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16781 = clamp(_8998 + 1, 0, _8986 - 1);
                            int _16786 = clamp(clamp(_9010 + (-1), 0, _8986 - 1) + _9014, _9014, _9018);
                            float _16843;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _16843 = texelFetch(PointShadowMap0, ivec3(_16781, _16786, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _16843 = texelFetch(PointShadowMap1, ivec3(_16781, _16786, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _16843 = texelFetch(PointShadowMap2, ivec3(_16781, _16786, 0).xy, 0).x;
                                    break;
                                }
                                _16843 = texelFetch(PointShadowMap3, ivec3(_16781, _16786, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16868 = clamp(_8998 + (-1), 0, _8986 - 1);
                            int _16873 = clamp(clamp(_9010, 0, _8986 - 1) + _9014, _9014, _9018);
                            float _16930;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _16930 = texelFetch(PointShadowMap0, ivec3(_16868, _16873, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _16930 = texelFetch(PointShadowMap1, ivec3(_16868, _16873, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _16930 = texelFetch(PointShadowMap2, ivec3(_16868, _16873, 0).xy, 0).x;
                                    break;
                                }
                                _16930 = texelFetch(PointShadowMap3, ivec3(_16868, _16873, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16947 = clamp(_8998, 0, _8986 - 1);
                            int _16952 = clamp(clamp(_9010, 0, _8986 - 1) + _9014, _9014, _9018);
                            float _17009;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17009 = texelFetch(PointShadowMap0, ivec3(_16947, _16952, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17009 = texelFetch(PointShadowMap1, ivec3(_16947, _16952, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17009 = texelFetch(PointShadowMap2, ivec3(_16947, _16952, 0).xy, 0).x;
                                    break;
                                }
                                _17009 = texelFetch(PointShadowMap3, ivec3(_16947, _16952, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17026 = clamp(_8998 + 1, 0, _8986 - 1);
                            int _17031 = clamp(clamp(_9010, 0, _8986 - 1) + _9014, _9014, _9018);
                            float _17088;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17088 = texelFetch(PointShadowMap0, ivec3(_17026, _17031, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17088 = texelFetch(PointShadowMap1, ivec3(_17026, _17031, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17088 = texelFetch(PointShadowMap2, ivec3(_17026, _17031, 0).xy, 0).x;
                                    break;
                                }
                                _17088 = texelFetch(PointShadowMap3, ivec3(_17026, _17031, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17116 = clamp(_8998 + (-1), 0, _8986 - 1);
                            int _17121 = clamp(clamp(_9010 + 1, 0, _8986 - 1) + _9014, _9014, _9018);
                            float _17178;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17178 = texelFetch(PointShadowMap0, ivec3(_17116, _17121, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17178 = texelFetch(PointShadowMap1, ivec3(_17116, _17121, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17178 = texelFetch(PointShadowMap2, ivec3(_17116, _17121, 0).xy, 0).x;
                                    break;
                                }
                                _17178 = texelFetch(PointShadowMap3, ivec3(_17116, _17121, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17195 = clamp(_8998, 0, _8986 - 1);
                            int _17200 = clamp(clamp(_9010 + 1, 0, _8986 - 1) + _9014, _9014, _9018);
                            float _17257;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17257 = texelFetch(PointShadowMap0, ivec3(_17195, _17200, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17257 = texelFetch(PointShadowMap1, ivec3(_17195, _17200, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17257 = texelFetch(PointShadowMap2, ivec3(_17195, _17200, 0).xy, 0).x;
                                    break;
                                }
                                _17257 = texelFetch(PointShadowMap3, ivec3(_17195, _17200, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17274 = clamp(_8998 + 1, 0, _8986 - 1);
                            int _17279 = clamp(clamp(_9010 + 1, 0, _8986 - 1) + _9014, _9014, _9018);
                            float _17336;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17336 = texelFetch(PointShadowMap0, ivec3(_17274, _17279, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17336 = texelFetch(PointShadowMap1, ivec3(_17274, _17279, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17336 = texelFetch(PointShadowMap2, ivec3(_17274, _17279, 0).xy, 0).x;
                                    break;
                                }
                                _17336 = texelFetch(PointShadowMap3, ivec3(_17274, _17279, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13313 = ((((((((float(_13309 >= (_8806.w - _9023)) + ((_16762 >= (_8806.w - _9023)) ? 2.0 : 0.0)) + float(_16843 >= (_8806.w - _9023))) + ((_16930 >= (_8806.w - _9023)) ? 2.0 : 0.0)) + ((_17009 >= (_8806.w - _9023)) ? 4.0 : 0.0)) + ((_17088 >= (_8806.w - _9023)) ? 2.0 : 0.0)) + float(_17178 >= (_8806.w - _9023))) + ((_17257 >= (_8806.w - _9023)) ? 2.0 : 0.0)) + float(_17336 >= (_8806.w - _9023))) * 0.0625;
                            break;
                        } while(false);
                        _13314 = _13313;
                        break;
                    } while(false);
                    _13323 = _13301 * _13314;
                }
                else
                {
                    _13323 = _13301;
                }
                _13392 = _12795 + _13323;
            }
        }
        vec3 _5106 = (((((max(vec3(1.0) - _5010, vec3(0.0)) * (1.0 - i_material.x)) * _12685) * mix(max(_6130, vec3(0.0)) * _1890.Ibl.intensity, _5052.xyz, vec3(_4506.w))) * _4959) + ((_5010 * mix(max(_6217, vec3(0.0)) * _1890.Ibl.intensity, _5052.xyz, vec3(_4506.w))) * clamp((pow(_4964 + _4959, exp2(((-16.0) * _4939) - 1.0)) - 1.0) + _4959, 0.0, 1.0))) + _12795;
        vec3 _13146;
        if (_4739 == 0)
        {
            vec3 _13147;
            if (_4806 > 0u)
            {
                vec4 _12492 = SssProfiles_1._data[_4806].p0;
                vec4 _12493 = SssProfiles_1._data[_4806].p1;
                vec4 _12494 = SssProfiles_1._data[_4806].p2;
                vec4 _12495 = SssProfiles_1._data[_4806].p3;
                vec3 _13148;
                if ((_12492.x > 1.5) && (_12495.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5139 = -_1620.SunLight.direction;
                    bvec3 _5140 = bvec3(_1610.Globals.hasSun != 0u);
                    vec3 _5149 = _1620.SunLight.color * _1620.SunLight.intensity;
                    bvec3 _5150 = bvec3(_1610.Globals.hasSun != 0u);
                    vec3 _13145;
                    do
                    {
                        float _9177 = clamp(_12495.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9177 <= 0.001000000047497451305389404296875)
                        {
                            _13145 = _5106;
                            break;
                        }
                        float _9191 = clamp(_12494.w, 0.0, 1.0);
                        float _9210 = clamp(min(clamp((dot(_12683, vec3(_5140.x ? _5139.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5140.y ? _5139.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5140.z ? _5139.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9191) / (1.0 + _9191), 0.0, 1.0), clamp(dot(_5106, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12685 * vec3(_5150.x ? _5149.x : vec3(1.0).x, _5150.y ? _5149.y : vec3(1.0).y, _5150.z ? _5149.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9191 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9218 = mix(SssProfiles_1._data[_4806].p2.xyz, SssProfiles_1._data[_4806].p3.xyz, vec3(_9210 * 2.0));
                        vec3 _9225 = mix(SssProfiles_1._data[_4806].p3.xyz, SssProfiles_1._data[_4806].p4.xyz, vec3((_9210 - 0.5) * 2.0));
                        bvec3 _9226 = bvec3(_9210 < 0.5);
                        vec3 _9227 = vec3(_9226.x ? _9218.x : _9225.x, _9226.y ? _9218.y : _9225.y, _9226.z ? _9218.z : _9225.z);
                        _13145 = mix(_5106, _5106 * (_9227 / vec3(max(dot(_9227, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9177));
                        break;
                    } while(false);
                    _13148 = _13145;
                }
                else
                {
                    vec3 _13149;
                    if (_12492.x > 0.5)
                    {
                        vec3 _5180 = max(SssProfiles_1._data[_4806].p1.xyz, vec3(0.0));
                        float _5183 = max(_12492.z, 0.0);
                        float _5186 = max(_12492.w, 0.00999999977648258209228515625);
                        float _5189 = clamp(_12493.w, 0.0, 1.0);
                        float _5192 = max(_12494.w, 0.5);
                        float _5197 = clamp(_12492.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5200 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13150;
                        if (_5200 > 0.001000000047497451305389404296875)
                        {
                            vec3 _13012;
                            if (_1610.Globals.hasSun != 0u)
                            {
                                float _12935;
                                do
                                {
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12935 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12934;
                                    do
                                    {
                                        uint _12882;
                                        _12882 = 0u;
                                        uint _9307;
                                        for (; (_12882 < _780.Csm.cascadeCount) && (i_viewDepth > _780.Csm.cascades[_12882].splitFar); _12882 = _9307)
                                        {
                                            _9307 = _12882 + uint(1);
                                        }
                                        if (_12882 >= _780.Csm.cascadeCount)
                                        {
                                            _12934 = 1.0;
                                            break;
                                        }
                                        float _12902;
                                        do
                                        {
                                            vec4 _9441 = vec4(i_worldPos + (_12683 * (_780.Csm.normalBias * _780.Csm.cascades[_12882].texelWorldSize)), 1.0) * _780.Csm.cascades[_12882].viewProj;
                                            vec3 _9382 = _9441.xyz;
                                            if (any(greaterThan(abs(_9441.xy), vec2(1.0))) || (_9382.z > 1.0))
                                            {
                                                _12902 = 1.0;
                                                break;
                                            }
                                            float _9461 = _9382.z - (_780.Csm.depthBias / _780.Csm.cascades[_12882].depthRange);
                                            vec2 _9474 = vec2((_9382.x * 0.5) + 0.5, 0.5 - (_9382.y * 0.5)) * _780.Csm.shadowMapSize;
                                            int _9477 = int(_780.Csm.shadowMapSize) - 1;
                                            vec2 _9480 = _9474 - vec2(0.5);
                                            float _12893;
                                            if (_780.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9488 = floor(_9474);
                                                vec2 _9390 = _9480 - _9488;
                                                float _9391[3] = float[]((0.5 * (0.5 - _9390.x)) * (0.5 - _9390.x), 0.75 - (_9390.x * _9390.x), (0.5 * (0.5 + _9390.x)) * (0.5 + _9390.x));
                                                float _9392[3] = float[]((0.5 * (0.5 - _9390.y)) * (0.5 - _9390.y), 0.75 - (_9390.y * _9390.y), (0.5 * (0.5 + _9390.y)) * (0.5 + _9390.y));
                                                ivec2 _9558 = clamp(ivec2(_9488) + ivec2(-1), ivec2(0), ivec2(_9477));
                                                float _12898;
                                                do
                                                {
                                                    if (_12882 == 0u)
                                                    {
                                                        _12898 = texelFetch(CsmMap0, ivec3(_9558, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 1u)
                                                    {
                                                        _12898 = texelFetch(CsmMap1, ivec3(_9558, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 2u)
                                                    {
                                                        _12898 = texelFetch(CsmMap2, ivec3(_9558, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12898 = texelFetch(CsmMap3, ivec3(_9558, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15787 = clamp(ivec2(_9488) + ivec2(0, -1), ivec2(0), ivec2(_9477));
                                                float _15848;
                                                do
                                                {
                                                    if (_12882 == 0u)
                                                    {
                                                        _15848 = texelFetch(CsmMap0, ivec3(_15787, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 1u)
                                                    {
                                                        _15848 = texelFetch(CsmMap1, ivec3(_15787, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 2u)
                                                    {
                                                        _15848 = texelFetch(CsmMap2, ivec3(_15787, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15848 = texelFetch(CsmMap3, ivec3(_15787, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15867 = clamp(ivec2(_9488) + ivec2(1, -1), ivec2(0), ivec2(_9477));
                                                float _15928;
                                                do
                                                {
                                                    if (_12882 == 0u)
                                                    {
                                                        _15928 = texelFetch(CsmMap0, ivec3(_15867, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 1u)
                                                    {
                                                        _15928 = texelFetch(CsmMap1, ivec3(_15867, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 2u)
                                                    {
                                                        _15928 = texelFetch(CsmMap2, ivec3(_15867, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15928 = texelFetch(CsmMap3, ivec3(_15867, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15951 = clamp(ivec2(_9488) + ivec2(-1, 0), ivec2(0), ivec2(_9477));
                                                float _16012;
                                                do
                                                {
                                                    if (_12882 == 0u)
                                                    {
                                                        _16012 = texelFetch(CsmMap0, ivec3(_15951, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 1u)
                                                    {
                                                        _16012 = texelFetch(CsmMap1, ivec3(_15951, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 2u)
                                                    {
                                                        _16012 = texelFetch(CsmMap2, ivec3(_15951, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16012 = texelFetch(CsmMap3, ivec3(_15951, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16029 = clamp(ivec2(_9488), ivec2(0), ivec2(_9477));
                                                float _16090;
                                                do
                                                {
                                                    if (_12882 == 0u)
                                                    {
                                                        _16090 = texelFetch(CsmMap0, ivec3(_16029, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 1u)
                                                    {
                                                        _16090 = texelFetch(CsmMap1, ivec3(_16029, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 2u)
                                                    {
                                                        _16090 = texelFetch(CsmMap2, ivec3(_16029, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16090 = texelFetch(CsmMap3, ivec3(_16029, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16107 = clamp(ivec2(_9488) + ivec2(1, 0), ivec2(0), ivec2(_9477));
                                                float _16168;
                                                do
                                                {
                                                    if (_12882 == 0u)
                                                    {
                                                        _16168 = texelFetch(CsmMap0, ivec3(_16107, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 1u)
                                                    {
                                                        _16168 = texelFetch(CsmMap1, ivec3(_16107, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 2u)
                                                    {
                                                        _16168 = texelFetch(CsmMap2, ivec3(_16107, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16168 = texelFetch(CsmMap3, ivec3(_16107, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16194 = clamp(ivec2(_9488) + ivec2(-1, 1), ivec2(0), ivec2(_9477));
                                                float _16255;
                                                do
                                                {
                                                    if (_12882 == 0u)
                                                    {
                                                        _16255 = texelFetch(CsmMap0, ivec3(_16194, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 1u)
                                                    {
                                                        _16255 = texelFetch(CsmMap1, ivec3(_16194, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 2u)
                                                    {
                                                        _16255 = texelFetch(CsmMap2, ivec3(_16194, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16255 = texelFetch(CsmMap3, ivec3(_16194, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16272 = clamp(ivec2(_9488) + ivec2(0, 1), ivec2(0), ivec2(_9477));
                                                float _16333;
                                                do
                                                {
                                                    if (_12882 == 0u)
                                                    {
                                                        _16333 = texelFetch(CsmMap0, ivec3(_16272, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 1u)
                                                    {
                                                        _16333 = texelFetch(CsmMap1, ivec3(_16272, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 2u)
                                                    {
                                                        _16333 = texelFetch(CsmMap2, ivec3(_16272, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16333 = texelFetch(CsmMap3, ivec3(_16272, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16350 = clamp(ivec2(_9488) + ivec2(1), ivec2(0), ivec2(_9477));
                                                float _16411;
                                                do
                                                {
                                                    if (_12882 == 0u)
                                                    {
                                                        _16411 = texelFetch(CsmMap0, ivec3(_16350, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 1u)
                                                    {
                                                        _16411 = texelFetch(CsmMap1, ivec3(_16350, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12882 == 2u)
                                                    {
                                                        _16411 = texelFetch(CsmMap2, ivec3(_16350, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16411 = texelFetch(CsmMap3, ivec3(_16350, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16415 = (((((((((_9391[0] * _9392[0]) * float(_9461 <= _12898)) + ((_9391[1] * _9392[0]) * float(_9461 <= _15848))) + ((_9391[2] * _9392[0]) * float(_9461 <= _15928))) + ((_9391[0] * _9392[1]) * float(_9461 <= _16012))) + ((_9391[1] * _9392[1]) * float(_9461 <= _16090))) + ((_9391[2] * _9392[1]) * float(_9461 <= _16168))) + ((_9391[0] * _9392[2]) * float(_9461 <= _16255))) + ((_9391[1] * _9392[2]) * float(_9461 <= _16333))) + ((_9391[2] * _9392[2]) * float(_9461 <= _16411));
                                                _12893 = _16415;
                                            }
                                            else
                                            {
                                                float _12895;
                                                if (_780.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9589 = floor(_9480);
                                                    vec2 _9399 = _9480 - _9589;
                                                    ivec2 _9611 = clamp(ivec2(_9589), ivec2(0), ivec2(_9477));
                                                    float _12887;
                                                    do
                                                    {
                                                        if (_12882 == 0u)
                                                        {
                                                            _12887 = texelFetch(CsmMap0, ivec3(_9611, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 1u)
                                                        {
                                                            _12887 = texelFetch(CsmMap1, ivec3(_9611, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 2u)
                                                        {
                                                            _12887 = texelFetch(CsmMap2, ivec3(_9611, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12887 = texelFetch(CsmMap3, ivec3(_9611, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16431 = clamp(ivec2(_9589) + ivec2(1, 0), ivec2(0), ivec2(_9477));
                                                    float _16502;
                                                    do
                                                    {
                                                        if (_12882 == 0u)
                                                        {
                                                            _16502 = texelFetch(CsmMap0, ivec3(_16431, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 1u)
                                                        {
                                                            _16502 = texelFetch(CsmMap1, ivec3(_16431, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 2u)
                                                        {
                                                            _16502 = texelFetch(CsmMap2, ivec3(_16431, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16502 = texelFetch(CsmMap3, ivec3(_16431, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16523 = clamp(ivec2(_9589) + ivec2(0, 1), ivec2(0), ivec2(_9477));
                                                    float _16594;
                                                    do
                                                    {
                                                        if (_12882 == 0u)
                                                        {
                                                            _16594 = texelFetch(CsmMap0, ivec3(_16523, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 1u)
                                                        {
                                                            _16594 = texelFetch(CsmMap1, ivec3(_16523, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 2u)
                                                        {
                                                            _16594 = texelFetch(CsmMap2, ivec3(_16523, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16594 = texelFetch(CsmMap3, ivec3(_16523, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16609 = clamp(ivec2(_9589) + ivec2(1), ivec2(0), ivec2(_9477));
                                                    float _16680;
                                                    do
                                                    {
                                                        if (_12882 == 0u)
                                                        {
                                                            _16680 = texelFetch(CsmMap0, ivec3(_16609, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 1u)
                                                        {
                                                            _16680 = texelFetch(CsmMap1, ivec3(_16609, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 2u)
                                                        {
                                                            _16680 = texelFetch(CsmMap2, ivec3(_16609, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16680 = texelFetch(CsmMap3, ivec3(_16609, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12895 = (((((1.0 - _9399.x) * (1.0 - _9399.y)) * float(_9461 <= _12887)) + ((_9399.x * (1.0 - _9399.y)) * float(_9461 <= _16502))) + (((1.0 - _9399.x) * _9399.y) * float(_9461 <= _16594))) + ((_9399.x * _9399.y) * float(_9461 <= _16680));
                                                }
                                                else
                                                {
                                                    ivec2 _9653 = clamp(ivec2(floor(_9474)), ivec2(0), ivec2(_9477));
                                                    float _12883;
                                                    do
                                                    {
                                                        if (_12882 == 0u)
                                                        {
                                                            _12883 = texelFetch(CsmMap0, ivec3(_9653, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 1u)
                                                        {
                                                            _12883 = texelFetch(CsmMap1, ivec3(_9653, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12882 == 2u)
                                                        {
                                                            _12883 = texelFetch(CsmMap2, ivec3(_9653, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12883 = texelFetch(CsmMap3, ivec3(_9653, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12895 = float(_9461 <= _12883);
                                                }
                                                _12893 = _12895;
                                            }
                                            _12902 = _12893;
                                            break;
                                        } while(false);
                                        float _9340 = _780.Csm.blendFraction * (_780.Csm.cascades[_12882].splitFar - _780.Csm.cascades[_12882].splitNear);
                                        float _12933;
                                        if ((((_12882 + 1u) < _780.Csm.cascadeCount) && (_9340 > 0.0)) && (i_viewDepth > (_780.Csm.cascades[_12882].splitFar - _9340)))
                                        {
                                            uint _9368 = _12882 + 1u;
                                            float _12932;
                                            do
                                            {
                                                vec4 _9941 = vec4(i_worldPos + (_12683 * (_780.Csm.normalBias * _780.Csm.cascades[_9368].texelWorldSize)), 1.0) * _780.Csm.cascades[_9368].viewProj;
                                                vec3 _9882 = _9941.xyz;
                                                if (any(greaterThan(abs(_9941.xy), vec2(1.0))) || (_9882.z > 1.0))
                                                {
                                                    _12932 = 1.0;
                                                    break;
                                                }
                                                float _9961 = _9882.z - (_780.Csm.depthBias / _780.Csm.cascades[_9368].depthRange);
                                                vec2 _9974 = vec2((_9882.x * 0.5) + 0.5, 0.5 - (_9882.y * 0.5)) * _780.Csm.shadowMapSize;
                                                int _9977 = int(_780.Csm.shadowMapSize) - 1;
                                                vec2 _9980 = _9974 - vec2(0.5);
                                                float _12923;
                                                if (_780.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9988 = floor(_9974);
                                                    vec2 _9890 = _9980 - _9988;
                                                    float _9891[3] = float[]((0.5 * (0.5 - _9890.x)) * (0.5 - _9890.x), 0.75 - (_9890.x * _9890.x), (0.5 * (0.5 + _9890.x)) * (0.5 + _9890.x));
                                                    float _9892[3] = float[]((0.5 * (0.5 - _9890.y)) * (0.5 - _9890.y), 0.75 - (_9890.y * _9890.y), (0.5 * (0.5 + _9890.y)) * (0.5 + _9890.y));
                                                    ivec2 _10058 = clamp(ivec2(_9988) + ivec2(-1), ivec2(0), ivec2(_9977));
                                                    float _12928;
                                                    do
                                                    {
                                                        if (_9368 == 0u)
                                                        {
                                                            _12928 = texelFetch(CsmMap0, ivec3(_10058, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 1u)
                                                        {
                                                            _12928 = texelFetch(CsmMap1, ivec3(_10058, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 2u)
                                                        {
                                                            _12928 = texelFetch(CsmMap2, ivec3(_10058, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12928 = texelFetch(CsmMap3, ivec3(_10058, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14872 = clamp(ivec2(_9988) + ivec2(0, -1), ivec2(0), ivec2(_9977));
                                                    float _14933;
                                                    do
                                                    {
                                                        if (_9368 == 0u)
                                                        {
                                                            _14933 = texelFetch(CsmMap0, ivec3(_14872, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 1u)
                                                        {
                                                            _14933 = texelFetch(CsmMap1, ivec3(_14872, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 2u)
                                                        {
                                                            _14933 = texelFetch(CsmMap2, ivec3(_14872, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14933 = texelFetch(CsmMap3, ivec3(_14872, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14952 = clamp(ivec2(_9988) + ivec2(1, -1), ivec2(0), ivec2(_9977));
                                                    float _15013;
                                                    do
                                                    {
                                                        if (_9368 == 0u)
                                                        {
                                                            _15013 = texelFetch(CsmMap0, ivec3(_14952, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 1u)
                                                        {
                                                            _15013 = texelFetch(CsmMap1, ivec3(_14952, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 2u)
                                                        {
                                                            _15013 = texelFetch(CsmMap2, ivec3(_14952, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15013 = texelFetch(CsmMap3, ivec3(_14952, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15036 = clamp(ivec2(_9988) + ivec2(-1, 0), ivec2(0), ivec2(_9977));
                                                    float _15097;
                                                    do
                                                    {
                                                        if (_9368 == 0u)
                                                        {
                                                            _15097 = texelFetch(CsmMap0, ivec3(_15036, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 1u)
                                                        {
                                                            _15097 = texelFetch(CsmMap1, ivec3(_15036, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 2u)
                                                        {
                                                            _15097 = texelFetch(CsmMap2, ivec3(_15036, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15097 = texelFetch(CsmMap3, ivec3(_15036, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15114 = clamp(ivec2(_9988), ivec2(0), ivec2(_9977));
                                                    float _15175;
                                                    do
                                                    {
                                                        if (_9368 == 0u)
                                                        {
                                                            _15175 = texelFetch(CsmMap0, ivec3(_15114, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 1u)
                                                        {
                                                            _15175 = texelFetch(CsmMap1, ivec3(_15114, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 2u)
                                                        {
                                                            _15175 = texelFetch(CsmMap2, ivec3(_15114, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15175 = texelFetch(CsmMap3, ivec3(_15114, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15192 = clamp(ivec2(_9988) + ivec2(1, 0), ivec2(0), ivec2(_9977));
                                                    float _15253;
                                                    do
                                                    {
                                                        if (_9368 == 0u)
                                                        {
                                                            _15253 = texelFetch(CsmMap0, ivec3(_15192, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 1u)
                                                        {
                                                            _15253 = texelFetch(CsmMap1, ivec3(_15192, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 2u)
                                                        {
                                                            _15253 = texelFetch(CsmMap2, ivec3(_15192, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15253 = texelFetch(CsmMap3, ivec3(_15192, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15279 = clamp(ivec2(_9988) + ivec2(-1, 1), ivec2(0), ivec2(_9977));
                                                    float _15340;
                                                    do
                                                    {
                                                        if (_9368 == 0u)
                                                        {
                                                            _15340 = texelFetch(CsmMap0, ivec3(_15279, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 1u)
                                                        {
                                                            _15340 = texelFetch(CsmMap1, ivec3(_15279, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 2u)
                                                        {
                                                            _15340 = texelFetch(CsmMap2, ivec3(_15279, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15340 = texelFetch(CsmMap3, ivec3(_15279, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15357 = clamp(ivec2(_9988) + ivec2(0, 1), ivec2(0), ivec2(_9977));
                                                    float _15418;
                                                    do
                                                    {
                                                        if (_9368 == 0u)
                                                        {
                                                            _15418 = texelFetch(CsmMap0, ivec3(_15357, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 1u)
                                                        {
                                                            _15418 = texelFetch(CsmMap1, ivec3(_15357, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 2u)
                                                        {
                                                            _15418 = texelFetch(CsmMap2, ivec3(_15357, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15418 = texelFetch(CsmMap3, ivec3(_15357, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15435 = clamp(ivec2(_9988) + ivec2(1), ivec2(0), ivec2(_9977));
                                                    float _15496;
                                                    do
                                                    {
                                                        if (_9368 == 0u)
                                                        {
                                                            _15496 = texelFetch(CsmMap0, ivec3(_15435, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 1u)
                                                        {
                                                            _15496 = texelFetch(CsmMap1, ivec3(_15435, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9368 == 2u)
                                                        {
                                                            _15496 = texelFetch(CsmMap2, ivec3(_15435, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15496 = texelFetch(CsmMap3, ivec3(_15435, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15500 = (((((((((_9891[0] * _9892[0]) * float(_9961 <= _12928)) + ((_9891[1] * _9892[0]) * float(_9961 <= _14933))) + ((_9891[2] * _9892[0]) * float(_9961 <= _15013))) + ((_9891[0] * _9892[1]) * float(_9961 <= _15097))) + ((_9891[1] * _9892[1]) * float(_9961 <= _15175))) + ((_9891[2] * _9892[1]) * float(_9961 <= _15253))) + ((_9891[0] * _9892[2]) * float(_9961 <= _15340))) + ((_9891[1] * _9892[2]) * float(_9961 <= _15418))) + ((_9891[2] * _9892[2]) * float(_9961 <= _15496));
                                                    _12923 = _15500;
                                                }
                                                else
                                                {
                                                    float _12925;
                                                    if (_780.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10089 = floor(_9980);
                                                        vec2 _9899 = _9980 - _10089;
                                                        ivec2 _10111 = clamp(ivec2(_10089), ivec2(0), ivec2(_9977));
                                                        float _12917;
                                                        do
                                                        {
                                                            if (_9368 == 0u)
                                                            {
                                                                _12917 = texelFetch(CsmMap0, ivec3(_10111, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 1u)
                                                            {
                                                                _12917 = texelFetch(CsmMap1, ivec3(_10111, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 2u)
                                                            {
                                                                _12917 = texelFetch(CsmMap2, ivec3(_10111, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12917 = texelFetch(CsmMap3, ivec3(_10111, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15516 = clamp(ivec2(_10089) + ivec2(1, 0), ivec2(0), ivec2(_9977));
                                                        float _15587;
                                                        do
                                                        {
                                                            if (_9368 == 0u)
                                                            {
                                                                _15587 = texelFetch(CsmMap0, ivec3(_15516, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 1u)
                                                            {
                                                                _15587 = texelFetch(CsmMap1, ivec3(_15516, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 2u)
                                                            {
                                                                _15587 = texelFetch(CsmMap2, ivec3(_15516, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15587 = texelFetch(CsmMap3, ivec3(_15516, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15608 = clamp(ivec2(_10089) + ivec2(0, 1), ivec2(0), ivec2(_9977));
                                                        float _15679;
                                                        do
                                                        {
                                                            if (_9368 == 0u)
                                                            {
                                                                _15679 = texelFetch(CsmMap0, ivec3(_15608, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 1u)
                                                            {
                                                                _15679 = texelFetch(CsmMap1, ivec3(_15608, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 2u)
                                                            {
                                                                _15679 = texelFetch(CsmMap2, ivec3(_15608, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15679 = texelFetch(CsmMap3, ivec3(_15608, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15694 = clamp(ivec2(_10089) + ivec2(1), ivec2(0), ivec2(_9977));
                                                        float _15765;
                                                        do
                                                        {
                                                            if (_9368 == 0u)
                                                            {
                                                                _15765 = texelFetch(CsmMap0, ivec3(_15694, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 1u)
                                                            {
                                                                _15765 = texelFetch(CsmMap1, ivec3(_15694, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 2u)
                                                            {
                                                                _15765 = texelFetch(CsmMap2, ivec3(_15694, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15765 = texelFetch(CsmMap3, ivec3(_15694, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12925 = (((((1.0 - _9899.x) * (1.0 - _9899.y)) * float(_9961 <= _12917)) + ((_9899.x * (1.0 - _9899.y)) * float(_9961 <= _15587))) + (((1.0 - _9899.x) * _9899.y) * float(_9961 <= _15679))) + ((_9899.x * _9899.y) * float(_9961 <= _15765));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10153 = clamp(ivec2(floor(_9974)), ivec2(0), ivec2(_9977));
                                                        float _12913;
                                                        do
                                                        {
                                                            if (_9368 == 0u)
                                                            {
                                                                _12913 = texelFetch(CsmMap0, ivec3(_10153, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 1u)
                                                            {
                                                                _12913 = texelFetch(CsmMap1, ivec3(_10153, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9368 == 2u)
                                                            {
                                                                _12913 = texelFetch(CsmMap2, ivec3(_10153, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12913 = texelFetch(CsmMap3, ivec3(_10153, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12925 = float(_9961 <= _12913);
                                                    }
                                                    _12923 = _12925;
                                                }
                                                _12932 = _12923;
                                                break;
                                            } while(false);
                                            _12933 = mix(_12902, _12932, clamp((i_viewDepth - (_780.Csm.cascades[_12882].splitFar - _9340)) / _9340, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12933 = _12902;
                                        }
                                        _12934 = _12933;
                                        break;
                                    } while(false);
                                    _12935 = _12934;
                                    break;
                                } while(false);
                                vec3 _5224 = -_1620.SunLight.direction;
                                vec3 _5231 = (_1620.SunLight.color * _1620.SunLight.intensity) * ((_4803 > 0.5) ? _12935 : 1.0);
                                vec3 _12984;
                                if (_5183 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10445 = (_12683 * _5189) - _1620.SunLight.direction;
                                    float _10448 = dot(_10445, _10445);
                                    vec3 _10454 = _10445 * inversesqrt(_10448);
                                    bvec3 _10456 = bvec3(_10448 > 9.9999999392252902907785028219223e-09);
                                    _12984 = ((((_5231 * _12685) * _5180) * pow(clamp(dot(_4910, -vec3(_10456.x ? _10454.x : _5224.x, _10456.y ? _10454.y : _5224.y, _10456.z ? _10454.z : _5224.z)), 0.0, 1.0), max(_5192, 0.5))) * max(_5183, 0.0)) * exp(-max(_5186, 0.0));
                                }
                                else
                                {
                                    _12984 = vec3(0.0);
                                }
                                float _10412 = dot(_12683, _5224);
                                _13012 = _12984 + ((((_5231 * _12685) * _5180) * ((max(0.0, (_10412 + _5197) / (1.0 + _5197)) - max(0.0, _10412)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _13012 = vec3(0.0);
                            }
                            uvec3 _10485 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1673.ClusterGridData.tileSizePx)), uvec2(_1673.ClusterGridData.gridX - 1u, _1673.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1673.ClusterGridData.zNear)) * _1673.ClusterGridData.sliceScale) + _1673.ClusterGridData.sliceBias), 0.0, float(_1673.ClusterGridData.gridZ - 1u))));
                            uint _10551 = (_10485.x + (_10485.y * _1673.ClusterGridData.gridX)) + ((_10485.z * _1673.ClusterGridData.gridX) * _1673.ClusterGridData.gridY);
                            vec3 _13011;
                            _13011 = _13012;
                            mat4 _12300[6];
                            mat4 _12310[6];
                            vec3 _13460;
                            for (uint _13010 = 0u; _13010 < LightGrid_1._data[_10551].count; _13011 = _13460, _13010++)
                            {
                                uint _5300 = LightGrid_1._data[_10551].offset + _13010;
                                if (LightIndexList_1._data[_5300] < _1673.ClusterGridData.numPointLights)
                                {
                                    vec3 _5330 = PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].position - i_worldPos;
                                    float _5332 = length(_5330);
                                    vec3 _5337 = _5330 / vec3(max(_5332, 9.9999997473787516355514526367188e-05));
                                    float _10559 = _5332 / PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].radius;
                                    float _10562 = _10559 * _10559;
                                    float _10567 = clamp(1.0 - (_10562 * _10562), 0.0, 1.0);
                                    float _10575 = (_10567 * _10567) / max(_5332 * _5332, 9.9999997473787516355514526367188e-05);
                                    vec3 _13461;
                                    if (_10575 > 0.0)
                                    {
                                        float _13097;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].flags & 8u) == 0u)
                                            {
                                                _13097 = 1.0;
                                                break;
                                            }
                                            float _13096;
                                            do
                                            {
                                                if (_4803 < 0.5)
                                                {
                                                    _13096 = 1.0;
                                                    break;
                                                }
                                                vec4 _12308 = _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].posType;
                                                vec4 _12309 = _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].params;
                                                _12310[0] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[0u]);
                                                _12310[1] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[1u]);
                                                _12310[2] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[2u]);
                                                _12310[3] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[3u]);
                                                _12310[4] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[4u]);
                                                _12310[5] = spvWorkaroundRowMajor(_1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[5u]);
                                                float _10659 = length(i_worldPos - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].posType.xyz);
                                                float _10669 = dot(_12683, i_worldPos - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].posType.xyz) / max(_10659, 9.9999997473787516355514526367188e-05);
                                                vec3 _10687 = i_worldPos + (_12683 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10659) / _12309.z) * sqrt(clamp(1.0 - (_10669 * _10669), 0.0, 1.0)))));
                                                vec3 _10692 = _10687 - _1291.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].posType.xyz;
                                                vec3 _10603 = _10692;
                                                uint _13085;
                                                if (_12308.w < 0.5)
                                                {
                                                    vec3 _10605 = abs(_10692);
                                                    uint _13086;
                                                    if ((_10605.x >= _10605.y) && (_10605.x >= _10605.z))
                                                    {
                                                        _13086 = (_10603.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13087;
                                                        if (_10605.y >= _10605.z)
                                                        {
                                                            _13087 = (_10603.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13087 = (_10603.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13086 = _13087;
                                                    }
                                                    _13085 = _13086;
                                                }
                                                else
                                                {
                                                    _13085 = 0u;
                                                }
                                                if (_13085 >= uint(_12309.y))
                                                {
                                                    _13096 = 1.0;
                                                    break;
                                                }
                                                vec4 _10606 = vec4(_10687, 1.0) * _12310[_13085];
                                                if (_10606.w <= _12309.x)
                                                {
                                                    _13096 = 1.0;
                                                    break;
                                                }
                                                float _10761 = _10606.x / _10606.w;
                                                float _10766 = _10606.y / _10606.w;
                                                if ((_12308.w >= 0.5) && ((abs(_10761) > 1.0) || (abs(_10766) > 1.0)))
                                                {
                                                    _13096 = 1.0;
                                                    break;
                                                }
                                                int _10786 = int(_12309.z);
                                                int _10798 = clamp(int(roundEven((((clamp(_10761, -1.0, 1.0) * 0.5) + 0.5) * float(_10786)) - 0.5)), 0, _10786 - 1);
                                                int _10810 = clamp(int(roundEven(((0.5 - (clamp(_10766, -1.0, 1.0) * 0.5)) * float(_10786)) - 0.5)), 0, _10786 - 1);
                                                int _10814 = int(_13085) * _10786;
                                                int _10818 = (_10814 + _10786) - 1;
                                                float _10823 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10606.w);
                                                int _10845 = clamp(_10798 + (-1), 0, _10786 - 1);
                                                int _10857 = clamp(clamp(_10810 + (-1), 0, _10786 - 1) + _10814, _10814, _10818);
                                                float _13092;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _13092 = texelFetch(PointShadowMap0, ivec3(_10845, _10857, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _13092 = texelFetch(PointShadowMap1, ivec3(_10845, _10857, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _13092 = texelFetch(PointShadowMap2, ivec3(_10845, _10857, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13092 = texelFetch(PointShadowMap3, ivec3(_10845, _10857, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14212 = clamp(_10798, 0, _10786 - 1);
                                                int _14217 = clamp(clamp(_10810 + (-1), 0, _10786 - 1) + _10814, _10814, _10818);
                                                float _14274;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14274 = texelFetch(PointShadowMap0, ivec3(_14212, _14217, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14274 = texelFetch(PointShadowMap1, ivec3(_14212, _14217, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14274 = texelFetch(PointShadowMap2, ivec3(_14212, _14217, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14274 = texelFetch(PointShadowMap3, ivec3(_14212, _14217, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14293 = clamp(_10798 + 1, 0, _10786 - 1);
                                                int _14298 = clamp(clamp(_10810 + (-1), 0, _10786 - 1) + _10814, _10814, _10818);
                                                float _14355;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14355 = texelFetch(PointShadowMap0, ivec3(_14293, _14298, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14355 = texelFetch(PointShadowMap1, ivec3(_14293, _14298, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14355 = texelFetch(PointShadowMap2, ivec3(_14293, _14298, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14355 = texelFetch(PointShadowMap3, ivec3(_14293, _14298, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14380 = clamp(_10798 + (-1), 0, _10786 - 1);
                                                int _14385 = clamp(clamp(_10810, 0, _10786 - 1) + _10814, _10814, _10818);
                                                float _14442;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14442 = texelFetch(PointShadowMap0, ivec3(_14380, _14385, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14442 = texelFetch(PointShadowMap1, ivec3(_14380, _14385, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14442 = texelFetch(PointShadowMap2, ivec3(_14380, _14385, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14442 = texelFetch(PointShadowMap3, ivec3(_14380, _14385, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14459 = clamp(_10798, 0, _10786 - 1);
                                                int _14464 = clamp(clamp(_10810, 0, _10786 - 1) + _10814, _10814, _10818);
                                                float _14521;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14521 = texelFetch(PointShadowMap0, ivec3(_14459, _14464, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14521 = texelFetch(PointShadowMap1, ivec3(_14459, _14464, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14521 = texelFetch(PointShadowMap2, ivec3(_14459, _14464, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14521 = texelFetch(PointShadowMap3, ivec3(_14459, _14464, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14538 = clamp(_10798 + 1, 0, _10786 - 1);
                                                int _14543 = clamp(clamp(_10810, 0, _10786 - 1) + _10814, _10814, _10818);
                                                float _14600;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14600 = texelFetch(PointShadowMap0, ivec3(_14538, _14543, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14600 = texelFetch(PointShadowMap1, ivec3(_14538, _14543, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14600 = texelFetch(PointShadowMap2, ivec3(_14538, _14543, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14600 = texelFetch(PointShadowMap3, ivec3(_14538, _14543, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14628 = clamp(_10798 + (-1), 0, _10786 - 1);
                                                int _14633 = clamp(clamp(_10810 + 1, 0, _10786 - 1) + _10814, _10814, _10818);
                                                float _14690;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14690 = texelFetch(PointShadowMap0, ivec3(_14628, _14633, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14690 = texelFetch(PointShadowMap1, ivec3(_14628, _14633, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14690 = texelFetch(PointShadowMap2, ivec3(_14628, _14633, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14690 = texelFetch(PointShadowMap3, ivec3(_14628, _14633, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14707 = clamp(_10798, 0, _10786 - 1);
                                                int _14712 = clamp(clamp(_10810 + 1, 0, _10786 - 1) + _10814, _10814, _10818);
                                                float _14769;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14769 = texelFetch(PointShadowMap0, ivec3(_14707, _14712, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14769 = texelFetch(PointShadowMap1, ivec3(_14707, _14712, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14769 = texelFetch(PointShadowMap2, ivec3(_14707, _14712, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14769 = texelFetch(PointShadowMap3, ivec3(_14707, _14712, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14786 = clamp(_10798 + 1, 0, _10786 - 1);
                                                int _14791 = clamp(clamp(_10810 + 1, 0, _10786 - 1) + _10814, _10814, _10818);
                                                float _14848;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14848 = texelFetch(PointShadowMap0, ivec3(_14786, _14791, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14848 = texelFetch(PointShadowMap1, ivec3(_14786, _14791, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14848 = texelFetch(PointShadowMap2, ivec3(_14786, _14791, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14848 = texelFetch(PointShadowMap3, ivec3(_14786, _14791, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13096 = ((((((((float(_13092 >= (_10606.w - _10823)) + ((_14274 >= (_10606.w - _10823)) ? 2.0 : 0.0)) + float(_14355 >= (_10606.w - _10823))) + ((_14442 >= (_10606.w - _10823)) ? 2.0 : 0.0)) + ((_14521 >= (_10606.w - _10823)) ? 4.0 : 0.0)) + ((_14600 >= (_10606.w - _10823)) ? 2.0 : 0.0)) + float(_14690 >= (_10606.w - _10823))) + ((_14769 >= (_10606.w - _10823)) ? 2.0 : 0.0)) + float(_14848 >= (_10606.w - _10823))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13097 = _13096;
                                            break;
                                        } while(false);
                                        vec3 _5368 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].intensity) * _10575) * (((_5183 > 0.001000000047497451305389404296875) && (_4803 > 0.5)) ? _13097 : 1.0);
                                        vec3 _13114;
                                        if (_5183 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11025 = _5337 + (_12683 * _5189);
                                            float _11028 = dot(_11025, _11025);
                                            vec3 _11034 = _11025 * inversesqrt(_11028);
                                            bvec3 _11036 = bvec3(_11028 > 9.9999999392252902907785028219223e-09);
                                            _13114 = ((((_5368 * _12685) * _5180) * pow(clamp(dot(_4910, -vec3(_11036.x ? _11034.x : _5337.x, _11036.y ? _11034.y : _5337.y, _11036.z ? _11034.z : _5337.z)), 0.0, 1.0), max(_5192, 0.5))) * max(_5183, 0.0)) * exp(-max(_5186, 0.0));
                                        }
                                        else
                                        {
                                            _13114 = vec3(0.0);
                                        }
                                        float _10992 = dot(_12683, _5337);
                                        _13461 = _13011 + (_13114 + ((((_5368 * _12685) * _5180) * ((max(0.0, (_10992 + _5197) / (1.0 + _5197)) - max(0.0, _10992)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13461 = _13011;
                                    }
                                    _13460 = _13461;
                                }
                                else
                                {
                                    uint _5387 = LightIndexList_1._data[_5300] - _1673.ClusterGridData.numPointLights;
                                    vec3 _5414 = SpotLightsBuffer_1._data[_5387].position - i_worldPos;
                                    float _5416 = length(_5414);
                                    vec3 _5421 = _5414 / vec3(max(_5416, 9.9999997473787516355514526367188e-05));
                                    float _11068 = _5416 / SpotLightsBuffer_1._data[_5387].radius;
                                    float _11071 = _11068 * _11068;
                                    float _11076 = clamp(1.0 - (_11071 * _11071), 0.0, 1.0);
                                    float _11093 = clamp((dot(-_5421, SpotLightsBuffer_1._data[_5387].direction) * SpotLightsBuffer_1._data[_5387].spotScale) + SpotLightsBuffer_1._data[_5387].spotOffset, 0.0, 1.0);
                                    float _5437 = ((_11076 * _11076) / max(_5416 * _5416, 9.9999997473787516355514526367188e-05)) * (_11093 * _11093);
                                    vec3 _13462;
                                    if (_5437 > 0.0)
                                    {
                                        float _13055;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5387].flags & 8u) == 0u)
                                            {
                                                _13055 = 1.0;
                                                break;
                                            }
                                            float _13054;
                                            do
                                            {
                                                if (_4803 < 0.5)
                                                {
                                                    _13054 = 1.0;
                                                    break;
                                                }
                                                vec4 _12298 = _1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].posType;
                                                vec4 _12299 = _1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].params;
                                                _12300[0] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[0u]);
                                                _12300[1] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[1u]);
                                                _12300[2] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[2u]);
                                                _12300[3] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[3u]);
                                                _12300[4] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[4u]);
                                                _12300[5] = spvWorkaroundRowMajor(_1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[5u]);
                                                float _11180 = length(i_worldPos - _1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].posType.xyz);
                                                float _11190 = dot(_12683, i_worldPos - _1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].posType.xyz) / max(_11180, 9.9999997473787516355514526367188e-05);
                                                vec3 _11208 = i_worldPos + (_12683 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11180) / _12299.z) * sqrt(clamp(1.0 - (_11190 * _11190), 0.0, 1.0)))));
                                                vec3 _11213 = _11208 - _1291.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].posType.xyz;
                                                vec3 _11124 = _11213;
                                                uint _13043;
                                                if (_12298.w < 0.5)
                                                {
                                                    vec3 _11126 = abs(_11213);
                                                    uint _13044;
                                                    if ((_11126.x >= _11126.y) && (_11126.x >= _11126.z))
                                                    {
                                                        _13044 = (_11124.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13045;
                                                        if (_11126.y >= _11126.z)
                                                        {
                                                            _13045 = (_11124.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13045 = (_11124.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13044 = _13045;
                                                    }
                                                    _13043 = _13044;
                                                }
                                                else
                                                {
                                                    _13043 = 0u;
                                                }
                                                if (_13043 >= uint(_12299.y))
                                                {
                                                    _13054 = 1.0;
                                                    break;
                                                }
                                                vec4 _11127 = vec4(_11208, 1.0) * _12300[_13043];
                                                if (_11127.w <= _12299.x)
                                                {
                                                    _13054 = 1.0;
                                                    break;
                                                }
                                                float _11282 = _11127.x / _11127.w;
                                                float _11287 = _11127.y / _11127.w;
                                                if ((_12298.w >= 0.5) && ((abs(_11282) > 1.0) || (abs(_11287) > 1.0)))
                                                {
                                                    _13054 = 1.0;
                                                    break;
                                                }
                                                int _11307 = int(_12299.z);
                                                int _11319 = clamp(int(roundEven((((clamp(_11282, -1.0, 1.0) * 0.5) + 0.5) * float(_11307)) - 0.5)), 0, _11307 - 1);
                                                int _11331 = clamp(int(roundEven(((0.5 - (clamp(_11287, -1.0, 1.0) * 0.5)) * float(_11307)) - 0.5)), 0, _11307 - 1);
                                                int _11335 = int(_13043) * _11307;
                                                int _11339 = (_11335 + _11307) - 1;
                                                float _11344 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11127.w);
                                                int _11366 = clamp(_11319 + (-1), 0, _11307 - 1);
                                                int _11378 = clamp(clamp(_11331 + (-1), 0, _11307 - 1) + _11335, _11335, _11339);
                                                float _13050;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13050 = texelFetch(PointShadowMap0, ivec3(_11366, _11378, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13050 = texelFetch(PointShadowMap1, ivec3(_11366, _11378, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13050 = texelFetch(PointShadowMap2, ivec3(_11366, _11378, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13050 = texelFetch(PointShadowMap3, ivec3(_11366, _11378, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13554 = clamp(_11319, 0, _11307 - 1);
                                                int _13559 = clamp(clamp(_11331 + (-1), 0, _11307 - 1) + _11335, _11335, _11339);
                                                float _13616;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13616 = texelFetch(PointShadowMap0, ivec3(_13554, _13559, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13616 = texelFetch(PointShadowMap1, ivec3(_13554, _13559, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13616 = texelFetch(PointShadowMap2, ivec3(_13554, _13559, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13616 = texelFetch(PointShadowMap3, ivec3(_13554, _13559, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13635 = clamp(_11319 + 1, 0, _11307 - 1);
                                                int _13640 = clamp(clamp(_11331 + (-1), 0, _11307 - 1) + _11335, _11335, _11339);
                                                float _13697;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13697 = texelFetch(PointShadowMap0, ivec3(_13635, _13640, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13697 = texelFetch(PointShadowMap1, ivec3(_13635, _13640, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13697 = texelFetch(PointShadowMap2, ivec3(_13635, _13640, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13697 = texelFetch(PointShadowMap3, ivec3(_13635, _13640, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13722 = clamp(_11319 + (-1), 0, _11307 - 1);
                                                int _13727 = clamp(clamp(_11331, 0, _11307 - 1) + _11335, _11335, _11339);
                                                float _13784;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13784 = texelFetch(PointShadowMap0, ivec3(_13722, _13727, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13784 = texelFetch(PointShadowMap1, ivec3(_13722, _13727, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13784 = texelFetch(PointShadowMap2, ivec3(_13722, _13727, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13784 = texelFetch(PointShadowMap3, ivec3(_13722, _13727, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13801 = clamp(_11319, 0, _11307 - 1);
                                                int _13806 = clamp(clamp(_11331, 0, _11307 - 1) + _11335, _11335, _11339);
                                                float _13863;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13863 = texelFetch(PointShadowMap0, ivec3(_13801, _13806, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13863 = texelFetch(PointShadowMap1, ivec3(_13801, _13806, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13863 = texelFetch(PointShadowMap2, ivec3(_13801, _13806, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13863 = texelFetch(PointShadowMap3, ivec3(_13801, _13806, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13880 = clamp(_11319 + 1, 0, _11307 - 1);
                                                int _13885 = clamp(clamp(_11331, 0, _11307 - 1) + _11335, _11335, _11339);
                                                float _13942;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13942 = texelFetch(PointShadowMap0, ivec3(_13880, _13885, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13942 = texelFetch(PointShadowMap1, ivec3(_13880, _13885, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13942 = texelFetch(PointShadowMap2, ivec3(_13880, _13885, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13942 = texelFetch(PointShadowMap3, ivec3(_13880, _13885, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13970 = clamp(_11319 + (-1), 0, _11307 - 1);
                                                int _13975 = clamp(clamp(_11331 + 1, 0, _11307 - 1) + _11335, _11335, _11339);
                                                float _14032;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _14032 = texelFetch(PointShadowMap0, ivec3(_13970, _13975, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _14032 = texelFetch(PointShadowMap1, ivec3(_13970, _13975, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _14032 = texelFetch(PointShadowMap2, ivec3(_13970, _13975, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14032 = texelFetch(PointShadowMap3, ivec3(_13970, _13975, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14049 = clamp(_11319, 0, _11307 - 1);
                                                int _14054 = clamp(clamp(_11331 + 1, 0, _11307 - 1) + _11335, _11335, _11339);
                                                float _14111;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _14111 = texelFetch(PointShadowMap0, ivec3(_14049, _14054, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _14111 = texelFetch(PointShadowMap1, ivec3(_14049, _14054, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _14111 = texelFetch(PointShadowMap2, ivec3(_14049, _14054, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14111 = texelFetch(PointShadowMap3, ivec3(_14049, _14054, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14128 = clamp(_11319 + 1, 0, _11307 - 1);
                                                int _14133 = clamp(clamp(_11331 + 1, 0, _11307 - 1) + _11335, _11335, _11339);
                                                float _14190;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _14190 = texelFetch(PointShadowMap0, ivec3(_14128, _14133, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _14190 = texelFetch(PointShadowMap1, ivec3(_14128, _14133, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _14190 = texelFetch(PointShadowMap2, ivec3(_14128, _14133, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14190 = texelFetch(PointShadowMap3, ivec3(_14128, _14133, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13054 = ((((((((float(_13050 >= (_11127.w - _11344)) + ((_13616 >= (_11127.w - _11344)) ? 2.0 : 0.0)) + float(_13697 >= (_11127.w - _11344))) + ((_13784 >= (_11127.w - _11344)) ? 2.0 : 0.0)) + ((_13863 >= (_11127.w - _11344)) ? 4.0 : 0.0)) + ((_13942 >= (_11127.w - _11344)) ? 2.0 : 0.0)) + float(_14032 >= (_11127.w - _11344))) + ((_14111 >= (_11127.w - _11344)) ? 2.0 : 0.0)) + float(_14190 >= (_11127.w - _11344))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13055 = _13054;
                                            break;
                                        } while(false);
                                        vec3 _5464 = ((SpotLightsBuffer_1._data[_5387].color * SpotLightsBuffer_1._data[_5387].intensity) * _5437) * (((_5183 > 0.001000000047497451305389404296875) && (_4803 > 0.5)) ? _13055 : 1.0);
                                        vec3 _13075;
                                        if (_5183 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11546 = _5421 + (_12683 * _5189);
                                            float _11549 = dot(_11546, _11546);
                                            vec3 _11555 = _11546 * inversesqrt(_11549);
                                            bvec3 _11557 = bvec3(_11549 > 9.9999999392252902907785028219223e-09);
                                            _13075 = ((((_5464 * _12685) * _5180) * pow(clamp(dot(_4910, -vec3(_11557.x ? _11555.x : _5421.x, _11557.y ? _11555.y : _5421.y, _11557.z ? _11555.z : _5421.z)), 0.0, 1.0), max(_5192, 0.5))) * max(_5183, 0.0)) * exp(-max(_5186, 0.0));
                                        }
                                        else
                                        {
                                            _13075 = vec3(0.0);
                                        }
                                        float _11513 = dot(_12683, _5421);
                                        _13462 = _13011 + (_13075 + ((((_5464 * _12685) * _5180) * ((max(0.0, (_11513 + _5197) / (1.0 + _5197)) - max(0.0, _11513)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13462 = _13011;
                                    }
                                    _13460 = _13462;
                                }
                            }
                            _13150 = _5106 + (_13011 * _5200);
                        }
                        else
                        {
                            _13150 = _5106;
                        }
                        _13149 = _13150;
                    }
                    else
                    {
                        _13149 = _5106;
                    }
                    _13148 = _13149;
                }
                _13147 = _13148;
            }
            else
            {
                vec3 _13151;
                if (((i_sssH.w > 0.5) || ((_4732 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5509 = -_1620.SunLight.direction;
                    bvec3 _5510 = bvec3(_1610.Globals.hasSun != 0u);
                    vec3 _5519 = _1620.SunLight.color * _1620.SunLight.intensity;
                    bvec3 _5520 = bvec3(_1610.Globals.hasSun != 0u);
                    vec3 _12881;
                    do
                    {
                        float _11601 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11601 <= 0.001000000047497451305389404296875)
                        {
                            _12881 = _5106;
                            break;
                        }
                        float _11615 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11634 = clamp(min(clamp((dot(_12683, vec3(_5510.x ? _5509.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5510.y ? _5509.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5510.z ? _5509.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11615) / (1.0 + _11615), 0.0, 1.0), clamp(dot(_5106, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12685 * vec3(_5520.x ? _5519.x : vec3(1.0).x, _5520.y ? _5519.y : vec3(1.0).y, _5520.z ? _5519.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11615 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11642 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11634 * 2.0));
                        vec3 _11649 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11634 - 0.5) * 2.0));
                        bvec3 _11650 = bvec3(_11634 < 0.5);
                        vec3 _11651 = vec3(_11650.x ? _11642.x : _11649.x, _11650.y ? _11642.y : _11649.y, _11650.z ? _11642.z : _11649.z);
                        _12881 = mix(_5106, _5106 * (_11651 / vec3(max(dot(_11651, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11601));
                        break;
                    } while(false);
                    _13151 = _12881;
                }
                else
                {
                    _13151 = _5106;
                }
                _13147 = _13151;
            }
            _13146 = _13147;
        }
        else
        {
            _13146 = _5106;
        }
        vec3 _5548 = _13146 + i_emissive;
        vec3 _13269;
        if (_4739 == 1)
        {
            _13269 = _12685 + i_emissive;
        }
        else
        {
            vec3 _13270;
            if (_4739 == 2)
            {
                vec3 _5565 = -_1620.SunLight.direction;
                bvec3 _5566 = bvec3(_1610.Globals.hasSun != 0u);
                vec3 _5567 = vec3(_5566.x ? _5565.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5566.y ? _5565.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5566.z ? _5565.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5575 = _1620.SunLight.color * _1620.SunLight.intensity;
                bvec3 _5576 = bvec3(_1610.Globals.hasSun != 0u);
                float _11686 = clamp(dot(_12683, normalize(_4910 + _5567)), 0.0, 1.0);
                float _11704 = ((_11686 * _11686) * (-0.999997437000274658203125)) + 1.0;
                _13270 = _5548 + ((vec3(_5576.x ? _5575.x : vec3(1.0).x, _5576.y ? _5575.y : vec3(1.0).y, _5576.z ? _5575.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11704) * _11704, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12683, _4910), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12683, _5567), 0.0, 1.0));
            }
            else
            {
                vec3 _13271;
                if (_4739 == 3)
                {
                    vec3 _11725 = reflect(-_4910, _12683);
                    vec3 _11756 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11725.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11765 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11725.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11766 = bvec3(_11725.y >= 0.0);
                    vec3 _11774 = mix(vec3(0.07999999821186065673828125), _12685, vec3(0.85000002384185791015625));
                    _13271 = (_5548 * 0.3499999940395355224609375) + ((vec3(_11766.x ? _11756.x : _11765.x, _11766.y ? _11756.y : _11765.y, _11766.z ? _11756.z : _11765.z) * (_11774 + ((vec3(1.0) - _11774) * pow(clamp(1.0 - clamp(dot(_12683, _4910), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4939 * 0.75)));
                }
                else
                {
                    vec3 _13272;
                    if (_4739 == 4)
                    {
                        _13272 = (_12685 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12683, _4910), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13273;
                        if (_4739 == 5)
                        {
                            vec3 _5620 = -_1620.SunLight.direction;
                            bvec3 _5621 = bvec3(_1610.Globals.hasSun != 0u);
                            vec3 _5622 = vec3(_5621.x ? _5620.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5621.y ? _5620.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5621.z ? _5620.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5630 = _1620.SunLight.color * _1620.SunLight.intensity;
                            bvec3 _5631 = bvec3(_1610.Globals.hasSun != 0u);
                            vec3 _5632 = vec3(_5631.x ? _5630.x : vec3(1.0).x, _5631.y ? _5630.y : vec3(1.0).y, _5631.z ? _5630.z : vec3(1.0).z);
                            float _11828 = dot(_12683, _5622);
                            _13273 = ((((_12685 * _5632) * ((_11828 > 0.550000011920928955078125) ? 1.0 : ((_11828 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5632 * ((step(0.959999978542327880859375, clamp(dot(_12683, normalize(_4910 + _5622)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12683, _4910), 0.0, 1.0)) * 0.25)))) * _4959) + i_emissive;
                        }
                        else
                        {
                            vec3 _13274;
                            if (_4739 == 6)
                            {
                                vec3 _11877 = _12685 * 2.2000000476837158203125;
                                bvec3 _11878 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13274 = vec3(_11878.x ? i_emissive.x : _11877.x, _11878.y ? i_emissive.y : _11877.y, _11878.z ? i_emissive.z : _11877.z);
                            }
                            else
                            {
                                _13274 = _5548;
                            }
                            _13273 = _13274;
                        }
                        _13272 = _13273;
                    }
                    _13271 = _13272;
                }
                _13270 = _13271;
            }
            _13269 = _13270;
        }
        float _13286;
        if ((_4732 & 8388608u) != 0u)
        {
            _13286 = i_baseColor.w * _12677;
        }
        else
        {
            _13286 = i_baseColor.w;
        }
        vec3 _13284;
        if (_4744 > 0.0040000001899898052215576171875)
        {
            vec3 _5675 = -_1620.SunLight.direction;
            bvec3 _5676 = bvec3(_1610.Globals.hasSun != 0u);
            vec3 _5677 = vec3(_5676.x ? _5675.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5676.y ? _5675.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5676.z ? _5675.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5685 = _1620.SunLight.color * _1620.SunLight.intensity;
            bvec3 _5686 = bvec3(_1610.Globals.hasSun != 0u);
            float _11899 = clamp(dot(_12683, normalize(_4910 + _5677)), 0.0, 1.0);
            float _11917 = ((_11899 * _11899) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11938 = reflect(-_4910, _12683);
            vec3 _11969 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11938.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11978 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11938.y * (-2.5), 0.0, 1.0)));
            bvec3 _11979 = bvec3(_11938.y >= 0.0);
            _13284 = _13269 + ((((vec3(_5686.x ? _5685.x : vec3(1.0).x, _5686.y ? _5685.y : vec3(1.0).y, _5686.z ? _5685.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11917) * _11917, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12683, _4910), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12683, _5677), 0.0, 1.0)) + ((((vec3(_11979.x ? _11969.x : _11978.x, _11979.y ? _11969.y : _11978.y, _11979.z ? _11969.z : _11978.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12683, _4910), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4964, 5.0)))) * 0.550000011920928955078125)) * _4744);
        }
        else
        {
            _13284 = _13269;
        }
        vec3 _13287;
        float _13297;
        if (_4749 > 0.0040000001899898052215576171875)
        {
            float _5721 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4964, 5.0));
            vec3 _12009 = reflect(-_4910, _12683);
            vec3 _12040 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12009.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12049 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12009.y * (-2.5), 0.0, 1.0)));
            bvec3 _12050 = bvec3(_12009.y >= 0.0);
            vec3 _12058 = mix(vec3(0.07999999821186065673828125), mix(_12685, vec3(1.0), vec3(_5721)), vec3(0.85000002384185791015625));
            _13297 = mix(_13286, clamp((_5721 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4749);
            _13287 = mix(_13284, (((vec3(_12050.x ? _12040.x : _12049.x, _12050.y ? _12040.y : _12049.y, _12050.z ? _12040.z : _12049.z) * (_12058 + ((vec3(1.0) - _12058) * pow(clamp(1.0 - clamp(dot(_12683, _4910), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4939 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13284 * 0.3499999940395355224609375), vec3(_4749));
        }
        else
        {
            _13297 = _13286;
            _13287 = _13284;
        }
        vec3 _13289;
        if (i_fogParams.z > 0.0)
        {
            _13289 = mix(_13287, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13289 = _13287;
        }
        vec3 _13291;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13290;
            if (_1610.Globals.hasSun != 0u)
            {
                _13290 = mix(i_aerialColor.xyz, _1620.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4910, -_1620.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13290 = i_aerialColor.xyz;
            }
            _13291 = mix(_13289, _13290, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13291 = _13289;
        }
        if (_4739 == 1)
        {
            vec3 _12087 = clamp(_13291, vec3(0.0), vec3(1.0));
            _13300 = vec4(mix(pow((_12087 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12087 * vec3(0.077399380505084991455078125), step(_12087, vec3(0.040449999272823333740234375))), _13297);
            break;
        }
        uint _5867 = (_1610.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13293;
        do
        {
            if (_5867 == 1u)
            {
                vec3 _12132 = max(_13291, vec3(0.0));
                vec3 _12150 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12132), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12132), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12132)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12177 = _12150 * _12150;
                vec3 _12180 = _12177 * _12177;
                vec3 _12205 = (((((((_12180 * 15.5) * _12177) - ((_12180 * 40.1399993896484375) * _12150)) + (_12180 * 31.95999908447265625)) - ((_12177 * 6.868000030517578125) * _12150)) + (_12177 * 0.4298000037670135498046875)) + (_12150 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12163 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12205), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12205), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12205)), vec3(0.0), vec3(1.0));
                _13293 = mix(vec3(0.0), pow(max(_12163, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12163));
                break;
            }
            if (_5867 == 2u)
            {
                vec3 _13292;
                do
                {
                    vec3 _12218 = max(_13291, vec3(0.0));
                    vec3 _12208 = _12218;
                    float _12226 = min(_12208.x, min(_12208.y, _12208.z));
                    _12208 = _12218 - vec3((_12226 < 0.07999999821186065673828125) ? (_12226 - ((6.25 * _12226) * _12226)) : 0.039999999105930328369140625);
                    float _12241 = _12208.x;
                    float _12243 = _12208.y;
                    float _12245 = _12208.z;
                    float _12247 = max(_12241, max(_12243, _12245));
                    if (_12247 < 0.7599999904632568359375)
                    {
                        _13292 = _12208;
                        break;
                    }
                    float _12257 = 1.0 - (0.057599999010562896728515625 / (_12247 + (-0.519999980926513671875)));
                    vec3 _12261 = _12208;
                    vec3 _12262 = _12261 * (_12257 / _12247);
                    _12208 = _12262;
                    _13292 = mix(_12262, vec3(_12257), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12247 - _12257)) + 1.0))));
                    break;
                } while(false);
                _13293 = _13292;
                break;
            }
            _13293 = clamp((_13291 * ((_13291 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13291 * ((_13291 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13300 = vec4(_13293, _13297);
        break;
    } while(false);
    _entryPointOutput = _13300;
}

