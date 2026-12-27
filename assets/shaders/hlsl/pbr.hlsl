// ToolEngine - shader PBR com a iluminacao da Light Prism (entradas: VSMain, PSMain).
// Os modulos da LightPrism estao em assets/shaders/lightprism (copia fiel de third_party/LightPrism/shaders).
// Registradores (unicos por tipo): t0 AlbedoMap; t1/t2 luzes pontuais/spot; t3..t6 mapas de sombra das cascatas;
// t8/t9 clusters (LightGrid, LightIndexList); t17 Instances (VS); t15 IblBrdfLut; b0 Globals; b1 sol; b2 CSM; b3 ambiente (IBL SH9); b4 FrameBuffer (so VS);
// b5 ClusterGrid; b6 ObjectBuffer (so VS); b7 PointShadowCB; t10..t13 mapas de sombra de pontuais/spot.
// LIMITE DE BUFFERS: o pipeline soma os cbuffers dos dois estagios (VS + PS) e o Vulkan aceita 8 UBO dinamicos.
// Contagem medida no SPIR-V (VS: b4, b6 = 2; PS: b0,b1,b2,b3,b5,b7 + b6 = 7; total 9). Para caber em 8, a neblina
// (fogColor/fogParams, constantes por objeto) vai do VS para o PS por nointerpolation, e o PS NAO le b6: total 2 + 6 = 8.
#define LP_ENABLE_CSM
#define LP_ENABLE_POINT_SHADOWS // sombras de pontuais/spot da engine (engine_point_shadow.hlsli)
#include "engine_cluster_lighting.hlsli"
#include "../lightprism/Common/Ibl.hlsli"
#include "../lightprism/Common/Tonemap.hlsli"
#include "../lightprism/Common/SssBurley.hlsli"
#include "surface_common.hlsl"

cbuffer FrameBuffer : register(b4) {
  float4x4 viewProj;
  float4x4 view;        // mundo -> camera (profundidade de view para escolher a cascata)
  float3   cameraPos; float sunRt;   // sunRt = 1 quando a sombra do sol vem do mapa por raio (SunVisMap) neste quadro
  float4   aerialColor;  // rgb = cor do horizonte/espalhamento (linear), w = densidade exponencial (0 = desligado)
  float4   aerialParams; // x = distancia inicial (m), y = altitude base (m), z = queda por altitude (1/m), w = opacidade max
  float4   probeCenter;  // sonda ativa: xyz = centro (mundo); w = 1 quando a projecao em caixa (parallax) esta ligada
  float4   probeHalf;    // sonda ativa: xyz = meia-medida da sala (mundo); w = filtro global de textura (0..6)
  float4   sssShadow;    // SSS Prismatic: rgb = sombra, w = wrap (0..1)
  float4   sssNeutral;   // SSS Prismatic: rgb = neutro, w = strength (0..1)
  float4   sssHighlight; // SSS Prismatic: rgb = highlight, w = enabled (0/1)
};
#ifdef PBR_LEGACY_OBJECT
cbuffer ObjectBuffer : register(b6) {
  float4x4 world;
  float4   baseColor;
  float    metallic;
  float    roughness;
  float    receiveShadow; // 1 = este objeto recebe sombra
  float    _pad1;
  float4   texInfo;       // largura, altura, 1 = tem textura de albedo (AlbedoMap)
  float4   emissive;      // rgb = radiancia emissiva (cor x intensidade), linear; soma antes do tone mapping (bloom)
  float4   fogColor;      // rgb = cor da neblina (linear)
  float4   fogParams;     // x = inicio (m), y = fim (m), z = quantidade maxima (0 = sem neblina)
};
#else
struct InstanceData {
  float4x4 world;
  float4 baseColor;
  float metallic, roughness, receiveShadow, _pad1;
  float4 texInfo;
  float4 emissive;
  float4 fogColor;
  float4 fogParams;
};
StructuredBuffer<InstanceData> Instances : register(t17); // t15 = IblBrdfLut (Light Prism): nao reusar
#endif
Texture2D AlbedoMap : register(t0);
Texture2D NormalMap : register(t18); // mapa de normais em espaco tangente (material); so lido quando a forca (normalStrength) > 0
#ifdef TOOL_COMBINED_SAMPLERS
// OpenGL: textura e sampler sao um objeto so. A engine escolhe o filtro ao ligar a textura (setTextureSampler).
SamplerState AlbedoMap_sampler;
SamplerState NormalMap_sampler;
#else
// Samplers fixos na root signature (sem descritor dinamico por draw); s2 pertence a IblSampler (Ibl.hlsli).
SamplerState TexNearest   : register(s0);
SamplerState TexBilinear  : register(s1);
SamplerState TexTrilinear : register(s3);
SamplerState TexAniso2    : register(s4);
SamplerState TexAniso4    : register(s5);
SamplerState TexAniso8    : register(s6);
SamplerState TexAniso16   : register(s7);
#endif
Texture2D<float4> GiMap : register(t21); // GI por sondas (ddgi_sample.hlsl): rgb = irradiancia/pi, a = quanto substitui o ambiente da cena (0 = desligada)
Texture2D<float> AoMap : register(t14); // AO (gtao.hlsl ou ssao.hlsl): 1 = sem oclusao; so afeta a luz ambiente, como na Light Prism  // Load, sem sampler: amostragem "mais proximo" com repeticao
#include "engine_ao.hlsli"
StructuredBuffer<SssProfileGPU> SssProfiles : register(t22); // Perfis SSS por material (0 = Off, 1..63 = Physical Burley / Stylized SSP)

