#version 430

layout(location = 0) in vec3 i_nView;
layout(location = 1) in float i_depthView;
layout(location = 2) flat in vec3 i_mat;
layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec3 _181 = normalize(i_nView);
    vec3 _175 = _181;
    float _205 = _175.x;
    float _208 = _175.y;
    float _212 = _175.z;
    vec3 _217 = _181 / vec3((abs(_205) + abs(_208)) + abs(_212));
    _175 = _217;
    vec2 _276;
    if (_175.z < 0.0)
    {
        _276 = (vec2(1.0) - abs(_175.yx)) * vec2((_175.x >= 0.0) ? 1.0 : (-1.0), (_175.y >= 0.0) ? 1.0 : (-1.0));
    }
    else
    {
        _276 = _217.xy;
    }
    vec2 _176 = i_mat.xy;
    _entryPointOutput = vec4((_276 * 0.5) + vec2(0.5), (roundEven(clamp(_176.y, 0.0, 1.0) * 15.0) + (16.0 * roundEven(clamp(_176.x, 0.0, 1.0) * 3.0))) + (64.0 * roundEven(i_mat.z)), i_depthView);
}

