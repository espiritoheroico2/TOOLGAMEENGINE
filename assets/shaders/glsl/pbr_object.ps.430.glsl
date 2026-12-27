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
    vec4 _13637;
    do
    {
        vec2 _4890 = vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0);
        vec2 _4898 = (i_uv * _4890) + i_uvXform.zw;
        vec3 _4901 = dFdx(i_worldPos);
        vec3 _4904 = dFdy(i_worldPos);
        vec2 _4634 = dFdx(_4898);
        vec2 _4635 = dFdy(_4898);
        uint _4915 = uint(max(i_texInfo.z, 0.0));
        int _4922 = int((_4915 >> 1u) & 15u);
        float _4927 = float((_4915 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4932 = float((_4915 >> 12u) & 127u) * 0.0078740157186985015869140625;
        uint _4951 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _13022;
        vec2 _13023;
        vec3 _13026;
        if ((_4915 & 1u) != 0u)
        {
            vec2 _13020;
            if ((_4951 & 128u) != 0u)
            {
                vec2 _6088 = min(i_uvXform.zw, i_uvXform.zw + _4890) * i_texInfo.xy;
                vec2 _6071 = _6088;
                vec2 _6095 = max(i_uvXform.zw, i_uvXform.zw + _4890) * i_texInfo.xy;
                vec2 _6072 = _6095;
                vec2 _6073 = max(abs(_4634), abs(_4635)) * i_texInfo.xy;
                float _6108 = max(max(_6073.x, _6073.y), 9.9999999747524270787835121154785e-07);
                float _6131 = clamp(exp2(ceil(log2(_6108))), 1.0, max(1.0, exp2(floor(log2(max(min(_6072.x - _6071.x, _6072.y - _6071.y), 1.0)))) * 0.5));
                float _6135 = min(1.0, _6131 / _6108);
                vec2 _6167 = (_6088 + _6095) * 0.5;
                _4634 *= _6135;
                _4635 *= _6135;
                _13020 = clamp(_4898 * i_texInfo.xy, min((ceil((_6088 / vec2(_6131)) - vec2(0.001000000047497451305389404296875)) + vec2(0.5)) * _6131, _6167), max((floor((_6095 / vec2(_6131)) + vec2(0.001000000047497451305389404296875)) - vec2(0.5)) * _6131, _6167)) / i_texInfo.xy;
            }
            else
            {
                _13020 = _4898;
            }
            vec4 _4979 = textureGrad(AlbedoMap, _13020, _4634, _4635);
            vec4 _4654 = _4979;
            _13026 = i_baseColor.xyz * _4979.xyz;
            _13023 = _13020;
            _13022 = _4654.w;
        }
        else
        {
            _13026 = i_baseColor.xyz;
            _13023 = _4898;
            _13022 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _13022) < i_normalInfo.y))
        {
            discard;
        }
        float _5006 = float(_4951 & 1u);
        uint _5009 = (_4951 >> 1u) & 63u;
        vec3 _5012 = normalize(i_normal);
        vec3 _13024;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _5023 = textureGrad(NormalMap, _13023, _4634, _4635);
            vec4 _4660 = _5023;
            vec2 _5028 = (_5023.xy * 2.0) - vec2(1.0);
            vec2 _4661 = _5028;
            vec3 _4663 = vec3(_4661.x, -_4661.y, (_4660.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_5028, _5028))) : ((_4660.z * 2.0) - 1.0));
            vec3 _5052 = cross(_4904, _5012);
            vec3 _5055 = cross(_5012, _4901);
            vec3 _5064 = (_5052 * _4634.x) + (_5055 * _4635.x);
            vec3 _5073 = (_5052 * _4634.y) + (_5055 * _4635.y);
            float _5082 = inversesqrt(max(max(dot(_5064, _5064), dot(_5073, _5073)), 9.9999999600419720025001879548654e-13));
            _13024 = normalize(mix(_5012, normalize(((_5064 * (_4663.x * _5082)) + (_5073 * (_4663.y * _5082))) + (_5012 * _4663.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _13024 = _5012;
        }
        vec3 _5114 = normalize(i_toCam);
        vec3 _5121 = dFdx(_13024);
        vec3 _5123 = dFdy(_13024);
        float _5143 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_5121, _5121) + dot(_5123, _5123))), 0.0, 1.0)), 0.04500000178813934326171875);
        uvec2 _6182 = uvec2(textureSize(AoMap, 0));
        vec4 _6220 = texelFetch(AoMap, ivec3(min(ivec2(gl_FragCoord.xy), (ivec2(int(_6182.x), int(_6182.y)) - ivec2(1))), 0).xy, 0);
        float _6221 = _6220.x;
        float _5154 = max(dot(_13024, _5114), 9.9999997473787516355514526367188e-05);
        vec3 _5158 = mix(vec3(0.039999999105930328369140625), _13026, vec3(i_material.x));
        vec2 _6238 = (clamp(vec2(clamp(_5154, 0.0, 1.0), clamp(_5143, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _6240 = ivec2(_6238);
        ivec2 _6224 = _6240;
        ivec2 _6244 = min((_6240 + ivec2(1)), ivec2(31));
        ivec2 _6225 = _6244;
        vec2 _6226 = _6238 - vec2(_6240);
        vec2 _4678 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_6240, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_6225.x, _6224.y, 0).xy, 0).xy), vec2(_6226.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_6224.x, _6225.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_6244, 0).xy, 0).xy), vec2(_6226.x)), vec2(_6226.y));
        vec3 _5170 = (_5158 * _4678.x) + vec3(_4678.y);
        float _5178 = 1.0 - clamp(_4678.x + _4678.y, 0.0, 1.0);
        vec3 _5185 = _5158 + ((vec3(1.0) - _5158) * vec3(0.0476190485060214996337890625));
        vec3 _5200 = _5170 + (((_5170 * _5185) * _5178) / max(vec3(1.0) - (_5185 * _5178), vec3(9.9999997473787516355514526367188e-05)));
        float _6331 = _5143 * _5143;
        float _6334 = clamp(1.0 - _6331, 0.0, 1.0);
        vec4 _5242 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4690 = _5242;
        vec3 _4692 = _13024;
        vec3 _6425 = (((((((_1911.Ibl.sh[0].xyz + (_1911.Ibl.sh[1].xyz * _4692.y)) + (_1911.Ibl.sh[2].xyz * _4692.z)) + (_1911.Ibl.sh[3].xyz * _4692.x)) + (_1911.Ibl.sh[4].xyz * (_4692.x * _4692.y))) + (_1911.Ibl.sh[5].xyz * (_4692.y * _4692.z))) + (_1911.Ibl.sh[6].xyz * (((3.0 * _4692.z) * _4692.z) - 1.0))) + (_1911.Ibl.sh[7].xyz * (_4692.x * _4692.z))) + (_1911.Ibl.sh[8].xyz * ((_4692.x * _4692.x) - (_4692.y * _4692.y)));
        vec3 _4694 = normalize(mix(_13024, (_13024 * (2.0 * dot(_13024, _5114))) - _5114, vec3(_6334 * (sqrt(_6334) + _6331))));
        vec3 _6512 = (((((((_1911.Ibl.sh[0].xyz + (_1911.Ibl.sh[1].xyz * _4694.y)) + (_1911.Ibl.sh[2].xyz * _4694.z)) + (_1911.Ibl.sh[3].xyz * _4694.x)) + (_1911.Ibl.sh[4].xyz * (_4694.x * _4694.y))) + (_1911.Ibl.sh[5].xyz * (_4694.y * _4694.z))) + (_1911.Ibl.sh[6].xyz * (((3.0 * _4694.z) * _4694.z) - 1.0))) + (_1911.Ibl.sh[7].xyz * (_4694.x * _4694.z))) + (_1911.Ibl.sh[8].xyz * ((_4694.x * _4694.x) - (_4694.y * _4694.y)));
        vec3 _13135;
        if (_1631.Globals.hasSun != 0u)
        {
            vec3 _13027;
            do
            {
                float _6804 = clamp(dot(_13024, -_1641.SunLight.direction), 0.0, 1.0);
                if (_6804 <= 0.0)
                {
                    _13027 = vec3(0.0);
                    break;
                }
                vec3 _6813 = normalize(_5114 - _1641.SunLight.direction);
                float _6819 = max(dot(_13024, _5114), 9.9999997473787516355514526367188e-05);
                float _6824 = clamp(dot(_13024, _6813), 0.0, 1.0);
                vec3 _6835 = mix(vec3(0.039999999105930328369140625), _13026, vec3(i_material.x));
                float _6879 = clamp(1.0 - clamp(dot(_5114, _6813), 0.0, 1.0), 0.0, 1.0);
                float _6882 = _6879 * _6879;
                vec3 _6893 = _6835 + ((vec3(1.0) - _6835) * ((_6882 * _6882) * _6879));
                float _6901 = max(_5143, 0.04500000178813934326171875);
                float _6904 = _6901 * _6901;
                float _6907 = _6904 * _6904;
                float _6915 = max(((_6824 * _6824) * (_6907 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6929 = max(_5143, 0.04500000178813934326171875);
                float _6936 = ((_6929 * _6929) * _6929) * _6929;
                _13027 = ((((((vec3(1.0) - _6893) * (1.0 - i_material.x)) * _13026) * vec3(0.3183098733425140380859375)) + (_6893 * ((_6907 / ((3.1415927410125732421875 * _6915) * _6915)) * (0.5 / max((_6804 * sqrt(((_6819 * _6819) * (1.0 - _6936)) + _6936)) + (_6819 * sqrt(((_6804 * _6804) * (1.0 - _6936)) + _6936)), 9.9999997473787516355514526367188e-06))))) * (_1641.SunLight.color * _1641.SunLight.intensity)) * _6804;
                break;
            } while(false);
            vec3 _13106;
            if ((_5006 > 0.5) && any(greaterThan(_13027, vec3(0.0))))
            {
                float _13081;
                do
                {
                    if (i_sunFromRt > 1.5)
                    {
                        _13081 = 1.0;
                        break;
                    }
                    if (i_sunFromRt > 0.5)
                    {
                        _13081 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _13080;
                    do
                    {
                        uint _13028;
                        _13028 = 0u;
                        uint _7031;
                        for (; (_13028 < _784.Csm.cascadeCount) && (i_viewDepth > _784.Csm.cascades[_13028].splitFar); _13028 = _7031)
                        {
                            _7031 = _13028 + uint(1);
                        }
                        if (_13028 >= _784.Csm.cascadeCount)
                        {
                            _13080 = 1.0;
                            break;
                        }
                        float _13048;
                        do
                        {
                            vec4 _7165 = vec4(i_worldPos + (_13024 * (_784.Csm.normalBias * _784.Csm.cascades[_13028].texelWorldSize)), 1.0) * _784.Csm.cascades[_13028].viewProj;
                            vec3 _7106 = _7165.xyz;
                            if (any(greaterThan(abs(_7165.xy), vec2(1.0))) || (_7106.z > 1.0))
                            {
                                _13048 = 1.0;
                                break;
                            }
                            float _7185 = _7106.z - (_784.Csm.depthBias / _784.Csm.cascades[_13028].depthRange);
                            vec2 _7198 = vec2((_7106.x * 0.5) + 0.5, 0.5 - (_7106.y * 0.5)) * _784.Csm.shadowMapSize;
                            int _7201 = int(_784.Csm.shadowMapSize) - 1;
                            vec2 _7204 = _7198 - vec2(0.5);
                            float _13039;
                            if (_784.Csm.pcfTaps >= 9u)
                            {
                                vec2 _7212 = floor(_7198);
                                vec2 _7114 = _7204 - _7212;
                                float _7115[3] = float[]((0.5 * (0.5 - _7114.x)) * (0.5 - _7114.x), 0.75 - (_7114.x * _7114.x), (0.5 * (0.5 + _7114.x)) * (0.5 + _7114.x));
                                float _7116[3] = float[]((0.5 * (0.5 - _7114.y)) * (0.5 - _7114.y), 0.75 - (_7114.y * _7114.y), (0.5 * (0.5 + _7114.y)) * (0.5 + _7114.y));
                                ivec2 _7282 = clamp(ivec2(_7212) + ivec2(-1), ivec2(0), ivec2(_7201));
                                float _13044;
                                do
                                {
                                    if (_13028 == 0u)
                                    {
                                        _13044 = texelFetch(CsmMap0, ivec3(_7282, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 1u)
                                    {
                                        _13044 = texelFetch(CsmMap1, ivec3(_7282, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 2u)
                                    {
                                        _13044 = texelFetch(CsmMap2, ivec3(_7282, 0).xy, 0).x;
                                        break;
                                    }
                                    _13044 = texelFetch(CsmMap3, ivec3(_7282, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19273 = clamp(ivec2(_7212) + ivec2(0, -1), ivec2(0), ivec2(_7201));
                                float _19334;
                                do
                                {
                                    if (_13028 == 0u)
                                    {
                                        _19334 = texelFetch(CsmMap0, ivec3(_19273, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 1u)
                                    {
                                        _19334 = texelFetch(CsmMap1, ivec3(_19273, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 2u)
                                    {
                                        _19334 = texelFetch(CsmMap2, ivec3(_19273, 0).xy, 0).x;
                                        break;
                                    }
                                    _19334 = texelFetch(CsmMap3, ivec3(_19273, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19353 = clamp(ivec2(_7212) + ivec2(1, -1), ivec2(0), ivec2(_7201));
                                float _19414;
                                do
                                {
                                    if (_13028 == 0u)
                                    {
                                        _19414 = texelFetch(CsmMap0, ivec3(_19353, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 1u)
                                    {
                                        _19414 = texelFetch(CsmMap1, ivec3(_19353, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 2u)
                                    {
                                        _19414 = texelFetch(CsmMap2, ivec3(_19353, 0).xy, 0).x;
                                        break;
                                    }
                                    _19414 = texelFetch(CsmMap3, ivec3(_19353, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19437 = clamp(ivec2(_7212) + ivec2(-1, 0), ivec2(0), ivec2(_7201));
                                float _19498;
                                do
                                {
                                    if (_13028 == 0u)
                                    {
                                        _19498 = texelFetch(CsmMap0, ivec3(_19437, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 1u)
                                    {
                                        _19498 = texelFetch(CsmMap1, ivec3(_19437, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 2u)
                                    {
                                        _19498 = texelFetch(CsmMap2, ivec3(_19437, 0).xy, 0).x;
                                        break;
                                    }
                                    _19498 = texelFetch(CsmMap3, ivec3(_19437, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19515 = clamp(ivec2(_7212), ivec2(0), ivec2(_7201));
                                float _19576;
                                do
                                {
                                    if (_13028 == 0u)
                                    {
                                        _19576 = texelFetch(CsmMap0, ivec3(_19515, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 1u)
                                    {
                                        _19576 = texelFetch(CsmMap1, ivec3(_19515, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 2u)
                                    {
                                        _19576 = texelFetch(CsmMap2, ivec3(_19515, 0).xy, 0).x;
                                        break;
                                    }
                                    _19576 = texelFetch(CsmMap3, ivec3(_19515, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19593 = clamp(ivec2(_7212) + ivec2(1, 0), ivec2(0), ivec2(_7201));
                                float _19654;
                                do
                                {
                                    if (_13028 == 0u)
                                    {
                                        _19654 = texelFetch(CsmMap0, ivec3(_19593, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 1u)
                                    {
                                        _19654 = texelFetch(CsmMap1, ivec3(_19593, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 2u)
                                    {
                                        _19654 = texelFetch(CsmMap2, ivec3(_19593, 0).xy, 0).x;
                                        break;
                                    }
                                    _19654 = texelFetch(CsmMap3, ivec3(_19593, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19680 = clamp(ivec2(_7212) + ivec2(-1, 1), ivec2(0), ivec2(_7201));
                                float _19741;
                                do
                                {
                                    if (_13028 == 0u)
                                    {
                                        _19741 = texelFetch(CsmMap0, ivec3(_19680, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 1u)
                                    {
                                        _19741 = texelFetch(CsmMap1, ivec3(_19680, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 2u)
                                    {
                                        _19741 = texelFetch(CsmMap2, ivec3(_19680, 0).xy, 0).x;
                                        break;
                                    }
                                    _19741 = texelFetch(CsmMap3, ivec3(_19680, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19758 = clamp(ivec2(_7212) + ivec2(0, 1), ivec2(0), ivec2(_7201));
                                float _19819;
                                do
                                {
                                    if (_13028 == 0u)
                                    {
                                        _19819 = texelFetch(CsmMap0, ivec3(_19758, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 1u)
                                    {
                                        _19819 = texelFetch(CsmMap1, ivec3(_19758, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 2u)
                                    {
                                        _19819 = texelFetch(CsmMap2, ivec3(_19758, 0).xy, 0).x;
                                        break;
                                    }
                                    _19819 = texelFetch(CsmMap3, ivec3(_19758, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19836 = clamp(ivec2(_7212) + ivec2(1), ivec2(0), ivec2(_7201));
                                float _19897;
                                do
                                {
                                    if (_13028 == 0u)
                                    {
                                        _19897 = texelFetch(CsmMap0, ivec3(_19836, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 1u)
                                    {
                                        _19897 = texelFetch(CsmMap1, ivec3(_19836, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_13028 == 2u)
                                    {
                                        _19897 = texelFetch(CsmMap2, ivec3(_19836, 0).xy, 0).x;
                                        break;
                                    }
                                    _19897 = texelFetch(CsmMap3, ivec3(_19836, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19901 = (((((((((_7115[0] * _7116[0]) * float(_7185 <= _13044)) + ((_7115[1] * _7116[0]) * float(_7185 <= _19334))) + ((_7115[2] * _7116[0]) * float(_7185 <= _19414))) + ((_7115[0] * _7116[1]) * float(_7185 <= _19498))) + ((_7115[1] * _7116[1]) * float(_7185 <= _19576))) + ((_7115[2] * _7116[1]) * float(_7185 <= _19654))) + ((_7115[0] * _7116[2]) * float(_7185 <= _19741))) + ((_7115[1] * _7116[2]) * float(_7185 <= _19819))) + ((_7115[2] * _7116[2]) * float(_7185 <= _19897));
                                _13039 = _19901;
                            }
                            else
                            {
                                float _13041;
                                if (_784.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7313 = floor(_7204);
                                    vec2 _7123 = _7204 - _7313;
                                    ivec2 _7335 = clamp(ivec2(_7313), ivec2(0), ivec2(_7201));
                                    float _13033;
                                    do
                                    {
                                        if (_13028 == 0u)
                                        {
                                            _13033 = texelFetch(CsmMap0, ivec3(_7335, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 1u)
                                        {
                                            _13033 = texelFetch(CsmMap1, ivec3(_7335, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 2u)
                                        {
                                            _13033 = texelFetch(CsmMap2, ivec3(_7335, 0).xy, 0).x;
                                            break;
                                        }
                                        _13033 = texelFetch(CsmMap3, ivec3(_7335, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19917 = clamp(ivec2(_7313) + ivec2(1, 0), ivec2(0), ivec2(_7201));
                                    float _19988;
                                    do
                                    {
                                        if (_13028 == 0u)
                                        {
                                            _19988 = texelFetch(CsmMap0, ivec3(_19917, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 1u)
                                        {
                                            _19988 = texelFetch(CsmMap1, ivec3(_19917, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 2u)
                                        {
                                            _19988 = texelFetch(CsmMap2, ivec3(_19917, 0).xy, 0).x;
                                            break;
                                        }
                                        _19988 = texelFetch(CsmMap3, ivec3(_19917, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _20009 = clamp(ivec2(_7313) + ivec2(0, 1), ivec2(0), ivec2(_7201));
                                    float _20080;
                                    do
                                    {
                                        if (_13028 == 0u)
                                        {
                                            _20080 = texelFetch(CsmMap0, ivec3(_20009, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 1u)
                                        {
                                            _20080 = texelFetch(CsmMap1, ivec3(_20009, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 2u)
                                        {
                                            _20080 = texelFetch(CsmMap2, ivec3(_20009, 0).xy, 0).x;
                                            break;
                                        }
                                        _20080 = texelFetch(CsmMap3, ivec3(_20009, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _20095 = clamp(ivec2(_7313) + ivec2(1), ivec2(0), ivec2(_7201));
                                    float _20166;
                                    do
                                    {
                                        if (_13028 == 0u)
                                        {
                                            _20166 = texelFetch(CsmMap0, ivec3(_20095, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 1u)
                                        {
                                            _20166 = texelFetch(CsmMap1, ivec3(_20095, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 2u)
                                        {
                                            _20166 = texelFetch(CsmMap2, ivec3(_20095, 0).xy, 0).x;
                                            break;
                                        }
                                        _20166 = texelFetch(CsmMap3, ivec3(_20095, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _13041 = (((((1.0 - _7123.x) * (1.0 - _7123.y)) * float(_7185 <= _13033)) + ((_7123.x * (1.0 - _7123.y)) * float(_7185 <= _19988))) + (((1.0 - _7123.x) * _7123.y) * float(_7185 <= _20080))) + ((_7123.x * _7123.y) * float(_7185 <= _20166));
                                }
                                else
                                {
                                    ivec2 _7377 = clamp(ivec2(floor(_7198)), ivec2(0), ivec2(_7201));
                                    float _13029;
                                    do
                                    {
                                        if (_13028 == 0u)
                                        {
                                            _13029 = texelFetch(CsmMap0, ivec3(_7377, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 1u)
                                        {
                                            _13029 = texelFetch(CsmMap1, ivec3(_7377, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_13028 == 2u)
                                        {
                                            _13029 = texelFetch(CsmMap2, ivec3(_7377, 0).xy, 0).x;
                                            break;
                                        }
                                        _13029 = texelFetch(CsmMap3, ivec3(_7377, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _13041 = float(_7185 <= _13029);
                                }
                                _13039 = _13041;
                            }
                            _13048 = _13039;
                            break;
                        } while(false);
                        float _7064 = _784.Csm.blendFraction * (_784.Csm.cascades[_13028].splitFar - _784.Csm.cascades[_13028].splitNear);
                        float _13079;
                        if ((((_13028 + 1u) < _784.Csm.cascadeCount) && (_7064 > 0.0)) && (i_viewDepth > (_784.Csm.cascades[_13028].splitFar - _7064)))
                        {
                            uint _7092 = _13028 + 1u;
                            float _13078;
                            do
                            {
                                vec4 _7665 = vec4(i_worldPos + (_13024 * (_784.Csm.normalBias * _784.Csm.cascades[_7092].texelWorldSize)), 1.0) * _784.Csm.cascades[_7092].viewProj;
                                vec3 _7606 = _7665.xyz;
                                if (any(greaterThan(abs(_7665.xy), vec2(1.0))) || (_7606.z > 1.0))
                                {
                                    _13078 = 1.0;
                                    break;
                                }
                                float _7685 = _7606.z - (_784.Csm.depthBias / _784.Csm.cascades[_7092].depthRange);
                                vec2 _7698 = vec2((_7606.x * 0.5) + 0.5, 0.5 - (_7606.y * 0.5)) * _784.Csm.shadowMapSize;
                                int _7701 = int(_784.Csm.shadowMapSize) - 1;
                                vec2 _7704 = _7698 - vec2(0.5);
                                float _13069;
                                if (_784.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7712 = floor(_7698);
                                    vec2 _7614 = _7704 - _7712;
                                    float _7615[3] = float[]((0.5 * (0.5 - _7614.x)) * (0.5 - _7614.x), 0.75 - (_7614.x * _7614.x), (0.5 * (0.5 + _7614.x)) * (0.5 + _7614.x));
                                    float _7616[3] = float[]((0.5 * (0.5 - _7614.y)) * (0.5 - _7614.y), 0.75 - (_7614.y * _7614.y), (0.5 * (0.5 + _7614.y)) * (0.5 + _7614.y));
                                    ivec2 _7782 = clamp(ivec2(_7712) + ivec2(-1), ivec2(0), ivec2(_7701));
                                    float _13074;
                                    do
                                    {
                                        if (_7092 == 0u)
                                        {
                                            _13074 = texelFetch(CsmMap0, ivec3(_7782, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 1u)
                                        {
                                            _13074 = texelFetch(CsmMap1, ivec3(_7782, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 2u)
                                        {
                                            _13074 = texelFetch(CsmMap2, ivec3(_7782, 0).xy, 0).x;
                                            break;
                                        }
                                        _13074 = texelFetch(CsmMap3, ivec3(_7782, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18358 = clamp(ivec2(_7712) + ivec2(0, -1), ivec2(0), ivec2(_7701));
                                    float _18419;
                                    do
                                    {
                                        if (_7092 == 0u)
                                        {
                                            _18419 = texelFetch(CsmMap0, ivec3(_18358, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 1u)
                                        {
                                            _18419 = texelFetch(CsmMap1, ivec3(_18358, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 2u)
                                        {
                                            _18419 = texelFetch(CsmMap2, ivec3(_18358, 0).xy, 0).x;
                                            break;
                                        }
                                        _18419 = texelFetch(CsmMap3, ivec3(_18358, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18438 = clamp(ivec2(_7712) + ivec2(1, -1), ivec2(0), ivec2(_7701));
                                    float _18499;
                                    do
                                    {
                                        if (_7092 == 0u)
                                        {
                                            _18499 = texelFetch(CsmMap0, ivec3(_18438, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 1u)
                                        {
                                            _18499 = texelFetch(CsmMap1, ivec3(_18438, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 2u)
                                        {
                                            _18499 = texelFetch(CsmMap2, ivec3(_18438, 0).xy, 0).x;
                                            break;
                                        }
                                        _18499 = texelFetch(CsmMap3, ivec3(_18438, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18522 = clamp(ivec2(_7712) + ivec2(-1, 0), ivec2(0), ivec2(_7701));
                                    float _18583;
                                    do
                                    {
                                        if (_7092 == 0u)
                                        {
                                            _18583 = texelFetch(CsmMap0, ivec3(_18522, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 1u)
                                        {
                                            _18583 = texelFetch(CsmMap1, ivec3(_18522, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 2u)
                                        {
                                            _18583 = texelFetch(CsmMap2, ivec3(_18522, 0).xy, 0).x;
                                            break;
                                        }
                                        _18583 = texelFetch(CsmMap3, ivec3(_18522, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18600 = clamp(ivec2(_7712), ivec2(0), ivec2(_7701));
                                    float _18661;
                                    do
                                    {
                                        if (_7092 == 0u)
                                        {
                                            _18661 = texelFetch(CsmMap0, ivec3(_18600, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 1u)
                                        {
                                            _18661 = texelFetch(CsmMap1, ivec3(_18600, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 2u)
                                        {
                                            _18661 = texelFetch(CsmMap2, ivec3(_18600, 0).xy, 0).x;
                                            break;
                                        }
                                        _18661 = texelFetch(CsmMap3, ivec3(_18600, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18678 = clamp(ivec2(_7712) + ivec2(1, 0), ivec2(0), ivec2(_7701));
                                    float _18739;
                                    do
                                    {
                                        if (_7092 == 0u)
                                        {
                                            _18739 = texelFetch(CsmMap0, ivec3(_18678, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 1u)
                                        {
                                            _18739 = texelFetch(CsmMap1, ivec3(_18678, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 2u)
                                        {
                                            _18739 = texelFetch(CsmMap2, ivec3(_18678, 0).xy, 0).x;
                                            break;
                                        }
                                        _18739 = texelFetch(CsmMap3, ivec3(_18678, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18765 = clamp(ivec2(_7712) + ivec2(-1, 1), ivec2(0), ivec2(_7701));
                                    float _18826;
                                    do
                                    {
                                        if (_7092 == 0u)
                                        {
                                            _18826 = texelFetch(CsmMap0, ivec3(_18765, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 1u)
                                        {
                                            _18826 = texelFetch(CsmMap1, ivec3(_18765, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 2u)
                                        {
                                            _18826 = texelFetch(CsmMap2, ivec3(_18765, 0).xy, 0).x;
                                            break;
                                        }
                                        _18826 = texelFetch(CsmMap3, ivec3(_18765, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18843 = clamp(ivec2(_7712) + ivec2(0, 1), ivec2(0), ivec2(_7701));
                                    float _18904;
                                    do
                                    {
                                        if (_7092 == 0u)
                                        {
                                            _18904 = texelFetch(CsmMap0, ivec3(_18843, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 1u)
                                        {
                                            _18904 = texelFetch(CsmMap1, ivec3(_18843, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 2u)
                                        {
                                            _18904 = texelFetch(CsmMap2, ivec3(_18843, 0).xy, 0).x;
                                            break;
                                        }
                                        _18904 = texelFetch(CsmMap3, ivec3(_18843, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18921 = clamp(ivec2(_7712) + ivec2(1), ivec2(0), ivec2(_7701));
                                    float _18982;
                                    do
                                    {
                                        if (_7092 == 0u)
                                        {
                                            _18982 = texelFetch(CsmMap0, ivec3(_18921, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 1u)
                                        {
                                            _18982 = texelFetch(CsmMap1, ivec3(_18921, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_7092 == 2u)
                                        {
                                            _18982 = texelFetch(CsmMap2, ivec3(_18921, 0).xy, 0).x;
                                            break;
                                        }
                                        _18982 = texelFetch(CsmMap3, ivec3(_18921, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18986 = (((((((((_7615[0] * _7616[0]) * float(_7685 <= _13074)) + ((_7615[1] * _7616[0]) * float(_7685 <= _18419))) + ((_7615[2] * _7616[0]) * float(_7685 <= _18499))) + ((_7615[0] * _7616[1]) * float(_7685 <= _18583))) + ((_7615[1] * _7616[1]) * float(_7685 <= _18661))) + ((_7615[2] * _7616[1]) * float(_7685 <= _18739))) + ((_7615[0] * _7616[2]) * float(_7685 <= _18826))) + ((_7615[1] * _7616[2]) * float(_7685 <= _18904))) + ((_7615[2] * _7616[2]) * float(_7685 <= _18982));
                                    _13069 = _18986;
                                }
                                else
                                {
                                    float _13071;
                                    if (_784.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7813 = floor(_7704);
                                        vec2 _7623 = _7704 - _7813;
                                        ivec2 _7835 = clamp(ivec2(_7813), ivec2(0), ivec2(_7701));
                                        float _13063;
                                        do
                                        {
                                            if (_7092 == 0u)
                                            {
                                                _13063 = texelFetch(CsmMap0, ivec3(_7835, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 1u)
                                            {
                                                _13063 = texelFetch(CsmMap1, ivec3(_7835, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 2u)
                                            {
                                                _13063 = texelFetch(CsmMap2, ivec3(_7835, 0).xy, 0).x;
                                                break;
                                            }
                                            _13063 = texelFetch(CsmMap3, ivec3(_7835, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19002 = clamp(ivec2(_7813) + ivec2(1, 0), ivec2(0), ivec2(_7701));
                                        float _19073;
                                        do
                                        {
                                            if (_7092 == 0u)
                                            {
                                                _19073 = texelFetch(CsmMap0, ivec3(_19002, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 1u)
                                            {
                                                _19073 = texelFetch(CsmMap1, ivec3(_19002, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 2u)
                                            {
                                                _19073 = texelFetch(CsmMap2, ivec3(_19002, 0).xy, 0).x;
                                                break;
                                            }
                                            _19073 = texelFetch(CsmMap3, ivec3(_19002, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19094 = clamp(ivec2(_7813) + ivec2(0, 1), ivec2(0), ivec2(_7701));
                                        float _19165;
                                        do
                                        {
                                            if (_7092 == 0u)
                                            {
                                                _19165 = texelFetch(CsmMap0, ivec3(_19094, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 1u)
                                            {
                                                _19165 = texelFetch(CsmMap1, ivec3(_19094, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 2u)
                                            {
                                                _19165 = texelFetch(CsmMap2, ivec3(_19094, 0).xy, 0).x;
                                                break;
                                            }
                                            _19165 = texelFetch(CsmMap3, ivec3(_19094, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _19180 = clamp(ivec2(_7813) + ivec2(1), ivec2(0), ivec2(_7701));
                                        float _19251;
                                        do
                                        {
                                            if (_7092 == 0u)
                                            {
                                                _19251 = texelFetch(CsmMap0, ivec3(_19180, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 1u)
                                            {
                                                _19251 = texelFetch(CsmMap1, ivec3(_19180, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 2u)
                                            {
                                                _19251 = texelFetch(CsmMap2, ivec3(_19180, 0).xy, 0).x;
                                                break;
                                            }
                                            _19251 = texelFetch(CsmMap3, ivec3(_19180, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _13071 = (((((1.0 - _7623.x) * (1.0 - _7623.y)) * float(_7685 <= _13063)) + ((_7623.x * (1.0 - _7623.y)) * float(_7685 <= _19073))) + (((1.0 - _7623.x) * _7623.y) * float(_7685 <= _19165))) + ((_7623.x * _7623.y) * float(_7685 <= _19251));
                                    }
                                    else
                                    {
                                        ivec2 _7877 = clamp(ivec2(floor(_7698)), ivec2(0), ivec2(_7701));
                                        float _13059;
                                        do
                                        {
                                            if (_7092 == 0u)
                                            {
                                                _13059 = texelFetch(CsmMap0, ivec3(_7877, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 1u)
                                            {
                                                _13059 = texelFetch(CsmMap1, ivec3(_7877, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_7092 == 2u)
                                            {
                                                _13059 = texelFetch(CsmMap2, ivec3(_7877, 0).xy, 0).x;
                                                break;
                                            }
                                            _13059 = texelFetch(CsmMap3, ivec3(_7877, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _13071 = float(_7685 <= _13059);
                                    }
                                    _13069 = _13071;
                                }
                                _13078 = _13069;
                                break;
                            } while(false);
                            _13079 = mix(_13048, _13078, clamp((i_viewDepth - (_784.Csm.cascades[_13028].splitFar - _7064)) / _7064, 0.0, 1.0));
                        }
                        else
                        {
                            _13079 = _13048;
                        }
                        _13080 = _13079;
                        break;
                    } while(false);
                    _13081 = _13080;
                    break;
                } while(false);
                _13106 = _13027 * _13081;
            }
            else
            {
                _13106 = _13027;
            }
            _13135 = _13106;
        }
        else
        {
            _13135 = vec3(0.0);
        }
        uvec3 _8106 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1694.ClusterGridData.tileSizePx)), uvec2(_1694.ClusterGridData.gridX - 1u, _1694.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1694.ClusterGridData.zNear)) * _1694.ClusterGridData.sliceScale) + _1694.ClusterGridData.sliceBias), 0.0, float(_1694.ClusterGridData.gridZ - 1u))));
        uint _8172 = (_8106.x + (_8106.y * _1694.ClusterGridData.gridX)) + ((_8106.z * _1694.ClusterGridData.gridX) * _1694.ClusterGridData.gridY);
        vec3 _13134;
        _13134 = _13135;
        mat4 _12700[6];
        mat4 _12720[6];
        vec3 _13729;
        for (uint _13133 = 0u; _13133 < LightGrid_1._data[_8172].count; _13134 = _13729, _13133++)
        {
            uint _6653 = LightGrid_1._data[_8172].offset + _13133;
            if (LightIndexList_1._data[_6653] < _1694.ClusterGridData.numPointLights)
            {
                vec3 _8187 = PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].position - i_worldPos;
                float _8189 = length(_8187);
                vec3 _8194 = _8187 / vec3(max(_8189, 9.9999997473787516355514526367188e-05));
                float _8216 = _8189 / PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].radius;
                float _8219 = _8216 * _8216;
                float _8224 = clamp(1.0 - (_8219 * _8219), 0.0, 1.0);
                vec3 _13671;
                do
                {
                    float _8259 = clamp(dot(_13024, _8194), 0.0, 1.0);
                    if (_8259 <= 0.0)
                    {
                        _13671 = vec3(0.0);
                        break;
                    }
                    vec3 _8268 = normalize(_5114 + _8194);
                    float _8274 = max(dot(_13024, _5114), 9.9999997473787516355514526367188e-05);
                    float _8279 = clamp(dot(_13024, _8268), 0.0, 1.0);
                    vec3 _8290 = mix(vec3(0.039999999105930328369140625), _13026, vec3(i_material.x));
                    float _8334 = clamp(1.0 - clamp(dot(_5114, _8268), 0.0, 1.0), 0.0, 1.0);
                    float _8337 = _8334 * _8334;
                    vec3 _8348 = _8290 + ((vec3(1.0) - _8290) * ((_8337 * _8337) * _8334));
                    float _8356 = max(_5143, 0.04500000178813934326171875);
                    float _8359 = _8356 * _8356;
                    float _8362 = _8359 * _8359;
                    float _8370 = max(((_8279 * _8279) * (_8362 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8384 = max(_5143, 0.04500000178813934326171875);
                    float _8391 = ((_8384 * _8384) * _8384) * _8384;
                    _13671 = ((((((vec3(1.0) - _8348) * (1.0 - i_material.x)) * _13026) * vec3(0.3183098733425140380859375)) + (_8348 * ((_8362 / ((3.1415927410125732421875 * _8370) * _8370)) * (0.5 / max((_8259 * sqrt(((_8274 * _8274) * (1.0 - _8391)) + _8391)) + (_8274 * sqrt(((_8259 * _8259) * (1.0 - _8391)) + _8391)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].intensity) * ((_8224 * _8224) / max(_8189 * _8189, 9.9999997473787516355514526367188e-05)))) * _8259;
                    break;
                } while(false);
                vec3 _13693;
                if (any(greaterThan(_13671, vec3(0.0))))
                {
                    float _13684;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].flags & 8u) == 0u)
                        {
                            _13684 = 1.0;
                            break;
                        }
                        float _13683;
                        do
                        {
                            if (((_5006 < 0.5) || (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex >= _1295.pointShadowCount)) || (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex >= 4u))
                            {
                                _13683 = 1.0;
                                break;
                            }
                            vec4 _12718 = _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].posType;
                            vec4 _12719 = _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].params;
                            _12720[0] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].vp[0u]);
                            _12720[1] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].vp[1u]);
                            _12720[2] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].vp[2u]);
                            _12720[3] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].vp[3u]);
                            _12720[4] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].vp[4u]);
                            _12720[5] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].vp[5u]);
                            float _8511 = length(i_worldPos - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].posType.xyz);
                            float _8521 = dot(_13024, i_worldPos - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].posType.xyz) / max(_8511, 9.9999997473787516355514526367188e-05);
                            vec3 _8541 = i_worldPos + (_13024 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8511) / max(_12719.z, 1.0)) * sqrt(clamp(1.0 - (_8521 * _8521), 0.0, 1.0)))));
                            vec3 _8546 = _8541 - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex].posType.xyz;
                            vec3 _8447 = _8546;
                            uint _13672;
                            if (_12718.w < 0.5)
                            {
                                vec3 _8449 = abs(_8546);
                                uint _13673;
                                if ((_8449.x >= _8449.y) && (_8449.x >= _8449.z))
                                {
                                    _13673 = (_8447.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13674;
                                    if (_8449.y >= _8449.z)
                                    {
                                        _13674 = (_8447.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13674 = (_8447.z > 0.0) ? 4u : 5u;
                                    }
                                    _13673 = _13674;
                                }
                                _13672 = _13673;
                            }
                            else
                            {
                                _13672 = 0u;
                            }
                            if (_13672 >= uint(_12719.y))
                            {
                                _13683 = 1.0;
                                break;
                            }
                            vec4 _8450 = vec4(_8541, 1.0) * _12720[_13672];
                            if (_8450.w <= _12719.x)
                            {
                                _13683 = 1.0;
                                break;
                            }
                            float _8615 = _8450.x / _8450.w;
                            float _8620 = _8450.y / _8450.w;
                            if ((_12718.w >= 0.5) && ((abs(_8615) > 1.0) || (abs(_8620) > 1.0)))
                            {
                                _13683 = 1.0;
                                break;
                            }
                            int _8640 = int(_12719.z);
                            int _8652 = clamp(int(roundEven((((clamp(_8615, -1.0, 1.0) * 0.5) + 0.5) * float(_8640)) - 0.5)), 0, _8640 - 1);
                            int _8664 = clamp(int(roundEven(((0.5 - (clamp(_8620, -1.0, 1.0) * 0.5)) * float(_8640)) - 0.5)), 0, _8640 - 1);
                            int _8668 = int(_13672) * _8640;
                            int _8672 = (_8668 + _8640) - 1;
                            float _8677 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8450.w);
                            int _8699 = clamp(_8652 + (-1), 0, _8640 - 1);
                            int _8711 = clamp(clamp(_8664 + (-1), 0, _8640 - 1) + _8668, _8668, _8672);
                            float _13679;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 0u)
                                {
                                    _13679 = texelFetch(PointShadowMap0, ivec3(_8699, _8711, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 1u)
                                {
                                    _13679 = texelFetch(PointShadowMap1, ivec3(_8699, _8711, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 2u)
                                {
                                    _13679 = texelFetch(PointShadowMap2, ivec3(_8699, _8711, 0).xy, 0).x;
                                    break;
                                }
                                _13679 = texelFetch(PointShadowMap3, ivec3(_8699, _8711, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17698 = clamp(_8652, 0, _8640 - 1);
                            int _17703 = clamp(clamp(_8664 + (-1), 0, _8640 - 1) + _8668, _8668, _8672);
                            float _17760;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 0u)
                                {
                                    _17760 = texelFetch(PointShadowMap0, ivec3(_17698, _17703, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 1u)
                                {
                                    _17760 = texelFetch(PointShadowMap1, ivec3(_17698, _17703, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 2u)
                                {
                                    _17760 = texelFetch(PointShadowMap2, ivec3(_17698, _17703, 0).xy, 0).x;
                                    break;
                                }
                                _17760 = texelFetch(PointShadowMap3, ivec3(_17698, _17703, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17779 = clamp(_8652 + 1, 0, _8640 - 1);
                            int _17784 = clamp(clamp(_8664 + (-1), 0, _8640 - 1) + _8668, _8668, _8672);
                            float _17841;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 0u)
                                {
                                    _17841 = texelFetch(PointShadowMap0, ivec3(_17779, _17784, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 1u)
                                {
                                    _17841 = texelFetch(PointShadowMap1, ivec3(_17779, _17784, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 2u)
                                {
                                    _17841 = texelFetch(PointShadowMap2, ivec3(_17779, _17784, 0).xy, 0).x;
                                    break;
                                }
                                _17841 = texelFetch(PointShadowMap3, ivec3(_17779, _17784, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17866 = clamp(_8652 + (-1), 0, _8640 - 1);
                            int _17871 = clamp(clamp(_8664, 0, _8640 - 1) + _8668, _8668, _8672);
                            float _17928;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 0u)
                                {
                                    _17928 = texelFetch(PointShadowMap0, ivec3(_17866, _17871, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 1u)
                                {
                                    _17928 = texelFetch(PointShadowMap1, ivec3(_17866, _17871, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 2u)
                                {
                                    _17928 = texelFetch(PointShadowMap2, ivec3(_17866, _17871, 0).xy, 0).x;
                                    break;
                                }
                                _17928 = texelFetch(PointShadowMap3, ivec3(_17866, _17871, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17945 = clamp(_8652, 0, _8640 - 1);
                            int _17950 = clamp(clamp(_8664, 0, _8640 - 1) + _8668, _8668, _8672);
                            float _18007;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 0u)
                                {
                                    _18007 = texelFetch(PointShadowMap0, ivec3(_17945, _17950, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 1u)
                                {
                                    _18007 = texelFetch(PointShadowMap1, ivec3(_17945, _17950, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 2u)
                                {
                                    _18007 = texelFetch(PointShadowMap2, ivec3(_17945, _17950, 0).xy, 0).x;
                                    break;
                                }
                                _18007 = texelFetch(PointShadowMap3, ivec3(_17945, _17950, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18024 = clamp(_8652 + 1, 0, _8640 - 1);
                            int _18029 = clamp(clamp(_8664, 0, _8640 - 1) + _8668, _8668, _8672);
                            float _18086;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 0u)
                                {
                                    _18086 = texelFetch(PointShadowMap0, ivec3(_18024, _18029, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 1u)
                                {
                                    _18086 = texelFetch(PointShadowMap1, ivec3(_18024, _18029, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 2u)
                                {
                                    _18086 = texelFetch(PointShadowMap2, ivec3(_18024, _18029, 0).xy, 0).x;
                                    break;
                                }
                                _18086 = texelFetch(PointShadowMap3, ivec3(_18024, _18029, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18114 = clamp(_8652 + (-1), 0, _8640 - 1);
                            int _18119 = clamp(clamp(_8664 + 1, 0, _8640 - 1) + _8668, _8668, _8672);
                            float _18176;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 0u)
                                {
                                    _18176 = texelFetch(PointShadowMap0, ivec3(_18114, _18119, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 1u)
                                {
                                    _18176 = texelFetch(PointShadowMap1, ivec3(_18114, _18119, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 2u)
                                {
                                    _18176 = texelFetch(PointShadowMap2, ivec3(_18114, _18119, 0).xy, 0).x;
                                    break;
                                }
                                _18176 = texelFetch(PointShadowMap3, ivec3(_18114, _18119, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18193 = clamp(_8652, 0, _8640 - 1);
                            int _18198 = clamp(clamp(_8664 + 1, 0, _8640 - 1) + _8668, _8668, _8672);
                            float _18255;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 0u)
                                {
                                    _18255 = texelFetch(PointShadowMap0, ivec3(_18193, _18198, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 1u)
                                {
                                    _18255 = texelFetch(PointShadowMap1, ivec3(_18193, _18198, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 2u)
                                {
                                    _18255 = texelFetch(PointShadowMap2, ivec3(_18193, _18198, 0).xy, 0).x;
                                    break;
                                }
                                _18255 = texelFetch(PointShadowMap3, ivec3(_18193, _18198, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _18272 = clamp(_8652 + 1, 0, _8640 - 1);
                            int _18277 = clamp(clamp(_8664 + 1, 0, _8640 - 1) + _8668, _8668, _8672);
                            float _18334;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 0u)
                                {
                                    _18334 = texelFetch(PointShadowMap0, ivec3(_18272, _18277, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 1u)
                                {
                                    _18334 = texelFetch(PointShadowMap1, ivec3(_18272, _18277, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6653]].shadowIndex == 2u)
                                {
                                    _18334 = texelFetch(PointShadowMap2, ivec3(_18272, _18277, 0).xy, 0).x;
                                    break;
                                }
                                _18334 = texelFetch(PointShadowMap3, ivec3(_18272, _18277, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13683 = ((((((((float(_13679 >= (_8450.w - _8677)) + ((_17760 >= (_8450.w - _8677)) ? 2.0 : 0.0)) + float(_17841 >= (_8450.w - _8677))) + ((_17928 >= (_8450.w - _8677)) ? 2.0 : 0.0)) + ((_18007 >= (_8450.w - _8677)) ? 4.0 : 0.0)) + ((_18086 >= (_8450.w - _8677)) ? 2.0 : 0.0)) + float(_18176 >= (_8450.w - _8677))) + ((_18255 >= (_8450.w - _8677)) ? 2.0 : 0.0)) + float(_18334 >= (_8450.w - _8677))) * 0.0625;
                            break;
                        } while(false);
                        _13684 = _13683;
                        break;
                    } while(false);
                    _13693 = _13671 * _13684;
                }
                else
                {
                    _13693 = _13671;
                }
                _13729 = _13134 + _13693;
            }
            else
            {
                uint _6706 = LightIndexList_1._data[_6653] - _1694.ClusterGridData.numPointLights;
                vec3 _8830 = SpotLightsBuffer_1._data[_6706].position - i_worldPos;
                float _8832 = length(_8830);
                vec3 _8837 = _8830 / vec3(max(_8832, 9.9999997473787516355514526367188e-05));
                float _8871 = _8832 / SpotLightsBuffer_1._data[_6706].radius;
                float _8874 = _8871 * _8871;
                float _8879 = clamp(1.0 - (_8874 * _8874), 0.0, 1.0);
                float _8896 = clamp((dot(-_8837, SpotLightsBuffer_1._data[_6706].direction) * SpotLightsBuffer_1._data[_6706].spotScale) + SpotLightsBuffer_1._data[_6706].spotOffset, 0.0, 1.0);
                vec3 _13638;
                do
                {
                    float _8926 = clamp(dot(_13024, _8837), 0.0, 1.0);
                    if (_8926 <= 0.0)
                    {
                        _13638 = vec3(0.0);
                        break;
                    }
                    vec3 _8935 = normalize(_5114 + _8837);
                    float _8941 = max(dot(_13024, _5114), 9.9999997473787516355514526367188e-05);
                    float _8946 = clamp(dot(_13024, _8935), 0.0, 1.0);
                    vec3 _8957 = mix(vec3(0.039999999105930328369140625), _13026, vec3(i_material.x));
                    float _9001 = clamp(1.0 - clamp(dot(_5114, _8935), 0.0, 1.0), 0.0, 1.0);
                    float _9004 = _9001 * _9001;
                    vec3 _9015 = _8957 + ((vec3(1.0) - _8957) * ((_9004 * _9004) * _9001));
                    float _9023 = max(_5143, 0.04500000178813934326171875);
                    float _9026 = _9023 * _9023;
                    float _9029 = _9026 * _9026;
                    float _9037 = max(((_8946 * _8946) * (_9029 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _9051 = max(_5143, 0.04500000178813934326171875);
                    float _9058 = ((_9051 * _9051) * _9051) * _9051;
                    _13638 = ((((((vec3(1.0) - _9015) * (1.0 - i_material.x)) * _13026) * vec3(0.3183098733425140380859375)) + (_9015 * ((_9029 / ((3.1415927410125732421875 * _9037) * _9037)) * (0.5 / max((_8926 * sqrt(((_8941 * _8941) * (1.0 - _9058)) + _9058)) + (_8941 * sqrt(((_8926 * _8926) * (1.0 - _9058)) + _9058)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6706].color * SpotLightsBuffer_1._data[_6706].intensity) * (((_8879 * _8879) / max(_8832 * _8832, 9.9999997473787516355514526367188e-05)) * (_8896 * _8896)))) * _8926;
                    break;
                } while(false);
                vec3 _13660;
                if (any(greaterThan(_13638, vec3(0.0))))
                {
                    uint _6741 = LightIndexList_1._data[_6653] - _1694.ClusterGridData.numPointLights;
                    float _13651;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6653] - _1694.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13651 = 1.0;
                            break;
                        }
                        float _13650;
                        do
                        {
                            if (((_5006 < 0.5) || (SpotLightsBuffer_1._data[_6741].shadowIndex >= _1295.pointShadowCount)) || (SpotLightsBuffer_1._data[_6741].shadowIndex >= 4u))
                            {
                                _13650 = 1.0;
                                break;
                            }
                            vec4 _12698 = _1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].posType;
                            vec4 _12699 = _1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].params;
                            _12700[0] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].vp[0u]);
                            _12700[1] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].vp[1u]);
                            _12700[2] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].vp[2u]);
                            _12700[3] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].vp[3u]);
                            _12700[4] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].vp[4u]);
                            _12700[5] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].vp[5u]);
                            float _9178 = length(i_worldPos - _1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].posType.xyz);
                            float _9188 = dot(_13024, i_worldPos - _1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].posType.xyz) / max(_9178, 9.9999997473787516355514526367188e-05);
                            vec3 _9208 = i_worldPos + (_13024 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _9178) / max(_12699.z, 1.0)) * sqrt(clamp(1.0 - (_9188 * _9188), 0.0, 1.0)))));
                            vec3 _9213 = _9208 - _1295.PointShadows[SpotLightsBuffer_1._data[_6741].shadowIndex].posType.xyz;
                            vec3 _9114 = _9213;
                            uint _13639;
                            if (_12698.w < 0.5)
                            {
                                vec3 _9116 = abs(_9213);
                                uint _13640;
                                if ((_9116.x >= _9116.y) && (_9116.x >= _9116.z))
                                {
                                    _13640 = (_9114.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13641;
                                    if (_9116.y >= _9116.z)
                                    {
                                        _13641 = (_9114.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13641 = (_9114.z > 0.0) ? 4u : 5u;
                                    }
                                    _13640 = _13641;
                                }
                                _13639 = _13640;
                            }
                            else
                            {
                                _13639 = 0u;
                            }
                            if (_13639 >= uint(_12699.y))
                            {
                                _13650 = 1.0;
                                break;
                            }
                            vec4 _9117 = vec4(_9208, 1.0) * _12700[_13639];
                            if (_9117.w <= _12699.x)
                            {
                                _13650 = 1.0;
                                break;
                            }
                            float _9282 = _9117.x / _9117.w;
                            float _9287 = _9117.y / _9117.w;
                            if ((_12698.w >= 0.5) && ((abs(_9282) > 1.0) || (abs(_9287) > 1.0)))
                            {
                                _13650 = 1.0;
                                break;
                            }
                            int _9307 = int(_12699.z);
                            int _9319 = clamp(int(roundEven((((clamp(_9282, -1.0, 1.0) * 0.5) + 0.5) * float(_9307)) - 0.5)), 0, _9307 - 1);
                            int _9331 = clamp(int(roundEven(((0.5 - (clamp(_9287, -1.0, 1.0) * 0.5)) * float(_9307)) - 0.5)), 0, _9307 - 1);
                            int _9335 = int(_13639) * _9307;
                            int _9339 = (_9335 + _9307) - 1;
                            float _9344 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _9117.w);
                            int _9366 = clamp(_9319 + (-1), 0, _9307 - 1);
                            int _9378 = clamp(clamp(_9331 + (-1), 0, _9307 - 1) + _9335, _9335, _9339);
                            float _13646;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 0u)
                                {
                                    _13646 = texelFetch(PointShadowMap0, ivec3(_9366, _9378, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 1u)
                                {
                                    _13646 = texelFetch(PointShadowMap1, ivec3(_9366, _9378, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 2u)
                                {
                                    _13646 = texelFetch(PointShadowMap2, ivec3(_9366, _9378, 0).xy, 0).x;
                                    break;
                                }
                                _13646 = texelFetch(PointShadowMap3, ivec3(_9366, _9378, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17040 = clamp(_9319, 0, _9307 - 1);
                            int _17045 = clamp(clamp(_9331 + (-1), 0, _9307 - 1) + _9335, _9335, _9339);
                            float _17102;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 0u)
                                {
                                    _17102 = texelFetch(PointShadowMap0, ivec3(_17040, _17045, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 1u)
                                {
                                    _17102 = texelFetch(PointShadowMap1, ivec3(_17040, _17045, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 2u)
                                {
                                    _17102 = texelFetch(PointShadowMap2, ivec3(_17040, _17045, 0).xy, 0).x;
                                    break;
                                }
                                _17102 = texelFetch(PointShadowMap3, ivec3(_17040, _17045, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17121 = clamp(_9319 + 1, 0, _9307 - 1);
                            int _17126 = clamp(clamp(_9331 + (-1), 0, _9307 - 1) + _9335, _9335, _9339);
                            float _17183;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 0u)
                                {
                                    _17183 = texelFetch(PointShadowMap0, ivec3(_17121, _17126, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 1u)
                                {
                                    _17183 = texelFetch(PointShadowMap1, ivec3(_17121, _17126, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 2u)
                                {
                                    _17183 = texelFetch(PointShadowMap2, ivec3(_17121, _17126, 0).xy, 0).x;
                                    break;
                                }
                                _17183 = texelFetch(PointShadowMap3, ivec3(_17121, _17126, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17208 = clamp(_9319 + (-1), 0, _9307 - 1);
                            int _17213 = clamp(clamp(_9331, 0, _9307 - 1) + _9335, _9335, _9339);
                            float _17270;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 0u)
                                {
                                    _17270 = texelFetch(PointShadowMap0, ivec3(_17208, _17213, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 1u)
                                {
                                    _17270 = texelFetch(PointShadowMap1, ivec3(_17208, _17213, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 2u)
                                {
                                    _17270 = texelFetch(PointShadowMap2, ivec3(_17208, _17213, 0).xy, 0).x;
                                    break;
                                }
                                _17270 = texelFetch(PointShadowMap3, ivec3(_17208, _17213, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17287 = clamp(_9319, 0, _9307 - 1);
                            int _17292 = clamp(clamp(_9331, 0, _9307 - 1) + _9335, _9335, _9339);
                            float _17349;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 0u)
                                {
                                    _17349 = texelFetch(PointShadowMap0, ivec3(_17287, _17292, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 1u)
                                {
                                    _17349 = texelFetch(PointShadowMap1, ivec3(_17287, _17292, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 2u)
                                {
                                    _17349 = texelFetch(PointShadowMap2, ivec3(_17287, _17292, 0).xy, 0).x;
                                    break;
                                }
                                _17349 = texelFetch(PointShadowMap3, ivec3(_17287, _17292, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17366 = clamp(_9319 + 1, 0, _9307 - 1);
                            int _17371 = clamp(clamp(_9331, 0, _9307 - 1) + _9335, _9335, _9339);
                            float _17428;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 0u)
                                {
                                    _17428 = texelFetch(PointShadowMap0, ivec3(_17366, _17371, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 1u)
                                {
                                    _17428 = texelFetch(PointShadowMap1, ivec3(_17366, _17371, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 2u)
                                {
                                    _17428 = texelFetch(PointShadowMap2, ivec3(_17366, _17371, 0).xy, 0).x;
                                    break;
                                }
                                _17428 = texelFetch(PointShadowMap3, ivec3(_17366, _17371, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17456 = clamp(_9319 + (-1), 0, _9307 - 1);
                            int _17461 = clamp(clamp(_9331 + 1, 0, _9307 - 1) + _9335, _9335, _9339);
                            float _17518;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 0u)
                                {
                                    _17518 = texelFetch(PointShadowMap0, ivec3(_17456, _17461, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 1u)
                                {
                                    _17518 = texelFetch(PointShadowMap1, ivec3(_17456, _17461, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 2u)
                                {
                                    _17518 = texelFetch(PointShadowMap2, ivec3(_17456, _17461, 0).xy, 0).x;
                                    break;
                                }
                                _17518 = texelFetch(PointShadowMap3, ivec3(_17456, _17461, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17535 = clamp(_9319, 0, _9307 - 1);
                            int _17540 = clamp(clamp(_9331 + 1, 0, _9307 - 1) + _9335, _9335, _9339);
                            float _17597;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 0u)
                                {
                                    _17597 = texelFetch(PointShadowMap0, ivec3(_17535, _17540, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 1u)
                                {
                                    _17597 = texelFetch(PointShadowMap1, ivec3(_17535, _17540, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 2u)
                                {
                                    _17597 = texelFetch(PointShadowMap2, ivec3(_17535, _17540, 0).xy, 0).x;
                                    break;
                                }
                                _17597 = texelFetch(PointShadowMap3, ivec3(_17535, _17540, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17614 = clamp(_9319 + 1, 0, _9307 - 1);
                            int _17619 = clamp(clamp(_9331 + 1, 0, _9307 - 1) + _9335, _9335, _9339);
                            float _17676;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 0u)
                                {
                                    _17676 = texelFetch(PointShadowMap0, ivec3(_17614, _17619, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 1u)
                                {
                                    _17676 = texelFetch(PointShadowMap1, ivec3(_17614, _17619, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6741].shadowIndex == 2u)
                                {
                                    _17676 = texelFetch(PointShadowMap2, ivec3(_17614, _17619, 0).xy, 0).x;
                                    break;
                                }
                                _17676 = texelFetch(PointShadowMap3, ivec3(_17614, _17619, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13650 = ((((((((float(_13646 >= (_9117.w - _9344)) + ((_17102 >= (_9117.w - _9344)) ? 2.0 : 0.0)) + float(_17183 >= (_9117.w - _9344))) + ((_17270 >= (_9117.w - _9344)) ? 2.0 : 0.0)) + ((_17349 >= (_9117.w - _9344)) ? 4.0 : 0.0)) + ((_17428 >= (_9117.w - _9344)) ? 2.0 : 0.0)) + float(_17518 >= (_9117.w - _9344))) + ((_17597 >= (_9117.w - _9344)) ? 2.0 : 0.0)) + float(_17676 >= (_9117.w - _9344))) * 0.0625;
                            break;
                        } while(false);
                        _13651 = _13650;
                        break;
                    } while(false);
                    _13660 = _13638 * _13651;
                }
                else
                {
                    _13660 = _13638;
                }
                _13729 = _13134 + _13660;
            }
        }
        vec3 _5296 = (((((max(vec3(1.0) - _5200, vec3(0.0)) * (1.0 - i_material.x)) * _13026) * mix(max(_6425, vec3(0.0)) * _1911.Ibl.intensity, _5242.xyz, vec3(_4690.w))) * _6221) + ((_5200 * mix(max(_6512, vec3(0.0)) * _1911.Ibl.intensity, _5242.xyz, vec3(_4690.w))) * clamp((pow(_5154 + _6221, exp2(((-16.0) * _5143) - 1.0)) - 1.0) + _6221, 0.0, 1.0))) + _13134;
        vec3 _13485;
        if (_4922 == 0)
        {
            vec3 _13486;
            if (_5009 > 0u)
            {
                vec4 _12842 = SssProfiles_1._data[_5009].p0;
                vec4 _12843 = SssProfiles_1._data[_5009].p1;
                vec4 _12844 = SssProfiles_1._data[_5009].p2;
                vec4 _12845 = SssProfiles_1._data[_5009].p3;
                vec3 _13487;
                if ((_12842.x > 1.5) && (_12845.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5329 = -_1641.SunLight.direction;
                    bvec3 _5330 = bvec3(_1631.Globals.hasSun != 0u);
                    vec3 _5339 = _1641.SunLight.color * _1641.SunLight.intensity;
                    bvec3 _5340 = bvec3(_1631.Globals.hasSun != 0u);
                    vec3 _13484;
                    do
                    {
                        float _9498 = clamp(_12845.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9498 <= 0.001000000047497451305389404296875)
                        {
                            _13484 = _5296;
                            break;
                        }
                        float _9512 = clamp(_12844.w, 0.0, 1.0);
                        float _9531 = clamp(min(clamp((dot(_13024, vec3(_5330.x ? _5329.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5330.y ? _5329.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5330.z ? _5329.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9512) / (1.0 + _9512), 0.0, 1.0), clamp(dot(_5296, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_13026 * vec3(_5340.x ? _5339.x : vec3(1.0).x, _5340.y ? _5339.y : vec3(1.0).y, _5340.z ? _5339.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9512 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9539 = mix(SssProfiles_1._data[_5009].p2.xyz, SssProfiles_1._data[_5009].p3.xyz, vec3(_9531 * 2.0));
                        vec3 _9546 = mix(SssProfiles_1._data[_5009].p3.xyz, SssProfiles_1._data[_5009].p4.xyz, vec3((_9531 - 0.5) * 2.0));
                        bvec3 _9547 = bvec3(_9531 < 0.5);
                        vec3 _9548 = vec3(_9547.x ? _9539.x : _9546.x, _9547.y ? _9539.y : _9546.y, _9547.z ? _9539.z : _9546.z);
                        _13484 = mix(_5296, _5296 * (_9548 / vec3(max(dot(_9548, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9498));
                        break;
                    } while(false);
                    _13487 = _13484;
                }
                else
                {
                    vec3 _13488;
                    if (_12842.x > 0.5)
                    {
                        vec3 _5370 = max(SssProfiles_1._data[_5009].p1.xyz, vec3(0.0));
                        float _5373 = max(_12842.z, 0.0);
                        float _5376 = max(_12842.w, 0.00999999977648258209228515625);
                        float _5379 = clamp(_12843.w, 0.0, 1.0);
                        float _5382 = max(_12844.w, 0.5);
                        float _5387 = clamp(_12842.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5390 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13489;
                        if (_5390 > 0.001000000047497451305389404296875)
                        {
                            vec3 _13351;
                            if (_1631.Globals.hasSun != 0u)
                            {
                                float _13274;
                                do
                                {
                                    if (i_sunFromRt > 1.5)
                                    {
                                        _13274 = 1.0;
                                        break;
                                    }
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _13274 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _13273;
                                    do
                                    {
                                        uint _13221;
                                        _13221 = 0u;
                                        uint _9632;
                                        for (; (_13221 < _784.Csm.cascadeCount) && (i_viewDepth > _784.Csm.cascades[_13221].splitFar); _13221 = _9632)
                                        {
                                            _9632 = _13221 + uint(1);
                                        }
                                        if (_13221 >= _784.Csm.cascadeCount)
                                        {
                                            _13273 = 1.0;
                                            break;
                                        }
                                        float _13241;
                                        do
                                        {
                                            vec4 _9766 = vec4(i_worldPos + (_13024 * (_784.Csm.normalBias * _784.Csm.cascades[_13221].texelWorldSize)), 1.0) * _784.Csm.cascades[_13221].viewProj;
                                            vec3 _9707 = _9766.xyz;
                                            if (any(greaterThan(abs(_9766.xy), vec2(1.0))) || (_9707.z > 1.0))
                                            {
                                                _13241 = 1.0;
                                                break;
                                            }
                                            float _9786 = _9707.z - (_784.Csm.depthBias / _784.Csm.cascades[_13221].depthRange);
                                            vec2 _9799 = vec2((_9707.x * 0.5) + 0.5, 0.5 - (_9707.y * 0.5)) * _784.Csm.shadowMapSize;
                                            int _9802 = int(_784.Csm.shadowMapSize) - 1;
                                            vec2 _9805 = _9799 - vec2(0.5);
                                            float _13232;
                                            if (_784.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9813 = floor(_9799);
                                                vec2 _9715 = _9805 - _9813;
                                                float _9716[3] = float[]((0.5 * (0.5 - _9715.x)) * (0.5 - _9715.x), 0.75 - (_9715.x * _9715.x), (0.5 * (0.5 + _9715.x)) * (0.5 + _9715.x));
                                                float _9717[3] = float[]((0.5 * (0.5 - _9715.y)) * (0.5 - _9715.y), 0.75 - (_9715.y * _9715.y), (0.5 * (0.5 + _9715.y)) * (0.5 + _9715.y));
                                                ivec2 _9883 = clamp(ivec2(_9813) + ivec2(-1), ivec2(0), ivec2(_9802));
                                                float _13237;
                                                do
                                                {
                                                    if (_13221 == 0u)
                                                    {
                                                        _13237 = texelFetch(CsmMap0, ivec3(_9883, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 1u)
                                                    {
                                                        _13237 = texelFetch(CsmMap1, ivec3(_9883, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 2u)
                                                    {
                                                        _13237 = texelFetch(CsmMap2, ivec3(_9883, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13237 = texelFetch(CsmMap3, ivec3(_9883, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16127 = clamp(ivec2(_9813) + ivec2(0, -1), ivec2(0), ivec2(_9802));
                                                float _16188;
                                                do
                                                {
                                                    if (_13221 == 0u)
                                                    {
                                                        _16188 = texelFetch(CsmMap0, ivec3(_16127, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 1u)
                                                    {
                                                        _16188 = texelFetch(CsmMap1, ivec3(_16127, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 2u)
                                                    {
                                                        _16188 = texelFetch(CsmMap2, ivec3(_16127, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16188 = texelFetch(CsmMap3, ivec3(_16127, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16207 = clamp(ivec2(_9813) + ivec2(1, -1), ivec2(0), ivec2(_9802));
                                                float _16268;
                                                do
                                                {
                                                    if (_13221 == 0u)
                                                    {
                                                        _16268 = texelFetch(CsmMap0, ivec3(_16207, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 1u)
                                                    {
                                                        _16268 = texelFetch(CsmMap1, ivec3(_16207, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 2u)
                                                    {
                                                        _16268 = texelFetch(CsmMap2, ivec3(_16207, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16268 = texelFetch(CsmMap3, ivec3(_16207, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16291 = clamp(ivec2(_9813) + ivec2(-1, 0), ivec2(0), ivec2(_9802));
                                                float _16352;
                                                do
                                                {
                                                    if (_13221 == 0u)
                                                    {
                                                        _16352 = texelFetch(CsmMap0, ivec3(_16291, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 1u)
                                                    {
                                                        _16352 = texelFetch(CsmMap1, ivec3(_16291, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 2u)
                                                    {
                                                        _16352 = texelFetch(CsmMap2, ivec3(_16291, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16352 = texelFetch(CsmMap3, ivec3(_16291, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16369 = clamp(ivec2(_9813), ivec2(0), ivec2(_9802));
                                                float _16430;
                                                do
                                                {
                                                    if (_13221 == 0u)
                                                    {
                                                        _16430 = texelFetch(CsmMap0, ivec3(_16369, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 1u)
                                                    {
                                                        _16430 = texelFetch(CsmMap1, ivec3(_16369, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 2u)
                                                    {
                                                        _16430 = texelFetch(CsmMap2, ivec3(_16369, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16430 = texelFetch(CsmMap3, ivec3(_16369, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16447 = clamp(ivec2(_9813) + ivec2(1, 0), ivec2(0), ivec2(_9802));
                                                float _16508;
                                                do
                                                {
                                                    if (_13221 == 0u)
                                                    {
                                                        _16508 = texelFetch(CsmMap0, ivec3(_16447, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 1u)
                                                    {
                                                        _16508 = texelFetch(CsmMap1, ivec3(_16447, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 2u)
                                                    {
                                                        _16508 = texelFetch(CsmMap2, ivec3(_16447, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16508 = texelFetch(CsmMap3, ivec3(_16447, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16534 = clamp(ivec2(_9813) + ivec2(-1, 1), ivec2(0), ivec2(_9802));
                                                float _16595;
                                                do
                                                {
                                                    if (_13221 == 0u)
                                                    {
                                                        _16595 = texelFetch(CsmMap0, ivec3(_16534, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 1u)
                                                    {
                                                        _16595 = texelFetch(CsmMap1, ivec3(_16534, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 2u)
                                                    {
                                                        _16595 = texelFetch(CsmMap2, ivec3(_16534, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16595 = texelFetch(CsmMap3, ivec3(_16534, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16612 = clamp(ivec2(_9813) + ivec2(0, 1), ivec2(0), ivec2(_9802));
                                                float _16673;
                                                do
                                                {
                                                    if (_13221 == 0u)
                                                    {
                                                        _16673 = texelFetch(CsmMap0, ivec3(_16612, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 1u)
                                                    {
                                                        _16673 = texelFetch(CsmMap1, ivec3(_16612, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 2u)
                                                    {
                                                        _16673 = texelFetch(CsmMap2, ivec3(_16612, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16673 = texelFetch(CsmMap3, ivec3(_16612, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16690 = clamp(ivec2(_9813) + ivec2(1), ivec2(0), ivec2(_9802));
                                                float _16751;
                                                do
                                                {
                                                    if (_13221 == 0u)
                                                    {
                                                        _16751 = texelFetch(CsmMap0, ivec3(_16690, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 1u)
                                                    {
                                                        _16751 = texelFetch(CsmMap1, ivec3(_16690, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_13221 == 2u)
                                                    {
                                                        _16751 = texelFetch(CsmMap2, ivec3(_16690, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16751 = texelFetch(CsmMap3, ivec3(_16690, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16755 = (((((((((_9716[0] * _9717[0]) * float(_9786 <= _13237)) + ((_9716[1] * _9717[0]) * float(_9786 <= _16188))) + ((_9716[2] * _9717[0]) * float(_9786 <= _16268))) + ((_9716[0] * _9717[1]) * float(_9786 <= _16352))) + ((_9716[1] * _9717[1]) * float(_9786 <= _16430))) + ((_9716[2] * _9717[1]) * float(_9786 <= _16508))) + ((_9716[0] * _9717[2]) * float(_9786 <= _16595))) + ((_9716[1] * _9717[2]) * float(_9786 <= _16673))) + ((_9716[2] * _9717[2]) * float(_9786 <= _16751));
                                                _13232 = _16755;
                                            }
                                            else
                                            {
                                                float _13234;
                                                if (_784.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9914 = floor(_9805);
                                                    vec2 _9724 = _9805 - _9914;
                                                    ivec2 _9936 = clamp(ivec2(_9914), ivec2(0), ivec2(_9802));
                                                    float _13226;
                                                    do
                                                    {
                                                        if (_13221 == 0u)
                                                        {
                                                            _13226 = texelFetch(CsmMap0, ivec3(_9936, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 1u)
                                                        {
                                                            _13226 = texelFetch(CsmMap1, ivec3(_9936, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 2u)
                                                        {
                                                            _13226 = texelFetch(CsmMap2, ivec3(_9936, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13226 = texelFetch(CsmMap3, ivec3(_9936, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16771 = clamp(ivec2(_9914) + ivec2(1, 0), ivec2(0), ivec2(_9802));
                                                    float _16842;
                                                    do
                                                    {
                                                        if (_13221 == 0u)
                                                        {
                                                            _16842 = texelFetch(CsmMap0, ivec3(_16771, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 1u)
                                                        {
                                                            _16842 = texelFetch(CsmMap1, ivec3(_16771, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 2u)
                                                        {
                                                            _16842 = texelFetch(CsmMap2, ivec3(_16771, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16842 = texelFetch(CsmMap3, ivec3(_16771, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16863 = clamp(ivec2(_9914) + ivec2(0, 1), ivec2(0), ivec2(_9802));
                                                    float _16934;
                                                    do
                                                    {
                                                        if (_13221 == 0u)
                                                        {
                                                            _16934 = texelFetch(CsmMap0, ivec3(_16863, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 1u)
                                                        {
                                                            _16934 = texelFetch(CsmMap1, ivec3(_16863, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 2u)
                                                        {
                                                            _16934 = texelFetch(CsmMap2, ivec3(_16863, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16934 = texelFetch(CsmMap3, ivec3(_16863, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16949 = clamp(ivec2(_9914) + ivec2(1), ivec2(0), ivec2(_9802));
                                                    float _17020;
                                                    do
                                                    {
                                                        if (_13221 == 0u)
                                                        {
                                                            _17020 = texelFetch(CsmMap0, ivec3(_16949, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 1u)
                                                        {
                                                            _17020 = texelFetch(CsmMap1, ivec3(_16949, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 2u)
                                                        {
                                                            _17020 = texelFetch(CsmMap2, ivec3(_16949, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _17020 = texelFetch(CsmMap3, ivec3(_16949, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _13234 = (((((1.0 - _9724.x) * (1.0 - _9724.y)) * float(_9786 <= _13226)) + ((_9724.x * (1.0 - _9724.y)) * float(_9786 <= _16842))) + (((1.0 - _9724.x) * _9724.y) * float(_9786 <= _16934))) + ((_9724.x * _9724.y) * float(_9786 <= _17020));
                                                }
                                                else
                                                {
                                                    ivec2 _9978 = clamp(ivec2(floor(_9799)), ivec2(0), ivec2(_9802));
                                                    float _13222;
                                                    do
                                                    {
                                                        if (_13221 == 0u)
                                                        {
                                                            _13222 = texelFetch(CsmMap0, ivec3(_9978, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 1u)
                                                        {
                                                            _13222 = texelFetch(CsmMap1, ivec3(_9978, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_13221 == 2u)
                                                        {
                                                            _13222 = texelFetch(CsmMap2, ivec3(_9978, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13222 = texelFetch(CsmMap3, ivec3(_9978, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _13234 = float(_9786 <= _13222);
                                                }
                                                _13232 = _13234;
                                            }
                                            _13241 = _13232;
                                            break;
                                        } while(false);
                                        float _9665 = _784.Csm.blendFraction * (_784.Csm.cascades[_13221].splitFar - _784.Csm.cascades[_13221].splitNear);
                                        float _13272;
                                        if ((((_13221 + 1u) < _784.Csm.cascadeCount) && (_9665 > 0.0)) && (i_viewDepth > (_784.Csm.cascades[_13221].splitFar - _9665)))
                                        {
                                            uint _9693 = _13221 + 1u;
                                            float _13271;
                                            do
                                            {
                                                vec4 _10266 = vec4(i_worldPos + (_13024 * (_784.Csm.normalBias * _784.Csm.cascades[_9693].texelWorldSize)), 1.0) * _784.Csm.cascades[_9693].viewProj;
                                                vec3 _10207 = _10266.xyz;
                                                if (any(greaterThan(abs(_10266.xy), vec2(1.0))) || (_10207.z > 1.0))
                                                {
                                                    _13271 = 1.0;
                                                    break;
                                                }
                                                float _10286 = _10207.z - (_784.Csm.depthBias / _784.Csm.cascades[_9693].depthRange);
                                                vec2 _10299 = vec2((_10207.x * 0.5) + 0.5, 0.5 - (_10207.y * 0.5)) * _784.Csm.shadowMapSize;
                                                int _10302 = int(_784.Csm.shadowMapSize) - 1;
                                                vec2 _10305 = _10299 - vec2(0.5);
                                                float _13262;
                                                if (_784.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _10313 = floor(_10299);
                                                    vec2 _10215 = _10305 - _10313;
                                                    float _10216[3] = float[]((0.5 * (0.5 - _10215.x)) * (0.5 - _10215.x), 0.75 - (_10215.x * _10215.x), (0.5 * (0.5 + _10215.x)) * (0.5 + _10215.x));
                                                    float _10217[3] = float[]((0.5 * (0.5 - _10215.y)) * (0.5 - _10215.y), 0.75 - (_10215.y * _10215.y), (0.5 * (0.5 + _10215.y)) * (0.5 + _10215.y));
                                                    ivec2 _10383 = clamp(ivec2(_10313) + ivec2(-1), ivec2(0), ivec2(_10302));
                                                    float _13267;
                                                    do
                                                    {
                                                        if (_9693 == 0u)
                                                        {
                                                            _13267 = texelFetch(CsmMap0, ivec3(_10383, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 1u)
                                                        {
                                                            _13267 = texelFetch(CsmMap1, ivec3(_10383, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 2u)
                                                        {
                                                            _13267 = texelFetch(CsmMap2, ivec3(_10383, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _13267 = texelFetch(CsmMap3, ivec3(_10383, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15212 = clamp(ivec2(_10313) + ivec2(0, -1), ivec2(0), ivec2(_10302));
                                                    float _15273;
                                                    do
                                                    {
                                                        if (_9693 == 0u)
                                                        {
                                                            _15273 = texelFetch(CsmMap0, ivec3(_15212, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 1u)
                                                        {
                                                            _15273 = texelFetch(CsmMap1, ivec3(_15212, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 2u)
                                                        {
                                                            _15273 = texelFetch(CsmMap2, ivec3(_15212, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15273 = texelFetch(CsmMap3, ivec3(_15212, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15292 = clamp(ivec2(_10313) + ivec2(1, -1), ivec2(0), ivec2(_10302));
                                                    float _15353;
                                                    do
                                                    {
                                                        if (_9693 == 0u)
                                                        {
                                                            _15353 = texelFetch(CsmMap0, ivec3(_15292, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 1u)
                                                        {
                                                            _15353 = texelFetch(CsmMap1, ivec3(_15292, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 2u)
                                                        {
                                                            _15353 = texelFetch(CsmMap2, ivec3(_15292, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15353 = texelFetch(CsmMap3, ivec3(_15292, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15376 = clamp(ivec2(_10313) + ivec2(-1, 0), ivec2(0), ivec2(_10302));
                                                    float _15437;
                                                    do
                                                    {
                                                        if (_9693 == 0u)
                                                        {
                                                            _15437 = texelFetch(CsmMap0, ivec3(_15376, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 1u)
                                                        {
                                                            _15437 = texelFetch(CsmMap1, ivec3(_15376, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 2u)
                                                        {
                                                            _15437 = texelFetch(CsmMap2, ivec3(_15376, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15437 = texelFetch(CsmMap3, ivec3(_15376, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15454 = clamp(ivec2(_10313), ivec2(0), ivec2(_10302));
                                                    float _15515;
                                                    do
                                                    {
                                                        if (_9693 == 0u)
                                                        {
                                                            _15515 = texelFetch(CsmMap0, ivec3(_15454, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 1u)
                                                        {
                                                            _15515 = texelFetch(CsmMap1, ivec3(_15454, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 2u)
                                                        {
                                                            _15515 = texelFetch(CsmMap2, ivec3(_15454, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15515 = texelFetch(CsmMap3, ivec3(_15454, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15532 = clamp(ivec2(_10313) + ivec2(1, 0), ivec2(0), ivec2(_10302));
                                                    float _15593;
                                                    do
                                                    {
                                                        if (_9693 == 0u)
                                                        {
                                                            _15593 = texelFetch(CsmMap0, ivec3(_15532, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 1u)
                                                        {
                                                            _15593 = texelFetch(CsmMap1, ivec3(_15532, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 2u)
                                                        {
                                                            _15593 = texelFetch(CsmMap2, ivec3(_15532, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15593 = texelFetch(CsmMap3, ivec3(_15532, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15619 = clamp(ivec2(_10313) + ivec2(-1, 1), ivec2(0), ivec2(_10302));
                                                    float _15680;
                                                    do
                                                    {
                                                        if (_9693 == 0u)
                                                        {
                                                            _15680 = texelFetch(CsmMap0, ivec3(_15619, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 1u)
                                                        {
                                                            _15680 = texelFetch(CsmMap1, ivec3(_15619, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 2u)
                                                        {
                                                            _15680 = texelFetch(CsmMap2, ivec3(_15619, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15680 = texelFetch(CsmMap3, ivec3(_15619, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15697 = clamp(ivec2(_10313) + ivec2(0, 1), ivec2(0), ivec2(_10302));
                                                    float _15758;
                                                    do
                                                    {
                                                        if (_9693 == 0u)
                                                        {
                                                            _15758 = texelFetch(CsmMap0, ivec3(_15697, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 1u)
                                                        {
                                                            _15758 = texelFetch(CsmMap1, ivec3(_15697, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 2u)
                                                        {
                                                            _15758 = texelFetch(CsmMap2, ivec3(_15697, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15758 = texelFetch(CsmMap3, ivec3(_15697, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15775 = clamp(ivec2(_10313) + ivec2(1), ivec2(0), ivec2(_10302));
                                                    float _15836;
                                                    do
                                                    {
                                                        if (_9693 == 0u)
                                                        {
                                                            _15836 = texelFetch(CsmMap0, ivec3(_15775, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 1u)
                                                        {
                                                            _15836 = texelFetch(CsmMap1, ivec3(_15775, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9693 == 2u)
                                                        {
                                                            _15836 = texelFetch(CsmMap2, ivec3(_15775, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15836 = texelFetch(CsmMap3, ivec3(_15775, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15840 = (((((((((_10216[0] * _10217[0]) * float(_10286 <= _13267)) + ((_10216[1] * _10217[0]) * float(_10286 <= _15273))) + ((_10216[2] * _10217[0]) * float(_10286 <= _15353))) + ((_10216[0] * _10217[1]) * float(_10286 <= _15437))) + ((_10216[1] * _10217[1]) * float(_10286 <= _15515))) + ((_10216[2] * _10217[1]) * float(_10286 <= _15593))) + ((_10216[0] * _10217[2]) * float(_10286 <= _15680))) + ((_10216[1] * _10217[2]) * float(_10286 <= _15758))) + ((_10216[2] * _10217[2]) * float(_10286 <= _15836));
                                                    _13262 = _15840;
                                                }
                                                else
                                                {
                                                    float _13264;
                                                    if (_784.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10414 = floor(_10305);
                                                        vec2 _10224 = _10305 - _10414;
                                                        ivec2 _10436 = clamp(ivec2(_10414), ivec2(0), ivec2(_10302));
                                                        float _13256;
                                                        do
                                                        {
                                                            if (_9693 == 0u)
                                                            {
                                                                _13256 = texelFetch(CsmMap0, ivec3(_10436, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 1u)
                                                            {
                                                                _13256 = texelFetch(CsmMap1, ivec3(_10436, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 2u)
                                                            {
                                                                _13256 = texelFetch(CsmMap2, ivec3(_10436, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _13256 = texelFetch(CsmMap3, ivec3(_10436, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15856 = clamp(ivec2(_10414) + ivec2(1, 0), ivec2(0), ivec2(_10302));
                                                        float _15927;
                                                        do
                                                        {
                                                            if (_9693 == 0u)
                                                            {
                                                                _15927 = texelFetch(CsmMap0, ivec3(_15856, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 1u)
                                                            {
                                                                _15927 = texelFetch(CsmMap1, ivec3(_15856, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 2u)
                                                            {
                                                                _15927 = texelFetch(CsmMap2, ivec3(_15856, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15927 = texelFetch(CsmMap3, ivec3(_15856, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15948 = clamp(ivec2(_10414) + ivec2(0, 1), ivec2(0), ivec2(_10302));
                                                        float _16019;
                                                        do
                                                        {
                                                            if (_9693 == 0u)
                                                            {
                                                                _16019 = texelFetch(CsmMap0, ivec3(_15948, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 1u)
                                                            {
                                                                _16019 = texelFetch(CsmMap1, ivec3(_15948, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 2u)
                                                            {
                                                                _16019 = texelFetch(CsmMap2, ivec3(_15948, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _16019 = texelFetch(CsmMap3, ivec3(_15948, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _16034 = clamp(ivec2(_10414) + ivec2(1), ivec2(0), ivec2(_10302));
                                                        float _16105;
                                                        do
                                                        {
                                                            if (_9693 == 0u)
                                                            {
                                                                _16105 = texelFetch(CsmMap0, ivec3(_16034, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 1u)
                                                            {
                                                                _16105 = texelFetch(CsmMap1, ivec3(_16034, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 2u)
                                                            {
                                                                _16105 = texelFetch(CsmMap2, ivec3(_16034, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _16105 = texelFetch(CsmMap3, ivec3(_16034, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _13264 = (((((1.0 - _10224.x) * (1.0 - _10224.y)) * float(_10286 <= _13256)) + ((_10224.x * (1.0 - _10224.y)) * float(_10286 <= _15927))) + (((1.0 - _10224.x) * _10224.y) * float(_10286 <= _16019))) + ((_10224.x * _10224.y) * float(_10286 <= _16105));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10478 = clamp(ivec2(floor(_10299)), ivec2(0), ivec2(_10302));
                                                        float _13252;
                                                        do
                                                        {
                                                            if (_9693 == 0u)
                                                            {
                                                                _13252 = texelFetch(CsmMap0, ivec3(_10478, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 1u)
                                                            {
                                                                _13252 = texelFetch(CsmMap1, ivec3(_10478, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9693 == 2u)
                                                            {
                                                                _13252 = texelFetch(CsmMap2, ivec3(_10478, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _13252 = texelFetch(CsmMap3, ivec3(_10478, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _13264 = float(_10286 <= _13252);
                                                    }
                                                    _13262 = _13264;
                                                }
                                                _13271 = _13262;
                                                break;
                                            } while(false);
                                            _13272 = mix(_13241, _13271, clamp((i_viewDepth - (_784.Csm.cascades[_13221].splitFar - _9665)) / _9665, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _13272 = _13241;
                                        }
                                        _13273 = _13272;
                                        break;
                                    } while(false);
                                    _13274 = _13273;
                                    break;
                                } while(false);
                                vec3 _5414 = -_1641.SunLight.direction;
                                vec3 _5421 = (_1641.SunLight.color * _1641.SunLight.intensity) * ((_5006 > 0.5) ? _13274 : 1.0);
                                vec3 _13323;
                                if (_5373 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10770 = (_13024 * _5379) - _1641.SunLight.direction;
                                    float _10773 = dot(_10770, _10770);
                                    vec3 _10779 = _10770 * inversesqrt(_10773);
                                    bvec3 _10781 = bvec3(_10773 > 9.9999999392252902907785028219223e-09);
                                    _13323 = ((((_5421 * _13026) * _5370) * pow(clamp(dot(_5114, -vec3(_10781.x ? _10779.x : _5414.x, _10781.y ? _10779.y : _5414.y, _10781.z ? _10779.z : _5414.z)), 0.0, 1.0), max(_5382, 0.5))) * max(_5373, 0.0)) * exp(-max(_5376, 0.0));
                                }
                                else
                                {
                                    _13323 = vec3(0.0);
                                }
                                float _10737 = dot(_13024, _5414);
                                _13351 = _13323 + ((((_5421 * _13026) * _5370) * ((max(0.0, (_10737 + _5387) / (1.0 + _5387)) - max(0.0, _10737)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _13351 = vec3(0.0);
                            }
                            uvec3 _10810 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1694.ClusterGridData.tileSizePx)), uvec2(_1694.ClusterGridData.gridX - 1u, _1694.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1694.ClusterGridData.zNear)) * _1694.ClusterGridData.sliceScale) + _1694.ClusterGridData.sliceBias), 0.0, float(_1694.ClusterGridData.gridZ - 1u))));
                            uint _10876 = (_10810.x + (_10810.y * _1694.ClusterGridData.gridX)) + ((_10810.z * _1694.ClusterGridData.gridX) * _1694.ClusterGridData.gridY);
                            vec3 _13350;
                            _13350 = _13351;
                            mat4 _12650[6];
                            mat4 _12660[6];
                            vec3 _13797;
                            for (uint _13349 = 0u; _13349 < LightGrid_1._data[_10876].count; _13350 = _13797, _13349++)
                            {
                                uint _5490 = LightGrid_1._data[_10876].offset + _13349;
                                if (LightIndexList_1._data[_5490] < _1694.ClusterGridData.numPointLights)
                                {
                                    vec3 _5520 = PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].position - i_worldPos;
                                    float _5522 = length(_5520);
                                    vec3 _5527 = _5520 / vec3(max(_5522, 9.9999997473787516355514526367188e-05));
                                    float _10884 = _5522 / PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].radius;
                                    float _10887 = _10884 * _10884;
                                    float _10892 = clamp(1.0 - (_10887 * _10887), 0.0, 1.0);
                                    float _10900 = (_10892 * _10892) / max(_5522 * _5522, 9.9999997473787516355514526367188e-05);
                                    vec3 _13798;
                                    if (_10900 > 0.0)
                                    {
                                        float _13436;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].flags & 8u) == 0u)
                                            {
                                                _13436 = 1.0;
                                                break;
                                            }
                                            float _13435;
                                            do
                                            {
                                                if (((_5006 < 0.5) || (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex >= _1295.pointShadowCount)) || (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex >= 4u))
                                                {
                                                    _13435 = 1.0;
                                                    break;
                                                }
                                                vec4 _12658 = _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].posType;
                                                vec4 _12659 = _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].params;
                                                _12660[0] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].vp[0u]);
                                                _12660[1] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].vp[1u]);
                                                _12660[2] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].vp[2u]);
                                                _12660[3] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].vp[3u]);
                                                _12660[4] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].vp[4u]);
                                                _12660[5] = spvWorkaroundRowMajor(_1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].vp[5u]);
                                                float _10993 = length(i_worldPos - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].posType.xyz);
                                                float _11003 = dot(_13024, i_worldPos - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].posType.xyz) / max(_10993, 9.9999997473787516355514526367188e-05);
                                                vec3 _11023 = i_worldPos + (_13024 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10993) / max(_12659.z, 1.0)) * sqrt(clamp(1.0 - (_11003 * _11003), 0.0, 1.0)))));
                                                vec3 _11028 = _11023 - _1295.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex].posType.xyz;
                                                vec3 _10929 = _11028;
                                                uint _13424;
                                                if (_12658.w < 0.5)
                                                {
                                                    vec3 _10931 = abs(_11028);
                                                    uint _13425;
                                                    if ((_10931.x >= _10931.y) && (_10931.x >= _10931.z))
                                                    {
                                                        _13425 = (_10929.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13426;
                                                        if (_10931.y >= _10931.z)
                                                        {
                                                            _13426 = (_10929.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13426 = (_10929.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13425 = _13426;
                                                    }
                                                    _13424 = _13425;
                                                }
                                                else
                                                {
                                                    _13424 = 0u;
                                                }
                                                if (_13424 >= uint(_12659.y))
                                                {
                                                    _13435 = 1.0;
                                                    break;
                                                }
                                                vec4 _10932 = vec4(_11023, 1.0) * _12660[_13424];
                                                if (_10932.w <= _12659.x)
                                                {
                                                    _13435 = 1.0;
                                                    break;
                                                }
                                                float _11097 = _10932.x / _10932.w;
                                                float _11102 = _10932.y / _10932.w;
                                                if ((_12658.w >= 0.5) && ((abs(_11097) > 1.0) || (abs(_11102) > 1.0)))
                                                {
                                                    _13435 = 1.0;
                                                    break;
                                                }
                                                int _11122 = int(_12659.z);
                                                int _11134 = clamp(int(roundEven((((clamp(_11097, -1.0, 1.0) * 0.5) + 0.5) * float(_11122)) - 0.5)), 0, _11122 - 1);
                                                int _11146 = clamp(int(roundEven(((0.5 - (clamp(_11102, -1.0, 1.0) * 0.5)) * float(_11122)) - 0.5)), 0, _11122 - 1);
                                                int _11150 = int(_13424) * _11122;
                                                int _11154 = (_11150 + _11122) - 1;
                                                float _11159 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10932.w);
                                                int _11181 = clamp(_11134 + (-1), 0, _11122 - 1);
                                                int _11193 = clamp(clamp(_11146 + (-1), 0, _11122 - 1) + _11150, _11150, _11154);
                                                float _13431;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 0u)
                                                    {
                                                        _13431 = texelFetch(PointShadowMap0, ivec3(_11181, _11193, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 1u)
                                                    {
                                                        _13431 = texelFetch(PointShadowMap1, ivec3(_11181, _11193, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 2u)
                                                    {
                                                        _13431 = texelFetch(PointShadowMap2, ivec3(_11181, _11193, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13431 = texelFetch(PointShadowMap3, ivec3(_11181, _11193, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14552 = clamp(_11134, 0, _11122 - 1);
                                                int _14557 = clamp(clamp(_11146 + (-1), 0, _11122 - 1) + _11150, _11150, _11154);
                                                float _14614;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 0u)
                                                    {
                                                        _14614 = texelFetch(PointShadowMap0, ivec3(_14552, _14557, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 1u)
                                                    {
                                                        _14614 = texelFetch(PointShadowMap1, ivec3(_14552, _14557, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 2u)
                                                    {
                                                        _14614 = texelFetch(PointShadowMap2, ivec3(_14552, _14557, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14614 = texelFetch(PointShadowMap3, ivec3(_14552, _14557, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14633 = clamp(_11134 + 1, 0, _11122 - 1);
                                                int _14638 = clamp(clamp(_11146 + (-1), 0, _11122 - 1) + _11150, _11150, _11154);
                                                float _14695;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 0u)
                                                    {
                                                        _14695 = texelFetch(PointShadowMap0, ivec3(_14633, _14638, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 1u)
                                                    {
                                                        _14695 = texelFetch(PointShadowMap1, ivec3(_14633, _14638, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 2u)
                                                    {
                                                        _14695 = texelFetch(PointShadowMap2, ivec3(_14633, _14638, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14695 = texelFetch(PointShadowMap3, ivec3(_14633, _14638, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14720 = clamp(_11134 + (-1), 0, _11122 - 1);
                                                int _14725 = clamp(clamp(_11146, 0, _11122 - 1) + _11150, _11150, _11154);
                                                float _14782;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 0u)
                                                    {
                                                        _14782 = texelFetch(PointShadowMap0, ivec3(_14720, _14725, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 1u)
                                                    {
                                                        _14782 = texelFetch(PointShadowMap1, ivec3(_14720, _14725, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 2u)
                                                    {
                                                        _14782 = texelFetch(PointShadowMap2, ivec3(_14720, _14725, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14782 = texelFetch(PointShadowMap3, ivec3(_14720, _14725, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14799 = clamp(_11134, 0, _11122 - 1);
                                                int _14804 = clamp(clamp(_11146, 0, _11122 - 1) + _11150, _11150, _11154);
                                                float _14861;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 0u)
                                                    {
                                                        _14861 = texelFetch(PointShadowMap0, ivec3(_14799, _14804, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 1u)
                                                    {
                                                        _14861 = texelFetch(PointShadowMap1, ivec3(_14799, _14804, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 2u)
                                                    {
                                                        _14861 = texelFetch(PointShadowMap2, ivec3(_14799, _14804, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14861 = texelFetch(PointShadowMap3, ivec3(_14799, _14804, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14878 = clamp(_11134 + 1, 0, _11122 - 1);
                                                int _14883 = clamp(clamp(_11146, 0, _11122 - 1) + _11150, _11150, _11154);
                                                float _14940;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 0u)
                                                    {
                                                        _14940 = texelFetch(PointShadowMap0, ivec3(_14878, _14883, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 1u)
                                                    {
                                                        _14940 = texelFetch(PointShadowMap1, ivec3(_14878, _14883, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 2u)
                                                    {
                                                        _14940 = texelFetch(PointShadowMap2, ivec3(_14878, _14883, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14940 = texelFetch(PointShadowMap3, ivec3(_14878, _14883, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14968 = clamp(_11134 + (-1), 0, _11122 - 1);
                                                int _14973 = clamp(clamp(_11146 + 1, 0, _11122 - 1) + _11150, _11150, _11154);
                                                float _15030;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 0u)
                                                    {
                                                        _15030 = texelFetch(PointShadowMap0, ivec3(_14968, _14973, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 1u)
                                                    {
                                                        _15030 = texelFetch(PointShadowMap1, ivec3(_14968, _14973, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 2u)
                                                    {
                                                        _15030 = texelFetch(PointShadowMap2, ivec3(_14968, _14973, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15030 = texelFetch(PointShadowMap3, ivec3(_14968, _14973, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _15047 = clamp(_11134, 0, _11122 - 1);
                                                int _15052 = clamp(clamp(_11146 + 1, 0, _11122 - 1) + _11150, _11150, _11154);
                                                float _15109;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 0u)
                                                    {
                                                        _15109 = texelFetch(PointShadowMap0, ivec3(_15047, _15052, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 1u)
                                                    {
                                                        _15109 = texelFetch(PointShadowMap1, ivec3(_15047, _15052, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 2u)
                                                    {
                                                        _15109 = texelFetch(PointShadowMap2, ivec3(_15047, _15052, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15109 = texelFetch(PointShadowMap3, ivec3(_15047, _15052, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _15126 = clamp(_11134 + 1, 0, _11122 - 1);
                                                int _15131 = clamp(clamp(_11146 + 1, 0, _11122 - 1) + _11150, _11150, _11154);
                                                float _15188;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 0u)
                                                    {
                                                        _15188 = texelFetch(PointShadowMap0, ivec3(_15126, _15131, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 1u)
                                                    {
                                                        _15188 = texelFetch(PointShadowMap1, ivec3(_15126, _15131, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].shadowIndex == 2u)
                                                    {
                                                        _15188 = texelFetch(PointShadowMap2, ivec3(_15126, _15131, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15188 = texelFetch(PointShadowMap3, ivec3(_15126, _15131, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13435 = ((((((((float(_13431 >= (_10932.w - _11159)) + ((_14614 >= (_10932.w - _11159)) ? 2.0 : 0.0)) + float(_14695 >= (_10932.w - _11159))) + ((_14782 >= (_10932.w - _11159)) ? 2.0 : 0.0)) + ((_14861 >= (_10932.w - _11159)) ? 4.0 : 0.0)) + ((_14940 >= (_10932.w - _11159)) ? 2.0 : 0.0)) + float(_15030 >= (_10932.w - _11159))) + ((_15109 >= (_10932.w - _11159)) ? 2.0 : 0.0)) + float(_15188 >= (_10932.w - _11159))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13436 = _13435;
                                            break;
                                        } while(false);
                                        vec3 _5558 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5490]].intensity) * _10900) * (((_5373 > 0.001000000047497451305389404296875) && (_5006 > 0.5)) ? _13436 : 1.0);
                                        vec3 _13453;
                                        if (_5373 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11361 = _5527 + (_13024 * _5379);
                                            float _11364 = dot(_11361, _11361);
                                            vec3 _11370 = _11361 * inversesqrt(_11364);
                                            bvec3 _11372 = bvec3(_11364 > 9.9999999392252902907785028219223e-09);
                                            _13453 = ((((_5558 * _13026) * _5370) * pow(clamp(dot(_5114, -vec3(_11372.x ? _11370.x : _5527.x, _11372.y ? _11370.y : _5527.y, _11372.z ? _11370.z : _5527.z)), 0.0, 1.0), max(_5382, 0.5))) * max(_5373, 0.0)) * exp(-max(_5376, 0.0));
                                        }
                                        else
                                        {
                                            _13453 = vec3(0.0);
                                        }
                                        float _11328 = dot(_13024, _5527);
                                        _13798 = _13350 + (_13453 + ((((_5558 * _13026) * _5370) * ((max(0.0, (_11328 + _5387) / (1.0 + _5387)) - max(0.0, _11328)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13798 = _13350;
                                    }
                                    _13797 = _13798;
                                }
                                else
                                {
                                    uint _5577 = LightIndexList_1._data[_5490] - _1694.ClusterGridData.numPointLights;
                                    vec3 _5604 = SpotLightsBuffer_1._data[_5577].position - i_worldPos;
                                    float _5606 = length(_5604);
                                    vec3 _5611 = _5604 / vec3(max(_5606, 9.9999997473787516355514526367188e-05));
                                    float _11404 = _5606 / SpotLightsBuffer_1._data[_5577].radius;
                                    float _11407 = _11404 * _11404;
                                    float _11412 = clamp(1.0 - (_11407 * _11407), 0.0, 1.0);
                                    float _11429 = clamp((dot(-_5611, SpotLightsBuffer_1._data[_5577].direction) * SpotLightsBuffer_1._data[_5577].spotScale) + SpotLightsBuffer_1._data[_5577].spotOffset, 0.0, 1.0);
                                    float _5627 = ((_11412 * _11412) / max(_5606 * _5606, 9.9999997473787516355514526367188e-05)) * (_11429 * _11429);
                                    vec3 _13799;
                                    if (_5627 > 0.0)
                                    {
                                        float _13394;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5577].flags & 8u) == 0u)
                                            {
                                                _13394 = 1.0;
                                                break;
                                            }
                                            float _13393;
                                            do
                                            {
                                                if (((_5006 < 0.5) || (SpotLightsBuffer_1._data[_5577].shadowIndex >= _1295.pointShadowCount)) || (SpotLightsBuffer_1._data[_5577].shadowIndex >= 4u))
                                                {
                                                    _13393 = 1.0;
                                                    break;
                                                }
                                                vec4 _12648 = _1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].posType;
                                                vec4 _12649 = _1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].params;
                                                _12650[0] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].vp[0u]);
                                                _12650[1] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].vp[1u]);
                                                _12650[2] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].vp[2u]);
                                                _12650[3] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].vp[3u]);
                                                _12650[4] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].vp[4u]);
                                                _12650[5] = spvWorkaroundRowMajor(_1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].vp[5u]);
                                                float _11525 = length(i_worldPos - _1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].posType.xyz);
                                                float _11535 = dot(_13024, i_worldPos - _1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].posType.xyz) / max(_11525, 9.9999997473787516355514526367188e-05);
                                                vec3 _11555 = i_worldPos + (_13024 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11525) / max(_12649.z, 1.0)) * sqrt(clamp(1.0 - (_11535 * _11535), 0.0, 1.0)))));
                                                vec3 _11560 = _11555 - _1295.PointShadows[SpotLightsBuffer_1._data[_5577].shadowIndex].posType.xyz;
                                                vec3 _11461 = _11560;
                                                uint _13382;
                                                if (_12648.w < 0.5)
                                                {
                                                    vec3 _11463 = abs(_11560);
                                                    uint _13383;
                                                    if ((_11463.x >= _11463.y) && (_11463.x >= _11463.z))
                                                    {
                                                        _13383 = (_11461.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13384;
                                                        if (_11463.y >= _11463.z)
                                                        {
                                                            _13384 = (_11461.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13384 = (_11461.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13383 = _13384;
                                                    }
                                                    _13382 = _13383;
                                                }
                                                else
                                                {
                                                    _13382 = 0u;
                                                }
                                                if (_13382 >= uint(_12649.y))
                                                {
                                                    _13393 = 1.0;
                                                    break;
                                                }
                                                vec4 _11464 = vec4(_11555, 1.0) * _12650[_13382];
                                                if (_11464.w <= _12649.x)
                                                {
                                                    _13393 = 1.0;
                                                    break;
                                                }
                                                float _11629 = _11464.x / _11464.w;
                                                float _11634 = _11464.y / _11464.w;
                                                if ((_12648.w >= 0.5) && ((abs(_11629) > 1.0) || (abs(_11634) > 1.0)))
                                                {
                                                    _13393 = 1.0;
                                                    break;
                                                }
                                                int _11654 = int(_12649.z);
                                                int _11666 = clamp(int(roundEven((((clamp(_11629, -1.0, 1.0) * 0.5) + 0.5) * float(_11654)) - 0.5)), 0, _11654 - 1);
                                                int _11678 = clamp(int(roundEven(((0.5 - (clamp(_11634, -1.0, 1.0) * 0.5)) * float(_11654)) - 0.5)), 0, _11654 - 1);
                                                int _11682 = int(_13382) * _11654;
                                                int _11686 = (_11682 + _11654) - 1;
                                                float _11691 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11464.w);
                                                int _11713 = clamp(_11666 + (-1), 0, _11654 - 1);
                                                int _11725 = clamp(clamp(_11678 + (-1), 0, _11654 - 1) + _11682, _11682, _11686);
                                                float _13389;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 0u)
                                                    {
                                                        _13389 = texelFetch(PointShadowMap0, ivec3(_11713, _11725, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 1u)
                                                    {
                                                        _13389 = texelFetch(PointShadowMap1, ivec3(_11713, _11725, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 2u)
                                                    {
                                                        _13389 = texelFetch(PointShadowMap2, ivec3(_11713, _11725, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13389 = texelFetch(PointShadowMap3, ivec3(_11713, _11725, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13894 = clamp(_11666, 0, _11654 - 1);
                                                int _13899 = clamp(clamp(_11678 + (-1), 0, _11654 - 1) + _11682, _11682, _11686);
                                                float _13956;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 0u)
                                                    {
                                                        _13956 = texelFetch(PointShadowMap0, ivec3(_13894, _13899, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 1u)
                                                    {
                                                        _13956 = texelFetch(PointShadowMap1, ivec3(_13894, _13899, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 2u)
                                                    {
                                                        _13956 = texelFetch(PointShadowMap2, ivec3(_13894, _13899, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13956 = texelFetch(PointShadowMap3, ivec3(_13894, _13899, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13975 = clamp(_11666 + 1, 0, _11654 - 1);
                                                int _13980 = clamp(clamp(_11678 + (-1), 0, _11654 - 1) + _11682, _11682, _11686);
                                                float _14037;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 0u)
                                                    {
                                                        _14037 = texelFetch(PointShadowMap0, ivec3(_13975, _13980, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 1u)
                                                    {
                                                        _14037 = texelFetch(PointShadowMap1, ivec3(_13975, _13980, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 2u)
                                                    {
                                                        _14037 = texelFetch(PointShadowMap2, ivec3(_13975, _13980, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14037 = texelFetch(PointShadowMap3, ivec3(_13975, _13980, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14062 = clamp(_11666 + (-1), 0, _11654 - 1);
                                                int _14067 = clamp(clamp(_11678, 0, _11654 - 1) + _11682, _11682, _11686);
                                                float _14124;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 0u)
                                                    {
                                                        _14124 = texelFetch(PointShadowMap0, ivec3(_14062, _14067, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 1u)
                                                    {
                                                        _14124 = texelFetch(PointShadowMap1, ivec3(_14062, _14067, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 2u)
                                                    {
                                                        _14124 = texelFetch(PointShadowMap2, ivec3(_14062, _14067, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14124 = texelFetch(PointShadowMap3, ivec3(_14062, _14067, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14141 = clamp(_11666, 0, _11654 - 1);
                                                int _14146 = clamp(clamp(_11678, 0, _11654 - 1) + _11682, _11682, _11686);
                                                float _14203;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 0u)
                                                    {
                                                        _14203 = texelFetch(PointShadowMap0, ivec3(_14141, _14146, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 1u)
                                                    {
                                                        _14203 = texelFetch(PointShadowMap1, ivec3(_14141, _14146, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 2u)
                                                    {
                                                        _14203 = texelFetch(PointShadowMap2, ivec3(_14141, _14146, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14203 = texelFetch(PointShadowMap3, ivec3(_14141, _14146, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14220 = clamp(_11666 + 1, 0, _11654 - 1);
                                                int _14225 = clamp(clamp(_11678, 0, _11654 - 1) + _11682, _11682, _11686);
                                                float _14282;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 0u)
                                                    {
                                                        _14282 = texelFetch(PointShadowMap0, ivec3(_14220, _14225, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 1u)
                                                    {
                                                        _14282 = texelFetch(PointShadowMap1, ivec3(_14220, _14225, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 2u)
                                                    {
                                                        _14282 = texelFetch(PointShadowMap2, ivec3(_14220, _14225, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14282 = texelFetch(PointShadowMap3, ivec3(_14220, _14225, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14310 = clamp(_11666 + (-1), 0, _11654 - 1);
                                                int _14315 = clamp(clamp(_11678 + 1, 0, _11654 - 1) + _11682, _11682, _11686);
                                                float _14372;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 0u)
                                                    {
                                                        _14372 = texelFetch(PointShadowMap0, ivec3(_14310, _14315, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 1u)
                                                    {
                                                        _14372 = texelFetch(PointShadowMap1, ivec3(_14310, _14315, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 2u)
                                                    {
                                                        _14372 = texelFetch(PointShadowMap2, ivec3(_14310, _14315, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14372 = texelFetch(PointShadowMap3, ivec3(_14310, _14315, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14389 = clamp(_11666, 0, _11654 - 1);
                                                int _14394 = clamp(clamp(_11678 + 1, 0, _11654 - 1) + _11682, _11682, _11686);
                                                float _14451;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 0u)
                                                    {
                                                        _14451 = texelFetch(PointShadowMap0, ivec3(_14389, _14394, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 1u)
                                                    {
                                                        _14451 = texelFetch(PointShadowMap1, ivec3(_14389, _14394, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 2u)
                                                    {
                                                        _14451 = texelFetch(PointShadowMap2, ivec3(_14389, _14394, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14451 = texelFetch(PointShadowMap3, ivec3(_14389, _14394, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14468 = clamp(_11666 + 1, 0, _11654 - 1);
                                                int _14473 = clamp(clamp(_11678 + 1, 0, _11654 - 1) + _11682, _11682, _11686);
                                                float _14530;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 0u)
                                                    {
                                                        _14530 = texelFetch(PointShadowMap0, ivec3(_14468, _14473, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 1u)
                                                    {
                                                        _14530 = texelFetch(PointShadowMap1, ivec3(_14468, _14473, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5577].shadowIndex == 2u)
                                                    {
                                                        _14530 = texelFetch(PointShadowMap2, ivec3(_14468, _14473, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14530 = texelFetch(PointShadowMap3, ivec3(_14468, _14473, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13393 = ((((((((float(_13389 >= (_11464.w - _11691)) + ((_13956 >= (_11464.w - _11691)) ? 2.0 : 0.0)) + float(_14037 >= (_11464.w - _11691))) + ((_14124 >= (_11464.w - _11691)) ? 2.0 : 0.0)) + ((_14203 >= (_11464.w - _11691)) ? 4.0 : 0.0)) + ((_14282 >= (_11464.w - _11691)) ? 2.0 : 0.0)) + float(_14372 >= (_11464.w - _11691))) + ((_14451 >= (_11464.w - _11691)) ? 2.0 : 0.0)) + float(_14530 >= (_11464.w - _11691))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13394 = _13393;
                                            break;
                                        } while(false);
                                        vec3 _5654 = ((SpotLightsBuffer_1._data[_5577].color * SpotLightsBuffer_1._data[_5577].intensity) * _5627) * (((_5373 > 0.001000000047497451305389404296875) && (_5006 > 0.5)) ? _13394 : 1.0);
                                        vec3 _13414;
                                        if (_5373 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11893 = _5611 + (_13024 * _5379);
                                            float _11896 = dot(_11893, _11893);
                                            vec3 _11902 = _11893 * inversesqrt(_11896);
                                            bvec3 _11904 = bvec3(_11896 > 9.9999999392252902907785028219223e-09);
                                            _13414 = ((((_5654 * _13026) * _5370) * pow(clamp(dot(_5114, -vec3(_11904.x ? _11902.x : _5611.x, _11904.y ? _11902.y : _5611.y, _11904.z ? _11902.z : _5611.z)), 0.0, 1.0), max(_5382, 0.5))) * max(_5373, 0.0)) * exp(-max(_5376, 0.0));
                                        }
                                        else
                                        {
                                            _13414 = vec3(0.0);
                                        }
                                        float _11860 = dot(_13024, _5611);
                                        _13799 = _13350 + (_13414 + ((((_5654 * _13026) * _5370) * ((max(0.0, (_11860 + _5387) / (1.0 + _5387)) - max(0.0, _11860)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13799 = _13350;
                                    }
                                    _13797 = _13799;
                                }
                            }
                            _13489 = _5296 + (_13350 * _5390);
                        }
                        else
                        {
                            _13489 = _5296;
                        }
                        _13488 = _13489;
                    }
                    else
                    {
                        _13488 = _5296;
                    }
                    _13487 = _13488;
                }
                _13486 = _13487;
            }
            else
            {
                vec3 _13490;
                if (((i_sssH.w > 0.5) || ((_4915 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5699 = -_1641.SunLight.direction;
                    bvec3 _5700 = bvec3(_1631.Globals.hasSun != 0u);
                    vec3 _5709 = _1641.SunLight.color * _1641.SunLight.intensity;
                    bvec3 _5710 = bvec3(_1631.Globals.hasSun != 0u);
                    vec3 _13220;
                    do
                    {
                        float _11948 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11948 <= 0.001000000047497451305389404296875)
                        {
                            _13220 = _5296;
                            break;
                        }
                        float _11962 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11981 = clamp(min(clamp((dot(_13024, vec3(_5700.x ? _5699.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5700.y ? _5699.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5700.z ? _5699.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11962) / (1.0 + _11962), 0.0, 1.0), clamp(dot(_5296, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_13026 * vec3(_5710.x ? _5709.x : vec3(1.0).x, _5710.y ? _5709.y : vec3(1.0).y, _5710.z ? _5709.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11962 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11989 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11981 * 2.0));
                        vec3 _11996 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11981 - 0.5) * 2.0));
                        bvec3 _11997 = bvec3(_11981 < 0.5);
                        vec3 _11998 = vec3(_11997.x ? _11989.x : _11996.x, _11997.y ? _11989.y : _11996.y, _11997.z ? _11989.z : _11996.z);
                        _13220 = mix(_5296, _5296 * (_11998 / vec3(max(dot(_11998, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11948));
                        break;
                    } while(false);
                    _13490 = _13220;
                }
                else
                {
                    _13490 = _5296;
                }
                _13486 = _13490;
            }
            _13485 = _13486;
        }
        else
        {
            _13485 = _5296;
        }
        vec3 _5738 = _13485 + i_emissive;
        vec3 _13606;
        if (_4922 == 1)
        {
            _13606 = _13026 + i_emissive;
        }
        else
        {
            vec3 _13607;
            if (_4922 == 2)
            {
                vec3 _5755 = -_1641.SunLight.direction;
                bvec3 _5756 = bvec3(_1631.Globals.hasSun != 0u);
                vec3 _5757 = vec3(_5756.x ? _5755.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5756.y ? _5755.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5756.z ? _5755.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5765 = _1641.SunLight.color * _1641.SunLight.intensity;
                bvec3 _5766 = bvec3(_1631.Globals.hasSun != 0u);
                float _12033 = clamp(dot(_13024, normalize(_5114 + _5757)), 0.0, 1.0);
                float _12051 = ((_12033 * _12033) * (-0.999997437000274658203125)) + 1.0;
                _13607 = _5738 + ((vec3(_5766.x ? _5765.x : vec3(1.0).x, _5766.y ? _5765.y : vec3(1.0).y, _5766.z ? _5765.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _12051) * _12051, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(clamp(1.0 - clamp(dot(_13024, _5114), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_13024, _5757), 0.0, 1.0));
            }
            else
            {
                vec3 _13608;
                if (_4922 == 3)
                {
                    vec3 _12073 = reflect(-_5114, _13024);
                    vec3 _12104 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12073.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _12113 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12073.y * (-2.5), 0.0, 1.0)));
                    bvec3 _12114 = bvec3(_12073.y >= 0.0);
                    vec3 _12122 = mix(vec3(0.07999999821186065673828125), _13026, vec3(0.85000002384185791015625));
                    _13608 = (_5738 * 0.3499999940395355224609375) + ((vec3(_12114.x ? _12104.x : _12113.x, _12114.y ? _12104.y : _12113.y, _12114.z ? _12104.z : _12113.z) * (_12122 + ((vec3(1.0) - _12122) * pow(clamp(1.0 - clamp(dot(_13024, _5114), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_5143 * 0.75)));
                }
                else
                {
                    vec3 _13609;
                    if (_4922 == 4)
                    {
                        _13609 = (_13026 * (0.3499999940395355224609375 + (pow(clamp(1.0 - clamp(dot(_13024, _5114), 0.0, 1.0), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13610;
                        if (_4922 == 5)
                        {
                            vec3 _5810 = -_1641.SunLight.direction;
                            bvec3 _5811 = bvec3(_1631.Globals.hasSun != 0u);
                            vec3 _5812 = vec3(_5811.x ? _5810.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5811.y ? _5810.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5811.z ? _5810.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5820 = _1641.SunLight.color * _1641.SunLight.intensity;
                            bvec3 _5821 = bvec3(_1631.Globals.hasSun != 0u);
                            vec3 _5822 = vec3(_5821.x ? _5820.x : vec3(1.0).x, _5821.y ? _5820.y : vec3(1.0).y, _5821.z ? _5820.z : vec3(1.0).z);
                            float _12177 = dot(_13024, _5812);
                            _13610 = ((((_13026 * _5822) * ((_12177 > 0.550000011920928955078125) ? 1.0 : ((_12177 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5822 * ((step(0.959999978542327880859375, clamp(dot(_13024, normalize(_5114 + _5812)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_13024, _5114), 0.0, 1.0)) * 0.25)))) * _6221) + i_emissive;
                        }
                        else
                        {
                            vec3 _13611;
                            if (_4922 == 6)
                            {
                                vec3 _12226 = _13026 * 2.2000000476837158203125;
                                bvec3 _12227 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13611 = vec3(_12227.x ? i_emissive.x : _12226.x, _12227.y ? i_emissive.y : _12226.y, _12227.z ? i_emissive.z : _12226.z);
                            }
                            else
                            {
                                _13611 = _5738;
                            }
                            _13610 = _13611;
                        }
                        _13609 = _13610;
                    }
                    _13608 = _13609;
                }
                _13607 = _13608;
            }
            _13606 = _13607;
        }
        float _13623;
        if ((_4915 & 8388608u) != 0u)
        {
            _13623 = i_baseColor.w * _13022;
        }
        else
        {
            _13623 = i_baseColor.w;
        }
        vec3 _13621;
        if (_4927 > 0.0040000001899898052215576171875)
        {
            vec3 _5865 = -_1641.SunLight.direction;
            bvec3 _5866 = bvec3(_1631.Globals.hasSun != 0u);
            vec3 _5867 = vec3(_5866.x ? _5865.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5866.y ? _5865.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5866.z ? _5865.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5875 = _1641.SunLight.color * _1641.SunLight.intensity;
            bvec3 _5876 = bvec3(_1631.Globals.hasSun != 0u);
            float _12248 = clamp(dot(_13024, normalize(_5114 + _5867)), 0.0, 1.0);
            float _12266 = ((_12248 * _12248) * (-0.999997437000274658203125)) + 1.0;
            vec3 _12288 = reflect(-_5114, _13024);
            vec3 _12319 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12288.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12328 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12288.y * (-2.5), 0.0, 1.0)));
            bvec3 _12329 = bvec3(_12288.y >= 0.0);
            _13621 = _13606 + ((((vec3(_5876.x ? _5875.x : vec3(1.0).x, _5876.y ? _5875.y : vec3(1.0).y, _5876.z ? _5875.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _12266) * _12266, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(clamp(1.0 - clamp(dot(_13024, _5114), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_13024, _5867), 0.0, 1.0)) + ((((vec3(_12329.x ? _12319.x : _12328.x, _12329.y ? _12319.y : _12328.y, _12329.z ? _12319.z : _12328.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_13024, _5114), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(clamp(1.0 - _5154, 0.0, 1.0), 5.0)))) * 0.550000011920928955078125)) * _4927);
        }
        else
        {
            _13621 = _13606;
        }
        vec3 _13624;
        float _13634;
        if (_4932 > 0.0040000001899898052215576171875)
        {
            float _5913 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(clamp(1.0 - _5154, 0.0, 1.0), 5.0));
            vec3 _12359 = reflect(-_5114, _13024);
            vec3 _12390 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12359.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12399 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12359.y * (-2.5), 0.0, 1.0)));
            bvec3 _12400 = bvec3(_12359.y >= 0.0);
            vec3 _12408 = mix(vec3(0.07999999821186065673828125), mix(_13026, vec3(1.0), vec3(_5913)), vec3(0.85000002384185791015625));
            _13634 = mix(_13623, clamp((_5913 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4932);
            _13624 = mix(_13621, (((vec3(_12400.x ? _12390.x : _12399.x, _12400.y ? _12390.y : _12399.y, _12400.z ? _12390.z : _12399.z) * (_12408 + ((vec3(1.0) - _12408) * pow(clamp(1.0 - clamp(dot(_13024, _5114), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_5143 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13621 * 0.3499999940395355224609375), vec3(_4932));
        }
        else
        {
            _13634 = _13623;
            _13624 = _13621;
        }
        vec3 _13626;
        if (i_fogParams.z > 0.0)
        {
            _13626 = mix(_13624, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13626 = _13624;
        }
        vec3 _13628;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13627;
            if (_1631.Globals.hasSun != 0u)
            {
                _13627 = mix(i_aerialColor.xyz, _1641.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_5114, -_1641.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13627 = i_aerialColor.xyz;
            }
            _13628 = mix(_13626, _13627, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13628 = _13626;
        }
        if (_4922 == 1)
        {
            vec3 _12437 = clamp(_13628, vec3(0.0), vec3(1.0));
            _13637 = vec4(mix(pow((_12437 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12437 * vec3(0.077399380505084991455078125), step(_12437, vec3(0.040449999272823333740234375))), _13634);
            break;
        }
        uint _6059 = (_1631.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13630;
        do
        {
            if (_6059 == 1u)
            {
                vec3 _12482 = max(_13628, vec3(0.0));
                vec3 _12500 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12482), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12482), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12482)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12527 = _12500 * _12500;
                vec3 _12530 = _12527 * _12527;
                vec3 _12555 = (((((((_12530 * 15.5) * _12527) - ((_12530 * 40.1399993896484375) * _12500)) + (_12530 * 31.95999908447265625)) - ((_12527 * 6.868000030517578125) * _12500)) + (_12527 * 0.4298000037670135498046875)) + (_12500 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12513 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12555), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12555), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12555)), vec3(0.0), vec3(1.0));
                _13630 = mix(vec3(0.0), pow(max(_12513, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12513));
                break;
            }
            if (_6059 == 2u)
            {
                vec3 _13629;
                do
                {
                    vec3 _12568 = max(_13628, vec3(0.0));
                    vec3 _12558 = _12568;
                    float _12576 = min(_12558.x, min(_12558.y, _12558.z));
                    _12558 = _12568 - vec3((_12576 < 0.07999999821186065673828125) ? (_12576 - ((6.25 * _12576) * _12576)) : 0.039999999105930328369140625);
                    float _12591 = _12558.x;
                    float _12593 = _12558.y;
                    float _12595 = _12558.z;
                    float _12597 = max(_12591, max(_12593, _12595));
                    if (_12597 < 0.7599999904632568359375)
                    {
                        _13629 = _12558;
                        break;
                    }
                    float _12607 = 1.0 - (0.057599999010562896728515625 / (_12597 + (-0.519999980926513671875)));
                    vec3 _12611 = _12558;
                    vec3 _12612 = _12611 * (_12607 / _12597);
                    _12558 = _12612;
                    _13629 = mix(_12612, vec3(_12607), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12597 - _12607)) + 1.0))));
                    break;
                } while(false);
                _13630 = _13629;
                break;
            }
            _13630 = clamp((_13628 * ((_13628 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13628 * ((_13628 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13637 = vec4(_13630, _13634);
        break;
    } while(false);
    _entryPointOutput = _13637;
}

