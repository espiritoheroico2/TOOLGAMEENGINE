#version 430

layout(binding = 6, std140) uniform PartBuffer
{
    uvec4 flags;
    vec4 soft;
} _68;

uniform sampler2D GBuf;

layout(location = 0) in vec2 i_uv;
layout(location = 1) in vec4 i_col;
layout(location = 2) in float i_depth;
layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    float _246 = dot(i_uv, i_uv);
    float _327;
    do
    {
        if ((_68.soft.x <= 0.0) || (_68.soft.z <= 0.0))
        {
            _327 = 1.0;
            break;
        }
        vec4 _289 = texelFetch(GBuf, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        float _290 = _289.w;
        if (_290 <= 0.0)
        {
            _327 = 1.0;
            break;
        }
        _327 = clamp((_290 - i_depth) / _68.soft.x, 0.0, 1.0);
        break;
    } while(false);
    float _221 = ((clamp((exp((-3.0) * _246) - 0.049787066876888275146484375) * 1.05239570140838623046875, 0.0, 1.0) * step(_246, 1.0)) * i_col.w) * _327;
    if (_221 <= 0.00200000009499490261077880859375)
    {
        discard;
    }
    _entryPointOutput = vec4((pow(max(i_col.xyz, vec3(0.0)), vec3(2.2000000476837158203125)) * _221) * _68.soft.y, 0.0);
}

