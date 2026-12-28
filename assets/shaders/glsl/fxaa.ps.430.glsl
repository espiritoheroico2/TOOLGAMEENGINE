#version 430

layout(binding = 4, std140) uniform FxaaCB
{
    vec4 SizeInfo;
} _97;

uniform sampler2D Src;
uniform sampler2D Src;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec4 _827;
    do
    {
        ivec2 _434 = ivec2(_97.SizeInfo.xy) - ivec2(1);
        ivec2 _609 = clamp(ivec2(gl_FragCoord.xy), ivec2(0), _434);
        vec4 _452 = texelFetch(Src, ivec3(_609, 0).xy, 0);
        vec4 _382 = _452;
        float _745 = dot(_452.xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _749 = dot(texelFetch(Src, ivec3(clamp(_609 + ivec2(-1), ivec2(0), _434), 0).xy, 0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _753 = dot(texelFetch(Src, ivec3(clamp(_609 + ivec2(1, -1), ivec2(0), _434), 0).xy, 0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _757 = dot(texelFetch(Src, ivec3(clamp(_609 + ivec2(-1, 1), ivec2(0), _434), 0).xy, 0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _761 = dot(texelFetch(Src, ivec3(clamp(_609 + ivec2(1), ivec2(0), _434), 0).xy, 0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _489 = min(_745, min(min(_749, _753), min(_757, _761)));
        float _498 = max(_745, max(max(_749, _753), max(_757, _761)));
        if ((_498 - _489) < max(0.03125, _498 * 0.125))
        {
            _827 = _452;
            break;
        }
        vec2 _409;
        _409.x = -((_749 + _753) - (_757 + _761));
        _409.y = (_749 + _757) - (_753 + _761);
        float _537 = _409.x;
        float _540 = _409.y;
        vec2 _546 = _409;
        vec2 _549 = clamp(_546 * (1.0 / (min(abs(_537), abs(_540)) + max((((_749 + _753) + _757) + _761) * 0.03125, 0.0078125))), vec2(-8.0), vec2(8.0));
        _409 = _549;
        vec2 _551 = vec2(_609);
        vec3 _565 = (textureLod(Src, ((_551 + (_549 * (-0.16666667163372039794921875))) + vec2(0.5)) * _97.SizeInfo.zw, 0.0).xyz + textureLod(Src, ((_551 + (_549 * 0.16666667163372039794921875)) + vec2(0.5)) * _97.SizeInfo.zw, 0.0).xyz) * 0.5;
        vec3 _582 = (_565 * 0.5) + ((textureLod(Src, ((_551 + (_549 * (-0.5))) + vec2(0.5)) * _97.SizeInfo.zw, 0.0).xyz + textureLod(Src, ((_551 + (_549 * 0.5)) + vec2(0.5)) * _97.SizeInfo.zw, 0.0).xyz) * 0.25);
        float _821 = dot(_582, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        bvec3 _594 = bvec3((_821 < _489) || (_821 > _498));
        _827 = vec4(vec3(_594.x ? _565.x : _582.x, _594.y ? _565.y : _582.y, _594.z ? _565.z : _582.z), _382.w);
        break;
    } while(false);
    _entryPointOutput = _827;
}

