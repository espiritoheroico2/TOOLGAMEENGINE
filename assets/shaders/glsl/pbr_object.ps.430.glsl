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
    vec4 _13276;
    do
    {
        vec2 _4727 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4730 = dFdx(i_worldPos);
        vec3 _4733 = dFdy(i_worldPos);
        vec2 _4735 = dFdx(_4727);
        vec2 _4469 = _4735;
        vec2 _4737 = dFdy(_4727);
        vec2 _4470 = _4737;
        uint _4744 = uint(max(i_texInfo.z, 0.0));
        int _4751 = int((_4744 >> 1u) & 15u);
        float _4756 = float((_4744 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4761 = float((_4744 >> 12u) & 127u) * 0.0078740157186985015869140625;
        float _12662;
        vec3 _12665;
        if ((_4744 & 1u) != 0u)
        {
            vec4 _4783 = textureGrad(AlbedoMap, _4727, _4735, _4737);
            vec4 _4482 = _4783;
            _12665 = i_baseColor.xyz * _4783.xyz;
            _12662 = _4482.w;
        }
        else
        {
            _12665 = i_baseColor.xyz;
            _12662 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12662) < i_normalInfo.y))
        {
            discard;
        }
        uint _4813 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4816 = float(_4813 & 1u);
        uint _4819 = (_4813 >> 1u) & 63u;
        vec3 _4822 = normalize(i_normal);
        vec3 _12663;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _4833 = textureGrad(NormalMap, _4727, _4735, _4737);
            vec4 _4489 = _4833;
            vec2 _4838 = (_4833.xy * 2.0) - vec2(1.0);
            vec2 _4490 = _4838;
            vec3 _4492 = vec3(_4490.x, -_4490.y, (_4489.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4838, _4838))) : ((_4489.z * 2.0) - 1.0));
            vec3 _4862 = cross(_4733, _4822);
            vec3 _4865 = cross(_4822, _4730);
            vec3 _4874 = (_4862 * _4469.x) + (_4865 * _4470.x);
            vec3 _4883 = (_4862 * _4469.y) + (_4865 * _4470.y);
            float _4892 = inversesqrt(max(max(dot(_4874, _4874), dot(_4883, _4883)), 9.9999999600419720025001879548654e-13));
            _12663 = normalize(mix(_4822, normalize(((_4874 * (_4492.x * _4892)) + (_4883 * (_4492.y * _4892))) + (_4822 * _4492.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12663 = _4822;
        }
        vec3 _4924 = normalize(i_toCam);
        vec3 _4931 = dFdx(_12663);
        vec3 _4933 = dFdy(_12663);
        float _4953 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4931, _4931) + dot(_4933, _4933))), 0.0, 1.0)), 0.04500000178813934326171875);
        uvec2 _5879 = uvec2(textureSize(AoMap, 0));
        vec4 _5917 = texelFetch(AoMap, ivec3(min(ivec2(gl_FragCoord.xy), (ivec2(int(_5879.x), int(_5879.y)) - ivec2(1))), 0).xy, 0);
        float _5918 = _5917.x;
        float _4964 = max(dot(_12663, _4924), 9.9999997473787516355514526367188e-05);
        vec3 _4968 = mix(vec3(0.039999999105930328369140625), _12665, vec3(i_material.x));
        vec2 _5935 = (clamp(vec2(clamp(_4964, 0.0, 1.0), clamp(_4953, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _5937 = ivec2(_5935);
        ivec2 _5921 = _5937;
        ivec2 _5941 = min((_5937 + ivec2(1)), ivec2(31));
        ivec2 _5922 = _5941;
        vec2 _5923 = _5935 - vec2(_5937);
        vec2 _4507 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_5937, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5922.x, _5921.y, 0).xy, 0).xy), vec2(_5923.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_5921.x, _5922.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5941, 0).xy, 0).xy), vec2(_5923.x)), vec2(_5923.y));
        vec3 _4980 = (_4968 * _4507.x) + vec3(_4507.y);
        float _4988 = 1.0 - clamp(_4507.x + _4507.y, 0.0, 1.0);
        vec3 _4995 = _4968 + ((vec3(1.0) - _4968) * vec3(0.0476190485060214996337890625));
        vec3 _5010 = _4980 + (((_4980 * _4995) * _4988) / max(vec3(1.0) - (_4995 * _4988), vec3(9.9999997473787516355514526367188e-05)));
        float _6028 = _4953 * _4953;
        float _6031 = clamp(1.0 - _6028, 0.0, 1.0);
        vec4 _5052 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4519 = _5052;
        vec3 _4521 = _12663;
        vec3 _6122 = (((((((_1885.Ibl.sh[0].xyz + (_1885.Ibl.sh[1].xyz * _4521.y)) + (_1885.Ibl.sh[2].xyz * _4521.z)) + (_1885.Ibl.sh[3].xyz * _4521.x)) + (_1885.Ibl.sh[4].xyz * (_4521.x * _4521.y))) + (_1885.Ibl.sh[5].xyz * (_4521.y * _4521.z))) + (_1885.Ibl.sh[6].xyz * (((3.0 * _4521.z) * _4521.z) - 1.0))) + (_1885.Ibl.sh[7].xyz * (_4521.x * _4521.z))) + (_1885.Ibl.sh[8].xyz * ((_4521.x * _4521.x) - (_4521.y * _4521.y)));
        vec3 _4523 = normalize(mix(_12663, (_12663 * (2.0 * dot(_12663, _4924))) - _4924, vec3(_6031 * (sqrt(_6031) + _6028))));
        vec3 _6209 = (((((((_1885.Ibl.sh[0].xyz + (_1885.Ibl.sh[1].xyz * _4523.y)) + (_1885.Ibl.sh[2].xyz * _4523.z)) + (_1885.Ibl.sh[3].xyz * _4523.x)) + (_1885.Ibl.sh[4].xyz * (_4523.x * _4523.y))) + (_1885.Ibl.sh[5].xyz * (_4523.y * _4523.z))) + (_1885.Ibl.sh[6].xyz * (((3.0 * _4523.z) * _4523.z) - 1.0))) + (_1885.Ibl.sh[7].xyz * (_4523.x * _4523.z))) + (_1885.Ibl.sh[8].xyz * ((_4523.x * _4523.x) - (_4523.y * _4523.y)));
        vec3 _12774;
        if (_1605.Globals.hasSun != 0u)
        {
            vec3 _12666;
            do
            {
                float _6501 = clamp(dot(_12663, -_1615.SunLight.direction), 0.0, 1.0);
                if (_6501 <= 0.0)
                {
                    _12666 = vec3(0.0);
                    break;
                }
                vec3 _6510 = normalize(_4924 - _1615.SunLight.direction);
                float _6516 = max(dot(_12663, _4924), 9.9999997473787516355514526367188e-05);
                float _6521 = clamp(dot(_12663, _6510), 0.0, 1.0);
                vec3 _6532 = mix(vec3(0.039999999105930328369140625), _12665, vec3(i_material.x));
                float _6576 = clamp(1.0 - clamp(dot(_4924, _6510), 0.0, 1.0), 0.0, 1.0);
                float _6579 = _6576 * _6576;
                vec3 _6590 = _6532 + ((vec3(1.0) - _6532) * ((_6579 * _6579) * _6576));
                float _6598 = max(_4953, 0.04500000178813934326171875);
                float _6601 = _6598 * _6598;
                float _6604 = _6601 * _6601;
                float _6612 = max(((_6521 * _6521) * (_6604 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6626 = max(_4953, 0.04500000178813934326171875);
                float _6633 = ((_6626 * _6626) * _6626) * _6626;
                _12666 = ((((((vec3(1.0) - _6590) * (1.0 - i_material.x)) * _12665) * vec3(0.3183098733425140380859375)) + (_6590 * ((_6604 / ((3.1415927410125732421875 * _6612) * _6612)) * (0.5 / max((_6501 * sqrt(((_6516 * _6516) * (1.0 - _6633)) + _6633)) + (_6516 * sqrt(((_6501 * _6501) * (1.0 - _6633)) + _6633)), 9.9999997473787516355514526367188e-06))))) * (_1615.SunLight.color * _1615.SunLight.intensity)) * _6501;
                break;
            } while(false);
            vec3 _12745;
            if ((_4816 > 0.5) && any(greaterThan(_12666, vec3(0.0))))
            {
                float _12720;
                do
                {
                    if (i_sunFromRt > 0.5)
                    {
                        _12720 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12719;
                    do
                    {
                        uint _12667;
                        _12667 = 0u;
                        uint _6724;
                        for (; (_12667 < _775.Csm.cascadeCount) && (i_viewDepth > _775.Csm.cascades[_12667].splitFar); _12667 = _6724)
                        {
                            _6724 = _12667 + uint(1);
                        }
                        if (_12667 >= _775.Csm.cascadeCount)
                        {
                            _12719 = 1.0;
                            break;
                        }
                        float _12687;
                        do
                        {
                            vec4 _6858 = vec4(i_worldPos + (_12663 * (_775.Csm.normalBias * _775.Csm.cascades[_12667].texelWorldSize)), 1.0) * _775.Csm.cascades[_12667].viewProj;
                            vec3 _6799 = _6858.xyz;
                            if (any(greaterThan(abs(_6858.xy), vec2(1.0))) || (_6799.z > 1.0))
                            {
                                _12687 = 1.0;
                                break;
                            }
                            float _6878 = _6799.z - (_775.Csm.depthBias / _775.Csm.cascades[_12667].depthRange);
                            vec2 _6891 = vec2((_6799.x * 0.5) + 0.5, 0.5 - (_6799.y * 0.5)) * _775.Csm.shadowMapSize;
                            int _6894 = int(_775.Csm.shadowMapSize) - 1;
                            vec2 _6897 = _6891 - vec2(0.5);
                            float _12678;
                            if (_775.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6905 = floor(_6891);
                                vec2 _6807 = _6897 - _6905;
                                float _6808[3] = float[]((0.5 * (0.5 - _6807.x)) * (0.5 - _6807.x), 0.75 - (_6807.x * _6807.x), (0.5 * (0.5 + _6807.x)) * (0.5 + _6807.x));
                                float _6809[3] = float[]((0.5 * (0.5 - _6807.y)) * (0.5 - _6807.y), 0.75 - (_6807.y * _6807.y), (0.5 * (0.5 + _6807.y)) * (0.5 + _6807.y));
                                ivec2 _6975 = clamp(ivec2(_6905) + ivec2(-1), ivec2(0), ivec2(_6894));
                                float _12683;
                                do
                                {
                                    if (_12667 == 0u)
                                    {
                                        _12683 = texelFetch(CsmMap0, ivec3(_6975, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 1u)
                                    {
                                        _12683 = texelFetch(CsmMap1, ivec3(_6975, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 2u)
                                    {
                                        _12683 = texelFetch(CsmMap2, ivec3(_6975, 0).xy, 0).x;
                                        break;
                                    }
                                    _12683 = texelFetch(CsmMap3, ivec3(_6975, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18911 = clamp(ivec2(_6905) + ivec2(0, -1), ivec2(0), ivec2(_6894));
                                float _18972;
                                do
                                {
                                    if (_12667 == 0u)
                                    {
                                        _18972 = texelFetch(CsmMap0, ivec3(_18911, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 1u)
                                    {
                                        _18972 = texelFetch(CsmMap1, ivec3(_18911, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 2u)
                                    {
                                        _18972 = texelFetch(CsmMap2, ivec3(_18911, 0).xy, 0).x;
                                        break;
                                    }
                                    _18972 = texelFetch(CsmMap3, ivec3(_18911, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18991 = clamp(ivec2(_6905) + ivec2(1, -1), ivec2(0), ivec2(_6894));
                                float _19052;
                                do
                                {
                                    if (_12667 == 0u)
                                    {
                                        _19052 = texelFetch(CsmMap0, ivec3(_18991, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 1u)
                                    {
                                        _19052 = texelFetch(CsmMap1, ivec3(_18991, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 2u)
                                    {
                                        _19052 = texelFetch(CsmMap2, ivec3(_18991, 0).xy, 0).x;
                                        break;
                                    }
                                    _19052 = texelFetch(CsmMap3, ivec3(_18991, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19075 = clamp(ivec2(_6905) + ivec2(-1, 0), ivec2(0), ivec2(_6894));
                                float _19136;
                                do
                                {
                                    if (_12667 == 0u)
                                    {
                                        _19136 = texelFetch(CsmMap0, ivec3(_19075, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 1u)
                                    {
                                        _19136 = texelFetch(CsmMap1, ivec3(_19075, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 2u)
                                    {
                                        _19136 = texelFetch(CsmMap2, ivec3(_19075, 0).xy, 0).x;
                                        break;
                                    }
                                    _19136 = texelFetch(CsmMap3, ivec3(_19075, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19153 = clamp(ivec2(_6905), ivec2(0), ivec2(_6894));
                                float _19214;
                                do
                                {
                                    if (_12667 == 0u)
                                    {
                                        _19214 = texelFetch(CsmMap0, ivec3(_19153, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 1u)
                                    {
                                        _19214 = texelFetch(CsmMap1, ivec3(_19153, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 2u)
                                    {
                                        _19214 = texelFetch(CsmMap2, ivec3(_19153, 0).xy, 0).x;
                                        break;
                                    }
                                    _19214 = texelFetch(CsmMap3, ivec3(_19153, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19231 = clamp(ivec2(_6905) + ivec2(1, 0), ivec2(0), ivec2(_6894));
                                float _19292;
                                do
                                {
                                    if (_12667 == 0u)
                                    {
                                        _19292 = texelFetch(CsmMap0, ivec3(_19231, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 1u)
                                    {
                                        _19292 = texelFetch(CsmMap1, ivec3(_19231, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 2u)
                                    {
                                        _19292 = texelFetch(CsmMap2, ivec3(_19231, 0).xy, 0).x;
                                        break;
                                    }
                                    _19292 = texelFetch(CsmMap3, ivec3(_19231, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19318 = clamp(ivec2(_6905) + ivec2(-1, 1), ivec2(0), ivec2(_6894));
                                float _19379;
                                do
                                {
                                    if (_12667 == 0u)
                                    {
                                        _19379 = texelFetch(CsmMap0, ivec3(_19318, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 1u)
                                    {
                                        _19379 = texelFetch(CsmMap1, ivec3(_19318, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 2u)
                                    {
                                        _19379 = texelFetch(CsmMap2, ivec3(_19318, 0).xy, 0).x;
                                        break;
                                    }
                                    _19379 = texelFetch(CsmMap3, ivec3(_19318, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19396 = clamp(ivec2(_6905) + ivec2(0, 1), ivec2(0), ivec2(_6894));
                                float _19457;
                                do
                                {
                                    if (_12667 == 0u)
                                    {
                                        _19457 = texelFetch(CsmMap0, ivec3(_19396, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 1u)
                                    {
                                        _19457 = texelFetch(CsmMap1, ivec3(_19396, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 2u)
                                    {
                                        _19457 = texelFetch(CsmMap2, ivec3(_19396, 0).xy, 0).x;
                                        break;
                                    }
                                    _19457 = texelFetch(CsmMap3, ivec3(_19396, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19474 = clamp(ivec2(_6905) + ivec2(1), ivec2(0), ivec2(_6894));
                                float _19535;
                                do
                                {
                                    if (_12667 == 0u)
                                    {
                                        _19535 = texelFetch(CsmMap0, ivec3(_19474, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 1u)
                                    {
                                        _19535 = texelFetch(CsmMap1, ivec3(_19474, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12667 == 2u)
                                    {
                                        _19535 = texelFetch(CsmMap2, ivec3(_19474, 0).xy, 0).x;
                                        break;
                                    }
                                    _19535 = texelFetch(CsmMap3, ivec3(_19474, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19539 = (((((((((_6808[0] * _6809[0]) * float(_6878 <= _12683)) + ((_6808[1] * _6809[0]) * float(_6878 <= _18972))) + ((_6808[2] * _6809[0]) * float(_6878 <= _19052))) + ((_6808[0] * _6809[1]) * float(_6878 <= _19136))) + ((_6808[1] * _6809[1]) * float(_6878 <= _19214))) + ((_6808[2] * _6809[1]) * float(_6878 <= _19292))) + ((_6808[0] * _6809[2]) * float(_6878 <= _19379))) + ((_6808[1] * _6809[2]) * float(_6878 <= _19457))) + ((_6808[2] * _6809[2]) * float(_6878 <= _19535));
                                _12678 = _19539;
                            }
                            else
                            {
                                float _12680;
                                if (_775.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7006 = floor(_6897);
                                    vec2 _6816 = _6897 - _7006;
                                    ivec2 _7028 = clamp(ivec2(_7006), ivec2(0), ivec2(_6894));
                                    float _12672;
                                    do
                                    {
                                        if (_12667 == 0u)
                                        {
                                            _12672 = texelFetch(CsmMap0, ivec3(_7028, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 1u)
                                        {
                                            _12672 = texelFetch(CsmMap1, ivec3(_7028, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 2u)
                                        {
                                            _12672 = texelFetch(CsmMap2, ivec3(_7028, 0).xy, 0).x;
                                            break;
                                        }
                                        _12672 = texelFetch(CsmMap3, ivec3(_7028, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19555 = clamp(ivec2(_7006) + ivec2(1, 0), ivec2(0), ivec2(_6894));
                                    float _19626;
                                    do
                                    {
                                        if (_12667 == 0u)
                                        {
                                            _19626 = texelFetch(CsmMap0, ivec3(_19555, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 1u)
                                        {
                                            _19626 = texelFetch(CsmMap1, ivec3(_19555, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 2u)
                                        {
                                            _19626 = texelFetch(CsmMap2, ivec3(_19555, 0).xy, 0).x;
                                            break;
                                        }
                                        _19626 = texelFetch(CsmMap3, ivec3(_19555, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19647 = clamp(ivec2(_7006) + ivec2(0, 1), ivec2(0), ivec2(_6894));
                                    float _19718;
                                    do
                                    {
                                        if (_12667 == 0u)
                                        {
                                            _19718 = texelFetch(CsmMap0, ivec3(_19647, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 1u)
                                        {
                                            _19718 = texelFetch(CsmMap1, ivec3(_19647, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 2u)
                                        {
                                            _19718 = texelFetch(CsmMap2, ivec3(_19647, 0).xy, 0).x;
                                            break;
                                        }
                                        _19718 = texelFetch(CsmMap3, ivec3(_19647, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19733 = clamp(ivec2(_7006) + ivec2(1), ivec2(0), ivec2(_6894));
                                    float _19804;
                                    do
                                    {
                                        if (_12667 == 0u)
                                        {
                                            _19804 = texelFetch(CsmMap0, ivec3(_19733, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 1u)
                                        {
                                            _19804 = texelFetch(CsmMap1, ivec3(_19733, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 2u)
                                        {
                                            _19804 = texelFetch(CsmMap2, ivec3(_19733, 0).xy, 0).x;
                                            break;
                                        }
                                        _19804 = texelFetch(CsmMap3, ivec3(_19733, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12680 = (((((1.0 - _6816.x) * (1.0 - _6816.y)) * float(_6878 <= _12672)) + ((_6816.x * (1.0 - _6816.y)) * float(_6878 <= _19626))) + (((1.0 - _6816.x) * _6816.y) * float(_6878 <= _19718))) + ((_6816.x * _6816.y) * float(_6878 <= _19804));
                                }
                                else
                                {
                                    ivec2 _7070 = clamp(ivec2(floor(_6891)), ivec2(0), ivec2(_6894));
                                    float _12668;
                                    do
                                    {
                                        if (_12667 == 0u)
                                        {
                                            _12668 = texelFetch(CsmMap0, ivec3(_7070, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 1u)
                                        {
                                            _12668 = texelFetch(CsmMap1, ivec3(_7070, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12667 == 2u)
                                        {
                                            _12668 = texelFetch(CsmMap2, ivec3(_7070, 0).xy, 0).x;
                                            break;
                                        }
                                        _12668 = texelFetch(CsmMap3, ivec3(_7070, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12680 = float(_6878 <= _12668);
                                }
                                _12678 = _12680;
                            }
                            _12687 = _12678;
                            break;
                        } while(false);
                        float _6757 = _775.Csm.blendFraction * (_775.Csm.cascades[_12667].splitFar - _775.Csm.cascades[_12667].splitNear);
                        float _12718;
                        if ((((_12667 + 1u) < _775.Csm.cascadeCount) && (_6757 > 0.0)) && (i_viewDepth > (_775.Csm.cascades[_12667].splitFar - _6757)))
                        {
                            uint _6785 = _12667 + 1u;
                            float _12717;
                            do
                            {
                                vec4 _7358 = vec4(i_worldPos + (_12663 * (_775.Csm.normalBias * _775.Csm.cascades[_6785].texelWorldSize)), 1.0) * _775.Csm.cascades[_6785].viewProj;
                                vec3 _7299 = _7358.xyz;
                                if (any(greaterThan(abs(_7358.xy), vec2(1.0))) || (_7299.z > 1.0))
                                {
                                    _12717 = 1.0;
                                    break;
                                }
                                float _7378 = _7299.z - (_775.Csm.depthBias / _775.Csm.cascades[_6785].depthRange);
                                vec2 _7391 = vec2((_7299.x * 0.5) + 0.5, 0.5 - (_7299.y * 0.5)) * _775.Csm.shadowMapSize;
                                int _7394 = int(_775.Csm.shadowMapSize) - 1;
                                vec2 _7397 = _7391 - vec2(0.5);
                                float _12708;
                                if (_775.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7405 = floor(_7391);
                                    vec2 _7307 = _7397 - _7405;
                                    float _7308[3] = float[]((0.5 * (0.5 - _7307.x)) * (0.5 - _7307.x), 0.75 - (_7307.x * _7307.x), (0.5 * (0.5 + _7307.x)) * (0.5 + _7307.x));
                                    float _7309[3] = float[]((0.5 * (0.5 - _7307.y)) * (0.5 - _7307.y), 0.75 - (_7307.y * _7307.y), (0.5 * (0.5 + _7307.y)) * (0.5 + _7307.y));
                                    ivec2 _7475 = clamp(ivec2(_7405) + ivec2(-1), ivec2(0), ivec2(_7394));
                                    float _12713;
                                    do
                                    {
                                        if (_6785 == 0u)
                                        {
                                            _12713 = texelFetch(CsmMap0, ivec3(_7475, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 1u)
                                        {
                                            _12713 = texelFetch(CsmMap1, ivec3(_7475, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 2u)
                                        {
                                            _12713 = texelFetch(CsmMap2, ivec3(_7475, 0).xy, 0).x;
                                            break;
                                        }
                                        _12713 = texelFetch(CsmMap3, ivec3(_7475, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _17996 = clamp(ivec2(_7405) + ivec2(0, -1), ivec2(0), ivec2(_7394));
                                    float _18057;
                                    do
                                    {
                                        if (_6785 == 0u)
                                        {
                                            _18057 = texelFetch(CsmMap0, ivec3(_17996, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 1u)
                                        {
                                            _18057 = texelFetch(CsmMap1, ivec3(_17996, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 2u)
                                        {
                                            _18057 = texelFetch(CsmMap2, ivec3(_17996, 0).xy, 0).x;
                                            break;
                                        }
                                        _18057 = texelFetch(CsmMap3, ivec3(_17996, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18076 = clamp(ivec2(_7405) + ivec2(1, -1), ivec2(0), ivec2(_7394));
                                    float _18137;
                                    do
                                    {
                                        if (_6785 == 0u)
                                        {
                                            _18137 = texelFetch(CsmMap0, ivec3(_18076, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 1u)
                                        {
                                            _18137 = texelFetch(CsmMap1, ivec3(_18076, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 2u)
                                        {
                                            _18137 = texelFetch(CsmMap2, ivec3(_18076, 0).xy, 0).x;
                                            break;
                                        }
                                        _18137 = texelFetch(CsmMap3, ivec3(_18076, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18160 = clamp(ivec2(_7405) + ivec2(-1, 0), ivec2(0), ivec2(_7394));
                                    float _18221;
                                    do
                                    {
                                        if (_6785 == 0u)
                                        {
                                            _18221 = texelFetch(CsmMap0, ivec3(_18160, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 1u)
                                        {
                                            _18221 = texelFetch(CsmMap1, ivec3(_18160, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 2u)
                                        {
                                            _18221 = texelFetch(CsmMap2, ivec3(_18160, 0).xy, 0).x;
                                            break;
                                        }
                                        _18221 = texelFetch(CsmMap3, ivec3(_18160, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18238 = clamp(ivec2(_7405), ivec2(0), ivec2(_7394));
                                    float _18299;
                                    do
                                    {
                                        if (_6785 == 0u)
                                        {
                                            _18299 = texelFetch(CsmMap0, ivec3(_18238, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 1u)
                                        {
                                            _18299 = texelFetch(CsmMap1, ivec3(_18238, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 2u)
                                        {
                                            _18299 = texelFetch(CsmMap2, ivec3(_18238, 0).xy, 0).x;
                                            break;
                                        }
                                        _18299 = texelFetch(CsmMap3, ivec3(_18238, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18316 = clamp(ivec2(_7405) + ivec2(1, 0), ivec2(0), ivec2(_7394));
                                    float _18377;
                                    do
                                    {
                                        if (_6785 == 0u)
                                        {
                                            _18377 = texelFetch(CsmMap0, ivec3(_18316, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 1u)
                                        {
                                            _18377 = texelFetch(CsmMap1, ivec3(_18316, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 2u)
                                        {
                                            _18377 = texelFetch(CsmMap2, ivec3(_18316, 0).xy, 0).x;
                                            break;
                                        }
                                        _18377 = texelFetch(CsmMap3, ivec3(_18316, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18403 = clamp(ivec2(_7405) + ivec2(-1, 1), ivec2(0), ivec2(_7394));
                                    float _18464;
                                    do
                                    {
                                        if (_6785 == 0u)
                                        {
                                            _18464 = texelFetch(CsmMap0, ivec3(_18403, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 1u)
                                        {
                                            _18464 = texelFetch(CsmMap1, ivec3(_18403, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 2u)
                                        {
                                            _18464 = texelFetch(CsmMap2, ivec3(_18403, 0).xy, 0).x;
                                            break;
                                        }
                                        _18464 = texelFetch(CsmMap3, ivec3(_18403, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18481 = clamp(ivec2(_7405) + ivec2(0, 1), ivec2(0), ivec2(_7394));
                                    float _18542;
                                    do
                                    {
                                        if (_6785 == 0u)
                                        {
                                            _18542 = texelFetch(CsmMap0, ivec3(_18481, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 1u)
                                        {
                                            _18542 = texelFetch(CsmMap1, ivec3(_18481, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 2u)
                                        {
                                            _18542 = texelFetch(CsmMap2, ivec3(_18481, 0).xy, 0).x;
                                            break;
                                        }
                                        _18542 = texelFetch(CsmMap3, ivec3(_18481, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18559 = clamp(ivec2(_7405) + ivec2(1), ivec2(0), ivec2(_7394));
                                    float _18620;
                                    do
                                    {
                                        if (_6785 == 0u)
                                        {
                                            _18620 = texelFetch(CsmMap0, ivec3(_18559, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 1u)
                                        {
                                            _18620 = texelFetch(CsmMap1, ivec3(_18559, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6785 == 2u)
                                        {
                                            _18620 = texelFetch(CsmMap2, ivec3(_18559, 0).xy, 0).x;
                                            break;
                                        }
                                        _18620 = texelFetch(CsmMap3, ivec3(_18559, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18624 = (((((((((_7308[0] * _7309[0]) * float(_7378 <= _12713)) + ((_7308[1] * _7309[0]) * float(_7378 <= _18057))) + ((_7308[2] * _7309[0]) * float(_7378 <= _18137))) + ((_7308[0] * _7309[1]) * float(_7378 <= _18221))) + ((_7308[1] * _7309[1]) * float(_7378 <= _18299))) + ((_7308[2] * _7309[1]) * float(_7378 <= _18377))) + ((_7308[0] * _7309[2]) * float(_7378 <= _18464))) + ((_7308[1] * _7309[2]) * float(_7378 <= _18542))) + ((_7308[2] * _7309[2]) * float(_7378 <= _18620));
                                    _12708 = _18624;
                                }
                                else
                                {
                                    float _12710;
                                    if (_775.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7506 = floor(_7397);
                                        vec2 _7316 = _7397 - _7506;
                                        ivec2 _7528 = clamp(ivec2(_7506), ivec2(0), ivec2(_7394));
                                        float _12702;
                                        do
                                        {
                                            if (_6785 == 0u)
                                            {
                                                _12702 = texelFetch(CsmMap0, ivec3(_7528, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 1u)
                                            {
                                                _12702 = texelFetch(CsmMap1, ivec3(_7528, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 2u)
                                            {
                                                _12702 = texelFetch(CsmMap2, ivec3(_7528, 0).xy, 0).x;
                                                break;
                                            }
                                            _12702 = texelFetch(CsmMap3, ivec3(_7528, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18640 = clamp(ivec2(_7506) + ivec2(1, 0), ivec2(0), ivec2(_7394));
                                        float _18711;
                                        do
                                        {
                                            if (_6785 == 0u)
                                            {
                                                _18711 = texelFetch(CsmMap0, ivec3(_18640, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 1u)
                                            {
                                                _18711 = texelFetch(CsmMap1, ivec3(_18640, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 2u)
                                            {
                                                _18711 = texelFetch(CsmMap2, ivec3(_18640, 0).xy, 0).x;
                                                break;
                                            }
                                            _18711 = texelFetch(CsmMap3, ivec3(_18640, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18732 = clamp(ivec2(_7506) + ivec2(0, 1), ivec2(0), ivec2(_7394));
                                        float _18803;
                                        do
                                        {
                                            if (_6785 == 0u)
                                            {
                                                _18803 = texelFetch(CsmMap0, ivec3(_18732, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 1u)
                                            {
                                                _18803 = texelFetch(CsmMap1, ivec3(_18732, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 2u)
                                            {
                                                _18803 = texelFetch(CsmMap2, ivec3(_18732, 0).xy, 0).x;
                                                break;
                                            }
                                            _18803 = texelFetch(CsmMap3, ivec3(_18732, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18818 = clamp(ivec2(_7506) + ivec2(1), ivec2(0), ivec2(_7394));
                                        float _18889;
                                        do
                                        {
                                            if (_6785 == 0u)
                                            {
                                                _18889 = texelFetch(CsmMap0, ivec3(_18818, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 1u)
                                            {
                                                _18889 = texelFetch(CsmMap1, ivec3(_18818, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 2u)
                                            {
                                                _18889 = texelFetch(CsmMap2, ivec3(_18818, 0).xy, 0).x;
                                                break;
                                            }
                                            _18889 = texelFetch(CsmMap3, ivec3(_18818, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12710 = (((((1.0 - _7316.x) * (1.0 - _7316.y)) * float(_7378 <= _12702)) + ((_7316.x * (1.0 - _7316.y)) * float(_7378 <= _18711))) + (((1.0 - _7316.x) * _7316.y) * float(_7378 <= _18803))) + ((_7316.x * _7316.y) * float(_7378 <= _18889));
                                    }
                                    else
                                    {
                                        ivec2 _7570 = clamp(ivec2(floor(_7391)), ivec2(0), ivec2(_7394));
                                        float _12698;
                                        do
                                        {
                                            if (_6785 == 0u)
                                            {
                                                _12698 = texelFetch(CsmMap0, ivec3(_7570, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 1u)
                                            {
                                                _12698 = texelFetch(CsmMap1, ivec3(_7570, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6785 == 2u)
                                            {
                                                _12698 = texelFetch(CsmMap2, ivec3(_7570, 0).xy, 0).x;
                                                break;
                                            }
                                            _12698 = texelFetch(CsmMap3, ivec3(_7570, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12710 = float(_7378 <= _12698);
                                    }
                                    _12708 = _12710;
                                }
                                _12717 = _12708;
                                break;
                            } while(false);
                            _12718 = mix(_12687, _12717, clamp((i_viewDepth - (_775.Csm.cascades[_12667].splitFar - _6757)) / _6757, 0.0, 1.0));
                        }
                        else
                        {
                            _12718 = _12687;
                        }
                        _12719 = _12718;
                        break;
                    } while(false);
                    _12720 = _12719;
                    break;
                } while(false);
                _12745 = _12666 * _12720;
            }
            else
            {
                _12745 = _12666;
            }
            _12774 = _12745;
        }
        else
        {
            _12774 = vec3(0.0);
        }
        uvec3 _7799 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1668.ClusterGridData.tileSizePx)), uvec2(_1668.ClusterGridData.gridX - 1u, _1668.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1668.ClusterGridData.zNear)) * _1668.ClusterGridData.sliceScale) + _1668.ClusterGridData.sliceBias), 0.0, float(_1668.ClusterGridData.gridZ - 1u))));
        uint _7865 = (_7799.x + (_7799.y * _1668.ClusterGridData.gridX)) + ((_7799.z * _1668.ClusterGridData.gridX) * _1668.ClusterGridData.gridY);
        vec3 _12773;
        _12773 = _12774;
        mat4 _12342[6];
        mat4 _12362[6];
        vec3 _13368;
        for (uint _12772 = 0u; _12772 < LightGrid_1._data[_7865].count; _12773 = _13368, _12772++)
        {
            uint _6350 = LightGrid_1._data[_7865].offset + _12772;
            if (LightIndexList_1._data[_6350] < _1668.ClusterGridData.numPointLights)
            {
                vec3 _7880 = PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].position - i_worldPos;
                float _7882 = length(_7880);
                vec3 _7887 = _7880 / vec3(max(_7882, 9.9999997473787516355514526367188e-05));
                float _7909 = _7882 / PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].radius;
                float _7912 = _7909 * _7909;
                float _7917 = clamp(1.0 - (_7912 * _7912), 0.0, 1.0);
                vec3 _13310;
                do
                {
                    float _7952 = clamp(dot(_12663, _7887), 0.0, 1.0);
                    if (_7952 <= 0.0)
                    {
                        _13310 = vec3(0.0);
                        break;
                    }
                    vec3 _7961 = normalize(_4924 + _7887);
                    float _7967 = max(dot(_12663, _4924), 9.9999997473787516355514526367188e-05);
                    float _7972 = clamp(dot(_12663, _7961), 0.0, 1.0);
                    vec3 _7983 = mix(vec3(0.039999999105930328369140625), _12665, vec3(i_material.x));
                    float _8027 = clamp(1.0 - clamp(dot(_4924, _7961), 0.0, 1.0), 0.0, 1.0);
                    float _8030 = _8027 * _8027;
                    vec3 _8041 = _7983 + ((vec3(1.0) - _7983) * ((_8030 * _8030) * _8027));
                    float _8049 = max(_4953, 0.04500000178813934326171875);
                    float _8052 = _8049 * _8049;
                    float _8055 = _8052 * _8052;
                    float _8063 = max(((_7972 * _7972) * (_8055 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8077 = max(_4953, 0.04500000178813934326171875);
                    float _8084 = ((_8077 * _8077) * _8077) * _8077;
                    _13310 = ((((((vec3(1.0) - _8041) * (1.0 - i_material.x)) * _12665) * vec3(0.3183098733425140380859375)) + (_8041 * ((_8055 / ((3.1415927410125732421875 * _8063) * _8063)) * (0.5 / max((_7952 * sqrt(((_7967 * _7967) * (1.0 - _8084)) + _8084)) + (_7967 * sqrt(((_7952 * _7952) * (1.0 - _8084)) + _8084)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].intensity) * ((_7917 * _7917) / max(_7882 * _7882, 9.9999997473787516355514526367188e-05)))) * _7952;
                    break;
                } while(false);
                vec3 _13332;
                if (any(greaterThan(_13310, vec3(0.0))))
                {
                    float _13323;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].flags & 8u) == 0u)
                        {
                            _13323 = 1.0;
                            break;
                        }
                        float _13322;
                        do
                        {
                            if (_4816 < 0.5)
                            {
                                _13322 = 1.0;
                                break;
                            }
                            vec4 _12360 = _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].posType;
                            vec4 _12361 = _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].params;
                            _12362[0] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].vp[0u]);
                            _12362[1] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].vp[1u]);
                            _12362[2] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].vp[2u]);
                            _12362[3] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].vp[3u]);
                            _12362[4] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].vp[4u]);
                            _12362[5] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].vp[5u]);
                            float _8195 = length(i_worldPos - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].posType.xyz);
                            float _8205 = dot(_12663, i_worldPos - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].posType.xyz) / max(_8195, 9.9999997473787516355514526367188e-05);
                            vec3 _8223 = i_worldPos + (_12663 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8195) / _12361.z) * sqrt(clamp(1.0 - (_8205 * _8205), 0.0, 1.0)))));
                            vec3 _8228 = _8223 - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex].posType.xyz;
                            vec3 _8139 = _8228;
                            uint _13311;
                            if (_12360.w < 0.5)
                            {
                                vec3 _8141 = abs(_8228);
                                uint _13312;
                                if ((_8141.x >= _8141.y) && (_8141.x >= _8141.z))
                                {
                                    _13312 = (_8139.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13313;
                                    if (_8141.y >= _8141.z)
                                    {
                                        _13313 = (_8139.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13313 = (_8139.z > 0.0) ? 4u : 5u;
                                    }
                                    _13312 = _13313;
                                }
                                _13311 = _13312;
                            }
                            else
                            {
                                _13311 = 0u;
                            }
                            if (_13311 >= uint(_12361.y))
                            {
                                _13322 = 1.0;
                                break;
                            }
                            vec4 _8142 = vec4(_8223, 1.0) * _12362[_13311];
                            if (_8142.w <= _12361.x)
                            {
                                _13322 = 1.0;
                                break;
                            }
                            float _8297 = _8142.x / _8142.w;
                            float _8302 = _8142.y / _8142.w;
                            if ((_12360.w >= 0.5) && ((abs(_8297) > 1.0) || (abs(_8302) > 1.0)))
                            {
                                _13322 = 1.0;
                                break;
                            }
                            int _8322 = int(_12361.z);
                            int _8334 = clamp(int(roundEven((((clamp(_8297, -1.0, 1.0) * 0.5) + 0.5) * float(_8322)) - 0.5)), 0, _8322 - 1);
                            int _8346 = clamp(int(roundEven(((0.5 - (clamp(_8302, -1.0, 1.0) * 0.5)) * float(_8322)) - 0.5)), 0, _8322 - 1);
                            int _8350 = int(_13311) * _8322;
                            int _8354 = (_8350 + _8322) - 1;
                            float _8359 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8142.w);
                            int _8381 = clamp(_8334 + (-1), 0, _8322 - 1);
                            int _8393 = clamp(clamp(_8346 + (-1), 0, _8322 - 1) + _8350, _8350, _8354);
                            float _13318;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 0u)
                                {
                                    _13318 = texelFetch(PointShadowMap0, ivec3(_8381, _8393, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 1u)
                                {
                                    _13318 = texelFetch(PointShadowMap1, ivec3(_8381, _8393, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 2u)
                                {
                                    _13318 = texelFetch(PointShadowMap2, ivec3(_8381, _8393, 0).xy, 0).x;
                                    break;
                                }
                                _13318 = texelFetch(PointShadowMap3, ivec3(_8381, _8393, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17336 = clamp(_8334, 0, _8322 - 1);
                            int _17341 = clamp(clamp(_8346 + (-1), 0, _8322 - 1) + _8350, _8350, _8354);
                            float _17398;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 0u)
                                {
                                    _17398 = texelFetch(PointShadowMap0, ivec3(_17336, _17341, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 1u)
                                {
                                    _17398 = texelFetch(PointShadowMap1, ivec3(_17336, _17341, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 2u)
                                {
                                    _17398 = texelFetch(PointShadowMap2, ivec3(_17336, _17341, 0).xy, 0).x;
                                    break;
                                }
                                _17398 = texelFetch(PointShadowMap3, ivec3(_17336, _17341, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17417 = clamp(_8334 + 1, 0, _8322 - 1);
                            int _17422 = clamp(clamp(_8346 + (-1), 0, _8322 - 1) + _8350, _8350, _8354);
                            float _17479;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 0u)
                                {
                                    _17479 = texelFetch(PointShadowMap0, ivec3(_17417, _17422, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 1u)
                                {
                                    _17479 = texelFetch(PointShadowMap1, ivec3(_17417, _17422, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 2u)
                                {
                                    _17479 = texelFetch(PointShadowMap2, ivec3(_17417, _17422, 0).xy, 0).x;
                                    break;
                                }
                                _17479 = texelFetch(PointShadowMap3, ivec3(_17417, _17422, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17504 = clamp(_8334 + (-1), 0, _8322 - 1);
                            int _17509 = clamp(clamp(_8346, 0, _8322 - 1) + _8350, _8350, _8354);
                            float _17566;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 0u)
                                {
                                    _17566 = texelFetch(PointShadowMap0, ivec3(_17504, _17509, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 1u)
                                {
                                    _17566 = texelFetch(PointShadowMap1, ivec3(_17504, _17509, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 2u)
                                {
                                    _17566 = texelFetch(PointShadowMap2, ivec3(_17504, _17509, 0).xy, 0).x;
                                    break;
                                }
                                _17566 = texelFetch(PointShadowMap3, ivec3(_17504, _17509, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17583 = clamp(_8334, 0, _8322 - 1);
                            int _17588 = clamp(clamp(_8346, 0, _8322 - 1) + _8350, _8350, _8354);
                            float _17645;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 0u)
                                {
                                    _17645 = texelFetch(PointShadowMap0, ivec3(_17583, _17588, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 1u)
                                {
                                    _17645 = texelFetch(PointShadowMap1, ivec3(_17583, _17588, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 2u)
                                {
                                    _17645 = texelFetch(PointShadowMap2, ivec3(_17583, _17588, 0).xy, 0).x;
                                    break;
                                }
                                _17645 = texelFetch(PointShadowMap3, ivec3(_17583, _17588, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17662 = clamp(_8334 + 1, 0, _8322 - 1);
                            int _17667 = clamp(clamp(_8346, 0, _8322 - 1) + _8350, _8350, _8354);
                            float _17724;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 0u)
                                {
                                    _17724 = texelFetch(PointShadowMap0, ivec3(_17662, _17667, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 1u)
                                {
                                    _17724 = texelFetch(PointShadowMap1, ivec3(_17662, _17667, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 2u)
                                {
                                    _17724 = texelFetch(PointShadowMap2, ivec3(_17662, _17667, 0).xy, 0).x;
                                    break;
                                }
                                _17724 = texelFetch(PointShadowMap3, ivec3(_17662, _17667, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17752 = clamp(_8334 + (-1), 0, _8322 - 1);
                            int _17757 = clamp(clamp(_8346 + 1, 0, _8322 - 1) + _8350, _8350, _8354);
                            float _17814;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 0u)
                                {
                                    _17814 = texelFetch(PointShadowMap0, ivec3(_17752, _17757, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 1u)
                                {
                                    _17814 = texelFetch(PointShadowMap1, ivec3(_17752, _17757, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 2u)
                                {
                                    _17814 = texelFetch(PointShadowMap2, ivec3(_17752, _17757, 0).xy, 0).x;
                                    break;
                                }
                                _17814 = texelFetch(PointShadowMap3, ivec3(_17752, _17757, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17831 = clamp(_8334, 0, _8322 - 1);
                            int _17836 = clamp(clamp(_8346 + 1, 0, _8322 - 1) + _8350, _8350, _8354);
                            float _17893;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 0u)
                                {
                                    _17893 = texelFetch(PointShadowMap0, ivec3(_17831, _17836, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 1u)
                                {
                                    _17893 = texelFetch(PointShadowMap1, ivec3(_17831, _17836, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 2u)
                                {
                                    _17893 = texelFetch(PointShadowMap2, ivec3(_17831, _17836, 0).xy, 0).x;
                                    break;
                                }
                                _17893 = texelFetch(PointShadowMap3, ivec3(_17831, _17836, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17910 = clamp(_8334 + 1, 0, _8322 - 1);
                            int _17915 = clamp(clamp(_8346 + 1, 0, _8322 - 1) + _8350, _8350, _8354);
                            float _17972;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 0u)
                                {
                                    _17972 = texelFetch(PointShadowMap0, ivec3(_17910, _17915, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 1u)
                                {
                                    _17972 = texelFetch(PointShadowMap1, ivec3(_17910, _17915, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6350]].shadowIndex == 2u)
                                {
                                    _17972 = texelFetch(PointShadowMap2, ivec3(_17910, _17915, 0).xy, 0).x;
                                    break;
                                }
                                _17972 = texelFetch(PointShadowMap3, ivec3(_17910, _17915, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13322 = ((((((((float(_13318 >= (_8142.w - _8359)) + ((_17398 >= (_8142.w - _8359)) ? 2.0 : 0.0)) + float(_17479 >= (_8142.w - _8359))) + ((_17566 >= (_8142.w - _8359)) ? 2.0 : 0.0)) + ((_17645 >= (_8142.w - _8359)) ? 4.0 : 0.0)) + ((_17724 >= (_8142.w - _8359)) ? 2.0 : 0.0)) + float(_17814 >= (_8142.w - _8359))) + ((_17893 >= (_8142.w - _8359)) ? 2.0 : 0.0)) + float(_17972 >= (_8142.w - _8359))) * 0.0625;
                            break;
                        } while(false);
                        _13323 = _13322;
                        break;
                    } while(false);
                    _13332 = _13310 * _13323;
                }
                else
                {
                    _13332 = _13310;
                }
                _13368 = _12773 + _13332;
            }
            else
            {
                uint _6403 = LightIndexList_1._data[_6350] - _1668.ClusterGridData.numPointLights;
                vec3 _8512 = SpotLightsBuffer_1._data[_6403].position - i_worldPos;
                float _8514 = length(_8512);
                vec3 _8519 = _8512 / vec3(max(_8514, 9.9999997473787516355514526367188e-05));
                float _8553 = _8514 / SpotLightsBuffer_1._data[_6403].radius;
                float _8556 = _8553 * _8553;
                float _8561 = clamp(1.0 - (_8556 * _8556), 0.0, 1.0);
                float _8578 = clamp((dot(-_8519, SpotLightsBuffer_1._data[_6403].direction) * SpotLightsBuffer_1._data[_6403].spotScale) + SpotLightsBuffer_1._data[_6403].spotOffset, 0.0, 1.0);
                vec3 _13277;
                do
                {
                    float _8608 = clamp(dot(_12663, _8519), 0.0, 1.0);
                    if (_8608 <= 0.0)
                    {
                        _13277 = vec3(0.0);
                        break;
                    }
                    vec3 _8617 = normalize(_4924 + _8519);
                    float _8623 = max(dot(_12663, _4924), 9.9999997473787516355514526367188e-05);
                    float _8628 = clamp(dot(_12663, _8617), 0.0, 1.0);
                    vec3 _8639 = mix(vec3(0.039999999105930328369140625), _12665, vec3(i_material.x));
                    float _8683 = clamp(1.0 - clamp(dot(_4924, _8617), 0.0, 1.0), 0.0, 1.0);
                    float _8686 = _8683 * _8683;
                    vec3 _8697 = _8639 + ((vec3(1.0) - _8639) * ((_8686 * _8686) * _8683));
                    float _8705 = max(_4953, 0.04500000178813934326171875);
                    float _8708 = _8705 * _8705;
                    float _8711 = _8708 * _8708;
                    float _8719 = max(((_8628 * _8628) * (_8711 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8733 = max(_4953, 0.04500000178813934326171875);
                    float _8740 = ((_8733 * _8733) * _8733) * _8733;
                    _13277 = ((((((vec3(1.0) - _8697) * (1.0 - i_material.x)) * _12665) * vec3(0.3183098733425140380859375)) + (_8697 * ((_8711 / ((3.1415927410125732421875 * _8719) * _8719)) * (0.5 / max((_8608 * sqrt(((_8623 * _8623) * (1.0 - _8740)) + _8740)) + (_8623 * sqrt(((_8608 * _8608) * (1.0 - _8740)) + _8740)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6403].color * SpotLightsBuffer_1._data[_6403].intensity) * (((_8561 * _8561) / max(_8514 * _8514, 9.9999997473787516355514526367188e-05)) * (_8578 * _8578)))) * _8608;
                    break;
                } while(false);
                vec3 _13299;
                if (any(greaterThan(_13277, vec3(0.0))))
                {
                    uint _6438 = LightIndexList_1._data[_6350] - _1668.ClusterGridData.numPointLights;
                    float _13290;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6350] - _1668.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13290 = 1.0;
                            break;
                        }
                        float _13289;
                        do
                        {
                            if (_4816 < 0.5)
                            {
                                _13289 = 1.0;
                                break;
                            }
                            vec4 _12340 = _1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].posType;
                            vec4 _12341 = _1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].params;
                            _12342[0] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].vp[0u]);
                            _12342[1] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].vp[1u]);
                            _12342[2] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].vp[2u]);
                            _12342[3] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].vp[3u]);
                            _12342[4] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].vp[4u]);
                            _12342[5] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].vp[5u]);
                            float _8851 = length(i_worldPos - _1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].posType.xyz);
                            float _8861 = dot(_12663, i_worldPos - _1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].posType.xyz) / max(_8851, 9.9999997473787516355514526367188e-05);
                            vec3 _8879 = i_worldPos + (_12663 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8851) / _12341.z) * sqrt(clamp(1.0 - (_8861 * _8861), 0.0, 1.0)))));
                            vec3 _8884 = _8879 - _1286.PointShadows[SpotLightsBuffer_1._data[_6438].shadowIndex].posType.xyz;
                            vec3 _8795 = _8884;
                            uint _13278;
                            if (_12340.w < 0.5)
                            {
                                vec3 _8797 = abs(_8884);
                                uint _13279;
                                if ((_8797.x >= _8797.y) && (_8797.x >= _8797.z))
                                {
                                    _13279 = (_8795.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13280;
                                    if (_8797.y >= _8797.z)
                                    {
                                        _13280 = (_8795.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13280 = (_8795.z > 0.0) ? 4u : 5u;
                                    }
                                    _13279 = _13280;
                                }
                                _13278 = _13279;
                            }
                            else
                            {
                                _13278 = 0u;
                            }
                            if (_13278 >= uint(_12341.y))
                            {
                                _13289 = 1.0;
                                break;
                            }
                            vec4 _8798 = vec4(_8879, 1.0) * _12342[_13278];
                            if (_8798.w <= _12341.x)
                            {
                                _13289 = 1.0;
                                break;
                            }
                            float _8953 = _8798.x / _8798.w;
                            float _8958 = _8798.y / _8798.w;
                            if ((_12340.w >= 0.5) && ((abs(_8953) > 1.0) || (abs(_8958) > 1.0)))
                            {
                                _13289 = 1.0;
                                break;
                            }
                            int _8978 = int(_12341.z);
                            int _8990 = clamp(int(roundEven((((clamp(_8953, -1.0, 1.0) * 0.5) + 0.5) * float(_8978)) - 0.5)), 0, _8978 - 1);
                            int _9002 = clamp(int(roundEven(((0.5 - (clamp(_8958, -1.0, 1.0) * 0.5)) * float(_8978)) - 0.5)), 0, _8978 - 1);
                            int _9006 = int(_13278) * _8978;
                            int _9010 = (_9006 + _8978) - 1;
                            float _9015 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8798.w);
                            int _9037 = clamp(_8990 + (-1), 0, _8978 - 1);
                            int _9049 = clamp(clamp(_9002 + (-1), 0, _8978 - 1) + _9006, _9006, _9010);
                            float _13285;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 0u)
                                {
                                    _13285 = texelFetch(PointShadowMap0, ivec3(_9037, _9049, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 1u)
                                {
                                    _13285 = texelFetch(PointShadowMap1, ivec3(_9037, _9049, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 2u)
                                {
                                    _13285 = texelFetch(PointShadowMap2, ivec3(_9037, _9049, 0).xy, 0).x;
                                    break;
                                }
                                _13285 = texelFetch(PointShadowMap3, ivec3(_9037, _9049, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16678 = clamp(_8990, 0, _8978 - 1);
                            int _16683 = clamp(clamp(_9002 + (-1), 0, _8978 - 1) + _9006, _9006, _9010);
                            float _16740;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 0u)
                                {
                                    _16740 = texelFetch(PointShadowMap0, ivec3(_16678, _16683, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 1u)
                                {
                                    _16740 = texelFetch(PointShadowMap1, ivec3(_16678, _16683, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 2u)
                                {
                                    _16740 = texelFetch(PointShadowMap2, ivec3(_16678, _16683, 0).xy, 0).x;
                                    break;
                                }
                                _16740 = texelFetch(PointShadowMap3, ivec3(_16678, _16683, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16759 = clamp(_8990 + 1, 0, _8978 - 1);
                            int _16764 = clamp(clamp(_9002 + (-1), 0, _8978 - 1) + _9006, _9006, _9010);
                            float _16821;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 0u)
                                {
                                    _16821 = texelFetch(PointShadowMap0, ivec3(_16759, _16764, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 1u)
                                {
                                    _16821 = texelFetch(PointShadowMap1, ivec3(_16759, _16764, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 2u)
                                {
                                    _16821 = texelFetch(PointShadowMap2, ivec3(_16759, _16764, 0).xy, 0).x;
                                    break;
                                }
                                _16821 = texelFetch(PointShadowMap3, ivec3(_16759, _16764, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16846 = clamp(_8990 + (-1), 0, _8978 - 1);
                            int _16851 = clamp(clamp(_9002, 0, _8978 - 1) + _9006, _9006, _9010);
                            float _16908;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 0u)
                                {
                                    _16908 = texelFetch(PointShadowMap0, ivec3(_16846, _16851, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 1u)
                                {
                                    _16908 = texelFetch(PointShadowMap1, ivec3(_16846, _16851, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 2u)
                                {
                                    _16908 = texelFetch(PointShadowMap2, ivec3(_16846, _16851, 0).xy, 0).x;
                                    break;
                                }
                                _16908 = texelFetch(PointShadowMap3, ivec3(_16846, _16851, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16925 = clamp(_8990, 0, _8978 - 1);
                            int _16930 = clamp(clamp(_9002, 0, _8978 - 1) + _9006, _9006, _9010);
                            float _16987;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 0u)
                                {
                                    _16987 = texelFetch(PointShadowMap0, ivec3(_16925, _16930, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 1u)
                                {
                                    _16987 = texelFetch(PointShadowMap1, ivec3(_16925, _16930, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 2u)
                                {
                                    _16987 = texelFetch(PointShadowMap2, ivec3(_16925, _16930, 0).xy, 0).x;
                                    break;
                                }
                                _16987 = texelFetch(PointShadowMap3, ivec3(_16925, _16930, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17004 = clamp(_8990 + 1, 0, _8978 - 1);
                            int _17009 = clamp(clamp(_9002, 0, _8978 - 1) + _9006, _9006, _9010);
                            float _17066;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 0u)
                                {
                                    _17066 = texelFetch(PointShadowMap0, ivec3(_17004, _17009, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 1u)
                                {
                                    _17066 = texelFetch(PointShadowMap1, ivec3(_17004, _17009, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 2u)
                                {
                                    _17066 = texelFetch(PointShadowMap2, ivec3(_17004, _17009, 0).xy, 0).x;
                                    break;
                                }
                                _17066 = texelFetch(PointShadowMap3, ivec3(_17004, _17009, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17094 = clamp(_8990 + (-1), 0, _8978 - 1);
                            int _17099 = clamp(clamp(_9002 + 1, 0, _8978 - 1) + _9006, _9006, _9010);
                            float _17156;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 0u)
                                {
                                    _17156 = texelFetch(PointShadowMap0, ivec3(_17094, _17099, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 1u)
                                {
                                    _17156 = texelFetch(PointShadowMap1, ivec3(_17094, _17099, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 2u)
                                {
                                    _17156 = texelFetch(PointShadowMap2, ivec3(_17094, _17099, 0).xy, 0).x;
                                    break;
                                }
                                _17156 = texelFetch(PointShadowMap3, ivec3(_17094, _17099, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17173 = clamp(_8990, 0, _8978 - 1);
                            int _17178 = clamp(clamp(_9002 + 1, 0, _8978 - 1) + _9006, _9006, _9010);
                            float _17235;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 0u)
                                {
                                    _17235 = texelFetch(PointShadowMap0, ivec3(_17173, _17178, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 1u)
                                {
                                    _17235 = texelFetch(PointShadowMap1, ivec3(_17173, _17178, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 2u)
                                {
                                    _17235 = texelFetch(PointShadowMap2, ivec3(_17173, _17178, 0).xy, 0).x;
                                    break;
                                }
                                _17235 = texelFetch(PointShadowMap3, ivec3(_17173, _17178, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17252 = clamp(_8990 + 1, 0, _8978 - 1);
                            int _17257 = clamp(clamp(_9002 + 1, 0, _8978 - 1) + _9006, _9006, _9010);
                            float _17314;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 0u)
                                {
                                    _17314 = texelFetch(PointShadowMap0, ivec3(_17252, _17257, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 1u)
                                {
                                    _17314 = texelFetch(PointShadowMap1, ivec3(_17252, _17257, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6438].shadowIndex == 2u)
                                {
                                    _17314 = texelFetch(PointShadowMap2, ivec3(_17252, _17257, 0).xy, 0).x;
                                    break;
                                }
                                _17314 = texelFetch(PointShadowMap3, ivec3(_17252, _17257, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13289 = ((((((((float(_13285 >= (_8798.w - _9015)) + ((_16740 >= (_8798.w - _9015)) ? 2.0 : 0.0)) + float(_16821 >= (_8798.w - _9015))) + ((_16908 >= (_8798.w - _9015)) ? 2.0 : 0.0)) + ((_16987 >= (_8798.w - _9015)) ? 4.0 : 0.0)) + ((_17066 >= (_8798.w - _9015)) ? 2.0 : 0.0)) + float(_17156 >= (_8798.w - _9015))) + ((_17235 >= (_8798.w - _9015)) ? 2.0 : 0.0)) + float(_17314 >= (_8798.w - _9015))) * 0.0625;
                            break;
                        } while(false);
                        _13290 = _13289;
                        break;
                    } while(false);
                    _13299 = _13277 * _13290;
                }
                else
                {
                    _13299 = _13277;
                }
                _13368 = _12773 + _13299;
            }
        }
        vec3 _5106 = (((((max(vec3(1.0) - _5010, vec3(0.0)) * (1.0 - i_material.x)) * _12665) * mix(max(_6122, vec3(0.0)) * _1885.Ibl.intensity, _5052.xyz, vec3(_4519.w))) * _5918) + ((_5010 * mix(max(_6209, vec3(0.0)) * _1885.Ibl.intensity, _5052.xyz, vec3(_4519.w))) * clamp((pow(_4964 + _5918, exp2(((-16.0) * _4953) - 1.0)) - 1.0) + _5918, 0.0, 1.0))) + _12773;
        vec3 _13124;
        if (_4751 == 0)
        {
            vec3 _13125;
            if (_4819 > 0u)
            {
                vec4 _12484 = SssProfiles_1._data[_4819].p0;
                vec4 _12485 = SssProfiles_1._data[_4819].p1;
                vec4 _12486 = SssProfiles_1._data[_4819].p2;
                vec4 _12487 = SssProfiles_1._data[_4819].p3;
                vec3 _13126;
                if ((_12484.x > 1.5) && (_12487.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5139 = -_1615.SunLight.direction;
                    bvec3 _5140 = bvec3(_1605.Globals.hasSun != 0u);
                    vec3 _5149 = _1615.SunLight.color * _1615.SunLight.intensity;
                    bvec3 _5150 = bvec3(_1605.Globals.hasSun != 0u);
                    vec3 _13123;
                    do
                    {
                        float _9169 = clamp(_12487.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9169 <= 0.001000000047497451305389404296875)
                        {
                            _13123 = _5106;
                            break;
                        }
                        float _9183 = clamp(_12486.w, 0.0, 1.0);
                        float _9202 = clamp(min(clamp((dot(_12663, vec3(_5140.x ? _5139.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5140.y ? _5139.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5140.z ? _5139.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9183) / (1.0 + _9183), 0.0, 1.0), clamp(dot(_5106, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12665 * vec3(_5150.x ? _5149.x : vec3(1.0).x, _5150.y ? _5149.y : vec3(1.0).y, _5150.z ? _5149.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9183 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9210 = mix(SssProfiles_1._data[_4819].p2.xyz, SssProfiles_1._data[_4819].p3.xyz, vec3(_9202 * 2.0));
                        vec3 _9217 = mix(SssProfiles_1._data[_4819].p3.xyz, SssProfiles_1._data[_4819].p4.xyz, vec3((_9202 - 0.5) * 2.0));
                        bvec3 _9218 = bvec3(_9202 < 0.5);
                        vec3 _9219 = vec3(_9218.x ? _9210.x : _9217.x, _9218.y ? _9210.y : _9217.y, _9218.z ? _9210.z : _9217.z);
                        _13123 = mix(_5106, _5106 * (_9219 / vec3(max(dot(_9219, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9169));
                        break;
                    } while(false);
                    _13126 = _13123;
                }
                else
                {
                    vec3 _13127;
                    if (_12484.x > 0.5)
                    {
                        vec3 _5180 = max(SssProfiles_1._data[_4819].p1.xyz, vec3(0.0));
                        float _5183 = max(_12484.z, 0.0);
                        float _5186 = max(_12484.w, 0.00999999977648258209228515625);
                        float _5189 = clamp(_12485.w, 0.0, 1.0);
                        float _5192 = max(_12486.w, 0.5);
                        float _5197 = clamp(_12484.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5200 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13128;
                        if (_5200 > 0.001000000047497451305389404296875)
                        {
                            vec3 _12990;
                            if (_1605.Globals.hasSun != 0u)
                            {
                                float _12913;
                                do
                                {
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12913 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12912;
                                    do
                                    {
                                        uint _12860;
                                        _12860 = 0u;
                                        uint _9299;
                                        for (; (_12860 < _775.Csm.cascadeCount) && (i_viewDepth > _775.Csm.cascades[_12860].splitFar); _12860 = _9299)
                                        {
                                            _9299 = _12860 + uint(1);
                                        }
                                        if (_12860 >= _775.Csm.cascadeCount)
                                        {
                                            _12912 = 1.0;
                                            break;
                                        }
                                        float _12880;
                                        do
                                        {
                                            vec4 _9433 = vec4(i_worldPos + (_12663 * (_775.Csm.normalBias * _775.Csm.cascades[_12860].texelWorldSize)), 1.0) * _775.Csm.cascades[_12860].viewProj;
                                            vec3 _9374 = _9433.xyz;
                                            if (any(greaterThan(abs(_9433.xy), vec2(1.0))) || (_9374.z > 1.0))
                                            {
                                                _12880 = 1.0;
                                                break;
                                            }
                                            float _9453 = _9374.z - (_775.Csm.depthBias / _775.Csm.cascades[_12860].depthRange);
                                            vec2 _9466 = vec2((_9374.x * 0.5) + 0.5, 0.5 - (_9374.y * 0.5)) * _775.Csm.shadowMapSize;
                                            int _9469 = int(_775.Csm.shadowMapSize) - 1;
                                            vec2 _9472 = _9466 - vec2(0.5);
                                            float _12871;
                                            if (_775.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9480 = floor(_9466);
                                                vec2 _9382 = _9472 - _9480;
                                                float _9383[3] = float[]((0.5 * (0.5 - _9382.x)) * (0.5 - _9382.x), 0.75 - (_9382.x * _9382.x), (0.5 * (0.5 + _9382.x)) * (0.5 + _9382.x));
                                                float _9384[3] = float[]((0.5 * (0.5 - _9382.y)) * (0.5 - _9382.y), 0.75 - (_9382.y * _9382.y), (0.5 * (0.5 + _9382.y)) * (0.5 + _9382.y));
                                                ivec2 _9550 = clamp(ivec2(_9480) + ivec2(-1), ivec2(0), ivec2(_9469));
                                                float _12876;
                                                do
                                                {
                                                    if (_12860 == 0u)
                                                    {
                                                        _12876 = texelFetch(CsmMap0, ivec3(_9550, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 1u)
                                                    {
                                                        _12876 = texelFetch(CsmMap1, ivec3(_9550, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 2u)
                                                    {
                                                        _12876 = texelFetch(CsmMap2, ivec3(_9550, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12876 = texelFetch(CsmMap3, ivec3(_9550, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15765 = clamp(ivec2(_9480) + ivec2(0, -1), ivec2(0), ivec2(_9469));
                                                float _15826;
                                                do
                                                {
                                                    if (_12860 == 0u)
                                                    {
                                                        _15826 = texelFetch(CsmMap0, ivec3(_15765, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 1u)
                                                    {
                                                        _15826 = texelFetch(CsmMap1, ivec3(_15765, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 2u)
                                                    {
                                                        _15826 = texelFetch(CsmMap2, ivec3(_15765, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15826 = texelFetch(CsmMap3, ivec3(_15765, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15845 = clamp(ivec2(_9480) + ivec2(1, -1), ivec2(0), ivec2(_9469));
                                                float _15906;
                                                do
                                                {
                                                    if (_12860 == 0u)
                                                    {
                                                        _15906 = texelFetch(CsmMap0, ivec3(_15845, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 1u)
                                                    {
                                                        _15906 = texelFetch(CsmMap1, ivec3(_15845, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 2u)
                                                    {
                                                        _15906 = texelFetch(CsmMap2, ivec3(_15845, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15906 = texelFetch(CsmMap3, ivec3(_15845, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15929 = clamp(ivec2(_9480) + ivec2(-1, 0), ivec2(0), ivec2(_9469));
                                                float _15990;
                                                do
                                                {
                                                    if (_12860 == 0u)
                                                    {
                                                        _15990 = texelFetch(CsmMap0, ivec3(_15929, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 1u)
                                                    {
                                                        _15990 = texelFetch(CsmMap1, ivec3(_15929, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 2u)
                                                    {
                                                        _15990 = texelFetch(CsmMap2, ivec3(_15929, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15990 = texelFetch(CsmMap3, ivec3(_15929, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16007 = clamp(ivec2(_9480), ivec2(0), ivec2(_9469));
                                                float _16068;
                                                do
                                                {
                                                    if (_12860 == 0u)
                                                    {
                                                        _16068 = texelFetch(CsmMap0, ivec3(_16007, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 1u)
                                                    {
                                                        _16068 = texelFetch(CsmMap1, ivec3(_16007, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 2u)
                                                    {
                                                        _16068 = texelFetch(CsmMap2, ivec3(_16007, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16068 = texelFetch(CsmMap3, ivec3(_16007, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16085 = clamp(ivec2(_9480) + ivec2(1, 0), ivec2(0), ivec2(_9469));
                                                float _16146;
                                                do
                                                {
                                                    if (_12860 == 0u)
                                                    {
                                                        _16146 = texelFetch(CsmMap0, ivec3(_16085, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 1u)
                                                    {
                                                        _16146 = texelFetch(CsmMap1, ivec3(_16085, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 2u)
                                                    {
                                                        _16146 = texelFetch(CsmMap2, ivec3(_16085, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16146 = texelFetch(CsmMap3, ivec3(_16085, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16172 = clamp(ivec2(_9480) + ivec2(-1, 1), ivec2(0), ivec2(_9469));
                                                float _16233;
                                                do
                                                {
                                                    if (_12860 == 0u)
                                                    {
                                                        _16233 = texelFetch(CsmMap0, ivec3(_16172, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 1u)
                                                    {
                                                        _16233 = texelFetch(CsmMap1, ivec3(_16172, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 2u)
                                                    {
                                                        _16233 = texelFetch(CsmMap2, ivec3(_16172, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16233 = texelFetch(CsmMap3, ivec3(_16172, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16250 = clamp(ivec2(_9480) + ivec2(0, 1), ivec2(0), ivec2(_9469));
                                                float _16311;
                                                do
                                                {
                                                    if (_12860 == 0u)
                                                    {
                                                        _16311 = texelFetch(CsmMap0, ivec3(_16250, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 1u)
                                                    {
                                                        _16311 = texelFetch(CsmMap1, ivec3(_16250, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 2u)
                                                    {
                                                        _16311 = texelFetch(CsmMap2, ivec3(_16250, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16311 = texelFetch(CsmMap3, ivec3(_16250, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16328 = clamp(ivec2(_9480) + ivec2(1), ivec2(0), ivec2(_9469));
                                                float _16389;
                                                do
                                                {
                                                    if (_12860 == 0u)
                                                    {
                                                        _16389 = texelFetch(CsmMap0, ivec3(_16328, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 1u)
                                                    {
                                                        _16389 = texelFetch(CsmMap1, ivec3(_16328, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12860 == 2u)
                                                    {
                                                        _16389 = texelFetch(CsmMap2, ivec3(_16328, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16389 = texelFetch(CsmMap3, ivec3(_16328, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16393 = (((((((((_9383[0] * _9384[0]) * float(_9453 <= _12876)) + ((_9383[1] * _9384[0]) * float(_9453 <= _15826))) + ((_9383[2] * _9384[0]) * float(_9453 <= _15906))) + ((_9383[0] * _9384[1]) * float(_9453 <= _15990))) + ((_9383[1] * _9384[1]) * float(_9453 <= _16068))) + ((_9383[2] * _9384[1]) * float(_9453 <= _16146))) + ((_9383[0] * _9384[2]) * float(_9453 <= _16233))) + ((_9383[1] * _9384[2]) * float(_9453 <= _16311))) + ((_9383[2] * _9384[2]) * float(_9453 <= _16389));
                                                _12871 = _16393;
                                            }
                                            else
                                            {
                                                float _12873;
                                                if (_775.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9581 = floor(_9472);
                                                    vec2 _9391 = _9472 - _9581;
                                                    ivec2 _9603 = clamp(ivec2(_9581), ivec2(0), ivec2(_9469));
                                                    float _12865;
                                                    do
                                                    {
                                                        if (_12860 == 0u)
                                                        {
                                                            _12865 = texelFetch(CsmMap0, ivec3(_9603, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 1u)
                                                        {
                                                            _12865 = texelFetch(CsmMap1, ivec3(_9603, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 2u)
                                                        {
                                                            _12865 = texelFetch(CsmMap2, ivec3(_9603, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12865 = texelFetch(CsmMap3, ivec3(_9603, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16409 = clamp(ivec2(_9581) + ivec2(1, 0), ivec2(0), ivec2(_9469));
                                                    float _16480;
                                                    do
                                                    {
                                                        if (_12860 == 0u)
                                                        {
                                                            _16480 = texelFetch(CsmMap0, ivec3(_16409, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 1u)
                                                        {
                                                            _16480 = texelFetch(CsmMap1, ivec3(_16409, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 2u)
                                                        {
                                                            _16480 = texelFetch(CsmMap2, ivec3(_16409, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16480 = texelFetch(CsmMap3, ivec3(_16409, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16501 = clamp(ivec2(_9581) + ivec2(0, 1), ivec2(0), ivec2(_9469));
                                                    float _16572;
                                                    do
                                                    {
                                                        if (_12860 == 0u)
                                                        {
                                                            _16572 = texelFetch(CsmMap0, ivec3(_16501, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 1u)
                                                        {
                                                            _16572 = texelFetch(CsmMap1, ivec3(_16501, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 2u)
                                                        {
                                                            _16572 = texelFetch(CsmMap2, ivec3(_16501, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16572 = texelFetch(CsmMap3, ivec3(_16501, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16587 = clamp(ivec2(_9581) + ivec2(1), ivec2(0), ivec2(_9469));
                                                    float _16658;
                                                    do
                                                    {
                                                        if (_12860 == 0u)
                                                        {
                                                            _16658 = texelFetch(CsmMap0, ivec3(_16587, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 1u)
                                                        {
                                                            _16658 = texelFetch(CsmMap1, ivec3(_16587, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 2u)
                                                        {
                                                            _16658 = texelFetch(CsmMap2, ivec3(_16587, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16658 = texelFetch(CsmMap3, ivec3(_16587, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12873 = (((((1.0 - _9391.x) * (1.0 - _9391.y)) * float(_9453 <= _12865)) + ((_9391.x * (1.0 - _9391.y)) * float(_9453 <= _16480))) + (((1.0 - _9391.x) * _9391.y) * float(_9453 <= _16572))) + ((_9391.x * _9391.y) * float(_9453 <= _16658));
                                                }
                                                else
                                                {
                                                    ivec2 _9645 = clamp(ivec2(floor(_9466)), ivec2(0), ivec2(_9469));
                                                    float _12861;
                                                    do
                                                    {
                                                        if (_12860 == 0u)
                                                        {
                                                            _12861 = texelFetch(CsmMap0, ivec3(_9645, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 1u)
                                                        {
                                                            _12861 = texelFetch(CsmMap1, ivec3(_9645, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12860 == 2u)
                                                        {
                                                            _12861 = texelFetch(CsmMap2, ivec3(_9645, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12861 = texelFetch(CsmMap3, ivec3(_9645, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12873 = float(_9453 <= _12861);
                                                }
                                                _12871 = _12873;
                                            }
                                            _12880 = _12871;
                                            break;
                                        } while(false);
                                        float _9332 = _775.Csm.blendFraction * (_775.Csm.cascades[_12860].splitFar - _775.Csm.cascades[_12860].splitNear);
                                        float _12911;
                                        if ((((_12860 + 1u) < _775.Csm.cascadeCount) && (_9332 > 0.0)) && (i_viewDepth > (_775.Csm.cascades[_12860].splitFar - _9332)))
                                        {
                                            uint _9360 = _12860 + 1u;
                                            float _12910;
                                            do
                                            {
                                                vec4 _9933 = vec4(i_worldPos + (_12663 * (_775.Csm.normalBias * _775.Csm.cascades[_9360].texelWorldSize)), 1.0) * _775.Csm.cascades[_9360].viewProj;
                                                vec3 _9874 = _9933.xyz;
                                                if (any(greaterThan(abs(_9933.xy), vec2(1.0))) || (_9874.z > 1.0))
                                                {
                                                    _12910 = 1.0;
                                                    break;
                                                }
                                                float _9953 = _9874.z - (_775.Csm.depthBias / _775.Csm.cascades[_9360].depthRange);
                                                vec2 _9966 = vec2((_9874.x * 0.5) + 0.5, 0.5 - (_9874.y * 0.5)) * _775.Csm.shadowMapSize;
                                                int _9969 = int(_775.Csm.shadowMapSize) - 1;
                                                vec2 _9972 = _9966 - vec2(0.5);
                                                float _12901;
                                                if (_775.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9980 = floor(_9966);
                                                    vec2 _9882 = _9972 - _9980;
                                                    float _9883[3] = float[]((0.5 * (0.5 - _9882.x)) * (0.5 - _9882.x), 0.75 - (_9882.x * _9882.x), (0.5 * (0.5 + _9882.x)) * (0.5 + _9882.x));
                                                    float _9884[3] = float[]((0.5 * (0.5 - _9882.y)) * (0.5 - _9882.y), 0.75 - (_9882.y * _9882.y), (0.5 * (0.5 + _9882.y)) * (0.5 + _9882.y));
                                                    ivec2 _10050 = clamp(ivec2(_9980) + ivec2(-1), ivec2(0), ivec2(_9969));
                                                    float _12906;
                                                    do
                                                    {
                                                        if (_9360 == 0u)
                                                        {
                                                            _12906 = texelFetch(CsmMap0, ivec3(_10050, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 1u)
                                                        {
                                                            _12906 = texelFetch(CsmMap1, ivec3(_10050, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 2u)
                                                        {
                                                            _12906 = texelFetch(CsmMap2, ivec3(_10050, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12906 = texelFetch(CsmMap3, ivec3(_10050, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14850 = clamp(ivec2(_9980) + ivec2(0, -1), ivec2(0), ivec2(_9969));
                                                    float _14911;
                                                    do
                                                    {
                                                        if (_9360 == 0u)
                                                        {
                                                            _14911 = texelFetch(CsmMap0, ivec3(_14850, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 1u)
                                                        {
                                                            _14911 = texelFetch(CsmMap1, ivec3(_14850, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 2u)
                                                        {
                                                            _14911 = texelFetch(CsmMap2, ivec3(_14850, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14911 = texelFetch(CsmMap3, ivec3(_14850, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14930 = clamp(ivec2(_9980) + ivec2(1, -1), ivec2(0), ivec2(_9969));
                                                    float _14991;
                                                    do
                                                    {
                                                        if (_9360 == 0u)
                                                        {
                                                            _14991 = texelFetch(CsmMap0, ivec3(_14930, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 1u)
                                                        {
                                                            _14991 = texelFetch(CsmMap1, ivec3(_14930, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 2u)
                                                        {
                                                            _14991 = texelFetch(CsmMap2, ivec3(_14930, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14991 = texelFetch(CsmMap3, ivec3(_14930, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15014 = clamp(ivec2(_9980) + ivec2(-1, 0), ivec2(0), ivec2(_9969));
                                                    float _15075;
                                                    do
                                                    {
                                                        if (_9360 == 0u)
                                                        {
                                                            _15075 = texelFetch(CsmMap0, ivec3(_15014, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 1u)
                                                        {
                                                            _15075 = texelFetch(CsmMap1, ivec3(_15014, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 2u)
                                                        {
                                                            _15075 = texelFetch(CsmMap2, ivec3(_15014, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15075 = texelFetch(CsmMap3, ivec3(_15014, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15092 = clamp(ivec2(_9980), ivec2(0), ivec2(_9969));
                                                    float _15153;
                                                    do
                                                    {
                                                        if (_9360 == 0u)
                                                        {
                                                            _15153 = texelFetch(CsmMap0, ivec3(_15092, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 1u)
                                                        {
                                                            _15153 = texelFetch(CsmMap1, ivec3(_15092, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 2u)
                                                        {
                                                            _15153 = texelFetch(CsmMap2, ivec3(_15092, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15153 = texelFetch(CsmMap3, ivec3(_15092, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15170 = clamp(ivec2(_9980) + ivec2(1, 0), ivec2(0), ivec2(_9969));
                                                    float _15231;
                                                    do
                                                    {
                                                        if (_9360 == 0u)
                                                        {
                                                            _15231 = texelFetch(CsmMap0, ivec3(_15170, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 1u)
                                                        {
                                                            _15231 = texelFetch(CsmMap1, ivec3(_15170, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 2u)
                                                        {
                                                            _15231 = texelFetch(CsmMap2, ivec3(_15170, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15231 = texelFetch(CsmMap3, ivec3(_15170, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15257 = clamp(ivec2(_9980) + ivec2(-1, 1), ivec2(0), ivec2(_9969));
                                                    float _15318;
                                                    do
                                                    {
                                                        if (_9360 == 0u)
                                                        {
                                                            _15318 = texelFetch(CsmMap0, ivec3(_15257, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 1u)
                                                        {
                                                            _15318 = texelFetch(CsmMap1, ivec3(_15257, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 2u)
                                                        {
                                                            _15318 = texelFetch(CsmMap2, ivec3(_15257, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15318 = texelFetch(CsmMap3, ivec3(_15257, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15335 = clamp(ivec2(_9980) + ivec2(0, 1), ivec2(0), ivec2(_9969));
                                                    float _15396;
                                                    do
                                                    {
                                                        if (_9360 == 0u)
                                                        {
                                                            _15396 = texelFetch(CsmMap0, ivec3(_15335, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 1u)
                                                        {
                                                            _15396 = texelFetch(CsmMap1, ivec3(_15335, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 2u)
                                                        {
                                                            _15396 = texelFetch(CsmMap2, ivec3(_15335, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15396 = texelFetch(CsmMap3, ivec3(_15335, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15413 = clamp(ivec2(_9980) + ivec2(1), ivec2(0), ivec2(_9969));
                                                    float _15474;
                                                    do
                                                    {
                                                        if (_9360 == 0u)
                                                        {
                                                            _15474 = texelFetch(CsmMap0, ivec3(_15413, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 1u)
                                                        {
                                                            _15474 = texelFetch(CsmMap1, ivec3(_15413, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9360 == 2u)
                                                        {
                                                            _15474 = texelFetch(CsmMap2, ivec3(_15413, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15474 = texelFetch(CsmMap3, ivec3(_15413, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15478 = (((((((((_9883[0] * _9884[0]) * float(_9953 <= _12906)) + ((_9883[1] * _9884[0]) * float(_9953 <= _14911))) + ((_9883[2] * _9884[0]) * float(_9953 <= _14991))) + ((_9883[0] * _9884[1]) * float(_9953 <= _15075))) + ((_9883[1] * _9884[1]) * float(_9953 <= _15153))) + ((_9883[2] * _9884[1]) * float(_9953 <= _15231))) + ((_9883[0] * _9884[2]) * float(_9953 <= _15318))) + ((_9883[1] * _9884[2]) * float(_9953 <= _15396))) + ((_9883[2] * _9884[2]) * float(_9953 <= _15474));
                                                    _12901 = _15478;
                                                }
                                                else
                                                {
                                                    float _12903;
                                                    if (_775.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10081 = floor(_9972);
                                                        vec2 _9891 = _9972 - _10081;
                                                        ivec2 _10103 = clamp(ivec2(_10081), ivec2(0), ivec2(_9969));
                                                        float _12895;
                                                        do
                                                        {
                                                            if (_9360 == 0u)
                                                            {
                                                                _12895 = texelFetch(CsmMap0, ivec3(_10103, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 1u)
                                                            {
                                                                _12895 = texelFetch(CsmMap1, ivec3(_10103, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 2u)
                                                            {
                                                                _12895 = texelFetch(CsmMap2, ivec3(_10103, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12895 = texelFetch(CsmMap3, ivec3(_10103, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15494 = clamp(ivec2(_10081) + ivec2(1, 0), ivec2(0), ivec2(_9969));
                                                        float _15565;
                                                        do
                                                        {
                                                            if (_9360 == 0u)
                                                            {
                                                                _15565 = texelFetch(CsmMap0, ivec3(_15494, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 1u)
                                                            {
                                                                _15565 = texelFetch(CsmMap1, ivec3(_15494, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 2u)
                                                            {
                                                                _15565 = texelFetch(CsmMap2, ivec3(_15494, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15565 = texelFetch(CsmMap3, ivec3(_15494, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15586 = clamp(ivec2(_10081) + ivec2(0, 1), ivec2(0), ivec2(_9969));
                                                        float _15657;
                                                        do
                                                        {
                                                            if (_9360 == 0u)
                                                            {
                                                                _15657 = texelFetch(CsmMap0, ivec3(_15586, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 1u)
                                                            {
                                                                _15657 = texelFetch(CsmMap1, ivec3(_15586, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 2u)
                                                            {
                                                                _15657 = texelFetch(CsmMap2, ivec3(_15586, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15657 = texelFetch(CsmMap3, ivec3(_15586, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15672 = clamp(ivec2(_10081) + ivec2(1), ivec2(0), ivec2(_9969));
                                                        float _15743;
                                                        do
                                                        {
                                                            if (_9360 == 0u)
                                                            {
                                                                _15743 = texelFetch(CsmMap0, ivec3(_15672, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 1u)
                                                            {
                                                                _15743 = texelFetch(CsmMap1, ivec3(_15672, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 2u)
                                                            {
                                                                _15743 = texelFetch(CsmMap2, ivec3(_15672, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15743 = texelFetch(CsmMap3, ivec3(_15672, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12903 = (((((1.0 - _9891.x) * (1.0 - _9891.y)) * float(_9953 <= _12895)) + ((_9891.x * (1.0 - _9891.y)) * float(_9953 <= _15565))) + (((1.0 - _9891.x) * _9891.y) * float(_9953 <= _15657))) + ((_9891.x * _9891.y) * float(_9953 <= _15743));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10145 = clamp(ivec2(floor(_9966)), ivec2(0), ivec2(_9969));
                                                        float _12891;
                                                        do
                                                        {
                                                            if (_9360 == 0u)
                                                            {
                                                                _12891 = texelFetch(CsmMap0, ivec3(_10145, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 1u)
                                                            {
                                                                _12891 = texelFetch(CsmMap1, ivec3(_10145, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9360 == 2u)
                                                            {
                                                                _12891 = texelFetch(CsmMap2, ivec3(_10145, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12891 = texelFetch(CsmMap3, ivec3(_10145, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12903 = float(_9953 <= _12891);
                                                    }
                                                    _12901 = _12903;
                                                }
                                                _12910 = _12901;
                                                break;
                                            } while(false);
                                            _12911 = mix(_12880, _12910, clamp((i_viewDepth - (_775.Csm.cascades[_12860].splitFar - _9332)) / _9332, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12911 = _12880;
                                        }
                                        _12912 = _12911;
                                        break;
                                    } while(false);
                                    _12913 = _12912;
                                    break;
                                } while(false);
                                vec3 _5224 = -_1615.SunLight.direction;
                                vec3 _5231 = (_1615.SunLight.color * _1615.SunLight.intensity) * ((_4816 > 0.5) ? _12913 : 1.0);
                                vec3 _12962;
                                if (_5183 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10437 = (_12663 * _5189) - _1615.SunLight.direction;
                                    float _10440 = dot(_10437, _10437);
                                    vec3 _10446 = _10437 * inversesqrt(_10440);
                                    bvec3 _10448 = bvec3(_10440 > 9.9999999392252902907785028219223e-09);
                                    _12962 = ((((_5231 * _12665) * _5180) * pow(clamp(dot(_4924, -vec3(_10448.x ? _10446.x : _5224.x, _10448.y ? _10446.y : _5224.y, _10448.z ? _10446.z : _5224.z)), 0.0, 1.0), max(_5192, 0.5))) * max(_5183, 0.0)) * exp(-max(_5186, 0.0));
                                }
                                else
                                {
                                    _12962 = vec3(0.0);
                                }
                                float _10404 = dot(_12663, _5224);
                                _12990 = _12962 + ((((_5231 * _12665) * _5180) * ((max(0.0, (_10404 + _5197) / (1.0 + _5197)) - max(0.0, _10404)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _12990 = vec3(0.0);
                            }
                            uvec3 _10477 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1668.ClusterGridData.tileSizePx)), uvec2(_1668.ClusterGridData.gridX - 1u, _1668.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1668.ClusterGridData.zNear)) * _1668.ClusterGridData.sliceScale) + _1668.ClusterGridData.sliceBias), 0.0, float(_1668.ClusterGridData.gridZ - 1u))));
                            uint _10543 = (_10477.x + (_10477.y * _1668.ClusterGridData.gridX)) + ((_10477.z * _1668.ClusterGridData.gridX) * _1668.ClusterGridData.gridY);
                            vec3 _12989;
                            _12989 = _12990;
                            mat4 _12292[6];
                            mat4 _12302[6];
                            vec3 _13436;
                            for (uint _12988 = 0u; _12988 < LightGrid_1._data[_10543].count; _12989 = _13436, _12988++)
                            {
                                uint _5300 = LightGrid_1._data[_10543].offset + _12988;
                                if (LightIndexList_1._data[_5300] < _1668.ClusterGridData.numPointLights)
                                {
                                    vec3 _5330 = PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].position - i_worldPos;
                                    float _5332 = length(_5330);
                                    vec3 _5337 = _5330 / vec3(max(_5332, 9.9999997473787516355514526367188e-05));
                                    float _10551 = _5332 / PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].radius;
                                    float _10554 = _10551 * _10551;
                                    float _10559 = clamp(1.0 - (_10554 * _10554), 0.0, 1.0);
                                    float _10567 = (_10559 * _10559) / max(_5332 * _5332, 9.9999997473787516355514526367188e-05);
                                    vec3 _13437;
                                    if (_10567 > 0.0)
                                    {
                                        float _13075;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].flags & 8u) == 0u)
                                            {
                                                _13075 = 1.0;
                                                break;
                                            }
                                            float _13074;
                                            do
                                            {
                                                if (_4816 < 0.5)
                                                {
                                                    _13074 = 1.0;
                                                    break;
                                                }
                                                vec4 _12300 = _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].posType;
                                                vec4 _12301 = _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].params;
                                                _12302[0] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[0u]);
                                                _12302[1] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[1u]);
                                                _12302[2] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[2u]);
                                                _12302[3] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[3u]);
                                                _12302[4] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[4u]);
                                                _12302[5] = spvWorkaroundRowMajor(_1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].vp[5u]);
                                                float _10651 = length(i_worldPos - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].posType.xyz);
                                                float _10661 = dot(_12663, i_worldPos - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].posType.xyz) / max(_10651, 9.9999997473787516355514526367188e-05);
                                                vec3 _10679 = i_worldPos + (_12663 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10651) / _12301.z) * sqrt(clamp(1.0 - (_10661 * _10661), 0.0, 1.0)))));
                                                vec3 _10684 = _10679 - _1286.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex].posType.xyz;
                                                vec3 _10595 = _10684;
                                                uint _13063;
                                                if (_12300.w < 0.5)
                                                {
                                                    vec3 _10597 = abs(_10684);
                                                    uint _13064;
                                                    if ((_10597.x >= _10597.y) && (_10597.x >= _10597.z))
                                                    {
                                                        _13064 = (_10595.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13065;
                                                        if (_10597.y >= _10597.z)
                                                        {
                                                            _13065 = (_10595.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13065 = (_10595.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13064 = _13065;
                                                    }
                                                    _13063 = _13064;
                                                }
                                                else
                                                {
                                                    _13063 = 0u;
                                                }
                                                if (_13063 >= uint(_12301.y))
                                                {
                                                    _13074 = 1.0;
                                                    break;
                                                }
                                                vec4 _10598 = vec4(_10679, 1.0) * _12302[_13063];
                                                if (_10598.w <= _12301.x)
                                                {
                                                    _13074 = 1.0;
                                                    break;
                                                }
                                                float _10753 = _10598.x / _10598.w;
                                                float _10758 = _10598.y / _10598.w;
                                                if ((_12300.w >= 0.5) && ((abs(_10753) > 1.0) || (abs(_10758) > 1.0)))
                                                {
                                                    _13074 = 1.0;
                                                    break;
                                                }
                                                int _10778 = int(_12301.z);
                                                int _10790 = clamp(int(roundEven((((clamp(_10753, -1.0, 1.0) * 0.5) + 0.5) * float(_10778)) - 0.5)), 0, _10778 - 1);
                                                int _10802 = clamp(int(roundEven(((0.5 - (clamp(_10758, -1.0, 1.0) * 0.5)) * float(_10778)) - 0.5)), 0, _10778 - 1);
                                                int _10806 = int(_13063) * _10778;
                                                int _10810 = (_10806 + _10778) - 1;
                                                float _10815 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10598.w);
                                                int _10837 = clamp(_10790 + (-1), 0, _10778 - 1);
                                                int _10849 = clamp(clamp(_10802 + (-1), 0, _10778 - 1) + _10806, _10806, _10810);
                                                float _13070;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _13070 = texelFetch(PointShadowMap0, ivec3(_10837, _10849, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _13070 = texelFetch(PointShadowMap1, ivec3(_10837, _10849, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _13070 = texelFetch(PointShadowMap2, ivec3(_10837, _10849, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13070 = texelFetch(PointShadowMap3, ivec3(_10837, _10849, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14190 = clamp(_10790, 0, _10778 - 1);
                                                int _14195 = clamp(clamp(_10802 + (-1), 0, _10778 - 1) + _10806, _10806, _10810);
                                                float _14252;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14252 = texelFetch(PointShadowMap0, ivec3(_14190, _14195, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14252 = texelFetch(PointShadowMap1, ivec3(_14190, _14195, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14252 = texelFetch(PointShadowMap2, ivec3(_14190, _14195, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14252 = texelFetch(PointShadowMap3, ivec3(_14190, _14195, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14271 = clamp(_10790 + 1, 0, _10778 - 1);
                                                int _14276 = clamp(clamp(_10802 + (-1), 0, _10778 - 1) + _10806, _10806, _10810);
                                                float _14333;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14333 = texelFetch(PointShadowMap0, ivec3(_14271, _14276, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14333 = texelFetch(PointShadowMap1, ivec3(_14271, _14276, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14333 = texelFetch(PointShadowMap2, ivec3(_14271, _14276, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14333 = texelFetch(PointShadowMap3, ivec3(_14271, _14276, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14358 = clamp(_10790 + (-1), 0, _10778 - 1);
                                                int _14363 = clamp(clamp(_10802, 0, _10778 - 1) + _10806, _10806, _10810);
                                                float _14420;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14420 = texelFetch(PointShadowMap0, ivec3(_14358, _14363, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14420 = texelFetch(PointShadowMap1, ivec3(_14358, _14363, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14420 = texelFetch(PointShadowMap2, ivec3(_14358, _14363, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14420 = texelFetch(PointShadowMap3, ivec3(_14358, _14363, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14437 = clamp(_10790, 0, _10778 - 1);
                                                int _14442 = clamp(clamp(_10802, 0, _10778 - 1) + _10806, _10806, _10810);
                                                float _14499;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14499 = texelFetch(PointShadowMap0, ivec3(_14437, _14442, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14499 = texelFetch(PointShadowMap1, ivec3(_14437, _14442, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14499 = texelFetch(PointShadowMap2, ivec3(_14437, _14442, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14499 = texelFetch(PointShadowMap3, ivec3(_14437, _14442, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14516 = clamp(_10790 + 1, 0, _10778 - 1);
                                                int _14521 = clamp(clamp(_10802, 0, _10778 - 1) + _10806, _10806, _10810);
                                                float _14578;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14578 = texelFetch(PointShadowMap0, ivec3(_14516, _14521, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14578 = texelFetch(PointShadowMap1, ivec3(_14516, _14521, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14578 = texelFetch(PointShadowMap2, ivec3(_14516, _14521, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14578 = texelFetch(PointShadowMap3, ivec3(_14516, _14521, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14606 = clamp(_10790 + (-1), 0, _10778 - 1);
                                                int _14611 = clamp(clamp(_10802 + 1, 0, _10778 - 1) + _10806, _10806, _10810);
                                                float _14668;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14668 = texelFetch(PointShadowMap0, ivec3(_14606, _14611, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14668 = texelFetch(PointShadowMap1, ivec3(_14606, _14611, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14668 = texelFetch(PointShadowMap2, ivec3(_14606, _14611, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14668 = texelFetch(PointShadowMap3, ivec3(_14606, _14611, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14685 = clamp(_10790, 0, _10778 - 1);
                                                int _14690 = clamp(clamp(_10802 + 1, 0, _10778 - 1) + _10806, _10806, _10810);
                                                float _14747;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14747 = texelFetch(PointShadowMap0, ivec3(_14685, _14690, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14747 = texelFetch(PointShadowMap1, ivec3(_14685, _14690, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14747 = texelFetch(PointShadowMap2, ivec3(_14685, _14690, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14747 = texelFetch(PointShadowMap3, ivec3(_14685, _14690, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14764 = clamp(_10790 + 1, 0, _10778 - 1);
                                                int _14769 = clamp(clamp(_10802 + 1, 0, _10778 - 1) + _10806, _10806, _10810);
                                                float _14826;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 0u)
                                                    {
                                                        _14826 = texelFetch(PointShadowMap0, ivec3(_14764, _14769, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 1u)
                                                    {
                                                        _14826 = texelFetch(PointShadowMap1, ivec3(_14764, _14769, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].shadowIndex == 2u)
                                                    {
                                                        _14826 = texelFetch(PointShadowMap2, ivec3(_14764, _14769, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14826 = texelFetch(PointShadowMap3, ivec3(_14764, _14769, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13074 = ((((((((float(_13070 >= (_10598.w - _10815)) + ((_14252 >= (_10598.w - _10815)) ? 2.0 : 0.0)) + float(_14333 >= (_10598.w - _10815))) + ((_14420 >= (_10598.w - _10815)) ? 2.0 : 0.0)) + ((_14499 >= (_10598.w - _10815)) ? 4.0 : 0.0)) + ((_14578 >= (_10598.w - _10815)) ? 2.0 : 0.0)) + float(_14668 >= (_10598.w - _10815))) + ((_14747 >= (_10598.w - _10815)) ? 2.0 : 0.0)) + float(_14826 >= (_10598.w - _10815))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13075 = _13074;
                                            break;
                                        } while(false);
                                        vec3 _5368 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5300]].intensity) * _10567) * (((_5183 > 0.001000000047497451305389404296875) && (_4816 > 0.5)) ? _13075 : 1.0);
                                        vec3 _13092;
                                        if (_5183 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11017 = _5337 + (_12663 * _5189);
                                            float _11020 = dot(_11017, _11017);
                                            vec3 _11026 = _11017 * inversesqrt(_11020);
                                            bvec3 _11028 = bvec3(_11020 > 9.9999999392252902907785028219223e-09);
                                            _13092 = ((((_5368 * _12665) * _5180) * pow(clamp(dot(_4924, -vec3(_11028.x ? _11026.x : _5337.x, _11028.y ? _11026.y : _5337.y, _11028.z ? _11026.z : _5337.z)), 0.0, 1.0), max(_5192, 0.5))) * max(_5183, 0.0)) * exp(-max(_5186, 0.0));
                                        }
                                        else
                                        {
                                            _13092 = vec3(0.0);
                                        }
                                        float _10984 = dot(_12663, _5337);
                                        _13437 = _12989 + (_13092 + ((((_5368 * _12665) * _5180) * ((max(0.0, (_10984 + _5197) / (1.0 + _5197)) - max(0.0, _10984)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13437 = _12989;
                                    }
                                    _13436 = _13437;
                                }
                                else
                                {
                                    uint _5387 = LightIndexList_1._data[_5300] - _1668.ClusterGridData.numPointLights;
                                    vec3 _5414 = SpotLightsBuffer_1._data[_5387].position - i_worldPos;
                                    float _5416 = length(_5414);
                                    vec3 _5421 = _5414 / vec3(max(_5416, 9.9999997473787516355514526367188e-05));
                                    float _11060 = _5416 / SpotLightsBuffer_1._data[_5387].radius;
                                    float _11063 = _11060 * _11060;
                                    float _11068 = clamp(1.0 - (_11063 * _11063), 0.0, 1.0);
                                    float _11085 = clamp((dot(-_5421, SpotLightsBuffer_1._data[_5387].direction) * SpotLightsBuffer_1._data[_5387].spotScale) + SpotLightsBuffer_1._data[_5387].spotOffset, 0.0, 1.0);
                                    float _5437 = ((_11068 * _11068) / max(_5416 * _5416, 9.9999997473787516355514526367188e-05)) * (_11085 * _11085);
                                    vec3 _13438;
                                    if (_5437 > 0.0)
                                    {
                                        float _13033;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5387].flags & 8u) == 0u)
                                            {
                                                _13033 = 1.0;
                                                break;
                                            }
                                            float _13032;
                                            do
                                            {
                                                if (_4816 < 0.5)
                                                {
                                                    _13032 = 1.0;
                                                    break;
                                                }
                                                vec4 _12290 = _1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].posType;
                                                vec4 _12291 = _1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].params;
                                                _12292[0] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[0u]);
                                                _12292[1] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[1u]);
                                                _12292[2] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[2u]);
                                                _12292[3] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[3u]);
                                                _12292[4] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[4u]);
                                                _12292[5] = spvWorkaroundRowMajor(_1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].vp[5u]);
                                                float _11172 = length(i_worldPos - _1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].posType.xyz);
                                                float _11182 = dot(_12663, i_worldPos - _1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].posType.xyz) / max(_11172, 9.9999997473787516355514526367188e-05);
                                                vec3 _11200 = i_worldPos + (_12663 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11172) / _12291.z) * sqrt(clamp(1.0 - (_11182 * _11182), 0.0, 1.0)))));
                                                vec3 _11205 = _11200 - _1286.PointShadows[SpotLightsBuffer_1._data[_5387].shadowIndex].posType.xyz;
                                                vec3 _11116 = _11205;
                                                uint _13021;
                                                if (_12290.w < 0.5)
                                                {
                                                    vec3 _11118 = abs(_11205);
                                                    uint _13022;
                                                    if ((_11118.x >= _11118.y) && (_11118.x >= _11118.z))
                                                    {
                                                        _13022 = (_11116.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13023;
                                                        if (_11118.y >= _11118.z)
                                                        {
                                                            _13023 = (_11116.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13023 = (_11116.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13022 = _13023;
                                                    }
                                                    _13021 = _13022;
                                                }
                                                else
                                                {
                                                    _13021 = 0u;
                                                }
                                                if (_13021 >= uint(_12291.y))
                                                {
                                                    _13032 = 1.0;
                                                    break;
                                                }
                                                vec4 _11119 = vec4(_11200, 1.0) * _12292[_13021];
                                                if (_11119.w <= _12291.x)
                                                {
                                                    _13032 = 1.0;
                                                    break;
                                                }
                                                float _11274 = _11119.x / _11119.w;
                                                float _11279 = _11119.y / _11119.w;
                                                if ((_12290.w >= 0.5) && ((abs(_11274) > 1.0) || (abs(_11279) > 1.0)))
                                                {
                                                    _13032 = 1.0;
                                                    break;
                                                }
                                                int _11299 = int(_12291.z);
                                                int _11311 = clamp(int(roundEven((((clamp(_11274, -1.0, 1.0) * 0.5) + 0.5) * float(_11299)) - 0.5)), 0, _11299 - 1);
                                                int _11323 = clamp(int(roundEven(((0.5 - (clamp(_11279, -1.0, 1.0) * 0.5)) * float(_11299)) - 0.5)), 0, _11299 - 1);
                                                int _11327 = int(_13021) * _11299;
                                                int _11331 = (_11327 + _11299) - 1;
                                                float _11336 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11119.w);
                                                int _11358 = clamp(_11311 + (-1), 0, _11299 - 1);
                                                int _11370 = clamp(clamp(_11323 + (-1), 0, _11299 - 1) + _11327, _11327, _11331);
                                                float _13028;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13028 = texelFetch(PointShadowMap0, ivec3(_11358, _11370, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13028 = texelFetch(PointShadowMap1, ivec3(_11358, _11370, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13028 = texelFetch(PointShadowMap2, ivec3(_11358, _11370, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13028 = texelFetch(PointShadowMap3, ivec3(_11358, _11370, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13532 = clamp(_11311, 0, _11299 - 1);
                                                int _13537 = clamp(clamp(_11323 + (-1), 0, _11299 - 1) + _11327, _11327, _11331);
                                                float _13594;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13594 = texelFetch(PointShadowMap0, ivec3(_13532, _13537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13594 = texelFetch(PointShadowMap1, ivec3(_13532, _13537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13594 = texelFetch(PointShadowMap2, ivec3(_13532, _13537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13594 = texelFetch(PointShadowMap3, ivec3(_13532, _13537, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13613 = clamp(_11311 + 1, 0, _11299 - 1);
                                                int _13618 = clamp(clamp(_11323 + (-1), 0, _11299 - 1) + _11327, _11327, _11331);
                                                float _13675;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13675 = texelFetch(PointShadowMap0, ivec3(_13613, _13618, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13675 = texelFetch(PointShadowMap1, ivec3(_13613, _13618, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13675 = texelFetch(PointShadowMap2, ivec3(_13613, _13618, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13675 = texelFetch(PointShadowMap3, ivec3(_13613, _13618, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13700 = clamp(_11311 + (-1), 0, _11299 - 1);
                                                int _13705 = clamp(clamp(_11323, 0, _11299 - 1) + _11327, _11327, _11331);
                                                float _13762;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13762 = texelFetch(PointShadowMap0, ivec3(_13700, _13705, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13762 = texelFetch(PointShadowMap1, ivec3(_13700, _13705, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13762 = texelFetch(PointShadowMap2, ivec3(_13700, _13705, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13762 = texelFetch(PointShadowMap3, ivec3(_13700, _13705, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13779 = clamp(_11311, 0, _11299 - 1);
                                                int _13784 = clamp(clamp(_11323, 0, _11299 - 1) + _11327, _11327, _11331);
                                                float _13841;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13841 = texelFetch(PointShadowMap0, ivec3(_13779, _13784, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13841 = texelFetch(PointShadowMap1, ivec3(_13779, _13784, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13841 = texelFetch(PointShadowMap2, ivec3(_13779, _13784, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13841 = texelFetch(PointShadowMap3, ivec3(_13779, _13784, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13858 = clamp(_11311 + 1, 0, _11299 - 1);
                                                int _13863 = clamp(clamp(_11323, 0, _11299 - 1) + _11327, _11327, _11331);
                                                float _13920;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _13920 = texelFetch(PointShadowMap0, ivec3(_13858, _13863, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _13920 = texelFetch(PointShadowMap1, ivec3(_13858, _13863, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _13920 = texelFetch(PointShadowMap2, ivec3(_13858, _13863, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13920 = texelFetch(PointShadowMap3, ivec3(_13858, _13863, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13948 = clamp(_11311 + (-1), 0, _11299 - 1);
                                                int _13953 = clamp(clamp(_11323 + 1, 0, _11299 - 1) + _11327, _11327, _11331);
                                                float _14010;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _14010 = texelFetch(PointShadowMap0, ivec3(_13948, _13953, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _14010 = texelFetch(PointShadowMap1, ivec3(_13948, _13953, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _14010 = texelFetch(PointShadowMap2, ivec3(_13948, _13953, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14010 = texelFetch(PointShadowMap3, ivec3(_13948, _13953, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14027 = clamp(_11311, 0, _11299 - 1);
                                                int _14032 = clamp(clamp(_11323 + 1, 0, _11299 - 1) + _11327, _11327, _11331);
                                                float _14089;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _14089 = texelFetch(PointShadowMap0, ivec3(_14027, _14032, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _14089 = texelFetch(PointShadowMap1, ivec3(_14027, _14032, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _14089 = texelFetch(PointShadowMap2, ivec3(_14027, _14032, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14089 = texelFetch(PointShadowMap3, ivec3(_14027, _14032, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14106 = clamp(_11311 + 1, 0, _11299 - 1);
                                                int _14111 = clamp(clamp(_11323 + 1, 0, _11299 - 1) + _11327, _11327, _11331);
                                                float _14168;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 0u)
                                                    {
                                                        _14168 = texelFetch(PointShadowMap0, ivec3(_14106, _14111, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 1u)
                                                    {
                                                        _14168 = texelFetch(PointShadowMap1, ivec3(_14106, _14111, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5387].shadowIndex == 2u)
                                                    {
                                                        _14168 = texelFetch(PointShadowMap2, ivec3(_14106, _14111, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14168 = texelFetch(PointShadowMap3, ivec3(_14106, _14111, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13032 = ((((((((float(_13028 >= (_11119.w - _11336)) + ((_13594 >= (_11119.w - _11336)) ? 2.0 : 0.0)) + float(_13675 >= (_11119.w - _11336))) + ((_13762 >= (_11119.w - _11336)) ? 2.0 : 0.0)) + ((_13841 >= (_11119.w - _11336)) ? 4.0 : 0.0)) + ((_13920 >= (_11119.w - _11336)) ? 2.0 : 0.0)) + float(_14010 >= (_11119.w - _11336))) + ((_14089 >= (_11119.w - _11336)) ? 2.0 : 0.0)) + float(_14168 >= (_11119.w - _11336))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13033 = _13032;
                                            break;
                                        } while(false);
                                        vec3 _5464 = ((SpotLightsBuffer_1._data[_5387].color * SpotLightsBuffer_1._data[_5387].intensity) * _5437) * (((_5183 > 0.001000000047497451305389404296875) && (_4816 > 0.5)) ? _13033 : 1.0);
                                        vec3 _13053;
                                        if (_5183 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11538 = _5421 + (_12663 * _5189);
                                            float _11541 = dot(_11538, _11538);
                                            vec3 _11547 = _11538 * inversesqrt(_11541);
                                            bvec3 _11549 = bvec3(_11541 > 9.9999999392252902907785028219223e-09);
                                            _13053 = ((((_5464 * _12665) * _5180) * pow(clamp(dot(_4924, -vec3(_11549.x ? _11547.x : _5421.x, _11549.y ? _11547.y : _5421.y, _11549.z ? _11547.z : _5421.z)), 0.0, 1.0), max(_5192, 0.5))) * max(_5183, 0.0)) * exp(-max(_5186, 0.0));
                                        }
                                        else
                                        {
                                            _13053 = vec3(0.0);
                                        }
                                        float _11505 = dot(_12663, _5421);
                                        _13438 = _12989 + (_13053 + ((((_5464 * _12665) * _5180) * ((max(0.0, (_11505 + _5197) / (1.0 + _5197)) - max(0.0, _11505)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13438 = _12989;
                                    }
                                    _13436 = _13438;
                                }
                            }
                            _13128 = _5106 + (_12989 * _5200);
                        }
                        else
                        {
                            _13128 = _5106;
                        }
                        _13127 = _13128;
                    }
                    else
                    {
                        _13127 = _5106;
                    }
                    _13126 = _13127;
                }
                _13125 = _13126;
            }
            else
            {
                vec3 _13129;
                if (((i_sssH.w > 0.5) || ((_4744 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5509 = -_1615.SunLight.direction;
                    bvec3 _5510 = bvec3(_1605.Globals.hasSun != 0u);
                    vec3 _5519 = _1615.SunLight.color * _1615.SunLight.intensity;
                    bvec3 _5520 = bvec3(_1605.Globals.hasSun != 0u);
                    vec3 _12859;
                    do
                    {
                        float _11593 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11593 <= 0.001000000047497451305389404296875)
                        {
                            _12859 = _5106;
                            break;
                        }
                        float _11607 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11626 = clamp(min(clamp((dot(_12663, vec3(_5510.x ? _5509.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5510.y ? _5509.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5510.z ? _5509.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11607) / (1.0 + _11607), 0.0, 1.0), clamp(dot(_5106, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12665 * vec3(_5520.x ? _5519.x : vec3(1.0).x, _5520.y ? _5519.y : vec3(1.0).y, _5520.z ? _5519.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11607 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11634 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11626 * 2.0));
                        vec3 _11641 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11626 - 0.5) * 2.0));
                        bvec3 _11642 = bvec3(_11626 < 0.5);
                        vec3 _11643 = vec3(_11642.x ? _11634.x : _11641.x, _11642.y ? _11634.y : _11641.y, _11642.z ? _11634.z : _11641.z);
                        _12859 = mix(_5106, _5106 * (_11643 / vec3(max(dot(_11643, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11593));
                        break;
                    } while(false);
                    _13129 = _12859;
                }
                else
                {
                    _13129 = _5106;
                }
                _13125 = _13129;
            }
            _13124 = _13125;
        }
        else
        {
            _13124 = _5106;
        }
        vec3 _5548 = _13124 + i_emissive;
        vec3 _13245;
        if (_4751 == 1)
        {
            _13245 = _12665 + i_emissive;
        }
        else
        {
            vec3 _13246;
            if (_4751 == 2)
            {
                vec3 _5565 = -_1615.SunLight.direction;
                bvec3 _5566 = bvec3(_1605.Globals.hasSun != 0u);
                vec3 _5567 = vec3(_5566.x ? _5565.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5566.y ? _5565.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5566.z ? _5565.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5575 = _1615.SunLight.color * _1615.SunLight.intensity;
                bvec3 _5576 = bvec3(_1605.Globals.hasSun != 0u);
                float _11678 = clamp(dot(_12663, normalize(_4924 + _5567)), 0.0, 1.0);
                float _11696 = ((_11678 * _11678) * (-0.999997437000274658203125)) + 1.0;
                _13246 = _5548 + ((vec3(_5576.x ? _5575.x : vec3(1.0).x, _5576.y ? _5575.y : vec3(1.0).y, _5576.z ? _5575.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11696) * _11696, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12663, _4924), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12663, _5567), 0.0, 1.0));
            }
            else
            {
                vec3 _13247;
                if (_4751 == 3)
                {
                    vec3 _11717 = reflect(-_4924, _12663);
                    vec3 _11748 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11717.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11757 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11717.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11758 = bvec3(_11717.y >= 0.0);
                    vec3 _11766 = mix(vec3(0.07999999821186065673828125), _12665, vec3(0.85000002384185791015625));
                    _13247 = (_5548 * 0.3499999940395355224609375) + ((vec3(_11758.x ? _11748.x : _11757.x, _11758.y ? _11748.y : _11757.y, _11758.z ? _11748.z : _11757.z) * (_11766 + ((vec3(1.0) - _11766) * pow(clamp(1.0 - clamp(dot(_12663, _4924), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4953 * 0.75)));
                }
                else
                {
                    vec3 _13248;
                    if (_4751 == 4)
                    {
                        _13248 = (_12665 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12663, _4924), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13249;
                        if (_4751 == 5)
                        {
                            vec3 _5620 = -_1615.SunLight.direction;
                            bvec3 _5621 = bvec3(_1605.Globals.hasSun != 0u);
                            vec3 _5622 = vec3(_5621.x ? _5620.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5621.y ? _5620.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5621.z ? _5620.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5630 = _1615.SunLight.color * _1615.SunLight.intensity;
                            bvec3 _5631 = bvec3(_1605.Globals.hasSun != 0u);
                            vec3 _5632 = vec3(_5631.x ? _5630.x : vec3(1.0).x, _5631.y ? _5630.y : vec3(1.0).y, _5631.z ? _5630.z : vec3(1.0).z);
                            float _11820 = dot(_12663, _5622);
                            _13249 = ((((_12665 * _5632) * ((_11820 > 0.550000011920928955078125) ? 1.0 : ((_11820 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5632 * ((step(0.959999978542327880859375, clamp(dot(_12663, normalize(_4924 + _5622)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12663, _4924), 0.0, 1.0)) * 0.25)))) * _5918) + i_emissive;
                        }
                        else
                        {
                            vec3 _13250;
                            if (_4751 == 6)
                            {
                                vec3 _11869 = _12665 * 2.2000000476837158203125;
                                bvec3 _11870 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13250 = vec3(_11870.x ? i_emissive.x : _11869.x, _11870.y ? i_emissive.y : _11869.y, _11870.z ? i_emissive.z : _11869.z);
                            }
                            else
                            {
                                _13250 = _5548;
                            }
                            _13249 = _13250;
                        }
                        _13248 = _13249;
                    }
                    _13247 = _13248;
                }
                _13246 = _13247;
            }
            _13245 = _13246;
        }
        float _13262;
        if ((_4744 & 8388608u) != 0u)
        {
            _13262 = i_baseColor.w * _12662;
        }
        else
        {
            _13262 = i_baseColor.w;
        }
        vec3 _13260;
        if (_4756 > 0.0040000001899898052215576171875)
        {
            vec3 _5675 = -_1615.SunLight.direction;
            bvec3 _5676 = bvec3(_1605.Globals.hasSun != 0u);
            vec3 _5677 = vec3(_5676.x ? _5675.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5676.y ? _5675.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5676.z ? _5675.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5685 = _1615.SunLight.color * _1615.SunLight.intensity;
            bvec3 _5686 = bvec3(_1605.Globals.hasSun != 0u);
            float _11891 = clamp(dot(_12663, normalize(_4924 + _5677)), 0.0, 1.0);
            float _11909 = ((_11891 * _11891) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11930 = reflect(-_4924, _12663);
            vec3 _11961 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11930.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11970 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11930.y * (-2.5), 0.0, 1.0)));
            bvec3 _11971 = bvec3(_11930.y >= 0.0);
            _13260 = _13245 + ((((vec3(_5686.x ? _5685.x : vec3(1.0).x, _5686.y ? _5685.y : vec3(1.0).y, _5686.z ? _5685.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11909) * _11909, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12663, _4924), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12663, _5677), 0.0, 1.0)) + ((((vec3(_11971.x ? _11961.x : _11970.x, _11971.y ? _11961.y : _11970.y, _11971.z ? _11961.z : _11970.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12663, _4924), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4964, 5.0)))) * 0.550000011920928955078125)) * _4756);
        }
        else
        {
            _13260 = _13245;
        }
        vec3 _13263;
        float _13273;
        if (_4761 > 0.0040000001899898052215576171875)
        {
            float _5721 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4964, 5.0));
            vec3 _12001 = reflect(-_4924, _12663);
            vec3 _12032 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12001.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12041 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12001.y * (-2.5), 0.0, 1.0)));
            bvec3 _12042 = bvec3(_12001.y >= 0.0);
            vec3 _12050 = mix(vec3(0.07999999821186065673828125), mix(_12665, vec3(1.0), vec3(_5721)), vec3(0.85000002384185791015625));
            _13273 = mix(_13262, clamp((_5721 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4761);
            _13263 = mix(_13260, (((vec3(_12042.x ? _12032.x : _12041.x, _12042.y ? _12032.y : _12041.y, _12042.z ? _12032.z : _12041.z) * (_12050 + ((vec3(1.0) - _12050) * pow(clamp(1.0 - clamp(dot(_12663, _4924), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4953 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13260 * 0.3499999940395355224609375), vec3(_4761));
        }
        else
        {
            _13273 = _13262;
            _13263 = _13260;
        }
        vec3 _13265;
        if (i_fogParams.z > 0.0)
        {
            _13265 = mix(_13263, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13265 = _13263;
        }
        vec3 _13267;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13266;
            if (_1605.Globals.hasSun != 0u)
            {
                _13266 = mix(i_aerialColor.xyz, _1615.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4924, -_1615.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13266 = i_aerialColor.xyz;
            }
            _13267 = mix(_13265, _13266, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13267 = _13265;
        }
        if (_4751 == 1)
        {
            vec3 _12079 = clamp(_13267, vec3(0.0), vec3(1.0));
            _13276 = vec4(mix(pow((_12079 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12079 * vec3(0.077399380505084991455078125), step(_12079, vec3(0.040449999272823333740234375))), _13273);
            break;
        }
        uint _5867 = (_1605.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13269;
        do
        {
            if (_5867 == 1u)
            {
                vec3 _12124 = max(_13267, vec3(0.0));
                vec3 _12142 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12124), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12124), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12124)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12169 = _12142 * _12142;
                vec3 _12172 = _12169 * _12169;
                vec3 _12197 = (((((((_12172 * 15.5) * _12169) - ((_12172 * 40.1399993896484375) * _12142)) + (_12172 * 31.95999908447265625)) - ((_12169 * 6.868000030517578125) * _12142)) + (_12169 * 0.4298000037670135498046875)) + (_12142 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12155 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12197), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12197), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12197)), vec3(0.0), vec3(1.0));
                _13269 = mix(vec3(0.0), pow(max(_12155, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12155));
                break;
            }
            if (_5867 == 2u)
            {
                vec3 _13268;
                do
                {
                    vec3 _12210 = max(_13267, vec3(0.0));
                    vec3 _12200 = _12210;
                    float _12218 = min(_12200.x, min(_12200.y, _12200.z));
                    _12200 = _12210 - vec3((_12218 < 0.07999999821186065673828125) ? (_12218 - ((6.25 * _12218) * _12218)) : 0.039999999105930328369140625);
                    float _12233 = _12200.x;
                    float _12235 = _12200.y;
                    float _12237 = _12200.z;
                    float _12239 = max(_12233, max(_12235, _12237));
                    if (_12239 < 0.7599999904632568359375)
                    {
                        _13268 = _12200;
                        break;
                    }
                    float _12249 = 1.0 - (0.057599999010562896728515625 / (_12239 + (-0.519999980926513671875)));
                    vec3 _12253 = _12200;
                    vec3 _12254 = _12253 * (_12249 / _12239);
                    _12200 = _12254;
                    _13268 = mix(_12254, vec3(_12249), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12239 - _12249)) + 1.0))));
                    break;
                } while(false);
                _13269 = _13268;
                break;
            }
            _13269 = clamp((_13267 * ((_13267 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13267 * ((_13267 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13276 = vec4(_13269, _13273);
        break;
    } while(false);
    _entryPointOutput = _13276;
}

