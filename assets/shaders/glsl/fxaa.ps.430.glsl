#version 430

layout(binding = 4, std140) uniform FxaaCB
{
    vec4 SizeInfo;
} _149;

uniform sampler2D Src;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec4 _1557;
    do
    {
        ivec2 _472 = ivec2(_149.SizeInfo.xy) - ivec2(1);
        ivec2 _647 = clamp(ivec2(gl_FragCoord.xy), ivec2(0), _472);
        vec4 _490 = texelFetch(Src, ivec3(_647, 0).xy, 0);
        vec4 _420 = _490;
        float _783 = dot(_490.xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _787 = dot(texelFetch(Src, ivec3(clamp(_647 + ivec2(-1), ivec2(0), _472), 0).xy, 0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _791 = dot(texelFetch(Src, ivec3(clamp(_647 + ivec2(1, -1), ivec2(0), _472), 0).xy, 0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _795 = dot(texelFetch(Src, ivec3(clamp(_647 + ivec2(-1, 1), ivec2(0), _472), 0).xy, 0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _799 = dot(texelFetch(Src, ivec3(clamp(_647 + ivec2(1), ivec2(0), _472), 0).xy, 0).xyz, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        float _527 = min(_783, min(min(_787, _791), min(_795, _799)));
        float _536 = max(_783, max(max(_787, _791), max(_795, _799)));
        if ((_536 - _527) < max(0.03125, _536 * 0.125))
        {
            _1557 = _490;
            break;
        }
        vec2 _447;
        _447.x = -((_787 + _791) - (_795 + _799));
        _447.y = (_787 + _795) - (_791 + _799);
        float _575 = _447.x;
        float _578 = _447.y;
        vec2 _584 = _447;
        vec2 _587 = clamp(_584 * (1.0 / (min(abs(_575), abs(_578)) + max((((_787 + _791) + _795) + _799) * 0.03125, 0.0078125))), vec2(-8.0), vec2(8.0));
        _447 = _587;
        vec2 _589 = vec2(_647);
        vec2 _593 = _589 + (_587 * (-0.16666667163372039794921875));
        vec2 _818 = floor(_593);
        ivec2 _820 = ivec2(_818);
        vec2 _802 = _593 - _818;
        vec2 _599 = _589 + (_587 * 0.16666667163372039794921875);
        vec2 _1005 = floor(_599);
        ivec2 _1007 = ivec2(_1005);
        vec2 _989 = _599 - _1005;
        vec3 _603 = (mix(mix(texelFetch(Src, ivec3(clamp(_820, ivec2(0), _472), 0).xy, 0).xyz, texelFetch(Src, ivec3(clamp(_820 + ivec2(1, 0), ivec2(0), _472), 0).xy, 0).xyz, vec3(_802.x)), mix(texelFetch(Src, ivec3(clamp(_820 + ivec2(0, 1), ivec2(0), _472), 0).xy, 0).xyz, texelFetch(Src, ivec3(clamp(_820 + ivec2(1), ivec2(0), _472), 0).xy, 0).xyz, vec3(_802.x)), vec3(_802.y)) + mix(mix(texelFetch(Src, ivec3(clamp(_1007, ivec2(0), _472), 0).xy, 0).xyz, texelFetch(Src, ivec3(clamp(_1007 + ivec2(1, 0), ivec2(0), _472), 0).xy, 0).xyz, vec3(_989.x)), mix(texelFetch(Src, ivec3(clamp(_1007 + ivec2(0, 1), ivec2(0), _472), 0).xy, 0).xyz, texelFetch(Src, ivec3(clamp(_1007 + ivec2(1), ivec2(0), _472), 0).xy, 0).xyz, vec3(_989.x)), vec3(_989.y))) * 0.5;
        vec2 _609 = _589 + (_587 * (-0.5));
        vec2 _1192 = floor(_609);
        ivec2 _1194 = ivec2(_1192);
        vec2 _1176 = _609 - _1192;
        vec2 _615 = _589 + (_587 * 0.5);
        vec2 _1379 = floor(_615);
        ivec2 _1381 = ivec2(_1379);
        vec2 _1363 = _615 - _1379;
        vec3 _619 = (mix(mix(texelFetch(Src, ivec3(clamp(_1194, ivec2(0), _472), 0).xy, 0).xyz, texelFetch(Src, ivec3(clamp(_1194 + ivec2(1, 0), ivec2(0), _472), 0).xy, 0).xyz, vec3(_1176.x)), mix(texelFetch(Src, ivec3(clamp(_1194 + ivec2(0, 1), ivec2(0), _472), 0).xy, 0).xyz, texelFetch(Src, ivec3(clamp(_1194 + ivec2(1), ivec2(0), _472), 0).xy, 0).xyz, vec3(_1176.x)), vec3(_1176.y)) + mix(mix(texelFetch(Src, ivec3(clamp(_1381, ivec2(0), _472), 0).xy, 0).xyz, texelFetch(Src, ivec3(clamp(_1381 + ivec2(1, 0), ivec2(0), _472), 0).xy, 0).xyz, vec3(_1363.x)), mix(texelFetch(Src, ivec3(clamp(_1381 + ivec2(0, 1), ivec2(0), _472), 0).xy, 0).xyz, texelFetch(Src, ivec3(clamp(_1381 + ivec2(1), ivec2(0), _472), 0).xy, 0).xyz, vec3(_1363.x)), vec3(_1363.y))) * 0.25;
        vec3 _620 = (_603 * 0.5) + _619;
        float _1551 = dot(_620, vec3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
        bvec3 _632 = bvec3((_1551 < _527) || (_1551 > _536));
        _1557 = vec4(vec3(_632.x ? _603.x : _620.x, _632.y ? _603.y : _620.y, _632.z ? _603.z : _620.z), _420.w);
        break;
    } while(false);
    _entryPointOutput = _1557;
}

