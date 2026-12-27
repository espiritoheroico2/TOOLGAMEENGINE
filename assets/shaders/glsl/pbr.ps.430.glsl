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
} _784;

layout(binding = 7, std140) uniform PointShadowCB
{
    uint pointShadowCount;
    uint _pointShadowPad0;
    uint _pointShadowPad1;
    uint _pointShadowPad2;
    layout(row_major) PointShadowLight PointShadows[4];
} _1295;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1631;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1641;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1694;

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
} _1911;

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
    vec4 _13640;
    do
    {
        vec2 _4893 = vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0);
        vec2 _4901 = (i_uv * _4893) + i_uvXform.zw;
        vec3 _4904 = dFdx(i_worldPos);
        vec3 _4907 = dFdy(i_worldPos);
        vec2 _4637 = dFdx(_4901);
        vec2 _4638 = dFdy(_4901);
        uint _4918 = uint(max(i_texInfo.z, 0.0));
        int _4925 = int((_4918 >> 1u) & 15u);
        float _4930 = float((_4918 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4935 = float((_4918 >> 12u) & 127u) * 0.0078740157186985015869140625;
        uint _4954 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _13025;
        vec2 _13026;
        vec3 _13029;
        if ((_4918 & 1u) != 0u)
        {
            vec2 _13023;
            if ((_4954 & 128u) != 0u)
            {
                vec2 _6091 = min(i_uvXform.zw, i_uvXform.zw + _4893) * i_texInfo.xy;
                vec2 _6074 = _6091;
                vec2 _6098 = max(i_uvXform.zw, i_uvXform.zw + _4893) * i_texInfo.xy;
                vec2 _6075 = _6098;
                vec2 _6076 = max(abs(_4637), abs(_4638)) * i_texInfo.xy;
                float _6111 = max(max(_6076.x, _6076.y), 9.9999999747524270787835121154785e-07);
                float _6134 = clamp(exp2(ceil(log2(_6111))), 1.0, max(1.0, exp2(floor(log2(max(min(_6075.x - _6074.x, _6075.y - _6074.y), 1.0)))) * 0.5));
                float _6138 = min(1.0, _6134 / _6111);
                vec2 _6170 = (_6091 + _6098) * 0.5;
                _4637 *= _6138;
                _4638 *= _6138;
                _13023 = clamp(_4901 * i_texInfo.xy, min((ceil((_6091 / vec2(_6134)) - vec2(0.001000000047497451305389404296875)) + vec2(0.5)) * _6134, _6170), max((floor((_6098 / vec2(_6134)) + vec2(0.001000000047497451305389404296875)) - vec2(0.5)) * _6134, _6170)) / i_texInfo.xy;
            }
            else
            {
                _13023 = _4901;
            }
            vec4 _4982 = textureGrad(AlbedoMap, _13023, _4637, _4638);
            vec4 _4657 = _4982;
            _13029 = i_baseColor.xyz * _4982.xyz;
            _13026 = _13023;
            _13025 = _4657.w;
        }
        else
        {
            _13029 = i_baseColor.xyz;
            _13026 = _4901;
            _13025 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _13025) < i_normalInfo.y))
        {
            discard;
        }
        float _5009 = float(_4954 & 1u);
        uint _5012 = (_4954 >> 1u) & 63u;
        vec3 _5015 = normalize(i_normal);
        vec3 _13027;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _5026 = textureGrad(NormalMap, _13026, _4637, _4638);
            vec4 _4663 = _5026;
            vec2 _5031 = (_5026.xy * 2.0) - vec2(1.0);
            vec2 _4664 = _5031;
            vec3 _4666 = vec3(_4664.x, -_4664.y, (_4663.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_5031, _5031))) : ((_4663.z * 2.0) - 1.0));
            vec3 _5055 = cross(_4907, _5015);
            vec3 _5058 = cross(_5015, _4904);
            vec3 _5067 = (_5055 * _4637.x) + (_5058 * _4638.x);
            vec3 _5076 = (_5055 * _4637.y) + (_5058 * _4638.y);
            float _5085 = inversesqrt(max(max(dot(_5067, _5067), dot(_5076, _5076)), 9.9999999600419720025001879548654e-13));
            _13027 = normalize(mix(_5015, normalize(((_5067 * (_4666.x * _5085)) + (_5076 * (_4666.y * _5085))) + (_5015 * _4666.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _13027 = _5015;
        }
        vec3 _5117 = normalize(i_toCam);
        vec3 _5124 = dFdx(_13027);
        vec3 _5126 = dFdy(_13027);
        float _5146 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_5124, _5124) + dot(_5126, _5126))), 0.0, 1.0)), 0.04500000178813934326171875);
        uvec2 _6185 = uvec2(textureSize(AoMap, 0));
        vec4 _6223 = texelFetch(AoMap, ivec3(min(ivec2(gl_FragCoord.xy), (ivec2(int(_6185.x), int(_6185.y)) - ivec2(1))), 0).xy, 0);
        float _6224 = _6223.x;
        float _5157 = max(dot(_13027, _5117), 9.9999997473787516355514526367188e-05);
        vec3 _5161 = mix(vec3(0.039999999105930328369140625), _13029, vec3(i_material.x));
        vec2 _6241 = (clamp(vec2(clamp(_5157, 0.0, 1.0), clamp(_5146, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _6243 = ivec2(_6241);
        ivec2 _6227 = _6243;
        ivec2 _6247 = min((_6243 + ivec2(1)), ivec2(31));
        ivec2 _6228 = _6247;
        vec2 _6229 = _6241 - vec2(_6243);
        vec2 _4681 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_6243, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_6228.x, _6227.y, 0).xy, 0).xy), vec2(_6229.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_6227.x, _6228.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_6247, 0).xy, 0).xy), vec2(_6229.x)), vec2(_6229.y));
        vec3 _5173 = (_5161 * _4681.x) + vec3(_4681.y);
        float _5181 = 1.0 - clamp(_4681.x + _4681.y, 0.0, 1.0);
        vec3 _5188 = _5161 + ((vec3(1.0) - _5161) * vec3(0.0476190485060214996337890625));
        vec3 _5203 = _5173 + (((_5173 * _5188) * _5181) / max(vec3(1.0) - (_5188 * _5181), vec3(9.9999997473787516355514526367188e-05)));
        float _6334 = _5146 * _5146;
        float _6337 = clamp(1.0 - _6334, 0.0, 1.0);
        vec4 _5245 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4693 = _5245;
        vec3 _4695 = _13027;
        vec3 _6428 = (((((((_1911.Ibl.sh[0].xyz + (_1911.Ibl.sh[1].xyz * _4695.y)) + (_1911.Ibl.sh[2].xyz * _4695.z)) + (_1911.Ibl.sh[3].xyz * _4695.x)) + (_1911.Ibl.sh[4].xyz * (_4695.x * _4695.y))) + (_1911.Ibl.sh[5].xyz * (_4695.y * _4695.z))) + (_1911.Ibl.sh[6].xyz * (((3.0 * _4695.z) * _4695.z) - 1.0))) + (_1911.Ibl.sh[7].xyz * (_4695.x * _4695.z))) + (_1911.Ibl.sh[8].xyz * ((_4695.x * _4695.x) - (_4695.y * _4695.y)));
        vec3 _4697 = normalize(mix(_13027, (_13027 * (2.0 * dot(_13027, _5117))) - _5117, vec3(_6337 * (sqrt(_6337) + _6334))));
        vec3 _6515 = (((((((_1911.Ibl.sh[0].xyz + (_1911.Ibl.sh[1].xyz * _4697.y)) + (_1911.Ibl.sh[2].xyz * _4697.z)) + (_1911.Ibl.sh[3].xyz * _4697.x)) + (_1911.Ibl.sh[4].xyz * (_4697.x * _4697.y))) + (_1911.Ibl.sh[5].xyz * (_4697.y * _4697.z))) + (_1911.Ibl.sh[6].xyz * (((3.0 * _4697.z) * _4697.z) - 1.0))) + (_1911.Ibl.sh[7].xyz * (_4697.x * _4697.z))) + (_1911.Ibl.sh[8].xyz * ((_4697.x * _4697.x) - (_4697.y * _4697.y)));
        vec3 _13138;
        if (_1631.Globals.hasSun != 0u)
        {
            vec3 _13030;
            do
            {
                float _6807 = clamp(dot(_13027, -_1641.SunLight.direction), 0.0, 1.0);
                if (_6807 <= 0.0)
                {
                    _13030 = vec3(0.0);
                    break;
                }
                vec3 _6816 = normalize(_5117 - _1641.SunLight.direction);
                float _6822 = max(dot(_13027, _5117), 9.9999997473787516355514526367188e-05);
                float _6827 = clamp(dot(_13027, _6816), 0.0, 1.0);
                vec3 _6838 = mix(vec3(0.039999999105930328369140625), _13029, vec3(i_material.x));
                float _6882 = clamp(1.0 - clamp(dot(_5117, _6816), 0.0, 1.0), 0.0, 1.0);
                float _6885 = _6882 * _6882;
                vec3 _6896 = _6838 + ((vec3(1.0) - _6838) * ((_6885 * _6885) * _6882));
                float _6904 = max(_5146, 0.04500000178813934326171875);
                float _6907 = _6904 * _6904;
                float _6910 = _6907 * _6907;
                float _6918 = max(((_6827 * _6827) * (_6910 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6932 = max(_5146, 0.04500000178813934326171875);
                float _6939 = ((_6932 * _6932) * _6932) * _6932;
                _13030 = ((((((vec3(1.0) - _6896) * (1.0 - i_material.x)) * _13029) * vec3(0.3183098733425140380859375)) + (_6896 * ((_6910 / ((3.1415927410125732421875 * _6918) * _6918)) * (0.5 / max((_6807 * sqrt(((_6822 * _6822) * (1.0 - _6939)) + _6939)) + (_6822 * sqrt(((_6807 * _6807) * (1.0 - _6939)) + _6939)), 9.9999997473787516355514526367188e-06))))) * (_1641.SunLight.color * _1641.SunLight.intensity)) * _6807;
                break;
            } while(false);
            vec3 _13109;
            if ((_5009 > 0.5) && any(greaterThan(_13030, vec3(0.0))))
            {
                float _13084;
                do
                {
                    if (i_sunFromRt > 1.5)
                    {
                        _13084 = 1.0;
                        break;
                    }
                    if (i_sunFromRt > 0.5)
                    {
                        _13084 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _13083;
                    do
                    {
                        uint _13031;
                        _13031 = 0u;
                        uint _7034;
                        for (; (_13031 < _784.Csm.cascadeCount) && (i_viewDepth > _784.Csm.cascades[_13031].splitFar); _13031 = _7034)
                        {
                            _7034 = _13031 + uint(1);
                        }
                        if (_13031 >= _784.Csm.cascadeCount)
                        {
                            _13083 = 1.0;
                            break;
                        }
                        float _13051;
                        do
                        {
                            vec4 _7168 = vec4(i_worldPos + (_13027 * (_784.Csm.normalBias * _784.Csm.cascades[_13031].texelWorldSize)), 1.0) * _784.Csm.cascades[_13031].viewProj;
                            vec3 _7109 = _7168.xyz;
                            if (any(greaterThan(abs(_7168.xy), vec2(1.0))) || (_7109.z > 1.0))
                            {
                                _13051 = 1.0;
                                break;
                            }
                            float _7188 = _7109.z - (_784.Csm.depthBias / _784.Csm.cascades[_13031].depthRange);
                            vec2 _7201 = vec2((_7109.x * 0.5) + 0.5, 0.5 - (_7109.y * 0.5)) * _784.Csm.shadowMapSize;
                            int _7204 = int(_784.Csm.shadowMapSize) - 1;
                            vec2 _7207 = _7201 - vec2(0.5);
                            float _13042;
                            if (_784.Csm.pcfTaps >= 9u)
                            {
                                vec2 _7215 = floor(_7201);
                                vec2 _7117 = _7207 - _7215;
                                float _7118[3] = float[]((0.5 * (0.5 - _7117.x)) * (0.5 - _7117.x), 0.75 - (_7117.x * _7117.x), (0.5 * (0.5 + _7117.x)) * (0.5 + _7117.x));
                                float _7119[3] = float[]((0.5 * (0.5 - _7117.y)) * (0.5 - _7117.y), 0.75 - (_7117.y * _7117.y), (0.5 * (0.5 + _7117.y)) * (0.5 + _7117.y));
                                ivec2 _7285 = clamp(ivec2(_7215) + ivec2(-1), ivec2(0), ivec2(_7204));
                                float _13047;
                                do
                                {
                                    if (_13031 == 0u)
                                    {
                                        _13047 = texelFetch(CsmMap0, ivec3(_7285, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 1u)
                                    {
                                        _13047 = texelFetch(CsmMap1, ivec3(_7285, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 2u)
                                    {
                                        _13047 = texelFetch(CsmMap2, ivec3(_7285, 0).xy, 0).x;
                                        break;
                                    }
                                    _13047 = texelFetch(CsmMap3, ivec3(_7285, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19276 = clamp(ivec2(_7215) + ivec2(0, -1), ivec2(0), ivec2(_7204));
                                float _19337;
                                do
                                {
                                    if (_13031 == 0u)
                                    {
                                        _19337 = texelFetch(CsmMap0, ivec3(_19276, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 1u)
                                    {
                                        _19337 = texelFetch(CsmMap1, ivec3(_19276, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 2u)
                                    {
                                        _19337 = texelFetch(CsmMap2, ivec3(_19276, 0).xy, 0).x;
                                        break;
                                    }
                                    _19337 = texelFetch(CsmMap3, ivec3(_19276, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19356 = clamp(ivec2(_7215) + ivec2(1, -1), ivec2(0), ivec2(_7204));
                                float _19417;
                                do
                                {
                                    if (_13031 == 0u)
                                    {
                                        _19417 = texelFetch(CsmMap0, ivec3(_19356, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 1u)
                                    {
                                        _19417 = texelFetch(CsmMap1, ivec3(_19356, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 2u)
                                    {
                                        _19417 = texelFetch(CsmMap2, ivec3(_19356, 0).xy, 0).x;
                                        break;
                                    }
                                    _19417 = texelFetch(CsmMap3, ivec3(_19356, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19440 = clamp(ivec2(_7215) + ivec2(-1, 0), ivec2(0), ivec2(_7204));
                                float _19501;
                                do
                                {
                                    if (_13031 == 0u)
                                    {
                                        _19501 = texelFetch(CsmMap0, ivec3(_19440, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 1u)
                                    {
                                        _19501 = texelFetch(CsmMap1, ivec3(_19440, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 2u)
                                    {
                                        _19501 = texelFetch(CsmMap2, ivec3(_19440, 0).xy, 0).x;
                                        break;
                                    }
                                    _19501 = texelFetch(CsmMap3, ivec3(_19440, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19518 = clamp(ivec2(_7215), ivec2(0), ivec2(_7204));
                                float _19579;
                                do
                                {
                                    if (_13031 == 0u)
                                    {
                                        _19579 = texelFetch(CsmMap0, ivec3(_19518, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 1u)
                                    {
                                        _19579 = texelFetch(CsmMap1, ivec3(_19518, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 2u)
                                    {
                                        _19579 = texelFetch(CsmMap2, ivec3(_19518, 0).xy, 0).x;
                                        break;
                                    }
                                    _19579 = texelFetch(CsmMap3, ivec3(_19518, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19596 = clamp(ivec2(_7215) + ivec2(1, 0), ivec2(0), ivec2(_7204));
                                float _19657;
                                do
                                {
                                    if (_13031 == 0u)
                                    {
                                        _19657 = texelFetch(CsmMap0, ivec3(_19596, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 1u)
                                    {
                                        _19657 = texelFetch(CsmMap1, ivec3(_19596, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 2u)
                                    {
                                        _19657 = texelFetch(CsmMap2, ivec3(_19596, 0).xy, 0).x;
                                        break;
                                    }
                                    _19657 = texelFetch(CsmMap3, ivec3(_19596, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19683 = clamp(ivec2(_7215) + ivec2(-1, 1), ivec2(0), ivec2(_7204));
                                float _19744;
                                do
                                {
                                    if (_13031 == 0u)
                                    {
                                        _19744 = texelFetch(CsmMap0, ivec3(_19683, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 1u)
                                    {
                                        _19744 = texelFetch(CsmMap1, ivec3(_19683, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 2u)
                                    {
                                        _19744 = texelFetch(CsmMap2, ivec3(_19683, 0).xy, 0).x;
                                        break;
                                    }
                                    _19744 = texelFetch(CsmMap3, ivec3(_19683, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19761 = clamp(ivec2(_7215) + ivec2(0, 1), ivec2(0), ivec2(_7204));
                                float _19822;
                                do
                                {
                                    if (_13031 == 0u)
                                    {
                                        _19822 = texelFetch(CsmMap0, ivec3(_19761, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 1u)
                                    {
                                        _19822 = texelFetch(CsmMap1, ivec3(_19761, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 2u)
                                    {
                                        _19822 = texelFetch(CsmMap2, ivec3(_19761, 0).xy, 0).x;
                                        break;
                                    }
                                    _19822 = texelFetch(CsmMap3, ivec3(_19761, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19839 = clamp(ivec2(_7215) + ivec2(1), ivec2(0), ivec2(_7204));
                                float _19900;
                                do
                                {
                                    if (_13031 == 0u)
                                    {
                                        _19900 = texelFetch(CsmMap0, ivec3(_19839, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 1u)
                                    {
                                        _19900 = texelFetch(CsmMap1, ivec3(_19839, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13031 == 2u)
                                    {
                                        _19900 = texelFetch(CsmMap2, ivec3(_19839, 0).xy, 0).x;
                                        break;
                                    }
                                    _19900 = texelFetch(CsmMap3, ivec3(_19839, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19904 = (((((((((_7118[0] * _7119[0]) * float(_7188 <= _13047)) + ((_7118[1] * _7119[0]) * float(_7188 <= _19337))) + ((_7118[2] * _7119[0]) * float(_7188 <= _19417))) + ((_7118[0] * _7119[1]) * float(_7188 <= _19501))) + ((_7118[1] * _7119[1]) * float(_7188 <= _19579))) + ((_7118[2] * _7119[1]) * float(_7188 <= _19657))) + ((_7118[0] * _7119[2]) * float(_7188 <= _19744))) + ((_7118[1] * _7119[2]) * float(_7188 <= _19822))) + ((_7118[2] * _7119[2]) * float(_7188 <= _19900));
                                _13042 = _19904;
                            }
                            else
                            {
                                float _13044;
                                if (_784.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7316 = floor(_7207);
                                    vec2 _7126 = _7207 - _7316;
                                    ivec2 _7338 = clamp(ivec2(_7316), ivec2(0), ivec2(_7204));
                                    float _13036;
                                    do
                                    {
                                        if (_13031 == 0u)
                                        {
                                            _13036 = texelFetch(CsmMap0, ivec3(_7338, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 1u)
                                        {
                                            _13036 = texelFetch(CsmMap1, ivec3(_7338, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 2u)
                                        {
                                            _13036 = texelFetch(CsmMap2, ivec3(_7338, 0).xy, 0).x;
                                            break;
                                        }
                                        _13036 = texelFetch(CsmMap3, ivec3(_7338, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19920 = clamp(ivec2(_7316) + ivec2(1, 0), ivec2(0), ivec2(_7204));
                                    float _19991;
                                    do
                                    {
                                        if (_13031 == 0u)
                                        {
                                            _19991 = texelFetch(CsmMap0, ivec3(_19920, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 1u)
                                        {
                                            _19991 = texelFetch(CsmMap1, ivec3(_19920, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 2u)
                                        {
                                            _19991 = texelFetch(CsmMap2, ivec3(_19920, 0).xy, 0).x;
                                            break;
                                        }
                                        _19991 = texelFetch(CsmMap3, ivec3(_19920, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _20012 = clamp(ivec2(_7316) + ivec2(0, 1), ivec2(0), ivec2(_7204));
                                    float _20083;
                                    do
                                    {
                                        if (_13031 == 0u)
                                        {
                                            _20083 = texelFetch(CsmMap0, ivec3(_20012, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 1u)
                                        {
                                            _20083 = texelFetch(CsmMap1, ivec3(_20012, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 2u)
                                        {
                                            _20083 = texelFetch(CsmMap2, ivec3(_20012, 0).xy, 0).x;
                                            break;
                                        }
                                        _20083 = texelFetch(CsmMap3, ivec3(_20012, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _20098 = clamp(ivec2(_7316) + ivec2(1), ivec2(0), ivec2(_7204));
                                    float _20169;
                                    do
                                    {
                                        if (_13031 == 0u)
                                        {
                                            _20169 = texelFetch(CsmMap0, ivec3(_20098, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 1u)
                                        {
                                            _20169 = texelFetch(CsmMap1, ivec3(_20098, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 2u)
                                        {
                                            _20169 = texelFetch(CsmMap2, ivec3(_20098, 0).xy, 0).x;
                                            break;
                                        }
                                        _20169 = texelFetch(CsmMap3, ivec3(_20098, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _13044 = (((((1.0 - _7126.x) * (1.0 - _7126.y)) * float(_7188 <= _13036)) + ((_7126.x * (1.0 - _7126.y)) * float(_7188 <= _19991))) + (((1.0 - _7126.x) * _7126.y) * float(_7188 <= _20083))) + ((_7126.x * _7126.y) * float(_7188 <= _20169));
                                }
                                else
                                {
                                    ivec2 _7380 = clamp(ivec2(floor(_7201)), ivec2(0), ivec2(_7204));
                                    float _13032;
                                    do
                                    {
                                        if (_13031 == 0u)
                                        {
                                            _13032 = texelFetch(CsmMap0, ivec3(_7380, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 1u)
                                        {
                                            _13032 = texelFetch(CsmMap1, ivec3(_7380, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13031 == 2u)
                                        {
                                            _13032 = texelFetch(CsmMap2, ivec3(_7380, 0).xy, 0).x;
                                            break;
                                        }
                                        _13032 = texelFetch(CsmMap3, ivec3(_7380, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _13044 = float(_7188 <= _13032);
                                }
                                _13042 = _13044;
                            }
                            _13051 = _13042;
                            break;
                        } while(false);
                        float _7067 = _784.Csm.blendFraction * (_784.Csm.cascades[_13031].splitFar - _784.Csm.cascades[_13031].splitNear);
                        float _13082;
                        if ((((_13031 + 1u) < _784.Csm.cascadeCount) && (_7067 > 0.0)) && (i_viewDepth > (_784.Csm.cascades[_13031].splitFar - _7067)))
                        {
                            uint _7095 = _13031 + 1u;
                            float _13081;
                            do
                            {
                                vec4 _7668 = vec4(i_worldPos + (_13027 * (_784.Csm.normalBias * _784.Csm.cascades[_7095].texelWorldSize)), 1.0) * _784.Csm.cascades[_7095].viewProj;
                                vec3 _7609 = _7668.xyz;
                                if (any(greaterThan(abs(_7668.xy), vec2(1.0))) || (_7609.z > 1.0))
                                {
                                    _13081 = 1.0;
                                    break;
                                }
                                float _7688 = _7609.z - (_784.Csm.depthBias / _784.Csm.cascades[_7095].depthRange);
                                vec2 _7701 = vec2((_7609.x * 0.5) + 0.5, 0.5 - (_7609.y * 0.5)) * _784.Csm.shadowMapSize;
                                int _7704 = int(_784.Csm.shadowMapSize) - 1;
                                vec2 _7707 = _7701 - vec2(0.5);
                                float _13072;
                                if (_784.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7715 = floor(_7701);
                                    vec2 _7617 = _7707 - _7715;
                                    float _7618[3] = float[]((0.5 * (0.5 - _7617.x)) * (0.5 - _7617.x), 0.75 - (_7617.x * _7617.x), (0.5 * (0.5 + _7617.x)) * (0.5 + _7617.x));
                                    float _7619[3] = float[]((0.5 * (0.5 - _7617.y)) * (0.5 - _7617.y), 0.75 - (_7617.y * _7617.y), (0.5 * (0.5 + _7617.y)) * (0.5 + _7617.y));
                                    ivec2 _7785 = clamp(ivec2(_7715) + ivec2(-1), ivec2(0), ivec2(_7704));
                                    float _13077;
                                    do
                                    {
                                        if (_7095 == 0u)
                                        {
                                            _13077 = texelFetch(CsmMap0, ivec3(_7785, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 1u)
                                        {
                                            _13077 = texelFetch(CsmMap1, ivec3(_7785, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 2u)
                                        {
                                            _13077 = texelFetch(CsmMap2, ivec3(_7785, 0).xy, 0).x;
                                            break;
                                        }
                                        _13077 = texelFetch(CsmMap3, ivec3(_7785, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18361 = clamp(ivec2(_7715) + ivec2(0, -1), ivec2(0), ivec2(_7704));
                                    float _18422;
                                    do
                                    {
                                        if (_7095 == 0u)
                                        {
                                            _18422 = texelFetch(CsmMap0, ivec3(_18361, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 1u)
                                        {
                                            _18422 = texelFetch(CsmMap1, ivec3(_18361, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 2u)
                                        {
                                            _18422 = texelFetch(CsmMap2, ivec3(_18361, 0).xy, 0).x;
                                            break;
                                        }
                                        _18422 = texelFetch(CsmMap3, ivec3(_18361, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18441 = clamp(ivec2(_7715) + ivec2(1, -1), ivec2(0), ivec2(_7704));
                                    float _18502;
                                    do
                                    {
                                        if (_7095 == 0u)
                                        {
                                            _18502 = texelFetch(CsmMap0, ivec3(_18441, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 1u)
                                        {
                                            _18502 = texelFetch(CsmMap1, ivec3(_18441, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 2u)
                                        {
                                            _18502 = texelFetch(CsmMap2, ivec3(_18441, 0).xy, 0).x;
                                            break;
                                        }
                                        _18502 = texelFetch(CsmMap3, ivec3(_18441, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18525 = clamp(ivec2(_7715) + ivec2(-1, 0), ivec2(0), ivec2(_7704));
                                    float _18586;
                                    do
                                    {
                                        if (_7095 == 0u)
                                        {
                                            _18586 = texelFetch(CsmMap0, ivec3(_18525, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 1u)
                                        {
                                            _18586 = texelFetch(CsmMap1, ivec3(_18525, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 2u)
                                        {
                                            _18586 = texelFetch(CsmMap2, ivec3(_18525, 0).xy, 0).x;
                                            break;
                                        }
                                        _18586 = texelFetch(CsmMap3, ivec3(_18525, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18603 = clamp(ivec2(_7715), ivec2(0), ivec2(_7704));
                                    float _18664;
                                    do
                                    {
                                        if (_7095 == 0u)
                                        {
                                            _18664 = texelFetch(CsmMap0, ivec3(_18603, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 1u)
                                        {
                                            _18664 = texelFetch(CsmMap1, ivec3(_18603, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 2u)
                                        {
                                            _18664 = texelFetch(CsmMap2, ivec3(_18603, 0).xy, 0).x;
                                            break;
                                        }
                                        _18664 = texelFetch(CsmMap3, ivec3(_18603, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18681 = clamp(ivec2(_7715) + ivec2(1, 0), ivec2(0), ivec2(_7704));
                                    float _18742;
                                    do
                                    {
                                        if (_7095 == 0u)
                                        {
                                            _18742 = texelFetch(CsmMap0, ivec3(_18681, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 1u)
                                        {
                                            _18742 = texelFetch(CsmMap1, ivec3(_18681, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 2u)
                                        {
                                            _18742 = texelFetch(CsmMap2, ivec3(_18681, 0).xy, 0).x;
                                            break;
                                        }
                                        _18742 = texelFetch(CsmMap3, ivec3(_18681, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18768 = clamp(ivec2(_7715) + ivec2(-1, 1), ivec2(0), ivec2(_7704));
                                    float _18829;
                                    do
                                    {
                                        if (_7095 == 0u)
                                        {
                                            _18829 = texelFetch(CsmMap0, ivec3(_18768, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 1u)
                                        {
                                            _18829 = texelFetch(CsmMap1, ivec3(_18768, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 2u)
                                        {
                                            _18829 = texelFetch(CsmMap2, ivec3(_18768, 0).xy, 0).x;
                                            break;
                                        }
                                        _18829 = texelFetch(CsmMap3, ivec3(_18768, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18846 = clamp(ivec2(_7715) + ivec2(0, 1), ivec2(0), ivec2(_7704));
                                    float _18907;
                                    do
                                    {
                                        if (_7095 == 0u)
                                        {
                                            _18907 = texelFetch(CsmMap0, ivec3(_18846, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 1u)
                                        {
                                            _18907 = texelFetch(CsmMap1, ivec3(_18846, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 2u)
                                        {
                                            _18907 = texelFetch(CsmMap2, ivec3(_18846, 0).xy, 0).x;
                                            break;
                                        }
                                        _18907 = texelFetch(CsmMap3, ivec3(_18846, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18924 = clamp(ivec2(_7715) + ivec2(1), ivec2(0), ivec2(_7704));
                                    float _18985;
                                    do
                                    {
                                        if (_7095 == 0u)
                                        {
                                            _18985 = texelFetch(CsmMap0, ivec3(_18924, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 1u)
                                        {
                                            _18985 = texelFetch(CsmMap1, ivec3(_18924, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7095 == 2u)
                                        {
                                            _18985 = texelFetch(CsmMap2, ivec3(_18924, 0).xy, 0).x;
                                            break;
                                        }
                                        _18985 = texelFetch(CsmMap3, ivec3(_18924, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18989 = (((((((((_7618[0] * _7619[0]) * float(_7688 <= _13077)) + ((_7618[1] * _7619[0]) * float(_7688 <= _18422))) + ((_7618[2] * _7619[0]) * float(_7688 <= _18502))) + ((_7618[0] * _7619[1]) * float(_7688 <= _18586))) + ((_7618[1] * _7619[1]) * float(_7688 <= _18664))) + ((_7618[2] * _7619[1]) * float(_7688 <= _18742))) + ((_7618[0] * _7619[2]) * float(_7688 <= _18829))) + ((_7618[1] * _7619[2]) * float(_7688 <= _18907))) + ((_7618[2] * _7619[2]) * float(_7688 <= _18985));
                                    _13072 = _18989;
                                }
                                else
                                {
                                    float _13074;
                                    if (_784.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7816 = floor(_7707);
                                        vec2 _7626 = _7707 - _7816;
                                        ivec2 _7838 = clamp(ivec2(_7816), ivec2(0), ivec2(_7704));
                                        float _13066;
                                        do
                                        {
                                            if (_7095 == 0u)
                                            {
                                                _13066 = texelFetch(CsmMap0, ivec3(_7838, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 1u)
                                            {
                                                _13066 = texelFetch(CsmMap1, ivec3(_7838, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 2u)
                                            {
                                                _13066 = texelFetch(CsmMap2, ivec3(_7838, 0).xy, 0).x;
                                                break;
                                            }
                                            _13066 = texelFetch(CsmMap3, ivec3(_7838, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19005 = clamp(ivec2(_7816) + ivec2(1, 0), ivec2(0), ivec2(_7704));
                                        float _19076;
                                        do
                                        {
                                            if (_7095 == 0u)
                                            {
                                                _19076 = texelFetch(CsmMap0, ivec3(_19005, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 1u)
                                            {
                                                _19076 = texelFetch(CsmMap1, ivec3(_19005, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 2u)
                                            {
                                                _19076 = texelFetch(CsmMap2, ivec3(_19005, 0).xy, 0).x;
                                                break;
                                            }
                                            _19076 = texelFetch(CsmMap3, ivec3(_19005, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19097 = clamp(ivec2(_7816) + ivec2(0, 1), ivec2(0), ivec2(_7704));
                                        float _19168;
                                        do
                                        {
                                            if (_7095 == 0u)
                                            {
                                                _19168 = texelFetch(CsmMap0, ivec3(_19097, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 1u)
                                            {
                                                _19168 = texelFetch(CsmMap1, ivec3(_19097, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 2u)
                                            {
                                                _19168 = texelFetch(CsmMap2, ivec3(_19097, 0).xy, 0).x;
                                                break;
                                            }
                                            _19168 = texelFetch(CsmMap3, ivec3(_19097, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19183 = clamp(ivec2(_7816) + ivec2(1), ivec2(0), ivec2(_7704));
                                        float _19254;
                                        do
                                        {
                                            if (_7095 == 0u)
                                            {
                                                _19254 = texelFetch(CsmMap0, ivec3(_19183, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 1u)
                                            {
                                                _19254 = texelFetch(CsmMap1, ivec3(_19183, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 2u)
                                            {
                                                _19254 = texelFetch(CsmMap2, ivec3(_19183, 0).xy, 0).x;
                                                break;
                                            }
                                            _19254 = texelFetch(CsmMap3, ivec3(_19183, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _13074 = (((((1.0 - _7626.x) * (1.0 - _7626.y)) * float(_7688 <= _13066)) + ((_7626.x * (1.0 - _7626.y)) * float(_7688 <= _19076))) + (((1.0 - _7626.x) * _7626.y) * float(_7688 <= _19168))) + ((_7626.x * _7626.y) * float(_7688 <= _19254));
                                    }
                                    else
                                    {
                                        ivec2 _7880 = clamp(ivec2(floor(_7701)), ivec2(0), ivec2(_7704));
                                        float _13062;
                                        do
                                        {
                                            if (_7095 == 0u)
                                            {
                                                _13062 = texelFetch(CsmMap0, ivec3(_7880, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 1u)
                                            {
                                                _13062 = texelFetch(CsmMap1, ivec3(_7880, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7095 == 2u)
                                            {
                                                _13062 = texelFetch(CsmMap2, ivec3(_7880, 0).xy, 0).x;
                                                break;
                                            }
                                            _13062 = texelFetch(CsmMap3, ivec3(_7880, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _13074 = float(_7688 <= _13062);
                                    }
                                    _13072 = _13074;
                                }
                                _13081 = _13072;
                                break;
                            } while(false);
                            _13082 = mix(_13051, _13081, clamp((i_viewDepth - (_784.Csm.cascades[_13031].splitFar - _7067)) / _7067, 0.0, 1.0));
                        }
                        else
                        {
                            _13082 = _13051;
                        }
                        _13083 = _13082;
                        break;
                    } while(false);
                    _13084 = _13083;
                    break;
                } while(false);
                _13109 = _13030 * _13084;
            }
            else
            {
                _13109 = _13030;
            }
            _13138 = _13109;
        }
        else
        {
            _13138 = vec3(0.0);
        }
        uvec3 _8109 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1694.ClusterGridData.tileSizePx)), uvec2(_1694.ClusterGridData.gridX - 1u, _1694.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1694.ClusterGridData.zNear)) * _1694.ClusterGridData.sliceScale) + _1694.ClusterGridData.sliceBias), 0.0, float(_1694.ClusterGridData.gridZ - 1u))));
        uint _8175 = (_8109.x + (_8109.y * _1694.ClusterGridData.gridX)) + ((_8109.z * _1694.ClusterGridData.gridX) * _1694.ClusterGridData.gridY);
        vec3 _13137;
        _13137 = _13138;
        mat4 _12703[6];
        mat4 _12723[6];
        vec3 _13732;
        for (uint _13136 = 0u; _13136 < LightGrid_1._data[_8175].count; _13137 = _13732, _13136++)
        {
            uint _6656 = LightGrid_1._data[_8175].offset + _13136;
            if (LightIndexList_1._data[_6656] < _1694.ClusterGridData.numPointLights)
            {
                vec3 _8190 = PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].position - i_worldPos;
                float _8192 = length(_8190);
                vec3 _8197 = _8190 / vec3(max(_8192, 9.9999997473787516355514526367188e-05));
                float _8219 = _8192 / PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].radius;
                float _8222 = _8219 * _8219;
                float _8227 = clamp(1.0 - (_8222 * _8222), 0.0, 1.0);
                vec3 _13674;
                do
                {
                    float _8262 = clamp(dot(_13027, _8197), 0.0, 1.0);
                    if (_8262 <= 0.0)
                    {
                        _13674 = vec3(0.0);
                        break;
                    }
                    vec3 _8271 = normalize(_5117 + _8197);
                    float _8277 = max(dot(_13027, _5117), 9.9999997473787516355514526367188e-05);
                    float _8282 = clamp(dot(_13027, _8271), 0.0, 1.0);
                    vec3 _8293 = mix(vec3(0.039999999105930328369140625), _13029, vec3(i_material.x));
                    float _8337 = clamp(1.0 - clamp(dot(_5117, _8271), 0.0, 1.0), 0.0, 1.0);
                    float _8340 = _8337 * _8337;
                    vec3 _8351 = _8293 + ((vec3(1.0) - _8293) * ((_8340 * _8340) * _8337));
                    float _8359 = max(_5146, 0.04500000178813934326171875);
                    float _8362 = _8359 * _8359;
                    float _8365 = _8362 * _8362;
                    float _8373 = max(((_8282 * _8282) * (_8365 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8387 = max(_5146, 0.04500000178813934326171875);
                    float _8394 = ((_8387 * _8387) * _8387) * _8387;
                    _13674 = ((((((vec3(1.0) - _8351) * (1.0 - i_material.x)) * _13029) * vec3(0.3183098733425140380859375)) + (_8351 * ((_8365 / ((3.1415927410125732421875 * _8373) * _8373)) * (0.5 / max((_8262 * sqrt(((_8277 * _8277) * (1.0 - _8394)) + _8394)) + (_8277 * sqrt(((_8262 * _8262) * (1.0 - _8394)) + _8394)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].intensity) * ((_8227 * _8227) / max(_8192 * _8192, 9.9999997473787516355514526367188e-05)))) * _8262;
                    break;
                } while(false);
                vec3 _13696;
                if (any(greaterThan(_13674, vec3(0.0))))
                {
                    float _13687;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].flags & 8u) == 0u)
                        {
                            _13687 = 1.0;
                            break;
                        }
                        float _13686;
                        do
                        {
                            if (((_5009 < 0.5) || (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex >= _1295.pointShadowCount)) || (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex >= 4u))
                            {
                                _13686 = 1.0;
                                break;
                            }
                            vec4 _12721 = _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].posType;
                            vec4 _12722 = _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].params;
                            _12723[0] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].vp[0u]);
                            _12723[1] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].vp[1u]);
                            _12723[2] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].vp[2u]);
                            _12723[3] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].vp[3u]);
                            _12723[4] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].vp[4u]);
                            _12723[5] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].vp[5u]);
                            float _8514 = length(i_worldPos - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].posType.xyz);
                            float _8524 = dot(_13027, i_worldPos - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].posType.xyz) / max(_8514, 9.9999997473787516355514526367188e-05);
                            vec3 _8544 = i_worldPos + (_13027 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8514) / max(_12722.z, 1.0)) * sqrt(clamp(1.0 - (_8524 * _8524), 0.0, 1.0)))));
                            vec3 _8549 = _8544 - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex].posType.xyz;
                            vec3 _8450 = _8549;
                            uint _13675;
                            if (_12721.w < 0.5)
                            {
                                vec3 _8452 = abs(_8549);
                                uint _13676;
                                if ((_8452.x >= _8452.y) && (_8452.x >= _8452.z))
                                {
                                    _13676 = (_8450.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13677;
                                    if (_8452.y >= _8452.z)
                                    {
                                        _13677 = (_8450.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13677 = (_8450.z > 0.0) ? 4u : 5u;
                                    }
                                    _13676 = _13677;
                                }
                                _13675 = _13676;
                            }
                            else
                            {
                                _13675 = 0u;
                            }
                            if (_13675 >= uint(_12722.y))
                            {
                                _13686 = 1.0;
                                break;
                            }
                            vec4 _8453 = vec4(_8544, 1.0) * _12723[_13675];
                            if (_8453.w <= _12722.x)
                            {
                                _13686 = 1.0;
                                break;
                            }
                            float _8618 = _8453.x / _8453.w;
                            float _8623 = _8453.y / _8453.w;
                            if ((_12721.w >= 0.5) && ((abs(_8618) > 1.0) || (abs(_8623) > 1.0)))
                            {
                                _13686 = 1.0;
                                break;
                            }
                            int _8643 = int(_12722.z);
                            int _8655 = clamp(int(roundEven((((clamp(_8618, -1.0, 1.0) * 0.5) + 0.5) * float(_8643)) - 0.5)), 0, _8643 - 1);
                            int _8667 = clamp(int(roundEven(((0.5 - (clamp(_8623, -1.0, 1.0) * 0.5)) * float(_8643)) - 0.5)), 0, _8643 - 1);
                            int _8671 = int(_13675) * _8643;
                            int _8675 = (_8671 + _8643) - 1;
                            float _8680 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8453.w);
                            int _8702 = clamp(_8655 + (-1), 0, _8643 - 1);
                            int _8714 = clamp(clamp(_8667 + (-1), 0, _8643 - 1) + _8671, _8671, _8675);
                            float _13682;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 0u)
                                {
                                    _13682 = texelFetch(PointShadowMap0, ivec3(_8702, _8714, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 1u)
                                {
                                    _13682 = texelFetch(PointShadowMap1, ivec3(_8702, _8714, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 2u)
                                {
                                    _13682 = texelFetch(PointShadowMap2, ivec3(_8702, _8714, 0).xy, 0).x;
                                    break;
                                }
                                _13682 = texelFetch(PointShadowMap3, ivec3(_8702, _8714, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17701 = clamp(_8655, 0, _8643 - 1);
                            int _17706 = clamp(clamp(_8667 + (-1), 0, _8643 - 1) + _8671, _8671, _8675);
                            float _17763;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 0u)
                                {
                                    _17763 = texelFetch(PointShadowMap0, ivec3(_17701, _17706, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 1u)
                                {
                                    _17763 = texelFetch(PointShadowMap1, ivec3(_17701, _17706, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 2u)
                                {
                                    _17763 = texelFetch(PointShadowMap2, ivec3(_17701, _17706, 0).xy, 0).x;
                                    break;
                                }
                                _17763 = texelFetch(PointShadowMap3, ivec3(_17701, _17706, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17782 = clamp(_8655 + 1, 0, _8643 - 1);
                            int _17787 = clamp(clamp(_8667 + (-1), 0, _8643 - 1) + _8671, _8671, _8675);
                            float _17844;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 0u)
                                {
                                    _17844 = texelFetch(PointShadowMap0, ivec3(_17782, _17787, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 1u)
                                {
                                    _17844 = texelFetch(PointShadowMap1, ivec3(_17782, _17787, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 2u)
                                {
                                    _17844 = texelFetch(PointShadowMap2, ivec3(_17782, _17787, 0).xy, 0).x;
                                    break;
                                }
                                _17844 = texelFetch(PointShadowMap3, ivec3(_17782, _17787, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17869 = clamp(_8655 + (-1), 0, _8643 - 1);
                            int _17874 = clamp(clamp(_8667, 0, _8643 - 1) + _8671, _8671, _8675);
                            float _17931;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 0u)
                                {
                                    _17931 = texelFetch(PointShadowMap0, ivec3(_17869, _17874, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 1u)
                                {
                                    _17931 = texelFetch(PointShadowMap1, ivec3(_17869, _17874, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 2u)
                                {
                                    _17931 = texelFetch(PointShadowMap2, ivec3(_17869, _17874, 0).xy, 0).x;
                                    break;
                                }
                                _17931 = texelFetch(PointShadowMap3, ivec3(_17869, _17874, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17948 = clamp(_8655, 0, _8643 - 1);
                            int _17953 = clamp(clamp(_8667, 0, _8643 - 1) + _8671, _8671, _8675);
                            float _18010;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 0u)
                                {
                                    _18010 = texelFetch(PointShadowMap0, ivec3(_17948, _17953, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 1u)
                                {
                                    _18010 = texelFetch(PointShadowMap1, ivec3(_17948, _17953, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 2u)
                                {
                                    _18010 = texelFetch(PointShadowMap2, ivec3(_17948, _17953, 0).xy, 0).x;
                                    break;
                                }
                                _18010 = texelFetch(PointShadowMap3, ivec3(_17948, _17953, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18027 = clamp(_8655 + 1, 0, _8643 - 1);
                            int _18032 = clamp(clamp(_8667, 0, _8643 - 1) + _8671, _8671, _8675);
                            float _18089;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 0u)
                                {
                                    _18089 = texelFetch(PointShadowMap0, ivec3(_18027, _18032, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 1u)
                                {
                                    _18089 = texelFetch(PointShadowMap1, ivec3(_18027, _18032, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 2u)
                                {
                                    _18089 = texelFetch(PointShadowMap2, ivec3(_18027, _18032, 0).xy, 0).x;
                                    break;
                                }
                                _18089 = texelFetch(PointShadowMap3, ivec3(_18027, _18032, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18117 = clamp(_8655 + (-1), 0, _8643 - 1);
                            int _18122 = clamp(clamp(_8667 + 1, 0, _8643 - 1) + _8671, _8671, _8675);
                            float _18179;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 0u)
                                {
                                    _18179 = texelFetch(PointShadowMap0, ivec3(_18117, _18122, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 1u)
                                {
                                    _18179 = texelFetch(PointShadowMap1, ivec3(_18117, _18122, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 2u)
                                {
                                    _18179 = texelFetch(PointShadowMap2, ivec3(_18117, _18122, 0).xy, 0).x;
                                    break;
                                }
                                _18179 = texelFetch(PointShadowMap3, ivec3(_18117, _18122, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18196 = clamp(_8655, 0, _8643 - 1);
                            int _18201 = clamp(clamp(_8667 + 1, 0, _8643 - 1) + _8671, _8671, _8675);
                            float _18258;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 0u)
                                {
                                    _18258 = texelFetch(PointShadowMap0, ivec3(_18196, _18201, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 1u)
                                {
                                    _18258 = texelFetch(PointShadowMap1, ivec3(_18196, _18201, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 2u)
                                {
                                    _18258 = texelFetch(PointShadowMap2, ivec3(_18196, _18201, 0).xy, 0).x;
                                    break;
                                }
                                _18258 = texelFetch(PointShadowMap3, ivec3(_18196, _18201, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18275 = clamp(_8655 + 1, 0, _8643 - 1);
                            int _18280 = clamp(clamp(_8667 + 1, 0, _8643 - 1) + _8671, _8671, _8675);
                            float _18337;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 0u)
                                {
                                    _18337 = texelFetch(PointShadowMap0, ivec3(_18275, _18280, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 1u)
                                {
                                    _18337 = texelFetch(PointShadowMap1, ivec3(_18275, _18280, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6656]].shadowIndex == 2u)
                                {
                                    _18337 = texelFetch(PointShadowMap2, ivec3(_18275, _18280, 0).xy, 0).x;
                                    break;
                                }
                                _18337 = texelFetch(PointShadowMap3, ivec3(_18275, _18280, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13686 = ((((((((float(_13682 >= (_8453.w - _8680)) + ((_17763 >= (_8453.w - _8680)) ? 2.0 : 0.0)) + float(_17844 >= (_8453.w - _8680))) + ((_17931 >= (_8453.w - _8680)) ? 2.0 : 0.0)) + ((_18010 >= (_8453.w - _8680)) ? 4.0 : 0.0)) + ((_18089 >= (_8453.w - _8680)) ? 2.0 : 0.0)) + float(_18179 >= (_8453.w - _8680))) + ((_18258 >= (_8453.w - _8680)) ? 2.0 : 0.0)) + float(_18337 >= (_8453.w - _8680))) * 0.0625;
                            break;
                        } while(false);
                        _13687 = _13686;
                        break;
                    } while(false);
                    _13696 = _13674 * _13687;
                }
                else
                {
                    _13696 = _13674;
                }
                _13732 = _13137 + _13696;
            }
            else
            {
                uint _6709 = LightIndexList_1._data[_6656] - _1694.ClusterGridData.numPointLights;
                vec3 _8833 = SpotLightsBuffer_1._data[_6709].position - i_worldPos;
                float _8835 = length(_8833);
                vec3 _8840 = _8833 / vec3(max(_8835, 9.9999997473787516355514526367188e-05));
                float _8874 = _8835 / SpotLightsBuffer_1._data[_6709].radius;
                float _8877 = _8874 * _8874;
                float _8882 = clamp(1.0 - (_8877 * _8877), 0.0, 1.0);
                float _8899 = clamp((dot(-_8840, SpotLightsBuffer_1._data[_6709].direction) * SpotLightsBuffer_1._data[_6709].spotScale) + SpotLightsBuffer_1._data[_6709].spotOffset, 0.0, 1.0);
                vec3 _13641;
                do
                {
                    float _8929 = clamp(dot(_13027, _8840), 0.0, 1.0);
                    if (_8929 <= 0.0)
                    {
                        _13641 = vec3(0.0);
                        break;
                    }
                    vec3 _8938 = normalize(_5117 + _8840);
                    float _8944 = max(dot(_13027, _5117), 9.9999997473787516355514526367188e-05);
                    float _8949 = clamp(dot(_13027, _8938), 0.0, 1.0);
                    vec3 _8960 = mix(vec3(0.039999999105930328369140625), _13029, vec3(i_material.x));
                    float _9004 = clamp(1.0 - clamp(dot(_5117, _8938), 0.0, 1.0), 0.0, 1.0);
                    float _9007 = _9004 * _9004;
                    vec3 _9018 = _8960 + ((vec3(1.0) - _8960) * ((_9007 * _9007) * _9004));
                    float _9026 = max(_5146, 0.04500000178813934326171875);
                    float _9029 = _9026 * _9026;
                    float _9032 = _9029 * _9029;
                    float _9040 = max(((_8949 * _8949) * (_9032 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _9054 = max(_5146, 0.04500000178813934326171875);
                    float _9061 = ((_9054 * _9054) * _9054) * _9054;
                    _13641 = ((((((vec3(1.0) - _9018) * (1.0 - i_material.x)) * _13029) * vec3(0.3183098733425140380859375)) + (_9018 * ((_9032 / ((3.1415927410125732421875 * _9040) * _9040)) * (0.5 / max((_8929 * sqrt(((_8944 * _8944) * (1.0 - _9061)) + _9061)) + (_8944 * sqrt(((_8929 * _8929) * (1.0 - _9061)) + _9061)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6709].color * SpotLightsBuffer_1._data[_6709].intensity) * (((_8882 * _8882) / max(_8835 * _8835, 9.9999997473787516355514526367188e-05)) * (_8899 * _8899)))) * _8929;
                    break;
                } while(false);
                vec3 _13663;
                if (any(greaterThan(_13641, vec3(0.0))))
                {
                    uint _6744 = LightIndexList_1._data[_6656] - _1694.ClusterGridData.numPointLights;
                    float _13654;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6656] - _1694.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13654 = 1.0;
                            break;
                        }
                        float _13653;
                        do
                        {
                            if (((_5009 < 0.5) || (SpotLightsBuffer_1._data[_6744].shadowIndex >= _1295.pointShadowCount)) || (SpotLightsBuffer_1._data[_6744].shadowIndex >= 4u))
                            {
                                _13653 = 1.0;
                                break;
                            }
                            vec4 _12701 = _1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].posType;
                            vec4 _12702 = _1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].params;
                            _12703[0] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].vp[0u]);
                            _12703[1] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].vp[1u]);
                            _12703[2] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].vp[2u]);
                            _12703[3] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].vp[3u]);
                            _12703[4] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].vp[4u]);
                            _12703[5] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].vp[5u]);
                            float _9181 = length(i_worldPos - _1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].posType.xyz);
                            float _9191 = dot(_13027, i_worldPos - _1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].posType.xyz) / max(_9181, 9.9999997473787516355514526367188e-05);
                            vec3 _9211 = i_worldPos + (_13027 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _9181) / max(_12702.z, 1.0)) * sqrt(clamp(1.0 - (_9191 * _9191), 0.0, 1.0)))));
                            vec3 _9216 = _9211 - _1295.PointShadows[SpotLightsBuffer_1._data[_6744].shadowIndex].posType.xyz;
                            vec3 _9117 = _9216;
                            uint _13642;
                            if (_12701.w < 0.5)
                            {
                                vec3 _9119 = abs(_9216);
                                uint _13643;
                                if ((_9119.x >= _9119.y) && (_9119.x >= _9119.z))
                                {
                                    _13643 = (_9117.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13644;
                                    if (_9119.y >= _9119.z)
                                    {
                                        _13644 = (_9117.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13644 = (_9117.z > 0.0) ? 4u : 5u;
                                    }
                                    _13643 = _13644;
                                }
                                _13642 = _13643;
                            }
                            else
                            {
                                _13642 = 0u;
                            }
                            if (_13642 >= uint(_12702.y))
                            {
                                _13653 = 1.0;
                                break;
                            }
                            vec4 _9120 = vec4(_9211, 1.0) * _12703[_13642];
                            if (_9120.w <= _12702.x)
                            {
                                _13653 = 1.0;
                                break;
                            }
                            float _9285 = _9120.x / _9120.w;
                            float _9290 = _9120.y / _9120.w;
                            if ((_12701.w >= 0.5) && ((abs(_9285) > 1.0) || (abs(_9290) > 1.0)))
                            {
                                _13653 = 1.0;
                                break;
                            }
                            int _9310 = int(_12702.z);
                            int _9322 = clamp(int(roundEven((((clamp(_9285, -1.0, 1.0) * 0.5) + 0.5) * float(_9310)) - 0.5)), 0, _9310 - 1);
                            int _9334 = clamp(int(roundEven(((0.5 - (clamp(_9290, -1.0, 1.0) * 0.5)) * float(_9310)) - 0.5)), 0, _9310 - 1);
                            int _9338 = int(_13642) * _9310;
                            int _9342 = (_9338 + _9310) - 1;
                            float _9347 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _9120.w);
                            int _9369 = clamp(_9322 + (-1), 0, _9310 - 1);
                            int _9381 = clamp(clamp(_9334 + (-1), 0, _9310 - 1) + _9338, _9338, _9342);
                            float _13649;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 0u)
                                {
                                    _13649 = texelFetch(PointShadowMap0, ivec3(_9369, _9381, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 1u)
                                {
                                    _13649 = texelFetch(PointShadowMap1, ivec3(_9369, _9381, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 2u)
                                {
                                    _13649 = texelFetch(PointShadowMap2, ivec3(_9369, _9381, 0).xy, 0).x;
                                    break;
                                }
                                _13649 = texelFetch(PointShadowMap3, ivec3(_9369, _9381, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17043 = clamp(_9322, 0, _9310 - 1);
                            int _17048 = clamp(clamp(_9334 + (-1), 0, _9310 - 1) + _9338, _9338, _9342);
                            float _17105;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 0u)
                                {
                                    _17105 = texelFetch(PointShadowMap0, ivec3(_17043, _17048, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 1u)
                                {
                                    _17105 = texelFetch(PointShadowMap1, ivec3(_17043, _17048, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 2u)
                                {
                                    _17105 = texelFetch(PointShadowMap2, ivec3(_17043, _17048, 0).xy, 0).x;
                                    break;
                                }
                                _17105 = texelFetch(PointShadowMap3, ivec3(_17043, _17048, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17124 = clamp(_9322 + 1, 0, _9310 - 1);
                            int _17129 = clamp(clamp(_9334 + (-1), 0, _9310 - 1) + _9338, _9338, _9342);
                            float _17186;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 0u)
                                {
                                    _17186 = texelFetch(PointShadowMap0, ivec3(_17124, _17129, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 1u)
                                {
                                    _17186 = texelFetch(PointShadowMap1, ivec3(_17124, _17129, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 2u)
                                {
                                    _17186 = texelFetch(PointShadowMap2, ivec3(_17124, _17129, 0).xy, 0).x;
                                    break;
                                }
                                _17186 = texelFetch(PointShadowMap3, ivec3(_17124, _17129, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17211 = clamp(_9322 + (-1), 0, _9310 - 1);
                            int _17216 = clamp(clamp(_9334, 0, _9310 - 1) + _9338, _9338, _9342);
                            float _17273;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 0u)
                                {
                                    _17273 = texelFetch(PointShadowMap0, ivec3(_17211, _17216, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 1u)
                                {
                                    _17273 = texelFetch(PointShadowMap1, ivec3(_17211, _17216, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 2u)
                                {
                                    _17273 = texelFetch(PointShadowMap2, ivec3(_17211, _17216, 0).xy, 0).x;
                                    break;
                                }
                                _17273 = texelFetch(PointShadowMap3, ivec3(_17211, _17216, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17290 = clamp(_9322, 0, _9310 - 1);
                            int _17295 = clamp(clamp(_9334, 0, _9310 - 1) + _9338, _9338, _9342);
                            float _17352;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 0u)
                                {
                                    _17352 = texelFetch(PointShadowMap0, ivec3(_17290, _17295, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 1u)
                                {
                                    _17352 = texelFetch(PointShadowMap1, ivec3(_17290, _17295, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 2u)
                                {
                                    _17352 = texelFetch(PointShadowMap2, ivec3(_17290, _17295, 0).xy, 0).x;
                                    break;
                                }
                                _17352 = texelFetch(PointShadowMap3, ivec3(_17290, _17295, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17369 = clamp(_9322 + 1, 0, _9310 - 1);
                            int _17374 = clamp(clamp(_9334, 0, _9310 - 1) + _9338, _9338, _9342);
                            float _17431;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 0u)
                                {
                                    _17431 = texelFetch(PointShadowMap0, ivec3(_17369, _17374, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 1u)
                                {
                                    _17431 = texelFetch(PointShadowMap1, ivec3(_17369, _17374, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 2u)
                                {
                                    _17431 = texelFetch(PointShadowMap2, ivec3(_17369, _17374, 0).xy, 0).x;
                                    break;
                                }
                                _17431 = texelFetch(PointShadowMap3, ivec3(_17369, _17374, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17459 = clamp(_9322 + (-1), 0, _9310 - 1);
                            int _17464 = clamp(clamp(_9334 + 1, 0, _9310 - 1) + _9338, _9338, _9342);
                            float _17521;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 0u)
                                {
                                    _17521 = texelFetch(PointShadowMap0, ivec3(_17459, _17464, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 1u)
                                {
                                    _17521 = texelFetch(PointShadowMap1, ivec3(_17459, _17464, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 2u)
                                {
                                    _17521 = texelFetch(PointShadowMap2, ivec3(_17459, _17464, 0).xy, 0).x;
                                    break;
                                }
                                _17521 = texelFetch(PointShadowMap3, ivec3(_17459, _17464, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17538 = clamp(_9322, 0, _9310 - 1);
                            int _17543 = clamp(clamp(_9334 + 1, 0, _9310 - 1) + _9338, _9338, _9342);
                            float _17600;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 0u)
                                {
                                    _17600 = texelFetch(PointShadowMap0, ivec3(_17538, _17543, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 1u)
                                {
                                    _17600 = texelFetch(PointShadowMap1, ivec3(_17538, _17543, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 2u)
                                {
                                    _17600 = texelFetch(PointShadowMap2, ivec3(_17538, _17543, 0).xy, 0).x;
                                    break;
                                }
                                _17600 = texelFetch(PointShadowMap3, ivec3(_17538, _17543, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17617 = clamp(_9322 + 1, 0, _9310 - 1);
                            int _17622 = clamp(clamp(_9334 + 1, 0, _9310 - 1) + _9338, _9338, _9342);
                            float _17679;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 0u)
                                {
                                    _17679 = texelFetch(PointShadowMap0, ivec3(_17617, _17622, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 1u)
                                {
                                    _17679 = texelFetch(PointShadowMap1, ivec3(_17617, _17622, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6744].shadowIndex == 2u)
                                {
                                    _17679 = texelFetch(PointShadowMap2, ivec3(_17617, _17622, 0).xy, 0).x;
                                    break;
                                }
                                _17679 = texelFetch(PointShadowMap3, ivec3(_17617, _17622, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13653 = ((((((((float(_13649 >= (_9120.w - _9347)) + ((_17105 >= (_9120.w - _9347)) ? 2.0 : 0.0)) + float(_17186 >= (_9120.w - _9347))) + ((_17273 >= (_9120.w - _9347)) ? 2.0 : 0.0)) + ((_17352 >= (_9120.w - _9347)) ? 4.0 : 0.0)) + ((_17431 >= (_9120.w - _9347)) ? 2.0 : 0.0)) + float(_17521 >= (_9120.w - _9347))) + ((_17600 >= (_9120.w - _9347)) ? 2.0 : 0.0)) + float(_17679 >= (_9120.w - _9347))) * 0.0625;
                            break;
                        } while(false);
                        _13654 = _13653;
                        break;
                    } while(false);
                    _13663 = _13641 * _13654;
                }
                else
                {
                    _13663 = _13641;
                }
                _13732 = _13137 + _13663;
            }
        }
        vec3 _5299 = (((((max(vec3(1.0) - _5203, vec3(0.0)) * (1.0 - i_material.x)) * _13029) * mix(max(_6428, vec3(0.0)) * _1911.Ibl.intensity, _5245.xyz, vec3(_4693.w))) * _6224) + ((_5203 * mix(max(_6515, vec3(0.0)) * _1911.Ibl.intensity, _5245.xyz, vec3(_4693.w))) * clamp((pow(_5157 + _6224, exp2(((-16.0) * _5146) - 1.0)) - 1.0) + _6224, 0.0, 1.0))) + _13137;
        vec3 _13488;
        if (_4925 == 0)
        {
            vec3 _13489;
            if (_5012 > 0u)
            {
                vec4 _12845 = SssProfiles_1._data[_5012].p0;
                vec4 _12846 = SssProfiles_1._data[_5012].p1;
                vec4 _12847 = SssProfiles_1._data[_5012].p2;
                vec4 _12848 = SssProfiles_1._data[_5012].p3;
                vec3 _13490;
                if ((_12845.x > 1.5) && (_12848.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5332 = -_1641.SunLight.direction;
                    bvec3 _5333 = bvec3(_1631.Globals.hasSun != 0u);
                    vec3 _5342 = _1641.SunLight.color * _1641.SunLight.intensity;
                    bvec3 _5343 = bvec3(_1631.Globals.hasSun != 0u);
                    vec3 _13487;
                    do
                    {
                        float _9501 = clamp(_12848.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9501 <= 0.001000000047497451305389404296875)
                        {
                            _13487 = _5299;
                            break;
                        }
                        float _9515 = clamp(_12847.w, 0.0, 1.0);
                        float _9534 = clamp(min(clamp((dot(_13027, vec3(_5333.x ? _5332.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5333.y ? _5332.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5333.z ? _5332.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9515) / (1.0 + _9515), 0.0, 1.0), clamp(dot(_5299, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_13029 * vec3(_5343.x ? _5342.x : vec3(1.0).x, _5343.y ? _5342.y : vec3(1.0).y, _5343.z ? _5342.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9515 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9542 = mix(SssProfiles_1._data[_5012].p2.xyz, SssProfiles_1._data[_5012].p3.xyz, vec3(_9534 * 2.0));
                        vec3 _9549 = mix(SssProfiles_1._data[_5012].p3.xyz, SssProfiles_1._data[_5012].p4.xyz, vec3((_9534 - 0.5) * 2.0));
                        bvec3 _9550 = bvec3(_9534 < 0.5);
                        vec3 _9551 = vec3(_9550.x ? _9542.x : _9549.x, _9550.y ? _9542.y : _9549.y, _9550.z ? _9542.z : _9549.z);
                        _13487 = mix(_5299, _5299 * (_9551 / vec3(max(dot(_9551, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9501));
                        break;
                    } while(false);
                    _13490 = _13487;
                }
                else
                {
                    vec3 _13491;
                    if (_12845.x > 0.5)
                    {
                        vec3 _5373 = max(SssProfiles_1._data[_5012].p1.xyz, vec3(0.0));
                        float _5376 = max(_12845.z, 0.0);
                        float _5379 = max(_12845.w, 0.00999999977648258209228515625);
                        float _5382 = clamp(_12846.w, 0.0, 1.0);
                        float _5385 = max(_12847.w, 0.5);
                        float _5390 = clamp(_12845.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5393 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13492;
                        if (_5393 > 0.001000000047497451305389404296875)
                        {
                            vec3 _13354;
                            if (_1631.Globals.hasSun != 0u)
                            {
                                float _13277;
                                do
                                {
                                    if (i_sunFromRt > 1.5)
                                    {
                                        _13277 = 1.0;
                                        break;
                                    }
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _13277 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _13276;
                                    do
                                    {
                                        uint _13224;
                                        _13224 = 0u;
                                        uint _9635;
                                        for (; (_13224 < _784.Csm.cascadeCount) && (i_viewDepth > _784.Csm.cascades[_13224].splitFar); _13224 = _9635)
                                        {
                                            _9635 = _13224 + uint(1);
                                        }
                                        if (_13224 >= _784.Csm.cascadeCount)
                                        {
                                            _13276 = 1.0;
                                            break;
                                        }
                                        float _13244;
                                        do
                                        {
                                            vec4 _9769 = vec4(i_worldPos + (_13027 * (_784.Csm.normalBias * _784.Csm.cascades[_13224].texelWorldSize)), 1.0) * _784.Csm.cascades[_13224].viewProj;
                                            vec3 _9710 = _9769.xyz;
                                            if (any(greaterThan(abs(_9769.xy), vec2(1.0))) || (_9710.z > 1.0))
                                            {
                                                _13244 = 1.0;
                                                break;
                                            }
                                            float _9789 = _9710.z - (_784.Csm.depthBias / _784.Csm.cascades[_13224].depthRange);
                                            vec2 _9802 = vec2((_9710.x * 0.5) + 0.5, 0.5 - (_9710.y * 0.5)) * _784.Csm.shadowMapSize;
                                            int _9805 = int(_784.Csm.shadowMapSize) - 1;
                                            vec2 _9808 = _9802 - vec2(0.5);
                                            float _13235;
                                            if (_784.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9816 = floor(_9802);
                                                vec2 _9718 = _9808 - _9816;
                                                float _9719[3] = float[]((0.5 * (0.5 - _9718.x)) * (0.5 - _9718.x), 0.75 - (_9718.x * _9718.x), (0.5 * (0.5 + _9718.x)) * (0.5 + _9718.x));
                                                float _9720[3] = float[]((0.5 * (0.5 - _9718.y)) * (0.5 - _9718.y), 0.75 - (_9718.y * _9718.y), (0.5 * (0.5 + _9718.y)) * (0.5 + _9718.y));
                                                ivec2 _9886 = clamp(ivec2(_9816) + ivec2(-1), ivec2(0), ivec2(_9805));
                                                float _13240;
                                                do
                                                {
                                                    if (_13224 == 0u)
                                                    {
                                                        _13240 = texelFetch(CsmMap0, ivec3(_9886, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 1u)
                                                    {
                                                        _13240 = texelFetch(CsmMap1, ivec3(_9886, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 2u)
                                                    {
                                                        _13240 = texelFetch(CsmMap2, ivec3(_9886, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13240 = texelFetch(CsmMap3, ivec3(_9886, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16130 = clamp(ivec2(_9816) + ivec2(0, -1), ivec2(0), ivec2(_9805));
                                                float _16191;
                                                do
                                                {
                                                    if (_13224 == 0u)
                                                    {
                                                        _16191 = texelFetch(CsmMap0, ivec3(_16130, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 1u)
                                                    {
                                                        _16191 = texelFetch(CsmMap1, ivec3(_16130, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 2u)
                                                    {
                                                        _16191 = texelFetch(CsmMap2, ivec3(_16130, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16191 = texelFetch(CsmMap3, ivec3(_16130, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16210 = clamp(ivec2(_9816) + ivec2(1, -1), ivec2(0), ivec2(_9805));
                                                float _16271;
                                                do
                                                {
                                                    if (_13224 == 0u)
                                                    {
                                                        _16271 = texelFetch(CsmMap0, ivec3(_16210, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 1u)
                                                    {
                                                        _16271 = texelFetch(CsmMap1, ivec3(_16210, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 2u)
                                                    {
                                                        _16271 = texelFetch(CsmMap2, ivec3(_16210, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16271 = texelFetch(CsmMap3, ivec3(_16210, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16294 = clamp(ivec2(_9816) + ivec2(-1, 0), ivec2(0), ivec2(_9805));
                                                float _16355;
                                                do
                                                {
                                                    if (_13224 == 0u)
                                                    {
                                                        _16355 = texelFetch(CsmMap0, ivec3(_16294, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 1u)
                                                    {
                                                        _16355 = texelFetch(CsmMap1, ivec3(_16294, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 2u)
                                                    {
                                                        _16355 = texelFetch(CsmMap2, ivec3(_16294, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16355 = texelFetch(CsmMap3, ivec3(_16294, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16372 = clamp(ivec2(_9816), ivec2(0), ivec2(_9805));
                                                float _16433;
                                                do
                                                {
                                                    if (_13224 == 0u)
                                                    {
                                                        _16433 = texelFetch(CsmMap0, ivec3(_16372, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 1u)
                                                    {
                                                        _16433 = texelFetch(CsmMap1, ivec3(_16372, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 2u)
                                                    {
                                                        _16433 = texelFetch(CsmMap2, ivec3(_16372, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16433 = texelFetch(CsmMap3, ivec3(_16372, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16450 = clamp(ivec2(_9816) + ivec2(1, 0), ivec2(0), ivec2(_9805));
                                                float _16511;
                                                do
                                                {
                                                    if (_13224 == 0u)
                                                    {
                                                        _16511 = texelFetch(CsmMap0, ivec3(_16450, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 1u)
                                                    {
                                                        _16511 = texelFetch(CsmMap1, ivec3(_16450, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 2u)
                                                    {
                                                        _16511 = texelFetch(CsmMap2, ivec3(_16450, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16511 = texelFetch(CsmMap3, ivec3(_16450, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16537 = clamp(ivec2(_9816) + ivec2(-1, 1), ivec2(0), ivec2(_9805));
                                                float _16598;
                                                do
                                                {
                                                    if (_13224 == 0u)
                                                    {
                                                        _16598 = texelFetch(CsmMap0, ivec3(_16537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 1u)
                                                    {
                                                        _16598 = texelFetch(CsmMap1, ivec3(_16537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 2u)
                                                    {
                                                        _16598 = texelFetch(CsmMap2, ivec3(_16537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16598 = texelFetch(CsmMap3, ivec3(_16537, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16615 = clamp(ivec2(_9816) + ivec2(0, 1), ivec2(0), ivec2(_9805));
                                                float _16676;
                                                do
                                                {
                                                    if (_13224 == 0u)
                                                    {
                                                        _16676 = texelFetch(CsmMap0, ivec3(_16615, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 1u)
                                                    {
                                                        _16676 = texelFetch(CsmMap1, ivec3(_16615, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 2u)
                                                    {
                                                        _16676 = texelFetch(CsmMap2, ivec3(_16615, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16676 = texelFetch(CsmMap3, ivec3(_16615, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16693 = clamp(ivec2(_9816) + ivec2(1), ivec2(0), ivec2(_9805));
                                                float _16754;
                                                do
                                                {
                                                    if (_13224 == 0u)
                                                    {
                                                        _16754 = texelFetch(CsmMap0, ivec3(_16693, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 1u)
                                                    {
                                                        _16754 = texelFetch(CsmMap1, ivec3(_16693, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13224 == 2u)
                                                    {
                                                        _16754 = texelFetch(CsmMap2, ivec3(_16693, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16754 = texelFetch(CsmMap3, ivec3(_16693, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16758 = (((((((((_9719[0] * _9720[0]) * float(_9789 <= _13240)) + ((_9719[1] * _9720[0]) * float(_9789 <= _16191))) + ((_9719[2] * _9720[0]) * float(_9789 <= _16271))) + ((_9719[0] * _9720[1]) * float(_9789 <= _16355))) + ((_9719[1] * _9720[1]) * float(_9789 <= _16433))) + ((_9719[2] * _9720[1]) * float(_9789 <= _16511))) + ((_9719[0] * _9720[2]) * float(_9789 <= _16598))) + ((_9719[1] * _9720[2]) * float(_9789 <= _16676))) + ((_9719[2] * _9720[2]) * float(_9789 <= _16754));
                                                _13235 = _16758;
                                            }
                                            else
                                            {
                                                float _13237;
                                                if (_784.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9917 = floor(_9808);
                                                    vec2 _9727 = _9808 - _9917;
                                                    ivec2 _9939 = clamp(ivec2(_9917), ivec2(0), ivec2(_9805));
                                                    float _13229;
                                                    do
                                                    {
                                                        if (_13224 == 0u)
                                                        {
                                                            _13229 = texelFetch(CsmMap0, ivec3(_9939, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 1u)
                                                        {
                                                            _13229 = texelFetch(CsmMap1, ivec3(_9939, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 2u)
                                                        {
                                                            _13229 = texelFetch(CsmMap2, ivec3(_9939, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13229 = texelFetch(CsmMap3, ivec3(_9939, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16774 = clamp(ivec2(_9917) + ivec2(1, 0), ivec2(0), ivec2(_9805));
                                                    float _16845;
                                                    do
                                                    {
                                                        if (_13224 == 0u)
                                                        {
                                                            _16845 = texelFetch(CsmMap0, ivec3(_16774, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 1u)
                                                        {
                                                            _16845 = texelFetch(CsmMap1, ivec3(_16774, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 2u)
                                                        {
                                                            _16845 = texelFetch(CsmMap2, ivec3(_16774, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16845 = texelFetch(CsmMap3, ivec3(_16774, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16866 = clamp(ivec2(_9917) + ivec2(0, 1), ivec2(0), ivec2(_9805));
                                                    float _16937;
                                                    do
                                                    {
                                                        if (_13224 == 0u)
                                                        {
                                                            _16937 = texelFetch(CsmMap0, ivec3(_16866, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 1u)
                                                        {
                                                            _16937 = texelFetch(CsmMap1, ivec3(_16866, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 2u)
                                                        {
                                                            _16937 = texelFetch(CsmMap2, ivec3(_16866, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16937 = texelFetch(CsmMap3, ivec3(_16866, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16952 = clamp(ivec2(_9917) + ivec2(1), ivec2(0), ivec2(_9805));
                                                    float _17023;
                                                    do
                                                    {
                                                        if (_13224 == 0u)
                                                        {
                                                            _17023 = texelFetch(CsmMap0, ivec3(_16952, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 1u)
                                                        {
                                                            _17023 = texelFetch(CsmMap1, ivec3(_16952, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 2u)
                                                        {
                                                            _17023 = texelFetch(CsmMap2, ivec3(_16952, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _17023 = texelFetch(CsmMap3, ivec3(_16952, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _13237 = (((((1.0 - _9727.x) * (1.0 - _9727.y)) * float(_9789 <= _13229)) + ((_9727.x * (1.0 - _9727.y)) * float(_9789 <= _16845))) + (((1.0 - _9727.x) * _9727.y) * float(_9789 <= _16937))) + ((_9727.x * _9727.y) * float(_9789 <= _17023));
                                                }
                                                else
                                                {
                                                    ivec2 _9981 = clamp(ivec2(floor(_9802)), ivec2(0), ivec2(_9805));
                                                    float _13225;
                                                    do
                                                    {
                                                        if (_13224 == 0u)
                                                        {
                                                            _13225 = texelFetch(CsmMap0, ivec3(_9981, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 1u)
                                                        {
                                                            _13225 = texelFetch(CsmMap1, ivec3(_9981, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13224 == 2u)
                                                        {
                                                            _13225 = texelFetch(CsmMap2, ivec3(_9981, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13225 = texelFetch(CsmMap3, ivec3(_9981, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _13237 = float(_9789 <= _13225);
                                                }
                                                _13235 = _13237;
                                            }
                                            _13244 = _13235;
                                            break;
                                        } while(false);
                                        float _9668 = _784.Csm.blendFraction * (_784.Csm.cascades[_13224].splitFar - _784.Csm.cascades[_13224].splitNear);
                                        float _13275;
                                        if ((((_13224 + 1u) < _784.Csm.cascadeCount) && (_9668 > 0.0)) && (i_viewDepth > (_784.Csm.cascades[_13224].splitFar - _9668)))
                                        {
                                            uint _9696 = _13224 + 1u;
                                            float _13274;
                                            do
                                            {
                                                vec4 _10269 = vec4(i_worldPos + (_13027 * (_784.Csm.normalBias * _784.Csm.cascades[_9696].texelWorldSize)), 1.0) * _784.Csm.cascades[_9696].viewProj;
                                                vec3 _10210 = _10269.xyz;
                                                if (any(greaterThan(abs(_10269.xy), vec2(1.0))) || (_10210.z > 1.0))
                                                {
                                                    _13274 = 1.0;
                                                    break;
                                                }
                                                float _10289 = _10210.z - (_784.Csm.depthBias / _784.Csm.cascades[_9696].depthRange);
                                                vec2 _10302 = vec2((_10210.x * 0.5) + 0.5, 0.5 - (_10210.y * 0.5)) * _784.Csm.shadowMapSize;
                                                int _10305 = int(_784.Csm.shadowMapSize) - 1;
                                                vec2 _10308 = _10302 - vec2(0.5);
                                                float _13265;
                                                if (_784.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _10316 = floor(_10302);
                                                    vec2 _10218 = _10308 - _10316;
                                                    float _10219[3] = float[]((0.5 * (0.5 - _10218.x)) * (0.5 - _10218.x), 0.75 - (_10218.x * _10218.x), (0.5 * (0.5 + _10218.x)) * (0.5 + _10218.x));
                                                    float _10220[3] = float[]((0.5 * (0.5 - _10218.y)) * (0.5 - _10218.y), 0.75 - (_10218.y * _10218.y), (0.5 * (0.5 + _10218.y)) * (0.5 + _10218.y));
                                                    ivec2 _10386 = clamp(ivec2(_10316) + ivec2(-1), ivec2(0), ivec2(_10305));
                                                    float _13270;
                                                    do
                                                    {
                                                        if (_9696 == 0u)
                                                        {
                                                            _13270 = texelFetch(CsmMap0, ivec3(_10386, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 1u)
                                                        {
                                                            _13270 = texelFetch(CsmMap1, ivec3(_10386, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 2u)
                                                        {
                                                            _13270 = texelFetch(CsmMap2, ivec3(_10386, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13270 = texelFetch(CsmMap3, ivec3(_10386, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15215 = clamp(ivec2(_10316) + ivec2(0, -1), ivec2(0), ivec2(_10305));
                                                    float _15276;
                                                    do
                                                    {
                                                        if (_9696 == 0u)
                                                        {
                                                            _15276 = texelFetch(CsmMap0, ivec3(_15215, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 1u)
                                                        {
                                                            _15276 = texelFetch(CsmMap1, ivec3(_15215, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 2u)
                                                        {
                                                            _15276 = texelFetch(CsmMap2, ivec3(_15215, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15276 = texelFetch(CsmMap3, ivec3(_15215, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15295 = clamp(ivec2(_10316) + ivec2(1, -1), ivec2(0), ivec2(_10305));
                                                    float _15356;
                                                    do
                                                    {
                                                        if (_9696 == 0u)
                                                        {
                                                            _15356 = texelFetch(CsmMap0, ivec3(_15295, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 1u)
                                                        {
                                                            _15356 = texelFetch(CsmMap1, ivec3(_15295, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 2u)
                                                        {
                                                            _15356 = texelFetch(CsmMap2, ivec3(_15295, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15356 = texelFetch(CsmMap3, ivec3(_15295, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15379 = clamp(ivec2(_10316) + ivec2(-1, 0), ivec2(0), ivec2(_10305));
                                                    float _15440;
                                                    do
                                                    {
                                                        if (_9696 == 0u)
                                                        {
                                                            _15440 = texelFetch(CsmMap0, ivec3(_15379, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 1u)
                                                        {
                                                            _15440 = texelFetch(CsmMap1, ivec3(_15379, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 2u)
                                                        {
                                                            _15440 = texelFetch(CsmMap2, ivec3(_15379, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15440 = texelFetch(CsmMap3, ivec3(_15379, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15457 = clamp(ivec2(_10316), ivec2(0), ivec2(_10305));
                                                    float _15518;
                                                    do
                                                    {
                                                        if (_9696 == 0u)
                                                        {
                                                            _15518 = texelFetch(CsmMap0, ivec3(_15457, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 1u)
                                                        {
                                                            _15518 = texelFetch(CsmMap1, ivec3(_15457, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 2u)
                                                        {
                                                            _15518 = texelFetch(CsmMap2, ivec3(_15457, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15518 = texelFetch(CsmMap3, ivec3(_15457, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15535 = clamp(ivec2(_10316) + ivec2(1, 0), ivec2(0), ivec2(_10305));
                                                    float _15596;
                                                    do
                                                    {
                                                        if (_9696 == 0u)
                                                        {
                                                            _15596 = texelFetch(CsmMap0, ivec3(_15535, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 1u)
                                                        {
                                                            _15596 = texelFetch(CsmMap1, ivec3(_15535, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 2u)
                                                        {
                                                            _15596 = texelFetch(CsmMap2, ivec3(_15535, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15596 = texelFetch(CsmMap3, ivec3(_15535, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15622 = clamp(ivec2(_10316) + ivec2(-1, 1), ivec2(0), ivec2(_10305));
                                                    float _15683;
                                                    do
                                                    {
                                                        if (_9696 == 0u)
                                                        {
                                                            _15683 = texelFetch(CsmMap0, ivec3(_15622, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 1u)
                                                        {
                                                            _15683 = texelFetch(CsmMap1, ivec3(_15622, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 2u)
                                                        {
                                                            _15683 = texelFetch(CsmMap2, ivec3(_15622, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15683 = texelFetch(CsmMap3, ivec3(_15622, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15700 = clamp(ivec2(_10316) + ivec2(0, 1), ivec2(0), ivec2(_10305));
                                                    float _15761;
                                                    do
                                                    {
                                                        if (_9696 == 0u)
                                                        {
                                                            _15761 = texelFetch(CsmMap0, ivec3(_15700, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 1u)
                                                        {
                                                            _15761 = texelFetch(CsmMap1, ivec3(_15700, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 2u)
                                                        {
                                                            _15761 = texelFetch(CsmMap2, ivec3(_15700, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15761 = texelFetch(CsmMap3, ivec3(_15700, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15778 = clamp(ivec2(_10316) + ivec2(1), ivec2(0), ivec2(_10305));
                                                    float _15839;
                                                    do
                                                    {
                                                        if (_9696 == 0u)
                                                        {
                                                            _15839 = texelFetch(CsmMap0, ivec3(_15778, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 1u)
                                                        {
                                                            _15839 = texelFetch(CsmMap1, ivec3(_15778, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9696 == 2u)
                                                        {
                                                            _15839 = texelFetch(CsmMap2, ivec3(_15778, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15839 = texelFetch(CsmMap3, ivec3(_15778, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15843 = (((((((((_10219[0] * _10220[0]) * float(_10289 <= _13270)) + ((_10219[1] * _10220[0]) * float(_10289 <= _15276))) + ((_10219[2] * _10220[0]) * float(_10289 <= _15356))) + ((_10219[0] * _10220[1]) * float(_10289 <= _15440))) + ((_10219[1] * _10220[1]) * float(_10289 <= _15518))) + ((_10219[2] * _10220[1]) * float(_10289 <= _15596))) + ((_10219[0] * _10220[2]) * float(_10289 <= _15683))) + ((_10219[1] * _10220[2]) * float(_10289 <= _15761))) + ((_10219[2] * _10220[2]) * float(_10289 <= _15839));
                                                    _13265 = _15843;
                                                }
                                                else
                                                {
                                                    float _13267;
                                                    if (_784.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10417 = floor(_10308);
                                                        vec2 _10227 = _10308 - _10417;
                                                        ivec2 _10439 = clamp(ivec2(_10417), ivec2(0), ivec2(_10305));
                                                        float _13259;
                                                        do
                                                        {
                                                            if (_9696 == 0u)
                                                            {
                                                                _13259 = texelFetch(CsmMap0, ivec3(_10439, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 1u)
                                                            {
                                                                _13259 = texelFetch(CsmMap1, ivec3(_10439, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 2u)
                                                            {
                                                                _13259 = texelFetch(CsmMap2, ivec3(_10439, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _13259 = texelFetch(CsmMap3, ivec3(_10439, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15859 = clamp(ivec2(_10417) + ivec2(1, 0), ivec2(0), ivec2(_10305));
                                                        float _15930;
                                                        do
                                                        {
                                                            if (_9696 == 0u)
                                                            {
                                                                _15930 = texelFetch(CsmMap0, ivec3(_15859, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 1u)
                                                            {
                                                                _15930 = texelFetch(CsmMap1, ivec3(_15859, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 2u)
                                                            {
                                                                _15930 = texelFetch(CsmMap2, ivec3(_15859, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15930 = texelFetch(CsmMap3, ivec3(_15859, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15951 = clamp(ivec2(_10417) + ivec2(0, 1), ivec2(0), ivec2(_10305));
                                                        float _16022;
                                                        do
                                                        {
                                                            if (_9696 == 0u)
                                                            {
                                                                _16022 = texelFetch(CsmMap0, ivec3(_15951, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 1u)
                                                            {
                                                                _16022 = texelFetch(CsmMap1, ivec3(_15951, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 2u)
                                                            {
                                                                _16022 = texelFetch(CsmMap2, ivec3(_15951, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _16022 = texelFetch(CsmMap3, ivec3(_15951, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _16037 = clamp(ivec2(_10417) + ivec2(1), ivec2(0), ivec2(_10305));
                                                        float _16108;
                                                        do
                                                        {
                                                            if (_9696 == 0u)
                                                            {
                                                                _16108 = texelFetch(CsmMap0, ivec3(_16037, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 1u)
                                                            {
                                                                _16108 = texelFetch(CsmMap1, ivec3(_16037, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 2u)
                                                            {
                                                                _16108 = texelFetch(CsmMap2, ivec3(_16037, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _16108 = texelFetch(CsmMap3, ivec3(_16037, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _13267 = (((((1.0 - _10227.x) * (1.0 - _10227.y)) * float(_10289 <= _13259)) + ((_10227.x * (1.0 - _10227.y)) * float(_10289 <= _15930))) + (((1.0 - _10227.x) * _10227.y) * float(_10289 <= _16022))) + ((_10227.x * _10227.y) * float(_10289 <= _16108));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10481 = clamp(ivec2(floor(_10302)), ivec2(0), ivec2(_10305));
                                                        float _13255;
                                                        do
                                                        {
                                                            if (_9696 == 0u)
                                                            {
                                                                _13255 = texelFetch(CsmMap0, ivec3(_10481, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 1u)
                                                            {
                                                                _13255 = texelFetch(CsmMap1, ivec3(_10481, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9696 == 2u)
                                                            {
                                                                _13255 = texelFetch(CsmMap2, ivec3(_10481, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _13255 = texelFetch(CsmMap3, ivec3(_10481, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _13267 = float(_10289 <= _13255);
                                                    }
                                                    _13265 = _13267;
                                                }
                                                _13274 = _13265;
                                                break;
                                            } while(false);
                                            _13275 = mix(_13244, _13274, clamp((i_viewDepth - (_784.Csm.cascades[_13224].splitFar - _9668)) / _9668, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _13275 = _13244;
                                        }
                                        _13276 = _13275;
                                        break;
                                    } while(false);
                                    _13277 = _13276;
                                    break;
                                } while(false);
                                vec3 _5417 = -_1641.SunLight.direction;
                                vec3 _5424 = (_1641.SunLight.color * _1641.SunLight.intensity) * ((_5009 > 0.5) ? _13277 : 1.0);
                                vec3 _13326;
                                if (_5376 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10773 = (_13027 * _5382) - _1641.SunLight.direction;
                                    float _10776 = dot(_10773, _10773);
                                    vec3 _10782 = _10773 * inversesqrt(_10776);
                                    bvec3 _10784 = bvec3(_10776 > 9.9999999392252902907785028219223e-09);
                                    _13326 = ((((_5424 * _13029) * _5373) * pow(clamp(dot(_5117, -vec3(_10784.x ? _10782.x : _5417.x, _10784.y ? _10782.y : _5417.y, _10784.z ? _10782.z : _5417.z)), 0.0, 1.0), max(_5385, 0.5))) * max(_5376, 0.0)) * exp(-max(_5379, 0.0));
                                }
                                else
                                {
                                    _13326 = vec3(0.0);
                                }
                                float _10740 = dot(_13027, _5417);
                                _13354 = _13326 + ((((_5424 * _13029) * _5373) * ((max(0.0, (_10740 + _5390) / (1.0 + _5390)) - max(0.0, _10740)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _13354 = vec3(0.0);
                            }
                            uvec3 _10813 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1694.ClusterGridData.tileSizePx)), uvec2(_1694.ClusterGridData.gridX - 1u, _1694.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1694.ClusterGridData.zNear)) * _1694.ClusterGridData.sliceScale) + _1694.ClusterGridData.sliceBias), 0.0, float(_1694.ClusterGridData.gridZ - 1u))));
                            uint _10879 = (_10813.x + (_10813.y * _1694.ClusterGridData.gridX)) + ((_10813.z * _1694.ClusterGridData.gridX) * _1694.ClusterGridData.gridY);
                            vec3 _13353;
                            _13353 = _13354;
                            mat4 _12653[6];
                            mat4 _12663[6];
                            vec3 _13800;
                            for (uint _13352 = 0u; _13352 < LightGrid_1._data[_10879].count; _13353 = _13800, _13352++)
                            {
                                uint _5493 = LightGrid_1._data[_10879].offset + _13352;
                                if (LightIndexList_1._data[_5493] < _1694.ClusterGridData.numPointLights)
                                {
                                    vec3 _5523 = PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].position - i_worldPos;
                                    float _5525 = length(_5523);
                                    vec3 _5530 = _5523 / vec3(max(_5525, 9.9999997473787516355514526367188e-05));
                                    float _10887 = _5525 / PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].radius;
                                    float _10890 = _10887 * _10887;
                                    float _10895 = clamp(1.0 - (_10890 * _10890), 0.0, 1.0);
                                    float _10903 = (_10895 * _10895) / max(_5525 * _5525, 9.9999997473787516355514526367188e-05);
                                    vec3 _13801;
                                    if (_10903 > 0.0)
                                    {
                                        float _13439;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].flags & 8u) == 0u)
                                            {
                                                _13439 = 1.0;
                                                break;
                                            }
                                            float _13438;
                                            do
                                            {
                                                if (((_5009 < 0.5) || (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex >= _1295.pointShadowCount)) || (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex >= 4u))
                                                {
                                                    _13438 = 1.0;
                                                    break;
                                                }
                                                vec4 _12661 = _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].posType;
                                                vec4 _12662 = _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].params;
                                                _12663[0] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].vp[0u]);
                                                _12663[1] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].vp[1u]);
                                                _12663[2] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].vp[2u]);
                                                _12663[3] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].vp[3u]);
                                                _12663[4] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].vp[4u]);
                                                _12663[5] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].vp[5u]);
                                                float _10996 = length(i_worldPos - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].posType.xyz);
                                                float _11006 = dot(_13027, i_worldPos - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].posType.xyz) / max(_10996, 9.9999997473787516355514526367188e-05);
                                                vec3 _11026 = i_worldPos + (_13027 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10996) / max(_12662.z, 1.0)) * sqrt(clamp(1.0 - (_11006 * _11006), 0.0, 1.0)))));
                                                vec3 _11031 = _11026 - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex].posType.xyz;
                                                vec3 _10932 = _11031;
                                                uint _13427;
                                                if (_12661.w < 0.5)
                                                {
                                                    vec3 _10934 = abs(_11031);
                                                    uint _13428;
                                                    if ((_10934.x >= _10934.y) && (_10934.x >= _10934.z))
                                                    {
                                                        _13428 = (_10932.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13429;
                                                        if (_10934.y >= _10934.z)
                                                        {
                                                            _13429 = (_10932.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13429 = (_10932.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13428 = _13429;
                                                    }
                                                    _13427 = _13428;
                                                }
                                                else
                                                {
                                                    _13427 = 0u;
                                                }
                                                if (_13427 >= uint(_12662.y))
                                                {
                                                    _13438 = 1.0;
                                                    break;
                                                }
                                                vec4 _10935 = vec4(_11026, 1.0) * _12663[_13427];
                                                if (_10935.w <= _12662.x)
                                                {
                                                    _13438 = 1.0;
                                                    break;
                                                }
                                                float _11100 = _10935.x / _10935.w;
                                                float _11105 = _10935.y / _10935.w;
                                                if ((_12661.w >= 0.5) && ((abs(_11100) > 1.0) || (abs(_11105) > 1.0)))
                                                {
                                                    _13438 = 1.0;
                                                    break;
                                                }
                                                int _11125 = int(_12662.z);
                                                int _11137 = clamp(int(roundEven((((clamp(_11100, -1.0, 1.0) * 0.5) + 0.5) * float(_11125)) - 0.5)), 0, _11125 - 1);
                                                int _11149 = clamp(int(roundEven(((0.5 - (clamp(_11105, -1.0, 1.0) * 0.5)) * float(_11125)) - 0.5)), 0, _11125 - 1);
                                                int _11153 = int(_13427) * _11125;
                                                int _11157 = (_11153 + _11125) - 1;
                                                float _11162 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10935.w);
                                                int _11184 = clamp(_11137 + (-1), 0, _11125 - 1);
                                                int _11196 = clamp(clamp(_11149 + (-1), 0, _11125 - 1) + _11153, _11153, _11157);
                                                float _13434;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 0u)
                                                    {
                                                        _13434 = texelFetch(PointShadowMap0, ivec3(_11184, _11196, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 1u)
                                                    {
                                                        _13434 = texelFetch(PointShadowMap1, ivec3(_11184, _11196, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 2u)
                                                    {
                                                        _13434 = texelFetch(PointShadowMap2, ivec3(_11184, _11196, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13434 = texelFetch(PointShadowMap3, ivec3(_11184, _11196, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14555 = clamp(_11137, 0, _11125 - 1);
                                                int _14560 = clamp(clamp(_11149 + (-1), 0, _11125 - 1) + _11153, _11153, _11157);
                                                float _14617;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 0u)
                                                    {
                                                        _14617 = texelFetch(PointShadowMap0, ivec3(_14555, _14560, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 1u)
                                                    {
                                                        _14617 = texelFetch(PointShadowMap1, ivec3(_14555, _14560, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 2u)
                                                    {
                                                        _14617 = texelFetch(PointShadowMap2, ivec3(_14555, _14560, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14617 = texelFetch(PointShadowMap3, ivec3(_14555, _14560, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14636 = clamp(_11137 + 1, 0, _11125 - 1);
                                                int _14641 = clamp(clamp(_11149 + (-1), 0, _11125 - 1) + _11153, _11153, _11157);
                                                float _14698;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 0u)
                                                    {
                                                        _14698 = texelFetch(PointShadowMap0, ivec3(_14636, _14641, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 1u)
                                                    {
                                                        _14698 = texelFetch(PointShadowMap1, ivec3(_14636, _14641, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 2u)
                                                    {
                                                        _14698 = texelFetch(PointShadowMap2, ivec3(_14636, _14641, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14698 = texelFetch(PointShadowMap3, ivec3(_14636, _14641, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14723 = clamp(_11137 + (-1), 0, _11125 - 1);
                                                int _14728 = clamp(clamp(_11149, 0, _11125 - 1) + _11153, _11153, _11157);
                                                float _14785;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 0u)
                                                    {
                                                        _14785 = texelFetch(PointShadowMap0, ivec3(_14723, _14728, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 1u)
                                                    {
                                                        _14785 = texelFetch(PointShadowMap1, ivec3(_14723, _14728, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 2u)
                                                    {
                                                        _14785 = texelFetch(PointShadowMap2, ivec3(_14723, _14728, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14785 = texelFetch(PointShadowMap3, ivec3(_14723, _14728, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14802 = clamp(_11137, 0, _11125 - 1);
                                                int _14807 = clamp(clamp(_11149, 0, _11125 - 1) + _11153, _11153, _11157);
                                                float _14864;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 0u)
                                                    {
                                                        _14864 = texelFetch(PointShadowMap0, ivec3(_14802, _14807, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 1u)
                                                    {
                                                        _14864 = texelFetch(PointShadowMap1, ivec3(_14802, _14807, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 2u)
                                                    {
                                                        _14864 = texelFetch(PointShadowMap2, ivec3(_14802, _14807, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14864 = texelFetch(PointShadowMap3, ivec3(_14802, _14807, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14881 = clamp(_11137 + 1, 0, _11125 - 1);
                                                int _14886 = clamp(clamp(_11149, 0, _11125 - 1) + _11153, _11153, _11157);
                                                float _14943;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 0u)
                                                    {
                                                        _14943 = texelFetch(PointShadowMap0, ivec3(_14881, _14886, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 1u)
                                                    {
                                                        _14943 = texelFetch(PointShadowMap1, ivec3(_14881, _14886, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 2u)
                                                    {
                                                        _14943 = texelFetch(PointShadowMap2, ivec3(_14881, _14886, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14943 = texelFetch(PointShadowMap3, ivec3(_14881, _14886, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14971 = clamp(_11137 + (-1), 0, _11125 - 1);
                                                int _14976 = clamp(clamp(_11149 + 1, 0, _11125 - 1) + _11153, _11153, _11157);
                                                float _15033;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 0u)
                                                    {
                                                        _15033 = texelFetch(PointShadowMap0, ivec3(_14971, _14976, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 1u)
                                                    {
                                                        _15033 = texelFetch(PointShadowMap1, ivec3(_14971, _14976, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 2u)
                                                    {
                                                        _15033 = texelFetch(PointShadowMap2, ivec3(_14971, _14976, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15033 = texelFetch(PointShadowMap3, ivec3(_14971, _14976, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _15050 = clamp(_11137, 0, _11125 - 1);
                                                int _15055 = clamp(clamp(_11149 + 1, 0, _11125 - 1) + _11153, _11153, _11157);
                                                float _15112;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 0u)
                                                    {
                                                        _15112 = texelFetch(PointShadowMap0, ivec3(_15050, _15055, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 1u)
                                                    {
                                                        _15112 = texelFetch(PointShadowMap1, ivec3(_15050, _15055, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 2u)
                                                    {
                                                        _15112 = texelFetch(PointShadowMap2, ivec3(_15050, _15055, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15112 = texelFetch(PointShadowMap3, ivec3(_15050, _15055, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _15129 = clamp(_11137 + 1, 0, _11125 - 1);
                                                int _15134 = clamp(clamp(_11149 + 1, 0, _11125 - 1) + _11153, _11153, _11157);
                                                float _15191;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 0u)
                                                    {
                                                        _15191 = texelFetch(PointShadowMap0, ivec3(_15129, _15134, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 1u)
                                                    {
                                                        _15191 = texelFetch(PointShadowMap1, ivec3(_15129, _15134, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].shadowIndex == 2u)
                                                    {
                                                        _15191 = texelFetch(PointShadowMap2, ivec3(_15129, _15134, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15191 = texelFetch(PointShadowMap3, ivec3(_15129, _15134, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13438 = ((((((((float(_13434 >= (_10935.w - _11162)) + ((_14617 >= (_10935.w - _11162)) ? 2.0 : 0.0)) + float(_14698 >= (_10935.w - _11162))) + ((_14785 >= (_10935.w - _11162)) ? 2.0 : 0.0)) + ((_14864 >= (_10935.w - _11162)) ? 4.0 : 0.0)) + ((_14943 >= (_10935.w - _11162)) ? 2.0 : 0.0)) + float(_15033 >= (_10935.w - _11162))) + ((_15112 >= (_10935.w - _11162)) ? 2.0 : 0.0)) + float(_15191 >= (_10935.w - _11162))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13439 = _13438;
                                            break;
                                        } while(false);
                                        vec3 _5561 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5493]].intensity) * _10903) * (((_5376 > 0.001000000047497451305389404296875) && (_5009 > 0.5)) ? _13439 : 1.0);
                                        vec3 _13456;
                                        if (_5376 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11364 = _5530 + (_13027 * _5382);
                                            float _11367 = dot(_11364, _11364);
                                            vec3 _11373 = _11364 * inversesqrt(_11367);
                                            bvec3 _11375 = bvec3(_11367 > 9.9999999392252902907785028219223e-09);
                                            _13456 = ((((_5561 * _13029) * _5373) * pow(clamp(dot(_5117, -vec3(_11375.x ? _11373.x : _5530.x, _11375.y ? _11373.y : _5530.y, _11375.z ? _11373.z : _5530.z)), 0.0, 1.0), max(_5385, 0.5))) * max(_5376, 0.0)) * exp(-max(_5379, 0.0));
                                        }
                                        else
                                        {
                                            _13456 = vec3(0.0);
                                        }
                                        float _11331 = dot(_13027, _5530);
                                        _13801 = _13353 + (_13456 + ((((_5561 * _13029) * _5373) * ((max(0.0, (_11331 + _5390) / (1.0 + _5390)) - max(0.0, _11331)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13801 = _13353;
                                    }
                                    _13800 = _13801;
                                }
                                else
                                {
                                    uint _5580 = LightIndexList_1._data[_5493] - _1694.ClusterGridData.numPointLights;
                                    vec3 _5607 = SpotLightsBuffer_1._data[_5580].position - i_worldPos;
                                    float _5609 = length(_5607);
                                    vec3 _5614 = _5607 / vec3(max(_5609, 9.9999997473787516355514526367188e-05));
                                    float _11407 = _5609 / SpotLightsBuffer_1._data[_5580].radius;
                                    float _11410 = _11407 * _11407;
                                    float _11415 = clamp(1.0 - (_11410 * _11410), 0.0, 1.0);
                                    float _11432 = clamp((dot(-_5614, SpotLightsBuffer_1._data[_5580].direction) * SpotLightsBuffer_1._data[_5580].spotScale) + SpotLightsBuffer_1._data[_5580].spotOffset, 0.0, 1.0);
                                    float _5630 = ((_11415 * _11415) / max(_5609 * _5609, 9.9999997473787516355514526367188e-05)) * (_11432 * _11432);
                                    vec3 _13802;
                                    if (_5630 > 0.0)
                                    {
                                        float _13397;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5580].flags & 8u) == 0u)
                                            {
                                                _13397 = 1.0;
                                                break;
                                            }
                                            float _13396;
                                            do
                                            {
                                                if (((_5009 < 0.5) || (SpotLightsBuffer_1._data[_5580].shadowIndex >= _1295.pointShadowCount)) || (SpotLightsBuffer_1._data[_5580].shadowIndex >= 4u))
                                                {
                                                    _13396 = 1.0;
                                                    break;
                                                }
                                                vec4 _12651 = _1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].posType;
                                                vec4 _12652 = _1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].params;
                                                _12653[0] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].vp[0u]);
                                                _12653[1] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].vp[1u]);
                                                _12653[2] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].vp[2u]);
                                                _12653[3] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].vp[3u]);
                                                _12653[4] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].vp[4u]);
                                                _12653[5] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].vp[5u]);
                                                float _11528 = length(i_worldPos - _1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].posType.xyz);
                                                float _11538 = dot(_13027, i_worldPos - _1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].posType.xyz) / max(_11528, 9.9999997473787516355514526367188e-05);
                                                vec3 _11558 = i_worldPos + (_13027 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11528) / max(_12652.z, 1.0)) * sqrt(clamp(1.0 - (_11538 * _11538), 0.0, 1.0)))));
                                                vec3 _11563 = _11558 - _1295.PointShadows[SpotLightsBuffer_1._data[_5580].shadowIndex].posType.xyz;
                                                vec3 _11464 = _11563;
                                                uint _13385;
                                                if (_12651.w < 0.5)
                                                {
                                                    vec3 _11466 = abs(_11563);
                                                    uint _13386;
                                                    if ((_11466.x >= _11466.y) && (_11466.x >= _11466.z))
                                                    {
                                                        _13386 = (_11464.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13387;
                                                        if (_11466.y >= _11466.z)
                                                        {
                                                            _13387 = (_11464.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13387 = (_11464.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13386 = _13387;
                                                    }
                                                    _13385 = _13386;
                                                }
                                                else
                                                {
                                                    _13385 = 0u;
                                                }
                                                if (_13385 >= uint(_12652.y))
                                                {
                                                    _13396 = 1.0;
                                                    break;
                                                }
                                                vec4 _11467 = vec4(_11558, 1.0) * _12653[_13385];
                                                if (_11467.w <= _12652.x)
                                                {
                                                    _13396 = 1.0;
                                                    break;
                                                }
                                                float _11632 = _11467.x / _11467.w;
                                                float _11637 = _11467.y / _11467.w;
                                                if ((_12651.w >= 0.5) && ((abs(_11632) > 1.0) || (abs(_11637) > 1.0)))
                                                {
                                                    _13396 = 1.0;
                                                    break;
                                                }
                                                int _11657 = int(_12652.z);
                                                int _11669 = clamp(int(roundEven((((clamp(_11632, -1.0, 1.0) * 0.5) + 0.5) * float(_11657)) - 0.5)), 0, _11657 - 1);
                                                int _11681 = clamp(int(roundEven(((0.5 - (clamp(_11637, -1.0, 1.0) * 0.5)) * float(_11657)) - 0.5)), 0, _11657 - 1);
                                                int _11685 = int(_13385) * _11657;
                                                int _11689 = (_11685 + _11657) - 1;
                                                float _11694 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11467.w);
                                                int _11716 = clamp(_11669 + (-1), 0, _11657 - 1);
                                                int _11728 = clamp(clamp(_11681 + (-1), 0, _11657 - 1) + _11685, _11685, _11689);
                                                float _13392;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 0u)
                                                    {
                                                        _13392 = texelFetch(PointShadowMap0, ivec3(_11716, _11728, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 1u)
                                                    {
                                                        _13392 = texelFetch(PointShadowMap1, ivec3(_11716, _11728, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 2u)
                                                    {
                                                        _13392 = texelFetch(PointShadowMap2, ivec3(_11716, _11728, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13392 = texelFetch(PointShadowMap3, ivec3(_11716, _11728, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13897 = clamp(_11669, 0, _11657 - 1);
                                                int _13902 = clamp(clamp(_11681 + (-1), 0, _11657 - 1) + _11685, _11685, _11689);
                                                float _13959;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 0u)
                                                    {
                                                        _13959 = texelFetch(PointShadowMap0, ivec3(_13897, _13902, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 1u)
                                                    {
                                                        _13959 = texelFetch(PointShadowMap1, ivec3(_13897, _13902, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 2u)
                                                    {
                                                        _13959 = texelFetch(PointShadowMap2, ivec3(_13897, _13902, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13959 = texelFetch(PointShadowMap3, ivec3(_13897, _13902, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13978 = clamp(_11669 + 1, 0, _11657 - 1);
                                                int _13983 = clamp(clamp(_11681 + (-1), 0, _11657 - 1) + _11685, _11685, _11689);
                                                float _14040;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 0u)
                                                    {
                                                        _14040 = texelFetch(PointShadowMap0, ivec3(_13978, _13983, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 1u)
                                                    {
                                                        _14040 = texelFetch(PointShadowMap1, ivec3(_13978, _13983, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 2u)
                                                    {
                                                        _14040 = texelFetch(PointShadowMap2, ivec3(_13978, _13983, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14040 = texelFetch(PointShadowMap3, ivec3(_13978, _13983, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14065 = clamp(_11669 + (-1), 0, _11657 - 1);
                                                int _14070 = clamp(clamp(_11681, 0, _11657 - 1) + _11685, _11685, _11689);
                                                float _14127;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 0u)
                                                    {
                                                        _14127 = texelFetch(PointShadowMap0, ivec3(_14065, _14070, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 1u)
                                                    {
                                                        _14127 = texelFetch(PointShadowMap1, ivec3(_14065, _14070, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 2u)
                                                    {
                                                        _14127 = texelFetch(PointShadowMap2, ivec3(_14065, _14070, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14127 = texelFetch(PointShadowMap3, ivec3(_14065, _14070, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14144 = clamp(_11669, 0, _11657 - 1);
                                                int _14149 = clamp(clamp(_11681, 0, _11657 - 1) + _11685, _11685, _11689);
                                                float _14206;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 0u)
                                                    {
                                                        _14206 = texelFetch(PointShadowMap0, ivec3(_14144, _14149, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 1u)
                                                    {
                                                        _14206 = texelFetch(PointShadowMap1, ivec3(_14144, _14149, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 2u)
                                                    {
                                                        _14206 = texelFetch(PointShadowMap2, ivec3(_14144, _14149, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14206 = texelFetch(PointShadowMap3, ivec3(_14144, _14149, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14223 = clamp(_11669 + 1, 0, _11657 - 1);
                                                int _14228 = clamp(clamp(_11681, 0, _11657 - 1) + _11685, _11685, _11689);
                                                float _14285;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 0u)
                                                    {
                                                        _14285 = texelFetch(PointShadowMap0, ivec3(_14223, _14228, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 1u)
                                                    {
                                                        _14285 = texelFetch(PointShadowMap1, ivec3(_14223, _14228, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 2u)
                                                    {
                                                        _14285 = texelFetch(PointShadowMap2, ivec3(_14223, _14228, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14285 = texelFetch(PointShadowMap3, ivec3(_14223, _14228, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14313 = clamp(_11669 + (-1), 0, _11657 - 1);
                                                int _14318 = clamp(clamp(_11681 + 1, 0, _11657 - 1) + _11685, _11685, _11689);
                                                float _14375;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 0u)
                                                    {
                                                        _14375 = texelFetch(PointShadowMap0, ivec3(_14313, _14318, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 1u)
                                                    {
                                                        _14375 = texelFetch(PointShadowMap1, ivec3(_14313, _14318, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 2u)
                                                    {
                                                        _14375 = texelFetch(PointShadowMap2, ivec3(_14313, _14318, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14375 = texelFetch(PointShadowMap3, ivec3(_14313, _14318, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14392 = clamp(_11669, 0, _11657 - 1);
                                                int _14397 = clamp(clamp(_11681 + 1, 0, _11657 - 1) + _11685, _11685, _11689);
                                                float _14454;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 0u)
                                                    {
                                                        _14454 = texelFetch(PointShadowMap0, ivec3(_14392, _14397, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 1u)
                                                    {
                                                        _14454 = texelFetch(PointShadowMap1, ivec3(_14392, _14397, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 2u)
                                                    {
                                                        _14454 = texelFetch(PointShadowMap2, ivec3(_14392, _14397, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14454 = texelFetch(PointShadowMap3, ivec3(_14392, _14397, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14471 = clamp(_11669 + 1, 0, _11657 - 1);
                                                int _14476 = clamp(clamp(_11681 + 1, 0, _11657 - 1) + _11685, _11685, _11689);
                                                float _14533;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 0u)
                                                    {
                                                        _14533 = texelFetch(PointShadowMap0, ivec3(_14471, _14476, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 1u)
                                                    {
                                                        _14533 = texelFetch(PointShadowMap1, ivec3(_14471, _14476, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5580].shadowIndex == 2u)
                                                    {
                                                        _14533 = texelFetch(PointShadowMap2, ivec3(_14471, _14476, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14533 = texelFetch(PointShadowMap3, ivec3(_14471, _14476, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13396 = ((((((((float(_13392 >= (_11467.w - _11694)) + ((_13959 >= (_11467.w - _11694)) ? 2.0 : 0.0)) + float(_14040 >= (_11467.w - _11694))) + ((_14127 >= (_11467.w - _11694)) ? 2.0 : 0.0)) + ((_14206 >= (_11467.w - _11694)) ? 4.0 : 0.0)) + ((_14285 >= (_11467.w - _11694)) ? 2.0 : 0.0)) + float(_14375 >= (_11467.w - _11694))) + ((_14454 >= (_11467.w - _11694)) ? 2.0 : 0.0)) + float(_14533 >= (_11467.w - _11694))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13397 = _13396;
                                            break;
                                        } while(false);
                                        vec3 _5657 = ((SpotLightsBuffer_1._data[_5580].color * SpotLightsBuffer_1._data[_5580].intensity) * _5630) * (((_5376 > 0.001000000047497451305389404296875) && (_5009 > 0.5)) ? _13397 : 1.0);
                                        vec3 _13417;
                                        if (_5376 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11896 = _5614 + (_13027 * _5382);
                                            float _11899 = dot(_11896, _11896);
                                            vec3 _11905 = _11896 * inversesqrt(_11899);
                                            bvec3 _11907 = bvec3(_11899 > 9.9999999392252902907785028219223e-09);
                                            _13417 = ((((_5657 * _13029) * _5373) * pow(clamp(dot(_5117, -vec3(_11907.x ? _11905.x : _5614.x, _11907.y ? _11905.y : _5614.y, _11907.z ? _11905.z : _5614.z)), 0.0, 1.0), max(_5385, 0.5))) * max(_5376, 0.0)) * exp(-max(_5379, 0.0));
                                        }
                                        else
                                        {
                                            _13417 = vec3(0.0);
                                        }
                                        float _11863 = dot(_13027, _5614);
                                        _13802 = _13353 + (_13417 + ((((_5657 * _13029) * _5373) * ((max(0.0, (_11863 + _5390) / (1.0 + _5390)) - max(0.0, _11863)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13802 = _13353;
                                    }
                                    _13800 = _13802;
                                }
                            }
                            _13492 = _5299 + (_13353 * _5393);
                        }
                        else
                        {
                            _13492 = _5299;
                        }
                        _13491 = _13492;
                    }
                    else
                    {
                        _13491 = _5299;
                    }
                    _13490 = _13491;
                }
                _13489 = _13490;
            }
            else
            {
                vec3 _13493;
                if (((i_sssH.w > 0.5) || ((_4918 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5702 = -_1641.SunLight.direction;
                    bvec3 _5703 = bvec3(_1631.Globals.hasSun != 0u);
                    vec3 _5712 = _1641.SunLight.color * _1641.SunLight.intensity;
                    bvec3 _5713 = bvec3(_1631.Globals.hasSun != 0u);
                    vec3 _13223;
                    do
                    {
                        float _11951 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11951 <= 0.001000000047497451305389404296875)
                        {
                            _13223 = _5299;
                            break;
                        }
                        float _11965 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11984 = clamp(min(clamp((dot(_13027, vec3(_5703.x ? _5702.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5703.y ? _5702.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5703.z ? _5702.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11965) / (1.0 + _11965), 0.0, 1.0), clamp(dot(_5299, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_13029 * vec3(_5713.x ? _5712.x : vec3(1.0).x, _5713.y ? _5712.y : vec3(1.0).y, _5713.z ? _5712.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11965 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11992 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11984 * 2.0));
                        vec3 _11999 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11984 - 0.5) * 2.0));
                        bvec3 _12000 = bvec3(_11984 < 0.5);
                        vec3 _12001 = vec3(_12000.x ? _11992.x : _11999.x, _12000.y ? _11992.y : _11999.y, _12000.z ? _11992.z : _11999.z);
                        _13223 = mix(_5299, _5299 * (_12001 / vec3(max(dot(_12001, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11951));
                        break;
                    } while(false);
                    _13493 = _13223;
                }
                else
                {
                    _13493 = _5299;
                }
                _13489 = _13493;
            }
            _13488 = _13489;
        }
        else
        {
            _13488 = _5299;
        }
        vec3 _5741 = _13488 + i_emissive;
        vec3 _13609;
        if (_4925 == 1)
        {
            _13609 = _13029 + i_emissive;
        }
        else
        {
            vec3 _13610;
            if (_4925 == 2)
            {
                vec3 _5758 = -_1641.SunLight.direction;
                bvec3 _5759 = bvec3(_1631.Globals.hasSun != 0u);
                vec3 _5760 = vec3(_5759.x ? _5758.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5759.y ? _5758.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5759.z ? _5758.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5768 = _1641.SunLight.color * _1641.SunLight.intensity;
                bvec3 _5769 = bvec3(_1631.Globals.hasSun != 0u);
                float _12036 = clamp(dot(_13027, normalize(_5117 + _5760)), 0.0, 1.0);
                float _12054 = ((_12036 * _12036) * (-0.999997437000274658203125)) + 1.0;
                _13610 = _5741 + ((vec3(_5769.x ? _5768.x : vec3(1.0).x, _5769.y ? _5768.y : vec3(1.0).y, _5769.z ? _5768.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _12054) * _12054, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(clamp(1.0 - clamp(dot(_13027, _5117), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_13027, _5760), 0.0, 1.0));
            }
            else
            {
                vec3 _13611;
                if (_4925 == 3)
                {
                    vec3 _12076 = reflect(-_5117, _13027);
                    vec3 _12107 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12076.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _12116 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12076.y * (-2.5), 0.0, 1.0)));
                    bvec3 _12117 = bvec3(_12076.y >= 0.0);
                    vec3 _12125 = mix(vec3(0.07999999821186065673828125), _13029, vec3(0.85000002384185791015625));
                    _13611 = (_5741 * 0.3499999940395355224609375) + ((vec3(_12117.x ? _12107.x : _12116.x, _12117.y ? _12107.y : _12116.y, _12117.z ? _12107.z : _12116.z) * (_12125 + ((vec3(1.0) - _12125) * pow(clamp(1.0 - clamp(dot(_13027, _5117), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_5146 * 0.75)));
                }
                else
                {
                    vec3 _13612;
                    if (_4925 == 4)
                    {
                        _13612 = (_13029 * (0.3499999940395355224609375 + (pow(clamp(1.0 - clamp(dot(_13027, _5117), 0.0, 1.0), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13613;
                        if (_4925 == 5)
                        {
                            vec3 _5813 = -_1641.SunLight.direction;
                            bvec3 _5814 = bvec3(_1631.Globals.hasSun != 0u);
                            vec3 _5815 = vec3(_5814.x ? _5813.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5814.y ? _5813.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5814.z ? _5813.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5823 = _1641.SunLight.color * _1641.SunLight.intensity;
                            bvec3 _5824 = bvec3(_1631.Globals.hasSun != 0u);
                            vec3 _5825 = vec3(_5824.x ? _5823.x : vec3(1.0).x, _5824.y ? _5823.y : vec3(1.0).y, _5824.z ? _5823.z : vec3(1.0).z);
                            float _12180 = dot(_13027, _5815);
                            _13613 = ((((_13029 * _5825) * ((_12180 > 0.550000011920928955078125) ? 1.0 : ((_12180 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5825 * ((step(0.959999978542327880859375, clamp(dot(_13027, normalize(_5117 + _5815)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_13027, _5117), 0.0, 1.0)) * 0.25)))) * _6224) + i_emissive;
                        }
                        else
                        {
                            vec3 _13614;
                            if (_4925 == 6)
                            {
                                vec3 _12229 = _13029 * 2.2000000476837158203125;
                                bvec3 _12230 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13614 = vec3(_12230.x ? i_emissive.x : _12229.x, _12230.y ? i_emissive.y : _12229.y, _12230.z ? i_emissive.z : _12229.z);
                            }
                            else
                            {
                                _13614 = _5741;
                            }
                            _13613 = _13614;
                        }
                        _13612 = _13613;
                    }
                    _13611 = _13612;
                }
                _13610 = _13611;
            }
            _13609 = _13610;
        }
        float _13626;
        if ((_4918 & 8388608u) != 0u)
        {
            _13626 = i_baseColor.w * _13025;
        }
        else
        {
            _13626 = i_baseColor.w;
        }
        vec3 _13624;
        if (_4930 > 0.0040000001899898052215576171875)
        {
            vec3 _5868 = -_1641.SunLight.direction;
            bvec3 _5869 = bvec3(_1631.Globals.hasSun != 0u);
            vec3 _5870 = vec3(_5869.x ? _5868.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5869.y ? _5868.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5869.z ? _5868.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5878 = _1641.SunLight.color * _1641.SunLight.intensity;
            bvec3 _5879 = bvec3(_1631.Globals.hasSun != 0u);
            float _12251 = clamp(dot(_13027, normalize(_5117 + _5870)), 0.0, 1.0);
            float _12269 = ((_12251 * _12251) * (-0.999997437000274658203125)) + 1.0;
            vec3 _12291 = reflect(-_5117, _13027);
            vec3 _12322 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12291.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12331 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12291.y * (-2.5), 0.0, 1.0)));
            bvec3 _12332 = bvec3(_12291.y >= 0.0);
            _13624 = _13609 + ((((vec3(_5879.x ? _5878.x : vec3(1.0).x, _5879.y ? _5878.y : vec3(1.0).y, _5879.z ? _5878.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _12269) * _12269, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(clamp(1.0 - clamp(dot(_13027, _5117), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_13027, _5870), 0.0, 1.0)) + ((((vec3(_12332.x ? _12322.x : _12331.x, _12332.y ? _12322.y : _12331.y, _12332.z ? _12322.z : _12331.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_13027, _5117), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(clamp(1.0 - _5157, 0.0, 1.0), 5.0)))) * 0.550000011920928955078125)) * _4930);
        }
        else
        {
            _13624 = _13609;
        }
        vec3 _13627;
        float _13637;
        if (_4935 > 0.0040000001899898052215576171875)
        {
            float _5916 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(clamp(1.0 - _5157, 0.0, 1.0), 5.0));
            vec3 _12362 = reflect(-_5117, _13027);
            vec3 _12393 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12362.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12402 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12362.y * (-2.5), 0.0, 1.0)));
            bvec3 _12403 = bvec3(_12362.y >= 0.0);
            vec3 _12411 = mix(vec3(0.07999999821186065673828125), mix(_13029, vec3(1.0), vec3(_5916)), vec3(0.85000002384185791015625));
            _13637 = mix(_13626, clamp((_5916 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4935);
            _13627 = mix(_13624, (((vec3(_12403.x ? _12393.x : _12402.x, _12403.y ? _12393.y : _12402.y, _12403.z ? _12393.z : _12402.z) * (_12411 + ((vec3(1.0) - _12411) * pow(clamp(1.0 - clamp(dot(_13027, _5117), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_5146 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13624 * 0.3499999940395355224609375), vec3(_4935));
        }
        else
        {
            _13637 = _13626;
            _13627 = _13624;
        }
        vec3 _13629;
        if (i_fogParams.z > 0.0)
        {
            _13629 = mix(_13627, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13629 = _13627;
        }
        vec3 _13631;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13630;
            if (_1631.Globals.hasSun != 0u)
            {
                _13630 = mix(i_aerialColor.xyz, _1641.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_5117, -_1641.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13630 = i_aerialColor.xyz;
            }
            _13631 = mix(_13629, _13630, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13631 = _13629;
        }
        if (_4925 == 1)
        {
            vec3 _12440 = clamp(_13631, vec3(0.0), vec3(1.0));
            _13640 = vec4(mix(pow((_12440 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12440 * vec3(0.077399380505084991455078125), step(_12440, vec3(0.040449999272823333740234375))), _13637);
            break;
        }
        uint _6062 = (_1631.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13633;
        do
        {
            if (_6062 == 1u)
            {
                vec3 _12485 = max(_13631, vec3(0.0));
                vec3 _12503 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12485), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12485), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12485)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12530 = _12503 * _12503;
                vec3 _12533 = _12530 * _12530;
                vec3 _12558 = (((((((_12533 * 15.5) * _12530) - ((_12533 * 40.1399993896484375) * _12503)) + (_12533 * 31.95999908447265625)) - ((_12530 * 6.868000030517578125) * _12503)) + (_12530 * 0.4298000037670135498046875)) + (_12503 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12516 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12558), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12558), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12558)), vec3(0.0), vec3(1.0));
                _13633 = mix(vec3(0.0), pow(max(_12516, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12516));
                break;
            }
            if (_6062 == 2u)
            {
                vec3 _13632;
                do
                {
                    vec3 _12571 = max(_13631, vec3(0.0));
                    vec3 _12561 = _12571;
                    float _12579 = min(_12561.x, min(_12561.y, _12561.z));
                    _12561 = _12571 - vec3((_12579 < 0.07999999821186065673828125) ? (_12579 - ((6.25 * _12579) * _12579)) : 0.039999999105930328369140625);
                    float _12594 = _12561.x;
                    float _12596 = _12561.y;
                    float _12598 = _12561.z;
                    float _12600 = max(_12594, max(_12596, _12598));
                    if (_12600 < 0.7599999904632568359375)
                    {
                        _13632 = _12561;
                        break;
                    }
                    float _12610 = 1.0 - (0.057599999010562896728515625 / (_12600 + (-0.519999980926513671875)));
                    vec3 _12614 = _12561;
                    vec3 _12615 = _12614 * (_12610 / _12600);
                    _12561 = _12615;
                    _13632 = mix(_12615, vec3(_12610), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12600 - _12610)) + 1.0))));
                    break;
                } while(false);
                _13633 = _13632;
                break;
            }
            _13633 = clamp((_13631 * ((_13631 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13631 * ((_13631 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13640 = vec4(_13633, _13637);
        break;
    } while(false);
    _entryPointOutput = _13640;
}

