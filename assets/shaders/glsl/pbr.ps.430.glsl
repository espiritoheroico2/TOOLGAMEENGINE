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
    vec4 _13223;
    do
    {
        vec2 _4699 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4702 = dFdx(i_worldPos);
        vec3 _4705 = dFdy(i_worldPos);
        vec2 _4707 = dFdx(_4699);
        vec2 _4442 = _4707;
        vec2 _4709 = dFdy(_4699);
        vec2 _4443 = _4709;
        uint _4717 = uint(max(i_texInfo.z, 0.0) + 0.5);
        int _4724 = int((_4717 >> 1u) & 15u);
        float _4729 = float((_4717 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4734 = float((_4717 >> 12u) & 127u) * 0.0078740157186985015869140625;
        float _12609;
        vec3 _12612;
        if ((_4717 & 1u) != 0u)
        {
            vec4 _4756 = textureGrad(AlbedoMap, _4699, _4707, _4709);
            vec4 _4455 = _4756;
            _12612 = i_baseColor.xyz * _4756.xyz;
            _12609 = _4455.w;
        }
        else
        {
            _12612 = i_baseColor.xyz;
            _12609 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12609) < i_normalInfo.y))
        {
            discard;
        }
        uint _4786 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4789 = float(_4786 & 1u);
        uint _4792 = (_4786 >> 1u) & 63u;
        vec3 _4795 = normalize(i_normal);
        vec3 _12610;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _4806 = textureGrad(NormalMap, _4699, _4707, _4709);
            vec4 _4462 = _4806;
            vec2 _4811 = (_4806.xy * 2.0) - vec2(1.0);
            vec2 _4463 = _4811;
            vec3 _4465 = vec3(_4463.x, -_4463.y, (_4462.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4811, _4811))) : ((_4462.z * 2.0) - 1.0));
            vec3 _4835 = cross(_4705, _4795);
            vec3 _4838 = cross(_4795, _4702);
            vec3 _4847 = (_4835 * _4442.x) + (_4838 * _4443.x);
            vec3 _4856 = (_4835 * _4442.y) + (_4838 * _4443.y);
            float _4865 = inversesqrt(max(max(dot(_4847, _4847), dot(_4856, _4856)), 9.9999999600419720025001879548654e-13));
            _12610 = normalize(mix(_4795, normalize(((_4847 * (_4465.x * _4865)) + (_4856 * (_4465.y * _4865))) + (_4795 * _4465.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12610 = _4795;
        }
        vec3 _4897 = normalize(i_toCam);
        vec3 _4904 = dFdx(_12610);
        vec3 _4906 = dFdy(_12610);
        float _4926 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4904, _4904) + dot(_4906, _4906))), 0.0, 1.0)), 0.04500000178813934326171875);
        vec4 _4945 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        float _4946 = _4945.x;
        float _4951 = max(dot(_12610, _4897), 9.9999997473787516355514526367188e-05);
        vec3 _4955 = mix(vec3(0.039999999105930328369140625), _12612, vec3(i_material.x));
        vec2 _5882 = (clamp(vec2(clamp(_4951, 0.0, 1.0), clamp(_4926, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _5884 = ivec2(_5882);
        ivec2 _5868 = _5884;
        ivec2 _5888 = min((_5884 + ivec2(1)), ivec2(31));
        ivec2 _5869 = _5888;
        vec2 _5870 = _5882 - vec2(_5884);
        vec2 _4479 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_5884, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5869.x, _5868.y, 0).xy, 0).xy), vec2(_5870.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_5868.x, _5869.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5888, 0).xy, 0).xy), vec2(_5870.x)), vec2(_5870.y));
        vec3 _4967 = (_4955 * _4479.x) + vec3(_4479.y);
        float _4975 = 1.0 - clamp(_4479.x + _4479.y, 0.0, 1.0);
        vec3 _4982 = _4955 + ((vec3(1.0) - _4955) * vec3(0.0476190485060214996337890625));
        vec3 _4997 = _4967 + (((_4967 * _4982) * _4975) / max(vec3(1.0) - (_4982 * _4975), vec3(9.9999997473787516355514526367188e-05)));
        float _5975 = _4926 * _4926;
        float _5978 = clamp(1.0 - _5975, 0.0, 1.0);
        vec4 _5039 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4491 = _5039;
        vec3 _4493 = _12610;
        vec3 _6069 = (((((((_1881.Ibl.sh[0].xyz + (_1881.Ibl.sh[1].xyz * _4493.y)) + (_1881.Ibl.sh[2].xyz * _4493.z)) + (_1881.Ibl.sh[3].xyz * _4493.x)) + (_1881.Ibl.sh[4].xyz * (_4493.x * _4493.y))) + (_1881.Ibl.sh[5].xyz * (_4493.y * _4493.z))) + (_1881.Ibl.sh[6].xyz * (((3.0 * _4493.z) * _4493.z) - 1.0))) + (_1881.Ibl.sh[7].xyz * (_4493.x * _4493.z))) + (_1881.Ibl.sh[8].xyz * ((_4493.x * _4493.x) - (_4493.y * _4493.y)));
        vec3 _4495 = normalize(mix(_12610, (_12610 * (2.0 * dot(_12610, _4897))) - _4897, vec3(_5978 * (sqrt(_5978) + _5975))));
        vec3 _6156 = (((((((_1881.Ibl.sh[0].xyz + (_1881.Ibl.sh[1].xyz * _4495.y)) + (_1881.Ibl.sh[2].xyz * _4495.z)) + (_1881.Ibl.sh[3].xyz * _4495.x)) + (_1881.Ibl.sh[4].xyz * (_4495.x * _4495.y))) + (_1881.Ibl.sh[5].xyz * (_4495.y * _4495.z))) + (_1881.Ibl.sh[6].xyz * (((3.0 * _4495.z) * _4495.z) - 1.0))) + (_1881.Ibl.sh[7].xyz * (_4495.x * _4495.z))) + (_1881.Ibl.sh[8].xyz * ((_4495.x * _4495.x) - (_4495.y * _4495.y)));
        vec3 _12721;
        if (_1601.Globals.hasSun != 0u)
        {
            vec3 _12613;
            do
            {
                float _6448 = clamp(dot(_12610, -_1611.SunLight.direction), 0.0, 1.0);
                if (_6448 <= 0.0)
                {
                    _12613 = vec3(0.0);
                    break;
                }
                vec3 _6457 = normalize(_4897 - _1611.SunLight.direction);
                float _6463 = max(dot(_12610, _4897), 9.9999997473787516355514526367188e-05);
                float _6468 = clamp(dot(_12610, _6457), 0.0, 1.0);
                vec3 _6479 = mix(vec3(0.039999999105930328369140625), _12612, vec3(i_material.x));
                float _6523 = clamp(1.0 - clamp(dot(_4897, _6457), 0.0, 1.0), 0.0, 1.0);
                float _6526 = _6523 * _6523;
                vec3 _6537 = _6479 + ((vec3(1.0) - _6479) * ((_6526 * _6526) * _6523));
                float _6545 = max(_4926, 0.04500000178813934326171875);
                float _6548 = _6545 * _6545;
                float _6551 = _6548 * _6548;
                float _6559 = max(((_6468 * _6468) * (_6551 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6573 = max(_4926, 0.04500000178813934326171875);
                float _6580 = ((_6573 * _6573) * _6573) * _6573;
                _12613 = ((((((vec3(1.0) - _6537) * (1.0 - i_material.x)) * _12612) * vec3(0.3183098733425140380859375)) + (_6537 * ((_6551 / ((3.1415927410125732421875 * _6559) * _6559)) * (0.5 / max((_6448 * sqrt(((_6463 * _6463) * (1.0 - _6580)) + _6580)) + (_6463 * sqrt(((_6448 * _6448) * (1.0 - _6580)) + _6580)), 9.9999997473787516355514526367188e-06))))) * (_1611.SunLight.color * _1611.SunLight.intensity)) * _6448;
                break;
            } while(false);
            vec3 _12692;
            if ((_4789 > 0.5) && any(greaterThan(_12613, vec3(0.0))))
            {
                float _12667;
                do
                {
                    if (i_sunFromRt > 0.5)
                    {
                        _12667 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12666;
                    do
                    {
                        uint _12614;
                        _12614 = 0u;
                        uint _6671;
                        for (; (_12614 < _771.Csm.cascadeCount) && (i_viewDepth > _771.Csm.cascades[_12614].splitFar); _12614 = _6671)
                        {
                            _6671 = _12614 + uint(1);
                        }
                        if (_12614 >= _771.Csm.cascadeCount)
                        {
                            _12666 = 1.0;
                            break;
                        }
                        float _12634;
                        do
                        {
                            vec4 _6805 = vec4(i_worldPos + (_12610 * (_771.Csm.normalBias * _771.Csm.cascades[_12614].texelWorldSize)), 1.0) * _771.Csm.cascades[_12614].viewProj;
                            vec3 _6746 = _6805.xyz;
                            if (any(greaterThan(abs(_6805.xy), vec2(1.0))) || (_6746.z > 1.0))
                            {
                                _12634 = 1.0;
                                break;
                            }
                            float _6825 = _6746.z - (_771.Csm.depthBias / _771.Csm.cascades[_12614].depthRange);
                            vec2 _6838 = vec2((_6746.x * 0.5) + 0.5, 0.5 - (_6746.y * 0.5)) * _771.Csm.shadowMapSize;
                            int _6841 = int(_771.Csm.shadowMapSize) - 1;
                            vec2 _6844 = _6838 - vec2(0.5);
                            float _12625;
                            if (_771.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6852 = floor(_6838);
                                vec2 _6754 = _6844 - _6852;
                                float _6755[3] = float[]((0.5 * (0.5 - _6754.x)) * (0.5 - _6754.x), 0.75 - (_6754.x * _6754.x), (0.5 * (0.5 + _6754.x)) * (0.5 + _6754.x));
                                float _6756[3] = float[]((0.5 * (0.5 - _6754.y)) * (0.5 - _6754.y), 0.75 - (_6754.y * _6754.y), (0.5 * (0.5 + _6754.y)) * (0.5 + _6754.y));
                                ivec2 _6922 = clamp(ivec2(_6852) + ivec2(-1), ivec2(0), ivec2(_6841));
                                float _12630;
                                do
                                {
                                    if (_12614 == 0u)
                                    {
                                        _12630 = texelFetch(CsmMap0, ivec3(_6922, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 1u)
                                    {
                                        _12630 = texelFetch(CsmMap1, ivec3(_6922, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 2u)
                                    {
                                        _12630 = texelFetch(CsmMap2, ivec3(_6922, 0).xy, 0).x;
                                        break;
                                    }
                                    _12630 = texelFetch(CsmMap3, ivec3(_6922, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18858 = clamp(ivec2(_6852) + ivec2(0, -1), ivec2(0), ivec2(_6841));
                                float _18919;
                                do
                                {
                                    if (_12614 == 0u)
                                    {
                                        _18919 = texelFetch(CsmMap0, ivec3(_18858, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 1u)
                                    {
                                        _18919 = texelFetch(CsmMap1, ivec3(_18858, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 2u)
                                    {
                                        _18919 = texelFetch(CsmMap2, ivec3(_18858, 0).xy, 0).x;
                                        break;
                                    }
                                    _18919 = texelFetch(CsmMap3, ivec3(_18858, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18938 = clamp(ivec2(_6852) + ivec2(1, -1), ivec2(0), ivec2(_6841));
                                float _18999;
                                do
                                {
                                    if (_12614 == 0u)
                                    {
                                        _18999 = texelFetch(CsmMap0, ivec3(_18938, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 1u)
                                    {
                                        _18999 = texelFetch(CsmMap1, ivec3(_18938, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 2u)
                                    {
                                        _18999 = texelFetch(CsmMap2, ivec3(_18938, 0).xy, 0).x;
                                        break;
                                    }
                                    _18999 = texelFetch(CsmMap3, ivec3(_18938, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19022 = clamp(ivec2(_6852) + ivec2(-1, 0), ivec2(0), ivec2(_6841));
                                float _19083;
                                do
                                {
                                    if (_12614 == 0u)
                                    {
                                        _19083 = texelFetch(CsmMap0, ivec3(_19022, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 1u)
                                    {
                                        _19083 = texelFetch(CsmMap1, ivec3(_19022, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 2u)
                                    {
                                        _19083 = texelFetch(CsmMap2, ivec3(_19022, 0).xy, 0).x;
                                        break;
                                    }
                                    _19083 = texelFetch(CsmMap3, ivec3(_19022, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19100 = clamp(ivec2(_6852), ivec2(0), ivec2(_6841));
                                float _19161;
                                do
                                {
                                    if (_12614 == 0u)
                                    {
                                        _19161 = texelFetch(CsmMap0, ivec3(_19100, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 1u)
                                    {
                                        _19161 = texelFetch(CsmMap1, ivec3(_19100, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 2u)
                                    {
                                        _19161 = texelFetch(CsmMap2, ivec3(_19100, 0).xy, 0).x;
                                        break;
                                    }
                                    _19161 = texelFetch(CsmMap3, ivec3(_19100, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19178 = clamp(ivec2(_6852) + ivec2(1, 0), ivec2(0), ivec2(_6841));
                                float _19239;
                                do
                                {
                                    if (_12614 == 0u)
                                    {
                                        _19239 = texelFetch(CsmMap0, ivec3(_19178, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 1u)
                                    {
                                        _19239 = texelFetch(CsmMap1, ivec3(_19178, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 2u)
                                    {
                                        _19239 = texelFetch(CsmMap2, ivec3(_19178, 0).xy, 0).x;
                                        break;
                                    }
                                    _19239 = texelFetch(CsmMap3, ivec3(_19178, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19265 = clamp(ivec2(_6852) + ivec2(-1, 1), ivec2(0), ivec2(_6841));
                                float _19326;
                                do
                                {
                                    if (_12614 == 0u)
                                    {
                                        _19326 = texelFetch(CsmMap0, ivec3(_19265, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 1u)
                                    {
                                        _19326 = texelFetch(CsmMap1, ivec3(_19265, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 2u)
                                    {
                                        _19326 = texelFetch(CsmMap2, ivec3(_19265, 0).xy, 0).x;
                                        break;
                                    }
                                    _19326 = texelFetch(CsmMap3, ivec3(_19265, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19343 = clamp(ivec2(_6852) + ivec2(0, 1), ivec2(0), ivec2(_6841));
                                float _19404;
                                do
                                {
                                    if (_12614 == 0u)
                                    {
                                        _19404 = texelFetch(CsmMap0, ivec3(_19343, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 1u)
                                    {
                                        _19404 = texelFetch(CsmMap1, ivec3(_19343, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 2u)
                                    {
                                        _19404 = texelFetch(CsmMap2, ivec3(_19343, 0).xy, 0).x;
                                        break;
                                    }
                                    _19404 = texelFetch(CsmMap3, ivec3(_19343, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19421 = clamp(ivec2(_6852) + ivec2(1), ivec2(0), ivec2(_6841));
                                float _19482;
                                do
                                {
                                    if (_12614 == 0u)
                                    {
                                        _19482 = texelFetch(CsmMap0, ivec3(_19421, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 1u)
                                    {
                                        _19482 = texelFetch(CsmMap1, ivec3(_19421, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12614 == 2u)
                                    {
                                        _19482 = texelFetch(CsmMap2, ivec3(_19421, 0).xy, 0).x;
                                        break;
                                    }
                                    _19482 = texelFetch(CsmMap3, ivec3(_19421, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19486 = (((((((((_6755[0] * _6756[0]) * float(_6825 <= _12630)) + ((_6755[1] * _6756[0]) * float(_6825 <= _18919))) + ((_6755[2] * _6756[0]) * float(_6825 <= _18999))) + ((_6755[0] * _6756[1]) * float(_6825 <= _19083))) + ((_6755[1] * _6756[1]) * float(_6825 <= _19161))) + ((_6755[2] * _6756[1]) * float(_6825 <= _19239))) + ((_6755[0] * _6756[2]) * float(_6825 <= _19326))) + ((_6755[1] * _6756[2]) * float(_6825 <= _19404))) + ((_6755[2] * _6756[2]) * float(_6825 <= _19482));
                                _12625 = _19486;
                            }
                            else
                            {
                                float _12627;
                                if (_771.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _6953 = floor(_6844);
                                    vec2 _6763 = _6844 - _6953;
                                    ivec2 _6975 = clamp(ivec2(_6953), ivec2(0), ivec2(_6841));
                                    float _12619;
                                    do
                                    {
                                        if (_12614 == 0u)
                                        {
                                            _12619 = texelFetch(CsmMap0, ivec3(_6975, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 1u)
                                        {
                                            _12619 = texelFetch(CsmMap1, ivec3(_6975, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 2u)
                                        {
                                            _12619 = texelFetch(CsmMap2, ivec3(_6975, 0).xy, 0).x;
                                            break;
                                        }
                                        _12619 = texelFetch(CsmMap3, ivec3(_6975, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19502 = clamp(ivec2(_6953) + ivec2(1, 0), ivec2(0), ivec2(_6841));
                                    float _19573;
                                    do
                                    {
                                        if (_12614 == 0u)
                                        {
                                            _19573 = texelFetch(CsmMap0, ivec3(_19502, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 1u)
                                        {
                                            _19573 = texelFetch(CsmMap1, ivec3(_19502, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 2u)
                                        {
                                            _19573 = texelFetch(CsmMap2, ivec3(_19502, 0).xy, 0).x;
                                            break;
                                        }
                                        _19573 = texelFetch(CsmMap3, ivec3(_19502, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19594 = clamp(ivec2(_6953) + ivec2(0, 1), ivec2(0), ivec2(_6841));
                                    float _19665;
                                    do
                                    {
                                        if (_12614 == 0u)
                                        {
                                            _19665 = texelFetch(CsmMap0, ivec3(_19594, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 1u)
                                        {
                                            _19665 = texelFetch(CsmMap1, ivec3(_19594, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 2u)
                                        {
                                            _19665 = texelFetch(CsmMap2, ivec3(_19594, 0).xy, 0).x;
                                            break;
                                        }
                                        _19665 = texelFetch(CsmMap3, ivec3(_19594, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19680 = clamp(ivec2(_6953) + ivec2(1), ivec2(0), ivec2(_6841));
                                    float _19751;
                                    do
                                    {
                                        if (_12614 == 0u)
                                        {
                                            _19751 = texelFetch(CsmMap0, ivec3(_19680, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 1u)
                                        {
                                            _19751 = texelFetch(CsmMap1, ivec3(_19680, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 2u)
                                        {
                                            _19751 = texelFetch(CsmMap2, ivec3(_19680, 0).xy, 0).x;
                                            break;
                                        }
                                        _19751 = texelFetch(CsmMap3, ivec3(_19680, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12627 = (((((1.0 - _6763.x) * (1.0 - _6763.y)) * float(_6825 <= _12619)) + ((_6763.x * (1.0 - _6763.y)) * float(_6825 <= _19573))) + (((1.0 - _6763.x) * _6763.y) * float(_6825 <= _19665))) + ((_6763.x * _6763.y) * float(_6825 <= _19751));
                                }
                                else
                                {
                                    ivec2 _7017 = clamp(ivec2(floor(_6838)), ivec2(0), ivec2(_6841));
                                    float _12615;
                                    do
                                    {
                                        if (_12614 == 0u)
                                        {
                                            _12615 = texelFetch(CsmMap0, ivec3(_7017, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 1u)
                                        {
                                            _12615 = texelFetch(CsmMap1, ivec3(_7017, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12614 == 2u)
                                        {
                                            _12615 = texelFetch(CsmMap2, ivec3(_7017, 0).xy, 0).x;
                                            break;
                                        }
                                        _12615 = texelFetch(CsmMap3, ivec3(_7017, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12627 = float(_6825 <= _12615);
                                }
                                _12625 = _12627;
                            }
                            _12634 = _12625;
                            break;
                        } while(false);
                        float _6704 = _771.Csm.blendFraction * (_771.Csm.cascades[_12614].splitFar - _771.Csm.cascades[_12614].splitNear);
                        float _12665;
                        if ((((_12614 + 1u) < _771.Csm.cascadeCount) && (_6704 > 0.0)) && (i_viewDepth > (_771.Csm.cascades[_12614].splitFar - _6704)))
                        {
                            uint _6732 = _12614 + 1u;
                            float _12664;
                            do
                            {
                                vec4 _7305 = vec4(i_worldPos + (_12610 * (_771.Csm.normalBias * _771.Csm.cascades[_6732].texelWorldSize)), 1.0) * _771.Csm.cascades[_6732].viewProj;
                                vec3 _7246 = _7305.xyz;
                                if (any(greaterThan(abs(_7305.xy), vec2(1.0))) || (_7246.z > 1.0))
                                {
                                    _12664 = 1.0;
                                    break;
                                }
                                float _7325 = _7246.z - (_771.Csm.depthBias / _771.Csm.cascades[_6732].depthRange);
                                vec2 _7338 = vec2((_7246.x * 0.5) + 0.5, 0.5 - (_7246.y * 0.5)) * _771.Csm.shadowMapSize;
                                int _7341 = int(_771.Csm.shadowMapSize) - 1;
                                vec2 _7344 = _7338 - vec2(0.5);
                                float _12655;
                                if (_771.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7352 = floor(_7338);
                                    vec2 _7254 = _7344 - _7352;
                                    float _7255[3] = float[]((0.5 * (0.5 - _7254.x)) * (0.5 - _7254.x), 0.75 - (_7254.x * _7254.x), (0.5 * (0.5 + _7254.x)) * (0.5 + _7254.x));
                                    float _7256[3] = float[]((0.5 * (0.5 - _7254.y)) * (0.5 - _7254.y), 0.75 - (_7254.y * _7254.y), (0.5 * (0.5 + _7254.y)) * (0.5 + _7254.y));
                                    ivec2 _7422 = clamp(ivec2(_7352) + ivec2(-1), ivec2(0), ivec2(_7341));
                                    float _12660;
                                    do
                                    {
                                        if (_6732 == 0u)
                                        {
                                            _12660 = texelFetch(CsmMap0, ivec3(_7422, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 1u)
                                        {
                                            _12660 = texelFetch(CsmMap1, ivec3(_7422, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 2u)
                                        {
                                            _12660 = texelFetch(CsmMap2, ivec3(_7422, 0).xy, 0).x;
                                            break;
                                        }
                                        _12660 = texelFetch(CsmMap3, ivec3(_7422, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _17943 = clamp(ivec2(_7352) + ivec2(0, -1), ivec2(0), ivec2(_7341));
                                    float _18004;
                                    do
                                    {
                                        if (_6732 == 0u)
                                        {
                                            _18004 = texelFetch(CsmMap0, ivec3(_17943, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 1u)
                                        {
                                            _18004 = texelFetch(CsmMap1, ivec3(_17943, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 2u)
                                        {
                                            _18004 = texelFetch(CsmMap2, ivec3(_17943, 0).xy, 0).x;
                                            break;
                                        }
                                        _18004 = texelFetch(CsmMap3, ivec3(_17943, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18023 = clamp(ivec2(_7352) + ivec2(1, -1), ivec2(0), ivec2(_7341));
                                    float _18084;
                                    do
                                    {
                                        if (_6732 == 0u)
                                        {
                                            _18084 = texelFetch(CsmMap0, ivec3(_18023, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 1u)
                                        {
                                            _18084 = texelFetch(CsmMap1, ivec3(_18023, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 2u)
                                        {
                                            _18084 = texelFetch(CsmMap2, ivec3(_18023, 0).xy, 0).x;
                                            break;
                                        }
                                        _18084 = texelFetch(CsmMap3, ivec3(_18023, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18107 = clamp(ivec2(_7352) + ivec2(-1, 0), ivec2(0), ivec2(_7341));
                                    float _18168;
                                    do
                                    {
                                        if (_6732 == 0u)
                                        {
                                            _18168 = texelFetch(CsmMap0, ivec3(_18107, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 1u)
                                        {
                                            _18168 = texelFetch(CsmMap1, ivec3(_18107, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 2u)
                                        {
                                            _18168 = texelFetch(CsmMap2, ivec3(_18107, 0).xy, 0).x;
                                            break;
                                        }
                                        _18168 = texelFetch(CsmMap3, ivec3(_18107, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18185 = clamp(ivec2(_7352), ivec2(0), ivec2(_7341));
                                    float _18246;
                                    do
                                    {
                                        if (_6732 == 0u)
                                        {
                                            _18246 = texelFetch(CsmMap0, ivec3(_18185, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 1u)
                                        {
                                            _18246 = texelFetch(CsmMap1, ivec3(_18185, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 2u)
                                        {
                                            _18246 = texelFetch(CsmMap2, ivec3(_18185, 0).xy, 0).x;
                                            break;
                                        }
                                        _18246 = texelFetch(CsmMap3, ivec3(_18185, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18263 = clamp(ivec2(_7352) + ivec2(1, 0), ivec2(0), ivec2(_7341));
                                    float _18324;
                                    do
                                    {
                                        if (_6732 == 0u)
                                        {
                                            _18324 = texelFetch(CsmMap0, ivec3(_18263, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 1u)
                                        {
                                            _18324 = texelFetch(CsmMap1, ivec3(_18263, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 2u)
                                        {
                                            _18324 = texelFetch(CsmMap2, ivec3(_18263, 0).xy, 0).x;
                                            break;
                                        }
                                        _18324 = texelFetch(CsmMap3, ivec3(_18263, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18350 = clamp(ivec2(_7352) + ivec2(-1, 1), ivec2(0), ivec2(_7341));
                                    float _18411;
                                    do
                                    {
                                        if (_6732 == 0u)
                                        {
                                            _18411 = texelFetch(CsmMap0, ivec3(_18350, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 1u)
                                        {
                                            _18411 = texelFetch(CsmMap1, ivec3(_18350, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 2u)
                                        {
                                            _18411 = texelFetch(CsmMap2, ivec3(_18350, 0).xy, 0).x;
                                            break;
                                        }
                                        _18411 = texelFetch(CsmMap3, ivec3(_18350, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18428 = clamp(ivec2(_7352) + ivec2(0, 1), ivec2(0), ivec2(_7341));
                                    float _18489;
                                    do
                                    {
                                        if (_6732 == 0u)
                                        {
                                            _18489 = texelFetch(CsmMap0, ivec3(_18428, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 1u)
                                        {
                                            _18489 = texelFetch(CsmMap1, ivec3(_18428, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 2u)
                                        {
                                            _18489 = texelFetch(CsmMap2, ivec3(_18428, 0).xy, 0).x;
                                            break;
                                        }
                                        _18489 = texelFetch(CsmMap3, ivec3(_18428, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18506 = clamp(ivec2(_7352) + ivec2(1), ivec2(0), ivec2(_7341));
                                    float _18567;
                                    do
                                    {
                                        if (_6732 == 0u)
                                        {
                                            _18567 = texelFetch(CsmMap0, ivec3(_18506, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 1u)
                                        {
                                            _18567 = texelFetch(CsmMap1, ivec3(_18506, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6732 == 2u)
                                        {
                                            _18567 = texelFetch(CsmMap2, ivec3(_18506, 0).xy, 0).x;
                                            break;
                                        }
                                        _18567 = texelFetch(CsmMap3, ivec3(_18506, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18571 = (((((((((_7255[0] * _7256[0]) * float(_7325 <= _12660)) + ((_7255[1] * _7256[0]) * float(_7325 <= _18004))) + ((_7255[2] * _7256[0]) * float(_7325 <= _18084))) + ((_7255[0] * _7256[1]) * float(_7325 <= _18168))) + ((_7255[1] * _7256[1]) * float(_7325 <= _18246))) + ((_7255[2] * _7256[1]) * float(_7325 <= _18324))) + ((_7255[0] * _7256[2]) * float(_7325 <= _18411))) + ((_7255[1] * _7256[2]) * float(_7325 <= _18489))) + ((_7255[2] * _7256[2]) * float(_7325 <= _18567));
                                    _12655 = _18571;
                                }
                                else
                                {
                                    float _12657;
                                    if (_771.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7453 = floor(_7344);
                                        vec2 _7263 = _7344 - _7453;
                                        ivec2 _7475 = clamp(ivec2(_7453), ivec2(0), ivec2(_7341));
                                        float _12649;
                                        do
                                        {
                                            if (_6732 == 0u)
                                            {
                                                _12649 = texelFetch(CsmMap0, ivec3(_7475, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 1u)
                                            {
                                                _12649 = texelFetch(CsmMap1, ivec3(_7475, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 2u)
                                            {
                                                _12649 = texelFetch(CsmMap2, ivec3(_7475, 0).xy, 0).x;
                                                break;
                                            }
                                            _12649 = texelFetch(CsmMap3, ivec3(_7475, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18587 = clamp(ivec2(_7453) + ivec2(1, 0), ivec2(0), ivec2(_7341));
                                        float _18658;
                                        do
                                        {
                                            if (_6732 == 0u)
                                            {
                                                _18658 = texelFetch(CsmMap0, ivec3(_18587, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 1u)
                                            {
                                                _18658 = texelFetch(CsmMap1, ivec3(_18587, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 2u)
                                            {
                                                _18658 = texelFetch(CsmMap2, ivec3(_18587, 0).xy, 0).x;
                                                break;
                                            }
                                            _18658 = texelFetch(CsmMap3, ivec3(_18587, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18679 = clamp(ivec2(_7453) + ivec2(0, 1), ivec2(0), ivec2(_7341));
                                        float _18750;
                                        do
                                        {
                                            if (_6732 == 0u)
                                            {
                                                _18750 = texelFetch(CsmMap0, ivec3(_18679, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 1u)
                                            {
                                                _18750 = texelFetch(CsmMap1, ivec3(_18679, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 2u)
                                            {
                                                _18750 = texelFetch(CsmMap2, ivec3(_18679, 0).xy, 0).x;
                                                break;
                                            }
                                            _18750 = texelFetch(CsmMap3, ivec3(_18679, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18765 = clamp(ivec2(_7453) + ivec2(1), ivec2(0), ivec2(_7341));
                                        float _18836;
                                        do
                                        {
                                            if (_6732 == 0u)
                                            {
                                                _18836 = texelFetch(CsmMap0, ivec3(_18765, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 1u)
                                            {
                                                _18836 = texelFetch(CsmMap1, ivec3(_18765, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 2u)
                                            {
                                                _18836 = texelFetch(CsmMap2, ivec3(_18765, 0).xy, 0).x;
                                                break;
                                            }
                                            _18836 = texelFetch(CsmMap3, ivec3(_18765, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12657 = (((((1.0 - _7263.x) * (1.0 - _7263.y)) * float(_7325 <= _12649)) + ((_7263.x * (1.0 - _7263.y)) * float(_7325 <= _18658))) + (((1.0 - _7263.x) * _7263.y) * float(_7325 <= _18750))) + ((_7263.x * _7263.y) * float(_7325 <= _18836));
                                    }
                                    else
                                    {
                                        ivec2 _7517 = clamp(ivec2(floor(_7338)), ivec2(0), ivec2(_7341));
                                        float _12645;
                                        do
                                        {
                                            if (_6732 == 0u)
                                            {
                                                _12645 = texelFetch(CsmMap0, ivec3(_7517, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 1u)
                                            {
                                                _12645 = texelFetch(CsmMap1, ivec3(_7517, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6732 == 2u)
                                            {
                                                _12645 = texelFetch(CsmMap2, ivec3(_7517, 0).xy, 0).x;
                                                break;
                                            }
                                            _12645 = texelFetch(CsmMap3, ivec3(_7517, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12657 = float(_7325 <= _12645);
                                    }
                                    _12655 = _12657;
                                }
                                _12664 = _12655;
                                break;
                            } while(false);
                            _12665 = mix(_12634, _12664, clamp((i_viewDepth - (_771.Csm.cascades[_12614].splitFar - _6704)) / _6704, 0.0, 1.0));
                        }
                        else
                        {
                            _12665 = _12634;
                        }
                        _12666 = _12665;
                        break;
                    } while(false);
                    _12667 = _12666;
                    break;
                } while(false);
                _12692 = _12613 * _12667;
            }
            else
            {
                _12692 = _12613;
            }
            _12721 = _12692;
        }
        else
        {
            _12721 = vec3(0.0);
        }
        uvec3 _7746 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1664.ClusterGridData.tileSizePx)), uvec2(_1664.ClusterGridData.gridX - 1u, _1664.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1664.ClusterGridData.zNear)) * _1664.ClusterGridData.sliceScale) + _1664.ClusterGridData.sliceBias), 0.0, float(_1664.ClusterGridData.gridZ - 1u))));
        uint _7812 = (_7746.x + (_7746.y * _1664.ClusterGridData.gridX)) + ((_7746.z * _1664.ClusterGridData.gridX) * _1664.ClusterGridData.gridY);
        vec3 _12720;
        _12720 = _12721;
        mat4 _12289[6];
        mat4 _12309[6];
        vec3 _13315;
        for (uint _12719 = 0u; _12719 < LightGrid_1._data[_7812].count; _12720 = _13315, _12719++)
        {
            uint _6297 = LightGrid_1._data[_7812].offset + _12719;
            if (LightIndexList_1._data[_6297] < _1664.ClusterGridData.numPointLights)
            {
                vec3 _7827 = PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].position - i_worldPos;
                float _7829 = length(_7827);
                vec3 _7834 = _7827 / vec3(max(_7829, 9.9999997473787516355514526367188e-05));
                float _7856 = _7829 / PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].radius;
                float _7859 = _7856 * _7856;
                float _7864 = clamp(1.0 - (_7859 * _7859), 0.0, 1.0);
                vec3 _13257;
                do
                {
                    float _7899 = clamp(dot(_12610, _7834), 0.0, 1.0);
                    if (_7899 <= 0.0)
                    {
                        _13257 = vec3(0.0);
                        break;
                    }
                    vec3 _7908 = normalize(_4897 + _7834);
                    float _7914 = max(dot(_12610, _4897), 9.9999997473787516355514526367188e-05);
                    float _7919 = clamp(dot(_12610, _7908), 0.0, 1.0);
                    vec3 _7930 = mix(vec3(0.039999999105930328369140625), _12612, vec3(i_material.x));
                    float _7974 = clamp(1.0 - clamp(dot(_4897, _7908), 0.0, 1.0), 0.0, 1.0);
                    float _7977 = _7974 * _7974;
                    vec3 _7988 = _7930 + ((vec3(1.0) - _7930) * ((_7977 * _7977) * _7974));
                    float _7996 = max(_4926, 0.04500000178813934326171875);
                    float _7999 = _7996 * _7996;
                    float _8002 = _7999 * _7999;
                    float _8010 = max(((_7919 * _7919) * (_8002 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8024 = max(_4926, 0.04500000178813934326171875);
                    float _8031 = ((_8024 * _8024) * _8024) * _8024;
                    _13257 = ((((((vec3(1.0) - _7988) * (1.0 - i_material.x)) * _12612) * vec3(0.3183098733425140380859375)) + (_7988 * ((_8002 / ((3.1415927410125732421875 * _8010) * _8010)) * (0.5 / max((_7899 * sqrt(((_7914 * _7914) * (1.0 - _8031)) + _8031)) + (_7914 * sqrt(((_7899 * _7899) * (1.0 - _8031)) + _8031)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].intensity) * ((_7864 * _7864) / max(_7829 * _7829, 9.9999997473787516355514526367188e-05)))) * _7899;
                    break;
                } while(false);
                vec3 _13279;
                if (any(greaterThan(_13257, vec3(0.0))))
                {
                    float _13270;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].flags & 8u) == 0u)
                        {
                            _13270 = 1.0;
                            break;
                        }
                        float _13269;
                        do
                        {
                            if (_4789 < 0.5)
                            {
                                _13269 = 1.0;
                                break;
                            }
                            vec4 _12307 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].posType;
                            vec4 _12308 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].params;
                            _12309[0] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].vp[0u]);
                            _12309[1] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].vp[1u]);
                            _12309[2] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].vp[2u]);
                            _12309[3] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].vp[3u]);
                            _12309[4] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].vp[4u]);
                            _12309[5] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].vp[5u]);
                            float _8142 = length(i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].posType.xyz);
                            float _8152 = dot(_12610, i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].posType.xyz) / max(_8142, 9.9999997473787516355514526367188e-05);
                            vec3 _8170 = i_worldPos + (_12610 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8142) / _12308.z) * sqrt(clamp(1.0 - (_8152 * _8152), 0.0, 1.0)))));
                            vec3 _8175 = _8170 - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex].posType.xyz;
                            vec3 _8086 = _8175;
                            uint _13258;
                            if (_12307.w < 0.5)
                            {
                                vec3 _8088 = abs(_8175);
                                uint _13259;
                                if ((_8088.x >= _8088.y) && (_8088.x >= _8088.z))
                                {
                                    _13259 = (_8086.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13260;
                                    if (_8088.y >= _8088.z)
                                    {
                                        _13260 = (_8086.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13260 = (_8086.z > 0.0) ? 4u : 5u;
                                    }
                                    _13259 = _13260;
                                }
                                _13258 = _13259;
                            }
                            else
                            {
                                _13258 = 0u;
                            }
                            if (_13258 >= uint(_12308.y))
                            {
                                _13269 = 1.0;
                                break;
                            }
                            vec4 _8089 = vec4(_8170, 1.0) * _12309[_13258];
                            if (_8089.w <= _12308.x)
                            {
                                _13269 = 1.0;
                                break;
                            }
                            float _8244 = _8089.x / _8089.w;
                            float _8249 = _8089.y / _8089.w;
                            if ((_12307.w >= 0.5) && ((abs(_8244) > 1.0) || (abs(_8249) > 1.0)))
                            {
                                _13269 = 1.0;
                                break;
                            }
                            int _8269 = int(_12308.z);
                            int _8281 = clamp(int(roundEven((((clamp(_8244, -1.0, 1.0) * 0.5) + 0.5) * float(_8269)) - 0.5)), 0, _8269 - 1);
                            int _8293 = clamp(int(roundEven(((0.5 - (clamp(_8249, -1.0, 1.0) * 0.5)) * float(_8269)) - 0.5)), 0, _8269 - 1);
                            int _8297 = int(_13258) * _8269;
                            int _8301 = (_8297 + _8269) - 1;
                            float _8306 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8089.w);
                            int _8328 = clamp(_8281 + (-1), 0, _8269 - 1);
                            int _8340 = clamp(clamp(_8293 + (-1), 0, _8269 - 1) + _8297, _8297, _8301);
                            float _13265;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 0u)
                                {
                                    _13265 = texelFetch(PointShadowMap0, ivec3(_8328, _8340, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 1u)
                                {
                                    _13265 = texelFetch(PointShadowMap1, ivec3(_8328, _8340, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 2u)
                                {
                                    _13265 = texelFetch(PointShadowMap2, ivec3(_8328, _8340, 0).xy, 0).x;
                                    break;
                                }
                                _13265 = texelFetch(PointShadowMap3, ivec3(_8328, _8340, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17283 = clamp(_8281, 0, _8269 - 1);
                            int _17288 = clamp(clamp(_8293 + (-1), 0, _8269 - 1) + _8297, _8297, _8301);
                            float _17345;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 0u)
                                {
                                    _17345 = texelFetch(PointShadowMap0, ivec3(_17283, _17288, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 1u)
                                {
                                    _17345 = texelFetch(PointShadowMap1, ivec3(_17283, _17288, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 2u)
                                {
                                    _17345 = texelFetch(PointShadowMap2, ivec3(_17283, _17288, 0).xy, 0).x;
                                    break;
                                }
                                _17345 = texelFetch(PointShadowMap3, ivec3(_17283, _17288, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17364 = clamp(_8281 + 1, 0, _8269 - 1);
                            int _17369 = clamp(clamp(_8293 + (-1), 0, _8269 - 1) + _8297, _8297, _8301);
                            float _17426;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 0u)
                                {
                                    _17426 = texelFetch(PointShadowMap0, ivec3(_17364, _17369, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 1u)
                                {
                                    _17426 = texelFetch(PointShadowMap1, ivec3(_17364, _17369, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 2u)
                                {
                                    _17426 = texelFetch(PointShadowMap2, ivec3(_17364, _17369, 0).xy, 0).x;
                                    break;
                                }
                                _17426 = texelFetch(PointShadowMap3, ivec3(_17364, _17369, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17451 = clamp(_8281 + (-1), 0, _8269 - 1);
                            int _17456 = clamp(clamp(_8293, 0, _8269 - 1) + _8297, _8297, _8301);
                            float _17513;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 0u)
                                {
                                    _17513 = texelFetch(PointShadowMap0, ivec3(_17451, _17456, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 1u)
                                {
                                    _17513 = texelFetch(PointShadowMap1, ivec3(_17451, _17456, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 2u)
                                {
                                    _17513 = texelFetch(PointShadowMap2, ivec3(_17451, _17456, 0).xy, 0).x;
                                    break;
                                }
                                _17513 = texelFetch(PointShadowMap3, ivec3(_17451, _17456, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17530 = clamp(_8281, 0, _8269 - 1);
                            int _17535 = clamp(clamp(_8293, 0, _8269 - 1) + _8297, _8297, _8301);
                            float _17592;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 0u)
                                {
                                    _17592 = texelFetch(PointShadowMap0, ivec3(_17530, _17535, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 1u)
                                {
                                    _17592 = texelFetch(PointShadowMap1, ivec3(_17530, _17535, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 2u)
                                {
                                    _17592 = texelFetch(PointShadowMap2, ivec3(_17530, _17535, 0).xy, 0).x;
                                    break;
                                }
                                _17592 = texelFetch(PointShadowMap3, ivec3(_17530, _17535, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17609 = clamp(_8281 + 1, 0, _8269 - 1);
                            int _17614 = clamp(clamp(_8293, 0, _8269 - 1) + _8297, _8297, _8301);
                            float _17671;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 0u)
                                {
                                    _17671 = texelFetch(PointShadowMap0, ivec3(_17609, _17614, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 1u)
                                {
                                    _17671 = texelFetch(PointShadowMap1, ivec3(_17609, _17614, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 2u)
                                {
                                    _17671 = texelFetch(PointShadowMap2, ivec3(_17609, _17614, 0).xy, 0).x;
                                    break;
                                }
                                _17671 = texelFetch(PointShadowMap3, ivec3(_17609, _17614, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17699 = clamp(_8281 + (-1), 0, _8269 - 1);
                            int _17704 = clamp(clamp(_8293 + 1, 0, _8269 - 1) + _8297, _8297, _8301);
                            float _17761;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 0u)
                                {
                                    _17761 = texelFetch(PointShadowMap0, ivec3(_17699, _17704, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 1u)
                                {
                                    _17761 = texelFetch(PointShadowMap1, ivec3(_17699, _17704, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 2u)
                                {
                                    _17761 = texelFetch(PointShadowMap2, ivec3(_17699, _17704, 0).xy, 0).x;
                                    break;
                                }
                                _17761 = texelFetch(PointShadowMap3, ivec3(_17699, _17704, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17778 = clamp(_8281, 0, _8269 - 1);
                            int _17783 = clamp(clamp(_8293 + 1, 0, _8269 - 1) + _8297, _8297, _8301);
                            float _17840;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 0u)
                                {
                                    _17840 = texelFetch(PointShadowMap0, ivec3(_17778, _17783, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 1u)
                                {
                                    _17840 = texelFetch(PointShadowMap1, ivec3(_17778, _17783, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 2u)
                                {
                                    _17840 = texelFetch(PointShadowMap2, ivec3(_17778, _17783, 0).xy, 0).x;
                                    break;
                                }
                                _17840 = texelFetch(PointShadowMap3, ivec3(_17778, _17783, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17857 = clamp(_8281 + 1, 0, _8269 - 1);
                            int _17862 = clamp(clamp(_8293 + 1, 0, _8269 - 1) + _8297, _8297, _8301);
                            float _17919;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 0u)
                                {
                                    _17919 = texelFetch(PointShadowMap0, ivec3(_17857, _17862, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 1u)
                                {
                                    _17919 = texelFetch(PointShadowMap1, ivec3(_17857, _17862, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6297]].shadowIndex == 2u)
                                {
                                    _17919 = texelFetch(PointShadowMap2, ivec3(_17857, _17862, 0).xy, 0).x;
                                    break;
                                }
                                _17919 = texelFetch(PointShadowMap3, ivec3(_17857, _17862, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13269 = ((((((((float(_13265 >= (_8089.w - _8306)) + ((_17345 >= (_8089.w - _8306)) ? 2.0 : 0.0)) + float(_17426 >= (_8089.w - _8306))) + ((_17513 >= (_8089.w - _8306)) ? 2.0 : 0.0)) + ((_17592 >= (_8089.w - _8306)) ? 4.0 : 0.0)) + ((_17671 >= (_8089.w - _8306)) ? 2.0 : 0.0)) + float(_17761 >= (_8089.w - _8306))) + ((_17840 >= (_8089.w - _8306)) ? 2.0 : 0.0)) + float(_17919 >= (_8089.w - _8306))) * 0.0625;
                            break;
                        } while(false);
                        _13270 = _13269;
                        break;
                    } while(false);
                    _13279 = _13257 * _13270;
                }
                else
                {
                    _13279 = _13257;
                }
                _13315 = _12720 + _13279;
            }
            else
            {
                uint _6350 = LightIndexList_1._data[_6297] - _1664.ClusterGridData.numPointLights;
                vec3 _8459 = SpotLightsBuffer_1._data[_6350].position - i_worldPos;
                float _8461 = length(_8459);
                vec3 _8466 = _8459 / vec3(max(_8461, 9.9999997473787516355514526367188e-05));
                float _8500 = _8461 / SpotLightsBuffer_1._data[_6350].radius;
                float _8503 = _8500 * _8500;
                float _8508 = clamp(1.0 - (_8503 * _8503), 0.0, 1.0);
                float _8525 = clamp((dot(-_8466, SpotLightsBuffer_1._data[_6350].direction) * SpotLightsBuffer_1._data[_6350].spotScale) + SpotLightsBuffer_1._data[_6350].spotOffset, 0.0, 1.0);
                vec3 _13224;
                do
                {
                    float _8555 = clamp(dot(_12610, _8466), 0.0, 1.0);
                    if (_8555 <= 0.0)
                    {
                        _13224 = vec3(0.0);
                        break;
                    }
                    vec3 _8564 = normalize(_4897 + _8466);
                    float _8570 = max(dot(_12610, _4897), 9.9999997473787516355514526367188e-05);
                    float _8575 = clamp(dot(_12610, _8564), 0.0, 1.0);
                    vec3 _8586 = mix(vec3(0.039999999105930328369140625), _12612, vec3(i_material.x));
                    float _8630 = clamp(1.0 - clamp(dot(_4897, _8564), 0.0, 1.0), 0.0, 1.0);
                    float _8633 = _8630 * _8630;
                    vec3 _8644 = _8586 + ((vec3(1.0) - _8586) * ((_8633 * _8633) * _8630));
                    float _8652 = max(_4926, 0.04500000178813934326171875);
                    float _8655 = _8652 * _8652;
                    float _8658 = _8655 * _8655;
                    float _8666 = max(((_8575 * _8575) * (_8658 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8680 = max(_4926, 0.04500000178813934326171875);
                    float _8687 = ((_8680 * _8680) * _8680) * _8680;
                    _13224 = ((((((vec3(1.0) - _8644) * (1.0 - i_material.x)) * _12612) * vec3(0.3183098733425140380859375)) + (_8644 * ((_8658 / ((3.1415927410125732421875 * _8666) * _8666)) * (0.5 / max((_8555 * sqrt(((_8570 * _8570) * (1.0 - _8687)) + _8687)) + (_8570 * sqrt(((_8555 * _8555) * (1.0 - _8687)) + _8687)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6350].color * SpotLightsBuffer_1._data[_6350].intensity) * (((_8508 * _8508) / max(_8461 * _8461, 9.9999997473787516355514526367188e-05)) * (_8525 * _8525)))) * _8555;
                    break;
                } while(false);
                vec3 _13246;
                if (any(greaterThan(_13224, vec3(0.0))))
                {
                    uint _6385 = LightIndexList_1._data[_6297] - _1664.ClusterGridData.numPointLights;
                    float _13237;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6297] - _1664.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13237 = 1.0;
                            break;
                        }
                        float _13236;
                        do
                        {
                            if (_4789 < 0.5)
                            {
                                _13236 = 1.0;
                                break;
                            }
                            vec4 _12287 = _1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].posType;
                            vec4 _12288 = _1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].params;
                            _12289[0] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].vp[0u]);
                            _12289[1] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].vp[1u]);
                            _12289[2] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].vp[2u]);
                            _12289[3] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].vp[3u]);
                            _12289[4] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].vp[4u]);
                            _12289[5] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].vp[5u]);
                            float _8798 = length(i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].posType.xyz);
                            float _8808 = dot(_12610, i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].posType.xyz) / max(_8798, 9.9999997473787516355514526367188e-05);
                            vec3 _8826 = i_worldPos + (_12610 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8798) / _12288.z) * sqrt(clamp(1.0 - (_8808 * _8808), 0.0, 1.0)))));
                            vec3 _8831 = _8826 - _1282.PointShadows[SpotLightsBuffer_1._data[_6385].shadowIndex].posType.xyz;
                            vec3 _8742 = _8831;
                            uint _13225;
                            if (_12287.w < 0.5)
                            {
                                vec3 _8744 = abs(_8831);
                                uint _13226;
                                if ((_8744.x >= _8744.y) && (_8744.x >= _8744.z))
                                {
                                    _13226 = (_8742.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13227;
                                    if (_8744.y >= _8744.z)
                                    {
                                        _13227 = (_8742.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13227 = (_8742.z > 0.0) ? 4u : 5u;
                                    }
                                    _13226 = _13227;
                                }
                                _13225 = _13226;
                            }
                            else
                            {
                                _13225 = 0u;
                            }
                            if (_13225 >= uint(_12288.y))
                            {
                                _13236 = 1.0;
                                break;
                            }
                            vec4 _8745 = vec4(_8826, 1.0) * _12289[_13225];
                            if (_8745.w <= _12288.x)
                            {
                                _13236 = 1.0;
                                break;
                            }
                            float _8900 = _8745.x / _8745.w;
                            float _8905 = _8745.y / _8745.w;
                            if ((_12287.w >= 0.5) && ((abs(_8900) > 1.0) || (abs(_8905) > 1.0)))
                            {
                                _13236 = 1.0;
                                break;
                            }
                            int _8925 = int(_12288.z);
                            int _8937 = clamp(int(roundEven((((clamp(_8900, -1.0, 1.0) * 0.5) + 0.5) * float(_8925)) - 0.5)), 0, _8925 - 1);
                            int _8949 = clamp(int(roundEven(((0.5 - (clamp(_8905, -1.0, 1.0) * 0.5)) * float(_8925)) - 0.5)), 0, _8925 - 1);
                            int _8953 = int(_13225) * _8925;
                            int _8957 = (_8953 + _8925) - 1;
                            float _8962 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8745.w);
                            int _8984 = clamp(_8937 + (-1), 0, _8925 - 1);
                            int _8996 = clamp(clamp(_8949 + (-1), 0, _8925 - 1) + _8953, _8953, _8957);
                            float _13232;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 0u)
                                {
                                    _13232 = texelFetch(PointShadowMap0, ivec3(_8984, _8996, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 1u)
                                {
                                    _13232 = texelFetch(PointShadowMap1, ivec3(_8984, _8996, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 2u)
                                {
                                    _13232 = texelFetch(PointShadowMap2, ivec3(_8984, _8996, 0).xy, 0).x;
                                    break;
                                }
                                _13232 = texelFetch(PointShadowMap3, ivec3(_8984, _8996, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16625 = clamp(_8937, 0, _8925 - 1);
                            int _16630 = clamp(clamp(_8949 + (-1), 0, _8925 - 1) + _8953, _8953, _8957);
                            float _16687;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 0u)
                                {
                                    _16687 = texelFetch(PointShadowMap0, ivec3(_16625, _16630, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 1u)
                                {
                                    _16687 = texelFetch(PointShadowMap1, ivec3(_16625, _16630, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 2u)
                                {
                                    _16687 = texelFetch(PointShadowMap2, ivec3(_16625, _16630, 0).xy, 0).x;
                                    break;
                                }
                                _16687 = texelFetch(PointShadowMap3, ivec3(_16625, _16630, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16706 = clamp(_8937 + 1, 0, _8925 - 1);
                            int _16711 = clamp(clamp(_8949 + (-1), 0, _8925 - 1) + _8953, _8953, _8957);
                            float _16768;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 0u)
                                {
                                    _16768 = texelFetch(PointShadowMap0, ivec3(_16706, _16711, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 1u)
                                {
                                    _16768 = texelFetch(PointShadowMap1, ivec3(_16706, _16711, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 2u)
                                {
                                    _16768 = texelFetch(PointShadowMap2, ivec3(_16706, _16711, 0).xy, 0).x;
                                    break;
                                }
                                _16768 = texelFetch(PointShadowMap3, ivec3(_16706, _16711, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16793 = clamp(_8937 + (-1), 0, _8925 - 1);
                            int _16798 = clamp(clamp(_8949, 0, _8925 - 1) + _8953, _8953, _8957);
                            float _16855;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 0u)
                                {
                                    _16855 = texelFetch(PointShadowMap0, ivec3(_16793, _16798, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 1u)
                                {
                                    _16855 = texelFetch(PointShadowMap1, ivec3(_16793, _16798, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 2u)
                                {
                                    _16855 = texelFetch(PointShadowMap2, ivec3(_16793, _16798, 0).xy, 0).x;
                                    break;
                                }
                                _16855 = texelFetch(PointShadowMap3, ivec3(_16793, _16798, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16872 = clamp(_8937, 0, _8925 - 1);
                            int _16877 = clamp(clamp(_8949, 0, _8925 - 1) + _8953, _8953, _8957);
                            float _16934;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 0u)
                                {
                                    _16934 = texelFetch(PointShadowMap0, ivec3(_16872, _16877, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 1u)
                                {
                                    _16934 = texelFetch(PointShadowMap1, ivec3(_16872, _16877, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 2u)
                                {
                                    _16934 = texelFetch(PointShadowMap2, ivec3(_16872, _16877, 0).xy, 0).x;
                                    break;
                                }
                                _16934 = texelFetch(PointShadowMap3, ivec3(_16872, _16877, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16951 = clamp(_8937 + 1, 0, _8925 - 1);
                            int _16956 = clamp(clamp(_8949, 0, _8925 - 1) + _8953, _8953, _8957);
                            float _17013;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 0u)
                                {
                                    _17013 = texelFetch(PointShadowMap0, ivec3(_16951, _16956, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 1u)
                                {
                                    _17013 = texelFetch(PointShadowMap1, ivec3(_16951, _16956, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 2u)
                                {
                                    _17013 = texelFetch(PointShadowMap2, ivec3(_16951, _16956, 0).xy, 0).x;
                                    break;
                                }
                                _17013 = texelFetch(PointShadowMap3, ivec3(_16951, _16956, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17041 = clamp(_8937 + (-1), 0, _8925 - 1);
                            int _17046 = clamp(clamp(_8949 + 1, 0, _8925 - 1) + _8953, _8953, _8957);
                            float _17103;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 0u)
                                {
                                    _17103 = texelFetch(PointShadowMap0, ivec3(_17041, _17046, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 1u)
                                {
                                    _17103 = texelFetch(PointShadowMap1, ivec3(_17041, _17046, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 2u)
                                {
                                    _17103 = texelFetch(PointShadowMap2, ivec3(_17041, _17046, 0).xy, 0).x;
                                    break;
                                }
                                _17103 = texelFetch(PointShadowMap3, ivec3(_17041, _17046, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17120 = clamp(_8937, 0, _8925 - 1);
                            int _17125 = clamp(clamp(_8949 + 1, 0, _8925 - 1) + _8953, _8953, _8957);
                            float _17182;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 0u)
                                {
                                    _17182 = texelFetch(PointShadowMap0, ivec3(_17120, _17125, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 1u)
                                {
                                    _17182 = texelFetch(PointShadowMap1, ivec3(_17120, _17125, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 2u)
                                {
                                    _17182 = texelFetch(PointShadowMap2, ivec3(_17120, _17125, 0).xy, 0).x;
                                    break;
                                }
                                _17182 = texelFetch(PointShadowMap3, ivec3(_17120, _17125, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17199 = clamp(_8937 + 1, 0, _8925 - 1);
                            int _17204 = clamp(clamp(_8949 + 1, 0, _8925 - 1) + _8953, _8953, _8957);
                            float _17261;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 0u)
                                {
                                    _17261 = texelFetch(PointShadowMap0, ivec3(_17199, _17204, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 1u)
                                {
                                    _17261 = texelFetch(PointShadowMap1, ivec3(_17199, _17204, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6385].shadowIndex == 2u)
                                {
                                    _17261 = texelFetch(PointShadowMap2, ivec3(_17199, _17204, 0).xy, 0).x;
                                    break;
                                }
                                _17261 = texelFetch(PointShadowMap3, ivec3(_17199, _17204, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13236 = ((((((((float(_13232 >= (_8745.w - _8962)) + ((_16687 >= (_8745.w - _8962)) ? 2.0 : 0.0)) + float(_16768 >= (_8745.w - _8962))) + ((_16855 >= (_8745.w - _8962)) ? 2.0 : 0.0)) + ((_16934 >= (_8745.w - _8962)) ? 4.0 : 0.0)) + ((_17013 >= (_8745.w - _8962)) ? 2.0 : 0.0)) + float(_17103 >= (_8745.w - _8962))) + ((_17182 >= (_8745.w - _8962)) ? 2.0 : 0.0)) + float(_17261 >= (_8745.w - _8962))) * 0.0625;
                            break;
                        } while(false);
                        _13237 = _13236;
                        break;
                    } while(false);
                    _13246 = _13224 * _13237;
                }
                else
                {
                    _13246 = _13224;
                }
                _13315 = _12720 + _13246;
            }
        }
        vec3 _5093 = (((((max(vec3(1.0) - _4997, vec3(0.0)) * (1.0 - i_material.x)) * _12612) * mix(max(_6069, vec3(0.0)) * _1881.Ibl.intensity, _5039.xyz, vec3(_4491.w))) * _4946) + ((_4997 * mix(max(_6156, vec3(0.0)) * _1881.Ibl.intensity, _5039.xyz, vec3(_4491.w))) * clamp((pow(_4951 + _4946, exp2(((-16.0) * _4926) - 1.0)) - 1.0) + _4946, 0.0, 1.0))) + _12720;
        vec3 _13071;
        if (_4724 == 0)
        {
            vec3 _13072;
            if (_4792 > 0u)
            {
                vec4 _12431 = SssProfiles_1._data[_4792].p0;
                vec4 _12432 = SssProfiles_1._data[_4792].p1;
                vec4 _12433 = SssProfiles_1._data[_4792].p2;
                vec4 _12434 = SssProfiles_1._data[_4792].p3;
                vec3 _13073;
                if ((_12431.x > 1.5) && (_12434.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5126 = -_1611.SunLight.direction;
                    bvec3 _5127 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _5136 = _1611.SunLight.color * _1611.SunLight.intensity;
                    bvec3 _5137 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _13070;
                    do
                    {
                        float _9116 = clamp(_12434.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9116 <= 0.001000000047497451305389404296875)
                        {
                            _13070 = _5093;
                            break;
                        }
                        float _9130 = clamp(_12433.w, 0.0, 1.0);
                        float _9149 = clamp(min(clamp((dot(_12610, vec3(_5127.x ? _5126.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5127.y ? _5126.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5127.z ? _5126.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9130) / (1.0 + _9130), 0.0, 1.0), clamp(dot(_5093, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12612 * vec3(_5137.x ? _5136.x : vec3(1.0).x, _5137.y ? _5136.y : vec3(1.0).y, _5137.z ? _5136.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9130 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9157 = mix(SssProfiles_1._data[_4792].p2.xyz, SssProfiles_1._data[_4792].p3.xyz, vec3(_9149 * 2.0));
                        vec3 _9164 = mix(SssProfiles_1._data[_4792].p3.xyz, SssProfiles_1._data[_4792].p4.xyz, vec3((_9149 - 0.5) * 2.0));
                        bvec3 _9165 = bvec3(_9149 < 0.5);
                        vec3 _9166 = vec3(_9165.x ? _9157.x : _9164.x, _9165.y ? _9157.y : _9164.y, _9165.z ? _9157.z : _9164.z);
                        _13070 = mix(_5093, _5093 * (_9166 / vec3(max(dot(_9166, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9116));
                        break;
                    } while(false);
                    _13073 = _13070;
                }
                else
                {
                    vec3 _13074;
                    if (_12431.x > 0.5)
                    {
                        vec3 _5167 = max(SssProfiles_1._data[_4792].p1.xyz, vec3(0.0));
                        float _5170 = max(_12431.z, 0.0);
                        float _5173 = max(_12431.w, 0.00999999977648258209228515625);
                        float _5176 = clamp(_12432.w, 0.0, 1.0);
                        float _5179 = max(_12433.w, 0.5);
                        float _5184 = clamp(_12431.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5187 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13075;
                        if (_5187 > 0.001000000047497451305389404296875)
                        {
                            vec3 _12937;
                            if (_1601.Globals.hasSun != 0u)
                            {
                                float _12860;
                                do
                                {
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12860 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12859;
                                    do
                                    {
                                        uint _12807;
                                        _12807 = 0u;
                                        uint _9246;
                                        for (; (_12807 < _771.Csm.cascadeCount) && (i_viewDepth > _771.Csm.cascades[_12807].splitFar); _12807 = _9246)
                                        {
                                            _9246 = _12807 + uint(1);
                                        }
                                        if (_12807 >= _771.Csm.cascadeCount)
                                        {
                                            _12859 = 1.0;
                                            break;
                                        }
                                        float _12827;
                                        do
                                        {
                                            vec4 _9380 = vec4(i_worldPos + (_12610 * (_771.Csm.normalBias * _771.Csm.cascades[_12807].texelWorldSize)), 1.0) * _771.Csm.cascades[_12807].viewProj;
                                            vec3 _9321 = _9380.xyz;
                                            if (any(greaterThan(abs(_9380.xy), vec2(1.0))) || (_9321.z > 1.0))
                                            {
                                                _12827 = 1.0;
                                                break;
                                            }
                                            float _9400 = _9321.z - (_771.Csm.depthBias / _771.Csm.cascades[_12807].depthRange);
                                            vec2 _9413 = vec2((_9321.x * 0.5) + 0.5, 0.5 - (_9321.y * 0.5)) * _771.Csm.shadowMapSize;
                                            int _9416 = int(_771.Csm.shadowMapSize) - 1;
                                            vec2 _9419 = _9413 - vec2(0.5);
                                            float _12818;
                                            if (_771.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9427 = floor(_9413);
                                                vec2 _9329 = _9419 - _9427;
                                                float _9330[3] = float[]((0.5 * (0.5 - _9329.x)) * (0.5 - _9329.x), 0.75 - (_9329.x * _9329.x), (0.5 * (0.5 + _9329.x)) * (0.5 + _9329.x));
                                                float _9331[3] = float[]((0.5 * (0.5 - _9329.y)) * (0.5 - _9329.y), 0.75 - (_9329.y * _9329.y), (0.5 * (0.5 + _9329.y)) * (0.5 + _9329.y));
                                                ivec2 _9497 = clamp(ivec2(_9427) + ivec2(-1), ivec2(0), ivec2(_9416));
                                                float _12823;
                                                do
                                                {
                                                    if (_12807 == 0u)
                                                    {
                                                        _12823 = texelFetch(CsmMap0, ivec3(_9497, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 1u)
                                                    {
                                                        _12823 = texelFetch(CsmMap1, ivec3(_9497, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 2u)
                                                    {
                                                        _12823 = texelFetch(CsmMap2, ivec3(_9497, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12823 = texelFetch(CsmMap3, ivec3(_9497, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15712 = clamp(ivec2(_9427) + ivec2(0, -1), ivec2(0), ivec2(_9416));
                                                float _15773;
                                                do
                                                {
                                                    if (_12807 == 0u)
                                                    {
                                                        _15773 = texelFetch(CsmMap0, ivec3(_15712, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 1u)
                                                    {
                                                        _15773 = texelFetch(CsmMap1, ivec3(_15712, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 2u)
                                                    {
                                                        _15773 = texelFetch(CsmMap2, ivec3(_15712, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15773 = texelFetch(CsmMap3, ivec3(_15712, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15792 = clamp(ivec2(_9427) + ivec2(1, -1), ivec2(0), ivec2(_9416));
                                                float _15853;
                                                do
                                                {
                                                    if (_12807 == 0u)
                                                    {
                                                        _15853 = texelFetch(CsmMap0, ivec3(_15792, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 1u)
                                                    {
                                                        _15853 = texelFetch(CsmMap1, ivec3(_15792, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 2u)
                                                    {
                                                        _15853 = texelFetch(CsmMap2, ivec3(_15792, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15853 = texelFetch(CsmMap3, ivec3(_15792, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15876 = clamp(ivec2(_9427) + ivec2(-1, 0), ivec2(0), ivec2(_9416));
                                                float _15937;
                                                do
                                                {
                                                    if (_12807 == 0u)
                                                    {
                                                        _15937 = texelFetch(CsmMap0, ivec3(_15876, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 1u)
                                                    {
                                                        _15937 = texelFetch(CsmMap1, ivec3(_15876, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 2u)
                                                    {
                                                        _15937 = texelFetch(CsmMap2, ivec3(_15876, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15937 = texelFetch(CsmMap3, ivec3(_15876, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15954 = clamp(ivec2(_9427), ivec2(0), ivec2(_9416));
                                                float _16015;
                                                do
                                                {
                                                    if (_12807 == 0u)
                                                    {
                                                        _16015 = texelFetch(CsmMap0, ivec3(_15954, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 1u)
                                                    {
                                                        _16015 = texelFetch(CsmMap1, ivec3(_15954, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 2u)
                                                    {
                                                        _16015 = texelFetch(CsmMap2, ivec3(_15954, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16015 = texelFetch(CsmMap3, ivec3(_15954, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16032 = clamp(ivec2(_9427) + ivec2(1, 0), ivec2(0), ivec2(_9416));
                                                float _16093;
                                                do
                                                {
                                                    if (_12807 == 0u)
                                                    {
                                                        _16093 = texelFetch(CsmMap0, ivec3(_16032, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 1u)
                                                    {
                                                        _16093 = texelFetch(CsmMap1, ivec3(_16032, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 2u)
                                                    {
                                                        _16093 = texelFetch(CsmMap2, ivec3(_16032, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16093 = texelFetch(CsmMap3, ivec3(_16032, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16119 = clamp(ivec2(_9427) + ivec2(-1, 1), ivec2(0), ivec2(_9416));
                                                float _16180;
                                                do
                                                {
                                                    if (_12807 == 0u)
                                                    {
                                                        _16180 = texelFetch(CsmMap0, ivec3(_16119, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 1u)
                                                    {
                                                        _16180 = texelFetch(CsmMap1, ivec3(_16119, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 2u)
                                                    {
                                                        _16180 = texelFetch(CsmMap2, ivec3(_16119, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16180 = texelFetch(CsmMap3, ivec3(_16119, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16197 = clamp(ivec2(_9427) + ivec2(0, 1), ivec2(0), ivec2(_9416));
                                                float _16258;
                                                do
                                                {
                                                    if (_12807 == 0u)
                                                    {
                                                        _16258 = texelFetch(CsmMap0, ivec3(_16197, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 1u)
                                                    {
                                                        _16258 = texelFetch(CsmMap1, ivec3(_16197, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 2u)
                                                    {
                                                        _16258 = texelFetch(CsmMap2, ivec3(_16197, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16258 = texelFetch(CsmMap3, ivec3(_16197, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16275 = clamp(ivec2(_9427) + ivec2(1), ivec2(0), ivec2(_9416));
                                                float _16336;
                                                do
                                                {
                                                    if (_12807 == 0u)
                                                    {
                                                        _16336 = texelFetch(CsmMap0, ivec3(_16275, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 1u)
                                                    {
                                                        _16336 = texelFetch(CsmMap1, ivec3(_16275, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12807 == 2u)
                                                    {
                                                        _16336 = texelFetch(CsmMap2, ivec3(_16275, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16336 = texelFetch(CsmMap3, ivec3(_16275, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16340 = (((((((((_9330[0] * _9331[0]) * float(_9400 <= _12823)) + ((_9330[1] * _9331[0]) * float(_9400 <= _15773))) + ((_9330[2] * _9331[0]) * float(_9400 <= _15853))) + ((_9330[0] * _9331[1]) * float(_9400 <= _15937))) + ((_9330[1] * _9331[1]) * float(_9400 <= _16015))) + ((_9330[2] * _9331[1]) * float(_9400 <= _16093))) + ((_9330[0] * _9331[2]) * float(_9400 <= _16180))) + ((_9330[1] * _9331[2]) * float(_9400 <= _16258))) + ((_9330[2] * _9331[2]) * float(_9400 <= _16336));
                                                _12818 = _16340;
                                            }
                                            else
                                            {
                                                float _12820;
                                                if (_771.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9528 = floor(_9419);
                                                    vec2 _9338 = _9419 - _9528;
                                                    ivec2 _9550 = clamp(ivec2(_9528), ivec2(0), ivec2(_9416));
                                                    float _12812;
                                                    do
                                                    {
                                                        if (_12807 == 0u)
                                                        {
                                                            _12812 = texelFetch(CsmMap0, ivec3(_9550, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 1u)
                                                        {
                                                            _12812 = texelFetch(CsmMap1, ivec3(_9550, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 2u)
                                                        {
                                                            _12812 = texelFetch(CsmMap2, ivec3(_9550, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12812 = texelFetch(CsmMap3, ivec3(_9550, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16356 = clamp(ivec2(_9528) + ivec2(1, 0), ivec2(0), ivec2(_9416));
                                                    float _16427;
                                                    do
                                                    {
                                                        if (_12807 == 0u)
                                                        {
                                                            _16427 = texelFetch(CsmMap0, ivec3(_16356, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 1u)
                                                        {
                                                            _16427 = texelFetch(CsmMap1, ivec3(_16356, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 2u)
                                                        {
                                                            _16427 = texelFetch(CsmMap2, ivec3(_16356, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16427 = texelFetch(CsmMap3, ivec3(_16356, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16448 = clamp(ivec2(_9528) + ivec2(0, 1), ivec2(0), ivec2(_9416));
                                                    float _16519;
                                                    do
                                                    {
                                                        if (_12807 == 0u)
                                                        {
                                                            _16519 = texelFetch(CsmMap0, ivec3(_16448, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 1u)
                                                        {
                                                            _16519 = texelFetch(CsmMap1, ivec3(_16448, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 2u)
                                                        {
                                                            _16519 = texelFetch(CsmMap2, ivec3(_16448, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16519 = texelFetch(CsmMap3, ivec3(_16448, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16534 = clamp(ivec2(_9528) + ivec2(1), ivec2(0), ivec2(_9416));
                                                    float _16605;
                                                    do
                                                    {
                                                        if (_12807 == 0u)
                                                        {
                                                            _16605 = texelFetch(CsmMap0, ivec3(_16534, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 1u)
                                                        {
                                                            _16605 = texelFetch(CsmMap1, ivec3(_16534, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 2u)
                                                        {
                                                            _16605 = texelFetch(CsmMap2, ivec3(_16534, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16605 = texelFetch(CsmMap3, ivec3(_16534, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12820 = (((((1.0 - _9338.x) * (1.0 - _9338.y)) * float(_9400 <= _12812)) + ((_9338.x * (1.0 - _9338.y)) * float(_9400 <= _16427))) + (((1.0 - _9338.x) * _9338.y) * float(_9400 <= _16519))) + ((_9338.x * _9338.y) * float(_9400 <= _16605));
                                                }
                                                else
                                                {
                                                    ivec2 _9592 = clamp(ivec2(floor(_9413)), ivec2(0), ivec2(_9416));
                                                    float _12808;
                                                    do
                                                    {
                                                        if (_12807 == 0u)
                                                        {
                                                            _12808 = texelFetch(CsmMap0, ivec3(_9592, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 1u)
                                                        {
                                                            _12808 = texelFetch(CsmMap1, ivec3(_9592, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12807 == 2u)
                                                        {
                                                            _12808 = texelFetch(CsmMap2, ivec3(_9592, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12808 = texelFetch(CsmMap3, ivec3(_9592, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12820 = float(_9400 <= _12808);
                                                }
                                                _12818 = _12820;
                                            }
                                            _12827 = _12818;
                                            break;
                                        } while(false);
                                        float _9279 = _771.Csm.blendFraction * (_771.Csm.cascades[_12807].splitFar - _771.Csm.cascades[_12807].splitNear);
                                        float _12858;
                                        if ((((_12807 + 1u) < _771.Csm.cascadeCount) && (_9279 > 0.0)) && (i_viewDepth > (_771.Csm.cascades[_12807].splitFar - _9279)))
                                        {
                                            uint _9307 = _12807 + 1u;
                                            float _12857;
                                            do
                                            {
                                                vec4 _9880 = vec4(i_worldPos + (_12610 * (_771.Csm.normalBias * _771.Csm.cascades[_9307].texelWorldSize)), 1.0) * _771.Csm.cascades[_9307].viewProj;
                                                vec3 _9821 = _9880.xyz;
                                                if (any(greaterThan(abs(_9880.xy), vec2(1.0))) || (_9821.z > 1.0))
                                                {
                                                    _12857 = 1.0;
                                                    break;
                                                }
                                                float _9900 = _9821.z - (_771.Csm.depthBias / _771.Csm.cascades[_9307].depthRange);
                                                vec2 _9913 = vec2((_9821.x * 0.5) + 0.5, 0.5 - (_9821.y * 0.5)) * _771.Csm.shadowMapSize;
                                                int _9916 = int(_771.Csm.shadowMapSize) - 1;
                                                vec2 _9919 = _9913 - vec2(0.5);
                                                float _12848;
                                                if (_771.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9927 = floor(_9913);
                                                    vec2 _9829 = _9919 - _9927;
                                                    float _9830[3] = float[]((0.5 * (0.5 - _9829.x)) * (0.5 - _9829.x), 0.75 - (_9829.x * _9829.x), (0.5 * (0.5 + _9829.x)) * (0.5 + _9829.x));
                                                    float _9831[3] = float[]((0.5 * (0.5 - _9829.y)) * (0.5 - _9829.y), 0.75 - (_9829.y * _9829.y), (0.5 * (0.5 + _9829.y)) * (0.5 + _9829.y));
                                                    ivec2 _9997 = clamp(ivec2(_9927) + ivec2(-1), ivec2(0), ivec2(_9916));
                                                    float _12853;
                                                    do
                                                    {
                                                        if (_9307 == 0u)
                                                        {
                                                            _12853 = texelFetch(CsmMap0, ivec3(_9997, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 1u)
                                                        {
                                                            _12853 = texelFetch(CsmMap1, ivec3(_9997, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 2u)
                                                        {
                                                            _12853 = texelFetch(CsmMap2, ivec3(_9997, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12853 = texelFetch(CsmMap3, ivec3(_9997, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14797 = clamp(ivec2(_9927) + ivec2(0, -1), ivec2(0), ivec2(_9916));
                                                    float _14858;
                                                    do
                                                    {
                                                        if (_9307 == 0u)
                                                        {
                                                            _14858 = texelFetch(CsmMap0, ivec3(_14797, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 1u)
                                                        {
                                                            _14858 = texelFetch(CsmMap1, ivec3(_14797, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 2u)
                                                        {
                                                            _14858 = texelFetch(CsmMap2, ivec3(_14797, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14858 = texelFetch(CsmMap3, ivec3(_14797, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14877 = clamp(ivec2(_9927) + ivec2(1, -1), ivec2(0), ivec2(_9916));
                                                    float _14938;
                                                    do
                                                    {
                                                        if (_9307 == 0u)
                                                        {
                                                            _14938 = texelFetch(CsmMap0, ivec3(_14877, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 1u)
                                                        {
                                                            _14938 = texelFetch(CsmMap1, ivec3(_14877, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 2u)
                                                        {
                                                            _14938 = texelFetch(CsmMap2, ivec3(_14877, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14938 = texelFetch(CsmMap3, ivec3(_14877, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14961 = clamp(ivec2(_9927) + ivec2(-1, 0), ivec2(0), ivec2(_9916));
                                                    float _15022;
                                                    do
                                                    {
                                                        if (_9307 == 0u)
                                                        {
                                                            _15022 = texelFetch(CsmMap0, ivec3(_14961, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 1u)
                                                        {
                                                            _15022 = texelFetch(CsmMap1, ivec3(_14961, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 2u)
                                                        {
                                                            _15022 = texelFetch(CsmMap2, ivec3(_14961, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15022 = texelFetch(CsmMap3, ivec3(_14961, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15039 = clamp(ivec2(_9927), ivec2(0), ivec2(_9916));
                                                    float _15100;
                                                    do
                                                    {
                                                        if (_9307 == 0u)
                                                        {
                                                            _15100 = texelFetch(CsmMap0, ivec3(_15039, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 1u)
                                                        {
                                                            _15100 = texelFetch(CsmMap1, ivec3(_15039, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 2u)
                                                        {
                                                            _15100 = texelFetch(CsmMap2, ivec3(_15039, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15100 = texelFetch(CsmMap3, ivec3(_15039, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15117 = clamp(ivec2(_9927) + ivec2(1, 0), ivec2(0), ivec2(_9916));
                                                    float _15178;
                                                    do
                                                    {
                                                        if (_9307 == 0u)
                                                        {
                                                            _15178 = texelFetch(CsmMap0, ivec3(_15117, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 1u)
                                                        {
                                                            _15178 = texelFetch(CsmMap1, ivec3(_15117, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 2u)
                                                        {
                                                            _15178 = texelFetch(CsmMap2, ivec3(_15117, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15178 = texelFetch(CsmMap3, ivec3(_15117, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15204 = clamp(ivec2(_9927) + ivec2(-1, 1), ivec2(0), ivec2(_9916));
                                                    float _15265;
                                                    do
                                                    {
                                                        if (_9307 == 0u)
                                                        {
                                                            _15265 = texelFetch(CsmMap0, ivec3(_15204, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 1u)
                                                        {
                                                            _15265 = texelFetch(CsmMap1, ivec3(_15204, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 2u)
                                                        {
                                                            _15265 = texelFetch(CsmMap2, ivec3(_15204, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15265 = texelFetch(CsmMap3, ivec3(_15204, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15282 = clamp(ivec2(_9927) + ivec2(0, 1), ivec2(0), ivec2(_9916));
                                                    float _15343;
                                                    do
                                                    {
                                                        if (_9307 == 0u)
                                                        {
                                                            _15343 = texelFetch(CsmMap0, ivec3(_15282, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 1u)
                                                        {
                                                            _15343 = texelFetch(CsmMap1, ivec3(_15282, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 2u)
                                                        {
                                                            _15343 = texelFetch(CsmMap2, ivec3(_15282, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15343 = texelFetch(CsmMap3, ivec3(_15282, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15360 = clamp(ivec2(_9927) + ivec2(1), ivec2(0), ivec2(_9916));
                                                    float _15421;
                                                    do
                                                    {
                                                        if (_9307 == 0u)
                                                        {
                                                            _15421 = texelFetch(CsmMap0, ivec3(_15360, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 1u)
                                                        {
                                                            _15421 = texelFetch(CsmMap1, ivec3(_15360, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9307 == 2u)
                                                        {
                                                            _15421 = texelFetch(CsmMap2, ivec3(_15360, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15421 = texelFetch(CsmMap3, ivec3(_15360, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15425 = (((((((((_9830[0] * _9831[0]) * float(_9900 <= _12853)) + ((_9830[1] * _9831[0]) * float(_9900 <= _14858))) + ((_9830[2] * _9831[0]) * float(_9900 <= _14938))) + ((_9830[0] * _9831[1]) * float(_9900 <= _15022))) + ((_9830[1] * _9831[1]) * float(_9900 <= _15100))) + ((_9830[2] * _9831[1]) * float(_9900 <= _15178))) + ((_9830[0] * _9831[2]) * float(_9900 <= _15265))) + ((_9830[1] * _9831[2]) * float(_9900 <= _15343))) + ((_9830[2] * _9831[2]) * float(_9900 <= _15421));
                                                    _12848 = _15425;
                                                }
                                                else
                                                {
                                                    float _12850;
                                                    if (_771.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10028 = floor(_9919);
                                                        vec2 _9838 = _9919 - _10028;
                                                        ivec2 _10050 = clamp(ivec2(_10028), ivec2(0), ivec2(_9916));
                                                        float _12842;
                                                        do
                                                        {
                                                            if (_9307 == 0u)
                                                            {
                                                                _12842 = texelFetch(CsmMap0, ivec3(_10050, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 1u)
                                                            {
                                                                _12842 = texelFetch(CsmMap1, ivec3(_10050, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 2u)
                                                            {
                                                                _12842 = texelFetch(CsmMap2, ivec3(_10050, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12842 = texelFetch(CsmMap3, ivec3(_10050, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15441 = clamp(ivec2(_10028) + ivec2(1, 0), ivec2(0), ivec2(_9916));
                                                        float _15512;
                                                        do
                                                        {
                                                            if (_9307 == 0u)
                                                            {
                                                                _15512 = texelFetch(CsmMap0, ivec3(_15441, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 1u)
                                                            {
                                                                _15512 = texelFetch(CsmMap1, ivec3(_15441, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 2u)
                                                            {
                                                                _15512 = texelFetch(CsmMap2, ivec3(_15441, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15512 = texelFetch(CsmMap3, ivec3(_15441, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15533 = clamp(ivec2(_10028) + ivec2(0, 1), ivec2(0), ivec2(_9916));
                                                        float _15604;
                                                        do
                                                        {
                                                            if (_9307 == 0u)
                                                            {
                                                                _15604 = texelFetch(CsmMap0, ivec3(_15533, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 1u)
                                                            {
                                                                _15604 = texelFetch(CsmMap1, ivec3(_15533, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 2u)
                                                            {
                                                                _15604 = texelFetch(CsmMap2, ivec3(_15533, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15604 = texelFetch(CsmMap3, ivec3(_15533, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15619 = clamp(ivec2(_10028) + ivec2(1), ivec2(0), ivec2(_9916));
                                                        float _15690;
                                                        do
                                                        {
                                                            if (_9307 == 0u)
                                                            {
                                                                _15690 = texelFetch(CsmMap0, ivec3(_15619, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 1u)
                                                            {
                                                                _15690 = texelFetch(CsmMap1, ivec3(_15619, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 2u)
                                                            {
                                                                _15690 = texelFetch(CsmMap2, ivec3(_15619, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15690 = texelFetch(CsmMap3, ivec3(_15619, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12850 = (((((1.0 - _9838.x) * (1.0 - _9838.y)) * float(_9900 <= _12842)) + ((_9838.x * (1.0 - _9838.y)) * float(_9900 <= _15512))) + (((1.0 - _9838.x) * _9838.y) * float(_9900 <= _15604))) + ((_9838.x * _9838.y) * float(_9900 <= _15690));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10092 = clamp(ivec2(floor(_9913)), ivec2(0), ivec2(_9916));
                                                        float _12838;
                                                        do
                                                        {
                                                            if (_9307 == 0u)
                                                            {
                                                                _12838 = texelFetch(CsmMap0, ivec3(_10092, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 1u)
                                                            {
                                                                _12838 = texelFetch(CsmMap1, ivec3(_10092, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9307 == 2u)
                                                            {
                                                                _12838 = texelFetch(CsmMap2, ivec3(_10092, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12838 = texelFetch(CsmMap3, ivec3(_10092, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12850 = float(_9900 <= _12838);
                                                    }
                                                    _12848 = _12850;
                                                }
                                                _12857 = _12848;
                                                break;
                                            } while(false);
                                            _12858 = mix(_12827, _12857, clamp((i_viewDepth - (_771.Csm.cascades[_12807].splitFar - _9279)) / _9279, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12858 = _12827;
                                        }
                                        _12859 = _12858;
                                        break;
                                    } while(false);
                                    _12860 = _12859;
                                    break;
                                } while(false);
                                vec3 _5211 = -_1611.SunLight.direction;
                                vec3 _5218 = (_1611.SunLight.color * _1611.SunLight.intensity) * ((_4789 > 0.5) ? _12860 : 1.0);
                                vec3 _12909;
                                if (_5170 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10384 = (_12610 * _5176) - _1611.SunLight.direction;
                                    float _10387 = dot(_10384, _10384);
                                    vec3 _10393 = _10384 * inversesqrt(_10387);
                                    bvec3 _10395 = bvec3(_10387 > 9.9999999392252902907785028219223e-09);
                                    _12909 = ((((_5218 * _12612) * _5167) * pow(clamp(dot(_4897, -vec3(_10395.x ? _10393.x : _5211.x, _10395.y ? _10393.y : _5211.y, _10395.z ? _10393.z : _5211.z)), 0.0, 1.0), max(_5179, 0.5))) * max(_5170, 0.0)) * exp(-max(_5173, 0.0));
                                }
                                else
                                {
                                    _12909 = vec3(0.0);
                                }
                                float _10351 = dot(_12610, _5211);
                                _12937 = _12909 + ((((_5218 * _12612) * _5167) * ((max(0.0, (_10351 + _5184) / (1.0 + _5184)) - max(0.0, _10351)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _12937 = vec3(0.0);
                            }
                            uvec3 _10424 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1664.ClusterGridData.tileSizePx)), uvec2(_1664.ClusterGridData.gridX - 1u, _1664.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1664.ClusterGridData.zNear)) * _1664.ClusterGridData.sliceScale) + _1664.ClusterGridData.sliceBias), 0.0, float(_1664.ClusterGridData.gridZ - 1u))));
                            uint _10490 = (_10424.x + (_10424.y * _1664.ClusterGridData.gridX)) + ((_10424.z * _1664.ClusterGridData.gridX) * _1664.ClusterGridData.gridY);
                            vec3 _12936;
                            _12936 = _12937;
                            mat4 _12239[6];
                            mat4 _12249[6];
                            vec3 _13383;
                            for (uint _12935 = 0u; _12935 < LightGrid_1._data[_10490].count; _12936 = _13383, _12935++)
                            {
                                uint _5287 = LightGrid_1._data[_10490].offset + _12935;
                                if (LightIndexList_1._data[_5287] < _1664.ClusterGridData.numPointLights)
                                {
                                    vec3 _5317 = PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].position - i_worldPos;
                                    float _5319 = length(_5317);
                                    vec3 _5324 = _5317 / vec3(max(_5319, 9.9999997473787516355514526367188e-05));
                                    float _10498 = _5319 / PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].radius;
                                    float _10501 = _10498 * _10498;
                                    float _10506 = clamp(1.0 - (_10501 * _10501), 0.0, 1.0);
                                    float _10514 = (_10506 * _10506) / max(_5319 * _5319, 9.9999997473787516355514526367188e-05);
                                    vec3 _13384;
                                    if (_10514 > 0.0)
                                    {
                                        float _13022;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].flags & 8u) == 0u)
                                            {
                                                _13022 = 1.0;
                                                break;
                                            }
                                            float _13021;
                                            do
                                            {
                                                if (_4789 < 0.5)
                                                {
                                                    _13021 = 1.0;
                                                    break;
                                                }
                                                vec4 _12247 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].posType;
                                                vec4 _12248 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].params;
                                                _12249[0] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].vp[0u]);
                                                _12249[1] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].vp[1u]);
                                                _12249[2] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].vp[2u]);
                                                _12249[3] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].vp[3u]);
                                                _12249[4] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].vp[4u]);
                                                _12249[5] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].vp[5u]);
                                                float _10598 = length(i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].posType.xyz);
                                                float _10608 = dot(_12610, i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].posType.xyz) / max(_10598, 9.9999997473787516355514526367188e-05);
                                                vec3 _10626 = i_worldPos + (_12610 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10598) / _12248.z) * sqrt(clamp(1.0 - (_10608 * _10608), 0.0, 1.0)))));
                                                vec3 _10631 = _10626 - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex].posType.xyz;
                                                vec3 _10542 = _10631;
                                                uint _13010;
                                                if (_12247.w < 0.5)
                                                {
                                                    vec3 _10544 = abs(_10631);
                                                    uint _13011;
                                                    if ((_10544.x >= _10544.y) && (_10544.x >= _10544.z))
                                                    {
                                                        _13011 = (_10542.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13012;
                                                        if (_10544.y >= _10544.z)
                                                        {
                                                            _13012 = (_10542.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13012 = (_10542.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13011 = _13012;
                                                    }
                                                    _13010 = _13011;
                                                }
                                                else
                                                {
                                                    _13010 = 0u;
                                                }
                                                if (_13010 >= uint(_12248.y))
                                                {
                                                    _13021 = 1.0;
                                                    break;
                                                }
                                                vec4 _10545 = vec4(_10626, 1.0) * _12249[_13010];
                                                if (_10545.w <= _12248.x)
                                                {
                                                    _13021 = 1.0;
                                                    break;
                                                }
                                                float _10700 = _10545.x / _10545.w;
                                                float _10705 = _10545.y / _10545.w;
                                                if ((_12247.w >= 0.5) && ((abs(_10700) > 1.0) || (abs(_10705) > 1.0)))
                                                {
                                                    _13021 = 1.0;
                                                    break;
                                                }
                                                int _10725 = int(_12248.z);
                                                int _10737 = clamp(int(roundEven((((clamp(_10700, -1.0, 1.0) * 0.5) + 0.5) * float(_10725)) - 0.5)), 0, _10725 - 1);
                                                int _10749 = clamp(int(roundEven(((0.5 - (clamp(_10705, -1.0, 1.0) * 0.5)) * float(_10725)) - 0.5)), 0, _10725 - 1);
                                                int _10753 = int(_13010) * _10725;
                                                int _10757 = (_10753 + _10725) - 1;
                                                float _10762 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10545.w);
                                                int _10784 = clamp(_10737 + (-1), 0, _10725 - 1);
                                                int _10796 = clamp(clamp(_10749 + (-1), 0, _10725 - 1) + _10753, _10753, _10757);
                                                float _13017;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 0u)
                                                    {
                                                        _13017 = texelFetch(PointShadowMap0, ivec3(_10784, _10796, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 1u)
                                                    {
                                                        _13017 = texelFetch(PointShadowMap1, ivec3(_10784, _10796, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 2u)
                                                    {
                                                        _13017 = texelFetch(PointShadowMap2, ivec3(_10784, _10796, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13017 = texelFetch(PointShadowMap3, ivec3(_10784, _10796, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14137 = clamp(_10737, 0, _10725 - 1);
                                                int _14142 = clamp(clamp(_10749 + (-1), 0, _10725 - 1) + _10753, _10753, _10757);
                                                float _14199;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 0u)
                                                    {
                                                        _14199 = texelFetch(PointShadowMap0, ivec3(_14137, _14142, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 1u)
                                                    {
                                                        _14199 = texelFetch(PointShadowMap1, ivec3(_14137, _14142, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 2u)
                                                    {
                                                        _14199 = texelFetch(PointShadowMap2, ivec3(_14137, _14142, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14199 = texelFetch(PointShadowMap3, ivec3(_14137, _14142, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14218 = clamp(_10737 + 1, 0, _10725 - 1);
                                                int _14223 = clamp(clamp(_10749 + (-1), 0, _10725 - 1) + _10753, _10753, _10757);
                                                float _14280;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 0u)
                                                    {
                                                        _14280 = texelFetch(PointShadowMap0, ivec3(_14218, _14223, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 1u)
                                                    {
                                                        _14280 = texelFetch(PointShadowMap1, ivec3(_14218, _14223, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 2u)
                                                    {
                                                        _14280 = texelFetch(PointShadowMap2, ivec3(_14218, _14223, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14280 = texelFetch(PointShadowMap3, ivec3(_14218, _14223, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14305 = clamp(_10737 + (-1), 0, _10725 - 1);
                                                int _14310 = clamp(clamp(_10749, 0, _10725 - 1) + _10753, _10753, _10757);
                                                float _14367;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 0u)
                                                    {
                                                        _14367 = texelFetch(PointShadowMap0, ivec3(_14305, _14310, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 1u)
                                                    {
                                                        _14367 = texelFetch(PointShadowMap1, ivec3(_14305, _14310, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 2u)
                                                    {
                                                        _14367 = texelFetch(PointShadowMap2, ivec3(_14305, _14310, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14367 = texelFetch(PointShadowMap3, ivec3(_14305, _14310, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14384 = clamp(_10737, 0, _10725 - 1);
                                                int _14389 = clamp(clamp(_10749, 0, _10725 - 1) + _10753, _10753, _10757);
                                                float _14446;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 0u)
                                                    {
                                                        _14446 = texelFetch(PointShadowMap0, ivec3(_14384, _14389, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 1u)
                                                    {
                                                        _14446 = texelFetch(PointShadowMap1, ivec3(_14384, _14389, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 2u)
                                                    {
                                                        _14446 = texelFetch(PointShadowMap2, ivec3(_14384, _14389, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14446 = texelFetch(PointShadowMap3, ivec3(_14384, _14389, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14463 = clamp(_10737 + 1, 0, _10725 - 1);
                                                int _14468 = clamp(clamp(_10749, 0, _10725 - 1) + _10753, _10753, _10757);
                                                float _14525;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 0u)
                                                    {
                                                        _14525 = texelFetch(PointShadowMap0, ivec3(_14463, _14468, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 1u)
                                                    {
                                                        _14525 = texelFetch(PointShadowMap1, ivec3(_14463, _14468, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 2u)
                                                    {
                                                        _14525 = texelFetch(PointShadowMap2, ivec3(_14463, _14468, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14525 = texelFetch(PointShadowMap3, ivec3(_14463, _14468, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14553 = clamp(_10737 + (-1), 0, _10725 - 1);
                                                int _14558 = clamp(clamp(_10749 + 1, 0, _10725 - 1) + _10753, _10753, _10757);
                                                float _14615;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 0u)
                                                    {
                                                        _14615 = texelFetch(PointShadowMap0, ivec3(_14553, _14558, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 1u)
                                                    {
                                                        _14615 = texelFetch(PointShadowMap1, ivec3(_14553, _14558, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 2u)
                                                    {
                                                        _14615 = texelFetch(PointShadowMap2, ivec3(_14553, _14558, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14615 = texelFetch(PointShadowMap3, ivec3(_14553, _14558, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14632 = clamp(_10737, 0, _10725 - 1);
                                                int _14637 = clamp(clamp(_10749 + 1, 0, _10725 - 1) + _10753, _10753, _10757);
                                                float _14694;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 0u)
                                                    {
                                                        _14694 = texelFetch(PointShadowMap0, ivec3(_14632, _14637, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 1u)
                                                    {
                                                        _14694 = texelFetch(PointShadowMap1, ivec3(_14632, _14637, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 2u)
                                                    {
                                                        _14694 = texelFetch(PointShadowMap2, ivec3(_14632, _14637, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14694 = texelFetch(PointShadowMap3, ivec3(_14632, _14637, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14711 = clamp(_10737 + 1, 0, _10725 - 1);
                                                int _14716 = clamp(clamp(_10749 + 1, 0, _10725 - 1) + _10753, _10753, _10757);
                                                float _14773;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 0u)
                                                    {
                                                        _14773 = texelFetch(PointShadowMap0, ivec3(_14711, _14716, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 1u)
                                                    {
                                                        _14773 = texelFetch(PointShadowMap1, ivec3(_14711, _14716, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].shadowIndex == 2u)
                                                    {
                                                        _14773 = texelFetch(PointShadowMap2, ivec3(_14711, _14716, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14773 = texelFetch(PointShadowMap3, ivec3(_14711, _14716, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13021 = ((((((((float(_13017 >= (_10545.w - _10762)) + ((_14199 >= (_10545.w - _10762)) ? 2.0 : 0.0)) + float(_14280 >= (_10545.w - _10762))) + ((_14367 >= (_10545.w - _10762)) ? 2.0 : 0.0)) + ((_14446 >= (_10545.w - _10762)) ? 4.0 : 0.0)) + ((_14525 >= (_10545.w - _10762)) ? 2.0 : 0.0)) + float(_14615 >= (_10545.w - _10762))) + ((_14694 >= (_10545.w - _10762)) ? 2.0 : 0.0)) + float(_14773 >= (_10545.w - _10762))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13022 = _13021;
                                            break;
                                        } while(false);
                                        vec3 _5355 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5287]].intensity) * _10514) * (((_5170 > 0.001000000047497451305389404296875) && (_4789 > 0.5)) ? _13022 : 1.0);
                                        vec3 _13039;
                                        if (_5170 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _10964 = _5324 + (_12610 * _5176);
                                            float _10967 = dot(_10964, _10964);
                                            vec3 _10973 = _10964 * inversesqrt(_10967);
                                            bvec3 _10975 = bvec3(_10967 > 9.9999999392252902907785028219223e-09);
                                            _13039 = ((((_5355 * _12612) * _5167) * pow(clamp(dot(_4897, -vec3(_10975.x ? _10973.x : _5324.x, _10975.y ? _10973.y : _5324.y, _10975.z ? _10973.z : _5324.z)), 0.0, 1.0), max(_5179, 0.5))) * max(_5170, 0.0)) * exp(-max(_5173, 0.0));
                                        }
                                        else
                                        {
                                            _13039 = vec3(0.0);
                                        }
                                        float _10931 = dot(_12610, _5324);
                                        _13384 = _12936 + (_13039 + ((((_5355 * _12612) * _5167) * ((max(0.0, (_10931 + _5184) / (1.0 + _5184)) - max(0.0, _10931)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13384 = _12936;
                                    }
                                    _13383 = _13384;
                                }
                                else
                                {
                                    uint _5374 = LightIndexList_1._data[_5287] - _1664.ClusterGridData.numPointLights;
                                    vec3 _5401 = SpotLightsBuffer_1._data[_5374].position - i_worldPos;
                                    float _5403 = length(_5401);
                                    vec3 _5408 = _5401 / vec3(max(_5403, 9.9999997473787516355514526367188e-05));
                                    float _11007 = _5403 / SpotLightsBuffer_1._data[_5374].radius;
                                    float _11010 = _11007 * _11007;
                                    float _11015 = clamp(1.0 - (_11010 * _11010), 0.0, 1.0);
                                    float _11032 = clamp((dot(-_5408, SpotLightsBuffer_1._data[_5374].direction) * SpotLightsBuffer_1._data[_5374].spotScale) + SpotLightsBuffer_1._data[_5374].spotOffset, 0.0, 1.0);
                                    float _5424 = ((_11015 * _11015) / max(_5403 * _5403, 9.9999997473787516355514526367188e-05)) * (_11032 * _11032);
                                    vec3 _13385;
                                    if (_5424 > 0.0)
                                    {
                                        float _12980;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5374].flags & 8u) == 0u)
                                            {
                                                _12980 = 1.0;
                                                break;
                                            }
                                            float _12979;
                                            do
                                            {
                                                if (_4789 < 0.5)
                                                {
                                                    _12979 = 1.0;
                                                    break;
                                                }
                                                vec4 _12237 = _1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].posType;
                                                vec4 _12238 = _1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].params;
                                                _12239[0] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].vp[0u]);
                                                _12239[1] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].vp[1u]);
                                                _12239[2] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].vp[2u]);
                                                _12239[3] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].vp[3u]);
                                                _12239[4] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].vp[4u]);
                                                _12239[5] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].vp[5u]);
                                                float _11119 = length(i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].posType.xyz);
                                                float _11129 = dot(_12610, i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].posType.xyz) / max(_11119, 9.9999997473787516355514526367188e-05);
                                                vec3 _11147 = i_worldPos + (_12610 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11119) / _12238.z) * sqrt(clamp(1.0 - (_11129 * _11129), 0.0, 1.0)))));
                                                vec3 _11152 = _11147 - _1282.PointShadows[SpotLightsBuffer_1._data[_5374].shadowIndex].posType.xyz;
                                                vec3 _11063 = _11152;
                                                uint _12968;
                                                if (_12237.w < 0.5)
                                                {
                                                    vec3 _11065 = abs(_11152);
                                                    uint _12969;
                                                    if ((_11065.x >= _11065.y) && (_11065.x >= _11065.z))
                                                    {
                                                        _12969 = (_11063.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _12970;
                                                        if (_11065.y >= _11065.z)
                                                        {
                                                            _12970 = (_11063.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _12970 = (_11063.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _12969 = _12970;
                                                    }
                                                    _12968 = _12969;
                                                }
                                                else
                                                {
                                                    _12968 = 0u;
                                                }
                                                if (_12968 >= uint(_12238.y))
                                                {
                                                    _12979 = 1.0;
                                                    break;
                                                }
                                                vec4 _11066 = vec4(_11147, 1.0) * _12239[_12968];
                                                if (_11066.w <= _12238.x)
                                                {
                                                    _12979 = 1.0;
                                                    break;
                                                }
                                                float _11221 = _11066.x / _11066.w;
                                                float _11226 = _11066.y / _11066.w;
                                                if ((_12237.w >= 0.5) && ((abs(_11221) > 1.0) || (abs(_11226) > 1.0)))
                                                {
                                                    _12979 = 1.0;
                                                    break;
                                                }
                                                int _11246 = int(_12238.z);
                                                int _11258 = clamp(int(roundEven((((clamp(_11221, -1.0, 1.0) * 0.5) + 0.5) * float(_11246)) - 0.5)), 0, _11246 - 1);
                                                int _11270 = clamp(int(roundEven(((0.5 - (clamp(_11226, -1.0, 1.0) * 0.5)) * float(_11246)) - 0.5)), 0, _11246 - 1);
                                                int _11274 = int(_12968) * _11246;
                                                int _11278 = (_11274 + _11246) - 1;
                                                float _11283 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11066.w);
                                                int _11305 = clamp(_11258 + (-1), 0, _11246 - 1);
                                                int _11317 = clamp(clamp(_11270 + (-1), 0, _11246 - 1) + _11274, _11274, _11278);
                                                float _12975;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 0u)
                                                    {
                                                        _12975 = texelFetch(PointShadowMap0, ivec3(_11305, _11317, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 1u)
                                                    {
                                                        _12975 = texelFetch(PointShadowMap1, ivec3(_11305, _11317, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 2u)
                                                    {
                                                        _12975 = texelFetch(PointShadowMap2, ivec3(_11305, _11317, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12975 = texelFetch(PointShadowMap3, ivec3(_11305, _11317, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13479 = clamp(_11258, 0, _11246 - 1);
                                                int _13484 = clamp(clamp(_11270 + (-1), 0, _11246 - 1) + _11274, _11274, _11278);
                                                float _13541;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 0u)
                                                    {
                                                        _13541 = texelFetch(PointShadowMap0, ivec3(_13479, _13484, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 1u)
                                                    {
                                                        _13541 = texelFetch(PointShadowMap1, ivec3(_13479, _13484, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 2u)
                                                    {
                                                        _13541 = texelFetch(PointShadowMap2, ivec3(_13479, _13484, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13541 = texelFetch(PointShadowMap3, ivec3(_13479, _13484, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13560 = clamp(_11258 + 1, 0, _11246 - 1);
                                                int _13565 = clamp(clamp(_11270 + (-1), 0, _11246 - 1) + _11274, _11274, _11278);
                                                float _13622;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 0u)
                                                    {
                                                        _13622 = texelFetch(PointShadowMap0, ivec3(_13560, _13565, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 1u)
                                                    {
                                                        _13622 = texelFetch(PointShadowMap1, ivec3(_13560, _13565, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 2u)
                                                    {
                                                        _13622 = texelFetch(PointShadowMap2, ivec3(_13560, _13565, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13622 = texelFetch(PointShadowMap3, ivec3(_13560, _13565, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13647 = clamp(_11258 + (-1), 0, _11246 - 1);
                                                int _13652 = clamp(clamp(_11270, 0, _11246 - 1) + _11274, _11274, _11278);
                                                float _13709;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 0u)
                                                    {
                                                        _13709 = texelFetch(PointShadowMap0, ivec3(_13647, _13652, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 1u)
                                                    {
                                                        _13709 = texelFetch(PointShadowMap1, ivec3(_13647, _13652, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 2u)
                                                    {
                                                        _13709 = texelFetch(PointShadowMap2, ivec3(_13647, _13652, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13709 = texelFetch(PointShadowMap3, ivec3(_13647, _13652, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13726 = clamp(_11258, 0, _11246 - 1);
                                                int _13731 = clamp(clamp(_11270, 0, _11246 - 1) + _11274, _11274, _11278);
                                                float _13788;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 0u)
                                                    {
                                                        _13788 = texelFetch(PointShadowMap0, ivec3(_13726, _13731, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 1u)
                                                    {
                                                        _13788 = texelFetch(PointShadowMap1, ivec3(_13726, _13731, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 2u)
                                                    {
                                                        _13788 = texelFetch(PointShadowMap2, ivec3(_13726, _13731, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13788 = texelFetch(PointShadowMap3, ivec3(_13726, _13731, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13805 = clamp(_11258 + 1, 0, _11246 - 1);
                                                int _13810 = clamp(clamp(_11270, 0, _11246 - 1) + _11274, _11274, _11278);
                                                float _13867;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 0u)
                                                    {
                                                        _13867 = texelFetch(PointShadowMap0, ivec3(_13805, _13810, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 1u)
                                                    {
                                                        _13867 = texelFetch(PointShadowMap1, ivec3(_13805, _13810, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 2u)
                                                    {
                                                        _13867 = texelFetch(PointShadowMap2, ivec3(_13805, _13810, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13867 = texelFetch(PointShadowMap3, ivec3(_13805, _13810, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13895 = clamp(_11258 + (-1), 0, _11246 - 1);
                                                int _13900 = clamp(clamp(_11270 + 1, 0, _11246 - 1) + _11274, _11274, _11278);
                                                float _13957;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 0u)
                                                    {
                                                        _13957 = texelFetch(PointShadowMap0, ivec3(_13895, _13900, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 1u)
                                                    {
                                                        _13957 = texelFetch(PointShadowMap1, ivec3(_13895, _13900, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 2u)
                                                    {
                                                        _13957 = texelFetch(PointShadowMap2, ivec3(_13895, _13900, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13957 = texelFetch(PointShadowMap3, ivec3(_13895, _13900, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13974 = clamp(_11258, 0, _11246 - 1);
                                                int _13979 = clamp(clamp(_11270 + 1, 0, _11246 - 1) + _11274, _11274, _11278);
                                                float _14036;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 0u)
                                                    {
                                                        _14036 = texelFetch(PointShadowMap0, ivec3(_13974, _13979, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 1u)
                                                    {
                                                        _14036 = texelFetch(PointShadowMap1, ivec3(_13974, _13979, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 2u)
                                                    {
                                                        _14036 = texelFetch(PointShadowMap2, ivec3(_13974, _13979, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14036 = texelFetch(PointShadowMap3, ivec3(_13974, _13979, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14053 = clamp(_11258 + 1, 0, _11246 - 1);
                                                int _14058 = clamp(clamp(_11270 + 1, 0, _11246 - 1) + _11274, _11274, _11278);
                                                float _14115;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 0u)
                                                    {
                                                        _14115 = texelFetch(PointShadowMap0, ivec3(_14053, _14058, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 1u)
                                                    {
                                                        _14115 = texelFetch(PointShadowMap1, ivec3(_14053, _14058, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5374].shadowIndex == 2u)
                                                    {
                                                        _14115 = texelFetch(PointShadowMap2, ivec3(_14053, _14058, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14115 = texelFetch(PointShadowMap3, ivec3(_14053, _14058, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _12979 = ((((((((float(_12975 >= (_11066.w - _11283)) + ((_13541 >= (_11066.w - _11283)) ? 2.0 : 0.0)) + float(_13622 >= (_11066.w - _11283))) + ((_13709 >= (_11066.w - _11283)) ? 2.0 : 0.0)) + ((_13788 >= (_11066.w - _11283)) ? 4.0 : 0.0)) + ((_13867 >= (_11066.w - _11283)) ? 2.0 : 0.0)) + float(_13957 >= (_11066.w - _11283))) + ((_14036 >= (_11066.w - _11283)) ? 2.0 : 0.0)) + float(_14115 >= (_11066.w - _11283))) * 0.0625;
                                                break;
                                            } while(false);
                                            _12980 = _12979;
                                            break;
                                        } while(false);
                                        vec3 _5451 = ((SpotLightsBuffer_1._data[_5374].color * SpotLightsBuffer_1._data[_5374].intensity) * _5424) * (((_5170 > 0.001000000047497451305389404296875) && (_4789 > 0.5)) ? _12980 : 1.0);
                                        vec3 _13000;
                                        if (_5170 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11485 = _5408 + (_12610 * _5176);
                                            float _11488 = dot(_11485, _11485);
                                            vec3 _11494 = _11485 * inversesqrt(_11488);
                                            bvec3 _11496 = bvec3(_11488 > 9.9999999392252902907785028219223e-09);
                                            _13000 = ((((_5451 * _12612) * _5167) * pow(clamp(dot(_4897, -vec3(_11496.x ? _11494.x : _5408.x, _11496.y ? _11494.y : _5408.y, _11496.z ? _11494.z : _5408.z)), 0.0, 1.0), max(_5179, 0.5))) * max(_5170, 0.0)) * exp(-max(_5173, 0.0));
                                        }
                                        else
                                        {
                                            _13000 = vec3(0.0);
                                        }
                                        float _11452 = dot(_12610, _5408);
                                        _13385 = _12936 + (_13000 + ((((_5451 * _12612) * _5167) * ((max(0.0, (_11452 + _5184) / (1.0 + _5184)) - max(0.0, _11452)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13385 = _12936;
                                    }
                                    _13383 = _13385;
                                }
                            }
                            _13075 = _5093 + (_12936 * _5187);
                        }
                        else
                        {
                            _13075 = _5093;
                        }
                        _13074 = _13075;
                    }
                    else
                    {
                        _13074 = _5093;
                    }
                    _13073 = _13074;
                }
                _13072 = _13073;
            }
            else
            {
                vec3 _13076;
                if (((i_sssH.w > 0.5) || ((_4717 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5496 = -_1611.SunLight.direction;
                    bvec3 _5497 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _5506 = _1611.SunLight.color * _1611.SunLight.intensity;
                    bvec3 _5507 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _12806;
                    do
                    {
                        float _11540 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11540 <= 0.001000000047497451305389404296875)
                        {
                            _12806 = _5093;
                            break;
                        }
                        float _11554 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11573 = clamp(min(clamp((dot(_12610, vec3(_5497.x ? _5496.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5497.y ? _5496.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5497.z ? _5496.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11554) / (1.0 + _11554), 0.0, 1.0), clamp(dot(_5093, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12612 * vec3(_5507.x ? _5506.x : vec3(1.0).x, _5507.y ? _5506.y : vec3(1.0).y, _5507.z ? _5506.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11554 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11581 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11573 * 2.0));
                        vec3 _11588 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11573 - 0.5) * 2.0));
                        bvec3 _11589 = bvec3(_11573 < 0.5);
                        vec3 _11590 = vec3(_11589.x ? _11581.x : _11588.x, _11589.y ? _11581.y : _11588.y, _11589.z ? _11581.z : _11588.z);
                        _12806 = mix(_5093, _5093 * (_11590 / vec3(max(dot(_11590, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11540));
                        break;
                    } while(false);
                    _13076 = _12806;
                }
                else
                {
                    _13076 = _5093;
                }
                _13072 = _13076;
            }
            _13071 = _13072;
        }
        else
        {
            _13071 = _5093;
        }
        vec3 _5535 = _13071 + i_emissive;
        vec3 _13192;
        if (_4724 == 1)
        {
            _13192 = _12612 + i_emissive;
        }
        else
        {
            vec3 _13193;
            if (_4724 == 2)
            {
                vec3 _5552 = -_1611.SunLight.direction;
                bvec3 _5553 = bvec3(_1601.Globals.hasSun != 0u);
                vec3 _5554 = vec3(_5553.x ? _5552.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5553.y ? _5552.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5553.z ? _5552.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5562 = _1611.SunLight.color * _1611.SunLight.intensity;
                bvec3 _5563 = bvec3(_1601.Globals.hasSun != 0u);
                float _11625 = clamp(dot(_12610, normalize(_4897 + _5554)), 0.0, 1.0);
                float _11643 = ((_11625 * _11625) * (-0.999997437000274658203125)) + 1.0;
                _13193 = _5535 + ((vec3(_5563.x ? _5562.x : vec3(1.0).x, _5563.y ? _5562.y : vec3(1.0).y, _5563.z ? _5562.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11643) * _11643, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12610, _4897), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12610, _5554), 0.0, 1.0));
            }
            else
            {
                vec3 _13194;
                if (_4724 == 3)
                {
                    vec3 _11664 = reflect(-_4897, _12610);
                    vec3 _11695 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11664.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11704 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11664.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11705 = bvec3(_11664.y >= 0.0);
                    vec3 _11713 = mix(vec3(0.07999999821186065673828125), _12612, vec3(0.85000002384185791015625));
                    _13194 = (_5535 * 0.3499999940395355224609375) + ((vec3(_11705.x ? _11695.x : _11704.x, _11705.y ? _11695.y : _11704.y, _11705.z ? _11695.z : _11704.z) * (_11713 + ((vec3(1.0) - _11713) * pow(clamp(1.0 - clamp(dot(_12610, _4897), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4926 * 0.75)));
                }
                else
                {
                    vec3 _13195;
                    if (_4724 == 4)
                    {
                        _13195 = (_12612 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12610, _4897), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13196;
                        if (_4724 == 5)
                        {
                            vec3 _5607 = -_1611.SunLight.direction;
                            bvec3 _5608 = bvec3(_1601.Globals.hasSun != 0u);
                            vec3 _5609 = vec3(_5608.x ? _5607.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5608.y ? _5607.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5608.z ? _5607.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5617 = _1611.SunLight.color * _1611.SunLight.intensity;
                            bvec3 _5618 = bvec3(_1601.Globals.hasSun != 0u);
                            vec3 _5619 = vec3(_5618.x ? _5617.x : vec3(1.0).x, _5618.y ? _5617.y : vec3(1.0).y, _5618.z ? _5617.z : vec3(1.0).z);
                            float _11767 = dot(_12610, _5609);
                            _13196 = ((((_12612 * _5619) * ((_11767 > 0.550000011920928955078125) ? 1.0 : ((_11767 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5619 * ((step(0.959999978542327880859375, clamp(dot(_12610, normalize(_4897 + _5609)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12610, _4897), 0.0, 1.0)) * 0.25)))) * _4946) + i_emissive;
                        }
                        else
                        {
                            vec3 _13197;
                            if (_4724 == 6)
                            {
                                vec3 _11816 = _12612 * 2.2000000476837158203125;
                                bvec3 _11817 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13197 = vec3(_11817.x ? i_emissive.x : _11816.x, _11817.y ? i_emissive.y : _11816.y, _11817.z ? i_emissive.z : _11816.z);
                            }
                            else
                            {
                                _13197 = _5535;
                            }
                            _13196 = _13197;
                        }
                        _13195 = _13196;
                    }
                    _13194 = _13195;
                }
                _13193 = _13194;
            }
            _13192 = _13193;
        }
        float _13209;
        if ((_4717 & 8388608u) != 0u)
        {
            _13209 = i_baseColor.w * _12609;
        }
        else
        {
            _13209 = i_baseColor.w;
        }
        vec3 _13207;
        if (_4729 > 0.0040000001899898052215576171875)
        {
            vec3 _5662 = -_1611.SunLight.direction;
            bvec3 _5663 = bvec3(_1601.Globals.hasSun != 0u);
            vec3 _5664 = vec3(_5663.x ? _5662.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5663.y ? _5662.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5663.z ? _5662.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5672 = _1611.SunLight.color * _1611.SunLight.intensity;
            bvec3 _5673 = bvec3(_1601.Globals.hasSun != 0u);
            float _11838 = clamp(dot(_12610, normalize(_4897 + _5664)), 0.0, 1.0);
            float _11856 = ((_11838 * _11838) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11877 = reflect(-_4897, _12610);
            vec3 _11908 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11877.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11917 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11877.y * (-2.5), 0.0, 1.0)));
            bvec3 _11918 = bvec3(_11877.y >= 0.0);
            _13207 = _13192 + ((((vec3(_5673.x ? _5672.x : vec3(1.0).x, _5673.y ? _5672.y : vec3(1.0).y, _5673.z ? _5672.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11856) * _11856, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12610, _4897), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12610, _5664), 0.0, 1.0)) + ((((vec3(_11918.x ? _11908.x : _11917.x, _11918.y ? _11908.y : _11917.y, _11918.z ? _11908.z : _11917.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12610, _4897), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4951, 5.0)))) * 0.550000011920928955078125)) * _4729);
        }
        else
        {
            _13207 = _13192;
        }
        vec3 _13210;
        float _13220;
        if (_4734 > 0.0040000001899898052215576171875)
        {
            float _5708 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4951, 5.0));
            vec3 _11948 = reflect(-_4897, _12610);
            vec3 _11979 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11948.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11988 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11948.y * (-2.5), 0.0, 1.0)));
            bvec3 _11989 = bvec3(_11948.y >= 0.0);
            vec3 _11997 = mix(vec3(0.07999999821186065673828125), mix(_12612, vec3(1.0), vec3(_5708)), vec3(0.85000002384185791015625));
            _13220 = mix(_13209, clamp((_5708 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4734);
            _13210 = mix(_13207, (((vec3(_11989.x ? _11979.x : _11988.x, _11989.y ? _11979.y : _11988.y, _11989.z ? _11979.z : _11988.z) * (_11997 + ((vec3(1.0) - _11997) * pow(clamp(1.0 - clamp(dot(_12610, _4897), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4926 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13207 * 0.3499999940395355224609375), vec3(_4734));
        }
        else
        {
            _13220 = _13209;
            _13210 = _13207;
        }
        vec3 _13212;
        if (i_fogParams.z > 0.0)
        {
            _13212 = mix(_13210, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13212 = _13210;
        }
        vec3 _13214;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13213;
            if (_1601.Globals.hasSun != 0u)
            {
                _13213 = mix(i_aerialColor.xyz, _1611.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4897, -_1611.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13213 = i_aerialColor.xyz;
            }
            _13214 = mix(_13212, _13213, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13214 = _13212;
        }
        if (_4724 == 1)
        {
            vec3 _12026 = clamp(_13214, vec3(0.0), vec3(1.0));
            _13223 = vec4(mix(pow((_12026 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12026 * vec3(0.077399380505084991455078125), step(_12026, vec3(0.040449999272823333740234375))), _13220);
            break;
        }
        uint _5854 = (_1601.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13216;
        do
        {
            if (_5854 == 1u)
            {
                vec3 _12071 = max(_13214, vec3(0.0));
                vec3 _12089 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12071), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12071), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12071)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12116 = _12089 * _12089;
                vec3 _12119 = _12116 * _12116;
                vec3 _12144 = (((((((_12119 * 15.5) * _12116) - ((_12119 * 40.1399993896484375) * _12089)) + (_12119 * 31.95999908447265625)) - ((_12116 * 6.868000030517578125) * _12089)) + (_12116 * 0.4298000037670135498046875)) + (_12089 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12102 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12144), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12144), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12144)), vec3(0.0), vec3(1.0));
                _13216 = mix(vec3(0.0), pow(max(_12102, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12102));
                break;
            }
            if (_5854 == 2u)
            {
                vec3 _13215;
                do
                {
                    vec3 _12157 = max(_13214, vec3(0.0));
                    vec3 _12147 = _12157;
                    float _12165 = min(_12147.x, min(_12147.y, _12147.z));
                    _12147 = _12157 - vec3((_12165 < 0.07999999821186065673828125) ? (_12165 - ((6.25 * _12165) * _12165)) : 0.039999999105930328369140625);
                    float _12180 = _12147.x;
                    float _12182 = _12147.y;
                    float _12184 = _12147.z;
                    float _12186 = max(_12180, max(_12182, _12184));
                    if (_12186 < 0.7599999904632568359375)
                    {
                        _13215 = _12147;
                        break;
                    }
                    float _12196 = 1.0 - (0.057599999010562896728515625 / (_12186 + (-0.519999980926513671875)));
                    vec3 _12200 = _12147;
                    vec3 _12201 = _12200 * (_12196 / _12186);
                    _12147 = _12201;
                    _13215 = mix(_12201, vec3(_12196), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12186 - _12196)) + 1.0))));
                    break;
                } while(false);
                _13216 = _13215;
                break;
            }
            _13216 = clamp((_13214 * ((_13214 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13214 * ((_13214 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13223 = vec4(_13216, _13220);
        break;
    } while(false);
    _entryPointOutput = _13223;
}