struct VSIn  { float3 pos : ATTRIB0; float3 normal : ATTRIB1; float2 uv : ATTRIB2;
#ifndef PBR_LEGACY_OBJECT
  uint iid : ATTRIB3;
#endif
};
struct VSOut {
  float4 clip : SV_Position;
  float3 worldPos : TEXCOORD0;
  float3 normal : TEXCOORD1;
  float2 uv : TEXCOORD2;
  float3 toCam : TEXCOORD3;     // cameraPos - worldPos (linear no mundo: a interpolacao e exata; normalizado no PS)
  float  viewDepth : TEXCOORD4; // -view.z do ponto (tambem linear no mundo)
  nointerpolation float4 baseColor : TEXCOORD5;
  nointerpolation float4 material  : TEXCOORD6; // x = metallic, y = roughness, z = receiveShadow
  nointerpolation float4 texInfo   : TEXCOORD7;
  nointerpolation float3 emissive  : TEXCOORD8;
  nointerpolation float4 fogColor  : TEXCOORD9;  // neblina: vem do VS para o PS nao ler b6 (limite de UBO)
  nointerpolation float4 fogParams : TEXCOORD10;
  nointerpolation float4 uvXform   : TEXCOORD11; // material: x,y = tiling de UV; z,w = offset de UV (tiling 0 = 1, de instancias antigas)
  nointerpolation float2 normalInfo : TEXCOORD12; // material: x = forca do normal map (0 = sem mapa), y = alpha cutoff (0 = desligado)
  nointerpolation float4 aerialColor : TEXCOORD13;  // perspectiva aerea global (do FrameBuffer no VS -> PS sem UBO extra)
  nointerpolation float4 aerialParams : TEXCOORD14;
  nointerpolation float4 sssS   : TEXCOORD17;   // SSS Prismatic: rgb = sombra, w = wrap
  nointerpolation float4 sssN   : TEXCOORD18;   // SSS Prismatic: rgb = neutro, w = strength
  nointerpolation float4 sssH   : TEXCOORD19;   // SSS Prismatic: rgb = highlight, w = enabled
  nointerpolation float sunFromRt : TEXCOORD20; // 1 = sombra do sol pelo mapa por raio (sunRt do FrameBuffer, lido no VS: o PS nao le b4)
  nointerpolation uint  texFilter : TEXCOORD21; // filtro global (probeHalf.w, lido no VS: o PS nao le b4)
};

// Decodifica forca do normal map (0..2) e alpha cutoff (0..1) empacotados em UM float (sobra de fogParams.w):
// valor = forcaQ * 1024 + cutoffQ, cada metade em 0..1023 (soma < 2^20, exata em float32). Veja gpu_renderer.hpp (packMaterialExtra).
float2 UnpackNormalCutoff(float packed) {
  float v = floor(packed + 0.5f);
  float sq = floor(v / 1024.0f);
  float cq = v - sq * 1024.0f;
  return float2(sq * (2.0f / 1023.0f), cq * (1.0f / 1023.0f));
}

// Normal de mundo correta mesmo com escala nao uniforme: usa a transposta da inversa (cofatores das linhas da matriz 3x3).
// Multiplicar pela propria matriz (o que o codigo fazia) inclina as normais de caixas esticadas: reflexo e luz saem "tortos".
float3 WorldNormal(float3x3 M, float3 n) {
  float3 r0 = M[0], r1 = M[1], r2 = M[2];
  float3 c = float3(dot(cross(r1, r2), n), dot(cross(r2, r0), n), dot(cross(r0, r1), n));
  return normalize(c) * (dot(r0, cross(r1, r2)) < 0.0 ? -1.0 : 1.0);   // espelhamento (det < 0) inverte o lado
}

