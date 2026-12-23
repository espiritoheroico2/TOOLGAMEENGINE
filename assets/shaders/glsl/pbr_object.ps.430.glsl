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
} _771;

layout(binding = 7, std140) uniform PointShadowCB
{
    uint pointShadowCount;
    uint _pointShadowPad0;
    uint _pointShadowPad1;
    uint _pointShadowPad2;
    layout(row_major) PointShadowLight PointShadows[4];
} _1282;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1601;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1611;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1664;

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
} _1881;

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
    vec4 _13218;
    do
    {
        vec2 _4695 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4698 = dFdx(i_worldPos);
        vec3 _4701 = dFdy(i_worldPos);
        vec2 _4703 = dFdx(_4695);
        vec2 _4438 = _4703;
        vec2 _4705 = dFdy(_4695);
        vec2 _4439 = _4705;
        uint _4712 = uint(max(i_texInfo.z, 0.0));
        int _4719 = int((_4712 >> 1u) & 15u);
        float _4724 = float((_4712 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4729 = float((_4712 >> 12u) & 127u) * 0.0078740157186985015869140625;
        float _12604;
        vec3 _12607;
        if ((_4712 & 1u) != 0u)
        {
            vec4 _4751 = textureGrad(AlbedoMap, _4695, _4703, _4705);
            vec4 _4451 = _4751;
            _12607 = i_baseColor.xyz * _4751.xyz;
            _12604 = _4451.w;
        }
        else
        {
            _12607 = i_baseColor.xyz;
            _12604 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12604) < i_normalInfo.y))
        {
            discard;
        }
        uint _4781 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4784 = float(_4781 & 1u);
        uint _4787 = (_4781 >> 1u) & 63u;
        vec3 _4790 = normalize(i_normal);
        vec3 _12605;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _4801 = textureGrad(NormalMap, _4695, _4703, _4705);
            vec4 _4458 = _4801;
            vec2 _4806 = (_4801.xy * 2.0) - vec2(1.0);
            vec2 _4459 = _4806;
            vec3 _4461 = vec3(_4459.x, -_4459.y, (_4458.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4806, _4806))) : ((_4458.z * 2.0) - 1.0));
            vec3 _4830 = cross(_4701, _4790);
            vec3 _4833 = cross(_4790, _4698);
            vec3 _4842 = (_4830 * _4438.x) + (_4833 * _4439.x);
            vec3 _4851 = (_4830 * _4438.y) + (_4833 * _4439.y);
            float _4860 = inversesqrt(max(max(dot(_4842, _4842), dot(_4851, _4851)), 9.9999999600419720025001879548654e-13));
            _12605 = normalize(mix(_4790, normalize(((_4842 * (_4461.x * _4860)) + (_4851 * (_4461.y * _4860))) + (_4790 * _4461.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12605 = _4790;
        }
        vec3 _4892 = normalize(i_toCam);
        vec3 _4899 = dFdx(_12605);
        vec3 _4901 = dFdy(_12605);
        float _4921 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4899, _4899) + dot(_4901, _4901))), 0.0, 1.0)), 0.04500000178813934326171875);
        vec4 _4940 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        float _4941 = _4940.x;
        float _4946 = max(dot(_12605, _4892), 9.9999997473787516355514526367188e-05);
        vec3 _4950 = mix(vec3(0.039999999105930328369140625), _12607, vec3(i_material.x));
        vec2 _5877 = (clamp(vec2(clamp(_4946, 0.0, 1.0), clamp(_4921, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _5879 = ivec2(_5877);
        ivec2 _5863 = _5879;
        ivec2 _5883 = min((_5879 + ivec2(1)), ivec2(31));
        ivec2 _5864 = _5883;
        vec2 _5865 = _5877 - vec2(_5879);
        vec2 _4475 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_5879, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5864.x, _5863.y, 0).xy, 0).xy), vec2(_5865.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_5863.x, _5864.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5883, 0).xy, 0).xy), vec2(_5865.x)), vec2(_5865.y));
        vec3 _4962 = (_4950 * _4475.x) + vec3(_4475.y);
        float _4970 = 1.0 - clamp(_4475.x + _4475.y, 0.0, 1.0);
        vec3 _4977 = _4950 + ((vec3(1.0) - _4950) * vec3(0.0476190485060214996337890625));
        vec3 _4992 = _4962 + (((_4962 * _4977) * _4970) / max(vec3(1.0) - (_4977 * _4970), vec3(9.9999997473787516355514526367188e-05)));
        float _5970 = _4921 * _4921;
        float _5973 = clamp(1.0 - _5970, 0.0, 1.0);
        vec4 _5034 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4487 = _5034;
        vec3 _4489 = _12605;
        vec3 _6064 = (((((((_1881.Ibl.sh[0].xyz + (_1881.Ibl.sh[1].xyz * _4489.y)) + (_1881.Ibl.sh[2].xyz * _4489.z)) + (_1881.Ibl.sh[3].xyz * _4489.x)) + (_1881.Ibl.sh[4].xyz * (_4489.x * _4489.y))) + (_1881.Ibl.sh[5].xyz * (_4489.y * _4489.z))) + (_1881.Ibl.sh[6].xyz * (((3.0 * _4489.z) * _4489.z) - 1.0))) + (_1881.Ibl.sh[7].xyz * (_4489.x * _4489.z))) + (_1881.Ibl.sh[8].xyz * ((_4489.x * _4489.x) - (_4489.y * _4489.y)));
        vec3 _4491 = normalize(mix(_12605, (_12605 * (2.0 * dot(_12605, _4892))) - _4892, vec3(_5973 * (sqrt(_5973) + _5970))));
        vec3 _6151 = (((((((_1881.Ibl.sh[0].xyz + (_1881.Ibl.sh[1].xyz * _4491.y)) + (_1881.Ibl.sh[2].xyz * _4491.z)) + (_1881.Ibl.sh[3].xyz * _4491.x)) + (_1881.Ibl.sh[4].xyz * (_4491.x * _4491.y))) + (_1881.Ibl.sh[5].xyz * (_4491.y * _4491.z))) + (_1881.Ibl.sh[6].xyz * (((3.0 * _4491.z) * _4491.z) - 1.0))) + (_1881.Ibl.sh[7].xyz * (_4491.x * _4491.z))) + (_1881.Ibl.sh[8].xyz * ((_4491.x * _4491.x) - (_4491.y * _4491.y)));
        vec3 _12716;
        if (_1601.Globals.hasSun != 0u)
        {
            vec3 _12608;
            do
            {
                float _6443 = clamp(dot(_12605, -_1611.SunLight.direction), 0.0, 1.0);
                if (_6443 <= 0.0)
                {
                    _12608 = vec3(0.0);
                    break;
                }
                vec3 _6452 = normalize(_4892 - _1611.SunLight.direction);
                float _6458 = max(dot(_12605, _4892), 9.9999997473787516355514526367188e-05);
                float _6463 = clamp(dot(_12605, _6452), 0.0, 1.0);
                vec3 _6474 = mix(vec3(0.039999999105930328369140625), _12607, vec3(i_material.x));
                float _6518 = clamp(1.0 - clamp(dot(_4892, _6452), 0.0, 1.0), 0.0, 1.0);
                float _6521 = _6518 * _6518;
                vec3 _6532 = _6474 + ((vec3(1.0) - _6474) * ((_6521 * _6521) * _6518));
                float _6540 = max(_4921, 0.04500000178813934326171875);
                float _6543 = _6540 * _6540;
                float _6546 = _6543 * _6543;
                float _6554 = max(((_6463 * _6463) * (_6546 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6568 = max(_4921, 0.04500000178813934326171875);
                float _6575 = ((_6568 * _6568) * _6568) * _6568;
                _12608 = ((((((vec3(1.0) - _6532) * (1.0 - i_material.x)) * _12607) * vec3(0.3183098733425140380859375)) + (_6532 * ((_6546 / ((3.1415927410125732421875 * _6554) * _6554)) * (0.5 / max((_6443 * sqrt(((_6458 * _6458) * (1.0 - _6575)) + _6575)) + (_6458 * sqrt(((_6443 * _6443) * (1.0 - _6575)) + _6575)), 9.9999997473787516355514526367188e-06))))) * (_1611.SunLight.color * _1611.SunLight.intensity)) * _6443;
                break;
            } while(false);
            vec3 _12687;
            if ((_4784 > 0.5) && any(greaterThan(_12608, vec3(0.0))))
            {
                float _12662;
                do
                {
                    if (i_sunFromRt > 0.5)
                    {
                        _12662 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12661;
                    do
                    {
                        uint _12609;
                        _12609 = 0u;
                        uint _6666;
                        for (; (_12609 < _771.Csm.cascadeCount) && (i_viewDepth > _771.Csm.cascades[_12609].splitFar); _12609 = _6666)
                        {
                            _6666 = _12609 + uint(1);
                        }
                        if (_12609 >= _771.Csm.cascadeCount)
                        {
                            _12661 = 1.0;
                            break;
                        }
                        float _12629;
                        do
                        {
                            vec4 _6800 = vec4(i_worldPos + (_12605 * (_771.Csm.normalBias * _771.Csm.cascades[_12609].texelWorldSize)), 1.0) * _771.Csm.cascades[_12609].viewProj;
                            vec3 _6741 = _6800.xyz;
                            if (any(greaterThan(abs(_6800.xy), vec2(1.0))) || (_6741.z > 1.0))
                            {
                                _12629 = 1.0;
                                break;
                            }
                            float _6820 = _6741.z - (_771.Csm.depthBias / _771.Csm.cascades[_12609].depthRange);
                            vec2 _6833 = vec2((_6741.x * 0.5) + 0.5, 0.5 - (_6741.y * 0.5)) * _771.Csm.shadowMapSize;
                            int _6836 = int(_771.Csm.shadowMapSize) - 1;
                            vec2 _6839 = _6833 - vec2(0.5);
                            float _12620;
                            if (_771.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6847 = floor(_6833);
                                vec2 _6749 = _6839 - _6847;
                                float _6750[3] = float[]((0.5 * (0.5 - _6749.x)) * (0.5 - _6749.x), 0.75 - (_6749.x * _6749.x), (0.5 * (0.5 + _6749.x)) * (0.5 + _6749.x));
                                float _6751[3] = float[]((0.5 * (0.5 - _6749.y)) * (0.5 - _6749.y), 0.75 - (_6749.y * _6749.y), (0.5 * (0.5 + _6749.y)) * (0.5 + _6749.y));
                                ivec2 _6917 = clamp(ivec2(_6847) + ivec2(-1), ivec2(0), ivec2(_6836));
                                float _12625;
                                do
                                {
                                    if (_12609 == 0u)
                                    {
                                        _12625 = texelFetch(CsmMap0, ivec3(_6917, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 1u)
                                    {
                                        _12625 = texelFetch(CsmMap1, ivec3(_6917, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 2u)
                                    {
                                        _12625 = texelFetch(CsmMap2, ivec3(_6917, 0).xy, 0).x;
                                        break;
                                    }
                                    _12625 = texelFetch(CsmMap3, ivec3(_6917, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18853 = clamp(ivec2(_6847) + ivec2(0, -1), ivec2(0), ivec2(_6836));
                                float _18914;
                                do
                                {
                                    if (_12609 == 0u)
                                    {
                                        _18914 = texelFetch(CsmMap0, ivec3(_18853, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 1u)
                                    {
                                        _18914 = texelFetch(CsmMap1, ivec3(_18853, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 2u)
                                    {
                                        _18914 = texelFetch(CsmMap2, ivec3(_18853, 0).xy, 0).x;
                                        break;
                                    }
                                    _18914 = texelFetch(CsmMap3, ivec3(_18853, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18933 = clamp(ivec2(_6847) + ivec2(1, -1), ivec2(0), ivec2(_6836));
                                float _18994;
                                do
                                {
                                    if (_12609 == 0u)
                                    {
                                        _18994 = texelFetch(CsmMap0, ivec3(_18933, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 1u)
                                    {
                                        _18994 = texelFetch(CsmMap1, ivec3(_18933, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 2u)
                                    {
                                        _18994 = texelFetch(CsmMap2, ivec3(_18933, 0).xy, 0).x;
                                        break;
                                    }
                                    _18994 = texelFetch(CsmMap3, ivec3(_18933, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19017 = clamp(ivec2(_6847) + ivec2(-1, 0), ivec2(0), ivec2(_6836));
                                float _19078;
                                do
                                {
                                    if (_12609 == 0u)
                                    {
                                        _19078 = texelFetch(CsmMap0, ivec3(_19017, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 1u)
                                    {
                                        _19078 = texelFetch(CsmMap1, ivec3(_19017, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 2u)
                                    {
                                        _19078 = texelFetch(CsmMap2, ivec3(_19017, 0).xy, 0).x;
                                        break;
                                    }
                                    _19078 = texelFetch(CsmMap3, ivec3(_19017, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19095 = clamp(ivec2(_6847), ivec2(0), ivec2(_6836));
                                float _19156;
                                do
                                {
                                    if (_12609 == 0u)
                                    {
                                        _19156 = texelFetch(CsmMap0, ivec3(_19095, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 1u)
                                    {
                                        _19156 = texelFetch(CsmMap1, ivec3(_19095, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 2u)
                                    {
                                        _19156 = texelFetch(CsmMap2, ivec3(_19095, 0).xy, 0).x;
                                        break;
                                    }
                                    _19156 = texelFetch(CsmMap3, ivec3(_19095, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19173 = clamp(ivec2(_6847) + ivec2(1, 0), ivec2(0), ivec2(_6836));
                                float _19234;
                                do
                                {
                                    if (_12609 == 0u)
                                    {
                                        _19234 = texelFetch(CsmMap0, ivec3(_19173, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 1u)
                                    {
                                        _19234 = texelFetch(CsmMap1, ivec3(_19173, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 2u)
                                    {
                                        _19234 = texelFetch(CsmMap2, ivec3(_19173, 0).xy, 0).x;
                                        break;
                                    }
                                    _19234 = texelFetch(CsmMap3, ivec3(_19173, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19260 = clamp(ivec2(_6847) + ivec2(-1, 1), ivec2(0), ivec2(_6836));
                                float _19321;
                                do
                                {
                                    if (_12609 == 0u)
                                    {
                                        _19321 = texelFetch(CsmMap0, ivec3(_19260, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 1u)
                                    {
                                        _19321 = texelFetch(CsmMap1, ivec3(_19260, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 2u)
                                    {
                                        _19321 = texelFetch(CsmMap2, ivec3(_19260, 0).xy, 0).x;
                                        break;
                                    }
                                    _19321 = texelFetch(CsmMap3, ivec3(_19260, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19338 = clamp(ivec2(_6847) + ivec2(0, 1), ivec2(0), ivec2(_6836));
                                float _19399;
                                do
                                {
                                    if (_12609 == 0u)
                                    {
                                        _19399 = texelFetch(CsmMap0, ivec3(_19338, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 1u)
                                    {
                                        _19399 = texelFetch(CsmMap1, ivec3(_19338, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 2u)
                                    {
                                        _19399 = texelFetch(CsmMap2, ivec3(_19338, 0).xy, 0).x;
                                        break;
                                    }
                                    _19399 = texelFetch(CsmMap3, ivec3(_19338, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19416 = clamp(ivec2(_6847) + ivec2(1), ivec2(0), ivec2(_6836));
                                float _19477;
                                do
                                {
                                    if (_12609 == 0u)
                                    {
                                        _19477 = texelFetch(CsmMap0, ivec3(_19416, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 1u)
                                    {
                                        _19477 = texelFetch(CsmMap1, ivec3(_19416, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12609 == 2u)
                                    {
                                        _19477 = texelFetch(CsmMap2, ivec3(_19416, 0).xy, 0).x;
                                        break;
                                    }
                                    _19477 = texelFetch(CsmMap3, ivec3(_19416, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19481 = (((((((((_6750[0] * _6751[0]) * float(_6820 <= _12625)) + ((_6750[1] * _6751[0]) * float(_6820 <= _18914))) + ((_6750[2] * _6751[0]) * float(_6820 <= _18994))) + ((_6750[0] * _6751[1]) * float(_6820 <= _19078))) + ((_6750[1] * _6751[1]) * float(_6820 <= _19156))) + ((_6750[2] * _6751[1]) * float(_6820 <= _19234))) + ((_6750[0] * _6751[2]) * float(_6820 <= _19321))) + ((_6750[1] * _6751[2]) * float(_6820 <= _19399))) + ((_6750[2] * _6751[2]) * float(_6820 <= _19477));
                                _12620 = _19481;
                            }
                            else
                            {
                                float _12622;
                                if (_771.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _6948 = floor(_6839);
                                    vec2 _6758 = _6839 - _6948;
                                    ivec2 _6970 = clamp(ivec2(_6948), ivec2(0), ivec2(_6836));
                                    float _12614;
                                    do
                                    {
                                        if (_12609 == 0u)
                                        {
                                            _12614 = texelFetch(CsmMap0, ivec3(_6970, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 1u)
                                        {
                                            _12614 = texelFetch(CsmMap1, ivec3(_6970, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 2u)
                                        {
                                            _12614 = texelFetch(CsmMap2, ivec3(_6970, 0).xy, 0).x;
                                            break;
                                        }
                                        _12614 = texelFetch(CsmMap3, ivec3(_6970, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19497 = clamp(ivec2(_6948) + ivec2(1, 0), ivec2(0), ivec2(_6836));
                                    float _19568;
                                    do
                                    {
                                        if (_12609 == 0u)
                                        {
                                            _19568 = texelFetch(CsmMap0, ivec3(_19497, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 1u)
                                        {
                                            _19568 = texelFetch(CsmMap1, ivec3(_19497, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 2u)
                                        {
                                            _19568 = texelFetch(CsmMap2, ivec3(_19497, 0).xy, 0).x;
                                            break;
                                        }
                                        _19568 = texelFetch(CsmMap3, ivec3(_19497, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19589 = clamp(ivec2(_6948) + ivec2(0, 1), ivec2(0), ivec2(_6836));
                                    float _19660;
                                    do
                                    {
                                        if (_12609 == 0u)
                                        {
                                            _19660 = texelFetch(CsmMap0, ivec3(_19589, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 1u)
                                        {
                                            _19660 = texelFetch(CsmMap1, ivec3(_19589, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 2u)
                                        {
                                            _19660 = texelFetch(CsmMap2, ivec3(_19589, 0).xy, 0).x;
                                            break;
                                        }
                                        _19660 = texelFetch(CsmMap3, ivec3(_19589, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19675 = clamp(ivec2(_6948) + ivec2(1), ivec2(0), ivec2(_6836));
                                    float _19746;
                                    do
                                    {
                                        if (_12609 == 0u)
                                        {
                                            _19746 = texelFetch(CsmMap0, ivec3(_19675, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 1u)
                                        {
                                            _19746 = texelFetch(CsmMap1, ivec3(_19675, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 2u)
                                        {
                                            _19746 = texelFetch(CsmMap2, ivec3(_19675, 0).xy, 0).x;
                                            break;
                                        }
                                        _19746 = texelFetch(CsmMap3, ivec3(_19675, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12622 = (((((1.0 - _6758.x) * (1.0 - _6758.y)) * float(_6820 <= _12614)) + ((_6758.x * (1.0 - _6758.y)) * float(_6820 <= _19568))) + (((1.0 - _6758.x) * _6758.y) * float(_6820 <= _19660))) + ((_6758.x * _6758.y) * float(_6820 <= _19746));
                                }
                                else
                                {
                                    ivec2 _7012 = clamp(ivec2(floor(_6833)), ivec2(0), ivec2(_6836));
                                    float _12610;
                                    do
                                    {
                                        if (_12609 == 0u)
                                        {
                                            _12610 = texelFetch(CsmMap0, ivec3(_7012, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 1u)
                                        {
                                            _12610 = texelFetch(CsmMap1, ivec3(_7012, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12609 == 2u)
                                        {
                                            _12610 = texelFetch(CsmMap2, ivec3(_7012, 0).xy, 0).x;
                                            break;
                                        }
                                        _12610 = texelFetch(CsmMap3, ivec3(_7012, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12622 = float(_6820 <= _12610);
                                }
                                _12620 = _12622;
                            }
                            _12629 = _12620;
                            break;
                        } while(false);
                        float _6699 = _771.Csm.blendFraction * (_771.Csm.cascades[_12609].splitFar - _771.Csm.cascades[_12609].splitNear);
                        float _12660;
                        if ((((_12609 + 1u) < _771.Csm.cascadeCount) && (_6699 > 0.0)) && (i_viewDepth > (_771.Csm.cascades[_12609].splitFar - _6699)))
                        {
                            uint _6727 = _12609 + 1u;
                            float _12659;
                            do
                            {
                                vec4 _7300 = vec4(i_worldPos + (_12605 * (_771.Csm.normalBias * _771.Csm.cascades[_6727].texelWorldSize)), 1.0) * _771.Csm.cascades[_6727].viewProj;
                                vec3 _7241 = _7300.xyz;
                                if (any(greaterThan(abs(_7300.xy), vec2(1.0))) || (_7241.z > 1.0))
                                {
                                    _12659 = 1.0;
                                    break;
                                }
                                float _7320 = _7241.z - (_771.Csm.depthBias / _771.Csm.cascades[_6727].depthRange);
                                vec2 _7333 = vec2((_7241.x * 0.5) + 0.5, 0.5 - (_7241.y * 0.5)) * _771.Csm.shadowMapSize;
                                int _7336 = int(_771.Csm.shadowMapSize) - 1;
                                vec2 _7339 = _7333 - vec2(0.5);
                                float _12650;
                                if (_771.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7347 = floor(_7333);
                                    vec2 _7249 = _7339 - _7347;
                                    float _7250[3] = float[]((0.5 * (0.5 - _7249.x)) * (0.5 - _7249.x), 0.75 - (_7249.x * _7249.x), (0.5 * (0.5 + _7249.x)) * (0.5 + _7249.x));
                                    float _7251[3] = float[]((0.5 * (0.5 - _7249.y)) * (0.5 - _7249.y), 0.75 - (_7249.y * _7249.y), (0.5 * (0.5 + _7249.y)) * (0.5 + _7249.y));
                                    ivec2 _7417 = clamp(ivec2(_7347) + ivec2(-1), ivec2(0), ivec2(_7336));
                                    float _12655;
                                    do
                                    {
                                        if (_6727 == 0u)
                                        {
                                            _12655 = texelFetch(CsmMap0, ivec3(_7417, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 1u)
                                        {
                                            _12655 = texelFetch(CsmMap1, ivec3(_7417, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 2u)
                                        {
                                            _12655 = texelFetch(CsmMap2, ivec3(_7417, 0).xy, 0).x;
                                            break;
                                        }
                                        _12655 = texelFetch(CsmMap3, ivec3(_7417, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _17938 = clamp(ivec2(_7347) + ivec2(0, -1), ivec2(0), ivec2(_7336));
                                    float _17999;
                                    do
                                    {
                                        if (_6727 == 0u)
                                        {
                                            _17999 = texelFetch(CsmMap0, ivec3(_17938, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 1u)
                                        {
                                            _17999 = texelFetch(CsmMap1, ivec3(_17938, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 2u)
                                        {
                                            _17999 = texelFetch(CsmMap2, ivec3(_17938, 0).xy, 0).x;
                                            break;
                                        }
                                        _17999 = texelFetch(CsmMap3, ivec3(_17938, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18018 = clamp(ivec2(_7347) + ivec2(1, -1), ivec2(0), ivec2(_7336));
                                    float _18079;
                                    do
                                    {
                                        if (_6727 == 0u)
                                        {
                                            _18079 = texelFetch(CsmMap0, ivec3(_18018, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 1u)
                                        {
                                            _18079 = texelFetch(CsmMap1, ivec3(_18018, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 2u)
                                        {
                                            _18079 = texelFetch(CsmMap2, ivec3(_18018, 0).xy, 0).x;
                                            break;
                                        }
                                        _18079 = texelFetch(CsmMap3, ivec3(_18018, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18102 = clamp(ivec2(_7347) + ivec2(-1, 0), ivec2(0), ivec2(_7336));
                                    float _18163;
                                    do
                                    {
                                        if (_6727 == 0u)
                                        {
                                            _18163 = texelFetch(CsmMap0, ivec3(_18102, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 1u)
                                        {
                                            _18163 = texelFetch(CsmMap1, ivec3(_18102, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 2u)
                                        {
                                            _18163 = texelFetch(CsmMap2, ivec3(_18102, 0).xy, 0).x;
                                            break;
                                        }
                                        _18163 = texelFetch(CsmMap3, ivec3(_18102, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18180 = clamp(ivec2(_7347), ivec2(0), ivec2(_7336));
                                    float _18241;
                                    do
                                    {
                                        if (_6727 == 0u)
                                        {
                                            _18241 = texelFetch(CsmMap0, ivec3(_18180, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 1u)
                                        {
                                            _18241 = texelFetch(CsmMap1, ivec3(_18180, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 2u)
                                        {
                                            _18241 = texelFetch(CsmMap2, ivec3(_18180, 0).xy, 0).x;
                                            break;
                                        }
                                        _18241 = texelFetch(CsmMap3, ivec3(_18180, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18258 = clamp(ivec2(_7347) + ivec2(1, 0), ivec2(0), ivec2(_7336));
                                    float _18319;
                                    do
                                    {
                                        if (_6727 == 0u)
                                        {
                                            _18319 = texelFetch(CsmMap0, ivec3(_18258, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 1u)
                                        {
                                            _18319 = texelFetch(CsmMap1, ivec3(_18258, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 2u)
                                        {
                                            _18319 = texelFetch(CsmMap2, ivec3(_18258, 0).xy, 0).x;
                                            break;
                                        }
                                        _18319 = texelFetch(CsmMap3, ivec3(_18258, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18345 = clamp(ivec2(_7347) + ivec2(-1, 1), ivec2(0), ivec2(_7336));
                                    float _18406;
                                    do
                                    {
                                        if (_6727 == 0u)
                                        {
                                            _18406 = texelFetch(CsmMap0, ivec3(_18345, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 1u)
                                        {
                                            _18406 = texelFetch(CsmMap1, ivec3(_18345, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 2u)
                                        {
                                            _18406 = texelFetch(CsmMap2, ivec3(_18345, 0).xy, 0).x;
                                            break;
                                        }
                                        _18406 = texelFetch(CsmMap3, ivec3(_18345, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18423 = clamp(ivec2(_7347) + ivec2(0, 1), ivec2(0), ivec2(_7336));
                                    float _18484;
                                    do
                                    {
                                        if (_6727 == 0u)
                                        {
                                            _18484 = texelFetch(CsmMap0, ivec3(_18423, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 1u)
                                        {
                                            _18484 = texelFetch(CsmMap1, ivec3(_18423, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 2u)
                                        {
                                            _18484 = texelFetch(CsmMap2, ivec3(_18423, 0).xy, 0).x;
                                            break;
                                        }
                                        _18484 = texelFetch(CsmMap3, ivec3(_18423, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18501 = clamp(ivec2(_7347) + ivec2(1), ivec2(0), ivec2(_7336));
                                    float _18562;
                                    do
                                    {
                                        if (_6727 == 0u)
                                        {
                                            _18562 = texelFetch(CsmMap0, ivec3(_18501, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 1u)
                                        {
                                            _18562 = texelFetch(CsmMap1, ivec3(_18501, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6727 == 2u)
                                        {
                                            _18562 = texelFetch(CsmMap2, ivec3(_18501, 0).xy, 0).x;
                                            break;
                                        }
                                        _18562 = texelFetch(CsmMap3, ivec3(_18501, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18566 = (((((((((_7250[0] * _7251[0]) * float(_7320 <= _12655)) + ((_7250[1] * _7251[0]) * float(_7320 <= _17999))) + ((_7250[2] * _7251[0]) * float(_7320 <= _18079))) + ((_7250[0] * _7251[1]) * float(_7320 <= _18163))) + ((_7250[1] * _7251[1]) * float(_7320 <= _18241))) + ((_7250[2] * _7251[1]) * float(_7320 <= _18319))) + ((_7250[0] * _7251[2]) * float(_7320 <= _18406))) + ((_7250[1] * _7251[2]) * float(_7320 <= _18484))) + ((_7250[2] * _7251[2]) * float(_7320 <= _18562));
                                    _12650 = _18566;
                                }
                                else
                                {
                                    float _12652;
                                    if (_771.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7448 = floor(_7339);
                                        vec2 _7258 = _7339 - _7448;
                                        ivec2 _7470 = clamp(ivec2(_7448), ivec2(0), ivec2(_7336));
                                        float _12644;
                                        do
                                        {
                                            if (_6727 == 0u)
                                            {
                                                _12644 = texelFetch(CsmMap0, ivec3(_7470, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 1u)
                                            {
                                                _12644 = texelFetch(CsmMap1, ivec3(_7470, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 2u)
                                            {
                                                _12644 = texelFetch(CsmMap2, ivec3(_7470, 0).xy, 0).x;
                                                break;
                                            }
                                            _12644 = texelFetch(CsmMap3, ivec3(_7470, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18582 = clamp(ivec2(_7448) + ivec2(1, 0), ivec2(0), ivec2(_7336));
                                        float _18653;
                                        do
                                        {
                                            if (_6727 == 0u)
                                            {
                                                _18653 = texelFetch(CsmMap0, ivec3(_18582, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 1u)
                                            {
                                                _18653 = texelFetch(CsmMap1, ivec3(_18582, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 2u)
                                            {
                                                _18653 = texelFetch(CsmMap2, ivec3(_18582, 0).xy, 0).x;
                                                break;
                                            }
                                            _18653 = texelFetch(CsmMap3, ivec3(_18582, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18674 = clamp(ivec2(_7448) + ivec2(0, 1), ivec2(0), ivec2(_7336));
                                        float _18745;
                                        do
                                        {
                                            if (_6727 == 0u)
                                            {
                                                _18745 = texelFetch(CsmMap0, ivec3(_18674, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 1u)
                                            {
                                                _18745 = texelFetch(CsmMap1, ivec3(_18674, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 2u)
                                            {
                                                _18745 = texelFetch(CsmMap2, ivec3(_18674, 0).xy, 0).x;
                                                break;
                                            }
                                            _18745 = texelFetch(CsmMap3, ivec3(_18674, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18760 = clamp(ivec2(_7448) + ivec2(1), ivec2(0), ivec2(_7336));
                                        float _18831;
                                        do
                                        {
                                            if (_6727 == 0u)
                                            {
                                                _18831 = texelFetch(CsmMap0, ivec3(_18760, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 1u)
                                            {
                                                _18831 = texelFetch(CsmMap1, ivec3(_18760, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 2u)
                                            {
                                                _18831 = texelFetch(CsmMap2, ivec3(_18760, 0).xy, 0).x;
                                                break;
                                            }
                                            _18831 = texelFetch(CsmMap3, ivec3(_18760, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12652 = (((((1.0 - _7258.x) * (1.0 - _7258.y)) * float(_7320 <= _12644)) + ((_7258.x * (1.0 - _7258.y)) * float(_7320 <= _18653))) + (((1.0 - _7258.x) * _7258.y) * float(_7320 <= _18745))) + ((_7258.x * _7258.y) * float(_7320 <= _18831));
                                    }
                                    else
                                    {
                                        ivec2 _7512 = clamp(ivec2(floor(_7333)), ivec2(0), ivec2(_7336));
                                        float _12640;
                                        do
                                        {
                                            if (_6727 == 0u)
                                            {
                                                _12640 = texelFetch(CsmMap0, ivec3(_7512, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 1u)
                                            {
                                                _12640 = texelFetch(CsmMap1, ivec3(_7512, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6727 == 2u)
                                            {
                                                _12640 = texelFetch(CsmMap2, ivec3(_7512, 0).xy, 0).x;
                                                break;
                                            }
                                            _12640 = texelFetch(CsmMap3, ivec3(_7512, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12652 = float(_7320 <= _12640);
                                    }
                                    _12650 = _12652;
                                }
                                _12659 = _12650;
                                break;
                            } while(false);
                            _12660 = mix(_12629, _12659, clamp((i_viewDepth - (_771.Csm.cascades[_12609].splitFar - _6699)) / _6699, 0.0, 1.0));
                        }
                        else
                        {
                            _12660 = _12629;
                        }
                        _12661 = _12660;
                        break;
                    } while(false);
                    _12662 = _12661;
                    break;
                } while(false);
                _12687 = _12608 * _12662;
            }
            else
            {
                _12687 = _12608;
            }
            _12716 = _12687;
        }
        else
        {
            _12716 = vec3(0.0);
        }
        uvec3 _7741 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1664.ClusterGridData.tileSizePx)), uvec2(_1664.ClusterGridData.gridX - 1u, _1664.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1664.ClusterGridData.zNear)) * _1664.ClusterGridData.sliceScale) + _1664.ClusterGridData.sliceBias), 0.0, float(_1664.ClusterGridData.gridZ - 1u))));
        uint _7807 = (_7741.x + (_7741.y * _1664.ClusterGridData.gridX)) + ((_7741.z * _1664.ClusterGridData.gridX) * _1664.ClusterGridData.gridY);
        vec3 _12715;
        _12715 = _12716;
        mat4 _12284[6];
        mat4 _12304[6];
        vec3 _13310;
        for (uint _12714 = 0u; _12714 < LightGrid_1._data[_7807].count; _12715 = _13310, _12714++)
        {
            uint _6292 = LightGrid_1._data[_7807].offset + _12714;
            if (LightIndexList_1._data[_6292] < _1664.ClusterGridData.numPointLights)
            {
                vec3 _7822 = PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].position - i_worldPos;
                float _7824 = length(_7822);
                vec3 _7829 = _7822 / vec3(max(_7824, 9.9999997473787516355514526367188e-05));
                float _7851 = _7824 / PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].radius;
                float _7854 = _7851 * _7851;
                float _7859 = clamp(1.0 - (_7854 * _7854), 0.0, 1.0);
                vec3 _13252;
                do
                {
                    float _7894 = clamp(dot(_12605, _7829), 0.0, 1.0);
                    if (_7894 <= 0.0)
                    {
                        _13252 = vec3(0.0);
                        break;
                    }
                    vec3 _7903 = normalize(_4892 + _7829);
                    float _7909 = max(dot(_12605, _4892), 9.9999997473787516355514526367188e-05);
                    float _7914 = clamp(dot(_12605, _7903), 0.0, 1.0);
                    vec3 _7925 = mix(vec3(0.039999999105930328369140625), _12607, vec3(i_material.x));
                    float _7969 = clamp(1.0 - clamp(dot(_4892, _7903), 0.0, 1.0), 0.0, 1.0);
                    float _7972 = _7969 * _7969;
                    vec3 _7983 = _7925 + ((vec3(1.0) - _7925) * ((_7972 * _7972) * _7969));
                    float _7991 = max(_4921, 0.04500000178813934326171875);
                    float _7994 = _7991 * _7991;
                    float _7997 = _7994 * _7994;
                    float _8005 = max(((_7914 * _7914) * (_7997 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8019 = max(_4921, 0.04500000178813934326171875);
                    float _8026 = ((_8019 * _8019) * _8019) * _8019;
                    _13252 = ((((((vec3(1.0) - _7983) * (1.0 - i_material.x)) * _12607) * vec3(0.3183098733425140380859375)) + (_7983 * ((_7997 / ((3.1415927410125732421875 * _8005) * _8005)) * (0.5 / max((_7894 * sqrt(((_7909 * _7909) * (1.0 - _8026)) + _8026)) + (_7909 * sqrt(((_7894 * _7894) * (1.0 - _8026)) + _8026)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].intensity) * ((_7859 * _7859) / max(_7824 * _7824, 9.9999997473787516355514526367188e-05)))) * _7894;
                    break;
                } while(false);
                vec3 _13274;
                if (any(greaterThan(_13252, vec3(0.0))))
                {
                    float _13265;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].flags & 8u) == 0u)
                        {
                            _13265 = 1.0;
                            break;
                        }
                        float _13264;
                        do
                        {
                            if (_4784 < 0.5)
                            {
                                _13264 = 1.0;
                                break;
                            }
                            vec4 _12302 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].posType;
                            vec4 _12303 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].params;
                            _12304[0] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].vp[0u]);
                            _12304[1] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].vp[1u]);
                            _12304[2] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].vp[2u]);
                            _12304[3] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].vp[3u]);
                            _12304[4] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].vp[4u]);
                            _12304[5] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].vp[5u]);
                            float _8137 = length(i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].posType.xyz);
                            float _8147 = dot(_12605, i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].posType.xyz) / max(_8137, 9.9999997473787516355514526367188e-05);
                            vec3 _8165 = i_worldPos + (_12605 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8137) / _12303.z) * sqrt(clamp(1.0 - (_8147 * _8147), 0.0, 1.0)))));
                            vec3 _8170 = _8165 - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex].posType.xyz;
                            vec3 _8081 = _8170;
                            uint _13253;
                            if (_12302.w < 0.5)
                            {
                                vec3 _8083 = abs(_8170);
                                uint _13254;
                                if ((_8083.x >= _8083.y) && (_8083.x >= _8083.z))
                                {
                                    _13254 = (_8081.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13255;
                                    if (_8083.y >= _8083.z)
                                    {
                                        _13255 = (_8081.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13255 = (_8081.z > 0.0) ? 4u : 5u;
                                    }
                                    _13254 = _13255;
                                }
                                _13253 = _13254;
                            }
                            else
                            {
                                _13253 = 0u;
                            }
                            if (_13253 >= uint(_12303.y))
                            {
                                _13264 = 1.0;
                                break;
                            }
                            vec4 _8084 = vec4(_8165, 1.0) * _12304[_13253];
                            if (_8084.w <= _12303.x)
                            {
                                _13264 = 1.0;
                                break;
                            }
                            float _8239 = _8084.x / _8084.w;
                            float _8244 = _8084.y / _8084.w;
                            if ((_12302.w >= 0.5) && ((abs(_8239) > 1.0) || (abs(_8244) > 1.0)))
                            {
                                _13264 = 1.0;
                                break;
                            }
                            int _8264 = int(_12303.z);
                            int _8276 = clamp(int(roundEven((((clamp(_8239, -1.0, 1.0) * 0.5) + 0.5) * float(_8264)) - 0.5)), 0, _8264 - 1);
                            int _8288 = clamp(int(roundEven(((0.5 - (clamp(_8244, -1.0, 1.0) * 0.5)) * float(_8264)) - 0.5)), 0, _8264 - 1);
                            int _8292 = int(_13253) * _8264;
                            int _8296 = (_8292 + _8264) - 1;
                            float _8301 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8084.w);
                            int _8323 = clamp(_8276 + (-1), 0, _8264 - 1);
                            int _8335 = clamp(clamp(_8288 + (-1), 0, _8264 - 1) + _8292, _8292, _8296);
                            float _13260;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 0u)
                                {
                                    _13260 = texelFetch(PointShadowMap0, ivec3(_8323, _8335, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 1u)
                                {
                                    _13260 = texelFetch(PointShadowMap1, ivec3(_8323, _8335, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 2u)
                                {
                                    _13260 = texelFetch(PointShadowMap2, ivec3(_8323, _8335, 0).xy, 0).x;
                                    break;
                                }
                                _13260 = texelFetch(PointShadowMap3, ivec3(_8323, _8335, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17278 = clamp(_8276, 0, _8264 - 1);
                            int _17283 = clamp(clamp(_8288 + (-1), 0, _8264 - 1) + _8292, _8292, _8296);
                            float _17340;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 0u)
                                {
                                    _17340 = texelFetch(PointShadowMap0, ivec3(_17278, _17283, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 1u)
                                {
                                    _17340 = texelFetch(PointShadowMap1, ivec3(_17278, _17283, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 2u)
                                {
                                    _17340 = texelFetch(PointShadowMap2, ivec3(_17278, _17283, 0).xy, 0).x;
                                    break;
                                }
                                _17340 = texelFetch(PointShadowMap3, ivec3(_17278, _17283, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17359 = clamp(_8276 + 1, 0, _8264 - 1);
                            int _17364 = clamp(clamp(_8288 + (-1), 0, _8264 - 1) + _8292, _8292, _8296);
                            float _17421;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 0u)
                                {
                                    _17421 = texelFetch(PointShadowMap0, ivec3(_17359, _17364, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 1u)
                                {
                                    _17421 = texelFetch(PointShadowMap1, ivec3(_17359, _17364, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 2u)
                                {
                                    _17421 = texelFetch(PointShadowMap2, ivec3(_17359, _17364, 0).xy, 0).x;
                                    break;
                                }
                                _17421 = texelFetch(PointShadowMap3, ivec3(_17359, _17364, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17446 = clamp(_8276 + (-1), 0, _8264 - 1);
                            int _17451 = clamp(clamp(_8288, 0, _8264 - 1) + _8292, _8292, _8296);
                            float _17508;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 0u)
                                {
                                    _17508 = texelFetch(PointShadowMap0, ivec3(_17446, _17451, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 1u)
                                {
                                    _17508 = texelFetch(PointShadowMap1, ivec3(_17446, _17451, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 2u)
                                {
                                    _17508 = texelFetch(PointShadowMap2, ivec3(_17446, _17451, 0).xy, 0).x;
                                    break;
                                }
                                _17508 = texelFetch(PointShadowMap3, ivec3(_17446, _17451, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17525 = clamp(_8276, 0, _8264 - 1);
                            int _17530 = clamp(clamp(_8288, 0, _8264 - 1) + _8292, _8292, _8296);
                            float _17587;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 0u)
                                {
                                    _17587 = texelFetch(PointShadowMap0, ivec3(_17525, _17530, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 1u)
                                {
                                    _17587 = texelFetch(PointShadowMap1, ivec3(_17525, _17530, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 2u)
                                {
                                    _17587 = texelFetch(PointShadowMap2, ivec3(_17525, _17530, 0).xy, 0).x;
                                    break;
                                }
                                _17587 = texelFetch(PointShadowMap3, ivec3(_17525, _17530, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17604 = clamp(_8276 + 1, 0, _8264 - 1);
                            int _17609 = clamp(clamp(_8288, 0, _8264 - 1) + _8292, _8292, _8296);
                            float _17666;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 0u)
                                {
                                    _17666 = texelFetch(PointShadowMap0, ivec3(_17604, _17609, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 1u)
                                {
                                    _17666 = texelFetch(PointShadowMap1, ivec3(_17604, _17609, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 2u)
                                {
                                    _17666 = texelFetch(PointShadowMap2, ivec3(_17604, _17609, 0).xy, 0).x;
                                    break;
                                }
                                _17666 = texelFetch(PointShadowMap3, ivec3(_17604, _17609, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17694 = clamp(_8276 + (-1), 0, _8264 - 1);
                            int _17699 = clamp(clamp(_8288 + 1, 0, _8264 - 1) + _8292, _8292, _8296);
                            float _17756;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 0u)
                                {
                                    _17756 = texelFetch(PointShadowMap0, ivec3(_17694, _17699, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 1u)
                                {
                                    _17756 = texelFetch(PointShadowMap1, ivec3(_17694, _17699, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 2u)
                                {
                                    _17756 = texelFetch(PointShadowMap2, ivec3(_17694, _17699, 0).xy, 0).x;
                                    break;
                                }
                                _17756 = texelFetch(PointShadowMap3, ivec3(_17694, _17699, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17773 = clamp(_8276, 0, _8264 - 1);
                            int _17778 = clamp(clamp(_8288 + 1, 0, _8264 - 1) + _8292, _8292, _8296);
                            float _17835;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 0u)
                                {
                                    _17835 = texelFetch(PointShadowMap0, ivec3(_17773, _17778, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 1u)
                                {
                                    _17835 = texelFetch(PointShadowMap1, ivec3(_17773, _17778, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 2u)
                                {
                                    _17835 = texelFetch(PointShadowMap2, ivec3(_17773, _17778, 0).xy, 0).x;
                                    break;
                                }
                                _17835 = texelFetch(PointShadowMap3, ivec3(_17773, _17778, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17852 = clamp(_8276 + 1, 0, _8264 - 1);
                            int _17857 = clamp(clamp(_8288 + 1, 0, _8264 - 1) + _8292, _8292, _8296);
                            float _17914;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 0u)
                                {
                                    _17914 = texelFetch(PointShadowMap0, ivec3(_17852, _17857, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 1u)
                                {
                                    _17914 = texelFetch(PointShadowMap1, ivec3(_17852, _17857, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6292]].shadowIndex == 2u)
                                {
                                    _17914 = texelFetch(PointShadowMap2, ivec3(_17852, _17857, 0).xy, 0).x;
                                    break;
                                }
                                _17914 = texelFetch(PointShadowMap3, ivec3(_17852, _17857, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13264 = ((((((((float(_13260 >= (_8084.w - _8301)) + ((_17340 >= (_8084.w - _8301)) ? 2.0 : 0.0)) + float(_17421 >= (_8084.w - _8301))) + ((_17508 >= (_8084.w - _8301)) ? 2.0 : 0.0)) + ((_17587 >= (_8084.w - _8301)) ? 4.0 : 0.0)) + ((_17666 >= (_8084.w - _8301)) ? 2.0 : 0.0)) + float(_17756 >= (_8084.w - _8301))) + ((_17835 >= (_8084.w - _8301)) ? 2.0 : 0.0)) + float(_17914 >= (_8084.w - _8301))) * 0.0625;
                            break;
                        } while(false);
                        _13265 = _13264;
                        break;
                    } while(false);
                    _13274 = _13252 * _13265;
                }
                else
                {
                    _13274 = _13252;
                }
                _13310 = _12715 + _13274;
            }
            else
            {
                uint _6345 = LightIndexList_1._data[_6292] - _1664.ClusterGridData.numPointLights;
                vec3 _8454 = SpotLightsBuffer_1._data[_6345].position - i_worldPos;
                float _8456 = length(_8454);
                vec3 _8461 = _8454 / vec3(max(_8456, 9.9999997473787516355514526367188e-05));
                float _8495 = _8456 / SpotLightsBuffer_1._data[_6345].radius;
                float _8498 = _8495 * _8495;
                float _8503 = clamp(1.0 - (_8498 * _8498), 0.0, 1.0);
                float _8520 = clamp((dot(-_8461, SpotLightsBuffer_1._data[_6345].direction) * SpotLightsBuffer_1._data[_6345].spotScale) + SpotLightsBuffer_1._data[_6345].spotOffset, 0.0, 1.0);
                vec3 _13219;
                do
                {
                    float _8550 = clamp(dot(_12605, _8461), 0.0, 1.0);
                    if (_8550 <= 0.0)
                    {
                        _13219 = vec3(0.0);
                        break;
                    }
                    vec3 _8559 = normalize(_4892 + _8461);
                    float _8565 = max(dot(_12605, _4892), 9.9999997473787516355514526367188e-05);
                    float _8570 = clamp(dot(_12605, _8559), 0.0, 1.0);
                    vec3 _8581 = mix(vec3(0.039999999105930328369140625), _12607, vec3(i_material.x));
                    float _8625 = clamp(1.0 - clamp(dot(_4892, _8559), 0.0, 1.0), 0.0, 1.0);
                    float _8628 = _8625 * _8625;
                    vec3 _8639 = _8581 + ((vec3(1.0) - _8581) * ((_8628 * _8628) * _8625));
                    float _8647 = max(_4921, 0.04500000178813934326171875);
                    float _8650 = _8647 * _8647;
                    float _8653 = _8650 * _8650;
                    float _8661 = max(((_8570 * _8570) * (_8653 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8675 = max(_4921, 0.04500000178813934326171875);
                    float _8682 = ((_8675 * _8675) * _8675) * _8675;
                    _13219 = ((((((vec3(1.0) - _8639) * (1.0 - i_material.x)) * _12607) * vec3(0.3183098733425140380859375)) + (_8639 * ((_8653 / ((3.1415927410125732421875 * _8661) * _8661)) * (0.5 / max((_8550 * sqrt(((_8565 * _8565) * (1.0 - _8682)) + _8682)) + (_8565 * sqrt(((_8550 * _8550) * (1.0 - _8682)) + _8682)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6345].color * SpotLightsBuffer_1._data[_6345].intensity) * (((_8503 * _8503) / max(_8456 * _8456, 9.9999997473787516355514526367188e-05)) * (_8520 * _8520)))) * _8550;
                    break;
                } while(false);
                vec3 _13241;
                if (any(greaterThan(_13219, vec3(0.0))))
                {
                    uint _6380 = LightIndexList_1._data[_6292] - _1664.ClusterGridData.numPointLights;
                    float _13232;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6292] - _1664.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13232 = 1.0;
                            break;
                        }
                        float _13231;
                        do
                        {
                            if (_4784 < 0.5)
                            {
                                _13231 = 1.0;
                                break;
                            }
                            vec4 _12282 = _1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].posType;
                            vec4 _12283 = _1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].params;
                            _12284[0] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].vp[0u]);
                            _12284[1] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].vp[1u]);
                            _12284[2] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].vp[2u]);
                            _12284[3] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].vp[3u]);
                            _12284[4] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].vp[4u]);
                            _12284[5] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].vp[5u]);
                            float _8793 = length(i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].posType.xyz);
                            float _8803 = dot(_12605, i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].posType.xyz) / max(_8793, 9.9999997473787516355514526367188e-05);
                            vec3 _8821 = i_worldPos + (_12605 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8793) / _12283.z) * sqrt(clamp(1.0 - (_8803 * _8803), 0.0, 1.0)))));
                            vec3 _8826 = _8821 - _1282.PointShadows[SpotLightsBuffer_1._data[_6380].shadowIndex].posType.xyz;
                            vec3 _8737 = _8826;
                            uint _13220;
                            if (_12282.w < 0.5)
                            {
                                vec3 _8739 = abs(_8826);
                                uint _13221;
                                if ((_8739.x >= _8739.y) && (_8739.x >= _8739.z))
                                {
                                    _13221 = (_8737.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13222;
                                    if (_8739.y >= _8739.z)
                                    {
                                        _13222 = (_8737.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13222 = (_8737.z > 0.0) ? 4u : 5u;
                                    }
                                    _13221 = _13222;
                                }
                                _13220 = _13221;
                            }
                            else
                            {
                                _13220 = 0u;
                            }
                            if (_13220 >= uint(_12283.y))
                            {
                                _13231 = 1.0;
                                break;
                            }
                            vec4 _8740 = vec4(_8821, 1.0) * _12284[_13220];
                            if (_8740.w <= _12283.x)
                            {
                                _13231 = 1.0;
                                break;
                            }
                            float _8895 = _8740.x / _8740.w;
                            float _8900 = _8740.y / _8740.w;
                            if ((_12282.w >= 0.5) && ((abs(_8895) > 1.0) || (abs(_8900) > 1.0)))
                            {
                                _13231 = 1.0;
                                break;
                            }
                            int _8920 = int(_12283.z);
                            int _8932 = clamp(int(roundEven((((clamp(_8895, -1.0, 1.0) * 0.5) + 0.5) * float(_8920)) - 0.5)), 0, _8920 - 1);
                            int _8944 = clamp(int(roundEven(((0.5 - (clamp(_8900, -1.0, 1.0) * 0.5)) * float(_8920)) - 0.5)), 0, _8920 - 1);
                            int _8948 = int(_13220) * _8920;
                            int _8952 = (_8948 + _8920) - 1;
                            float _8957 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8740.w);
                            int _8979 = clamp(_8932 + (-1), 0, _8920 - 1);
                            int _8991 = clamp(clamp(_8944 + (-1), 0, _8920 - 1) + _8948, _8948, _8952);
                            float _13227;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 0u)
                                {
                                    _13227 = texelFetch(PointShadowMap0, ivec3(_8979, _8991, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 1u)
                                {
                                    _13227 = texelFetch(PointShadowMap1, ivec3(_8979, _8991, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 2u)
                                {
                                    _13227 = texelFetch(PointShadowMap2, ivec3(_8979, _8991, 0).xy, 0).x;
                                    break;
                                }
                                _13227 = texelFetch(PointShadowMap3, ivec3(_8979, _8991, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16620 = clamp(_8932, 0, _8920 - 1);
                            int _16625 = clamp(clamp(_8944 + (-1), 0, _8920 - 1) + _8948, _8948, _8952);
                            float _16682;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 0u)
                                {
                                    _16682 = texelFetch(PointShadowMap0, ivec3(_16620, _16625, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 1u)
                                {
                                    _16682 = texelFetch(PointShadowMap1, ivec3(_16620, _16625, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 2u)
                                {
                                    _16682 = texelFetch(PointShadowMap2, ivec3(_16620, _16625, 0).xy, 0).x;
                                    break;
                                }
                                _16682 = texelFetch(PointShadowMap3, ivec3(_16620, _16625, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16701 = clamp(_8932 + 1, 0, _8920 - 1);
                            int _16706 = clamp(clamp(_8944 + (-1), 0, _8920 - 1) + _8948, _8948, _8952);
                            float _16763;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 0u)
                                {
                                    _16763 = texelFetch(PointShadowMap0, ivec3(_16701, _16706, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 1u)
                                {
                                    _16763 = texelFetch(PointShadowMap1, ivec3(_16701, _16706, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 2u)
                                {
                                    _16763 = texelFetch(PointShadowMap2, ivec3(_16701, _16706, 0).xy, 0).x;
                                    break;
                                }
                                _16763 = texelFetch(PointShadowMap3, ivec3(_16701, _16706, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16788 = clamp(_8932 + (-1), 0, _8920 - 1);
                            int _16793 = clamp(clamp(_8944, 0, _8920 - 1) + _8948, _8948, _8952);
                            float _16850;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 0u)
                                {
                                    _16850 = texelFetch(PointShadowMap0, ivec3(_16788, _16793, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 1u)
                                {
                                    _16850 = texelFetch(PointShadowMap1, ivec3(_16788, _16793, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 2u)
                                {
                                    _16850 = texelFetch(PointShadowMap2, ivec3(_16788, _16793, 0).xy, 0).x;
                                    break;
                                }
                                _16850 = texelFetch(PointShadowMap3, ivec3(_16788, _16793, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16867 = clamp(_8932, 0, _8920 - 1);
                            int _16872 = clamp(clamp(_8944, 0, _8920 - 1) + _8948, _8948, _8952);
                            float _16929;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 0u)
                                {
                                    _16929 = texelFetch(PointShadowMap0, ivec3(_16867, _16872, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 1u)
                                {
                                    _16929 = texelFetch(PointShadowMap1, ivec3(_16867, _16872, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 2u)
                                {
                                    _16929 = texelFetch(PointShadowMap2, ivec3(_16867, _16872, 0).xy, 0).x;
                                    break;
                                }
                                _16929 = texelFetch(PointShadowMap3, ivec3(_16867, _16872, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16946 = clamp(_8932 + 1, 0, _8920 - 1);
                            int _16951 = clamp(clamp(_8944, 0, _8920 - 1) + _8948, _8948, _8952);
                            float _17008;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 0u)
                                {
                                    _17008 = texelFetch(PointShadowMap0, ivec3(_16946, _16951, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 1u)
                                {
                                    _17008 = texelFetch(PointShadowMap1, ivec3(_16946, _16951, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 2u)
                                {
                                    _17008 = texelFetch(PointShadowMap2, ivec3(_16946, _16951, 0).xy, 0).x;
                                    break;
                                }
                                _17008 = texelFetch(PointShadowMap3, ivec3(_16946, _16951, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17036 = clamp(_8932 + (-1), 0, _8920 - 1);
                            int _17041 = clamp(clamp(_8944 + 1, 0, _8920 - 1) + _8948, _8948, _8952);
                            float _17098;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 0u)
                                {
                                    _17098 = texelFetch(PointShadowMap0, ivec3(_17036, _17041, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 1u)
                                {
                                    _17098 = texelFetch(PointShadowMap1, ivec3(_17036, _17041, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 2u)
                                {
                                    _17098 = texelFetch(PointShadowMap2, ivec3(_17036, _17041, 0).xy, 0).x;
                                    break;
                                }
                                _17098 = texelFetch(PointShadowMap3, ivec3(_17036, _17041, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17115 = clamp(_8932, 0, _8920 - 1);
                            int _17120 = clamp(clamp(_8944 + 1, 0, _8920 - 1) + _8948, _8948, _8952);
                            float _17177;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 0u)
                                {
                                    _17177 = texelFetch(PointShadowMap0, ivec3(_17115, _17120, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 1u)
                                {
                                    _17177 = texelFetch(PointShadowMap1, ivec3(_17115, _17120, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 2u)
                                {
                                    _17177 = texelFetch(PointShadowMap2, ivec3(_17115, _17120, 0).xy, 0).x;
                                    break;
                                }
                                _17177 = texelFetch(PointShadowMap3, ivec3(_17115, _17120, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17194 = clamp(_8932 + 1, 0, _8920 - 1);
                            int _17199 = clamp(clamp(_8944 + 1, 0, _8920 - 1) + _8948, _8948, _8952);
                            float _17256;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 0u)
                                {
                                    _17256 = texelFetch(PointShadowMap0, ivec3(_17194, _17199, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 1u)
                                {
                                    _17256 = texelFetch(PointShadowMap1, ivec3(_17194, _17199, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6380].shadowIndex == 2u)
                                {
                                    _17256 = texelFetch(PointShadowMap2, ivec3(_17194, _17199, 0).xy, 0).x;
                                    break;
                                }
                                _17256 = texelFetch(PointShadowMap3, ivec3(_17194, _17199, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13231 = ((((((((float(_13227 >= (_8740.w - _8957)) + ((_16682 >= (_8740.w - _8957)) ? 2.0 : 0.0)) + float(_16763 >= (_8740.w - _8957))) + ((_16850 >= (_8740.w - _8957)) ? 2.0 : 0.0)) + ((_16929 >= (_8740.w - _8957)) ? 4.0 : 0.0)) + ((_17008 >= (_8740.w - _8957)) ? 2.0 : 0.0)) + float(_17098 >= (_8740.w - _8957))) + ((_17177 >= (_8740.w - _8957)) ? 2.0 : 0.0)) + float(_17256 >= (_8740.w - _8957))) * 0.0625;
                            break;
                        } while(false);
                        _13232 = _13231;
                        break;
                    } while(false);
                    _13241 = _13219 * _13232;
                }
                else
                {
                    _13241 = _13219;
                }
                _13310 = _12715 + _13241;
            }
        }
        vec3 _5088 = (((((max(vec3(1.0) - _4992, vec3(0.0)) * (1.0 - i_material.x)) * _12607) * mix(max(_6064, vec3(0.0)) * _1881.Ibl.intensity, _5034.xyz, vec3(_4487.w))) * _4941) + ((_4992 * mix(max(_6151, vec3(0.0)) * _1881.Ibl.intensity, _5034.xyz, vec3(_4487.w))) * clamp((pow(_4946 + _4941, exp2(((-16.0) * _4921) - 1.0)) - 1.0) + _4941, 0.0, 1.0))) + _12715;
        vec3 _13066;
        if (_4719 == 0)
        {
            vec3 _13067;
            if (_4787 > 0u)
            {
                vec4 _12426 = SssProfiles_1._data[_4787].p0;
                vec4 _12427 = SssProfiles_1._data[_4787].p1;
                vec4 _12428 = SssProfiles_1._data[_4787].p2;
                vec4 _12429 = SssProfiles_1._data[_4787].p3;
                vec3 _13068;
                if ((_12426.x > 1.5) && (_12429.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5121 = -_1611.SunLight.direction;
                    bvec3 _5122 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _5131 = _1611.SunLight.color * _1611.SunLight.intensity;
                    bvec3 _5132 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _13065;
                    do
                    {
                        float _9111 = clamp(_12429.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9111 <= 0.001000000047497451305389404296875)
                        {
                            _13065 = _5088;
                            break;
                        }
                        float _9125 = clamp(_12428.w, 0.0, 1.0);
                        float _9144 = clamp(min(clamp((dot(_12605, vec3(_5122.x ? _5121.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5122.y ? _5121.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5122.z ? _5121.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9125) / (1.0 + _9125), 0.0, 1.0), clamp(dot(_5088, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12607 * vec3(_5132.x ? _5131.x : vec3(1.0).x, _5132.y ? _5131.y : vec3(1.0).y, _5132.z ? _5131.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9125 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9152 = mix(SssProfiles_1._data[_4787].p2.xyz, SssProfiles_1._data[_4787].p3.xyz, vec3(_9144 * 2.0));
                        vec3 _9159 = mix(SssProfiles_1._data[_4787].p3.xyz, SssProfiles_1._data[_4787].p4.xyz, vec3((_9144 - 0.5) * 2.0));
                        bvec3 _9160 = bvec3(_9144 < 0.5);
                        vec3 _9161 = vec3(_9160.x ? _9152.x : _9159.x, _9160.y ? _9152.y : _9159.y, _9160.z ? _9152.z : _9159.z);
                        _13065 = mix(_5088, _5088 * (_9161 / vec3(max(dot(_9161, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9111));
                        break;
                    } while(false);
                    _13068 = _13065;
                }
                else
                {
                    vec3 _13069;
                    if (_12426.x > 0.5)
                    {
                        vec3 _5162 = max(SssProfiles_1._data[_4787].p1.xyz, vec3(0.0));
                        float _5165 = max(_12426.z, 0.0);
                        float _5168 = max(_12426.w, 0.00999999977648258209228515625);
                        float _5171 = clamp(_12427.w, 0.0, 1.0);
                        float _5174 = max(_12428.w, 0.5);
                        float _5179 = clamp(_12426.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5182 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13070;
                        if (_5182 > 0.001000000047497451305389404296875)
                        {
                            vec3 _12932;
                            if (_1601.Globals.hasSun != 0u)
                            {
                                float _12855;
                                do
                                {
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12855 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12854;
                                    do
                                    {
                                        uint _12802;
                                        _12802 = 0u;
                                        uint _9241;
                                        for (; (_12802 < _771.Csm.cascadeCount) && (i_viewDepth > _771.Csm.cascades[_12802].splitFar); _12802 = _9241)
                                        {
                                            _9241 = _12802 + uint(1);
                                        }
                                        if (_12802 >= _771.Csm.cascadeCount)
                                        {
                                            _12854 = 1.0;
                                            break;
                                        }
                                        float _12822;
                                        do
                                        {
                                            vec4 _9375 = vec4(i_worldPos + (_12605 * (_771.Csm.normalBias * _771.Csm.cascades[_12802].texelWorldSize)), 1.0) * _771.Csm.cascades[_12802].viewProj;
                                            vec3 _9316 = _9375.xyz;
                                            if (any(greaterThan(abs(_9375.xy), vec2(1.0))) || (_9316.z > 1.0))
                                            {
                                                _12822 = 1.0;
                                                break;
                                            }
                                            float _9395 = _9316.z - (_771.Csm.depthBias / _771.Csm.cascades[_12802].depthRange);
                                            vec2 _9408 = vec2((_9316.x * 0.5) + 0.5, 0.5 - (_9316.y * 0.5)) * _771.Csm.shadowMapSize;
                                            int _9411 = int(_771.Csm.shadowMapSize) - 1;
                                            vec2 _9414 = _9408 - vec2(0.5);
                                            float _12813;
                                            if (_771.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9422 = floor(_9408);
                                                vec2 _9324 = _9414 - _9422;
                                                float _9325[3] = float[]((0.5 * (0.5 - _9324.x)) * (0.5 - _9324.x), 0.75 - (_9324.x * _9324.x), (0.5 * (0.5 + _9324.x)) * (0.5 + _9324.x));
                                                float _9326[3] = float[]((0.5 * (0.5 - _9324.y)) * (0.5 - _9324.y), 0.75 - (_9324.y * _9324.y), (0.5 * (0.5 + _9324.y)) * (0.5 + _9324.y));
                                                ivec2 _9492 = clamp(ivec2(_9422) + ivec2(-1), ivec2(0), ivec2(_9411));
                                                float _12818;
                                                do
                                                {
                                                    if (_12802 == 0u)
                                                    {
                                                        _12818 = texelFetch(CsmMap0, ivec3(_9492, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 1u)
                                                    {
                                                        _12818 = texelFetch(CsmMap1, ivec3(_9492, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 2u)
                                                    {
                                                        _12818 = texelFetch(CsmMap2, ivec3(_9492, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12818 = texelFetch(CsmMap3, ivec3(_9492, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15707 = clamp(ivec2(_9422) + ivec2(0, -1), ivec2(0), ivec2(_9411));
                                                float _15768;
                                                do
                                                {
                                                    if (_12802 == 0u)
                                                    {
                                                        _15768 = texelFetch(CsmMap0, ivec3(_15707, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 1u)
                                                    {
                                                        _15768 = texelFetch(CsmMap1, ivec3(_15707, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 2u)
                                                    {
                                                        _15768 = texelFetch(CsmMap2, ivec3(_15707, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15768 = texelFetch(CsmMap3, ivec3(_15707, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15787 = clamp(ivec2(_9422) + ivec2(1, -1), ivec2(0), ivec2(_9411));
                                                float _15848;
                                                do
                                                {
                                                    if (_12802 == 0u)
                                                    {
                                                        _15848 = texelFetch(CsmMap0, ivec3(_15787, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 1u)
                                                    {
                                                        _15848 = texelFetch(CsmMap1, ivec3(_15787, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 2u)
                                                    {
                                                        _15848 = texelFetch(CsmMap2, ivec3(_15787, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15848 = texelFetch(CsmMap3, ivec3(_15787, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15871 = clamp(ivec2(_9422) + ivec2(-1, 0), ivec2(0), ivec2(_9411));
                                                float _15932;
                                                do
                                                {
                                                    if (_12802 == 0u)
                                                    {
                                                        _15932 = texelFetch(CsmMap0, ivec3(_15871, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 1u)
                                                    {
                                                        _15932 = texelFetch(CsmMap1, ivec3(_15871, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 2u)
                                                    {
                                                        _15932 = texelFetch(CsmMap2, ivec3(_15871, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15932 = texelFetch(CsmMap3, ivec3(_15871, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15949 = clamp(ivec2(_9422), ivec2(0), ivec2(_9411));
                                                float _16010;
                                                do
                                                {
                                                    if (_12802 == 0u)
                                                    {
                                                        _16010 = texelFetch(CsmMap0, ivec3(_15949, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 1u)
                                                    {
                                                        _16010 = texelFetch(CsmMap1, ivec3(_15949, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 2u)
                                                    {
                                                        _16010 = texelFetch(CsmMap2, ivec3(_15949, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16010 = texelFetch(CsmMap3, ivec3(_15949, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16027 = clamp(ivec2(_9422) + ivec2(1, 0), ivec2(0), ivec2(_9411));
                                                float _16088;
                                                do
                                                {
                                                    if (_12802 == 0u)
                                                    {
                                                        _16088 = texelFetch(CsmMap0, ivec3(_16027, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 1u)
                                                    {
                                                        _16088 = texelFetch(CsmMap1, ivec3(_16027, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 2u)
                                                    {
                                                        _16088 = texelFetch(CsmMap2, ivec3(_16027, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16088 = texelFetch(CsmMap3, ivec3(_16027, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16114 = clamp(ivec2(_9422) + ivec2(-1, 1), ivec2(0), ivec2(_9411));
                                                float _16175;
                                                do
                                                {
                                                    if (_12802 == 0u)
                                                    {
                                                        _16175 = texelFetch(CsmMap0, ivec3(_16114, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 1u)
                                                    {
                                                        _16175 = texelFetch(CsmMap1, ivec3(_16114, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 2u)
                                                    {
                                                        _16175 = texelFetch(CsmMap2, ivec3(_16114, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16175 = texelFetch(CsmMap3, ivec3(_16114, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16192 = clamp(ivec2(_9422) + ivec2(0, 1), ivec2(0), ivec2(_9411));
                                                float _16253;
                                                do
                                                {
                                                    if (_12802 == 0u)
                                                    {
                                                        _16253 = texelFetch(CsmMap0, ivec3(_16192, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 1u)
                                                    {
                                                        _16253 = texelFetch(CsmMap1, ivec3(_16192, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 2u)
                                                    {
                                                        _16253 = texelFetch(CsmMap2, ivec3(_16192, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16253 = texelFetch(CsmMap3, ivec3(_16192, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16270 = clamp(ivec2(_9422) + ivec2(1), ivec2(0), ivec2(_9411));
                                                float _16331;
                                                do
                                                {
                                                    if (_12802 == 0u)
                                                    {
                                                        _16331 = texelFetch(CsmMap0, ivec3(_16270, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 1u)
                                                    {
                                                        _16331 = texelFetch(CsmMap1, ivec3(_16270, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12802 == 2u)
                                                    {
                                                        _16331 = texelFetch(CsmMap2, ivec3(_16270, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16331 = texelFetch(CsmMap3, ivec3(_16270, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16335 = (((((((((_9325[0] * _9326[0]) * float(_9395 <= _12818)) + ((_9325[1] * _9326[0]) * float(_9395 <= _15768))) + ((_9325[2] * _9326[0]) * float(_9395 <= _15848))) + ((_9325[0] * _9326[1]) * float(_9395 <= _15932))) + ((_9325[1] * _9326[1]) * float(_9395 <= _16010))) + ((_9325[2] * _9326[1]) * float(_9395 <= _16088))) + ((_9325[0] * _9326[2]) * float(_9395 <= _16175))) + ((_9325[1] * _9326[2]) * float(_9395 <= _16253))) + ((_9325[2] * _9326[2]) * float(_9395 <= _16331));
                                                _12813 = _16335;
                                            }
                                            else
                                            {
                                                float _12815;
                                                if (_771.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9523 = floor(_9414);
                                                    vec2 _9333 = _9414 - _9523;
                                                    ivec2 _9545 = clamp(ivec2(_9523), ivec2(0), ivec2(_9411));
                                                    float _12807;
                                                    do
                                                    {
                                                        if (_12802 == 0u)
                                                        {
                                                            _12807 = texelFetch(CsmMap0, ivec3(_9545, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 1u)
                                                        {
                                                            _12807 = texelFetch(CsmMap1, ivec3(_9545, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 2u)
                                                        {
                                                            _12807 = texelFetch(CsmMap2, ivec3(_9545, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12807 = texelFetch(CsmMap3, ivec3(_9545, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16351 = clamp(ivec2(_9523) + ivec2(1, 0), ivec2(0), ivec2(_9411));
                                                    float _16422;
                                                    do
                                                    {
                                                        if (_12802 == 0u)
                                                        {
                                                            _16422 = texelFetch(CsmMap0, ivec3(_16351, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 1u)
                                                        {
                                                            _16422 = texelFetch(CsmMap1, ivec3(_16351, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 2u)
                                                        {
                                                            _16422 = texelFetch(CsmMap2, ivec3(_16351, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16422 = texelFetch(CsmMap3, ivec3(_16351, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16443 = clamp(ivec2(_9523) + ivec2(0, 1), ivec2(0), ivec2(_9411));
                                                    float _16514;
                                                    do
                                                    {
                                                        if (_12802 == 0u)
                                                        {
                                                            _16514 = texelFetch(CsmMap0, ivec3(_16443, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 1u)
                                                        {
                                                            _16514 = texelFetch(CsmMap1, ivec3(_16443, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 2u)
                                                        {
                                                            _16514 = texelFetch(CsmMap2, ivec3(_16443, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16514 = texelFetch(CsmMap3, ivec3(_16443, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16529 = clamp(ivec2(_9523) + ivec2(1), ivec2(0), ivec2(_9411));
                                                    float _16600;
                                                    do
                                                    {
                                                        if (_12802 == 0u)
                                                        {
                                                            _16600 = texelFetch(CsmMap0, ivec3(_16529, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 1u)
                                                        {
                                                            _16600 = texelFetch(CsmMap1, ivec3(_16529, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 2u)
                                                        {
                                                            _16600 = texelFetch(CsmMap2, ivec3(_16529, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16600 = texelFetch(CsmMap3, ivec3(_16529, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12815 = (((((1.0 - _9333.x) * (1.0 - _9333.y)) * float(_9395 <= _12807)) + ((_9333.x * (1.0 - _9333.y)) * float(_9395 <= _16422))) + (((1.0 - _9333.x) * _9333.y) * float(_9395 <= _16514))) + ((_9333.x * _9333.y) * float(_9395 <= _16600));
                                                }
                                                else
                                                {
                                                    ivec2 _9587 = clamp(ivec2(floor(_9408)), ivec2(0), ivec2(_9411));
                                                    float _12803;
                                                    do
                                                    {
                                                        if (_12802 == 0u)
                                                        {
                                                            _12803 = texelFetch(CsmMap0, ivec3(_9587, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 1u)
                                                        {
                                                            _12803 = texelFetch(CsmMap1, ivec3(_9587, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12802 == 2u)
                                                        {
                                                            _12803 = texelFetch(CsmMap2, ivec3(_9587, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12803 = texelFetch(CsmMap3, ivec3(_9587, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12815 = float(_9395 <= _12803);
                                                }
                                                _12813 = _12815;
                                            }
                                            _12822 = _12813;
                                            break;
                                        } while(false);
                                        float _9274 = _771.Csm.blendFraction * (_771.Csm.cascades[_12802].splitFar - _771.Csm.cascades[_12802].splitNear);
                                        float _12853;
                                        if ((((_12802 + 1u) < _771.Csm.cascadeCount) && (_9274 > 0.0)) && (i_viewDepth > (_771.Csm.cascades[_12802].splitFar - _9274)))
                                        {
                                            uint _9302 = _12802 + 1u;
                                            float _12852;
                                            do
                                            {
                                                vec4 _9875 = vec4(i_worldPos + (_12605 * (_771.Csm.normalBias * _771.Csm.cascades[_9302].texelWorldSize)), 1.0) * _771.Csm.cascades[_9302].viewProj;
                                                vec3 _9816 = _9875.xyz;
                                                if (any(greaterThan(abs(_9875.xy), vec2(1.0))) || (_9816.z > 1.0))
                                                {
                                                    _12852 = 1.0;
                                                    break;
                                                }
                                                float _9895 = _9816.z - (_771.Csm.depthBias / _771.Csm.cascades[_9302].depthRange);
                                                vec2 _9908 = vec2((_9816.x * 0.5) + 0.5, 0.5 - (_9816.y * 0.5)) * _771.Csm.shadowMapSize;
                                                int _9911 = int(_771.Csm.shadowMapSize) - 1;
                                                vec2 _9914 = _9908 - vec2(0.5);
                                                float _12843;
                                                if (_771.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9922 = floor(_9908);
                                                    vec2 _9824 = _9914 - _9922;
                                                    float _9825[3] = float[]((0.5 * (0.5 - _9824.x)) * (0.5 - _9824.x), 0.75 - (_9824.x * _9824.x), (0.5 * (0.5 + _9824.x)) * (0.5 + _9824.x));
                                                    float _9826[3] = float[]((0.5 * (0.5 - _9824.y)) * (0.5 - _9824.y), 0.75 - (_9824.y * _9824.y), (0.5 * (0.5 + _9824.y)) * (0.5 + _9824.y));
                                                    ivec2 _9992 = clamp(ivec2(_9922) + ivec2(-1), ivec2(0), ivec2(_9911));
                                                    float _12848;
                                                    do
                                                    {
                                                        if (_9302 == 0u)
                                                        {
                                                            _12848 = texelFetch(CsmMap0, ivec3(_9992, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 1u)
                                                        {
                                                            _12848 = texelFetch(CsmMap1, ivec3(_9992, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 2u)
                                                        {
                                                            _12848 = texelFetch(CsmMap2, ivec3(_9992, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12848 = texelFetch(CsmMap3, ivec3(_9992, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14792 = clamp(ivec2(_9922) + ivec2(0, -1), ivec2(0), ivec2(_9911));
                                                    float _14853;
                                                    do
                                                    {
                                                        if (_9302 == 0u)
                                                        {
                                                            _14853 = texelFetch(CsmMap0, ivec3(_14792, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 1u)
                                                        {
                                                            _14853 = texelFetch(CsmMap1, ivec3(_14792, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 2u)
                                                        {
                                                            _14853 = texelFetch(CsmMap2, ivec3(_14792, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14853 = texelFetch(CsmMap3, ivec3(_14792, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14872 = clamp(ivec2(_9922) + ivec2(1, -1), ivec2(0), ivec2(_9911));
                                                    float _14933;
                                                    do
                                                    {
                                                        if (_9302 == 0u)
                                                        {
                                                            _14933 = texelFetch(CsmMap0, ivec3(_14872, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 1u)
                                                        {
                                                            _14933 = texelFetch(CsmMap1, ivec3(_14872, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 2u)
                                                        {
                                                            _14933 = texelFetch(CsmMap2, ivec3(_14872, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14933 = texelFetch(CsmMap3, ivec3(_14872, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14956 = clamp(ivec2(_9922) + ivec2(-1, 0), ivec2(0), ivec2(_9911));
                                                    float _15017;
                                                    do
                                                    {
                                                        if (_9302 == 0u)
                                                        {
                                                            _15017 = texelFetch(CsmMap0, ivec3(_14956, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 1u)
                                                        {
                                                            _15017 = texelFetch(CsmMap1, ivec3(_14956, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 2u)
                                                        {
                                                            _15017 = texelFetch(CsmMap2, ivec3(_14956, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15017 = texelFetch(CsmMap3, ivec3(_14956, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15034 = clamp(ivec2(_9922), ivec2(0), ivec2(_9911));
                                                    float _15095;
                                                    do
                                                    {
                                                        if (_9302 == 0u)
                                                        {
                                                            _15095 = texelFetch(CsmMap0, ivec3(_15034, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 1u)
                                                        {
                                                            _15095 = texelFetch(CsmMap1, ivec3(_15034, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 2u)
                                                        {
                                                            _15095 = texelFetch(CsmMap2, ivec3(_15034, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15095 = texelFetch(CsmMap3, ivec3(_15034, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15112 = clamp(ivec2(_9922) + ivec2(1, 0), ivec2(0), ivec2(_9911));
                                                    float _15173;
                                                    do
                                                    {
                                                        if (_9302 == 0u)
                                                        {
                                                            _15173 = texelFetch(CsmMap0, ivec3(_15112, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 1u)
                                                        {
                                                            _15173 = texelFetch(CsmMap1, ivec3(_15112, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 2u)
                                                        {
                                                            _15173 = texelFetch(CsmMap2, ivec3(_15112, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15173 = texelFetch(CsmMap3, ivec3(_15112, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15199 = clamp(ivec2(_9922) + ivec2(-1, 1), ivec2(0), ivec2(_9911));
                                                    float _15260;
                                                    do
                                                    {
                                                        if (_9302 == 0u)
                                                        {
                                                            _15260 = texelFetch(CsmMap0, ivec3(_15199, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 1u)
                                                        {
                                                            _15260 = texelFetch(CsmMap1, ivec3(_15199, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 2u)
                                                        {
                                                            _15260 = texelFetch(CsmMap2, ivec3(_15199, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15260 = texelFetch(CsmMap3, ivec3(_15199, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15277 = clamp(ivec2(_9922) + ivec2(0, 1), ivec2(0), ivec2(_9911));
                                                    float _15338;
                                                    do
                                                    {
                                                        if (_9302 == 0u)
                                                        {
                                                            _15338 = texelFetch(CsmMap0, ivec3(_15277, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 1u)
                                                        {
                                                            _15338 = texelFetch(CsmMap1, ivec3(_15277, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 2u)
                                                        {
                                                            _15338 = texelFetch(CsmMap2, ivec3(_15277, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15338 = texelFetch(CsmMap3, ivec3(_15277, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15355 = clamp(ivec2(_9922) + ivec2(1), ivec2(0), ivec2(_9911));
                                                    float _15416;
                                                    do
                                                    {
                                                        if (_9302 == 0u)
                                                        {
                                                            _15416 = texelFetch(CsmMap0, ivec3(_15355, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 1u)
                                                        {
                                                            _15416 = texelFetch(CsmMap1, ivec3(_15355, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9302 == 2u)
                                                        {
                                                            _15416 = texelFetch(CsmMap2, ivec3(_15355, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15416 = texelFetch(CsmMap3, ivec3(_15355, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15420 = (((((((((_9825[0] * _9826[0]) * float(_9895 <= _12848)) + ((_9825[1] * _9826[0]) * float(_9895 <= _14853))) + ((_9825[2] * _9826[0]) * float(_9895 <= _14933))) + ((_9825[0] * _9826[1]) * float(_9895 <= _15017))) + ((_9825[1] * _9826[1]) * float(_9895 <= _15095))) + ((_9825[2] * _9826[1]) * float(_9895 <= _15173))) + ((_9825[0] * _9826[2]) * float(_9895 <= _15260))) + ((_9825[1] * _9826[2]) * float(_9895 <= _15338))) + ((_9825[2] * _9826[2]) * float(_9895 <= _15416));
                                                    _12843 = _15420;
                                                }
                                                else
                                                {
                                                    float _12845;
                                                    if (_771.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10023 = floor(_9914);
                                                        vec2 _9833 = _9914 - _10023;
                                                        ivec2 _10045 = clamp(ivec2(_10023), ivec2(0), ivec2(_9911));
                                                        float _12837;
                                                        do
                                                        {
                                                            if (_9302 == 0u)
                                                            {
                                                                _12837 = texelFetch(CsmMap0, ivec3(_10045, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 1u)
                                                            {
                                                                _12837 = texelFetch(CsmMap1, ivec3(_10045, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 2u)
                                                            {
                                                                _12837 = texelFetch(CsmMap2, ivec3(_10045, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12837 = texelFetch(CsmMap3, ivec3(_10045, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15436 = clamp(ivec2(_10023) + ivec2(1, 0), ivec2(0), ivec2(_9911));
                                                        float _15507;
                                                        do
                                                        {
                                                            if (_9302 == 0u)
                                                            {
                                                                _15507 = texelFetch(CsmMap0, ivec3(_15436, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 1u)
                                                            {
                                                                _15507 = texelFetch(CsmMap1, ivec3(_15436, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 2u)
                                                            {
                                                                _15507 = texelFetch(CsmMap2, ivec3(_15436, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15507 = texelFetch(CsmMap3, ivec3(_15436, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15528 = clamp(ivec2(_10023) + ivec2(0, 1), ivec2(0), ivec2(_9911));
                                                        float _15599;
                                                        do
                                                        {
                                                            if (_9302 == 0u)
                                                            {
                                                                _15599 = texelFetch(CsmMap0, ivec3(_15528, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 1u)
                                                            {
                                                                _15599 = texelFetch(CsmMap1, ivec3(_15528, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 2u)
                                                            {
                                                                _15599 = texelFetch(CsmMap2, ivec3(_15528, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15599 = texelFetch(CsmMap3, ivec3(_15528, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15614 = clamp(ivec2(_10023) + ivec2(1), ivec2(0), ivec2(_9911));
                                                        float _15685;
                                                        do
                                                        {
                                                            if (_9302 == 0u)
                                                            {
                                                                _15685 = texelFetch(CsmMap0, ivec3(_15614, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 1u)
                                                            {
                                                                _15685 = texelFetch(CsmMap1, ivec3(_15614, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 2u)
                                                            {
                                                                _15685 = texelFetch(CsmMap2, ivec3(_15614, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15685 = texelFetch(CsmMap3, ivec3(_15614, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12845 = (((((1.0 - _9833.x) * (1.0 - _9833.y)) * float(_9895 <= _12837)) + ((_9833.x * (1.0 - _9833.y)) * float(_9895 <= _15507))) + (((1.0 - _9833.x) * _9833.y) * float(_9895 <= _15599))) + ((_9833.x * _9833.y) * float(_9895 <= _15685));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10087 = clamp(ivec2(floor(_9908)), ivec2(0), ivec2(_9911));
                                                        float _12833;
                                                        do
                                                        {
                                                            if (_9302 == 0u)
                                                            {
                                                                _12833 = texelFetch(CsmMap0, ivec3(_10087, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 1u)
                                                            {
                                                                _12833 = texelFetch(CsmMap1, ivec3(_10087, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9302 == 2u)
                                                            {
                                                                _12833 = texelFetch(CsmMap2, ivec3(_10087, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12833 = texelFetch(CsmMap3, ivec3(_10087, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12845 = float(_9895 <= _12833);
                                                    }
                                                    _12843 = _12845;
                                                }
                                                _12852 = _12843;
                                                break;
                                            } while(false);
                                            _12853 = mix(_12822, _12852, clamp((i_viewDepth - (_771.Csm.cascades[_12802].splitFar - _9274)) / _9274, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12853 = _12822;
                                        }
                                        _12854 = _12853;
                                        break;
                                    } while(false);
                                    _12855 = _12854;
                                    break;
                                } while(false);
                                vec3 _5206 = -_1611.SunLight.direction;
                                vec3 _5213 = (_1611.SunLight.color * _1611.SunLight.intensity) * ((_4784 > 0.5) ? _12855 : 1.0);
                                vec3 _12904;
                                if (_5165 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10379 = (_12605 * _5171) - _1611.SunLight.direction;
                                    float _10382 = dot(_10379, _10379);
                                    vec3 _10388 = _10379 * inversesqrt(_10382);
                                    bvec3 _10390 = bvec3(_10382 > 9.9999999392252902907785028219223e-09);
                                    _12904 = ((((_5213 * _12607) * _5162) * pow(clamp(dot(_4892, -vec3(_10390.x ? _10388.x : _5206.x, _10390.y ? _10388.y : _5206.y, _10390.z ? _10388.z : _5206.z)), 0.0, 1.0), max(_5174, 0.5))) * max(_5165, 0.0)) * exp(-max(_5168, 0.0));
                                }
                                else
                                {
                                    _12904 = vec3(0.0);
                                }
                                float _10346 = dot(_12605, _5206);
                                _12932 = _12904 + ((((_5213 * _12607) * _5162) * ((max(0.0, (_10346 + _5179) / (1.0 + _5179)) - max(0.0, _10346)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _12932 = vec3(0.0);
                            }
                            uvec3 _10419 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1664.ClusterGridData.tileSizePx)), uvec2(_1664.ClusterGridData.gridX - 1u, _1664.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1664.ClusterGridData.zNear)) * _1664.ClusterGridData.sliceScale) + _1664.ClusterGridData.sliceBias), 0.0, float(_1664.ClusterGridData.gridZ - 1u))));
                            uint _10485 = (_10419.x + (_10419.y * _1664.ClusterGridData.gridX)) + ((_10419.z * _1664.ClusterGridData.gridX) * _1664.ClusterGridData.gridY);
                            vec3 _12931;
                            _12931 = _12932;
                            mat4 _12234[6];
                            mat4 _12244[6];
                            vec3 _13378;
                            for (uint _12930 = 0u; _12930 < LightGrid_1._data[_10485].count; _12931 = _13378, _12930++)
                            {
                                uint _5282 = LightGrid_1._data[_10485].offset + _12930;
                                if (LightIndexList_1._data[_5282] < _1664.ClusterGridData.numPointLights)
                                {
                                    vec3 _5312 = PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].position - i_worldPos;
                                    float _5314 = length(_5312);
                                    vec3 _5319 = _5312 / vec3(max(_5314, 9.9999997473787516355514526367188e-05));
                                    float _10493 = _5314 / PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].radius;
                                    float _10496 = _10493 * _10493;
                                    float _10501 = clamp(1.0 - (_10496 * _10496), 0.0, 1.0);
                                    float _10509 = (_10501 * _10501) / max(_5314 * _5314, 9.9999997473787516355514526367188e-05);
                                    vec3 _13379;
                                    if (_10509 > 0.0)
                                    {
                                        float _13017;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].flags & 8u) == 0u)
                                            {
                                                _13017 = 1.0;
                                                break;
                                            }
                                            float _13016;
                                            do
                                            {
                                                if (_4784 < 0.5)
                                                {
                                                    _13016 = 1.0;
                                                    break;
                                                }
                                                vec4 _12242 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].posType;
                                                vec4 _12243 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].params;
                                                _12244[0] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].vp[0u]);
                                                _12244[1] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].vp[1u]);
                                                _12244[2] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].vp[2u]);
                                                _12244[3] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].vp[3u]);
                                                _12244[4] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].vp[4u]);
                                                _12244[5] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].vp[5u]);
                                                float _10593 = length(i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].posType.xyz);
                                                float _10603 = dot(_12605, i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].posType.xyz) / max(_10593, 9.9999997473787516355514526367188e-05);
                                                vec3 _10621 = i_worldPos + (_12605 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10593) / _12243.z) * sqrt(clamp(1.0 - (_10603 * _10603), 0.0, 1.0)))));
                                                vec3 _10626 = _10621 - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex].posType.xyz;
                                                vec3 _10537 = _10626;
                                                uint _13005;
                                                if (_12242.w < 0.5)
                                                {
                                                    vec3 _10539 = abs(_10626);
                                                    uint _13006;
                                                    if ((_10539.x >= _10539.y) && (_10539.x >= _10539.z))
                                                    {
                                                        _13006 = (_10537.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13007;
                                                        if (_10539.y >= _10539.z)
                                                        {
                                                            _13007 = (_10537.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13007 = (_10537.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13006 = _13007;
                                                    }
                                                    _13005 = _13006;
                                                }
                                                else
                                                {
                                                    _13005 = 0u;
                                                }
                                                if (_13005 >= uint(_12243.y))
                                                {
                                                    _13016 = 1.0;
                                                    break;
                                                }
                                                vec4 _10540 = vec4(_10621, 1.0) * _12244[_13005];
                                                if (_10540.w <= _12243.x)
                                                {
                                                    _13016 = 1.0;
                                                    break;
                                                }
                                                float _10695 = _10540.x / _10540.w;
                                                float _10700 = _10540.y / _10540.w;
                                                if ((_12242.w >= 0.5) && ((abs(_10695) > 1.0) || (abs(_10700) > 1.0)))
                                                {
                                                    _13016 = 1.0;
                                                    break;
                                                }
                                                int _10720 = int(_12243.z);
                                                int _10732 = clamp(int(roundEven((((clamp(_10695, -1.0, 1.0) * 0.5) + 0.5) * float(_10720)) - 0.5)), 0, _10720 - 1);
                                                int _10744 = clamp(int(roundEven(((0.5 - (clamp(_10700, -1.0, 1.0) * 0.5)) * float(_10720)) - 0.5)), 0, _10720 - 1);
                                                int _10748 = int(_13005) * _10720;
                                                int _10752 = (_10748 + _10720) - 1;
                                                float _10757 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10540.w);
                                                int _10779 = clamp(_10732 + (-1), 0, _10720 - 1);
                                                int _10791 = clamp(clamp(_10744 + (-1), 0, _10720 - 1) + _10748, _10748, _10752);
                                                float _13012;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 0u)
                                                    {
                                                        _13012 = texelFetch(PointShadowMap0, ivec3(_10779, _10791, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 1u)
                                                    {
                                                        _13012 = texelFetch(PointShadowMap1, ivec3(_10779, _10791, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 2u)
                                                    {
                                                        _13012 = texelFetch(PointShadowMap2, ivec3(_10779, _10791, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13012 = texelFetch(PointShadowMap3, ivec3(_10779, _10791, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14132 = clamp(_10732, 0, _10720 - 1);
                                                int _14137 = clamp(clamp(_10744 + (-1), 0, _10720 - 1) + _10748, _10748, _10752);
                                                float _14194;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 0u)
                                                    {
                                                        _14194 = texelFetch(PointShadowMap0, ivec3(_14132, _14137, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 1u)
                                                    {
                                                        _14194 = texelFetch(PointShadowMap1, ivec3(_14132, _14137, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 2u)
                                                    {
                                                        _14194 = texelFetch(PointShadowMap2, ivec3(_14132, _14137, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14194 = texelFetch(PointShadowMap3, ivec3(_14132, _14137, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14213 = clamp(_10732 + 1, 0, _10720 - 1);
                                                int _14218 = clamp(clamp(_10744 + (-1), 0, _10720 - 1) + _10748, _10748, _10752);
                                                float _14275;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 0u)
                                                    {
                                                        _14275 = texelFetch(PointShadowMap0, ivec3(_14213, _14218, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 1u)
                                                    {
                                                        _14275 = texelFetch(PointShadowMap1, ivec3(_14213, _14218, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 2u)
                                                    {
                                                        _14275 = texelFetch(PointShadowMap2, ivec3(_14213, _14218, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14275 = texelFetch(PointShadowMap3, ivec3(_14213, _14218, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14300 = clamp(_10732 + (-1), 0, _10720 - 1);
                                                int _14305 = clamp(clamp(_10744, 0, _10720 - 1) + _10748, _10748, _10752);
                                                float _14362;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 0u)
                                                    {
                                                        _14362 = texelFetch(PointShadowMap0, ivec3(_14300, _14305, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 1u)
                                                    {
                                                        _14362 = texelFetch(PointShadowMap1, ivec3(_14300, _14305, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 2u)
                                                    {
                                                        _14362 = texelFetch(PointShadowMap2, ivec3(_14300, _14305, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14362 = texelFetch(PointShadowMap3, ivec3(_14300, _14305, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14379 = clamp(_10732, 0, _10720 - 1);
                                                int _14384 = clamp(clamp(_10744, 0, _10720 - 1) + _10748, _10748, _10752);
                                                float _14441;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 0u)
                                                    {
                                                        _14441 = texelFetch(PointShadowMap0, ivec3(_14379, _14384, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 1u)
                                                    {
                                                        _14441 = texelFetch(PointShadowMap1, ivec3(_14379, _14384, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 2u)
                                                    {
                                                        _14441 = texelFetch(PointShadowMap2, ivec3(_14379, _14384, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14441 = texelFetch(PointShadowMap3, ivec3(_14379, _14384, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14458 = clamp(_10732 + 1, 0, _10720 - 1);
                                                int _14463 = clamp(clamp(_10744, 0, _10720 - 1) + _10748, _10748, _10752);
                                                float _14520;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 0u)
                                                    {
                                                        _14520 = texelFetch(PointShadowMap0, ivec3(_14458, _14463, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 1u)
                                                    {
                                                        _14520 = texelFetch(PointShadowMap1, ivec3(_14458, _14463, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 2u)
                                                    {
                                                        _14520 = texelFetch(PointShadowMap2, ivec3(_14458, _14463, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14520 = texelFetch(PointShadowMap3, ivec3(_14458, _14463, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14548 = clamp(_10732 + (-1), 0, _10720 - 1);
                                                int _14553 = clamp(clamp(_10744 + 1, 0, _10720 - 1) + _10748, _10748, _10752);
                                                float _14610;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 0u)
                                                    {
                                                        _14610 = texelFetch(PointShadowMap0, ivec3(_14548, _14553, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 1u)
                                                    {
                                                        _14610 = texelFetch(PointShadowMap1, ivec3(_14548, _14553, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 2u)
                                                    {
                                                        _14610 = texelFetch(PointShadowMap2, ivec3(_14548, _14553, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14610 = texelFetch(PointShadowMap3, ivec3(_14548, _14553, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14627 = clamp(_10732, 0, _10720 - 1);
                                                int _14632 = clamp(clamp(_10744 + 1, 0, _10720 - 1) + _10748, _10748, _10752);
                                                float _14689;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 0u)
                                                    {
                                                        _14689 = texelFetch(PointShadowMap0, ivec3(_14627, _14632, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 1u)
                                                    {
                                                        _14689 = texelFetch(PointShadowMap1, ivec3(_14627, _14632, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 2u)
                                                    {
                                                        _14689 = texelFetch(PointShadowMap2, ivec3(_14627, _14632, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14689 = texelFetch(PointShadowMap3, ivec3(_14627, _14632, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14706 = clamp(_10732 + 1, 0, _10720 - 1);
                                                int _14711 = clamp(clamp(_10744 + 1, 0, _10720 - 1) + _10748, _10748, _10752);
                                                float _14768;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 0u)
                                                    {
                                                        _14768 = texelFetch(PointShadowMap0, ivec3(_14706, _14711, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 1u)
                                                    {
                                                        _14768 = texelFetch(PointShadowMap1, ivec3(_14706, _14711, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].shadowIndex == 2u)
                                                    {
                                                        _14768 = texelFetch(PointShadowMap2, ivec3(_14706, _14711, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14768 = texelFetch(PointShadowMap3, ivec3(_14706, _14711, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13016 = ((((((((float(_13012 >= (_10540.w - _10757)) + ((_14194 >= (_10540.w - _10757)) ? 2.0 : 0.0)) + float(_14275 >= (_10540.w - _10757))) + ((_14362 >= (_10540.w - _10757)) ? 2.0 : 0.0)) + ((_14441 >= (_10540.w - _10757)) ? 4.0 : 0.0)) + ((_14520 >= (_10540.w - _10757)) ? 2.0 : 0.0)) + float(_14610 >= (_10540.w - _10757))) + ((_14689 >= (_10540.w - _10757)) ? 2.0 : 0.0)) + float(_14768 >= (_10540.w - _10757))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13017 = _13016;
                                            break;
                                        } while(false);
                                        vec3 _5350 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5282]].intensity) * _10509) * (((_5165 > 0.001000000047497451305389404296875) && (_4784 > 0.5)) ? _13017 : 1.0);
                                        vec3 _13034;
                                        if (_5165 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _10959 = _5319 + (_12605 * _5171);
                                            float _10962 = dot(_10959, _10959);
                                            vec3 _10968 = _10959 * inversesqrt(_10962);
                                            bvec3 _10970 = bvec3(_10962 > 9.9999999392252902907785028219223e-09);
                                            _13034 = ((((_5350 * _12607) * _5162) * pow(clamp(dot(_4892, -vec3(_10970.x ? _10968.x : _5319.x, _10970.y ? _10968.y : _5319.y, _10970.z ? _10968.z : _5319.z)), 0.0, 1.0), max(_5174, 0.5))) * max(_5165, 0.0)) * exp(-max(_5168, 0.0));
                                        }
                                        else
                                        {
                                            _13034 = vec3(0.0);
                                        }
                                        float _10926 = dot(_12605, _5319);
                                        _13379 = _12931 + (_13034 + ((((_5350 * _12607) * _5162) * ((max(0.0, (_10926 + _5179) / (1.0 + _5179)) - max(0.0, _10926)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13379 = _12931;
                                    }
                                    _13378 = _13379;
                                }
                                else
                                {
                                    uint _5369 = LightIndexList_1._data[_5282] - _1664.ClusterGridData.numPointLights;
                                    vec3 _5396 = SpotLightsBuffer_1._data[_5369].position - i_worldPos;
                                    float _5398 = length(_5396);
                                    vec3 _5403 = _5396 / vec3(max(_5398, 9.9999997473787516355514526367188e-05));
                                    float _11002 = _5398 / SpotLightsBuffer_1._data[_5369].radius;
                                    float _11005 = _11002 * _11002;
                                    float _11010 = clamp(1.0 - (_11005 * _11005), 0.0, 1.0);
                                    float _11027 = clamp((dot(-_5403, SpotLightsBuffer_1._data[_5369].direction) * SpotLightsBuffer_1._data[_5369].spotScale) + SpotLightsBuffer_1._data[_5369].spotOffset, 0.0, 1.0);
                                    float _5419 = ((_11010 * _11010) / max(_5398 * _5398, 9.9999997473787516355514526367188e-05)) * (_11027 * _11027);
                                    vec3 _13380;
                                    if (_5419 > 0.0)
                                    {
                                        float _12975;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5369].flags & 8u) == 0u)
                                            {
                                                _12975 = 1.0;
                                                break;
                                            }
                                            float _12974;
                                            do
                                            {
                                                if (_4784 < 0.5)
                                                {
                                                    _12974 = 1.0;
                                                    break;
                                                }
                                                vec4 _12232 = _1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].posType;
                                                vec4 _12233 = _1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].params;
                                                _12234[0] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].vp[0u]);
                                                _12234[1] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].vp[1u]);
                                                _12234[2] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].vp[2u]);
                                                _12234[3] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].vp[3u]);
                                                _12234[4] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].vp[4u]);
                                                _12234[5] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].vp[5u]);
                                                float _11114 = length(i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].posType.xyz);
                                                float _11124 = dot(_12605, i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].posType.xyz) / max(_11114, 9.9999997473787516355514526367188e-05);
                                                vec3 _11142 = i_worldPos + (_12605 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11114) / _12233.z) * sqrt(clamp(1.0 - (_11124 * _11124), 0.0, 1.0)))));
                                                vec3 _11147 = _11142 - _1282.PointShadows[SpotLightsBuffer_1._data[_5369].shadowIndex].posType.xyz;
                                                vec3 _11058 = _11147;
                                                uint _12963;
                                                if (_12232.w < 0.5)
                                                {
                                                    vec3 _11060 = abs(_11147);
                                                    uint _12964;
                                                    if ((_11060.x >= _11060.y) && (_11060.x >= _11060.z))
                                                    {
                                                        _12964 = (_11058.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _12965;
                                                        if (_11060.y >= _11060.z)
                                                        {
                                                            _12965 = (_11058.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _12965 = (_11058.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _12964 = _12965;
                                                    }
                                                    _12963 = _12964;
                                                }
                                                else
                                                {
                                                    _12963 = 0u;
                                                }
                                                if (_12963 >= uint(_12233.y))
                                                {
                                                    _12974 = 1.0;
                                                    break;
                                                }
                                                vec4 _11061 = vec4(_11142, 1.0) * _12234[_12963];
                                                if (_11061.w <= _12233.x)
                                                {
                                                    _12974 = 1.0;
                                                    break;
                                                }
                                                float _11216 = _11061.x / _11061.w;
                                                float _11221 = _11061.y / _11061.w;
                                                if ((_12232.w >= 0.5) && ((abs(_11216) > 1.0) || (abs(_11221) > 1.0)))
                                                {
                                                    _12974 = 1.0;
                                                    break;
                                                }
                                                int _11241 = int(_12233.z);
                                                int _11253 = clamp(int(roundEven((((clamp(_11216, -1.0, 1.0) * 0.5) + 0.5) * float(_11241)) - 0.5)), 0, _11241 - 1);
                                                int _11265 = clamp(int(roundEven(((0.5 - (clamp(_11221, -1.0, 1.0) * 0.5)) * float(_11241)) - 0.5)), 0, _11241 - 1);
                                                int _11269 = int(_12963) * _11241;
                                                int _11273 = (_11269 + _11241) - 1;
                                                float _11278 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11061.w);
                                                int _11300 = clamp(_11253 + (-1), 0, _11241 - 1);
                                                int _11312 = clamp(clamp(_11265 + (-1), 0, _11241 - 1) + _11269, _11269, _11273);
                                                float _12970;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 0u)
                                                    {
                                                        _12970 = texelFetch(PointShadowMap0, ivec3(_11300, _11312, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 1u)
                                                    {
                                                        _12970 = texelFetch(PointShadowMap1, ivec3(_11300, _11312, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 2u)
                                                    {
                                                        _12970 = texelFetch(PointShadowMap2, ivec3(_11300, _11312, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12970 = texelFetch(PointShadowMap3, ivec3(_11300, _11312, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13474 = clamp(_11253, 0, _11241 - 1);
                                                int _13479 = clamp(clamp(_11265 + (-1), 0, _11241 - 1) + _11269, _11269, _11273);
                                                float _13536;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 0u)
                                                    {
                                                        _13536 = texelFetch(PointShadowMap0, ivec3(_13474, _13479, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 1u)
                                                    {
                                                        _13536 = texelFetch(PointShadowMap1, ivec3(_13474, _13479, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 2u)
                                                    {
                                                        _13536 = texelFetch(PointShadowMap2, ivec3(_13474, _13479, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13536 = texelFetch(PointShadowMap3, ivec3(_13474, _13479, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13555 = clamp(_11253 + 1, 0, _11241 - 1);
                                                int _13560 = clamp(clamp(_11265 + (-1), 0, _11241 - 1) + _11269, _11269, _11273);
                                                float _13617;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 0u)
                                                    {
                                                        _13617 = texelFetch(PointShadowMap0, ivec3(_13555, _13560, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 1u)
                                                    {
                                                        _13617 = texelFetch(PointShadowMap1, ivec3(_13555, _13560, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 2u)
                                                    {
                                                        _13617 = texelFetch(PointShadowMap2, ivec3(_13555, _13560, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13617 = texelFetch(PointShadowMap3, ivec3(_13555, _13560, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13642 = clamp(_11253 + (-1), 0, _11241 - 1);
                                                int _13647 = clamp(clamp(_11265, 0, _11241 - 1) + _11269, _11269, _11273);
                                                float _13704;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 0u)
                                                    {
                                                        _13704 = texelFetch(PointShadowMap0, ivec3(_13642, _13647, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 1u)
                                                    {
                                                        _13704 = texelFetch(PointShadowMap1, ivec3(_13642, _13647, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 2u)
                                                    {
                                                        _13704 = texelFetch(PointShadowMap2, ivec3(_13642, _13647, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13704 = texelFetch(PointShadowMap3, ivec3(_13642, _13647, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13721 = clamp(_11253, 0, _11241 - 1);
                                                int _13726 = clamp(clamp(_11265, 0, _11241 - 1) + _11269, _11269, _11273);
                                                float _13783;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 0u)
                                                    {
                                                        _13783 = texelFetch(PointShadowMap0, ivec3(_13721, _13726, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 1u)
                                                    {
                                                        _13783 = texelFetch(PointShadowMap1, ivec3(_13721, _13726, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 2u)
                                                    {
                                                        _13783 = texelFetch(PointShadowMap2, ivec3(_13721, _13726, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13783 = texelFetch(PointShadowMap3, ivec3(_13721, _13726, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13800 = clamp(_11253 + 1, 0, _11241 - 1);
                                                int _13805 = clamp(clamp(_11265, 0, _11241 - 1) + _11269, _11269, _11273);
                                                float _13862;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 0u)
                                                    {
                                                        _13862 = texelFetch(PointShadowMap0, ivec3(_13800, _13805, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 1u)
                                                    {
                                                        _13862 = texelFetch(PointShadowMap1, ivec3(_13800, _13805, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 2u)
                                                    {
                                                        _13862 = texelFetch(PointShadowMap2, ivec3(_13800, _13805, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13862 = texelFetch(PointShadowMap3, ivec3(_13800, _13805, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13890 = clamp(_11253 + (-1), 0, _11241 - 1);
                                                int _13895 = clamp(clamp(_11265 + 1, 0, _11241 - 1) + _11269, _11269, _11273);
                                                float _13952;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 0u)
                                                    {
                                                        _13952 = texelFetch(PointShadowMap0, ivec3(_13890, _13895, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 1u)
                                                    {
                                                        _13952 = texelFetch(PointShadowMap1, ivec3(_13890, _13895, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 2u)
                                                    {
                                                        _13952 = texelFetch(PointShadowMap2, ivec3(_13890, _13895, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13952 = texelFetch(PointShadowMap3, ivec3(_13890, _13895, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13969 = clamp(_11253, 0, _11241 - 1);
                                                int _13974 = clamp(clamp(_11265 + 1, 0, _11241 - 1) + _11269, _11269, _11273);
                                                float _14031;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 0u)
                                                    {
                                                        _14031 = texelFetch(PointShadowMap0, ivec3(_13969, _13974, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 1u)
                                                    {
                                                        _14031 = texelFetch(PointShadowMap1, ivec3(_13969, _13974, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 2u)
                                                    {
                                                        _14031 = texelFetch(PointShadowMap2, ivec3(_13969, _13974, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14031 = texelFetch(PointShadowMap3, ivec3(_13969, _13974, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14048 = clamp(_11253 + 1, 0, _11241 - 1);
                                                int _14053 = clamp(clamp(_11265 + 1, 0, _11241 - 1) + _11269, _11269, _11273);
                                                float _14110;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 0u)
                                                    {
                                                        _14110 = texelFetch(PointShadowMap0, ivec3(_14048, _14053, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 1u)
                                                    {
                                                        _14110 = texelFetch(PointShadowMap1, ivec3(_14048, _14053, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5369].shadowIndex == 2u)
                                                    {
                                                        _14110 = texelFetch(PointShadowMap2, ivec3(_14048, _14053, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14110 = texelFetch(PointShadowMap3, ivec3(_14048, _14053, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _12974 = ((((((((float(_12970 >= (_11061.w - _11278)) + ((_13536 >= (_11061.w - _11278)) ? 2.0 : 0.0)) + float(_13617 >= (_11061.w - _11278))) + ((_13704 >= (_11061.w - _11278)) ? 2.0 : 0.0)) + ((_13783 >= (_11061.w - _11278)) ? 4.0 : 0.0)) + ((_13862 >= (_11061.w - _11278)) ? 2.0 : 0.0)) + float(_13952 >= (_11061.w - _11278))) + ((_14031 >= (_11061.w - _11278)) ? 2.0 : 0.0)) + float(_14110 >= (_11061.w - _11278))) * 0.0625;
                                                break;
                                            } while(false);
                                            _12975 = _12974;
                                            break;
                                        } while(false);
                                        vec3 _5446 = ((SpotLightsBuffer_1._data[_5369].color * SpotLightsBuffer_1._data[_5369].intensity) * _5419) * (((_5165 > 0.001000000047497451305389404296875) && (_4784 > 0.5)) ? _12975 : 1.0);
                                        vec3 _12995;
                                        if (_5165 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11480 = _5403 + (_12605 * _5171);
                                            float _11483 = dot(_11480, _11480);
                                            vec3 _11489 = _11480 * inversesqrt(_11483);
                                            bvec3 _11491 = bvec3(_11483 > 9.9999999392252902907785028219223e-09);
                                            _12995 = ((((_5446 * _12607) * _5162) * pow(clamp(dot(_4892, -vec3(_11491.x ? _11489.x : _5403.x, _11491.y ? _11489.y : _5403.y, _11491.z ? _11489.z : _5403.z)), 0.0, 1.0), max(_5174, 0.5))) * max(_5165, 0.0)) * exp(-max(_5168, 0.0));
                                        }
                                        else
                                        {
                                            _12995 = vec3(0.0);
                                        }
                                        float _11447 = dot(_12605, _5403);
                                        _13380 = _12931 + (_12995 + ((((_5446 * _12607) * _5162) * ((max(0.0, (_11447 + _5179) / (1.0 + _5179)) - max(0.0, _11447)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13380 = _12931;
                                    }
                                    _13378 = _13380;
                                }
                            }
                            _13070 = _5088 + (_12931 * _5182);
                        }
                        else
                        {
                            _13070 = _5088;
                        }
                        _13069 = _13070;
                    }
                    else
                    {
                        _13069 = _5088;
                    }
                    _13068 = _13069;
                }
                _13067 = _13068;
            }
            else
            {
                vec3 _13071;
                if (((i_sssH.w > 0.5) || ((_4712 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5491 = -_1611.SunLight.direction;
                    bvec3 _5492 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _5501 = _1611.SunLight.color * _1611.SunLight.intensity;
                    bvec3 _5502 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _12801;
                    do
                    {
                        float _11535 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11535 <= 0.001000000047497451305389404296875)
                        {
                            _12801 = _5088;
                            break;
                        }
                        float _11549 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11568 = clamp(min(clamp((dot(_12605, vec3(_5492.x ? _5491.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5492.y ? _5491.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5492.z ? _5491.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11549) / (1.0 + _11549), 0.0, 1.0), clamp(dot(_5088, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12607 * vec3(_5502.x ? _5501.x : vec3(1.0).x, _5502.y ? _5501.y : vec3(1.0).y, _5502.z ? _5501.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11549 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11576 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11568 * 2.0));
                        vec3 _11583 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11568 - 0.5) * 2.0));
                        bvec3 _11584 = bvec3(_11568 < 0.5);
                        vec3 _11585 = vec3(_11584.x ? _11576.x : _11583.x, _11584.y ? _11576.y : _11583.y, _11584.z ? _11576.z : _11583.z);
                        _12801 = mix(_5088, _5088 * (_11585 / vec3(max(dot(_11585, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11535));
                        break;
                    } while(false);
                    _13071 = _12801;
                }
                else
                {
                    _13071 = _5088;
                }
                _13067 = _13071;
            }
            _13066 = _13067;
        }
        else
        {
            _13066 = _5088;
        }
        vec3 _5530 = _13066 + i_emissive;
        vec3 _13187;
        if (_4719 == 1)
        {
            _13187 = _12607 + i_emissive;
        }
        else
        {
            vec3 _13188;
            if (_4719 == 2)
            {
                vec3 _5547 = -_1611.SunLight.direction;
                bvec3 _5548 = bvec3(_1601.Globals.hasSun != 0u);
                vec3 _5549 = vec3(_5548.x ? _5547.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5548.y ? _5547.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5548.z ? _5547.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5557 = _1611.SunLight.color * _1611.SunLight.intensity;
                bvec3 _5558 = bvec3(_1601.Globals.hasSun != 0u);
                float _11620 = clamp(dot(_12605, normalize(_4892 + _5549)), 0.0, 1.0);
                float _11638 = ((_11620 * _11620) * (-0.999997437000274658203125)) + 1.0;
                _13188 = _5530 + ((vec3(_5558.x ? _5557.x : vec3(1.0).x, _5558.y ? _5557.y : vec3(1.0).y, _5558.z ? _5557.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11638) * _11638, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12605, _4892), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12605, _5549), 0.0, 1.0));
            }
            else
            {
                vec3 _13189;
                if (_4719 == 3)
                {
                    vec3 _11659 = reflect(-_4892, _12605);
                    vec3 _11690 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11659.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11699 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11659.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11700 = bvec3(_11659.y >= 0.0);
                    vec3 _11708 = mix(vec3(0.07999999821186065673828125), _12607, vec3(0.85000002384185791015625));
                    _13189 = (_5530 * 0.3499999940395355224609375) + ((vec3(_11700.x ? _11690.x : _11699.x, _11700.y ? _11690.y : _11699.y, _11700.z ? _11690.z : _11699.z) * (_11708 + ((vec3(1.0) - _11708) * pow(clamp(1.0 - clamp(dot(_12605, _4892), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4921 * 0.75)));
                }
                else
                {
                    vec3 _13190;
                    if (_4719 == 4)
                    {
                        _13190 = (_12607 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12605, _4892), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13191;
                        if (_4719 == 5)
                        {
                            vec3 _5602 = -_1611.SunLight.direction;
                            bvec3 _5603 = bvec3(_1601.Globals.hasSun != 0u);
                            vec3 _5604 = vec3(_5603.x ? _5602.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5603.y ? _5602.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5603.z ? _5602.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5612 = _1611.SunLight.color * _1611.SunLight.intensity;
                            bvec3 _5613 = bvec3(_1601.Globals.hasSun != 0u);
                            vec3 _5614 = vec3(_5613.x ? _5612.x : vec3(1.0).x, _5613.y ? _5612.y : vec3(1.0).y, _5613.z ? _5612.z : vec3(1.0).z);
                            float _11762 = dot(_12605, _5604);
                            _13191 = ((((_12607 * _5614) * ((_11762 > 0.550000011920928955078125) ? 1.0 : ((_11762 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5614 * ((step(0.959999978542327880859375, clamp(dot(_12605, normalize(_4892 + _5604)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12605, _4892), 0.0, 1.0)) * 0.25)))) * _4941) + i_emissive;
                        }
                        else
                        {
                            vec3 _13192;
                            if (_4719 == 6)
                            {
                                vec3 _11811 = _12607 * 2.2000000476837158203125;
                                bvec3 _11812 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13192 = vec3(_11812.x ? i_emissive.x : _11811.x, _11812.y ? i_emissive.y : _11811.y, _11812.z ? i_emissive.z : _11811.z);
                            }
                            else
                            {
                                _13192 = _5530;
                            }
                            _13191 = _13192;
                        }
                        _13190 = _13191;
                    }
                    _13189 = _13190;
                }
                _13188 = _13189;
            }
            _13187 = _13188;
        }
        float _13204;
        if ((_4712 & 8388608u) != 0u)
        {
            _13204 = i_baseColor.w * _12604;
        }
        else
        {
            _13204 = i_baseColor.w;
        }
        vec3 _13202;
        if (_4724 > 0.0040000001899898052215576171875)
        {
            vec3 _5657 = -_1611.SunLight.direction;
            bvec3 _5658 = bvec3(_1601.Globals.hasSun != 0u);
            vec3 _5659 = vec3(_5658.x ? _5657.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5658.y ? _5657.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5658.z ? _5657.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5667 = _1611.SunLight.color * _1611.SunLight.intensity;
            bvec3 _5668 = bvec3(_1601.Globals.hasSun != 0u);
            float _11833 = clamp(dot(_12605, normalize(_4892 + _5659)), 0.0, 1.0);
            float _11851 = ((_11833 * _11833) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11872 = reflect(-_4892, _12605);
            vec3 _11903 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11872.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11912 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11872.y * (-2.5), 0.0, 1.0)));
            bvec3 _11913 = bvec3(_11872.y >= 0.0);
            _13202 = _13187 + ((((vec3(_5668.x ? _5667.x : vec3(1.0).x, _5668.y ? _5667.y : vec3(1.0).y, _5668.z ? _5667.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11851) * _11851, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12605, _4892), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12605, _5659), 0.0, 1.0)) + ((((vec3(_11913.x ? _11903.x : _11912.x, _11913.y ? _11903.y : _11912.y, _11913.z ? _11903.z : _11912.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12605, _4892), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4946, 5.0)))) * 0.550000011920928955078125)) * _4724);
        }
        else
        {
            _13202 = _13187;
        }
        vec3 _13205;
        float _13215;
        if (_4729 > 0.0040000001899898052215576171875)
        {
            float _5703 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4946, 5.0));
            vec3 _11943 = reflect(-_4892, _12605);
            vec3 _11974 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11943.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11983 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11943.y * (-2.5), 0.0, 1.0)));
            bvec3 _11984 = bvec3(_11943.y >= 0.0);
            vec3 _11992 = mix(vec3(0.07999999821186065673828125), mix(_12607, vec3(1.0), vec3(_5703)), vec3(0.85000002384185791015625));
            _13215 = mix(_13204, clamp((_5703 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4729);
            _13205 = mix(_13202, (((vec3(_11984.x ? _11974.x : _11983.x, _11984.y ? _11974.y : _11983.y, _11984.z ? _11974.z : _11983.z) * (_11992 + ((vec3(1.0) - _11992) * pow(clamp(1.0 - clamp(dot(_12605, _4892), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4921 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13202 * 0.3499999940395355224609375), vec3(_4729));
        }
        else
        {
            _13215 = _13204;
            _13205 = _13202;
        }
        vec3 _13207;
        if (i_fogParams.z > 0.0)
        {
            _13207 = mix(_13205, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13207 = _13205;
        }
        vec3 _13209;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13208;
            if (_1601.Globals.hasSun != 0u)
            {
                _13208 = mix(i_aerialColor.xyz, _1611.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4892, -_1611.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13208 = i_aerialColor.xyz;
            }
            _13209 = mix(_13207, _13208, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13209 = _13207;
        }
        if (_4719 == 1)
        {
            vec3 _12021 = clamp(_13209, vec3(0.0), vec3(1.0));
            _13218 = vec4(mix(pow((_12021 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12021 * vec3(0.077399380505084991455078125), step(_12021, vec3(0.040449999272823333740234375))), _13215);
            break;
        }
        uint _5849 = (_1601.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13211;
        do
        {
            if (_5849 == 1u)
            {
                vec3 _12066 = max(_13209, vec3(0.0));
                vec3 _12084 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12066), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12066), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12066)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12111 = _12084 * _12084;
                vec3 _12114 = _12111 * _12111;
                vec3 _12139 = (((((((_12114 * 15.5) * _12111) - ((_12114 * 40.1399993896484375) * _12084)) + (_12114 * 31.95999908447265625)) - ((_12111 * 6.868000030517578125) * _12084)) + (_12111 * 0.4298000037670135498046875)) + (_12084 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12097 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12139), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12139), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12139)), vec3(0.0), vec3(1.0));
                _13211 = mix(vec3(0.0), pow(max(_12097, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12097));
                break;
            }
            if (_5849 == 2u)
            {
                vec3 _13210;
                do
                {
                    vec3 _12152 = max(_13209, vec3(0.0));
                    vec3 _12142 = _12152;
                    float _12160 = min(_12142.x, min(_12142.y, _12142.z));
                    _12142 = _12152 - vec3((_12160 < 0.07999999821186065673828125) ? (_12160 - ((6.25 * _12160) * _12160)) : 0.039999999105930328369140625);
                    float _12175 = _12142.x;
                    float _12177 = _12142.y;
                    float _12179 = _12142.z;
                    float _12181 = max(_12175, max(_12177, _12179));
                    if (_12181 < 0.7599999904632568359375)
                    {
                        _13210 = _12142;
                        break;
                    }
                    float _12191 = 1.0 - (0.057599999010562896728515625 / (_12181 + (-0.519999980926513671875)));
                    vec3 _12195 = _12142;
                    vec3 _12196 = _12195 * (_12191 / _12181);
                    _12142 = _12196;
                    _13210 = mix(_12196, vec3(_12191), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12181 - _12191)) + 1.0))));
                    break;
                } while(false);
                _13211 = _13210;
                break;
            }
            _13211 = clamp((_13209 * ((_13209 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13209 * ((_13209 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13218 = vec4(_13211, _13215);
        break;
    } while(false);
    _entryPointOutput = _13218;
}

