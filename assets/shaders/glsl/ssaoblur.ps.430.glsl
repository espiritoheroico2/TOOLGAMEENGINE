#version 430

const vec2 _109[8] = vec2[](vec2(1.0, 0.0), vec2(0.707099974155426025390625), vec2(0.0, 1.0), vec2(-0.707099974155426025390625, 0.707099974155426025390625), vec2(-1.0, 0.0), vec2(-0.707099974155426025390625), vec2(0.0, -1.0), vec2(0.707099974155426025390625, -0.707099974155426025390625));

layout(binding = 4, std140) uniform SsaoCB
{
    vec4 Kernel[32];
    float Proj00;
    float Proj11;
    float Proj22;
    float Proj23;
    vec2 InvSize;
    uvec2 Size;
    float Radius;
    float Bias;
    float Power;
    float BlurDepthRel;
    uint KernelSize;
    float BiasPerMeter;
    float FadeStart;
    float FadeEnd;
} _153;

uniform sampler2D GBuf;
uniform sampler2D RawAo;

layout(location = 0) out float _entryPointOutput;

void main()
{
    float _654;
    do
    {
        ivec2 _374 = ivec2(gl_FragCoord.xy);
        vec4 _500 = texelFetch(GBuf, ivec3(_374, 0).xy, 0);
        float _501 = _500.w;
        if (_501 <= 0.0)
        {
            _654 = 1.0;
            break;
        }
        float _635;
        float _636;
        _636 = 0.0;
        _635 = 0.0;
        float _651;
        float _652;
        for (int _634 = -2; _634 <= 1; _636 = _652, _635 = _651, _634++)
        {
            _652 = _636;
            _651 = _635;
            float _659;
            float _660;
            for (int _649 = -2; _649 <= 1; _652 = _660, _651 = _659, _649++)
            {
                ivec2 _395 = _374 + ivec2(_649, _634);
                if (any(lessThan(_395, ivec2(0))) || any(greaterThanEqual(_395, ivec2(_153.Size))))
                {
                    _660 = _652;
                    _659 = _651;
                    continue;
                }
                vec4 _515 = texelFetch(GBuf, ivec3(_395, 0).xy, 0);
                float _516 = _515.w;
                if ((_516 <= 0.0) || (abs(_516 - _501) > (_153.BlurDepthRel * _501)))
                {
                    _660 = _652;
                    _659 = _651;
                    continue;
                }
                _660 = _652 + 1.0;
                _659 = _651 + texelFetch(RawAo, ivec3(_395, 0).xy, 0).x;
            }
        }
        float _647;
        float _648;
        if (_153.Kernel[0].w > 0.0)
        {
            ivec2 _455 = ivec2(_153.Size);
            float _527 = _153.Kernel[0].w * 0.25;
            float _641;
            float _643;
            _643 = _636;
            _641 = _635;
            float _640;
            float _642;
            for (int _637 = 0; _637 < 5; _637++, _643 = _642, _641 = _640)
            {
                float _538 = clamp(_527 - float(_637), 0.0, 1.0) * 2.0;
                if (_538 <= 0.0)
                {
                    break;
                }
                _642 = _643;
                _640 = _641;
                float _656;
                float _657;
                for (int _638 = 0; _638 < 8; _642 = _657, _640 = _656, _638++)
                {
                    ivec2 _559 = _374 + ivec2(roundEven(_109[_638] * (3.0 + (2.0 * float(_637)))));
                    if (any(lessThan(_559, ivec2(0))) || any(greaterThanEqual(_559, _455)))
                    {
                        _657 = _642;
                        _656 = _640;
                        continue;
                    }
                    vec4 _627 = texelFetch(GBuf, ivec3(_559, 0).xy, 0);
                    float _628 = _627.w;
                    if ((_628 <= 0.0) || (abs(_628 - _501) > (_153.BlurDepthRel * _501)))
                    {
                        _657 = _642;
                        _656 = _640;
                        continue;
                    }
                    _657 = _642 + _538;
                    _656 = _640 + (texelFetch(RawAo, ivec3(_559, 0).xy, 0).x * _538);
                }
            }
            _648 = _641;
            _647 = _643;
        }
        else
        {
            _648 = _635;
            _647 = _636;
        }
        _654 = (_647 > 0.0) ? (_648 / _647) : texelFetch(RawAo, ivec3(_374, 0).xy, 0).x;
        break;
    } while(false);
    _entryPointOutput = _654;
}

