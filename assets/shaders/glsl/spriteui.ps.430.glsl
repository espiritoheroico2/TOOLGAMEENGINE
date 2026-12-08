#version 430

uniform sampler2D atlasTex;

layout(location = 0) in vec2 i_uv;
layout(location = 1) in vec4 i_tint;
layout(location = 2) in vec2 i_local;
layout(location = 3) in vec2 i_halfSize;
layout(location = 4) in float i_radius;
layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    float _239;
    if (i_radius > 0.0)
    {
        vec2 _162 = abs(i_local) - (i_halfSize - vec2(i_radius));
        vec2 _144 = _162;
        _239 = clamp(0.5 - ((length(max(_162, vec2(0.0))) + min(max(_144.x, _144.y), 0.0)) - i_radius), 0.0, 1.0);
    }
    else
    {
        _239 = 1.0;
    }
    vec4 _197 = texelFetch(atlasTex, ivec3(ivec2(floor(i_uv)), 0).xy, 0);
    vec4 _146 = _197;
    float _199 = _146.w;
    vec3 _202 = _197.xyz * _199;
    _146.x = _202.x;
    _146.y = _202.y;
    _146.z = _202.z;
    _entryPointOutput = (_146 * i_tint) * _239;
}

