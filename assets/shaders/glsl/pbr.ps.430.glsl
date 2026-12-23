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
    vec4 _13221;
    do
    {
        vec2 _4698 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4701 = dFdx(i_worldPos);
        vec3 _4704 = dFdy(i_worldPos);
        vec2 _4706 = dFdx(_4698);
        vec2 _4441 = _4706;
        vec2 _4708 = dFdy(_4698);
        vec2 _4442 = _4708;
        uint _4715 = uint(max(i_texInfo.z, 0.0));
        int _4722 = int((_4715 >> 1u) & 15u);
        float _4727 = float((_4715 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4732 = float((_4715 >> 12u) & 127u) * 0.0078740157186985015869140625;
        float _12607;
        vec3 _12610;
        if ((_4715 & 1u) != 0u)
        {
            vec4 _4754 = textureGrad(AlbedoMap, _4698, _4706, _4708);
            vec4 _4454 = _4754;
            _12610 = i_baseColor.xyz * _4754.xyz;
            _12607 = _4454.w;
        }
        else
        {
            _12610 = i_baseColor.xyz;
            _12607 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12607) < i_normalInfo.y))
        {
            discard;
        }
        uint _4784 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4787 = float(_4784 & 1u);
        uint _4790 = (_4784 >> 1u) & 63u;
        vec3 _4793 = normalize(i_normal);
        vec3 _12608;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _4804 = textureGrad(NormalMap, _4698, _4706, _4708);
            vec4 _4461 = _4804;
            vec2 _4809 = (_4804.xy * 2.0) - vec2(1.0);
            vec2 _4462 = _4809;
            vec3 _4464 = vec3(_4462.x, -_4462.y, (_4461.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4809, _4809))) : ((_4461.z * 2.0) - 1.0));
            vec3 _4833 = cross(_4704, _4793);
            vec3 _4836 = cross(_4793, _4701);
            vec3 _4845 = (_4833 * _4441.x) + (_4836 * _4442.x);
            vec3 _4854 = (_4833 * _4441.y) + (_4836 * _4442.y);
            float _4863 = inversesqrt(max(max(dot(_4845, _4845), dot(_4854, _4854)), 9.9999999600419720025001879548654e-13));
            _12608 = normalize(mix(_4793, normalize(((_4845 * (_4464.x * _4863)) + (_4854 * (_4464.y * _4863))) + (_4793 * _4464.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12608 = _4793;
        }
        vec3 _4895 = normalize(i_toCam);
        vec3 _4902 = dFdx(_12608);
        vec3 _4904 = dFdy(_12608);
        float _4924 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4902, _4902) + dot(_4904, _4904))), 0.0, 1.0)), 0.04500000178813934326171875);
        vec4 _4943 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        float _4944 = _4943.x;
        float _4949 = max(dot(_12608, _4895), 9.9999997473787516355514526367188e-05);
        vec3 _4953 = mix(vec3(0.039999999105930328369140625), _12610, vec3(i_material.x));
        vec2 _5880 = (clamp(vec2(clamp(_4949, 0.0, 1.0), clamp(_4924, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _5882 = ivec2(_5880);
        ivec2 _5866 = _5882;
        ivec2 _5886 = min((_5882 + ivec2(1)), ivec2(31));
        ivec2 _5867 = _5886;
        vec2 _5868 = _5880 - vec2(_5882);
        vec2 _4478 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_5882, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5867.x, _5866.y, 0).xy, 0).xy), vec2(_5868.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_5866.x, _5867.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5886, 0).xy, 0).xy), vec2(_5868.x)), vec2(_5868.y));
        vec3 _4965 = (_4953 * _4478.x) + vec3(_4478.y);
        float _4973 = 1.0 - clamp(_4478.x + _4478.y, 0.0, 1.0);
        vec3 _4980 = _4953 + ((vec3(1.0) - _4953) * vec3(0.0476190485060214996337890625));
        vec3 _4995 = _4965 + (((_4965 * _4980) * _4973) / max(vec3(1.0) - (_4980 * _4973), vec3(9.9999997473787516355514526367188e-05)));
        float _5973 = _4924 * _4924;
        float _5976 = clamp(1.0 - _5973, 0.0, 1.0);
        vec4 _5037 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4490 = _5037;
        vec3 _4492 = _12608;
        vec3 _6067 = (((((((_1881.Ibl.sh[0].xyz + (_1881.Ibl.sh[1].xyz * _4492.y)) + (_1881.Ibl.sh[2].xyz * _4492.z)) + (_1881.Ibl.sh[3].xyz * _4492.x)) + (_1881.Ibl.sh[4].xyz * (_4492.x * _4492.y))) + (_1881.Ibl.sh[5].xyz * (_4492.y * _4492.z))) + (_1881.Ibl.sh[6].xyz * (((3.0 * _4492.z) * _4492.z) - 1.0))) + (_1881.Ibl.sh[7].xyz * (_4492.x * _4492.z))) + (_1881.Ibl.sh[8].xyz * ((_4492.x * _4492.x) - (_4492.y * _4492.y)));
        vec3 _4494 = normalize(mix(_12608, (_12608 * (2.0 * dot(_12608, _4895))) - _4895, vec3(_5976 * (sqrt(_5976) + _5973))));
        vec3 _6154 = (((((((_1881.Ibl.sh[0].xyz + (_1881.Ibl.sh[1].xyz * _4494.y)) + (_1881.Ibl.sh[2].xyz * _4494.z)) + (_1881.Ibl.sh[3].xyz * _4494.x)) + (_1881.Ibl.sh[4].xyz * (_4494.x * _4494.y))) + (_1881.Ibl.sh[5].xyz * (_4494.y * _4494.z))) + (_1881.Ibl.sh[6].xyz * (((3.0 * _4494.z) * _4494.z) - 1.0))) + (_1881.Ibl.sh[7].xyz * (_4494.x * _4494.z))) + (_1881.Ibl.sh[8].xyz * ((_4494.x * _4494.x) - (_4494.y * _4494.y)));
        vec3 _12719;
        if (_1601.Globals.hasSun != 0u)
        {
            vec3 _12611;
            do
            {
                float _6446 = clamp(dot(_12608, -_1611.SunLight.direction), 0.0, 1.0);
                if (_6446 <= 0.0)
                {
                    _12611 = vec3(0.0);
                    break;
                }
                vec3 _6455 = normalize(_4895 - _1611.SunLight.direction);
                float _6461 = max(dot(_12608, _4895), 9.9999997473787516355514526367188e-05);
                float _6466 = clamp(dot(_12608, _6455), 0.0, 1.0);
                vec3 _6477 = mix(vec3(0.039999999105930328369140625), _12610, vec3(i_material.x));
                float _6521 = clamp(1.0 - clamp(dot(_4895, _6455), 0.0, 1.0), 0.0, 1.0);
                float _6524 = _6521 * _6521;
                vec3 _6535 = _6477 + ((vec3(1.0) - _6477) * ((_6524 * _6524) * _6521));
                float _6543 = max(_4924, 0.04500000178813934326171875);
                float _6546 = _6543 * _6543;
                float _6549 = _6546 * _6546;
                float _6557 = max(((_6466 * _6466) * (_6549 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6571 = max(_4924, 0.04500000178813934326171875);
                float _6578 = ((_6571 * _6571) * _6571) * _6571;
                _12611 = ((((((vec3(1.0) - _6535) * (1.0 - i_material.x)) * _12610) * vec3(0.3183098733425140380859375)) + (_6535 * ((_6549 / ((3.1415927410125732421875 * _6557) * _6557)) * (0.5 / max((_6446 * sqrt(((_6461 * _6461) * (1.0 - _6578)) + _6578)) + (_6461 * sqrt(((_6446 * _6446) * (1.0 - _6578)) + _6578)), 9.9999997473787516355514526367188e-06))))) * (_1611.SunLight.color * _1611.SunLight.intensity)) * _6446;
                break;
            } while(false);
            vec3 _12690;
            if ((_4787 > 0.5) && any(greaterThan(_12611, vec3(0.0))))
            {
                float _12665;
                do
                {
                    if (i_sunFromRt > 0.5)
                    {
                        _12665 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12664;
                    do
                    {
                        uint _12612;
                        _12612 = 0u;
                        uint _6669;
                        for (; (_12612 < _771.Csm.cascadeCount) && (i_viewDepth > _771.Csm.cascades[_12612].splitFar); _12612 = _6669)
                        {
                            _6669 = _12612 + uint(1);
                        }
                        if (_12612 >= _771.Csm.cascadeCount)
                        {
                            _12664 = 1.0;
                            break;
                        }
                        float _12632;
                        do
                        {
                            vec4 _6803 = vec4(i_worldPos + (_12608 * (_771.Csm.normalBias * _771.Csm.cascades[_12612].texelWorldSize)), 1.0) * _771.Csm.cascades[_12612].viewProj;
                            vec3 _6744 = _6803.xyz;
                            if (any(greaterThan(abs(_6803.xy), vec2(1.0))) || (_6744.z > 1.0))
                            {
                                _12632 = 1.0;
                                break;
                            }
                            float _6823 = _6744.z - (_771.Csm.depthBias / _771.Csm.cascades[_12612].depthRange);
                            vec2 _6836 = vec2((_6744.x * 0.5) + 0.5, 0.5 - (_6744.y * 0.5)) * _771.Csm.shadowMapSize;
                            int _6839 = int(_771.Csm.shadowMapSize) - 1;
                            vec2 _6842 = _6836 - vec2(0.5);
                            float _12623;
                            if (_771.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6850 = floor(_6836);
                                vec2 _6752 = _6842 - _6850;
                                float _6753[3] = float[]((0.5 * (0.5 - _6752.x)) * (0.5 - _6752.x), 0.75 - (_6752.x * _6752.x), (0.5 * (0.5 + _6752.x)) * (0.5 + _6752.x));
                                float _6754[3] = float[]((0.5 * (0.5 - _6752.y)) * (0.5 - _6752.y), 0.75 - (_6752.y * _6752.y), (0.5 * (0.5 + _6752.y)) * (0.5 + _6752.y));
                                ivec2 _6920 = clamp(ivec2(_6850) + ivec2(-1), ivec2(0), ivec2(_6839));
                                float _12628;
                                do
                                {
                                    if (_12612 == 0u)
                                    {
                                        _12628 = texelFetch(CsmMap0, ivec3(_6920, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 1u)
                                    {
                                        _12628 = texelFetch(CsmMap1, ivec3(_6920, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 2u)
                                    {
                                        _12628 = texelFetch(CsmMap2, ivec3(_6920, 0).xy, 0).x;
                                        break;
                                    }
                                    _12628 = texelFetch(CsmMap3, ivec3(_6920, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18856 = clamp(ivec2(_6850) + ivec2(0, -1), ivec2(0), ivec2(_6839));
                                float _18917;
                                do
                                {
                                    if (_12612 == 0u)
                                    {
                                        _18917 = texelFetch(CsmMap0, ivec3(_18856, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 1u)
                                    {
                                        _18917 = texelFetch(CsmMap1, ivec3(_18856, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 2u)
                                    {
                                        _18917 = texelFetch(CsmMap2, ivec3(_18856, 0).xy, 0).x;
                                        break;
                                    }
                                    _18917 = texelFetch(CsmMap3, ivec3(_18856, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18936 = clamp(ivec2(_6850) + ivec2(1, -1), ivec2(0), ivec2(_6839));
                                float _18997;
                                do
                                {
                                    if (_12612 == 0u)
                                    {
                                        _18997 = texelFetch(CsmMap0, ivec3(_18936, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 1u)
                                    {
                                        _18997 = texelFetch(CsmMap1, ivec3(_18936, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 2u)
                                    {
                                        _18997 = texelFetch(CsmMap2, ivec3(_18936, 0).xy, 0).x;
                                        break;
                                    }
                                    _18997 = texelFetch(CsmMap3, ivec3(_18936, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19020 = clamp(ivec2(_6850) + ivec2(-1, 0), ivec2(0), ivec2(_6839));
                                float _19081;
                                do
                                {
                                    if (_12612 == 0u)
                                    {
                                        _19081 = texelFetch(CsmMap0, ivec3(_19020, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 1u)
                                    {
                                        _19081 = texelFetch(CsmMap1, ivec3(_19020, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 2u)
                                    {
                                        _19081 = texelFetch(CsmMap2, ivec3(_19020, 0).xy, 0).x;
                                        break;
                                    }
                                    _19081 = texelFetch(CsmMap3, ivec3(_19020, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19098 = clamp(ivec2(_6850), ivec2(0), ivec2(_6839));
                                float _19159;
                                do
                                {
                                    if (_12612 == 0u)
                                    {
                                        _19159 = texelFetch(CsmMap0, ivec3(_19098, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 1u)
                                    {
                                        _19159 = texelFetch(CsmMap1, ivec3(_19098, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 2u)
                                    {
                                        _19159 = texelFetch(CsmMap2, ivec3(_19098, 0).xy, 0).x;
                                        break;
                                    }
                                    _19159 = texelFetch(CsmMap3, ivec3(_19098, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19176 = clamp(ivec2(_6850) + ivec2(1, 0), ivec2(0), ivec2(_6839));
                                float _19237;
                                do
                                {
                                    if (_12612 == 0u)
                                    {
                                        _19237 = texelFetch(CsmMap0, ivec3(_19176, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 1u)
                                    {
                                        _19237 = texelFetch(CsmMap1, ivec3(_19176, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 2u)
                                    {
                                        _19237 = texelFetch(CsmMap2, ivec3(_19176, 0).xy, 0).x;
                                        break;
                                    }
                                    _19237 = texelFetch(CsmMap3, ivec3(_19176, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19263 = clamp(ivec2(_6850) + ivec2(-1, 1), ivec2(0), ivec2(_6839));
                                float _19324;
                                do
                                {
                                    if (_12612 == 0u)
                                    {
                                        _19324 = texelFetch(CsmMap0, ivec3(_19263, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 1u)
                                    {
                                        _19324 = texelFetch(CsmMap1, ivec3(_19263, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 2u)
                                    {
                                        _19324 = texelFetch(CsmMap2, ivec3(_19263, 0).xy, 0).x;
                                        break;
                                    }
                                    _19324 = texelFetch(CsmMap3, ivec3(_19263, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19341 = clamp(ivec2(_6850) + ivec2(0, 1), ivec2(0), ivec2(_6839));
                                float _19402;
                                do
                                {
                                    if (_12612 == 0u)
                                    {
                                        _19402 = texelFetch(CsmMap0, ivec3(_19341, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 1u)
                                    {
                                        _19402 = texelFetch(CsmMap1, ivec3(_19341, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 2u)
                                    {
                                        _19402 = texelFetch(CsmMap2, ivec3(_19341, 0).xy, 0).x;
                                        break;
                                    }
                                    _19402 = texelFetch(CsmMap3, ivec3(_19341, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19419 = clamp(ivec2(_6850) + ivec2(1), ivec2(0), ivec2(_6839));
                                float _19480;
                                do
                                {
                                    if (_12612 == 0u)
                                    {
                                        _19480 = texelFetch(CsmMap0, ivec3(_19419, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 1u)
                                    {
                                        _19480 = texelFetch(CsmMap1, ivec3(_19419, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12612 == 2u)
                                    {
                                        _19480 = texelFetch(CsmMap2, ivec3(_19419, 0).xy, 0).x;
                                        break;
                                    }
                                    _19480 = texelFetch(CsmMap3, ivec3(_19419, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19484 = (((((((((_6753[0] * _6754[0]) * float(_6823 <= _12628)) + ((_6753[1] * _6754[0]) * float(_6823 <= _18917))) + ((_6753[2] * _6754[0]) * float(_6823 <= _18997))) + ((_6753[0] * _6754[1]) * float(_6823 <= _19081))) + ((_6753[1] * _6754[1]) * float(_6823 <= _19159))) + ((_6753[2] * _6754[1]) * float(_6823 <= _19237))) + ((_6753[0] * _6754[2]) * float(_6823 <= _19324))) + ((_6753[1] * _6754[2]) * float(_6823 <= _19402))) + ((_6753[2] * _6754[2]) * float(_6823 <= _19480));
                                _12623 = _19484;
                            }
                            else
                            {
                                float _12625;
                                if (_771.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _6951 = floor(_6842);
                                    vec2 _6761 = _6842 - _6951;
                                    ivec2 _6973 = clamp(ivec2(_6951), ivec2(0), ivec2(_6839));
                                    float _12617;
                                    do
                                    {
                                        if (_12612 == 0u)
                                        {
                                            _12617 = texelFetch(CsmMap0, ivec3(_6973, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 1u)
                                        {
                                            _12617 = texelFetch(CsmMap1, ivec3(_6973, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 2u)
                                        {
                                            _12617 = texelFetch(CsmMap2, ivec3(_6973, 0).xy, 0).x;
                                            break;
                                        }
                                        _12617 = texelFetch(CsmMap3, ivec3(_6973, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19500 = clamp(ivec2(_6951) + ivec2(1, 0), ivec2(0), ivec2(_6839));
                                    float _19571;
                                    do
                                    {
                                        if (_12612 == 0u)
                                        {
                                            _19571 = texelFetch(CsmMap0, ivec3(_19500, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 1u)
                                        {
                                            _19571 = texelFetch(CsmMap1, ivec3(_19500, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 2u)
                                        {
                                            _19571 = texelFetch(CsmMap2, ivec3(_19500, 0).xy, 0).x;
                                            break;
                                        }
                                        _19571 = texelFetch(CsmMap3, ivec3(_19500, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19592 = clamp(ivec2(_6951) + ivec2(0, 1), ivec2(0), ivec2(_6839));
                                    float _19663;
                                    do
                                    {
                                        if (_12612 == 0u)
                                        {
                                            _19663 = texelFetch(CsmMap0, ivec3(_19592, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 1u)
                                        {
                                            _19663 = texelFetch(CsmMap1, ivec3(_19592, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 2u)
                                        {
                                            _19663 = texelFetch(CsmMap2, ivec3(_19592, 0).xy, 0).x;
                                            break;
                                        }
                                        _19663 = texelFetch(CsmMap3, ivec3(_19592, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19678 = clamp(ivec2(_6951) + ivec2(1), ivec2(0), ivec2(_6839));
                                    float _19749;
                                    do
                                    {
                                        if (_12612 == 0u)
                                        {
                                            _19749 = texelFetch(CsmMap0, ivec3(_19678, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 1u)
                                        {
                                            _19749 = texelFetch(CsmMap1, ivec3(_19678, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 2u)
                                        {
                                            _19749 = texelFetch(CsmMap2, ivec3(_19678, 0).xy, 0).x;
                                            break;
                                        }
                                        _19749 = texelFetch(CsmMap3, ivec3(_19678, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12625 = (((((1.0 - _6761.x) * (1.0 - _6761.y)) * float(_6823 <= _12617)) + ((_6761.x * (1.0 - _6761.y)) * float(_6823 <= _19571))) + (((1.0 - _6761.x) * _6761.y) * float(_6823 <= _19663))) + ((_6761.x * _6761.y) * float(_6823 <= _19749));
                                }
                                else
                                {
                                    ivec2 _7015 = clamp(ivec2(floor(_6836)), ivec2(0), ivec2(_6839));
                                    float _12613;
                                    do
                                    {
                                        if (_12612 == 0u)
                                        {
                                            _12613 = texelFetch(CsmMap0, ivec3(_7015, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 1u)
                                        {
                                            _12613 = texelFetch(CsmMap1, ivec3(_7015, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12612 == 2u)
                                        {
                                            _12613 = texelFetch(CsmMap2, ivec3(_7015, 0).xy, 0).x;
                                            break;
                                        }
                                        _12613 = texelFetch(CsmMap3, ivec3(_7015, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12625 = float(_6823 <= _12613);
                                }
                                _12623 = _12625;
                            }
                            _12632 = _12623;
                            break;
                        } while(false);
                        float _6702 = _771.Csm.blendFraction * (_771.Csm.cascades[_12612].splitFar - _771.Csm.cascades[_12612].splitNear);
                        float _12663;
                        if ((((_12612 + 1u) < _771.Csm.cascadeCount) && (_6702 > 0.0)) && (i_viewDepth > (_771.Csm.cascades[_12612].splitFar - _6702)))
                        {
                            uint _6730 = _12612 + 1u;
                            float _12662;
                            do
                            {
                                vec4 _7303 = vec4(i_worldPos + (_12608 * (_771.Csm.normalBias * _771.Csm.cascades[_6730].texelWorldSize)), 1.0) * _771.Csm.cascades[_6730].viewProj;
                                vec3 _7244 = _7303.xyz;
                                if (any(greaterThan(abs(_7303.xy), vec2(1.0))) || (_7244.z > 1.0))
                                {
                                    _12662 = 1.0;
                                    break;
                                }
                                float _7323 = _7244.z - (_771.Csm.depthBias / _771.Csm.cascades[_6730].depthRange);
                                vec2 _7336 = vec2((_7244.x * 0.5) + 0.5, 0.5 - (_7244.y * 0.5)) * _771.Csm.shadowMapSize;
                                int _7339 = int(_771.Csm.shadowMapSize) - 1;
                                vec2 _7342 = _7336 - vec2(0.5);
                                float _12653;
                                if (_771.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7350 = floor(_7336);
                                    vec2 _7252 = _7342 - _7350;
                                    float _7253[3] = float[]((0.5 * (0.5 - _7252.x)) * (0.5 - _7252.x), 0.75 - (_7252.x * _7252.x), (0.5 * (0.5 + _7252.x)) * (0.5 + _7252.x));
                                    float _7254[3] = float[]((0.5 * (0.5 - _7252.y)) * (0.5 - _7252.y), 0.75 - (_7252.y * _7252.y), (0.5 * (0.5 + _7252.y)) * (0.5 + _7252.y));
                                    ivec2 _7420 = clamp(ivec2(_7350) + ivec2(-1), ivec2(0), ivec2(_7339));
                                    float _12658;
                                    do
                                    {
                                        if (_6730 == 0u)
                                        {
                                            _12658 = texelFetch(CsmMap0, ivec3(_7420, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 1u)
                                        {
                                            _12658 = texelFetch(CsmMap1, ivec3(_7420, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 2u)
                                        {
                                            _12658 = texelFetch(CsmMap2, ivec3(_7420, 0).xy, 0).x;
                                            break;
                                        }
                                        _12658 = texelFetch(CsmMap3, ivec3(_7420, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _17941 = clamp(ivec2(_7350) + ivec2(0, -1), ivec2(0), ivec2(_7339));
                                    float _18002;
                                    do
                                    {
                                        if (_6730 == 0u)
                                        {
                                            _18002 = texelFetch(CsmMap0, ivec3(_17941, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 1u)
                                        {
                                            _18002 = texelFetch(CsmMap1, ivec3(_17941, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 2u)
                                        {
                                            _18002 = texelFetch(CsmMap2, ivec3(_17941, 0).xy, 0).x;
                                            break;
                                        }
                                        _18002 = texelFetch(CsmMap3, ivec3(_17941, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18021 = clamp(ivec2(_7350) + ivec2(1, -1), ivec2(0), ivec2(_7339));
                                    float _18082;
                                    do
                                    {
                                        if (_6730 == 0u)
                                        {
                                            _18082 = texelFetch(CsmMap0, ivec3(_18021, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 1u)
                                        {
                                            _18082 = texelFetch(CsmMap1, ivec3(_18021, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 2u)
                                        {
                                            _18082 = texelFetch(CsmMap2, ivec3(_18021, 0).xy, 0).x;
                                            break;
                                        }
                                        _18082 = texelFetch(CsmMap3, ivec3(_18021, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18105 = clamp(ivec2(_7350) + ivec2(-1, 0), ivec2(0), ivec2(_7339));
                                    float _18166;
                                    do
                                    {
                                        if (_6730 == 0u)
                                        {
                                            _18166 = texelFetch(CsmMap0, ivec3(_18105, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 1u)
                                        {
                                            _18166 = texelFetch(CsmMap1, ivec3(_18105, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 2u)
                                        {
                                            _18166 = texelFetch(CsmMap2, ivec3(_18105, 0).xy, 0).x;
                                            break;
                                        }
                                        _18166 = texelFetch(CsmMap3, ivec3(_18105, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18183 = clamp(ivec2(_7350), ivec2(0), ivec2(_7339));
                                    float _18244;
                                    do
                                    {
                                        if (_6730 == 0u)
                                        {
                                            _18244 = texelFetch(CsmMap0, ivec3(_18183, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 1u)
                                        {
                                            _18244 = texelFetch(CsmMap1, ivec3(_18183, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 2u)
                                        {
                                            _18244 = texelFetch(CsmMap2, ivec3(_18183, 0).xy, 0).x;
                                            break;
                                        }
                                        _18244 = texelFetch(CsmMap3, ivec3(_18183, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18261 = clamp(ivec2(_7350) + ivec2(1, 0), ivec2(0), ivec2(_7339));
                                    float _18322;
                                    do
                                    {
                                        if (_6730 == 0u)
                                        {
                                            _18322 = texelFetch(CsmMap0, ivec3(_18261, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 1u)
                                        {
                                            _18322 = texelFetch(CsmMap1, ivec3(_18261, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 2u)
                                        {
                                            _18322 = texelFetch(CsmMap2, ivec3(_18261, 0).xy, 0).x;
                                            break;
                                        }
                                        _18322 = texelFetch(CsmMap3, ivec3(_18261, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18348 = clamp(ivec2(_7350) + ivec2(-1, 1), ivec2(0), ivec2(_7339));
                                    float _18409;
                                    do
                                    {
                                        if (_6730 == 0u)
                                        {
                                            _18409 = texelFetch(CsmMap0, ivec3(_18348, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 1u)
                                        {
                                            _18409 = texelFetch(CsmMap1, ivec3(_18348, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 2u)
                                        {
                                            _18409 = texelFetch(CsmMap2, ivec3(_18348, 0).xy, 0).x;
                                            break;
                                        }
                                        _18409 = texelFetch(CsmMap3, ivec3(_18348, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18426 = clamp(ivec2(_7350) + ivec2(0, 1), ivec2(0), ivec2(_7339));
                                    float _18487;
                                    do
                                    {
                                        if (_6730 == 0u)
                                        {
                                            _18487 = texelFetch(CsmMap0, ivec3(_18426, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 1u)
                                        {
                                            _18487 = texelFetch(CsmMap1, ivec3(_18426, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 2u)
                                        {
                                            _18487 = texelFetch(CsmMap2, ivec3(_18426, 0).xy, 0).x;
                                            break;
                                        }
                                        _18487 = texelFetch(CsmMap3, ivec3(_18426, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18504 = clamp(ivec2(_7350) + ivec2(1), ivec2(0), ivec2(_7339));
                                    float _18565;
                                    do
                                    {
                                        if (_6730 == 0u)
                                        {
                                            _18565 = texelFetch(CsmMap0, ivec3(_18504, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 1u)
                                        {
                                            _18565 = texelFetch(CsmMap1, ivec3(_18504, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6730 == 2u)
                                        {
                                            _18565 = texelFetch(CsmMap2, ivec3(_18504, 0).xy, 0).x;
                                            break;
                                        }
                                        _18565 = texelFetch(CsmMap3, ivec3(_18504, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18569 = (((((((((_7253[0] * _7254[0]) * float(_7323 <= _12658)) + ((_7253[1] * _7254[0]) * float(_7323 <= _18002))) + ((_7253[2] * _7254[0]) * float(_7323 <= _18082))) + ((_7253[0] * _7254[1]) * float(_7323 <= _18166))) + ((_7253[1] * _7254[1]) * float(_7323 <= _18244))) + ((_7253[2] * _7254[1]) * float(_7323 <= _18322))) + ((_7253[0] * _7254[2]) * float(_7323 <= _18409))) + ((_7253[1] * _7254[2]) * float(_7323 <= _18487))) + ((_7253[2] * _7254[2]) * float(_7323 <= _18565));
                                    _12653 = _18569;
                                }
                                else
                                {
                                    float _12655;
                                    if (_771.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7451 = floor(_7342);
                                        vec2 _7261 = _7342 - _7451;
                                        ivec2 _7473 = clamp(ivec2(_7451), ivec2(0), ivec2(_7339));
                                        float _12647;
                                        do
                                        {
                                            if (_6730 == 0u)
                                            {
                                                _12647 = texelFetch(CsmMap0, ivec3(_7473, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 1u)
                                            {
                                                _12647 = texelFetch(CsmMap1, ivec3(_7473, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 2u)
                                            {
                                                _12647 = texelFetch(CsmMap2, ivec3(_7473, 0).xy, 0).x;
                                                break;
                                            }
                                            _12647 = texelFetch(CsmMap3, ivec3(_7473, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18585 = clamp(ivec2(_7451) + ivec2(1, 0), ivec2(0), ivec2(_7339));
                                        float _18656;
                                        do
                                        {
                                            if (_6730 == 0u)
                                            {
                                                _18656 = texelFetch(CsmMap0, ivec3(_18585, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 1u)
                                            {
                                                _18656 = texelFetch(CsmMap1, ivec3(_18585, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 2u)
                                            {
                                                _18656 = texelFetch(CsmMap2, ivec3(_18585, 0).xy, 0).x;
                                                break;
                                            }
                                            _18656 = texelFetch(CsmMap3, ivec3(_18585, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18677 = clamp(ivec2(_7451) + ivec2(0, 1), ivec2(0), ivec2(_7339));
                                        float _18748;
                                        do
                                        {
                                            if (_6730 == 0u)
                                            {
                                                _18748 = texelFetch(CsmMap0, ivec3(_18677, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 1u)
                                            {
                                                _18748 = texelFetch(CsmMap1, ivec3(_18677, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 2u)
                                            {
                                                _18748 = texelFetch(CsmMap2, ivec3(_18677, 0).xy, 0).x;
                                                break;
                                            }
                                            _18748 = texelFetch(CsmMap3, ivec3(_18677, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18763 = clamp(ivec2(_7451) + ivec2(1), ivec2(0), ivec2(_7339));
                                        float _18834;
                                        do
                                        {
                                            if (_6730 == 0u)
                                            {
                                                _18834 = texelFetch(CsmMap0, ivec3(_18763, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 1u)
                                            {
                                                _18834 = texelFetch(CsmMap1, ivec3(_18763, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 2u)
                                            {
                                                _18834 = texelFetch(CsmMap2, ivec3(_18763, 0).xy, 0).x;
                                                break;
                                            }
                                            _18834 = texelFetch(CsmMap3, ivec3(_18763, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12655 = (((((1.0 - _7261.x) * (1.0 - _7261.y)) * float(_7323 <= _12647)) + ((_7261.x * (1.0 - _7261.y)) * float(_7323 <= _18656))) + (((1.0 - _7261.x) * _7261.y) * float(_7323 <= _18748))) + ((_7261.x * _7261.y) * float(_7323 <= _18834));
                                    }
                                    else
                                    {
                                        ivec2 _7515 = clamp(ivec2(floor(_7336)), ivec2(0), ivec2(_7339));
                                        float _12643;
                                        do
                                        {
                                            if (_6730 == 0u)
                                            {
                                                _12643 = texelFetch(CsmMap0, ivec3(_7515, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 1u)
                                            {
                                                _12643 = texelFetch(CsmMap1, ivec3(_7515, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6730 == 2u)
                                            {
                                                _12643 = texelFetch(CsmMap2, ivec3(_7515, 0).xy, 0).x;
                                                break;
                                            }
                                            _12643 = texelFetch(CsmMap3, ivec3(_7515, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12655 = float(_7323 <= _12643);
                                    }
                                    _12653 = _12655;
                                }
                                _12662 = _12653;
                                break;
                            } while(false);
                            _12663 = mix(_12632, _12662, clamp((i_viewDepth - (_771.Csm.cascades[_12612].splitFar - _6702)) / _6702, 0.0, 1.0));
                        }
                        else
                        {
                            _12663 = _12632;
                        }
                        _12664 = _12663;
                        break;
                    } while(false);
                    _12665 = _12664;
                    break;
                } while(false);
                _12690 = _12611 * _12665;
            }
            else
            {
                _12690 = _12611;
            }
            _12719 = _12690;
        }
        else
        {
            _12719 = vec3(0.0);
        }
        uvec3 _7744 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1664.ClusterGridData.tileSizePx)), uvec2(_1664.ClusterGridData.gridX - 1u, _1664.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1664.ClusterGridData.zNear)) * _1664.ClusterGridData.sliceScale) + _1664.ClusterGridData.sliceBias), 0.0, float(_1664.ClusterGridData.gridZ - 1u))));
        uint _7810 = (_7744.x + (_7744.y * _1664.ClusterGridData.gridX)) + ((_7744.z * _1664.ClusterGridData.gridX) * _1664.ClusterGridData.gridY);
        vec3 _12718;
        _12718 = _12719;
        mat4 _12287[6];
        mat4 _12307[6];
        vec3 _13313;
        for (uint _12717 = 0u; _12717 < LightGrid_1._data[_7810].count; _12718 = _13313, _12717++)
        {
            uint _6295 = LightGrid_1._data[_7810].offset + _12717;
            if (LightIndexList_1._data[_6295] < _1664.ClusterGridData.numPointLights)
            {
                vec3 _7825 = PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].position - i_worldPos;
                float _7827 = length(_7825);
                vec3 _7832 = _7825 / vec3(max(_7827, 9.9999997473787516355514526367188e-05));
                float _7854 = _7827 / PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].radius;
                float _7857 = _7854 * _7854;
                float _7862 = clamp(1.0 - (_7857 * _7857), 0.0, 1.0);
                vec3 _13255;
                do
                {
                    float _7897 = clamp(dot(_12608, _7832), 0.0, 1.0);
                    if (_7897 <= 0.0)
                    {
                        _13255 = vec3(0.0);
                        break;
                    }
                    vec3 _7906 = normalize(_4895 + _7832);
                    float _7912 = max(dot(_12608, _4895), 9.9999997473787516355514526367188e-05);
                    float _7917 = clamp(dot(_12608, _7906), 0.0, 1.0);
                    vec3 _7928 = mix(vec3(0.039999999105930328369140625), _12610, vec3(i_material.x));
                    float _7972 = clamp(1.0 - clamp(dot(_4895, _7906), 0.0, 1.0), 0.0, 1.0);
                    float _7975 = _7972 * _7972;
                    vec3 _7986 = _7928 + ((vec3(1.0) - _7928) * ((_7975 * _7975) * _7972));
                    float _7994 = max(_4924, 0.04500000178813934326171875);
                    float _7997 = _7994 * _7994;
                    float _8000 = _7997 * _7997;
                    float _8008 = max(((_7917 * _7917) * (_8000 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8022 = max(_4924, 0.04500000178813934326171875);
                    float _8029 = ((_8022 * _8022) * _8022) * _8022;
                    _13255 = ((((((vec3(1.0) - _7986) * (1.0 - i_material.x)) * _12610) * vec3(0.3183098733425140380859375)) + (_7986 * ((_8000 / ((3.1415927410125732421875 * _8008) * _8008)) * (0.5 / max((_7897 * sqrt(((_7912 * _7912) * (1.0 - _8029)) + _8029)) + (_7912 * sqrt(((_7897 * _7897) * (1.0 - _8029)) + _8029)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].intensity) * ((_7862 * _7862) / max(_7827 * _7827, 9.9999997473787516355514526367188e-05)))) * _7897;
                    break;
                } while(false);
                vec3 _13277;
                if (any(greaterThan(_13255, vec3(0.0))))
                {
                    float _13268;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].flags & 8u) == 0u)
                        {
                            _13268 = 1.0;
                            break;
                        }
                        float _13267;
                        do
                        {
                            if (_4787 < 0.5)
                            {
                                _13267 = 1.0;
                                break;
                            }
                            vec4 _12305 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].posType;
                            vec4 _12306 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].params;
                            _12307[0] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].vp[0u]);
                            _12307[1] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].vp[1u]);
                            _12307[2] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].vp[2u]);
                            _12307[3] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].vp[3u]);
                            _12307[4] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].vp[4u]);
                            _12307[5] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].vp[5u]);
                            float _8140 = length(i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].posType.xyz);
                            float _8150 = dot(_12608, i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].posType.xyz) / max(_8140, 9.9999997473787516355514526367188e-05);
                            vec3 _8168 = i_worldPos + (_12608 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8140) / _12306.z) * sqrt(clamp(1.0 - (_8150 * _8150), 0.0, 1.0)))));
                            vec3 _8173 = _8168 - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex].posType.xyz;
                            vec3 _8084 = _8173;
                            uint _13256;
                            if (_12305.w < 0.5)
                            {
                                vec3 _8086 = abs(_8173);
                                uint _13257;
                                if ((_8086.x >= _8086.y) && (_8086.x >= _8086.z))
                                {
                                    _13257 = (_8084.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13258;
                                    if (_8086.y >= _8086.z)
                                    {
                                        _13258 = (_8084.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13258 = (_8084.z > 0.0) ? 4u : 5u;
                                    }
                                    _13257 = _13258;
                                }
                                _13256 = _13257;
                            }
                            else
                            {
                                _13256 = 0u;
                            }
                            if (_13256 >= uint(_12306.y))
                            {
                                _13267 = 1.0;
                                break;
                            }
                            vec4 _8087 = vec4(_8168, 1.0) * _12307[_13256];
                            if (_8087.w <= _12306.x)
                            {
                                _13267 = 1.0;
                                break;
                            }
                            float _8242 = _8087.x / _8087.w;
                            float _8247 = _8087.y / _8087.w;
                            if ((_12305.w >= 0.5) && ((abs(_8242) > 1.0) || (abs(_8247) > 1.0)))
                            {
                                _13267 = 1.0;
                                break;
                            }
                            int _8267 = int(_12306.z);
                            int _8279 = clamp(int(roundEven((((clamp(_8242, -1.0, 1.0) * 0.5) + 0.5) * float(_8267)) - 0.5)), 0, _8267 - 1);
                            int _8291 = clamp(int(roundEven(((0.5 - (clamp(_8247, -1.0, 1.0) * 0.5)) * float(_8267)) - 0.5)), 0, _8267 - 1);
                            int _8295 = int(_13256) * _8267;
                            int _8299 = (_8295 + _8267) - 1;
                            float _8304 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8087.w);
                            int _8326 = clamp(_8279 + (-1), 0, _8267 - 1);
                            int _8338 = clamp(clamp(_8291 + (-1), 0, _8267 - 1) + _8295, _8295, _8299);
                            float _13263;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 0u)
                                {
                                    _13263 = texelFetch(PointShadowMap0, ivec3(_8326, _8338, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 1u)
                                {
                                    _13263 = texelFetch(PointShadowMap1, ivec3(_8326, _8338, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 2u)
                                {
                                    _13263 = texelFetch(PointShadowMap2, ivec3(_8326, _8338, 0).xy, 0).x;
                                    break;
                                }
                                _13263 = texelFetch(PointShadowMap3, ivec3(_8326, _8338, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17281 = clamp(_8279, 0, _8267 - 1);
                            int _17286 = clamp(clamp(_8291 + (-1), 0, _8267 - 1) + _8295, _8295, _8299);
                            float _17343;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 0u)
                                {
                                    _17343 = texelFetch(PointShadowMap0, ivec3(_17281, _17286, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 1u)
                                {
                                    _17343 = texelFetch(PointShadowMap1, ivec3(_17281, _17286, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 2u)
                                {
                                    _17343 = texelFetch(PointShadowMap2, ivec3(_17281, _17286, 0).xy, 0).x;
                                    break;
                                }
                                _17343 = texelFetch(PointShadowMap3, ivec3(_17281, _17286, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17362 = clamp(_8279 + 1, 0, _8267 - 1);
                            int _17367 = clamp(clamp(_8291 + (-1), 0, _8267 - 1) + _8295, _8295, _8299);
                            float _17424;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 0u)
                                {
                                    _17424 = texelFetch(PointShadowMap0, ivec3(_17362, _17367, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 1u)
                                {
                                    _17424 = texelFetch(PointShadowMap1, ivec3(_17362, _17367, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 2u)
                                {
                                    _17424 = texelFetch(PointShadowMap2, ivec3(_17362, _17367, 0).xy, 0).x;
                                    break;
                                }
                                _17424 = texelFetch(PointShadowMap3, ivec3(_17362, _17367, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17449 = clamp(_8279 + (-1), 0, _8267 - 1);
                            int _17454 = clamp(clamp(_8291, 0, _8267 - 1) + _8295, _8295, _8299);
                            float _17511;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 0u)
                                {
                                    _17511 = texelFetch(PointShadowMap0, ivec3(_17449, _17454, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 1u)
                                {
                                    _17511 = texelFetch(PointShadowMap1, ivec3(_17449, _17454, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 2u)
                                {
                                    _17511 = texelFetch(PointShadowMap2, ivec3(_17449, _17454, 0).xy, 0).x;
                                    break;
                                }
                                _17511 = texelFetch(PointShadowMap3, ivec3(_17449, _17454, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17528 = clamp(_8279, 0, _8267 - 1);
                            int _17533 = clamp(clamp(_8291, 0, _8267 - 1) + _8295, _8295, _8299);
                            float _17590;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 0u)
                                {
                                    _17590 = texelFetch(PointShadowMap0, ivec3(_17528, _17533, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 1u)
                                {
                                    _17590 = texelFetch(PointShadowMap1, ivec3(_17528, _17533, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 2u)
                                {
                                    _17590 = texelFetch(PointShadowMap2, ivec3(_17528, _17533, 0).xy, 0).x;
                                    break;
                                }
                                _17590 = texelFetch(PointShadowMap3, ivec3(_17528, _17533, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17607 = clamp(_8279 + 1, 0, _8267 - 1);
                            int _17612 = clamp(clamp(_8291, 0, _8267 - 1) + _8295, _8295, _8299);
                            float _17669;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 0u)
                                {
                                    _17669 = texelFetch(PointShadowMap0, ivec3(_17607, _17612, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 1u)
                                {
                                    _17669 = texelFetch(PointShadowMap1, ivec3(_17607, _17612, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 2u)
                                {
                                    _17669 = texelFetch(PointShadowMap2, ivec3(_17607, _17612, 0).xy, 0).x;
                                    break;
                                }
                                _17669 = texelFetch(PointShadowMap3, ivec3(_17607, _17612, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17697 = clamp(_8279 + (-1), 0, _8267 - 1);
                            int _17702 = clamp(clamp(_8291 + 1, 0, _8267 - 1) + _8295, _8295, _8299);
                            float _17759;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 0u)
                                {
                                    _17759 = texelFetch(PointShadowMap0, ivec3(_17697, _17702, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 1u)
                                {
                                    _17759 = texelFetch(PointShadowMap1, ivec3(_17697, _17702, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 2u)
                                {
                                    _17759 = texelFetch(PointShadowMap2, ivec3(_17697, _17702, 0).xy, 0).x;
                                    break;
                                }
                                _17759 = texelFetch(PointShadowMap3, ivec3(_17697, _17702, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17776 = clamp(_8279, 0, _8267 - 1);
                            int _17781 = clamp(clamp(_8291 + 1, 0, _8267 - 1) + _8295, _8295, _8299);
                            float _17838;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 0u)
                                {
                                    _17838 = texelFetch(PointShadowMap0, ivec3(_17776, _17781, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 1u)
                                {
                                    _17838 = texelFetch(PointShadowMap1, ivec3(_17776, _17781, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 2u)
                                {
                                    _17838 = texelFetch(PointShadowMap2, ivec3(_17776, _17781, 0).xy, 0).x;
                                    break;
                                }
                                _17838 = texelFetch(PointShadowMap3, ivec3(_17776, _17781, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17855 = clamp(_8279 + 1, 0, _8267 - 1);
                            int _17860 = clamp(clamp(_8291 + 1, 0, _8267 - 1) + _8295, _8295, _8299);
                            float _17917;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 0u)
                                {
                                    _17917 = texelFetch(PointShadowMap0, ivec3(_17855, _17860, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 1u)
                                {
                                    _17917 = texelFetch(PointShadowMap1, ivec3(_17855, _17860, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6295]].shadowIndex == 2u)
                                {
                                    _17917 = texelFetch(PointShadowMap2, ivec3(_17855, _17860, 0).xy, 0).x;
                                    break;
                                }
                                _17917 = texelFetch(PointShadowMap3, ivec3(_17855, _17860, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13267 = ((((((((float(_13263 >= (_8087.w - _8304)) + ((_17343 >= (_8087.w - _8304)) ? 2.0 : 0.0)) + float(_17424 >= (_8087.w - _8304))) + ((_17511 >= (_8087.w - _8304)) ? 2.0 : 0.0)) + ((_17590 >= (_8087.w - _8304)) ? 4.0 : 0.0)) + ((_17669 >= (_8087.w - _8304)) ? 2.0 : 0.0)) + float(_17759 >= (_8087.w - _8304))) + ((_17838 >= (_8087.w - _8304)) ? 2.0 : 0.0)) + float(_17917 >= (_8087.w - _8304))) * 0.0625;
                            break;
                        } while(false);
                        _13268 = _13267;
                        break;
                    } while(false);
                    _13277 = _13255 * _13268;
                }
                else
                {
                    _13277 = _13255;
                }
                _13313 = _12718 + _13277;
            }
            else
            {
                uint _6348 = LightIndexList_1._data[_6295] - _1664.ClusterGridData.numPointLights;
                vec3 _8457 = SpotLightsBuffer_1._data[_6348].position - i_worldPos;
                float _8459 = length(_8457);
                vec3 _8464 = _8457 / vec3(max(_8459, 9.9999997473787516355514526367188e-05));
                float _8498 = _8459 / SpotLightsBuffer_1._data[_6348].radius;
                float _8501 = _8498 * _8498;
                float _8506 = clamp(1.0 - (_8501 * _8501), 0.0, 1.0);
                float _8523 = clamp((dot(-_8464, SpotLightsBuffer_1._data[_6348].direction) * SpotLightsBuffer_1._data[_6348].spotScale) + SpotLightsBuffer_1._data[_6348].spotOffset, 0.0, 1.0);
                vec3 _13222;
                do
                {
                    float _8553 = clamp(dot(_12608, _8464), 0.0, 1.0);
                    if (_8553 <= 0.0)
                    {
                        _13222 = vec3(0.0);
                        break;
                    }
                    vec3 _8562 = normalize(_4895 + _8464);
                    float _8568 = max(dot(_12608, _4895), 9.9999997473787516355514526367188e-05);
                    float _8573 = clamp(dot(_12608, _8562), 0.0, 1.0);
                    vec3 _8584 = mix(vec3(0.039999999105930328369140625), _12610, vec3(i_material.x));
                    float _8628 = clamp(1.0 - clamp(dot(_4895, _8562), 0.0, 1.0), 0.0, 1.0);
                    float _8631 = _8628 * _8628;
                    vec3 _8642 = _8584 + ((vec3(1.0) - _8584) * ((_8631 * _8631) * _8628));
                    float _8650 = max(_4924, 0.04500000178813934326171875);
                    float _8653 = _8650 * _8650;
                    float _8656 = _8653 * _8653;
                    float _8664 = max(((_8573 * _8573) * (_8656 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8678 = max(_4924, 0.04500000178813934326171875);
                    float _8685 = ((_8678 * _8678) * _8678) * _8678;
                    _13222 = ((((((vec3(1.0) - _8642) * (1.0 - i_material.x)) * _12610) * vec3(0.3183098733425140380859375)) + (_8642 * ((_8656 / ((3.1415927410125732421875 * _8664) * _8664)) * (0.5 / max((_8553 * sqrt(((_8568 * _8568) * (1.0 - _8685)) + _8685)) + (_8568 * sqrt(((_8553 * _8553) * (1.0 - _8685)) + _8685)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6348].color * SpotLightsBuffer_1._data[_6348].intensity) * (((_8506 * _8506) / max(_8459 * _8459, 9.9999997473787516355514526367188e-05)) * (_8523 * _8523)))) * _8553;
                    break;
                } while(false);
                vec3 _13244;
                if (any(greaterThan(_13222, vec3(0.0))))
                {
                    uint _6383 = LightIndexList_1._data[_6295] - _1664.ClusterGridData.numPointLights;
                    float _13235;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6295] - _1664.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13235 = 1.0;
                            break;
                        }
                        float _13234;
                        do
                        {
                            if (_4787 < 0.5)
                            {
                                _13234 = 1.0;
                                break;
                            }
                            vec4 _12285 = _1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].posType;
                            vec4 _12286 = _1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].params;
                            _12287[0] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].vp[0u]);
                            _12287[1] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].vp[1u]);
                            _12287[2] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].vp[2u]);
                            _12287[3] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].vp[3u]);
                            _12287[4] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].vp[4u]);
                            _12287[5] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].vp[5u]);
                            float _8796 = length(i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].posType.xyz);
                            float _8806 = dot(_12608, i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].posType.xyz) / max(_8796, 9.9999997473787516355514526367188e-05);
                            vec3 _8824 = i_worldPos + (_12608 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8796) / _12286.z) * sqrt(clamp(1.0 - (_8806 * _8806), 0.0, 1.0)))));
                            vec3 _8829 = _8824 - _1282.PointShadows[SpotLightsBuffer_1._data[_6383].shadowIndex].posType.xyz;
                            vec3 _8740 = _8829;
                            uint _13223;
                            if (_12285.w < 0.5)
                            {
                                vec3 _8742 = abs(_8829);
                                uint _13224;
                                if ((_8742.x >= _8742.y) && (_8742.x >= _8742.z))
                                {
                                    _13224 = (_8740.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13225;
                                    if (_8742.y >= _8742.z)
                                    {
                                        _13225 = (_8740.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13225 = (_8740.z > 0.0) ? 4u : 5u;
                                    }
                                    _13224 = _13225;
                                }
                                _13223 = _13224;
                            }
                            else
                            {
                                _13223 = 0u;
                            }
                            if (_13223 >= uint(_12286.y))
                            {
                                _13234 = 1.0;
                                break;
                            }
                            vec4 _8743 = vec4(_8824, 1.0) * _12287[_13223];
                            if (_8743.w <= _12286.x)
                            {
                                _13234 = 1.0;
                                break;
                            }
                            float _8898 = _8743.x / _8743.w;
                            float _8903 = _8743.y / _8743.w;
                            if ((_12285.w >= 0.5) && ((abs(_8898) > 1.0) || (abs(_8903) > 1.0)))
                            {
                                _13234 = 1.0;
                                break;
                            }
                            int _8923 = int(_12286.z);
                            int _8935 = clamp(int(roundEven((((clamp(_8898, -1.0, 1.0) * 0.5) + 0.5) * float(_8923)) - 0.5)), 0, _8923 - 1);
                            int _8947 = clamp(int(roundEven(((0.5 - (clamp(_8903, -1.0, 1.0) * 0.5)) * float(_8923)) - 0.5)), 0, _8923 - 1);
                            int _8951 = int(_13223) * _8923;
                            int _8955 = (_8951 + _8923) - 1;
                            float _8960 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8743.w);
                            int _8982 = clamp(_8935 + (-1), 0, _8923 - 1);
                            int _8994 = clamp(clamp(_8947 + (-1), 0, _8923 - 1) + _8951, _8951, _8955);
                            float _13230;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 0u)
                                {
                                    _13230 = texelFetch(PointShadowMap0, ivec3(_8982, _8994, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 1u)
                                {
                                    _13230 = texelFetch(PointShadowMap1, ivec3(_8982, _8994, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 2u)
                                {
                                    _13230 = texelFetch(PointShadowMap2, ivec3(_8982, _8994, 0).xy, 0).x;
                                    break;
                                }
                                _13230 = texelFetch(PointShadowMap3, ivec3(_8982, _8994, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16623 = clamp(_8935, 0, _8923 - 1);
                            int _16628 = clamp(clamp(_8947 + (-1), 0, _8923 - 1) + _8951, _8951, _8955);
                            float _16685;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 0u)
                                {
                                    _16685 = texelFetch(PointShadowMap0, ivec3(_16623, _16628, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 1u)
                                {
                                    _16685 = texelFetch(PointShadowMap1, ivec3(_16623, _16628, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 2u)
                                {
                                    _16685 = texelFetch(PointShadowMap2, ivec3(_16623, _16628, 0).xy, 0).x;
                                    break;
                                }
                                _16685 = texelFetch(PointShadowMap3, ivec3(_16623, _16628, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16704 = clamp(_8935 + 1, 0, _8923 - 1);
                            int _16709 = clamp(clamp(_8947 + (-1), 0, _8923 - 1) + _8951, _8951, _8955);
                            float _16766;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 0u)
                                {
                                    _16766 = texelFetch(PointShadowMap0, ivec3(_16704, _16709, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 1u)
                                {
                                    _16766 = texelFetch(PointShadowMap1, ivec3(_16704, _16709, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 2u)
                                {
                                    _16766 = texelFetch(PointShadowMap2, ivec3(_16704, _16709, 0).xy, 0).x;
                                    break;
                                }
                                _16766 = texelFetch(PointShadowMap3, ivec3(_16704, _16709, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16791 = clamp(_8935 + (-1), 0, _8923 - 1);
                            int _16796 = clamp(clamp(_8947, 0, _8923 - 1) + _8951, _8951, _8955);
                            float _16853;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 0u)
                                {
                                    _16853 = texelFetch(PointShadowMap0, ivec3(_16791, _16796, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 1u)
                                {
                                    _16853 = texelFetch(PointShadowMap1, ivec3(_16791, _16796, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 2u)
                                {
                                    _16853 = texelFetch(PointShadowMap2, ivec3(_16791, _16796, 0).xy, 0).x;
                                    break;
                                }
                                _16853 = texelFetch(PointShadowMap3, ivec3(_16791, _16796, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16870 = clamp(_8935, 0, _8923 - 1);
                            int _16875 = clamp(clamp(_8947, 0, _8923 - 1) + _8951, _8951, _8955);
                            float _16932;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 0u)
                                {
                                    _16932 = texelFetch(PointShadowMap0, ivec3(_16870, _16875, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 1u)
                                {
                                    _16932 = texelFetch(PointShadowMap1, ivec3(_16870, _16875, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 2u)
                                {
                                    _16932 = texelFetch(PointShadowMap2, ivec3(_16870, _16875, 0).xy, 0).x;
                                    break;
                                }
                                _16932 = texelFetch(PointShadowMap3, ivec3(_16870, _16875, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16949 = clamp(_8935 + 1, 0, _8923 - 1);
                            int _16954 = clamp(clamp(_8947, 0, _8923 - 1) + _8951, _8951, _8955);
                            float _17011;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 0u)
                                {
                                    _17011 = texelFetch(PointShadowMap0, ivec3(_16949, _16954, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 1u)
                                {
                                    _17011 = texelFetch(PointShadowMap1, ivec3(_16949, _16954, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 2u)
                                {
                                    _17011 = texelFetch(PointShadowMap2, ivec3(_16949, _16954, 0).xy, 0).x;
                                    break;
                                }
                                _17011 = texelFetch(PointShadowMap3, ivec3(_16949, _16954, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17039 = clamp(_8935 + (-1), 0, _8923 - 1);
                            int _17044 = clamp(clamp(_8947 + 1, 0, _8923 - 1) + _8951, _8951, _8955);
                            float _17101;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 0u)
                                {
                                    _17101 = texelFetch(PointShadowMap0, ivec3(_17039, _17044, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 1u)
                                {
                                    _17101 = texelFetch(PointShadowMap1, ivec3(_17039, _17044, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 2u)
                                {
                                    _17101 = texelFetch(PointShadowMap2, ivec3(_17039, _17044, 0).xy, 0).x;
                                    break;
                                }
                                _17101 = texelFetch(PointShadowMap3, ivec3(_17039, _17044, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17118 = clamp(_8935, 0, _8923 - 1);
                            int _17123 = clamp(clamp(_8947 + 1, 0, _8923 - 1) + _8951, _8951, _8955);
                            float _17180;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 0u)
                                {
                                    _17180 = texelFetch(PointShadowMap0, ivec3(_17118, _17123, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 1u)
                                {
                                    _17180 = texelFetch(PointShadowMap1, ivec3(_17118, _17123, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 2u)
                                {
                                    _17180 = texelFetch(PointShadowMap2, ivec3(_17118, _17123, 0).xy, 0).x;
                                    break;
                                }
                                _17180 = texelFetch(PointShadowMap3, ivec3(_17118, _17123, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17197 = clamp(_8935 + 1, 0, _8923 - 1);
                            int _17202 = clamp(clamp(_8947 + 1, 0, _8923 - 1) + _8951, _8951, _8955);
                            float _17259;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 0u)
                                {
                                    _17259 = texelFetch(PointShadowMap0, ivec3(_17197, _17202, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 1u)
                                {
                                    _17259 = texelFetch(PointShadowMap1, ivec3(_17197, _17202, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6383].shadowIndex == 2u)
                                {
                                    _17259 = texelFetch(PointShadowMap2, ivec3(_17197, _17202, 0).xy, 0).x;
                                    break;
                                }
                                _17259 = texelFetch(PointShadowMap3, ivec3(_17197, _17202, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13234 = ((((((((float(_13230 >= (_8743.w - _8960)) + ((_16685 >= (_8743.w - _8960)) ? 2.0 : 0.0)) + float(_16766 >= (_8743.w - _8960))) + ((_16853 >= (_8743.w - _8960)) ? 2.0 : 0.0)) + ((_16932 >= (_8743.w - _8960)) ? 4.0 : 0.0)) + ((_17011 >= (_8743.w - _8960)) ? 2.0 : 0.0)) + float(_17101 >= (_8743.w - _8960))) + ((_17180 >= (_8743.w - _8960)) ? 2.0 : 0.0)) + float(_17259 >= (_8743.w - _8960))) * 0.0625;
                            break;
                        } while(false);
                        _13235 = _13234;
                        break;
                    } while(false);
                    _13244 = _13222 * _13235;
                }
                else
                {
                    _13244 = _13222;
                }
                _13313 = _12718 + _13244;
            }
        }
        vec3 _5091 = (((((max(vec3(1.0) - _4995, vec3(0.0)) * (1.0 - i_material.x)) * _12610) * mix(max(_6067, vec3(0.0)) * _1881.Ibl.intensity, _5037.xyz, vec3(_4490.w))) * _4944) + ((_4995 * mix(max(_6154, vec3(0.0)) * _1881.Ibl.intensity, _5037.xyz, vec3(_4490.w))) * clamp((pow(_4949 + _4944, exp2(((-16.0) * _4924) - 1.0)) - 1.0) + _4944, 0.0, 1.0))) + _12718;
        vec3 _13069;
        if (_4722 == 0)
        {
            vec3 _13070;
            if (_4790 > 0u)
            {
                vec4 _12429 = SssProfiles_1._data[_4790].p0;
                vec4 _12430 = SssProfiles_1._data[_4790].p1;
                vec4 _12431 = SssProfiles_1._data[_4790].p2;
                vec4 _12432 = SssProfiles_1._data[_4790].p3;
                vec3 _13071;
                if ((_12429.x > 1.5) && (_12432.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5124 = -_1611.SunLight.direction;
                    bvec3 _5125 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _5134 = _1611.SunLight.color * _1611.SunLight.intensity;
                    bvec3 _5135 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _13068;
                    do
                    {
                        float _9114 = clamp(_12432.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9114 <= 0.001000000047497451305389404296875)
                        {
                            _13068 = _5091;
                            break;
                        }
                        float _9128 = clamp(_12431.w, 0.0, 1.0);
                        float _9147 = clamp(min(clamp((dot(_12608, vec3(_5125.x ? _5124.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5125.y ? _5124.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5125.z ? _5124.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9128) / (1.0 + _9128), 0.0, 1.0), clamp(dot(_5091, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12610 * vec3(_5135.x ? _5134.x : vec3(1.0).x, _5135.y ? _5134.y : vec3(1.0).y, _5135.z ? _5134.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9128 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9155 = mix(SssProfiles_1._data[_4790].p2.xyz, SssProfiles_1._data[_4790].p3.xyz, vec3(_9147 * 2.0));
                        vec3 _9162 = mix(SssProfiles_1._data[_4790].p3.xyz, SssProfiles_1._data[_4790].p4.xyz, vec3((_9147 - 0.5) * 2.0));
                        bvec3 _9163 = bvec3(_9147 < 0.5);
                        vec3 _9164 = vec3(_9163.x ? _9155.x : _9162.x, _9163.y ? _9155.y : _9162.y, _9163.z ? _9155.z : _9162.z);
                        _13068 = mix(_5091, _5091 * (_9164 / vec3(max(dot(_9164, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9114));
                        break;
                    } while(false);
                    _13071 = _13068;
                }
                else
                {
                    vec3 _13072;
                    if (_12429.x > 0.5)
                    {
                        vec3 _5165 = max(SssProfiles_1._data[_4790].p1.xyz, vec3(0.0));
                        float _5168 = max(_12429.z, 0.0);
                        float _5171 = max(_12429.w, 0.00999999977648258209228515625);
                        float _5174 = clamp(_12430.w, 0.0, 1.0);
                        float _5177 = max(_12431.w, 0.5);
                        float _5182 = clamp(_12429.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5185 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13073;
                        if (_5185 > 0.001000000047497451305389404296875)
                        {
                            vec3 _12935;
                            if (_1601.Globals.hasSun != 0u)
                            {
                                float _12858;
                                do
                                {
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12858 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12857;
                                    do
                                    {
                                        uint _12805;
                                        _12805 = 0u;
                                        uint _9244;
                                        for (; (_12805 < _771.Csm.cascadeCount) && (i_viewDepth > _771.Csm.cascades[_12805].splitFar); _12805 = _9244)
                                        {
                                            _9244 = _12805 + uint(1);
                                        }
                                        if (_12805 >= _771.Csm.cascadeCount)
                                        {
                                            _12857 = 1.0;
                                            break;
                                        }
                                        float _12825;
                                        do
                                        {
                                            vec4 _9378 = vec4(i_worldPos + (_12608 * (_771.Csm.normalBias * _771.Csm.cascades[_12805].texelWorldSize)), 1.0) * _771.Csm.cascades[_12805].viewProj;
                                            vec3 _9319 = _9378.xyz;
                                            if (any(greaterThan(abs(_9378.xy), vec2(1.0))) || (_9319.z > 1.0))
                                            {
                                                _12825 = 1.0;
                                                break;
                                            }
                                            float _9398 = _9319.z - (_771.Csm.depthBias / _771.Csm.cascades[_12805].depthRange);
                                            vec2 _9411 = vec2((_9319.x * 0.5) + 0.5, 0.5 - (_9319.y * 0.5)) * _771.Csm.shadowMapSize;
                                            int _9414 = int(_771.Csm.shadowMapSize) - 1;
                                            vec2 _9417 = _9411 - vec2(0.5);
                                            float _12816;
                                            if (_771.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9425 = floor(_9411);
                                                vec2 _9327 = _9417 - _9425;
                                                float _9328[3] = float[]((0.5 * (0.5 - _9327.x)) * (0.5 - _9327.x), 0.75 - (_9327.x * _9327.x), (0.5 * (0.5 + _9327.x)) * (0.5 + _9327.x));
                                                float _9329[3] = float[]((0.5 * (0.5 - _9327.y)) * (0.5 - _9327.y), 0.75 - (_9327.y * _9327.y), (0.5 * (0.5 + _9327.y)) * (0.5 + _9327.y));
                                                ivec2 _9495 = clamp(ivec2(_9425) + ivec2(-1), ivec2(0), ivec2(_9414));
                                                float _12821;
                                                do
                                                {
                                                    if (_12805 == 0u)
                                                    {
                                                        _12821 = texelFetch(CsmMap0, ivec3(_9495, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 1u)
                                                    {
                                                        _12821 = texelFetch(CsmMap1, ivec3(_9495, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 2u)
                                                    {
                                                        _12821 = texelFetch(CsmMap2, ivec3(_9495, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12821 = texelFetch(CsmMap3, ivec3(_9495, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15710 = clamp(ivec2(_9425) + ivec2(0, -1), ivec2(0), ivec2(_9414));
                                                float _15771;
                                                do
                                                {
                                                    if (_12805 == 0u)
                                                    {
                                                        _15771 = texelFetch(CsmMap0, ivec3(_15710, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 1u)
                                                    {
                                                        _15771 = texelFetch(CsmMap1, ivec3(_15710, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 2u)
                                                    {
                                                        _15771 = texelFetch(CsmMap2, ivec3(_15710, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15771 = texelFetch(CsmMap3, ivec3(_15710, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15790 = clamp(ivec2(_9425) + ivec2(1, -1), ivec2(0), ivec2(_9414));
                                                float _15851;
                                                do
                                                {
                                                    if (_12805 == 0u)
                                                    {
                                                        _15851 = texelFetch(CsmMap0, ivec3(_15790, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 1u)
                                                    {
                                                        _15851 = texelFetch(CsmMap1, ivec3(_15790, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 2u)
                                                    {
                                                        _15851 = texelFetch(CsmMap2, ivec3(_15790, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15851 = texelFetch(CsmMap3, ivec3(_15790, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15874 = clamp(ivec2(_9425) + ivec2(-1, 0), ivec2(0), ivec2(_9414));
                                                float _15935;
                                                do
                                                {
                                                    if (_12805 == 0u)
                                                    {
                                                        _15935 = texelFetch(CsmMap0, ivec3(_15874, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 1u)
                                                    {
                                                        _15935 = texelFetch(CsmMap1, ivec3(_15874, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 2u)
                                                    {
                                                        _15935 = texelFetch(CsmMap2, ivec3(_15874, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15935 = texelFetch(CsmMap3, ivec3(_15874, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15952 = clamp(ivec2(_9425), ivec2(0), ivec2(_9414));
                                                float _16013;
                                                do
                                                {
                                                    if (_12805 == 0u)
                                                    {
                                                        _16013 = texelFetch(CsmMap0, ivec3(_15952, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 1u)
                                                    {
                                                        _16013 = texelFetch(CsmMap1, ivec3(_15952, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 2u)
                                                    {
                                                        _16013 = texelFetch(CsmMap2, ivec3(_15952, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16013 = texelFetch(CsmMap3, ivec3(_15952, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16030 = clamp(ivec2(_9425) + ivec2(1, 0), ivec2(0), ivec2(_9414));
                                                float _16091;
                                                do
                                                {
                                                    if (_12805 == 0u)
                                                    {
                                                        _16091 = texelFetch(CsmMap0, ivec3(_16030, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 1u)
                                                    {
                                                        _16091 = texelFetch(CsmMap1, ivec3(_16030, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 2u)
                                                    {
                                                        _16091 = texelFetch(CsmMap2, ivec3(_16030, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16091 = texelFetch(CsmMap3, ivec3(_16030, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16117 = clamp(ivec2(_9425) + ivec2(-1, 1), ivec2(0), ivec2(_9414));
                                                float _16178;
                                                do
                                                {
                                                    if (_12805 == 0u)
                                                    {
                                                        _16178 = texelFetch(CsmMap0, ivec3(_16117, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 1u)
                                                    {
                                                        _16178 = texelFetch(CsmMap1, ivec3(_16117, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 2u)
                                                    {
                                                        _16178 = texelFetch(CsmMap2, ivec3(_16117, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16178 = texelFetch(CsmMap3, ivec3(_16117, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16195 = clamp(ivec2(_9425) + ivec2(0, 1), ivec2(0), ivec2(_9414));
                                                float _16256;
                                                do
                                                {
                                                    if (_12805 == 0u)
                                                    {
                                                        _16256 = texelFetch(CsmMap0, ivec3(_16195, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 1u)
                                                    {
                                                        _16256 = texelFetch(CsmMap1, ivec3(_16195, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 2u)
                                                    {
                                                        _16256 = texelFetch(CsmMap2, ivec3(_16195, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16256 = texelFetch(CsmMap3, ivec3(_16195, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16273 = clamp(ivec2(_9425) + ivec2(1), ivec2(0), ivec2(_9414));
                                                float _16334;
                                                do
                                                {
                                                    if (_12805 == 0u)
                                                    {
                                                        _16334 = texelFetch(CsmMap0, ivec3(_16273, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 1u)
                                                    {
                                                        _16334 = texelFetch(CsmMap1, ivec3(_16273, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12805 == 2u)
                                                    {
                                                        _16334 = texelFetch(CsmMap2, ivec3(_16273, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16334 = texelFetch(CsmMap3, ivec3(_16273, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16338 = (((((((((_9328[0] * _9329[0]) * float(_9398 <= _12821)) + ((_9328[1] * _9329[0]) * float(_9398 <= _15771))) + ((_9328[2] * _9329[0]) * float(_9398 <= _15851))) + ((_9328[0] * _9329[1]) * float(_9398 <= _15935))) + ((_9328[1] * _9329[1]) * float(_9398 <= _16013))) + ((_9328[2] * _9329[1]) * float(_9398 <= _16091))) + ((_9328[0] * _9329[2]) * float(_9398 <= _16178))) + ((_9328[1] * _9329[2]) * float(_9398 <= _16256))) + ((_9328[2] * _9329[2]) * float(_9398 <= _16334));
                                                _12816 = _16338;
                                            }
                                            else
                                            {
                                                float _12818;
                                                if (_771.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9526 = floor(_9417);
                                                    vec2 _9336 = _9417 - _9526;
                                                    ivec2 _9548 = clamp(ivec2(_9526), ivec2(0), ivec2(_9414));
                                                    float _12810;
                                                    do
                                                    {
                                                        if (_12805 == 0u)
                                                        {
                                                            _12810 = texelFetch(CsmMap0, ivec3(_9548, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 1u)
                                                        {
                                                            _12810 = texelFetch(CsmMap1, ivec3(_9548, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 2u)
                                                        {
                                                            _12810 = texelFetch(CsmMap2, ivec3(_9548, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12810 = texelFetch(CsmMap3, ivec3(_9548, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16354 = clamp(ivec2(_9526) + ivec2(1, 0), ivec2(0), ivec2(_9414));
                                                    float _16425;
                                                    do
                                                    {
                                                        if (_12805 == 0u)
                                                        {
                                                            _16425 = texelFetch(CsmMap0, ivec3(_16354, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 1u)
                                                        {
                                                            _16425 = texelFetch(CsmMap1, ivec3(_16354, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 2u)
                                                        {
                                                            _16425 = texelFetch(CsmMap2, ivec3(_16354, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16425 = texelFetch(CsmMap3, ivec3(_16354, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16446 = clamp(ivec2(_9526) + ivec2(0, 1), ivec2(0), ivec2(_9414));
                                                    float _16517;
                                                    do
                                                    {
                                                        if (_12805 == 0u)
                                                        {
                                                            _16517 = texelFetch(CsmMap0, ivec3(_16446, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 1u)
                                                        {
                                                            _16517 = texelFetch(CsmMap1, ivec3(_16446, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 2u)
                                                        {
                                                            _16517 = texelFetch(CsmMap2, ivec3(_16446, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16517 = texelFetch(CsmMap3, ivec3(_16446, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16532 = clamp(ivec2(_9526) + ivec2(1), ivec2(0), ivec2(_9414));
                                                    float _16603;
                                                    do
                                                    {
                                                        if (_12805 == 0u)
                                                        {
                                                            _16603 = texelFetch(CsmMap0, ivec3(_16532, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 1u)
                                                        {
                                                            _16603 = texelFetch(CsmMap1, ivec3(_16532, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 2u)
                                                        {
                                                            _16603 = texelFetch(CsmMap2, ivec3(_16532, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16603 = texelFetch(CsmMap3, ivec3(_16532, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12818 = (((((1.0 - _9336.x) * (1.0 - _9336.y)) * float(_9398 <= _12810)) + ((_9336.x * (1.0 - _9336.y)) * float(_9398 <= _16425))) + (((1.0 - _9336.x) * _9336.y) * float(_9398 <= _16517))) + ((_9336.x * _9336.y) * float(_9398 <= _16603));
                                                }
                                                else
                                                {
                                                    ivec2 _9590 = clamp(ivec2(floor(_9411)), ivec2(0), ivec2(_9414));
                                                    float _12806;
                                                    do
                                                    {
                                                        if (_12805 == 0u)
                                                        {
                                                            _12806 = texelFetch(CsmMap0, ivec3(_9590, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 1u)
                                                        {
                                                            _12806 = texelFetch(CsmMap1, ivec3(_9590, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12805 == 2u)
                                                        {
                                                            _12806 = texelFetch(CsmMap2, ivec3(_9590, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12806 = texelFetch(CsmMap3, ivec3(_9590, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12818 = float(_9398 <= _12806);
                                                }
                                                _12816 = _12818;
                                            }
                                            _12825 = _12816;
                                            break;
                                        } while(false);
                                        float _9277 = _771.Csm.blendFraction * (_771.Csm.cascades[_12805].splitFar - _771.Csm.cascades[_12805].splitNear);
                                        float _12856;
                                        if ((((_12805 + 1u) < _771.Csm.cascadeCount) && (_9277 > 0.0)) && (i_viewDepth > (_771.Csm.cascades[_12805].splitFar - _9277)))
                                        {
                                            uint _9305 = _12805 + 1u;
                                            float _12855;
                                            do
                                            {
                                                vec4 _9878 = vec4(i_worldPos + (_12608 * (_771.Csm.normalBias * _771.Csm.cascades[_9305].texelWorldSize)), 1.0) * _771.Csm.cascades[_9305].viewProj;
                                                vec3 _9819 = _9878.xyz;
                                                if (any(greaterThan(abs(_9878.xy), vec2(1.0))) || (_9819.z > 1.0))
                                                {
                                                    _12855 = 1.0;
                                                    break;
                                                }
                                                float _9898 = _9819.z - (_771.Csm.depthBias / _771.Csm.cascades[_9305].depthRange);
                                                vec2 _9911 = vec2((_9819.x * 0.5) + 0.5, 0.5 - (_9819.y * 0.5)) * _771.Csm.shadowMapSize;
                                                int _9914 = int(_771.Csm.shadowMapSize) - 1;
                                                vec2 _9917 = _9911 - vec2(0.5);
                                                float _12846;
                                                if (_771.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9925 = floor(_9911);
                                                    vec2 _9827 = _9917 - _9925;
                                                    float _9828[3] = float[]((0.5 * (0.5 - _9827.x)) * (0.5 - _9827.x), 0.75 - (_9827.x * _9827.x), (0.5 * (0.5 + _9827.x)) * (0.5 + _9827.x));
                                                    float _9829[3] = float[]((0.5 * (0.5 - _9827.y)) * (0.5 - _9827.y), 0.75 - (_9827.y * _9827.y), (0.5 * (0.5 + _9827.y)) * (0.5 + _9827.y));
                                                    ivec2 _9995 = clamp(ivec2(_9925) + ivec2(-1), ivec2(0), ivec2(_9914));
                                                    float _12851;
                                                    do
                                                    {
                                                        if (_9305 == 0u)
                                                        {
                                                            _12851 = texelFetch(CsmMap0, ivec3(_9995, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 1u)
                                                        {
                                                            _12851 = texelFetch(CsmMap1, ivec3(_9995, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 2u)
                                                        {
                                                            _12851 = texelFetch(CsmMap2, ivec3(_9995, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12851 = texelFetch(CsmMap3, ivec3(_9995, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14795 = clamp(ivec2(_9925) + ivec2(0, -1), ivec2(0), ivec2(_9914));
                                                    float _14856;
                                                    do
                                                    {
                                                        if (_9305 == 0u)
                                                        {
                                                            _14856 = texelFetch(CsmMap0, ivec3(_14795, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 1u)
                                                        {
                                                            _14856 = texelFetch(CsmMap1, ivec3(_14795, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 2u)
                                                        {
                                                            _14856 = texelFetch(CsmMap2, ivec3(_14795, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14856 = texelFetch(CsmMap3, ivec3(_14795, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14875 = clamp(ivec2(_9925) + ivec2(1, -1), ivec2(0), ivec2(_9914));
                                                    float _14936;
                                                    do
                                                    {
                                                        if (_9305 == 0u)
                                                        {
                                                            _14936 = texelFetch(CsmMap0, ivec3(_14875, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 1u)
                                                        {
                                                            _14936 = texelFetch(CsmMap1, ivec3(_14875, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 2u)
                                                        {
                                                            _14936 = texelFetch(CsmMap2, ivec3(_14875, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14936 = texelFetch(CsmMap3, ivec3(_14875, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14959 = clamp(ivec2(_9925) + ivec2(-1, 0), ivec2(0), ivec2(_9914));
                                                    float _15020;
                                                    do
                                                    {
                                                        if (_9305 == 0u)
                                                        {
                                                            _15020 = texelFetch(CsmMap0, ivec3(_14959, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 1u)
                                                        {
                                                            _15020 = texelFetch(CsmMap1, ivec3(_14959, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 2u)
                                                        {
                                                            _15020 = texelFetch(CsmMap2, ivec3(_14959, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15020 = texelFetch(CsmMap3, ivec3(_14959, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15037 = clamp(ivec2(_9925), ivec2(0), ivec2(_9914));
                                                    float _15098;
                                                    do
                                                    {
                                                        if (_9305 == 0u)
                                                        {
                                                            _15098 = texelFetch(CsmMap0, ivec3(_15037, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 1u)
                                                        {
                                                            _15098 = texelFetch(CsmMap1, ivec3(_15037, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 2u)
                                                        {
                                                            _15098 = texelFetch(CsmMap2, ivec3(_15037, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15098 = texelFetch(CsmMap3, ivec3(_15037, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15115 = clamp(ivec2(_9925) + ivec2(1, 0), ivec2(0), ivec2(_9914));
                                                    float _15176;
                                                    do
                                                    {
                                                        if (_9305 == 0u)
                                                        {
                                                            _15176 = texelFetch(CsmMap0, ivec3(_15115, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 1u)
                                                        {
                                                            _15176 = texelFetch(CsmMap1, ivec3(_15115, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 2u)
                                                        {
                                                            _15176 = texelFetch(CsmMap2, ivec3(_15115, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15176 = texelFetch(CsmMap3, ivec3(_15115, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15202 = clamp(ivec2(_9925) + ivec2(-1, 1), ivec2(0), ivec2(_9914));
                                                    float _15263;
                                                    do
                                                    {
                                                        if (_9305 == 0u)
                                                        {
                                                            _15263 = texelFetch(CsmMap0, ivec3(_15202, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 1u)
                                                        {
                                                            _15263 = texelFetch(CsmMap1, ivec3(_15202, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 2u)
                                                        {
                                                            _15263 = texelFetch(CsmMap2, ivec3(_15202, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15263 = texelFetch(CsmMap3, ivec3(_15202, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15280 = clamp(ivec2(_9925) + ivec2(0, 1), ivec2(0), ivec2(_9914));
                                                    float _15341;
                                                    do
                                                    {
                                                        if (_9305 == 0u)
                                                        {
                                                            _15341 = texelFetch(CsmMap0, ivec3(_15280, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 1u)
                                                        {
                                                            _15341 = texelFetch(CsmMap1, ivec3(_15280, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 2u)
                                                        {
                                                            _15341 = texelFetch(CsmMap2, ivec3(_15280, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15341 = texelFetch(CsmMap3, ivec3(_15280, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15358 = clamp(ivec2(_9925) + ivec2(1), ivec2(0), ivec2(_9914));
                                                    float _15419;
                                                    do
                                                    {
                                                        if (_9305 == 0u)
                                                        {
                                                            _15419 = texelFetch(CsmMap0, ivec3(_15358, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 1u)
                                                        {
                                                            _15419 = texelFetch(CsmMap1, ivec3(_15358, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9305 == 2u)
                                                        {
                                                            _15419 = texelFetch(CsmMap2, ivec3(_15358, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15419 = texelFetch(CsmMap3, ivec3(_15358, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15423 = (((((((((_9828[0] * _9829[0]) * float(_9898 <= _12851)) + ((_9828[1] * _9829[0]) * float(_9898 <= _14856))) + ((_9828[2] * _9829[0]) * float(_9898 <= _14936))) + ((_9828[0] * _9829[1]) * float(_9898 <= _15020))) + ((_9828[1] * _9829[1]) * float(_9898 <= _15098))) + ((_9828[2] * _9829[1]) * float(_9898 <= _15176))) + ((_9828[0] * _9829[2]) * float(_9898 <= _15263))) + ((_9828[1] * _9829[2]) * float(_9898 <= _15341))) + ((_9828[2] * _9829[2]) * float(_9898 <= _15419));
                                                    _12846 = _15423;
                                                }
                                                else
                                                {
                                                    float _12848;
                                                    if (_771.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10026 = floor(_9917);
                                                        vec2 _9836 = _9917 - _10026;
                                                        ivec2 _10048 = clamp(ivec2(_10026), ivec2(0), ivec2(_9914));
                                                        float _12840;
                                                        do
                                                        {
                                                            if (_9305 == 0u)
                                                            {
                                                                _12840 = texelFetch(CsmMap0, ivec3(_10048, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 1u)
                                                            {
                                                                _12840 = texelFetch(CsmMap1, ivec3(_10048, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 2u)
                                                            {
                                                                _12840 = texelFetch(CsmMap2, ivec3(_10048, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12840 = texelFetch(CsmMap3, ivec3(_10048, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15439 = clamp(ivec2(_10026) + ivec2(1, 0), ivec2(0), ivec2(_9914));
                                                        float _15510;
                                                        do
                                                        {
                                                            if (_9305 == 0u)
                                                            {
                                                                _15510 = texelFetch(CsmMap0, ivec3(_15439, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 1u)
                                                            {
                                                                _15510 = texelFetch(CsmMap1, ivec3(_15439, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 2u)
                                                            {
                                                                _15510 = texelFetch(CsmMap2, ivec3(_15439, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15510 = texelFetch(CsmMap3, ivec3(_15439, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15531 = clamp(ivec2(_10026) + ivec2(0, 1), ivec2(0), ivec2(_9914));
                                                        float _15602;
                                                        do
                                                        {
                                                            if (_9305 == 0u)
                                                            {
                                                                _15602 = texelFetch(CsmMap0, ivec3(_15531, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 1u)
                                                            {
                                                                _15602 = texelFetch(CsmMap1, ivec3(_15531, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 2u)
                                                            {
                                                                _15602 = texelFetch(CsmMap2, ivec3(_15531, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15602 = texelFetch(CsmMap3, ivec3(_15531, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15617 = clamp(ivec2(_10026) + ivec2(1), ivec2(0), ivec2(_9914));
                                                        float _15688;
                                                        do
                                                        {
                                                            if (_9305 == 0u)
                                                            {
                                                                _15688 = texelFetch(CsmMap0, ivec3(_15617, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 1u)
                                                            {
                                                                _15688 = texelFetch(CsmMap1, ivec3(_15617, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 2u)
                                                            {
                                                                _15688 = texelFetch(CsmMap2, ivec3(_15617, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15688 = texelFetch(CsmMap3, ivec3(_15617, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12848 = (((((1.0 - _9836.x) * (1.0 - _9836.y)) * float(_9898 <= _12840)) + ((_9836.x * (1.0 - _9836.y)) * float(_9898 <= _15510))) + (((1.0 - _9836.x) * _9836.y) * float(_9898 <= _15602))) + ((_9836.x * _9836.y) * float(_9898 <= _15688));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10090 = clamp(ivec2(floor(_9911)), ivec2(0), ivec2(_9914));
                                                        float _12836;
                                                        do
                                                        {
                                                            if (_9305 == 0u)
                                                            {
                                                                _12836 = texelFetch(CsmMap0, ivec3(_10090, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 1u)
                                                            {
                                                                _12836 = texelFetch(CsmMap1, ivec3(_10090, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9305 == 2u)
                                                            {
                                                                _12836 = texelFetch(CsmMap2, ivec3(_10090, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12836 = texelFetch(CsmMap3, ivec3(_10090, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12848 = float(_9898 <= _12836);
                                                    }
                                                    _12846 = _12848;
                                                }
                                                _12855 = _12846;
                                                break;
                                            } while(false);
                                            _12856 = mix(_12825, _12855, clamp((i_viewDepth - (_771.Csm.cascades[_12805].splitFar - _9277)) / _9277, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12856 = _12825;
                                        }
                                        _12857 = _12856;
                                        break;
                                    } while(false);
                                    _12858 = _12857;
                                    break;
                                } while(false);
                                vec3 _5209 = -_1611.SunLight.direction;
                                vec3 _5216 = (_1611.SunLight.color * _1611.SunLight.intensity) * ((_4787 > 0.5) ? _12858 : 1.0);
                                vec3 _12907;
                                if (_5168 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10382 = (_12608 * _5174) - _1611.SunLight.direction;
                                    float _10385 = dot(_10382, _10382);
                                    vec3 _10391 = _10382 * inversesqrt(_10385);
                                    bvec3 _10393 = bvec3(_10385 > 9.9999999392252902907785028219223e-09);
                                    _12907 = ((((_5216 * _12610) * _5165) * pow(clamp(dot(_4895, -vec3(_10393.x ? _10391.x : _5209.x, _10393.y ? _10391.y : _5209.y, _10393.z ? _10391.z : _5209.z)), 0.0, 1.0), max(_5177, 0.5))) * max(_5168, 0.0)) * exp(-max(_5171, 0.0));
                                }
                                else
                                {
                                    _12907 = vec3(0.0);
                                }
                                float _10349 = dot(_12608, _5209);
                                _12935 = _12907 + ((((_5216 * _12610) * _5165) * ((max(0.0, (_10349 + _5182) / (1.0 + _5182)) - max(0.0, _10349)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _12935 = vec3(0.0);
                            }
                            uvec3 _10422 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1664.ClusterGridData.tileSizePx)), uvec2(_1664.ClusterGridData.gridX - 1u, _1664.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1664.ClusterGridData.zNear)) * _1664.ClusterGridData.sliceScale) + _1664.ClusterGridData.sliceBias), 0.0, float(_1664.ClusterGridData.gridZ - 1u))));
                            uint _10488 = (_10422.x + (_10422.y * _1664.ClusterGridData.gridX)) + ((_10422.z * _1664.ClusterGridData.gridX) * _1664.ClusterGridData.gridY);
                            vec3 _12934;
                            _12934 = _12935;
                            mat4 _12237[6];
                            mat4 _12247[6];
                            vec3 _13381;
                            for (uint _12933 = 0u; _12933 < LightGrid_1._data[_10488].count; _12934 = _13381, _12933++)
                            {
                                uint _5285 = LightGrid_1._data[_10488].offset + _12933;
                                if (LightIndexList_1._data[_5285] < _1664.ClusterGridData.numPointLights)
                                {
                                    vec3 _5315 = PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].position - i_worldPos;
                                    float _5317 = length(_5315);
                                    vec3 _5322 = _5315 / vec3(max(_5317, 9.9999997473787516355514526367188e-05));
                                    float _10496 = _5317 / PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].radius;
                                    float _10499 = _10496 * _10496;
                                    float _10504 = clamp(1.0 - (_10499 * _10499), 0.0, 1.0);
                                    float _10512 = (_10504 * _10504) / max(_5317 * _5317, 9.9999997473787516355514526367188e-05);
                                    vec3 _13382;
                                    if (_10512 > 0.0)
                                    {
                                        float _13020;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].flags & 8u) == 0u)
                                            {
                                                _13020 = 1.0;
                                                break;
                                            }
                                            float _13019;
                                            do
                                            {
                                                if (_4787 < 0.5)
                                                {
                                                    _13019 = 1.0;
                                                    break;
                                                }
                                                vec4 _12245 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].posType;
                                                vec4 _12246 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].params;
                                                _12247[0] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].vp[0u]);
                                                _12247[1] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].vp[1u]);
                                                _12247[2] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].vp[2u]);
                                                _12247[3] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].vp[3u]);
                                                _12247[4] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].vp[4u]);
                                                _12247[5] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].vp[5u]);
                                                float _10596 = length(i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].posType.xyz);
                                                float _10606 = dot(_12608, i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].posType.xyz) / max(_10596, 9.9999997473787516355514526367188e-05);
                                                vec3 _10624 = i_worldPos + (_12608 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10596) / _12246.z) * sqrt(clamp(1.0 - (_10606 * _10606), 0.0, 1.0)))));
                                                vec3 _10629 = _10624 - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex].posType.xyz;
                                                vec3 _10540 = _10629;
                                                uint _13008;
                                                if (_12245.w < 0.5)
                                                {
                                                    vec3 _10542 = abs(_10629);
                                                    uint _13009;
                                                    if ((_10542.x >= _10542.y) && (_10542.x >= _10542.z))
                                                    {
                                                        _13009 = (_10540.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13010;
                                                        if (_10542.y >= _10542.z)
                                                        {
                                                            _13010 = (_10540.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13010 = (_10540.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13009 = _13010;
                                                    }
                                                    _13008 = _13009;
                                                }
                                                else
                                                {
                                                    _13008 = 0u;
                                                }
                                                if (_13008 >= uint(_12246.y))
                                                {
                                                    _13019 = 1.0;
                                                    break;
                                                }
                                                vec4 _10543 = vec4(_10624, 1.0) * _12247[_13008];
                                                if (_10543.w <= _12246.x)
                                                {
                                                    _13019 = 1.0;
                                                    break;
                                                }
                                                float _10698 = _10543.x / _10543.w;
                                                float _10703 = _10543.y / _10543.w;
                                                if ((_12245.w >= 0.5) && ((abs(_10698) > 1.0) || (abs(_10703) > 1.0)))
                                                {
                                                    _13019 = 1.0;
                                                    break;
                                                }
                                                int _10723 = int(_12246.z);
                                                int _10735 = clamp(int(roundEven((((clamp(_10698, -1.0, 1.0) * 0.5) + 0.5) * float(_10723)) - 0.5)), 0, _10723 - 1);
                                                int _10747 = clamp(int(roundEven(((0.5 - (clamp(_10703, -1.0, 1.0) * 0.5)) * float(_10723)) - 0.5)), 0, _10723 - 1);
                                                int _10751 = int(_13008) * _10723;
                                                int _10755 = (_10751 + _10723) - 1;
                                                float _10760 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10543.w);
                                                int _10782 = clamp(_10735 + (-1), 0, _10723 - 1);
                                                int _10794 = clamp(clamp(_10747 + (-1), 0, _10723 - 1) + _10751, _10751, _10755);
                                                float _13015;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 0u)
                                                    {
                                                        _13015 = texelFetch(PointShadowMap0, ivec3(_10782, _10794, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 1u)
                                                    {
                                                        _13015 = texelFetch(PointShadowMap1, ivec3(_10782, _10794, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 2u)
                                                    {
                                                        _13015 = texelFetch(PointShadowMap2, ivec3(_10782, _10794, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13015 = texelFetch(PointShadowMap3, ivec3(_10782, _10794, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14135 = clamp(_10735, 0, _10723 - 1);
                                                int _14140 = clamp(clamp(_10747 + (-1), 0, _10723 - 1) + _10751, _10751, _10755);
                                                float _14197;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 0u)
                                                    {
                                                        _14197 = texelFetch(PointShadowMap0, ivec3(_14135, _14140, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 1u)
                                                    {
                                                        _14197 = texelFetch(PointShadowMap1, ivec3(_14135, _14140, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 2u)
                                                    {
                                                        _14197 = texelFetch(PointShadowMap2, ivec3(_14135, _14140, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14197 = texelFetch(PointShadowMap3, ivec3(_14135, _14140, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14216 = clamp(_10735 + 1, 0, _10723 - 1);
                                                int _14221 = clamp(clamp(_10747 + (-1), 0, _10723 - 1) + _10751, _10751, _10755);
                                                float _14278;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 0u)
                                                    {
                                                        _14278 = texelFetch(PointShadowMap0, ivec3(_14216, _14221, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 1u)
                                                    {
                                                        _14278 = texelFetch(PointShadowMap1, ivec3(_14216, _14221, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 2u)
                                                    {
                                                        _14278 = texelFetch(PointShadowMap2, ivec3(_14216, _14221, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14278 = texelFetch(PointShadowMap3, ivec3(_14216, _14221, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14303 = clamp(_10735 + (-1), 0, _10723 - 1);
                                                int _14308 = clamp(clamp(_10747, 0, _10723 - 1) + _10751, _10751, _10755);
                                                float _14365;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 0u)
                                                    {
                                                        _14365 = texelFetch(PointShadowMap0, ivec3(_14303, _14308, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 1u)
                                                    {
                                                        _14365 = texelFetch(PointShadowMap1, ivec3(_14303, _14308, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 2u)
                                                    {
                                                        _14365 = texelFetch(PointShadowMap2, ivec3(_14303, _14308, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14365 = texelFetch(PointShadowMap3, ivec3(_14303, _14308, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14382 = clamp(_10735, 0, _10723 - 1);
                                                int _14387 = clamp(clamp(_10747, 0, _10723 - 1) + _10751, _10751, _10755);
                                                float _14444;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 0u)
                                                    {
                                                        _14444 = texelFetch(PointShadowMap0, ivec3(_14382, _14387, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 1u)
                                                    {
                                                        _14444 = texelFetch(PointShadowMap1, ivec3(_14382, _14387, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 2u)
                                                    {
                                                        _14444 = texelFetch(PointShadowMap2, ivec3(_14382, _14387, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14444 = texelFetch(PointShadowMap3, ivec3(_14382, _14387, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14461 = clamp(_10735 + 1, 0, _10723 - 1);
                                                int _14466 = clamp(clamp(_10747, 0, _10723 - 1) + _10751, _10751, _10755);
                                                float _14523;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 0u)
                                                    {
                                                        _14523 = texelFetch(PointShadowMap0, ivec3(_14461, _14466, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 1u)
                                                    {
                                                        _14523 = texelFetch(PointShadowMap1, ivec3(_14461, _14466, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 2u)
                                                    {
                                                        _14523 = texelFetch(PointShadowMap2, ivec3(_14461, _14466, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14523 = texelFetch(PointShadowMap3, ivec3(_14461, _14466, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14551 = clamp(_10735 + (-1), 0, _10723 - 1);
                                                int _14556 = clamp(clamp(_10747 + 1, 0, _10723 - 1) + _10751, _10751, _10755);
                                                float _14613;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 0u)
                                                    {
                                                        _14613 = texelFetch(PointShadowMap0, ivec3(_14551, _14556, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 1u)
                                                    {
                                                        _14613 = texelFetch(PointShadowMap1, ivec3(_14551, _14556, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 2u)
                                                    {
                                                        _14613 = texelFetch(PointShadowMap2, ivec3(_14551, _14556, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14613 = texelFetch(PointShadowMap3, ivec3(_14551, _14556, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14630 = clamp(_10735, 0, _10723 - 1);
                                                int _14635 = clamp(clamp(_10747 + 1, 0, _10723 - 1) + _10751, _10751, _10755);
                                                float _14692;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 0u)
                                                    {
                                                        _14692 = texelFetch(PointShadowMap0, ivec3(_14630, _14635, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 1u)
                                                    {
                                                        _14692 = texelFetch(PointShadowMap1, ivec3(_14630, _14635, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 2u)
                                                    {
                                                        _14692 = texelFetch(PointShadowMap2, ivec3(_14630, _14635, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14692 = texelFetch(PointShadowMap3, ivec3(_14630, _14635, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14709 = clamp(_10735 + 1, 0, _10723 - 1);
                                                int _14714 = clamp(clamp(_10747 + 1, 0, _10723 - 1) + _10751, _10751, _10755);
                                                float _14771;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 0u)
                                                    {
                                                        _14771 = texelFetch(PointShadowMap0, ivec3(_14709, _14714, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 1u)
                                                    {
                                                        _14771 = texelFetch(PointShadowMap1, ivec3(_14709, _14714, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].shadowIndex == 2u)
                                                    {
                                                        _14771 = texelFetch(PointShadowMap2, ivec3(_14709, _14714, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14771 = texelFetch(PointShadowMap3, ivec3(_14709, _14714, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13019 = ((((((((float(_13015 >= (_10543.w - _10760)) + ((_14197 >= (_10543.w - _10760)) ? 2.0 : 0.0)) + float(_14278 >= (_10543.w - _10760))) + ((_14365 >= (_10543.w - _10760)) ? 2.0 : 0.0)) + ((_14444 >= (_10543.w - _10760)) ? 4.0 : 0.0)) + ((_14523 >= (_10543.w - _10760)) ? 2.0 : 0.0)) + float(_14613 >= (_10543.w - _10760))) + ((_14692 >= (_10543.w - _10760)) ? 2.0 : 0.0)) + float(_14771 >= (_10543.w - _10760))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13020 = _13019;
                                            break;
                                        } while(false);
                                        vec3 _5353 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5285]].intensity) * _10512) * (((_5168 > 0.001000000047497451305389404296875) && (_4787 > 0.5)) ? _13020 : 1.0);
                                        vec3 _13037;
                                        if (_5168 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _10962 = _5322 + (_12608 * _5174);
                                            float _10965 = dot(_10962, _10962);
                                            vec3 _10971 = _10962 * inversesqrt(_10965);
                                            bvec3 _10973 = bvec3(_10965 > 9.9999999392252902907785028219223e-09);
                                            _13037 = ((((_5353 * _12610) * _5165) * pow(clamp(dot(_4895, -vec3(_10973.x ? _10971.x : _5322.x, _10973.y ? _10971.y : _5322.y, _10973.z ? _10971.z : _5322.z)), 0.0, 1.0), max(_5177, 0.5))) * max(_5168, 0.0)) * exp(-max(_5171, 0.0));
                                        }
                                        else
                                        {
                                            _13037 = vec3(0.0);
                                        }
                                        float _10929 = dot(_12608, _5322);
                                        _13382 = _12934 + (_13037 + ((((_5353 * _12610) * _5165) * ((max(0.0, (_10929 + _5182) / (1.0 + _5182)) - max(0.0, _10929)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13382 = _12934;
                                    }
                                    _13381 = _13382;
                                }
                                else
                                {
                                    uint _5372 = LightIndexList_1._data[_5285] - _1664.ClusterGridData.numPointLights;
                                    vec3 _5399 = SpotLightsBuffer_1._data[_5372].position - i_worldPos;
                                    float _5401 = length(_5399);
                                    vec3 _5406 = _5399 / vec3(max(_5401, 9.9999997473787516355514526367188e-05));
                                    float _11005 = _5401 / SpotLightsBuffer_1._data[_5372].radius;
                                    float _11008 = _11005 * _11005;
                                    float _11013 = clamp(1.0 - (_11008 * _11008), 0.0, 1.0);
                                    float _11030 = clamp((dot(-_5406, SpotLightsBuffer_1._data[_5372].direction) * SpotLightsBuffer_1._data[_5372].spotScale) + SpotLightsBuffer_1._data[_5372].spotOffset, 0.0, 1.0);
                                    float _5422 = ((_11013 * _11013) / max(_5401 * _5401, 9.9999997473787516355514526367188e-05)) * (_11030 * _11030);
                                    vec3 _13383;
                                    if (_5422 > 0.0)
                                    {
                                        float _12978;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5372].flags & 8u) == 0u)
                                            {
                                                _12978 = 1.0;
                                                break;
                                            }
                                            float _12977;
                                            do
                                            {
                                                if (_4787 < 0.5)
                                                {
                                                    _12977 = 1.0;
                                                    break;
                                                }
                                                vec4 _12235 = _1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].posType;
                                                vec4 _12236 = _1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].params;
                                                _12237[0] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].vp[0u]);
                                                _12237[1] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].vp[1u]);
                                                _12237[2] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].vp[2u]);
                                                _12237[3] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].vp[3u]);
                                                _12237[4] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].vp[4u]);
                                                _12237[5] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].vp[5u]);
                                                float _11117 = length(i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].posType.xyz);
                                                float _11127 = dot(_12608, i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].posType.xyz) / max(_11117, 9.9999997473787516355514526367188e-05);
                                                vec3 _11145 = i_worldPos + (_12608 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11117) / _12236.z) * sqrt(clamp(1.0 - (_11127 * _11127), 0.0, 1.0)))));
                                                vec3 _11150 = _11145 - _1282.PointShadows[SpotLightsBuffer_1._data[_5372].shadowIndex].posType.xyz;
                                                vec3 _11061 = _11150;
                                                uint _12966;
                                                if (_12235.w < 0.5)
                                                {
                                                    vec3 _11063 = abs(_11150);
                                                    uint _12967;
                                                    if ((_11063.x >= _11063.y) && (_11063.x >= _11063.z))
                                                    {
                                                        _12967 = (_11061.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _12968;
                                                        if (_11063.y >= _11063.z)
                                                        {
                                                            _12968 = (_11061.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _12968 = (_11061.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _12967 = _12968;
                                                    }
                                                    _12966 = _12967;
                                                }
                                                else
                                                {
                                                    _12966 = 0u;
                                                }
                                                if (_12966 >= uint(_12236.y))
                                                {
                                                    _12977 = 1.0;
                                                    break;
                                                }
                                                vec4 _11064 = vec4(_11145, 1.0) * _12237[_12966];
                                                if (_11064.w <= _12236.x)
                                                {
                                                    _12977 = 1.0;
                                                    break;
                                                }
                                                float _11219 = _11064.x / _11064.w;
                                                float _11224 = _11064.y / _11064.w;
                                                if ((_12235.w >= 0.5) && ((abs(_11219) > 1.0) || (abs(_11224) > 1.0)))
                                                {
                                                    _12977 = 1.0;
                                                    break;
                                                }
                                                int _11244 = int(_12236.z);
                                                int _11256 = clamp(int(roundEven((((clamp(_11219, -1.0, 1.0) * 0.5) + 0.5) * float(_11244)) - 0.5)), 0, _11244 - 1);
                                                int _11268 = clamp(int(roundEven(((0.5 - (clamp(_11224, -1.0, 1.0) * 0.5)) * float(_11244)) - 0.5)), 0, _11244 - 1);
                                                int _11272 = int(_12966) * _11244;
                                                int _11276 = (_11272 + _11244) - 1;
                                                float _11281 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11064.w);
                                                int _11303 = clamp(_11256 + (-1), 0, _11244 - 1);
                                                int _11315 = clamp(clamp(_11268 + (-1), 0, _11244 - 1) + _11272, _11272, _11276);
                                                float _12973;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 0u)
                                                    {
                                                        _12973 = texelFetch(PointShadowMap0, ivec3(_11303, _11315, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 1u)
                                                    {
                                                        _12973 = texelFetch(PointShadowMap1, ivec3(_11303, _11315, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 2u)
                                                    {
                                                        _12973 = texelFetch(PointShadowMap2, ivec3(_11303, _11315, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12973 = texelFetch(PointShadowMap3, ivec3(_11303, _11315, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13477 = clamp(_11256, 0, _11244 - 1);
                                                int _13482 = clamp(clamp(_11268 + (-1), 0, _11244 - 1) + _11272, _11272, _11276);
                                                float _13539;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 0u)
                                                    {
                                                        _13539 = texelFetch(PointShadowMap0, ivec3(_13477, _13482, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 1u)
                                                    {
                                                        _13539 = texelFetch(PointShadowMap1, ivec3(_13477, _13482, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 2u)
                                                    {
                                                        _13539 = texelFetch(PointShadowMap2, ivec3(_13477, _13482, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13539 = texelFetch(PointShadowMap3, ivec3(_13477, _13482, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13558 = clamp(_11256 + 1, 0, _11244 - 1);
                                                int _13563 = clamp(clamp(_11268 + (-1), 0, _11244 - 1) + _11272, _11272, _11276);
                                                float _13620;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 0u)
                                                    {
                                                        _13620 = texelFetch(PointShadowMap0, ivec3(_13558, _13563, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 1u)
                                                    {
                                                        _13620 = texelFetch(PointShadowMap1, ivec3(_13558, _13563, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 2u)
                                                    {
                                                        _13620 = texelFetch(PointShadowMap2, ivec3(_13558, _13563, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13620 = texelFetch(PointShadowMap3, ivec3(_13558, _13563, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13645 = clamp(_11256 + (-1), 0, _11244 - 1);
                                                int _13650 = clamp(clamp(_11268, 0, _11244 - 1) + _11272, _11272, _11276);
                                                float _13707;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 0u)
                                                    {
                                                        _13707 = texelFetch(PointShadowMap0, ivec3(_13645, _13650, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 1u)
                                                    {
                                                        _13707 = texelFetch(PointShadowMap1, ivec3(_13645, _13650, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 2u)
                                                    {
                                                        _13707 = texelFetch(PointShadowMap2, ivec3(_13645, _13650, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13707 = texelFetch(PointShadowMap3, ivec3(_13645, _13650, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13724 = clamp(_11256, 0, _11244 - 1);
                                                int _13729 = clamp(clamp(_11268, 0, _11244 - 1) + _11272, _11272, _11276);
                                                float _13786;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 0u)
                                                    {
                                                        _13786 = texelFetch(PointShadowMap0, ivec3(_13724, _13729, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 1u)
                                                    {
                                                        _13786 = texelFetch(PointShadowMap1, ivec3(_13724, _13729, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 2u)
                                                    {
                                                        _13786 = texelFetch(PointShadowMap2, ivec3(_13724, _13729, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13786 = texelFetch(PointShadowMap3, ivec3(_13724, _13729, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13803 = clamp(_11256 + 1, 0, _11244 - 1);
                                                int _13808 = clamp(clamp(_11268, 0, _11244 - 1) + _11272, _11272, _11276);
                                                float _13865;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 0u)
                                                    {
                                                        _13865 = texelFetch(PointShadowMap0, ivec3(_13803, _13808, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 1u)
                                                    {
                                                        _13865 = texelFetch(PointShadowMap1, ivec3(_13803, _13808, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 2u)
                                                    {
                                                        _13865 = texelFetch(PointShadowMap2, ivec3(_13803, _13808, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13865 = texelFetch(PointShadowMap3, ivec3(_13803, _13808, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13893 = clamp(_11256 + (-1), 0, _11244 - 1);
                                                int _13898 = clamp(clamp(_11268 + 1, 0, _11244 - 1) + _11272, _11272, _11276);
                                                float _13955;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 0u)
                                                    {
                                                        _13955 = texelFetch(PointShadowMap0, ivec3(_13893, _13898, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 1u)
                                                    {
                                                        _13955 = texelFetch(PointShadowMap1, ivec3(_13893, _13898, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 2u)
                                                    {
                                                        _13955 = texelFetch(PointShadowMap2, ivec3(_13893, _13898, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13955 = texelFetch(PointShadowMap3, ivec3(_13893, _13898, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13972 = clamp(_11256, 0, _11244 - 1);
                                                int _13977 = clamp(clamp(_11268 + 1, 0, _11244 - 1) + _11272, _11272, _11276);
                                                float _14034;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 0u)
                                                    {
                                                        _14034 = texelFetch(PointShadowMap0, ivec3(_13972, _13977, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 1u)
                                                    {
                                                        _14034 = texelFetch(PointShadowMap1, ivec3(_13972, _13977, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 2u)
                                                    {
                                                        _14034 = texelFetch(PointShadowMap2, ivec3(_13972, _13977, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14034 = texelFetch(PointShadowMap3, ivec3(_13972, _13977, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14051 = clamp(_11256 + 1, 0, _11244 - 1);
                                                int _14056 = clamp(clamp(_11268 + 1, 0, _11244 - 1) + _11272, _11272, _11276);
                                                float _14113;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 0u)
                                                    {
                                                        _14113 = texelFetch(PointShadowMap0, ivec3(_14051, _14056, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 1u)
                                                    {
                                                        _14113 = texelFetch(PointShadowMap1, ivec3(_14051, _14056, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5372].shadowIndex == 2u)
                                                    {
                                                        _14113 = texelFetch(PointShadowMap2, ivec3(_14051, _14056, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14113 = texelFetch(PointShadowMap3, ivec3(_14051, _14056, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _12977 = ((((((((float(_12973 >= (_11064.w - _11281)) + ((_13539 >= (_11064.w - _11281)) ? 2.0 : 0.0)) + float(_13620 >= (_11064.w - _11281))) + ((_13707 >= (_11064.w - _11281)) ? 2.0 : 0.0)) + ((_13786 >= (_11064.w - _11281)) ? 4.0 : 0.0)) + ((_13865 >= (_11064.w - _11281)) ? 2.0 : 0.0)) + float(_13955 >= (_11064.w - _11281))) + ((_14034 >= (_11064.w - _11281)) ? 2.0 : 0.0)) + float(_14113 >= (_11064.w - _11281))) * 0.0625;
                                                break;
                                            } while(false);
                                            _12978 = _12977;
                                            break;
                                        } while(false);
                                        vec3 _5449 = ((SpotLightsBuffer_1._data[_5372].color * SpotLightsBuffer_1._data[_5372].intensity) * _5422) * (((_5168 > 0.001000000047497451305389404296875) && (_4787 > 0.5)) ? _12978 : 1.0);
                                        vec3 _12998;
                                        if (_5168 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11483 = _5406 + (_12608 * _5174);
                                            float _11486 = dot(_11483, _11483);
                                            vec3 _11492 = _11483 * inversesqrt(_11486);
                                            bvec3 _11494 = bvec3(_11486 > 9.9999999392252902907785028219223e-09);
                                            _12998 = ((((_5449 * _12610) * _5165) * pow(clamp(dot(_4895, -vec3(_11494.x ? _11492.x : _5406.x, _11494.y ? _11492.y : _5406.y, _11494.z ? _11492.z : _5406.z)), 0.0, 1.0), max(_5177, 0.5))) * max(_5168, 0.0)) * exp(-max(_5171, 0.0));
                                        }
                                        else
                                        {
                                            _12998 = vec3(0.0);
                                        }
                                        float _11450 = dot(_12608, _5406);
                                        _13383 = _12934 + (_12998 + ((((_5449 * _12610) * _5165) * ((max(0.0, (_11450 + _5182) / (1.0 + _5182)) - max(0.0, _11450)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13383 = _12934;
                                    }
                                    _13381 = _13383;
                                }
                            }
                            _13073 = _5091 + (_12934 * _5185);
                        }
                        else
                        {
                            _13073 = _5091;
                        }
                        _13072 = _13073;
                    }
                    else
                    {
                        _13072 = _5091;
                    }
                    _13071 = _13072;
                }
                _13070 = _13071;
            }
            else
            {
                vec3 _13074;
                if (((i_sssH.w > 0.5) || ((_4715 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5494 = -_1611.SunLight.direction;
                    bvec3 _5495 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _5504 = _1611.SunLight.color * _1611.SunLight.intensity;
                    bvec3 _5505 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _12804;
                    do
                    {
                        float _11538 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11538 <= 0.001000000047497451305389404296875)
                        {
                            _12804 = _5091;
                            break;
                        }
                        float _11552 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11571 = clamp(min(clamp((dot(_12608, vec3(_5495.x ? _5494.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5495.y ? _5494.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5495.z ? _5494.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11552) / (1.0 + _11552), 0.0, 1.0), clamp(dot(_5091, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12610 * vec3(_5505.x ? _5504.x : vec3(1.0).x, _5505.y ? _5504.y : vec3(1.0).y, _5505.z ? _5504.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11552 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11579 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11571 * 2.0));
                        vec3 _11586 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11571 - 0.5) * 2.0));
                        bvec3 _11587 = bvec3(_11571 < 0.5);
                        vec3 _11588 = vec3(_11587.x ? _11579.x : _11586.x, _11587.y ? _11579.y : _11586.y, _11587.z ? _11579.z : _11586.z);
                        _12804 = mix(_5091, _5091 * (_11588 / vec3(max(dot(_11588, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11538));
                        break;
                    } while(false);
                    _13074 = _12804;
                }
                else
                {
                    _13074 = _5091;
                }
                _13070 = _13074;
            }
            _13069 = _13070;
        }
        else
        {
            _13069 = _5091;
        }
        vec3 _5533 = _13069 + i_emissive;
        vec3 _13190;
        if (_4722 == 1)
        {
            _13190 = _12610 + i_emissive;
        }
        else
        {
            vec3 _13191;
            if (_4722 == 2)
            {
                vec3 _5550 = -_1611.SunLight.direction;
                bvec3 _5551 = bvec3(_1601.Globals.hasSun != 0u);
                vec3 _5552 = vec3(_5551.x ? _5550.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5551.y ? _5550.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5551.z ? _5550.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5560 = _1611.SunLight.color * _1611.SunLight.intensity;
                bvec3 _5561 = bvec3(_1601.Globals.hasSun != 0u);
                float _11623 = clamp(dot(_12608, normalize(_4895 + _5552)), 0.0, 1.0);
                float _11641 = ((_11623 * _11623) * (-0.999997437000274658203125)) + 1.0;
                _13191 = _5533 + ((vec3(_5561.x ? _5560.x : vec3(1.0).x, _5561.y ? _5560.y : vec3(1.0).y, _5561.z ? _5560.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11641) * _11641, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12608, _4895), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12608, _5552), 0.0, 1.0));
            }
            else
            {
                vec3 _13192;
                if (_4722 == 3)
                {
                    vec3 _11662 = reflect(-_4895, _12608);
                    vec3 _11693 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11662.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11702 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11662.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11703 = bvec3(_11662.y >= 0.0);
                    vec3 _11711 = mix(vec3(0.07999999821186065673828125), _12610, vec3(0.85000002384185791015625));
                    _13192 = (_5533 * 0.3499999940395355224609375) + ((vec3(_11703.x ? _11693.x : _11702.x, _11703.y ? _11693.y : _11702.y, _11703.z ? _11693.z : _11702.z) * (_11711 + ((vec3(1.0) - _11711) * pow(clamp(1.0 - clamp(dot(_12608, _4895), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4924 * 0.75)));
                }
                else
                {
                    vec3 _13193;
                    if (_4722 == 4)
                    {
                        _13193 = (_12610 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12608, _4895), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13194;
                        if (_4722 == 5)
                        {
                            vec3 _5605 = -_1611.SunLight.direction;
                            bvec3 _5606 = bvec3(_1601.Globals.hasSun != 0u);
                            vec3 _5607 = vec3(_5606.x ? _5605.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5606.y ? _5605.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5606.z ? _5605.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5615 = _1611.SunLight.color * _1611.SunLight.intensity;
                            bvec3 _5616 = bvec3(_1601.Globals.hasSun != 0u);
                            vec3 _5617 = vec3(_5616.x ? _5615.x : vec3(1.0).x, _5616.y ? _5615.y : vec3(1.0).y, _5616.z ? _5615.z : vec3(1.0).z);
                            float _11765 = dot(_12608, _5607);
                            _13194 = ((((_12610 * _5617) * ((_11765 > 0.550000011920928955078125) ? 1.0 : ((_11765 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5617 * ((step(0.959999978542327880859375, clamp(dot(_12608, normalize(_4895 + _5607)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12608, _4895), 0.0, 1.0)) * 0.25)))) * _4944) + i_emissive;
                        }
                        else
                        {
                            vec3 _13195;
                            if (_4722 == 6)
                            {
                                vec3 _11814 = _12610 * 2.2000000476837158203125;
                                bvec3 _11815 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13195 = vec3(_11815.x ? i_emissive.x : _11814.x, _11815.y ? i_emissive.y : _11814.y, _11815.z ? i_emissive.z : _11814.z);
                            }
                            else
                            {
                                _13195 = _5533;
                            }
                            _13194 = _13195;
                        }
                        _13193 = _13194;
                    }
                    _13192 = _13193;
                }
                _13191 = _13192;
            }
            _13190 = _13191;
        }
        float _13207;
        if ((_4715 & 8388608u) != 0u)
        {
            _13207 = i_baseColor.w * _12607;
        }
        else
        {
            _13207 = i_baseColor.w;
        }
        vec3 _13205;
        if (_4727 > 0.0040000001899898052215576171875)
        {
            vec3 _5660 = -_1611.SunLight.direction;
            bvec3 _5661 = bvec3(_1601.Globals.hasSun != 0u);
            vec3 _5662 = vec3(_5661.x ? _5660.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5661.y ? _5660.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5661.z ? _5660.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5670 = _1611.SunLight.color * _1611.SunLight.intensity;
            bvec3 _5671 = bvec3(_1601.Globals.hasSun != 0u);
            float _11836 = clamp(dot(_12608, normalize(_4895 + _5662)), 0.0, 1.0);
            float _11854 = ((_11836 * _11836) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11875 = reflect(-_4895, _12608);
            vec3 _11906 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11875.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11915 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11875.y * (-2.5), 0.0, 1.0)));
            bvec3 _11916 = bvec3(_11875.y >= 0.0);
            _13205 = _13190 + ((((vec3(_5671.x ? _5670.x : vec3(1.0).x, _5671.y ? _5670.y : vec3(1.0).y, _5671.z ? _5670.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11854) * _11854, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12608, _4895), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12608, _5662), 0.0, 1.0)) + ((((vec3(_11916.x ? _11906.x : _11915.x, _11916.y ? _11906.y : _11915.y, _11916.z ? _11906.z : _11915.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12608, _4895), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4949, 5.0)))) * 0.550000011920928955078125)) * _4727);
        }
        else
        {
            _13205 = _13190;
        }
        vec3 _13208;
        float _13218;
        if (_4732 > 0.0040000001899898052215576171875)
        {
            float _5706 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4949, 5.0));
            vec3 _11946 = reflect(-_4895, _12608);
            vec3 _11977 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11946.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11986 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11946.y * (-2.5), 0.0, 1.0)));
            bvec3 _11987 = bvec3(_11946.y >= 0.0);
            vec3 _11995 = mix(vec3(0.07999999821186065673828125), mix(_12610, vec3(1.0), vec3(_5706)), vec3(0.85000002384185791015625));
            _13218 = mix(_13207, clamp((_5706 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4732);
            _13208 = mix(_13205, (((vec3(_11987.x ? _11977.x : _11986.x, _11987.y ? _11977.y : _11986.y, _11987.z ? _11977.z : _11986.z) * (_11995 + ((vec3(1.0) - _11995) * pow(clamp(1.0 - clamp(dot(_12608, _4895), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4924 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13205 * 0.3499999940395355224609375), vec3(_4732));
        }
        else
        {
            _13218 = _13207;
            _13208 = _13205;
        }
        vec3 _13210;
        if (i_fogParams.z > 0.0)
        {
            _13210 = mix(_13208, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13210 = _13208;
        }
        vec3 _13212;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13211;
            if (_1601.Globals.hasSun != 0u)
            {
                _13211 = mix(i_aerialColor.xyz, _1611.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4895, -_1611.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13211 = i_aerialColor.xyz;
            }
            _13212 = mix(_13210, _13211, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13212 = _13210;
        }
        if (_4722 == 1)
        {
            vec3 _12024 = clamp(_13212, vec3(0.0), vec3(1.0));
            _13221 = vec4(mix(pow((_12024 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12024 * vec3(0.077399380505084991455078125), step(_12024, vec3(0.040449999272823333740234375))), _13218);
            break;
        }
        uint _5852 = (_1601.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13214;
        do
        {
            if (_5852 == 1u)
            {
                vec3 _12069 = max(_13212, vec3(0.0));
                vec3 _12087 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12069), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12069), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12069)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12114 = _12087 * _12087;
                vec3 _12117 = _12114 * _12114;
                vec3 _12142 = (((((((_12117 * 15.5) * _12114) - ((_12117 * 40.1399993896484375) * _12087)) + (_12117 * 31.95999908447265625)) - ((_12114 * 6.868000030517578125) * _12087)) + (_12114 * 0.4298000037670135498046875)) + (_12087 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12100 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12142), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12142), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12142)), vec3(0.0), vec3(1.0));
                _13214 = mix(vec3(0.0), pow(max(_12100, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12100));
                break;
            }
            if (_5852 == 2u)
            {
                vec3 _13213;
                do
                {
                    vec3 _12155 = max(_13212, vec3(0.0));
                    vec3 _12145 = _12155;
                    float _12163 = min(_12145.x, min(_12145.y, _12145.z));
                    _12145 = _12155 - vec3((_12163 < 0.07999999821186065673828125) ? (_12163 - ((6.25 * _12163) * _12163)) : 0.039999999105930328369140625);
                    float _12178 = _12145.x;
                    float _12180 = _12145.y;
                    float _12182 = _12145.z;
                    float _12184 = max(_12178, max(_12180, _12182));
                    if (_12184 < 0.7599999904632568359375)
                    {
                        _13213 = _12145;
                        break;
                    }
                    float _12194 = 1.0 - (0.057599999010562896728515625 / (_12184 + (-0.519999980926513671875)));
                    vec3 _12198 = _12145;
                    vec3 _12199 = _12198 * (_12194 / _12184);
                    _12145 = _12199;
                    _13213 = mix(_12199, vec3(_12194), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12184 - _12194)) + 1.0))));
                    break;
                } while(false);
                _13214 = _13213;
                break;
            }
            _13214 = clamp((_13212 * ((_13212 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13212 * ((_13212 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13221 = vec4(_13214, _13218);
        break;
    } while(false);
    _entryPointOutput = _13221;
}

