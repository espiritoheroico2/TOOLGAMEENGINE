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

const float W[7] = float[](0.155341, 0.144247, 0.115727, 0.080115, 0.047855, 0.024667, 0.009718);

layout(binding = 4, std140) uniform BloomCB
{
    vec2 SrcSize;
    vec2 HaloSize;
    vec2 Dir;
    float Threshold;
    float Strength;
} _28;

uniform sampler2D Halo;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    ivec2 maxP = ivec2(_28.HaloSize) - ivec2(1);
    ivec2 d = ivec2(_28.Dir);
    vec3 acc = texelFetch(Halo, p, 0).rgb * W[0];
    for (int k = 1; k < 7; ++k)
    {
        acc += (texelFetch(Halo, clamp(p + d * k, ivec2(0), maxP), 0).rgb +
                texelFetch(Halo, clamp(p - d * k, ivec2(0), maxP), 0).rgb) * W[k];
    }
    _entryPointOutput = vec4(acc, 1.0);
}

