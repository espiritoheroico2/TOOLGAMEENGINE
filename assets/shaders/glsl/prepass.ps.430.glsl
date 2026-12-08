#version 430

layout(location = 0) in vec3 i_nView;
layout(location = 1) in float i_depthView;
layout(location = 2) flat in vec3 i_mat;
layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec3 _177 = normalize(i_nView);
    vec3 _171 = _177;
    float _201 = _171.x;
    float _204 = _171.y;
    float _208 = _171.z;
    vec3 _213 = _177 / vec3((abs(_201) + abs(_204)) + abs(_208));
    _171 = _213;
    vec2 _272;
    if (_171.z < 0.0)
    {
        _272 = (vec2(1.0) - abs(_171.yx)) * vec2((_171.x >= 0.0) ? 1.0 : (-1.0), (_171.y >= 0.0) ? 1.0 : (-1.0));
    }
    else
    {
        _272 = _213.xy;
    }
    vec2 _172 = i_mat.xy;
    _entryPointOutput = vec4((_272 * 0.5) + vec2(0.5), (roundEven(clamp(_172.y, 0.0, 1.0) * 15.0) + (16.0 * roundEven(clamp(_172.x, 0.0, 1.0) * 3.0))) + (64.0 * roundEven(i_mat.z)), i_depthView);
}

