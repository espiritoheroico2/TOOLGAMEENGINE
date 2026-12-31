// Normal do triangulo atingido por um raio de hardware, lida da tabela RtTriNormals (tool/render/rt_triangle_normals.hpp).
#ifndef LP_RT_TRIANGLE_NORMAL_HLSLI
#define LP_RT_TRIANGLE_NORMAL_HLSLI

#define RT_NO_TRI_OFFSET 0xFFFFFFFFu
#define RT_DEGENERATE_TRI 0x80008000u

float3 RtUnpackTriangleNormal(uint p)
{
    float2 e = float2(int2(int(p << 16u) >> 16, int(p) >> 16)) / 32767.0f;
    float3 n = float3(e, 1.0f - abs(e.x) - abs(e.y));
    if (n.z < 0.0f)
        n.xy = (1.0f - abs(e.yx)) * float2(e.x >= 0.0f ? 1.0f : -1.0f, e.y >= 0.0f ? 1.0f : -1.0f);
    return normalize(n);
}

// Normal no mundo, voltada para a origem do raio. Sem dado (ou triangulo sem area) resta a direcao do raio.
float3 RtTriangleNormalWorld(uint packedNormal, float3x4 w2o, float3 rayDir)
{
    if (packedNormal == RT_DEGENERATE_TRI) return -normalize(rayDir);
    // Transposta da inversa para escala nao-uniforme: (W2O)^T * n == mul(n, W2O)
    float3 nW = mul(RtUnpackTriangleNormal(packedNormal), (float3x3)w2o);
    float len2 = dot(nW, nW);
    float3 n = (len2 > 1e-20f) ? (nW * rsqrt(len2)) : -normalize(rayDir);
    return dot(n, rayDir) > 0.0f ? -n : n;
}

#endif
