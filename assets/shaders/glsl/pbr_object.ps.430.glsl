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
    vec4 _13220;
    do
    {
        vec2 _4696 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
        vec3 _4699 = dFdx(i_worldPos);
        vec3 _4702 = dFdy(i_worldPos);
        vec2 _4704 = dFdx(_4696);
        vec2 _4439 = _4704;
        vec2 _4706 = dFdy(_4696);
        vec2 _4440 = _4706;
        uint _4714 = uint(max(i_texInfo.z, 0.0) + 0.5);
        int _4721 = int((_4714 >> 1u) & 15u);
        float _4726 = float((_4714 >> 5u) & 127u) * 0.0078740157186985015869140625;
        float _4731 = float((_4714 >> 12u) & 127u) * 0.0078740157186985015869140625;
        float _12606;
        vec3 _12609;
        if ((_4714 & 1u) != 0u)
        {
            vec4 _4753 = textureGrad(AlbedoMap, _4696, _4704, _4706);
            vec4 _4452 = _4753;
            _12609 = i_baseColor.xyz * _4753.xyz;
            _12606 = _4452.w;
        }
        else
        {
            _12609 = i_baseColor.xyz;
            _12606 = 1.0;
        }
        if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _12606) < i_normalInfo.y))
        {
            discard;
        }
        uint _4783 = uint(floor(max(i_material.z, 0.0) + 0.5));
        float _4786 = float(_4783 & 1u);
        uint _4789 = (_4783 >> 1u) & 63u;
        vec3 _4792 = normalize(i_normal);
        vec3 _12607;
        if (i_normalInfo.x > 0.0)
        {
            vec4 _4803 = textureGrad(NormalMap, _4696, _4704, _4706);
            vec4 _4459 = _4803;
            vec2 _4808 = (_4803.xy * 2.0) - vec2(1.0);
            vec2 _4460 = _4808;
            vec3 _4462 = vec3(_4460.x, -_4460.y, (_4459.z < 0.00999999977648258209228515625) ? sqrt(max(0.0, 1.0 - dot(_4808, _4808))) : ((_4459.z * 2.0) - 1.0));
            vec3 _4832 = cross(_4702, _4792);
            vec3 _4835 = cross(_4792, _4699);
            vec3 _4844 = (_4832 * _4439.x) + (_4835 * _4440.x);
            vec3 _4853 = (_4832 * _4439.y) + (_4835 * _4440.y);
            float _4862 = inversesqrt(max(max(dot(_4844, _4844), dot(_4853, _4853)), 9.9999999600419720025001879548654e-13));
            _12607 = normalize(mix(_4792, normalize(((_4844 * (_4462.x * _4862)) + (_4853 * (_4462.y * _4862))) + (_4792 * _4462.z)), vec3(i_normalInfo.x)));
        }
        else
        {
            _12607 = _4792;
        }
        vec3 _4894 = normalize(i_toCam);
        vec3 _4901 = dFdx(_12607);
        vec3 _4903 = dFdy(_12607);
        float _4923 = max(sqrt(clamp((i_material.y * i_material.y) + min(0.180000007152557373046875, 0.25 * (dot(_4901, _4901) + dot(_4903, _4903))), 0.0, 1.0)), 0.04500000178813934326171875);
        vec4 _4942 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        float _4943 = _4942.x;
        float _4948 = max(dot(_12607, _4894), 9.9999997473787516355514526367188e-05);
        vec3 _4952 = mix(vec3(0.039999999105930328369140625), _12609, vec3(i_material.x));
        vec2 _5879 = (clamp(vec2(clamp(_4948, 0.0, 1.0), clamp(_4923, 0.0, 1.0)), vec2(0.015625), vec2(0.984375)) * 32.0) - vec2(0.5);
        ivec2 _5881 = ivec2(_5879);
        ivec2 _5865 = _5881;
        ivec2 _5885 = min((_5881 + ivec2(1)), ivec2(31));
        ivec2 _5866 = _5885;
        vec2 _5867 = _5879 - vec2(_5881);
        vec2 _4476 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_5881, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5866.x, _5865.y, 0).xy, 0).xy), vec2(_5867.x)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_5865.x, _5866.y, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_5885, 0).xy, 0).xy), vec2(_5867.x)), vec2(_5867.y));
        vec3 _4964 = (_4952 * _4476.x) + vec3(_4476.y);
        float _4972 = 1.0 - clamp(_4476.x + _4476.y, 0.0, 1.0);
        vec3 _4979 = _4952 + ((vec3(1.0) - _4952) * vec3(0.0476190485060214996337890625));
        vec3 _4994 = _4964 + (((_4964 * _4979) * _4972) / max(vec3(1.0) - (_4979 * _4972), vec3(9.9999997473787516355514526367188e-05)));
        float _5972 = _4923 * _4923;
        float _5975 = clamp(1.0 - _5972, 0.0, 1.0);
        vec4 _5036 = texelFetch(GiMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        vec4 _4488 = _5036;
        vec3 _4490 = _12607;
        vec3 _6066 = (((((((_1881.Ibl.sh[0].xyz + (_1881.Ibl.sh[1].xyz * _4490.y)) + (_1881.Ibl.sh[2].xyz * _4490.z)) + (_1881.Ibl.sh[3].xyz * _4490.x)) + (_1881.Ibl.sh[4].xyz * (_4490.x * _4490.y))) + (_1881.Ibl.sh[5].xyz * (_4490.y * _4490.z))) + (_1881.Ibl.sh[6].xyz * (((3.0 * _4490.z) * _4490.z) - 1.0))) + (_1881.Ibl.sh[7].xyz * (_4490.x * _4490.z))) + (_1881.Ibl.sh[8].xyz * ((_4490.x * _4490.x) - (_4490.y * _4490.y)));
        vec3 _4492 = normalize(mix(_12607, (_12607 * (2.0 * dot(_12607, _4894))) - _4894, vec3(_5975 * (sqrt(_5975) + _5972))));
        vec3 _6153 = (((((((_1881.Ibl.sh[0].xyz + (_1881.Ibl.sh[1].xyz * _4492.y)) + (_1881.Ibl.sh[2].xyz * _4492.z)) + (_1881.Ibl.sh[3].xyz * _4492.x)) + (_1881.Ibl.sh[4].xyz * (_4492.x * _4492.y))) + (_1881.Ibl.sh[5].xyz * (_4492.y * _4492.z))) + (_1881.Ibl.sh[6].xyz * (((3.0 * _4492.z) * _4492.z) - 1.0))) + (_1881.Ibl.sh[7].xyz * (_4492.x * _4492.z))) + (_1881.Ibl.sh[8].xyz * ((_4492.x * _4492.x) - (_4492.y * _4492.y)));
        vec3 _12718;
        if (_1601.Globals.hasSun != 0u)
        {
            vec3 _12610;
            do
            {
                float _6445 = clamp(dot(_12607, -_1611.SunLight.direction), 0.0, 1.0);
                if (_6445 <= 0.0)
                {
                    _12610 = vec3(0.0);
                    break;
                }
                vec3 _6454 = normalize(_4894 - _1611.SunLight.direction);
                float _6460 = max(dot(_12607, _4894), 9.9999997473787516355514526367188e-05);
                float _6465 = clamp(dot(_12607, _6454), 0.0, 1.0);
                vec3 _6476 = mix(vec3(0.039999999105930328369140625), _12609, vec3(i_material.x));
                float _6520 = clamp(1.0 - clamp(dot(_4894, _6454), 0.0, 1.0), 0.0, 1.0);
                float _6523 = _6520 * _6520;
                vec3 _6534 = _6476 + ((vec3(1.0) - _6476) * ((_6523 * _6523) * _6520));
                float _6542 = max(_4923, 0.04500000178813934326171875);
                float _6545 = _6542 * _6542;
                float _6548 = _6545 * _6545;
                float _6556 = max(((_6465 * _6465) * (_6548 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6570 = max(_4923, 0.04500000178813934326171875);
                float _6577 = ((_6570 * _6570) * _6570) * _6570;
                _12610 = ((((((vec3(1.0) - _6534) * (1.0 - i_material.x)) * _12609) * vec3(0.3183098733425140380859375)) + (_6534 * ((_6548 / ((3.1415927410125732421875 * _6556) * _6556)) * (0.5 / max((_6445 * sqrt(((_6460 * _6460) * (1.0 - _6577)) + _6577)) + (_6460 * sqrt(((_6445 * _6445) * (1.0 - _6577)) + _6577)), 9.9999997473787516355514526367188e-06))))) * (_1611.SunLight.color * _1611.SunLight.intensity)) * _6445;
                break;
            } while(false);
            vec3 _12689;
            if ((_4786 > 0.5) && any(greaterThan(_12610, vec3(0.0))))
            {
                float _12664;
                do
                {
                    if (i_sunFromRt > 0.5)
                    {
                        _12664 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                        break;
                    }
                    float _12663;
                    do
                    {
                        uint _12611;
                        _12611 = 0u;
                        uint _6668;
                        for (; (_12611 < _771.Csm.cascadeCount) && (i_viewDepth > _771.Csm.cascades[_12611].splitFar); _12611 = _6668)
                        {
                            _6668 = _12611 + uint(1);
                        }
                        if (_12611 >= _771.Csm.cascadeCount)
                        {
                            _12663 = 1.0;
                            break;
                        }
                        float _12631;
                        do
                        {
                            vec4 _6802 = vec4(i_worldPos + (_12607 * (_771.Csm.normalBias * _771.Csm.cascades[_12611].texelWorldSize)), 1.0) * _771.Csm.cascades[_12611].viewProj;
                            vec3 _6743 = _6802.xyz;
                            if (any(greaterThan(abs(_6802.xy), vec2(1.0))) || (_6743.z > 1.0))
                            {
                                _12631 = 1.0;
                                break;
                            }
                            float _6822 = _6743.z - (_771.Csm.depthBias / _771.Csm.cascades[_12611].depthRange);
                            vec2 _6835 = vec2((_6743.x * 0.5) + 0.5, 0.5 - (_6743.y * 0.5)) * _771.Csm.shadowMapSize;
                            int _6838 = int(_771.Csm.shadowMapSize) - 1;
                            vec2 _6841 = _6835 - vec2(0.5);
                            float _12622;
                            if (_771.Csm.pcfTaps >= 9u)
                            {
                                vec2 _6849 = floor(_6835);
                                vec2 _6751 = _6841 - _6849;
                                float _6752[3] = float[]((0.5 * (0.5 - _6751.x)) * (0.5 - _6751.x), 0.75 - (_6751.x * _6751.x), (0.5 * (0.5 + _6751.x)) * (0.5 + _6751.x));
                                float _6753[3] = float[]((0.5 * (0.5 - _6751.y)) * (0.5 - _6751.y), 0.75 - (_6751.y * _6751.y), (0.5 * (0.5 + _6751.y)) * (0.5 + _6751.y));
                                ivec2 _6919 = clamp(ivec2(_6849) + ivec2(-1), ivec2(0), ivec2(_6838));
                                float _12627;
                                do
                                {
                                    if (_12611 == 0u)
                                    {
                                        _12627 = texelFetch(CsmMap0, ivec3(_6919, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 1u)
                                    {
                                        _12627 = texelFetch(CsmMap1, ivec3(_6919, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 2u)
                                    {
                                        _12627 = texelFetch(CsmMap2, ivec3(_6919, 0).xy, 0).x;
                                        break;
                                    }
                                    _12627 = texelFetch(CsmMap3, ivec3(_6919, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18855 = clamp(ivec2(_6849) + ivec2(0, -1), ivec2(0), ivec2(_6838));
                                float _18916;
                                do
                                {
                                    if (_12611 == 0u)
                                    {
                                        _18916 = texelFetch(CsmMap0, ivec3(_18855, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 1u)
                                    {
                                        _18916 = texelFetch(CsmMap1, ivec3(_18855, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 2u)
                                    {
                                        _18916 = texelFetch(CsmMap2, ivec3(_18855, 0).xy, 0).x;
                                        break;
                                    }
                                    _18916 = texelFetch(CsmMap3, ivec3(_18855, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _18935 = clamp(ivec2(_6849) + ivec2(1, -1), ivec2(0), ivec2(_6838));
                                float _18996;
                                do
                                {
                                    if (_12611 == 0u)
                                    {
                                        _18996 = texelFetch(CsmMap0, ivec3(_18935, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 1u)
                                    {
                                        _18996 = texelFetch(CsmMap1, ivec3(_18935, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 2u)
                                    {
                                        _18996 = texelFetch(CsmMap2, ivec3(_18935, 0).xy, 0).x;
                                        break;
                                    }
                                    _18996 = texelFetch(CsmMap3, ivec3(_18935, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19019 = clamp(ivec2(_6849) + ivec2(-1, 0), ivec2(0), ivec2(_6838));
                                float _19080;
                                do
                                {
                                    if (_12611 == 0u)
                                    {
                                        _19080 = texelFetch(CsmMap0, ivec3(_19019, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 1u)
                                    {
                                        _19080 = texelFetch(CsmMap1, ivec3(_19019, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 2u)
                                    {
                                        _19080 = texelFetch(CsmMap2, ivec3(_19019, 0).xy, 0).x;
                                        break;
                                    }
                                    _19080 = texelFetch(CsmMap3, ivec3(_19019, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19097 = clamp(ivec2(_6849), ivec2(0), ivec2(_6838));
                                float _19158;
                                do
                                {
                                    if (_12611 == 0u)
                                    {
                                        _19158 = texelFetch(CsmMap0, ivec3(_19097, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 1u)
                                    {
                                        _19158 = texelFetch(CsmMap1, ivec3(_19097, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 2u)
                                    {
                                        _19158 = texelFetch(CsmMap2, ivec3(_19097, 0).xy, 0).x;
                                        break;
                                    }
                                    _19158 = texelFetch(CsmMap3, ivec3(_19097, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19175 = clamp(ivec2(_6849) + ivec2(1, 0), ivec2(0), ivec2(_6838));
                                float _19236;
                                do
                                {
                                    if (_12611 == 0u)
                                    {
                                        _19236 = texelFetch(CsmMap0, ivec3(_19175, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 1u)
                                    {
                                        _19236 = texelFetch(CsmMap1, ivec3(_19175, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 2u)
                                    {
                                        _19236 = texelFetch(CsmMap2, ivec3(_19175, 0).xy, 0).x;
                                        break;
                                    }
                                    _19236 = texelFetch(CsmMap3, ivec3(_19175, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19262 = clamp(ivec2(_6849) + ivec2(-1, 1), ivec2(0), ivec2(_6838));
                                float _19323;
                                do
                                {
                                    if (_12611 == 0u)
                                    {
                                        _19323 = texelFetch(CsmMap0, ivec3(_19262, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 1u)
                                    {
                                        _19323 = texelFetch(CsmMap1, ivec3(_19262, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 2u)
                                    {
                                        _19323 = texelFetch(CsmMap2, ivec3(_19262, 0).xy, 0).x;
                                        break;
                                    }
                                    _19323 = texelFetch(CsmMap3, ivec3(_19262, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19340 = clamp(ivec2(_6849) + ivec2(0, 1), ivec2(0), ivec2(_6838));
                                float _19401;
                                do
                                {
                                    if (_12611 == 0u)
                                    {
                                        _19401 = texelFetch(CsmMap0, ivec3(_19340, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 1u)
                                    {
                                        _19401 = texelFetch(CsmMap1, ivec3(_19340, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 2u)
                                    {
                                        _19401 = texelFetch(CsmMap2, ivec3(_19340, 0).xy, 0).x;
                                        break;
                                    }
                                    _19401 = texelFetch(CsmMap3, ivec3(_19340, 0).xy, 0).x;
                                    break;
                                } while(false);
                                ivec2 _19418 = clamp(ivec2(_6849) + ivec2(1), ivec2(0), ivec2(_6838));
                                float _19479;
                                do
                                {
                                    if (_12611 == 0u)
                                    {
                                        _19479 = texelFetch(CsmMap0, ivec3(_19418, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 1u)
                                    {
                                        _19479 = texelFetch(CsmMap1, ivec3(_19418, 0).xy, 0).x;
                                        break;
                                    }
                                    if (_12611 == 2u)
                                    {
                                        _19479 = texelFetch(CsmMap2, ivec3(_19418, 0).xy, 0).x;
                                        break;
                                    }
                                    _19479 = texelFetch(CsmMap3, ivec3(_19418, 0).xy, 0).x;
                                    break;
                                } while(false);
                                float _19483 = (((((((((_6752[0] * _6753[0]) * float(_6822 <= _12627)) + ((_6752[1] * _6753[0]) * float(_6822 <= _18916))) + ((_6752[2] * _6753[0]) * float(_6822 <= _18996))) + ((_6752[0] * _6753[1]) * float(_6822 <= _19080))) + ((_6752[1] * _6753[1]) * float(_6822 <= _19158))) + ((_6752[2] * _6753[1]) * float(_6822 <= _19236))) + ((_6752[0] * _6753[2]) * float(_6822 <= _19323))) + ((_6752[1] * _6753[2]) * float(_6822 <= _19401))) + ((_6752[2] * _6753[2]) * float(_6822 <= _19479));
                                _12622 = _19483;
                            }
                            else
                            {
                                float _12624;
                                if (_771.Csm.pcfTaps >= 4u)
                                {
                                    vec2 _6950 = floor(_6841);
                                    vec2 _6760 = _6841 - _6950;
                                    ivec2 _6972 = clamp(ivec2(_6950), ivec2(0), ivec2(_6838));
                                    float _12616;
                                    do
                                    {
                                        if (_12611 == 0u)
                                        {
                                            _12616 = texelFetch(CsmMap0, ivec3(_6972, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 1u)
                                        {
                                            _12616 = texelFetch(CsmMap1, ivec3(_6972, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 2u)
                                        {
                                            _12616 = texelFetch(CsmMap2, ivec3(_6972, 0).xy, 0).x;
                                            break;
                                        }
                                        _12616 = texelFetch(CsmMap3, ivec3(_6972, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19499 = clamp(ivec2(_6950) + ivec2(1, 0), ivec2(0), ivec2(_6838));
                                    float _19570;
                                    do
                                    {
                                        if (_12611 == 0u)
                                        {
                                            _19570 = texelFetch(CsmMap0, ivec3(_19499, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 1u)
                                        {
                                            _19570 = texelFetch(CsmMap1, ivec3(_19499, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 2u)
                                        {
                                            _19570 = texelFetch(CsmMap2, ivec3(_19499, 0).xy, 0).x;
                                            break;
                                        }
                                        _19570 = texelFetch(CsmMap3, ivec3(_19499, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19591 = clamp(ivec2(_6950) + ivec2(0, 1), ivec2(0), ivec2(_6838));
                                    float _19662;
                                    do
                                    {
                                        if (_12611 == 0u)
                                        {
                                            _19662 = texelFetch(CsmMap0, ivec3(_19591, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 1u)
                                        {
                                            _19662 = texelFetch(CsmMap1, ivec3(_19591, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 2u)
                                        {
                                            _19662 = texelFetch(CsmMap2, ivec3(_19591, 0).xy, 0).x;
                                            break;
                                        }
                                        _19662 = texelFetch(CsmMap3, ivec3(_19591, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _19677 = clamp(ivec2(_6950) + ivec2(1), ivec2(0), ivec2(_6838));
                                    float _19748;
                                    do
                                    {
                                        if (_12611 == 0u)
                                        {
                                            _19748 = texelFetch(CsmMap0, ivec3(_19677, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 1u)
                                        {
                                            _19748 = texelFetch(CsmMap1, ivec3(_19677, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 2u)
                                        {
                                            _19748 = texelFetch(CsmMap2, ivec3(_19677, 0).xy, 0).x;
                                            break;
                                        }
                                        _19748 = texelFetch(CsmMap3, ivec3(_19677, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12624 = (((((1.0 - _6760.x) * (1.0 - _6760.y)) * float(_6822 <= _12616)) + ((_6760.x * (1.0 - _6760.y)) * float(_6822 <= _19570))) + (((1.0 - _6760.x) * _6760.y) * float(_6822 <= _19662))) + ((_6760.x * _6760.y) * float(_6822 <= _19748));
                                }
                                else
                                {
                                    ivec2 _7014 = clamp(ivec2(floor(_6835)), ivec2(0), ivec2(_6838));
                                    float _12612;
                                    do
                                    {
                                        if (_12611 == 0u)
                                        {
                                            _12612 = texelFetch(CsmMap0, ivec3(_7014, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 1u)
                                        {
                                            _12612 = texelFetch(CsmMap1, ivec3(_7014, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_12611 == 2u)
                                        {
                                            _12612 = texelFetch(CsmMap2, ivec3(_7014, 0).xy, 0).x;
                                            break;
                                        }
                                        _12612 = texelFetch(CsmMap3, ivec3(_7014, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    _12624 = float(_6822 <= _12612);
                                }
                                _12622 = _12624;
                            }
                            _12631 = _12622;
                            break;
                        } while(false);
                        float _6701 = _771.Csm.blendFraction * (_771.Csm.cascades[_12611].splitFar - _771.Csm.cascades[_12611].splitNear);
                        float _12662;
                        if ((((_12611 + 1u) < _771.Csm.cascadeCount) && (_6701 > 0.0)) && (i_viewDepth > (_771.Csm.cascades[_12611].splitFar - _6701)))
                        {
                            uint _6729 = _12611 + 1u;
                            float _12661;
                            do
                            {
                                vec4 _7302 = vec4(i_worldPos + (_12607 * (_771.Csm.normalBias * _771.Csm.cascades[_6729].texelWorldSize)), 1.0) * _771.Csm.cascades[_6729].viewProj;
                                vec3 _7243 = _7302.xyz;
                                if (any(greaterThan(abs(_7302.xy), vec2(1.0))) || (_7243.z > 1.0))
                                {
                                    _12661 = 1.0;
                                    break;
                                }
                                float _7322 = _7243.z - (_771.Csm.depthBias / _771.Csm.cascades[_6729].depthRange);
                                vec2 _7335 = vec2((_7243.x * 0.5) + 0.5, 0.5 - (_7243.y * 0.5)) * _771.Csm.shadowMapSize;
                                int _7338 = int(_771.Csm.shadowMapSize) - 1;
                                vec2 _7341 = _7335 - vec2(0.5);
                                float _12652;
                                if (_771.Csm.pcfTaps >= 9u)
                                {
                                    vec2 _7349 = floor(_7335);
                                    vec2 _7251 = _7341 - _7349;
                                    float _7252[3] = float[]((0.5 * (0.5 - _7251.x)) * (0.5 - _7251.x), 0.75 - (_7251.x * _7251.x), (0.5 * (0.5 + _7251.x)) * (0.5 + _7251.x));
                                    float _7253[3] = float[]((0.5 * (0.5 - _7251.y)) * (0.5 - _7251.y), 0.75 - (_7251.y * _7251.y), (0.5 * (0.5 + _7251.y)) * (0.5 + _7251.y));
                                    ivec2 _7419 = clamp(ivec2(_7349) + ivec2(-1), ivec2(0), ivec2(_7338));
                                    float _12657;
                                    do
                                    {
                                        if (_6729 == 0u)
                                        {
                                            _12657 = texelFetch(CsmMap0, ivec3(_7419, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 1u)
                                        {
                                            _12657 = texelFetch(CsmMap1, ivec3(_7419, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 2u)
                                        {
                                            _12657 = texelFetch(CsmMap2, ivec3(_7419, 0).xy, 0).x;
                                            break;
                                        }
                                        _12657 = texelFetch(CsmMap3, ivec3(_7419, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _17940 = clamp(ivec2(_7349) + ivec2(0, -1), ivec2(0), ivec2(_7338));
                                    float _18001;
                                    do
                                    {
                                        if (_6729 == 0u)
                                        {
                                            _18001 = texelFetch(CsmMap0, ivec3(_17940, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 1u)
                                        {
                                            _18001 = texelFetch(CsmMap1, ivec3(_17940, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 2u)
                                        {
                                            _18001 = texelFetch(CsmMap2, ivec3(_17940, 0).xy, 0).x;
                                            break;
                                        }
                                        _18001 = texelFetch(CsmMap3, ivec3(_17940, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18020 = clamp(ivec2(_7349) + ivec2(1, -1), ivec2(0), ivec2(_7338));
                                    float _18081;
                                    do
                                    {
                                        if (_6729 == 0u)
                                        {
                                            _18081 = texelFetch(CsmMap0, ivec3(_18020, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 1u)
                                        {
                                            _18081 = texelFetch(CsmMap1, ivec3(_18020, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 2u)
                                        {
                                            _18081 = texelFetch(CsmMap2, ivec3(_18020, 0).xy, 0).x;
                                            break;
                                        }
                                        _18081 = texelFetch(CsmMap3, ivec3(_18020, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18104 = clamp(ivec2(_7349) + ivec2(-1, 0), ivec2(0), ivec2(_7338));
                                    float _18165;
                                    do
                                    {
                                        if (_6729 == 0u)
                                        {
                                            _18165 = texelFetch(CsmMap0, ivec3(_18104, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 1u)
                                        {
                                            _18165 = texelFetch(CsmMap1, ivec3(_18104, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 2u)
                                        {
                                            _18165 = texelFetch(CsmMap2, ivec3(_18104, 0).xy, 0).x;
                                            break;
                                        }
                                        _18165 = texelFetch(CsmMap3, ivec3(_18104, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18182 = clamp(ivec2(_7349), ivec2(0), ivec2(_7338));
                                    float _18243;
                                    do
                                    {
                                        if (_6729 == 0u)
                                        {
                                            _18243 = texelFetch(CsmMap0, ivec3(_18182, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 1u)
                                        {
                                            _18243 = texelFetch(CsmMap1, ivec3(_18182, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 2u)
                                        {
                                            _18243 = texelFetch(CsmMap2, ivec3(_18182, 0).xy, 0).x;
                                            break;
                                        }
                                        _18243 = texelFetch(CsmMap3, ivec3(_18182, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18260 = clamp(ivec2(_7349) + ivec2(1, 0), ivec2(0), ivec2(_7338));
                                    float _18321;
                                    do
                                    {
                                        if (_6729 == 0u)
                                        {
                                            _18321 = texelFetch(CsmMap0, ivec3(_18260, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 1u)
                                        {
                                            _18321 = texelFetch(CsmMap1, ivec3(_18260, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 2u)
                                        {
                                            _18321 = texelFetch(CsmMap2, ivec3(_18260, 0).xy, 0).x;
                                            break;
                                        }
                                        _18321 = texelFetch(CsmMap3, ivec3(_18260, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18347 = clamp(ivec2(_7349) + ivec2(-1, 1), ivec2(0), ivec2(_7338));
                                    float _18408;
                                    do
                                    {
                                        if (_6729 == 0u)
                                        {
                                            _18408 = texelFetch(CsmMap0, ivec3(_18347, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 1u)
                                        {
                                            _18408 = texelFetch(CsmMap1, ivec3(_18347, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 2u)
                                        {
                                            _18408 = texelFetch(CsmMap2, ivec3(_18347, 0).xy, 0).x;
                                            break;
                                        }
                                        _18408 = texelFetch(CsmMap3, ivec3(_18347, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18425 = clamp(ivec2(_7349) + ivec2(0, 1), ivec2(0), ivec2(_7338));
                                    float _18486;
                                    do
                                    {
                                        if (_6729 == 0u)
                                        {
                                            _18486 = texelFetch(CsmMap0, ivec3(_18425, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 1u)
                                        {
                                            _18486 = texelFetch(CsmMap1, ivec3(_18425, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 2u)
                                        {
                                            _18486 = texelFetch(CsmMap2, ivec3(_18425, 0).xy, 0).x;
                                            break;
                                        }
                                        _18486 = texelFetch(CsmMap3, ivec3(_18425, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    ivec2 _18503 = clamp(ivec2(_7349) + ivec2(1), ivec2(0), ivec2(_7338));
                                    float _18564;
                                    do
                                    {
                                        if (_6729 == 0u)
                                        {
                                            _18564 = texelFetch(CsmMap0, ivec3(_18503, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 1u)
                                        {
                                            _18564 = texelFetch(CsmMap1, ivec3(_18503, 0).xy, 0).x;
                                            break;
                                        }
                                        if (_6729 == 2u)
                                        {
                                            _18564 = texelFetch(CsmMap2, ivec3(_18503, 0).xy, 0).x;
                                            break;
                                        }
                                        _18564 = texelFetch(CsmMap3, ivec3(_18503, 0).xy, 0).x;
                                        break;
                                    } while(false);
                                    float _18568 = (((((((((_7252[0] * _7253[0]) * float(_7322 <= _12657)) + ((_7252[1] * _7253[0]) * float(_7322 <= _18001))) + ((_7252[2] * _7253[0]) * float(_7322 <= _18081))) + ((_7252[0] * _7253[1]) * float(_7322 <= _18165))) + ((_7252[1] * _7253[1]) * float(_7322 <= _18243))) + ((_7252[2] * _7253[1]) * float(_7322 <= _18321))) + ((_7252[0] * _7253[2]) * float(_7322 <= _18408))) + ((_7252[1] * _7253[2]) * float(_7322 <= _18486))) + ((_7252[2] * _7253[2]) * float(_7322 <= _18564));
                                    _12652 = _18568;
                                }
                                else
                                {
                                    float _12654;
                                    if (_771.Csm.pcfTaps >= 4u)
                                    {
                                        vec2 _7450 = floor(_7341);
                                        vec2 _7260 = _7341 - _7450;
                                        ivec2 _7472 = clamp(ivec2(_7450), ivec2(0), ivec2(_7338));
                                        float _12646;
                                        do
                                        {
                                            if (_6729 == 0u)
                                            {
                                                _12646 = texelFetch(CsmMap0, ivec3(_7472, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 1u)
                                            {
                                                _12646 = texelFetch(CsmMap1, ivec3(_7472, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 2u)
                                            {
                                                _12646 = texelFetch(CsmMap2, ivec3(_7472, 0).xy, 0).x;
                                                break;
                                            }
                                            _12646 = texelFetch(CsmMap3, ivec3(_7472, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18584 = clamp(ivec2(_7450) + ivec2(1, 0), ivec2(0), ivec2(_7338));
                                        float _18655;
                                        do
                                        {
                                            if (_6729 == 0u)
                                            {
                                                _18655 = texelFetch(CsmMap0, ivec3(_18584, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 1u)
                                            {
                                                _18655 = texelFetch(CsmMap1, ivec3(_18584, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 2u)
                                            {
                                                _18655 = texelFetch(CsmMap2, ivec3(_18584, 0).xy, 0).x;
                                                break;
                                            }
                                            _18655 = texelFetch(CsmMap3, ivec3(_18584, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18676 = clamp(ivec2(_7450) + ivec2(0, 1), ivec2(0), ivec2(_7338));
                                        float _18747;
                                        do
                                        {
                                            if (_6729 == 0u)
                                            {
                                                _18747 = texelFetch(CsmMap0, ivec3(_18676, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 1u)
                                            {
                                                _18747 = texelFetch(CsmMap1, ivec3(_18676, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 2u)
                                            {
                                                _18747 = texelFetch(CsmMap2, ivec3(_18676, 0).xy, 0).x;
                                                break;
                                            }
                                            _18747 = texelFetch(CsmMap3, ivec3(_18676, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        ivec2 _18762 = clamp(ivec2(_7450) + ivec2(1), ivec2(0), ivec2(_7338));
                                        float _18833;
                                        do
                                        {
                                            if (_6729 == 0u)
                                            {
                                                _18833 = texelFetch(CsmMap0, ivec3(_18762, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 1u)
                                            {
                                                _18833 = texelFetch(CsmMap1, ivec3(_18762, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 2u)
                                            {
                                                _18833 = texelFetch(CsmMap2, ivec3(_18762, 0).xy, 0).x;
                                                break;
                                            }
                                            _18833 = texelFetch(CsmMap3, ivec3(_18762, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12654 = (((((1.0 - _7260.x) * (1.0 - _7260.y)) * float(_7322 <= _12646)) + ((_7260.x * (1.0 - _7260.y)) * float(_7322 <= _18655))) + (((1.0 - _7260.x) * _7260.y) * float(_7322 <= _18747))) + ((_7260.x * _7260.y) * float(_7322 <= _18833));
                                    }
                                    else
                                    {
                                        ivec2 _7514 = clamp(ivec2(floor(_7335)), ivec2(0), ivec2(_7338));
                                        float _12642;
                                        do
                                        {
                                            if (_6729 == 0u)
                                            {
                                                _12642 = texelFetch(CsmMap0, ivec3(_7514, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 1u)
                                            {
                                                _12642 = texelFetch(CsmMap1, ivec3(_7514, 0).xy, 0).x;
                                                break;
                                            }
                                            if (_6729 == 2u)
                                            {
                                                _12642 = texelFetch(CsmMap2, ivec3(_7514, 0).xy, 0).x;
                                                break;
                                            }
                                            _12642 = texelFetch(CsmMap3, ivec3(_7514, 0).xy, 0).x;
                                            break;
                                        } while(false);
                                        _12654 = float(_7322 <= _12642);
                                    }
                                    _12652 = _12654;
                                }
                                _12661 = _12652;
                                break;
                            } while(false);
                            _12662 = mix(_12631, _12661, clamp((i_viewDepth - (_771.Csm.cascades[_12611].splitFar - _6701)) / _6701, 0.0, 1.0));
                        }
                        else
                        {
                            _12662 = _12631;
                        }
                        _12663 = _12662;
                        break;
                    } while(false);
                    _12664 = _12663;
                    break;
                } while(false);
                _12689 = _12610 * _12664;
            }
            else
            {
                _12689 = _12610;
            }
            _12718 = _12689;
        }
        else
        {
            _12718 = vec3(0.0);
        }
        uvec3 _7743 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1664.ClusterGridData.tileSizePx)), uvec2(_1664.ClusterGridData.gridX - 1u, _1664.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1664.ClusterGridData.zNear)) * _1664.ClusterGridData.sliceScale) + _1664.ClusterGridData.sliceBias), 0.0, float(_1664.ClusterGridData.gridZ - 1u))));
        uint _7809 = (_7743.x + (_7743.y * _1664.ClusterGridData.gridX)) + ((_7743.z * _1664.ClusterGridData.gridX) * _1664.ClusterGridData.gridY);
        vec3 _12717;
        _12717 = _12718;
        mat4 _12286[6];
        mat4 _12306[6];
        vec3 _13312;
        for (uint _12716 = 0u; _12716 < LightGrid_1._data[_7809].count; _12717 = _13312, _12716++)
        {
            uint _6294 = LightGrid_1._data[_7809].offset + _12716;
            if (LightIndexList_1._data[_6294] < _1664.ClusterGridData.numPointLights)
            {
                vec3 _7824 = PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].position - i_worldPos;
                float _7826 = length(_7824);
                vec3 _7831 = _7824 / vec3(max(_7826, 9.9999997473787516355514526367188e-05));
                float _7853 = _7826 / PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].radius;
                float _7856 = _7853 * _7853;
                float _7861 = clamp(1.0 - (_7856 * _7856), 0.0, 1.0);
                vec3 _13254;
                do
                {
                    float _7896 = clamp(dot(_12607, _7831), 0.0, 1.0);
                    if (_7896 <= 0.0)
                    {
                        _13254 = vec3(0.0);
                        break;
                    }
                    vec3 _7905 = normalize(_4894 + _7831);
                    float _7911 = max(dot(_12607, _4894), 9.9999997473787516355514526367188e-05);
                    float _7916 = clamp(dot(_12607, _7905), 0.0, 1.0);
                    vec3 _7927 = mix(vec3(0.039999999105930328369140625), _12609, vec3(i_material.x));
                    float _7971 = clamp(1.0 - clamp(dot(_4894, _7905), 0.0, 1.0), 0.0, 1.0);
                    float _7974 = _7971 * _7971;
                    vec3 _7985 = _7927 + ((vec3(1.0) - _7927) * ((_7974 * _7974) * _7971));
                    float _7993 = max(_4923, 0.04500000178813934326171875);
                    float _7996 = _7993 * _7993;
                    float _7999 = _7996 * _7996;
                    float _8007 = max(((_7916 * _7916) * (_7999 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8021 = max(_4923, 0.04500000178813934326171875);
                    float _8028 = ((_8021 * _8021) * _8021) * _8021;
                    _13254 = ((((((vec3(1.0) - _7985) * (1.0 - i_material.x)) * _12609) * vec3(0.3183098733425140380859375)) + (_7985 * ((_7999 / ((3.1415927410125732421875 * _8007) * _8007)) * (0.5 / max((_7896 * sqrt(((_7911 * _7911) * (1.0 - _8028)) + _8028)) + (_7911 * sqrt(((_7896 * _7896) * (1.0 - _8028)) + _8028)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].intensity) * ((_7861 * _7861) / max(_7826 * _7826, 9.9999997473787516355514526367188e-05)))) * _7896;
                    break;
                } while(false);
                vec3 _13276;
                if (any(greaterThan(_13254, vec3(0.0))))
                {
                    float _13267;
                    do
                    {
                        if ((PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].flags & 8u) == 0u)
                        {
                            _13267 = 1.0;
                            break;
                        }
                        float _13266;
                        do
                        {
                            if (_4786 < 0.5)
                            {
                                _13266 = 1.0;
                                break;
                            }
                            vec4 _12304 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].posType;
                            vec4 _12305 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].params;
                            _12306[0] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].vp[0u]);
                            _12306[1] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].vp[1u]);
                            _12306[2] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].vp[2u]);
                            _12306[3] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].vp[3u]);
                            _12306[4] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].vp[4u]);
                            _12306[5] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].vp[5u]);
                            float _8139 = length(i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].posType.xyz);
                            float _8149 = dot(_12607, i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].posType.xyz) / max(_8139, 9.9999997473787516355514526367188e-05);
                            vec3 _8167 = i_worldPos + (_12607 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8139) / _12305.z) * sqrt(clamp(1.0 - (_8149 * _8149), 0.0, 1.0)))));
                            vec3 _8172 = _8167 - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex].posType.xyz;
                            vec3 _8083 = _8172;
                            uint _13255;
                            if (_12304.w < 0.5)
                            {
                                vec3 _8085 = abs(_8172);
                                uint _13256;
                                if ((_8085.x >= _8085.y) && (_8085.x >= _8085.z))
                                {
                                    _13256 = (_8083.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13257;
                                    if (_8085.y >= _8085.z)
                                    {
                                        _13257 = (_8083.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13257 = (_8083.z > 0.0) ? 4u : 5u;
                                    }
                                    _13256 = _13257;
                                }
                                _13255 = _13256;
                            }
                            else
                            {
                                _13255 = 0u;
                            }
                            if (_13255 >= uint(_12305.y))
                            {
                                _13266 = 1.0;
                                break;
                            }
                            vec4 _8086 = vec4(_8167, 1.0) * _12306[_13255];
                            if (_8086.w <= _12305.x)
                            {
                                _13266 = 1.0;
                                break;
                            }
                            float _8241 = _8086.x / _8086.w;
                            float _8246 = _8086.y / _8086.w;
                            if ((_12304.w >= 0.5) && ((abs(_8241) > 1.0) || (abs(_8246) > 1.0)))
                            {
                                _13266 = 1.0;
                                break;
                            }
                            int _8266 = int(_12305.z);
                            int _8278 = clamp(int(roundEven((((clamp(_8241, -1.0, 1.0) * 0.5) + 0.5) * float(_8266)) - 0.5)), 0, _8266 - 1);
                            int _8290 = clamp(int(roundEven(((0.5 - (clamp(_8246, -1.0, 1.0) * 0.5)) * float(_8266)) - 0.5)), 0, _8266 - 1);
                            int _8294 = int(_13255) * _8266;
                            int _8298 = (_8294 + _8266) - 1;
                            float _8303 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8086.w);
                            int _8325 = clamp(_8278 + (-1), 0, _8266 - 1);
                            int _8337 = clamp(clamp(_8290 + (-1), 0, _8266 - 1) + _8294, _8294, _8298);
                            float _13262;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 0u)
                                {
                                    _13262 = texelFetch(PointShadowMap0, ivec3(_8325, _8337, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 1u)
                                {
                                    _13262 = texelFetch(PointShadowMap1, ivec3(_8325, _8337, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 2u)
                                {
                                    _13262 = texelFetch(PointShadowMap2, ivec3(_8325, _8337, 0).xy, 0).x;
                                    break;
                                }
                                _13262 = texelFetch(PointShadowMap3, ivec3(_8325, _8337, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17280 = clamp(_8278, 0, _8266 - 1);
                            int _17285 = clamp(clamp(_8290 + (-1), 0, _8266 - 1) + _8294, _8294, _8298);
                            float _17342;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 0u)
                                {
                                    _17342 = texelFetch(PointShadowMap0, ivec3(_17280, _17285, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 1u)
                                {
                                    _17342 = texelFetch(PointShadowMap1, ivec3(_17280, _17285, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 2u)
                                {
                                    _17342 = texelFetch(PointShadowMap2, ivec3(_17280, _17285, 0).xy, 0).x;
                                    break;
                                }
                                _17342 = texelFetch(PointShadowMap3, ivec3(_17280, _17285, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17361 = clamp(_8278 + 1, 0, _8266 - 1);
                            int _17366 = clamp(clamp(_8290 + (-1), 0, _8266 - 1) + _8294, _8294, _8298);
                            float _17423;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 0u)
                                {
                                    _17423 = texelFetch(PointShadowMap0, ivec3(_17361, _17366, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 1u)
                                {
                                    _17423 = texelFetch(PointShadowMap1, ivec3(_17361, _17366, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 2u)
                                {
                                    _17423 = texelFetch(PointShadowMap2, ivec3(_17361, _17366, 0).xy, 0).x;
                                    break;
                                }
                                _17423 = texelFetch(PointShadowMap3, ivec3(_17361, _17366, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17448 = clamp(_8278 + (-1), 0, _8266 - 1);
                            int _17453 = clamp(clamp(_8290, 0, _8266 - 1) + _8294, _8294, _8298);
                            float _17510;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 0u)
                                {
                                    _17510 = texelFetch(PointShadowMap0, ivec3(_17448, _17453, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 1u)
                                {
                                    _17510 = texelFetch(PointShadowMap1, ivec3(_17448, _17453, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 2u)
                                {
                                    _17510 = texelFetch(PointShadowMap2, ivec3(_17448, _17453, 0).xy, 0).x;
                                    break;
                                }
                                _17510 = texelFetch(PointShadowMap3, ivec3(_17448, _17453, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17527 = clamp(_8278, 0, _8266 - 1);
                            int _17532 = clamp(clamp(_8290, 0, _8266 - 1) + _8294, _8294, _8298);
                            float _17589;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 0u)
                                {
                                    _17589 = texelFetch(PointShadowMap0, ivec3(_17527, _17532, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 1u)
                                {
                                    _17589 = texelFetch(PointShadowMap1, ivec3(_17527, _17532, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 2u)
                                {
                                    _17589 = texelFetch(PointShadowMap2, ivec3(_17527, _17532, 0).xy, 0).x;
                                    break;
                                }
                                _17589 = texelFetch(PointShadowMap3, ivec3(_17527, _17532, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17606 = clamp(_8278 + 1, 0, _8266 - 1);
                            int _17611 = clamp(clamp(_8290, 0, _8266 - 1) + _8294, _8294, _8298);
                            float _17668;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 0u)
                                {
                                    _17668 = texelFetch(PointShadowMap0, ivec3(_17606, _17611, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 1u)
                                {
                                    _17668 = texelFetch(PointShadowMap1, ivec3(_17606, _17611, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 2u)
                                {
                                    _17668 = texelFetch(PointShadowMap2, ivec3(_17606, _17611, 0).xy, 0).x;
                                    break;
                                }
                                _17668 = texelFetch(PointShadowMap3, ivec3(_17606, _17611, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17696 = clamp(_8278 + (-1), 0, _8266 - 1);
                            int _17701 = clamp(clamp(_8290 + 1, 0, _8266 - 1) + _8294, _8294, _8298);
                            float _17758;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 0u)
                                {
                                    _17758 = texelFetch(PointShadowMap0, ivec3(_17696, _17701, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 1u)
                                {
                                    _17758 = texelFetch(PointShadowMap1, ivec3(_17696, _17701, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 2u)
                                {
                                    _17758 = texelFetch(PointShadowMap2, ivec3(_17696, _17701, 0).xy, 0).x;
                                    break;
                                }
                                _17758 = texelFetch(PointShadowMap3, ivec3(_17696, _17701, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17775 = clamp(_8278, 0, _8266 - 1);
                            int _17780 = clamp(clamp(_8290 + 1, 0, _8266 - 1) + _8294, _8294, _8298);
                            float _17837;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 0u)
                                {
                                    _17837 = texelFetch(PointShadowMap0, ivec3(_17775, _17780, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 1u)
                                {
                                    _17837 = texelFetch(PointShadowMap1, ivec3(_17775, _17780, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 2u)
                                {
                                    _17837 = texelFetch(PointShadowMap2, ivec3(_17775, _17780, 0).xy, 0).x;
                                    break;
                                }
                                _17837 = texelFetch(PointShadowMap3, ivec3(_17775, _17780, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17854 = clamp(_8278 + 1, 0, _8266 - 1);
                            int _17859 = clamp(clamp(_8290 + 1, 0, _8266 - 1) + _8294, _8294, _8298);
                            float _17916;
                            do
                            {
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 0u)
                                {
                                    _17916 = texelFetch(PointShadowMap0, ivec3(_17854, _17859, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 1u)
                                {
                                    _17916 = texelFetch(PointShadowMap1, ivec3(_17854, _17859, 0).xy, 0).x;
                                    break;
                                }
                                if (PointLightsBuffer_1._data[LightIndexList_1._data[_6294]].shadowIndex == 2u)
                                {
                                    _17916 = texelFetch(PointShadowMap2, ivec3(_17854, _17859, 0).xy, 0).x;
                                    break;
                                }
                                _17916 = texelFetch(PointShadowMap3, ivec3(_17854, _17859, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13266 = ((((((((float(_13262 >= (_8086.w - _8303)) + ((_17342 >= (_8086.w - _8303)) ? 2.0 : 0.0)) + float(_17423 >= (_8086.w - _8303))) + ((_17510 >= (_8086.w - _8303)) ? 2.0 : 0.0)) + ((_17589 >= (_8086.w - _8303)) ? 4.0 : 0.0)) + ((_17668 >= (_8086.w - _8303)) ? 2.0 : 0.0)) + float(_17758 >= (_8086.w - _8303))) + ((_17837 >= (_8086.w - _8303)) ? 2.0 : 0.0)) + float(_17916 >= (_8086.w - _8303))) * 0.0625;
                            break;
                        } while(false);
                        _13267 = _13266;
                        break;
                    } while(false);
                    _13276 = _13254 * _13267;
                }
                else
                {
                    _13276 = _13254;
                }
                _13312 = _12717 + _13276;
            }
            else
            {
                uint _6347 = LightIndexList_1._data[_6294] - _1664.ClusterGridData.numPointLights;
                vec3 _8456 = SpotLightsBuffer_1._data[_6347].position - i_worldPos;
                float _8458 = length(_8456);
                vec3 _8463 = _8456 / vec3(max(_8458, 9.9999997473787516355514526367188e-05));
                float _8497 = _8458 / SpotLightsBuffer_1._data[_6347].radius;
                float _8500 = _8497 * _8497;
                float _8505 = clamp(1.0 - (_8500 * _8500), 0.0, 1.0);
                float _8522 = clamp((dot(-_8463, SpotLightsBuffer_1._data[_6347].direction) * SpotLightsBuffer_1._data[_6347].spotScale) + SpotLightsBuffer_1._data[_6347].spotOffset, 0.0, 1.0);
                vec3 _13221;
                do
                {
                    float _8552 = clamp(dot(_12607, _8463), 0.0, 1.0);
                    if (_8552 <= 0.0)
                    {
                        _13221 = vec3(0.0);
                        break;
                    }
                    vec3 _8561 = normalize(_4894 + _8463);
                    float _8567 = max(dot(_12607, _4894), 9.9999997473787516355514526367188e-05);
                    float _8572 = clamp(dot(_12607, _8561), 0.0, 1.0);
                    vec3 _8583 = mix(vec3(0.039999999105930328369140625), _12609, vec3(i_material.x));
                    float _8627 = clamp(1.0 - clamp(dot(_4894, _8561), 0.0, 1.0), 0.0, 1.0);
                    float _8630 = _8627 * _8627;
                    vec3 _8641 = _8583 + ((vec3(1.0) - _8583) * ((_8630 * _8630) * _8627));
                    float _8649 = max(_4923, 0.04500000178813934326171875);
                    float _8652 = _8649 * _8649;
                    float _8655 = _8652 * _8652;
                    float _8663 = max(((_8572 * _8572) * (_8655 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                    float _8677 = max(_4923, 0.04500000178813934326171875);
                    float _8684 = ((_8677 * _8677) * _8677) * _8677;
                    _13221 = ((((((vec3(1.0) - _8641) * (1.0 - i_material.x)) * _12609) * vec3(0.3183098733425140380859375)) + (_8641 * ((_8655 / ((3.1415927410125732421875 * _8663) * _8663)) * (0.5 / max((_8552 * sqrt(((_8567 * _8567) * (1.0 - _8684)) + _8684)) + (_8567 * sqrt(((_8552 * _8552) * (1.0 - _8684)) + _8684)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_6347].color * SpotLightsBuffer_1._data[_6347].intensity) * (((_8505 * _8505) / max(_8458 * _8458, 9.9999997473787516355514526367188e-05)) * (_8522 * _8522)))) * _8552;
                    break;
                } while(false);
                vec3 _13243;
                if (any(greaterThan(_13221, vec3(0.0))))
                {
                    uint _6382 = LightIndexList_1._data[_6294] - _1664.ClusterGridData.numPointLights;
                    float _13234;
                    do
                    {
                        if ((SpotLightsBuffer_1._data[LightIndexList_1._data[_6294] - _1664.ClusterGridData.numPointLights].flags & 8u) == 0u)
                        {
                            _13234 = 1.0;
                            break;
                        }
                        float _13233;
                        do
                        {
                            if (_4786 < 0.5)
                            {
                                _13233 = 1.0;
                                break;
                            }
                            vec4 _12284 = _1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].posType;
                            vec4 _12285 = _1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].params;
                            _12286[0] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].vp[0u]);
                            _12286[1] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].vp[1u]);
                            _12286[2] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].vp[2u]);
                            _12286[3] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].vp[3u]);
                            _12286[4] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].vp[4u]);
                            _12286[5] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].vp[5u]);
                            float _8795 = length(i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].posType.xyz);
                            float _8805 = dot(_12607, i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].posType.xyz) / max(_8795, 9.9999997473787516355514526367188e-05);
                            vec3 _8823 = i_worldPos + (_12607 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _8795) / _12285.z) * sqrt(clamp(1.0 - (_8805 * _8805), 0.0, 1.0)))));
                            vec3 _8828 = _8823 - _1282.PointShadows[SpotLightsBuffer_1._data[_6382].shadowIndex].posType.xyz;
                            vec3 _8739 = _8828;
                            uint _13222;
                            if (_12284.w < 0.5)
                            {
                                vec3 _8741 = abs(_8828);
                                uint _13223;
                                if ((_8741.x >= _8741.y) && (_8741.x >= _8741.z))
                                {
                                    _13223 = (_8739.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _13224;
                                    if (_8741.y >= _8741.z)
                                    {
                                        _13224 = (_8739.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _13224 = (_8739.z > 0.0) ? 4u : 5u;
                                    }
                                    _13223 = _13224;
                                }
                                _13222 = _13223;
                            }
                            else
                            {
                                _13222 = 0u;
                            }
                            if (_13222 >= uint(_12285.y))
                            {
                                _13233 = 1.0;
                                break;
                            }
                            vec4 _8742 = vec4(_8823, 1.0) * _12286[_13222];
                            if (_8742.w <= _12285.x)
                            {
                                _13233 = 1.0;
                                break;
                            }
                            float _8897 = _8742.x / _8742.w;
                            float _8902 = _8742.y / _8742.w;
                            if ((_12284.w >= 0.5) && ((abs(_8897) > 1.0) || (abs(_8902) > 1.0)))
                            {
                                _13233 = 1.0;
                                break;
                            }
                            int _8922 = int(_12285.z);
                            int _8934 = clamp(int(roundEven((((clamp(_8897, -1.0, 1.0) * 0.5) + 0.5) * float(_8922)) - 0.5)), 0, _8922 - 1);
                            int _8946 = clamp(int(roundEven(((0.5 - (clamp(_8902, -1.0, 1.0) * 0.5)) * float(_8922)) - 0.5)), 0, _8922 - 1);
                            int _8950 = int(_13222) * _8922;
                            int _8954 = (_8950 + _8922) - 1;
                            float _8959 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _8742.w);
                            int _8981 = clamp(_8934 + (-1), 0, _8922 - 1);
                            int _8993 = clamp(clamp(_8946 + (-1), 0, _8922 - 1) + _8950, _8950, _8954);
                            float _13229;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 0u)
                                {
                                    _13229 = texelFetch(PointShadowMap0, ivec3(_8981, _8993, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 1u)
                                {
                                    _13229 = texelFetch(PointShadowMap1, ivec3(_8981, _8993, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 2u)
                                {
                                    _13229 = texelFetch(PointShadowMap2, ivec3(_8981, _8993, 0).xy, 0).x;
                                    break;
                                }
                                _13229 = texelFetch(PointShadowMap3, ivec3(_8981, _8993, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16622 = clamp(_8934, 0, _8922 - 1);
                            int _16627 = clamp(clamp(_8946 + (-1), 0, _8922 - 1) + _8950, _8950, _8954);
                            float _16684;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 0u)
                                {
                                    _16684 = texelFetch(PointShadowMap0, ivec3(_16622, _16627, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 1u)
                                {
                                    _16684 = texelFetch(PointShadowMap1, ivec3(_16622, _16627, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 2u)
                                {
                                    _16684 = texelFetch(PointShadowMap2, ivec3(_16622, _16627, 0).xy, 0).x;
                                    break;
                                }
                                _16684 = texelFetch(PointShadowMap3, ivec3(_16622, _16627, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16703 = clamp(_8934 + 1, 0, _8922 - 1);
                            int _16708 = clamp(clamp(_8946 + (-1), 0, _8922 - 1) + _8950, _8950, _8954);
                            float _16765;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 0u)
                                {
                                    _16765 = texelFetch(PointShadowMap0, ivec3(_16703, _16708, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 1u)
                                {
                                    _16765 = texelFetch(PointShadowMap1, ivec3(_16703, _16708, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 2u)
                                {
                                    _16765 = texelFetch(PointShadowMap2, ivec3(_16703, _16708, 0).xy, 0).x;
                                    break;
                                }
                                _16765 = texelFetch(PointShadowMap3, ivec3(_16703, _16708, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16790 = clamp(_8934 + (-1), 0, _8922 - 1);
                            int _16795 = clamp(clamp(_8946, 0, _8922 - 1) + _8950, _8950, _8954);
                            float _16852;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 0u)
                                {
                                    _16852 = texelFetch(PointShadowMap0, ivec3(_16790, _16795, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 1u)
                                {
                                    _16852 = texelFetch(PointShadowMap1, ivec3(_16790, _16795, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 2u)
                                {
                                    _16852 = texelFetch(PointShadowMap2, ivec3(_16790, _16795, 0).xy, 0).x;
                                    break;
                                }
                                _16852 = texelFetch(PointShadowMap3, ivec3(_16790, _16795, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16869 = clamp(_8934, 0, _8922 - 1);
                            int _16874 = clamp(clamp(_8946, 0, _8922 - 1) + _8950, _8950, _8954);
                            float _16931;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 0u)
                                {
                                    _16931 = texelFetch(PointShadowMap0, ivec3(_16869, _16874, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 1u)
                                {
                                    _16931 = texelFetch(PointShadowMap1, ivec3(_16869, _16874, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 2u)
                                {
                                    _16931 = texelFetch(PointShadowMap2, ivec3(_16869, _16874, 0).xy, 0).x;
                                    break;
                                }
                                _16931 = texelFetch(PointShadowMap3, ivec3(_16869, _16874, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _16948 = clamp(_8934 + 1, 0, _8922 - 1);
                            int _16953 = clamp(clamp(_8946, 0, _8922 - 1) + _8950, _8950, _8954);
                            float _17010;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 0u)
                                {
                                    _17010 = texelFetch(PointShadowMap0, ivec3(_16948, _16953, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 1u)
                                {
                                    _17010 = texelFetch(PointShadowMap1, ivec3(_16948, _16953, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 2u)
                                {
                                    _17010 = texelFetch(PointShadowMap2, ivec3(_16948, _16953, 0).xy, 0).x;
                                    break;
                                }
                                _17010 = texelFetch(PointShadowMap3, ivec3(_16948, _16953, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17038 = clamp(_8934 + (-1), 0, _8922 - 1);
                            int _17043 = clamp(clamp(_8946 + 1, 0, _8922 - 1) + _8950, _8950, _8954);
                            float _17100;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 0u)
                                {
                                    _17100 = texelFetch(PointShadowMap0, ivec3(_17038, _17043, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 1u)
                                {
                                    _17100 = texelFetch(PointShadowMap1, ivec3(_17038, _17043, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 2u)
                                {
                                    _17100 = texelFetch(PointShadowMap2, ivec3(_17038, _17043, 0).xy, 0).x;
                                    break;
                                }
                                _17100 = texelFetch(PointShadowMap3, ivec3(_17038, _17043, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17117 = clamp(_8934, 0, _8922 - 1);
                            int _17122 = clamp(clamp(_8946 + 1, 0, _8922 - 1) + _8950, _8950, _8954);
                            float _17179;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 0u)
                                {
                                    _17179 = texelFetch(PointShadowMap0, ivec3(_17117, _17122, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 1u)
                                {
                                    _17179 = texelFetch(PointShadowMap1, ivec3(_17117, _17122, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 2u)
                                {
                                    _17179 = texelFetch(PointShadowMap2, ivec3(_17117, _17122, 0).xy, 0).x;
                                    break;
                                }
                                _17179 = texelFetch(PointShadowMap3, ivec3(_17117, _17122, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _17196 = clamp(_8934 + 1, 0, _8922 - 1);
                            int _17201 = clamp(clamp(_8946 + 1, 0, _8922 - 1) + _8950, _8950, _8954);
                            float _17258;
                            do
                            {
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 0u)
                                {
                                    _17258 = texelFetch(PointShadowMap0, ivec3(_17196, _17201, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 1u)
                                {
                                    _17258 = texelFetch(PointShadowMap1, ivec3(_17196, _17201, 0).xy, 0).x;
                                    break;
                                }
                                if (SpotLightsBuffer_1._data[_6382].shadowIndex == 2u)
                                {
                                    _17258 = texelFetch(PointShadowMap2, ivec3(_17196, _17201, 0).xy, 0).x;
                                    break;
                                }
                                _17258 = texelFetch(PointShadowMap3, ivec3(_17196, _17201, 0).xy, 0).x;
                                break;
                            } while(false);
                            _13233 = ((((((((float(_13229 >= (_8742.w - _8959)) + ((_16684 >= (_8742.w - _8959)) ? 2.0 : 0.0)) + float(_16765 >= (_8742.w - _8959))) + ((_16852 >= (_8742.w - _8959)) ? 2.0 : 0.0)) + ((_16931 >= (_8742.w - _8959)) ? 4.0 : 0.0)) + ((_17010 >= (_8742.w - _8959)) ? 2.0 : 0.0)) + float(_17100 >= (_8742.w - _8959))) + ((_17179 >= (_8742.w - _8959)) ? 2.0 : 0.0)) + float(_17258 >= (_8742.w - _8959))) * 0.0625;
                            break;
                        } while(false);
                        _13234 = _13233;
                        break;
                    } while(false);
                    _13243 = _13221 * _13234;
                }
                else
                {
                    _13243 = _13221;
                }
                _13312 = _12717 + _13243;
            }
        }
        vec3 _5090 = (((((max(vec3(1.0) - _4994, vec3(0.0)) * (1.0 - i_material.x)) * _12609) * mix(max(_6066, vec3(0.0)) * _1881.Ibl.intensity, _5036.xyz, vec3(_4488.w))) * _4943) + ((_4994 * mix(max(_6153, vec3(0.0)) * _1881.Ibl.intensity, _5036.xyz, vec3(_4488.w))) * clamp((pow(_4948 + _4943, exp2(((-16.0) * _4923) - 1.0)) - 1.0) + _4943, 0.0, 1.0))) + _12717;
        vec3 _13068;
        if (_4721 == 0)
        {
            vec3 _13069;
            if (_4789 > 0u)
            {
                vec4 _12428 = SssProfiles_1._data[_4789].p0;
                vec4 _12429 = SssProfiles_1._data[_4789].p1;
                vec4 _12430 = SssProfiles_1._data[_4789].p2;
                vec4 _12431 = SssProfiles_1._data[_4789].p3;
                vec3 _13070;
                if ((_12428.x > 1.5) && (_12431.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5123 = -_1611.SunLight.direction;
                    bvec3 _5124 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _5133 = _1611.SunLight.color * _1611.SunLight.intensity;
                    bvec3 _5134 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _13067;
                    do
                    {
                        float _9113 = clamp(_12431.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_9113 <= 0.001000000047497451305389404296875)
                        {
                            _13067 = _5090;
                            break;
                        }
                        float _9127 = clamp(_12430.w, 0.0, 1.0);
                        float _9146 = clamp(min(clamp((dot(_12607, vec3(_5124.x ? _5123.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5124.y ? _5123.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5124.z ? _5123.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _9127) / (1.0 + _9127), 0.0, 1.0), clamp(dot(_5090, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12609 * vec3(_5134.x ? _5133.x : vec3(1.0).x, _5134.y ? _5133.y : vec3(1.0).y, _5134.z ? _5133.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_9127 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _9154 = mix(SssProfiles_1._data[_4789].p2.xyz, SssProfiles_1._data[_4789].p3.xyz, vec3(_9146 * 2.0));
                        vec3 _9161 = mix(SssProfiles_1._data[_4789].p3.xyz, SssProfiles_1._data[_4789].p4.xyz, vec3((_9146 - 0.5) * 2.0));
                        bvec3 _9162 = bvec3(_9146 < 0.5);
                        vec3 _9163 = vec3(_9162.x ? _9154.x : _9161.x, _9162.y ? _9154.y : _9161.y, _9162.z ? _9154.z : _9161.z);
                        _13067 = mix(_5090, _5090 * (_9163 / vec3(max(dot(_9163, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_9113));
                        break;
                    } while(false);
                    _13070 = _13067;
                }
                else
                {
                    vec3 _13071;
                    if (_12428.x > 0.5)
                    {
                        vec3 _5164 = max(SssProfiles_1._data[_4789].p1.xyz, vec3(0.0));
                        float _5167 = max(_12428.z, 0.0);
                        float _5170 = max(_12428.w, 0.00999999977648258209228515625);
                        float _5173 = clamp(_12429.w, 0.0, 1.0);
                        float _5176 = max(_12430.w, 0.5);
                        float _5181 = clamp(_12428.y * 10.0, 0.0, 1.0) * 0.3499999940395355224609375;
                        float _5184 = 1.0 - clamp(i_material.x, 0.0, 1.0);
                        vec3 _13072;
                        if (_5184 > 0.001000000047497451305389404296875)
                        {
                            vec3 _12934;
                            if (_1601.Globals.hasSun != 0u)
                            {
                                float _12857;
                                do
                                {
                                    if (i_sunFromRt > 0.5)
                                    {
                                        _12857 = texelFetch(SunVisMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0).x;
                                        break;
                                    }
                                    float _12856;
                                    do
                                    {
                                        uint _12804;
                                        _12804 = 0u;
                                        uint _9243;
                                        for (; (_12804 < _771.Csm.cascadeCount) && (i_viewDepth > _771.Csm.cascades[_12804].splitFar); _12804 = _9243)
                                        {
                                            _9243 = _12804 + uint(1);
                                        }
                                        if (_12804 >= _771.Csm.cascadeCount)
                                        {
                                            _12856 = 1.0;
                                            break;
                                        }
                                        float _12824;
                                        do
                                        {
                                            vec4 _9377 = vec4(i_worldPos + (_12607 * (_771.Csm.normalBias * _771.Csm.cascades[_12804].texelWorldSize)), 1.0) * _771.Csm.cascades[_12804].viewProj;
                                            vec3 _9318 = _9377.xyz;
                                            if (any(greaterThan(abs(_9377.xy), vec2(1.0))) || (_9318.z > 1.0))
                                            {
                                                _12824 = 1.0;
                                                break;
                                            }
                                            float _9397 = _9318.z - (_771.Csm.depthBias / _771.Csm.cascades[_12804].depthRange);
                                            vec2 _9410 = vec2((_9318.x * 0.5) + 0.5, 0.5 - (_9318.y * 0.5)) * _771.Csm.shadowMapSize;
                                            int _9413 = int(_771.Csm.shadowMapSize) - 1;
                                            vec2 _9416 = _9410 - vec2(0.5);
                                            float _12815;
                                            if (_771.Csm.pcfTaps >= 9u)
                                            {
                                                vec2 _9424 = floor(_9410);
                                                vec2 _9326 = _9416 - _9424;
                                                float _9327[3] = float[]((0.5 * (0.5 - _9326.x)) * (0.5 - _9326.x), 0.75 - (_9326.x * _9326.x), (0.5 * (0.5 + _9326.x)) * (0.5 + _9326.x));
                                                float _9328[3] = float[]((0.5 * (0.5 - _9326.y)) * (0.5 - _9326.y), 0.75 - (_9326.y * _9326.y), (0.5 * (0.5 + _9326.y)) * (0.5 + _9326.y));
                                                ivec2 _9494 = clamp(ivec2(_9424) + ivec2(-1), ivec2(0), ivec2(_9413));
                                                float _12820;
                                                do
                                                {
                                                    if (_12804 == 0u)
                                                    {
                                                        _12820 = texelFetch(CsmMap0, ivec3(_9494, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 1u)
                                                    {
                                                        _12820 = texelFetch(CsmMap1, ivec3(_9494, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 2u)
                                                    {
                                                        _12820 = texelFetch(CsmMap2, ivec3(_9494, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12820 = texelFetch(CsmMap3, ivec3(_9494, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15709 = clamp(ivec2(_9424) + ivec2(0, -1), ivec2(0), ivec2(_9413));
                                                float _15770;
                                                do
                                                {
                                                    if (_12804 == 0u)
                                                    {
                                                        _15770 = texelFetch(CsmMap0, ivec3(_15709, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 1u)
                                                    {
                                                        _15770 = texelFetch(CsmMap1, ivec3(_15709, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 2u)
                                                    {
                                                        _15770 = texelFetch(CsmMap2, ivec3(_15709, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15770 = texelFetch(CsmMap3, ivec3(_15709, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15789 = clamp(ivec2(_9424) + ivec2(1, -1), ivec2(0), ivec2(_9413));
                                                float _15850;
                                                do
                                                {
                                                    if (_12804 == 0u)
                                                    {
                                                        _15850 = texelFetch(CsmMap0, ivec3(_15789, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 1u)
                                                    {
                                                        _15850 = texelFetch(CsmMap1, ivec3(_15789, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 2u)
                                                    {
                                                        _15850 = texelFetch(CsmMap2, ivec3(_15789, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15850 = texelFetch(CsmMap3, ivec3(_15789, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15873 = clamp(ivec2(_9424) + ivec2(-1, 0), ivec2(0), ivec2(_9413));
                                                float _15934;
                                                do
                                                {
                                                    if (_12804 == 0u)
                                                    {
                                                        _15934 = texelFetch(CsmMap0, ivec3(_15873, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 1u)
                                                    {
                                                        _15934 = texelFetch(CsmMap1, ivec3(_15873, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 2u)
                                                    {
                                                        _15934 = texelFetch(CsmMap2, ivec3(_15873, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _15934 = texelFetch(CsmMap3, ivec3(_15873, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _15951 = clamp(ivec2(_9424), ivec2(0), ivec2(_9413));
                                                float _16012;
                                                do
                                                {
                                                    if (_12804 == 0u)
                                                    {
                                                        _16012 = texelFetch(CsmMap0, ivec3(_15951, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 1u)
                                                    {
                                                        _16012 = texelFetch(CsmMap1, ivec3(_15951, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 2u)
                                                    {
                                                        _16012 = texelFetch(CsmMap2, ivec3(_15951, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16012 = texelFetch(CsmMap3, ivec3(_15951, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16029 = clamp(ivec2(_9424) + ivec2(1, 0), ivec2(0), ivec2(_9413));
                                                float _16090;
                                                do
                                                {
                                                    if (_12804 == 0u)
                                                    {
                                                        _16090 = texelFetch(CsmMap0, ivec3(_16029, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 1u)
                                                    {
                                                        _16090 = texelFetch(CsmMap1, ivec3(_16029, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 2u)
                                                    {
                                                        _16090 = texelFetch(CsmMap2, ivec3(_16029, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16090 = texelFetch(CsmMap3, ivec3(_16029, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16116 = clamp(ivec2(_9424) + ivec2(-1, 1), ivec2(0), ivec2(_9413));
                                                float _16177;
                                                do
                                                {
                                                    if (_12804 == 0u)
                                                    {
                                                        _16177 = texelFetch(CsmMap0, ivec3(_16116, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 1u)
                                                    {
                                                        _16177 = texelFetch(CsmMap1, ivec3(_16116, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 2u)
                                                    {
                                                        _16177 = texelFetch(CsmMap2, ivec3(_16116, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16177 = texelFetch(CsmMap3, ivec3(_16116, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16194 = clamp(ivec2(_9424) + ivec2(0, 1), ivec2(0), ivec2(_9413));
                                                float _16255;
                                                do
                                                {
                                                    if (_12804 == 0u)
                                                    {
                                                        _16255 = texelFetch(CsmMap0, ivec3(_16194, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 1u)
                                                    {
                                                        _16255 = texelFetch(CsmMap1, ivec3(_16194, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 2u)
                                                    {
                                                        _16255 = texelFetch(CsmMap2, ivec3(_16194, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16255 = texelFetch(CsmMap3, ivec3(_16194, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                ivec2 _16272 = clamp(ivec2(_9424) + ivec2(1), ivec2(0), ivec2(_9413));
                                                float _16333;
                                                do
                                                {
                                                    if (_12804 == 0u)
                                                    {
                                                        _16333 = texelFetch(CsmMap0, ivec3(_16272, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 1u)
                                                    {
                                                        _16333 = texelFetch(CsmMap1, ivec3(_16272, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (_12804 == 2u)
                                                    {
                                                        _16333 = texelFetch(CsmMap2, ivec3(_16272, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _16333 = texelFetch(CsmMap3, ivec3(_16272, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                float _16337 = (((((((((_9327[0] * _9328[0]) * float(_9397 <= _12820)) + ((_9327[1] * _9328[0]) * float(_9397 <= _15770))) + ((_9327[2] * _9328[0]) * float(_9397 <= _15850))) + ((_9327[0] * _9328[1]) * float(_9397 <= _15934))) + ((_9327[1] * _9328[1]) * float(_9397 <= _16012))) + ((_9327[2] * _9328[1]) * float(_9397 <= _16090))) + ((_9327[0] * _9328[2]) * float(_9397 <= _16177))) + ((_9327[1] * _9328[2]) * float(_9397 <= _16255))) + ((_9327[2] * _9328[2]) * float(_9397 <= _16333));
                                                _12815 = _16337;
                                            }
                                            else
                                            {
                                                float _12817;
                                                if (_771.Csm.pcfTaps >= 4u)
                                                {
                                                    vec2 _9525 = floor(_9416);
                                                    vec2 _9335 = _9416 - _9525;
                                                    ivec2 _9547 = clamp(ivec2(_9525), ivec2(0), ivec2(_9413));
                                                    float _12809;
                                                    do
                                                    {
                                                        if (_12804 == 0u)
                                                        {
                                                            _12809 = texelFetch(CsmMap0, ivec3(_9547, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 1u)
                                                        {
                                                            _12809 = texelFetch(CsmMap1, ivec3(_9547, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 2u)
                                                        {
                                                            _12809 = texelFetch(CsmMap2, ivec3(_9547, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12809 = texelFetch(CsmMap3, ivec3(_9547, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16353 = clamp(ivec2(_9525) + ivec2(1, 0), ivec2(0), ivec2(_9413));
                                                    float _16424;
                                                    do
                                                    {
                                                        if (_12804 == 0u)
                                                        {
                                                            _16424 = texelFetch(CsmMap0, ivec3(_16353, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 1u)
                                                        {
                                                            _16424 = texelFetch(CsmMap1, ivec3(_16353, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 2u)
                                                        {
                                                            _16424 = texelFetch(CsmMap2, ivec3(_16353, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16424 = texelFetch(CsmMap3, ivec3(_16353, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16445 = clamp(ivec2(_9525) + ivec2(0, 1), ivec2(0), ivec2(_9413));
                                                    float _16516;
                                                    do
                                                    {
                                                        if (_12804 == 0u)
                                                        {
                                                            _16516 = texelFetch(CsmMap0, ivec3(_16445, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 1u)
                                                        {
                                                            _16516 = texelFetch(CsmMap1, ivec3(_16445, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 2u)
                                                        {
                                                            _16516 = texelFetch(CsmMap2, ivec3(_16445, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16516 = texelFetch(CsmMap3, ivec3(_16445, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _16531 = clamp(ivec2(_9525) + ivec2(1), ivec2(0), ivec2(_9413));
                                                    float _16602;
                                                    do
                                                    {
                                                        if (_12804 == 0u)
                                                        {
                                                            _16602 = texelFetch(CsmMap0, ivec3(_16531, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 1u)
                                                        {
                                                            _16602 = texelFetch(CsmMap1, ivec3(_16531, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 2u)
                                                        {
                                                            _16602 = texelFetch(CsmMap2, ivec3(_16531, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _16602 = texelFetch(CsmMap3, ivec3(_16531, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12817 = (((((1.0 - _9335.x) * (1.0 - _9335.y)) * float(_9397 <= _12809)) + ((_9335.x * (1.0 - _9335.y)) * float(_9397 <= _16424))) + (((1.0 - _9335.x) * _9335.y) * float(_9397 <= _16516))) + ((_9335.x * _9335.y) * float(_9397 <= _16602));
                                                }
                                                else
                                                {
                                                    ivec2 _9589 = clamp(ivec2(floor(_9410)), ivec2(0), ivec2(_9413));
                                                    float _12805;
                                                    do
                                                    {
                                                        if (_12804 == 0u)
                                                        {
                                                            _12805 = texelFetch(CsmMap0, ivec3(_9589, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 1u)
                                                        {
                                                            _12805 = texelFetch(CsmMap1, ivec3(_9589, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_12804 == 2u)
                                                        {
                                                            _12805 = texelFetch(CsmMap2, ivec3(_9589, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12805 = texelFetch(CsmMap3, ivec3(_9589, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    _12817 = float(_9397 <= _12805);
                                                }
                                                _12815 = _12817;
                                            }
                                            _12824 = _12815;
                                            break;
                                        } while(false);
                                        float _9276 = _771.Csm.blendFraction * (_771.Csm.cascades[_12804].splitFar - _771.Csm.cascades[_12804].splitNear);
                                        float _12855;
                                        if ((((_12804 + 1u) < _771.Csm.cascadeCount) && (_9276 > 0.0)) && (i_viewDepth > (_771.Csm.cascades[_12804].splitFar - _9276)))
                                        {
                                            uint _9304 = _12804 + 1u;
                                            float _12854;
                                            do
                                            {
                                                vec4 _9877 = vec4(i_worldPos + (_12607 * (_771.Csm.normalBias * _771.Csm.cascades[_9304].texelWorldSize)), 1.0) * _771.Csm.cascades[_9304].viewProj;
                                                vec3 _9818 = _9877.xyz;
                                                if (any(greaterThan(abs(_9877.xy), vec2(1.0))) || (_9818.z > 1.0))
                                                {
                                                    _12854 = 1.0;
                                                    break;
                                                }
                                                float _9897 = _9818.z - (_771.Csm.depthBias / _771.Csm.cascades[_9304].depthRange);
                                                vec2 _9910 = vec2((_9818.x * 0.5) + 0.5, 0.5 - (_9818.y * 0.5)) * _771.Csm.shadowMapSize;
                                                int _9913 = int(_771.Csm.shadowMapSize) - 1;
                                                vec2 _9916 = _9910 - vec2(0.5);
                                                float _12845;
                                                if (_771.Csm.pcfTaps >= 9u)
                                                {
                                                    vec2 _9924 = floor(_9910);
                                                    vec2 _9826 = _9916 - _9924;
                                                    float _9827[3] = float[]((0.5 * (0.5 - _9826.x)) * (0.5 - _9826.x), 0.75 - (_9826.x * _9826.x), (0.5 * (0.5 + _9826.x)) * (0.5 + _9826.x));
                                                    float _9828[3] = float[]((0.5 * (0.5 - _9826.y)) * (0.5 - _9826.y), 0.75 - (_9826.y * _9826.y), (0.5 * (0.5 + _9826.y)) * (0.5 + _9826.y));
                                                    ivec2 _9994 = clamp(ivec2(_9924) + ivec2(-1), ivec2(0), ivec2(_9913));
                                                    float _12850;
                                                    do
                                                    {
                                                        if (_9304 == 0u)
                                                        {
                                                            _12850 = texelFetch(CsmMap0, ivec3(_9994, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 1u)
                                                        {
                                                            _12850 = texelFetch(CsmMap1, ivec3(_9994, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 2u)
                                                        {
                                                            _12850 = texelFetch(CsmMap2, ivec3(_9994, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _12850 = texelFetch(CsmMap3, ivec3(_9994, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14794 = clamp(ivec2(_9924) + ivec2(0, -1), ivec2(0), ivec2(_9913));
                                                    float _14855;
                                                    do
                                                    {
                                                        if (_9304 == 0u)
                                                        {
                                                            _14855 = texelFetch(CsmMap0, ivec3(_14794, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 1u)
                                                        {
                                                            _14855 = texelFetch(CsmMap1, ivec3(_14794, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 2u)
                                                        {
                                                            _14855 = texelFetch(CsmMap2, ivec3(_14794, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14855 = texelFetch(CsmMap3, ivec3(_14794, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14874 = clamp(ivec2(_9924) + ivec2(1, -1), ivec2(0), ivec2(_9913));
                                                    float _14935;
                                                    do
                                                    {
                                                        if (_9304 == 0u)
                                                        {
                                                            _14935 = texelFetch(CsmMap0, ivec3(_14874, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 1u)
                                                        {
                                                            _14935 = texelFetch(CsmMap1, ivec3(_14874, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 2u)
                                                        {
                                                            _14935 = texelFetch(CsmMap2, ivec3(_14874, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _14935 = texelFetch(CsmMap3, ivec3(_14874, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _14958 = clamp(ivec2(_9924) + ivec2(-1, 0), ivec2(0), ivec2(_9913));
                                                    float _15019;
                                                    do
                                                    {
                                                        if (_9304 == 0u)
                                                        {
                                                            _15019 = texelFetch(CsmMap0, ivec3(_14958, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 1u)
                                                        {
                                                            _15019 = texelFetch(CsmMap1, ivec3(_14958, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 2u)
                                                        {
                                                            _15019 = texelFetch(CsmMap2, ivec3(_14958, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15019 = texelFetch(CsmMap3, ivec3(_14958, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15036 = clamp(ivec2(_9924), ivec2(0), ivec2(_9913));
                                                    float _15097;
                                                    do
                                                    {
                                                        if (_9304 == 0u)
                                                        {
                                                            _15097 = texelFetch(CsmMap0, ivec3(_15036, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 1u)
                                                        {
                                                            _15097 = texelFetch(CsmMap1, ivec3(_15036, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 2u)
                                                        {
                                                            _15097 = texelFetch(CsmMap2, ivec3(_15036, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15097 = texelFetch(CsmMap3, ivec3(_15036, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15114 = clamp(ivec2(_9924) + ivec2(1, 0), ivec2(0), ivec2(_9913));
                                                    float _15175;
                                                    do
                                                    {
                                                        if (_9304 == 0u)
                                                        {
                                                            _15175 = texelFetch(CsmMap0, ivec3(_15114, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 1u)
                                                        {
                                                            _15175 = texelFetch(CsmMap1, ivec3(_15114, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 2u)
                                                        {
                                                            _15175 = texelFetch(CsmMap2, ivec3(_15114, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15175 = texelFetch(CsmMap3, ivec3(_15114, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15201 = clamp(ivec2(_9924) + ivec2(-1, 1), ivec2(0), ivec2(_9913));
                                                    float _15262;
                                                    do
                                                    {
                                                        if (_9304 == 0u)
                                                        {
                                                            _15262 = texelFetch(CsmMap0, ivec3(_15201, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 1u)
                                                        {
                                                            _15262 = texelFetch(CsmMap1, ivec3(_15201, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 2u)
                                                        {
                                                            _15262 = texelFetch(CsmMap2, ivec3(_15201, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15262 = texelFetch(CsmMap3, ivec3(_15201, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15279 = clamp(ivec2(_9924) + ivec2(0, 1), ivec2(0), ivec2(_9913));
                                                    float _15340;
                                                    do
                                                    {
                                                        if (_9304 == 0u)
                                                        {
                                                            _15340 = texelFetch(CsmMap0, ivec3(_15279, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 1u)
                                                        {
                                                            _15340 = texelFetch(CsmMap1, ivec3(_15279, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 2u)
                                                        {
                                                            _15340 = texelFetch(CsmMap2, ivec3(_15279, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15340 = texelFetch(CsmMap3, ivec3(_15279, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    ivec2 _15357 = clamp(ivec2(_9924) + ivec2(1), ivec2(0), ivec2(_9913));
                                                    float _15418;
                                                    do
                                                    {
                                                        if (_9304 == 0u)
                                                        {
                                                            _15418 = texelFetch(CsmMap0, ivec3(_15357, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 1u)
                                                        {
                                                            _15418 = texelFetch(CsmMap1, ivec3(_15357, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        if (_9304 == 2u)
                                                        {
                                                            _15418 = texelFetch(CsmMap2, ivec3(_15357, 0).xy, 0).x;
                                                            break;
                                                        }
                                                        _15418 = texelFetch(CsmMap3, ivec3(_15357, 0).xy, 0).x;
                                                        break;
                                                    } while(false);
                                                    float _15422 = (((((((((_9827[0] * _9828[0]) * float(_9897 <= _12850)) + ((_9827[1] * _9828[0]) * float(_9897 <= _14855))) + ((_9827[2] * _9828[0]) * float(_9897 <= _14935))) + ((_9827[0] * _9828[1]) * float(_9897 <= _15019))) + ((_9827[1] * _9828[1]) * float(_9897 <= _15097))) + ((_9827[2] * _9828[1]) * float(_9897 <= _15175))) + ((_9827[0] * _9828[2]) * float(_9897 <= _15262))) + ((_9827[1] * _9828[2]) * float(_9897 <= _15340))) + ((_9827[2] * _9828[2]) * float(_9897 <= _15418));
                                                    _12845 = _15422;
                                                }
                                                else
                                                {
                                                    float _12847;
                                                    if (_771.Csm.pcfTaps >= 4u)
                                                    {
                                                        vec2 _10025 = floor(_9916);
                                                        vec2 _9835 = _9916 - _10025;
                                                        ivec2 _10047 = clamp(ivec2(_10025), ivec2(0), ivec2(_9913));
                                                        float _12839;
                                                        do
                                                        {
                                                            if (_9304 == 0u)
                                                            {
                                                                _12839 = texelFetch(CsmMap0, ivec3(_10047, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 1u)
                                                            {
                                                                _12839 = texelFetch(CsmMap1, ivec3(_10047, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 2u)
                                                            {
                                                                _12839 = texelFetch(CsmMap2, ivec3(_10047, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12839 = texelFetch(CsmMap3, ivec3(_10047, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15438 = clamp(ivec2(_10025) + ivec2(1, 0), ivec2(0), ivec2(_9913));
                                                        float _15509;
                                                        do
                                                        {
                                                            if (_9304 == 0u)
                                                            {
                                                                _15509 = texelFetch(CsmMap0, ivec3(_15438, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 1u)
                                                            {
                                                                _15509 = texelFetch(CsmMap1, ivec3(_15438, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 2u)
                                                            {
                                                                _15509 = texelFetch(CsmMap2, ivec3(_15438, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15509 = texelFetch(CsmMap3, ivec3(_15438, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15530 = clamp(ivec2(_10025) + ivec2(0, 1), ivec2(0), ivec2(_9913));
                                                        float _15601;
                                                        do
                                                        {
                                                            if (_9304 == 0u)
                                                            {
                                                                _15601 = texelFetch(CsmMap0, ivec3(_15530, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 1u)
                                                            {
                                                                _15601 = texelFetch(CsmMap1, ivec3(_15530, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 2u)
                                                            {
                                                                _15601 = texelFetch(CsmMap2, ivec3(_15530, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15601 = texelFetch(CsmMap3, ivec3(_15530, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        ivec2 _15616 = clamp(ivec2(_10025) + ivec2(1), ivec2(0), ivec2(_9913));
                                                        float _15687;
                                                        do
                                                        {
                                                            if (_9304 == 0u)
                                                            {
                                                                _15687 = texelFetch(CsmMap0, ivec3(_15616, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 1u)
                                                            {
                                                                _15687 = texelFetch(CsmMap1, ivec3(_15616, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 2u)
                                                            {
                                                                _15687 = texelFetch(CsmMap2, ivec3(_15616, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _15687 = texelFetch(CsmMap3, ivec3(_15616, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12847 = (((((1.0 - _9835.x) * (1.0 - _9835.y)) * float(_9897 <= _12839)) + ((_9835.x * (1.0 - _9835.y)) * float(_9897 <= _15509))) + (((1.0 - _9835.x) * _9835.y) * float(_9897 <= _15601))) + ((_9835.x * _9835.y) * float(_9897 <= _15687));
                                                    }
                                                    else
                                                    {
                                                        ivec2 _10089 = clamp(ivec2(floor(_9910)), ivec2(0), ivec2(_9913));
                                                        float _12835;
                                                        do
                                                        {
                                                            if (_9304 == 0u)
                                                            {
                                                                _12835 = texelFetch(CsmMap0, ivec3(_10089, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 1u)
                                                            {
                                                                _12835 = texelFetch(CsmMap1, ivec3(_10089, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            if (_9304 == 2u)
                                                            {
                                                                _12835 = texelFetch(CsmMap2, ivec3(_10089, 0).xy, 0).x;
                                                                break;
                                                            }
                                                            _12835 = texelFetch(CsmMap3, ivec3(_10089, 0).xy, 0).x;
                                                            break;
                                                        } while(false);
                                                        _12847 = float(_9897 <= _12835);
                                                    }
                                                    _12845 = _12847;
                                                }
                                                _12854 = _12845;
                                                break;
                                            } while(false);
                                            _12855 = mix(_12824, _12854, clamp((i_viewDepth - (_771.Csm.cascades[_12804].splitFar - _9276)) / _9276, 0.0, 1.0));
                                        }
                                        else
                                        {
                                            _12855 = _12824;
                                        }
                                        _12856 = _12855;
                                        break;
                                    } while(false);
                                    _12857 = _12856;
                                    break;
                                } while(false);
                                vec3 _5208 = -_1611.SunLight.direction;
                                vec3 _5215 = (_1611.SunLight.color * _1611.SunLight.intensity) * ((_4786 > 0.5) ? _12857 : 1.0);
                                vec3 _12906;
                                if (_5167 > 0.001000000047497451305389404296875)
                                {
                                    vec3 _10381 = (_12607 * _5173) - _1611.SunLight.direction;
                                    float _10384 = dot(_10381, _10381);
                                    vec3 _10390 = _10381 * inversesqrt(_10384);
                                    bvec3 _10392 = bvec3(_10384 > 9.9999999392252902907785028219223e-09);
                                    _12906 = ((((_5215 * _12609) * _5164) * pow(clamp(dot(_4894, -vec3(_10392.x ? _10390.x : _5208.x, _10392.y ? _10390.y : _5208.y, _10392.z ? _10390.z : _5208.z)), 0.0, 1.0), max(_5176, 0.5))) * max(_5167, 0.0)) * exp(-max(_5170, 0.0));
                                }
                                else
                                {
                                    _12906 = vec3(0.0);
                                }
                                float _10348 = dot(_12607, _5208);
                                _12934 = _12906 + ((((_5215 * _12609) * _5164) * ((max(0.0, (_10348 + _5181) / (1.0 + _5181)) - max(0.0, _10348)) * 0.3183098733425140380859375)) * 0.5);
                            }
                            else
                            {
                                _12934 = vec3(0.0);
                            }
                            uvec3 _10421 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1664.ClusterGridData.tileSizePx)), uvec2(_1664.ClusterGridData.gridX - 1u, _1664.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1664.ClusterGridData.zNear)) * _1664.ClusterGridData.sliceScale) + _1664.ClusterGridData.sliceBias), 0.0, float(_1664.ClusterGridData.gridZ - 1u))));
                            uint _10487 = (_10421.x + (_10421.y * _1664.ClusterGridData.gridX)) + ((_10421.z * _1664.ClusterGridData.gridX) * _1664.ClusterGridData.gridY);
                            vec3 _12933;
                            _12933 = _12934;
                            mat4 _12236[6];
                            mat4 _12246[6];
                            vec3 _13380;
                            for (uint _12932 = 0u; _12932 < LightGrid_1._data[_10487].count; _12933 = _13380, _12932++)
                            {
                                uint _5284 = LightGrid_1._data[_10487].offset + _12932;
                                if (LightIndexList_1._data[_5284] < _1664.ClusterGridData.numPointLights)
                                {
                                    vec3 _5314 = PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].position - i_worldPos;
                                    float _5316 = length(_5314);
                                    vec3 _5321 = _5314 / vec3(max(_5316, 9.9999997473787516355514526367188e-05));
                                    float _10495 = _5316 / PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].radius;
                                    float _10498 = _10495 * _10495;
                                    float _10503 = clamp(1.0 - (_10498 * _10498), 0.0, 1.0);
                                    float _10511 = (_10503 * _10503) / max(_5316 * _5316, 9.9999997473787516355514526367188e-05);
                                    vec3 _13381;
                                    if (_10511 > 0.0)
                                    {
                                        float _13019;
                                        do
                                        {
                                            if ((PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].flags & 8u) == 0u)
                                            {
                                                _13019 = 1.0;
                                                break;
                                            }
                                            float _13018;
                                            do
                                            {
                                                if (_4786 < 0.5)
                                                {
                                                    _13018 = 1.0;
                                                    break;
                                                }
                                                vec4 _12244 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].posType;
                                                vec4 _12245 = _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].params;
                                                _12246[0] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].vp[0u]);
                                                _12246[1] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].vp[1u]);
                                                _12246[2] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].vp[2u]);
                                                _12246[3] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].vp[3u]);
                                                _12246[4] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].vp[4u]);
                                                _12246[5] = spvWorkaroundRowMajor(_1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].vp[5u]);
                                                float _10595 = length(i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].posType.xyz);
                                                float _10605 = dot(_12607, i_worldPos - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].posType.xyz) / max(_10595, 9.9999997473787516355514526367188e-05);
                                                vec3 _10623 = i_worldPos + (_12607 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _10595) / _12245.z) * sqrt(clamp(1.0 - (_10605 * _10605), 0.0, 1.0)))));
                                                vec3 _10628 = _10623 - _1282.PointShadows[PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex].posType.xyz;
                                                vec3 _10539 = _10628;
                                                uint _13007;
                                                if (_12244.w < 0.5)
                                                {
                                                    vec3 _10541 = abs(_10628);
                                                    uint _13008;
                                                    if ((_10541.x >= _10541.y) && (_10541.x >= _10541.z))
                                                    {
                                                        _13008 = (_10539.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _13009;
                                                        if (_10541.y >= _10541.z)
                                                        {
                                                            _13009 = (_10539.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _13009 = (_10539.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _13008 = _13009;
                                                    }
                                                    _13007 = _13008;
                                                }
                                                else
                                                {
                                                    _13007 = 0u;
                                                }
                                                if (_13007 >= uint(_12245.y))
                                                {
                                                    _13018 = 1.0;
                                                    break;
                                                }
                                                vec4 _10542 = vec4(_10623, 1.0) * _12246[_13007];
                                                if (_10542.w <= _12245.x)
                                                {
                                                    _13018 = 1.0;
                                                    break;
                                                }
                                                float _10697 = _10542.x / _10542.w;
                                                float _10702 = _10542.y / _10542.w;
                                                if ((_12244.w >= 0.5) && ((abs(_10697) > 1.0) || (abs(_10702) > 1.0)))
                                                {
                                                    _13018 = 1.0;
                                                    break;
                                                }
                                                int _10722 = int(_12245.z);
                                                int _10734 = clamp(int(roundEven((((clamp(_10697, -1.0, 1.0) * 0.5) + 0.5) * float(_10722)) - 0.5)), 0, _10722 - 1);
                                                int _10746 = clamp(int(roundEven(((0.5 - (clamp(_10702, -1.0, 1.0) * 0.5)) * float(_10722)) - 0.5)), 0, _10722 - 1);
                                                int _10750 = int(_13007) * _10722;
                                                int _10754 = (_10750 + _10722) - 1;
                                                float _10759 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _10542.w);
                                                int _10781 = clamp(_10734 + (-1), 0, _10722 - 1);
                                                int _10793 = clamp(clamp(_10746 + (-1), 0, _10722 - 1) + _10750, _10750, _10754);
                                                float _13014;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 0u)
                                                    {
                                                        _13014 = texelFetch(PointShadowMap0, ivec3(_10781, _10793, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 1u)
                                                    {
                                                        _13014 = texelFetch(PointShadowMap1, ivec3(_10781, _10793, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 2u)
                                                    {
                                                        _13014 = texelFetch(PointShadowMap2, ivec3(_10781, _10793, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13014 = texelFetch(PointShadowMap3, ivec3(_10781, _10793, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14134 = clamp(_10734, 0, _10722 - 1);
                                                int _14139 = clamp(clamp(_10746 + (-1), 0, _10722 - 1) + _10750, _10750, _10754);
                                                float _14196;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 0u)
                                                    {
                                                        _14196 = texelFetch(PointShadowMap0, ivec3(_14134, _14139, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 1u)
                                                    {
                                                        _14196 = texelFetch(PointShadowMap1, ivec3(_14134, _14139, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 2u)
                                                    {
                                                        _14196 = texelFetch(PointShadowMap2, ivec3(_14134, _14139, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14196 = texelFetch(PointShadowMap3, ivec3(_14134, _14139, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14215 = clamp(_10734 + 1, 0, _10722 - 1);
                                                int _14220 = clamp(clamp(_10746 + (-1), 0, _10722 - 1) + _10750, _10750, _10754);
                                                float _14277;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 0u)
                                                    {
                                                        _14277 = texelFetch(PointShadowMap0, ivec3(_14215, _14220, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 1u)
                                                    {
                                                        _14277 = texelFetch(PointShadowMap1, ivec3(_14215, _14220, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 2u)
                                                    {
                                                        _14277 = texelFetch(PointShadowMap2, ivec3(_14215, _14220, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14277 = texelFetch(PointShadowMap3, ivec3(_14215, _14220, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14302 = clamp(_10734 + (-1), 0, _10722 - 1);
                                                int _14307 = clamp(clamp(_10746, 0, _10722 - 1) + _10750, _10750, _10754);
                                                float _14364;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 0u)
                                                    {
                                                        _14364 = texelFetch(PointShadowMap0, ivec3(_14302, _14307, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 1u)
                                                    {
                                                        _14364 = texelFetch(PointShadowMap1, ivec3(_14302, _14307, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 2u)
                                                    {
                                                        _14364 = texelFetch(PointShadowMap2, ivec3(_14302, _14307, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14364 = texelFetch(PointShadowMap3, ivec3(_14302, _14307, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14381 = clamp(_10734, 0, _10722 - 1);
                                                int _14386 = clamp(clamp(_10746, 0, _10722 - 1) + _10750, _10750, _10754);
                                                float _14443;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 0u)
                                                    {
                                                        _14443 = texelFetch(PointShadowMap0, ivec3(_14381, _14386, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 1u)
                                                    {
                                                        _14443 = texelFetch(PointShadowMap1, ivec3(_14381, _14386, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 2u)
                                                    {
                                                        _14443 = texelFetch(PointShadowMap2, ivec3(_14381, _14386, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14443 = texelFetch(PointShadowMap3, ivec3(_14381, _14386, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14460 = clamp(_10734 + 1, 0, _10722 - 1);
                                                int _14465 = clamp(clamp(_10746, 0, _10722 - 1) + _10750, _10750, _10754);
                                                float _14522;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 0u)
                                                    {
                                                        _14522 = texelFetch(PointShadowMap0, ivec3(_14460, _14465, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 1u)
                                                    {
                                                        _14522 = texelFetch(PointShadowMap1, ivec3(_14460, _14465, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 2u)
                                                    {
                                                        _14522 = texelFetch(PointShadowMap2, ivec3(_14460, _14465, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14522 = texelFetch(PointShadowMap3, ivec3(_14460, _14465, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14550 = clamp(_10734 + (-1), 0, _10722 - 1);
                                                int _14555 = clamp(clamp(_10746 + 1, 0, _10722 - 1) + _10750, _10750, _10754);
                                                float _14612;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 0u)
                                                    {
                                                        _14612 = texelFetch(PointShadowMap0, ivec3(_14550, _14555, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 1u)
                                                    {
                                                        _14612 = texelFetch(PointShadowMap1, ivec3(_14550, _14555, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 2u)
                                                    {
                                                        _14612 = texelFetch(PointShadowMap2, ivec3(_14550, _14555, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14612 = texelFetch(PointShadowMap3, ivec3(_14550, _14555, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14629 = clamp(_10734, 0, _10722 - 1);
                                                int _14634 = clamp(clamp(_10746 + 1, 0, _10722 - 1) + _10750, _10750, _10754);
                                                float _14691;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 0u)
                                                    {
                                                        _14691 = texelFetch(PointShadowMap0, ivec3(_14629, _14634, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 1u)
                                                    {
                                                        _14691 = texelFetch(PointShadowMap1, ivec3(_14629, _14634, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 2u)
                                                    {
                                                        _14691 = texelFetch(PointShadowMap2, ivec3(_14629, _14634, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14691 = texelFetch(PointShadowMap3, ivec3(_14629, _14634, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14708 = clamp(_10734 + 1, 0, _10722 - 1);
                                                int _14713 = clamp(clamp(_10746 + 1, 0, _10722 - 1) + _10750, _10750, _10754);
                                                float _14770;
                                                do
                                                {
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 0u)
                                                    {
                                                        _14770 = texelFetch(PointShadowMap0, ivec3(_14708, _14713, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 1u)
                                                    {
                                                        _14770 = texelFetch(PointShadowMap1, ivec3(_14708, _14713, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].shadowIndex == 2u)
                                                    {
                                                        _14770 = texelFetch(PointShadowMap2, ivec3(_14708, _14713, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14770 = texelFetch(PointShadowMap3, ivec3(_14708, _14713, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _13018 = ((((((((float(_13014 >= (_10542.w - _10759)) + ((_14196 >= (_10542.w - _10759)) ? 2.0 : 0.0)) + float(_14277 >= (_10542.w - _10759))) + ((_14364 >= (_10542.w - _10759)) ? 2.0 : 0.0)) + ((_14443 >= (_10542.w - _10759)) ? 4.0 : 0.0)) + ((_14522 >= (_10542.w - _10759)) ? 2.0 : 0.0)) + float(_14612 >= (_10542.w - _10759))) + ((_14691 >= (_10542.w - _10759)) ? 2.0 : 0.0)) + float(_14770 >= (_10542.w - _10759))) * 0.0625;
                                                break;
                                            } while(false);
                                            _13019 = _13018;
                                            break;
                                        } while(false);
                                        vec3 _5352 = ((PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_5284]].intensity) * _10511) * (((_5167 > 0.001000000047497451305389404296875) && (_4786 > 0.5)) ? _13019 : 1.0);
                                        vec3 _13036;
                                        if (_5167 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _10961 = _5321 + (_12607 * _5173);
                                            float _10964 = dot(_10961, _10961);
                                            vec3 _10970 = _10961 * inversesqrt(_10964);
                                            bvec3 _10972 = bvec3(_10964 > 9.9999999392252902907785028219223e-09);
                                            _13036 = ((((_5352 * _12609) * _5164) * pow(clamp(dot(_4894, -vec3(_10972.x ? _10970.x : _5321.x, _10972.y ? _10970.y : _5321.y, _10972.z ? _10970.z : _5321.z)), 0.0, 1.0), max(_5176, 0.5))) * max(_5167, 0.0)) * exp(-max(_5170, 0.0));
                                        }
                                        else
                                        {
                                            _13036 = vec3(0.0);
                                        }
                                        float _10928 = dot(_12607, _5321);
                                        _13381 = _12933 + (_13036 + ((((_5352 * _12609) * _5164) * ((max(0.0, (_10928 + _5181) / (1.0 + _5181)) - max(0.0, _10928)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13381 = _12933;
                                    }
                                    _13380 = _13381;
                                }
                                else
                                {
                                    uint _5371 = LightIndexList_1._data[_5284] - _1664.ClusterGridData.numPointLights;
                                    vec3 _5398 = SpotLightsBuffer_1._data[_5371].position - i_worldPos;
                                    float _5400 = length(_5398);
                                    vec3 _5405 = _5398 / vec3(max(_5400, 9.9999997473787516355514526367188e-05));
                                    float _11004 = _5400 / SpotLightsBuffer_1._data[_5371].radius;
                                    float _11007 = _11004 * _11004;
                                    float _11012 = clamp(1.0 - (_11007 * _11007), 0.0, 1.0);
                                    float _11029 = clamp((dot(-_5405, SpotLightsBuffer_1._data[_5371].direction) * SpotLightsBuffer_1._data[_5371].spotScale) + SpotLightsBuffer_1._data[_5371].spotOffset, 0.0, 1.0);
                                    float _5421 = ((_11012 * _11012) / max(_5400 * _5400, 9.9999997473787516355514526367188e-05)) * (_11029 * _11029);
                                    vec3 _13382;
                                    if (_5421 > 0.0)
                                    {
                                        float _12977;
                                        do
                                        {
                                            if ((SpotLightsBuffer_1._data[_5371].flags & 8u) == 0u)
                                            {
                                                _12977 = 1.0;
                                                break;
                                            }
                                            float _12976;
                                            do
                                            {
                                                if (_4786 < 0.5)
                                                {
                                                    _12976 = 1.0;
                                                    break;
                                                }
                                                vec4 _12234 = _1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].posType;
                                                vec4 _12235 = _1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].params;
                                                _12236[0] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].vp[0u]);
                                                _12236[1] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].vp[1u]);
                                                _12236[2] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].vp[2u]);
                                                _12236[3] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].vp[3u]);
                                                _12236[4] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].vp[4u]);
                                                _12236[5] = spvWorkaroundRowMajor(_1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].vp[5u]);
                                                float _11116 = length(i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].posType.xyz);
                                                float _11126 = dot(_12607, i_worldPos - _1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].posType.xyz) / max(_11116, 9.9999997473787516355514526367188e-05);
                                                vec3 _11144 = i_worldPos + (_12607 * (0.00999999977648258209228515625 + min(0.100000001490116119384765625, ((4.25 * _11116) / _12235.z) * sqrt(clamp(1.0 - (_11126 * _11126), 0.0, 1.0)))));
                                                vec3 _11149 = _11144 - _1282.PointShadows[SpotLightsBuffer_1._data[_5371].shadowIndex].posType.xyz;
                                                vec3 _11060 = _11149;
                                                uint _12965;
                                                if (_12234.w < 0.5)
                                                {
                                                    vec3 _11062 = abs(_11149);
                                                    uint _12966;
                                                    if ((_11062.x >= _11062.y) && (_11062.x >= _11062.z))
                                                    {
                                                        _12966 = (_11060.x > 0.0) ? 0u : 1u;
                                                    }
                                                    else
                                                    {
                                                        uint _12967;
                                                        if (_11062.y >= _11062.z)
                                                        {
                                                            _12967 = (_11060.y > 0.0) ? 2u : 3u;
                                                        }
                                                        else
                                                        {
                                                            _12967 = (_11060.z > 0.0) ? 4u : 5u;
                                                        }
                                                        _12966 = _12967;
                                                    }
                                                    _12965 = _12966;
                                                }
                                                else
                                                {
                                                    _12965 = 0u;
                                                }
                                                if (_12965 >= uint(_12235.y))
                                                {
                                                    _12976 = 1.0;
                                                    break;
                                                }
                                                vec4 _11063 = vec4(_11144, 1.0) * _12236[_12965];
                                                if (_11063.w <= _12235.x)
                                                {
                                                    _12976 = 1.0;
                                                    break;
                                                }
                                                float _11218 = _11063.x / _11063.w;
                                                float _11223 = _11063.y / _11063.w;
                                                if ((_12234.w >= 0.5) && ((abs(_11218) > 1.0) || (abs(_11223) > 1.0)))
                                                {
                                                    _12976 = 1.0;
                                                    break;
                                                }
                                                int _11243 = int(_12235.z);
                                                int _11255 = clamp(int(roundEven((((clamp(_11218, -1.0, 1.0) * 0.5) + 0.5) * float(_11243)) - 0.5)), 0, _11243 - 1);
                                                int _11267 = clamp(int(roundEven(((0.5 - (clamp(_11223, -1.0, 1.0) * 0.5)) * float(_11243)) - 0.5)), 0, _11243 - 1);
                                                int _11271 = int(_12965) * _11243;
                                                int _11275 = (_11271 + _11243) - 1;
                                                float _11280 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _11063.w);
                                                int _11302 = clamp(_11255 + (-1), 0, _11243 - 1);
                                                int _11314 = clamp(clamp(_11267 + (-1), 0, _11243 - 1) + _11271, _11271, _11275);
                                                float _12972;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 0u)
                                                    {
                                                        _12972 = texelFetch(PointShadowMap0, ivec3(_11302, _11314, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 1u)
                                                    {
                                                        _12972 = texelFetch(PointShadowMap1, ivec3(_11302, _11314, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 2u)
                                                    {
                                                        _12972 = texelFetch(PointShadowMap2, ivec3(_11302, _11314, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _12972 = texelFetch(PointShadowMap3, ivec3(_11302, _11314, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13476 = clamp(_11255, 0, _11243 - 1);
                                                int _13481 = clamp(clamp(_11267 + (-1), 0, _11243 - 1) + _11271, _11271, _11275);
                                                float _13538;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 0u)
                                                    {
                                                        _13538 = texelFetch(PointShadowMap0, ivec3(_13476, _13481, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 1u)
                                                    {
                                                        _13538 = texelFetch(PointShadowMap1, ivec3(_13476, _13481, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 2u)
                                                    {
                                                        _13538 = texelFetch(PointShadowMap2, ivec3(_13476, _13481, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13538 = texelFetch(PointShadowMap3, ivec3(_13476, _13481, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13557 = clamp(_11255 + 1, 0, _11243 - 1);
                                                int _13562 = clamp(clamp(_11267 + (-1), 0, _11243 - 1) + _11271, _11271, _11275);
                                                float _13619;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 0u)
                                                    {
                                                        _13619 = texelFetch(PointShadowMap0, ivec3(_13557, _13562, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 1u)
                                                    {
                                                        _13619 = texelFetch(PointShadowMap1, ivec3(_13557, _13562, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 2u)
                                                    {
                                                        _13619 = texelFetch(PointShadowMap2, ivec3(_13557, _13562, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13619 = texelFetch(PointShadowMap3, ivec3(_13557, _13562, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13644 = clamp(_11255 + (-1), 0, _11243 - 1);
                                                int _13649 = clamp(clamp(_11267, 0, _11243 - 1) + _11271, _11271, _11275);
                                                float _13706;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 0u)
                                                    {
                                                        _13706 = texelFetch(PointShadowMap0, ivec3(_13644, _13649, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 1u)
                                                    {
                                                        _13706 = texelFetch(PointShadowMap1, ivec3(_13644, _13649, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 2u)
                                                    {
                                                        _13706 = texelFetch(PointShadowMap2, ivec3(_13644, _13649, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13706 = texelFetch(PointShadowMap3, ivec3(_13644, _13649, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13723 = clamp(_11255, 0, _11243 - 1);
                                                int _13728 = clamp(clamp(_11267, 0, _11243 - 1) + _11271, _11271, _11275);
                                                float _13785;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 0u)
                                                    {
                                                        _13785 = texelFetch(PointShadowMap0, ivec3(_13723, _13728, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 1u)
                                                    {
                                                        _13785 = texelFetch(PointShadowMap1, ivec3(_13723, _13728, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 2u)
                                                    {
                                                        _13785 = texelFetch(PointShadowMap2, ivec3(_13723, _13728, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13785 = texelFetch(PointShadowMap3, ivec3(_13723, _13728, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13802 = clamp(_11255 + 1, 0, _11243 - 1);
                                                int _13807 = clamp(clamp(_11267, 0, _11243 - 1) + _11271, _11271, _11275);
                                                float _13864;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 0u)
                                                    {
                                                        _13864 = texelFetch(PointShadowMap0, ivec3(_13802, _13807, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 1u)
                                                    {
                                                        _13864 = texelFetch(PointShadowMap1, ivec3(_13802, _13807, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 2u)
                                                    {
                                                        _13864 = texelFetch(PointShadowMap2, ivec3(_13802, _13807, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13864 = texelFetch(PointShadowMap3, ivec3(_13802, _13807, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13892 = clamp(_11255 + (-1), 0, _11243 - 1);
                                                int _13897 = clamp(clamp(_11267 + 1, 0, _11243 - 1) + _11271, _11271, _11275);
                                                float _13954;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 0u)
                                                    {
                                                        _13954 = texelFetch(PointShadowMap0, ivec3(_13892, _13897, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 1u)
                                                    {
                                                        _13954 = texelFetch(PointShadowMap1, ivec3(_13892, _13897, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 2u)
                                                    {
                                                        _13954 = texelFetch(PointShadowMap2, ivec3(_13892, _13897, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _13954 = texelFetch(PointShadowMap3, ivec3(_13892, _13897, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _13971 = clamp(_11255, 0, _11243 - 1);
                                                int _13976 = clamp(clamp(_11267 + 1, 0, _11243 - 1) + _11271, _11271, _11275);
                                                float _14033;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 0u)
                                                    {
                                                        _14033 = texelFetch(PointShadowMap0, ivec3(_13971, _13976, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 1u)
                                                    {
                                                        _14033 = texelFetch(PointShadowMap1, ivec3(_13971, _13976, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 2u)
                                                    {
                                                        _14033 = texelFetch(PointShadowMap2, ivec3(_13971, _13976, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14033 = texelFetch(PointShadowMap3, ivec3(_13971, _13976, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                int _14050 = clamp(_11255 + 1, 0, _11243 - 1);
                                                int _14055 = clamp(clamp(_11267 + 1, 0, _11243 - 1) + _11271, _11271, _11275);
                                                float _14112;
                                                do
                                                {
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 0u)
                                                    {
                                                        _14112 = texelFetch(PointShadowMap0, ivec3(_14050, _14055, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 1u)
                                                    {
                                                        _14112 = texelFetch(PointShadowMap1, ivec3(_14050, _14055, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    if (SpotLightsBuffer_1._data[_5371].shadowIndex == 2u)
                                                    {
                                                        _14112 = texelFetch(PointShadowMap2, ivec3(_14050, _14055, 0).xy, 0).x;
                                                        break;
                                                    }
                                                    _14112 = texelFetch(PointShadowMap3, ivec3(_14050, _14055, 0).xy, 0).x;
                                                    break;
                                                } while(false);
                                                _12976 = ((((((((float(_12972 >= (_11063.w - _11280)) + ((_13538 >= (_11063.w - _11280)) ? 2.0 : 0.0)) + float(_13619 >= (_11063.w - _11280))) + ((_13706 >= (_11063.w - _11280)) ? 2.0 : 0.0)) + ((_13785 >= (_11063.w - _11280)) ? 4.0 : 0.0)) + ((_13864 >= (_11063.w - _11280)) ? 2.0 : 0.0)) + float(_13954 >= (_11063.w - _11280))) + ((_14033 >= (_11063.w - _11280)) ? 2.0 : 0.0)) + float(_14112 >= (_11063.w - _11280))) * 0.0625;
                                                break;
                                            } while(false);
                                            _12977 = _12976;
                                            break;
                                        } while(false);
                                        vec3 _5448 = ((SpotLightsBuffer_1._data[_5371].color * SpotLightsBuffer_1._data[_5371].intensity) * _5421) * (((_5167 > 0.001000000047497451305389404296875) && (_4786 > 0.5)) ? _12977 : 1.0);
                                        vec3 _12997;
                                        if (_5167 > 0.001000000047497451305389404296875)
                                        {
                                            vec3 _11482 = _5405 + (_12607 * _5173);
                                            float _11485 = dot(_11482, _11482);
                                            vec3 _11491 = _11482 * inversesqrt(_11485);
                                            bvec3 _11493 = bvec3(_11485 > 9.9999999392252902907785028219223e-09);
                                            _12997 = ((((_5448 * _12609) * _5164) * pow(clamp(dot(_4894, -vec3(_11493.x ? _11491.x : _5405.x, _11493.y ? _11491.y : _5405.y, _11493.z ? _11491.z : _5405.z)), 0.0, 1.0), max(_5176, 0.5))) * max(_5167, 0.0)) * exp(-max(_5170, 0.0));
                                        }
                                        else
                                        {
                                            _12997 = vec3(0.0);
                                        }
                                        float _11449 = dot(_12607, _5405);
                                        _13382 = _12933 + (_12997 + ((((_5448 * _12609) * _5164) * ((max(0.0, (_11449 + _5181) / (1.0 + _5181)) - max(0.0, _11449)) * 0.3183098733425140380859375)) * 0.5));
                                    }
                                    else
                                    {
                                        _13382 = _12933;
                                    }
                                    _13380 = _13382;
                                }
                            }
                            _13072 = _5090 + (_12933 * _5184);
                        }
                        else
                        {
                            _13072 = _5090;
                        }
                        _13071 = _13072;
                    }
                    else
                    {
                        _13071 = _5090;
                    }
                    _13070 = _13071;
                }
                _13069 = _13070;
            }
            else
            {
                vec3 _13073;
                if (((i_sssH.w > 0.5) || ((_4714 & 2097152u) != 0u)) && (i_sssN.w > 0.001000000047497451305389404296875))
                {
                    vec3 _5493 = -_1611.SunLight.direction;
                    bvec3 _5494 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _5503 = _1611.SunLight.color * _1611.SunLight.intensity;
                    bvec3 _5504 = bvec3(_1601.Globals.hasSun != 0u);
                    vec3 _12803;
                    do
                    {
                        float _11537 = clamp(i_sssN.w, 0.0, 1.0) * (1.0 - clamp(i_material.x, 0.0, 1.0));
                        if (_11537 <= 0.001000000047497451305389404296875)
                        {
                            _12803 = _5090;
                            break;
                        }
                        float _11551 = clamp(i_sssS.w, 0.0, 1.0);
                        float _11570 = clamp(min(clamp((dot(_12607, vec3(_5494.x ? _5493.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5494.y ? _5493.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5494.z ? _5493.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z)) + _11551) / (1.0 + _11551), 0.0, 1.0), clamp(dot(_5090, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / max(dot(_12609 * vec3(_5504.x ? _5503.x : vec3(1.0).x, _5504.y ? _5503.y : vec3(1.0).y, _5504.z ? _5503.z : vec3(1.0).z), vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.0500000007450580596923828125), 0.0, 1.0) + (_11551 * 0.1500000059604644775390625)), 0.0, 1.0);
                        vec3 _11578 = mix(i_sssS.xyz, i_sssN.xyz, vec3(_11570 * 2.0));
                        vec3 _11585 = mix(i_sssN.xyz, i_sssH.xyz, vec3((_11570 - 0.5) * 2.0));
                        bvec3 _11586 = bvec3(_11570 < 0.5);
                        vec3 _11587 = vec3(_11586.x ? _11578.x : _11585.x, _11586.y ? _11578.y : _11585.y, _11586.z ? _11578.z : _11585.z);
                        _12803 = mix(_5090, _5090 * (_11587 / vec3(max(dot(_11587, vec3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.1500000059604644775390625))), vec3(_11537));
                        break;
                    } while(false);
                    _13073 = _12803;
                }
                else
                {
                    _13073 = _5090;
                }
                _13069 = _13073;
            }
            _13068 = _13069;
        }
        else
        {
            _13068 = _5090;
        }
        vec3 _5532 = _13068 + i_emissive;
        vec3 _13189;
        if (_4721 == 1)
        {
            _13189 = _12609 + i_emissive;
        }
        else
        {
            vec3 _13190;
            if (_4721 == 2)
            {
                vec3 _5549 = -_1611.SunLight.direction;
                bvec3 _5550 = bvec3(_1601.Globals.hasSun != 0u);
                vec3 _5551 = vec3(_5550.x ? _5549.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5550.y ? _5549.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5550.z ? _5549.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                vec3 _5559 = _1611.SunLight.color * _1611.SunLight.intensity;
                bvec3 _5560 = bvec3(_1601.Globals.hasSun != 0u);
                float _11622 = clamp(dot(_12607, normalize(_4894 + _5551)), 0.0, 1.0);
                float _11640 = ((_11622 * _11622) * (-0.999997437000274658203125)) + 1.0;
                _13190 = _5532 + ((vec3(_5560.x ? _5559.x : vec3(1.0).x, _5560.y ? _5559.y : vec3(1.0).y, _5560.z ? _5559.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11640) * _11640, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12607, _4894), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12607, _5551), 0.0, 1.0));
            }
            else
            {
                vec3 _13191;
                if (_4721 == 3)
                {
                    vec3 _11661 = reflect(-_4894, _12607);
                    vec3 _11692 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11661.y, 0.0, 1.0), 0.64999997615814208984375)));
                    vec3 _11701 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11661.y * (-2.5), 0.0, 1.0)));
                    bvec3 _11702 = bvec3(_11661.y >= 0.0);
                    vec3 _11710 = mix(vec3(0.07999999821186065673828125), _12609, vec3(0.85000002384185791015625));
                    _13191 = (_5532 * 0.3499999940395355224609375) + ((vec3(_11702.x ? _11692.x : _11701.x, _11702.y ? _11692.y : _11701.y, _11702.z ? _11692.z : _11701.z) * (_11710 + ((vec3(1.0) - _11710) * pow(clamp(1.0 - clamp(dot(_12607, _4894), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_4923 * 0.75)));
                }
                else
                {
                    vec3 _13192;
                    if (_4721 == 4)
                    {
                        _13192 = (_12609 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_12607, _4894), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                    }
                    else
                    {
                        vec3 _13193;
                        if (_4721 == 5)
                        {
                            vec3 _5604 = -_1611.SunLight.direction;
                            bvec3 _5605 = bvec3(_1601.Globals.hasSun != 0u);
                            vec3 _5606 = vec3(_5605.x ? _5604.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5605.y ? _5604.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5605.z ? _5604.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                            vec3 _5614 = _1611.SunLight.color * _1611.SunLight.intensity;
                            bvec3 _5615 = bvec3(_1601.Globals.hasSun != 0u);
                            vec3 _5616 = vec3(_5615.x ? _5614.x : vec3(1.0).x, _5615.y ? _5614.y : vec3(1.0).y, _5615.z ? _5614.z : vec3(1.0).z);
                            float _11764 = dot(_12607, _5606);
                            _13193 = ((((_12609 * _5616) * ((_11764 > 0.550000011920928955078125) ? 1.0 : ((_11764 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_5616 * ((step(0.959999978542327880859375, clamp(dot(_12607, normalize(_4894 + _5606)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_12607, _4894), 0.0, 1.0)) * 0.25)))) * _4943) + i_emissive;
                        }
                        else
                        {
                            vec3 _13194;
                            if (_4721 == 6)
                            {
                                vec3 _11813 = _12609 * 2.2000000476837158203125;
                                bvec3 _11814 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                                _13194 = vec3(_11814.x ? i_emissive.x : _11813.x, _11814.y ? i_emissive.y : _11813.y, _11814.z ? i_emissive.z : _11813.z);
                            }
                            else
                            {
                                _13194 = _5532;
                            }
                            _13193 = _13194;
                        }
                        _13192 = _13193;
                    }
                    _13191 = _13192;
                }
                _13190 = _13191;
            }
            _13189 = _13190;
        }
        float _13206;
        if ((_4714 & 8388608u) != 0u)
        {
            _13206 = i_baseColor.w * _12606;
        }
        else
        {
            _13206 = i_baseColor.w;
        }
        vec3 _13204;
        if (_4726 > 0.0040000001899898052215576171875)
        {
            vec3 _5659 = -_1611.SunLight.direction;
            bvec3 _5660 = bvec3(_1601.Globals.hasSun != 0u);
            vec3 _5661 = vec3(_5660.x ? _5659.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _5660.y ? _5659.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _5660.z ? _5659.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _5669 = _1611.SunLight.color * _1611.SunLight.intensity;
            bvec3 _5670 = bvec3(_1601.Globals.hasSun != 0u);
            float _11835 = clamp(dot(_12607, normalize(_4894 + _5661)), 0.0, 1.0);
            float _11853 = ((_11835 * _11835) * (-0.999997437000274658203125)) + 1.0;
            vec3 _11874 = reflect(-_4894, _12607);
            vec3 _11905 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11874.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11914 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11874.y * (-2.5), 0.0, 1.0)));
            bvec3 _11915 = bvec3(_11874.y >= 0.0);
            _13204 = _13189 + ((((vec3(_5670.x ? _5669.x : vec3(1.0).x, _5670.y ? _5669.y : vec3(1.0).y, _5670.z ? _5669.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _11853) * _11853, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_12607, _4894), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_12607, _5661), 0.0, 1.0)) + ((((vec3(_11915.x ? _11905.x : _11914.x, _11915.y ? _11905.y : _11914.y, _11915.z ? _11905.z : _11914.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_12607, _4894), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4948, 5.0)))) * 0.550000011920928955078125)) * _4726);
        }
        else
        {
            _13204 = _13189;
        }
        vec3 _13207;
        float _13217;
        if (_4731 > 0.0040000001899898052215576171875)
        {
            float _5705 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _4948, 5.0));
            vec3 _11945 = reflect(-_4894, _12607);
            vec3 _11976 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_11945.y, 0.0, 1.0), 0.64999997615814208984375)));
            vec3 _11985 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_11945.y * (-2.5), 0.0, 1.0)));
            bvec3 _11986 = bvec3(_11945.y >= 0.0);
            vec3 _11994 = mix(vec3(0.07999999821186065673828125), mix(_12609, vec3(1.0), vec3(_5705)), vec3(0.85000002384185791015625));
            _13217 = mix(_13206, clamp((_5705 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _4731);
            _13207 = mix(_13204, (((vec3(_11986.x ? _11976.x : _11985.x, _11986.y ? _11976.y : _11985.y, _11986.z ? _11976.z : _11985.z) * (_11994 + ((vec3(1.0) - _11994) * pow(clamp(1.0 - clamp(dot(_12607, _4894), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_4923 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_13204 * 0.3499999940395355224609375), vec3(_4731));
        }
        else
        {
            _13217 = _13206;
            _13207 = _13204;
        }
        vec3 _13209;
        if (i_fogParams.z > 0.0)
        {
            _13209 = mix(_13207, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
        }
        else
        {
            _13209 = _13207;
        }
        vec3 _13211;
        if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
        {
            vec3 _13210;
            if (_1601.Globals.hasSun != 0u)
            {
                _13210 = mix(i_aerialColor.xyz, _1611.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_4894, -_1611.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
            }
            else
            {
                _13210 = i_aerialColor.xyz;
            }
            _13211 = mix(_13209, _13210, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
        }
        else
        {
            _13211 = _13209;
        }
        if (_4721 == 1)
        {
            vec3 _12023 = clamp(_13211, vec3(0.0), vec3(1.0));
            _13220 = vec4(mix(pow((_12023 + vec3(0.054999999701976776123046875)) * vec3(0.947867333889007568359375), vec3(2.400000095367431640625)), _12023 * vec3(0.077399380505084991455078125), step(_12023, vec3(0.040449999272823333740234375))), _13217);
            break;
        }
        uint _5851 = (_1601.Globals.qualityFlags >> 8u) & 255u;
        vec3 _13213;
        do
        {
            if (_5851 == 1u)
            {
                vec3 _12068 = max(_13211, vec3(0.0));
                vec3 _12086 = clamp((log2(max(vec3(dot(vec3(0.842479050159454345703125, 0.0784336030483245849609375, 0.079223744571208953857421875), _12068), dot(vec3(0.0423282422125339508056640625, 0.87846863269805908203125, 0.07916612923145294189453125), _12068), dot(vec3(0.0423756539821624755859375, 0.0784336030483245849609375, 0.8791429996490478515625), _12068)), vec3(1.0000000133514319600180897396058e-10))) - vec3(-12.47393035888671875)) * vec3(0.0606060661375522613525390625), vec3(0.0), vec3(1.0));
                vec3 _12113 = _12086 * _12086;
                vec3 _12116 = _12113 * _12113;
                vec3 _12141 = (((((((_12116 * 15.5) * _12113) - ((_12116 * 40.1399993896484375) * _12086)) + (_12116 * 31.95999908447265625)) - ((_12113 * 6.868000030517578125) * _12086)) + (_12113 * 0.4298000037670135498046875)) + (_12086 * 0.119099996984004974365234375)) - vec3(0.002319999970495700836181640625);
                vec3 _12099 = clamp(vec3(dot(vec3(1.19687902927398681640625, -0.0980208814144134521484375, -0.099029742181301116943359375), _12141), dot(vec3(-0.0528968535363674163818359375, 1.1519031524658203125, -0.098961174488067626953125), _12141), dot(vec3(-0.0529716350138187408447265625, -0.098043449223041534423828125, 1.1510736942291259765625), _12141)), vec3(0.0), vec3(1.0));
                _13213 = mix(vec3(0.0), pow(max(_12099, vec3(9.9999999747524270787835121154785e-07)), vec3(2.2000000476837158203125)), step(vec3(9.9999999747524270787835121154785e-07), _12099));
                break;
            }
            if (_5851 == 2u)
            {
                vec3 _13212;
                do
                {
                    vec3 _12154 = max(_13211, vec3(0.0));
                    vec3 _12144 = _12154;
                    float _12162 = min(_12144.x, min(_12144.y, _12144.z));
                    _12144 = _12154 - vec3((_12162 < 0.07999999821186065673828125) ? (_12162 - ((6.25 * _12162) * _12162)) : 0.039999999105930328369140625);
                    float _12177 = _12144.x;
                    float _12179 = _12144.y;
                    float _12181 = _12144.z;
                    float _12183 = max(_12177, max(_12179, _12181));
                    if (_12183 < 0.7599999904632568359375)
                    {
                        _13212 = _12144;
                        break;
                    }
                    float _12193 = 1.0 - (0.057599999010562896728515625 / (_12183 + (-0.519999980926513671875)));
                    vec3 _12197 = _12144;
                    vec3 _12198 = _12197 * (_12193 / _12183);
                    _12144 = _12198;
                    _13212 = mix(_12198, vec3(_12193), vec3(1.0 - (1.0 / ((0.1500000059604644775390625 * (_12183 - _12193)) + 1.0))));
                    break;
                } while(false);
                _13213 = _13212;
                break;
            }
            _13213 = clamp((_13211 * ((_13211 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_13211 * ((_13211 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0));
            break;
        } while(false);
        _13220 = vec4(_13213, _13217);
        break;
    } while(false);
    _entryPointOutput = _13220;
}

