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
float _8452;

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
    vec2 _3519 = (i_uv * vec2((abs(i_uvXform.x) > 9.9999999747524270787835121154785e-07) ? i_uvXform.x : 1.0, (abs(i_uvXform.y) > 9.9999999747524270787835121154785e-07) ? i_uvXform.y : 1.0)) + i_uvXform.zw;
    vec2 _3386 = _3519;
    vec3 _3522 = dFdx(i_worldPos);
    vec3 _3525 = dFdy(i_worldPos);
    vec2 _3389 = dFdx(_3519);
    vec2 _3390 = dFdy(_3519);
    uint _3537 = uint(max(i_texInfo.z, 0.0) + 0.5);
    int _3544 = int((_3537 >> 1u) & 15u);
    float _3549 = float((_3537 >> 5u) & 127u) * 0.0078740157186985015869140625;
    float _3554 = float((_3537 >> 12u) & 127u) * 0.0078740157186985015869140625;
    float _8199;
    vec3 _8202;
    if ((_3537 & 1u) != 0u)
    {
        vec4 _3593 = texelFetch(AlbedoMap, ivec3(clamp(int(fract(_3386.x) * i_texInfo.x), 0, int(i_texInfo.x) - 1), clamp(int(fract(_3386.y) * i_texInfo.y), 0, int(i_texInfo.y) - 1), 0).xy, 0);
        vec4 _3399 = _3593;
        _8202 = i_baseColor.xyz * _3593.xyz;
        _8199 = _3399.w;
    }
    else
    {
        _8202 = i_baseColor.xyz;
        _8199 = 1.0;
    }
    if ((i_normalInfo.y > 0.0) && ((i_baseColor.w * _8199) < i_normalInfo.y))
    {
        discard;
    }
    vec3 _3622 = normalize(i_normal);
    vec3 _8200;
    if (i_normalInfo.x > 0.0)
    {
        uvec2 _3404 = uvec2(textureSize(NormalMap, 0));
        vec3 _3408 = (texelFetch(NormalMap, ivec3(clamp(int(fract(_3386.x) * float(_3404.x)), 0, int(_3404.x) - 1), clamp(int(fract(_3386.y) * float(_3404.y)), 0, int(_3404.y) - 1), 0).xy, 0).xyz * 2.0) - vec3(1.0);
        _3408.y = -_3408.y;
        vec3 _3678 = cross(_3525, _3622);
        vec3 _3681 = cross(_3622, _3522);
        vec3 _3690 = (_3678 * _3389.x) + (_3681 * _3390.x);
        vec3 _3699 = (_3678 * _3389.y) + (_3681 * _3390.y);
        float _3708 = inversesqrt(max(max(dot(_3690, _3690), dot(_3699, _3699)), 9.9999999600419720025001879548654e-13));
        _8200 = normalize(mix(_3622, normalize(((_3690 * (_3408.x * _3708)) + (_3699 * (_3408.y * _3708))) + (_3622 * _3408.z)), vec3(i_normalInfo.x)));
    }
    else
    {
        _8200 = _3622;
    }
    vec3 _3740 = normalize(i_toCam);
    float _3747 = max(i_material.y, 0.04500000178813934326171875);
    vec4 _3766 = texelFetch(AoMap, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
    float _3767 = _3766.x;
    float _3772 = max(dot(_8200, _3740), 9.9999997473787516355514526367188e-05);
    float _4188 = clamp((clamp(_3772, 0.0, 1.0) * 32.0) - 0.5, 0.0, 31.0);
    float _4193 = clamp((clamp(_3747, 0.0, 1.0) * 32.0) - 0.5, 0.0, 31.0);
    int _4195 = int(_4188);
    int _4197 = int(_4193);
    int _4200 = min((_4195 + 1), 31);
    int _4203 = min((_4197 + 1), 31);
    float _4207 = _4188 - float(_4195);
    vec2 _3419 = mix(mix(vec2(texelFetch(IblBrdfLut, ivec3(_4195, _4197, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_4200, _4197, 0).xy, 0).xy), vec2(_4207)), mix(vec2(texelFetch(IblBrdfLut, ivec3(_4195, _4203, 0).xy, 0).xy), vec2(texelFetch(IblBrdfLut, ivec3(_4200, _4203, 0).xy, 0).xy), vec2(_4207)), vec2(_4193 - float(_4197)));
    vec3 _3788 = (mix(vec3(0.039999999105930328369140625), _8202, vec3(i_material.x)) * _3419.x) + vec3(_3419.y);
    float _4283 = _3747 * _3747;
    float _4286 = clamp(1.0 - _4283, 0.0, 1.0);
    vec3 _3812 = normalize(mix(_8200, (_8200 * (2.0 * dot(_8200, _3740))) - _3740, vec3(_4286 * (sqrt(_4286) + _4283))));
    vec3 _3428 = _3812;
    vec3 _4321 = vec3((abs(_3428.x) < 9.9999997473787516355514526367188e-06) ? 9.9999997473787516355514526367188e-06 : _3428.x, (abs(_3428.y) < 9.9999997473787516355514526367188e-06) ? 9.9999997473787516355514526367188e-06 : _3428.y, (abs(_3428.z) < 9.9999997473787516355514526367188e-06) ? 9.9999997473787516355514526367188e-06 : _3428.z);
    vec3 _4296 = max(((i_probeC.xyz - i_probeH.xyz) - i_worldPos) / _4321, ((i_probeC.xyz + i_probeH.xyz) - i_worldPos) / _4321);
    vec3 _4354 = (i_worldPos + (_3812 * max(min(min(_4296.x, _4296.y), _4296.z), 0.0))) - i_probeC.xyz;
    bvec3 _3827 = bvec3(i_probeC.w > 0.5);
    vec3 _3828 = vec3(_3827.x ? _4354.x : _3812.x, _3827.y ? _4354.y : _3812.y, _3827.z ? _4354.z : _3812.z);
    vec3 _3432 = _8200;
    vec3 _4439 = (((((((_1756.Ibl.sh[0].xyz + (_1756.Ibl.sh[1].xyz * _3432.y)) + (_1756.Ibl.sh[2].xyz * _3432.z)) + (_1756.Ibl.sh[3].xyz * _3432.x)) + (_1756.Ibl.sh[4].xyz * (_3432.x * _3432.y))) + (_1756.Ibl.sh[5].xyz * (_3432.y * _3432.z))) + (_1756.Ibl.sh[6].xyz * (((3.0 * _3432.z) * _3432.z) - 1.0))) + (_1756.Ibl.sh[7].xyz * (_3432.x * _3432.z))) + (_1756.Ibl.sh[8].xyz * ((_3432.x * _3432.x) - (_3432.y * _3432.y)));
    vec3 _3433 = _3812;
    vec3 _4526 = (((((((_1756.Ibl.sh[0].xyz + (_1756.Ibl.sh[1].xyz * _3433.y)) + (_1756.Ibl.sh[2].xyz * _3433.z)) + (_1756.Ibl.sh[3].xyz * _3433.x)) + (_1756.Ibl.sh[4].xyz * (_3433.x * _3433.y))) + (_1756.Ibl.sh[5].xyz * (_3433.y * _3433.z))) + (_1756.Ibl.sh[6].xyz * (((3.0 * _3433.z) * _3433.z) - 1.0))) + (_1756.Ibl.sh[7].xyz * (_3433.x * _3433.z))) + (_1756.Ibl.sh[8].xyz * ((_3433.x * _3433.x) - (_3433.y * _3433.y)));
    vec3 _8207;
    do
    {
        uvec2 _4531 = uvec2(textureSize(ProbeAtlas, 0));
        uint _4561 = _4531.x / 3u;
        if (_4561 == 0u)
        {
            _8207 = vec3(0.0);
            break;
        }
        vec3 _4539[6] = _2206;
        float _4575 = dot(_3828, _4539[0u]);
        float _8599;
        if (_4575 > (-1000000015047466219876688855040.0))
        {
            _8599 = _4575;
        }
        else
        {
            _8599 = -1000000015047466219876688855040.0;
        }
        _4539 = _2206;
        float _11817 = dot(_3828, _4539[1u]);
        float _11821;
        uint _11822;
        if (_11817 > _8599)
        {
            _11821 = _11817;
            _11822 = 1u;
        }
        else
        {
            _11821 = _8599;
            _11822 = 0u;
        }
        _4539 = _2206;
        float _11834 = dot(_3828, _4539[2u]);
        float _11838;
        uint _11839;
        if (_11834 > _11821)
        {
            _11838 = _11834;
            _11839 = 2u;
        }
        else
        {
            _11838 = _11821;
            _11839 = _11822;
        }
        _4539 = _2206;
        float _11851 = dot(_3828, _4539[3u]);
        float _11855;
        uint _11856;
        if (_11851 > _11838)
        {
            _11855 = _11851;
            _11856 = 3u;
        }
        else
        {
            _11855 = _11838;
            _11856 = _11839;
        }
        _4539 = _2206;
        float _11868 = dot(_3828, _4539[4u]);
        float _11872;
        uint _11873;
        if (_11868 > _11855)
        {
            _11872 = _11868;
            _11873 = 4u;
        }
        else
        {
            _11872 = _11855;
            _11873 = _11856;
        }
        _4539 = _2206;
        uint _11890;
        if (dot(_3828, _4539[5u]) > _11872)
        {
            _11890 = 5u;
        }
        else
        {
            _11890 = _11873;
        }
        float _4598 = dot(_3828, _2206[_11890]);
        _8207 = texelFetch(ProbeAtlas, ivec3(int(((_11890 % 3u) * _4561) + uint(clamp(0.5 + (0.5 * ((_4598 > 9.9999999392252902907785028219223e-09) ? (dot(_3828, cross(_2206[_11890], _2228[_11890])) / _4598) : 0.0)), 0.0, 0.999989986419677734375) * float(_4561))), int(((_11890 / 3u) * _4561) + uint(clamp(0.5 - (0.5 * ((_4598 > 9.9999999392252902907785028219223e-09) ? (dot(_3828, _2228[_11890]) / _4598) : 0.0)), 0.0, 0.999989986419677734375) * float(_4561))), 0).xy, 0).xyz * clamp(1.0 - _3747, 0.0, 1.0);
        break;
    } while(false);
    vec3 _8311;
    if (_1503.Globals.hasSun != 0u)
    {
        vec3 _8208;
        do
        {
            float _4913 = clamp(dot(_8200, -_1513.SunLight.direction), 0.0, 1.0);
            if (_4913 <= 0.0)
            {
                _8208 = vec3(0.0);
                break;
            }
            vec3 _4922 = normalize(_3740 - _1513.SunLight.direction);
            float _4928 = max(dot(_8200, _3740), 9.9999997473787516355514526367188e-05);
            float _4933 = clamp(dot(_8200, _4922), 0.0, 1.0);
            vec3 _4944 = mix(vec3(0.039999999105930328369140625), _8202, vec3(i_material.x));
            float _4988 = clamp(1.0 - clamp(dot(_3740, _4922), 0.0, 1.0), 0.0, 1.0);
            float _4991 = _4988 * _4988;
            vec3 _5002 = _4944 + ((vec3(1.0) - _4944) * ((_4991 * _4991) * _4988));
            float _5010 = max(_3747, 0.04500000178813934326171875);
            float _5013 = _5010 * _5010;
            float _5016 = _5013 * _5013;
            float _5024 = max(((_4933 * _4933) * (_5016 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
            float _5038 = max(_3747, 0.04500000178813934326171875);
            float _5045 = ((_5038 * _5038) * _5038) * _5038;
            _8208 = ((((((vec3(1.0) - _5002) * (1.0 - i_material.x)) * _8202) * vec3(0.3183098733425140380859375)) + (_5002 * ((_5016 / ((3.1415927410125732421875 * _5024) * _5024)) * (0.5 / max((_4913 * sqrt(((_4928 * _4928) * (1.0 - _5045)) + _5045)) + (_4928 * sqrt(((_4913 * _4913) * (1.0 - _5045)) + _5045)), 9.9999997473787516355514526367188e-06))))) * (_1513.SunLight.color * _1513.SunLight.intensity)) * _4913;
            break;
        } while(false);
        float _8261;
        do
        {
            uint _8209;
            _8209 = 0u;
            uint _5103;
            for (; (_8209 < _710.Csm.cascadeCount) && (i_viewDepth > _710.Csm.cascades[_8209].splitFar); _8209 = _5103)
            {
                _5103 = _8209 + uint(1);
            }
            if (_8209 >= _710.Csm.cascadeCount)
            {
                _8261 = 1.0;
                break;
            }
            float _8229;
            do
            {
                vec4 _5237 = vec4(i_worldPos + (_8200 * (_710.Csm.normalBias * _710.Csm.cascades[_8209].texelWorldSize)), 1.0) * _710.Csm.cascades[_8209].viewProj;
                vec3 _5178 = _5237.xyz;
                if (any(greaterThan(abs(_5237.xy), vec2(1.0))) || (_5178.z > 1.0))
                {
                    _8229 = 1.0;
                    break;
                }
                float _5257 = _5178.z - (_710.Csm.depthBias / _710.Csm.cascades[_8209].depthRange);
                vec2 _5270 = vec2((_5178.x * 0.5) + 0.5, 0.5 - (_5178.y * 0.5)) * _710.Csm.shadowMapSize;
                int _5273 = int(_710.Csm.shadowMapSize) - 1;
                vec2 _5276 = _5270 - vec2(0.5);
                float _8220;
                if (_710.Csm.pcfTaps >= 9u)
                {
                    vec2 _5284 = floor(_5270);
                    vec2 _5186 = _5276 - _5284;
                    float _5187[3] = float[]((0.5 * (0.5 - _5186.x)) * (0.5 - _5186.x), 0.75 - (_5186.x * _5186.x), (0.5 * (0.5 + _5186.x)) * (0.5 + _5186.x));
                    float _5188[3] = float[]((0.5 * (0.5 - _5186.y)) * (0.5 - _5186.y), 0.75 - (_5186.y * _5186.y), (0.5 * (0.5 + _5186.y)) * (0.5 + _5186.y));
                    ivec2 _5354 = clamp(ivec2(_5284) + ivec2(-1), ivec2(0), ivec2(_5273));
                    float _8225;
                    do
                    {
                        if (_8209 == 0u)
                        {
                            _8225 = texelFetch(CsmMap0, ivec3(_5354, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 1u)
                        {
                            _8225 = texelFetch(CsmMap1, ivec3(_5354, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 2u)
                        {
                            _8225 = texelFetch(CsmMap2, ivec3(_5354, 0).xy, 0).x;
                            break;
                        }
                        _8225 = texelFetch(CsmMap3, ivec3(_5354, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _10905 = clamp(ivec2(_5284) + ivec2(0, -1), ivec2(0), ivec2(_5273));
                    float _10966;
                    do
                    {
                        if (_8209 == 0u)
                        {
                            _10966 = texelFetch(CsmMap0, ivec3(_10905, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 1u)
                        {
                            _10966 = texelFetch(CsmMap1, ivec3(_10905, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 2u)
                        {
                            _10966 = texelFetch(CsmMap2, ivec3(_10905, 0).xy, 0).x;
                            break;
                        }
                        _10966 = texelFetch(CsmMap3, ivec3(_10905, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _10985 = clamp(ivec2(_5284) + ivec2(1, -1), ivec2(0), ivec2(_5273));
                    float _11046;
                    do
                    {
                        if (_8209 == 0u)
                        {
                            _11046 = texelFetch(CsmMap0, ivec3(_10985, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 1u)
                        {
                            _11046 = texelFetch(CsmMap1, ivec3(_10985, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 2u)
                        {
                            _11046 = texelFetch(CsmMap2, ivec3(_10985, 0).xy, 0).x;
                            break;
                        }
                        _11046 = texelFetch(CsmMap3, ivec3(_10985, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11069 = clamp(ivec2(_5284) + ivec2(-1, 0), ivec2(0), ivec2(_5273));
                    float _11130;
                    do
                    {
                        if (_8209 == 0u)
                        {
                            _11130 = texelFetch(CsmMap0, ivec3(_11069, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 1u)
                        {
                            _11130 = texelFetch(CsmMap1, ivec3(_11069, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 2u)
                        {
                            _11130 = texelFetch(CsmMap2, ivec3(_11069, 0).xy, 0).x;
                            break;
                        }
                        _11130 = texelFetch(CsmMap3, ivec3(_11069, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11147 = clamp(ivec2(_5284), ivec2(0), ivec2(_5273));
                    float _11208;
                    do
                    {
                        if (_8209 == 0u)
                        {
                            _11208 = texelFetch(CsmMap0, ivec3(_11147, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 1u)
                        {
                            _11208 = texelFetch(CsmMap1, ivec3(_11147, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 2u)
                        {
                            _11208 = texelFetch(CsmMap2, ivec3(_11147, 0).xy, 0).x;
                            break;
                        }
                        _11208 = texelFetch(CsmMap3, ivec3(_11147, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11225 = clamp(ivec2(_5284) + ivec2(1, 0), ivec2(0), ivec2(_5273));
                    float _11286;
                    do
                    {
                        if (_8209 == 0u)
                        {
                            _11286 = texelFetch(CsmMap0, ivec3(_11225, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 1u)
                        {
                            _11286 = texelFetch(CsmMap1, ivec3(_11225, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 2u)
                        {
                            _11286 = texelFetch(CsmMap2, ivec3(_11225, 0).xy, 0).x;
                            break;
                        }
                        _11286 = texelFetch(CsmMap3, ivec3(_11225, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11312 = clamp(ivec2(_5284) + ivec2(-1, 1), ivec2(0), ivec2(_5273));
                    float _11373;
                    do
                    {
                        if (_8209 == 0u)
                        {
                            _11373 = texelFetch(CsmMap0, ivec3(_11312, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 1u)
                        {
                            _11373 = texelFetch(CsmMap1, ivec3(_11312, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 2u)
                        {
                            _11373 = texelFetch(CsmMap2, ivec3(_11312, 0).xy, 0).x;
                            break;
                        }
                        _11373 = texelFetch(CsmMap3, ivec3(_11312, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11390 = clamp(ivec2(_5284) + ivec2(0, 1), ivec2(0), ivec2(_5273));
                    float _11451;
                    do
                    {
                        if (_8209 == 0u)
                        {
                            _11451 = texelFetch(CsmMap0, ivec3(_11390, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 1u)
                        {
                            _11451 = texelFetch(CsmMap1, ivec3(_11390, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 2u)
                        {
                            _11451 = texelFetch(CsmMap2, ivec3(_11390, 0).xy, 0).x;
                            break;
                        }
                        _11451 = texelFetch(CsmMap3, ivec3(_11390, 0).xy, 0).x;
                        break;
                    } while(false);
                    ivec2 _11468 = clamp(ivec2(_5284) + ivec2(1), ivec2(0), ivec2(_5273));
                    float _11529;
                    do
                    {
                        if (_8209 == 0u)
                        {
                            _11529 = texelFetch(CsmMap0, ivec3(_11468, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 1u)
                        {
                            _11529 = texelFetch(CsmMap1, ivec3(_11468, 0).xy, 0).x;
                            break;
                        }
                        if (_8209 == 2u)
                        {
                            _11529 = texelFetch(CsmMap2, ivec3(_11468, 0).xy, 0).x;
                            break;
                        }
                        _11529 = texelFetch(CsmMap3, ivec3(_11468, 0).xy, 0).x;
                        break;
                    } while(false);
                    float _11533 = (((((((((_5187[0] * _5188[0]) * float(_5257 <= _8225)) + ((_5187[1] * _5188[0]) * float(_5257 <= _10966))) + ((_5187[2] * _5188[0]) * float(_5257 <= _11046))) + ((_5187[0] * _5188[1]) * float(_5257 <= _11130))) + ((_5187[1] * _5188[1]) * float(_5257 <= _11208))) + ((_5187[2] * _5188[1]) * float(_5257 <= _11286))) + ((_5187[0] * _5188[2]) * float(_5257 <= _11373))) + ((_5187[1] * _5188[2]) * float(_5257 <= _11451))) + ((_5187[2] * _5188[2]) * float(_5257 <= _11529));
                    _8220 = _11533;
                }
                else
                {
                    float _8222;
                    if (_710.Csm.pcfTaps >= 4u)
                    {
                        vec2 _5385 = floor(_5276);
                        vec2 _5195 = _5276 - _5385;
                        ivec2 _5407 = clamp(ivec2(_5385), ivec2(0), ivec2(_5273));
                        float _8214;
                        do
                        {
                            if (_8209 == 0u)
                            {
                                _8214 = texelFetch(CsmMap0, ivec3(_5407, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 1u)
                            {
                                _8214 = texelFetch(CsmMap1, ivec3(_5407, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 2u)
                            {
                                _8214 = texelFetch(CsmMap2, ivec3(_5407, 0).xy, 0).x;
                                break;
                            }
                            _8214 = texelFetch(CsmMap3, ivec3(_5407, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11549 = clamp(ivec2(_5385) + ivec2(1, 0), ivec2(0), ivec2(_5273));
                        float _11620;
                        do
                        {
                            if (_8209 == 0u)
                            {
                                _11620 = texelFetch(CsmMap0, ivec3(_11549, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 1u)
                            {
                                _11620 = texelFetch(CsmMap1, ivec3(_11549, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 2u)
                            {
                                _11620 = texelFetch(CsmMap2, ivec3(_11549, 0).xy, 0).x;
                                break;
                            }
                            _11620 = texelFetch(CsmMap3, ivec3(_11549, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11641 = clamp(ivec2(_5385) + ivec2(0, 1), ivec2(0), ivec2(_5273));
                        float _11712;
                        do
                        {
                            if (_8209 == 0u)
                            {
                                _11712 = texelFetch(CsmMap0, ivec3(_11641, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 1u)
                            {
                                _11712 = texelFetch(CsmMap1, ivec3(_11641, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 2u)
                            {
                                _11712 = texelFetch(CsmMap2, ivec3(_11641, 0).xy, 0).x;
                                break;
                            }
                            _11712 = texelFetch(CsmMap3, ivec3(_11641, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _11727 = clamp(ivec2(_5385) + ivec2(1), ivec2(0), ivec2(_5273));
                        float _11798;
                        do
                        {
                            if (_8209 == 0u)
                            {
                                _11798 = texelFetch(CsmMap0, ivec3(_11727, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 1u)
                            {
                                _11798 = texelFetch(CsmMap1, ivec3(_11727, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 2u)
                            {
                                _11798 = texelFetch(CsmMap2, ivec3(_11727, 0).xy, 0).x;
                                break;
                            }
                            _11798 = texelFetch(CsmMap3, ivec3(_11727, 0).xy, 0).x;
                            break;
                        } while(false);
                        _8222 = (((((1.0 - _5195.x) * (1.0 - _5195.y)) * float(_5257 <= _8214)) + ((_5195.x * (1.0 - _5195.y)) * float(_5257 <= _11620))) + (((1.0 - _5195.x) * _5195.y) * float(_5257 <= _11712))) + ((_5195.x * _5195.y) * float(_5257 <= _11798));
                    }
                    else
                    {
                        ivec2 _5449 = clamp(ivec2(floor(_5270)), ivec2(0), ivec2(_5273));
                        float _8210;
                        do
                        {
                            if (_8209 == 0u)
                            {
                                _8210 = texelFetch(CsmMap0, ivec3(_5449, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 1u)
                            {
                                _8210 = texelFetch(CsmMap1, ivec3(_5449, 0).xy, 0).x;
                                break;
                            }
                            if (_8209 == 2u)
                            {
                                _8210 = texelFetch(CsmMap2, ivec3(_5449, 0).xy, 0).x;
                                break;
                            }
                            _8210 = texelFetch(CsmMap3, ivec3(_5449, 0).xy, 0).x;
                            break;
                        } while(false);
                        _8222 = float(_5257 <= _8210);
                    }
                    _8220 = _8222;
                }
                _8229 = _8220;
                break;
            } while(false);
            float _5136 = _710.Csm.blendFraction * (_710.Csm.cascades[_8209].splitFar - _710.Csm.cascades[_8209].splitNear);
            float _8260;
            if ((((_8209 + 1u) < _710.Csm.cascadeCount) && (_5136 > 0.0)) && (i_viewDepth > (_710.Csm.cascades[_8209].splitFar - _5136)))
            {
                uint _5164 = _8209 + 1u;
                float _8259;
                do
                {
                    vec4 _5737 = vec4(i_worldPos + (_8200 * (_710.Csm.normalBias * _710.Csm.cascades[_5164].texelWorldSize)), 1.0) * _710.Csm.cascades[_5164].viewProj;
                    vec3 _5678 = _5737.xyz;
                    if (any(greaterThan(abs(_5737.xy), vec2(1.0))) || (_5678.z > 1.0))
                    {
                        _8259 = 1.0;
                        break;
                    }
                    float _5757 = _5678.z - (_710.Csm.depthBias / _710.Csm.cascades[_5164].depthRange);
                    vec2 _5770 = vec2((_5678.x * 0.5) + 0.5, 0.5 - (_5678.y * 0.5)) * _710.Csm.shadowMapSize;
                    int _5773 = int(_710.Csm.shadowMapSize) - 1;
                    vec2 _5776 = _5770 - vec2(0.5);
                    float _8250;
                    if (_710.Csm.pcfTaps >= 9u)
                    {
                        vec2 _5784 = floor(_5770);
                        vec2 _5686 = _5776 - _5784;
                        float _5687[3] = float[]((0.5 * (0.5 - _5686.x)) * (0.5 - _5686.x), 0.75 - (_5686.x * _5686.x), (0.5 * (0.5 + _5686.x)) * (0.5 + _5686.x));
                        float _5688[3] = float[]((0.5 * (0.5 - _5686.y)) * (0.5 - _5686.y), 0.75 - (_5686.y * _5686.y), (0.5 * (0.5 + _5686.y)) * (0.5 + _5686.y));
                        ivec2 _5854 = clamp(ivec2(_5784) + ivec2(-1), ivec2(0), ivec2(_5773));
                        float _8255;
                        do
                        {
                            if (_5164 == 0u)
                            {
                                _8255 = texelFetch(CsmMap0, ivec3(_5854, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 1u)
                            {
                                _8255 = texelFetch(CsmMap1, ivec3(_5854, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 2u)
                            {
                                _8255 = texelFetch(CsmMap2, ivec3(_5854, 0).xy, 0).x;
                                break;
                            }
                            _8255 = texelFetch(CsmMap3, ivec3(_5854, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _9990 = clamp(ivec2(_5784) + ivec2(0, -1), ivec2(0), ivec2(_5773));
                        float _10051;
                        do
                        {
                            if (_5164 == 0u)
                            {
                                _10051 = texelFetch(CsmMap0, ivec3(_9990, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 1u)
                            {
                                _10051 = texelFetch(CsmMap1, ivec3(_9990, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 2u)
                            {
                                _10051 = texelFetch(CsmMap2, ivec3(_9990, 0).xy, 0).x;
                                break;
                            }
                            _10051 = texelFetch(CsmMap3, ivec3(_9990, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10070 = clamp(ivec2(_5784) + ivec2(1, -1), ivec2(0), ivec2(_5773));
                        float _10131;
                        do
                        {
                            if (_5164 == 0u)
                            {
                                _10131 = texelFetch(CsmMap0, ivec3(_10070, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 1u)
                            {
                                _10131 = texelFetch(CsmMap1, ivec3(_10070, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 2u)
                            {
                                _10131 = texelFetch(CsmMap2, ivec3(_10070, 0).xy, 0).x;
                                break;
                            }
                            _10131 = texelFetch(CsmMap3, ivec3(_10070, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10154 = clamp(ivec2(_5784) + ivec2(-1, 0), ivec2(0), ivec2(_5773));
                        float _10215;
                        do
                        {
                            if (_5164 == 0u)
                            {
                                _10215 = texelFetch(CsmMap0, ivec3(_10154, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 1u)
                            {
                                _10215 = texelFetch(CsmMap1, ivec3(_10154, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 2u)
                            {
                                _10215 = texelFetch(CsmMap2, ivec3(_10154, 0).xy, 0).x;
                                break;
                            }
                            _10215 = texelFetch(CsmMap3, ivec3(_10154, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10232 = clamp(ivec2(_5784), ivec2(0), ivec2(_5773));
                        float _10293;
                        do
                        {
                            if (_5164 == 0u)
                            {
                                _10293 = texelFetch(CsmMap0, ivec3(_10232, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 1u)
                            {
                                _10293 = texelFetch(CsmMap1, ivec3(_10232, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 2u)
                            {
                                _10293 = texelFetch(CsmMap2, ivec3(_10232, 0).xy, 0).x;
                                break;
                            }
                            _10293 = texelFetch(CsmMap3, ivec3(_10232, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10310 = clamp(ivec2(_5784) + ivec2(1, 0), ivec2(0), ivec2(_5773));
                        float _10371;
                        do
                        {
                            if (_5164 == 0u)
                            {
                                _10371 = texelFetch(CsmMap0, ivec3(_10310, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 1u)
                            {
                                _10371 = texelFetch(CsmMap1, ivec3(_10310, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 2u)
                            {
                                _10371 = texelFetch(CsmMap2, ivec3(_10310, 0).xy, 0).x;
                                break;
                            }
                            _10371 = texelFetch(CsmMap3, ivec3(_10310, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10397 = clamp(ivec2(_5784) + ivec2(-1, 1), ivec2(0), ivec2(_5773));
                        float _10458;
                        do
                        {
                            if (_5164 == 0u)
                            {
                                _10458 = texelFetch(CsmMap0, ivec3(_10397, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 1u)
                            {
                                _10458 = texelFetch(CsmMap1, ivec3(_10397, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 2u)
                            {
                                _10458 = texelFetch(CsmMap2, ivec3(_10397, 0).xy, 0).x;
                                break;
                            }
                            _10458 = texelFetch(CsmMap3, ivec3(_10397, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10475 = clamp(ivec2(_5784) + ivec2(0, 1), ivec2(0), ivec2(_5773));
                        float _10536;
                        do
                        {
                            if (_5164 == 0u)
                            {
                                _10536 = texelFetch(CsmMap0, ivec3(_10475, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 1u)
                            {
                                _10536 = texelFetch(CsmMap1, ivec3(_10475, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 2u)
                            {
                                _10536 = texelFetch(CsmMap2, ivec3(_10475, 0).xy, 0).x;
                                break;
                            }
                            _10536 = texelFetch(CsmMap3, ivec3(_10475, 0).xy, 0).x;
                            break;
                        } while(false);
                        ivec2 _10553 = clamp(ivec2(_5784) + ivec2(1), ivec2(0), ivec2(_5773));
                        float _10614;
                        do
                        {
                            if (_5164 == 0u)
                            {
                                _10614 = texelFetch(CsmMap0, ivec3(_10553, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 1u)
                            {
                                _10614 = texelFetch(CsmMap1, ivec3(_10553, 0).xy, 0).x;
                                break;
                            }
                            if (_5164 == 2u)
                            {
                                _10614 = texelFetch(CsmMap2, ivec3(_10553, 0).xy, 0).x;
                                break;
                            }
                            _10614 = texelFetch(CsmMap3, ivec3(_10553, 0).xy, 0).x;
                            break;
                        } while(false);
                        float _10618 = (((((((((_5687[0] * _5688[0]) * float(_5757 <= _8255)) + ((_5687[1] * _5688[0]) * float(_5757 <= _10051))) + ((_5687[2] * _5688[0]) * float(_5757 <= _10131))) + ((_5687[0] * _5688[1]) * float(_5757 <= _10215))) + ((_5687[1] * _5688[1]) * float(_5757 <= _10293))) + ((_5687[2] * _5688[1]) * float(_5757 <= _10371))) + ((_5687[0] * _5688[2]) * float(_5757 <= _10458))) + ((_5687[1] * _5688[2]) * float(_5757 <= _10536))) + ((_5687[2] * _5688[2]) * float(_5757 <= _10614));
                        _8250 = _10618;
                    }
                    else
                    {
                        float _8252;
                        if (_710.Csm.pcfTaps >= 4u)
                        {
                            vec2 _5885 = floor(_5776);
                            vec2 _5695 = _5776 - _5885;
                            ivec2 _5907 = clamp(ivec2(_5885), ivec2(0), ivec2(_5773));
                            float _8244;
                            do
                            {
                                if (_5164 == 0u)
                                {
                                    _8244 = texelFetch(CsmMap0, ivec3(_5907, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 1u)
                                {
                                    _8244 = texelFetch(CsmMap1, ivec3(_5907, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 2u)
                                {
                                    _8244 = texelFetch(CsmMap2, ivec3(_5907, 0).xy, 0).x;
                                    break;
                                }
                                _8244 = texelFetch(CsmMap3, ivec3(_5907, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10634 = clamp(ivec2(_5885) + ivec2(1, 0), ivec2(0), ivec2(_5773));
                            float _10705;
                            do
                            {
                                if (_5164 == 0u)
                                {
                                    _10705 = texelFetch(CsmMap0, ivec3(_10634, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 1u)
                                {
                                    _10705 = texelFetch(CsmMap1, ivec3(_10634, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 2u)
                                {
                                    _10705 = texelFetch(CsmMap2, ivec3(_10634, 0).xy, 0).x;
                                    break;
                                }
                                _10705 = texelFetch(CsmMap3, ivec3(_10634, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10726 = clamp(ivec2(_5885) + ivec2(0, 1), ivec2(0), ivec2(_5773));
                            float _10797;
                            do
                            {
                                if (_5164 == 0u)
                                {
                                    _10797 = texelFetch(CsmMap0, ivec3(_10726, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 1u)
                                {
                                    _10797 = texelFetch(CsmMap1, ivec3(_10726, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 2u)
                                {
                                    _10797 = texelFetch(CsmMap2, ivec3(_10726, 0).xy, 0).x;
                                    break;
                                }
                                _10797 = texelFetch(CsmMap3, ivec3(_10726, 0).xy, 0).x;
                                break;
                            } while(false);
                            ivec2 _10812 = clamp(ivec2(_5885) + ivec2(1), ivec2(0), ivec2(_5773));
                            float _10883;
                            do
                            {
                                if (_5164 == 0u)
                                {
                                    _10883 = texelFetch(CsmMap0, ivec3(_10812, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 1u)
                                {
                                    _10883 = texelFetch(CsmMap1, ivec3(_10812, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 2u)
                                {
                                    _10883 = texelFetch(CsmMap2, ivec3(_10812, 0).xy, 0).x;
                                    break;
                                }
                                _10883 = texelFetch(CsmMap3, ivec3(_10812, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8252 = (((((1.0 - _5695.x) * (1.0 - _5695.y)) * float(_5757 <= _8244)) + ((_5695.x * (1.0 - _5695.y)) * float(_5757 <= _10705))) + (((1.0 - _5695.x) * _5695.y) * float(_5757 <= _10797))) + ((_5695.x * _5695.y) * float(_5757 <= _10883));
                        }
                        else
                        {
                            ivec2 _5949 = clamp(ivec2(floor(_5770)), ivec2(0), ivec2(_5773));
                            float _8240;
                            do
                            {
                                if (_5164 == 0u)
                                {
                                    _8240 = texelFetch(CsmMap0, ivec3(_5949, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 1u)
                                {
                                    _8240 = texelFetch(CsmMap1, ivec3(_5949, 0).xy, 0).x;
                                    break;
                                }
                                if (_5164 == 2u)
                                {
                                    _8240 = texelFetch(CsmMap2, ivec3(_5949, 0).xy, 0).x;
                                    break;
                                }
                                _8240 = texelFetch(CsmMap3, ivec3(_5949, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8252 = float(_5757 <= _8240);
                        }
                        _8250 = _8252;
                    }
                    _8259 = _8250;
                    break;
                } while(false);
                _8260 = mix(_8229, _8259, clamp((i_viewDepth - (_710.Csm.cascades[_8209].splitFar - _5136)) / _5136, 0.0, 1.0));
            }
            else
            {
                _8260 = _8229;
            }
            _8261 = _8260;
            break;
        } while(false);
        _8311 = _8208 * ((i_material.z > 0.5) ? _8261 : 1.0);
    }
    else
    {
        _8311 = vec3(0.0);
    }
    uvec3 _6178 = uvec3(min((uvec2(gl_FragCoord.xy) / uvec2(_1556.ClusterGridData.tileSizePx)), uvec2(_1556.ClusterGridData.gridX - 1u, _1556.ClusterGridData.gridY - 1u)), uint(clamp(floor((log2(max(i_viewDepth, _1556.ClusterGridData.zNear)) * _1556.ClusterGridData.sliceScale) + _1556.ClusterGridData.sliceBias), 0.0, float(_1556.ClusterGridData.gridZ - 1u))));
    uint _6244 = (_6178.x + (_6178.y * _1556.ClusterGridData.gridX)) + ((_6178.z * _1556.ClusterGridData.gridX) * _1556.ClusterGridData.gridY);
    vec3 _8310;
    _8310 = _8311;
    mat4 _7951[6];
    mat4 _7970[6];
    vec3 _8604;
    float _8682;
    float _8700;
    float _8447;
    float _8521;
    for (uint _8309 = 0u; _8309 < LightGrid_1._data[_6244].count; _8521 = _8700, _8447 = _8682, _8310 = _8604, _8309++)
    {
        uint _4780 = LightGrid_1._data[_6244].offset + _8309;
        if (LightIndexList_1._data[_4780] < _1556.ClusterGridData.numPointLights)
        {
            vec3 _6259 = PointLightsBuffer_1._data[LightIndexList_1._data[_4780]].position - i_worldPos;
            float _6261 = length(_6259);
            vec3 _6266 = _6259 / vec3(max(_6261, 9.9999997473787516355514526367188e-05));
            float _6288 = _6261 / PointLightsBuffer_1._data[LightIndexList_1._data[_4780]].radius;
            float _6291 = _6288 * _6288;
            float _6296 = clamp(1.0 - (_6291 * _6291), 0.0, 1.0);
            vec3 _8501;
            do
            {
                float _6331 = clamp(dot(_8200, _6266), 0.0, 1.0);
                if (_6331 <= 0.0)
                {
                    _8501 = vec3(0.0);
                    break;
                }
                vec3 _6340 = normalize(_3740 + _6266);
                float _6346 = max(dot(_8200, _3740), 9.9999997473787516355514526367188e-05);
                float _6351 = clamp(dot(_8200, _6340), 0.0, 1.0);
                vec3 _6362 = mix(vec3(0.039999999105930328369140625), _8202, vec3(i_material.x));
                float _6406 = clamp(1.0 - clamp(dot(_3740, _6340), 0.0, 1.0), 0.0, 1.0);
                float _6409 = _6406 * _6406;
                vec3 _6420 = _6362 + ((vec3(1.0) - _6362) * ((_6409 * _6409) * _6406));
                float _6428 = max(_3747, 0.04500000178813934326171875);
                float _6431 = _6428 * _6428;
                float _6434 = _6431 * _6431;
                float _6442 = max(((_6351 * _6351) * (_6434 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _6456 = max(_3747, 0.04500000178813934326171875);
                float _6463 = ((_6456 * _6456) * _6456) * _6456;
                _8501 = ((((((vec3(1.0) - _6420) * (1.0 - i_material.x)) * _8202) * vec3(0.3183098733425140380859375)) + (_6420 * ((_6434 / ((3.1415927410125732421875 * _6442) * _6442)) * (0.5 / max((_6331 * sqrt(((_6346 * _6346) * (1.0 - _6463)) + _6463)) + (_6346 * sqrt(((_6331 * _6331) * (1.0 - _6463)) + _6463)), 9.9999997473787516355514526367188e-06))))) * ((PointLightsBuffer_1._data[LightIndexList_1._data[_4780]].color * PointLightsBuffer_1._data[LightIndexList_1._data[_4780]].intensity) * ((_6296 * _6296) / max(_6261 * _6261, 9.9999997473787516355514526367188e-05)))) * _6331;
                break;
            } while(false);
            float _8517;
            do
            {
                uint _8502;
                _8502 = 0u;
                bool _8515;
                float _8518;
                SPIRV_CROSS_LOOP
                for (;;)
                {
                    if (_8502 < _1191.pointShadowCount)
                    {
                        if (uint(_1191.PointShadows[_8502].posType.w) != 0u)
                        {
                            uint _6536 = _8502 + uint(1);
                            _8502 = _6536;
                            continue;
                        }
                        vec3 _6522 = _1191.PointShadows[_8502].posType.xyz - PointLightsBuffer_1._data[LightIndexList_1._data[_4780]].position;
                        if (dot(_6522, _6522) > 9.9999999392252902907785028219223e-09)
                        {
                            uint _6536 = _8502 + uint(1);
                            _8502 = _6536;
                            continue;
                        }
                        float _8514;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _8514 = 1.0;
                                break;
                            }
                            vec4 _7968 = _1191.PointShadows[_8502].posType;
                            vec4 _7969 = _1191.PointShadows[_8502].params;
                            _7970[0] = spvWorkaroundRowMajor(_1191.PointShadows[_8502].vp[0u]);
                            _7970[1] = spvWorkaroundRowMajor(_1191.PointShadows[_8502].vp[1u]);
                            _7970[2] = spvWorkaroundRowMajor(_1191.PointShadows[_8502].vp[2u]);
                            _7970[3] = spvWorkaroundRowMajor(_1191.PointShadows[_8502].vp[3u]);
                            _7970[4] = spvWorkaroundRowMajor(_1191.PointShadows[_8502].vp[4u]);
                            _7970[5] = spvWorkaroundRowMajor(_1191.PointShadows[_8502].vp[5u]);
                            vec3 _6607 = i_worldPos + (_8200 * (0.00999999977648258209228515625 + (0.00200000009499490261077880859375 * length(i_worldPos - _1191.PointShadows[_8502].posType.xyz))));
                            vec3 _6612 = _6607 - _1191.PointShadows[_8502].posType.xyz;
                            vec3 _6547 = _6612;
                            uint _8503;
                            if (_7968.w < 0.5)
                            {
                                vec3 _6549 = abs(_6612);
                                uint _8504;
                                if ((_6549.x >= _6549.y) && (_6549.x >= _6549.z))
                                {
                                    _8504 = (_6547.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _8505;
                                    if (_6549.y >= _6549.z)
                                    {
                                        _8505 = (_6547.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _8505 = (_6547.z > 0.0) ? 4u : 5u;
                                    }
                                    _8504 = _8505;
                                }
                                _8503 = _8504;
                            }
                            else
                            {
                                _8503 = 0u;
                            }
                            if (_8503 >= uint(_7969.y))
                            {
                                _8514 = 1.0;
                                break;
                            }
                            vec4 _6550 = vec4(_6607, 1.0) * _7970[_8503];
                            if (_6550.w <= _7969.x)
                            {
                                _8514 = 1.0;
                                break;
                            }
                            float _6681 = _6550.x / _6550.w;
                            float _6686 = _6550.y / _6550.w;
                            if ((_7968.w >= 0.5) && ((abs(_6681) > 1.0) || (abs(_6686) > 1.0)))
                            {
                                _8514 = 1.0;
                                break;
                            }
                            int _6706 = int(_7969.z);
                            int _6718 = clamp(int(roundEven((((clamp(_6681, -1.0, 1.0) * 0.5) + 0.5) * float(_6706)) - 0.5)), 0, _6706 - 1);
                            int _6730 = clamp(int(roundEven(((0.5 - (clamp(_6686, -1.0, 1.0) * 0.5)) * float(_6706)) - 0.5)), 0, _6706 - 1);
                            int _6734 = int(_8503) * _6706;
                            int _6738 = (_6734 + _6706) - 1;
                            float _6743 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _6550.w);
                            int _6759 = clamp(_6718 + (-1), 0, _6706 - 1);
                            int _6771 = clamp(clamp(_6730 + (-1), 0, _6706 - 1) + _6734, _6734, _6738);
                            float _8510;
                            do
                            {
                                if (_8502 == 0u)
                                {
                                    _8510 = texelFetch(PointShadowMap0, ivec3(_6759, _6771, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 1u)
                                {
                                    _8510 = texelFetch(PointShadowMap1, ivec3(_6759, _6771, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 2u)
                                {
                                    _8510 = texelFetch(PointShadowMap2, ivec3(_6759, _6771, 0).xy, 0).x;
                                    break;
                                }
                                _8510 = texelFetch(PointShadowMap3, ivec3(_6759, _6771, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9364 = clamp(_6718, 0, _6706 - 1);
                            int _9369 = clamp(clamp(_6730 + (-1), 0, _6706 - 1) + _6734, _6734, _6738);
                            float _9426;
                            do
                            {
                                if (_8502 == 0u)
                                {
                                    _9426 = texelFetch(PointShadowMap0, ivec3(_9364, _9369, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 1u)
                                {
                                    _9426 = texelFetch(PointShadowMap1, ivec3(_9364, _9369, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 2u)
                                {
                                    _9426 = texelFetch(PointShadowMap2, ivec3(_9364, _9369, 0).xy, 0).x;
                                    break;
                                }
                                _9426 = texelFetch(PointShadowMap3, ivec3(_9364, _9369, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9441 = clamp(_6718 + 1, 0, _6706 - 1);
                            int _9446 = clamp(clamp(_6730 + (-1), 0, _6706 - 1) + _6734, _6734, _6738);
                            float _9503;
                            do
                            {
                                if (_8502 == 0u)
                                {
                                    _9503 = texelFetch(PointShadowMap0, ivec3(_9441, _9446, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 1u)
                                {
                                    _9503 = texelFetch(PointShadowMap1, ivec3(_9441, _9446, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 2u)
                                {
                                    _9503 = texelFetch(PointShadowMap2, ivec3(_9441, _9446, 0).xy, 0).x;
                                    break;
                                }
                                _9503 = texelFetch(PointShadowMap3, ivec3(_9441, _9446, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9522 = clamp(_6718 + (-1), 0, _6706 - 1);
                            int _9527 = clamp(clamp(_6730, 0, _6706 - 1) + _6734, _6734, _6738);
                            float _9584;
                            do
                            {
                                if (_8502 == 0u)
                                {
                                    _9584 = texelFetch(PointShadowMap0, ivec3(_9522, _9527, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 1u)
                                {
                                    _9584 = texelFetch(PointShadowMap1, ivec3(_9522, _9527, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 2u)
                                {
                                    _9584 = texelFetch(PointShadowMap2, ivec3(_9522, _9527, 0).xy, 0).x;
                                    break;
                                }
                                _9584 = texelFetch(PointShadowMap3, ivec3(_9522, _9527, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9597 = clamp(_6718, 0, _6706 - 1);
                            int _9602 = clamp(clamp(_6730, 0, _6706 - 1) + _6734, _6734, _6738);
                            float _9659;
                            do
                            {
                                if (_8502 == 0u)
                                {
                                    _9659 = texelFetch(PointShadowMap0, ivec3(_9597, _9602, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 1u)
                                {
                                    _9659 = texelFetch(PointShadowMap1, ivec3(_9597, _9602, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 2u)
                                {
                                    _9659 = texelFetch(PointShadowMap2, ivec3(_9597, _9602, 0).xy, 0).x;
                                    break;
                                }
                                _9659 = texelFetch(PointShadowMap3, ivec3(_9597, _9602, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9672 = clamp(_6718 + 1, 0, _6706 - 1);
                            int _9677 = clamp(clamp(_6730, 0, _6706 - 1) + _6734, _6734, _6738);
                            float _9734;
                            do
                            {
                                if (_8502 == 0u)
                                {
                                    _9734 = texelFetch(PointShadowMap0, ivec3(_9672, _9677, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 1u)
                                {
                                    _9734 = texelFetch(PointShadowMap1, ivec3(_9672, _9677, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 2u)
                                {
                                    _9734 = texelFetch(PointShadowMap2, ivec3(_9672, _9677, 0).xy, 0).x;
                                    break;
                                }
                                _9734 = texelFetch(PointShadowMap3, ivec3(_9672, _9677, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9756 = clamp(_6718 + (-1), 0, _6706 - 1);
                            int _9761 = clamp(clamp(_6730 + 1, 0, _6706 - 1) + _6734, _6734, _6738);
                            float _9818;
                            do
                            {
                                if (_8502 == 0u)
                                {
                                    _9818 = texelFetch(PointShadowMap0, ivec3(_9756, _9761, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 1u)
                                {
                                    _9818 = texelFetch(PointShadowMap1, ivec3(_9756, _9761, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 2u)
                                {
                                    _9818 = texelFetch(PointShadowMap2, ivec3(_9756, _9761, 0).xy, 0).x;
                                    break;
                                }
                                _9818 = texelFetch(PointShadowMap3, ivec3(_9756, _9761, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9831 = clamp(_6718, 0, _6706 - 1);
                            int _9836 = clamp(clamp(_6730 + 1, 0, _6706 - 1) + _6734, _6734, _6738);
                            float _9893;
                            do
                            {
                                if (_8502 == 0u)
                                {
                                    _9893 = texelFetch(PointShadowMap0, ivec3(_9831, _9836, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 1u)
                                {
                                    _9893 = texelFetch(PointShadowMap1, ivec3(_9831, _9836, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 2u)
                                {
                                    _9893 = texelFetch(PointShadowMap2, ivec3(_9831, _9836, 0).xy, 0).x;
                                    break;
                                }
                                _9893 = texelFetch(PointShadowMap3, ivec3(_9831, _9836, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9906 = clamp(_6718 + 1, 0, _6706 - 1);
                            int _9911 = clamp(clamp(_6730 + 1, 0, _6706 - 1) + _6734, _6734, _6738);
                            float _9968;
                            do
                            {
                                if (_8502 == 0u)
                                {
                                    _9968 = texelFetch(PointShadowMap0, ivec3(_9906, _9911, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 1u)
                                {
                                    _9968 = texelFetch(PointShadowMap1, ivec3(_9906, _9911, 0).xy, 0).x;
                                    break;
                                }
                                if (_8502 == 2u)
                                {
                                    _9968 = texelFetch(PointShadowMap2, ivec3(_9906, _9911, 0).xy, 0).x;
                                    break;
                                }
                                _9968 = texelFetch(PointShadowMap3, ivec3(_9906, _9911, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8514 = ((((((((float(_8510 >= (_6550.w - _6743)) + float(_9426 >= (_6550.w - _6743))) + float(_9503 >= (_6550.w - _6743))) + float(_9584 >= (_6550.w - _6743))) + float(_9659 >= (_6550.w - _6743))) + float(_9734 >= (_6550.w - _6743))) + float(_9818 >= (_6550.w - _6743))) + float(_9893 >= (_6550.w - _6743))) + float(_9968 >= (_6550.w - _6743))) * 0.111111111938953399658203125;
                            break;
                        } while(false);
                        _8518 = _8514;
                        _8515 = true;
                        break;
                    }
                    else
                    {
                        _8518 = _8521;
                        _8515 = false;
                        break;
                    }
                }
                if (_8515)
                {
                    _8517 = _8518;
                    break;
                }
                _8517 = 1.0;
                break;
            } while(false);
            _8700 = _8517;
            _8682 = _8447;
            _8604 = _8310 + (_8501 * _8517);
        }
        else
        {
            uint _4825 = LightIndexList_1._data[_4780] - _1556.ClusterGridData.numPointLights;
            vec3 _6885 = SpotLightsBuffer_1._data[_4825].position - i_worldPos;
            float _6887 = length(_6885);
            vec3 _6892 = _6885 / vec3(max(_6887, 9.9999997473787516355514526367188e-05));
            float _6926 = _6887 / SpotLightsBuffer_1._data[_4825].radius;
            float _6929 = _6926 * _6926;
            float _6934 = clamp(1.0 - (_6929 * _6929), 0.0, 1.0);
            float _6951 = clamp((dot(-_6892, SpotLightsBuffer_1._data[_4825].direction) * SpotLightsBuffer_1._data[_4825].spotScale) + SpotLightsBuffer_1._data[_4825].spotOffset, 0.0, 1.0);
            vec3 _8427;
            do
            {
                float _6981 = clamp(dot(_8200, _6892), 0.0, 1.0);
                if (_6981 <= 0.0)
                {
                    _8427 = vec3(0.0);
                    break;
                }
                vec3 _6990 = normalize(_3740 + _6892);
                float _6996 = max(dot(_8200, _3740), 9.9999997473787516355514526367188e-05);
                float _7001 = clamp(dot(_8200, _6990), 0.0, 1.0);
                vec3 _7012 = mix(vec3(0.039999999105930328369140625), _8202, vec3(i_material.x));
                float _7056 = clamp(1.0 - clamp(dot(_3740, _6990), 0.0, 1.0), 0.0, 1.0);
                float _7059 = _7056 * _7056;
                vec3 _7070 = _7012 + ((vec3(1.0) - _7012) * ((_7059 * _7059) * _7056));
                float _7078 = max(_3747, 0.04500000178813934326171875);
                float _7081 = _7078 * _7078;
                float _7084 = _7081 * _7081;
                float _7092 = max(((_7001 * _7001) * (_7084 - 1.0)) + 1.0, 9.9999997473787516355514526367188e-06);
                float _7106 = max(_3747, 0.04500000178813934326171875);
                float _7113 = ((_7106 * _7106) * _7106) * _7106;
                _8427 = ((((((vec3(1.0) - _7070) * (1.0 - i_material.x)) * _8202) * vec3(0.3183098733425140380859375)) + (_7070 * ((_7084 / ((3.1415927410125732421875 * _7092) * _7092)) * (0.5 / max((_6981 * sqrt(((_6996 * _6996) * (1.0 - _7113)) + _7113)) + (_6996 * sqrt(((_6981 * _6981) * (1.0 - _7113)) + _7113)), 9.9999997473787516355514526367188e-06))))) * ((SpotLightsBuffer_1._data[_4825].color * SpotLightsBuffer_1._data[_4825].intensity) * (((_6934 * _6934) / max(_6887 * _6887, 9.9999997473787516355514526367188e-05)) * (_6951 * _6951)))) * _6981;
                break;
            } while(false);
            uint _4853 = LightIndexList_1._data[_4780] - _1556.ClusterGridData.numPointLights;
            float _8443;
            do
            {
                uint _8428;
                _8428 = 0u;
                bool _8441;
                float _8444;
                SPIRV_CROSS_LOOP
                for (;;)
                {
                    if (_8428 < _1191.pointShadowCount)
                    {
                        if (uint(_1191.PointShadows[_8428].posType.w) != 1u)
                        {
                            uint _7186 = _8428 + uint(1);
                            _8428 = _7186;
                            continue;
                        }
                        vec3 _7172 = _1191.PointShadows[_8428].posType.xyz - SpotLightsBuffer_1._data[_4853].position;
                        if (dot(_7172, _7172) > 9.9999999392252902907785028219223e-09)
                        {
                            uint _7186 = _8428 + uint(1);
                            _8428 = _7186;
                            continue;
                        }
                        float _8440;
                        do
                        {
                            if (i_material.z < 0.5)
                            {
                                _8440 = 1.0;
                                break;
                            }
                            vec4 _7949 = _1191.PointShadows[_8428].posType;
                            vec4 _7950 = _1191.PointShadows[_8428].params;
                            _7951[0] = spvWorkaroundRowMajor(_1191.PointShadows[_8428].vp[0u]);
                            _7951[1] = spvWorkaroundRowMajor(_1191.PointShadows[_8428].vp[1u]);
                            _7951[2] = spvWorkaroundRowMajor(_1191.PointShadows[_8428].vp[2u]);
                            _7951[3] = spvWorkaroundRowMajor(_1191.PointShadows[_8428].vp[3u]);
                            _7951[4] = spvWorkaroundRowMajor(_1191.PointShadows[_8428].vp[4u]);
                            _7951[5] = spvWorkaroundRowMajor(_1191.PointShadows[_8428].vp[5u]);
                            vec3 _7257 = i_worldPos + (_8200 * (0.00999999977648258209228515625 + (0.00200000009499490261077880859375 * length(i_worldPos - _1191.PointShadows[_8428].posType.xyz))));
                            vec3 _7262 = _7257 - _1191.PointShadows[_8428].posType.xyz;
                            vec3 _7197 = _7262;
                            uint _8429;
                            if (_7949.w < 0.5)
                            {
                                vec3 _7199 = abs(_7262);
                                uint _8430;
                                if ((_7199.x >= _7199.y) && (_7199.x >= _7199.z))
                                {
                                    _8430 = (_7197.x > 0.0) ? 0u : 1u;
                                }
                                else
                                {
                                    uint _8431;
                                    if (_7199.y >= _7199.z)
                                    {
                                        _8431 = (_7197.y > 0.0) ? 2u : 3u;
                                    }
                                    else
                                    {
                                        _8431 = (_7197.z > 0.0) ? 4u : 5u;
                                    }
                                    _8430 = _8431;
                                }
                                _8429 = _8430;
                            }
                            else
                            {
                                _8429 = 0u;
                            }
                            if (_8429 >= uint(_7950.y))
                            {
                                _8440 = 1.0;
                                break;
                            }
                            vec4 _7200 = vec4(_7257, 1.0) * _7951[_8429];
                            if (_7200.w <= _7950.x)
                            {
                                _8440 = 1.0;
                                break;
                            }
                            float _7331 = _7200.x / _7200.w;
                            float _7336 = _7200.y / _7200.w;
                            if ((_7949.w >= 0.5) && ((abs(_7331) > 1.0) || (abs(_7336) > 1.0)))
                            {
                                _8440 = 1.0;
                                break;
                            }
                            int _7356 = int(_7950.z);
                            int _7368 = clamp(int(roundEven((((clamp(_7331, -1.0, 1.0) * 0.5) + 0.5) * float(_7356)) - 0.5)), 0, _7356 - 1);
                            int _7380 = clamp(int(roundEven(((0.5 - (clamp(_7336, -1.0, 1.0) * 0.5)) * float(_7356)) - 0.5)), 0, _7356 - 1);
                            int _7384 = int(_8429) * _7356;
                            int _7388 = (_7384 + _7356) - 1;
                            float _7393 = 0.0199999995529651641845703125 + (0.00150000001303851604461669921875 * _7200.w);
                            int _7409 = clamp(_7368 + (-1), 0, _7356 - 1);
                            int _7421 = clamp(clamp(_7380 + (-1), 0, _7356 - 1) + _7384, _7384, _7388);
                            float _8436;
                            do
                            {
                                if (_8428 == 0u)
                                {
                                    _8436 = texelFetch(PointShadowMap0, ivec3(_7409, _7421, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 1u)
                                {
                                    _8436 = texelFetch(PointShadowMap1, ivec3(_7409, _7421, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 2u)
                                {
                                    _8436 = texelFetch(PointShadowMap2, ivec3(_7409, _7421, 0).xy, 0).x;
                                    break;
                                }
                                _8436 = texelFetch(PointShadowMap3, ivec3(_7409, _7421, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8742 = clamp(_7368, 0, _7356 - 1);
                            int _8747 = clamp(clamp(_7380 + (-1), 0, _7356 - 1) + _7384, _7384, _7388);
                            float _8804;
                            do
                            {
                                if (_8428 == 0u)
                                {
                                    _8804 = texelFetch(PointShadowMap0, ivec3(_8742, _8747, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 1u)
                                {
                                    _8804 = texelFetch(PointShadowMap1, ivec3(_8742, _8747, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 2u)
                                {
                                    _8804 = texelFetch(PointShadowMap2, ivec3(_8742, _8747, 0).xy, 0).x;
                                    break;
                                }
                                _8804 = texelFetch(PointShadowMap3, ivec3(_8742, _8747, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8819 = clamp(_7368 + 1, 0, _7356 - 1);
                            int _8824 = clamp(clamp(_7380 + (-1), 0, _7356 - 1) + _7384, _7384, _7388);
                            float _8881;
                            do
                            {
                                if (_8428 == 0u)
                                {
                                    _8881 = texelFetch(PointShadowMap0, ivec3(_8819, _8824, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 1u)
                                {
                                    _8881 = texelFetch(PointShadowMap1, ivec3(_8819, _8824, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 2u)
                                {
                                    _8881 = texelFetch(PointShadowMap2, ivec3(_8819, _8824, 0).xy, 0).x;
                                    break;
                                }
                                _8881 = texelFetch(PointShadowMap3, ivec3(_8819, _8824, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8900 = clamp(_7368 + (-1), 0, _7356 - 1);
                            int _8905 = clamp(clamp(_7380, 0, _7356 - 1) + _7384, _7384, _7388);
                            float _8962;
                            do
                            {
                                if (_8428 == 0u)
                                {
                                    _8962 = texelFetch(PointShadowMap0, ivec3(_8900, _8905, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 1u)
                                {
                                    _8962 = texelFetch(PointShadowMap1, ivec3(_8900, _8905, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 2u)
                                {
                                    _8962 = texelFetch(PointShadowMap2, ivec3(_8900, _8905, 0).xy, 0).x;
                                    break;
                                }
                                _8962 = texelFetch(PointShadowMap3, ivec3(_8900, _8905, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _8975 = clamp(_7368, 0, _7356 - 1);
                            int _8980 = clamp(clamp(_7380, 0, _7356 - 1) + _7384, _7384, _7388);
                            float _9037;
                            do
                            {
                                if (_8428 == 0u)
                                {
                                    _9037 = texelFetch(PointShadowMap0, ivec3(_8975, _8980, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 1u)
                                {
                                    _9037 = texelFetch(PointShadowMap1, ivec3(_8975, _8980, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 2u)
                                {
                                    _9037 = texelFetch(PointShadowMap2, ivec3(_8975, _8980, 0).xy, 0).x;
                                    break;
                                }
                                _9037 = texelFetch(PointShadowMap3, ivec3(_8975, _8980, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9050 = clamp(_7368 + 1, 0, _7356 - 1);
                            int _9055 = clamp(clamp(_7380, 0, _7356 - 1) + _7384, _7384, _7388);
                            float _9112;
                            do
                            {
                                if (_8428 == 0u)
                                {
                                    _9112 = texelFetch(PointShadowMap0, ivec3(_9050, _9055, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 1u)
                                {
                                    _9112 = texelFetch(PointShadowMap1, ivec3(_9050, _9055, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 2u)
                                {
                                    _9112 = texelFetch(PointShadowMap2, ivec3(_9050, _9055, 0).xy, 0).x;
                                    break;
                                }
                                _9112 = texelFetch(PointShadowMap3, ivec3(_9050, _9055, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9134 = clamp(_7368 + (-1), 0, _7356 - 1);
                            int _9139 = clamp(clamp(_7380 + 1, 0, _7356 - 1) + _7384, _7384, _7388);
                            float _9196;
                            do
                            {
                                if (_8428 == 0u)
                                {
                                    _9196 = texelFetch(PointShadowMap0, ivec3(_9134, _9139, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 1u)
                                {
                                    _9196 = texelFetch(PointShadowMap1, ivec3(_9134, _9139, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 2u)
                                {
                                    _9196 = texelFetch(PointShadowMap2, ivec3(_9134, _9139, 0).xy, 0).x;
                                    break;
                                }
                                _9196 = texelFetch(PointShadowMap3, ivec3(_9134, _9139, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9209 = clamp(_7368, 0, _7356 - 1);
                            int _9214 = clamp(clamp(_7380 + 1, 0, _7356 - 1) + _7384, _7384, _7388);
                            float _9271;
                            do
                            {
                                if (_8428 == 0u)
                                {
                                    _9271 = texelFetch(PointShadowMap0, ivec3(_9209, _9214, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 1u)
                                {
                                    _9271 = texelFetch(PointShadowMap1, ivec3(_9209, _9214, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 2u)
                                {
                                    _9271 = texelFetch(PointShadowMap2, ivec3(_9209, _9214, 0).xy, 0).x;
                                    break;
                                }
                                _9271 = texelFetch(PointShadowMap3, ivec3(_9209, _9214, 0).xy, 0).x;
                                break;
                            } while(false);
                            int _9284 = clamp(_7368 + 1, 0, _7356 - 1);
                            int _9289 = clamp(clamp(_7380 + 1, 0, _7356 - 1) + _7384, _7384, _7388);
                            float _9346;
                            do
                            {
                                if (_8428 == 0u)
                                {
                                    _9346 = texelFetch(PointShadowMap0, ivec3(_9284, _9289, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 1u)
                                {
                                    _9346 = texelFetch(PointShadowMap1, ivec3(_9284, _9289, 0).xy, 0).x;
                                    break;
                                }
                                if (_8428 == 2u)
                                {
                                    _9346 = texelFetch(PointShadowMap2, ivec3(_9284, _9289, 0).xy, 0).x;
                                    break;
                                }
                                _9346 = texelFetch(PointShadowMap3, ivec3(_9284, _9289, 0).xy, 0).x;
                                break;
                            } while(false);
                            _8440 = ((((((((float(_8436 >= (_7200.w - _7393)) + float(_8804 >= (_7200.w - _7393))) + float(_8881 >= (_7200.w - _7393))) + float(_8962 >= (_7200.w - _7393))) + float(_9037 >= (_7200.w - _7393))) + float(_9112 >= (_7200.w - _7393))) + float(_9196 >= (_7200.w - _7393))) + float(_9271 >= (_7200.w - _7393))) + float(_9346 >= (_7200.w - _7393))) * 0.111111111938953399658203125;
                            break;
                        } while(false);
                        _8444 = _8440;
                        _8441 = true;
                        break;
                    }
                    else
                    {
                        _8444 = _8447;
                        _8441 = false;
                        break;
                    }
                }
                if (_8441)
                {
                    _8443 = _8444;
                    break;
                }
                _8443 = 1.0;
                break;
            } while(false);
            _8700 = _8521;
            _8682 = _8443;
            _8604 = _8310 + (_8427 * _8443);
        }
    }
    vec3 _3863 = (((((((vec3(1.0) - min(_3788, vec3(1.0))) * (1.0 - i_material.x)) * _8202) * max(_4439, vec3(0.0))) + (_3788 * (max(_4526, vec3(0.0)) + _8207))) * _3767) + _8310) + i_emissive;
    vec3 _8402;
    if (_3544 == 1)
    {
        _8402 = _8202 + i_emissive;
    }
    else
    {
        vec3 _8403;
        if (_3544 == 2)
        {
            vec3 _3880 = -_1513.SunLight.direction;
            bvec3 _3881 = bvec3(_1503.Globals.hasSun != 0u);
            vec3 _3882 = vec3(_3881.x ? _3880.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _3881.y ? _3880.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _3881.z ? _3880.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
            vec3 _3890 = _1513.SunLight.color * _1513.SunLight.intensity;
            bvec3 _3891 = bvec3(_1503.Globals.hasSun != 0u);
            float _7535 = clamp(dot(_8200, normalize(_3740 + _3882)), 0.0, 1.0);
            float _7553 = ((_7535 * _7535) * (-0.999997437000274658203125)) + 1.0;
            _8403 = _3863 + ((vec3(_3891.x ? _3890.x : vec3(1.0).x, _3891.y ? _3890.y : vec3(1.0).y, _3891.z ? _3890.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _7553) * _7553, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_8200, _3740), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_8200, _3882), 0.0, 1.0));
        }
        else
        {
            vec3 _8404;
            if (_3544 == 3)
            {
                vec3 _7574 = reflect(-_3740, _8200);
                vec3 _7605 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7574.y, 0.0, 1.0), 0.64999997615814208984375)));
                vec3 _7614 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7574.y * (-2.5), 0.0, 1.0)));
                bvec3 _7615 = bvec3(_7574.y >= 0.0);
                vec3 _7623 = mix(vec3(0.07999999821186065673828125), _8202, vec3(0.85000002384185791015625));
                _8404 = (_3863 * 0.3499999940395355224609375) + ((vec3(_7615.x ? _7605.x : _7614.x, _7615.y ? _7605.y : _7614.y, _7615.z ? _7605.z : _7614.z) * (_7623 + ((vec3(1.0) - _7623) * pow(clamp(1.0 - clamp(dot(_8200, _3740), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (_3747 * 0.75)));
            }
            else
            {
                vec3 _8405;
                if (_3544 == 4)
                {
                    _8405 = (_8202 * (0.3499999940395355224609375 + (pow(1.0 - clamp(dot(_8200, _3740), 0.0, 1.0), 2.5) * 2.599999904632568359375))) * (0.7200000286102294921875 + (0.2800000011920928955078125 * sin(i_worldPos.y * 24.0)));
                }
                else
                {
                    vec3 _8406;
                    if (_3544 == 5)
                    {
                        vec3 _3935 = -_1513.SunLight.direction;
                        bvec3 _3936 = bvec3(_1503.Globals.hasSun != 0u);
                        vec3 _3937 = vec3(_3936.x ? _3935.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _3936.y ? _3935.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _3936.z ? _3935.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
                        vec3 _3945 = _1513.SunLight.color * _1513.SunLight.intensity;
                        bvec3 _3946 = bvec3(_1503.Globals.hasSun != 0u);
                        vec3 _3947 = vec3(_3946.x ? _3945.x : vec3(1.0).x, _3946.y ? _3945.y : vec3(1.0).y, _3946.z ? _3945.z : vec3(1.0).z);
                        float _7677 = dot(_8200, _3937);
                        _8406 = ((((_8202 * _3947) * ((_7677 > 0.550000011920928955078125) ? 1.0 : ((_7677 > 0.119999997317790985107421875) ? 0.579999983310699462890625 : 0.23999999463558197021484375))) + (_3947 * ((step(0.959999978542327880859375, clamp(dot(_8200, normalize(_3740 + _3937)), 0.0, 1.0)) * 0.449999988079071044921875) + (smoothstep(0.64999997615814208984375, 0.949999988079071044921875, 1.0 - clamp(dot(_8200, _3740), 0.0, 1.0)) * 0.25)))) * _3767) + i_emissive;
                    }
                    else
                    {
                        vec3 _8407;
                        if (_3544 == 6)
                        {
                            vec3 _7726 = _8202 * 2.2000000476837158203125;
                            bvec3 _7727 = bvec3(((i_emissive.x + i_emissive.y) + i_emissive.z) > 9.9999997473787516355514526367188e-05);
                            _8407 = vec3(_7727.x ? i_emissive.x : _7726.x, _7727.y ? i_emissive.y : _7726.y, _7727.z ? i_emissive.z : _7726.z);
                        }
                        else
                        {
                            _8407 = _3863;
                        }
                        _8406 = _8407;
                    }
                    _8405 = _8406;
                }
                _8404 = _8405;
            }
            _8403 = _8404;
        }
        _8402 = _8403;
    }
    vec3 _8416;
    if (_3549 > 0.0040000001899898052215576171875)
    {
        vec3 _3984 = -_1513.SunLight.direction;
        bvec3 _3985 = bvec3(_1503.Globals.hasSun != 0u);
        vec3 _3986 = vec3(_3985.x ? _3984.x : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).x, _3985.y ? _3984.y : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).y, _3985.z ? _3984.z : vec3(0.4239991605281829833984375, 0.847998321056365966796875, 0.317999362945556640625).z);
        vec3 _3994 = _1513.SunLight.color * _1513.SunLight.intensity;
        bvec3 _3995 = bvec3(_1503.Globals.hasSun != 0u);
        float _7748 = clamp(dot(_8200, normalize(_3740 + _3986)), 0.0, 1.0);
        float _7766 = ((_7748 * _7748) * (-0.999997437000274658203125)) + 1.0;
        vec3 _7787 = reflect(-_3740, _8200);
        vec3 _7818 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7787.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _7827 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7787.y * (-2.5), 0.0, 1.0)));
        bvec3 _7828 = bvec3(_7787.y >= 0.0);
        _8416 = _8402 + ((((vec3(_3995.x ? _3994.x : vec3(1.0).x, _3995.y ? _3994.y : vec3(1.0).y, _3995.z ? _3994.z : vec3(1.0).z) * (((2.5599997570679988712072372436523e-06 / max((3.1415927410125732421875 * _7766) * _7766, 9.9999997473787516355514526367188e-06)) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - clamp(dot(_8200, _3740), 0.0, 1.0), 5.0)))) * 0.25)) * clamp(dot(_8200, _3986), 0.0, 1.0)) + ((((vec3(_7828.x ? _7818.x : _7827.x, _7828.y ? _7818.y : _7827.y, _7828.z ? _7818.z : _7827.z) * (vec3(0.862000048160552978515625) + (vec3(0.137999951839447021484375) * pow(clamp(1.0 - clamp(dot(_8200, _3740), 0.0, 1.0), 0.0, 1.0), 5.0)))) * 0.954999983310699462890625) * (0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _3772, 5.0)))) * 0.550000011920928955078125)) * _3549);
    }
    else
    {
        _8416 = _8402;
    }
    vec3 _8418;
    float _8425;
    if (_3554 > 0.0040000001899898052215576171875)
    {
        float _4030 = 0.039999999105930328369140625 + (0.959999978542327880859375 * pow(1.0 - _3772, 5.0));
        vec3 _7858 = reflect(-_3740, _8200);
        vec3 _7889 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.180000007152557373046875, 0.36000001430511474609375, 0.7200000286102294921875), vec3(pow(clamp(_7858.y, 0.0, 1.0), 0.64999997615814208984375)));
        vec3 _7898 = mix(vec3(0.62000000476837158203125, 0.7400000095367431640625, 0.89999997615814208984375), vec3(0.14000000059604644775390625, 0.1599999964237213134765625, 0.20000000298023223876953125), vec3(clamp(_7858.y * (-2.5), 0.0, 1.0)));
        bvec3 _7899 = bvec3(_7858.y >= 0.0);
        vec3 _7907 = mix(vec3(0.07999999821186065673828125), mix(_8202, vec3(1.0), vec3(_4030)), vec3(0.85000002384185791015625));
        _8425 = mix(i_baseColor.w, clamp((_4030 * 0.85000002384185791015625) + 0.14000000059604644775390625, 0.14000000059604644775390625, 0.959999978542327880859375), _3554);
        _8418 = mix(_8416, (((vec3(_7899.x ? _7889.x : _7898.x, _7899.y ? _7889.y : _7898.y, _7899.z ? _7889.z : _7898.z) * (_7907 + ((vec3(1.0) - _7907) * pow(clamp(1.0 - clamp(dot(_8200, _3740), 0.0, 1.0), 0.0, 1.0), 5.0)))) * (1.0 - (max(_3747 * 0.5, 0.039999999105930328369140625) * 0.75))) * 0.85000002384185791015625) + (_8416 * 0.3499999940395355224609375), vec3(_3554));
    }
    else
    {
        _8425 = i_baseColor.w;
        _8418 = _8416;
    }
    vec3 _8420;
    if (i_fogParams.z > 0.0)
    {
        _8420 = mix(_8418, i_fogColor.xyz, vec3(clamp((length(i_toCam) - i_fogParams.x) / max(i_fogParams.y - i_fogParams.x, 0.001000000047497451305389404296875), 0.0, 1.0) * i_fogParams.z));
    }
    else
    {
        _8420 = _8418;
    }
    vec3 _8422;
    if ((i_aerialColor.w > 0.0) && (i_aerialParams.w > 0.0))
    {
        vec3 _8421;
        if (_1503.Globals.hasSun != 0u)
        {
            _8421 = mix(i_aerialColor.xyz, _1513.SunLight.color * 1.14999997615814208984375, vec3(pow(clamp(dot(-_3740, -_1513.SunLight.direction), 0.0, 1.0), 8.0) * 0.3499999940395355224609375));
        }
        else
        {
            _8421 = i_aerialColor.xyz;
        }
        _8422 = mix(_8420, _8421, vec3(clamp((1.0 - exp(((-max(length(i_toCam) - i_aerialParams.x, 0.0)) * i_aerialColor.w) * exp((-max(i_worldPos.y - i_aerialParams.y, 0.0)) * i_aerialParams.z))) * i_aerialParams.w, 0.0, 1.0)));
    }
    else
    {
        _8422 = _8420;
    }
    _entryPointOutput = vec4(clamp((_8422 * ((_8422 * 2.5099999904632568359375) + vec3(0.02999999932944774627685546875))) / ((_8422 * ((_8422 * 2.4300000667572021484375) + vec3(0.589999973773956298828125))) + vec3(0.14000000059604644775390625)), vec3(0.0), vec3(1.0)), _8425);
}

