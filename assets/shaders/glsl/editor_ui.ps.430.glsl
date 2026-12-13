#version 430

uniform sampler2D uiTex;

layout(location = 0) in vec2 i_uv;
layout(location = 1) in vec4 i_tint;
layout(location = 2) in vec4 i_shape;
layout(location = 3) in vec2 i_mode;
layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    float _639;
    if (i_mode.x > 0.0)
    {
        float _r = clamp(i_mode.x, 0.0, min(i_shape.z, i_shape.w));
        vec2 _384 = abs(i_shape.xy) - (i_shape.zw - vec2(_r));
        float _d = (length(max(_384, vec2(0.0))) + min(max(_384.x, _384.y), 0.0)) - _r;
        float _aa = max(fwidth(_d), 0.0001);
        _639 = clamp(0.5 - _d / _aa, 0.0, 1.0);
    }
    else
    {
        _639 = 1.0;
    }
    uvec2 _353 = uvec2(textureSize(uiTex, 0));
    ivec2 _414 = ivec2(int(_353.x) - 1, int(_353.y) - 1);
    int _418 = int(i_mode.y + 0.5);
    vec4 _365;
    if ((_418 & 1) != 0)
    {
        vec2 _426 = i_uv - vec2(0.5);
        vec2 _359 = fract(_426);
        ivec2 _431 = ivec2(floor(_426));
        _365 = mix(mix(texelFetch(uiTex, ivec3(clamp(_431, ivec2(0), _414), 0).xy, 0), texelFetch(uiTex, ivec3(clamp(_431 + ivec2(1, 0), ivec2(0), _414), 0).xy, 0), vec4(_359.x)), mix(texelFetch(uiTex, ivec3(clamp(_431 + ivec2(0, 1), ivec2(0), _414), 0).xy, 0), texelFetch(uiTex, ivec3(clamp(_431 + ivec2(1), ivec2(0), _414), 0).xy, 0), vec4(_359.x)), vec4(_359.y));
    }
    else
    {
        _365 = texelFetch(uiTex, ivec3(clamp(ivec2(floor(i_uv)), ivec2(0), _414), 0).xy, 0);
    }
    if ((_418 & 2) != 0)
    {
        vec3 _550 = clamp(_365.xyz, vec3(0.0), vec3(1.0));
        vec3 _366 = _550;
        vec3 _576 = _550 * 12.9200000762939453125;
        vec3 _577 = (pow(max(_550, vec3(0.0)), vec3(0.4166666567325592041015625)) * 1.05499994754791259765625) - vec3(0.054999999701976776123046875);
        _365.x = (_366.x <= 0.003130800090730190277099609375) ? _576.x : _577.x;
        _365.y = (_366.y <= 0.003130800090730190277099609375) ? _576.y : _577.y;
        _365.z = (_366.z <= 0.003130800090730190277099609375) ? _576.z : _577.z;
    }
    float _560 = _365.w;
    vec4 _561 = _365;
    vec3 _563 = _561.xyz * _560;
    _365.x = _563.x;
    _365.y = _563.y;
    _365.z = _563.z;
    _entryPointOutput = (_365 * i_tint) * _639;
}

