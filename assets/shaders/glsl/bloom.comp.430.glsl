#version 430

layout(binding = 4, std140) uniform BloomCB
{
    vec2 SrcSize;
    vec2 HaloSize;
    vec2 Dir;
    float Threshold;
    float Strength;
} _52;

uniform sampler2D Src;
uniform sampler2D Halo;

layout(location = 0) out vec4 _entryPointOutput;

float IgnNoise(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }

void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec3 c = texelFetch(Src, p, 0).rgb;
    ivec2 maxH = ivec2(_52.HaloSize) - ivec2(1);
    vec2 q = (vec2(p) + 0.5) * (_52.HaloSize / max(_52.SrcSize, vec2(1.0))) - 0.5;
    ivec2 b = ivec2(floor(q));
    vec2 f = fract(q);
    vec3 h00 = texelFetch(Halo, clamp(b,               ivec2(0), maxH), 0).rgb;
    vec3 h10 = texelFetch(Halo, clamp(b + ivec2(1, 0), ivec2(0), maxH), 0).rgb;
    vec3 h01 = texelFetch(Halo, clamp(b + ivec2(0, 1), ivec2(0), maxH), 0).rgb;
    vec3 h11 = texelFetch(Halo, clamp(b + ivec2(1, 1), ivec2(0), maxH), 0).rgb;
    vec3 h = mix(mix(h00, h10, f.x), mix(h01, h11, f.x), f.y) * _52.Strength;
    h = h / (1.0 + h * 0.25);
    float dither = (IgnNoise(gl_FragCoord.xy) + IgnNoise(gl_FragCoord.xy + vec2(37.0, 17.0)) - 1.0) / 255.0;
    _entryPointOutput = vec4(max(c + h + dither, vec3(0.0)), 1.0);
}

