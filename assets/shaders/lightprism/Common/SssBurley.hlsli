// Christensen & Burley (2015) normalized diffusion, Barre-Brisebois & Bouchard (2011) thin transmission,
// and 3-tone stylized SSP grading. Shared between pbr.hlsl and sss_separable.hlsl.
#ifndef LP_SSS_BURLEY_HLSLI
#define LP_SSS_BURLEY_HLSLI

struct SssProfileGPU {
    float4 p0; // x=mode (0=Off,1=Physical Burley,2=Stylized SSP), y=radius(m), z=transmission(0..2), w=thickness(0.01..5)
    float4 p1; // rgb=scatterColor (linear MFP tint), w=distortion(0..1)
    float4 p2; // rgb=sssShadow (linear, mode 2), w=power(1..16) for mode 1 OR wrap(0..1) for mode 2
    float4 p3; // rgb=sssNeutral (linear, mode 2), w=strength(0..1)
    float4 p4; // rgb=sssHighlight (linear, mode 2), w=pad
};

// Christensen & Burley (2015) Eq. 5 shape parameter s(A) from surface albedo/scatter tint A in [0,1].
float3 LpBurleyShapeParam(float3 A) {
    float3 a = clamp(A, 0.0f, 1.0f);
    float3 t = a - 0.8f;
    return max(1.9f - a + 3.5f * t * t, 0.25f);
}

// Christensen & Burley (2015) normalized diffusion profile R(r) with mean free path d (meters).
float3 LpBurleyDiffusion(float r, float3 d) {
    float rSafe = max(abs(r), 1e-4f);
    float3 dSafe = max(d, 1e-4f);
    return (exp(-rSafe / dSafe) + exp(-rSafe / (3.0f * dSafe))) / (8.0f * 3.14159265f * dSafe * rSafe);
}

// 1D separable Burley tap weight at signed offset `offsetMeters` with center support radius `centerR`.
// Callers normalize across the discrete kernel taps so RGB channels each sum to 1.0.
float3 LpBurleySeparableTapWeight(float offsetMeters, float3 d, float centerR) {
    float r = max(abs(offsetMeters), max(centerR, 1e-4f));
    return LpBurleyDiffusion(r, d);
}

// Barre-Brisebois & Bouchard (2011) GDC "Approximating Translucency for a Fast, Cheap and Convincing Subsurface Look".
float3 LpThinSubsurfaceTransmission(float3 N, float3 L, float3 V, float3 lightColor, float3 albedo,
                                    float3 scatterColor, float thickness, float distortion,
                                    float power, float transmission) {
    float3 hRaw = L + N * distortion;
    float hLenSq = dot(hRaw, hRaw);
    float3 H = (hLenSq > 1e-8f) ? (hRaw * rsqrt(hLenSq)) : L;
    float vDotH = pow(saturate(dot(V, -H)), max(power, 0.5f));
    return lightColor * albedo * scatterColor * vDotH * max(transmission, 0.0f) * exp(-max(thickness, 0.0f));
}

// Stylized 3-tone Subsurface Prismatic (SSP) ramp preserving shadows, lighting and specular.
float3 LpSspGrade(float3 litColor, float3 albedo, float3 N, float3 sunL, float3 sunC,
                  float3 shadowCol, float3 neutralCol, float3 hiCol,
                  float wrap, float strength, float metal) {
    float s = saturate(strength) * (1.0f - saturate(metal));
    if (s <= 0.001f) return litColor;
    const float3 lumaW = float3(0.2126f, 0.7152f, 0.0722f);
    float lum = dot(litColor, lumaW);
    float litRef = max(dot(albedo * sunC, lumaW), 0.05f);
    float w = saturate(wrap);
    float ndotlWrap = saturate((dot(N, sunL) + w) / (1.0f + w));
    float t = saturate(min(ndotlWrap, saturate(lum / litRef) + w * 0.15f));
    float3 tone = (t < 0.5f) ? lerp(shadowCol, neutralCol, t * 2.0f) : lerp(neutralCol, hiCol, (t - 0.5f) * 2.0f);
    float toneLum = max(dot(tone, lumaW), 0.15f);
    float3 graded = litColor * (tone / toneLum);
    return lerp(litColor, graded, s);
}

#endif