VSOut VSMain(VSIn i) {
  VSOut o;
#ifdef PBR_LEGACY_OBJECT
  float4x4 instanceWorld = world;
  float4 instanceBaseColor = baseColor;
  float instanceMetallic = metallic;
  float instanceRoughness = roughness;
  float instanceReceiveShadow = receiveShadow;
  float4 instanceTexInfo = texInfo;
  float4 instanceEmissive = emissive;
  float4 instanceFogColor = fogColor;
  float4 instanceFogParams = fogParams;
  // Sobras de 4 floats do layout (pad, texInfo.w, emissive.w, fogColor.w): tiling e offset de UV do material.
  float4 instanceUvXform = float4(_pad1, texInfo.w, emissive.w, fogColor.w);
#else
  InstanceData d = Instances[i.iid];
  float4x4 instanceWorld = d.world;
  float4 instanceBaseColor = d.baseColor;
  float instanceMetallic = d.metallic;
  float instanceRoughness = d.roughness;
  float instanceReceiveShadow = d.receiveShadow;
  float4 instanceTexInfo = d.texInfo;
  float4 instanceEmissive = d.emissive;
  float4 instanceFogColor = d.fogColor;
  float4 instanceFogParams = d.fogParams;
  float4 instanceUvXform = float4(d._pad1, d.texInfo.w, d.emissive.w, d.fogColor.w);   // tiling xy, offset xy
#endif
  float4 wp = mul(instanceWorld, float4(i.pos, 1.0));
  o.worldPos = wp.xyz;
  o.normal = WorldNormal((float3x3)instanceWorld, i.normal);
  o.uv = i.uv;
  precise float4 clipP = mul(viewProj, wp);   // precise: mesma posicao no prepasso e no opaco (depth igual, early-Z)
  o.clip = clipP;
  o.toCam = cameraPos - wp.xyz;
  o.viewDepth = -mul(view, wp).z;
  o.baseColor = instanceBaseColor;
  o.material = float4(instanceMetallic, instanceRoughness, instanceReceiveShadow, 0.0f);
  o.texInfo = instanceTexInfo;
  o.emissive = instanceEmissive.rgb;
  o.fogColor = instanceFogColor;
  o.fogParams = instanceFogParams;
  o.uvXform = instanceUvXform;
  o.normalInfo = UnpackNormalCutoff(instanceFogParams.w);
  o.aerialColor = aerialColor;
  o.aerialParams = aerialParams;

  o.sssS = sssShadow; o.sssN = sssNeutral; o.sssH = sssHighlight;
  o.sunFromRt = sunRt;
  o.texFilter = uint(max(probeHalf.w, 0.0f) + 0.5f);
  return o;
}

#ifndef PBR_LEGACY_OBJECT
// Entity Manager (EM2): o mesmo vertex shader, mas a instancia vem de INDIRECAO: o compute de culling (entity_cull.hlsl) grava, por
// (grupo, LOD), os indices das instancias visiveis em VisIdx, e o draw indireto usa batchInfo.x como inicio da faixa do draw.
// Mesmo VSOut e mesmo PSMain do caminho de sempre (a imagem e a mesma).
StructuredBuffer<uint> VisIdx : register(t19);
VSOut VSMainEm(VSIn i) {
  VSOut o;
  InstanceData d = Instances[VisIdx[i.iid]];
  float4x4 instanceWorld = d.world;
  float4 wp = mul(instanceWorld, float4(i.pos, 1.0));
  o.worldPos = wp.xyz;
  o.normal = WorldNormal((float3x3)instanceWorld, i.normal);
  o.uv = i.uv;
  precise float4 clipP = mul(viewProj, wp);   // precise: mesma posicao no prepasso e no opaco (depth igual, early-Z)
  o.clip = clipP;
  o.toCam = cameraPos - wp.xyz;
  o.viewDepth = -mul(view, wp).z;
  o.baseColor = d.baseColor;
  o.material = float4(d.metallic, d.roughness, d.receiveShadow, 0.0f);
  o.texInfo = d.texInfo;
  o.emissive = d.emissive.rgb;
  o.fogColor = d.fogColor;
  o.fogParams = d.fogParams;
  o.uvXform = float4(d._pad1, d.texInfo.w, d.emissive.w, d.fogColor.w);   // tiling xy, offset xy
  o.normalInfo = UnpackNormalCutoff(d.fogParams.w);
  o.aerialColor = aerialColor;
  o.aerialParams = aerialParams;

  o.sssS = sssShadow; o.sssN = sssNeutral; o.sssH = sssHighlight;
  o.sunFromRt = sunRt;
  o.texFilter = uint(max(probeHalf.w, 0.0f) + 0.5f);
  return o;
}
#endif

