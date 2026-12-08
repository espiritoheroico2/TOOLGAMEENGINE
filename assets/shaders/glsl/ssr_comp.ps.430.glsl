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

layout(binding = 4, std140) uniform SsrCB
{
    float Proj00;
    float Proj11;
    vec2 InvSize;
    uvec2 Size;
    uint Steps;
    float MaxDist;
    float Thickness;
    float Strength;
    float RoughCutoff;
    float Blur;
} _114;

uniform sampler2D Src;
uniform sampler2D GBuf;
uniform sampler2D Refl;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec4 _595;
    do
    {
        ivec2 _344 = ivec2(gl_FragCoord.xy);
        vec4 _356 = texelFetch(Src, ivec3(_344, 0).xy, 0);
        vec4 _369 = texelFetch(GBuf, ivec3(_344, 0).xy, 0);
        float _370 = _369.w;
        if ((_370 <= 0.0) || (((uint(texelFetch(GBuf, ivec3(_344, 0).xy, 0).z + 0.5) >> 6u) & 1u) == 0u))
        {
            _595 = vec4(_356.xyz, 1.0);
            break;
        }
        ivec2 _392 = max((ivec2(_114.Size) / ivec2(2)), ivec2(1)) - ivec2(1);
        ivec2 _397 = min((_344 / ivec2(2)), _392);
        vec2 _323 = vec2(_344 & ivec2(1)) * 0.5;
        float _581;
        vec4 _582;
        vec4 _583;
        _583 = vec4(0.0);
        _582 = vec4(0.0);
        _581 = 0.0;
        float _586;
        vec4 _591;
        float _593;
        vec4 _596;
        int _580 = 0;
        float _587 = 1000000015047466219876688855040.0;
        SPIRV_CROSS_UNROLL
        for (; _580 < 2; _583 = _596, _582 = _591, _581 = _593, _580++, _587 = _586)
        {
            _593 = _581;
            _591 = _582;
            _586 = _587;
            _596 = _583;
            vec4 _597;
            float _600;
            vec4 _602;
            float _603;
            SPIRV_CROSS_UNROLL
            for (int _584 = 0; _584 < 2; _593 = _603, _591 = _602, _586 = _600, _584++, _596 = _597)
            {
                ivec2 _418 = min((_397 + ivec2(_584, _580)), _392);
                ivec2 _427 = min((_418 * ivec2(2)), (ivec2(_114.Size) - ivec2(1)));
                vec4 _439 = texelFetch(GBuf, ivec3(_427, 0).xy, 0);
                float _440 = _439.w;
                if ((_440 <= 0.0) || (((uint(texelFetch(GBuf, ivec3(_427, 0).xy, 0).z + 0.5) >> 6u) & 1u) == 0u))
                {
                    _603 = _593;
                    _602 = _591;
                    _600 = _586;
                    _597 = _596;
                    continue;
                }
                vec4 _461 = texelFetch(Refl, ivec3(_418, 0).xy, 0);
                float _465 = abs(_440 - _370);
                vec4 _598;
                float _601;
                if (_465 < _586)
                {
                    _601 = _465;
                    _598 = _461;
                }
                else
                {
                    _601 = _586;
                    _598 = _596;
                }
                if (_465 > (0.1500000059604644775390625 * _370))
                {
                    _603 = _593;
                    _602 = _591;
                    _600 = _601;
                    _597 = _598;
                    continue;
                }
                float _496 = (((_584 == 0) ? (1.0 - _323.x) : _323.x) * ((_580 == 0) ? (1.0 - _323.y) : _323.y)) + 9.9999997473787516355514526367188e-05;
                _603 = _593 + _496;
                _602 = _591 + (_461 * _496);
                _600 = _601;
                _597 = _598;
            }
        }
        vec4 _518 = _582 / vec4(_581);
        bvec4 _520 = bvec4(_581 > 0.0);
        vec4 _521 = vec4(_520.x ? _518.x : _583.x, _520.y ? _518.y : _583.y, _520.z ? _518.z : _583.z, _520.w ? _518.w : _583.w);
        vec4 _337 = _521;
        _595 = vec4((_356.xyz * (1.0 - _337.w)) + _521.xyz, 1.0);
        break;
    } while(false);
    _entryPointOutput = _595;
}

