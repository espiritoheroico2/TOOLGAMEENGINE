#version 430
#if defined(GL_EXT_control_flow_attributes)
#extension GL_EXT_control_flow_attributes : require
#define SPIRV_CROSS_FLATTEN [[flatten]]
#define SPIRV_CROSS_BRANCH [[dont_flatten]]
#define SPIRV_CROSS_UNROLL [[unroll]]
#define SPIRV_CROSS_LOOP [[dont_unroll]]
#else
#define SPIRV_CROSS_FLATTEN
#define SPIRV_CROSS_BRANCH
#define SPIRV_CROSS_UNROLL
#define SPIRV_CROSS_LOOP
#endif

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

const vec3 _2206[6] = vec3[](vec3(1.0, 0.0, 0.0), vec3(-1.0, 0.0, 0.0), vec3(0.0, 1.0, 0.0), vec3(0.0, -1.0, 0.0), vec3(0.0, 0.0, 1.0), vec3(0.0, 0.0, -1.0));
const vec3 _2228[6] = vec3[](vec3(0.0, 1.0, 0.0), vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, -1.0), vec3(0.0, 0.0, 1.0), vec3(0.0, 1.0, 0.0), vec3(0.0, 1.0, 0.0));
float _8445;

layout(binding = 2, std140) uniform CsmCB
{
    CsmData Csm;
} _710;

layout(binding = 7, std140) uniform PointShadowCB
{
    uint pointShadowCount;
    uint _pointShadowPad0;
    uint _pointShadowPad1;
    uint _pointShadowPad2;
    layout(row_major) PointShadowLight PointShadows[4];
} _1191;

layout(binding = 0, std140) uniform GlobalLightCB
{
    GlobalLighting Globals;
} _1503;

layout(binding = 1, std140) uniform SunLightCB
{
    DirectionalLight SunLight;
} _1513;

layout(binding = 8, std430) readonly buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

layout(binding = 5, std140) uniform ClusterGridCB
{
    ClusterGrid ClusterGridData;
} _1556;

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
} _1756;

uniform sampler2D AlbedoMap;
uniform sampler2D NormalMap;
uniform sampler2D AoMap;
uniform sampler2D IblBrdfLut;
uniform sampler2D ProbeAtlas;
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
layout(location = 15) flat in vec4 i_probeC;
layout(location = 16) flat in vec4 i_probeH;
layout(location = 0) out vec4 _entryPointOutput;

mat4 spvWorkaroundRowMajor(mat4 wrap) { return wrap; }