// Converte sRGB [0,1] para linear exato para compensar a recodificacao automatica do alvo RGBA8_SRGB.
float3 SrgbToLinearExact(float3 c) {
  c = saturate(c);
  float3 lo = c / 12.92f;
  float3 hi = pow((c + 0.055f) / 1.055f, 2.4f);
  return lerp(hi, lo, step(c, 0.04045f));
}

// ACES (Narkowicz). O alvo final e sRGB: o hardware converte; por isso so o tone mapping linear aqui (como pede a LightPrism).
float3 ToneMapACESFilm(float3 x) { return ACESFilm3(x); }

// LUT da BRDF (split-sum) gerada pela LightPrism (Ibl::BuildBrdfLut, 32x32): x = NoV, y = rugosidade; R = A, G = B.
static const float LUT_SIZE = 32.0f;
float2 BrdfLutBilinear(float NoV, float rough) {
  float2 lutUv = clamp(float2(saturate(NoV), saturate(rough)), 0.5f / LUT_SIZE, 1.0f - 0.5f / LUT_SIZE);
#ifdef TOOL_COMBINED_SAMPLERS
  float2 p = lutUv * LUT_SIZE - 0.5f;   // ja limitado acima: p fica em 0..LUT_SIZE-1
  int2 a = int2(p), b = min(a + 1, int(LUT_SIZE) - 1);
  float2 f = p - a;
  return lerp(lerp(IblBrdfLut.Load(int3(a, 0)).rg, IblBrdfLut.Load(int3(b.x, a.y, 0)).rg, f.x),
              lerp(IblBrdfLut.Load(int3(a.x, b.y, 0)).rg, IblBrdfLut.Load(int3(b, 0)).rg, f.x), f.y);
#else
  return IblBrdfLut.SampleLevel(TexBilinear, lutUv, 0.0f);
#endif
}

#ifdef TOOL_COMBINED_SAMPLERS
#define SampleMat(t, uv, dx, dy, filter) t.SampleGrad(t##_sampler, uv, dx, dy)
#else
// Amostra AlbedoMap/NormalMap com o sampler fixo do filtro ativo; derivadas ja calculadas fora de ramo.
float4 SampleMat(Texture2D t, float2 uv, float2 dx, float2 dy, uint filter) {
  [branch] switch (filter) {
    case 0u: return t.SampleGrad(TexNearest, uv, dx, dy);
    case 1u: return t.SampleGrad(TexBilinear, uv, dx, dy);
    case 2u: return t.SampleGrad(TexTrilinear, uv, dx, dy);
    case 3u: return t.SampleGrad(TexAniso2, uv, dx, dy);
    case 4u: return t.SampleGrad(TexAniso4, uv, dx, dy);
    case 5u: return t.SampleGrad(TexAniso8, uv, dx, dy);
    default: return t.SampleGrad(TexAniso16, uv, dx, dy);
  }
}
#endif

// Transmissao fina (Barre-Brisebois & Bouchard) + wrap difuso suave no terminador para modo fisico Burley.
float3 EvalPhysicalSssLight(float3 N, float3 L, float3 V, float3 rad, float3 albedo,
                            float3 scatterCol, float thick, float dist, float power,
                            float trans, float wrap) {
  float3 outCol = 0.0f;
  if (trans > 0.001f) {
    outCol += LpThinSubsurfaceTransmission(N, L, V, rad, albedo, scatterCol, thick, dist, power, trans);
  }
  float ndl = dot(N, L);
  float wrapTerm = max(0.0f, (ndl + wrap) / (1.0f + wrap)) - max(0.0f, ndl);
  outCol += rad * albedo * scatterCol * (wrapTerm / LP_PI) * 0.5f;
  return outCol;
}

