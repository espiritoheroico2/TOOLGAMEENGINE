// Leitura da grade de sondas de GI: espelha ProbeGrid::Irradiance (src/Rt/ProbeGrid.cpp). Os raios ficam na CPU (ProbeGrid::Update).
// Compilado pela ToolEngine (assets/shaders/hlsl/gi_probes.hlsl) em D3D12 e Vulkan.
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

float2 ProbeMoments(uint base, float3 dirFromProbe) {
    float2 uv = ProbeOctaUv(dirFromProbe) - 0.5f;
    int2 t = int2(floor(uv));
    float2 a = uv - float2(t);
    float2 m = 0.0f;
    [unroll] for (int k = 0; k < 4; ++k) {
        int2 o = int2(k & 1, k >> 1);
        uint cell = ProbeOctaWrap(t + o);
        float w = (o.x != 0 ? a.x : 1.0f - a.x) * (o.y != 0 ? a.y : 1.0f - a.y);
        m += ProbeHalf2(LP_PROBE_BUFFER[base + 4u + (cell >> 2)][cell & 3u]) * w;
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

// Irradiancia/pi em `p`. `toViewer` = recuo em metros na direcao da camera (ProbeGridDesc::viewBias, no maximo metade da distancia).
// Devolve false se nenhuma das 8 sondas vizinhas serve.
bool ProbeIrradiance(ProbeGridParams g, float3 p, float3 n, float3 toViewer, out float3 e) {
    float3 q = (p + n * g.surfaceBias - g.origin) / g.spacing;   // ja afastado: parede no plano das sondas cairia na celula do outro lado
    int3 c0 = clamp(int3(floor(q)), 0, int3(g.dim) - 2);
    float3 f = saturate(q - float3(c0));
    float3 pv = p + n * g.surfaceBias + toViewer;
    float3 sum = 0.0f;
    float wsum = 0.0f;
    [loop] for (int c = 0; c < 8; ++c) {
        int3 o = int3(c & 1, (c >> 1) & 1, (c >> 2) & 1);
        float tri = (o.x != 0 ? f.x : 1.0f - f.x) * (o.y != 0 ? f.y : 1.0f - f.y) * (o.z != 0 ? f.z : 1.0f - f.z);
        if (tri <= 0.0f) continue;
        uint3 ci = uint3(c0 + o);
        uint base = (ci.x + g.dim.x * (ci.y + g.dim.y * ci.z)) * kProbeRows;
        uint4 r0 = LP_PROBE_BUFFER[base];
        if ((r0.x & 3u) != 1u) continue;   // bit 0 = valida, bit 1 = desligada (dentro de geometria)

        float3 off = float3(f16tof32(r0.x >> 16), ProbeHalf2(r0.y));
        float3 probe = g.origin + float3(ci) * g.spacing + off, toProbe = probe - pv;
        float dist = length(toProbe);
        float bf = dist > 1e-5f ? (dot(toProbe, n) / dist + 1.0f) * 0.5f : 1.0f;
        float seen = max(0.2f, bf * bf) * max(0.01f, saturate(dot(probe - p, n) / g.spacing * 5.0f + 0.5f));   // atras do plano da superficie nao conta
        float2 m = ProbeMoments(base, -toProbe);
        if (dist > m.x) {
            float var = min(max(m.y - m.x * m.x, 1e-3f), g.maxVisSigma * g.maxVisSigma);
            float dd = dist - m.x;
            float vis = var / (var + dd * dd);
            seen *= max(vis * vis * vis, 1e-4f);
        }
        if (seen < 0.2f) seen *= seen * seen * 25.0f;   // sonda quase tapada some de vez
        float w = max(tri * seen, 1e-12f);
        sum += ProbeEvalSh(base, r0, n) * w;
        wsum += w;
    }
    e = sum / max(wsum, 1e-6f);   // nenhuma sonda enxerga o ponto: fica escuro, em vez de receber a luz do outro lado da parede
    return wsum > 0.0f;
}
#endif