void main()
{
    vec2 _3512 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
    vec2 _3379 = _3512;
    vec3 _3515 = dFdx(i_worldPos);
    vec3 _3518 = dFdy(i_worldPos);
    vec2 _3382 = dFdx(_3512);
    vec2 _3383 = dFdy(_3512);
    uint _3530 = uint(max(i_texInfo.z, 0.0) + 0.5);
    int _3537 = int((_3530 >> 1u) & 15u);
    float _3542 = float((_3530 >> 5u) & 127u) * 0.0078740157186985015869140625;
    float _3547 = float((_3530 >> 12u) & 127u) * 0.0078740157186985015869140625;
    float _8192;
    vec3 _8195;
    if ((_3530 & 1u) != 0u)
    {
        vec4 _3586 = texelFetch(AlbedoMap, ivec3(clamp(int(fract(_3379.x) * i_texInfo.x), 0, int(i_texInfo.x) - 1), clamp(int(fract(_3379.y) * i_texInfo.y), 0, int(i_texInfo.y) - 1), 0).xy, 0);
        vec4 _3392 = _3586;
        _8195 = i_baseColor.xyz * _3586.xyz;
        _8192 = _3392.w;
    }
    else
    {
        _8195 = i_baseColor.xyz;
        _8192 = 1.0;
    }
    if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _8192) < i_normalInfo.y))
    {
        discard;
    }
    vec3 _3615 = normalize(i_normal);
    vec3 _8193;
    if (i_normalInfo.x > 0.0)
    {
        uvec2 _3397 = uvec2(textureSize(NormalMap, 0));
        vec3 _3401 = (texelFetch(NormalMap, ivec3(clamp(int(fract(_3379.x) * float(_3397.x)), 0, int(_3397.x) - 1), clamp(int(fract(_3379.y) * float(_3397.y)), 0, int(_3397.y) - 1), 0).xy, 0).xyz * 2.0) - vec3(1.0);
        _3401.y = -_3401.y;
        vec3 _3671 = cross(_3518, _3615);
        vec3 _3674 = cross(_3615, _3515);
        vec3 _3683 = (_3671 * _3382.x) + (_3674 * _3383.x);
        vec3 _3692 = (_3671 * _3382.y) + (_3674 * _3383.y);
        float _3701 = inversesqrt(max(max(dot(_3683, _3683), dot(_3692, _3692)), 9.9999999600419720025001879548654e-13));
        _8193 = normalize(mix(_3615, normalize(((_3683 * (_3401.x * _3701)) + (_3692 * (_3401.y * _3701))) + (_3615 * _3401.z)), vec3(i_normalInfo.x)));
    }
    else
    {
        _8193 = _3615;
    }
    vec3 _3733 = normalize(i_toCam);
    float _3740 = max(i_material.y, 0.04500000178813934326171875);
    vec4 _3759 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    float _3760 = _3759.x;
    float _3765 = max(dot(_8193, _3733), 9.9999997473787516355514526367188e-05);
    float _4181 = clamp((clamp(_3765, 0.0, 1.0) * 32.0) - 0.5, 0.0, 31.0);
    float _4186 = clamp((clamp(_3740, 0.0, 1.0) * 32.0) - 0.5, 0.0, 31.0);
    int _4188 = int(_4181);
    int _4190 = int(_4186);
    int _4193 = min((_4188 + 1), 31);
    int _4196 = min((_4190 + 1), 31);
    float _4200 = _4181 - float(_4188);
    vec2 _3412 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_4188, _4190, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_4193, _4190, 0).xy, 0).xy), vec2(_4200)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_4188, _4196, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_4193, _4196, 0).xy, 0).xy), vec2(_4200)), vec2(_4186 - float(_4190)));
    vec3 _3781 = (mix(vec3(0.039999999105930328369140625), _8195, vec3(i_material.x)) * _3412.x) + vec3(_3412.y);
    float _4276 = _3740 * _3740;
    float _4279 = clamp(1.0 - _4276, 0.0, 1.0);
    vec3 _3805 = normalize(mix(_8193, (_8193 * (2.0 * dot(_8193, _3733))) - _3733, vec3(_4279 * (sqrt(_4279) + _4276))));
    vec3 _3421 = _3805;
    vec3 _4314 = vec3((abs(_3421.x) < 9.9999997473787516355514526367188e-06) ? 9.9999997473787516355514526367188e-06 : _3421.x, (abs(_3421.y) < 9.9999997473787516355514526367188e-06) ? 9.9999997473787516355514526367188e-06 : _3421.y, (abs(_3421.z) < 9.9999997473787516355514526367188e-06) ? 9.9999997473787516355514526367188e-06 : _3421.z);
    vec3 _4289 = max(((i_probeC.xyz - i_probeH.xyz) - i_worldPos) / _4314, ((i_probeC.xyz + i_probeH.xyz) - i_worldPos) / _4314);
    vec3 _4347 = (i_worldPos + (_3805 * max(min(min(_4289.x, _4289.y), _4289.z), 0.0))) - i_probeC.xyz;
    bvec3 _3820 = bvec3(i_probeC.w > 0.5);
    vec3 _3821 = vec3(_3820.x ? _4347.x : _3805.x, _3820.y ? _4347.y : _3805.y, _3820.z ? _4347.z : _3805.z);
    vec3 _3425 = _8193;
    vec3 _4432 = (((((((_1756.Ibl.sh[0].xyz + (_1756.Ibl.sh[1].xyz * _3425.y)) + (_1756.Ibl.sh[2].xyz * _3425.z)) + (_1756.Ibl.sh[3].xyz * _3425.x)) + (_1756.Ibl.sh[4].xyz * (_3425.x * _3425.y))) + (_1756.Ibl.sh[5].xyz * (_3425.y * _3425.z))) + (_1756.Ibl.sh[6].xyz * (((3.0 * _3425.z) * _3425.z) - 1.0))) + (_1756.Ibl.sh[7].xyz * (_3425.x * _3425.z))) + (_1756.Ibl.sh[8].xyz * ((_3425.x * _3425.x) - (_3425.y * _3425.y)));
    vec3 _3426 = _3805;
    vec3 _4519 = (((((((_1756.Ibl.sh[0].xyz + (_1756.Ibl.sh[1].xyz * _3426.y)) + (_1756.Ibl.sh[2].xyz * _3426.z)) + (_1756.Ibl.sh[3].xyz * _3426.x)) + (_1756.Ibl.sh[4].xyz * (_3426.x * _3426.y))) + (_1756.Ibl.sh[5].xyz * (_3426.y * _3426.z))) + (_1756.Ibl.sh[6].xyz * (((3.0 * _3426.z) * _3426.z) - 1.0))) + (_1756.Ibl.sh[7].xyz * (_3426.x * _3426.z))) + (_1756.Ibl.sh[8].xyz * ((_3426.x * _3426.x) - (_3426.y * _3426.y)));
    vec3 _8200;
    do
    {
        uvec2 _4524 = uvec2(textureSize(ProbeAtlas, 0));
        uint _4554 = _4524.x / 3u;
        if (_4554 == 0u)
        {
            _8200 = vec3(0.0);
            break;
        }
        vec3 _4532[6] = _2206;
        float _4568 = dot(_3821, _4532[0u]);
        float _8592;
        if (_4568 > (-1000000015047466219876688855040.0))
        {
            _8592 = _4568;
        }
        else
        {
            _8592 = -1000000015047466219876688855040.0;
        }
        _4532 = _2206;
        float _11810 = dot(_3821, _4532[1u]);
        float _11814;
        uint _11815;
        if (_11810 > _8592)
        {
            _11814 = _11810;
            _11815 = 1u;
        }
        else
        {
            _11814 = _8592;
            _11815 = 0u;
        }
        _4532 = _2206;
        float _11827 = dot(_3821, _4532[2u]);
        float _11831;
        uint _11832;
        if (_11827 > _11814)
        {
            _11831 = _11827;
            _11832 = 2u;
        }
        else
        {
            _11831 = _11814;
            _11832 = _11815;
        }
        _4532 = _2206;
        float _11844 = dot(_3821, _4532[3u]);
        float _11848;
        uint _11849;
        if (_11844 > _11831)
        {
            _11848 = _11844;
            _11849 = 3u;
        }
        else
        {
            _11848 = _11831;
            _11849 = _11832;
        }
        _4532 = _2206;
        float _11861 = dot(_3821, _4532[4u]);
        float _11865;
        uint _11866;
        if (_11861 > _11848)
        {
            _11865 = _11861;
            _11866 = 4u;
        }
        else
        {
            _11865 = _11848;
            _11866 = _11849;
        }
        _4532 = _2206;
        uint _11883;
        if (dot(_3821, _4532[5u]) > _11865)
        {
            _11883 = 5u;
        }
        else
        {
            _11883 = _11866;
        }
        float _4591 = dot(_3821, _2206[_11883]);
        _8200 = texelFetch(ProbeAtlas, ivec3(int(((_11883 % 3u) * _4554) + uint(clamp(0.5 + (0.5 * ((_4591 > 9.9999999392252902907785028219223e-09) ? (dot(_3821, cross(_2206[_11883], _2228[_11883])) / _4591) : 0.0)), 0.0, 0.999989986419677734375) * float(_4554))), int(((_11883 / 3u) * _4554) + uint(clamp(0.5 - (0.5 * ((_4591 > 9.9999999392252902907785028219223e-09) ? (dot(_3821, _2228[_11883]) / _4591) : 0.0)), 0.0, 0.999989986419677734375) * float(_4554))), 0).xy, 0).xyz * clamp(1.0 - _3740, 0.0, 1.0);
        break;
    } while(false);
    vec3 _8304;
    if (_1503.Globals.hasSun != 0u)
    {
        vec3 _8201;
        do
        {
            float _4906 = clamp(dot(_8193, -_1513.SunLight.direction), 0.0, 1.0);
            if (_4906 <= 0.0)
            {
                _8201 = vec3(0.0);
                break;
            }
            vec3 _4915 = normalize(_3733 - _1513.SunLight.direction);
            float _4921 = max(dot(_8193, _3733), 9.9999997473787516355514526367188e-05);
            float _4926 = clamp(dot(_8193, _4915), 0.0, 1.0);
            vec3 _4937 = mix(vec3(0.039999999105930328369140625), _8195, vec3(i_material.x));
            float _4981 = clamp(1.0 - clamp(dot(_3733, _4915), 0.0, 1.0), 0.0, 1.0);
            float _4984 = _4981 * _4981;
            vec3 _4995 = _4937 + ((vec3(1.0) - _4937) * ((_4984 * _4984) * _4981));
            float _5003 = max(_3740, 0.04500000178813934326171875);
            float _5006 = _5003 * _5003;
            float _5009 = _5006 * _5006;
            float _5017 = max(((_4926 * _4926) * (_5009 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
            float _5031 = max(_3740, 0.04500000178813934326171875);
            float _5038 = ((_5031 * _5031) * _5031) * _5031;
            _8201 = ((((((vec3(1.0) - _4995) * (1.0 - i_material.x)) * _8195) * vec3(0.3183098733425140380859375)) + (_4995 * ((_5009 / ((3.1415927410125732421875 * _5017) * _5017)) * (0.5 / max((_4906 * sqrt(((_4921 * _4921) * (1.0 - _5038)) + _5038)) + (_4921 * sqrt(((_4906 * _4906) * (1.0 - _5038)) + _5038)), 9.9999997473787516355514526367188e-06))))) * (_1513.SunLight.color * _1513.SunLight.intensity)) * _4906;
            break;
        } while(false);
        float _8254;
        do
        {
            uint _8202;
            _8202 = 0u;
            uint _5096;
            for (; (_8202 < _710.Csm.cascadeCount) && (i_viewDepth > _710.Csm.cascades[_8202].splitFar); _8202 = _5096)
            {
                _5096 = _8202 + uint(1);
            }
            if (_8202 >= _710.Csm.cascadeCount)
            {
                _8254 = 1.0;
                break;
            }
            float _8222;
            do
            {
                vec4 _5230 = vec4(i_worldPos + (_8193 * (_710.Csm.normalBias * _710.Csm.cascades[_8202].texelWorldSize)), 1.0) * _710.Csm.cascades[_8202].viewProj;
                vec3 _5171 = _5230.xyz;
                if (any(greaterThan(abs(_5230.xy), vec2(1.0))) || (_5171.z > 1.0))
                {
                    _8222 = 1.0;
                    break;
                }
                float _5250 = _5171.z - (_710.Csm.depthBias / _710.Csm.cascades[_8202].depthRange);
                vec2 _5263 = vec2((_5171.x * 0.5) + 0.5, 0.5 - (_5171.y * 0.5)) * _710.Csm.shadowMapSize;
                int _5266 = int(_710.Csm.shadowMapSize) - 1;
                vec2 _5269 = _5263 - vec2(0.5);
                float _8213;
                if (_710.Csm.pcfTaps >= 9u)
                {
                    vec2 _5277 = floor(_5263);
                    vec2 _5179 = _5269 - _5277;
                    float _5180[3] = float[]((0.5 * (0.5 - _5179.x)) * (0.5 - _5179.x), 0.75 - (_5179.x * _5179.x), (0.5 * (0.5 + _5179.x)) * (0.5 + _5179.x));
                    float _5181[3] = float[]((0.5 * (0.5 - _5179.y)) * (0.5 - _5179.y), 0.75 - (_5179.y * _5179.y), (0.5 * (0.5 + _5179.y)) * (0.5 + _5179.y));
                    ivec2 _5347 = clamp(ivec2(_5277) + ivec2(-1), ivec2(0), ivec2(_5266));
                    float _8218;
                    do
                    {
                        if (_8202 == 0u)
                        {
                            _8218 = texelFetch(CsmMap0, ivec3(_5347, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 1u)
                        {
                            _8218 = texelFetch(CsmMap1, ivec3(_5347, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 2u)
                        {
                            _8218 = texelFetch(CsmMap2, ivec3(_5347, 0).xy, 0).x;
                            break;
                        }
                        _8218 = texelFetch(CsmMap3, ivec3(_5347, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _10898 = clamp(ivec2(_5277) + ivec2(0, -1), ivec2(0), ivec2(_5266));
                    float _10959;
                    do
                    {
                        if (_8202 == 0u)
                        {
                            _10959 = texelFetch(CsmMap0, ivec3(_10898, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 1u)
                        {
                            _10959 = texelFetch(CsmMap1, ivec3(_10898, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 2u)
                        {
                            _10959 = texelFetch(CsmMap2, ivec3(_10898, 0).xy, 0).x;
                            break;
                        }
                        _10959 = texelFetch(CsmMap3, ivec3(_10898, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _10978 = clamp(ivec2(_5277) + ivec2(1, -1), ivec2(0), ivec2(_5266));
                    float _11039;
                    do
                    {
                        if (_8202 == 0u)
                        {
                            _11039 = texelFetch(CsmMap0, ivec3(_10978, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 1u)
                        {
                            _11039 = texelFetch(CsmMap1, ivec3(_10978, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 2u)
                        {
                            _11039 = texelFetch(CsmMap2, ivec3(_10978, 0).xy, 0).x;
                            break;
                        }
                        _11039 = texelFetch(CsmMap3, ivec3(_10978, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11062 = clamp(ivec2(_5277) + ivec2(-1, 0), ivec2(0), ivec2(_5266));
                    float _11123;
                    do
                    {
                        if (_8202 == 0u)
                        {
                            _11123 = texelFetch(CsmMap0, ivec3(_11062, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 1u)
                        {
                            _11123 = texelFetch(CsmMap1, ivec3(_11062, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 2u)
                        {
                            _11123 = texelFetch(CsmMap2, ivec3(_11062, 0).xy, 0).x;
                            break;
                        }
                        _11123 = texelFetch(CsmMap3, ivec3(_11062, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11140 = clamp(ivec2(_5277), ivec2(0), ivec2(_5266));
                    float _11201;
                    do
                    {
                        if (_8202 == 0u)
                        {
                            _11201 = texelFetch(CsmMap0, ivec3(_11140, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 1u)
                        {
                            _11201 = texelFetch(CsmMap1, ivec3(_11140, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 2u)
                        {
                            _11201 = texelFetch(CsmMap2, ivec3(_11140, 0).xy, 0).x;
                            break;
                        }
                        _11201 = texelFetch(CsmMap3, ivec3(_11140, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11218 = clamp(ivec2(_5277) + ivec2(1, 0), ivec2(0), ivec2(_5266));
                    float _11279;
                    do
                    {
                        if (_8202 == 0u)
                        {
                            _11279 = texelFetch(CsmMap0, ivec3(_11218, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 1u)
                        {
                            _11279 = texelFetch(CsmMap1, ivec3(_11218, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 2u)
                        {
                            _11279 = texelFetch(CsmMap2, ivec3(_11218, 0).xy, 0).x;
                            break;
                        }
                        _11279 = texelFetch(CsmMap3, ivec3(_11218, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11305 = clamp(ivec2(_5277) + ivec2(-1, 1), ivec2(0), ivec2(_5266));
                    float _11366;
                    do
                    {
                        if (_8202 == 0u)
                        {
                            _11366 = texelFetch(CsmMap0, ivec3(_11305, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 1u)
                        {
                            _11366 = texelFetch(CsmMap1, ivec3(_11305, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 2u)
                        {
                            _11366 = texelFetch(CsmMap2, ivec3(_11305, 0).xy, 0).x;
                            break;
                        }
                        _11366 = texelFetch(CsmMap3, ivec3(_11305, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11383 = clamp(ivec2(_5277) + ivec2(0, 1), ivec2(0), ivec2(_5266));
                    float _11444;
                    do
                    {
                        if (_8202 == 0u)
                        {
                            _11444 = texelFetch(CsmMap0, ivec3(_11383, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 1u)
                        {
                            _11444 = texelFetch(CsmMap1, ivec3(_11383, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 2u)
                        {
                            _11444 = texelFetch(CsmMap2, ivec3(_11383, 0).xy, 0).x;
                            break;
                        }
                        _11444 = texelFetch(CsmMap3, ivec3(_11383, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11461 = clamp(ivec2(_5277) + ivec2(1), ivec2(0), ivec2(_5266));
                    float _11522;
                    do
                    {
                        if (_8202 == 0u)
                        {
                            _11522 = texelFetch(CsmMap0, ivec3(_11461, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 1u)
                        {
                            _11522 = texelFetch(CsmMap1, ivec3(_11461, 0).xy, 0).x;
                            break;
                        }
                        if (_8202 == 2u)
                        {
                            _11522 = texelFetch(CsmMap2, ivec3(_11461, 0).xy, 0).x;
                            break;
                        }
                        _11522 = texelFetch(CsmMap3, ivec3(_11461, 0).xy, 0).x;
                        break;
                    } while(false);
                    float _11526 = (((((((((_5180[0] * _5181[0]) * float(_5250 <= _8218)) + ((_5180[1] * _5181[0]) * float(_5250 <= _10959))) + ((_5180[2] * _5181[0]) * float(_5250 <= _11039))) + ((_5180[0] * _5181[1]) * float(_5250 <= _11123))) + ((_5180[1] * _5181[1]) * float(_5250 <= _11201))) + ((_5180[2] * _5181[1]) * float(_5250 <= _11279))) + ((_5180[0] * _5181[2]) * float(_5250 <= _11366))) + ((_5180[1] * _5181[2]) * float(_5250 <= _11444))) + ((_5180[2] * _5181[2]) * float(_5250 <= _11522));
                    _8213 = _11526;
                }
                else
                {
                    float _8215;
                    if (_710.Csm.pcfTaps >= 4u)
                    {
                        vec2 _5378 = floor(_5269);
                        vec2 _5188 = _5269 - _5378;
                        ivec2 _5400 = clamp(ivec2(_5378), ivec2(0), ivec2(_5266));
                        float _8207;
                        do
                        {
                            if (_8202 == 0u)
                            {
                                _8207 = texelFetch(CsmMap0, ivec3(_5400, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 1u)
                            {
                                _8207 = texelFetch(CsmMap1, ivec3(_5400, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 2u)
                            {
                                _8207 = texelFetch(CsmMap2, ivec3(_5400, 0).xy, 0).x;
                                break;
                            }
                            _8207 = texelFetch(CsmMap3, ivec3(_5400, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11542 = clamp(ivec2(_5378) + ivec2(1, 0), ivec2(0), ivec2(_5266));
                        float _11613;
                        do
                        {
                            if (_8202 == 0u)
                            {
                                _11613 = texelFetch(CsmMap0, ivec3(_11542, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 1u)
                            {
                                _11613 = texelFetch(CsmMap1, ivec3(_11542, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 2u)
                            {
                                _11613 = texelFetch(CsmMap2, ivec3(_11542, 0).xy, 0).x;
                                break;
                            }
                            _11613 = texelFetch(CsmMap3, ivec3(_11542, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11634 = clamp(ivec2(_5378) + ivec2(0, 1), ivec2(0), ivec2(_5266));
                        float _11705;
                        do
                        {
                            if (_8202 == 0u)
                            {
                                _11705 = texelFetch(CsmMap0, ivec3(_11634, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 1u)
                            {
                                _11705 = texelFetch(CsmMap1, ivec3(_11634, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 2u)
                            {
                                _11705 = texelFetch(CsmMap2, ivec3(_11634, 0).xy, 0).x;
                                break;
                            }
                            _11705 = texelFetch(CsmMap3, ivec3(_11634, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11720 = clamp(ivec2(_5378) + ivec2(1), ivec2(0), ivec2(_5266));
                        float _11791;
                        do
                        {
                            if (_8202 == 0u)
                            {
                                _11791 = texelFetch(CsmMap0, ivec3(_11720, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 1u)
                            {
                                _11791 = texelFetch(CsmMap1, ivec3(_11720, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 2u)
                            {
                                _11791 = texelFetch(CsmMap2, ivec3(_11720, 0).xy, 0).x;
                                break;
                            }
                            _11791 = texelFetch(CsmMap3, ivec3(_11720, 0).xy, 0).x;
                            break;
                        } while(false);
                        _8215 = (((((1.0 - _5188.x) * (1.0 - _5188.y)) * float(_5250 <= _8207)) + ((_5188.x * (1.0 - _5188.y)) * float(_5250 <= _11613))) + (((1.0 - _5188.x) * _5188.y) * float(_5250 <= _11705))) + ((_5188.x * _5188.y) * float(_5250 <= _11791));
                    }
                    else
                    {
                        ivec2 _5442 = clamp(ivec2(floor(_5263)), ivec2(0), ivec2(_5266));
                        float _8203;
                        do
                        {
                            if (_8202 == 0u)
                            {
                                _8203 = texelFetch(CsmMap0, ivec3(_5442, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 1u)
                            {
                                _8203 = texelFetch(CsmMap1, ivec3(_5442, 0).xy, 0).x;
                                break;
                            }
                            if (_8202 == 2u)
                            {
                                _8203 = texelFetch(CsmMap2, ivec3(_5442, 0).xy, 0).x;
                                break;
                            }
                            _8203 = texelFetch(CsmMap3, ivec3(_5442, 0).xy, 0).x;
                            break;
                        } while(false);
                        _8215 = float(_5250 <= _8203);
                    }
                    _8213 = _8215;
                }
                _8222 = _8213;
                break;
            } while(false);
            float _5129 = _710.Csm.blendFraction * (_710.Csm.cascades[_8202].splitFar - _710.Csm.cascades[_8202].splitNear);
            float _8253;
            if ((((_8202 + 1u) < _710.Csm.cascadeCount) && (_5129 > 0.0)) && (i_viewDepth > (_710.Csm.cascades[_8202].splitFar - _5129)))
            {
                uint _5157 = _8202 + 1u;
                float _8252;
                do
                {
                    vec4 _5730 = vec4(i_worldPos + (_8193 * (_710.Csm.normalBias * _710.Csm.cascades[_5157].texelWorldSize)), 1.0) * _710.Csm.cascades[_5157].viewProj;
                    vec3 _5671 = _5730.xyz;
                    if (any(greaterThan(abs(_5730.xy), vec2(1.0))) || (_5671.z > 1.0))
                    {
                        _8252 = 1.0;
                        break;
                    }
                    float _5750 = _5671.z - (_710.Csm.depthBias / _710.Csm.cascades[_5157].depthRange);
                    vec2 _5763 = vec2((_5671.x * 0.5) + 0.5, 0.5 - (_5671.y * 0.5)) * _710.Csm.shadowMapSize;
                    int _5766 = int(_710.Csm.shadowMapSize) - 1;
                    vec2 _5769 = _5763 - vec2(0.5);
                    float _8243;
                    if (_710.Csm.pcfTaps >= 9u)
                    {
                        vec2 _5777 = floor(_5763);
                        vec2 _5679 = _5769 - _5777;
                        float _5680[3] = float[]((0.5 * (0.5 - _5679.x)) * (0.5 - _5679.x), 0.75 - (_5679.x * _5679.x), (0.5 * (0.5 + _5679.x)) * (0.5 + _5679.x));
                        float _5681[3] = float[]((0.5 * (0.5 - _5679.y)) * (0.5 - _5679.y), 0.75 - (_5679.y * _5679.y), (0.5 * (0.5 + _5679.y)) * (0.5 + _5679.y));
                        ivec2 _5847 = clamp(ivec2(_5777) + ivec2(-1), ivec2(0), ivec2(_5766));
                        float _8248;
                        do
                        {
                            if (_5157 == 0u)
                            {
                                _8248 = texelFetch(CsmMap0, ivec3(_5847, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 1u)
                            {
                                _8248 = texelFetch(CsmMap1, ivec3(_5847, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 2u)
                            {
                                _8248 = texelFetch(CsmMap2, ivec3(_5847, 0).xy, 0).x;
                                break;
                            }
                            _8248 = texelFetch(CsmMap3, ivec3(_5847, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _9983 = clamp(ivec2(_5777) + ivec2(0, -1), ivec2(0), ivec2(_5766));
                        float _10044;
                        do
                        {
                            if (_5157 == 0u)
                            {
                                _10044 = texelFetch(CsmMap0, ivec3(_9983, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 1u)
                            {
                                _10044 = texelFetch(CsmMap1, ivec3(_9983, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 2u)
                            {
                                _10044 = texelFetch(CsmMap2, ivec3(_9983, 0).xy, 0).x;
                                break;
                            }
                            _10044 = texelFetch(CsmMap3, ivec3(_9983, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10063 = clamp(ivec2(_5777) + ivec2(1, -1), ivec2(0), ivec2(_5766));
                        float _10124;
                        do
                        {
                            if (_5157 == 0u)
                            {
                                _10124 = texelFetch(CsmMap0, ivec3(_10063, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 1u)
                            {
                                _10124 = texelFetch(CsmMap1, ivec3(_10063, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 2u)
                            {
                                _10124 = texelFetch(CsmMap2, ivec3(_10063, 0).xy, 0).x;
                                break;
                            }
                            _10124 = texelFetch(CsmMap3, ivec3(_10063, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10147 = clamp(ivec2(_5777) + ivec2(-1, 0), ivec2(0), ivec2(_5766));
                        float _10208;
                        do
                        {
                            if (_5157 == 0u)
                            {
                                _10208 = texelFetch(CsmMap0, ivec3(_10147, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 1u)
                            {
                                _10208 = texelFetch(CsmMap1, ivec3(_10147, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 2u)
                            {
                                _10208 = texelFetch(CsmMap2, ivec3(_10147, 0).xy, 0).x;
                                break;
                            }
                            _10208 = texelFetch(CsmMap3, ivec3(_10147, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10225 = clamp(ivec2(_5777), ivec2(0), ivec2(_5766));
                        float _10286;
                        do
                        {
                            if (_5157 == 0u)
                            {
                                _10286 = texelFetch(CsmMap0, ivec3(_10225, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 1u)
                            {
                                _10286 = texelFetch(CsmMap1, ivec3(_10225, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 2u)
                            {
                                _10286 = texelFetch(CsmMap2, ivec3(_10225, 0).xy, 0).x;
                                break;
                            }
                            _10286 = texelFetch(CsmMap3, ivec3(_10225, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10303 = clamp(ivec2(_5777) + ivec2(1, 0), ivec2(0), ivec2(_5766));
                        float _10364;
                        do
                        {
                            if (_5157 == 0u)
                            {
                                _10364 = texelFetch(CsmMap0, ivec3(_10303, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 1u)
                            {
                                _10364 = texelFetch(CsmMap1, ivec3(_10303, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 2u)
                            {
                                _10364 = texelFetch(CsmMap2, ivec3(_10303, 0).xy, 0).x;
                                break;
                            }
                            _10364 = texelFetch(CsmMap3, ivec3(_10303, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10390 = clamp(ivec2(_5777) + ivec2(-1, 1), ivec2(0), ivec2(_5766));
                        float _10451;
                        do
                        {
                            if (_5157 == 0u)
                            {
                                _10451 = texelFetch(CsmMap0, ivec3(_10390, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 1u)
                            {
                                _10451 = texelFetch(CsmMap1, ivec3(_10390, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 2u)
                            {
                                _10451 = texelFetch(CsmMap2, ivec3(_10390, 0).xy, 0).x;
                                break;
                            }
                            _10451 = texelFetch(CsmMap3, ivec3(_10390, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10468 = clamp(ivec2(_5777) + ivec2(0, 1), ivec2(0), ivec2(_5766));
                        float _10529;
                        do
                        {
                            if (_5157 == 0u)
                            {
                                _10529 = texelFetch(CsmMap0, ivec3(_10468, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 1u)
                            {
                                _10529 = texelFetch(CsmMap1, ivec3(_10468, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 2u)
                            {
                                _10529 = texelFetch(CsmMap2, ivec3(_10468, 0).xy, 0).x;
                                break;
                            }
                            _10529 = texelFetch(CsmMap3, ivec3(_10468, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10546 = clamp(ivec2(_5777) + ivec2(1), ivec2(0), ivec2(_5766));
                        float _10607;
                        do
                        {
                            if (_5157 == 0u)
                            {
                                _10607 = texelFetch(CsmMap0, ivec3(_10546, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 1u)
                            {
                                _10607 = texelFetch(CsmMap1, ivec3(_10546, 0).xy, 0).x;
                                break;
                            }
                            if (_5157 == 2u)
                            {
                                _10607 = texelFetch(CsmMap2, ivec3(_10546, 0).xy, 0).x;
                                break;
                            }
                            _10607 = texelFetch(CsmMap3, ivec3(_10546, 0).xy, 0).x;
                            break;
                        } while(false);
                        float _10611 = (((((((((_5680[0] * _5681[0]) * float(_5750 <= _8248)) + ((_5680[1] * _5681[0]) * float(_5750 <= _10044))) + ((_5680[2] * _5681[0]) * float(_5750 <= _10124))) + ((_5680[0] * _5681[1]) * float(_5750 <= _10208))) + ((_5680[1] * _5681[1]) * float(_5750 <= _10286))) + ((_5680[2] * _5681[1]) * float(_5750 <= _10364))) + ((_5680[0] * _5681[2]) * float(_5750 <= _10451))) + ((_5680[1] * _5681[2]) * float(_5750 <= _10529))) + ((_5680[2] * _5681[2]) * float(_5750 <= _10607));
                        _8243 = _10611;
                    }
                    else
                    {
                        float _8245;
                        if (_710.Csm.pcfTaps >= 4u)
                        {
                            vec2 _5878 = floor(_5769);
                            vec2 _5688 = _5769 - _5878;
                            ivec2 _5900 = clamp(ivec2(_5878), ivec2(0), ivec2(_5766));
                            float _8237;
                            do
                            {
                                if (_5157 == 0u)
                                {
                                    _8237 = texelFetch(CsmMap0, ivec3(_5900, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 1u)
                                {
                                    _8237 = texelFetch(CsmMap1, ivec3(_5900, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 2u)
                                {
                                    _8237 = texelFetch(CsmMap2, ivec3(_5900, 0).xy, 0).x;
                                    break;
                                }
                                _8237 = texelFetch(CsmMap3, ivec3(_5900, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10627 = clamp(ivec2(_5878) + ivec2(1, 0), ivec2(0), ivec2(_5766));
                            float _10698;
                            do
                            {
                                if (_5157 == 0u)
                                {
                                    _10698 = texelFetch(CsmMap0, ivec3(_10627, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 1u)
                                {
                                    _10698 = texelFetch(CsmMap1, ivec3(_10627, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 2u)
                                {
                                    _10698 = texelFetch(CsmMap2, ivec3(_10627, 0).xy, 0).x;
                                    break;
                                }
                                _10698 = texelFetch(CsmMap3, ivec3(_10627, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10719 = clamp(ivec2(_5878) + ivec2(0, 1), ivec2(0), ivec2(_5766));
                            float _10790;
                            do
                            {
                                if (_5157 == 0u)
                                {
                                    _10790 = texelFetch(CsmMap0, ivec3(_10719, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 1u)
                                {
                                    _10790 = texelFetch(CsmMap1, ivec3(_10719, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 2u)
                                {
                                    _10790 = texelFetch(CsmMap2, ivec3(_10719, 0).xy, 0).x;
                                    break;
                                }
                                _10790 = texelFetch(CsmMap3, ivec3(_10719, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10805 = clamp(ivec2(_5878) + ivec2(1), ivec2(0), ivec2(_5766));
                            float _10876;
                            do
                            {
                                if (_5157 == 0u)
                                {
                                    _10876 = texelFetch(CsmMap0, ivec3(_10805, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 1u)
                                {
                                    _10876 = texelFetch(CsmMap1, ivec3(_10805, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 2u)
                                {
                                    _10876 = texelFetch(CsmMap2, ivec3(_10805, 0).xy, 0).x;
                                    break;
                                }
                                _10876 = texelFetch(CsmMap3, ivec3(_10805, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8245 = (((((1.0 - _5688.x) * (1.0 - _5688.y)) * float(_5750 <= _8237)) + ((_5688.x * (1.0 - _5688.y)) * float(_5750 <= _10698))) + (((1.0 - _5688.x) * _5688.y) * float(_5750 <= _10790))) + ((_5688.x * _5688.y) * float(_5750 <= _10876));
                        }
                        else
                        {
                            ivec2 _5942 = clamp(ivec2(floor(_5763)), ivec2(0), ivec2(_5766));
                            float _8233;
                            do
                            {
                                if (_5157 == 0u)
                                {
                                    _8233 = texelFetch(CsmMap0, ivec3(_5942, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 1u)
                                {
                                    _8233 = texelFetch(CsmMap1, ivec3(_5942, 0).xy, 0).x;
                                    break;
                                }
                                if (_5157 == 2u)
                                {
                                    _8233 = texelFetch(CsmMap2, ivec3(_5942, 0).xy, 0).x;
                                    break;
                                }
                                _8233 = texelFetch(CsmMap3, ivec3(_5942, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8245 = float(_5750 <= _8233);
                        }
                        _8243 = _8245;
                    }
                    _8252 = _8243;
                    break;
                } while(false);
                _8253 = mix(_8222, _8252, clamp((i_viewDepth - (_710.Csm.cascades[_8202].splitFar - _5129)) / _5129, 0.0, 1.0));
            }
            else
            {
                _8253 = _8222;
            }
            _8254 = _8253;
            break;
        } while(false);
        _8304 = _8201 * ((i_material.z > 0.5) ? _8254 : 1.0);
    }
    else
    {
        _8304 = vec3(0.0);
    }
    uvec3 _6171 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1556.ClusterGridData.tileSizePx)), uvec2(_1556.ClusterGridData.gridX - 1u, _1556.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1556.ClusterGridData.zNear)) * _1556.ClusterGridData.sliceScale) + _1556.ClusterGridData.sliceBias), 0.0, float(_1556.ClusterGridData.gridZ - 1u))));
    uint _6237 = (_6171.x + (_6171.y * _1556.ClusterGridData.gridX)) + ((_6171.z * _1556.ClusterGridData.gridX) * _1556.ClusterGridData.gridY);
    vec3 _8303;
    _8303 = _8304;
    mat4 _7944[6];
    mat4 _7963[6];
    vec3 _8597;
    float _8675;
    float _8693;
    float _8440;
    float _8514;
    for (uint _8302 = 0u; _8302 < LightGrid_1._data[_6237].count; _8514 = _8693, _8440 = _8675, _8303 = _8597, _8302++)
    {
        uint _4773 = LightGrid_1._data[_6237].offset + _8302;
        if (LightIndexList_1._data[_4773] < _1556.ClusterGridData.numPointLights)
        {
            vec3 _6252 = PointLightsBuffer_1._data[LightIndexList_1._data[_4773]].position - i_worldPos;
            float _6254 = length(_6252);
            vec3 _6259 = _6252 / vec3(max(_6254, 9.9999997473787516355514526367188e-05));
            float _6281 = _6254 / PointLightsBuffer_1._data[LightIndexList_1._data[_4773]].radius;
            float _6284 = _6281 * _6281;
            float _6289 = clamp(1.0 - (_6284 * _6284), 0.0, 1.0);
            vec3 _8494;
            do
            {
                float _6324 = clamp(dot(_8193, _6259), 0.0, 1.0);
                if (_6324 <= 0.0)
                {
                    _8494 = vec3(0.0);
                    break;
                }
                vec3 _6333 = normalize(_3733 + _6259);
                float _6339 = max(dot(_8193, _3733), 9.9999997473787516355514526367188e-05);
                float _6344 = clamp(dot(_8193, _6333), 0.0, 1.0);
                vec3 _6355 = mix(vec3(0.039999999105930328369140625), _8195, vec3(i_material.x));
                float _6399 = clamp(1.0 - clamp(dot(_3733, _6333), 0.0, 1.0), 0.0, 1.0);
                float _6402 = _6399 * _6399;
                vec3 _6413 = _6355 + ((vec3(1.0) - _6355) * ((_6402 * _6402) * _6399));
                float _6421 = max(_3740, 0.04500000178813934326171875);
                float _6424 = _6421 * _6421;
                float _6427 = _6424 * _6424;
                float _6435 = max(((_6344 * _6344) * (_6427 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6449 = max(_3740, 0.04500000178813934326171875);
                float _6456 = ((_6449 * _6449) * _6449) * _6449;
                _8494 = ((((((vec3(1.0) - _6413) * (1.0 - i_material.x)) * _8195) * vec3(0.3183098733425140380859375)) + (_6413 * ((_6427 / ((3.1415927410125732421875 * _6435) * _6435)) * (0.5 / max((_6324 * sqrt(((_6339 * _6339) * (1.0 - _6456)) + _6456)) + (_6339 * sqrt(((_6324 * _6324) * (1.0 - _6456)) + _6456)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_4773]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_4773]].intensity) * ((_6289 * _6289) / max(_6254 * _6254, 9.9999997473787516355514526367188e-05)))) * _6324;
                break;
            } while(false);
            float _8510;
            do
            {
                uint _8495;
                _8495 = 0u;
                bool _8508;
                float _8511;
                SPIRV_CROSS_LOOP
                for (;;)
                {
                    if (_8495 < _1191.pointShadowCount)
                    {
                        if (uint(_1191.PointShadows[_8495].posType.w) != 0u)
                        {
                            uint _6529 = _8495 + uint(1);
                            _8495 = _6529;
                            continue;
                        }
                        vec3 _6515 = _1191.PointShadows[_8495].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_4773]].position;
                        if (dot(_6515, _6515) > 9.9999999392252902907785028219223e-09)
                        {
                            uint _6529 = _8495 + uint(1);
                            _8495 = _6529;
                            continue;
                        }
                        float _8507;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _8507 = 1.0;
                                break;
                            }
                            vec4 _7961 = _1191.PointShadows[_8495].posType;
                            vec4 _7962 = _1191.PointShadows[_8495].params;
                            _7963[0] = spvWorkaroundRowMajor(_1191.PointShadows[_8495].vp[0u]);
                            _7963[1] = spvWorkaroundRowMajor(_1191.PointShadows[_8495].vp[1u]);
                            _7963[2] = spvWorkaroundRowMajor(_1191.PointShadows[_8495].vp[2u]);
                            _7963[3] = spvWorkaroundRowMajor(_1191.PointShadows[_8495].vp[3u]);
                            _7963[4] = spvWorkaroundRowMajor(_1191.PointShadows[_8495].vp[4u]);
                            _7963[5] = spvWorkaroundRowMajor(_1191.PointShadows[_8495].vp[5u]);
                            vec3 _6600 = i_worldPos + (_8193 * (0.00999999977648258209228515625 + (0.00200000009499490261077880859375 * length(i_worldPos - _1191.PointShadows[_8495].posType.xyz))));
                            vec3 _6605 = _6600 - _1191.PointShadows[_8495].posType.xyz;
                            vec3 _6540 = _6605;
                            uint _8496;
                            if (_7961.w < 0.5)
                            {
                                vec3 _6542 = abs(_6605);
                                uint _8497;
                                if ((_6542.x >= _6542.y) && (_6542.x >= _6542.z))
                                {
                                    _8497 = (_6540.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _8498;
                                    if (_6542.y >= _6542.z)
                                    {
                                        _8498 = (_6540.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _8498 = (_6540.z > 0.0) ? 4u : 5u;
                                    }
                                    _8497 = _8498;
                                }
                                _8496 = _8497;
                            }
                            else
                            {
                                _8496 = 0u;
                            }
                            if (_8496 >= uint(_7962.y))
                            {
                                _8507 = 1.0;
                                break;
                            }
                            vec4 _6543 = vec4(_6600, 1.0) * _7963[_8496];
                            if (_6543.w <= _7962.x)
                            {
                                _8507 = 1.0;
                                break;
                            }
                            float _6674 = _6543.x / _6543.w;
                            float _6679 = _6543.y / _6543.w;
                            if ((_7961.w >= 0.5) && ((abs(_6674) > 1.0) || (abs(_6679) > 1.0)))
                            {
                                _8507 = 1.0;
                                break;
                            }
                            int _6699 = int(_7962.z);
                            int _6711 = clamp(int(roundEven((((clamp(_6674, -1.0, 1.0) * 0.5) + 0.5) * float(_6699)) - 0.5)), 0, _6699 - 1);
                            int _6723 = clamp(int(roundEven(((0.5 - (clamp(_6679, -1.0, 1.0) * 0.5)) * float(_6699)) - 0.5)), 0, _6699 - 1);
                            int _6727 = int(_8496) * _6699;
                            int _6731 = (_6727 + _6699) - 1;
                            float _6736 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _6543.w);
                            int _6752 = clamp(_6711 + (-1), 0, _6699 - 1);
                            int _6764 = clamp(clamp(_6723 + (-1), 0, _6699 - 1) + _6727, _6727, _6731);
                            float _8503;
                            do
                            {
                                if (_8495 == 0u)
                                {
                                    _8503 = texelFetch(PointShadowMap0, ivec3(_6752, _6764, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 1u)
                                {
                                    _8503 = texelFetch(PointShadowMap1, ivec3(_6752, _6764, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 2u)
                                {
                                    _8503 = texelFetch(PointShadowMap2, ivec3(_6752, _6764, 0).xy, 0).x;
                                    break;
                                }
                                _8503 = texelFetch(PointShadowMap3, ivec3(_6752, _6764, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9357 = clamp(_6711, 0, _6699 - 1);
                            int _9362 = clamp(clamp(_6723 + (-1), 0, _6699 - 1) + _6727, _6727, _6731);
                            float _9419;
                            do
                            {
                                if (_8495 == 0u)
                                {
                                    _9419 = texelFetch(PointShadowMap0, ivec3(_9357, _9362, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 1u)
                                {
                                    _9419 = texelFetch(PointShadowMap1, ivec3(_9357, _9362, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 2u)
                                {
                                    _9419 = texelFetch(PointShadowMap2, ivec3(_9357, _9362, 0).xy, 0).x;
                                    break;
                                }
                                _9419 = texelFetch(PointShadowMap3, ivec3(_9357, _9362, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9434 = clamp(_6711 + 1, 0, _6699 - 1);
                            int _9439 = clamp(clamp(_6723 + (-1), 0, _6699 - 1) + _6727, _6727, _6731);
                            float _9496;
                            do
                            {
                                if (_8495 == 0u)
                                {
                                    _9496 = texelFetch(PointShadowMap0, ivec3(_9434, _9439, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 1u)
                                {
                                    _9496 = texelFetch(PointShadowMap1, ivec3(_9434, _9439, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 2u)
                                {
                                    _9496 = texelFetch(PointShadowMap2, ivec3(_9434, _9439, 0).xy, 0).x;
                                    break;
                                }
                                _9496 = texelFetch(PointShadowMap3, ivec3(_9434, _9439, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9515 = clamp(_6711 + (-1), 0, _6699 - 1);
                            int _9520 = clamp(clamp(_6723, 0, _6699 - 1) + _6727, _6727, _6731);
                            float _9577;
                            do
                            {
                                if (_8495 == 0u)
                                {
                                    _9577 = texelFetch(PointShadowMap0, ivec3(_9515, _9520, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 1u)
                                {
                                    _9577 = texelFetch(PointShadowMap1, ivec3(_9515, _9520, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 2u)
                                {
                                    _9577 = texelFetch(PointShadowMap2, ivec3(_9515, _9520, 0).xy, 0).x;
                                    break;
                                }
                                _9577 = texelFetch(PointShadowMap3, ivec3(_9515, _9520, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9590 = clamp(_6711, 0, _6699 - 1);
                            int _9595 = clamp(clamp(_6723, 0, _6699 - 1) + _6727, _6727, _6731);
                            float _9652;
                            do
                            {
                                if (_8495 == 0u)
                                {
                                    _9652 = texelFetch(PointShadowMap0, ivec3(_9590, _9595, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 1u)
                                {
                                    _9652 = texelFetch(PointShadowMap1, ivec3(_9590, _9595, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 2u)
                                {
                                    _9652 = texelFetch(PointShadowMap2, ivec3(_9590, _9595, 0).xy, 0).x;
                                    break;
                                }
                                _9652 = texelFetch(PointShadowMap3, ivec3(_9590, _9595, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9665 = clamp(_6711 + 1, 0, _6699 - 1);
                            int _9670 = clamp(clamp(_6723, 0, _6699 - 1) + _6727, _6727, _6731);
                            float _9727;
                            do
                            {
                                if (_8495 == 0u)
                                {
                                    _9727 = texelFetch(PointShadowMap0, ivec3(_9665, _9670, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 1u)
                                {
                                    _9727 = texelFetch(PointShadowMap1, ivec3(_9665, _9670, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 2u)
                                {
                                    _9727 = texelFetch(PointShadowMap2, ivec3(_9665, _9670, 0).xy, 0).x;
                                    break;
                                }
                                _9727 = texelFetch(PointShadowMap3, ivec3(_9665, _9670, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9749 = clamp(_6711 + (-1), 0, _6699 - 1);
                            int _9754 = clamp(clamp(_6723 + 1, 0, _6699 - 1) + _6727, _6727, _6731);
                            float _9811;
                            do
                            {
                                if (_8495 == 0u)
                                {
                                    _9811 = texelFetch(PointShadowMap0, ivec3(_9749, _9754, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 1u)
                                {
                                    _9811 = texelFetch(PointShadowMap1, ivec3(_9749, _9754, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 2u)
                                {
                                    _9811 = texelFetch(PointShadowMap2, ivec3(_9749, _9754, 0).xy, 0).x;
                                    break;
                                }
                                _9811 = texelFetch(PointShadowMap3, ivec3(_9749, _9754, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9824 = clamp(_6711, 0, _6699 - 1);
                            int _9829 = clamp(clamp(_6723 + 1, 0, _6699 - 1) + _6727, _6727, _6731);
                            float _9886;
                            do
                            {
                                if (_8495 == 0u)
                                {
                                    _9886 = texelFetch(PointShadowMap0, ivec3(_9824, _9829, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 1u)
                                {
                                    _9886 = texelFetch(PointShadowMap1, ivec3(_9824, _9829, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 2u)
                                {
                                    _9886 = texelFetch(PointShadowMap2, ivec3(_9824, _9829, 0).xy, 0).x;
                                    break;
                                }
                                _9886 = texelFetch(PointShadowMap3, ivec3(_9824, _9829, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9899 = clamp(_6711 + 1, 0, _6699 - 1);
                            int _9904 = clamp(clamp(_6723 + 1, 0, _6699 - 1) + _6727, _6727, _6731);
                            float _9961;
                            do
                            {
                                if (_8495 == 0u)
                                {
                                    _9961 = texelFetch(PointShadowMap0, ivec3(_9899, _9904, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 1u)
                                {
                                    _9961 = texelFetch(PointShadowMap1, ivec3(_9899, _9904, 0).xy, 0).x;
                                    break;
                                }
                                if (_8495 == 2u)
                                {
                                    _9961 = texelFetch(PointShadowMap2, ivec3(_9899, _9904, 0).xy, 0).x;
                                    break;
                                }
                                _9961 = texelFetch(PointShadowMap3, ivec3(_9899, _9904, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8507 = ((((((((float(_8503 >= (_6543.w - _6736)) + float(_9419 >= (_6543.w - _6736))) + float(_9496 >= (_6543.w - _6736))) + float(_9577 >= (_6543.w - _6736))) + float(_9652 >= (_6543.w - _6736))) + float(_9727 >= (_6543.w - _6736))) + float(_9811 >= (_6543.w - _6736))) + float(_9886 >= (_6543.w - _6736))) + float(_9961 >= (_6543.w - _6736))) * 0.111111111938953399658203125;
                            break;
                        } while(false);
                        _8511 = _8507;
                        _8508 = true;
                        break;
                    }
                    else
                    {
                        _8511 = _8514;
                        _8508 = false;
                        break;
                    }
                }
                if (_8508)
                {
                    _8510 = _8511;
                    break;
                }
                _8510 = 1.0;
                break;
            } while(false);
            _8693 = _8510;
            _8675 = _8440;
            _8597 = _8303 + (_8494 * _8510);
        }
        else
        {
            uint _4818 = LightIndexList_1._data[_4773] - _1556.ClusterGridData.numPointLights;
            vec3 _6878 = SpotLightsBuffer_1._data[_4818].position - i_worldPos;
            float _6880 = length(_6878);
            vec3 _6885 = _6878 / vec3(max(_6880, 9.9999997473787516355514526367188e-05));
            float _6919 = _6880 / SpotLightsBuffer_1._data[_4818].radius;
            float _6922 = _6919 * _6919;
            float _6927 = clamp(1.0 - (_6922 * _6922), 0.0, 1.0);
            float _6944 = clamp((dot(-_6885, SpotLightsBuffer_1._data[_4818].direction) * SpotLightsBuffer_1._data[_4818].spotScale) + SpotLightsBuffer_1._data[_4818].spotOffset, 0.0, 1.0);
            vec3 _8420;
            do
            {
                float _6974 = clamp(dot(_8193, _6885), 0.0, 1.0);
                if (_6974 <= 0.0)
                {
                    _8420 = vec3(0.0);
                    break;
                }
                vec3 _6983 = normalize(_3733 + _6885);
                float _6989 = max(dot(_8193, _3733), 9.9999997473787516355514526367188e-05);
                float _6994 = clamp(dot(_8193, _6983), 0.0, 1.0);
                vec3 _7005 = mix(vec3(0.039999999105930328369140625), _8195, vec3(i_material.x));
                float _7049 = clamp(1.0 - clamp(dot(_3733, _6983), 0.0, 1.0), 0.0, 1.0);
                float _7052 = _7049 * _7049;
                vec3 _7063 = _7005 + ((vec3(1.0) - _7005) * ((_7052 * _7052) * _7049));
                float _7071 = max(_3740, 0.04500000178813934326171875);
                float _7074 = _7071 * _7071;
                float _7077 = _7074 * _7074;
                float _7085 = max(((_6994 * _6994) * (_7077 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _7099 = max(_3740, 0.04500000178813934326171875);
                float _7106 = ((_7099 * _7099) * _7099) * _7099;
                _8420 = ((((((vec3(1.0) - _7063) * (1.0 - i_material.x)) * _8195) * vec3(0.3183098733425140380859375)) + (_7063 * ((_7077 / ((3.1415927410125732421875 * _7085) * _7085)) * (0.5 / max((_6974 * sqrt(((_6989 * _6989) * (1.0 - _7106)) + _7106)) + (_6989 * sqrt(((_6974 * _6974) * (1.0 - _7106)) + _7106)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_4818].color * SpotLightsBuffer_1._data[_4818].intensity) * (((_6927 * _6927) / max(_6880 * _6880, 9.9999997473787516355514526367188e-05)) * (_6944 * _6944)))) * _6974;
                break;
            } while(false);
            uint _4846 = LightIndexList_1._data[_4773] - _1556.ClusterGridData.numPointLights;
            float _8436;
            do
            {
                uint _8421;
                _8421 = 0u;
                bool _8434;
                float _8437;
                SPIRV_CROSS_LOOP
                for (;;)
                {
                    if (_8421 < _1191.pointShadowCount)
                    {
                        if (uint(_1191.PointShadows[_8421].posType.w) != 1u)
                        {
                            uint _7179 = _8421 + uint(1);
                            _8421 = _7179;
                            continue;
                        }
                        vec3 _7165 = _1191.PointShadows[_8421].posType.xyz - SpotLightsBuffer_1._data[_4846].position;
                        if (dot(_7165, _7165) > 9.9999999392252902907785028219223e-09)
                        {
                            uint _7179 = _8421 + uint(1);
                            _8421 = _7179;
                            continue;
                        }
                        float _8433;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _8433 = 1.0;
                                break;
                            }
                            vec4 _7942 = _1191.PointShadows[_8421].posType;
                            vec4 _7943 = _1191.PointShadows[_8421].params;
                            _7944[0] = spvWorkaroundRowMajor(_1191.PointShadows[_8421].vp[0u]);
                            _7944[1] = spvWorkaroundRowMajor(_1191.PointShadows[_8421].vp[1u]);
                            _7944[2] = spvWorkaroundRowMajor(_1191.PointShadows[_8421].vp[2u]);
                            _7944[3] = spvWorkaroundRowMajor(_1191.PointShadows[_8421].vp[3u]);
                            _7944[4] = spvWorkaroundRowMajor(_1191.PointShadows[_8421].vp[4u]);
                            _7944[5] = spvWorkaroundRowMajor(_1191.PointShadows[_8421].vp[5u]);
                            vec3 _7250 = i_worldPos + (_8193 * (0.00999999977648258209228515625 + (0.00200000009499490261077880859375 * length(i_worldPos - _1191.PointShadows[_8421].posType.xyz))));
                            vec3 _7255 = _7250 - _1191.PointShadows[_8421].posType.xyz;
                            vec3 _7190 = _7255;
                            uint _8422;
                            if (_7942.w < 0.5)
                            {
                                vec3 _7192 = abs(_7255);
                                uint _8423;
                                if ((_7192.x >= _7192.y) && (_7192.x >= _7192.z))
                                {
                                    _8423 = (_7190.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _8424;
                                    if (_7192.y >= _7192.z)
                                    {
                                        _8424 = (_7190.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _8424 = (_7190.z > 0.0) ? 4u : 5u;
                                    }
                                    _8423 = _8424;
                                }
                                _8422 = _8423;
                            }
                            else
                            {
                                _8422 = 0u;
                            }
                            if (_8422 >= uint(_7943.y))
                            {
                                _8433 = 1.0;
                                break;
                            }
                            vec4 _7193 = vec4(_7250, 1.0) * _7944[_8422];
                            if (_7193.w <= _7943.x)
                            {
                                _8433 = 1.0;
                                break;
                            }
                            float _7324 = _7193.x / _7193.w;
                            float _7329 = _7193.y / _7193.w;
                            if ((_7942.w >= 0.5) && ((abs(_7324) > 1.0) || (abs(_7329) > 1.0)))
                            {
                                _8433 = 1.0;
                                break;
                            }
                            int _7349 = int(_7943.z);
                            int _7361 = clamp(int(roundEven((((clamp(_7324, -1.0, 1.0) * 0.5) + 0.5) * float(_7349)) - 0.5)), 0, _7349 - 1);
                            int _7373 = clamp(int(roundEven(((0.5 - (clamp(_7329, -1.0, 1.0) * 0.5)) * float(_7349)) - 0.5)), 0, _7349 - 1);
                            int _7377 = int(_8422) * _7349;
                            int _7381 = (_7377 + _7349) - 1;
                            float _7386 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _7193.w);
                            int _7402 = clamp(_7361 + (-1), 0, _7349 - 1);
                            int _7414 = clamp(clamp(_7373 + (-1), 0, _7349 - 1) + _7377, _7377, _7381);
                            float _8429;
                            do
                            {
                                if (_8421 == 0u)
                                {
                                    _8429 = texelFetch(PointShadowMap0, ivec3(_7402, _7414, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 1u)
                                {
                                    _8429 = texelFetch(PointShadowMap1, ivec3(_7402, _7414, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 2u)
                                {
                                    _8429 = texelFetch(PointShadowMap2, ivec3(_7402, _7414, 0).xy, 0).x;
                                    break;
                                }
                                _8429 = texelFetch(PointShadowMap3, ivec3(_7402, _7414, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8735 = clamp(_7361, 0, _7349 - 1);
                            int _8740 = clamp(clamp(_7373 + (-1), 0, _7349 - 1) + _7377, _7377, _7381);
                            float _8797;
                            do
                            {
                                if (_8421 == 0u)
                                {
                                    _8797 = texelFetch(PointShadowMap0, ivec3(_8735, _8740, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 1u)
                                {
                                    _8797 = texelFetch(PointShadowMap1, ivec3(_8735, _8740, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 2u)
                                {
                                    _8797 = texelFetch(PointShadowMap2, ivec3(_8735, _8740, 0).xy, 0).x;
                                    break;
                                }
                                _8797 = texelFetch(PointShadowMap3, ivec3(_8735, _8740, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8812 = clamp(_7361 + 1, 0, _7349 - 1);
                            int _8817 = clamp(clamp(_7373 + (-1), 0, _7349 - 1) + _7377, _7377, _7381);
                            float _8874;
                            do
                            {
                                if (_8421 == 0u)
                                {
                                    _8874 = texelFetch(PointShadowMap0, ivec3(_8812, _8817, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 1u)
                                {
                                    _8874 = texelFetch(PointShadowMap1, ivec3(_8812, _8817, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 2u)
                                {
                                    _8874 = texelFetch(PointShadowMap2, ivec3(_8812, _8817, 0).xy, 0).x;
                                    break;
                                }
                                _8874 = texelFetch(PointShadowMap3, ivec3(_8812, _8817, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8893 = clamp(_7361 + (-1), 0, _7349 - 1);
                            int _8898 = clamp(clamp(_7373, 0, _7349 - 1) + _7377, _7377, _7381);
                            float _8955;
                            do
                            {
                                if (_8421 == 0u)
                                {
                                    _8955 = texelFetch(PointShadowMap0, ivec3(_8893, _8898, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 1u)
                                {
                                    _8955 = texelFetch(PointShadowMap1, ivec3(_8893, _8898, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 2u)
                                {
                                    _8955 = texelFetch(PointShadowMap2, ivec3(_8893, _8898, 0).xy, 0).x;
                                    break;
                                }
                                _8955 = texelFetch(PointShadowMap3, ivec3(_8893, _8898, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8968 = clamp(_7361, 0, _7349 - 1);
                            int _8973 = clamp(clamp(_7373, 0, _7349 - 1) + _7377, _7377, _7381);
                            float _9030;
                            do
                            {
                                if (_8421 == 0u)
                                {
                                    _9030 = texelFetch(PointShadowMap0, ivec3(_8968, _8973, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 1u)
                                {
                                    _9030 = texelFetch(PointShadowMap1, ivec3(_8968, _8973, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 2u)
                                {
                                    _9030 = texelFetch(PointShadowMap2, ivec3(_8968, _8973, 0).xy, 0).x;
                                    break;
                                }
                                _9030 = texelFetch(PointShadowMap3, ivec3(_8968, _8973, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9043 = clamp(_7361 + 1, 0, _7349 - 1);
                            int _9048 = clamp(clamp(_7373, 0, _7349 - 1) + _7377, _7377, _7381);
                            float _9105;
                            do
                            {
                                if (_8421 == 0u)
                                {
                                    _9105 = texelFetch(PointShadowMap0, ivec3(_9043, _9048, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 1u)
                                {
                                    _9105 = texelFetch(PointShadowMap1, ivec3(_9043, _9048, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 2u)
                                {
                                    _9105 = texelFetch(PointShadowMap2, ivec3(_9043, _9048, 0).xy, 0).x;
                                    break;
                                }
                                _9105 = texelFetch(PointShadowMap3, ivec3(_9043, _9048, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9127 = clamp(_7361 + (-1), 0, _7349 - 1);
                            int _9132 = clamp(clamp(_7373 + 1, 0, _7349 - 1) + _7377, _7377, _7381);
                            float _9189;
                            do
                            {
                                if (_8421 == 0u)
                                {
                                    _9189 = texelFetch(PointShadowMap0, ivec3(_9127, _9132, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 1u)
                                {
                                    _9189 = texelFetch(PointShadowMap1, ivec3(_9127, _9132, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 2u)
                                {
                                    _9189 = texelFetch(PointShadowMap2, ivec3(_9127, _9132, 0).xy, 0).x;
                                    break;
                                }
                                _9189 = texelFetch(PointShadowMap3, ivec3(_9127, _9132, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9202 = clamp(_7361, 0, _7349 - 1);
                            int _9207 = clamp(clamp(_7373 + 1, 0, _7349 - 1) + _7377, _7377, _7381);
                            float _9264;
                            do
                            {
                                if (_8421 == 0u)
                                {
                                    _9264 = texelFetch(PointShadowMap0, ivec3(_9202, _9207, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 1u)
                                {
                                    _9264 = texelFetch(PointShadowMap1, ivec3(_9202, _9207, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 2u)
                                {
                                    _9264 = texelFetch(PointShadowMap2, ivec3(_9202, _9207, 0).xy, 0).x;
                                    break;
                                }
                                _9264 = texelFetch(PointShadowMap3, ivec3(_9202, _9207, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9277 = clamp(_7361 + 1, 0, _7349 - 1);
                            int _9282 = clamp(clamp(_7373 + 1, 0, _7349 - 1) + _7377, _7377, _7381);
                            float _9339;
                            do
                            {
                                if (_8421 == 0u)
                                {
                                    _9339 = texelFetch(PointShadowMap0, ivec3(_9277, _9282, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 1u)
                                {
                                    _9339 = texelFetch(PointShadowMap1, ivec3(_9277, _9282, 0).xy, 0).x;
                                    break;
                                }
                                if (_8421 == 2u)
                                {
                                    _9339 = texelFetch(PointShadowMap2, ivec3(_9277, _9282, 0).xy, 0).x;
                                    break;
                                }
                                _9339 = texelFetch(PointShadowMap3, ivec3(_9277, _9282, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8433 = ((((((((float(_8429 >= (_7193.w - _7386)) + float(_8797 >= (_7193.w - _7386))) + float(_8874 >= (_7193.w - _7386))) + float(_8955 >= (_7193.w - _7386))) + float(_9030 >= (_7193.w - _7386))) + float(_9105 >= (_7193.w - _7386))) + float(_9189 >= (_7193.w - _7386))) + float(_9264 >= (_7193.w - _7386))) + float(_9339 >= (_7193.w - _7386))) * 0.111111111938953399658203125;
                            break;
                        } while(false);
                        _8437 = _8433;
                        _8434 = true;
                        break;
                    }
                    else
                    {
                        _8437 = _8440;
                        _8434 = false;
                        break;
                    }
                }
                if (_8434)
                {
                    _8436 = _8437;
                    break;
                }
                _8436 = 1.0;
                break;
            } while(false);
            _8693 = _8514;
            _8675 = _8436;
            _8597 = _8303 + (_8420 * _8436);
        }
    }
    vec3 _3856 = (((((((vec3(1.0) - min(_3781, vec3(1.0))) * (1.0 - i_material.x)) * _8195) * max(_4432, vec3(0.0))) + (_3781 * (max(_4519, vec3(0.0)) + _8200))) * _3760) + _8303) + i_emissive;
    vec3 _8395;
    if (_3537 == 1)
    {
        _8395 = _8195 + i_emissive;
    }
    else
    {
        vec3 _8396;
        if (_3537 == 2)
        {
            vec3 _3873 = -_1513.SunLight.direction;
            bvec3 _3874 = bvec3(_1503.Globals.hasSun != 0u);
            vec3 _3875 = vec3(_3874.x ? _3873.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _3874.y ? _3873.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _3874.z ? _3873.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _3883 = _1513.SunLight.color * _1513.SunLight.intensity;
            bvec3 _3884 = bvec3(_1503.Globals.hasSun != 0u);
            float _7528 = clamp(dot(_8193, normalize(_3733 + _3875)), 0.0, 1.0);
            float _7546 = ((_7528 * _7528) * (-0.999997437000274658203125)) + 1.0;
            _8396 = _3856 + ((vec3(_3884.x ? _3883.x : vec3(1.0).x, _3884.y ? _3883.y : vec3(1.0).y, _3884.z ? _3883.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _7546) * _7546, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_8193, _3733), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_8193, _3875), 0.0, 1.0));
        }
        else
        {
            vec3 _8397;
            if (_3537 == 3)
            {
                vec3 _7567 = reflect(-_3733, _8193);
                vec3 _7598 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7567.y, 0.0, 1.0), 0.64999997615814208984375)));
                vec3 _7607 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7567.y * (-2.5), 0.0, 1.0)));
                bvec3 _7608 = bvec3(_7567.y >= 0.0);
                vec3 _7616 = mix(vec3(0.07999999821186065673828125), _8195, vec3(0.85000002384185791015625));
                _8397 = (_3856 * 0.3499999940395355224609375) + ((vec3(_7608.x ? _7598.x : _7607.x, _7608.y ? _7598.y : _7607.y, _7608.z ? _7598.z : _7607.z) * (_7616 + ((vec3(1.0) - _7616) * pow(clamp(1.0 - clamp(dot(_8193, _3733), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_3740 * 0.75)));
            }
            else
            {
                vec3 _8398;
                if (_3537 == 4)
                {
                    _8398 = (_8195 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_8193, _3733), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                }
                else
                {
                    vec3 _8399;
                    if (_3537 == 5)
                    {
                        vec3 _3928 = -_1513.SunLight.direction;
                        bvec3 _3929 = bvec3(_1503.Globals.hasSun != 0u);
                        vec3 _3930 = vec3(_3929.x ? _3928.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _3929.y ? _3928.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _3929.z ? _3928.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                        vec3 _3938 = _1513.SunLight.color * _1513.SunLight.intensity;
                        bvec3 _3939 = bvec3(_1503.Globals.hasSun != 0u);
                        vec3 _3940 = vec3(_3939.x ? _3938.x : vec3(1.0).x, _3939.y ? _3938.y : vec3(1.0).y, _3939.z ? _3938.z : vec3(1.0).z);
                        float _7670 = dot(_8193, _3930);
                        _8399 = ((((_8195 * _3940) * ((_7670 > 0.550000011920928955078125) ? 1.0 : ((_7670 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_3940 * ((step(0.959999978542327880859375, clamp(dot(_8193, normalize(_3733 + _3930)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_8193, _3733), 0.0, 1.0)) * 0.25)))) * _3760) + i_emissive;
                    }
                    else
                    {
                        vec3 _8400;
                        if (_3537 == 6)
                        {
                            vec3 _7719 = _8195 * 2.2000000476837158203125;
                            bvec3 _7720 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                            _8400 = vec3(_7720.x ? i_emissive.x : _7719.x, _7720.y ? i_emissive.y : _7719.y, _7720.z ? i_emissive.z : _7719.z);
                        }
                        else
                        {
                            _8400 = _3856;
                        }
                        _8399 = _8400;
                    }
                    _8398 = _8399;
                }
                _8397 = _8398;
            }
            _8396 = _8397;
        }
        _8395 = _8396;
    }
    vec3 _8409;
    if (_3542 > 0.0040000001899898052215576171875)
    {
        vec3 _3977 = -_1513.SunLight.direction;
        bvec3 _3978 = bvec3(_1503.Globals.hasSun != 0u);
        vec3 _3979 = vec3(_3978.x ? _3977.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _3978.y ? _3977.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _3978.z ? _3977.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
        vec3 _3987 = _1513.SunLight.color * _1513.SunLight.intensity;
        bvec3 _3988 = bvec3(_1503.Globals.hasSun != 0u);
        float _7741 = clamp(dot(_8193, normalize(_3733 + _3979)), 0.0, 1.0);
        float _7759 = ((_7741 * _7741) * (-0.999997437000274658203125)) + 1.0;
        vec3 _7780 = reflect(-_3733, _8193);
        vec3 _7811 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7780.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _7820 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7780.y * (-2.5), 0.0, 1.0)));
        bvec3 _7821 = bvec3(_7780.y >= 0.0);
        _8409 = _8395 + ((((vec3(_3988.x ? _3987.x : vec3(1.0).x, _3988.y ? _3987.y : vec3(1.0).y, _3988.z ? _3987.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _7759) * _7759, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_8193, _3733), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_8193, _3979), 0.0, 1.0)) + ((((vec3(_7821.x ? _7811.x : _7820.x, _7821.y ? _7811.y : _7820.y, _7821.z ? _7811.z : _7820.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_8193, _3733), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _3765, 5.0)))) * 0.550000011920928955078125)) * _3542);
    }
    else
    {
        _8409 = _8395;
    }
    vec3 _8411;
    float _8418;
    if (_3547 > 0.0040000001899898052215576171875)
    {
        float _4023 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _3765, 5.0));
        vec3 _7851 = reflect(-_3733, _8193);
        vec3 _7882 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7851.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _7891 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7851.y * (-2.5), 0.0, 1.0)));
        bvec3 _7892 = bvec3(_7851.y >= 0.0);
        vec3 _7900 = mix(vec3(0.07999999821186065673828125), mix(_8195, vec3(1.0), vec3(_4023)), vec3(0.85000002384185791015625));
        _8418 = mix(i_baseColor.w, clamp((_4023 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _3547);
        _8411 = mix(_8409, (((vec3(_7892.x ? _7882.x : _7891.x, _7892.y ? _7882.y : _7891.y, _7892.z ? _7882.z : _7891.z) * (_7900 + ((vec3(1.0) - _7900) * pow(clamp(1.0 - clamp(dot(_8193, _3733), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_3740 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_8409 * 0.3499999940395355224609375), vec3(_3547));
    }
    else
    {
        _8418 = i_baseColor.w;
        _8411 = _8409;
    }
    vec3 _8413;
    if (i_fogParams.z > 0.0)
    {
        _8413 = mix(_8411, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
    }
    else
    {
        _8413 = _8411;
    }
    vec3 _8415;
    if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
    {
        vec3 _8414;
        if (_1503.Globals.hasSun != 0u)
        {
            _8414 = mix(i_aerialColor.xyz, _1513.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_3733, -_1513.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
        }
        else
        {
            _8414 = i_aerialColor.xyz;
        }
        _8415 = mix(_8413, _8414, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
    }
    else
    {
        _8415 = _8413;
    }
    _entryPointOutput = vec4(clamp((_8415 * ((_8415 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_8415 * ((_8415 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0)), _8418);
}

