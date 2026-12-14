// Tone mapping + sRGB. Espelha include/LightPrism/Reference/Tonemap.hpp.
// Se o render target final já é *_SRGB, o hardware converte: use só EvaluateTonemap() / ACESFilm3().
#ifndef LP_TONEMAP_HLSLI
#define LP_TONEMAP_HLSLI

float3 ACESFilm3(float3 x) {
    const float a = 2.51f, b = 0.03f, c = 2.43f, d = 0.59f, e = 0.14f;
    return saturate((x * (a * x + b)) / (x * (c * x + d) + e));
}

float3 AgXDefaultContrastApprox(float3 x) {
    float3 x2 = x * x;
    float3 x4 = x2 * x2;
    return 15.5f * x4 * x2
         - 40.14f * x4 * x
         + 31.96f * x4
         - 6.868f * x2 * x
         + 0.4298f * x2
         + 0.1191f * x
         - 0.00232f;
}

// AgX (Troy Sobotka / Benjamin Wrensch). Entrada linear HDR, saída linear [0,1].
float3 AgX(float3 hdr) {
    const float minEv = -12.47393f;
    const float maxEv = 4.026069f;

    float3 val = max(hdr, 0.0f);
    val = float3(
        dot(float3(0.842479062253094f, 0.0784335999999992f, 0.0792237451477643f), val),
        dot(float3(0.0423282422610123f, 0.878468636469772f, 0.0791661274605434f), val),
        dot(float3(0.0423756549057051f, 0.0784336f,          0.879142973793104f), val)
    );
    val = log2(max(val, 1e-10f));
    val = saturate((val - minEv) / (maxEv - minEv));
    val = AgXDefaultContrastApprox(val);
    val = float3(
        dot(float3( 1.19687900512017f,   -0.0980208811401368f, -0.0990297440797205f), val),
        dot(float3(-0.0528968517574562f,  1.15190312990417f,   -0.0989611768448433f), val),
        dot(float3(-0.0529716355144438f, -0.0980434501171241f,  1.15107367264116f), val)
    );
    val = saturate(val);
    float3 p = pow(max(val, 1e-6f), 2.2f);
    return lerp(0.0f, p, step(1e-6f, val));
}

// Khronos PBR Neutral. Entrada linear HDR, saída linear [0,1].
float3 KhronosPBRNeutral(float3 hdr) {
    const float startCompression = 0.8f - 0.04f;
    const float desaturation = 0.15f;

    float3 c = max(hdr, 0.0f);
    float x = min(c.r, min(c.g, c.b));
    float offset = x < 0.08f ? x - 6.25f * x * x : 0.04f;
    c -= offset;

    float peak = max(c.r, max(c.g, c.b));
    if (peak < startCompression) return c;

    const float d = 1.0f - startCompression;
    float newPeak = 1.0f - d * d / (peak + d - startCompression);
    c *= newPeak / peak;

    float g = 1.0f - 1.0f / (desaturation * (peak - newPeak) + 1.0f);
    return lerp(c, float3(newPeak, newPeak, newPeak), g);
}

// 0 = ACESFilm, 1 = AgX, 2 = KhronosPBRNeutral.
float3 EvaluateTonemap(float3 hdr, uint mode) {
    if (mode == 1u) return AgX(hdr);
    if (mode == 2u) return KhronosPBRNeutral(hdr);
    return ACESFilm3(hdr);
}

float3 LinearToSRGB(float3 c) {
    c = saturate(c);
    float3 lo = 12.92f * c;
    float3 hi = 1.055f * pow(c, 1.0f / 2.4f) - 0.055f;
    return lerp(hi, lo, step(c, 0.0031308f));
}

float3 TonemapToSRGB(float3 hdr) {
    return LinearToSRGB(ACESFilm3(hdr));
}

#endif
