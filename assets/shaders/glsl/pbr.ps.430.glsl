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
} _1301;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1620;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1630;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1683;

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
} _1900;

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
    vec4 _13576;
    do
    {
        vec2 _4878 = vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0);
        vec2 _4886 = (i_uv * _4878) + i_uvXform.zw;
        vec3 _4889 = dFdx(i_worldPos);
        vec3 _4892 = dFdy(i_worldPos);
        vec2 _4622 = dFdx(_4886);
        vec2 _4623 = dFdy(_4886);
        uint _4903 = uint(max(i_texInfo.z, 0.0));
        int _4910 = int((_4903 >> 1u) & 15u);
        float _4915 = float((_4903 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4920 = float((_4903 >> 12u) & 127u) * 0.0078740157186985015869140625;
        uint _4939 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _12961;
        vec2 _12962;
        vec3 _12965;
        if ((_4903 & 1u) != 0u)
        {
            vec2 _12959;
            if ((_4939 & 128u) != 0u)
            {
                vec2 _6074 = min(i_uvXform.zw, i_uvXform.zw + _4878) * i_texInfo.xy;
                vec2 _6057 = _6074;
                vec2 _6081 = max(i_uvXform.zw, i_uvXform.zw + _4878) * i_texInfo.xy;
                vec2 _6058 = _6081;
                vec2 _6059 = max(abs(_4622), abs(_4623)) * i_texInfo.xy;
                float _6094 = max(max(_6059.x, _6059.y), 9.9999999747524270787835121154785e-07);
                float _6117 = clamp(exp2(ceil(log2(_6094))), 1.0, max(1.0, exp2(floor(log2(max(min(_6058.x - _6057.x, _6058.y - _6057.y), 1.0)))) * 0.5));
                float _6121 = min(1.0, _6117 / _6094);
                vec2 _6153 = (_6074 + _6081) * 0.5;
                _4622 *= _6121;
                _4623 *= _6121;
                _12959 = clamp(_4886 * i_texInfo.xy, min((ceil((_6074 / vec2(_6117)) - vec2(0.001000000047497451305389404296875)) + vec2(0.5)) * _6117, _6153), max((floor((_6081 / vec2(_6117)) + vec2(0.001000000047497451305389404296875)) - vec2(0.5)) * _6117, _6153)) / i_texInfo.xy;
            }
            else
            {
                _12959 = _4886;
            }
            vec4 _4967 = textureGrad(AlbedoMap, _12959, _4622, _4623);
            vec4 _4642 = _4967;
            _12965 = i_baseColor.xyz * _4967.xyz;
            _12962 = _12959;
            _12961 = _4642.w;
        }
        else
        {
            _12965 = i_baseColor.xyz;
            _12962 = _4886;
            _12961 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12961) < i_normalInfo.y))
        {
            discard;
        }
        float _4994 = float(_4939 & 1u);
        uint _4997 = (_4939 >> 1u) & 63u;
        vec3 _5000 = normalize(i_normal);
        vec3 _12963;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _5011 = textureGrad(NormalMap, _12962, _4622, _4623);
            vec4 _4648 = _5011;
            vec2 _5016 = (_5011.xy * 2.0) - vec2(1.0);
            vec2 _4649 = _5016;
            vec3 _4651 = vec3(_4649.x, -_4649.y, (_4648.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_5016, _5016))) : ((_4648.z * 2.0) - 1.0));
            vec3 _5040 = cross(_4892, _5000);
            vec3 _5043 = cross(_5000, _4889);
            vec3 _5052 = (_5040 * _4622.x) + (_5043 * _4623.x);
            vec3 _5061 = (_5040 * _4622.y) + (_5043 * _4623.y);
            float _5070 = inversesqrt(max(max(dot(_5052, _5052), dot(_5061, _5061)), 9.9999999600419720025001879548654e-13));
            _12963 = normalize(mix(_5000, normalize(((_5052 * (_4651.x * _5070)) + (_5061 * (_4651.y * _5070))) + (_5000 * _4651.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12963 = _5000;
        }
        vec3 _5102 = normalize(i_toCam);
        vec3 _5109 = dFdx(_12963);
        vec3 _5111 = dFdy(_12963);
        float _5131 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_5109, _5109) + dot(_5111, _5111))), 0.0, 1.0)), 0.04500000178813934326171875);
        uvec2 _6168 = uvec2(textureSize(AoMap, 0));
        vec4 _6206 = texelFetch(AoMap, ivec3(min(ivec2(gl_FragCoord.xy), (ivec2(int(_6168.x), int(_6168.y)) - ivec2(1))), 0).xy, 0);
        float _6207 = _6206.x;
        float _5142 = max(dot(_12963, _5102), 9.9999997473787516355514526367188e-05);
        vec3 _5146 = mix(vec3(0.039999999105930328369140625), _12965, vec3(i_material.x));
        vec2 _6224 = (clamp(vec2(clamp(_5142, 0.0, 1.0), clamp(_5131, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _6226 = ivec2(_6224);
        ivec2 _6210 = _6226;
        ivec2 _6230 = min((_6226 + ivec2(1)), ivec2(31));
        ivec2 _6211 = _6230;
        vec2 _6212 = _6224 - vec2(_6226);
        vec2 _4666 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_6226, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_6211.x, _6210.y, 0).xy, 0).xy), vec2(_6212.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_6210.x, _6211.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_6230, 0).xy, 0).xy), vec2(_6212.x)), vec2(_6212.y));
        vec3 _5158 = (_5146 * _4666.x) + vec3(_4666.y);
        float _5166 = 1.0 - clamp(_4666.x + _4666.y, 0.0, 1.0);
        vec3 _5173 = _5146 + ((vec3(1.0) - _5146) * vec3(0.0476190485060214996337890625));
        vec3 _5188 = _5158 + (((_5158 * _5173) * _5166) / max(vec3(1.0) - (_5173 * _5166), vec3(9.9999997473787516355514526367188e-05)));
        float _6317 = _5131 * _5131;
        float _6320 = clamp(1.0 - _6317, 0.0, 1.0);
        vec4 _5230 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4678 = _5230;
        vec3 _4680 = _12963;
        vec3 _6411 = (((((((_1900.Ibl.sh[0].xyz + (_1900.Ibl.sh[1].xyz * _4680.y)) + (_1900.Ibl.sh[2].xyz * _4680.z)) + (_1900.Ibl.sh[3].xyz * _4680.x)) + (_1900.Ibl.sh[4].xyz * (_4680.x * _4680.y))) + (_1900.Ibl.sh[5].xyz * (_4680.y * _4680.z))) + (_1900.Ibl.sh[6].xyz * (((3.0 * _4680.z) * _4680.z) - 1.0))) + (_1900.Ibl.sh[7].xyz * (_4680.x * _4680.z))) + (_1900.Ibl.sh[8].xyz * ((_4680.x * _4680.x) - (_4680.y * _4680.y)));
        vec3 _4682 = normalize(mix(_12963, (_12963 * (2.0 * dot(_12963, _5102))) - _5102, vec3(_6320 * (sqrt(_6320) + _6317))));
        vec3 _6498 = (((((((_1900.Ibl.sh[0].xyz + (_1900.Ibl.sh[1].xyz * _4682.y)) + (_1900.Ibl.sh[2].xyz * _4682.z)) + (_1900.Ibl.sh[3].xyz * _4682.x)) + (_1900.Ibl.sh[4].xyz * (_4682.x * _4682.y))) + (_1900.Ibl.sh[5].xyz * (_4682.y * _4682.z))) + (_1900.Ibl.sh[6].xyz * (((3.0 * _4682.z) * _4682.z) - 1.0))) + (_1900.Ibl.sh[7].xyz * (_4682.x * _4682.z))) + (_1900.Ibl.sh[8].xyz * ((_4682.x * _4682.x) - (_4682.y * _4682.y)));
        vec3 _13074;
        if (_1620.Globals.hasSun != 0u)
        {
            vec3 _12966;
            do
            {
                float _6790 = clamp(dot(_12963, -_1630.SunLight.direction), 0.0, 1.0);
                if (_6790 <= 0.0)
                {
                    _12966 = vec3(0.0);
                    break;
                }
                vec3 _6799 = normalize(_5102 - _1630.SunLight.direction);
                float _6805 = max(dot(_12963, _5102), 9.9999997473787516355514526367188e-05);
                float _6810 = clamp(dot(_12963, _6799), 0.0, 1.0);
                vec3 _6821 = mix(vec3(0.039999999105930328369140625), _12965, vec3(i_material.x));
                float _6865 = clamp(1.0 - clamp(dot(_5102, _6799), 0.0, 1.0), 0.0, 1.0);
                float _6868 = _6865 * _6865;
                vec3 _6879 = _6821 + ((vec3(1.0) - _6821) * ((_6868 * _6868) * _6865));
                float _6887 = max(_5131, 0.04500000178813934326171875);
                float _6890 = _6887 * _6887;
                float _6893 = _6890 * _6890;
                float _6901 = max(((_6810 * _6810) * (_6893 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6915 = max(_5131, 0.04500000178813934326171875);
                float _6922 = ((_6915 * _6915) * _6915) * _6915;
                _12966 = ((((((vec3(1.0) - _6879) * (1.0 - i_material.x)) * _12965) * vec3(0.3183098733425140380859375)) + (_6879 * ((_6893 / ((3.1415927410125732421875 * _6901) * _6901)) * (0.5 / max((_6790 * sqrt(((_6805 * _6805) * (1.0 - _6922)) + _6922)) + (_6805 * sqrt(((_6790 * _6790) * (1.0 - _6922)) + _6922)), 9.9999997473787516355514526367188e-06))))) * (_1630.SunLight.color * _1630.SunLight.intensity)) * _6790;
                break;
            } while(false);
            vec3 _13045;
            if ((_4994 > 0.5) && any(greaterThan(_12966, vec3(0.0))))
            {
                float _13020;
                do
                {
                    if (i_sunFromRt > 1.5)
                    {
                        _13020 = 1.0;
                        break;
                    }
                    if (i_sunFromRt > 0.5)
                    {
                        _13020 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _13019;
                    do
                    {
                        uint _12967;
                        _12967 = 0u;
                        uint _7017;
                        for (; (_12967 < _784.Csm.cascadeCount) && (i_viewDepth > _784.Csm.cascades[_12967].splitFar); _12967 = _7017)
                        {
                            _7017 = _12967 + uint(1);
                        }
                        if (_12967 >= _784.Csm.cascadeCount)
                        {
                            _13019 = 1.0;
                            break;
                        }
                        float _12987;
                        do
                        {
                            vec4 _7151 = vec4(i_worldPos + (_12963 * (_784.Csm.normalBias * _784.Csm.cascades[_12967].texelWorldSize)), 1.0) * _784.Csm.cascades[_12967].viewProj;
                            vec3 _7092 = _7151.xyz;
                            if (any(greaterThan(abs(_7151.xy), vec2(1.0))) || (_7092.z > 1.0))
                            {
                                _12987 = 1.0;
                                break;
                            }
                            float _7171 = _7092.z - (_784.Csm.depthBias / _784.Csm.cascades[_12967].depthRange);
                            vec2 _7184 = vec2((_7092.x * 0.5) + 0.5, 0.5 - (_7092.y * 0.5)) * _784.Csm.shadowMapSize;
                            int _7187 = int(_784.Csm.shadowMapSize) - 1;
                            vec2 _7190 = _7184 - vec2(0.5);
                            float _12978;
                            if (_784.Csm.pcfTaps >= 9u)
                            {
                                vec2 _7198 = floor(_7184);
                                vec2 _7100 = _7190 - _7198;
                                float _7101[3] = float[]((0.5 * (0.5 - _7100.x)) * (0.5 - _7100.x), 0.75 - (_7100.x * _7100.x), (0.5 * (0.5 + _7100.x)) * (0.5 + _7100.x));
                                float _7102[3] = float[]((0.5 * (0.5 - _7100.y)) * (0.5 - _7100.y), 0.75 - (_7100.y * _7100.y), (0.5 * (0.5 + _7100.y)) * (0.5 + _7100.y));
                                ivec2 _7268 = clamp(ivec2(_7198) + ivec2(-1), ivec2(0), ivec2(_7187));
                                float _12983;
                                do
                                {
                                    if (_12967 == 0u)
                                    {
                                        _12983 = texelFetch(CsmMap0, ivec3(_7268, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 1u)
                                    {
                                        _12983 = texelFetch(CsmMap1, ivec3(_7268, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 2u)
                                    {
                                        _12983 = texelFetch(CsmMap2, ivec3(_7268, 0).xy, 0).x;
                                        break;
                                    }
                                    _12983 = texelFetch(CsmMap3, ivec3(_7268, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19212 = clamp(ivec2(_7198) + ivec2(0, -1), ivec2(0), ivec2(_7187));
                                float _19273;
                                do
                                {
                                    if (_12967 == 0u)
                                    {
                                        _19273 = texelFetch(CsmMap0, ivec3(_19212, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 1u)
                                    {
                                        _19273 = texelFetch(CsmMap1, ivec3(_19212, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 2u)
                                    {
                                        _19273 = texelFetch(CsmMap2, ivec3(_19212, 0).xy, 0).x;
                                        break;
                                    }
                                    _19273 = texelFetch(CsmMap3, ivec3(_19212, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19292 = clamp(ivec2(_7198) + ivec2(1, -1), ivec2(0), ivec2(_7187));
                                float _19353;
                                do
                                {
                                    if (_12967 == 0u)
                                    {
                                        _19353 = texelFetch(CsmMap0, ivec3(_19292, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 1u)
                                    {
                                        _19353 = texelFetch(CsmMap1, ivec3(_19292, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 2u)
                                    {
                                        _19353 = texelFetch(CsmMap2, ivec3(_19292, 0).xy, 0).x;
                                        break;
                                    }
                                    _19353 = texelFetch(CsmMap3, ivec3(_19292, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19376 = clamp(ivec2(_7198) + ivec2(-1, 0), ivec2(0), ivec2(_7187));
                                float _19437;
                                do
                                {
                                    if (_12967 == 0u)
                                    {
                                        _19437 = texelFetch(CsmMap0, ivec3(_19376, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 1u)
                                    {
                                        _19437 = texelFetch(CsmMap1, ivec3(_19376, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 2u)
                                    {
                                        _19437 = texelFetch(CsmMap2, ivec3(_19376, 0).xy, 0).x;
                                        break;
                                    }
                                    _19437 = texelFetch(CsmMap3, ivec3(_19376, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19454 = clamp(ivec2(_7198), ivec2(0), ivec2(_7187));
                                float _19515;
                                do
                                {
                                    if (_12967 == 0u)
                                    {
                                        _19515 = texelFetch(CsmMap0, ivec3(_19454, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 1u)
                                    {
                                        _19515 = texelFetch(CsmMap1, ivec3(_19454, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 2u)
                                    {
                                        _19515 = texelFetch(CsmMap2, ivec3(_19454, 0).xy, 0).x;
                                        break;
                                    }
                                    _19515 = texelFetch(CsmMap3, ivec3(_19454, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19532 = clamp(ivec2(_7198) + ivec2(1, 0), ivec2(0), ivec2(_7187));
                                float _19593;
                                do
                                {
                                    if (_12967 == 0u)
                                    {
                                        _19593 = texelFetch(CsmMap0, ivec3(_19532, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 1u)
                                    {
                                        _19593 = texelFetch(CsmMap1, ivec3(_19532, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 2u)
                                    {
                                        _19593 = texelFetch(CsmMap2, ivec3(_19532, 0).xy, 0).x;
                                        break;
                                    }
                                    _19593 = texelFetch(CsmMap3, ivec3(_19532, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19619 = clamp(ivec2(_7198) + ivec2(-1, 1), ivec2(0), ivec2(_7187));
                                float _19680;
                                do
                                {
                                    if (_12967 == 0u)
                                    {
                                        _19680 = texelFetch(CsmMap0, ivec3(_19619, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 1u)
                                    {
                                        _19680 = texelFetch(CsmMap1, ivec3(_19619, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 2u)
                                    {
                                        _19680 = texelFetch(CsmMap2, ivec3(_19619, 0).xy, 0).x;
                                        break;
                                    }
                                    _19680 = texelFetch(CsmMap3, ivec3(_19619, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19697 = clamp(ivec2(_7198) + ivec2(0, 1), ivec2(0), ivec2(_7187));
                                float _19758;
                                do
                                {
                                    if (_12967 == 0u)
                                    {
                                        _19758 = texelFetch(CsmMap0, ivec3(_19697, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 1u)
                                    {
                                        _19758 = texelFetch(CsmMap1, ivec3(_19697, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 2u)
                                    {
                                        _19758 = texelFetch(CsmMap2, ivec3(_19697, 0).xy, 0).x;
                                        break;
                                    }
                                    _19758 = texelFetch(CsmMap3, ivec3(_19697, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19775 = clamp(ivec2(_7198) + ivec2(1), ivec2(0), ivec2(_7187));
                                float _19836;
                                do
                                {
                                    if (_12967 == 0u)
                                    {
                                        _19836 = texelFetch(CsmMap0, ivec3(_19775, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 1u)
                                    {
                                        _19836 = texelFetch(CsmMap1, ivec3(_19775, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12967 == 2u)
                                    {
                                        _19836 = texelFetch(CsmMap2, ivec3(_19775, 0).xy, 0).x;
                                        break;
                                    }
                                    _19836 = texelFetch(CsmMap3, ivec3(_19775, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19840 = (((((((((_7101[0] * _7102[0]) * float(_7171 <= _12983)) + ((_7101[1] * _7102[0]) * float(_7171 <= _19273))) + ((_7101[2] * _7102[0]) * float(_7171 <= _19353))) + ((_7101[0] * _7102[1]) * float(_7171 <= _19437))) + ((_7101[1] * _7102[1]) * float(_7171 <= _19515))) + ((_7101[2] * _7102[1]) * float(_7171 <= _19593))) + ((_7101[0] * _7102[2]) * float(_7171 <= _19680))) + ((_7101[1] * _7102[2]) * float(_7171 <= _19758))) + ((_7101[2] * _7102[2]) * float(_7171 <= _19836));
                                _12978 = _19840;
                            }
                            else
                            {
                                float _12980;
                                if (_784.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7299 = floor(_7190);
                                    vec2 _7109 = _7190 - _7299;
                                    ivec2 _7321 = clamp(ivec2(_7299), ivec2(0), ivec2(_7187));
                                    float _12972;
                                    do
                                    {
                                        if (_12967 == 0u)
                                        {
                                            _12972 = texelFetch(CsmMap0, ivec3(_7321, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 1u)
                                        {
                                            _12972 = texelFetch(CsmMap1, ivec3(_7321, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 2u)
                                        {
                                            _12972 = texelFetch(CsmMap2, ivec3(_7321, 0).xy, 0).x;
                                            break;
                                        }
                                        _12972 = texelFetch(CsmMap3, ivec3(_7321, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19856 = clamp(ivec2(_7299) + ivec2(1, 0), ivec2(0), ivec2(_7187));
                                    float _19927;
                                    do
                                    {
                                        if (_12967 == 0u)
                                        {
                                            _19927 = texelFetch(CsmMap0, ivec3(_19856, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 1u)
                                        {
                                            _19927 = texelFetch(CsmMap1, ivec3(_19856, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 2u)
                                        {
                                            _19927 = texelFetch(CsmMap2, ivec3(_19856, 0).xy, 0).x;
                                            break;
                                        }
                                        _19927 = texelFetch(CsmMap3, ivec3(_19856, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19948 = clamp(ivec2(_7299) + ivec2(0, 1), ivec2(0), ivec2(_7187));
                                    float _20019;
                                    do
                                    {
                                        if (_12967 == 0u)
                                        {
                                            _20019 = texelFetch(CsmMap0, ivec3(_19948, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 1u)
                                        {
                                            _20019 = texelFetch(CsmMap1, ivec3(_19948, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 2u)
                                        {
                                            _20019 = texelFetch(CsmMap2, ivec3(_19948, 0).xy, 0).x;
                                            break;
                                        }
                                        _20019 = texelFetch(CsmMap3, ivec3(_19948, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _20034 = clamp(ivec2(_7299) + ivec2(1), ivec2(0), ivec2(_7187));
                                    float _20105;
                                    do
                                    {
                                        if (_12967 == 0u)
                                        {
                                            _20105 = texelFetch(CsmMap0, ivec3(_20034, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 1u)
                                        {
                                            _20105 = texelFetch(CsmMap1, ivec3(_20034, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 2u)
                                        {
                                            _20105 = texelFetch(CsmMap2, ivec3(_20034, 0).xy, 0).x;
                                            break;
                                        }
                                        _20105 = texelFetch(CsmMap3, ivec3(_20034, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12980 = (((((1.0 - _7109.x) * (1.0 - _7109.y)) * float(_7171 <= _12972)) + ((_7109.x * (1.0 - _7109.y)) * float(_7171 <= _19927))) + (((1.0 - _7109.x) * _7109.y) * float(_7171 <= _20019))) + ((_7109.x * _7109.y) * float(_7171 <= _20105));
                                }
                                else
                                {
                                    ivec2 _7363 = clamp(ivec2(floor(_7184)), ivec2(0), ivec2(_7187));
                                    float _12968;
                                    do
                                    {
                                        if (_12967 == 0u)
                                        {
                                            _12968 = texelFetch(CsmMap0, ivec3(_7363, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 1u)
                                        {
                                            _12968 = texelFetch(CsmMap1, ivec3(_7363, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12967 == 2u)
                                        {
                                            _12968 = texelFetch(CsmMap2, ivec3(_7363, 0).xy, 0).x;
                                            break;
                                        }
                                        _12968 = texelFetch(CsmMap3, ivec3(_7363, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12980 = float(_7171 <= _12968);
                                }
                                _12978 = _12980;
                            }
                            _12987 = _12978;
                            break;
                        } while(false);
                        float _7050 = _784.Csm.blendFraction * (_784.Csm.cascades[_12967].splitFar - _784.Csm.cascades[_12967].splitNear);
                        float _13018;
                        if ((((_12967 + 1u) < _784.Csm.cascadeCount) && (_7050 > 0.0)) && (i_viewDepth > (_784.Csm.cascades[_12967].splitFar - _7050)))
                        {
                            uint _7078 = _12967 + 1u;
                            float _13017;
                            do
                            {
                                vec4 _7651 = vec4(i_worldPos + (_12963 * (_784.Csm.normalBias * _784.Csm.cascades[_7078].texelWorldSize)), 1.0) * _784.Csm.cascades[_7078].viewProj;
                                vec3 _7592 = _7651.xyz;
                                if (any(greaterThan(abs(_7651.xy), vec2(1.0))) || (_7592.z > 1.0))
                                {
                                    _13017 = 1.0;
                                    break;
                                }
                                float _7671 = _7592.z - (_784.Csm.depthBias / _784.Csm.cascades[_7078].depthRange);
                                vec2 _7684 = vec2((_7592.x * 0.5) + 0.5, 0.5 - (_7592.y * 0.5)) * _784.Csm.shadowMapSize;
                                int _7687 = int(_784.Csm.shadowMapSize) - 1;
                                vec2 _7690 = _7684 - vec2(0.5);
                                float _13008;
                                if (_784.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7698 = floor(_7684);
                                    vec2 _7600 = _7690 - _7698;
                                    float _7601[3] = float[]((0.5 * (0.5 - _7600.x)) * (0.5 - _7600.x), 0.75 - (_7600.x * _7600.x), (0.5 * (0.5 + _7600.x)) * (0.5 + _7600.x));
                                    float _7602[3] = float[]((0.5 * (0.5 - _7600.y)) * (0.5 - _7600.y), 0.75 - (_7600.y * _7600.y), (0.5 * (0.5 + _7600.y)) * (0.5 + _7600.y));
                                    ivec2 _7768 = clamp(ivec2(_7698) + ivec2(-1), ivec2(0), ivec2(_7687));
                                    float _13013;
                                    do
                                    {
                                        if (_7078 == 0u)
                                        {
                                            _13013 = texelFetch(CsmMap0, ivec3(_7768, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 1u)
                                        {
                                            _13013 = texelFetch(CsmMap1, ivec3(_7768, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 2u)
                                        {
                                            _13013 = texelFetch(CsmMap2, ivec3(_7768, 0).xy, 0).x;
                                            break;
                                        }
                                        _13013 = texelFetch(CsmMap3, ivec3(_7768, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18297 = clamp(ivec2(_7698) + ivec2(0, -1), ivec2(0), ivec2(_7687));
                                    float _18358;
                                    do
                                    {
                                        if (_7078 == 0u)
                                        {
                                            _18358 = texelFetch(CsmMap0, ivec3(_18297, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 1u)
                                        {
                                            _18358 = texelFetch(CsmMap1, ivec3(_18297, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 2u)
                                        {
                                            _18358 = texelFetch(CsmMap2, ivec3(_18297, 0).xy, 0).x;
                                            break;
                                        }
                                        _18358 = texelFetch(CsmMap3, ivec3(_18297, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18377 = clamp(ivec2(_7698) + ivec2(1, -1), ivec2(0), ivec2(_7687));
                                    float _18438;
                                    do
                                    {
                                        if (_7078 == 0u)
                                        {
                                            _18438 = texelFetch(CsmMap0, ivec3(_18377, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 1u)
                                        {
                                            _18438 = texelFetch(CsmMap1, ivec3(_18377, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 2u)
                                        {
                                            _18438 = texelFetch(CsmMap2, ivec3(_18377, 0).xy, 0).x;
                                            break;
                                        }
                                        _18438 = texelFetch(CsmMap3, ivec3(_18377, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18461 = clamp(ivec2(_7698) + ivec2(-1, 0), ivec2(0), ivec2(_7687));
                                    float _18522;
                                    do
                                    {
                                        if (_7078 == 0u)
                                        {
                                            _18522 = texelFetch(CsmMap0, ivec3(_18461, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 1u)
                                        {
                                            _18522 = texelFetch(CsmMap1, ivec3(_18461, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 2u)
                                        {
                                            _18522 = texelFetch(CsmMap2, ivec3(_18461, 0).xy, 0).x;
                                            break;
                                        }
                                        _18522 = texelFetch(CsmMap3, ivec3(_18461, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18539 = clamp(ivec2(_7698), ivec2(0), ivec2(_7687));
                                    float _18600;
                                    do
                                    {
                                        if (_7078 == 0u)
                                        {
                                            _18600 = texelFetch(CsmMap0, ivec3(_18539, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 1u)
                                        {
                                            _18600 = texelFetch(CsmMap1, ivec3(_18539, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 2u)
                                        {
                                            _18600 = texelFetch(CsmMap2, ivec3(_18539, 0).xy, 0).x;
                                            break;
                                        }
                                        _18600 = texelFetch(CsmMap3, ivec3(_18539, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18617 = clamp(ivec2(_7698) + ivec2(1, 0), ivec2(0), ivec2(_7687));
                                    float _18678;
                                    do
                                    {
                                        if (_7078 == 0u)
                                        {
                                            _18678 = texelFetch(CsmMap0, ivec3(_18617, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 1u)
                                        {
                                            _18678 = texelFetch(CsmMap1, ivec3(_18617, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 2u)
                                        {
                                            _18678 = texelFetch(CsmMap2, ivec3(_18617, 0).xy, 0).x;
                                            break;
                                        }
                                        _18678 = texelFetch(CsmMap3, ivec3(_18617, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18704 = clamp(ivec2(_7698) + ivec2(-1, 1), ivec2(0), ivec2(_7687));
                                    float _18765;
                                    do
                                    {
                                        if (_7078 == 0u)
                                        {
                                            _18765 = texelFetch(CsmMap0, ivec3(_18704, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 1u)
                                        {
                                            _18765 = texelFetch(CsmMap1, ivec3(_18704, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 2u)
                                        {
                                            _18765 = texelFetch(CsmMap2, ivec3(_18704, 0).xy, 0).x;
                                            break;
                                        }
                                        _18765 = texelFetch(CsmMap3, ivec3(_18704, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18782 = clamp(ivec2(_7698) + ivec2(0, 1), ivec2(0), ivec2(_7687));
                                    float _18843;
                                    do
                                    {
                                        if (_7078 == 0u)
                                        {
                                            _18843 = texelFetch(CsmMap0, ivec3(_18782, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 1u)
                                        {
                                            _18843 = texelFetch(CsmMap1, ivec3(_18782, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 2u)
                                        {
                                            _18843 = texelFetch(CsmMap2, ivec3(_18782, 0).xy, 0).x;
                                            break;
                                        }
                                        _18843 = texelFetch(CsmMap3, ivec3(_18782, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18860 = clamp(ivec2(_7698) + ivec2(1), ivec2(0), ivec2(_7687));
                                    float _18921;
                                    do
                                    {
                                        if (_7078 == 0u)
                                        {
                                            _18921 = texelFetch(CsmMap0, ivec3(_18860, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 1u)
                                        {
                                            _18921 = texelFetch(CsmMap1, ivec3(_18860, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7078 == 2u)
                                        {
                                            _18921 = texelFetch(CsmMap2, ivec3(_18860, 0).xy, 0).x;
                                            break;
                                        }
                                        _18921 = texelFetch(CsmMap3, ivec3(_18860, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18925 = (((((((((_7601[0] * _7602[0]) * float(_7671 <= _13013)) + ((_7601[1] * _7602[0]) * float(_7671 <= _18358))) + ((_7601[2] * _7602[0]) * float(_7671 <= _18438))) + ((_7601[0] * _7602[1]) * float(_7671 <= _18522))) + ((_7601[1] * _7602[1]) * float(_7671 <= _18600))) + ((_7601[2] * _7602[1]) * float(_7671 <= _18678))) + ((_7601[0] * _7602[2]) * float(_7671 <= _18765))) + ((_7601[1] * _7602[2]) * float(_7671 <= _18843))) + ((_7601[2] * _7602[2]) * float(_7671 <= _18921));
                                    _13008 = _18925;
                                }
                                else
                                {
                                    float _13010;
                                    if (_784.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7799 = floor(_7690);
                                        vec2 _7609 = _7690 - _7799;
                                        ivec2 _7821 = clamp(ivec2(_7799), ivec2(0), ivec2(_7687));
                                        float _13002;
                                        do
                                        {
                                            if (_7078 == 0u)
                                            {
                                                _13002 = texelFetch(CsmMap0, ivec3(_7821, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 1u)
                                            {
                                                _13002 = texelFetch(CsmMap1, ivec3(_7821, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 2u)
                                            {
                                                _13002 = texelFetch(CsmMap2, ivec3(_7821, 0).xy, 0).x;
                                                break;
                                            }
                                            _13002 = texelFetch(CsmMap3, ivec3(_7821, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18941 = clamp(ivec2(_7799) + ivec2(1, 0), ivec2(0), ivec2(_7687));
                                        float _19012;
                                        do
                                        {
                                            if (_7078 == 0u)
                                            {
                                                _19012 = texelFetch(CsmMap0, ivec3(_18941, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 1u)
                                            {
                                                _19012 = texelFetch(CsmMap1, ivec3(_18941, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 2u)
                                            {
                                                _19012 = texelFetch(CsmMap2, ivec3(_18941, 0).xy, 0).x;
                                                break;
                                            }
                                            _19012 = texelFetch(CsmMap3, ivec3(_18941, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19033 = clamp(ivec2(_7799) + ivec2(0, 1), ivec2(0), ivec2(_7687));
                                        float _19104;
                                        do
                                        {
                                            if (_7078 == 0u)
                                            {
                                                _19104 = texelFetch(CsmMap0, ivec3(_19033, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 1u)
                                            {
                                                _19104 = texelFetch(CsmMap1, ivec3(_19033, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 2u)
                                            {
                                                _19104 = texelFetch(CsmMap2, ivec3(_19033, 0).xy, 0).x;
                                                break;
                                            }
                                            _19104 = texelFetch(CsmMap3, ivec3(_19033, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19119 = clamp(ivec2(_7799) + ivec2(1), ivec2(0), ivec2(_7687));
                                        float _19190;
                                        do
                                        {
                                            if (_7078 == 0u)
                                            {
                                                _19190 = texelFetch(CsmMap0, ivec3(_19119, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 1u)
                                            {
                                                _19190 = texelFetch(CsmMap1, ivec3(_19119, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 2u)
                                            {
                                                _19190 = texelFetch(CsmMap2, ivec3(_19119, 0).xy, 0).x;
                                                break;
                                            }
                                            _19190 = texelFetch(CsmMap3, ivec3(_19119, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _13010 = (((((1.0 - _7609.x) * (1.0 - _7609.y)) * float(_7671 <= _13002)) + ((_7609.x * (1.0 - _7609.y)) * float(_7671 <= _19012))) + (((1.0 - _7609.x) * _7609.y) * float(_7671 <= _19104))) + ((_7609.x * _7609.y) * float(_7671 <= _19190));
                                    }
                                    else
                                    {
                                        ivec2 _7863 = clamp(ivec2(floor(_7684)), ivec2(0), ivec2(_7687));
                                        float _12998;
                                        do
                                        {
                                            if (_7078 == 0u)
                                            {
                                                _12998 = texelFetch(CsmMap0, ivec3(_7863, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 1u)
                                            {
                                                _12998 = texelFetch(CsmMap1, ivec3(_7863, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7078 == 2u)
                                            {
                                                _12998 = texelFetch(CsmMap2, ivec3(_7863, 0).xy, 0).x;
                                                break;
                                            }
                                            _12998 = texelFetch(CsmMap3, ivec3(_7863, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _13010 = float(_7671 <= _12998);
                                    }
                                    _13008 = _13010;
                                }
                                _13017 = _13008;
                                break;
                            } while(false);
                            _13018 = mix(_12987, _13017, clamp((i_viewDepth - (_784.Csm.cascades[_12967].splitFar - _7050)) / _7050, 0.0, 1.0));
                        }
                        else
                        {
                            _13018 = _12987;
                        }
                        _13019 = _13018;
                        break;
                    } while(false);
                    _13020 = _13019;
                    break;
                } while(false);
                _13045 = _12966 * _13020;
            }
            else
            {
                _13045 = _12966;
            }
            _13074 = _13045;
        }
        else
        {
            _13074 = vec3(0.0);
        }
        uvec3 _8092 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1683.ClusterGridData.tileSizePx)), uvec2(_1683.ClusterGridData.gridX - 1u, _1683.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1683.ClusterGridData.zNear)) * _1683.ClusterGridData.sliceScale) + _1683.ClusterGridData.sliceBias), 0.0, float(_1683.ClusterGridData.gridZ - 1u))));
        uint _8158 = (_8092.x + (_8092.y * _1683.ClusterGridData.gridX)) + ((_8092.z * _1683.ClusterGridData.gridX) * _1683.ClusterGridData.gridY);
        vec3 _13073;
        _13073 = _13074;
        mat4 _12639[6];
        mat4 _12659[6];
        vec3 _13668;
        for (uint _13072 = 0u; _13072 < LightGrid_1._data[_8158].count; _13073 = _13668, _13072++)
        {
            uint _6639 = LightGrid_1._data[_8158].offset + _13072;
            if (LightIndexList_1._data[_6639] < _1683.ClusterGridData.numPointLights)
            {
                vec3 _8173 = PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].position - i_worldPos;
                float _8175 = length(_8173);
                vec3 _8180 = _8173 / vec3(max(_8175, 9.9999997473787516355514526367188e-05));
                float _8202 = _8175 / PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].radius;
                float _8205 = _8202 * _8202;
                float _8210 = clamp(1.0 - (_8205 * _8205), 0.0, 1.0);
                vec3 _13610;
                do
                {
                    float _8245 = clamp(dot(_12963, _8180), 0.0, 1.0);
                    if (_8245 <= 0.0)
                    {
                        _13610 = vec3(0.0);
                        break;
                    }
                    vec3 _8254 = normalize(_5102 + _8180);
                    float _8260 = max(dot(_12963, _5102), 9.9999997473787516355514526367188e-05);
                    float _8265 = clamp(dot(_12963, _8254), 0.0, 1.0);
                    vec3 _8276 = mix(vec3(0.039999999105930328369140625), _12965, vec3(i_material.x));
                    float _8320 = clamp(1.0 - clamp(dot(_5102, _8254), 0.0, 1.0), 0.0, 1.0);
                    float _8323 = _8320 * _8320;
                    vec3 _8334 = _8276 + ((vec3(1.0) - _8276) * ((_8323 * _8323) * _8320));
                    float _8342 = max(_5131, 0.04500000178813934326171875);
                    float _8345 = _8342 * _8342;
                    float _8348 = _8345 * _8345;
                    float _8356 = max(((_8265 * _8265) * (_8348 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8370 = max(_5131, 0.04500000178813934326171875);
                    float _8377 = ((_8370 * _8370) * _8370) * _8370;
                    _13610 = ((((((vec3(1.0) - _8334) * (1.0 - i_material.x)) * _12965) * vec3(0.3183098733425140380859375)) + (_8334 * ((_8348 / ((3.1415927410125732421875 * _8356) * _8356)) * (0.5 / max((_8245 * sqrt(((_8260 * _8260) * (1.0 - _8377)) + _8377)) + (_8260 * sqrt(((_8245 * _8245) * (1.0 - _8377)) + _8377)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].intensity) * ((_8210 * _8210) / max(_8175 * _8175, 9.9999997473787516355514526367188e-05)))) * _8245;
                    break;
                } while(false);
                vec3 _13632;
                if (any(greaterThan(_13610, vec3(0.0))))
                {
                    float _13623;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].flags & 8u) == 0u)
                        {
                            _13623 = 1.0;
                            break;
                        }
                        float _13622;
                        do
                        {
                            if (_4994 < 0.5)
                            {
                                _13622 = 1.0;
                                break;
                            }
                            vec4 _12657 = _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].posType;
                            vec4 _12658 = _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].params;
                            _12659[0] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].vp[0u]);
                            _12659[1] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].vp[1u]);
                            _12659[2] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].vp[2u]);
                            _12659[3] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].vp[3u]);
                            _12659[4] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].vp[4u]);
                            _12659[5] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].vp[5u]);
                            float _8488 = length(i_worldPos - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].posType.xyz);
                            float _8498 = dot(_12963, i_worldPos - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].posType.xyz) / max(_8488, 9.9999997473787516355514526367188e-05);
                            vec3 _8516 = i_worldPos + (_12963 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8488) / _12658.z) * sqrt(clamp(1.0 - (_8498 * _8498), 0.0, 1.0)))));
                            vec3 _8521 = _8516 - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex].posType.xyz;
                            vec3 _8432 = _8521;
                            uint _13611;
                            if (_12657.w < 0.5)
                            {
                                vec3 _8434 = abs(_8521);
                                uint _13612;
                                if ((_8434.x >= _8434.y) && (_8434.x >= _8434.z))
                                {
                                    _13612 = (_8432.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13613;
                                    if (_8434.y >= _8434.z)
                                    {
                                        _13613 = (_8432.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13613 = (_8432.z > 0.0) ? 4u : 5u;
                                    }
                                    _13612 = _13613;
                                }
                                _13611 = _13612;
                            }
                            else
                            {
                                _13611 = 0u;
                            }
                            if (_13611 >= uint(_12658.y))
                            {
                                _13622 = 1.0;
                                break;
                            }
                            vec4 _8435 = vec4(_8516, 1.0) * _12659[_13611];
                            if (_8435.w <= _12658.x)
                            {
                                _13622 = 1.0;
                                break;
                            }
                            float _8590 = _8435.x / _8435.w;
                            float _8595 = _8435.y / _8435.w;
                            if ((_12657.w >= 0.5) && ((abs(_8590) > 1.0) || (abs(_8595) > 1.0)))
                            {
                                _13622 = 1.0;
                                break;
                            }
                            int _8615 = int(_12658.z);
                            int _8627 = clamp(int(roundEven((((clamp(_8590, -1.0, 1.0) * 0.5) + 0.5) * float(_8615)) - 0.5)), 0, _8615 - 1);
                            int _8639 = clamp(int(roundEven(((0.5 - (clamp(_8595, -1.0, 1.0) * 0.5)) * float(_8615)) - 0.5)), 0, _8615 - 1);
                            int _8643 = int(_13611) * _8615;
                            int _8647 = (_8643 + _8615) - 1;
                            float _8652 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8435.w);
                            int _8674 = clamp(_8627 + (-1), 0, _8615 - 1);
                            int _8686 = clamp(clamp(_8639 + (-1), 0, _8615 - 1) + _8643, _8643, _8647);
                            float _13618;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 0u)
                                {
                                    _13618 = texelFetch(PointShadowMap0, ivec3(_8674, _8686, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 1u)
                                {
                                    _13618 = texelFetch(PointShadowMap1, ivec3(_8674, _8686, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 2u)
                                {
                                    _13618 = texelFetch(PointShadowMap2, ivec3(_8674, _8686, 0).xy, 0).x;
                                    break;
                                }
                                _13618 = texelFetch(PointShadowMap3, ivec3(_8674, _8686, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17637 = clamp(_8627, 0, _8615 - 1);
                            int _17642 = clamp(clamp(_8639 + (-1), 0, _8615 - 1) + _8643, _8643, _8647);
                            float _17699;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 0u)
                                {
                                    _17699 = texelFetch(PointShadowMap0, ivec3(_17637, _17642, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 1u)
                                {
                                    _17699 = texelFetch(PointShadowMap1, ivec3(_17637, _17642, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 2u)
                                {
                                    _17699 = texelFetch(PointShadowMap2, ivec3(_17637, _17642, 0).xy, 0).x;
                                    break;
                                }
                                _17699 = texelFetch(PointShadowMap3, ivec3(_17637, _17642, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17718 = clamp(_8627 + 1, 0, _8615 - 1);
                            int _17723 = clamp(clamp(_8639 + (-1), 0, _8615 - 1) + _8643, _8643, _8647);
                            float _17780;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 0u)
                                {
                                    _17780 = texelFetch(PointShadowMap0, ivec3(_17718, _17723, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 1u)
                                {
                                    _17780 = texelFetch(PointShadowMap1, ivec3(_17718, _17723, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 2u)
                                {
                                    _17780 = texelFetch(PointShadowMap2, ivec3(_17718, _17723, 0).xy, 0).x;
                                    break;
                                }
                                _17780 = texelFetch(PointShadowMap3, ivec3(_17718, _17723, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17805 = clamp(_8627 + (-1), 0, _8615 - 1);
                            int _17810 = clamp(clamp(_8639, 0, _8615 - 1) + _8643, _8643, _8647);
                            float _17867;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 0u)
                                {
                                    _17867 = texelFetch(PointShadowMap0, ivec3(_17805, _17810, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 1u)
                                {
                                    _17867 = texelFetch(PointShadowMap1, ivec3(_17805, _17810, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 2u)
                                {
                                    _17867 = texelFetch(PointShadowMap2, ivec3(_17805, _17810, 0).xy, 0).x;
                                    break;
                                }
                                _17867 = texelFetch(PointShadowMap3, ivec3(_17805, _17810, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17884 = clamp(_8627, 0, _8615 - 1);
                            int _17889 = clamp(clamp(_8639, 0, _8615 - 1) + _8643, _8643, _8647);
                            float _17946;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 0u)
                                {
                                    _17946 = texelFetch(PointShadowMap0, ivec3(_17884, _17889, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 1u)
                                {
                                    _17946 = texelFetch(PointShadowMap1, ivec3(_17884, _17889, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 2u)
                                {
                                    _17946 = texelFetch(PointShadowMap2, ivec3(_17884, _17889, 0).xy, 0).x;
                                    break;
                                }
                                _17946 = texelFetch(PointShadowMap3, ivec3(_17884, _17889, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17963 = clamp(_8627 + 1, 0, _8615 - 1);
                            int _17968 = clamp(clamp(_8639, 0, _8615 - 1) + _8643, _8643, _8647);
                            float _18025;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 0u)
                                {
                                    _18025 = texelFetch(PointShadowMap0, ivec3(_17963, _17968, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 1u)
                                {
                                    _18025 = texelFetch(PointShadowMap1, ivec3(_17963, _17968, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 2u)
                                {
                                    _18025 = texelFetch(PointShadowMap2, ivec3(_17963, _17968, 0).xy, 0).x;
                                    break;
                                }
                                _18025 = texelFetch(PointShadowMap3, ivec3(_17963, _17968, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18053 = clamp(_8627 + (-1), 0, _8615 - 1);
                            int _18058 = clamp(clamp(_8639 + 1, 0, _8615 - 1) + _8643, _8643, _8647);
                            float _18115;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 0u)
                                {
                                    _18115 = texelFetch(PointShadowMap0, ivec3(_18053, _18058, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 1u)
                                {
                                    _18115 = texelFetch(PointShadowMap1, ivec3(_18053, _18058, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 2u)
                                {
                                    _18115 = texelFetch(PointShadowMap2, ivec3(_18053, _18058, 0).xy, 0).x;
                                    break;
                                }
                                _18115 = texelFetch(PointShadowMap3, ivec3(_18053, _18058, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18132 = clamp(_8627, 0, _8615 - 1);
                            int _18137 = clamp(clamp(_8639 + 1, 0, _8615 - 1) + _8643, _8643, _8647);
                            float _18194;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 0u)
                                {
                                    _18194 = texelFetch(PointShadowMap0, ivec3(_18132, _18137, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 1u)
                                {
                                    _18194 = texelFetch(PointShadowMap1, ivec3(_18132, _18137, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 2u)
                                {
                                    _18194 = texelFetch(PointShadowMap2, ivec3(_18132, _18137, 0).xy, 0).x;
                                    break;
                                }
                                _18194 = texelFetch(PointShadowMap3, ivec3(_18132, _18137, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18211 = clamp(_8627 + 1, 0, _8615 - 1);
                            int _18216 = clamp(clamp(_8639 + 1, 0, _8615 - 1) + _8643, _8643, _8647);
                            float _18273;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 0u)
                                {
                                    _18273 = texelFetch(PointShadowMap0, ivec3(_18211, _18216, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 1u)
                                {
                                    _18273 = texelFetch(PointShadowMap1, ivec3(_18211, _18216, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6639]].shadowIndex == 2u)
                                {
                                    _18273 = texelFetch(PointShadowMap2, ivec3(_18211, _18216, 0).xy, 0).x;
                                    break;
                                }
                                _18273 = texelFetch(PointShadowMap3, ivec3(_18211, _18216, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13622 = ((((((((float(_13618 >= (_8435.w - _8652)) + ((_17699 >= (_8435.w - _8652)) ? 2.0 : 0.0)) + float(_17780 >= (_8435.w - _8652))) + ((_17867 >= (_8435.w - _8652)) ? 2.0 : 0.0)) + ((_17946 >= (_8435.w - _8652)) ? 4.0 : 0.0)) + ((_18025 >= (_8435.w - _8652)) ? 2.0 : 0.0)) + float(_18115 >= (_8435.w - _8652))) + ((_18194 >= (_8435.w - _8652)) ? 2.0 : 0.0)) + float(_18273 >= (_8435.w - _8652))) * 0.0625;
                            break;
                        } while(false);
                        _13623 = _13622;
                        break;
                    } while(false);
                    _13632 = _13610 * _13623;
                }
                else
                {
                    _13632 = _13610;
                }
                _13668 = _13073 + _13632;
            }
            else
            {
                uint _6692 = LightIndexList_1._data[_6639] - _1683.ClusterGridData.numPointLights;
                vec3 _8805 = SpotLightsBuffer_1._data[_6692].position - i_worldPos;
                float _8807 = length(_8805);
                vec3 _8812 = _8805 / vec3(max(_8807, 9.9999997473787516355514526367188e-05));
                float _8846 = _8807 / SpotLightsBuffer_1._data[_6692].radius;
                float _8849 = _8846 * _8846;
                float _8854 = clamp(1.0 - (_8849 * _8849), 0.0, 1.0);
                float _8871 = clamp((dot(-_8812, SpotLightsBuffer_1._data[_6692].direction) * SpotLightsBuffer_1._data[_6692].spotScale) + SpotLightsBuffer_1._data[_6692].spotOffset, 0.0, 1.0);
                vec3 _13577;
                do
                {
                    float _8901 = clamp(dot(_12963, _8812), 0.0, 1.0);
                    if (_8901 <= 0.0)
                    {
                        _13577 = vec3(0.0);
                        break;
                    }
                    vec3 _8910 = normalize(_5102 + _8812);
                    float _8916 = max(dot(_12963, _5102), 9.9999997473787516355514526367188e-05);
                    float _8921 = clamp(dot(_12963, _8910), 0.0, 1.0);
                    vec3 _8932 = mix(vec3(0.039999999105930328369140625), _12965, vec3(i_material.x));
                    float _8976 = clamp(1.0 - clamp(dot(_5102, _8910), 0.0, 1.0), 0.0, 1.0);
                    float _8979 = _8976 * _8976;
                    vec3 _8990 = _8932 + ((vec3(1.0) - _8932) * ((_8979 * _8979) * _8976));
                    float _8998 = max(_5131, 0.04500000178813934326171875);
                    float _9001 = _8998 * _8998;
                    float _9004 = _9001 * _9001;
                    float _9012 = max(((_8921 * _8921) * (_9004 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _9026 = max(_5131, 0.04500000178813934326171875);
                    float _9033 = ((_9026 * _9026) * _9026) * _9026;
                    _13577 = ((((((vec3(1.0) - _8990) * (1.0 - i_material.x)) * _12965) * vec3(0.3183098733425140380859375)) + (_8990 * ((_9004 / ((3.1415927410125732421875 * _9012) * _9012)) * (0.5 / max((_8901 * sqrt(((_8916 * _8916) * (1.0 - _9033)) + _9033)) + (_8916 * sqrt(((_8901 * _8901) * (1.0 - _9033)) + _9033)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6692].color * SpotLightsBuffer_1._data[_6692].intensity) * (((_8854 * _8854) / max(_8807 * _8807, 9.9999997473787516355514526367188e-05)) * (_8871 * _8871)))) * _8901;
                    break;
                } while(false);
                vec3 _13599;
                if (any(greaterThan(_13577, vec3(0.0))))
                {
                    uint _6727 = LightIndexList_1._data[_6639] - _1683.ClusterGridData.numPointLights;
                    float _13590;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6639] - _1683.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13590 = 1.0;
                            break;
                        }
                        float _13589;
                        do
                        {
                            if (_4994 < 0.5)
                            {
                                _13589 = 1.0;
                                break;
                            }
                            vec4 _12637 = _1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].posType;
                            vec4 _12638 = _1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].params;
                            _12639[0] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].vp[0u]);
                            _12639[1] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].vp[1u]);
                            _12639[2] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].vp[2u]);
                            _12639[3] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].vp[3u]);
                            _12639[4] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].vp[4u]);
                            _12639[5] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].vp[5u]);
                            float _9144 = length(i_worldPos - _1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].posType.xyz);
                            float _9154 = dot(_12963, i_worldPos - _1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].posType.xyz) / max(_9144, 9.9999997473787516355514526367188e-05);
                            vec3 _9172 = i_worldPos + (_12963 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _9144) / _12638.z) * sqrt(clamp(1.0 - (_9154 * _9154), 0.0, 1.0)))));
                            vec3 _9177 = _9172 - _1301.PointShadows[SpotLightsBuffer_1._data[_6727].shadowIndex].posType.xyz;
                            vec3 _9088 = _9177;
                            uint _13578;
                            if (_12637.w < 0.5)
                            {
                                vec3 _9090 = abs(_9177);
                                uint _13579;
                                if ((_9090.x >= _9090.y) && (_9090.x >= _9090.z))
                                {
                                    _13579 = (_9088.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13580;
                                    if (_9090.y >= _9090.z)
                                    {
                                        _13580 = (_9088.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13580 = (_9088.z > 0.0) ? 4u : 5u;
                                    }
                                    _13579 = _13580;
                                }
                                _13578 = _13579;
                            }
                            else
                            {
                                _13578 = 0u;
                            }
                            if (_13578 >= uint(_12638.y))
                            {
                                _13589 = 1.0;
                                break;
                            }
                            vec4 _9091 = vec4(_9172, 1.0) * _12639[_13578];
                            if (_9091.w <= _12638.x)
                            {
                                _13589 = 1.0;
                                break;
                            }
                            float _9246 = _9091.x / _9091.w;
                            float _9251 = _9091.y / _9091.w;
                            if ((_12637.w >= 0.5) && ((abs(_9246) > 1.0) || (abs(_9251) > 1.0)))
                            {
                                _13589 = 1.0;
                                break;
                            }
                            int _9271 = int(_12638.z);
                            int _9283 = clamp(int(roundEven((((clamp(_9246, -1.0, 1.0) * 0.5) + 0.5) * float(_9271)) - 0.5)), 0, _9271 - 1);
                            int _9295 = clamp(int(roundEven(((0.5 - (clamp(_9251, -1.0, 1.0) * 0.5)) * float(_9271)) - 0.5)), 0, _9271 - 1);
                            int _9299 = int(_13578) * _9271;
                            int _9303 = (_9299 + _9271) - 1;
                            float _9308 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _9091.w);
                            int _9330 = clamp(_9283 + (-1), 0, _9271 - 1);
                            int _9342 = clamp(clamp(_9295 + (-1), 0, _9271 - 1) + _9299, _9299, _9303);
                            float _13585;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 0u)
                                {
                                    _13585 = texelFetch(PointShadowMap0, ivec3(_9330, _9342, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 1u)
                                {
                                    _13585 = texelFetch(PointShadowMap1, ivec3(_9330, _9342, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 2u)
                                {
                                    _13585 = texelFetch(PointShadowMap2, ivec3(_9330, _9342, 0).xy, 0).x;
                                    break;
                                }
                                _13585 = texelFetch(PointShadowMap3, ivec3(_9330, _9342, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16979 = clamp(_9283, 0, _9271 - 1);
                            int _16984 = clamp(clamp(_9295 + (-1), 0, _9271 - 1) + _9299, _9299, _9303);
                            float _17041;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 0u)
                                {
                                    _17041 = texelFetch(PointShadowMap0, ivec3(_16979, _16984, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 1u)
                                {
                                    _17041 = texelFetch(PointShadowMap1, ivec3(_16979, _16984, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 2u)
                                {
                                    _17041 = texelFetch(PointShadowMap2, ivec3(_16979, _16984, 0).xy, 0).x;
                                    break;
                                }
                                _17041 = texelFetch(PointShadowMap3, ivec3(_16979, _16984, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17060 = clamp(_9283 + 1, 0, _9271 - 1);
                            int _17065 = clamp(clamp(_9295 + (-1), 0, _9271 - 1) + _9299, _9299, _9303);
                            float _17122;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 0u)
                                {
                                    _17122 = texelFetch(PointShadowMap0, ivec3(_17060, _17065, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 1u)
                                {
                                    _17122 = texelFetch(PointShadowMap1, ivec3(_17060, _17065, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 2u)
                                {
                                    _17122 = texelFetch(PointShadowMap2, ivec3(_17060, _17065, 0).xy, 0).x;
                                    break;
                                }
                                _17122 = texelFetch(PointShadowMap3, ivec3(_17060, _17065, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17147 = clamp(_9283 + (-1), 0, _9271 - 1);
                            int _17152 = clamp(clamp(_9295, 0, _9271 - 1) + _9299, _9299, _9303);
                            float _17209;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 0u)
                                {
                                    _17209 = texelFetch(PointShadowMap0, ivec3(_17147, _17152, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 1u)
                                {
                                    _17209 = texelFetch(PointShadowMap1, ivec3(_17147, _17152, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 2u)
                                {
                                    _17209 = texelFetch(PointShadowMap2, ivec3(_17147, _17152, 0).xy, 0).x;
                                    break;
                                }
                                _17209 = texelFetch(PointShadowMap3, ivec3(_17147, _17152, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17226 = clamp(_9283, 0, _9271 - 1);
                            int _17231 = clamp(clamp(_9295, 0, _9271 - 1) + _9299, _9299, _9303);
                            float _17288;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 0u)
                                {
                                    _17288 = texelFetch(PointShadowMap0, ivec3(_17226, _17231, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 1u)
                                {
                                    _17288 = texelFetch(PointShadowMap1, ivec3(_17226, _17231, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 2u)
                                {
                                    _17288 = texelFetch(PointShadowMap2, ivec3(_17226, _17231, 0).xy, 0).x;
                                    break;
                                }
                                _17288 = texelFetch(PointShadowMap3, ivec3(_17226, _17231, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17305 = clamp(_9283 + 1, 0, _9271 - 1);
                            int _17310 = clamp(clamp(_9295, 0, _9271 - 1) + _9299, _9299, _9303);
                            float _17367;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 0u)
                                {
                                    _17367 = texelFetch(PointShadowMap0, ivec3(_17305, _17310, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 1u)
                                {
                                    _17367 = texelFetch(PointShadowMap1, ivec3(_17305, _17310, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 2u)
                                {
                                    _17367 = texelFetch(PointShadowMap2, ivec3(_17305, _17310, 0).xy, 0).x;
                                    break;
                                }
                                _17367 = texelFetch(PointShadowMap3, ivec3(_17305, _17310, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17395 = clamp(_9283 + (-1), 0, _9271 - 1);
                            int _17400 = clamp(clamp(_9295 + 1, 0, _9271 - 1) + _9299, _9299, _9303);
                            float _17457;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 0u)
                                {
                                    _17457 = texelFetch(PointShadowMap0, ivec3(_17395, _17400, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 1u)
                                {
                                    _17457 = texelFetch(PointShadowMap1, ivec3(_17395, _17400, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 2u)
                                {
                                    _17457 = texelFetch(PointShadowMap2, ivec3(_17395, _17400, 0).xy, 0).x;
                                    break;
                                }
                                _17457 = texelFetch(PointShadowMap3, ivec3(_17395, _17400, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17474 = clamp(_9283, 0, _9271 - 1);
                            int _17479 = clamp(clamp(_9295 + 1, 0, _9271 - 1) + _9299, _9299, _9303);
                            float _17536;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 0u)
                                {
                                    _17536 = texelFetch(PointShadowMap0, ivec3(_17474, _17479, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 1u)
                                {
                                    _17536 = texelFetch(PointShadowMap1, ivec3(_17474, _17479, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 2u)
                                {
                                    _17536 = texelFetch(PointShadowMap2, ivec3(_17474, _17479, 0).xy, 0).x;
                                    break;
                                }
                                _17536 = texelFetch(PointShadowMap3, ivec3(_17474, _17479, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17553 = clamp(_9283 + 1, 0, _9271 - 1);
                            int _17558 = clamp(clamp(_9295 + 1, 0, _9271 - 1) + _9299, _9299, _9303);
                            float _17615;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 0u)
                                {
                                    _17615 = texelFetch(PointShadowMap0, ivec3(_17553, _17558, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 1u)
                                {
                                    _17615 = texelFetch(PointShadowMap1, ivec3(_17553, _17558, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6727].shadowIndex == 2u)
                                {
                                    _17615 = texelFetch(PointShadowMap2, ivec3(_17553, _17558, 0).xy, 0).x;
                                    break;
                                }
                                _17615 = texelFetch(PointShadowMap3, ivec3(_17553, _17558, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13589 = ((((((((float(_13585 >= (_9091.w - _9308)) + ((_17041 >= (_9091.w - _9308)) ? 2.0 : 0.0)) + float(_17122 >= (_9091.w - _9308))) + ((_17209 >= (_9091.w - _9308)) ? 2.0 : 0.0)) + ((_17288 >= (_9091.w - _9308)) ? 4.0 : 0.0)) + ((_17367 >= (_9091.w - _9308)) ? 2.0 : 0.0)) + float(_17457 >= (_9091.w - _9308))) + ((_17536 >= (_9091.w - _9308)) ? 2.0 : 0.0)) + float(_17615 >= (_9091.w - _9308))) * 0.0625;
                            break;
                        } while(false);
                        _13590 = _13589;
                        break;
                    } while(false);
                    _13599 = _13577 * _13590;
                }
                else
                {
                    _13599 = _13577;
                }
                _13668 = _13073 + _13599;
            }
        }
        vec3 _5284 = (((((max(vec3(1.0) - _5188, vec3(0.0)) * (1.0 - i_material.x)) * _12965) * mix(max(_6411, vec3(0.0)) * _1900.Ibl.intensity, _5230.xyz, vec3(_4678.w))) * _6207) + ((_5188 * mix(max(_6498, vec3(0.0)) * _1900.Ibl.intensity, _5230.xyz, vec3(_4678.w))) * clamp((pow(_5142 + _6207, exp2(((-16.0) * _5131) - 1.0)) - 1.0) + _6207, 0.0, 1.0))) + _13073;
        vec3 _13424;
        if (_4910 == 0)
        {
            vec3 _13425;
            if (_4997 > 0u)
            {
                vec4 _12781 = SssProfiles_1._data[_4997].p0;
                vec4 _12782 = SssProfiles_1._data[_4997].p1;
                vec4 _12783 = SssProfiles_1._data[_4997].p2;
                vec4 _12784 = SssProfiles_1._data[_4997].p3;
                vec3 _13426;
                if ((_12781.x > 1.5) && (_12784.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5317 = -_1630.SunLight.direction;
                    bvec3 _5318 = bvec3(_1620.Globals.hasSun != 0u);
                    vec3 _5327 = _1630.SunLight.color * _1630.SunLight.intensity;
                    bvec3 _5328 = bvec3(_1620.Globals.hasSun != 0u);
                    vec3 _13423;
                    do
                    {
                        float _9462 = clamp(_12784.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9462 <= 0.001000000047497451305389404296875)
                        {
                            _13423 = _5284;
                            break;
                        }
                        float _9476 = clamp(_12783.w, 0.0, 1.0);
                        float _9495 = clamp(min(clamp((dot(_12963, vec3(_5318.x ? _5317.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5318.y ? _5317.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5318.z ? _5317.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9476) / (1.0 + _9476), 0.0, 1.0), clamp(dot(_5284, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12965 * vec3(_5328.x ? _5327.x : vec3(1.0).x, _5328.y ? _5327.y : vec3(1.0).y, _5328.z ? _5327.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9476 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9503 = mix(SssProfiles_1._data[_4997].p2.xyz, SssProfiles_1._data[_4997].p3.xyz, vec3(_9495 * 2.0));
                        vec3 _9510 = mix(SssProfiles_1._data[_4997].p3.xyz, SssProfiles_1._data[_4997].p4.xyz, vec3((_9495 - 0.5) * 2.0));
                        bvec3 _9511 = bvec3(_9495 < 0.5);
                        vec3 _9512 = vec3(_9511.x ? _9503.x : _9510.x, _9511.y ? _9503.y : _9510.y, _9511.z ? _9503.z : _9510.z);
                        _13423 = mix(_5284, _5284 * (_9512 / vec3(max(dot(_9512, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9462));
                        break;
                    } while(false);
                    _13426 = _13423;
                }
                else
                {
                    vec3 _13427;
                    if (_12781.x > 0.5)
                    {
                        vec3 _5358 = max(SssProfiles_1._data[_4997].p1.xyz, vec3(0.0));
                        float _5361 = max(_12781.z, 0.0);
                        float _5364 = max(_12781.w, 0.00999999977648258209228515625);
                        float _5367 = clamp(_12782.w, 0.0, 1.0);
                        float _5370 = max(_12783.w, 0.5);
                        float _5375 = clamp(_12781.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5378 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13428;
                        if (_5378 > 0.001000000047497451305389404296875)
                        {
                            vec3 _13290;
                            if (_1620.Globals.hasSun != 0u)
                            {
                                float _13213;
                                do
                                {
                                    if (i_sunFromRt > 1.5)
                                    {
                                        _13213 = 1.0;
                                        break;
                                    }
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _13213 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _13212;
                                    do
                                    {
                                        uint _13160;
                                        _13160 = 0u;
                                        uint _9596;
                                        for (; (_13160 < _784.Csm.cascadeCount) && (i_viewDepth > _784.Csm.cascades[_13160].splitFar); _13160 = _9596)
                                        {
                                            _9596 = _13160 + uint(1);
                                        }
                                        if (_13160 >= _784.Csm.cascadeCount)
                                        {
                                            _13212 = 1.0;
                                            break;
                                        }
                                        float _13180;
                                        do
                                        {
                                            vec4 _9730 = vec4(i_worldPos + (_12963 * (_784.Csm.normalBias * _784.Csm.cascades[_13160].texelWorldSize)), 1.0) * _784.Csm.cascades[_13160].viewProj;
                                            vec3 _9671 = _9730.xyz;
                                            if (any(greaterThan(abs(_9730.xy), vec2(1.0))) || (_9671.z > 1.0))
                                            {
                                                _13180 = 1.0;
                                                break;
                                            }
                                            float _9750 = _9671.z - (_784.Csm.depthBias / _784.Csm.cascades[_13160].depthRange);
                                            vec2 _9763 = vec2((_9671.x * 0.5) + 0.5, 0.5 - (_9671.y * 0.5)) * _784.Csm.shadowMapSize;
                                            int _9766 = int(_784.Csm.shadowMapSize) - 1;
                                            vec2 _9769 = _9763 - vec2(0.5);
                                            float _13171;
                                            if (_784.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9777 = floor(_9763);
                                                vec2 _9679 = _9769 - _9777;
                                                float _9680[3] = float[]((0.5 * (0.5 - _9679.x)) * (0.5 - _9679.x), 0.75 - (_9679.x * _9679.x), (0.5 * (0.5 + _9679.x)) * (0.5 + _9679.x));
                                                float _9681[3] = float[]((0.5 * (0.5 - _9679.y)) * (0.5 - _9679.y), 0.75 - (_9679.y * _9679.y), (0.5 * (0.5 + _9679.y)) * (0.5 + _9679.y));
                                                ivec2 _9847 = clamp(ivec2(_9777) + ivec2(-1), ivec2(0), ivec2(_9766));
                                                float _13176;
                                                do
                                                {
                                                    if (_13160 == 0u)
                                                    {
                                                        _13176 = texelFetch(CsmMap0, ivec3(_9847, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 1u)
                                                    {
                                                        _13176 = texelFetch(CsmMap1, ivec3(_9847, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 2u)
                                                    {
                                                        _13176 = texelFetch(CsmMap2, ivec3(_9847, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13176 = texelFetch(CsmMap3, ivec3(_9847, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16066 = clamp(ivec2(_9777) + ivec2(0, -1), ivec2(0), ivec2(_9766));
                                                float _16127;
                                                do
                                                {
                                                    if (_13160 == 0u)
                                                    {
                                                        _16127 = texelFetch(CsmMap0, ivec3(_16066, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 1u)
                                                    {
                                                        _16127 = texelFetch(CsmMap1, ivec3(_16066, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 2u)
                                                    {
                                                        _16127 = texelFetch(CsmMap2, ivec3(_16066, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16127 = texelFetch(CsmMap3, ivec3(_16066, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16146 = clamp(ivec2(_9777) + ivec2(1, -1), ivec2(0), ivec2(_9766));
                                                float _16207;
                                                do
                                                {
                                                    if (_13160 == 0u)
                                                    {
                                                        _16207 = texelFetch(CsmMap0, ivec3(_16146, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 1u)
                                                    {
                                                        _16207 = texelFetch(CsmMap1, ivec3(_16146, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 2u)
                                                    {
                                                        _16207 = texelFetch(CsmMap2, ivec3(_16146, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16207 = texelFetch(CsmMap3, ivec3(_16146, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16230 = clamp(ivec2(_9777) + ivec2(-1, 0), ivec2(0), ivec2(_9766));
                                                float _16291;
                                                do
                                                {
                                                    if (_13160 == 0u)
                                                    {
                                                        _16291 = texelFetch(CsmMap0, ivec3(_16230, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 1u)
                                                    {
                                                        _16291 = texelFetch(CsmMap1, ivec3(_16230, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 2u)
                                                    {
                                                        _16291 = texelFetch(CsmMap2, ivec3(_16230, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16291 = texelFetch(CsmMap3, ivec3(_16230, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16308 = clamp(ivec2(_9777), ivec2(0), ivec2(_9766));
                                                float _16369;
                                                do
                                                {
                                                    if (_13160 == 0u)
                                                    {
                                                        _16369 = texelFetch(CsmMap0, ivec3(_16308, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 1u)
                                                    {
                                                        _16369 = texelFetch(CsmMap1, ivec3(_16308, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 2u)
                                                    {
                                                        _16369 = texelFetch(CsmMap2, ivec3(_16308, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16369 = texelFetch(CsmMap3, ivec3(_16308, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16386 = clamp(ivec2(_9777) + ivec2(1, 0), ivec2(0), ivec2(_9766));
                                                float _16447;
                                                do
                                                {
                                                    if (_13160 == 0u)
                                                    {
                                                        _16447 = texelFetch(CsmMap0, ivec3(_16386, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 1u)
                                                    {
                                                        _16447 = texelFetch(CsmMap1, ivec3(_16386, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 2u)
                                                    {
                                                        _16447 = texelFetch(CsmMap2, ivec3(_16386, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16447 = texelFetch(CsmMap3, ivec3(_16386, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16473 = clamp(ivec2(_9777) + ivec2(-1, 1), ivec2(0), ivec2(_9766));
                                                float _16534;
                                                do
                                                {
                                                    if (_13160 == 0u)
                                                    {
                                                        _16534 = texelFetch(CsmMap0, ivec3(_16473, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 1u)
                                                    {
                                                        _16534 = texelFetch(CsmMap1, ivec3(_16473, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 2u)
                                                    {
                                                        _16534 = texelFetch(CsmMap2, ivec3(_16473, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16534 = texelFetch(CsmMap3, ivec3(_16473, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16551 = clamp(ivec2(_9777) + ivec2(0, 1), ivec2(0), ivec2(_9766));
                                                float _16612;
                                                do
                                                {
                                                    if (_13160 == 0u)
                                                    {
                                                        _16612 = texelFetch(CsmMap0, ivec3(_16551, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 1u)
                                                    {
                                                        _16612 = texelFetch(CsmMap1, ivec3(_16551, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 2u)
                                                    {
                                                        _16612 = texelFetch(CsmMap2, ivec3(_16551, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16612 = texelFetch(CsmMap3, ivec3(_16551, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16629 = clamp(ivec2(_9777) + ivec2(1), ivec2(0), ivec2(_9766));
                                                float _16690;
                                                do
                                                {
                                                    if (_13160 == 0u)
                                                    {
                                                        _16690 = texelFetch(CsmMap0, ivec3(_16629, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 1u)
                                                    {
                                                        _16690 = texelFetch(CsmMap1, ivec3(_16629, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13160 == 2u)
                                                    {
                                                        _16690 = texelFetch(CsmMap2, ivec3(_16629, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16690 = texelFetch(CsmMap3, ivec3(_16629, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16694 = (((((((((_9680[0] * _9681[0]) * float(_9750 <= _13176)) + ((_9680[1] * _9681[0]) * float(_9750 <= _16127))) + ((_9680[2] * _9681[0]) * float(_9750 <= _16207))) + ((_9680[0] * _9681[1]) * float(_9750 <= _16291))) + ((_9680[1] * _9681[1]) * float(_9750 <= _16369))) + ((_9680[2] * _9681[1]) * float(_9750 <= _16447))) + ((_9680[0] * _9681[2]) * float(_9750 <= _16534))) + ((_9680[1] * _9681[2]) * float(_9750 <= _16612))) + ((_9680[2] * _9681[2]) * float(_9750 <= _16690));
                                                _13171 = _16694;
                                            }
                                            else
                                            {
                                                float _13173;
                                                if (_784.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9878 = floor(_9769);
                                                    vec2 _9688 = _9769 - _9878;
                                                    ivec2 _9900 = clamp(ivec2(_9878), ivec2(0), ivec2(_9766));
                                                    float _13165;
                                                    do
                                                    {
                                                        if (_13160 == 0u)
                                                        {
                                                            _13165 = texelFetch(CsmMap0, ivec3(_9900, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 1u)
                                                        {
                                                            _13165 = texelFetch(CsmMap1, ivec3(_9900, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 2u)
                                                        {
                                                            _13165 = texelFetch(CsmMap2, ivec3(_9900, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13165 = texelFetch(CsmMap3, ivec3(_9900, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16710 = clamp(ivec2(_9878) + ivec2(1, 0), ivec2(0), ivec2(_9766));
                                                    float _16781;
                                                    do
                                                    {
                                                        if (_13160 == 0u)
                                                        {
                                                            _16781 = texelFetch(CsmMap0, ivec3(_16710, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 1u)
                                                        {
                                                            _16781 = texelFetch(CsmMap1, ivec3(_16710, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 2u)
                                                        {
                                                            _16781 = texelFetch(CsmMap2, ivec3(_16710, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16781 = texelFetch(CsmMap3, ivec3(_16710, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16802 = clamp(ivec2(_9878) + ivec2(0, 1), ivec2(0), ivec2(_9766));
                                                    float _16873;
                                                    do
                                                    {
                                                        if (_13160 == 0u)
                                                        {
                                                            _16873 = texelFetch(CsmMap0, ivec3(_16802, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 1u)
                                                        {
                                                            _16873 = texelFetch(CsmMap1, ivec3(_16802, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 2u)
                                                        {
                                                            _16873 = texelFetch(CsmMap2, ivec3(_16802, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16873 = texelFetch(CsmMap3, ivec3(_16802, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16888 = clamp(ivec2(_9878) + ivec2(1), ivec2(0), ivec2(_9766));
                                                    float _16959;
                                                    do
                                                    {
                                                        if (_13160 == 0u)
                                                        {
                                                            _16959 = texelFetch(CsmMap0, ivec3(_16888, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 1u)
                                                        {
                                                            _16959 = texelFetch(CsmMap1, ivec3(_16888, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 2u)
                                                        {
                                                            _16959 = texelFetch(CsmMap2, ivec3(_16888, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16959 = texelFetch(CsmMap3, ivec3(_16888, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _13173 = (((((1.0 - _9688.x) * (1.0 - _9688.y)) * float(_9750 <= _13165)) + ((_9688.x * (1.0 - _9688.y)) * float(_9750 <= _16781))) + (((1.0 - _9688.x) * _9688.y) * float(_9750 <= _16873))) + ((_9688.x * _9688.y) * float(_9750 <= _16959));
                                                }
                                                else
                                                {
                                                    ivec2 _9942 = clamp(ivec2(floor(_9763)), ivec2(0), ivec2(_9766));
                                                    float _13161;
                                                    do
                                                    {
                                                        if (_13160 == 0u)
                                                        {
                                                            _13161 = texelFetch(CsmMap0, ivec3(_9942, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 1u)
                                                        {
                                                            _13161 = texelFetch(CsmMap1, ivec3(_9942, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13160 == 2u)
                                                        {
                                                            _13161 = texelFetch(CsmMap2, ivec3(_9942, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13161 = texelFetch(CsmMap3, ivec3(_9942, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _13173 = float(_9750 <= _13161);
                                                }
                                                _13171 = _13173;
                                            }
                                            _13180 = _13171;
                                            break;
                                        } while(false);
                                        float _9629 = _784.Csm.blendFraction * (_784.Csm.cascades[_13160].splitFar - _784.Csm.cascades[_13160].splitNear);
                                        float _13211;
                                        if ((((_13160 + 1u) < _784.Csm.cascadeCount) && (_9629 > 0.0)) && (i_viewDepth > (_784.Csm.cascades[_13160].splitFar - _9629)))
                                        {
                                            uint _9657 = _13160 + 1u;
                                            float _13210;
                                            do
                                            {
                                                vec4 _10230 = vec4(i_worldPos + (_12963 * (_784.Csm.normalBias * _784.Csm.cascades[_9657].texelWorldSize)), 1.0) * _784.Csm.cascades[_9657].viewProj;
                                                vec3 _10171 = _10230.xyz;
                                                if (any(greaterThan(abs(_10230.xy), vec2(1.0))) || (_10171.z > 1.0))
                                                {
                                                    _13210 = 1.0;
                                                    break;
                                                }
                                                float _10250 = _10171.z - (_784.Csm.depthBias / _784.Csm.cascades[_9657].depthRange);
                                                vec2 _10263 = vec2((_10171.x * 0.5) + 0.5, 0.5 - (_10171.y * 0.5)) * _784.Csm.shadowMapSize;
                                                int _10266 = int(_784.Csm.shadowMapSize) - 1;
                                                vec2 _10269 = _10263 - vec2(0.5);
                                                float _13201;
                                                if (_784.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _10277 = floor(_10263);
                                                    vec2 _10179 = _10269 - _10277;
                                                    float _10180[3] = float[]((0.5 * (0.5 - _10179.x)) * (0.5 - _10179.x), 0.75 - (_10179.x * _10179.x), (0.5 * (0.5 + _10179.x)) * (0.5 + _10179.x));
                                                    float _10181[3] = float[]((0.5 * (0.5 - _10179.y)) * (0.5 - _10179.y), 0.75 - (_10179.y * _10179.y), (0.5 * (0.5 + _10179.y)) * (0.5 + _10179.y));
                                                    ivec2 _10347 = clamp(ivec2(_10277) + ivec2(-1), ivec2(0), ivec2(_10266));
                                                    float _13206;
                                                    do
                                                    {
                                                        if (_9657 == 0u)
                                                        {
                                                            _13206 = texelFetch(CsmMap0, ivec3(_10347, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 1u)
                                                        {
                                                            _13206 = texelFetch(CsmMap1, ivec3(_10347, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 2u)
                                                        {
                                                            _13206 = texelFetch(CsmMap2, ivec3(_10347, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13206 = texelFetch(CsmMap3, ivec3(_10347, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15151 = clamp(ivec2(_10277) + ivec2(0, -1), ivec2(0), ivec2(_10266));
                                                    float _15212;
                                                    do
                                                    {
                                                        if (_9657 == 0u)
                                                        {
                                                            _15212 = texelFetch(CsmMap0, ivec3(_15151, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 1u)
                                                        {
                                                            _15212 = texelFetch(CsmMap1, ivec3(_15151, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 2u)
                                                        {
                                                            _15212 = texelFetch(CsmMap2, ivec3(_15151, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15212 = texelFetch(CsmMap3, ivec3(_15151, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15231 = clamp(ivec2(_10277) + ivec2(1, -1), ivec2(0), ivec2(_10266));
                                                    float _15292;
                                                    do
                                                    {
                                                        if (_9657 == 0u)
                                                        {
                                                            _15292 = texelFetch(CsmMap0, ivec3(_15231, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 1u)
                                                        {
                                                            _15292 = texelFetch(CsmMap1, ivec3(_15231, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 2u)
                                                        {
                                                            _15292 = texelFetch(CsmMap2, ivec3(_15231, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15292 = texelFetch(CsmMap3, ivec3(_15231, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15315 = clamp(ivec2(_10277) + ivec2(-1, 0), ivec2(0), ivec2(_10266));
                                                    float _15376;
                                                    do
                                                    {
                                                        if (_9657 == 0u)
                                                        {
                                                            _15376 = texelFetch(CsmMap0, ivec3(_15315, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 1u)
                                                        {
                                                            _15376 = texelFetch(CsmMap1, ivec3(_15315, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 2u)
                                                        {
                                                            _15376 = texelFetch(CsmMap2, ivec3(_15315, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15376 = texelFetch(CsmMap3, ivec3(_15315, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15393 = clamp(ivec2(_10277), ivec2(0), ivec2(_10266));
                                                    float _15454;
                                                    do
                                                    {
                                                        if (_9657 == 0u)
                                                        {
                                                            _15454 = texelFetch(CsmMap0, ivec3(_15393, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 1u)
                                                        {
                                                            _15454 = texelFetch(CsmMap1, ivec3(_15393, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 2u)
                                                        {
                                                            _15454 = texelFetch(CsmMap2, ivec3(_15393, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15454 = texelFetch(CsmMap3, ivec3(_15393, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15471 = clamp(ivec2(_10277) + ivec2(1, 0), ivec2(0), ivec2(_10266));
                                                    float _15532;
                                                    do
                                                    {
                                                        if (_9657 == 0u)
                                                        {
                                                            _15532 = texelFetch(CsmMap0, ivec3(_15471, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 1u)
                                                        {
                                                            _15532 = texelFetch(CsmMap1, ivec3(_15471, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 2u)
                                                        {
                                                            _15532 = texelFetch(CsmMap2, ivec3(_15471, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15532 = texelFetch(CsmMap3, ivec3(_15471, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15558 = clamp(ivec2(_10277) + ivec2(-1, 1), ivec2(0), ivec2(_10266));
                                                    float _15619;
                                                    do
                                                    {
                                                        if (_9657 == 0u)
                                                        {
                                                            _15619 = texelFetch(CsmMap0, ivec3(_15558, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 1u)
                                                        {
                                                            _15619 = texelFetch(CsmMap1, ivec3(_15558, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 2u)
                                                        {
                                                            _15619 = texelFetch(CsmMap2, ivec3(_15558, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15619 = texelFetch(CsmMap3, ivec3(_15558, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15636 = clamp(ivec2(_10277) + ivec2(0, 1), ivec2(0), ivec2(_10266));
                                                    float _15697;
                                                    do
                                                    {
                                                        if (_9657 == 0u)
                                                        {
                                                            _15697 = texelFetch(CsmMap0, ivec3(_15636, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 1u)
                                                        {
                                                            _15697 = texelFetch(CsmMap1, ivec3(_15636, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 2u)
                                                        {
                                                            _15697 = texelFetch(CsmMap2, ivec3(_15636, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15697 = texelFetch(CsmMap3, ivec3(_15636, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15714 = clamp(ivec2(_10277) + ivec2(1), ivec2(0), ivec2(_10266));
                                                    float _15775;
                                                    do
                                                    {
                                                        if (_9657 == 0u)
                                                        {
                                                            _15775 = texelFetch(CsmMap0, ivec3(_15714, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 1u)
                                                        {
                                                            _15775 = texelFetch(CsmMap1, ivec3(_15714, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9657 == 2u)
                                                        {
                                                            _15775 = texelFetch(CsmMap2, ivec3(_15714, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15775 = texelFetch(CsmMap3, ivec3(_15714, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15779 = (((((((((_10180[0] * _10181[0]) * float(_10250 <= _13206)) + ((_10180[1] * _10181[0]) * float(_10250 <= _15212))) + ((_10180[2] * _10181[0]) * float(_10250 <= _15292))) + ((_10180[0] * _10181[1]) * float(_10250 <= _15376))) + ((_10180[1] * _10181[1]) * float(_10250 <= _15454))) + ((_10180[2] * _10181[1]) * float(_10250 <= _15532))) + ((_10180[0] * _10181[2]) * float(_10250 <= _15619))) + ((_10180[1] * _10181[2]) * float(_10250 <= _15697))) + ((_10180[2] * _10181[2]) * float(_10250 <= _15775));
                                                    _13201 = _15779;
                                                }
                                                else
                                                {
                                                    float _13203;
                                                    if (_784.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10378 = floor(_10269);
                                                        vec2 _10188 = _10269 - _10378;
                                                        ivec2 _10400 = clamp(ivec2(_10378), ivec2(0), ivec2(_10266));
                                                        float _13195;
                                                        do
                                                        {
                                                            if (_9657 == 0u)
                                                            {
                                                                _13195 = texelFetch(CsmMap0, ivec3(_10400, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 1u)
                                                            {
                                                                _13195 = texelFetch(CsmMap1, ivec3(_10400, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 2u)
                                                            {
                                                                _13195 = texelFetch(CsmMap2, ivec3(_10400, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _13195 = texelFetch(CsmMap3, ivec3(_10400, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15795 = clamp(ivec2(_10378) + ivec2(1, 0), ivec2(0), ivec2(_10266));
                                                        float _15866;
                                                        do
                                                        {
                                                            if (_9657 == 0u)
                                                            {
                                                                _15866 = texelFetch(CsmMap0, ivec3(_15795, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 1u)
                                                            {
                                                                _15866 = texelFetch(CsmMap1, ivec3(_15795, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 2u)
                                                            {
                                                                _15866 = texelFetch(CsmMap2, ivec3(_15795, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15866 = texelFetch(CsmMap3, ivec3(_15795, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15887 = clamp(ivec2(_10378) + ivec2(0, 1), ivec2(0), ivec2(_10266));
                                                        float _15958;
                                                        do
                                                        {
                                                            if (_9657 == 0u)
                                                            {
                                                                _15958 = texelFetch(CsmMap0, ivec3(_15887, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 1u)
                                                            {
                                                                _15958 = texelFetch(CsmMap1, ivec3(_15887, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 2u)
                                                            {
                                                                _15958 = texelFetch(CsmMap2, ivec3(_15887, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15958 = texelFetch(CsmMap3, ivec3(_15887, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15973 = clamp(ivec2(_10378) + ivec2(1), ivec2(0), ivec2(_10266));
                                                        float _16044;
                                                        do
                                                        {
                                                            if (_9657 == 0u)
                                                            {
                                                                _16044 = texelFetch(CsmMap0, ivec3(_15973, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 1u)
                                                            {
                                                                _16044 = texelFetch(CsmMap1, ivec3(_15973, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 2u)
                                                            {
                                                                _16044 = texelFetch(CsmMap2, ivec3(_15973, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _16044 = texelFetch(CsmMap3, ivec3(_15973, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _13203 = (((((1.0 - _10188.x) * (1.0 - _10188.y)) * float(_10250 <= _13195)) + ((_10188.x * (1.0 - _10188.y)) * float(_10250 <= _15866))) + (((1.0 - _10188.x) * _10188.y) * float(_10250 <= _15958))) + ((_10188.x * _10188.y) * float(_10250 <= _16044));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10442 = clamp(ivec2(floor(_10263)), ivec2(0), ivec2(_10266));
                                                        float _13191;
                                                        do
                                                        {
                                                            if (_9657 == 0u)
                                                            {
                                                                _13191 = texelFetch(CsmMap0, ivec3(_10442, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 1u)
                                                            {
                                                                _13191 = texelFetch(CsmMap1, ivec3(_10442, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9657 == 2u)
                                                            {
                                                                _13191 = texelFetch(CsmMap2, ivec3(_10442, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _13191 = texelFetch(CsmMap3, ivec3(_10442, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _13203 = float(_10250 <= _13191);
                                                    }
                                                    _13201 = _13203;
                                                }
                                                _13210 = _13201;
                                                break;
                                            } while(false);
                                            _13211 = mix(_13180, _13210, clamp((i_viewDepth - (_784.Csm.cascades[_13160].splitFar - _9629)) / _9629, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _13211 = _13180;
                                        }
                                        _13212 = _13211;
                                        break;
                                    } while(false);
                                    _13213 = _13212;
                                    break;
                                } while(false);
                                vec3 _5402 = -_1630.SunLight.direction;
                                vec3 _5409 = (_1630.SunLight.color * _1630.SunLight.intensity) * ((_4994 > 0.5) ? _13213 : 1.0);
                                vec3 _13262;
                                if (_5361 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10734 = (_12963 * _5367) - _1630.SunLight.direction;
                                    float _10737 = dot(_10734, _10734);
                                    vec3 _10743 = _10734 * inversesqrt(_10737);
                                    bvec3 _10745 = bvec3(_10737 > 9.9999999392252902907785028219223e-09);
                                    _13262 = ((((_5409 * _12965) * _5358) * pow(clamp(dot(_5102, -vec3(_10745.x ? _10743.x : _5402.x, _10745.y ? _10743.y : _5402.y, _10745.z ? _10743.z : _5402.z)), 0.0, 1.0), max(_5370, 0.5))) * max(_5361, 0.0)) * exp(-max(_5364, 0.0));
                                }
                                else
                                {
                                    _13262 = vec3(0.0);
                                }
                                float _10701 = dot(_12963, _5402);
                                _13290 = _13262 + ((((_5409 * _12965) * _5358) * ((max(0.0, (_10701 + _5375) / (1.0 + _5375)) - max(0.0, _10701)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _13290 = vec3(0.0);
                            }
                            uvec3 _10774 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1683.ClusterGridData.tileSizePx)), uvec2(_1683.ClusterGridData.gridX - 1u, _1683.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1683.ClusterGridData.zNear)) * _1683.ClusterGridData.sliceScale) + _1683.ClusterGridData.sliceBias), 0.0, float(_1683.ClusterGridData.gridZ - 1u))));
                            uint _10840 = (_10774.x + (_10774.y * _1683.ClusterGridData.gridX)) + ((_10774.z * _1683.ClusterGridData.gridX) * _1683.ClusterGridData.gridY);
                            vec3 _13289;
                            _13289 = _13290;
                            mat4 _12589[6];
                            mat4 _12599[6];
                            vec3 _13736;
                            for (uint _13288 = 0u; _13288 < LightGrid_1._data[_10840].count; _13289 = _13736, _13288++)
                            {
                                uint _5478 = LightGrid_1._data[_10840].offset + _13288;
                                if (LightIndexList_1._data[_5478] < _1683.ClusterGridData.numPointLights)
                                {
                                    vec3 _5508 = PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].position - i_worldPos;
                                    float _5510 = length(_5508);
                                    vec3 _5515 = _5508 / vec3(max(_5510, 9.9999997473787516355514526367188e-05));
                                    float _10848 = _5510 / PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].radius;
                                    float _10851 = _10848 * _10848;
                                    float _10856 = clamp(1.0 - (_10851 * _10851), 0.0, 1.0);
                                    float _10864 = (_10856 * _10856) / max(_5510 * _5510, 9.9999997473787516355514526367188e-05);
                                    vec3 _13737;
                                    if (_10864 > 0.0)
                                    {
                                        float _13375;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].flags & 8u) == 0u)
                                            {
                                                _13375 = 1.0;
                                                break;
                                            }
                                            float _13374;
                                            do
                                            {
                                                if (_4994 < 0.5)
                                                {
                                                    _13374 = 1.0;
                                                    break;
                                                }
                                                vec4 _12597 = _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].posType;
                                                vec4 _12598 = _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].params;
                                                _12599[0] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].vp[0u]);
                                                _12599[1] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].vp[1u]);
                                                _12599[2] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].vp[2u]);
                                                _12599[3] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].vp[3u]);
                                                _12599[4] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].vp[4u]);
                                                _12599[5] = spvWorkaroundRowMajor(_1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].vp[5u]);
                                                float _10948 = length(i_worldPos - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].posType.xyz);
                                                float _10958 = dot(_12963, i_worldPos - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].posType.xyz) / max(_10948, 9.9999997473787516355514526367188e-05);
                                                vec3 _10976 = i_worldPos + (_12963 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10948) / _12598.z) * sqrt(clamp(1.0 - (_10958 * _10958), 0.0, 1.0)))));
                                                vec3 _10981 = _10976 - _1301.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex].posType.xyz;
                                                vec3 _10892 = _10981;
                                                uint _13363;
                                                if (_12597.w < 0.5)
                                                {
                                                    vec3 _10894 = abs(_10981);
                                                    uint _13364;
                                                    if ((_10894.x >= _10894.y) && (_10894.x >= _10894.z))
                                                    {
                                                        _13364 = (_10892.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13365;
                                                        if (_10894.y >= _10894.z)
                                                        {
                                                            _13365 = (_10892.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13365 = (_10892.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13364 = _13365;
                                                    }
                                                    _13363 = _13364;
                                                }
                                                else
                                                {
                                                    _13363 = 0u;
                                                }
                                                if (_13363 >= uint(_12598.y))
                                                {
                                                    _13374 = 1.0;
                                                    break;
                                                }
                                                vec4 _10895 = vec4(_10976, 1.0) * _12599[_13363];
                                                if (_10895.w <= _12598.x)
                                                {
                                                    _13374 = 1.0;
                                                    break;
                                                }
                                                float _11050 = _10895.x / _10895.w;
                                                float _11055 = _10895.y / _10895.w;
                                                if ((_12597.w >= 0.5) && ((abs(_11050) > 1.0) || (abs(_11055) > 1.0)))
                                                {
                                                    _13374 = 1.0;
                                                    break;
                                                }
                                                int _11075 = int(_12598.z);
                                                int _11087 = clamp(int(roundEven((((clamp(_11050, -1.0, 1.0) * 0.5) + 0.5) * float(_11075)) - 0.5)), 0, _11075 - 1);
                                                int _11099 = clamp(int(roundEven(((0.5 - (clamp(_11055, -1.0, 1.0) * 0.5)) * float(_11075)) - 0.5)), 0, _11075 - 1);
                                                int _11103 = int(_13363) * _11075;
                                                int _11107 = (_11103 + _11075) - 1;
                                                float _11112 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10895.w);
                                                int _11134 = clamp(_11087 + (-1), 0, _11075 - 1);
                                                int _11146 = clamp(clamp(_11099 + (-1), 0, _11075 - 1) + _11103, _11103, _11107);
                                                float _13370;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 0u)
                                                    {
                                                        _13370 = texelFetch(PointShadowMap0, ivec3(_11134, _11146, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 1u)
                                                    {
                                                        _13370 = texelFetch(PointShadowMap1, ivec3(_11134, _11146, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 2u)
                                                    {
                                                        _13370 = texelFetch(PointShadowMap2, ivec3(_11134, _11146, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13370 = texelFetch(PointShadowMap3, ivec3(_11134, _11146, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14491 = clamp(_11087, 0, _11075 - 1);
                                                int _14496 = clamp(clamp(_11099 + (-1), 0, _11075 - 1) + _11103, _11103, _11107);
                                                float _14553;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 0u)
                                                    {
                                                        _14553 = texelFetch(PointShadowMap0, ivec3(_14491, _14496, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 1u)
                                                    {
                                                        _14553 = texelFetch(PointShadowMap1, ivec3(_14491, _14496, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 2u)
                                                    {
                                                        _14553 = texelFetch(PointShadowMap2, ivec3(_14491, _14496, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14553 = texelFetch(PointShadowMap3, ivec3(_14491, _14496, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14572 = clamp(_11087 + 1, 0, _11075 - 1);
                                                int _14577 = clamp(clamp(_11099 + (-1), 0, _11075 - 1) + _11103, _11103, _11107);
                                                float _14634;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 0u)
                                                    {
                                                        _14634 = texelFetch(PointShadowMap0, ivec3(_14572, _14577, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 1u)
                                                    {
                                                        _14634 = texelFetch(PointShadowMap1, ivec3(_14572, _14577, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 2u)
                                                    {
                                                        _14634 = texelFetch(PointShadowMap2, ivec3(_14572, _14577, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14634 = texelFetch(PointShadowMap3, ivec3(_14572, _14577, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14659 = clamp(_11087 + (-1), 0, _11075 - 1);
                                                int _14664 = clamp(clamp(_11099, 0, _11075 - 1) + _11103, _11103, _11107);
                                                float _14721;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 0u)
                                                    {
                                                        _14721 = texelFetch(PointShadowMap0, ivec3(_14659, _14664, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 1u)
                                                    {
                                                        _14721 = texelFetch(PointShadowMap1, ivec3(_14659, _14664, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 2u)
                                                    {
                                                        _14721 = texelFetch(PointShadowMap2, ivec3(_14659, _14664, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14721 = texelFetch(PointShadowMap3, ivec3(_14659, _14664, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14738 = clamp(_11087, 0, _11075 - 1);
                                                int _14743 = clamp(clamp(_11099, 0, _11075 - 1) + _11103, _11103, _11107);
                                                float _14800;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 0u)
                                                    {
                                                        _14800 = texelFetch(PointShadowMap0, ivec3(_14738, _14743, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 1u)
                                                    {
                                                        _14800 = texelFetch(PointShadowMap1, ivec3(_14738, _14743, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 2u)
                                                    {
                                                        _14800 = texelFetch(PointShadowMap2, ivec3(_14738, _14743, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14800 = texelFetch(PointShadowMap3, ivec3(_14738, _14743, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14817 = clamp(_11087 + 1, 0, _11075 - 1);
                                                int _14822 = clamp(clamp(_11099, 0, _11075 - 1) + _11103, _11103, _11107);
                                                float _14879;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 0u)
                                                    {
                                                        _14879 = texelFetch(PointShadowMap0, ivec3(_14817, _14822, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 1u)
                                                    {
                                                        _14879 = texelFetch(PointShadowMap1, ivec3(_14817, _14822, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 2u)
                                                    {
                                                        _14879 = texelFetch(PointShadowMap2, ivec3(_14817, _14822, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14879 = texelFetch(PointShadowMap3, ivec3(_14817, _14822, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14907 = clamp(_11087 + (-1), 0, _11075 - 1);
                                                int _14912 = clamp(clamp(_11099 + 1, 0, _11075 - 1) + _11103, _11103, _11107);
                                                float _14969;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 0u)
                                                    {
                                                        _14969 = texelFetch(PointShadowMap0, ivec3(_14907, _14912, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 1u)
                                                    {
                                                        _14969 = texelFetch(PointShadowMap1, ivec3(_14907, _14912, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 2u)
                                                    {
                                                        _14969 = texelFetch(PointShadowMap2, ivec3(_14907, _14912, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14969 = texelFetch(PointShadowMap3, ivec3(_14907, _14912, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14986 = clamp(_11087, 0, _11075 - 1);
                                                int _14991 = clamp(clamp(_11099 + 1, 0, _11075 - 1) + _11103, _11103, _11107);
                                                float _15048;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 0u)
                                                    {
                                                        _15048 = texelFetch(PointShadowMap0, ivec3(_14986, _14991, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 1u)
                                                    {
                                                        _15048 = texelFetch(PointShadowMap1, ivec3(_14986, _14991, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 2u)
                                                    {
                                                        _15048 = texelFetch(PointShadowMap2, ivec3(_14986, _14991, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15048 = texelFetch(PointShadowMap3, ivec3(_14986, _14991, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _15065 = clamp(_11087 + 1, 0, _11075 - 1);
                                                int _15070 = clamp(clamp(_11099 + 1, 0, _11075 - 1) + _11103, _11103, _11107);
                                                float _15127;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 0u)
                                                    {
                                                        _15127 = texelFetch(PointShadowMap0, ivec3(_15065, _15070, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 1u)
                                                    {
                                                        _15127 = texelFetch(PointShadowMap1, ivec3(_15065, _15070, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].shadowIndex == 2u)
                                                    {
                                                        _15127 = texelFetch(PointShadowMap2, ivec3(_15065, _15070, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15127 = texelFetch(PointShadowMap3, ivec3(_15065, _15070, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13374 = ((((((((float(_13370 >= (_10895.w - _11112)) + ((_14553 >= (_10895.w - _11112)) ? 2.0 : 0.0)) + float(_14634 >= (_10895.w - _11112))) + ((_14721 >= (_10895.w - _11112)) ? 2.0 : 0.0)) + ((_14800 >= (_10895.w - _11112)) ? 4.0 : 0.0)) + ((_14879 >= (_10895.w - _11112)) ? 2.0 : 0.0)) + float(_14969 >= (_10895.w - _11112))) + ((_15048 >= (_10895.w - _11112)) ? 2.0 : 0.0)) + float(_15127 >= (_10895.w - _11112))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13375 = _13374;
                                            break;
                                        } while(false);
                                        vec3 _5546 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5478]].intensity) * _10864) * (((_5361 > 0.001000000047497451305389404296875) && (_4994 > 0.5)) ? _13375 : 1.0);
                                        vec3 _13392;
                                        if (_5361 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11314 = _5515 + (_12963 * _5367);
                                            float _11317 = dot(_11314, _11314);
                                            vec3 _11323 = _11314 * inversesqrt(_11317);
                                            bvec3 _11325 = bvec3(_11317 > 9.9999999392252902907785028219223e-09);
                                            _13392 = ((((_5546 * _12965) * _5358) * pow(clamp(dot(_5102, -vec3(_11325.x ? _11323.x : _5515.x, _11325.y ? _11323.y : _5515.y, _11325.z ? _11323.z : _5515.z)), 0.0, 1.0), max(_5370, 0.5))) * max(_5361, 0.0)) * exp(-max(_5364, 0.0));
                                        }
                                        else
                                        {
                                            _13392 = vec3(0.0);
                                        }
                                        float _11281 = dot(_12963, _5515);
                                        _13737 = _13289 + (_13392 + ((((_5546 * _12965) * _5358) * ((max(0.0, (_11281 + _5375) / (1.0 + _5375)) - max(0.0, _11281)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13737 = _13289;
                                    }
                                    _13736 = _13737;
                                }
                                else
                                {
                                    uint _5565 = LightIndexList_1._data[_5478] - _1683.ClusterGridData.numPointLights;
                                    vec3 _5592 = SpotLightsBuffer_1._data[_5565].position - i_worldPos;
                                    float _5594 = length(_5592);
                                    vec3 _5599 = _5592 / vec3(max(_5594, 9.9999997473787516355514526367188e-05));
                                    float _11357 = _5594 / SpotLightsBuffer_1._data[_5565].radius;
                                    float _11360 = _11357 * _11357;
                                    float _11365 = clamp(1.0 - (_11360 * _11360), 0.0, 1.0);
                                    float _11382 = clamp((dot(-_5599, SpotLightsBuffer_1._data[_5565].direction) * SpotLightsBuffer_1._data[_5565].spotScale) + SpotLightsBuffer_1._data[_5565].spotOffset, 0.0, 1.0);
                                    float _5615 = ((_11365 * _11365) / max(_5594 * _5594, 9.9999997473787516355514526367188e-05)) * (_11382 * _11382);
                                    vec3 _13738;
                                    if (_5615 > 0.0)
                                    {
                                        float _13333;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5565].flags & 8u) == 0u)
                                            {
                                                _13333 = 1.0;
                                                break;
                                            }
                                            float _13332;
                                            do
                                            {
                                                if (_4994 < 0.5)
                                                {
                                                    _13332 = 1.0;
                                                    break;
                                                }
                                                vec4 _12587 = _1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].posType;
                                                vec4 _12588 = _1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].params;
                                                _12589[0] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].vp[0u]);
                                                _12589[1] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].vp[1u]);
                                                _12589[2] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].vp[2u]);
                                                _12589[3] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].vp[3u]);
                                                _12589[4] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].vp[4u]);
                                                _12589[5] = spvWorkaroundRowMajor(_1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].vp[5u]);
                                                float _11469 = length(i_worldPos - _1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].posType.xyz);
                                                float _11479 = dot(_12963, i_worldPos - _1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].posType.xyz) / max(_11469, 9.9999997473787516355514526367188e-05);
                                                vec3 _11497 = i_worldPos + (_12963 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11469) / _12588.z) * sqrt(clamp(1.0 - (_11479 * _11479), 0.0, 1.0)))));
                                                vec3 _11502 = _11497 - _1301.PointShadows[SpotLightsBuffer_1._data[_5565].shadowIndex].posType.xyz;
                                                vec3 _11413 = _11502;
                                                uint _13321;
                                                if (_12587.w < 0.5)
                                                {
                                                    vec3 _11415 = abs(_11502);
                                                    uint _13322;
                                                    if ((_11415.x >= _11415.y) && (_11415.x >= _11415.z))
                                                    {
                                                        _13322 = (_11413.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13323;
                                                        if (_11415.y >= _11415.z)
                                                        {
                                                            _13323 = (_11413.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13323 = (_11413.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13322 = _13323;
                                                    }
                                                    _13321 = _13322;
                                                }
                                                else
                                                {
                                                    _13321 = 0u;
                                                }
                                                if (_13321 >= uint(_12588.y))
                                                {
                                                    _13332 = 1.0;
                                                    break;
                                                }
                                                vec4 _11416 = vec4(_11497, 1.0) * _12589[_13321];
                                                if (_11416.w <= _12588.x)
                                                {
                                                    _13332 = 1.0;
                                                    break;
                                                }
                                                float _11571 = _11416.x / _11416.w;
                                                float _11576 = _11416.y / _11416.w;
                                                if ((_12587.w >= 0.5) && ((abs(_11571) > 1.0) || (abs(_11576) > 1.0)))
                                                {
                                                    _13332 = 1.0;
                                                    break;
                                                }
                                                int _11596 = int(_12588.z);
                                                int _11608 = clamp(int(roundEven((((clamp(_11571, -1.0, 1.0) * 0.5) + 0.5) * float(_11596)) - 0.5)), 0, _11596 - 1);
                                                int _11620 = clamp(int(roundEven(((0.5 - (clamp(_11576, -1.0, 1.0) * 0.5)) * float(_11596)) - 0.5)), 0, _11596 - 1);
                                                int _11624 = int(_13321) * _11596;
                                                int _11628 = (_11624 + _11596) - 1;
                                                float _11633 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11416.w);
                                                int _11655 = clamp(_11608 + (-1), 0, _11596 - 1);
                                                int _11667 = clamp(clamp(_11620 + (-1), 0, _11596 - 1) + _11624, _11624, _11628);
                                                float _13328;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 0u)
                                                    {
                                                        _13328 = texelFetch(PointShadowMap0, ivec3(_11655, _11667, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 1u)
                                                    {
                                                        _13328 = texelFetch(PointShadowMap1, ivec3(_11655, _11667, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 2u)
                                                    {
                                                        _13328 = texelFetch(PointShadowMap2, ivec3(_11655, _11667, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13328 = texelFetch(PointShadowMap3, ivec3(_11655, _11667, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13833 = clamp(_11608, 0, _11596 - 1);
                                                int _13838 = clamp(clamp(_11620 + (-1), 0, _11596 - 1) + _11624, _11624, _11628);
                                                float _13895;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 0u)
                                                    {
                                                        _13895 = texelFetch(PointShadowMap0, ivec3(_13833, _13838, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 1u)
                                                    {
                                                        _13895 = texelFetch(PointShadowMap1, ivec3(_13833, _13838, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 2u)
                                                    {
                                                        _13895 = texelFetch(PointShadowMap2, ivec3(_13833, _13838, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13895 = texelFetch(PointShadowMap3, ivec3(_13833, _13838, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13914 = clamp(_11608 + 1, 0, _11596 - 1);
                                                int _13919 = clamp(clamp(_11620 + (-1), 0, _11596 - 1) + _11624, _11624, _11628);
                                                float _13976;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 0u)
                                                    {
                                                        _13976 = texelFetch(PointShadowMap0, ivec3(_13914, _13919, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 1u)
                                                    {
                                                        _13976 = texelFetch(PointShadowMap1, ivec3(_13914, _13919, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 2u)
                                                    {
                                                        _13976 = texelFetch(PointShadowMap2, ivec3(_13914, _13919, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13976 = texelFetch(PointShadowMap3, ivec3(_13914, _13919, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14001 = clamp(_11608 + (-1), 0, _11596 - 1);
                                                int _14006 = clamp(clamp(_11620, 0, _11596 - 1) + _11624, _11624, _11628);
                                                float _14063;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 0u)
                                                    {
                                                        _14063 = texelFetch(PointShadowMap0, ivec3(_14001, _14006, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 1u)
                                                    {
                                                        _14063 = texelFetch(PointShadowMap1, ivec3(_14001, _14006, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 2u)
                                                    {
                                                        _14063 = texelFetch(PointShadowMap2, ivec3(_14001, _14006, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14063 = texelFetch(PointShadowMap3, ivec3(_14001, _14006, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14080 = clamp(_11608, 0, _11596 - 1);
                                                int _14085 = clamp(clamp(_11620, 0, _11596 - 1) + _11624, _11624, _11628);
                                                float _14142;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 0u)
                                                    {
                                                        _14142 = texelFetch(PointShadowMap0, ivec3(_14080, _14085, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 1u)
                                                    {
                                                        _14142 = texelFetch(PointShadowMap1, ivec3(_14080, _14085, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 2u)
                                                    {
                                                        _14142 = texelFetch(PointShadowMap2, ivec3(_14080, _14085, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14142 = texelFetch(PointShadowMap3, ivec3(_14080, _14085, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14159 = clamp(_11608 + 1, 0, _11596 - 1);
                                                int _14164 = clamp(clamp(_11620, 0, _11596 - 1) + _11624, _11624, _11628);
                                                float _14221;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 0u)
                                                    {
                                                        _14221 = texelFetch(PointShadowMap0, ivec3(_14159, _14164, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 1u)
                                                    {
                                                        _14221 = texelFetch(PointShadowMap1, ivec3(_14159, _14164, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 2u)
                                                    {
                                                        _14221 = texelFetch(PointShadowMap2, ivec3(_14159, _14164, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14221 = texelFetch(PointShadowMap3, ivec3(_14159, _14164, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14249 = clamp(_11608 + (-1), 0, _11596 - 1);
                                                int _14254 = clamp(clamp(_11620 + 1, 0, _11596 - 1) + _11624, _11624, _11628);
                                                float _14311;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 0u)
                                                    {
                                                        _14311 = texelFetch(PointShadowMap0, ivec3(_14249, _14254, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 1u)
                                                    {
                                                        _14311 = texelFetch(PointShadowMap1, ivec3(_14249, _14254, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 2u)
                                                    {
                                                        _14311 = texelFetch(PointShadowMap2, ivec3(_14249, _14254, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14311 = texelFetch(PointShadowMap3, ivec3(_14249, _14254, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14328 = clamp(_11608, 0, _11596 - 1);
                                                int _14333 = clamp(clamp(_11620 + 1, 0, _11596 - 1) + _11624, _11624, _11628);
                                                float _14390;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 0u)
                                                    {
                                                        _14390 = texelFetch(PointShadowMap0, ivec3(_14328, _14333, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 1u)
                                                    {
                                                        _14390 = texelFetch(PointShadowMap1, ivec3(_14328, _14333, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 2u)
                                                    {
                                                        _14390 = texelFetch(PointShadowMap2, ivec3(_14328, _14333, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14390 = texelFetch(PointShadowMap3, ivec3(_14328, _14333, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14407 = clamp(_11608 + 1, 0, _11596 - 1);
                                                int _14412 = clamp(clamp(_11620 + 1, 0, _11596 - 1) + _11624, _11624, _11628);
                                                float _14469;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 0u)
                                                    {
                                                        _14469 = texelFetch(PointShadowMap0, ivec3(_14407, _14412, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 1u)
                                                    {
                                                        _14469 = texelFetch(PointShadowMap1, ivec3(_14407, _14412, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5565].shadowIndex == 2u)
                                                    {
                                                        _14469 = texelFetch(PointShadowMap2, ivec3(_14407, _14412, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14469 = texelFetch(PointShadowMap3, ivec3(_14407, _14412, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13332 = ((((((((float(_13328 >= (_11416.w - _11633)) + ((_13895 >= (_11416.w - _11633)) ? 2.0 : 0.0)) + float(_13976 >= (_11416.w - _11633))) + ((_14063 >= (_11416.w - _11633)) ? 2.0 : 0.0)) + ((_14142 >= (_11416.w - _11633)) ? 4.0 : 0.0)) + ((_14221 >= (_11416.w - _11633)) ? 2.0 : 0.0)) + float(_14311 >= (_11416.w - _11633))) + ((_14390 >= (_11416.w - _11633)) ? 2.0 : 0.0)) + float(_14469 >= (_11416.w - _11633))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13333 = _13332;
                                            break;
                                        } while(false);
                                        vec3 _5642 = ((SpotLightsBuffer_1._data[_5565].color * SpotLightsBuffer_1._data[_5565].intensity) * _5615) * (((_5361 > 0.001000000047497451305389404296875) && (_4994 > 0.5)) ? _13333 : 1.0);
                                        vec3 _13353;
                                        if (_5361 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11835 = _5599 + (_12963 * _5367);
                                            float _11838 = dot(_11835, _11835);
                                            vec3 _11844 = _11835 * inversesqrt(_11838);
                                            bvec3 _11846 = bvec3(_11838 > 9.9999999392252902907785028219223e-09);
                                            _13353 = ((((_5642 * _12965) * _5358) * pow(clamp(dot(_5102, -vec3(_11846.x ? _11844.x : _5599.x, _11846.y ? _11844.y : _5599.y, _11846.z ? _11844.z : _5599.z)), 0.0, 1.0), max(_5370, 0.5))) * max(_5361, 0.0)) * exp(-max(_5364, 0.0));
                                        }
                                        else
                                        {
                                            _13353 = vec3(0.0);
                                        }
                                        float _11802 = dot(_12963, _5599);
                                        _13738 = _13289 + (_13353 + ((((_5642 * _12965) * _5358) * ((max(0.0, (_11802 + _5375) / (1.0 + _5375)) - max(0.0, _11802)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13738 = _13289;
                                    }
                                    _13736 = _13738;
                                }
                            }
                            _13428 = _5284 + (_13289 * _5378);
                        }
                        else
                        {
                            _13428 = _5284;
                        }
                        _13427 = _13428;
                    }
                    else
                    {
                        _13427 = _5284;
                    }
                    _13426 = _13427;
                }
                _13425 = _13426;
            }
            else
            {
                vec3 _13429;
                if (((i_sssH.w > 0.5) || ((_4903 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5687 = -_1630.SunLight.direction;
                    bvec3 _5688 = bvec3(_1620.Globals.hasSun != 0u);
                    vec3 _5697 = _1630.SunLight.color * _1630.SunLight.intensity;
                    bvec3 _5698 = bvec3(_1620.Globals.hasSun != 0u);
                    vec3 _13159;
                    do
                    {
                        float _11890 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11890 <= 0.001000000047497451305389404296875)
                        {
                            _13159 = _5284;
                            break;
                        }
                        float _11904 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11923 = clamp(min(clamp((dot(_12963, vec3(_5688.x ? _5687.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5688.y ? _5687.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5688.z ? _5687.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11904) / (1.0 + _11904), 0.0, 1.0), clamp(dot(_5284, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12965 * vec3(_5698.x ? _5697.x : vec3(1.0).x, _5698.y ? _5697.y : vec3(1.0).y, _5698.z ? _5697.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11904 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11931 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11923 * 2.0));
                        vec3 _11938 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11923 - 0.5) * 2.0));
                        bvec3 _11939 = bvec3(_11923 < 0.5);
                        vec3 _11940 = vec3(_11939.x ? _11931.x : _11938.x, _11939.y ? _11931.y : _11938.y, _11939.z ? _11931.z : _11938.z);
                        _13159 = mix(_5284, _5284 * (_11940 / vec3(max(dot(_11940, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11890));
                        break;
                    } while(false);
                    _13429 = _13159;
                }
                else
                {
                    _13429 = _5284;
                }
                _13425 = _13429;
            }
            _13424 = _13425;
        }
        else
        {
            _13424 = _5284;
        }
        vec3 _5726 = _13424 + i_emissive;
        vec3 _13545;
        if (_4910 == 1)
        {
            _13545 = _12965 + i_emissive;
        }
        else
        {
            vec3 _13546;
            if (_4910 == 2)
            {
                vec3 _5743 = -_1630.SunLight.direction;
                bvec3 _5744 = bvec3(_1620.Globals.hasSun != 0u);
                vec3 _5745 = vec3(_5744.x ? _5743.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5744.y ? _5743.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5744.z ? _5743.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5753 = _1630.SunLight.color * _1630.SunLight.intensity;
                bvec3 _5754 = bvec3(_1620.Globals.hasSun != 0u);
                float _11975 = clamp(dot(_12963, normalize(_5102 + _5745)), 0.0, 1.0);
                float _11993 = ((_11975 * _11975) * (-0.999997437000274658203125)) + 1.0;
                _13546 = _5726 + ((vec3(_5754.x ? _5753.x : vec3(1.0).x, _5754.y ? _5753.y : vec3(1.0).y, _5754.z ? _5753.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11993) * _11993, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12963, _5102), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12963, _5745), 0.0, 1.0));
            }
            else
            {
                vec3 _13547;
                if (_4910 == 3)
                {
                    vec3 _12014 = reflect(-_5102, _12963);
                    vec3 _12045 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12014.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _12054 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12014.y * (-2.5), 0.0, 1.0)));
                    bvec3 _12055 = bvec3(_12014.y >= 0.0);
                    vec3 _12063 = mix(vec3(0.07999999821186065673828125), _12965, vec3(0.85000002384185791015625));
                    _13547 = (_5726 * 0.3499999940395355224609375) + ((vec3(_12055.x ? _12045.x : _12054.x, _12055.y ? _12045.y : _12054.y, _12055.z ? _12045.z : _12054.z) * (_12063 + ((vec3(1.0) - _12063) * pow(clamp(1.0 - clamp(dot(_12963, _5102), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_5131 * 0.75)));
                }
                else
                {
                    vec3 _13548;
                    if (_4910 == 4)
                    {
                        _13548 = (_12965 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12963, _5102), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13549;
                        if (_4910 == 5)
                        {
                            vec3 _5798 = -_1630.SunLight.direction;
                            bvec3 _5799 = bvec3(_1620.Globals.hasSun != 0u);
                            vec3 _5800 = vec3(_5799.x ? _5798.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5799.y ? _5798.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5799.z ? _5798.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5808 = _1630.SunLight.color * _1630.SunLight.intensity;
                            bvec3 _5809 = bvec3(_1620.Globals.hasSun != 0u);
                            vec3 _5810 = vec3(_5809.x ? _5808.x : vec3(1.0).x, _5809.y ? _5808.y : vec3(1.0).y, _5809.z ? _5808.z : vec3(1.0).z);
                            float _12117 = dot(_12963, _5800);
                            _13549 = ((((_12965 * _5810) * ((_12117 > 0.550000011920928955078125) ? 1.0 : ((_12117 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5810 * ((step(0.959999978542327880859375, clamp(dot(_12963, normalize(_5102 + _5800)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12963, _5102), 0.0, 1.0)) * 0.25)))) * _6207) + i_emissive;
                        }
                        else
                        {
                            vec3 _13550;
                            if (_4910 == 6)
                            {
                                vec3 _12166 = _12965 * 2.2000000476837158203125;
                                bvec3 _12167 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13550 = vec3(_12167.x ? i_emissive.x : _12166.x, _12167.y ? i_emissive.y : _12166.y, _12167.z ? i_emissive.z : _12166.z);
                            }
                            else
                            {
                                _13550 = _5726;
                            }
                            _13549 = _13550;
                        }
                        _13548 = _13549;
                    }
                    _13547 = _13548;
                }
                _13546 = _13547;
            }
            _13545 = _13546;
        }
        float _13562;
        if ((_4903 & 8388608u) != 0u)
        {
            _13562 = i_baseColor.w * _12961;
        }
        else
        {
            _13562 = i_baseColor.w;
        }
        vec3 _13560;
        if (_4915 > 0.0040000001899898052215576171875)
        {
            vec3 _5853 = -_1630.SunLight.direction;
            bvec3 _5854 = bvec3(_1620.Globals.hasSun != 0u);
            vec3 _5855 = vec3(_5854.x ? _5853.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5854.y ? _5853.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5854.z ? _5853.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5863 = _1630.SunLight.color * _1630.SunLight.intensity;
            bvec3 _5864 = bvec3(_1620.Globals.hasSun != 0u);
            float _12188 = clamp(dot(_12963, normalize(_5102 + _5855)), 0.0, 1.0);
            float _12206 = ((_12188 * _12188) * (-0.999997437000274658203125)) + 1.0;
            vec3 _12227 = reflect(-_5102, _12963);
            vec3 _12258 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12227.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12267 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12227.y * (-2.5), 0.0, 1.0)));
            bvec3 _12268 = bvec3(_12227.y >= 0.0);
            _13560 = _13545 + ((((vec3(_5864.x ? _5863.x : vec3(1.0).x, _5864.y ? _5863.y : vec3(1.0).y, _5864.z ? _5863.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _12206) * _12206, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12963, _5102), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12963, _5855), 0.0, 1.0)) + ((((vec3(_12268.x ? _12258.x : _12267.x, _12268.y ? _12258.y : _12267.y, _12268.z ? _12258.z : _12267.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12963, _5102), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _5142, 5.0)))) * 0.550000011920928955078125)) * _4915);
        }
        else
        {
            _13560 = _13545;
        }
        vec3 _13563;
        float _13573;
        if (_4920 > 0.0040000001899898052215576171875)
        {
            float _5899 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _5142, 5.0));
            vec3 _12298 = reflect(-_5102, _12963);
            vec3 _12329 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12298.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12338 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12298.y * (-2.5), 0.0, 1.0)));
            bvec3 _12339 = bvec3(_12298.y >= 0.0);
            vec3 _12347 = mix(vec3(0.07999999821186065673828125), mix(_12965, vec3(1.0), vec3(_5899)), vec3(0.85000002384185791015625));
            _13573 = mix(_13562, clamp((_5899 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4920);
            _13563 = mix(_13560, (((vec3(_12339.x ? _12329.x : _12338.x, _12339.y ? _12329.y : _12338.y, _12339.z ? _12329.z : _12338.z) * (_12347 + ((vec3(1.0) - _12347) * pow(clamp(1.0 - clamp(dot(_12963, _5102), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_5131 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13560 * 0.3499999940395355224609375), vec3(_4920));
        }
        else
        {
            _13573 = _13562;
            _13563 = _13560;
        }
        vec3 _13565;
        if (i_fogParams.z > 0.0)
        {
            _13565 = mix(_13563, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13565 = _13563;
        }
        vec3 _13567;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13566;
            if (_1620.Globals.hasSun != 0u)
            {
                _13566 = mix(i_aerialColor.xyz, _1630.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_5102, -_1630.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13566 = i_aerialColor.xyz;
            }
            _13567 = mix(_13565, _13566, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13567 = _13565;
        }
        if (_4910 == 1)
        {
            vec3 _12376 = clamp(_13567, vec3(0.0), vec3(1.0));
            _13576 = vec4(mix(pow((_12376 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12376 * vec3(0.077399380505084991455078125), step(_12376, vec3(0.040449999272823333740234375))), _13573);
            break;
        }
        uint _6045 = (_1620.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13569;
        do
        {
            if (_6045 == 1u)
            {
                vec3 _12421 = max(_13567, vec3(0.0));
                vec3 _12439 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12421), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12421), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12421)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12466 = _12439 * _12439;
                vec3 _12469 = _12466 * _12466;
                vec3 _12494 = (((((((_12469 * 15.5) * _12466) - ((_12469 * 40.1399993896484375) * _12439)) + (_12469 * 31.95999908447265625)) - ((_12466 * 6.868000030517578125) * _12439)) + (_12466 * 0.4298000037670135498046875)) + (_12439 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12452 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12494), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12494), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12494)), vec3(0.0), vec3(1.0));
                _13569 = mix(vec3(0.0), pow(max(_12452, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12452));
                break;
            }
            if (_6045 == 2u)
            {
                vec3 _13568;
                do
                {
                    vec3 _12507 = max(_13567, vec3(0.0));
                    vec3 _12497 = _12507;
                    float _12515 = min(_12497.x, min(_12497.y, _12497.z));
                    _12497 = _12507 - vec3((_12515 < 0.07999999821186065673828125) ? (_12515 - ((6.25 * _12515) * _12515)) : 0.039999999105930328369140625);
                    float _12530 = _12497.x;
                    float _12532 = _12497.y;
                    float _12534 = _12497.z;
                    float _12536 = max(_12530, max(_12532, _12534));
                    if (_12536 < 0.7599999904632568359375)
                    {
                        _13568 = _12497;
                        break;
                    }
                    float _12546 = 1.0 - (0.057599999010562896728515625 / (_12536 + (-0.519999980926513671875)));
                    vec3 _12550 = _12497;
                    vec3 _12551 = _12550 * (_12546 / _12536);
                    _12497 = _12551;
                    _13568 = mix(_12551, vec3(_12546), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12536 - _12546)) + 1.0))));
                    break;
                } while(false);
                _13569 = _13568;
                break;
            }
            _13569 = clamp((_13567 * ((_13567 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13567 * ((_13567 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13576 = vec4(_13569, _13573);
        break;
    } while(false);
    _entryPointOutput = _13576;
}

