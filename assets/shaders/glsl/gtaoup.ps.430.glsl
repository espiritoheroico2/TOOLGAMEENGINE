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

layout(binding = 4, std140) uniform GtaoCB
{
    float Proj00;
    float Proj11;
    vec2 InvSize;
    uvec2 Size;
    uvec2 HalfSize;
    float Radius;
    float Bias;
    float BiasPerMeter;
    float Power;
    float FadeStart;
    float FadeEnd;
    float BlurDepthRel;
    float Falloff;
    uint Slices;
    uint Steps;
    vec2 MinMaxRadiusPx;
    vec4 DenoisePad;
} _36;

uniform sampler2D GBuf;
uniform sampler2D RawAo;

layout(location = 0) out float _entryPointOutput;

void main()
{
    float _454;
    do
    {
        ivec2 _275 = ivec2(gl_FragCoord.xy);
        vec4 _406 = texelFetch(GBuf, ivec3(_275, 0).xy, 0);
        float _407 = _406.w;
        if (_407 <= 0.0)
        {
            _454 = 1.0;
            break;
        }
        ivec2 _286 = ivec2(_36.HalfSize) - ivec2(1);
        ivec2 _289 = _275 / ivec2(2);
        vec2 _255 = vec2(_275 & ivec2(1)) * 0.5;
        float _440;
        float _441;
        float _442;
        _442 = 1.0;
        _441 = 0.0;
        _440 = 0.0;
        float _445;
        float _450;
        float _452;
        float _455;
        int _439 = 0;
        float _446 = 1000000015047466219876688855040.0;
        SPIRV_CROSS_UNROLL
        for (; _439 < 2; _442 = _455, _441 = _450, _440 = _452, _439++, _446 = _445)
        {
            _452 = _440;
            _450 = _441;
            _445 = _446;
            _455 = _442;
            float _456;
            float _459;
            float _461;
            float _462;
            SPIRV_CROSS_UNROLL
            for (int _443 = 0; _443 < 2; _452 = _462, _450 = _461, _445 = _459, _443++, _455 = _456)
            {
                ivec2 _310 = min((_289 + ivec2(_443, _439)), _286);
                vec4 _432 = texelFetch(GBuf, ivec3(clamp(_310 * ivec2(2), ivec2(0), ivec2(_36.Size) - ivec2(1)), 0).xy, 0);
                float _433 = _432.w;
                if (_433 <= 0.0)
                {
                    _462 = _452;
                    _461 = _450;
                    _459 = _445;
                    _456 = _455;
                    continue;
                }
                vec4 _329 = texelFetch(RawAo, ivec3(_310, 0).xy, 0);
                float _330 = _329.x;
                float _334 = abs(_433 - _407);
                float _457;
                float _460;
                if (_334 < _445)
                {
                    _460 = _334;
                    _457 = _330;
                }
                else
                {
                    _460 = _445;
                    _457 = _455;
                }
                if (_334 > (_36.BlurDepthRel * _407))
                {
                    _462 = _452;
                    _461 = _450;
                    _459 = _460;
                    _456 = _457;
                    continue;
                }
                float _367 = (((_443 == 0) ? (1.0 - _255.x) : _255.x) * ((_439 == 0) ? (1.0 - _255.y) : _255.y)) + 9.9999997473787516355514526367188e-05;
                _462 = _452 + _367;
                _461 = _450 + (_330 * _367);
                _459 = _460;
                _456 = _457;
            }
        }
        _454 = (_440 > 0.0) ? (_441 / _440) : _442;
        break;
    } while(false);
    _entryPointOutput = _454;
}

