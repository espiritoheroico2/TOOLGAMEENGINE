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
    float _239 = dot(i_uv, i_uv);
    float _320;
    do
    {
        if ((_68.soft.x <= 0.0) || (_68.soft.z <= 0.0))
        {
            _320 = 1.0;
            break;
        }
        vec4 _282 = texelFetch(GBuf, ivec3(ivec2(gl_FragCoord.xy), 0).xy, 0);
        float _283 = _282.w;
        if (_283 <= 0.0)
        {
            _320 = 1.0;
            break;
        }
        _320 = clamp((_283 - i_depth) / _68.soft.x, 0.0, 1.0);
        break;
    } while(false);
    float _217 = ((clamp((exp((-3.0) * _239) - 0.049787066876888275146484375) * 1.05239570140838623046875, 0.0, 1.0) * step(_239, 1.0)) * i_col.w) * _320;
    if (_217 <= 0.00200000009499490261077880859375)
    {
        discard;
    }
    _entryPointOutput = vec4(pow(max(i_col.xyz, vec3(0.0)), vec3(2.2000000476837158203125)) * _217, 0.0);
}

