#version 430

struct VolLocal
{
    vec4 posRange;
    vec4 colorDensity;
    vec4 dirCos;
    vec4 extra;
};

struct VolWindow
{
    vec4 u;
    vec4 v;
    vec4 t;
    vec4 colorDensity;
    vec4 extra;
};

layout(binding = 4, std140) uniform VolCB
{
    vec4 CamPos;
    vec4 CamRight;
    vec4 CamUp;
    vec4 CamFwd;
    vec4 Params;
    vec4 Counts;
    vec4 SunTo;
    vec4 SunColor;
    vec4 SunExtra;
    VolLocal Locals[4];
    VolWindow Windows[4];
} _116;

uniform sampler2D Src;
uniform sampler2D GBuf;
uniform sampler2D Vol;

layout(location = 0) out vec4 _entryPointOutput;

void main()
{
    ivec2 _383 = ivec2(gl_FragCoord.xy);
    vec4 _395 = texelFetch(Src, ivec3(_383, 0).xy, 0);
    vec4 _360 = _395;
    vec4 _407 = texelFetch(GBuf, ivec3(_383, 0).xy, 0);
    float _408 = _407.w;
    float _412 = (_408 > 0.0) ? _408 : 100000.0;
    ivec2 _425 = ((ivec2(int(_116.CamRight.w), int(_116.CamUp.w)) + ivec2(1)) / ivec2(2)) - ivec2(1);
    vec2 _364 = vec2(_383 & ivec2(1)) * 0.5;
    vec4 _467 = texelFetch(Vol, ivec3(min((_383 / ivec2(2)), _425), 0).xy, 0);
    vec4 _369 = _467;
    float _487 = _369.w;
    float _608 = (_487 > 0.0) ? _487 : 100000.0;
    float _490 = (((1.0 - _364.x) * (1.0 - _364.y)) + 0.001000000047497451305389404296875) * (clamp(2.0 - ((abs(_608 - _412) / min(_608, _412)) * 10.0), 0.0, 1.0) + 9.9999997473787516355514526367188e-05);
    float _496 = _369.w;
    vec4 _659 = texelFetch(Vol, ivec3(min(((_383 / ivec2(2)) + ivec2(1, 0)), _425), 0).xy, 0);
    _369 = _659;
    float _677 = _369.w;
    float _679 = (_677 > 0.0) ? _677 : 100000.0;
    float _688 = ((_364.x * (1.0 - _364.y)) + 0.001000000047497451305389404296875) * (clamp(2.0 - ((abs(_679 - _412) / min(_679, _412)) * 10.0), 0.0, 1.0) + 9.9999997473787516355514526367188e-05);
    float _691 = _369.w;
    vec4 _732 = texelFetch(Vol, ivec3(min(((_383 / ivec2(2)) + ivec2(0, 1)), _425), 0).xy, 0);
    _369 = _732;
    float _750 = _369.w;
    float _752 = (_750 > 0.0) ? _750 : 100000.0;
    float _761 = (((1.0 - _364.x) * _364.y) + 0.001000000047497451305389404296875) * (clamp(2.0 - ((abs(_752 - _412) / min(_752, _412)) * 10.0), 0.0, 1.0) + 9.9999997473787516355514526367188e-05);
    float _764 = _369.w;
    vec4 _798 = texelFetch(Vol, ivec3(min(((_383 / ivec2(2)) + ivec2(1)), _425), 0).xy, 0);
    _369 = _798;
    float _818 = (_369.w > 0.0) ? _369.w : 100000.0;
    float _827 = ((_364.x * _364.y) + 0.001000000047497451305389404296875) * (clamp(2.0 - ((abs(_818 - _412) / min(_818, _412)) * 10.0), 0.0, 1.0) + 9.9999997473787516355514526367188e-05);
    vec3 _530 = vec3(1.0) - ((vec3(1.0) - clamp(_395.xyz, vec3(0.0), vec3(1.0))) * exp((-((((_467.xyz * (_490 * min(1.0, _412 / ((_496 > 0.0) ? _496 : 100000.0)))) + (_659.xyz * (_688 * min(1.0, _412 / ((_691 > 0.0) ? _691 : 100000.0))))) + (_732.xyz * (_761 * min(1.0, _412 / ((_764 > 0.0) ? _764 : 100000.0))))) + (_798.xyz * (_827 * min(1.0, _412 / ((_369.w > 0.0) ? _369.w : 100000.0)))))) / vec3(((_490 + _688) + _761) + _827)));
    vec3 _623;
    if ((_408 == 0.0) && (_116.SunExtra.w > 0.0))
    {
        float _558 = length((vec2(_383) + vec2(0.5)) - (_116.SunExtra.yz * vec2(_116.CamRight.w, _116.CamUp.w))) / max(_116.CamUp.w * 0.0350000001490116119384765625, 1.0);
        float _560 = smoothstep(1.0, 0.85000002384185791015625, _558);
        _623 = _530 + ((vec3(1.0, 0.89999997615814208984375, 0.3499999940395355224609375) * (_560 + ((exp(_558 * (-0.89999997615814208984375)) * 0.3499999940395355224609375) * (1.0 - _560)))) * _116.SunExtra.w);
    }
    else
    {
        _623 = _530;
    }
    _entryPointOutput = vec4(_623, _360.w);
}

