#version 430

layout(binding = 4, std140) uniform BloomCB
{
    vec2 SrcSize;
    vec2 HaloSize;
    vec2 Dir;
    float Threshold;
    float Strength;
} _71;

uniform sampler2D Src;
uniform sampler2D Halo;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    ivec2 _170 = ivec2(gl_FragCoord.xy);
    vec3 _200 = textureLod(Halo, (vec2(_170) + vec2(0.5)) / max(_71.SrcSize, vec2(1.0)), 0.0).xyz * _71.Strength;
    _entryPointOutput = vec4(max((texelFetch(Src, ivec3(_170, 0).xy, 0).xyz + (_200 / (vec3(1.0) + (_200 * 0.25)))) + vec3(((fract(52.98291778564453125 * fract(dot(gl_FragCoord.xy, vec2(0.067110560834407806396484375, 0.005837149918079376220703125)))) + fract(52.98291778564453125 * fract(dot(gl_FragCoord.xy + vec2(37.0, 17.0), vec2(0.067110560834407806396484375, 0.005837149918079376220703125))))) - 1.0) * 0.0039215688593685626983642578125), vec3(0.0)), 1.0);
}

