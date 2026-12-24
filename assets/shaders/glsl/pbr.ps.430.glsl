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
    vec4 _13292;
    do
    {
        vec2 _4735 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4738 = dFdx(i_worldPos);
        vec3 _4741 = dFdy(i_worldPos);
        vec2 _4743 = dFdx(_4735);
        vec2 _4477 = _4743;
        vec2 _4745 = dFdy(_4735);
        vec2 _4478 = _4745;
        uint _4752 = uint(max(i_texInfo.z, 0.0));
        int _4759 = int((_4752 >> 1u) & 15u);
        float _4764 = float((_4752 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4769 = float((_4752 >> 12u) & 127u) * 0.0078740157186985015869140625;
        float _12678;
        vec3 _12681;
        if ((_4752 & 1u) != 0u)
        {
            vec4 _4791 = textureGrad(AlbedoMap, _4735, _4743, _4745);
            vec4 _4490 = _4791;
            _12681 = i_baseColor.xyz * _4791.xyz;
            _12678 = _4490.w;
        }
        else
        {
            _12681 = i_baseColor.xyz;
            _12678 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12678) < i_normalInfo.y))
        {
            discard;
        }
        uint _4821 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4824 = float(_4821 & 1u);
        uint _4827 = (_4821 >> 1u) & 63u;
        vec3 _4830 = normalize(i_normal);
        vec3 _12679;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _4841 = textureGrad(NormalMap, _4735, _4743, _4745);
            vec4 _4497 = _4841;
            vec2 _4846 = (_4841.xy * 2.0) - vec2(1.0);
            vec2 _4498 = _4846;
            vec3 _4500 = vec3(_4498.x, -_4498.y, (_4497.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4846, _4846))) : ((_4497.z * 2.0) - 1.0));
            vec3 _4870 = cross(_4741, _4830);
            vec3 _4873 = cross(_4830, _4738);
            vec3 _4882 = (_4870 * _4477.x) + (_4873 * _4478.x);
            vec3 _4891 = (_4870 * _4477.y) + (_4873 * _4478.y);
            float _4900 = inversesqrt(max(max(dot(_4882, _4882), dot(_4891, _4891)), 9.9999999600419720025001879548654e-13));
            _12679 = normalize(mix(_4830, normalize(((_4882 * (_4500.x * _4900)) + (_4891 * (_4500.y * _4900))) + (_4830 * _4500.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12679 = _4830;
        }
        vec3 _4932 = normalize(i_toCam);
        vec3 _4939 = dFdx(_12679);
        vec3 _4941 = dFdy(_12679);
        float _4961 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4939, _4939) + dot(_4941, _4941))), 0.0, 1.0)), 0.04500000178813934326171875);
        uvec2 _5887 = uvec2(textureSize(AoMap, 0));
        vec4 _5925 = texelFetch(AoMap, ivec3(min(ivec2(gl_FragCoord.xy), (ivec2(int(_5887.x), int(_5887.y)) - ivec2(1))), 0).xy, 0);
        float _5926 = _5925.x;
        float _4972 = max(dot(_12679, _4932), 9.9999997473787516355514526367188e-05);
        vec3 _4976 = mix(vec3(0.039999999105930328369140625), _12681, vec3(i_material.x));
        vec2 _5943 = (clamp(vec2(clamp(_4972, 0.0, 1.0), clamp(_4961, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _5945 = ivec2(_5943);
        ivec2 _5929 = _5945;
        ivec2 _5949 = min((_5945 + ivec2(1)), ivec2(31));
        ivec2 _5930 = _5949;
        vec2 _5931 = _5943 - vec2(_5945);
        vec2 _4515 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_5945, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5930.x, _5929.y, 0).xy, 0).xy), vec2(_5931.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_5929.x, _5930.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5949, 0).xy, 0).xy), vec2(_5931.x)), vec2(_5931.y));
        vec3 _4988 = (_4976 * _4515.x) + vec3(_4515.y);
        float _4996 = 1.0 - clamp(_4515.x + _4515.y, 0.0, 1.0);
        vec3 _5003 = _4976 + ((vec3(1.0) - _4976) * vec3(0.0476190485060214996337890625));
        vec3 _5018 = _4988 + (((_4988 * _5003) * _4996) / max(vec3(1.0) - (_5003 * _4996), vec3(9.9999997473787516355514526367188e-05)));
        float _6036 = _4961 * _4961;
        float _6039 = clamp(1.0 - _6036, 0.0, 1.0);
        vec4 _5060 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4527 = _5060;
        vec3 _4529 = _12679;
        vec3 _6130 = (((((((_1891.Ibl.sh[0].xyz + (_1891.Ibl.sh[1].xyz * _4529.y)) + (_1891.Ibl.sh[2].xyz * _4529.z)) + (_1891.Ibl.sh[3].xyz * _4529.x)) + (_1891.Ibl.sh[4].xyz * (_4529.x * _4529.y))) + (_1891.Ibl.sh[5].xyz * (_4529.y * _4529.z))) + (_1891.Ibl.sh[6].xyz * (((3.0 * _4529.z) * _4529.z) - 1.0))) + (_1891.Ibl.sh[7].xyz * (_4529.x * _4529.z))) + (_1891.Ibl.sh[8].xyz * ((_4529.x * _4529.x) - (_4529.y * _4529.y)));
        vec3 _4531 = normalize(mix(_12679, (_12679 * (2.0 * dot(_12679, _4932))) - _4932, vec3(_6039 * (sqrt(_6039) + _6036))));
        vec3 _6217 = (((((((_1891.Ibl.sh[0].xyz + (_1891.Ibl.sh[1].xyz * _4531.y)) + (_1891.Ibl.sh[2].xyz * _4531.z)) + (_1891.Ibl.sh[3].xyz * _4531.x)) + (_1891.Ibl.sh[4].xyz * (_4531.x * _4531.y))) + (_1891.Ibl.sh[5].xyz * (_4531.y * _4531.z))) + (_1891.Ibl.sh[6].xyz * (((3.0 * _4531.z) * _4531.z) - 1.0))) + (_1891.Ibl.sh[7].xyz * (_4531.x * _4531.z))) + (_1891.Ibl.sh[8].xyz * ((_4531.x * _4531.x) - (_4531.y * _4531.y)));
        vec3 _12790;
        if (_1611.Globals.hasSun != 0u)
        {
            vec3 _12682;
            do
            {
                float _6509 = clamp(dot(_12679, -_1621.SunLight.direction), 0.0, 1.0);
                if (_6509 <= 0.0)
                {
                    _12682 = vec3(0.0);
                    break;
                }
                vec3 _6518 = normalize(_4932 - _1621.SunLight.direction);
                float _6524 = max(dot(_12679, _4932), 9.9999997473787516355514526367188e-05);
                float _6529 = clamp(dot(_12679, _6518), 0.0, 1.0);
                vec3 _6540 = mix(vec3(0.039999999105930328369140625), _12681, vec3(i_material.x));
                float _6584 = clamp(1.0 - clamp(dot(_4932, _6518), 0.0, 1.0), 0.0, 1.0);
                float _6587 = _6584 * _6584;
                vec3 _6598 = _6540 + ((vec3(1.0) - _6540) * ((_6587 * _6587) * _6584));
                float _6606 = max(_4961, 0.04500000178813934326171875);
                float _6609 = _6606 * _6606;
                float _6612 = _6609 * _6609;
                float _6620 = max(((_6529 * _6529) * (_6612 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6634 = max(_4961, 0.04500000178813934326171875);
                float _6641 = ((_6634 * _6634) * _6634) * _6634;
                _12682 = ((((((vec3(1.0) - _6598) * (1.0 - i_material.x)) * _12681) * vec3(0.3183098733425140380859375)) + (_6598 * ((_6612 / ((3.1415927410125732421875 * _6620) * _6620)) * (0.5 / max((_6509 * sqrt(((_6524 * _6524) * (1.0 - _6641)) + _6641)) + (_6524 * sqrt(((_6509 * _6509) * (1.0 - _6641)) + _6641)), 9.9999997473787516355514526367188e-06))))) * (_1621.SunLight.color * _1621.SunLight.intensity)) * _6509;
                break;
            } while(false);
            vec3 _12761;
            if ((_4824 > 0.5) && any(greaterThan(_12682, vec3(0.0))))
            {
                float _12736;
                do
                {
                    if (i_sunFromRt > 1.5)
                    {
                        _12736 = 1.0;
                        break;
                    }
                    if (i_sunFromRt > 0.5)
                    {
                        _12736 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12735;
                    do
                    {
                        uint _12683;
                        _12683 = 0u;
                        uint _6736;
                        for (; (_12683 < _775.Csm.cascadeCount) && (i_viewDepth > _775.Csm.cascades[_12683].splitFar); _12683 = _6736)
                        {
                            _6736 = _12683 + uint(1);
                        }
                        if (_12683 >= _775.Csm.cascadeCount)
                        {
                            _12735 = 1.0;
                            break;
                        }
                        float _12703;
                        do
                        {
                            vec4 _6870 = vec4(i_worldPos + (_12679 * (_775.Csm.normalBias * _775.Csm.cascades[_12683].texelWorldSize)), 1.0) * _775.Csm.cascades[_12683].viewProj;
                            vec3 _6811 = _6870.xyz;
                            if (any(greaterThan(abs(_6870.xy), vec2(1.0))) || (_6811.z > 1.0))
                            {
                                _12703 = 1.0;
                                break;
                            }
                            float _6890 = _6811.z - (_775.Csm.depthBias / _775.Csm.cascades[_12683].depthRange);
                            vec2 _6903 = vec2((_6811.x * 0.5) + 0.5, 0.5 - (_6811.y * 0.5)) * _775.Csm.shadowMapSize;
                            int _6906 = int(_775.Csm.shadowMapSize) - 1;
                            vec2 _6909 = _6903 - vec2(0.5);
                            float _12694;
                            if (_775.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6917 = floor(_6903);
                                vec2 _6819 = _6909 - _6917;
                                float _6820[3] = float[]((0.5 * (0.5 - _6819.x)) * (0.5 - _6819.x), 0.75 - (_6819.x * _6819.x), (0.5 * (0.5 + _6819.x)) * (0.5 + _6819.x));
                                float _6821[3] = float[]((0.5 * (0.5 - _6819.y)) * (0.5 - _6819.y), 0.75 - (_6819.y * _6819.y), (0.5 * (0.5 + _6819.y)) * (0.5 + _6819.y));
                                ivec2 _6987 = clamp(ivec2(_6917) + ivec2(-1), ivec2(0), ivec2(_6906));
                                float _12699;
                                do
                                {
                                    if (_12683 == 0u)
                                    {
                                        _12699 = texelFetch(CsmMap0, ivec3(_6987, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 1u)
                                    {
                                        _12699 = texelFetch(CsmMap1, ivec3(_6987, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 2u)
                                    {
                                        _12699 = texelFetch(CsmMap2, ivec3(_6987, 0).xy, 0).x;
                                        break;
                                    }
                                    _12699 = texelFetch(CsmMap3, ivec3(_6987, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18927 = clamp(ivec2(_6917) + ivec2(0, -1), ivec2(0), ivec2(_6906));
                                float _18988;
                                do
                                {
                                    if (_12683 == 0u)
                                    {
                                        _18988 = texelFetch(CsmMap0, ivec3(_18927, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 1u)
                                    {
                                        _18988 = texelFetch(CsmMap1, ivec3(_18927, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 2u)
                                    {
                                        _18988 = texelFetch(CsmMap2, ivec3(_18927, 0).xy, 0).x;
                                        break;
                                    }
                                    _18988 = texelFetch(CsmMap3, ivec3(_18927, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19007 = clamp(ivec2(_6917) + ivec2(1, -1), ivec2(0), ivec2(_6906));
                                float _19068;
                                do
                                {
                                    if (_12683 == 0u)
                                    {
                                        _19068 = texelFetch(CsmMap0, ivec3(_19007, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 1u)
                                    {
                                        _19068 = texelFetch(CsmMap1, ivec3(_19007, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 2u)
                                    {
                                        _19068 = texelFetch(CsmMap2, ivec3(_19007, 0).xy, 0).x;
                                        break;
                                    }
                                    _19068 = texelFetch(CsmMap3, ivec3(_19007, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19091 = clamp(ivec2(_6917) + ivec2(-1, 0), ivec2(0), ivec2(_6906));
                                float _19152;
                                do
                                {
                                    if (_12683 == 0u)
                                    {
                                        _19152 = texelFetch(CsmMap0, ivec3(_19091, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 1u)
                                    {
                                        _19152 = texelFetch(CsmMap1, ivec3(_19091, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 2u)
                                    {
                                        _19152 = texelFetch(CsmMap2, ivec3(_19091, 0).xy, 0).x;
                                        break;
                                    }
                                    _19152 = texelFetch(CsmMap3, ivec3(_19091, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19169 = clamp(ivec2(_6917), ivec2(0), ivec2(_6906));
                                float _19230;
                                do
                                {
                                    if (_12683 == 0u)
                                    {
                                        _19230 = texelFetch(CsmMap0, ivec3(_19169, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 1u)
                                    {
                                        _19230 = texelFetch(CsmMap1, ivec3(_19169, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 2u)
                                    {
                                        _19230 = texelFetch(CsmMap2, ivec3(_19169, 0).xy, 0).x;
                                        break;
                                    }
                                    _19230 = texelFetch(CsmMap3, ivec3(_19169, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19247 = clamp(ivec2(_6917) + ivec2(1, 0), ivec2(0), ivec2(_6906));
                                float _19308;
                                do
                                {
                                    if (_12683 == 0u)
                                    {
                                        _19308 = texelFetch(CsmMap0, ivec3(_19247, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 1u)
                                    {
                                        _19308 = texelFetch(CsmMap1, ivec3(_19247, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 2u)
                                    {
                                        _19308 = texelFetch(CsmMap2, ivec3(_19247, 0).xy, 0).x;
                                        break;
                                    }
                                    _19308 = texelFetch(CsmMap3, ivec3(_19247, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19334 = clamp(ivec2(_6917) + ivec2(-1, 1), ivec2(0), ivec2(_6906));
                                float _19395;
                                do
                                {
                                    if (_12683 == 0u)
                                    {
                                        _19395 = texelFetch(CsmMap0, ivec3(_19334, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 1u)
                                    {
                                        _19395 = texelFetch(CsmMap1, ivec3(_19334, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 2u)
                                    {
                                        _19395 = texelFetch(CsmMap2, ivec3(_19334, 0).xy, 0).x;
                                        break;
                                    }
                                    _19395 = texelFetch(CsmMap3, ivec3(_19334, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19412 = clamp(ivec2(_6917) + ivec2(0, 1), ivec2(0), ivec2(_6906));
                                float _19473;
                                do
                                {
                                    if (_12683 == 0u)
                                    {
                                        _19473 = texelFetch(CsmMap0, ivec3(_19412, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 1u)
                                    {
                                        _19473 = texelFetch(CsmMap1, ivec3(_19412, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 2u)
                                    {
                                        _19473 = texelFetch(CsmMap2, ivec3(_19412, 0).xy, 0).x;
                                        break;
                                    }
                                    _19473 = texelFetch(CsmMap3, ivec3(_19412, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19490 = clamp(ivec2(_6917) + ivec2(1), ivec2(0), ivec2(_6906));
                                float _19551;
                                do
                                {
                                    if (_12683 == 0u)
                                    {
                                        _19551 = texelFetch(CsmMap0, ivec3(_19490, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 1u)
                                    {
                                        _19551 = texelFetch(CsmMap1, ivec3(_19490, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12683 == 2u)
                                    {
                                        _19551 = texelFetch(CsmMap2, ivec3(_19490, 0).xy, 0).x;
                                        break;
                                    }
                                    _19551 = texelFetch(CsmMap3, ivec3(_19490, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19555 = (((((((((_6820[0] * _6821[0]) * float(_6890 <= _12699)) + ((_6820[1] * _6821[0]) * float(_6890 <= _18988))) + ((_6820[2] * _6821[0]) * float(_6890 <= _19068))) + ((_6820[0] * _6821[1]) * float(_6890 <= _19152))) + ((_6820[1] * _6821[1]) * float(_6890 <= _19230))) + ((_6820[2] * _6821[1]) * float(_6890 <= _19308))) + ((_6820[0] * _6821[2]) * float(_6890 <= _19395))) + ((_6820[1] * _6821[2]) * float(_6890 <= _19473))) + ((_6820[2] * _6821[2]) * float(_6890 <= _19551));
                                _12694 = _19555;
                            }
                            else
                            {
                                float _12696;
                                if (_775.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _7018 = floor(_6909);
                                    vec2 _6828 = _6909 - _7018;
                                    ivec2 _7040 = clamp(ivec2(_7018), ivec2(0), ivec2(_6906));
                                    float _12688;
                                    do
                                    {
                                        if (_12683 == 0u)
                                        {
                                            _12688 = texelFetch(CsmMap0, ivec3(_7040, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 1u)
                                        {
                                            _12688 = texelFetch(CsmMap1, ivec3(_7040, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 2u)
                                        {
                                            _12688 = texelFetch(CsmMap2, ivec3(_7040, 0).xy, 0).x;
                                            break;
                                        }
                                        _12688 = texelFetch(CsmMap3, ivec3(_7040, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19571 = clamp(ivec2(_7018) + ivec2(1, 0), ivec2(0), ivec2(_6906));
                                    float _19642;
                                    do
                                    {
                                        if (_12683 == 0u)
                                        {
                                            _19642 = texelFetch(CsmMap0, ivec3(_19571, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 1u)
                                        {
                                            _19642 = texelFetch(CsmMap1, ivec3(_19571, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 2u)
                                        {
                                            _19642 = texelFetch(CsmMap2, ivec3(_19571, 0).xy, 0).x;
                                            break;
                                        }
                                        _19642 = texelFetch(CsmMap3, ivec3(_19571, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19663 = clamp(ivec2(_7018) + ivec2(0, 1), ivec2(0), ivec2(_6906));
                                    float _19734;
                                    do
                                    {
                                        if (_12683 == 0u)
                                        {
                                            _19734 = texelFetch(CsmMap0, ivec3(_19663, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 1u)
                                        {
                                            _19734 = texelFetch(CsmMap1, ivec3(_19663, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 2u)
                                        {
                                            _19734 = texelFetch(CsmMap2, ivec3(_19663, 0).xy, 0).x;
                                            break;
                                        }
                                        _19734 = texelFetch(CsmMap3, ivec3(_19663, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19749 = clamp(ivec2(_7018) + ivec2(1), ivec2(0), ivec2(_6906));
                                    float _19820;
                                    do
                                    {
                                        if (_12683 == 0u)
                                        {
                                            _19820 = texelFetch(CsmMap0, ivec3(_19749, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 1u)
                                        {
                                            _19820 = texelFetch(CsmMap1, ivec3(_19749, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 2u)
                                        {
                                            _19820 = texelFetch(CsmMap2, ivec3(_19749, 0).xy, 0).x;
                                            break;
                                        }
                                        _19820 = texelFetch(CsmMap3, ivec3(_19749, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12696 = (((((1.0 - _6828.x) * (1.0 - _6828.y)) * float(_6890 <= _12688)) + ((_6828.x * (1.0 - _6828.y)) * float(_6890 <= _19642))) + (((1.0 - _6828.x) * _6828.y) * float(_6890 <= _19734))) + ((_6828.x * _6828.y) * float(_6890 <= _19820));
                                }
                                else
                                {
                                    ivec2 _7082 = clamp(ivec2(floor(_6903)), ivec2(0), ivec2(_6906));
                                    float _12684;
                                    do
                                    {
                                        if (_12683 == 0u)
                                        {
                                            _12684 = texelFetch(CsmMap0, ivec3(_7082, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 1u)
                                        {
                                            _12684 = texelFetch(CsmMap1, ivec3(_7082, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12683 == 2u)
                                        {
                                            _12684 = texelFetch(CsmMap2, ivec3(_7082, 0).xy, 0).x;
                                            break;
                                        }
                                        _12684 = texelFetch(CsmMap3, ivec3(_7082, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12696 = float(_6890 <= _12684);
                                }
                                _12694 = _12696;
                            }
                            _12703 = _12694;
                            break;
                        } while(false);
                        float _6769 = _775.Csm.blendFraction * (_775.Csm.cascades[_12683].splitFar - _775.Csm.cascades[_12683].splitNear);
                        float _12734;
                        if ((((_12683 + 1u) < _775.Csm.cascadeCount) && (_6769 > 0.0)) && (i_viewDepth > (_775.Csm.cascades[_12683].splitFar - _6769)))
                        {
                            uint _6797 = _12683 + 1u;
                            float _12733;
                            do
                            {
                                vec4 _7370 = vec4(i_worldPos + (_12679 * (_775.Csm.normalBias * _775.Csm.cascades[_6797].texelWorldSize)), 1.0) * _775.Csm.cascades[_6797].viewProj;
                                vec3 _7311 = _7370.xyz;
                                if (any(greaterThan(abs(_7370.xy), vec2(1.0))) || (_7311.z > 1.0))
                                {
                                    _12733 = 1.0;
                                    break;
                                }
                                float _7390 = _7311.z - (_775.Csm.depthBias / _775.Csm.cascades[_6797].depthRange);
                                vec2 _7403 = vec2((_7311.x * 0.5) + 0.5, 0.5 - (_7311.y * 0.5)) * _775.Csm.shadowMapSize;
                                int _7406 = int(_775.Csm.shadowMapSize) - 1;
                                vec2 _7409 = _7403 - vec2(0.5);
                                float _12724;
                                if (_775.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7417 = floor(_7403);
                                    vec2 _7319 = _7409 - _7417;
                                    float _7320[3] = float[]((0.5 * (0.5 - _7319.x)) * (0.5 - _7319.x), 0.75 - (_7319.x * _7319.x), (0.5 * (0.5 + _7319.x)) * (0.5 + _7319.x));
                                    float _7321[3] = float[]((0.5 * (0.5 - _7319.y)) * (0.5 - _7319.y), 0.75 - (_7319.y * _7319.y), (0.5 * (0.5 + _7319.y)) * (0.5 + _7319.y));
                                    ivec2 _7487 = clamp(ivec2(_7417) + ivec2(-1), ivec2(0), ivec2(_7406));
                                    float _12729;
                                    do
                                    {
                                        if (_6797 == 0u)
                                        {
                                            _12729 = texelFetch(CsmMap0, ivec3(_7487, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 1u)
                                        {
                                            _12729 = texelFetch(CsmMap1, ivec3(_7487, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 2u)
                                        {
                                            _12729 = texelFetch(CsmMap2, ivec3(_7487, 0).xy, 0).x;
                                            break;
                                        }
                                        _12729 = texelFetch(CsmMap3, ivec3(_7487, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18012 = clamp(ivec2(_7417) + ivec2(0, -1), ivec2(0), ivec2(_7406));
                                    float _18073;
                                    do
                                    {
                                        if (_6797 == 0u)
                                        {
                                            _18073 = texelFetch(CsmMap0, ivec3(_18012, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 1u)
                                        {
                                            _18073 = texelFetch(CsmMap1, ivec3(_18012, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 2u)
                                        {
                                            _18073 = texelFetch(CsmMap2, ivec3(_18012, 0).xy, 0).x;
                                            break;
                                        }
                                        _18073 = texelFetch(CsmMap3, ivec3(_18012, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18092 = clamp(ivec2(_7417) + ivec2(1, -1), ivec2(0), ivec2(_7406));
                                    float _18153;
                                    do
                                    {
                                        if (_6797 == 0u)
                                        {
                                            _18153 = texelFetch(CsmMap0, ivec3(_18092, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 1u)
                                        {
                                            _18153 = texelFetch(CsmMap1, ivec3(_18092, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 2u)
                                        {
                                            _18153 = texelFetch(CsmMap2, ivec3(_18092, 0).xy, 0).x;
                                            break;
                                        }
                                        _18153 = texelFetch(CsmMap3, ivec3(_18092, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18176 = clamp(ivec2(_7417) + ivec2(-1, 0), ivec2(0), ivec2(_7406));
                                    float _18237;
                                    do
                                    {
                                        if (_6797 == 0u)
                                        {
                                            _18237 = texelFetch(CsmMap0, ivec3(_18176, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 1u)
                                        {
                                            _18237 = texelFetch(CsmMap1, ivec3(_18176, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 2u)
                                        {
                                            _18237 = texelFetch(CsmMap2, ivec3(_18176, 0).xy, 0).x;
                                            break;
                                        }
                                        _18237 = texelFetch(CsmMap3, ivec3(_18176, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18254 = clamp(ivec2(_7417), ivec2(0), ivec2(_7406));
                                    float _18315;
                                    do
                                    {
                                        if (_6797 == 0u)
                                        {
                                            _18315 = texelFetch(CsmMap0, ivec3(_18254, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 1u)
                                        {
                                            _18315 = texelFetch(CsmMap1, ivec3(_18254, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 2u)
                                        {
                                            _18315 = texelFetch(CsmMap2, ivec3(_18254, 0).xy, 0).x;
                                            break;
                                        }
                                        _18315 = texelFetch(CsmMap3, ivec3(_18254, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18332 = clamp(ivec2(_7417) + ivec2(1, 0), ivec2(0), ivec2(_7406));
                                    float _18393;
                                    do
                                    {
                                        if (_6797 == 0u)
                                        {
                                            _18393 = texelFetch(CsmMap0, ivec3(_18332, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 1u)
                                        {
                                            _18393 = texelFetch(CsmMap1, ivec3(_18332, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 2u)
                                        {
                                            _18393 = texelFetch(CsmMap2, ivec3(_18332, 0).xy, 0).x;
                                            break;
                                        }
                                        _18393 = texelFetch(CsmMap3, ivec3(_18332, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18419 = clamp(ivec2(_7417) + ivec2(-1, 1), ivec2(0), ivec2(_7406));
                                    float _18480;
                                    do
                                    {
                                        if (_6797 == 0u)
                                        {
                                            _18480 = texelFetch(CsmMap0, ivec3(_18419, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 1u)
                                        {
                                            _18480 = texelFetch(CsmMap1, ivec3(_18419, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 2u)
                                        {
                                            _18480 = texelFetch(CsmMap2, ivec3(_18419, 0).xy, 0).x;
                                            break;
                                        }
                                        _18480 = texelFetch(CsmMap3, ivec3(_18419, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18497 = clamp(ivec2(_7417) + ivec2(0, 1), ivec2(0), ivec2(_7406));
                                    float _18558;
                                    do
                                    {
                                        if (_6797 == 0u)
                                        {
                                            _18558 = texelFetch(CsmMap0, ivec3(_18497, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 1u)
                                        {
                                            _18558 = texelFetch(CsmMap1, ivec3(_18497, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 2u)
                                        {
                                            _18558 = texelFetch(CsmMap2, ivec3(_18497, 0).xy, 0).x;
                                            break;
                                        }
                                        _18558 = texelFetch(CsmMap3, ivec3(_18497, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18575 = clamp(ivec2(_7417) + ivec2(1), ivec2(0), ivec2(_7406));
                                    float _18636;
                                    do
                                    {
                                        if (_6797 == 0u)
                                        {
                                            _18636 = texelFetch(CsmMap0, ivec3(_18575, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 1u)
                                        {
                                            _18636 = texelFetch(CsmMap1, ivec3(_18575, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6797 == 2u)
                                        {
                                            _18636 = texelFetch(CsmMap2, ivec3(_18575, 0).xy, 0).x;
                                            break;
                                        }
                                        _18636 = texelFetch(CsmMap3, ivec3(_18575, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18640 = (((((((((_7320[0] * _7321[0]) * float(_7390 <= _12729)) + ((_7320[1] * _7321[0]) * float(_7390 <= _18073))) + ((_7320[2] * _7321[0]) * float(_7390 <= _18153))) + ((_7320[0] * _7321[1]) * float(_7390 <= _18237))) + ((_7320[1] * _7321[1]) * float(_7390 <= _18315))) + ((_7320[2] * _7321[1]) * float(_7390 <= _18393))) + ((_7320[0] * _7321[2]) * float(_7390 <= _18480))) + ((_7320[1] * _7321[2]) * float(_7390 <= _18558))) + ((_7320[2] * _7321[2]) * float(_7390 <= _18636));
                                    _12724 = _18640;
                                }
                                else
                                {
                                    float _12726;
                                    if (_775.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7518 = floor(_7409);
                                        vec2 _7328 = _7409 - _7518;
                                        ivec2 _7540 = clamp(ivec2(_7518), ivec2(0), ivec2(_7406));
                                        float _12718;
                                        do
                                        {
                                            if (_6797 == 0u)
                                            {
                                                _12718 = texelFetch(CsmMap0, ivec3(_7540, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 1u)
                                            {
                                                _12718 = texelFetch(CsmMap1, ivec3(_7540, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 2u)
                                            {
                                                _12718 = texelFetch(CsmMap2, ivec3(_7540, 0).xy, 0).x;
                                                break;
                                            }
                                            _12718 = texelFetch(CsmMap3, ivec3(_7540, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18656 = clamp(ivec2(_7518) + ivec2(1, 0), ivec2(0), ivec2(_7406));
                                        float _18727;
                                        do
                                        {
                                            if (_6797 == 0u)
                                            {
                                                _18727 = texelFetch(CsmMap0, ivec3(_18656, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 1u)
                                            {
                                                _18727 = texelFetch(CsmMap1, ivec3(_18656, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 2u)
                                            {
                                                _18727 = texelFetch(CsmMap2, ivec3(_18656, 0).xy, 0).x;
                                                break;
                                            }
                                            _18727 = texelFetch(CsmMap3, ivec3(_18656, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18748 = clamp(ivec2(_7518) + ivec2(0, 1), ivec2(0), ivec2(_7406));
                                        float _18819;
                                        do
                                        {
                                            if (_6797 == 0u)
                                            {
                                                _18819 = texelFetch(CsmMap0, ivec3(_18748, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 1u)
                                            {
                                                _18819 = texelFetch(CsmMap1, ivec3(_18748, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 2u)
                                            {
                                                _18819 = texelFetch(CsmMap2, ivec3(_18748, 0).xy, 0).x;
                                                break;
                                            }
                                            _18819 = texelFetch(CsmMap3, ivec3(_18748, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18834 = clamp(ivec2(_7518) + ivec2(1), ivec2(0), ivec2(_7406));
                                        float _18905;
                                        do
                                        {
                                            if (_6797 == 0u)
                                            {
                                                _18905 = texelFetch(CsmMap0, ivec3(_18834, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 1u)
                                            {
                                                _18905 = texelFetch(CsmMap1, ivec3(_18834, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 2u)
                                            {
                                                _18905 = texelFetch(CsmMap2, ivec3(_18834, 0).xy, 0).x;
                                                break;
                                            }
                                            _18905 = texelFetch(CsmMap3, ivec3(_18834, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12726 = (((((1.0 - _7328.x) * (1.0 - _7328.y)) * float(_7390 <= _12718)) + ((_7328.x * (1.0 - _7328.y)) * float(_7390 <= _18727))) + (((1.0 - _7328.x) * _7328.y) * float(_7390 <= _18819))) + ((_7328.x * _7328.y) * float(_7390 <= _18905));
                                    }
                                    else
                                    {
                                        ivec2 _7582 = clamp(ivec2(floor(_7403)), ivec2(0), ivec2(_7406));
                                        float _12714;
                                        do
                                        {
                                            if (_6797 == 0u)
                                            {
                                                _12714 = texelFetch(CsmMap0, ivec3(_7582, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 1u)
                                            {
                                                _12714 = texelFetch(CsmMap1, ivec3(_7582, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6797 == 2u)
                                            {
                                                _12714 = texelFetch(CsmMap2, ivec3(_7582, 0).xy, 0).x;
                                                break;
                                            }
                                            _12714 = texelFetch(CsmMap3, ivec3(_7582, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12726 = float(_7390 <= _12714);
                                    }
                                    _12724 = _12726;
                                }
                                _12733 = _12724;
                                break;
                            } while(false);
                            _12734 = mix(_12703, _12733, clamp((i_viewDepth - (_775.Csm.cascades[_12683].splitFar - _6769)) / _6769, 0.0, 1.0));
                        }
                        else
                        {
                            _12734 = _12703;
                        }
                        _12735 = _12734;
                        break;
                    } while(false);
                    _12736 = _12735;
                    break;
                } while(false);
                _12761 = _12682 * _12736;
            }
            else
            {
                _12761 = _12682;
            }
            _12790 = _12761;
        }
        else
        {
            _12790 = vec3(0.0);
        }
        uvec3 _7811 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1674.ClusterGridData.tileSizePx)), uvec2(_1674.ClusterGridData.gridX - 1u, _1674.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1674.ClusterGridData.zNear)) * _1674.ClusterGridData.sliceScale) + _1674.ClusterGridData.sliceBias), 0.0, float(_1674.ClusterGridData.gridZ - 1u))));
        uint _7877 = (_7811.x + (_7811.y * _1674.ClusterGridData.gridX)) + ((_7811.z * _1674.ClusterGridData.gridX) * _1674.ClusterGridData.gridY);
        vec3 _12789;
        _12789 = _12790;
        mat4 _12358[6];
        mat4 _12378[6];
        vec3 _13384;
        for (uint _12788 = 0u; _12788 < LightGrid_1._data[_7877].count; _12789 = _13384, _12788++)
        {
            uint _6358 = LightGrid_1._data[_7877].offset + _12788;
            if (LightIndexList_1._data[_6358] < _1674.ClusterGridData.numPointLights)
            {
                vec3 _7892 = PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].position - i_worldPos;
                float _7894 = length(_7892);
                vec3 _7899 = _7892 / vec3(max(_7894, 9.9999997473787516355514526367188e-05));
                float _7921 = _7894 / PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].radius;
                float _7924 = _7921 * _7921;
                float _7929 = clamp(1.0 - (_7924 * _7924), 0.0, 1.0);
                vec3 _13326;
                do
                {
                    float _7964 = clamp(dot(_12679, _7899), 0.0, 1.0);
                    if (_7964 <= 0.0)
                    {
                        _13326 = vec3(0.0);
                        break;
                    }
                    vec3 _7973 = normalize(_4932 + _7899);
                    float _7979 = max(dot(_12679, _4932), 9.9999997473787516355514526367188e-05);
                    float _7984 = clamp(dot(_12679, _7973), 0.0, 1.0);
                    vec3 _7995 = mix(vec3(0.039999999105930328369140625), _12681, vec3(i_material.x));
                    float _8039 = clamp(1.0 - clamp(dot(_4932, _7973), 0.0, 1.0), 0.0, 1.0);
                    float _8042 = _8039 * _8039;
                    vec3 _8053 = _7995 + ((vec3(1.0) - _7995) * ((_8042 * _8042) * _8039));
                    float _8061 = max(_4961, 0.04500000178813934326171875);
                    float _8064 = _8061 * _8061;
                    float _8067 = _8064 * _8064;
                    float _8075 = max(((_7984 * _7984) * (_8067 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8089 = max(_4961, 0.04500000178813934326171875);
                    float _8096 = ((_8089 * _8089) * _8089) * _8089;
                    _13326 = ((((((vec3(1.0) - _8053) * (1.0 - i_material.x)) * _12681) * vec3(0.3183098733425140380859375)) + (_8053 * ((_8067 / ((3.1415927410125732421875 * _8075) * _8075)) * (0.5 / max((_7964 * sqrt(((_7979 * _7979) * (1.0 - _8096)) + _8096)) + (_7979 * sqrt(((_7964 * _7964) * (1.0 - _8096)) + _8096)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].intensity) * ((_7929 * _7929) / max(_7894 * _7894, 9.9999997473787516355514526367188e-05)))) * _7964;
                    break;
                } while(false);
                vec3 _13348;
                if (any(greaterThan(_13326, vec3(0.0))))
                {
                    float _13339;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].flags & 8u) == 0u)
                        {
                            _13339 = 1.0;
                            break;
                        }
                        float _13338;
                        do
                        {
                            if (_4824 < 0.5)
                            {
                                _13338 = 1.0;
                                break;
                            }
                            vec4 _12376 = _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].posType;
                            vec4 _12377 = _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].params;
                            _12378[0] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[0u]);
                            _12378[1] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[1u]);
                            _12378[2] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[2u]);
                            _12378[3] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[3u]);
                            _12378[4] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[4u]);
                            _12378[5] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].vp[5u]);
                            float _8207 = length(i_worldPos - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].posType.xyz);
                            float _8217 = dot(_12679, i_worldPos - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].posType.xyz) / max(_8207, 9.9999997473787516355514526367188e-05);
                            vec3 _8235 = i_worldPos + (_12679 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8207) / _12377.z) * sqrt(clamp(1.0 - (_8217 * _8217), 0.0, 1.0)))));
                            vec3 _8240 = _8235 - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex].posType.xyz;
                            vec3 _8151 = _8240;
                            uint _13327;
                            if (_12376.w < 0.5)
                            {
                                vec3 _8153 = abs(_8240);
                                uint _13328;
                                if ((_8153.x >= _8153.y) && (_8153.x >= _8153.z))
                                {
                                    _13328 = (_8151.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13329;
                                    if (_8153.y >= _8153.z)
                                    {
                                        _13329 = (_8151.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13329 = (_8151.z > 0.0) ? 4u : 5u;
                                    }
                                    _13328 = _13329;
                                }
                                _13327 = _13328;
                            }
                            else
                            {
                                _13327 = 0u;
                            }
                            if (_13327 >= uint(_12377.y))
                            {
                                _13338 = 1.0;
                                break;
                            }
                            vec4 _8154 = vec4(_8235, 1.0) * _12378[_13327];
                            if (_8154.w <= _12377.x)
                            {
                                _13338 = 1.0;
                                break;
                            }
                            float _8309 = _8154.x / _8154.w;
                            float _8314 = _8154.y / _8154.w;
                            if ((_12376.w >= 0.5) && ((abs(_8309) > 1.0) || (abs(_8314) > 1.0)))
                            {
                                _13338 = 1.0;
                                break;
                            }
                            int _8334 = int(_12377.z);
                            int _8346 = clamp(int(roundEven((((clamp(_8309, -1.0, 1.0) * 0.5) + 0.5) * float(_8334)) - 0.5)), 0, _8334 - 1);
                            int _8358 = clamp(int(roundEven(((0.5 - (clamp(_8314, -1.0, 1.0) * 0.5)) * float(_8334)) - 0.5)), 0, _8334 - 1);
                            int _8362 = int(_13327) * _8334;
                            int _8366 = (_8362 + _8334) - 1;
                            float _8371 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8154.w);
                            int _8393 = clamp(_8346 + (-1), 0, _8334 - 1);
                            int _8405 = clamp(clamp(_8358 + (-1), 0, _8334 - 1) + _8362, _8362, _8366);
                            float _13334;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _13334 = texelFetch(PointShadowMap0, ivec3(_8393, _8405, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _13334 = texelFetch(PointShadowMap1, ivec3(_8393, _8405, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _13334 = texelFetch(PointShadowMap2, ivec3(_8393, _8405, 0).xy, 0).x;
                                    break;
                                }
                                _13334 = texelFetch(PointShadowMap3, ivec3(_8393, _8405, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17352 = clamp(_8346, 0, _8334 - 1);
                            int _17357 = clamp(clamp(_8358 + (-1), 0, _8334 - 1) + _8362, _8362, _8366);
                            float _17414;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17414 = texelFetch(PointShadowMap0, ivec3(_17352, _17357, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17414 = texelFetch(PointShadowMap1, ivec3(_17352, _17357, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17414 = texelFetch(PointShadowMap2, ivec3(_17352, _17357, 0).xy, 0).x;
                                    break;
                                }
                                _17414 = texelFetch(PointShadowMap3, ivec3(_17352, _17357, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17433 = clamp(_8346 + 1, 0, _8334 - 1);
                            int _17438 = clamp(clamp(_8358 + (-1), 0, _8334 - 1) + _8362, _8362, _8366);
                            float _17495;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17495 = texelFetch(PointShadowMap0, ivec3(_17433, _17438, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17495 = texelFetch(PointShadowMap1, ivec3(_17433, _17438, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17495 = texelFetch(PointShadowMap2, ivec3(_17433, _17438, 0).xy, 0).x;
                                    break;
                                }
                                _17495 = texelFetch(PointShadowMap3, ivec3(_17433, _17438, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17520 = clamp(_8346 + (-1), 0, _8334 - 1);
                            int _17525 = clamp(clamp(_8358, 0, _8334 - 1) + _8362, _8362, _8366);
                            float _17582;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17582 = texelFetch(PointShadowMap0, ivec3(_17520, _17525, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17582 = texelFetch(PointShadowMap1, ivec3(_17520, _17525, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17582 = texelFetch(PointShadowMap2, ivec3(_17520, _17525, 0).xy, 0).x;
                                    break;
                                }
                                _17582 = texelFetch(PointShadowMap3, ivec3(_17520, _17525, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17599 = clamp(_8346, 0, _8334 - 1);
                            int _17604 = clamp(clamp(_8358, 0, _8334 - 1) + _8362, _8362, _8366);
                            float _17661;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17661 = texelFetch(PointShadowMap0, ivec3(_17599, _17604, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17661 = texelFetch(PointShadowMap1, ivec3(_17599, _17604, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17661 = texelFetch(PointShadowMap2, ivec3(_17599, _17604, 0).xy, 0).x;
                                    break;
                                }
                                _17661 = texelFetch(PointShadowMap3, ivec3(_17599, _17604, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17678 = clamp(_8346 + 1, 0, _8334 - 1);
                            int _17683 = clamp(clamp(_8358, 0, _8334 - 1) + _8362, _8362, _8366);
                            float _17740;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17740 = texelFetch(PointShadowMap0, ivec3(_17678, _17683, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17740 = texelFetch(PointShadowMap1, ivec3(_17678, _17683, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17740 = texelFetch(PointShadowMap2, ivec3(_17678, _17683, 0).xy, 0).x;
                                    break;
                                }
                                _17740 = texelFetch(PointShadowMap3, ivec3(_17678, _17683, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17768 = clamp(_8346 + (-1), 0, _8334 - 1);
                            int _17773 = clamp(clamp(_8358 + 1, 0, _8334 - 1) + _8362, _8362, _8366);
                            float _17830;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17830 = texelFetch(PointShadowMap0, ivec3(_17768, _17773, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17830 = texelFetch(PointShadowMap1, ivec3(_17768, _17773, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17830 = texelFetch(PointShadowMap2, ivec3(_17768, _17773, 0).xy, 0).x;
                                    break;
                                }
                                _17830 = texelFetch(PointShadowMap3, ivec3(_17768, _17773, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17847 = clamp(_8346, 0, _8334 - 1);
                            int _17852 = clamp(clamp(_8358 + 1, 0, _8334 - 1) + _8362, _8362, _8366);
                            float _17909;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17909 = texelFetch(PointShadowMap0, ivec3(_17847, _17852, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17909 = texelFetch(PointShadowMap1, ivec3(_17847, _17852, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17909 = texelFetch(PointShadowMap2, ivec3(_17847, _17852, 0).xy, 0).x;
                                    break;
                                }
                                _17909 = texelFetch(PointShadowMap3, ivec3(_17847, _17852, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17926 = clamp(_8346 + 1, 0, _8334 - 1);
                            int _17931 = clamp(clamp(_8358 + 1, 0, _8334 - 1) + _8362, _8362, _8366);
                            float _17988;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 0u)
                                {
                                    _17988 = texelFetch(PointShadowMap0, ivec3(_17926, _17931, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 1u)
                                {
                                    _17988 = texelFetch(PointShadowMap1, ivec3(_17926, _17931, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6358]].shadowIndex == 2u)
                                {
                                    _17988 = texelFetch(PointShadowMap2, ivec3(_17926, _17931, 0).xy, 0).x;
                                    break;
                                }
                                _17988 = texelFetch(PointShadowMap3, ivec3(_17926, _17931, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13338 = ((((((((float(_13334 >= (_8154.w - _8371)) + ((_17414 >= (_8154.w - _8371)) ? 2.0 : 0.0)) + float(_17495 >= (_8154.w - _8371))) + ((_17582 >= (_8154.w - _8371)) ? 2.0 : 0.0)) + ((_17661 >= (_8154.w - _8371)) ? 4.0 : 0.0)) + ((_17740 >= (_8154.w - _8371)) ? 2.0 : 0.0)) + float(_17830 >= (_8154.w - _8371))) + ((_17909 >= (_8154.w - _8371)) ? 2.0 : 0.0)) + float(_17988 >= (_8154.w - _8371))) * 0.0625;
                            break;
                        } while(false);
                        _13339 = _13338;
                        break;
                    } while(false);
                    _13348 = _13326 * _13339;
                }
                else
                {
                    _13348 = _13326;
                }
                _13384 = _12789 + _13348;
            }
            else
            {
                uint _6411 = LightIndexList_1._data[_6358] - _1674.ClusterGridData.numPointLights;
                vec3 _8524 = SpotLightsBuffer_1._data[_6411].position - i_worldPos;
                float _8526 = length(_8524);
                vec3 _8531 = _8524 / vec3(max(_8526, 9.9999997473787516355514526367188e-05));
                float _8565 = _8526 / SpotLightsBuffer_1._data[_6411].radius;
                float _8568 = _8565 * _8565;
                float _8573 = clamp(1.0 - (_8568 * _8568), 0.0, 1.0);
                float _8590 = clamp((dot(-_8531, SpotLightsBuffer_1._data[_6411].direction) * SpotLightsBuffer_1._data[_6411].spotScale) + SpotLightsBuffer_1._data[_6411].spotOffset, 0.0, 1.0);
                vec3 _13293;
                do
                {
                    float _8620 = clamp(dot(_12679, _8531), 0.0, 1.0);
                    if (_8620 <= 0.0)
                    {
                        _13293 = vec3(0.0);
                        break;
                    }
                    vec3 _8629 = normalize(_4932 + _8531);
                    float _8635 = max(dot(_12679, _4932), 9.9999997473787516355514526367188e-05);
                    float _8640 = clamp(dot(_12679, _8629), 0.0, 1.0);
                    vec3 _8651 = mix(vec3(0.039999999105930328369140625), _12681, vec3(i_material.x));
                    float _8695 = clamp(1.0 - clamp(dot(_4932, _8629), 0.0, 1.0), 0.0, 1.0);
                    float _8698 = _8695 * _8695;
                    vec3 _8709 = _8651 + ((vec3(1.0) - _8651) * ((_8698 * _8698) * _8695));
                    float _8717 = max(_4961, 0.04500000178813934326171875);
                    float _8720 = _8717 * _8717;
                    float _8723 = _8720 * _8720;
                    float _8731 = max(((_8640 * _8640) * (_8723 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8745 = max(_4961, 0.04500000178813934326171875);
                    float _8752 = ((_8745 * _8745) * _8745) * _8745;
                    _13293 = ((((((vec3(1.0) - _8709) * (1.0 - i_material.x)) * _12681) * vec3(0.3183098733425140380859375)) + (_8709 * ((_8723 / ((3.1415927410125732421875 * _8731) * _8731)) * (0.5 / max((_8620 * sqrt(((_8635 * _8635) * (1.0 - _8752)) + _8752)) + (_8635 * sqrt(((_8620 * _8620) * (1.0 - _8752)) + _8752)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6411].color * SpotLightsBuffer_1._data[_6411].intensity) * (((_8573 * _8573) / max(_8526 * _8526, 9.9999997473787516355514526367188e-05)) * (_8590 * _8590)))) * _8620;
                    break;
                } while(false);
                vec3 _13315;
                if (any(greaterThan(_13293, vec3(0.0))))
                {
                    uint _6446 = LightIndexList_1._data[_6358] - _1674.ClusterGridData.numPointLights;
                    float _13306;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6358] - _1674.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13306 = 1.0;
                            break;
                        }
                        float _13305;
                        do
                        {
                            if (_4824 < 0.5)
                            {
                                _13305 = 1.0;
                                break;
                            }
                            vec4 _12356 = _1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].posType;
                            vec4 _12357 = _1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].params;
                            _12358[0] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[0u]);
                            _12358[1] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[1u]);
                            _12358[2] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[2u]);
                            _12358[3] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[3u]);
                            _12358[4] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[4u]);
                            _12358[5] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].vp[5u]);
                            float _8863 = length(i_worldPos - _1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].posType.xyz);
                            float _8873 = dot(_12679, i_worldPos - _1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].posType.xyz) / max(_8863, 9.9999997473787516355514526367188e-05);
                            vec3 _8891 = i_worldPos + (_12679 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8863) / _12357.z) * sqrt(clamp(1.0 - (_8873 * _8873), 0.0, 1.0)))));
                            vec3 _8896 = _8891 - _1292.PointShadows[SpotLightsBuffer_1._data[_6446].shadowIndex].posType.xyz;
                            vec3 _8807 = _8896;
                            uint _13294;
                            if (_12356.w < 0.5)
                            {
                                vec3 _8809 = abs(_8896);
                                uint _13295;
                                if ((_8809.x >= _8809.y) && (_8809.x >= _8809.z))
                                {
                                    _13295 = (_8807.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13296;
                                    if (_8809.y >= _8809.z)
                                    {
                                        _13296 = (_8807.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13296 = (_8807.z > 0.0) ? 4u : 5u;
                                    }
                                    _13295 = _13296;
                                }
                                _13294 = _13295;
                            }
                            else
                            {
                                _13294 = 0u;
                            }
                            if (_13294 >= uint(_12357.y))
                            {
                                _13305 = 1.0;
                                break;
                            }
                            vec4 _8810 = vec4(_8891, 1.0) * _12358[_13294];
                            if (_8810.w <= _12357.x)
                            {
                                _13305 = 1.0;
                                break;
                            }
                            float _8965 = _8810.x / _8810.w;
                            float _8970 = _8810.y / _8810.w;
                            if ((_12356.w >= 0.5) && ((abs(_8965) > 1.0) || (abs(_8970) > 1.0)))
                            {
                                _13305 = 1.0;
                                break;
                            }
                            int _8990 = int(_12357.z);
                            int _9002 = clamp(int(roundEven((((clamp(_8965, -1.0, 1.0) * 0.5) + 0.5) * float(_8990)) - 0.5)), 0, _8990 - 1);
                            int _9014 = clamp(int(roundEven(((0.5 - (clamp(_8970, -1.0, 1.0) * 0.5)) * float(_8990)) - 0.5)), 0, _8990 - 1);
                            int _9018 = int(_13294) * _8990;
                            int _9022 = (_9018 + _8990) - 1;
                            float _9027 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8810.w);
                            int _9049 = clamp(_9002 + (-1), 0, _8990 - 1);
                            int _9061 = clamp(clamp(_9014 + (-1), 0, _8990 - 1) + _9018, _9018, _9022);
                            float _13301;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _13301 = texelFetch(PointShadowMap0, ivec3(_9049, _9061, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _13301 = texelFetch(PointShadowMap1, ivec3(_9049, _9061, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _13301 = texelFetch(PointShadowMap2, ivec3(_9049, _9061, 0).xy, 0).x;
                                    break;
                                }
                                _13301 = texelFetch(PointShadowMap3, ivec3(_9049, _9061, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16694 = clamp(_9002, 0, _8990 - 1);
                            int _16699 = clamp(clamp(_9014 + (-1), 0, _8990 - 1) + _9018, _9018, _9022);
                            float _16756;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _16756 = texelFetch(PointShadowMap0, ivec3(_16694, _16699, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _16756 = texelFetch(PointShadowMap1, ivec3(_16694, _16699, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _16756 = texelFetch(PointShadowMap2, ivec3(_16694, _16699, 0).xy, 0).x;
                                    break;
                                }
                                _16756 = texelFetch(PointShadowMap3, ivec3(_16694, _16699, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16775 = clamp(_9002 + 1, 0, _8990 - 1);
                            int _16780 = clamp(clamp(_9014 + (-1), 0, _8990 - 1) + _9018, _9018, _9022);
                            float _16837;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _16837 = texelFetch(PointShadowMap0, ivec3(_16775, _16780, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _16837 = texelFetch(PointShadowMap1, ivec3(_16775, _16780, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _16837 = texelFetch(PointShadowMap2, ivec3(_16775, _16780, 0).xy, 0).x;
                                    break;
                                }
                                _16837 = texelFetch(PointShadowMap3, ivec3(_16775, _16780, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16862 = clamp(_9002 + (-1), 0, _8990 - 1);
                            int _16867 = clamp(clamp(_9014, 0, _8990 - 1) + _9018, _9018, _9022);
                            float _16924;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _16924 = texelFetch(PointShadowMap0, ivec3(_16862, _16867, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _16924 = texelFetch(PointShadowMap1, ivec3(_16862, _16867, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _16924 = texelFetch(PointShadowMap2, ivec3(_16862, _16867, 0).xy, 0).x;
                                    break;
                                }
                                _16924 = texelFetch(PointShadowMap3, ivec3(_16862, _16867, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16941 = clamp(_9002, 0, _8990 - 1);
                            int _16946 = clamp(clamp(_9014, 0, _8990 - 1) + _9018, _9018, _9022);
                            float _17003;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17003 = texelFetch(PointShadowMap0, ivec3(_16941, _16946, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17003 = texelFetch(PointShadowMap1, ivec3(_16941, _16946, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17003 = texelFetch(PointShadowMap2, ivec3(_16941, _16946, 0).xy, 0).x;
                                    break;
                                }
                                _17003 = texelFetch(PointShadowMap3, ivec3(_16941, _16946, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17020 = clamp(_9002 + 1, 0, _8990 - 1);
                            int _17025 = clamp(clamp(_9014, 0, _8990 - 1) + _9018, _9018, _9022);
                            float _17082;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17082 = texelFetch(PointShadowMap0, ivec3(_17020, _17025, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17082 = texelFetch(PointShadowMap1, ivec3(_17020, _17025, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17082 = texelFetch(PointShadowMap2, ivec3(_17020, _17025, 0).xy, 0).x;
                                    break;
                                }
                                _17082 = texelFetch(PointShadowMap3, ivec3(_17020, _17025, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17110 = clamp(_9002 + (-1), 0, _8990 - 1);
                            int _17115 = clamp(clamp(_9014 + 1, 0, _8990 - 1) + _9018, _9018, _9022);
                            float _17172;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17172 = texelFetch(PointShadowMap0, ivec3(_17110, _17115, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17172 = texelFetch(PointShadowMap1, ivec3(_17110, _17115, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17172 = texelFetch(PointShadowMap2, ivec3(_17110, _17115, 0).xy, 0).x;
                                    break;
                                }
                                _17172 = texelFetch(PointShadowMap3, ivec3(_17110, _17115, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17189 = clamp(_9002, 0, _8990 - 1);
                            int _17194 = clamp(clamp(_9014 + 1, 0, _8990 - 1) + _9018, _9018, _9022);
                            float _17251;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17251 = texelFetch(PointShadowMap0, ivec3(_17189, _17194, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17251 = texelFetch(PointShadowMap1, ivec3(_17189, _17194, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17251 = texelFetch(PointShadowMap2, ivec3(_17189, _17194, 0).xy, 0).x;
                                    break;
                                }
                                _17251 = texelFetch(PointShadowMap3, ivec3(_17189, _17194, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17268 = clamp(_9002 + 1, 0, _8990 - 1);
                            int _17273 = clamp(clamp(_9014 + 1, 0, _8990 - 1) + _9018, _9018, _9022);
                            float _17330;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 0u)
                                {
                                    _17330 = texelFetch(PointShadowMap0, ivec3(_17268, _17273, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 1u)
                                {
                                    _17330 = texelFetch(PointShadowMap1, ivec3(_17268, _17273, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6446].shadowIndex == 2u)
                                {
                                    _17330 = texelFetch(PointShadowMap2, ivec3(_17268, _17273, 0).xy, 0).x;
                                    break;
                                }
                                _17330 = texelFetch(PointShadowMap3, ivec3(_17268, _17273, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13305 = ((((((((float(_13301 >= (_8810.w - _9027)) + ((_16756 >= (_8810.w - _9027)) ? 2.0 : 0.0)) + float(_16837 >= (_8810.w - _9027))) + ((_16924 >= (_8810.w - _9027)) ? 2.0 : 0.0)) + ((_17003 >= (_8810.w - _9027)) ? 4.0 : 0.0)) + ((_17082 >= (_8810.w - _9027)) ? 2.0 : 0.0)) + float(_17172 >= (_8810.w - _9027))) + ((_17251 >= (_8810.w - _9027)) ? 2.0 : 0.0)) + float(_17330 >= (_8810.w - _9027))) * 0.0625;
                            break;
                        } while(false);
                        _13306 = _13305;
                        break;
                    } while(false);
                    _13315 = _13293 * _13306;
                }
                else
                {
                    _13315 = _13293;
                }
                _13384 = _12789 + _13315;
            }
        }
        vec3 _5114 = (((((max(vec3(1.0) - _5018, vec3(0.0)) * (1.0 - i_material.x)) * _12681) * mix(max(_6130, vec3(0.0)) * _1891.Ibl.intensity, _5060.xyz, vec3(_4527.w))) * _5926) + ((_5018 * mix(max(_6217, vec3(0.0)) * _1891.Ibl.intensity, _5060.xyz, vec3(_4527.w))) * clamp((pow(_4972 + _5926, exp2(((-16.0) * _4961) - 1.0)) - 1.0) + _5926, 0.0, 1.0))) + _12789;
        vec3 _13140;
        if (_4759 == 0)
        {
            vec3 _13141;
            if (_4827 > 0u)
            {
                vec4 _12500 = SssProfiles_1._data[_4827].p0;
                vec4 _12501 = SssProfiles_1._data[_4827].p1;
                vec4 _12502 = SssProfiles_1._data[_4827].p2;
                vec4 _12503 = SssProfiles_1._data[_4827].p3;
                vec3 _13142;
                if ((_12500.x > 1.5) && (_12503.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5147 = -_1621.SunLight.direction;
                    bvec3 _5148 = bvec3(_1611.Globals.hasSun != 0u);
                    vec3 _5157 = _1621.SunLight.color * _1621.SunLight.intensity;
                    bvec3 _5158 = bvec3(_1611.Globals.hasSun != 0u);
                    vec3 _13139;
                    do
                    {
                        float _9181 = clamp(_12503.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9181 <= 0.001000000047497451305389404296875)
                        {
                            _13139 = _5114;
                            break;
                        }
                        float _9195 = clamp(_12502.w, 0.0, 1.0);
                        float _9214 = clamp(min(clamp((dot(_12679, vec3(_5148.x ? _5147.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5148.y ? _5147.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5148.z ? _5147.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9195) / (1.0 + _9195), 0.0, 1.0), clamp(dot(_5114, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12681 * vec3(_5158.x ? _5157.x : vec3(1.0).x, _5158.y ? _5157.y : vec3(1.0).y, _5158.z ? _5157.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9195 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9222 = mix(SssProfiles_1._data[_4827].p2.xyz, SssProfiles_1._data[_4827].p3.xyz, vec3(_9214 * 2.0));
                        vec3 _9229 = mix(SssProfiles_1._data[_4827].p3.xyz, SssProfiles_1._data[_4827].p4.xyz, vec3((_9214 - 0.5) * 2.0));
                        bvec3 _9230 = bvec3(_9214 < 0.5);
                        vec3 _9231 = vec3(_9230.x ? _9222.x : _9229.x, _9230.y ? _9222.y : _9229.y, _9230.z ? _9222.z : _9229.z);
                        _13139 = mix(_5114, _5114 * (_9231 / vec3(max(dot(_9231, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9181));
                        break;
                    } while(false);
                    _13142 = _13139;
                }
                else
                {
                    vec3 _13143;
                    if (_12500.x > 0.5)
                    {
                        vec3 _5188 = max(SssProfiles_1._data[_4827].p1.xyz, vec3(0.0));
                        float _5191 = max(_12500.z, 0.0);
                        float _5194 = max(_12500.w, 0.00999999977648258209228515625);
                        float _5197 = clamp(_12501.w, 0.0, 1.0);
                        float _5200 = max(_12502.w, 0.5);
                        float _5205 = clamp(_12500.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5208 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13144;
                        if (_5208 > 0.001000000047497451305389404296875)
                        {
                            vec3 _13006;
                            if (_1611.Globals.hasSun != 0u)
                            {
                                float _12929;
                                do
                                {
                                    if (i_sunFromRt > 1.5)
                                    {
                                        _12929 = 1.0;
                                        break;
                                    }
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12929 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12928;
                                    do
                                    {
                                        uint _12876;
                                        _12876 = 0u;
                                        uint _9315;
                                        for (; (_12876 < _775.Csm.cascadeCount) && (i_viewDepth > _775.Csm.cascades[_12876].splitFar); _12876 = _9315)
                                        {
                                            _9315 = _12876 + uint(1);
                                        }
                                        if (_12876 >= _775.Csm.cascadeCount)
                                        {
                                            _12928 = 1.0;
                                            break;
                                        }
                                        float _12896;
                                        do
                                        {
                                            vec4 _9449 = vec4(i_worldPos + (_12679 * (_775.Csm.normalBias * _775.Csm.cascades[_12876].texelWorldSize)), 1.0) * _775.Csm.cascades[_12876].viewProj;
                                            vec3 _9390 = _9449.xyz;
                                            if (any(greaterThan(abs(_9449.xy), vec2(1.0))) || (_9390.z > 1.0))
                                            {
                                                _12896 = 1.0;
                                                break;
                                            }
                                            float _9469 = _9390.z - (_775.Csm.depthBias / _775.Csm.cascades[_12876].depthRange);
                                            vec2 _9482 = vec2((_9390.x * 0.5) + 0.5, 0.5 - (_9390.y * 0.5)) * _775.Csm.shadowMapSize;
                                            int _9485 = int(_775.Csm.shadowMapSize) - 1;
                                            vec2 _9488 = _9482 - vec2(0.5);
                                            float _12887;
                                            if (_775.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9496 = floor(_9482);
                                                vec2 _9398 = _9488 - _9496;
                                                float _9399[3] = float[]((0.5 * (0.5 - _9398.x)) * (0.5 - _9398.x), 0.75 - (_9398.x * _9398.x), (0.5 * (0.5 + _9398.x)) * (0.5 + _9398.x));
                                                float _9400[3] = float[]((0.5 * (0.5 - _9398.y)) * (0.5 - _9398.y), 0.75 - (_9398.y * _9398.y), (0.5 * (0.5 + _9398.y)) * (0.5 + _9398.y));
                                                ivec2 _9566 = clamp(ivec2(_9496) + ivec2(-1), ivec2(0), ivec2(_9485));
                                                float _12892;
                                                do
                                                {
                                                    if (_12876 == 0u)
                                                    {
                                                        _12892 = texelFetch(CsmMap0, ivec3(_9566, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 1u)
                                                    {
                                                        _12892 = texelFetch(CsmMap1, ivec3(_9566, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 2u)
                                                    {
                                                        _12892 = texelFetch(CsmMap2, ivec3(_9566, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12892 = texelFetch(CsmMap3, ivec3(_9566, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15781 = clamp(ivec2(_9496) + ivec2(0, -1), ivec2(0), ivec2(_9485));
                                                float _15842;
                                                do
                                                {
                                                    if (_12876 == 0u)
                                                    {
                                                        _15842 = texelFetch(CsmMap0, ivec3(_15781, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 1u)
                                                    {
                                                        _15842 = texelFetch(CsmMap1, ivec3(_15781, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 2u)
                                                    {
                                                        _15842 = texelFetch(CsmMap2, ivec3(_15781, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15842 = texelFetch(CsmMap3, ivec3(_15781, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15861 = clamp(ivec2(_9496) + ivec2(1, -1), ivec2(0), ivec2(_9485));
                                                float _15922;
                                                do
                                                {
                                                    if (_12876 == 0u)
                                                    {
                                                        _15922 = texelFetch(CsmMap0, ivec3(_15861, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 1u)
                                                    {
                                                        _15922 = texelFetch(CsmMap1, ivec3(_15861, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 2u)
                                                    {
                                                        _15922 = texelFetch(CsmMap2, ivec3(_15861, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15922 = texelFetch(CsmMap3, ivec3(_15861, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15945 = clamp(ivec2(_9496) + ivec2(-1, 0), ivec2(0), ivec2(_9485));
                                                float _16006;
                                                do
                                                {
                                                    if (_12876 == 0u)
                                                    {
                                                        _16006 = texelFetch(CsmMap0, ivec3(_15945, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 1u)
                                                    {
                                                        _16006 = texelFetch(CsmMap1, ivec3(_15945, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 2u)
                                                    {
                                                        _16006 = texelFetch(CsmMap2, ivec3(_15945, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16006 = texelFetch(CsmMap3, ivec3(_15945, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16023 = clamp(ivec2(_9496), ivec2(0), ivec2(_9485));
                                                float _16084;
                                                do
                                                {
                                                    if (_12876 == 0u)
                                                    {
                                                        _16084 = texelFetch(CsmMap0, ivec3(_16023, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 1u)
                                                    {
                                                        _16084 = texelFetch(CsmMap1, ivec3(_16023, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 2u)
                                                    {
                                                        _16084 = texelFetch(CsmMap2, ivec3(_16023, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16084 = texelFetch(CsmMap3, ivec3(_16023, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16101 = clamp(ivec2(_9496) + ivec2(1, 0), ivec2(0), ivec2(_9485));
                                                float _16162;
                                                do
                                                {
                                                    if (_12876 == 0u)
                                                    {
                                                        _16162 = texelFetch(CsmMap0, ivec3(_16101, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 1u)
                                                    {
                                                        _16162 = texelFetch(CsmMap1, ivec3(_16101, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 2u)
                                                    {
                                                        _16162 = texelFetch(CsmMap2, ivec3(_16101, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16162 = texelFetch(CsmMap3, ivec3(_16101, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16188 = clamp(ivec2(_9496) + ivec2(-1, 1), ivec2(0), ivec2(_9485));
                                                float _16249;
                                                do
                                                {
                                                    if (_12876 == 0u)
                                                    {
                                                        _16249 = texelFetch(CsmMap0, ivec3(_16188, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 1u)
                                                    {
                                                        _16249 = texelFetch(CsmMap1, ivec3(_16188, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 2u)
                                                    {
                                                        _16249 = texelFetch(CsmMap2, ivec3(_16188, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16249 = texelFetch(CsmMap3, ivec3(_16188, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16266 = clamp(ivec2(_9496) + ivec2(0, 1), ivec2(0), ivec2(_9485));
                                                float _16327;
                                                do
                                                {
                                                    if (_12876 == 0u)
                                                    {
                                                        _16327 = texelFetch(CsmMap0, ivec3(_16266, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 1u)
                                                    {
                                                        _16327 = texelFetch(CsmMap1, ivec3(_16266, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 2u)
                                                    {
                                                        _16327 = texelFetch(CsmMap2, ivec3(_16266, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16327 = texelFetch(CsmMap3, ivec3(_16266, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16344 = clamp(ivec2(_9496) + ivec2(1), ivec2(0), ivec2(_9485));
                                                float _16405;
                                                do
                                                {
                                                    if (_12876 == 0u)
                                                    {
                                                        _16405 = texelFetch(CsmMap0, ivec3(_16344, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 1u)
                                                    {
                                                        _16405 = texelFetch(CsmMap1, ivec3(_16344, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12876 == 2u)
                                                    {
                                                        _16405 = texelFetch(CsmMap2, ivec3(_16344, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16405 = texelFetch(CsmMap3, ivec3(_16344, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16409 = (((((((((_9399[0] * _9400[0]) * float(_9469 <= _12892)) + ((_9399[1] * _9400[0]) * float(_9469 <= _15842))) + ((_9399[2] * _9400[0]) * float(_9469 <= _15922))) + ((_9399[0] * _9400[1]) * float(_9469 <= _16006))) + ((_9399[1] * _9400[1]) * float(_9469 <= _16084))) + ((_9399[2] * _9400[1]) * float(_9469 <= _16162))) + ((_9399[0] * _9400[2]) * float(_9469 <= _16249))) + ((_9399[1] * _9400[2]) * float(_9469 <= _16327))) + ((_9399[2] * _9400[2]) * float(_9469 <= _16405));
                                                _12887 = _16409;
                                            }
                                            else
                                            {
                                                float _12889;
                                                if (_775.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9597 = floor(_9488);
                                                    vec2 _9407 = _9488 - _9597;
                                                    ivec2 _9619 = clamp(ivec2(_9597), ivec2(0), ivec2(_9485));
                                                    float _12881;
                                                    do
                                                    {
                                                        if (_12876 == 0u)
                                                        {
                                                            _12881 = texelFetch(CsmMap0, ivec3(_9619, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 1u)
                                                        {
                                                            _12881 = texelFetch(CsmMap1, ivec3(_9619, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 2u)
                                                        {
                                                            _12881 = texelFetch(CsmMap2, ivec3(_9619, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12881 = texelFetch(CsmMap3, ivec3(_9619, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16425 = clamp(ivec2(_9597) + ivec2(1, 0), ivec2(0), ivec2(_9485));
                                                    float _16496;
                                                    do
                                                    {
                                                        if (_12876 == 0u)
                                                        {
                                                            _16496 = texelFetch(CsmMap0, ivec3(_16425, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 1u)
                                                        {
                                                            _16496 = texelFetch(CsmMap1, ivec3(_16425, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 2u)
                                                        {
                                                            _16496 = texelFetch(CsmMap2, ivec3(_16425, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16496 = texelFetch(CsmMap3, ivec3(_16425, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16517 = clamp(ivec2(_9597) + ivec2(0, 1), ivec2(0), ivec2(_9485));
                                                    float _16588;
                                                    do
                                                    {
                                                        if (_12876 == 0u)
                                                        {
                                                            _16588 = texelFetch(CsmMap0, ivec3(_16517, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 1u)
                                                        {
                                                            _16588 = texelFetch(CsmMap1, ivec3(_16517, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 2u)
                                                        {
                                                            _16588 = texelFetch(CsmMap2, ivec3(_16517, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16588 = texelFetch(CsmMap3, ivec3(_16517, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16603 = clamp(ivec2(_9597) + ivec2(1), ivec2(0), ivec2(_9485));
                                                    float _16674;
                                                    do
                                                    {
                                                        if (_12876 == 0u)
                                                        {
                                                            _16674 = texelFetch(CsmMap0, ivec3(_16603, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 1u)
                                                        {
                                                            _16674 = texelFetch(CsmMap1, ivec3(_16603, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 2u)
                                                        {
                                                            _16674 = texelFetch(CsmMap2, ivec3(_16603, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16674 = texelFetch(CsmMap3, ivec3(_16603, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12889 = (((((1.0 - _9407.x) * (1.0 - _9407.y)) * float(_9469 <= _12881)) + ((_9407.x * (1.0 - _9407.y)) * float(_9469 <= _16496))) + (((1.0 - _9407.x) * _9407.y) * float(_9469 <= _16588))) + ((_9407.x * _9407.y) * float(_9469 <= _16674));
                                                }
                                                else
                                                {
                                                    ivec2 _9661 = clamp(ivec2(floor(_9482)), ivec2(0), ivec2(_9485));
                                                    float _12877;
                                                    do
                                                    {
                                                        if (_12876 == 0u)
                                                        {
                                                            _12877 = texelFetch(CsmMap0, ivec3(_9661, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 1u)
                                                        {
                                                            _12877 = texelFetch(CsmMap1, ivec3(_9661, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12876 == 2u)
                                                        {
                                                            _12877 = texelFetch(CsmMap2, ivec3(_9661, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12877 = texelFetch(CsmMap3, ivec3(_9661, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12889 = float(_9469 <= _12877);
                                                }
                                                _12887 = _12889;
                                            }
                                            _12896 = _12887;
                                            break;
                                        } while(false);
                                        float _9348 = _775.Csm.blendFraction * (_775.Csm.cascades[_12876].splitFar - _775.Csm.cascades[_12876].splitNear);
                                        float _12927;
                                        if ((((_12876 + 1u) < _775.Csm.cascadeCount) && (_9348 > 0.0)) && (i_viewDepth > (_775.Csm.cascades[_12876].splitFar - _9348)))
                                        {
                                            uint _9376 = _12876 + 1u;
                                            float _12926;
                                            do
                                            {
                                                vec4 _9949 = vec4(i_worldPos + (_12679 * (_775.Csm.normalBias * _775.Csm.cascades[_9376].texelWorldSize)), 1.0) * _775.Csm.cascades[_9376].viewProj;
                                                vec3 _9890 = _9949.xyz;
                                                if (any(greaterThan(abs(_9949.xy), vec2(1.0))) || (_9890.z > 1.0))
                                                {
                                                    _12926 = 1.0;
                                                    break;
                                                }
                                                float _9969 = _9890.z - (_775.Csm.depthBias / _775.Csm.cascades[_9376].depthRange);
                                                vec2 _9982 = vec2((_9890.x * 0.5) + 0.5, 0.5 - (_9890.y * 0.5)) * _775.Csm.shadowMapSize;
                                                int _9985 = int(_775.Csm.shadowMapSize) - 1;
                                                vec2 _9988 = _9982 - vec2(0.5);
                                                float _12917;
                                                if (_775.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9996 = floor(_9982);
                                                    vec2 _9898 = _9988 - _9996;
                                                    float _9899[3] = float[]((0.5 * (0.5 - _9898.x)) * (0.5 - _9898.x), 0.75 - (_9898.x * _9898.x), (0.5 * (0.5 + _9898.x)) * (0.5 + _9898.x));
                                                    float _9900[3] = float[]((0.5 * (0.5 - _9898.y)) * (0.5 - _9898.y), 0.75 - (_9898.y * _9898.y), (0.5 * (0.5 + _9898.y)) * (0.5 + _9898.y));
                                                    ivec2 _10066 = clamp(ivec2(_9996) + ivec2(-1), ivec2(0), ivec2(_9985));
                                                    float _12922;
                                                    do
                                                    {
                                                        if (_9376 == 0u)
                                                        {
                                                            _12922 = texelFetch(CsmMap0, ivec3(_10066, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 1u)
                                                        {
                                                            _12922 = texelFetch(CsmMap1, ivec3(_10066, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 2u)
                                                        {
                                                            _12922 = texelFetch(CsmMap2, ivec3(_10066, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12922 = texelFetch(CsmMap3, ivec3(_10066, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14866 = clamp(ivec2(_9996) + ivec2(0, -1), ivec2(0), ivec2(_9985));
                                                    float _14927;
                                                    do
                                                    {
                                                        if (_9376 == 0u)
                                                        {
                                                            _14927 = texelFetch(CsmMap0, ivec3(_14866, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 1u)
                                                        {
                                                            _14927 = texelFetch(CsmMap1, ivec3(_14866, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 2u)
                                                        {
                                                            _14927 = texelFetch(CsmMap2, ivec3(_14866, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14927 = texelFetch(CsmMap3, ivec3(_14866, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14946 = clamp(ivec2(_9996) + ivec2(1, -1), ivec2(0), ivec2(_9985));
                                                    float _15007;
                                                    do
                                                    {
                                                        if (_9376 == 0u)
                                                        {
                                                            _15007 = texelFetch(CsmMap0, ivec3(_14946, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 1u)
                                                        {
                                                            _15007 = texelFetch(CsmMap1, ivec3(_14946, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 2u)
                                                        {
                                                            _15007 = texelFetch(CsmMap2, ivec3(_14946, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15007 = texelFetch(CsmMap3, ivec3(_14946, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15030 = clamp(ivec2(_9996) + ivec2(-1, 0), ivec2(0), ivec2(_9985));
                                                    float _15091;
                                                    do
                                                    {
                                                        if (_9376 == 0u)
                                                        {
                                                            _15091 = texelFetch(CsmMap0, ivec3(_15030, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 1u)
                                                        {
                                                            _15091 = texelFetch(CsmMap1, ivec3(_15030, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 2u)
                                                        {
                                                            _15091 = texelFetch(CsmMap2, ivec3(_15030, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15091 = texelFetch(CsmMap3, ivec3(_15030, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15108 = clamp(ivec2(_9996), ivec2(0), ivec2(_9985));
                                                    float _15169;
                                                    do
                                                    {
                                                        if (_9376 == 0u)
                                                        {
                                                            _15169 = texelFetch(CsmMap0, ivec3(_15108, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 1u)
                                                        {
                                                            _15169 = texelFetch(CsmMap1, ivec3(_15108, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 2u)
                                                        {
                                                            _15169 = texelFetch(CsmMap2, ivec3(_15108, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15169 = texelFetch(CsmMap3, ivec3(_15108, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15186 = clamp(ivec2(_9996) + ivec2(1, 0), ivec2(0), ivec2(_9985));
                                                    float _15247;
                                                    do
                                                    {
                                                        if (_9376 == 0u)
                                                        {
                                                            _15247 = texelFetch(CsmMap0, ivec3(_15186, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 1u)
                                                        {
                                                            _15247 = texelFetch(CsmMap1, ivec3(_15186, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 2u)
                                                        {
                                                            _15247 = texelFetch(CsmMap2, ivec3(_15186, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15247 = texelFetch(CsmMap3, ivec3(_15186, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15273 = clamp(ivec2(_9996) + ivec2(-1, 1), ivec2(0), ivec2(_9985));
                                                    float _15334;
                                                    do
                                                    {
                                                        if (_9376 == 0u)
                                                        {
                                                            _15334 = texelFetch(CsmMap0, ivec3(_15273, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 1u)
                                                        {
                                                            _15334 = texelFetch(CsmMap1, ivec3(_15273, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 2u)
                                                        {
                                                            _15334 = texelFetch(CsmMap2, ivec3(_15273, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15334 = texelFetch(CsmMap3, ivec3(_15273, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15351 = clamp(ivec2(_9996) + ivec2(0, 1), ivec2(0), ivec2(_9985));
                                                    float _15412;
                                                    do
                                                    {
                                                        if (_9376 == 0u)
                                                        {
                                                            _15412 = texelFetch(CsmMap0, ivec3(_15351, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 1u)
                                                        {
                                                            _15412 = texelFetch(CsmMap1, ivec3(_15351, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 2u)
                                                        {
                                                            _15412 = texelFetch(CsmMap2, ivec3(_15351, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15412 = texelFetch(CsmMap3, ivec3(_15351, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15429 = clamp(ivec2(_9996) + ivec2(1), ivec2(0), ivec2(_9985));
                                                    float _15490;
                                                    do
                                                    {
                                                        if (_9376 == 0u)
                                                        {
                                                            _15490 = texelFetch(CsmMap0, ivec3(_15429, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 1u)
                                                        {
                                                            _15490 = texelFetch(CsmMap1, ivec3(_15429, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9376 == 2u)
                                                        {
                                                            _15490 = texelFetch(CsmMap2, ivec3(_15429, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15490 = texelFetch(CsmMap3, ivec3(_15429, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15494 = (((((((((_9899[0] * _9900[0]) * float(_9969 <= _12922)) + ((_9899[1] * _9900[0]) * float(_9969 <= _14927))) + ((_9899[2] * _9900[0]) * float(_9969 <= _15007))) + ((_9899[0] * _9900[1]) * float(_9969 <= _15091))) + ((_9899[1] * _9900[1]) * float(_9969 <= _15169))) + ((_9899[2] * _9900[1]) * float(_9969 <= _15247))) + ((_9899[0] * _9900[2]) * float(_9969 <= _15334))) + ((_9899[1] * _9900[2]) * float(_9969 <= _15412))) + ((_9899[2] * _9900[2]) * float(_9969 <= _15490));
                                                    _12917 = _15494;
                                                }
                                                else
                                                {
                                                    float _12919;
                                                    if (_775.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10097 = floor(_9988);
                                                        vec2 _9907 = _9988 - _10097;
                                                        ivec2 _10119 = clamp(ivec2(_10097), ivec2(0), ivec2(_9985));
                                                        float _12911;
                                                        do
                                                        {
                                                            if (_9376 == 0u)
                                                            {
                                                                _12911 = texelFetch(CsmMap0, ivec3(_10119, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 1u)
                                                            {
                                                                _12911 = texelFetch(CsmMap1, ivec3(_10119, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 2u)
                                                            {
                                                                _12911 = texelFetch(CsmMap2, ivec3(_10119, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12911 = texelFetch(CsmMap3, ivec3(_10119, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15510 = clamp(ivec2(_10097) + ivec2(1, 0), ivec2(0), ivec2(_9985));
                                                        float _15581;
                                                        do
                                                        {
                                                            if (_9376 == 0u)
                                                            {
                                                                _15581 = texelFetch(CsmMap0, ivec3(_15510, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 1u)
                                                            {
                                                                _15581 = texelFetch(CsmMap1, ivec3(_15510, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 2u)
                                                            {
                                                                _15581 = texelFetch(CsmMap2, ivec3(_15510, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15581 = texelFetch(CsmMap3, ivec3(_15510, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15602 = clamp(ivec2(_10097) + ivec2(0, 1), ivec2(0), ivec2(_9985));
                                                        float _15673;
                                                        do
                                                        {
                                                            if (_9376 == 0u)
                                                            {
                                                                _15673 = texelFetch(CsmMap0, ivec3(_15602, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 1u)
                                                            {
                                                                _15673 = texelFetch(CsmMap1, ivec3(_15602, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 2u)
                                                            {
                                                                _15673 = texelFetch(CsmMap2, ivec3(_15602, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15673 = texelFetch(CsmMap3, ivec3(_15602, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15688 = clamp(ivec2(_10097) + ivec2(1), ivec2(0), ivec2(_9985));
                                                        float _15759;
                                                        do
                                                        {
                                                            if (_9376 == 0u)
                                                            {
                                                                _15759 = texelFetch(CsmMap0, ivec3(_15688, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 1u)
                                                            {
                                                                _15759 = texelFetch(CsmMap1, ivec3(_15688, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 2u)
                                                            {
                                                                _15759 = texelFetch(CsmMap2, ivec3(_15688, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15759 = texelFetch(CsmMap3, ivec3(_15688, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12919 = (((((1.0 - _9907.x) * (1.0 - _9907.y)) * float(_9969 <= _12911)) + ((_9907.x * (1.0 - _9907.y)) * float(_9969 <= _15581))) + (((1.0 - _9907.x) * _9907.y) * float(_9969 <= _15673))) + ((_9907.x * _9907.y) * float(_9969 <= _15759));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10161 = clamp(ivec2(floor(_9982)), ivec2(0), ivec2(_9985));
                                                        float _12907;
                                                        do
                                                        {
                                                            if (_9376 == 0u)
                                                            {
                                                                _12907 = texelFetch(CsmMap0, ivec3(_10161, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 1u)
                                                            {
                                                                _12907 = texelFetch(CsmMap1, ivec3(_10161, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9376 == 2u)
                                                            {
                                                                _12907 = texelFetch(CsmMap2, ivec3(_10161, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12907 = texelFetch(CsmMap3, ivec3(_10161, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12919 = float(_9969 <= _12907);
                                                    }
                                                    _12917 = _12919;
                                                }
                                                _12926 = _12917;
                                                break;
                                            } while(false);
                                            _12927 = mix(_12896, _12926, clamp((i_viewDepth - (_775.Csm.cascades[_12876].splitFar - _9348)) / _9348, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12927 = _12896;
                                        }
                                        _12928 = _12927;
                                        break;
                                    } while(false);
                                    _12929 = _12928;
                                    break;
                                } while(false);
                                vec3 _5232 = -_1621.SunLight.direction;
                                vec3 _5239 = (_1621.SunLight.color * _1621.SunLight.intensity) * ((_4824 > 0.5) ? _12929 : 1.0);
                                vec3 _12978;
                                if (_5191 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10453 = (_12679 * _5197) - _1621.SunLight.direction;
                                    float _10456 = dot(_10453, _10453);
                                    vec3 _10462 = _10453 * inversesqrt(_10456);
                                    bvec3 _10464 = bvec3(_10456 > 9.9999999392252902907785028219223e-09);
                                    _12978 = ((((_5239 * _12681) * _5188) * pow(clamp(dot(_4932, -vec3(_10464.x ? _10462.x : _5232.x, _10464.y ? _10462.y : _5232.y, _10464.z ? _10462.z : _5232.z)), 0.0, 1.0), max(_5200, 0.5))) * max(_5191, 0.0)) * exp(-max(_5194, 0.0));
                                }
                                else
                                {
                                    _12978 = vec3(0.0);
                                }
                                float _10420 = dot(_12679, _5232);
                                _13006 = _12978 + ((((_5239 * _12681) * _5188) * ((max(0.0, (_10420 + _5205) / (1.0 + _5205)) - max(0.0, _10420)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _13006 = vec3(0.0);
                            }
                            uvec3 _10493 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1674.ClusterGridData.tileSizePx)), uvec2(_1674.ClusterGridData.gridX - 1u, _1674.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1674.ClusterGridData.zNear)) * _1674.ClusterGridData.sliceScale) + _1674.ClusterGridData.sliceBias), 0.0, float(_1674.ClusterGridData.gridZ - 1u))));
                            uint _10559 = (_10493.x + (_10493.y * _1674.ClusterGridData.gridX)) + ((_10493.z * _1674.ClusterGridData.gridX) * _1674.ClusterGridData.gridY);
                            vec3 _13005;
                            _13005 = _13006;
                            mat4 _12308[6];
                            mat4 _12318[6];
                            vec3 _13452;
                            for (uint _13004 = 0u; _13004 < LightGrid_1._data[_10559].count; _13005 = _13452, _13004++)
                            {
                                uint _5308 = LightGrid_1._data[_10559].offset + _13004;
                                if (LightIndexList_1._data[_5308] < _1674.ClusterGridData.numPointLights)
                                {
                                    vec3 _5338 = PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].position - i_worldPos;
                                    float _5340 = length(_5338);
                                    vec3 _5345 = _5338 / vec3(max(_5340, 9.9999997473787516355514526367188e-05));
                                    float _10567 = _5340 / PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].radius;
                                    float _10570 = _10567 * _10567;
                                    float _10575 = clamp(1.0 - (_10570 * _10570), 0.0, 1.0);
                                    float _10583 = (_10575 * _10575) / max(_5340 * _5340, 9.9999997473787516355514526367188e-05);
                                    vec3 _13453;
                                    if (_10583 > 0.0)
                                    {
                                        float _13091;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].flags & 8u) == 0u)
                                            {
                                                _13091 = 1.0;
                                                break;
                                            }
                                            float _13090;
                                            do
                                            {
                                                if (_4824 < 0.5)
                                                {
                                                    _13090 = 1.0;
                                                    break;
                                                }
                                                vec4 _12316 = _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].posType;
                                                vec4 _12317 = _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].params;
                                                _12318[0] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].vp[0u]);
                                                _12318[1] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].vp[1u]);
                                                _12318[2] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].vp[2u]);
                                                _12318[3] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].vp[3u]);
                                                _12318[4] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].vp[4u]);
                                                _12318[5] = spvWorkaroundRowMajor(_1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].vp[5u]);
                                                float _10667 = length(i_worldPos - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].posType.xyz);
                                                float _10677 = dot(_12679, i_worldPos - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].posType.xyz) / max(_10667, 9.9999997473787516355514526367188e-05);
                                                vec3 _10695 = i_worldPos + (_12679 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10667) / _12317.z) * sqrt(clamp(1.0 - (_10677 * _10677), 0.0, 1.0)))));
                                                vec3 _10700 = _10695 - _1292.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex].posType.xyz;
                                                vec3 _10611 = _10700;
                                                uint _13079;
                                                if (_12316.w < 0.5)
                                                {
                                                    vec3 _10613 = abs(_10700);
                                                    uint _13080;
                                                    if ((_10613.x >= _10613.y) && (_10613.x >= _10613.z))
                                                    {
                                                        _13080 = (_10611.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13081;
                                                        if (_10613.y >= _10613.z)
                                                        {
                                                            _13081 = (_10611.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13081 = (_10611.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13080 = _13081;
                                                    }
                                                    _13079 = _13080;
                                                }
                                                else
                                                {
                                                    _13079 = 0u;
                                                }
                                                if (_13079 >= uint(_12317.y))
                                                {
                                                    _13090 = 1.0;
                                                    break;
                                                }
                                                vec4 _10614 = vec4(_10695, 1.0) * _12318[_13079];
                                                if (_10614.w <= _12317.x)
                                                {
                                                    _13090 = 1.0;
                                                    break;
                                                }
                                                float _10769 = _10614.x / _10614.w;
                                                float _10774 = _10614.y / _10614.w;
                                                if ((_12316.w >= 0.5) && ((abs(_10769) > 1.0) || (abs(_10774) > 1.0)))
                                                {
                                                    _13090 = 1.0;
                                                    break;
                                                }
                                                int _10794 = int(_12317.z);
                                                int _10806 = clamp(int(roundEven((((clamp(_10769, -1.0, 1.0) * 0.5) + 0.5) * float(_10794)) - 0.5)), 0, _10794 - 1);
                                                int _10818 = clamp(int(roundEven(((0.5 - (clamp(_10774, -1.0, 1.0) * 0.5)) * float(_10794)) - 0.5)), 0, _10794 - 1);
                                                int _10822 = int(_13079) * _10794;
                                                int _10826 = (_10822 + _10794) - 1;
                                                float _10831 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10614.w);
                                                int _10853 = clamp(_10806 + (-1), 0, _10794 - 1);
                                                int _10865 = clamp(clamp(_10818 + (-1), 0, _10794 - 1) + _10822, _10822, _10826);
                                                float _13086;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 0u)
                                                    {
                                                        _13086 = texelFetch(PointShadowMap0, ivec3(_10853, _10865, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 1u)
                                                    {
                                                        _13086 = texelFetch(PointShadowMap1, ivec3(_10853, _10865, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 2u)
                                                    {
                                                        _13086 = texelFetch(PointShadowMap2, ivec3(_10853, _10865, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13086 = texelFetch(PointShadowMap3, ivec3(_10853, _10865, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14206 = clamp(_10806, 0, _10794 - 1);
                                                int _14211 = clamp(clamp(_10818 + (-1), 0, _10794 - 1) + _10822, _10822, _10826);
                                                float _14268;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 0u)
                                                    {
                                                        _14268 = texelFetch(PointShadowMap0, ivec3(_14206, _14211, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 1u)
                                                    {
                                                        _14268 = texelFetch(PointShadowMap1, ivec3(_14206, _14211, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 2u)
                                                    {
                                                        _14268 = texelFetch(PointShadowMap2, ivec3(_14206, _14211, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14268 = texelFetch(PointShadowMap3, ivec3(_14206, _14211, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14287 = clamp(_10806 + 1, 0, _10794 - 1);
                                                int _14292 = clamp(clamp(_10818 + (-1), 0, _10794 - 1) + _10822, _10822, _10826);
                                                float _14349;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 0u)
                                                    {
                                                        _14349 = texelFetch(PointShadowMap0, ivec3(_14287, _14292, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 1u)
                                                    {
                                                        _14349 = texelFetch(PointShadowMap1, ivec3(_14287, _14292, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 2u)
                                                    {
                                                        _14349 = texelFetch(PointShadowMap2, ivec3(_14287, _14292, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14349 = texelFetch(PointShadowMap3, ivec3(_14287, _14292, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14374 = clamp(_10806 + (-1), 0, _10794 - 1);
                                                int _14379 = clamp(clamp(_10818, 0, _10794 - 1) + _10822, _10822, _10826);
                                                float _14436;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 0u)
                                                    {
                                                        _14436 = texelFetch(PointShadowMap0, ivec3(_14374, _14379, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 1u)
                                                    {
                                                        _14436 = texelFetch(PointShadowMap1, ivec3(_14374, _14379, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 2u)
                                                    {
                                                        _14436 = texelFetch(PointShadowMap2, ivec3(_14374, _14379, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14436 = texelFetch(PointShadowMap3, ivec3(_14374, _14379, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14453 = clamp(_10806, 0, _10794 - 1);
                                                int _14458 = clamp(clamp(_10818, 0, _10794 - 1) + _10822, _10822, _10826);
                                                float _14515;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 0u)
                                                    {
                                                        _14515 = texelFetch(PointShadowMap0, ivec3(_14453, _14458, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 1u)
                                                    {
                                                        _14515 = texelFetch(PointShadowMap1, ivec3(_14453, _14458, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 2u)
                                                    {
                                                        _14515 = texelFetch(PointShadowMap2, ivec3(_14453, _14458, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14515 = texelFetch(PointShadowMap3, ivec3(_14453, _14458, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14532 = clamp(_10806 + 1, 0, _10794 - 1);
                                                int _14537 = clamp(clamp(_10818, 0, _10794 - 1) + _10822, _10822, _10826);
                                                float _14594;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 0u)
                                                    {
                                                        _14594 = texelFetch(PointShadowMap0, ivec3(_14532, _14537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 1u)
                                                    {
                                                        _14594 = texelFetch(PointShadowMap1, ivec3(_14532, _14537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 2u)
                                                    {
                                                        _14594 = texelFetch(PointShadowMap2, ivec3(_14532, _14537, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14594 = texelFetch(PointShadowMap3, ivec3(_14532, _14537, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14622 = clamp(_10806 + (-1), 0, _10794 - 1);
                                                int _14627 = clamp(clamp(_10818 + 1, 0, _10794 - 1) + _10822, _10822, _10826);
                                                float _14684;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 0u)
                                                    {
                                                        _14684 = texelFetch(PointShadowMap0, ivec3(_14622, _14627, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 1u)
                                                    {
                                                        _14684 = texelFetch(PointShadowMap1, ivec3(_14622, _14627, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 2u)
                                                    {
                                                        _14684 = texelFetch(PointShadowMap2, ivec3(_14622, _14627, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14684 = texelFetch(PointShadowMap3, ivec3(_14622, _14627, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14701 = clamp(_10806, 0, _10794 - 1);
                                                int _14706 = clamp(clamp(_10818 + 1, 0, _10794 - 1) + _10822, _10822, _10826);
                                                float _14763;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 0u)
                                                    {
                                                        _14763 = texelFetch(PointShadowMap0, ivec3(_14701, _14706, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 1u)
                                                    {
                                                        _14763 = texelFetch(PointShadowMap1, ivec3(_14701, _14706, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 2u)
                                                    {
                                                        _14763 = texelFetch(PointShadowMap2, ivec3(_14701, _14706, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14763 = texelFetch(PointShadowMap3, ivec3(_14701, _14706, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14780 = clamp(_10806 + 1, 0, _10794 - 1);
                                                int _14785 = clamp(clamp(_10818 + 1, 0, _10794 - 1) + _10822, _10822, _10826);
                                                float _14842;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 0u)
                                                    {
                                                        _14842 = texelFetch(PointShadowMap0, ivec3(_14780, _14785, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 1u)
                                                    {
                                                        _14842 = texelFetch(PointShadowMap1, ivec3(_14780, _14785, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].shadowIndex == 2u)
                                                    {
                                                        _14842 = texelFetch(PointShadowMap2, ivec3(_14780, _14785, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14842 = texelFetch(PointShadowMap3, ivec3(_14780, _14785, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13090 = ((((((((float(_13086 >= (_10614.w - _10831)) + ((_14268 >= (_10614.w - _10831)) ? 2.0 : 0.0)) + float(_14349 >= (_10614.w - _10831))) + ((_14436 >= (_10614.w - _10831)) ? 2.0 : 0.0)) + ((_14515 >= (_10614.w - _10831)) ? 4.0 : 0.0)) + ((_14594 >= (_10614.w - _10831)) ? 2.0 : 0.0)) + float(_14684 >= (_10614.w - _10831))) + ((_14763 >= (_10614.w - _10831)) ? 2.0 : 0.0)) + float(_14842 >= (_10614.w - _10831))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13091 = _13090;
                                            break;
                                        } while(false);
                                        vec3 _5376 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5308]].intensity) * _10583) * (((_5191 > 0.001000000047497451305389404296875) && (_4824 > 0.5)) ? _13091 : 1.0);
                                        vec3 _13108;
                                        if (_5191 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11033 = _5345 + (_12679 * _5197);
                                            float _11036 = dot(_11033, _11033);
                                            vec3 _11042 = _11033 * inversesqrt(_11036);
                                            bvec3 _11044 = bvec3(_11036 > 9.9999999392252902907785028219223e-09);
                                            _13108 = ((((_5376 * _12681) * _5188) * pow(clamp(dot(_4932, -vec3(_11044.x ? _11042.x : _5345.x, _11044.y ? _11042.y : _5345.y, _11044.z ? _11042.z : _5345.z)), 0.0, 1.0), max(_5200, 0.5))) * max(_5191, 0.0)) * exp(-max(_5194, 0.0));
                                        }
                                        else
                                        {
                                            _13108 = vec3(0.0);
                                        }
                                        float _11000 = dot(_12679, _5345);
                                        _13453 = _13005 + (_13108 + ((((_5376 * _12681) * _5188) * ((max(0.0, (_11000 + _5205) / (1.0 + _5205)) - max(0.0, _11000)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13453 = _13005;
                                    }
                                    _13452 = _13453;
                                }
                                else
                                {
                                    uint _5395 = LightIndexList_1._data[_5308] - _1674.ClusterGridData.numPointLights;
                                    vec3 _5422 = SpotLightsBuffer_1._data[_5395].position - i_worldPos;
                                    float _5424 = length(_5422);
                                    vec3 _5429 = _5422 / vec3(max(_5424, 9.9999997473787516355514526367188e-05));
                                    float _11076 = _5424 / SpotLightsBuffer_1._data[_5395].radius;
                                    float _11079 = _11076 * _11076;
                                    float _11084 = clamp(1.0 - (_11079 * _11079), 0.0, 1.0);
                                    float _11101 = clamp((dot(-_5429, SpotLightsBuffer_1._data[_5395].direction) * SpotLightsBuffer_1._data[_5395].spotScale) + SpotLightsBuffer_1._data[_5395].spotOffset, 0.0, 1.0);
                                    float _5445 = ((_11084 * _11084) / max(_5424 * _5424, 9.9999997473787516355514526367188e-05)) * (_11101 * _11101);
                                    vec3 _13454;
                                    if (_5445 > 0.0)
                                    {
                                        float _13049;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5395].flags & 8u) == 0u)
                                            {
                                                _13049 = 1.0;
                                                break;
                                            }
                                            float _13048;
                                            do
                                            {
                                                if (_4824 < 0.5)
                                                {
                                                    _13048 = 1.0;
                                                    break;
                                                }
                                                vec4 _12306 = _1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].posType;
                                                vec4 _12307 = _1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].params;
                                                _12308[0] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].vp[0u]);
                                                _12308[1] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].vp[1u]);
                                                _12308[2] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].vp[2u]);
                                                _12308[3] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].vp[3u]);
                                                _12308[4] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].vp[4u]);
                                                _12308[5] = spvWorkaroundRowMajor(_1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].vp[5u]);
                                                float _11188 = length(i_worldPos - _1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].posType.xyz);
                                                float _11198 = dot(_12679, i_worldPos - _1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].posType.xyz) / max(_11188, 9.9999997473787516355514526367188e-05);
                                                vec3 _11216 = i_worldPos + (_12679 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11188) / _12307.z) * sqrt(clamp(1.0 - (_11198 * _11198), 0.0, 1.0)))));
                                                vec3 _11221 = _11216 - _1292.PointShadows[SpotLightsBuffer_1._data[_5395].shadowIndex].posType.xyz;
                                                vec3 _11132 = _11221;
                                                uint _13037;
                                                if (_12306.w < 0.5)
                                                {
                                                    vec3 _11134 = abs(_11221);
                                                    uint _13038;
                                                    if ((_11134.x >= _11134.y) && (_11134.x >= _11134.z))
                                                    {
                                                        _13038 = (_11132.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13039;
                                                        if (_11134.y >= _11134.z)
                                                        {
                                                            _13039 = (_11132.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13039 = (_11132.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13038 = _13039;
                                                    }
                                                    _13037 = _13038;
                                                }
                                                else
                                                {
                                                    _13037 = 0u;
                                                }
                                                if (_13037 >= uint(_12307.y))
                                                {
                                                    _13048 = 1.0;
                                                    break;
                                                }
                                                vec4 _11135 = vec4(_11216, 1.0) * _12308[_13037];
                                                if (_11135.w <= _12307.x)
                                                {
                                                    _13048 = 1.0;
                                                    break;
                                                }
                                                float _11290 = _11135.x / _11135.w;
                                                float _11295 = _11135.y / _11135.w;
                                                if ((_12306.w >= 0.5) && ((abs(_11290) > 1.0) || (abs(_11295) > 1.0)))
                                                {
                                                    _13048 = 1.0;
                                                    break;
                                                }
                                                int _11315 = int(_12307.z);
                                                int _11327 = clamp(int(roundEven((((clamp(_11290, -1.0, 1.0) * 0.5) + 0.5) * float(_11315)) - 0.5)), 0, _11315 - 1);
                                                int _11339 = clamp(int(roundEven(((0.5 - (clamp(_11295, -1.0, 1.0) * 0.5)) * float(_11315)) - 0.5)), 0, _11315 - 1);
                                                int _11343 = int(_13037) * _11315;
                                                int _11347 = (_11343 + _11315) - 1;
                                                float _11352 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11135.w);
                                                int _11374 = clamp(_11327 + (-1), 0, _11315 - 1);
                                                int _11386 = clamp(clamp(_11339 + (-1), 0, _11315 - 1) + _11343, _11343, _11347);
                                                float _13044;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 0u)
                                                    {
                                                        _13044 = texelFetch(PointShadowMap0, ivec3(_11374, _11386, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 1u)
                                                    {
                                                        _13044 = texelFetch(PointShadowMap1, ivec3(_11374, _11386, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 2u)
                                                    {
                                                        _13044 = texelFetch(PointShadowMap2, ivec3(_11374, _11386, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13044 = texelFetch(PointShadowMap3, ivec3(_11374, _11386, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13548 = clamp(_11327, 0, _11315 - 1);
                                                int _13553 = clamp(clamp(_11339 + (-1), 0, _11315 - 1) + _11343, _11343, _11347);
                                                float _13610;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 0u)
                                                    {
                                                        _13610 = texelFetch(PointShadowMap0, ivec3(_13548, _13553, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 1u)
                                                    {
                                                        _13610 = texelFetch(PointShadowMap1, ivec3(_13548, _13553, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 2u)
                                                    {
                                                        _13610 = texelFetch(PointShadowMap2, ivec3(_13548, _13553, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13610 = texelFetch(PointShadowMap3, ivec3(_13548, _13553, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13629 = clamp(_11327 + 1, 0, _11315 - 1);
                                                int _13634 = clamp(clamp(_11339 + (-1), 0, _11315 - 1) + _11343, _11343, _11347);
                                                float _13691;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 0u)
                                                    {
                                                        _13691 = texelFetch(PointShadowMap0, ivec3(_13629, _13634, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 1u)
                                                    {
                                                        _13691 = texelFetch(PointShadowMap1, ivec3(_13629, _13634, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 2u)
                                                    {
                                                        _13691 = texelFetch(PointShadowMap2, ivec3(_13629, _13634, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13691 = texelFetch(PointShadowMap3, ivec3(_13629, _13634, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13716 = clamp(_11327 + (-1), 0, _11315 - 1);
                                                int _13721 = clamp(clamp(_11339, 0, _11315 - 1) + _11343, _11343, _11347);
                                                float _13778;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 0u)
                                                    {
                                                        _13778 = texelFetch(PointShadowMap0, ivec3(_13716, _13721, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 1u)
                                                    {
                                                        _13778 = texelFetch(PointShadowMap1, ivec3(_13716, _13721, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 2u)
                                                    {
                                                        _13778 = texelFetch(PointShadowMap2, ivec3(_13716, _13721, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13778 = texelFetch(PointShadowMap3, ivec3(_13716, _13721, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13795 = clamp(_11327, 0, _11315 - 1);
                                                int _13800 = clamp(clamp(_11339, 0, _11315 - 1) + _11343, _11343, _11347);
                                                float _13857;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 0u)
                                                    {
                                                        _13857 = texelFetch(PointShadowMap0, ivec3(_13795, _13800, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 1u)
                                                    {
                                                        _13857 = texelFetch(PointShadowMap1, ivec3(_13795, _13800, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 2u)
                                                    {
                                                        _13857 = texelFetch(PointShadowMap2, ivec3(_13795, _13800, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13857 = texelFetch(PointShadowMap3, ivec3(_13795, _13800, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13874 = clamp(_11327 + 1, 0, _11315 - 1);
                                                int _13879 = clamp(clamp(_11339, 0, _11315 - 1) + _11343, _11343, _11347);
                                                float _13936;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 0u)
                                                    {
                                                        _13936 = texelFetch(PointShadowMap0, ivec3(_13874, _13879, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 1u)
                                                    {
                                                        _13936 = texelFetch(PointShadowMap1, ivec3(_13874, _13879, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 2u)
                                                    {
                                                        _13936 = texelFetch(PointShadowMap2, ivec3(_13874, _13879, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13936 = texelFetch(PointShadowMap3, ivec3(_13874, _13879, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13964 = clamp(_11327 + (-1), 0, _11315 - 1);
                                                int _13969 = clamp(clamp(_11339 + 1, 0, _11315 - 1) + _11343, _11343, _11347);
                                                float _14026;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 0u)
                                                    {
                                                        _14026 = texelFetch(PointShadowMap0, ivec3(_13964, _13969, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 1u)
                                                    {
                                                        _14026 = texelFetch(PointShadowMap1, ivec3(_13964, _13969, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 2u)
                                                    {
                                                        _14026 = texelFetch(PointShadowMap2, ivec3(_13964, _13969, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14026 = texelFetch(PointShadowMap3, ivec3(_13964, _13969, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14043 = clamp(_11327, 0, _11315 - 1);
                                                int _14048 = clamp(clamp(_11339 + 1, 0, _11315 - 1) + _11343, _11343, _11347);
                                                float _14105;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 0u)
                                                    {
                                                        _14105 = texelFetch(PointShadowMap0, ivec3(_14043, _14048, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 1u)
                                                    {
                                                        _14105 = texelFetch(PointShadowMap1, ivec3(_14043, _14048, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 2u)
                                                    {
                                                        _14105 = texelFetch(PointShadowMap2, ivec3(_14043, _14048, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14105 = texelFetch(PointShadowMap3, ivec3(_14043, _14048, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14122 = clamp(_11327 + 1, 0, _11315 - 1);
                                                int _14127 = clamp(clamp(_11339 + 1, 0, _11315 - 1) + _11343, _11343, _11347);
                                                float _14184;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 0u)
                                                    {
                                                        _14184 = texelFetch(PointShadowMap0, ivec3(_14122, _14127, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 1u)
                                                    {
                                                        _14184 = texelFetch(PointShadowMap1, ivec3(_14122, _14127, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5395].shadowIndex == 2u)
                                                    {
                                                        _14184 = texelFetch(PointShadowMap2, ivec3(_14122, _14127, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14184 = texelFetch(PointShadowMap3, ivec3(_14122, _14127, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13048 = ((((((((float(_13044 >= (_11135.w - _11352)) + ((_13610 >= (_11135.w - _11352)) ? 2.0 : 0.0)) + float(_13691 >= (_11135.w - _11352))) + ((_13778 >= (_11135.w - _11352)) ? 2.0 : 0.0)) + ((_13857 >= (_11135.w - _11352)) ? 4.0 : 0.0)) + ((_13936 >= (_11135.w - _11352)) ? 2.0 : 0.0)) + float(_14026 >= (_11135.w - _11352))) + ((_14105 >= (_11135.w - _11352)) ? 2.0 : 0.0)) + float(_14184 >= (_11135.w - _11352))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13049 = _13048;
                                            break;
                                        } while(false);
                                        vec3 _5472 = ((SpotLightsBuffer_1._data[_5395].color * SpotLightsBuffer_1._data[_5395].intensity) * _5445) * (((_5191 > 0.001000000047497451305389404296875) && (_4824 > 0.5)) ? _13049 : 1.0);
                                        vec3 _13069;
                                        if (_5191 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11554 = _5429 + (_12679 * _5197);
                                            float _11557 = dot(_11554, _11554);
                                            vec3 _11563 = _11554 * inversesqrt(_11557);
                                            bvec3 _11565 = bvec3(_11557 > 9.9999999392252902907785028219223e-09);
                                            _13069 = ((((_5472 * _12681) * _5188) * pow(clamp(dot(_4932, -vec3(_11565.x ? _11563.x : _5429.x, _11565.y ? _11563.y : _5429.y, _11565.z ? _11563.z : _5429.z)), 0.0, 1.0), max(_5200, 0.5))) * max(_5191, 0.0)) * exp(-max(_5194, 0.0));
                                        }
                                        else
                                        {
                                            _13069 = vec3(0.0);
                                        }
                                        float _11521 = dot(_12679, _5429);
                                        _13454 = _13005 + (_13069 + ((((_5472 * _12681) * _5188) * ((max(0.0, (_11521 + _5205) / (1.0 + _5205)) - max(0.0, _11521)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13454 = _13005;
                                    }
                                    _13452 = _13454;
                                }
                            }
                            _13144 = _5114 + (_13005 * _5208);
                        }
                        else
                        {
                            _13144 = _5114;
                        }
                        _13143 = _13144;
                    }
                    else
                    {
                        _13143 = _5114;
                    }
                    _13142 = _13143;
                }
                _13141 = _13142;
            }
            else
            {
                vec3 _13145;
                if (((i_sssH.w > 0.5) || ((_4752 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5517 = -_1621.SunLight.direction;
                    bvec3 _5518 = bvec3(_1611.Globals.hasSun != 0u);
                    vec3 _5527 = _1621.SunLight.color * _1621.SunLight.intensity;
                    bvec3 _5528 = bvec3(_1611.Globals.hasSun != 0u);
                    vec3 _12875;
                    do
                    {
                        float _11609 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11609 <= 0.001000000047497451305389404296875)
                        {
                            _12875 = _5114;
                            break;
                        }
                        float _11623 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11642 = clamp(min(clamp((dot(_12679, vec3(_5518.x ? _5517.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5518.y ? _5517.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5518.z ? _5517.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11623) / (1.0 + _11623), 0.0, 1.0), clamp(dot(_5114, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12681 * vec3(_5528.x ? _5527.x : vec3(1.0).x, _5528.y ? _5527.y : vec3(1.0).y, _5528.z ? _5527.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11623 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11650 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11642 * 2.0));
                        vec3 _11657 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11642 - 0.5) * 2.0));
                        bvec3 _11658 = bvec3(_11642 < 0.5);
                        vec3 _11659 = vec3(_11658.x ? _11650.x : _11657.x, _11658.y ? _11650.y : _11657.y, _11658.z ? _11650.z : _11657.z);
                        _12875 = mix(_5114, _5114 * (_11659 / vec3(max(dot(_11659, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11609));
                        break;
                    } while(false);
                    _13145 = _12875;
                }
                else
                {
                    _13145 = _5114;
                }
                _13141 = _13145;
            }
            _13140 = _13141;
        }
        else
        {
            _13140 = _5114;
        }
        vec3 _5556 = _13140 + i_emissive;
        vec3 _13261;
        if (_4759 == 1)
        {
            _13261 = _12681 + i_emissive;
        }
        else
        {
            vec3 _13262;
            if (_4759 == 2)
            {
                vec3 _5573 = -_1621.SunLight.direction;
                bvec3 _5574 = bvec3(_1611.Globals.hasSun != 0u);
                vec3 _5575 = vec3(_5574.x ? _5573.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5574.y ? _5573.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5574.z ? _5573.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5583 = _1621.SunLight.color * _1621.SunLight.intensity;
                bvec3 _5584 = bvec3(_1611.Globals.hasSun != 0u);
                float _11694 = clamp(dot(_12679, normalize(_4932 + _5575)), 0.0, 1.0);
                float _11712 = ((_11694 * _11694) * (-0.999997437000274658203125)) + 1.0;
                _13262 = _5556 + ((vec3(_5584.x ? _5583.x : vec3(1.0).x, _5584.y ? _5583.y : vec3(1.0).y, _5584.z ? _5583.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11712) * _11712, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12679, _4932), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12679, _5575), 0.0, 1.0));
            }
            else
            {
                vec3 _13263;
                if (_4759 == 3)
                {
                    vec3 _11733 = reflect(-_4932, _12679);
                    vec3 _11764 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11733.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11773 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11733.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11774 = bvec3(_11733.y >= 0.0);
                    vec3 _11782 = mix(vec3(0.07999999821186065673828125), _12681, vec3(0.85000002384185791015625));
                    _13263 = (_5556 * 0.3499999940395355224609375) + ((vec3(_11774.x ? _11764.x : _11773.x, _11774.y ? _11764.y : _11773.y, _11774.z ? _11764.z : _11773.z) * (_11782 + ((vec3(1.0) - _11782) * pow(clamp(1.0 - clamp(dot(_12679, _4932), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4961 * 0.75)));
                }
                else
                {
                    vec3 _13264;
                    if (_4759 == 4)
                    {
                        _13264 = (_12681 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12679, _4932), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13265;
                        if (_4759 == 5)
                        {
                            vec3 _5628 = -_1621.SunLight.direction;
                            bvec3 _5629 = bvec3(_1611.Globals.hasSun != 0u);
                            vec3 _5630 = vec3(_5629.x ? _5628.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5629.y ? _5628.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5629.z ? _5628.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5638 = _1621.SunLight.color * _1621.SunLight.intensity;
                            bvec3 _5639 = bvec3(_1611.Globals.hasSun != 0u);
                            vec3 _5640 = vec3(_5639.x ? _5638.x : vec3(1.0).x, _5639.y ? _5638.y : vec3(1.0).y, _5639.z ? _5638.z : vec3(1.0).z);
                            float _11836 = dot(_12679, _5630);
                            _13265 = ((((_12681 * _5640) * ((_11836 > 0.550000011920928955078125) ? 1.0 : ((_11836 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5640 * ((step(0.959999978542327880859375, clamp(dot(_12679, normalize(_4932 + _5630)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12679, _4932), 0.0, 1.0)) * 0.25)))) * _5926) + i_emissive;
                        }
                        else
                        {
                            vec3 _13266;
                            if (_4759 == 6)
                            {
                                vec3 _11885 = _12681 * 2.2000000476837158203125;
                                bvec3 _11886 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13266 = vec3(_11886.x ? i_emissive.x : _11885.x, _11886.y ? i_emissive.y : _11885.y, _11886.z ? i_emissive.z : _11885.z);
                            }
                            else
                            {
                                _13266 = _5556;
                            }
                            _13265 = _13266;
                        }
                        _13264 = _13265;
                    }
                    _13263 = _13264;
                }
                _13262 = _13263;
            }
            _13261 = _13262;
        }
        float _13278;
        if ((_4752 & 8388608u) != 0u)
        {
            _13278 = i_baseColor.w * _12678;
        }
        else
        {
            _13278 = i_baseColor.w;
        }
        vec3 _13276;
        if (_4764 > 0.0040000001899898052215576171875)
        {
            vec3 _5683 = -_1621.SunLight.direction;
            bvec3 _5684 = bvec3(_1611.Globals.hasSun != 0u);
            vec3 _5685 = vec3(_5684.x ? _5683.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5684.y ? _5683.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5684.z ? _5683.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5693 = _1621.SunLight.color * _1621.SunLight.intensity;
            bvec3 _5694 = bvec3(_1611.Globals.hasSun != 0u);
            float _11907 = clamp(dot(_12679, normalize(_4932 + _5685)), 0.0, 1.0);
            float _11925 = ((_11907 * _11907) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11946 = reflect(-_4932, _12679);
            vec3 _11977 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11946.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11986 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11946.y * (-2.5), 0.0, 1.0)));
            bvec3 _11987 = bvec3(_11946.y >= 0.0);
            _13276 = _13261 + ((((vec3(_5694.x ? _5693.x : vec3(1.0).x, _5694.y ? _5693.y : vec3(1.0).y, _5694.z ? _5693.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11925) * _11925, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12679, _4932), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12679, _5685), 0.0, 1.0)) + ((((vec3(_11987.x ? _11977.x : _11986.x, _11987.y ? _11977.y : _11986.y, _11987.z ? _11977.z : _11986.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12679, _4932), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4972, 5.0)))) * 0.550000011920928955078125)) * _4764);
        }
        else
        {
            _13276 = _13261;
        }
        vec3 _13279;
        float _13289;
        if (_4769 > 0.0040000001899898052215576171875)
        {
            float _5729 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4972, 5.0));
            vec3 _12017 = reflect(-_4932, _12679);
            vec3 _12048 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_12017.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _12057 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_12017.y * (-2.5), 0.0, 1.0)));
            bvec3 _12058 = bvec3(_12017.y >= 0.0);
            vec3 _12066 = mix(vec3(0.07999999821186065673828125), mix(_12681, vec3(1.0), vec3(_5729)), vec3(0.85000002384185791015625));
            _13289 = mix(_13278, clamp((_5729 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4769);
            _13279 = mix(_13276, (((vec3(_12058.x ? _12048.x : _12057.x, _12058.y ? _12048.y : _12057.y, _12058.z ? _12048.z : _12057.z) * (_12066 + ((vec3(1.0) - _12066) * pow(clamp(1.0 - clamp(dot(_12679, _4932), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4961 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13276 * 0.3499999940395355224609375), vec3(_4769));
        }
        else
        {
            _13289 = _13278;
            _13279 = _13276;
        }
        vec3 _13281;
        if (i_fogParams.z > 0.0)
        {
            _13281 = mix(_13279, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13281 = _13279;
        }
        vec3 _13283;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13282;
            if (_1611.Globals.hasSun != 0u)
            {
                _13282 = mix(i_aerialColor.xyz, _1621.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4932, -_1621.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13282 = i_aerialColor.xyz;
            }
            _13283 = mix(_13281, _13282, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13283 = _13281;
        }
        if (_4759 == 1)
        {
            vec3 _12095 = clamp(_13283, vec3(0.0), vec3(1.0));
            _13292 = vec4(mix(pow((_12095 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12095 * vec3(0.077399380505084991455078125), step(_12095, vec3(0.040449999272823333740234375))), _13289);
            break;
        }
        uint _5875 = (_1611.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13285;
        do
        {
            if (_5875 == 1u)
            {
                vec3 _12140 = max(_13283, vec3(0.0));
                vec3 _12158 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12140), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12140), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12140)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12185 = _12158 * _12158;
                vec3 _12188 = _12185 * _12185;
                vec3 _12213 = (((((((_12188 * 15.5) * _12185) - ((_12188 * 40.1399993896484375) * _12158)) + (_12188 * 31.95999908447265625)) - ((_12185 * 6.868000030517578125) * _12158)) + (_12185 * 0.4298000037670135498046875)) + (_12158 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12171 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12213), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12213), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12213)), vec3(0.0), vec3(1.0));
                _13285 = mix(vec3(0.0), pow(max(_12171, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12171));
                break;
            }
            if (_5875 == 2u)
            {
                vec3 _13284;
                do
                {
                    vec3 _12226 = max(_13283, vec3(0.0));
                    vec3 _12216 = _12226;
                    float _12234 = min(_12216.x, min(_12216.y, _12216.z));
                    _12216 = _12226 - vec3((_12234 < 0.07999999821186065673828125) ? (_12234 - ((6.25 * _12234) * _12234)) : 0.039999999105930328369140625);
                    float _12249 = _12216.x;
                    float _12251 = _12216.y;
                    float _12253 = _12216.z;
                    float _12255 = max(_12249, max(_12251, _12253));
                    if (_12255 < 0.7599999904632568359375)
                    {
                        _13284 = _12216;
                        break;
                    }
                    float _12265 = 1.0 - (0.057599999010562896728515625 / (_12255 + (-0.519999980926513671875)));
                    vec3 _12269 = _12216;
                    vec3 _12270 = _12269 * (_12265 / _12255);
                    _12216 = _12270;
                    _13284 = mix(_12270, vec3(_12265), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12255 - _12265)) + 1.0))));
                    break;
                } while(false);
                _13285 = _13284;
                break;
            }
            _13285 = clamp((_13283 * ((_13283 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13283 * ((_13283 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13292 = vec4(_13285, _13289);
        break;
    } while(false);
    _entryPointOutput = _13292;
}

