#version 430

layout(binding = 4, std140) uniform MirrorCB
{
    layout(row_major) mat4 world;
    layout(row_major) mat4 vp;
    layout(row_major) mat4 reflVp;
    vec4 params;
    vec4 eyeFade;
} _72;

uniform sampler2D ReflTex;

layout(location = 0) in vec4 i_refl;
layout(location = 1) in vec3 i_wpos;
layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec4 _315;
    do
    {
        vec2 _190 = i_refl.xy / vec2(i_refl.w);
        vec2 _216 = vec2((_190.x * 0.5) + 0.5, 0.5 - (_190.y * 0.5));
        vec2 _191 = _216;
        if ((any(lessThan(_216, vec2(0.0))) || any(greaterThan(_216, vec2(1.0)))) || (i_refl.w <= 0.0))
        {
            _315 = vec4(0.0);
            break;
        }
        vec4 _refl = texelFetch(ReflTex, ivec3(clamp(ivec2(_216 * _72.params.zw), ivec2(0), ivec2(_72.params.zw) - ivec2(1)), 0).xy, 0);
        _315 = vec4(_refl.xyz, ((clamp(_72.params.x, 0.0, 1.0) * clamp(_refl.w, 0.0, 1.0)) * (1.0 - smoothstep(0.800000011920928955078125 * _72.eyeFade.w, _72.eyeFade.w, length(i_wpos - _72.eyeFade.xyz)))) * clamp(min(min(_191.x, 1.0 - _191.x), min(_191.y, 1.0 - _191.y)) * 10.0, 0.0, 1.0));
        break;
    } while(false);
    _entryPointOutput = _315;
}

