#version 430

const uint _197[16] = uint[](0u, 8u, 2u, 10u, 12u, 4u, 14u, 6u, 3u, 11u, 1u, 9u, 15u, 7u, 13u, 5u);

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
} _148;

uniform sampler2D GBuf;

layout(location = 0) out float _entryPointOutput;

void main()
{
    float _897;
    do
    {
        ivec2 _538 = ivec2(gl_FragCoord.xy);
        vec4 _739 = texelFetch(GBuf, ivec3(_538, 0).xy, 0);
        float _740 = _739.w;
        if (_740 <= 0.0)
        {
            _897 = 1.0;
            break;
        }
        vec2 _741 = (((vec2(_538) + vec2(0.5)) * _148.InvSize) * 2.0) - vec2(1.0);
        _741.y = -_741.y;
        vec3 _774 = vec3((_741.x * _740) / _148.Proj00, (_741.y * _740) / _148.Proj11, -_740);
        vec3 _504 = _774;
        vec2 _793 = (texelFetch(GBuf, ivec3(_538, 0).xy, 0).xy * 2.0) - vec2(1.0);
        vec2 _775 = _793;
        vec3 _795 = vec3(_793, (1.0 - abs(_775.x)) - abs(_775.y));
        if (_795.z < 0.0)
        {
            vec3 _814 = _795;
            float _820 = _795.x;
            float _824 = _795.y;
            vec2 _828 = (vec2(1.0) - abs(_814.yx)) * vec2((_820 >= 0.0) ? 1.0 : (-1.0), (_824 >= 0.0) ? 1.0 : (-1.0));
            _795.x = _828.x;
            _795.y = _828.y;
        }
        vec3 _835 = normalize(_795);
        vec3 _507 = _835;
        bvec3 _554 = bvec3(abs(_507.y) < 0.9900000095367431640625);
        vec3 _559 = normalize(cross(vec3(_554.x ? vec3(0.0, 1.0, 0.0).x : vec3(1.0, 0.0, 0.0).x, _554.y ? vec3(0.0, 1.0, 0.0).y : vec3(1.0, 0.0, 0.0).y, _554.z ? vec3(0.0, 1.0, 0.0).z : vec3(1.0, 0.0, 0.0).z), _835));
        vec3 _562 = cross(_835, _559);
        ivec2 _513 = _538;
        float _850 = float(_197[((_513.y & 3) * 4) + (_513.x & 3)]) * 0.3926990926265716552734375;
        float _566 = cos(_850);
        float _568 = sin(_850);
        vec3 _575 = (_559 * _566) + (_562 * _568);
        vec3 _582 = (_562 * _566) - (_559 * _568);
        float _589 = _148.Bias + (_148.BiasPerMeter * _740);
        float _894;
        _894 = 0.0;
        float _898;
        for (uint _893 = 0u; _893 < _148.KernelSize; _894 = _898, _893++)
        {
            vec3 _521 = _148.Kernel[_893].xyz;
            vec3 _522 = _774 + ((((_575 * _521.x) + (_582 * _521.y)) + (_835 * _521.z)) * _148.Radius);
            if (_522.z >= (-9.9999997473787516355514526367188e-05))
            {
                _898 = _894;
                continue;
            }
            vec2 _647 = vec2((((_522.x * _148.Proj00) / (-_522.z)) * 0.5) + 0.5, 0.5 - (((_522.y * _148.Proj11) / (-_522.z)) * 0.5));
            if (any(lessThan(_647, vec2(0.0))) || any(greaterThanEqual(_647, vec2(1.0))))
            {
                _898 = _894;
                continue;
            }
            vec4 _864 = texelFetch(GBuf, ivec3(ivec2(_647 * vec2(_148.Size)), 0).xy, 0);
            float _865 = _864.w;
            if (_865 <= 0.0)
            {
                _898 = _894;
                continue;
            }
            float _899;
            if ((-_865) >= (_522.z + _589))
            {
                float _869 = clamp(_148.Radius / max(abs(_504.z + _865), 9.9999997473787516355514526367188e-05), 0.0, 1.0);
                _899 = _894 + ((_869 * _869) * (3.0 - (2.0 * _869)));
            }
            else
            {
                _899 = _894;
            }
            _898 = _899;
        }
        float _699 = 1.0 - (_894 / float(_148.KernelSize));
        float _880 = clamp((_740 - _148.FadeStart) / max(_148.FadeEnd - _148.FadeStart, 0.001000000047497451305389404296875), 0.0, 1.0);
        _897 = mix((_148.Power == 1.0) ? _699 : pow(_699, _148.Power), 1.0, (_880 * _880) * (3.0 - (2.0 * _880)));
        break;
    } while(false);
    _entryPointOutput = _897;
}

