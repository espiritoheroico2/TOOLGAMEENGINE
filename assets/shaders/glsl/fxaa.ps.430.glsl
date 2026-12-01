#version 430
// FXAA na GPU para OpenGL 4.3+ (texelFetch + bilinear manual: sem depender de estado de sampler nem inverter Y).

layout(binding = 4, std140) uniform FxaaCB
{
    vec4 SizeInfo;   // xy = (width, height), zw = (1/width, 1/height)
} _fxaa;

uniform sampler2D Src;

layout(location = 0) out vec4 _entryPointOutput;

float Luma(vec3 rgb) {
    return dot(rgb, vec3(0.299, 0.587, 0.114));
}

ivec2 ClampPx(ivec2 p, ivec2 maxP) {
    return clamp(p, ivec2(0), maxP);
}

vec3 LoadPx(ivec2 p, ivec2 maxP) {
    return texelFetch(Src, ClampPx(p, maxP), 0).rgb;
}

vec3 SampleBilinear(vec2 px, ivec2 maxP) {
    vec2 f = floor(px);
    ivec2 p0 = ivec2(f);
    vec2 t = px - f;
    vec3 c00 = LoadPx(p0, maxP);
    vec3 c10 = LoadPx(p0 + ivec2(1, 0), maxP);
    vec3 c01 = LoadPx(p0 + ivec2(0, 1), maxP);
    vec3 c11 = LoadPx(p0 + ivec2(1, 1), maxP);
    return mix(mix(c00, c10, t.x), mix(c01, c11, t.x), t.y);
}

void main()
{
    ivec2 maxP = ivec2(_fxaa.SizeInfo.xy) - ivec2(1);
    ivec2 p = ClampPx(ivec2(gl_FragCoord.xy), maxP);
    vec4 cM = texelFetch(Src, p, 0);
    vec3 rgbM  = cM.rgb;
    vec3 rgbNW = LoadPx(p + ivec2(-1, -1), maxP);
    vec3 rgbNE = LoadPx(p + ivec2( 1, -1), maxP);
    vec3 rgbSW = LoadPx(p + ivec2(-1,  1), maxP);
    vec3 rgbSE = LoadPx(p + ivec2( 1,  1), maxP);

    float lumaM  = Luma(rgbM);
    float lumaNW = Luma(rgbNW);
    float lumaNE = Luma(rgbNE);
    float lumaSW = Luma(rgbSW);
    float lumaSE = Luma(rgbSE);

    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
    float lumaRange = lumaMax - lumaMin;

    if (lumaRange < max(1.0 / 32.0, lumaMax * (1.0 / 8.0))) {
        _entryPointOutput = cM;
        return;
    }

    vec2 dir;
    dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
    dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * (0.25 * (1.0 / 8.0)), 1.0 / 128.0);
    float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
    dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0));

    vec2 center = vec2(p);
    vec3 rgbA = 0.5 * (
        SampleBilinear(center + dir * (1.0 / 3.0 - 0.5), maxP) +
        SampleBilinear(center + dir * (2.0 / 3.0 - 0.5), maxP));
    vec3 rgbB = rgbA * 0.5 + 0.25 * (
        SampleBilinear(center + dir * -0.5, maxP) +
        SampleBilinear(center + dir *  0.5, maxP));

    float lumaB = Luma(rgbB);
    vec3 outRgb = (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
    _entryPointOutput = vec4(outRgb, cM.a);
}