// Recorte de uma folha de sprites: a leitura nao sai dele. `cell` e o tamanho, em pixels da imagem, de um ponto do nivel de
// mip lido; o limite cai na grade desse nivel, para a celula vizinha nao entrar nem com a imagem reduzida.
void ClampToFrame(inout float2 uv, inout float2 dx, inout float2 dy, float2 tiling, float2 offset, float2 size) {
  float2 lo = min(offset, offset + tiling) * size, hi = max(offset, offset + tiling) * size;
  float2 g = max(abs(dx), abs(dy)) * size;
  float rate = max(max(g.x, g.y), 1e-6f);
  float largest = max(1.0f, exp2(floor(log2(max(min(hi.x - lo.x, hi.y - lo.y), 1.0f)))) * 0.5f);   // ao menos 2 pontos no recorte
  float cell = clamp(exp2(ceil(log2(rate))), 1.0f, largest);
  float scale = min(1.0f, cell / rate);
  dx *= scale; dy *= scale;
  float2 a = (ceil(lo / cell - 1e-3f) + 0.5f) * cell, b = (floor(hi / cell + 1e-3f) - 0.5f) * cell;
  float2 mid = 0.5f * (lo + hi);
  a = min(a, mid); b = max(b, mid);
  uv = clamp(uv * size, a, b) / size;
}

