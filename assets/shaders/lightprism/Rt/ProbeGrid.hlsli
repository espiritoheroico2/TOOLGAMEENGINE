// Leitura da grade de sondas de GI: espelha ProbeGrid::Irradiance (src/Rt/ProbeGrid.cpp). Os raios ficam na CPU (ProbeGrid::Update).
// A ToolEngine nao usa mais esta grade: o GI dela e o DDGI (ddgi_sample.hlsl). Fica como parte da biblioteca.
//
// Antes do include: #define LP_PROBE_BUFFER <StructuredBuffer<uint4>> com o resultado de ProbeGrid::PackGpu, 20 uint4 por sonda:
//   linha 0: x = flags(16) | offX(16), y = offY | offZ, z e w = inicio da SH; linhas 1..3: resto dos 27 coeficientes (meia precisao);
//   linhas 4..19: mapa octaedrico 8x8 de visibilidade, (media, media dos quadrados) da distancia em cada uint.
#ifndef LP_PROBE_GRID_HLSLI
#define LP_PROBE_GRID_HLSLI

struct ProbeGridParams {
    float3 origin; float spacing;
    uint3 dim;
    float surfaceBias;   // metros, ao longo da normal
    float maxVisSigma;   // metros, teto do desvio no teste de Chebyshev
    float wallMaskStrict;
    float visSharpness;
};

static const uint kProbeRows = 20u;
static const int kProbeOcta = 8;

float2 ProbeHalf2(uint u) { return float2(f16tof32(u & 0xFFFFu), f16tof32(u >> 16)); }

float2 ProbeOctaUv(float3 d) {
    float2 uv = d.xz / max(abs(d.x) + abs(d.y) + abs(d.z), 1e-12f);
    if (d.y < 0.0f) uv = (1.0f - abs(uv.yx)) * float2(uv.x >= 0.0f ? 1.0f : -1.0f, uv.y >= 0.0f ? 1.0f : -1.0f);
    return (uv * 0.5f + 0.5f) * float(kProbeOcta);
}

// Sair por uma borda do octaedro volta pela mesma borda, espelhado.
uint ProbeOctaWrap(int2 t) {
    if (t.x < 0) { t.x = 0; t.y = kProbeOcta - 1 - t.y; } else if (t.x >= kProbeOcta) { t.x = kProbeOcta - 1; t.y = kProbeOcta - 1 - t.y; }
    if (t.y < 0) { t.y = 0; t.x = kProbeOcta - 1 - t.x; } else if (t.y >= kProbeOcta) { t.y = kProbeOcta - 1; t.x = kProbeOcta - 1 - t.x; }
    return uint(t.x + kProbeOcta * t.y);
}

float2 ProbeMoments(uint base, float3 dirFromProbe, out float m1Min, out float m1Max) {
    float2 uv = ProbeOctaUv(dirFromProbe) - 0.5f;
    int2 t = int2(floor(uv));
    float2 a = uv - float2(t);
    float2 m = 0.0f;
    m1Min = 1e30f;
    m1Max = 0.0f;
    [unroll] for (int k = 0; k < 4; ++k) {
        int2 o = int2(k & 1, k >> 1);
        uint cell = ProbeOctaWrap(t + o);
        float w = (o.x != 0 ? a.x : 1.0f - a.x) * (o.y != 0 ? a.y : 1.0f - a.y);
        float2 t12 = ProbeHalf2(LP_PROBE_BUFFER[base + 4u + (cell >> 2)][cell & 3u]);
        m += t12 * w;
        m1Min = min(m1Min, t12.x);
        m1Max = max(m1Max, t12.x);
    }
    return m;
}

