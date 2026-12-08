#version 430

layout(binding = 0, std140) uniform SkyCB
{
    vec4 Fwd;
    vec4 Right;
    vec4 Up;
    vec4 Solid;
    vec4 Size;
    uvec4 HasA;
    uvec4 HasB;
} _71;

uniform sampler2D Face0;
uniform sampler2D Face1;
uniform sampler2D Face2;
uniform sampler2D Face3;
uniform sampler2D Face4;
uniform sampler2D Face5;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    vec3 _569 = normalize((_71.Fwd.xyz + (_71.Right.xyz * (((((2.0 * gl_FragCoord.x) / _71.Size.x) - 1.0) * _71.Fwd.w) * _71.Right.w))) + (_71.Up.xyz * ((1.0 - ((2.0 * gl_FragCoord.y) / _71.Size.y)) * _71.Fwd.w)));
    float _655 = abs(_569.x);
    float _658 = abs(_569.y);
    float _661 = abs(_569.z);
    float _1083;
    float _1088;
    int _1093;
    if ((_655 >= _658) && (_655 >= _661))
    {
        float _1084;
        float _1089;
        int _1094;
        if (_569.x >= 0.0)
        {
            _1094 = 0;
            _1089 = (-_569.y) / _655;
            _1084 = (-_569.z) / _655;
        }
        else
        {
            _1094 = 1;
            _1089 = (-_569.y) / _655;
            _1084 = _569.z / _655;
        }
        _1093 = _1094;
        _1088 = _1089;
        _1083 = _1084;
    }
    else
    {
        float _1085;
        float _1090;
        int _1095;
        if (_658 >= _661)
        {
            float _1086;
            float _1091;
            int _1096;
            if (_569.y >= 0.0)
            {
                _1096 = 2;
                _1091 = _569.z / _658;
                _1086 = _569.x / _658;
            }
            else
            {
                _1096 = 3;
                _1091 = (-_569.z) / _658;
                _1086 = _569.x / _658;
            }
            _1095 = _1096;
            _1090 = _1091;
            _1085 = _1086;
        }
        else
        {
            float _1087;
            float _1092;
            int _1097;
            if (_569.z >= 0.0)
            {
                _1097 = 4;
                _1092 = (-_569.y) / _661;
                _1087 = _569.x / _661;
            }
            else
            {
                _1097 = 5;
                _1092 = (-_569.y) / _661;
                _1087 = (-_569.x) / _661;
            }
            _1095 = _1097;
            _1090 = _1092;
            _1085 = _1087;
        }
        _1093 = _1095;
        _1088 = _1090;
        _1083 = _1085;
    }
    float _753 = (_1083 + 1.0) * 0.5;
    float _757 = 1.0 - ((_1088 + 1.0) * 0.5);
    vec3 _1098;
    if (((_1093 < 4) ? _71.HasA[_1093] : _71.HasB[_1093 - 4]) != 0u)
    {
        vec3 _1099;
        if (_1093 == 0)
        {
            uvec2 _580 = uvec2(textureSize(Face0, 0));
            _1099 = texelFetch(Face0, ivec3(clamp(int(fract(_753) * float(_580.x)), 0, int(_580.x) - 1), clamp(int(fract(_757) * float(_580.y)), 0, int(_580.y) - 1), 0).xy, 0).xyz;
        }
        else
        {
            vec3 _1100;
            if (_1093 == 1)
            {
                uvec2 _585 = uvec2(textureSize(Face1, 0));
                _1100 = texelFetch(Face1, ivec3(clamp(int(fract(_753) * float(_585.x)), 0, int(_585.x) - 1), clamp(int(fract(_757) * float(_585.y)), 0, int(_585.y) - 1), 0).xy, 0).xyz;
            }
            else
            {
                vec3 _1101;
                if (_1093 == 2)
                {
                    uvec2 _590 = uvec2(textureSize(Face2, 0));
                    _1101 = texelFetch(Face2, ivec3(clamp(int(fract(_753) * float(_590.x)), 0, int(_590.x) - 1), clamp(int(fract(_757) * float(_590.y)), 0, int(_590.y) - 1), 0).xy, 0).xyz;
                }
                else
                {
                    vec3 _1102;
                    if (_1093 == 3)
                    {
                        uvec2 _595 = uvec2(textureSize(Face3, 0));
                        _1102 = texelFetch(Face3, ivec3(clamp(int(fract(_753) * float(_595.x)), 0, int(_595.x) - 1), clamp(int(fract(_757) * float(_595.y)), 0, int(_595.y) - 1), 0).xy, 0).xyz;
                    }
                    else
                    {
                        vec3 _1103;
                        if (_1093 == 4)
                        {
                            uvec2 _600 = uvec2(textureSize(Face4, 0));
                            _1103 = texelFetch(Face4, ivec3(clamp(int(fract(_753) * float(_600.x)), 0, int(_600.x) - 1), clamp(int(fract(_757) * float(_600.y)), 0, int(_600.y) - 1), 0).xy, 0).xyz;
                        }
                        else
                        {
                            uvec2 _605 = uvec2(textureSize(Face5, 0));
                            _1103 = texelFetch(Face5, ivec3(clamp(int(fract(_753) * float(_605.x)), 0, int(_605.x) - 1), clamp(int(fract(_757) * float(_605.y)), 0, int(_605.y) - 1), 0).xy, 0).xyz;
                        }
                        _1102 = _1103;
                    }
                    _1101 = _1102;
                }
                _1100 = _1101;
            }
            _1099 = _1100;
        }
        _1098 = _1099;
    }
    else
    {
        _1098 = _71.Solid.xyz;
    }
    vec3 _610 = _1098;
    _entryPointOutput = vec4((_610.x <= 0.040449999272823333740234375) ? (_610.x * 0.077399380505084991455078125) : pow((_610.x + 0.054999999701976776123046875) * 0.947867333889007568359375, 2.400000095367431640625), (_610.y <= 0.040449999272823333740234375) ? (_610.y * 0.077399380505084991455078125) : pow((_610.y + 0.054999999701976776123046875) * 0.947867333889007568359375, 2.400000095367431640625), (_610.z <= 0.040449999272823333740234375) ? (_610.z * 0.077399380505084991455078125) : pow((_610.z + 0.054999999701976776123046875) * 0.947867333889007568359375, 2.400000095367431640625), 1.0);
}

