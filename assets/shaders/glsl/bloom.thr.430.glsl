#version 430
#if defined(GL_EXT_control_flow_attributes)
#extension GL_EXT_control_flow_attributes : require
#define SPIRV_CROSS_FLATTEN [[flatten]]
#define SPIRV_CROSS_BRANCH [[dont_flatten]]
#define SPIRV_CROSS_UNROLL [[unroll]]
#define SPIRV_CROSS_LOOP [[dont_unroll]]
#else
#define SPIRV_CROSS_FLATTEN
#define SPIRV_CROSS_BRANCH
#define SPIRV_CROSS_UNROLL
#define SPIRV_CROSS_LOOP
#endif

layout(binding = 4, std140) uniform BloomCB
{
    vec2 SrcSize;
    vec2 HaloSize;
    vec2 Dir;
    float Threshold;
    float Strength;
} _45;

uniform sampler2D Src;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy) * 2;
    ivec2 maxP = ivec2(_45.SrcSize) - ivec2(1);
    float knee = max(_45.Threshold * 0.5, 0.25);
    vec3 sum = vec3(0.0);
    float wSum = 0.0;
    for (int y = 0; y < 2; ++y)
    {
        for (int x = 0; x < 2; ++x)
        {
            vec3 c = texelFetch(Src, min(p + ivec2(x, y), maxP), 0).rgb;
            float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
            float rq = clamp(l - _45.Threshold + knee, 0.0, 2.0 * knee);
            rq = (rq * rq) / max(4.0 * knee, 1e-4);
            vec3 b = c * (max(rq, l - _45.Threshold) / max(l, 1e-4));
            float bl = dot(b, vec3(0.2126, 0.7152, 0.0722));
            b *= 1.0 / (1.0 + bl * 0.12);
            float w = 1.0 / (1.0 + max(b.r, max(b.g, b.b)));
            sum += b * w;
            wSum += w;
        }
    }
    _entryPointOutput = vec4(sum / max(wSum, 1e-4), 1.0);
}