// SH9 de E/pi (ja convoluida com o cosseno), mesma base do Ibl.hlsli.
float3 ProbeEvalSh(uint base, uint4 r0, float3 n) {
    uint4 r1 = LP_PROBE_BUFFER[base + 1u], r2 = LP_PROBE_BUFFER[base + 2u], r3 = LP_PROBE_BUFFER[base + 3u];
    float2 h0 = ProbeHalf2(r0.z), h1 = ProbeHalf2(r0.w), h2 = ProbeHalf2(r1.x), h3 = ProbeHalf2(r1.y), h4 = ProbeHalf2(r1.z), h5 = ProbeHalf2(r1.w), h6 = ProbeHalf2(r2.x);
    float2 h7 = ProbeHalf2(r2.y), h8 = ProbeHalf2(r2.z), h9 = ProbeHalf2(r2.w), h10 = ProbeHalf2(r3.x), h11 = ProbeHalf2(r3.y), h12 = ProbeHalf2(r3.z), h13 = ProbeHalf2(r3.w);
    float3 e = float3(h0, h1.x) * 0.282095f;
    e += float3(h1.y, h2) * (0.488603f * n.y);
    e += float3(h3, h4.x) * (0.488603f * n.z);
    e += float3(h4.y, h5) * (0.488603f * n.x);
    e += float3(h6, h7.x) * (1.092548f * n.x * n.y);
    e += float3(h7.y, h8) * (1.092548f * n.y * n.z);
    e += float3(h9, h10.x) * (0.315392f * (3.0f * n.z * n.z - 1.0f));
    e += float3(h10.y, h11) * (1.092548f * n.x * n.z);
    e += float3(h12, h13.x) * (0.546274f * (n.x * n.x - n.y * n.y));
    return max(e, 0.0f);
}

float ProbeSeen(ProbeGridParams g, uint base, float3 probe, float3 n, float3 pv, float plane) {
    float3 toProbe = probe - pv;
    float dist = length(toProbe);
    float bf = dist > 1e-5f ? (dot(toProbe, n) / dist + 1.0f) * 0.5f : 1.0f;
    float seen = max(0.2f, bf * bf) * max(0.01f, saturate(plane));   // atras do plano da superficie nao conta
    float m1Min, m1Max;
    float2 m = ProbeMoments(base, -toProbe, m1Min, m1Max);
    float var = min(max(m.y - m.x * m.x, 1e-3f), g.maxVisSigma * g.maxVisSigma);
    if (g.maxVisSigma > 0.0f && g.spacing > 1e-4f) {
        float split = smoothstep(0.0f, 1.0f, (m1Max - m1Min) / (0.75f * g.spacing) - 0.5f);
        m.x = m.x + (m1Min - m.x) * (0.55f * split);
    }
    if (dist > m.x) {
        float dd = dist - m.x;
        float vis = var / (var + dd * dd);
        seen *= max(pow(max(vis, 1e-6f), clamp(g.visSharpness, 1.0f, 6.0f)), 1e-4f);
    }
    float crush = smoothstep(0.0f, 0.25f, seen);
    seen *= lerp(0.10f, 1.0f, crush);   // sonda quase tapada some de vez
    return seen;
}

void ProbeBsplineAxis(float q, int dim, out int4 idx, out float4 w) {
    float qc = clamp(q, 0.0f, float(dim - 1));
    int b = min(int(floor(qc)), dim - 1);
    float t = qc - float(b);
    float om = 1.0f - t;
    w = float4(
        (om * om * om) * (1.0f / 6.0f),
        ((3.0f * t - 6.0f) * t * t + 4.0f) * (1.0f / 6.0f),
        (((-3.0f * t + 3.0f) * t + 3.0f) * t + 1.0f) * (1.0f / 6.0f),
        (t * t * t) * (1.0f / 6.0f));
    idx = int4(b - 1, b, b + 1, b + 2);
    // Sondas presas na borda somam peso no indice valido para nao contar a mesma sonda duas vezes.
    if (idx.x < 0) { w.y += w.x; w.x = 0.0f; idx.x = 0; }
    if (idx.w >= dim) { w.z += w.w; w.w = 0.0f; idx.w = dim - 1; }
    if (idx.z >= dim) { w.y += w.z; w.z = 0.0f; idx.z = dim - 1; }
}