float4 PSMain(VSOut i) : SV_Target {
  // UV do material: uv * tiling + offset (tiling 0 vem de instancia sem material = 1). Vale para albedo e normal map.
  float2 tiling = float2(abs(i.uvXform.x) > 1e-6f ? i.uvXform.x : 1.0f, abs(i.uvXform.y) > 1e-6f ? i.uvXform.y : 1.0f);
  float2 uv = i.uv * tiling + i.uvXform.zw;
  // Derivadas ANTES de qualquer discard/ramo (precisam de todos os pixels do quad): base TBN sem tangentes na malha.
  float3 dp1 = ddx(i.worldPos), dp2 = ddy(i.worldPos);
  float2 duv1 = ddx(uv), duv2 = ddy(uv);

  float3 albedo = i.baseColor.rgb;
  float texA = 1.0f;
  // Desempacota packShaderInfo: bit0=hasTex, bits1..4=shaderMode, bits5..11=clearcoat (0..127), bits12..18=transmission (0..127),
  // bits19..20=reflexos, bit21=SSP, bit22=nearest, bit23=alfa da textura. Os 24 bits estao em uso.
  // Inteiro exato (nointerpolation): sem somar 0,5, que acima de 2^23 (bit 23 ligado) nao cabe no float e muda o valor.
  uint packedInfo = uint(max(i.texInfo.z, 0.0f));
  bool hasTex = (packedInfo & 1u) != 0u;
  int shaderMode = int((packedInfo >> 1u) & 15u);
  float clearcoat = float((packedInfo >> 5u) & 127u) / 127.0f;
  float transmission = float((packedInfo >> 12u) & 127u) / 127.0f;
  bool objSsp = (packedInfo & (1u << 21u)) != 0u;
  bool matNearest = (packedInfo & (1u << 22u)) != 0u;
  bool texAlphaBlend = (packedInfo & (1u << 23u)) != 0u;   // sprite: o alfa da textura entra no alfa de saida
  uint matFilter = matNearest ? 0u : i.texFilter;
  uint packedSR = uint(floor(max(i.material.z, 0.0f) + 0.5f));   // bit0=recebe sombra, bits1..6=perfil SSS, bit7=preso ao recorte
  if (hasTex) {
    if ((packedSR & 128u) != 0u) ClampToFrame(uv, duv1, duv2, tiling, i.uvXform.zw, i.texInfo.xy);
    float4 tex = SampleMat(AlbedoMap, uv, duv1, duv2, matFilter);
    albedo *= tex.rgb;
    texA = tex.a;
  }
  // Alpha cutoff (so materiais em Alpha, cutoff > 0): descarta o pixel abaixo do corte. Cutoff 0 = caminho opaco intacto.
  if (i.normalInfo.y > 0.0f && i.baseColor.a * texA < i.normalInfo.y) discard;
  float metal = i.material.x;
  float rough = i.material.y;
  float receive = float(packedSR & 1u);
  uint sssIdx = (packedSR >> 1u) & 63u;
  float3 N = normalize(i.normal);
  // Normal map em espaco tangente (forca 0 = sem mapa). Quadro de cotangentes (Schuler / "perturb normal"): T e B saem das
  // derivadas da posicao e da UV, sem precisar de tangentes na malha. Convencao OpenGL (verde para cima): o V da imagem
  // cresce para baixo, entao o canal verde e invertido. A forca faz lerp entre a normal da malha (0) e a perturbada (1);
  // ate 2 extrapola (efeito mais marcante).
  if (i.normalInfo.x > 0.0f) {
    float4 ns = SampleMat(NormalMap, uv, duv1, duv2, matFilter);
    float2 nxy = ns.xy * 2.0f - 1.0f;
    float nz = (ns.z < 0.01f) ? sqrt(max(0.0f, 1.0f - dot(nxy, nxy))) : (ns.z * 2.0f - 1.0f);
    float3 tn = float3(nxy.x, -nxy.y, nz);
    float3 dp2perp = cross(dp2, N);
    float3 dp1perp = cross(N, dp1);
    float3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    float3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float invmax = rsqrt(max(max(dot(T, T), dot(B, B)), 1e-12f));   // UV degenerada: T e B ~0, cai na normal da malha
    float3 Np = normalize(T * (tn.x * invmax) + B * (tn.y * invmax) + N * tn.z);
    N = normalize(lerp(N, Np, i.normalInfo.x));
  }
  SurfaceData s;
  s.N = N;
  s.V = normalize(i.toCam);
  s.albedo = albedo;
  s.metallic = metal;
  // Geometric Specular AA: suaviza especular em arestas e micro-triangulos via variancia da normal na tela.
  float3 dndu = ddx(N), dndv = ddy(N);
  float geomRoughVar = min(0.18f, 0.25f * (dot(dndu, dndu) + dot(dndv, dndv)));
  s.roughness = sqrt(saturate(rough * rough + geomRoughVar));
  s.roughness = max(s.roughness, LP_MIN_ROUGHNESS);

  // Luz ambiente (IBL, como Ibl::IblEvaluate da LightPrism) com compensacao de multiplo espalhamento (Fdez-Aguera).
  float ao = EngineAo(int2(i.clip.xy));
  float NoV = max(dot(N, s.V), 1e-4f);
  float3 F0 = lerp(float3(0.04f, 0.04f, 0.04f), albedo, metal);
  float2 ab = BrdfLutBilinear(NoV, s.roughness);            // A = escala de F0, B = vies (split-sum)
  float3 FssEss = F0 * ab.x + ab.y;
  float Ess = saturate(ab.x + ab.y);
  float Ems = 1.0f - Ess;
  float3 Favg = F0 + (1.0f - F0) / 21.0f;
  float3 FmsEms = (FssEss * Favg * Ems) / max(1.0f - Favg * Ems, 1e-4f);
  float3 kS = FssEss + FmsEms;
  float3 kD = max(1.0f - kS, 0.0f) * (1.0f - metal);        // energia que nao vira especular
  float3 R = normalize(lerp(N, N * (2.0f * dot(N, s.V)) - s.V, IblDominantDirFactor(s.roughness)));
  // Luz indireta: a irradiancia SH9 do ambiente. Dentro de uma Indirect Light Probe, o editor troca essa SH pela
  // irradiancia capturada na sonda (gpu_renderer, setIndirectProbe). Sem reflexo de sonda: so difuso indireto.
  // AO so no difuso; o especular usa oclusao especular (Lagarde, IblSpecularOcclusion: depende de NoV, ao e rugosidade).
  // Antes o ao multiplicava o especular inteiro: espelhos/metais lisos escureciam como se fossem foscos. A luz direta nao leva AO.
  // GI por sondas: a irradiancia do ponto no lugar do ambiente uniforme (ceu tapado por paredes e cor rebatida). O especular usa a mesma
  // irradiancia: dentro de uma sala fechada ele nao pode refletir um ceu que ninguem ve.
  float4 gi = GiMap.Load(int3(int2(i.clip.xy), 0));
  float3 irr = lerp(IblEvaluateIrradiance(N) * Ibl.intensity, gi.rgb, gi.a);
  float3 specEnv = lerp(IblEvaluateIrradiance(R) * Ibl.intensity, gi.rgb, gi.a);
  float3 ambient = kD * albedo * irr * ao + kS * specEnv * IblSpecularOcclusion(NoV, ao, s.roughness);
  float3 color = ambient;
  // Luzes do sol, pontuais e spot: pelos clusters (e pelas cascatas do sol).
  color += EvaluateClusteredLights(s, i.worldPos, i.clip.xy, i.viewDepth, receive, i.sunFromRt);
  // Subsurface Scattering (por perfil em SssProfiles[sssIdx] ou fallback legado no FrameBuffer).
  if (shaderMode == 0) {
    if (sssIdx > 0u) {
      SssProfileGPU prof = SssProfiles[sssIdx];
      if (prof.p0.x > 1.5f && prof.p3.w > 0.001f) {
        float3 sunL = Globals.hasSun != 0u ? -SunLight.direction : normalize(float3(0.4f, 0.8f, 0.3f));
        float3 sunC = Globals.hasSun != 0u ? SunLight.color * SunLight.intensity : float3(1.0f, 1.0f, 1.0f);
        color = LpSspGrade(color, albedo, N, sunL, sunC, prof.p2.rgb, prof.p3.rgb, prof.p4.rgb, prof.p2.w, prof.p3.w, metal);
      } else if (prof.p0.x > 0.5f) {
        float3 scatterCol = max(prof.p1.rgb, 0.0f);
        float trans = max(prof.p0.z, 0.0f);
        float thick = max(prof.p0.w, 0.01f);
        float dist = saturate(prof.p1.w);
        float power = max(prof.p2.w, 0.5f);
        float wrap = saturate(prof.p0.y * 10.0f) * 0.35f;
        float dielec = 1.0f - saturate(metal);
        if (dielec > 0.001f) {
          float3 sssAccum = 0.0f;
          if (Globals.hasSun != 0u) {
            float sunVis = (receive > 0.5f) ? SunShadowVisibility(i.worldPos, N, i.viewDepth, i.clip.xy, i.sunFromRt) : 1.0f;
            sssAccum += EvalPhysicalSssLight(N, -SunLight.direction, s.V, SunLight.color * SunLight.intensity * sunVis,
                                             albedo, scatterCol, thick, dist, power, trans, wrap);
          }
          ClusterCell cell = LightGrid[ClusterIndexForPixel(ClusterGridData, i.clip.xy, i.viewDepth)];
          uint np = ClusterGridData.numPointLights;
          for (uint liIdx = 0u; liIdx < cell.count; ++liIdx) {
            uint li = LightIndexList[cell.offset + liIdx];
            if (li < np) {
              PointLight pl = PointLightsBuffer[li];
              float3 toL = pl.position - i.worldPos;
              float d = length(toL);
              float3 L = toL / max(d, 1e-4f);
              float att = DistanceAttenuation(d, pl.radius);
              if (att > 0.0f) {
                float vis = (trans > 0.001f && receive > 0.5f) ? LightShadowVisibility(pl.flags, pl.shadowIndex, i.worldPos, N, receive) : 1.0f;
                sssAccum += EvalPhysicalSssLight(N, L, s.V, pl.color * pl.intensity * att * vis,
                                                 albedo, scatterCol, thick, dist, power, trans, wrap);
              }
            } else {
              SpotLight sl = SpotLightsBuffer[li - np];
              float3 toL = sl.position - i.worldPos;
              float d = length(toL);
              float3 L = toL / max(d, 1e-4f);
              float cosAngle = dot(-L, sl.direction);
              float att = DistanceAttenuation(d, sl.radius) * SpotAttenuation(cosAngle, sl.spotScale, sl.spotOffset);
              if (att > 0.0f) {
                float vis = (trans > 0.001f && receive > 0.5f) ? LightShadowVisibility(sl.flags, sl.shadowIndex, i.worldPos, N, receive) : 1.0f;
                sssAccum += EvalPhysicalSssLight(N, L, s.V, sl.color * sl.intensity * att * vis,
                                                 albedo, scatterCol, thick, dist, power, trans, wrap);
              }
            }
          }
          color += sssAccum * dielec;
        }
      }
    } else if ((i.sssH.w > 0.5f || objSsp) && i.sssN.w > 0.001f) {
      float3 sunL = Globals.hasSun != 0u ? -SunLight.direction : normalize(float3(0.4f, 0.8f, 0.3f));
      float3 sunC = Globals.hasSun != 0u ? SunLight.color * SunLight.intensity : float3(1.0f, 1.0f, 1.0f);
      color = LpSspGrade(color, albedo, N, sunL, sunC, i.sssS.rgb, i.sssN.rgb, i.sssH.rgb, i.sssS.w, i.sssN.w, metal);
    }
  }
  color += i.emissive;   // emissao do proprio objeto: nao recebe AO nem sombra; o bloom usa o brilho depois do tone mapping
  // Biblioteca de shaders basicos (surface_common.hlsl): 0=pbr, 1=unlit, 2=glossy, 3=reflective, 4=hologram, 5=toon, 6=emissive
  if (shaderMode == 1) {
    color = albedo + i.emissive;
  } else if (shaderMode == 2) {
    float3 sunL = Globals.hasSun != 0u ? -SunLight.direction : normalize(float3(0.4, 0.8, 0.3));
    float3 sunC = Globals.hasSun != 0u ? SunLight.color * SunLight.intensity : float3(1.0, 1.0, 1.0);
    color += ToolEvalGlossyClearcoat(N, s.V, sunL, sunC);
  } else if (shaderMode == 3) {
    color = color * 0.35 + ToolEvalReflectiveEnv(N, s.V, albedo, s.roughness);
  } else if (shaderMode == 4) {
    color = ToolEvalHologram(N, s.V, i.worldPos, albedo);
  } else if (shaderMode == 5) {
    float3 sunL = Globals.hasSun != 0u ? -SunLight.direction : normalize(float3(0.4, 0.8, 0.3));
    float3 sunC = Globals.hasSun != 0u ? SunLight.color * SunLight.intensity : float3(1.0, 1.0, 1.0);
    color = ToolEvalToonCel(N, s.V, sunL, sunC, albedo) * ao + i.emissive;
  } else if (shaderMode == 6) {
    color = ToolEvalEmissiveGlow(albedo, i.emissive);
  }
  // Camadas misturaveis estilo Blender Principled BSDF: Clearcoat (verniz) + Transmission (vidro/refracao) combinaveis com qualquer shaderMode.
  float outAlpha = i.baseColor.a;
  if (texAlphaBlend) outAlpha *= texA;   // texel transparente some (so o passe transparente liga este bit)
  if (clearcoat > 0.004f) {
    float3 sunL = Globals.hasSun != 0u ? -SunLight.direction : normalize(float3(0.4, 0.8, 0.3));
    float3 sunC = Globals.hasSun != 0u ? SunLight.color * SunLight.intensity : float3(1.0, 1.0, 1.0);
    float3 coatSpec = ToolEvalGlossyClearcoat(N, s.V, sunL, sunC);
    float fresnelCoat = 0.04 + 0.96 * pow(saturate(1.0 - NoV), 5.0);
    float3 coatEnv = ToolEvalReflectiveEnv(N, s.V, float3(1.0, 1.0, 1.0), 0.06) * fresnelCoat * 0.55;
    color += (coatSpec + coatEnv) * clearcoat;
  }
  if (transmission > 0.004f) {
    float fresnelGlass = 0.04 + 0.96 * pow(saturate(1.0 - NoV), 5.0);
    float3 glassEnv = ToolEvalReflectiveEnv(N, s.V, lerp(albedo, float3(1.0, 1.0, 1.0), fresnelGlass), max(s.roughness * 0.5, 0.04));
    color = lerp(color, glassEnv * 0.85 + color * 0.35, transmission);
    outAlpha = lerp(outAlpha, clamp(fresnelGlass * 0.85 + 0.14, 0.14, 0.96), transmission);
  }
  if (i.fogParams.z > 0.0) { // neblina por distancia: mistura com a cor da neblina, linear, antes do tone mapping
    float d = length(i.toCam);
    float f = saturate((d - i.fogParams.x) / max(i.fogParams.y - i.fogParams.x, 0.001)) * i.fogParams.z;
    color = lerp(color, i.fogColor.rgb, f);
  }
  if (i.aerialColor.a > 0.0 && i.aerialParams.w > 0.0) { // Height Fog + Aerial Perspective global (estilo Decima/UE5)
    float dist = length(i.toCam);
    float dEff = max(dist - i.aerialParams.x, 0.0);
    float hRel = max(i.worldPos.y - i.aerialParams.y, 0.0);
    float hFactor = exp(-hRel * i.aerialParams.z);
    float fogAmt = (1.0 - exp(-dEff * i.aerialColor.a * hFactor)) * i.aerialParams.w;
    float3 fogCol = i.aerialColor.rgb;
    if (Globals.hasSun != 0u) {
      float sunAmt = pow(saturate(dot(-s.V, -SunLight.direction)), 8.0);
      fogCol = lerp(fogCol, SunLight.color * 1.15, sunAmt * 0.35);
    }
    color = lerp(color, fogCol, saturate(fogAmt));
  }
  if (shaderMode == 1) {
    return float4(SrgbToLinearExact(color), outAlpha);   // Unlit: alvo sRGB recodifica e entrega cor exata sem tonemap
  }
  const uint tonemapMode = (Globals.qualityFlags >> 8u) & 0xFFu;
  return float4(EvaluateTonemap(color, tonemapMode), outAlpha);   // alfa do material / transmissao (a mascara do ceu depende disso)
}

// Passe de emissao (bloom): so a radiancia emissiva do objeto, sem luz nem tone mapping. Usa o mesmo VS do PBR, para a
// profundidade ser identica a do desenho principal (o brilho so aparece onde o objeto e visivel). Alvo: brilho linear.
float4 EmissionPS(VSOut i) : SV_Target { return float4(i.emissive, 1.0); }
