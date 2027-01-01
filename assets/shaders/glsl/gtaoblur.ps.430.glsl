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

const vec2 _133[8] = vec2[](vec2(1.0, 0.0), vec2(0.707099974155426025390625), vec2(0.0, 1.0), vec2(-0.707099974155426025390625, 0.707099974155426025390625), vec2(-1.0, 0.0), vec2(-0.707099974155426025390625), vec2(0.0, -1.0), vec2(0.707099974155426025390625, -0.707099974155426025390625));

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
} _46;

uniform sampler2D GBuf;
uniform sampler2D RawAo;

layout(location = 0) out float _entryPointOutput;

void main()
{
    float _715;
    do
    {
        ivec2 _398 = ivec2(gl_FragCoord.xy);
        vec4 _537 = texelFetch(GBuf, ivec3(clamp(_398 * ivec2(2), ivec2(0), ivec2(_46.Size) - ivec2(1)), 0).xy, 0);
        float _538 = _537.w;
        if (_538 <= 0.0)
        {
            _715 = 1.0;
            break;
        }
        float _696;
        float _697;
        _697 = 0.0;
        _696 = 0.0;
        float _712;
        float _713;
        SPIRV_CROSS_UNROLL
        for (int _695 = -1; _695 <= 2; _697 = _713, _696 = _712, _695++)
        {
            _713 = _697;
            _712 = _696;
            float _720;
            float _721;
            SPIRV_CROSS_UNROLL
            for (int _710 = -1; _710 <= 2; _713 = _721, _712 = _720, _710++)
            {
                ivec2 _420 = _398 + ivec2(_710, _695);
                if (any(lessThan(_420, ivec2(0))) || any(greaterThanEqual(_420, ivec2(_46.HalfSize))))
                {
                    _721 = _713;
                    _720 = _712;
                    continue;
                }
                vec4 _563 = texelFetch(GBuf, ivec3(clamp(_420 * ivec2(2), ivec2(0), ivec2(_46.Size) - ivec2(1)), 0).xy, 0);
                float _564 = _563.w;
                if ((_564 <= 0.0) || (abs(_564 - _538) > (_46.BlurDepthRel * _538)))
                {
                    _721 = _713;
                    _720 = _712;
                    continue;
                }
                _721 = _713 + 1.0;
                _720 = _712 + texelFetch(RawAo, ivec3(_420, 0).xy, 0).x;
            }
        }
        float _708;
        float _709;
        if (_46.DenoisePad.x > 0.0)
        {
            ivec2 _481 = ivec2(_46.HalfSize);
            float _576 = _46.DenoisePad.x * 0.25;
            float _702;
            float _704;
            _704 = _697;
            _702 = _696;
            float _701;
            float _703;
            for (int _698 = 0; _698 < 5; _698++, _704 = _703, _702 = _701)
            {
                float _587 = clamp(_576 - float(_698), 0.0, 1.0) * 2.0;
                if (_587 <= 0.0)
                {
                    break;
                }
                _703 = _704;
                _701 = _702;
                float _717;
                float _718;
                for (int _699 = 0; _699 < 8; _703 = _718, _701 = _717, _699++)
                {
                    ivec2 _608 = _398 + ivec2(roundEven(_133[_699] * (3.0 + (2.0 * float(_698)))));
                    if (any(lessThan(_608, ivec2(0))) || any(greaterThanEqual(_608, _481)))
                    {
                        _718 = _703;
                        _717 = _701;
                        continue;
                    }
                    vec4 _688 = texelFetch(GBuf, ivec3(clamp(_608 * ivec2(2), ivec2(0), ivec2(_46.Size) - ivec2(1)), 0).xy, 0);
                    float _689 = _688.w;
                    if ((_689 <= 0.0) || (abs(_689 - _538) > (_46.BlurDepthRel * _538)))
                    {
                        _718 = _703;
                        _717 = _701;
                        continue;
                    }
                    _718 = _703 + _587;
                    _717 = _701 + (texelFetch(RawAo, ivec3(_608, 0).xy, 0).x * _587);
                }
            }
            _709 = _702;
            _708 = _704;
        }
        else
        {
            _709 = _696;
            _708 = _697;
        }
        _715 = (_708 > 0.0) ? (_709 / _708) : texelFetch(RawAo, ivec3(_398, 0).xy, 0).x;
        break;
    } while(false);
    _entryPointOutput = _715;
}