// Irradiancia/pi em `p`. `toViewer` = recuo em metros na direcao da camera (ProbeGridDesc::viewBias, no maximo metade da distancia).
// Devolve false se nenhuma das sondas vizinhas serve.
bool ProbeIrradiance(ProbeGridParams g, float3 p, float3 n, float3 toViewer, out float3 e) {
    float3 q = (p + n * g.surfaceBias - g.origin) / g.spacing;   // ja afastado: parede no plano das sondas cairia na celula do outro lado
    float3 pv = p + n * g.surfaceBias + toViewer;
    int3 c0 = clamp(int3(floor(q)), 0, int3(g.dim) - 2);
    float3 f = saturate(q - float3(c0));
    float3 fs = lerp(f, f * f * (3.0f - 2.0f * f), 0.75f);

    float unreachScale = 1.0f - saturate(g.wallMaskStrict);
    float3 sum = 0.0f;
    float wsum = 0.0f;
    float3 evC[8];
    float wC[8];
    uint maskC[8];
    [unroll] for (int initC = 0; initC < 8; ++initC) {
        evC[initC] = 0.0f;
        wC[initC] = 0.0f;
        maskC[initC] = 0u;
    }
    int bestC = -1;
    float bestW = 0.0f;
    [loop] for (int c = 0; c < 8; ++c) {
        int3 o = int3(c & 1, (c >> 1) & 1, (c >> 2) & 1);
        float tri = (o.x != 0 ? fs.x : 1.0f - fs.x) * (o.y != 0 ? fs.y : 1.0f - fs.y) * (o.z != 0 ? fs.z : 1.0f - fs.z);
        if (tri <= 0.0f) continue;
        uint3 ci = uint3(c0 + o);
        uint base = (ci.x + g.dim.x * (ci.y + g.dim.y * ci.z)) * kProbeRows;
        uint4 r0 = LP_PROBE_BUFFER[base];
        if ((r0.x & 3u) != 1u) continue;   // bit 0 = valida, bit 1 = desligada (dentro de geometria)

        float3 off = float3(f16tof32(r0.x >> 16), ProbeHalf2(r0.y));
        float3 probe = g.origin + float3(ci) * g.spacing + off;
        float plane = dot(probe - p, n) / g.spacing * 5.0f + 0.5f;
        float birthWeight = ProbeHalf2(LP_PROBE_BUFFER[base + 3u].w).y;
        birthWeight = (birthWeight > 0.0f) ? clamp(birthWeight, 0.02f, 1.0f) : 0.02f;
        float w = max(tri * ProbeSeen(g, base, probe, n, pv, plane) * birthWeight, 1e-12f);
        evC[c] = ProbeEvalSh(base, r0, n);
        wC[c] = w;
        maskC[c] = (r0.x >> 2u) & 0x3Fu;
        if (w > bestW) { bestW = w; bestC = c; }
    }
    uint reach = 0xFFu;
    if (g.surfaceBias > 0.0f && bestC >= 0) {
        reach = 1u << uint(bestC);
        [unroll] for (int cs = 0; cs < 8; ++cs) {
            if (wC[cs] >= 0.45f * bestW) reach |= (1u << uint(cs));
        }
        [unroll] for (int step = 0; step < 3; ++step) {
            uint next = reach;
            [unroll] for (int c2 = 0; c2 < 8; ++c2) {
                if ((reach & (1u << uint(c2))) == 0u) continue;
                [unroll] for (int a = 0; a < 3; ++a) {
                    uint nb = uint(c2) ^ (1u << uint(a));
                    uint bit = uint(a) * 2u + (((uint(c2) & (1u << uint(a))) != 0u) ? 0u : 1u);
                    if ((maskC[c2] & (1u << bit)) == 0u) next |= (1u << nb);
                }
            }
            reach = next;
        }
    }
    [unroll] for (int c3 = 0; c3 < 8; ++c3) {
        if (wC[c3] > 0.0f) {
            float rw = ((reach & (1u << uint(c3))) != 0u) ? 1.0f : unreachScale;
            float wc = wC[c3] * rw;
            sum += evC[c3] * wc;
            wsum += wc;
        }
    }
    e = sum / max(wsum, 1e-6f);   // nenhuma sonda enxerga o ponto: fica escuro, em vez de receber a luz do outro lado da parede

    const float kLowConf = 0.025f;
    if (wsum < kLowConf) {
        // Confianca baixa na quina: B-spline cubica nas 4x4x4 sondas ao redor, mantendo visibilidade e plano do ponto real.
        int4 ix, iy, iz;
        float4 wx, wy, wz;
        ProbeBsplineAxis(q.x, int(g.dim.x), ix, wx);
        ProbeBsplineAxis(q.y, int(g.dim.y), iy, wy);
        ProbeBsplineAxis(q.z, int(g.dim.z), iz, wz);

        uint2 openNegX = uint2(0u, 0u), openPosX = uint2(0u, 0u);
        uint2 openNegY = uint2(0u, 0u), openPosY = uint2(0u, 0u);
        uint2 openNegZ = uint2(0u, 0u), openPosZ = uint2(0u, 0u);
        uint2 bReach = uint2(0u, 0u);
        bool haveSeed = false;
        int seedX = bestC >= 0 ? c0.x + (bestC & 1) : -1;
        int seedY = bestC >= 0 ? c0.y + ((bestC >> 1) & 1) : -1;
        int seedZ = bestC >= 0 ? c0.z + (bestC >> 2) : -1;
        [loop] for (int oz0 = 0; oz0 < 4; ++oz0) {
            [loop] for (int oy0 = 0; oy0 < 4; ++oy0) {
                [loop] for (int ox0 = 0; ox0 < 4; ++ox0) {
                    uint3 ci0 = uint3(ix[ox0], iy[oy0], iz[oz0]);
                    uint base0 = (ci0.x + g.dim.x * (ci0.y + g.dim.y * ci0.z)) * kProbeRows;
                    uint wallMask0 = (LP_PROBE_BUFFER[base0].x >> 2u) & 0x3Fu;
                    uint b = uint(ox0 + 4 * (oy0 + 4 * oz0));
                    uint bit = 1u << (b & 31u);
                    if (b < 32u) {
                        if (ox0 > 0 && (wallMask0 & 1u) == 0u)  openNegX.x |= bit;
                        if (ox0 < 3 && (wallMask0 & 2u) == 0u)  openPosX.x |= bit;
                        if (oy0 > 0 && (wallMask0 & 4u) == 0u)  openNegY.x |= bit;
                        if (oy0 < 3 && (wallMask0 & 8u) == 0u)  openPosY.x |= bit;
                        if (oz0 > 0 && (wallMask0 & 16u) == 0u) openNegZ.x |= bit;
                        if (oz0 < 3 && (wallMask0 & 32u) == 0u) openPosZ.x |= bit;
                        if (ix[ox0] == seedX && iy[oy0] == seedY && iz[oz0] == seedZ) { bReach.x |= bit; haveSeed = true; }
                    } else {
                        if (ox0 > 0 && (wallMask0 & 1u) == 0u)  openNegX.y |= bit;
                        if (ox0 < 3 && (wallMask0 & 2u) == 0u)  openPosX.y |= bit;
                        if (oy0 > 0 && (wallMask0 & 4u) == 0u)  openNegY.y |= bit;
                        if (oy0 < 3 && (wallMask0 & 8u) == 0u)  openPosY.y |= bit;
                        if (oz0 > 0 && (wallMask0 & 16u) == 0u) openNegZ.y |= bit;
                        if (oz0 < 3 && (wallMask0 & 32u) == 0u) openPosZ.y |= bit;
                        if (ix[ox0] == seedX && iy[oy0] == seedY && iz[oz0] == seedZ) { bReach.y |= bit; haveSeed = true; }
                    }
                }
            }
        }
        if (haveSeed && g.surfaceBias > 0.0f) {
            [unroll] for (int step = 0; step < 3; ++step) {
                uint2 next = bReach;
                next.x |= ((bReach.x & openNegX.x) >> 1u) | ((bReach.x & openPosX.x) << 1u);
                next.y |= ((bReach.y & openNegX.y) >> 1u) | ((bReach.y & openPosX.y) << 1u);
                next.x |= ((bReach.x & openNegY.x) >> 4u) | ((bReach.x & openPosY.x) << 4u);
                next.y |= ((bReach.y & openNegY.y) >> 4u) | ((bReach.y & openPosY.y) << 4u);
                next.x |= ((bReach.x & openNegZ.x) >> 16u) | (((bReach.y & openNegZ.y) & 0xFFFFu) << 16u);
                next.y |= ((bReach.y & openNegZ.y) >> 16u);
                next.x |= (((bReach.x & openPosZ.x) & 0xFFFFu) << 16u);
                next.y |= ((bReach.x & openPosZ.x) >> 16u) | (((bReach.y & openPosZ.y) & 0xFFFFu) << 16u);
                bReach = next;
            }
        }

        float3 sum1 = 0.0f;
        float wsum1 = 0.0f;
        [loop] for (int oz = 0; oz < 4; ++oz) {
            if (wz[oz] <= 0.0f) continue;
            [loop] for (int oy = 0; oy < 4; ++oy) {
                float wyz = wy[oy] * wz[oz];
                if (wyz <= 0.0f) continue;
                [loop] for (int ox = 0; ox < 4; ++ox) {
                    float bw = wx[ox] * wyz;
                    if (bw <= 0.0f) continue;
                    uint b = uint(ox + 4 * (oy + 4 * oz));
                    bool reachable = !haveSeed || g.surfaceBias <= 0.0f || (((b < 32u ? bReach.x : bReach.y) & (1u << (b & 31u))) != 0u);
                    float rw = reachable ? 1.0f : unreachScale;
                    if (rw <= 0.0f) continue;
                    uint3 ci = uint3(ix[ox], iy[oy], iz[oz]);
                    uint base = (ci.x + g.dim.x * (ci.y + g.dim.y * ci.z)) * kProbeRows;
                    uint4 r0 = LP_PROBE_BUFFER[base];
                    if ((r0.x & 3u) != 1u) continue;
                    float3 off = float3(f16tof32(r0.x >> 16), ProbeHalf2(r0.y));
                    float3 probe = g.origin + float3(ci) * g.spacing + off;
                    float plane = dot(probe - p, n) / g.spacing * 5.0f + 0.5f;
                    if (plane <= 0.0f) continue;
                    float birthWeight = ProbeHalf2(LP_PROBE_BUFFER[base + 3u].w).y;
                    birthWeight = (birthWeight > 0.0f) ? clamp(birthWeight, 0.02f, 1.0f) : 0.02f;
                    float w = bw * ProbeSeen(g, base, probe, n, pv, plane) * birthWeight * rw;
                    sum1 += ProbeEvalSh(base, r0, n) * w;
                    wsum1 += w;
                }
            }
        }
        float3 e1 = sum1 / max(wsum1, 1e-3f);   // piso maior: sondas quase tapadas, somadas, nao viram luz de fora
        float conf = smoothstep(0.0f, kLowConf, wsum);
        float better = saturate((wsum1 - wsum) / max(wsum1, 1e-6f));
        e = lerp(e, e1, (1.0f - conf) * better);
        wsum = max(wsum, wsum1);
    }
    return wsum > 0.0f;
}
#endif
