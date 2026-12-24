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
} _1292;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1611;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1621;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1674;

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
} _1891;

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
    vec4 _13289;
    do
    {
        vec2 _4732 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4735 = dFdx(i_worldPos);
        vec3 _4738 = dFdy(i_worldPos);
        vec2 _4740 = dFdx(_4732);
        vec2 _4474 = _4740;
        vec2 _4742 = dFdy(_4732);
        vec2 _4475 = _4742;
        uint _4749 = uint(max(i_texInfo.z, 0.0));
        int _4756 = int((_4749 >> 1u) & 15u);
        float _4761 = float((_4749 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4766 = float((_4749 >> 12u) & 127u) * 0.0078740157186985015869140625;
        float _12675;
        vec3 _12678;
        if ((_4749 & 1u) != 0u)
        {
            vec4 _4788 = textureGrad(AlbedoMap, _4732, _4740, _4742);
            vec4 _4487 = _4788;
            _12678 = i_baseColor.xyz * _4788.xyz;
            _12675 = _4487.w;
        }
        else
        {
            _12678 = i_baseColor.xyz;
            _12675 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12675) < i_normalInfo.y))
        {
            discard;
        }
        uint _4818 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4821 = float(_4818 & 1u);
        uint _4824 = (_4818 >> 1u) & 63u;
        vec3 _4827 = normalize(i_normal);
        vec3 _12676;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _4838 = textureGrad(NormalMap, _4732, _4740, _4742);
            vec4 _4494 = _4838;
            vec2 _4843 = (_4838.xy * 2.0) - vec2(1.0);
            vec2 _4495 = _4843;
            vec3 _4497 = vec3(_4495.x, -_4495.y, (_4494.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4843, _4843))) : ((_4494.z * 2.0) - 1.0));
            vec3 _4867 = cross(_4738, _4827);
            vec3 _4870 = cross(_4827, _4735);
            vec3 _4879 = (_4867 * _4474.x) + (_4870 * _4475.x);
            vec3 _4888 = (_4867 * _4474.y) + (_4870 * _4475.y);
            float _4897 = inversesqrt(max(max(dot(_4879, _4879), dot(_4888, _4888)), 9.9999999600419720025001879548654e-13));
            _12676 = normalize(mix(_4827, normalize(((_4879 * (_4497.x * _4897)) + (_4888 * (_4497.y * _4897))) + (_4827 * _4497.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12676 = _4827;
        }
        vec3 _4929 = normalize(i_toCam);
        vec3 _4936 = dFdx(_12676);
        vec3 _4938 = dFdy(_12676);
        float _4958 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4936, _4936) + dot(_4938, _4938))), 0.0, 1.0)), 0.04500000178813934326171875);
        uvec2 _5884 = uvec2(textureSize(AoMap, 0));
        vec4 _5922 = texelFetch(AoMap, ivec3(min(ivec2(gl_FragCoord.xy), (ivec2(int(_5884.x), int(_5884.y)) - ivec2(1))), 0).xy, 0);
        float _5923 = _5922.x;
        float _4969 = max(dot(_12676, _4929), 9.9999997473787516355514526367188e-05);
        vec3 _4973 = mix(vec3(0.039999999105930328369140625), _12678, vec3(i_material.x));
        vec2 _5940 = (clamp(vec2(clamp(_4969, 0.0, 1.0), clamp(_4958, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _5942 = ivec2(_5940);
        ivec2 _5926 = _5942;
        ivec2 _5946 = min((_5942 + ivec2(1)), ivec2(31));
        ivec2 _5927 = _5946;
        vec2 _5928 = _5940 - vec2(_5942);
        vec2 _4512 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_5942, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5927.x, _5926.y, 0).xy, 0).xy), vec2(_5928.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_5926.x, _5927.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5946, 0).xy, 0).xy), vec2(_5928.x)), vec2(_5928.y));
        vec3 _4985 = (_4973 * _4512.x) + vec3(_4512.y);
        float _4993 = 1.0 - clamp(_4512.x + _4512.y, 0.0, 1.0);
        vec3 _5000 = _4973 + ((vec3(1.0) - _4973) * vec3(0.0476190485060214996337890625));
        vec3 _5015 = _4985 + (((_4985 * _5000) * _4993) / max(vec3(1.0) - (_5000 * _4993), vec3(9.9999997473787516355514526367188e-05)));
        float _6033 = _4958 * _4958;
        float _6036 = clamp(1.0 - _6033, 0.0, 1.0);
        vec4 _5057 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4524 = _5057;
        vec3 _4526 = _12676;
        vec3 _6127 = (((((((_1891.Ibl.sh[0].xyz + (_1891.Ibl.sh[1].xyz * _4526.y)) + (_1891.Ibl.sh[2].xyz * _4526.z)) + (_1891.Ibl.sh[3].xyz * _4526.x)) + (_1891.Ibl.sh[4].xyz * (_4526.x * _4526.y))) + (_1891.Ibl.sh[5].xyz * (_4526.y * _4526.z))) + (_1891.Ibl.sh[6].xyz * (((3.0 * _4526.z) * _4526.z) - 1.0))) + (_1891.Ibl.sh[7].xyz * (_4526.x * _4526.z))) + (_1891.Ibl.sh[8].xyz * ((_4526.x * _4526.x) - (_4526.y * _4526.y)));
        vec3 _4528 = normalize(mix(_12676, (_12676 * (2.0 * dot(_12676, _4929))) - _4929, vec3(_6036 * (sqrt(_6036) + _6033))));
        vec3 _6214 = (((((((_1891.Ibl.sh[0].xyz + (_1891.Ibl.sh[1].xyz * _4528.y)) + (_1891.Ibl.sh[2].xyz * _4528.z)) + (_1891.Ibl.sh[3].xyz * _4528.x)) + (_1891.Ibl.sh[4].xyz * (_4528.x * _4528.y))) + (_1891.Ibl.sh[5].xyz * (_4528.y * _4528.z))) + (_1891.Ibl.sh[6].xyz * (((3.0 * _4528.z) * _4528.z) - 1.0))) + (_1891.Ibl.sh[7].xyz * (_4528.x * _4528.z))) + (_1891.Ibl.sh[8].xyz * ((_4528.x * _4528.x) - (_4528.y * _4528.y)));
        vec3 _12787;
        if (_1611.Globals.hasSun != 0u)
        {
            vec3 _12679;
            do
            {
                float _6506 = clamp(dot(_12676, -_1621.SunLight.direction), 0.0, 1.0);
                if (_6506 <= 0.0)
                {
                    _12679 = vec3(0.0);
                    break;
                }
                vec3 _6515 = normalize(_4929 - _1621.SunLight.direction);
                float _6521 = max(dot(_12676, _4929), 9.9999997473787516355514526367188e-05);
                float _6526 = clamp(dot(_12676, _6515), 0.0, 1.0);
                vec3 _6537 = mix(vec3(0.039999999105930328369140625), _12678, vec3(i_material.x));
                float _6581 = clamp(1.0 - clamp(dot(_4929, _6515), 0.0, 1.0), 0.0, 1.0);
                float _6584 = _6581 * _6581;
                vec3 _6595 = _6537 + ((vec3(1.0) - _6537) * ((_6584 * _6584) * _6581));
                float _6603 = max(_4958, 0.04500000178813934326171875);
                float _6606 = _6603 * _6603;
                float _6609 = _6606 * _6606;
                float _6617 = max(((_6526 * _6526) * (_6609 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6631 = max(_4958, 0.04500000178813934326171875);
                float _6638 = ((_6631 * _6631) * _6631) * _6631;
                _12679 = ((((((vec3(1.0) - _6595) * (1.0 - i_material.x)) * _12678) * vec3(0.3183098733425140380859375)) + (_6595 * ((_6609 / ((3.1415927410125732421875 * _6617) * _6617)) * (0.5 / max((_6506 * sqrt(((_6521 * _6521) * (1.0 - _6638)) + _6638)) + (_6521 * sqrt(((_6506 * _6506) * (1.0 - _6638)) + _6638)), 9.9999997473787516355514526367188e-06))))) * (_1621.SunLight.color * _1621.SunLight.intensity)) * _6506;
                break;
            } while(false);
            vec3 _12758;
            if ((_4821 > 0.5) && any(greaterThan(_12679, vec3(0.0))))
            {
                float _12733;
                do
                {
                    if (i_sunFromRt > 1.5)
                    {
                        _12733 = 1.0;
                        break;
                    }
                    if (i_sunFromRt > 0.5)
                    {
                        _12733 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12732;
                    do
                    {
                        uint _12680;
                        _12680 = 0u;
                        uint _6733;
                        for (; (_12680 < _775.Csm.cascadeCount) && (i_viewDepth > _775.Csm.cascades[_12680].splitFar); _12680 = _6733)
                        {
                            _6733 = _12680 + uint(1);
                        }
                        if (_12680 >= _775.Csm.cascadeCount)
                        {
                            _12732 = 1.0;
                            break;
                        }
                        float _12700;
                        do
                        {
                            vec4 _6867 = vec4(i_worldPos + (_12676 * (_775.Csm.normalBias * _775.Csm.cascades[_12680].texelWorldSize)), 1.0) * _775.Csm.cascades[_12680].viewProj;
                            vec3 _6808 = _6867.xyz;
                            if (any(greaterThan(abs(_6867.xy), vec2(1.0))) || (_6808.z > 1.0))
                            {
                                _12700 = 1.0;
                                break;
                            }
                            float _6887 = _6808.z - (_775.Csm.depthBias / _775.Csm.cascades[_12680].depthRange);
                            vec2 _6900 = vec2((_6808.x * 0.5) + 0.5, 0.5 - (_6808.y * 0.5)) * _775.Csm.shadowMapSize;
                            int _6903 = int(_775.Csm.shadowMapSize) - 1;
                            vec2 _6906 = _6900 - vec2(0.5);
                            float _12691;
                            if (_775.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6914 = floor(_6900);
                                vec2 _6816 = _6906 - _6914;
                                float _6817[3] = float[]((0.5 * (0.5 - _6816.x)) * (0.5 - _6816.x), 0.75 - (_6816.x * _6816.x), (0.5 * (0.5 + _6816.x)) * (0.5 + _6816.x));
                                float _6818[3] = float[]((0.5 * (0.5 - _6816.y)) * (0.5 - _6816.y), 0.75 - (_6816.y * _6816.y), (0.5 * (0.5 + _6816.y)) * (0.5 + _6816.y));
                                ivec2 _6984 = clamp(ivec2(_6914) + ivec2(-1), ivec2(0), ivec2(_6903));
                                float _12696;
                                do
                                {
                                    if (_12680 == 0u)
                                    {
                                        _12696 = texelFetch(CsmMap0, ivec3(_6984, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 1u)
                                    {
                                        _12696 = texelFetch(CsmMap1, ivec3(_6984, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 2u)
                                    {
                                        _12696 = texelFetch(CsmMap2, ivec3(_6984, 0).xy, 0).x;
                                        break;
                                    }
                                    _12696 = texelFetch(CsmMap3, ivec3(_6984, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18924 = clamp(ivec2(_6914) + ivec2(0, -1), ivec2(0), ivec2(_6903));
                                float _18985;
                                do
                                {
                                    if (_12680 == 0u)
                                    {
                                        _18985 = texelFetch(CsmMap0, ivec3(_18924, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 1u)
                                    {
                                        _18985 = texelFetch(CsmMap1, ivec3(_18924, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 2u)
                                    {
                                        _18985 = texelFetch(CsmMap2, ivec3(_18924, 0).xy, 0).x;
                                        break;
                                    }
                                    _18985 = texelFetch(CsmMap3, ivec3(_18924, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19004 = clamp(ivec2(_6914) + ivec2(1, -1), ivec2(0), ivec2(_6903));
                                float _19065;
                                do
                                {
                                    if (_12680 == 0u)
                                    {
                                        _19065 = texelFetch(CsmMap0, ivec3(_19004, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 1u)
                                    {
                                        _19065 = texelFetch(CsmMap1, ivec3(_19004, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 2u)
                                    {
                                        _19065 = texelFetch(CsmMap2, ivec3(_19004, 0).xy, 0).x;
                                        break;
                                    }
                                    _19065 = texelFetch(CsmMap3, ivec3(_19004, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19088 = clamp(ivec2(_6914) + ivec2(-1, 0), ivec2(0), ivec2(_6903));
                                float _19149;
                                do
                                {
                                    if (_12680 == 0u)
                                    {
                                        _19149 = texelFetch(CsmMap0, ivec3(_19088, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 1u)
                                    {
                                        _19149 = texelFetch(CsmMap1, ivec3(_19088, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 2u)
                                    {
                                        _19149 = texelFetch(CsmMap2, ivec3(_19088, 0).xy, 0).x;
                                        break;
                                    }
                                    _19149 = texelFetch(CsmMap3, ivec3(_19088, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19166 = clamp(ivec2(_6914), ivec2(0), ivec2(_6903));
                                float _19227;
                                do
                                {
                                    if (_12680 == 0u)
                                    {
                                        _19227 = texelFetch(CsmMap0, ivec3(_19166, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 1u)
                                    {
                                        _19227 = texelFetch(CsmMap1, ivec3(_19166, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 2u)
                                    {
                                        _19227 = texelFetch(CsmMap2, ivec3(_19166, 0).xy, 0).x;
                                        break;
                                    }
                                    _19227 = texelFetch(CsmMap3, ivec3(_19166, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19244 = clamp(ivec2(_6914) + ivec2(1, 0), ivec2(0), ivec2(_6903));
                                float _19305;
                                do
                                {
                                    if (_12680 == 0u)
                                    {
                                        _19305 = texelFetch(CsmMap0, ivec3(_19244, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 1u)
                                    {
                                        _19305 = texelFetch(CsmMap1, ivec3(_19244, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 2u)
                                    {
                                        _19305 = texelFetch(CsmMap2, ivec3(_19244, 0).xy, 0).x;
                                        break;
                                    }
                                    _19305 = texelFetch(CsmMap3, ivec3(_19244, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19331 = clamp(ivec2(_6914) + ivec2(-1, 1), ivec2(0), ivec2(_6903));
                                float _19392;
                                do
                                {
                                    if (_12680 == 0u)
                                    {
                                        _19392 = texelFetch(CsmMap0, ivec3(_19331, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 1u)
                                    {
                                        _19392 = texelFetch(CsmMap1, ivec3(_19331, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 2u)
                                    {
                                        _19392 = texelFetch(CsmMap2, ivec3(_19331, 0).xy, 0).x;
                                        break;
                                    }
                                    _19392 = texelFetch(CsmMap3, ivec3(_19331, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19409 = clamp(ivec2(_6914) + ivec2(0, 1), ivec2(0), ivec2(_6903));
                                float _19470;
                                do
                                {
                                    if (_12680 == 0u)
                                    {
                                        _19470 = texelFetch(CsmMap0, ivec3(_19409, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 1u)
                                    {
                                        _19470 = texelFetch(CsmMap1, ivec3(_19409, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 2u)
                                    {
                                        _19470 = texelFetch(CsmMap2, ivec3(_19409, 0).xy, 0).x;
                                        break;
                                    }
                                    _19470 = texelFetch(CsmMap3, ivec3(_19409, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19487 = clamp(ivec2(_6914) + ivec2(1), ivec2(0), ivec2(_6903));
                                float _19548;
                                do
                                {
                                    if (_12680 == 0u)
                                    {
                                        _19548 = texelFetch(CsmMap0, ivec3(_19487, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 1u)
                                    {
                                        _19548 = texelFetch(CsmMap1, ivec3(_19487, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12680 == 2u)
                                    {
                                        _19548 = texelFetch(CsmMap2, ivec3(_19487, 0).xy, 0).x;
                                        break;
                                    }
                                    _19548 = texelFetch(CsmMap3, ivec3(_19487, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19552 = (((((((((_6817[0] * _6818[0]) * float(_6887 <= _12696)) + ((_6817[1] * _6818[0]) * float(_6887 <= _18985))) + ((_6817[2] * _6818[0]) * float(_6887 <= _19065))) + ((_6817[0] * _6818[1]) * float(_6887 <= _19149))) + ((_6817[1] * _6818[1]) * float(_6887 <= _19227))) + ((_6817[2] * _6818[1]) * float(_6887 <= _19305))) + ((_6817[0] * _6818[2]) * float(_6887 <= _19392))) + ((_6817[1] * _6818[2]) * float(_6887 <= _19470))) + ((_6817[2] * _6818[2]) * float(_6887 <= _19548));
                                _12691 = _19552;
                            }
                            else
                            {
                                float _12693;
                                if (_775.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7015 = floor(_6906);
                                    vec2 _6825 = _6906 - _7015;
                                    ivec2 _7037 = clamp(ivec2(_7015), ivec2(0), ivec2(_6903));
                                    float _12685;
                                    do
                                    {
                                        if (_12680 == 0u)
                                        {
                                            _12685 = texelFetch(CsmMap0, ivec3(_7037, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 1u)
                                        {
                                            _12685 = texelFetch(CsmMap1, ivec3(_7037, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 2u)
                                        {
                                            _12685 = texelFetch(CsmMap2, ivec3(_7037, 0).xy, 0).x;
                                            break;
                                        }
                                        _12685 = texelFetch(CsmMap3, ivec3(_7037, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19568 = clamp(ivec2(_7015) + ivec2(1, 0), ivec2(0), ivec2(_6903));
                                    float _19639;
                                    do
                                    {
                                        if (_12680 == 0u)
                                        {
                                            _19639 = texelFetch(CsmMap0, ivec3(_19568, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 1u)
                                        {
                                            _19639 = texelFetch(CsmMap1, ivec3(_19568, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 2u)
                                        {
                                            _19639 = texelFetch(CsmMap2, ivec3(_19568, 0).xy, 0).x;
                                            break;
                                        }
                                        _19639 = texelFetch(CsmMap3, ivec3(_19568, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19660 = clamp(ivec2(_7015) + ivec2(0, 1), ivec2(0), ivec2(_6903));
                                    float _19731;
                                    do
                                    {
                                        if (_12680 == 0u)
                                        {
                                            _19731 = texelFetch(CsmMap0, ivec3(_19660, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 1u)
                                        {
                                            _19731 = texelFetch(CsmMap1, ivec3(_19660, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 2u)
                                        {
                                            _19731 = texelFetch(CsmMap2, ivec3(_19660, 0).xy, 0).x;
                                            break;
                                        }
                                        _19731 = texelFetch(CsmMap3, ivec3(_19660, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19746 = clamp(ivec2(_7015) + ivec2(1), ivec2(0), ivec2(_6903));
                                    float _19817;
                                    do
                                    {
                                        if (_12680 == 0u)
                                        {
                                            _19817 = texelFetch(CsmMap0, ivec3(_19746, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 1u)
                                        {
                                            _19817 = texelFetch(CsmMap1, ivec3(_19746, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 2u)
                                        {
                                            _19817 = texelFetch(CsmMap2, ivec3(_19746, 0).xy, 0).x;
                                            break;
                                        }
                                        _19817 = texelFetch(CsmMap3, ivec3(_19746, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12693 = (((((1.0 - _6825.x) * (1.0 - _6825.y)) * float(_6887 <= _12685)) + ((_6825.x * (1.0 - _6825.y)) * float(_6887 <= _19639))) + (((1.0 - _6825.x) * _6825.y) * float(_6887 <= _19731))) + ((_6825.x * _6825.y) * float(_6887 <= _19817));
                                }
                                else
                                {
                                    ivec2 _7079 = clamp(ivec2(floor(_6900)), ivec2(0), ivec2(_6903));
                                    float _12681;
                                    do
                                    {
                                        if (_12680 == 0u)
                                        {
                                            _12681 = texelFetch(CsmMap0, ivec3(_7079, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 1u)
                                        {
                                            _12681 = texelFetch(CsmMap1, ivec3(_7079, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12680 == 2u)
                                        {
                                            _12681 = texelFetch(CsmMap2, ivec3(_7079, 0).xy, 0).x;
                                            break;
                                        }
                                        _12681 = texelFetch(CsmMap3, ivec3(_7079, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12693 = float(_6887 <= _12681);
                                }
                                _12691 = _12693;
                            }
                            _12700 = _12691;
                            break;
                        } while(false);
                        float _6766 = _775.Csm.blendFraction * (_775.Csm.cascades[_12680].splitFar - _775.Csm.cascades[_12680].splitNear);
                        float _12731;
                        if ((((_12680 + 1u) < _775.Csm.cascadeCount) && (_6766 > 0.0)) && (i_viewDepth > (_775.Csm.cascades[_12680].splitFar - _6766)))
                        {
                            uint _6794 = _12680 + 1u;
                            float _12730;
                            do
                            {
                                vec4 _7367 = vec4(i_worldPos + (_12676 * (_775.Csm.normalBias * _775.Csm.cascades[_6794].texelWorldSize)), 1.0) * _775.Csm.cascades[_6794].viewProj;
                                vec3 _7308 = _7367.xyz;
                                if (any(greaterThan(abs(_7367.xy), vec2(1.0))) || (_7308.z > 1.0))
                                {
                                    _12730 = 1.0;
                                    break;
                                }
                                float _7387 = _7308.z - (_775.Csm.depthBias / _775.Csm.cascades[_6794].depthRange);
                                vec2 _7400 = vec2((_7308.x * 0.5) + 0.5, 0.5 - (_7308.y * 0.5)) * _775.Csm.shadowMapSize;
                                int _7403 = int(_775.Csm.shadowMapSize) - 1;
                                vec2 _7406 = _7400 - vec2(0.5);
                                float _12721;
                                if (_775.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7414 = floor(_7400);
                                    vec2 _7316 = _7406 - _7414;
                                    float _7317[3] = float[]((0.5 * (0.5 - _7316.x)) * (0.5 - _7316.x), 0.75 - (_7316.x * _7316.x), (0.5 * (0.5 + _7316.x)) * (0.5 + _7316.x));
                                    float _7318[3] = float[]((0.5 * (0.5 - _7316.y)) * (0.5 - _7316.y), 0.75 - (_7316.y * _7316.y), (0.5 * (0.5 + _7316.y)) * (0.5 + _7316.y));
                                    ivec2 _7484 = clamp(ivec2(_7414) + ivec2(-1), ivec2(0), ivec2(_7403));
                                    float _12726;
                                    do
                                    {
                                        if (_6794 == 0u)
                                        {
                                            _12726 = texelFetch(CsmMap0, ivec3(_7484, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 1u)
                                        {
                                            _12726 = texelFetch(CsmMap1, ivec3(_7484, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 2u)
                                        {
                                            _12726 = texelFetch(CsmMap2, ivec3(_7484, 0).xy, 0).x;
                                            break;
                                        }
                                        _12726 = texelFetch(CsmMap3, ivec3(_7484, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18009 = clamp(ivec2(_7414) + ivec2(0, -1), ivec2(0), ivec2(_7403));
                                    float _18070;
                                    do
                                    {
                                        if (_6794 == 0u)
                                        {
                                            _18070 = texelFetch(CsmMap0, ivec3(_18009, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 1u)
                                        {
                                            _18070 = texelFetch(CsmMap1, ivec3(_18009, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 2u)
                                        {
                                            _18070 = texelFetch(CsmMap2, ivec3(_18009, 0).xy, 0).x;
                                            break;
                                        }
                                        _18070 = texelFetch(CsmMap3, ivec3(_18009, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18089 = clamp(ivec2(_7414) + ivec2(1, -1), ivec2(0), ivec2(_7403));
                                    float _18150;
                                    do
                                    {
                                        if (_6794 == 0u)
                                        {
                                            _18150 = texelFetch(CsmMap0, ivec3(_18089, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 1u)
                                        {
                                            _18150 = texelFetch(CsmMap1, ivec3(_18089, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 2u)
                                        {
                                            _18150 = texelFetch(CsmMap2, ivec3(_18089, 0).xy, 0).x;
                                            break;
                                        }
                                        _18150 = texelFetch(CsmMap3, ivec3(_18089, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18173 = clamp(ivec2(_7414) + ivec2(-1, 0), ivec2(0), ivec2(_7403));
                                    float _18234;
                                    do
                                    {
                                        if (_6794 == 0u)
                                        {
                                            _18234 = texelFetch(CsmMap0, ivec3(_18173, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 1u)
                                        {
                                            _18234 = texelFetch(CsmMap1, ivec3(_18173, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 2u)
                                        {
                                            _18234 = texelFetch(CsmMap2, ivec3(_18173, 0).xy, 0).x;
                                            break;
                                        }
                                        _18234 = texelFetch(CsmMap3, ivec3(_18173, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18251 = clamp(ivec2(_7414), ivec2(0), ivec2(_7403));
                                    float _18312;
                                    do
                                    {
                                        if (_6794 == 0u)
                                        {
                                            _18312 = texelFetch(CsmMap0, ivec3(_18251, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 1u)
                                        {
                                            _18312 = texelFetch(CsmMap1, ivec3(_18251, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 2u)
                                        {
                                            _18312 = texelFetch(CsmMap2, ivec3(_18251, 0).xy, 0).x;
                                            break;
                                        }
                                        _18312 = texelFetch(CsmMap3, ivec3(_18251, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18329 = clamp(ivec2(_7414) + ivec2(1, 0), ivec2(0), ivec2(_7403));
                                    float _18390;
                                    do
                                    {
                                        if (_6794 == 0u)
                                        {
                                            _18390 = texelFetch(CsmMap0, ivec3(_18329, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 1u)
                                        {
                                            _18390 = texelFetch(CsmMap1, ivec3(_18329, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 2u)
                                        {
                                            _18390 = texelFetch(CsmMap2, ivec3(_18329, 0).xy, 0).x;
                                            break;
                                        }
                                        _18390 = texelFetch(CsmMap3, ivec3(_18329, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18416 = clamp(ivec2(_7414) + ivec2(-1, 1), ivec2(0), ivec2(_7403));
                                    float _18477;
                                    do
                                    {
                                        if (_6794 == 0u)
                                        {
                                            _18477 = texelFetch(CsmMap0, ivec3(_18416, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 1u)
                                        {
                                            _18477 = texelFetch(CsmMap1, ivec3(_18416, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 2u)
                                        {
                                            _18477 = texelFetch(CsmMap2, ivec3(_18416, 0).xy, 0).x;
                                            break;
                                        }
                                        _18477 = texelFetch(CsmMap3, ivec3(_18416, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18494 = clamp(ivec2(_7414) + ivec2(0, 1), ivec2(0), ivec2(_7403));
                                    float _18555;
                                    do
                                    {
                                        if (_6794 == 0u)
                                        {
                                            _18555 = texelFetch(CsmMap0, ivec3(_18494, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 1u)
                                        {
                                            _18555 = texelFetch(CsmMap1, ivec3(_18494, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 2u)
                                        {
                                            _18555 = texelFetch(CsmMap2, ivec3(_18494, 0).xy, 0).x;
                                            break;
                                        }
                                        _18555 = texelFetch(CsmMap3, ivec3(_18494, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18572 = clamp(ivec2(_7414) + ivec2(1), ivec2(0), ivec2(_7403));
                                    float _18633;
                                    do
                                    {
                                        if (_6794 == 0u)
                                        {
                                            _18633 = texelFetch(CsmMap0, ivec3(_18572, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 1u)
                                        {
                                            _18633 = texelFetch(CsmMap1, ivec3(_18572, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6794 == 2u)
                                        {
                                            _18633 = texelFetch(CsmMap2, ivec3(_18572, 0).xy, 0).x;
                                            break;
                                        }
                                        _18633 = texelFetch(CsmMap3, ivec3(_18572, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18637 = (((((((((_7317[0] * _7318[0]) * float(_7387 <= _12726)) + ((_7317[1] * _7318[0]) * float(_7387 <= _18070))) + ((_7317[2] * _7318[0]) * float(_7387 <= _18150))) + ((_7317[0] * _7318[1]) * float(_7387 <= _18234))) + ((_7317[1] * _7318[1]) * float(_7387 <= _18312))) + ((_7317[2] * _7318[1]) * float(_7387 <= _18390))) + ((_7317[0] * _7318[2]) * float(_7387 <= _18477))) + ((_7317[1] * _7318[2]) * float(_7387 <= _18555))) + ((_7317[2] * _7318[2]) * float(_7387 <= _18633));
                                    _12721 = _18637;
                                }
                                else
                                {
                                    float _12723;
                                    if (_775.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7515 = floor(_7406);
                                        vec2 _7325 = _7406 - _7515;
                                        ivec2 _7537 = clamp(ivec2(_7515), ivec2(0), ivec2(_7403));
                                        float _12715;
                                        do
                                        {
                                            if (_6794 == 0u)
                                            {
                                                _12715 = texelFetch(CsmMap0, ivec3(_7537, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 1u)
                                            {
                                                _12715 = texelFetch(CsmMap1, ivec3(_7537, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 2u)
                                            {
                                                _12715 = texelFetch(CsmMap2, ivec3(_7537, 0).xy, 0).x;
                                                break;
                                            }
                                            _12715 = texelFetch(CsmMap3, ivec3(_7537, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18653 = clamp(ivec2(_7515) + ivec2(1, 0), ivec2(0), ivec2(_7403));
                                        float _18724;
                                        do
                                        {
                                            if (_6794 == 0u)
                                            {
                                                _18724 = texelFetch(CsmMap0, ivec3(_18653, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 1u)
                                            {
                                                _18724 = texelFetch(CsmMap1, ivec3(_18653, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 2u)
                                            {
                                                _18724 = texelFetch(CsmMap2, ivec3(_18653, 0).xy, 0).x;
                                                break;
                                            }
                                            _18724 = texelFetch(CsmMap3, ivec3(_18653, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18745 = clamp(ivec2(_7515) + ivec2(0, 1), ivec2(0), ivec2(_7403));
                                        float _18816;
                                        do
                                        {
                                            if (_6794 == 0u)
                                            {
                                                _18816 = texelFetch(CsmMap0, ivec3(_18745, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 1u)
                                            {
                                                _18816 = texelFetch(CsmMap1, ivec3(_18745, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 2u)
                                            {
                                                _18816 = texelFetch(CsmMap2, ivec3(_18745, 0).xy, 0).x;
                                                break;
                                            }
                                            _18816 = texelFetch(CsmMap3, ivec3(_18745, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18831 = clamp(ivec2(_7515) + ivec2(1), ivec2(0), ivec2(_7403));
                                        float _18902;
                                        do
                                        {
                                            if (_6794 == 0u)
                                            {
                                                _18902 = texelFetch(CsmMap0, ivec3(_18831, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 1u)
                                            {
                                                _18902 = texelFetch(CsmMap1, ivec3(_18831, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 2u)
                                            {
                                                _18902 = texelFetch(CsmMap2, ivec3(_18831, 0).xy, 0).x;
                                                break;
                                            }
                                            _18902 = texelFetch(CsmMap3, ivec3(_18831, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12723 = (((((1.0 - _7325.x) * (1.0 - _7325.y)) * float(_7387 <= _12715)) + ((_7325.x * (1.0 - _7325.y)) * float(_7387 <= _18724))) + (((1.0 - _7325.x) * _7325.y) * float(_7387 <= _18816))) + ((_7325.x * _7325.y) * float(_7387 <= _18902));
                                    }
                                    else
                                    {
                                        ivec2 _7579 = clamp(ivec2(floor(_7400)), ivec2(0), ivec2(_7403));
                                        float _12711;
                                        do
                                        {
                                            if (_6794 == 0u)
                                            {
                                                _12711 = texelFetch(CsmMap0, ivec3(_7579, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 1u)
                                            {
                                                _12711 = texelFetch(CsmMap1, ivec3(_7579, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6794 == 2u)
                                            {
                                                _12711 = texelFetch(CsmMap2, ivec3(_7579, 0).xy, 0).x;
                                                break;
                                            }
                                            _12711 = texelFetch(CsmMap3, ivec3(_7579, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12723 = float(_7387 <= _12711);
                                    }
                                    _12721 = _12723;
                                }
                                _12730 = _12721;
                                break;
                            } while(false);
                            _12731 = mix(_12700, _12730, clamp((i_viewDepth - (_775.Csm.cascades[_12680].splitFar - _6766)) / _6766, 0.0, 1.0));
                        }
                        else
                        {
                            _12731 = _12700;
                        }
                        _12732 = _12731;
                        break;
                    } while(false);
                    _12733 = _12732;
                    break;
                } while(false);
                _12758 = _12679 * _12733;
            }
            else
            {
                _12758 = _12679;
            }
            _12787 = _12758;
        }
        else
        {
            _12787 = vec3(0.0);
        }
        uvec3 _7808 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1674.ClusterGridData.tileSizePx)), uvec2(_1674.ClusterGridData.gridX - 1u, _1674.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1674.ClusterGridData.zNear)) * _1674.ClusterGridData.sliceScale) + _1674.ClusterGridData.sliceBias), 0.0, float(_1674.ClusterGridData.gridZ - 1u))));
        uint _7874 = (_7808.x + (_7808.y * _1674.ClusterGridData.gridX)) + ((_7808.z * _1674.ClusterGridData.gridX) * _1674.ClusterGridData.gridY);
        vec3 _12786;
        _12786 = _12787;
        mat4 _12355[6];
        mat4 _12375[6];
        vec3 _13381;
        for (uint _12785 = 0u; _12785 < LightGrid_1._data[_7874].count; _12786 = _13381, _12785++)
        {
            uint _6355 = LightGrid_1._data[_7874].offset + _12785;
            if (LightIndexList_1._data[_6355] < _1674.ClusterGridData.numPointLights)
            {
                vec3 _7889 = PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].position - i_worldPos;
                float _7891 = length(_7889);
                vec3 _7896 = _7889 / vec3(max(_7891, 9.9999997473787516355514526367188e-05));
                float _7918 = _7891 / PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].radius;
                float _7921 = _7918 * _7918;
                float _7926 = clamp(1.0 - (_7921 * _7921), 0.0, 1.0);
                vec3 _13323;
                do
                {
                    float _7961 = clamp(dot(_12676, _7896), 0.0, 1.0);
                    if (_7961 <= 0.0)
                    {
                        _13323 = vec3(0.0);
                        break;
                    }
                    vec3 _7970 = normalize(_4929 + _7896);
                    float _7976 = max(dot(_12676, _4929), 9.9999997473787516355514526367188e-05);
                    float _7981 = clamp(dot(_12676, _7970), 0.0, 1.0);
                    vec3 _7992 = mix(vec3(0.039999999105930328369140625), _12678, vec3(i_material.x));
                    float _8036 = clamp(1.0 - clamp(dot(_4929, _7970), 0.0, 1.0), 0.0, 1.0);
                    float _8039 = _8036 * _8036;
                    vec3 _8050 = _7992 + ((vec3(1.0) - _7992) * ((_8039 * _8039) * _8036));
                    float _8058 = max(_4958, 0.04500000178813934326171875);
                    float _8061 = _8058 * _8058;
                    float _8064 = _8061 * _8061;
                    float _8072 = max(((_7981 * _7981) * (_8064 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8086 = max(_4958, 0.04500000178813934326171875);
                    float _8093 = ((_8086 * _8086) * _8086) * _8086;
                    _13323 = ((((((vec3(1.0) - _8050) * (1.0 - i_material.x)) * _12678) * vec3(0.3183098733425140380859375)) + (_8050 * ((_8064 / ((3.1415927410125732421875 * _8072) * _8072)) * (0.5 / max((_7961 * sqrt(((_7976 * _7976) * (1.0 - _8093)) + _8093)) + (_7976 * sqrt(((_7961 * _7961) * (1.0 - _8093)) + _8093)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].intensity) * ((_7926 * _7926) / max(_7891 * _7891, 9.9999997473787516355514526367188e-05)))) * _7961;
                    break;
                } while(false);
                vec3 _13345;
                if (any(greaterThan(_13323, vec3(0.0))))
                {
                    float _13336;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].flags & 8u) == 0u)
                        {
                            _13336 = 1.0;
                            break;
                        }
                        float _13335;
                        do
                        {
                            if (_4821 < 0.5)
                            {
                                _13335 = 1.0;
                                break;
                            }
                            vec4 _12373 = _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].posType;
                            vec4 _12374 = _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].params;
                            _12375[0] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].vp[0u]);
                            _12375[1] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].vp[1u]);
                            _12375[2] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].vp[2u]);
                            _12375[3] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].vp[3u]);
                            _12375[4] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].vp[4u]);
                            _12375[5] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].vp[5u]);
                            float _8204 = length(i_worldPos - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].posType.xyz);
                            float _8214 = dot(_12676, i_worldPos - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].posType.xyz) / max(_8204, 9.9999997473787516355514526367188e-05);
                            vec3 _8232 = i_worldPos + (_12676 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8204) / _12374.z) * sqrt(clamp(1.0 - (_8214 * _8214), 0.0, 1.0)))));
                            vec3 _8237 = _8232 - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex].posType.xyz;
                            vec3 _8148 = _8237;
                            uint _13324;
                            if (_12373.w < 0.5)
                            {
                                vec3 _8150 = abs(_8237);
                                uint _13325;
                                if ((_8150.x >= _8150.y) && (_8150.x >= _8150.z))
                                {
                                    _13325 = (_8148.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13326;
                                    if (_8150.y >= _8150.z)
                                    {
                                        _13326 = (_8148.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13326 = (_8148.z > 0.0) ? 4u : 5u;
                                    }
                                    _13325 = _13326;
                                }
                                _13324 = _13325;
                            }
                            else
                            {
                                _13324 = 0u;
                            }
                            if (_13324 >= uint(_12374.y))
                            {
                                _13335 = 1.0;
                                break;
                            }
                            vec4 _8151 = vec4(_8232, 1.0) * _12375[_13324];
                            if (_8151.w <= _12374.x)
                            {
                                _13335 = 1.0;
                                break;
                            }
                            float _8306 = _8151.x / _8151.w;
                            float _8311 = _8151.y / _8151.w;
                            if ((_12373.w >= 0.5) && ((abs(_8306) > 1.0) || (abs(_8311) > 1.0)))
                            {
                                _13335 = 1.0;
                                break;
                            }
                            int _8331 = int(_12374.z);
                            int _8343 = clamp(int(roundEven((((clamp(_8306, -1.0, 1.0) * 0.5) + 0.5) * float(_8331)) - 0.5)), 0, _8331 - 1);
                            int _8355 = clamp(int(roundEven(((0.5 - (clamp(_8311, -1.0, 1.0) * 0.5)) * float(_8331)) - 0.5)), 0, _8331 - 1);
                            int _8359 = int(_13324) * _8331;
                            int _8363 = (_8359 + _8331) - 1;
                            float _8368 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8151.w);
                            int _8390 = clamp(_8343 + (-1), 0, _8331 - 1);
                            int _8402 = clamp(clamp(_8355 + (-1), 0, _8331 - 1) + _8359, _8359, _8363);
                            float _13331;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 0u)
                                {
                                    _13331 = texelFetch(PointShadowMap0, ivec3(_8390, _8402, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 1u)
                                {
                                    _13331 = texelFetch(PointShadowMap1, ivec3(_8390, _8402, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 2u)
                                {
                                    _13331 = texelFetch(PointShadowMap2, ivec3(_8390, _8402, 0).xy, 0).x;
                                    break;
                                }
                                _13331 = texelFetch(PointShadowMap3, ivec3(_8390, _8402, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17349 = clamp(_8343, 0, _8331 - 1);
                            int _17354 = clamp(clamp(_8355 + (-1), 0, _8331 - 1) + _8359, _8359, _8363);
                            float _17411;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 0u)
                                {
                                    _17411 = texelFetch(PointShadowMap0, ivec3(_17349, _17354, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 1u)
                                {
                                    _17411 = texelFetch(PointShadowMap1, ivec3(_17349, _17354, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 2u)
                                {
                                    _17411 = texelFetch(PointShadowMap2, ivec3(_17349, _17354, 0).xy, 0).x;
                                    break;
                                }
                                _17411 = texelFetch(PointShadowMap3, ivec3(_17349, _17354, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17430 = clamp(_8343 + 1, 0, _8331 - 1);
                            int _17435 = clamp(clamp(_8355 + (-1), 0, _8331 - 1) + _8359, _8359, _8363);
                            float _17492;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 0u)
                                {
                                    _17492 = texelFetch(PointShadowMap0, ivec3(_17430, _17435, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 1u)
                                {
                                    _17492 = texelFetch(PointShadowMap1, ivec3(_17430, _17435, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 2u)
                                {
                                    _17492 = texelFetch(PointShadowMap2, ivec3(_17430, _17435, 0).xy, 0).x;
                                    break;
                                }
                                _17492 = texelFetch(PointShadowMap3, ivec3(_17430, _17435, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17517 = clamp(_8343 + (-1), 0, _8331 - 1);
                            int _17522 = clamp(clamp(_8355, 0, _8331 - 1) + _8359, _8359, _8363);
                            float _17579;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 0u)
                                {
                                    _17579 = texelFetch(PointShadowMap0, ivec3(_17517, _17522, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 1u)
                                {
                                    _17579 = texelFetch(PointShadowMap1, ivec3(_17517, _17522, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 2u)
                                {
                                    _17579 = texelFetch(PointShadowMap2, ivec3(_17517, _17522, 0).xy, 0).x;
                                    break;
                                }
                                _17579 = texelFetch(PointShadowMap3, ivec3(_17517, _17522, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17596 = clamp(_8343, 0, _8331 - 1);
                            int _17601 = clamp(clamp(_8355, 0, _8331 - 1) + _8359, _8359, _8363);
                            float _17658;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 0u)
                                {
                                    _17658 = texelFetch(PointShadowMap0, ivec3(_17596, _17601, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 1u)
                                {
                                    _17658 = texelFetch(PointShadowMap1, ivec3(_17596, _17601, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 2u)
                                {
                                    _17658 = texelFetch(PointShadowMap2, ivec3(_17596, _17601, 0).xy, 0).x;
                                    break;
                                }
                                _17658 = texelFetch(PointShadowMap3, ivec3(_17596, _17601, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17675 = clamp(_8343 + 1, 0, _8331 - 1);
                            int _17680 = clamp(clamp(_8355, 0, _8331 - 1) + _8359, _8359, _8363);
                            float _17737;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 0u)
                                {
                                    _17737 = texelFetch(PointShadowMap0, ivec3(_17675, _17680, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 1u)
                                {
                                    _17737 = texelFetch(PointShadowMap1, ivec3(_17675, _17680, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 2u)
                                {
                                    _17737 = texelFetch(PointShadowMap2, ivec3(_17675, _17680, 0).xy, 0).x;
                                    break;
                                }
                                _17737 = texelFetch(PointShadowMap3, ivec3(_17675, _17680, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17765 = clamp(_8343 + (-1), 0, _8331 - 1);
                            int _17770 = clamp(clamp(_8355 + 1, 0, _8331 - 1) + _8359, _8359, _8363);
                            float _17827;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 0u)
                                {
                                    _17827 = texelFetch(PointShadowMap0, ivec3(_17765, _17770, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 1u)
                                {
                                    _17827 = texelFetch(PointShadowMap1, ivec3(_17765, _17770, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 2u)
                                {
                                    _17827 = texelFetch(PointShadowMap2, ivec3(_17765, _17770, 0).xy, 0).x;
                                    break;
                                }
                                _17827 = texelFetch(PointShadowMap3, ivec3(_17765, _17770, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17844 = clamp(_8343, 0, _8331 - 1);
                            int _17849 = clamp(clamp(_8355 + 1, 0, _8331 - 1) + _8359, _8359, _8363);
                            float _17906;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 0u)
                                {
                                    _17906 = texelFetch(PointShadowMap0, ivec3(_17844, _17849, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 1u)
                                {
                                    _17906 = texelFetch(PointShadowMap1, ivec3(_17844, _17849, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 2u)
                                {
                                    _17906 = texelFetch(PointShadowMap2, ivec3(_17844, _17849, 0).xy, 0).x;
                                    break;
                                }
                                _17906 = texelFetch(PointShadowMap3, ivec3(_17844, _17849, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17923 = clamp(_8343 + 1, 0, _8331 - 1);
                            int _17928 = clamp(clamp(_8355 + 1, 0, _8331 - 1) + _8359, _8359, _8363);
                            float _17985;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 0u)
                                {
                                    _17985 = texelFetch(PointShadowMap0, ivec3(_17923, _17928, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 1u)
                                {
                                    _17985 = texelFetch(PointShadowMap1, ivec3(_17923, _17928, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6355]].shadowIndex == 2u)
                                {
                                    _17985 = texelFetch(PointShadowMap2, ivec3(_17923, _17928, 0).xy, 0).x;
                                    break;
                                }
                                _17985 = texelFetch(PointShadowMap3, ivec3(_17923, _17928, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13335 = ((((((((float(_13331 >= (_8151.w - _8368)) + ((_17411 >= (_8151.w - _8368)) ? 2.0 : 0.0)) + float(_17492 >= (_8151.w - _8368))) + ((_17579 >= (_8151.w - _8368)) ? 2.0 : 0.0)) + ((_17658 >= (_8151.w - _8368)) ? 4.0 : 0.0)) + ((_17737 >= (_8151.w - _8368)) ? 2.0 : 0.0)) + float(_17827 >= (_8151.w - _8368))) + ((_17906 >= (_8151.w - _8368)) ? 2.0 : 0.0)) + float(_17985 >= (_8151.w - _8368))) * 0.0625;
                            break;
                        } while(false);
                        _13336 = _13335;
                        break;
                    } while(false);
                    _13345 = _13323 * _13336;
                }
                else
                {
                    _13345 = _13323;
                }
                _13381 = _12786 + _13345;
            }
            else
            {
                uint _6408 = LightIndexList_1._data[_6355] - _1674.ClusterGridData.numPointLights;
                vec3 _8521 = SpotLightsBuffer_1._data[_6408].position - i_worldPos;
                float _8523 = length(_8521);
                vec3 _8528 = _8521 / vec3(max(_8523, 9.9999997473787516355514526367188e-05));
                float _8562 = _8523 / SpotLightsBuffer_1._data[_6408].radius;
                float _8565 = _8562 * _8562;
                float _8570 = clamp(1.0 - (_8565 * _8565), 0.0, 1.0);
                float _8587 = clamp((dot(-_8528, SpotLightsBuffer_1._data[_6408].direction) * SpotLightsBuffer_1._data[_6408].spotScale) + SpotLightsBuffer_1._data[_6408].spotOffset, 0.0, 1.0);
                vec3 _13290;
                do
                {
                    float _8617 = clamp(dot(_12676, _8528), 0.0, 1.0);
                    if (_8617 <= 0.0)
                    {
                        _13290 = vec3(0.0);
                        break;
                    }
                    vec3 _8626 = normalize(_4929 + _8528);
                    float _8632 = max(dot(_12676, _4929), 9.9999997473787516355514526367188e-05);
                    float _8637 = clamp(dot(_12676, _8626), 0.0, 1.0);
                    vec3 _8648 = mix(vec3(0.039999999105930328369140625), _12678, vec3(i_material.x));
                    float _8692 = clamp(1.0 - clamp(dot(_4929, _8626), 0.0, 1.0), 0.0, 1.0);
                    float _8695 = _8692 * _8692;
                    vec3 _8706 = _8648 + ((vec3(1.0) - _8648) * ((_8695 * _8695) * _8692));
                    float _8714 = max(_4958, 0.04500000178813934326171875);
                    float _8717 = _8714 * _8714;
                    float _8720 = _8717 * _8717;
                    float _8728 = max(((_8637 * _8637) * (_8720 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8742 = max(_4958, 0.04500000178813934326171875);
                    float _8749 = ((_8742 * _8742) * _8742) * _8742;
                    _13290 = ((((((vec3(1.0) - _8706) * (1.0 - i_material.x)) * _12678) * vec3(0.3183098733425140380859375)) + (_8706 * ((_8720 / ((3.1415927410125732421875 * _8728) * _8728)) * (0.5 / max((_8617 * sqrt(((_8632 * _8632) * (1.0 - _8749)) + _8749)) + (_8632 * sqrt(((_8617 * _8617) * (1.0 - _8749)) + _8749)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6408].color * SpotLightsBuffer_1._data[_6408].intensity) * (((_8570 * _8570) / max(_8523 * _8523, 9.9999997473787516355514526367188e-05)) * (_8587 * _8587)))) * _8617;
                    break;
                } while(false);
                vec3 _13312;
                if (any(greaterThan(_13290, vec3(0.0))))
                {
                    uint _6443 = LightIndexList_1._data[_6355] - _1674.ClusterGridData.numPointLights;
                    float _13303;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6355] - _1674.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13303 = 1.0;
                            break;
                        }
                        float _13302;
                        do
                        {
                            if (_4821 < 0.5)
                            {
                                _13302 = 1.0;
                                break;
                            }
                            vec4 _12353 = _1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].posType;
                            vec4 _12354 = _1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].params;
                            _12355[0] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].vp[0u]);
                            _12355[1] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].vp[1u]);
                            _12355[2] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].vp[2u]);
                            _12355[3] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].vp[3u]);
                            _12355[4] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].vp[4u]);
                            _12355[5] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].vp[5u]);
                            float _8860 = length(i_worldPos - _1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].posType.xyz);
                            float _8870 = dot(_12676, i_worldPos - _1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].posType.xyz) / max(_8860, 9.9999997473787516355514526367188e-05);
                            vec3 _8888 = i_worldPos + (_12676 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8860) / _12354.z) * sqrt(clamp(1.0 - (_8870 * _8870), 0.0, 1.0)))));
                            vec3 _8893 = _8888 - _1292.PointShadows[SpotLightsBuffer_1._data[_6443].shadowIndex].posType.xyz;
                            vec3 _8804 = _8893;
                            uint _13291;
                            if (_12353.w < 0.5)
                            {
                                vec3 _8806 = abs(_8893);
                                uint _13292;
                                if ((_8806.x >= _8806.y) && (_8806.x >= _8806.z))
                                {
                                    _13292 = (_8804.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13293;
                                    if (_8806.y >= _8806.z)
                                    {
                                        _13293 = (_8804.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13293 = (_8804.z > 0.0) ? 4u : 5u;
                                    }
                                    _13292 = _13293;
                                }
                                _13291 = _13292;
                            }
                            else
                            {
                                _13291 = 0u;
                            }
                            if (_13291 >= uint(_12354.y))
                            {
                                _13302 = 1.0;
                                break;
                            }
                            vec4 _8807 = vec4(_8888, 1.0) * _12355[_13291];
                            if (_8807.w <= _12354.x)
                            {
                                _13302 = 1.0;
                                break;
                            }
                            float _8962 = _8807.x / _8807.w;
                            float _8967 = _8807.y / _8807.w;
                            if ((_12353.w >= 0.5) && ((abs(_8962) > 1.0) || (abs(_8967) > 1.0)))
                            {
                                _13302 = 1.0;
                                break;
                            }
                            int _8987 = int(_12354.z);
                            int _8999 = clamp(int(roundEven((((clamp(_8962, -1.0, 1.0) * 0.5) + 0.5) * float(_8987)) - 0.5)), 0, _8987 - 1);
                            int _9011 = clamp(int(roundEven(((0.5 - (clamp(_8967, -1.0, 1.0) * 0.5)) * float(_8987)) - 0.5)), 0, _8987 - 1);
                            int _9015 = int(_13291) * _8987;
                            int _9019 = (_9015 + _8987) - 1;
                            float _9024 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8807.w);
                            int _9046 = clamp(_8999 + (-1), 0, _8987 - 1);
                            int _9058 = clamp(clamp(_9011 + (-1), 0, _8987 - 1) + _9015, _9015, _9019);
                            float _13298;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 0u)
                                {
                                    _13298 = texelFetch(PointShadowMap0, ivec3(_9046, _9058, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 1u)
                                {
                                    _13298 = texelFetch(PointShadowMap1, ivec3(_9046, _9058, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 2u)
                                {
                                    _13298 = texelFetch(PointShadowMap2, ivec3(_9046, _9058, 0).xy, 0).x;
                                    break;
                                }
                                _13298 = texelFetch(PointShadowMap3, ivec3(_9046, _9058, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16691 = clamp(_8999, 0, _8987 - 1);
                            int _16696 = clamp(clamp(_9011 + (-1), 0, _8987 - 1) + _9015, _9015, _9019);
                            float _16753;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 0u)
                                {
                                    _16753 = texelFetch(PointShadowMap0, ivec3(_16691, _16696, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 1u)
                                {
                                    _16753 = texelFetch(PointShadowMap1, ivec3(_16691, _16696, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 2u)
                                {
                                    _16753 = texelFetch(PointShadowMap2, ivec3(_16691, _16696, 0).xy, 0).x;
                                    break;
                                }
                                _16753 = texelFetch(PointShadowMap3, ivec3(_16691, _16696, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16772 = clamp(_8999 + 1, 0, _8987 - 1);
                            int _16777 = clamp(clamp(_9011 + (-1), 0, _8987 - 1) + _9015, _9015, _9019);
                            float _16834;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 0u)
                                {
                                    _16834 = texelFetch(PointShadowMap0, ivec3(_16772, _16777, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 1u)
                                {
                                    _16834 = texelFetch(PointShadowMap1, ivec3(_16772, _16777, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 2u)
                                {
                                    _16834 = texelFetch(PointShadowMap2, ivec3(_16772, _16777, 0).xy, 0).x;
                                    break;
                                }
                                _16834 = texelFetch(PointShadowMap3, ivec3(_16772, _16777, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16859 = clamp(_8999 + (-1), 0, _8987 - 1);
                            int _16864 = clamp(clamp(_9011, 0, _8987 - 1) + _9015, _9015, _9019);
                            float _16921;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 0u)
                                {
                                    _16921 = texelFetch(PointShadowMap0, ivec3(_16859, _16864, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 1u)
                                {
                                    _16921 = texelFetch(PointShadowMap1, ivec3(_16859, _16864, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 2u)
                                {
                                    _16921 = texelFetch(PointShadowMap2, ivec3(_16859, _16864, 0).xy, 0).x;
                                    break;
                                }
                                _16921 = texelFetch(PointShadowMap3, ivec3(_16859, _16864, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16938 = clamp(_8999, 0, _8987 - 1);
                            int _16943 = clamp(clamp(_9011, 0, _8987 - 1) + _9015, _9015, _9019);
                            float _17000;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 0u)
                                {
                                    _17000 = texelFetch(PointShadowMap0, ivec3(_16938, _16943, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 1u)
                                {
                                    _17000 = texelFetch(PointShadowMap1, ivec3(_16938, _16943, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 2u)
                                {
                                    _17000 = texelFetch(PointShadowMap2, ivec3(_16938, _16943, 0).xy, 0).x;
                                    break;
                                }
                                _17000 = texelFetch(PointShadowMap3, ivec3(_16938, _16943, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17017 = clamp(_8999 + 1, 0, _8987 - 1);
                            int _17022 = clamp(clamp(_9011, 0, _8987 - 1) + _9015, _9015, _9019);
                            float _17079;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 0u)
                                {
                                    _17079 = texelFetch(PointShadowMap0, ivec3(_17017, _17022, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 1u)
                                {
                                    _17079 = texelFetch(PointShadowMap1, ivec3(_17017, _17022, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 2u)
                                {
                                    _17079 = texelFetch(PointShadowMap2, ivec3(_17017, _17022, 0).xy, 0).x;
                                    break;
                                }
                                _17079 = texelFetch(PointShadowMap3, ivec3(_17017, _17022, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17107 = clamp(_8999 + (-1), 0, _8987 - 1);
                            int _17112 = clamp(clamp(_9011 + 1, 0, _8987 - 1) + _9015, _9015, _9019);
                            float _17169;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 0u)
                                {
                                    _17169 = texelFetch(PointShadowMap0, ivec3(_17107, _17112, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 1u)
                                {
                                    _17169 = texelFetch(PointShadowMap1, ivec3(_17107, _17112, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 2u)
                                {
                                    _17169 = texelFetch(PointShadowMap2, ivec3(_17107, _17112, 0).xy, 0).x;
                                    break;
                                }
                                _17169 = texelFetch(PointShadowMap3, ivec3(_17107, _17112, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17186 = clamp(_8999, 0, _8987 - 1);
                            int _17191 = clamp(clamp(_9011 + 1, 0, _8987 - 1) + _9015, _9015, _9019);
                            float _17248;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 0u)
                                {
                                    _17248 = texelFetch(PointShadowMap0, ivec3(_17186, _17191, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 1u)
                                {
                                    _17248 = texelFetch(PointShadowMap1, ivec3(_17186, _17191, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 2u)
                                {
                                    _17248 = texelFetch(PointShadowMap2, ivec3(_17186, _17191, 0).xy, 0).x;
                                    break;
                                }
                                _17248 = texelFetch(PointShadowMap3, ivec3(_17186, _17191, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17265 = clamp(_8999 + 1, 0, _8987 - 1);
                            int _17270 = clamp(clamp(_9011 + 1, 0, _8987 - 1) + _9015, _9015, _9019);
                            float _17327;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 0u)
                                {
                                    _17327 = texelFetch(PointShadowMap0, ivec3(_17265, _17270, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 1u)
                                {
                                    _17327 = texelFetch(PointShadowMap1, ivec3(_17265, _17270, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6443].shadowIndex == 2u)
                                {
                                    _17327 = texelFetch(PointShadowMap2, ivec3(_17265, _17270, 0).xy, 0).x;
                                    break;
                                }
                                _17327 = texelFetch(PointShadowMap3, ivec3(_17265, _17270, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13302 = ((((((((float(_13298 >= (_8807.w - _9024)) + ((_16753 >= (_8807.w - _9024)) ? 2.0 : 0.0)) + float(_16834 >= (_8807.w - _9024))) + ((_16921 >= (_8807.w - _9024)) ? 2.0 : 0.0)) + ((_17000 >= (_8807.w - _9024)) ? 4.0 : 0.0)) + ((_17079 >= (_8807.w - _9024)) ? 2.0 : 0.0)) + float(_17169 >= (_8807.w - _9024))) + ((_17248 >= (_8807.w - _9024)) ? 2.0 : 0.0)) + float(_17327 >= (_8807.w - _9024))) * 0.0625;
                            break;
                        } while(false);
                        _13303 = _13302;
                        break;
                    } while(false);
                    _13312 = _13290 * _13303;
                }
                else
                {
                    _13312 = _13290;
                }
                _13381 = _12786 + _13312;
            }
        }
        vec3 _5111 = (((((max(vec3(1.0) - _5015, vec3(0.0)) * (1.0 - i_material.x)) * _12678) * mix(max(_6127, vec3(0.0)) * _1891.Ibl.intensity, _5057.xyz, vec3(_4524.w))) * _5923) + ((_5015 * mix(max(_6214, vec3(0.0)) * _1891.Ibl.intensity, _5057.xyz, vec3(_4524.w))) * clamp((pow(_4969 + _5923, exp2(((-16.0) * _4958) - 1.0)) - 1.0) + _5923, 0.0, 1.0))) + _12786;
        vec3 _13137;
        if (_4756 == 0)
        {
            vec3 _13138;
            if (_4824 > 0u)
            {
                vec4 _12497 = SssProfiles_1._data[_4824].p0;
                vec4 _12498 = SssProfiles_1._data[_4824].p1;
                vec4 _12499 = SssProfiles_1._data[_4824].p2;
                vec4 _12500 = SssProfiles_1._data[_4824].p3;
                vec3 _13139;
                if ((_12497.x > 1.5) && (_12500.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5144 = -_1621.SunLight.direction;
                    bvec3 _5145 = bvec3(_1611.Globals.hasSun != 0u);
                    vec3 _5154 = _1621.SunLight.color * _1621.SunLight.intensity;
                    bvec3 _5155 = bvec3(_1611.Globals.hasSun != 0u);
                    vec3 _13136;
                    do
                    {
                        float _9178 = clamp(_12500.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9178 <= 0.001000000047497451305389404296875)
                        {
                            _13136 = _5111;
                            break;
                        }
                        float _9192 = clamp(_12499.w, 0.0, 1.0);
                        float _9211 = clamp(min(clamp((dot(_12676, vec3(_5145.x ? _5144.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5145.y ? _5144.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5145.z ? _5144.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9192) / (1.0 + _9192), 0.0, 1.0), clamp(dot(_5111, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12678 * vec3(_5155.x ? _5154.x : vec3(1.0).x, _5155.y ? _5154.y : vec3(1.0).y, _5155.z ? _5154.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9192 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9219 = mix(SssProfiles_1._data[_4824].p2.xyz, SssProfiles_1._data[_4824].p3.xyz, vec3(_9211 * 2.0));
                        vec3 _9226 = mix(SssProfiles_1._data[_4824].p3.xyz, SssProfiles_1._data[_4824].p4.xyz, vec3((_9211 - 0.5) * 2.0));
                        bvec3 _9227 = bvec3(_9211 < 0.5);
                        vec3 _9228 = vec3(_9227.x ? _9219.x : _9226.x, _9227.y ? _9219.y : _9226.y, _9227.z ? _9219.z : _9226.z);
                        _13136 = mix(_5111, _5111 * (_9228 / vec3(max(dot(_9228, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9178));
                        break;
                    } while(false);
                    _13139 = _13136;
                }
                else
                {
                    vec3 _13140;
                    if (_12497.x > 0.5)
                    {
                        vec3 _5185 = max(SssProfiles_1._data[_4824].p1.xyz, vec3(0.0));
                        float _5188 = max(_12497.z, 0.0);
                        float _5191 = max(_12497.w, 0.00999999977648258209228515625);
                        float _5194 = clamp(_12498.w, 0.0, 1.0);
                        float _5197 = max(_12499.w, 0.5);
                        float _5202 = clamp(_12497.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5205 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13141;
                        if (_5205 > 0.001000000047497451305389404296875)
                        {
                            vec3 _13003;
                            if (_1611.Globals.hasSun != 0u)
                            {
                                float _12926;
                                do
                                {
                                    if (i_sunFromRt > 1.5)
                                    {
                                        _12926 = 1.0;
                                        break;
                                    }
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12926 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12925;
                                    do
                                    {
                                        uint _12873;
                                        _12873 = 0u;
                                        uint _9312;
                                        for (; (_12873 < _775.Csm.cascadeCount) && (i_viewDepth > _775.Csm.cascades[_12873].splitFar); _12873 = _9312)
                                        {
                                            _9312 = _12873 + uint(1);
                                        }
                                        if (_12873 >= _775.Csm.cascadeCount)
                                        {
                                            _12925 = 1.0;
                                            break;
                                        }
                                        float _12893;
                                        do
                                        {
                                            vec4 _9446 = vec4(i_worldPos + (_12676 * (_775.Csm.normalBias * _775.Csm.cascades[_12873].texelWorldSize)), 1.0) * _775.Csm.cascades[_12873].viewProj;
                                            vec3 _9387 = _9446.xyz;
                                            if (any(greaterThan(abs(_9446.xy), vec2(1.0))) || (_9387.z > 1.0))
                                            {
                                                _12893 = 1.0;
                                                break;
                                            }
                                            float _9466 = _9387.z - (_775.Csm.depthBias / _775.Csm.cascades[_12873].depthRange);
                                            vec2 _9479 = vec2((_9387.x * 0.5) + 0.5, 0.5 - (_9387.y * 0.5)) * _775.Csm.shadowMapSize;
                                            int _9482 = int(_775.Csm.shadowMapSize) - 1;
                                            vec2 _9485 = _9479 - vec2(0.5);
                                            float _12884;
                                            if (_775.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9493 = floor(_9479);
                                                vec2 _9395 = _9485 - _9493;
                                                float _9396[3] = float[]((0.5 * (0.5 - _9395.x)) * (0.5 - _9395.x), 0.75 - (_9395.x * _9395.x), (0.5 * (0.5 + _9395.x)) * (0.5 + _9395.x));
                                                float _9397[3] = float[]((0.5 * (0.5 - _9395.y)) * (0.5 - _9395.y), 0.75 - (_9395.y * _9395.y), (0.5 * (0.5 + _9395.y)) * (0.5 + _9395.y));
                                                ivec2 _9563 = clamp(ivec2(_9493) + ivec2(-1), ivec2(0), ivec2(_9482));
                                                float _12889;
                                                do
                                                {
                                                    if (_12873 == 0u)
                                                    {
                                                        _12889 = texelFetch(CsmMap0, ivec3(_9563, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 1u)
                                                    {
                                                        _12889 = texelFetch(CsmMap1, ivec3(_9563, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 2u)
                                                    {
                                                        _12889 = texelFetch(CsmMap2, ivec3(_9563, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12889 = texelFetch(CsmMap3, ivec3(_9563, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15778 = clamp(ivec2(_9493) + ivec2(0, -1), ivec2(0), ivec2(_9482));
                                                float _15839;
                                                do
                                                {
                                                    if (_12873 == 0u)
                                                    {
                                                        _15839 = texelFetch(CsmMap0, ivec3(_15778, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 1u)
                                                    {
                                                        _15839 = texelFetch(CsmMap1, ivec3(_15778, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 2u)
                                                    {
                                                        _15839 = texelFetch(CsmMap2, ivec3(_15778, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15839 = texelFetch(CsmMap3, ivec3(_15778, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15858 = clamp(ivec2(_9493) + ivec2(1, -1), ivec2(0), ivec2(_9482));
                                                float _15919;
                                                do
                                                {
                                                    if (_12873 == 0u)
                                                    {
                                                        _15919 = texelFetch(CsmMap0, ivec3(_15858, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 1u)
                                                    {
                                                        _15919 = texelFetch(CsmMap1, ivec3(_15858, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 2u)
                                                    {
                                                        _15919 = texelFetch(CsmMap2, ivec3(_15858, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15919 = texelFetch(CsmMap3, ivec3(_15858, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15942 = clamp(ivec2(_9493) + ivec2(-1, 0), ivec2(0), ivec2(_9482));
                                                float _16003;
                                                do
                                                {
                                                    if (_12873 == 0u)
                                                    {
                                                        _16003 = texelFetch(CsmMap0, ivec3(_15942, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 1u)
                                                    {
                                                        _16003 = texelFetch(CsmMap1, ivec3(_15942, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 2u)
                                                    {
                                                        _16003 = texelFetch(CsmMap2, ivec3(_15942, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16003 = texelFetch(CsmMap3, ivec3(_15942, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16020 = clamp(ivec2(_9493), ivec2(0), ivec2(_9482));
                                                float _16081;
                                                do
                                                {
                                                    if (_12873 == 0u)
                                                    {
                                                        _16081 = texelFetch(CsmMap0, ivec3(_16020, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 1u)
                                                    {
                                                        _16081 = texelFetch(CsmMap1, ivec3(_16020, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 2u)
                                                    {
                                                        _16081 = texelFetch(CsmMap2, ivec3(_16020, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16081 = texelFetch(CsmMap3, ivec3(_16020, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16098 = clamp(ivec2(_9493) + ivec2(1, 0), ivec2(0), ivec2(_9482));
                                                float _16159;
                                                do
                                                {
                                                    if (_12873 == 0u)
                                                    {
                                                        _16159 = texelFetch(CsmMap0, ivec3(_16098, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 1u)
                                                    {
                                                        _16159 = texelFetch(CsmMap1, ivec3(_16098, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 2u)
                                                    {
                                                        _16159 = texelFetch(CsmMap2, ivec3(_16098, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16159 = texelFetch(CsmMap3, ivec3(_16098, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16185 = clamp(ivec2(_9493) + ivec2(-1, 1), ivec2(0), ivec2(_9482));
                                                float _16246;
                                                do
                                                {
                                                    if (_12873 == 0u)
                                                    {
                                                        _16246 = texelFetch(CsmMap0, ivec3(_16185, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 1u)
                                                    {
                                                        _16246 = texelFetch(CsmMap1, ivec3(_16185, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 2u)
                                                    {
                                                        _16246 = texelFetch(CsmMap2, ivec3(_16185, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16246 = texelFetch(CsmMap3, ivec3(_16185, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16263 = clamp(ivec2(_9493) + ivec2(0, 1), ivec2(0), ivec2(_9482));
                                                float _16324;
                                                do
                                                {
                                                    if (_12873 == 0u)
                                                    {
                                                        _16324 = texelFetch(CsmMap0, ivec3(_16263, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 1u)
                                                    {
                                                        _16324 = texelFetch(CsmMap1, ivec3(_16263, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 2u)
                                                    {
                                                        _16324 = texelFetch(CsmMap2, ivec3(_16263, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16324 = texelFetch(CsmMap3, ivec3(_16263, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16341 = clamp(ivec2(_9493) + ivec2(1), ivec2(0), ivec2(_9482));
                                                float _16402;
                                                do
                                                {
                                                    if (_12873 == 0u)
                                                    {
                                                        _16402 = texelFetch(CsmMap0, ivec3(_16341, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 1u)
                                                    {
                                                        _16402 = texelFetch(CsmMap1, ivec3(_16341, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12873 == 2u)
                                                    {
                                                        _16402 = texelFetch(CsmMap2, ivec3(_16341, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16402 = texelFetch(CsmMap3, ivec3(_16341, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16406 = (((((((((_9396[0] * _9397[0]) * float(_9466 <= _12889)) + ((_9396[1] * _9397[0]) * float(_9466 <= _15839))) + ((_9396[2] * _9397[0]) * float(_9466 <= _15919))) + ((_9396[0] * _9397[1]) * float(_9466 <= _16003))) + ((_9396[1] * _9397[1]) * float(_9466 <= _16081))) + ((_9396[2] * _9397[1]) * float(_9466 <= _16159))) + ((_9396[0] * _9397[2]) * float(_9466 <= _16246))) + ((_9396[1] * _9397[2]) * float(_9466 <= _16324))) + ((_9396[2] * _9397[2]) * float(_9466 <= _16402));
                                                _12884 = _16406;
                                            }
                                            else
                                            {
                                                float _12886;
                                                if (_775.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9594 = floor(_9485);
                                                    vec2 _9404 = _9485 - _9594;
                                                    ivec2 _9616 = clamp(ivec2(_9594), ivec2(0), ivec2(_9482));
                                                    float _12878;
                                                    do
                                                    {
                                                        if (_12873 == 0u)
                                                        {
                                                            _12878 = texelFetch(CsmMap0, ivec3(_9616, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 1u)
                                                        {
                                                            _12878 = texelFetch(CsmMap1, ivec3(_9616, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 2u)
                                                        {
                                                            _12878 = texelFetch(CsmMap2, ivec3(_9616, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12878 = texelFetch(CsmMap3, ivec3(_9616, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16422 = clamp(ivec2(_9594) + ivec2(1, 0), ivec2(0), ivec2(_9482));
                                                    float _16493;
                                                    do
                                                    {
                                                        if (_12873 == 0u)
                                                        {
                                                            _16493 = texelFetch(CsmMap0, ivec3(_16422, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 1u)
                                                        {
                                                            _16493 = texelFetch(CsmMap1, ivec3(_16422, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 2u)
                                                        {
                                                            _16493 = texelFetch(CsmMap2, ivec3(_16422, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16493 = texelFetch(CsmMap3, ivec3(_16422, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16514 = clamp(ivec2(_9594) + ivec2(0, 1), ivec2(0), ivec2(_9482));
                                                    float _16585;
                                                    do
                                                    {
                                                        if (_12873 == 0u)
                                                        {
                                                            _16585 = texelFetch(CsmMap0, ivec3(_16514, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 1u)
                                                        {
                                                            _16585 = texelFetch(CsmMap1, ivec3(_16514, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 2u)
                                                        {
                                                            _16585 = texelFetch(CsmMap2, ivec3(_16514, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16585 = texelFetch(CsmMap3, ivec3(_16514, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16600 = clamp(ivec2(_9594) + ivec2(1), ivec2(0), ivec2(_9482));
                                                    float _16671;
                                                    do
                                                    {
                                                        if (_12873 == 0u)
                                                        {
                                                            _16671 = texelFetch(CsmMap0, ivec3(_16600, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 1u)
                                                        {
                                                            _16671 = texelFetch(CsmMap1, ivec3(_16600, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 2u)
                                                        {
                                                            _16671 = texelFetch(CsmMap2, ivec3(_16600, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16671 = texelFetch(CsmMap3, ivec3(_16600, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12886 = (((((1.0 - _9404.x) * (1.0 - _9404.y)) * float(_9466 <= _12878)) + ((_9404.x * (1.0 - _9404.y)) * float(_9466 <= _16493))) + (((1.0 - _9404.x) * _9404.y) * float(_9466 <= _16585))) + ((_9404.x * _9404.y) * float(_9466 <= _16671));
                                                }
                                                else
                                                {
                                                    ivec2 _9658 = clamp(ivec2(floor(_9479)), ivec2(0), ivec2(_9482));
                                                    float _12874;
                                                    do
                                                    {
                                                        if (_12873 == 0u)
                                                        {
                                                            _12874 = texelFetch(CsmMap0, ivec3(_9658, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 1u)
                                                        {
                                                            _12874 = texelFetch(CsmMap1, ivec3(_9658, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12873 == 2u)
                                                        {
                                                            _12874 = texelFetch(CsmMap2, ivec3(_9658, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12874 = texelFetch(CsmMap3, ivec3(_9658, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12886 = float(_9466 <= _12874);
                                                }
                                                _12884 = _12886;
                                            }
                                            _12893 = _12884;
                                            break;
                                        } while(false);
                                        float _9345 = _775.Csm.blendFraction * (_775.Csm.cascades[_12873].splitFar - _775.Csm.cascades[_12873].splitNear);
                                        float _12924;
                                        if ((((_12873 + 1u) < _775.Csm.cascadeCount) && (_9345 > 0.0)) && (i_viewDepth > (_775.Csm.cascades[_12873].splitFar - _9345)))
                                        {
                                            uint _9373 = _12873 + 1u;
                                            float _12923;
                                            do
                                            {
                                                vec4 _9946 = vec4(i_worldPos + (_12676 * (_775.Csm.normalBias * _775.Csm.cascades[_9373].texelWorldSize)), 1.0) * _775.Csm.cascades[_9373].viewProj;
                                                vec3 _9887 = _9946.xyz;
                                                if (any(greaterThan(abs(_9946.xy), vec2(1.0))) || (_9887.z > 1.0))
                                                {
                                                    _12923 = 1.0;
                                                    break;
                                                }
                                                float _9966 = _9887.z - (_775.Csm.depthBias / _775.Csm.cascades[_9373].depthRange);
                                                vec2 _9979 = vec2((_9887.x * 0.5) + 0.5, 0.5 - (_9887.y * 0.5)) * _775.Csm.shadowMapSize;
                                                int _9982 = int(_775.Csm.shadowMapSize) - 1;
                                                vec2 _9985 = _9979 - vec2(0.5);
                                                float _12914;
                                                if (_775.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9993 = floor(_9979);
                                                    vec2 _9895 = _9985 - _9993;
                                                    float _9896[3] = float[]((0.5 * (0.5 - _9895.x)) * (0.5 - _9895.x), 0.75 - (_9895.x * _9895.x), (0.5 * (0.5 + _9895.x)) * (0.5 + _9895.x));
                                                    float _9897[3] = float[]((0.5 * (0.5 - _9895.y)) * (0.5 - _9895.y), 0.75 - (_9895.y * _9895.y), (0.5 * (0.5 + _9895.y)) * (0.5 + _9895.y));
                                                    ivec2 _10063 = clamp(ivec2(_9993) + ivec2(-1), ivec2(0), ivec2(_9982));
                                                    float _12919;
                                                    do
                                                    {
                                                        if (_9373 == 0u)
                                                        {
                                                            _12919 = texelFetch(CsmMap0, ivec3(_10063, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 1u)
                                                        {
                                                            _12919 = texelFetch(CsmMap1, ivec3(_10063, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 2u)
                                                        {
                                                            _12919 = texelFetch(CsmMap2, ivec3(_10063, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12919 = texelFetch(CsmMap3, ivec3(_10063, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14863 = clamp(ivec2(_9993) + ivec2(0, -1), ivec2(0), ivec2(_9982));
                                                    float _14924;
                                                    do
                                                    {
                                                        if (_9373 == 0u)
                                                        {
                                                            _14924 = texelFetch(CsmMap0, ivec3(_14863, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 1u)
                                                        {
                                                            _14924 = texelFetch(CsmMap1, ivec3(_14863, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 2u)
                                                        {
                                                            _14924 = texelFetch(CsmMap2, ivec3(_14863, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14924 = texelFetch(CsmMap3, ivec3(_14863, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14943 = clamp(ivec2(_9993) + ivec2(1, -1), ivec2(0), ivec2(_9982));
                                                    float _15004;
                                                    do
                                                    {
                                                        if (_9373 == 0u)
                                                        {
                                                            _15004 = texelFetch(CsmMap0, ivec3(_14943, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 1u)
                                                        {
                                                            _15004 = texelFetch(CsmMap1, ivec3(_14943, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 2u)
                                                        {
                                                            _15004 = texelFetch(CsmMap2, ivec3(_14943, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15004 = texelFetch(CsmMap3, ivec3(_14943, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15027 = clamp(ivec2(_9993) + ivec2(-1, 0), ivec2(0), ivec2(_9982));
                                                    float _15088;
                                                    do
                                                    {
                                                        if (_9373 == 0u)
                                                        {
                                                            _15088 = texelFetch(CsmMap0, ivec3(_15027, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 1u)
                                                        {
                                                            _15088 = texelFetch(CsmMap1, ivec3(_15027, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 2u)
                                                        {
                                                            _15088 = texelFetch(CsmMap2, ivec3(_15027, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15088 = texelFetch(CsmMap3, ivec3(_15027, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15105 = clamp(ivec2(_9993), ivec2(0), ivec2(_9982));
                                                    float _15166;
                                                    do
                                                    {
                                                        if (_9373 == 0u)
                                                        {
                                                            _15166 = texelFetch(CsmMap0, ivec3(_15105, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 1u)
                                                        {
                                                            _15166 = texelFetch(CsmMap1, ivec3(_15105, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 2u)
                                                        {
                                                            _15166 = texelFetch(CsmMap2, ivec3(_15105, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15166 = texelFetch(CsmMap3, ivec3(_15105, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15183 = clamp(ivec2(_9993) + ivec2(1, 0), ivec2(0), ivec2(_9982));
                                                    float _15244;
                                                    do
                                                    {
                                                        if (_9373 == 0u)
                                                        {
                                                            _15244 = texelFetch(CsmMap0, ivec3(_15183, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 1u)
                                                        {
                                                            _15244 = texelFetch(CsmMap1, ivec3(_15183, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 2u)
                                                        {
                                                            _15244 = texelFetch(CsmMap2, ivec3(_15183, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15244 = texelFetch(CsmMap3, ivec3(_15183, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15270 = clamp(ivec2(_9993) + ivec2(-1, 1), ivec2(0), ivec2(_9982));
                                                    float _15331;
                                                    do
                                                    {
                                                        if (_9373 == 0u)
                                                        {
                                                            _15331 = texelFetch(CsmMap0, ivec3(_15270, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 1u)
                                                        {
                                                            _15331 = texelFetch(CsmMap1, ivec3(_15270, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 2u)
                                                        {
                                                            _15331 = texelFetch(CsmMap2, ivec3(_15270, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15331 = texelFetch(CsmMap3, ivec3(_15270, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15348 = clamp(ivec2(_9993) + ivec2(0, 1), ivec2(0), ivec2(_9982));
                                                    float _15409;
                                                    do
                                                    {
                                                        if (_9373 == 0u)
                                                        {
                                                            _15409 = texelFetch(CsmMap0, ivec3(_15348, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 1u)
                                                        {
                                                            _15409 = texelFetch(CsmMap1, ivec3(_15348, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 2u)
                                                        {
                                                            _15409 = texelFetch(CsmMap2, ivec3(_15348, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15409 = texelFetch(CsmMap3, ivec3(_15348, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15426 = clamp(ivec2(_9993) + ivec2(1), ivec2(0), ivec2(_9982));
                                                    float _15487;
                                                    do
                                                    {
                                                        if (_9373 == 0u)
                                                        {
                                                            _15487 = texelFetch(CsmMap0, ivec3(_15426, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 1u)
                                                        {
                                                            _15487 = texelFetch(CsmMap1, ivec3(_15426, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9373 == 2u)
                                                        {
                                                            _15487 = texelFetch(CsmMap2, ivec3(_15426, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15487 = texelFetch(CsmMap3, ivec3(_15426, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15491 = (((((((((_9896[0] * _9897[0]) * float(_9966 <= _12919)) + ((_9896[1] * _9897[0]) * float(_9966 <= _14924))) + ((_9896[2] * _9897[0]) * float(_9966 <= _15004))) + ((_9896[0] * _9897[1]) * float(_9966 <= _15088))) + ((_9896[1] * _9897[1]) * float(_9966 <= _15166))) + ((_9896[2] * _9897[1]) * float(_9966 <= _15244))) + ((_9896[0] * _9897[2]) * float(_9966 <= _15331))) + ((_9896[1] * _9897[2]) * float(_9966 <= _15409))) + ((_9896[2] * _9897[2]) * float(_9966 <= _15487));
                                                    _12914 = _15491;
                                                }
                                                else
                                                {
                                                    float _12916;
                                                    if (_775.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10094 = floor(_9985);
                                                        vec2 _9904 = _9985 - _10094;
                                                        ivec2 _10116 = clamp(ivec2(_10094), ivec2(0), ivec2(_9982));
                                                        float _12908;
                                                        do
                                                        {
                                                            if (_9373 == 0u)
                                                            {
                                                                _12908 = texelFetch(CsmMap0, ivec3(_10116, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 1u)
                                                            {
                                                                _12908 = texelFetch(CsmMap1, ivec3(_10116, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 2u)
                                                            {
                                                                _12908 = texelFetch(CsmMap2, ivec3(_10116, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12908 = texelFetch(CsmMap3, ivec3(_10116, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15507 = clamp(ivec2(_10094) + ivec2(1, 0), ivec2(0), ivec2(_9982));
                                                        float _15578;
                                                        do
                                                        {
                                                            if (_9373 == 0u)
                                                            {
                                                                _15578 = texelFetch(CsmMap0, ivec3(_15507, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 1u)
                                                            {
                                                                _15578 = texelFetch(CsmMap1, ivec3(_15507, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 2u)
                                                            {
                                                                _15578 = texelFetch(CsmMap2, ivec3(_15507, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15578 = texelFetch(CsmMap3, ivec3(_15507, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15599 = clamp(ivec2(_10094) + ivec2(0, 1), ivec2(0), ivec2(_9982));
                                                        float _15670;
                                                        do
                                                        {
                                                            if (_9373 == 0u)
                                                            {
                                                                _15670 = texelFetch(CsmMap0, ivec3(_15599, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 1u)
                                                            {
                                                                _15670 = texelFetch(CsmMap1, ivec3(_15599, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 2u)
                                                            {
                                                                _15670 = texelFetch(CsmMap2, ivec3(_15599, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15670 = texelFetch(CsmMap3, ivec3(_15599, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15685 = clamp(ivec2(_10094) + ivec2(1), ivec2(0), ivec2(_9982));
                                                        float _15756;
                                                        do
                                                        {
                                                            if (_9373 == 0u)
                                                            {
                                                                _15756 = texelFetch(CsmMap0, ivec3(_15685, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 1u)
                                                            {
                                                                _15756 = texelFetch(CsmMap1, ivec3(_15685, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 2u)
                                                            {
                                                                _15756 = texelFetch(CsmMap2, ivec3(_15685, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15756 = texelFetch(CsmMap3, ivec3(_15685, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12916 = (((((1.0 - _9904.x) * (1.0 - _9904.y)) * float(_9966 <= _12908)) + ((_9904.x * (1.0 - _9904.y)) * float(_9966 <= _15578))) + (((1.0 - _9904.x) * _9904.y) * float(_9966 <= _15670))) + ((_9904.x * _9904.y) * float(_9966 <= _15756));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10158 = clamp(ivec2(floor(_9979)), ivec2(0), ivec2(_9982));
                                                        float _12904;
                                                        do
                                                        {
                                                            if (_9373 == 0u)
                                                            {
                                                                _12904 = texelFetch(CsmMap0, ivec3(_10158, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 1u)
                                                            {
                                                                _12904 = texelFetch(CsmMap1, ivec3(_10158, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9373 == 2u)
                                                            {
                                                                _12904 = texelFetch(CsmMap2, ivec3(_10158, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12904 = texelFetch(CsmMap3, ivec3(_10158, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12916 = float(_9966 <= _12904);
                                                    }
                                                    _12914 = _12916;
                                                }
                                                _12923 = _12914;
                                                break;
                                            } while(false);
                                            _12924 = mix(_12893, _12923, clamp((i_viewDepth - (_775.Csm.cascades[_12873].splitFar - _9345)) / _9345, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12924 = _12893;
                                        }
                                        _12925 = _12924;
                                        break;
                                    } while(false);
                                    _12926 = _12925;
                                    break;
                                } while(false);
                                vec3 _5229 = -_1621.SunLight.direction;
                                vec3 _5236 = (_1621.SunLight.color * _1621.SunLight.intensity) * ((_4821 > 0.5) ? _12926 : 1.0);
                                vec3 _12975;
                                if (_5188 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10450 = (_12676 * _5194) - _1621.SunLight.direction;
                                    float _10453 = dot(_10450, _10450);
                                    vec3 _10459 = _10450 * inversesqrt(_10453);
                                    bvec3 _10461 = bvec3(_10453 > 9.9999999392252902907785028219223e-09);
                                    _12975 = ((((_5236 * _12678) * _5185) * pow(clamp(dot(_4929, -vec3(_10461.x ? _10459.x : _5229.x, _10461.y ? _10459.y : _5229.y, _10461.z ? _10459.z : _5229.z)), 0.0, 1.0), max(_5197, 0.5))) * max(_5188, 0.0)) * exp(-max(_5191, 0.0));
                                }
                                else
                                {
                                    _12975 = vec3(0.0);
                                }
                                float _10417 = dot(_12676, _5229);
                                _13003 = _12975 + ((((_5236 * _12678) * _5185) * ((max(0.0, (_10417 + _5202) / (1.0 + _5202)) - max(0.0, _10417)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _13003 = vec3(0.0);
                            }
                            uvec3 _10490 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1674.ClusterGridData.tileSizePx)), uvec2(_1674.ClusterGridData.gridX - 1u, _1674.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1674.ClusterGridData.zNear)) * _1674.ClusterGridData.sliceScale) + _1674.ClusterGridData.sliceBias), 0.0, float(_1674.ClusterGridData.gridZ - 1u))));
                            uint _10556 = (_10490.x + (_10490.y * _1674.ClusterGridData.gridX)) + ((_10490.z * _1674.ClusterGridData.gridX) * _1674.ClusterGridData.gridY);
                            vec3 _13002;
                            _13002 = _13003;
                            mat4 _12305[6];
                            mat4 _12315[6];
                            vec3 _13449;
                            for (uint _13001 = 0u; _13001 < LightGrid_1._data[_10556].count; _13002 = _13449, _13001++)
                            {
                                uint _5305 = LightGrid_1._data[_10556].offset + _13001;
                                if (LightIndexList_1._data[_5305] < _1674.ClusterGridData.numPointLights)
                                {
                                    vec3 _5335 = PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].position - i_worldPos;
                                    float _5337 = length(_5335);
                                    vec3 _5342 = _5335 / vec3(max(_5337, 9.9999997473787516355514526367188e-05));
                                    float _10564 = _5337 / PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].radius;
                                    float _10567 = _10564 * _10564;
                                    float _10572 = clamp(1.0 - (_10567 * _10567), 0.0, 1.0);
                                    float _10580 = (_10572 * _10572) / max(_5337 * _5337, 9.9999997473787516355514526367188e-05);
                                    vec3 _13450;
                                    if (_10580 > 0.0)
                                    {
                                        float _13088;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].flags & 8u) == 0u)
                                            {
                                                _13088 = 1.0;
                                                break;
                                            }
                                            float _13087;
                                            do
                                            {
                                                if (_4821 < 0.5)
                                                {
                                                    _13087 = 1.0;
                                                    break;
                                                }
                                                vec4 _12313 = _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].posType;
                                                vec4 _12314 = _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].params;
                                                _12315[0] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].vp[0u]);
                                                _12315[1] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].vp[1u]);
                                                _12315[2] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].vp[2u]);
                                                _12315[3] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].vp[3u]);
                                                _12315[4] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].vp[4u]);
                                                _12315[5] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].vp[5u]);
                                                float _10664 = length(i_worldPos - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].posType.xyz);
                                                float _10674 = dot(_12676, i_worldPos - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].posType.xyz) / max(_10664, 9.9999997473787516355514526367188e-05);
                                                vec3 _10692 = i_worldPos + (_12676 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10664) / _12314.z) * sqrt(clamp(1.0 - (_10674 * _10674), 0.0, 1.0)))));
                                                vec3 _10697 = _10692 - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex].posType.xyz;
                                                vec3 _10608 = _10697;
                                                uint _13076;
                                                if (_12313.w < 0.5)
                                                {
                                                    vec3 _10610 = abs(_10697);
                                                    uint _13077;
                                                    if ((_10610.x >= _10610.y) && (_10610.x >= _10610.z))
                                                    {
                                                        _13077 = (_10608.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13078;
                                                        if (_10610.y >= _10610.z)
                                                        {
                                                            _13078 = (_10608.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13078 = (_10608.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13077 = _13078;
                                                    }
                                                    _13076 = _13077;
                                                }
                                                else
                                                {
                                                    _13076 = 0u;
                                                }
                                                if (_13076 >= uint(_12314.y))
                                                {
                                                    _13087 = 1.0;
                                                    break;
                                                }
                                                vec4 _10611 = vec4(_10692, 1.0) * _12315[_13076];
                                                if (_10611.w <= _12314.x)
                                                {
                                                    _13087 = 1.0;
                                                    break;
                                                }
                                                float _10766 = _10611.x / _10611.w;
                                                float _10771 = _10611.y / _10611.w;
                                                if ((_12313.w >= 0.5) && ((abs(_10766) > 1.0) || (abs(_10771) > 1.0)))
                                                {
                                                    _13087 = 1.0;
                                                    break;
                                                }
                                                int _10791 = int(_12314.z);
                                                int _10803 = clamp(int(roundEven((((clamp(_10766, -1.0, 1.0) * 0.5) + 0.5) * float(_10791)) - 0.5)), 0, _10791 - 1);
                                                int _10815 = clamp(int(roundEven(((0.5 - (clamp(_10771, -1.0, 1.0) * 0.5)) * float(_10791)) - 0.5)), 0, _10791 - 1);
                                                int _10819 = int(_13076) * _10791;
                                                int _10823 = (_10819 + _10791) - 1;
                                                float _10828 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10611.w);
                                                int _10850 = clamp(_10803 + (-1), 0, _10791 - 1);
                                                int _10862 = clamp(clamp(_10815 + (-1), 0, _10791 - 1) + _10819, _10819, _10823);
                                                float _13083;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 0u)
                                                    {
                                                        _13083 = texelFetch(PointShadowMap0, ivec3(_10850, _10862, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 1u)
                                                    {
                                                        _13083 = texelFetch(PointShadowMap1, ivec3(_10850, _10862, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 2u)
                                                    {
                                                        _13083 = texelFetch(PointShadowMap2, ivec3(_10850, _10862, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13083 = texelFetch(PointShadowMap3, ivec3(_10850, _10862, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14203 = clamp(_10803, 0, _10791 - 1);
                                                int _14208 = clamp(clamp(_10815 + (-1), 0, _10791 - 1) + _10819, _10819, _10823);
                                                float _14265;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 0u)
                                                    {
                                                        _14265 = texelFetch(PointShadowMap0, ivec3(_14203, _14208, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 1u)
                                                    {
                                                        _14265 = texelFetch(PointShadowMap1, ivec3(_14203, _14208, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 2u)
                                                    {
                                                        _14265 = texelFetch(PointShadowMap2, ivec3(_14203, _14208, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14265 = texelFetch(PointShadowMap3, ivec3(_14203, _14208, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14284 = clamp(_10803 + 1, 0, _10791 - 1);
                                                int _14289 = clamp(clamp(_10815 + (-1), 0, _10791 - 1) + _10819, _10819, _10823);
                                                float _14346;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 0u)
                                                    {
                                                        _14346 = texelFetch(PointShadowMap0, ivec3(_14284, _14289, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 1u)
                                                    {
                                                        _14346 = texelFetch(PointShadowMap1, ivec3(_14284, _14289, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 2u)
                                                    {
                                                        _14346 = texelFetch(PointShadowMap2, ivec3(_14284, _14289, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14346 = texelFetch(PointShadowMap3, ivec3(_14284, _14289, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14371 = clamp(_10803 + (-1), 0, _10791 - 1);
                                                int _14376 = clamp(clamp(_10815, 0, _10791 - 1) + _10819, _10819, _10823);
                                                float _14433;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 0u)
                                                    {
                                                        _14433 = texelFetch(PointShadowMap0, ivec3(_14371, _14376, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 1u)
                                                    {
                                                        _14433 = texelFetch(PointShadowMap1, ivec3(_14371, _14376, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 2u)
                                                    {
                                                        _14433 = texelFetch(PointShadowMap2, ivec3(_14371, _14376, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14433 = texelFetch(PointShadowMap3, ivec3(_14371, _14376, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14450 = clamp(_10803, 0, _10791 - 1);
                                                int _14455 = clamp(clamp(_10815, 0, _10791 - 1) + _10819, _10819, _10823);
                                                float _14512;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 0u)
                                                    {
                                                        _14512 = texelFetch(PointShadowMap0, ivec3(_14450, _14455, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 1u)
                                                    {
                                                        _14512 = texelFetch(PointShadowMap1, ivec3(_14450, _14455, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 2u)
                                                    {
                                                        _14512 = texelFetch(PointShadowMap2, ivec3(_14450, _14455, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14512 = texelFetch(PointShadowMap3, ivec3(_14450, _14455, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14529 = clamp(_10803 + 1, 0, _10791 - 1);
                                                int _14534 = clamp(clamp(_10815, 0, _10791 - 1) + _10819, _10819, _10823);
                                                float _14591;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 0u)
                                                    {
                                                        _14591 = texelFetch(PointShadowMap0, ivec3(_14529, _14534, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 1u)
                                                    {
                                                        _14591 = texelFetch(PointShadowMap1, ivec3(_14529, _14534, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 2u)
                                                    {
                                                        _14591 = texelFetch(PointShadowMap2, ivec3(_14529, _14534, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14591 = texelFetch(PointShadowMap3, ivec3(_14529, _14534, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14619 = clamp(_10803 + (-1), 0, _10791 - 1);
                                                int _14624 = clamp(clamp(_10815 + 1, 0, _10791 - 1) + _10819, _10819, _10823);
                                                float _14681;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 0u)
                                                    {
                                                        _14681 = texelFetch(PointShadowMap0, ivec3(_14619, _14624, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 1u)
                                                    {
                                                        _14681 = texelFetch(PointShadowMap1, ivec3(_14619, _14624, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 2u)
                                                    {
                                                        _14681 = texelFetch(PointShadowMap2, ivec3(_14619, _14624, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14681 = texelFetch(PointShadowMap3, ivec3(_14619, _14624, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14698 = clamp(_10803, 0, _10791 - 1);
                                                int _14703 = clamp(clamp(_10815 + 1, 0, _10791 - 1) + _10819, _10819, _10823);
                                                float _14760;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 0u)
                                                    {
                                                        _14760 = texelFetch(PointShadowMap0, ivec3(_14698, _14703, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 1u)
                                                    {
                                                        _14760 = texelFetch(PointShadowMap1, ivec3(_14698, _14703, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 2u)
                                                    {
                                                        _14760 = texelFetch(PointShadowMap2, ivec3(_14698, _14703, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14760 = texelFetch(PointShadowMap3, ivec3(_14698, _14703, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14777 = clamp(_10803 + 1, 0, _10791 - 1);
                                                int _14782 = clamp(clamp(_10815 + 1, 0, _10791 - 1) + _10819, _10819, _10823);
                                                float _14839;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 0u)
                                                    {
                                                        _14839 = texelFetch(PointShadowMap0, ivec3(_14777, _14782, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 1u)
                                                    {
                                                        _14839 = texelFetch(PointShadowMap1, ivec3(_14777, _14782, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].shadowIndex == 2u)
                                                    {
                                                        _14839 = texelFetch(PointShadowMap2, ivec3(_14777, _14782, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14839 = texelFetch(PointShadowMap3, ivec3(_14777, _14782, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13087 = ((((((((float(_13083 >= (_10611.w - _10828)) + ((_14265 >= (_10611.w - _10828)) ? 2.0 : 0.0)) + float(_14346 >= (_10611.w - _10828))) + ((_14433 >= (_10611.w - _10828)) ? 2.0 : 0.0)) + ((_14512 >= (_10611.w - _10828)) ? 4.0 : 0.0)) + ((_14591 >= (_10611.w - _10828)) ? 2.0 : 0.0)) + float(_14681 >= (_10611.w - _10828))) + ((_14760 >= (_10611.w - _10828)) ? 2.0 : 0.0)) + float(_14839 >= (_10611.w - _10828))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13088 = _13087;
                                            break;
                                        } while(false);
                                        vec3 _5373 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5305]].intensity) * _10580) * (((_5188 > 0.001000000047497451305389404296875) && (_4821 > 0.5)) ? _13088 : 1.0);
                                        vec3 _13105;
                                        if (_5188 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11030 = _5342 + (_12676 * _5194);
                                            float _11033 = dot(_11030, _11030);
                                            vec3 _11039 = _11030 * inversesqrt(_11033);
                                            bvec3 _11041 = bvec3(_11033 > 9.9999999392252902907785028219223e-09);
                                            _13105 = ((((_5373 * _12678) * _5185) * pow(clamp(dot(_4929, -vec3(_11041.x ? _11039.x : _5342.x, _11041.y ? _11039.y : _5342.y, _11041.z ? _11039.z : _5342.z)), 0.0, 1.0), max(_5197, 0.5))) * max(_5188, 0.0)) * exp(-max(_5191, 0.0));
                                        }
                                        else
                                        {
                                            _13105 = vec3(0.0);
                                        }
                                        float _10997 = dot(_12676, _5342);
                                        _13450 = _13002 + (_13105 + ((((_5373 * _12678) * _5185) * ((max(0.0, (_10997 + _5202) / (1.0 + _5202)) - max(0.0, _10997)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13450 = _13002;
                                    }
                                    _13449 = _13450;
                                }
                                else
                                {
                                    uint _5392 = LightIndexList_1._data[_5305] - _1674.ClusterGridData.numPointLights;
                                    vec3 _5419 = SpotLightsBuffer_1._data[_5392].position - i_worldPos;
                                    float _5421 = length(_5419);
                                    vec3 _5426 = _5419 / vec3(max(_5421, 9.9999997473787516355514526367188e-05));
                                    float _11073 = _5421 / SpotLightsBuffer_1._data[_5392].radius;
                                    float _11076 = _11073 * _11073;
                                    float _11081 = clamp(1.0 - (_11076 * _11076), 0.0, 1.0);
                                    float _11098 = clamp((dot(-_5426, SpotLightsBuffer_1._data[_5392].direction) * SpotLightsBuffer_1._data[_5392].spotScale) + SpotLightsBuffer_1._data[_5392].spotOffset, 0.0, 1.0);
                                    float _5442 = ((_11081 * _11081) / max(_5421 * _5421, 9.9999997473787516355514526367188e-05)) * (_11098 * _11098);
                                    vec3 _13451;
                                    if (_5442 > 0.0)
                                    {
                                        float _13046;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5392].flags & 8u) == 0u)
                                            {
                                                _13046 = 1.0;
                                                break;
                                            }
                                            float _13045;
                                            do
                                            {
                                                if (_4821 < 0.5)
                                                {
                                                    _13045 = 1.0;
                                                    break;
                                                }
                                                vec4 _12303 = _1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].posType;
                                                vec4 _12304 = _1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].params;
                                                _12305[0] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].vp[0u]);
                                                _12305[1] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].vp[1u]);
                                                _12305[2] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].vp[2u]);
                                                _12305[3] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].vp[3u]);
                                                _12305[4] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].vp[4u]);
                                                _12305[5] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].vp[5u]);
                                                float _11185 = length(i_worldPos - _1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].posType.xyz);
                                                float _11195 = dot(_12676, i_worldPos - _1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].posType.xyz) / max(_11185, 9.9999997473787516355514526367188e-05);
                                                vec3 _11213 = i_worldPos + (_12676 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11185) / _12304.z) * sqrt(clamp(1.0 - (_11195 * _11195), 0.0, 1.0)))));
                                                vec3 _11218 = _11213 - _1292.PointShadows[SpotLightsBuffer_1._data[_5392].shadowIndex].posType.xyz;
                                                vec3 _11129 = _11218;
                                                uint _13034;
                                                if (_12303.w < 0.5)
                                                {
                                                    vec3 _11131 = abs(_11218);
                                                    uint _13035;
                                                    if ((_11131.x >= _11131.y) && (_11131.x >= _11131.z))
                                                    {
                                                        _13035 = (_11129.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13036;
                                                        if (_11131.y >= _11131.z)
                                                        {
                                                            _13036 = (_11129.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13036 = (_11129.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13035 = _13036;
                                                    }
                                                    _13034 = _13035;
                                                }
                                                else
                                                {
                                                    _13034 = 0u;
                                                }
                                                if (_13034 >= uint(_12304.y))
                                                {
                                                    _13045 = 1.0;
                                                    break;
                                                }
                                                vec4 _11132 = vec4(_11213, 1.0) * _12305[_13034];
                                                if (_11132.w <= _12304.x)
                                                {
                                                    _13045 = 1.0;
                                                    break;
                                                }
                                                float _11287 = _11132.x / _11132.w;
                                                float _11292 = _11132.y / _11132.w;
                                                if ((_12303.w >= 0.5) && ((abs(_11287) > 1.0) || (abs(_11292) > 1.0)))
                                                {
                                                    _13045 = 1.0;
                                                    break;
                                                }
                                                int _11312 = int(_12304.z);
                                                int _11324 = clamp(int(roundEven((((clamp(_11287, -1.0, 1.0) * 0.5) + 0.5) * float(_11312)) - 0.5)), 0, _11312 - 1);
                                                int _11336 = clamp(int(roundEven(((0.5 - (clamp(_11292, -1.0, 1.0) * 0.5)) * float(_11312)) - 0.5)), 0, _11312 - 1);
                                                int _11340 = int(_13034) * _11312;
                                                int _11344 = (_11340 + _11312) - 1;
                                                float _11349 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11132.w);
                                                int _11371 = clamp(_11324 + (-1), 0, _11312 - 1);
                                                int _11383 = clamp(clamp(_11336 + (-1), 0, _11312 - 1) + _11340, _11340, _11344);
                                                float _13041;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 0u)
                                                    {
                                                        _13041 = texelFetch(PointShadowMap0, ivec3(_11371, _11383, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 1u)
                                                    {
                                                        _13041 = texelFetch(PointShadowMap1, ivec3(_11371, _11383, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 2u)
                                                    {
                                                        _13041 = texelFetch(PointShadowMap2, ivec3(_11371, _11383, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13041 = texelFetch(PointShadowMap3, ivec3(_11371, _11383, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13545 = clamp(_11324, 0, _11312 - 1);
                                                int _13550 = clamp(clamp(_11336 + (-1), 0, _11312 - 1) + _11340, _11340, _11344);
                                                float _13607;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 0u)
                                                    {
                                                        _13607 = texelFetch(PointShadowMap0, ivec3(_13545, _13550, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 1u)
                                                    {
                                                        _13607 = texelFetch(PointShadowMap1, ivec3(_13545, _13550, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 2u)
                                                    {
                                                        _13607 = texelFetch(PointShadowMap2, ivec3(_13545, _13550, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13607 = texelFetch(PointShadowMap3, ivec3(_13545, _13550, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13626 = clamp(_11324 + 1, 0, _11312 - 1);
                                                int _13631 = clamp(clamp(_11336 + (-1), 0, _11312 - 1) + _11340, _11340, _11344);
                                                float _13688;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 0u)
                                                    {
                                                        _13688 = texelFetch(PointShadowMap0, ivec3(_13626, _13631, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 1u)
                                                    {
                                                        _13688 = texelFetch(PointShadowMap1, ivec3(_13626, _13631, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 2u)
                                                    {
                                                        _13688 = texelFetch(PointShadowMap2, ivec3(_13626, _13631, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13688 = texelFetch(PointShadowMap3, ivec3(_13626, _13631, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13713 = clamp(_11324 + (-1), 0, _11312 - 1);
                                                int _13718 = clamp(clamp(_11336, 0, _11312 - 1) + _11340, _11340, _11344);
                                                float _13775;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 0u)
                                                    {
                                                        _13775 = texelFetch(PointShadowMap0, ivec3(_13713, _13718, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 1u)
                                                    {
                                                        _13775 = texelFetch(PointShadowMap1, ivec3(_13713, _13718, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 2u)
                                                    {
                                                        _13775 = texelFetch(PointShadowMap2, ivec3(_13713, _13718, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13775 = texelFetch(PointShadowMap3, ivec3(_13713, _13718, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13792 = clamp(_11324, 0, _11312 - 1);
                                                int _13797 = clamp(clamp(_11336, 0, _11312 - 1) + _11340, _11340, _11344);
                                                float _13854;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 0u)
                                                    {
                                                        _13854 = texelFetch(PointShadowMap0, ivec3(_13792, _13797, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 1u)
                                                    {
                                                        _13854 = texelFetch(PointShadowMap1, ivec3(_13792, _13797, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 2u)
                                                    {
                                                        _13854 = texelFetch(PointShadowMap2, ivec3(_13792, _13797, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13854 = texelFetch(PointShadowMap3, ivec3(_13792, _13797, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13871 = clamp(_11324 + 1, 0, _11312 - 1);
                                                int _13876 = clamp(clamp(_11336, 0, _11312 - 1) + _11340, _11340, _11344);
                                                float _13933;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 0u)
                                                    {
                                                        _13933 = texelFetch(PointShadowMap0, ivec3(_13871, _13876, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 1u)
                                                    {
                                                        _13933 = texelFetch(PointShadowMap1, ivec3(_13871, _13876, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 2u)
                                                    {
                                                        _13933 = texelFetch(PointShadowMap2, ivec3(_13871, _13876, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13933 = texelFetch(PointShadowMap3, ivec3(_13871, _13876, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13961 = clamp(_11324 + (-1), 0, _11312 - 1);
                                                int _13966 = clamp(clamp(_11336 + 1, 0, _11312 - 1) + _11340, _11340, _11344);
                                                float _14023;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 0u)
                                                    {
                                                        _14023 = texelFetch(PointShadowMap0, ivec3(_13961, _13966, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 1u)
                                                    {
                                                        _14023 = texelFetch(PointShadowMap1, ivec3(_13961, _13966, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 2u)
                                                    {
                                                        _14023 = texelFetch(PointShadowMap2, ivec3(_13961, _13966, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14023 = texelFetch(PointShadowMap3, ivec3(_13961, _13966, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14040 = clamp(_11324, 0, _11312 - 1);
                                                int _14045 = clamp(clamp(_11336 + 1, 0, _11312 - 1) + _11340, _11340, _11344);
                                                float _14102;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 0u)
                                                    {
                                                        _14102 = texelFetch(PointShadowMap0, ivec3(_14040, _14045, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 1u)
                                                    {
                                                        _14102 = texelFetch(PointShadowMap1, ivec3(_14040, _14045, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 2u)
                                                    {
                                                        _14102 = texelFetch(PointShadowMap2, ivec3(_14040, _14045, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14102 = texelFetch(PointShadowMap3, ivec3(_14040, _14045, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14119 = clamp(_11324 + 1, 0, _11312 - 1);
                                                int _14124 = clamp(clamp(_11336 + 1, 0, _11312 - 1) + _11340, _11340, _11344);
                                                float _14181;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 0u)
                                                    {
                                                        _14181 = texelFetch(PointShadowMap0, ivec3(_14119, _14124, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 1u)
                                                    {
                                                        _14181 = texelFetch(PointShadowMap1, ivec3(_14119, _14124, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5392].shadowIndex == 2u)
                                                    {
                                                        _14181 = texelFetch(PointShadowMap2, ivec3(_14119, _14124, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14181 = texelFetch(PointShadowMap3, ivec3(_14119, _14124, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13045 = ((((((((float(_13041 >= (_11132.w - _11349)) + ((_13607 >= (_11132.w - _11349)) ? 2.0 : 0.0)) + float(_13688 >= (_11132.w - _11349))) + ((_13775 >= (_11132.w - _11349)) ? 2.0 : 0.0)) + ((_13854 >= (_11132.w - _11349)) ? 4.0 : 0.0)) + ((_13933 >= (_11132.w - _11349)) ? 2.0 : 0.0)) + float(_14023 >= (_11132.w - _11349))) + ((_14102 >= (_11132.w - _11349)) ? 2.0 : 0.0)) + float(_14181 >= (_11132.w - _11349))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13046 = _13045;
                                            break;
                                        } while(false);
                                        vec3 _5469 = ((SpotLightsBuffer_1._data[_5392].color * SpotLightsBuffer_1._data[_5392].intensity) * _5442) * (((_5188 > 0.001000000047497451305389404296875) && (_4821 > 0.5)) ? _13046 : 1.0);
                                        vec3 _13066;
                                        if (_5188 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11551 = _5426 + (_12676 * _5194);
                                            float _11554 = dot(_11551, _11551);
                                            vec3 _11560 = _11551 * inversesqrt(_11554);
                                            bvec3 _11562 = bvec3(_11554 > 9.9999999392252902907785028219223e-09);
                                            _13066 = ((((_5469 * _12678) * _5185) * pow(clamp(dot(_4929, -vec3(_11562.x ? _11560.x : _5426.x, _11562.y ? _11560.y : _5426.y, _11562.z ? _11560.z : _5426.z)), 0.0, 1.0), max(_5197, 0.5))) * max(_5188, 0.0)) * exp(-max(_5191, 0.0));
                                        }
                                        else
                                        {
                                            _13066 = vec3(0.0);
                                        }
                                        float _11518 = dot(_12676, _5426);
                                        _13451 = _13002 + (_13066 + ((((_5469 * _12678) * _5185) * ((max(0.0, (_11518 + _5202) / (1.0 + _5202)) - max(0.0, _11518)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13451 = _13002;
                                    }
                                    _13449 = _13451;
                                }
                            }
                            _13141 = _5111 + (_13002 * _5205);
                        }
                        else
                        {
                            _13141 = _5111;
                        }
                        _13140 = _13141;
                    }
                    else
                    {
                        _13140 = _5111;
                    }
                    _13139 = _13140;
                }
                _13138 = _13139;
            }
            else
            {
                vec3 _13142;
                if (((i_sssH.w > 0.5) || ((_4749 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5514 = -_1621.SunLight.direction;
                    bvec3 _5515 = bvec3(_1611.Globals.hasSun != 0u);
                    vec3 _5524 = _1621.SunLight.color * _1621.SunLight.intensity;
                    bvec3 _5525 = bvec3(_1611.Globals.hasSun != 0u);
                    vec3 _12872;
                    do
                    {
                        float _11606 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11606 <= 0.001000000047497451305389404296875)
                        {
                            _12872 = _5111;
                            break;
                        }
                        float _11620 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11639 = clamp(min(clamp((dot(_12676, vec3(_5515.x ? _5514.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5515.y ? _5514.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5515.z ? _5514.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11620) / (1.0 + _11620), 0.0, 1.0), clamp(dot(_5111, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12678 * vec3(_5525.x ? _5524.x : vec3(1.0).x, _5525.y ? _5524.y : vec3(1.0).y, _5525.z ? _5524.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11620 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11647 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11639 * 2.0));
                        vec3 _11654 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11639 - 0.5) * 2.0));
                        bvec3 _11655 = bvec3(_11639 < 0.5);
                        vec3 _11656 = vec3(_11655.x ? _11647.x : _11654.x, _11655.y ? _11647.y : _11654.y, _11655.z ? _11647.z : _11654.z);
                        _12872 = mix(_5111, _5111 * (_11656 / vec3(max(dot(_11656, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11606));
                        break;
                    } while(false);
                    _13142 = _12872;
                }
                else
                {
                    _13142 = _5111;
                }
                _13138 = _13142;
            }
            _13137 = _13138;
        }
        else
        {
            _13137 = _5111;
        }
        vec3 _5553 = _13137 + i_emissive;
        vec3 _13258;
        if (_4756 == 1)
        {
            _13258 = _12678 + i_emissive;
        }
        else
        {
            vec3 _13259;
            if (_4756 == 2)
            {
                vec3 _5570 = -_1621.SunLight.direction;
                bvec3 _5571 = bvec3(_1611.Globals.hasSun != 0u);
                vec3 _5572 = vec3(_5571.x ? _5570.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5571.y ? _5570.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5571.z ? _5570.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5580 = _1621.SunLight.color * _1621.SunLight.intensity;
                bvec3 _5581 = bvec3(_1611.Globals.hasSun != 0u);
                float _11691 = clamp(dot(_12676, normalize(_4929 + _5572)), 0.0, 1.0);
                float _11709 = ((_11691 * _11691) * (-0.999997437000274658203125)) + 1.0;
                _13259 = _5553 + ((vec3(_5581.x ? _5580.x : vec3(1.0).x, _5581.y ? _5580.y : vec3(1.0).y, _5581.z ? _5580.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11709) * _11709, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12676, _4929), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12676, _5572), 0.0, 1.0));
            }
            else
            {
                vec3 _13260;
                if (_4756 == 3)
                {
                    vec3 _11730 = reflect(-_4929, _12676);
                    vec3 _11761 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11730.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11770 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11730.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11771 = bvec3(_11730.y >= 0.0);
                    vec3 _11779 = mix(vec3(0.07999999821186065673828125), _12678, vec3(0.85000002384185791015625));
                    _13260 = (_5553 * 0.3499999940395355224609375) + ((vec3(_11771.x ? _11761.x : _11770.x, _11771.y ? _11761.y : _11770.y, _11771.z ? _11761.z : _11770.z) * (_11779 + ((vec3(1.0) - _11779) * pow(clamp(1.0 - clamp(dot(_12676, _4929), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4958 * 0.75)));
                }
                else
                {
                    vec3 _13261;
                    if (_4756 == 4)
                    {
                        _13261 = (_12678 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12676, _4929), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13262;
                        if (_4756 == 5)
                        {
                            vec3 _5625 = -_1621.SunLight.direction;
                            bvec3 _5626 = bvec3(_1611.Globals.hasSun != 0u);
                            vec3 _5627 = vec3(_5626.x ? _5625.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5626.y ? _5625.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5626.z ? _5625.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5635 = _1621.SunLight.color * _1621.SunLight.intensity;
                            bvec3 _5636 = bvec3(_1611.Globals.hasSun != 0u);
                            vec3 _5637 = vec3(_5636.x ? _5635.x : vec3(1.0).x, _5636.y ? _5635.y : vec3(1.0).y, _5636.z ? _5635.z : vec3(1.0).z);
                            float _11833 = dot(_12676, _5627);
                            _13262 = ((((_12678 * _5637) * ((_11833 > 0.550000011920928955078125) ? 1.0 : ((_11833 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5637 * ((step(0.959999978542327880859375, clamp(dot(_12676, normalize(_4929 + _5627)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12676, _4929), 0.0, 1.0)) * 0.25)))) * _5923) + i_emissive;
                        }
                        else
                        {
                            vec3 _13263;
                            if (_4756 == 6)
                            {
                                vec3 _11882 = _12678 * 2.2000000476837158203125;
                                bvec3 _11883 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13263 = vec3(_11883.x ? i_emissive.x : _11882.x, _11883.y ? i_emissive.y : _11882.y, _11883.z ? i_emissive.z : _11882.z);
                            }
                            else
                            {
                                _13263 = _5553;
                            }
                            _13262 = _13263;
                        }
                        _13261 = _13262;
                    }
                    _13260 = _13261;
                }
                _13259 = _13260;
            }
            _13258 = _13259;
        }
        float _13275;
        if ((_4749 & 8388608u) != 0u)
        {
            _13275 = i_baseColor.w * _12675;
        }
        else
        {
            _13275 = i_baseColor.w;
        }
        vec3 _13273;
        if (_4761 > 0.0040000001899898052215576171875)
        {
            vec3 _5680 = -_1621.SunLight.direction;
            bvec3 _5681 = bvec3(_1611.Globals.hasSun != 0u);
            vec3 _5682 = vec3(_5681.x ? _5680.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5681.y ? _5680.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5681.z ? _5680.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5690 = _1621.SunLight.color * _1621.SunLight.intensity;
            bvec3 _5691 = bvec3(_1611.Globals.hasSun != 0u);
            float _11904 = clamp(dot(_12676, normalize(_4929 + _5682)), 0.0, 1.0);
            float _11922 = ((_11904 * _11904) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11943 = reflect(-_4929, _12676);
            vec3 _11974 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11943.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11983 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11943.y * (-2.5), 0.0, 1.0)));
            bvec3 _11984 = bvec3(_11943.y >= 0.0);
            _13273 = _13258 + ((((vec3(_5691.x ? _5690.x : vec3(1.0).x, _5691.y ? _5690.y : vec3(1.0).y, _5691.z ? _5690.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11922) * _11922, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12676, _4929), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12676, _5682), 0.0, 1.0)) + ((((vec3(_11984.x ? _11974.x : _11983.x, _11984.y ? _11974.y : _11983.y, _11984.z ? _11974.z : _11983.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12676, _4929), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4969, 5.0)))) * 0.550000011920928955078125)) * _4761);
        }
        else
        {
            _13273 = _13258;
        }
        vec3 _13276;
        float _13286;
        if (_4766 > 0.0040000001899898052215576171875)
        {
            float _5726 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4969, 5.0));
            vec3 _12014 = reflect(-_4929, _12676);
            vec3 _12045 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12014.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12054 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12014.y * (-2.5), 0.0, 1.0)));
            bvec3 _12055 = bvec3(_12014.y >= 0.0);
            vec3 _12063 = mix(vec3(0.07999999821186065673828125), mix(_12678, vec3(1.0), vec3(_5726)), vec3(0.85000002384185791015625));
            _13286 = mix(_13275, clamp((_5726 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4766);
            _13276 = mix(_13273, (((vec3(_12055.x ? _12045.x : _12054.x, _12055.y ? _12045.y : _12054.y, _12055.z ? _12045.z : _12054.z) * (_12063 + ((vec3(1.0) - _12063) * pow(clamp(1.0 - clamp(dot(_12676, _4929), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4958 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13273 * 0.3499999940395355224609375), vec3(_4766));
        }
        else
        {
            _13286 = _13275;
            _13276 = _13273;
        }
        vec3 _13278;
        if (i_fogParams.z > 0.0)
        {
            _13278 = mix(_13276, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13278 = _13276;
        }
        vec3 _13280;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13279;
            if (_1611.Globals.hasSun != 0u)
            {
                _13279 = mix(i_aerialColor.xyz, _1621.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4929, -_1621.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13279 = i_aerialColor.xyz;
            }
            _13280 = mix(_13278, _13279, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13280 = _13278;
        }
        if (_4756 == 1)
        {
            vec3 _12092 = clamp(_13280, vec3(0.0), vec3(1.0));
            _13289 = vec4(mix(pow((_12092 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12092 * vec3(0.077399380505084991455078125), step(_12092, vec3(0.040449999272823333740234375))), _13286);
            break;
        }
        uint _5872 = (_1611.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13282;
        do
        {
            if (_5872 == 1u)
            {
                vec3 _12137 = max(_13280, vec3(0.0));
                vec3 _12155 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12137), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12137), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12137)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12182 = _12155 * _12155;
                vec3 _12185 = _12182 * _12182;
                vec3 _12210 = (((((((_12185 * 15.5) * _12182) - ((_12185 * 40.1399993896484375) * _12155)) + (_12185 * 31.95999908447265625)) - ((_12182 * 6.868000030517578125) * _12155)) + (_12182 * 0.4298000037670135498046875)) + (_12155 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12168 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12210), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12210), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12210)), vec3(0.0), vec3(1.0));
                _13282 = mix(vec3(0.0), pow(max(_12168, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12168));
                break;
            }
            if (_5872 == 2u)
            {
                vec3 _13281;
                do
                {
                    vec3 _12223 = max(_13280, vec3(0.0));
                    vec3 _12213 = _12223;
                    float _12231 = min(_12213.x, min(_12213.y, _12213.z));
                    _12213 = _12223 - vec3((_12231 < 0.07999999821186065673828125) ? (_12231 - ((6.25 * _12231) * _12231)) : 0.039999999105930328369140625);
                    float _12246 = _12213.x;
                    float _12248 = _12213.y;
                    float _12250 = _12213.z;
                    float _12252 = max(_12246, max(_12248, _12250));
                    if (_12252 < 0.7599999904632568359375)
                    {
                        _13281 = _12213;
                        break;
                    }
                    float _12262 = 1.0 - (0.057599999010562896728515625 / (_12252 + (-0.519999980926513671875)));
                    vec3 _12266 = _12213;
                    vec3 _12267 = _12266 * (_12262 / _12252);
                    _12213 = _12267;
                    _13281 = mix(_12267, vec3(_12262), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12252 - _12262)) + 1.0))));
                    break;
                } while(false);
                _13282 = _13281;
                break;
            }
            _13282 = clamp((_13280 * ((_13280 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13280 * ((_13280 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13289 = vec4(_13282, _13286);
        break;
    } while(false);
    _entryPointOutput = _13289;
}

