#version 430

uniform sampler2D uiTex;

layout(location = 0) in vec2 i_uv;
layout(location = 1) in vec4 i_tint;
layout(location = 2) in vec4 i_shape;
layout(location = 3) in vec2 i_mode;
layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    float _667;
    if (i_mode.x > 0.0)
    {
        float _396 = clamp(i_mode.x, 0.0, min(i_shape.z, i_shape.w));
        vec2 _407 = abs(i_shape.xy) - (i_shape.zw - vec2(_396));
        vec2 _366 = _407;
        float _419 = (length(max(_407, vec2(0.0))) + min(max(_366.x, _366.y), 0.0)) - _396;
        _667 = clamp(0.5 - (_419 / max(fwidth(_419), 9.9999997473787516355514526367188e-05)), 0.0, 1.0);
    }
    else
    {
        _667 = 1.0;
    }
    uvec2 _369 = uvec2(textureSize(uiTex, 0));
    ivec2 _441 = ivec2(int(_369.x) - 1, int(_369.y) - 1);
    int _445 = int(i_mode.y + 0.5);
    vec4 _381;
    if ((_445 & 1) != 0)
    {
        vec2 _453 = i_uv - vec2(0.5);
        vec2 _375 = fract(_453);
        ivec2 _458 = ivec2(floor(_453));
        _381 = mix(mix(texelFetch(uiTex, ivec3(clamp(_458, ivec2(0), _441), 0).xy, 0), texelFetch(uiTex, ivec3(clamp(_458 + ivec2(1, 0), ivec2(0), _441), 0).xy, 0), vec4(_375.x)), mix(texelFetch(uiTex, ivec3(clamp(_458 + ivec2(0, 1), ivec2(0), _441), 0).xy, 0), texelFetch(uiTex, ivec3(clamp(_458 + ivec2(1), ivec2(0), _441), 0).xy, 0), vec4(_375.x)), vec4(_375.y));
    }
    else
    {
        _381 = texelFetch(uiTex, ivec3(clamp(ivec2(floor(i_uv)), ivec2(0), _441), 0).xy, 0);
    }
    if ((_445 & 2) != 0)
    {
        vec3 _577 = clamp(_381.xyz, vec3(0.0), vec3(1.0));
        vec3 _382 = _577;
        vec3 _603 = _577 * 12.9200000762939453125;
        vec3 _604 = (pow(max(_577, vec3(0.0)), vec3(0.4166666567325592041015625)) * 1.05499994754791259765625) - vec3(0.054999999701976776123046875);
        _381.x = (_382.x <= 0.003130800090730190277099609375) ? _603.x : _604.x;
        _381.y = (_382.y <= 0.003130800090730190277099609375) ? _603.y : _604.y;
        _381.z = (_382.z <= 0.003130800090730190277099609375) ? _603.z : _604.z;
    }
    float _587 = _381.w;
    vec4 _588 = _381;
    vec3 _590 = _588.xyz * _587;
    _381.x = _590.x;
    _381.y = _590.y;
    _381.z = _590.z;
    _entryPointOutput = (_381 * i_tint) * _667;
}

