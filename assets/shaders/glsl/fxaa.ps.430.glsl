#version 430

layout(binding = 4, std140) uniform FxaaCB
{
    vec4 SizeInfo;
} _76;

uniform sampler2D Src;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec4 _789;
    do
    {
        ivec2 _428 = ivec2(_76.SizeInfo.xy) - ivec2(1);
        ivec2 _603 = clamp(ivec2(gl_FragCoord.xy), ivec2(0), _428);
        vec4 _446 = textureLod(Src, (vec2(_603) + vec2(0.5)) * _76.SizeInfo.zw, 0.0);
        vec4 _376 = _446;
        float _707 = dot(_446.xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _711 = dot(textureLod(Src, (vec2(clamp(_603 + ivec2(-1), ivec2(0), _428)) + vec2(0.5)) * _76.SizeInfo.zw, 0.0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _715 = dot(textureLod(Src, (vec2(clamp(_603 + ivec2(1, -1), ivec2(0), _428)) + vec2(0.5)) * _76.SizeInfo.zw, 0.0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _719 = dot(textureLod(Src, (vec2(clamp(_603 + ivec2(-1, 1), ivec2(0), _428)) + vec2(0.5)) * _76.SizeInfo.zw, 0.0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _723 = dot(textureLod(Src, (vec2(clamp(_603 + ivec2(1), ivec2(0), _428)) + vec2(0.5)) * _76.SizeInfo.zw, 0.0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _483 = min(_707, min(min(_711, _715), min(_719, _723)));
        float _492 = max(_707, max(max(_711, _715), max(_719, _723)));
        if ((_492 - _483) < max(0.03125, _492 * 0.125))
        {
            _789 = _446;
            break;
        }
        vec2 _403;
        _403.x = -((_711 + _715) - (_719 + _723));
        _403.y = (_711 + _719) - (_715 + _723);
        vec2 _540 = _403;
        vec2 _543 = clamp(_540 * (1.0 / (min(abs(_403.x), abs(_403.y)) + max((((_711 + _715) + _719) + _723) * 0.03125, 0.0078125))), vec2(-8.0), vec2(8.0));
        _403 = _543;
        vec2 _545 = vec2(_603);
        vec3 _559 = (textureLod(Src, ((_545 + (_543 * (-0.16666667163372039794921875))) + vec2(0.5)) * _76.SizeInfo.zw, 0.0).xyz + textureLod(Src, ((_545 + (_543 * 0.16666667163372039794921875)) + vec2(0.5)) * _76.SizeInfo.zw, 0.0).xyz) * 0.5;
        vec3 _576 = (_559 * 0.5) + ((textureLod(Src, ((_545 + (_543 * (-0.5))) + vec2(0.5)) * _76.SizeInfo.zw, 0.0).xyz + textureLod(Src, ((_545 + (_543 * 0.5)) + vec2(0.5)) * _76.SizeInfo.zw, 0.0).xyz) * 0.25);
        float _783 = dot(_576, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        bvec3 _588 = bvec3((_783 < _483) || (_783 > _492));
        _789 = vec4(vec3(_588.x ? _559.x : _576.x, _588.y ? _559.y : _576.y, _588.z ? _559.z : _576.z), _376.w);
        break;
    } while(false);
    _entryPointOutput = _789;
}

