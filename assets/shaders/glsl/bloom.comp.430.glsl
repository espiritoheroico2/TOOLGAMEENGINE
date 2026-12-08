#version 430

layout(binding = 4, std140) uniform BloomCB
{
    vec2 SrcSize;
    vec2 HaloSize;
    vec2 Dir;
    float Threshold;
    float Strength;
} _192;

uniform sampler2D Src;
uniform sampler2D Halo;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    ivec2 _293 = ivec2(gl_FragCoord.xy);
    ivec2 _322 = ivec2(_192.HaloSize) - ivec2(1);
    vec2 _368 = ((vec2(_293) + vec2(0.5)) * (_192.HaloSize / max(_192.SrcSize, vec2(1.0)))) - vec2(0.5);
    ivec2 _371 = ivec2(floor(_368));
    vec2 _359 = fract(_368);
    vec3 _327 = mix(mix(texelFetch(Halo, ivec3(clamp(_371, ivec2(0), _322), 0).xy, 0).xyz, texelFetch(Halo, ivec3(clamp(_371 + ivec2(1, 0), ivec2(0), _322), 0).xy, 0).xyz, vec3(_359.x)), mix(texelFetch(Halo, ivec3(clamp(_371 + ivec2(0, 1), ivec2(0), _322), 0).xy, 0).xyz, texelFetch(Halo, ivec3(clamp(_371 + ivec2(1), ivec2(0), _322), 0).xy, 0).xyz, vec3(_359.x)), vec3(_359.y)) * _192.Strength;
    _entryPointOutput = vec4(max((texelFetch(Src, ivec3(_293, 0).xy, 0).xyz + (_327 / (vec3(1.0) + (_327 * 0.25)))) + vec3(((fract(52.98291778564453125 * fract(dot(gl_FragCoord.xy, vec2(0.067110560834407806396484375, 0.005837149918079376220703125)))) + fract(52.98291778564453125 * fract(dot(gl_FragCoord.xy + vec2(37.0, 17.0), vec2(0.067110560834407806396484375, 0.005837149918079376220703125))))) - 1.0) * 0.0039215688593685626983642578125), vec3(0.0)), 1.0);
}

