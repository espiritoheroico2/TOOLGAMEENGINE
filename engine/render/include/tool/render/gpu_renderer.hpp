// ToolEngine - GpuRenderer: desenha a cena 3D iluminada (PBR) sobre o RHI (Diligent: Vulkan / D3D12).
#pragma once
#include "tool/core/parallel.hpp"
#include "tool/render/pass_cpu_log.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/gi_probes.hpp"
#include "tool/render/instance_batch.hpp"
#include "tool/render/indirect_plan.hpp"
#include "tool/render/render_queue.hpp"
#include "tool/render/entity_manager.hpp"
#include "tool/render/gpu_scene.hpp"
#include "tool/render/frustum_cull.hpp"
#include "tool/render/fsr1.hpp"
#include "tool/render/motion_vectors.hpp"
#include "tool/render/rt_accum.hpp"
#include "tool/render/render_stats.hpp"
#include "tool/render/occlusion.hpp"   // define kOccluderMaxTris (limite unico de triangulos do oclusor)
#include "tool/render/postfx.hpp"
#include "tool/render/mipmap.hpp"
#include "tool/render/soft_renderer.hpp"
#include "tool/render/probe_atlas.hpp"
#include "tool/render/planar_mirror.hpp"
#include "tool/render/size_lru.hpp"
#include "tool/particles_ecs/world.hpp"
#include "tool/rhi/rhi.hpp"

#include "LightPrism/Backends/DiligentDevice.hpp"
#include "LightPrism/Cluster/ClusterSystem.hpp"
#include "LightPrism/Rt/Bvh.hpp"
#include "LightPrism/Rt/DdgiVolume.hpp"
#include "LightPrism/Rt/TwoLevel.hpp"
#include "LightPrism/Shadow/CascadeCache.hpp"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <set>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <future>
#include <iterator>
#include <sstream>
#include <unordered_map>

namespace tool {

using render::BatchItem;
using render::BatchPlan;
using render::InstanceBatch;
using render::InstanceGPU;
using render::planInstanceBatches;
using render::kOccluderMaxTris;   // traz o limite unico de oclusor para o namespace tool (antes havia copias locais)

inline bool loadHlslRec(const std::string& dir, const std::string& file, std::string& out, std::set<std::string>& seen, int depth) {
  if (depth > 12) return false;
  std::error_code ec;
  const std::filesystem::path full = std::filesystem::path(dir) / file;
  const std::string key = std::filesystem::weakly_canonical(full, ec).string();
  if (!ec && !seen.insert(key).second) return true;
  std::ifstream f(full, std::ios::binary);
  if (!f) return false;
  const size_t slash = file.find_last_of('/');
  const std::string sub = slash == std::string::npos ? std::string() : file.substr(0, slash + 1);
  std::string line;
  while (std::getline(f, line)) {
    const size_t p = line.find("#include");
    if (p != std::string::npos && line.find('"', p) != std::string::npos) {
      const size_t a = line.find('"', p) + 1, b = line.find('"', a);
      if (b == std::string::npos) return false;
      if (!loadHlslRec(dir, sub + line.substr(a, b - a), out, seen, depth + 1)) return false;
    } else out += line + "\n";
  }
  return true;
}

inline bool loadHlsl(const std::string& dir, const std::string& file, std::string& out) {
  std::set<std::string> seen;
  return loadHlslRec(dir, file, out, seen, 0);
}

struct FrameCB {
  Mat4 viewProj;
  Mat4 view;
  f32 camera[3]; f32 sunRt = 0;   // 1 = a sombra do sol vem do mapa por raio (SunVisMap) neste quadro (pbr.hlsl: sunRt)
  f32 aerialColor[4] = {0.f, 0.f, 0.f, 0.f};   // rgb = cor linear, w = density (0 = desligado)
  f32 aerialParams[4] = {0.f, 0.f, 0.f, 0.f};  // x = startDist, y = heightBase, z = heightFalloff, w = maxOpacity
  f32 probeCenter[4] = {0.f, 0.f, 0.f, 0.f};   // reservado (antes: volume da sonda de reflexo, removido com o reflexo)
  f32 probeHalf[4] = {0.f, 0.f, 0.f, 0.f};     // sonda ativa: xyz = meia-medida da sala (mundo), w = filtro global de textura (0..6)
  f32 sssShadow[4] = {0.25f, 0.18f, 0.35f, 0.3f};    // SSS Prismatic: rgb = sombra, w = wrap (0..1)
  f32 sssNeutral[4] = {0.7f, 0.6f, 0.55f, 1.f};      // SSS Prismatic: rgb = neutro, w = strength (0..1)
  f32 sssHighlight[4] = {1.f, 0.95f, 0.8f, 0.f};     // SSS Prismatic: rgb = highlight, w = enabled (0/1)
};
struct DeferredFrameCB {
  Mat4 invViewProj;
  Mat4 view;
  f32 camera[3]; f32 sunRt = 0.f;
  f32 aerialColor[4] = {0.f, 0.f, 0.f, 0.f};
  f32 aerialParams[4] = {0.f, 0.f, 0.f, 0.f};
  f32 screenSize[2] = {0.f, 0.f}; f32 isReversedZ = 0.f; f32 pad0 = 0.f;
};
static_assert(sizeof(DeferredFrameCB) == 192, "layout do DeferredFrameCB na GPU");

inline Mat4 invertMat4(const Mat4& a) {
  double m[16], inv[16];
  for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) m[c * 4 + r] = static_cast<double>(a.m[c][r]);
  inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
  inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
  inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
  inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
  inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
  inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
  inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
  inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
  inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
  inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
  inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
  inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
  inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
  inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
  inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
  inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];
  const double det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
  Mat4 r;
  if (std::abs(det) < 1e-18) return r;
  const double id = 1.0 / det;
  for (int c = 0; c < 4; ++c) for (int row = 0; row < 4; ++row) r.m[c][row] = static_cast<f32>(inv[c * 4 + row] * id);
  return r;
}

struct ObjectCB { Mat4 world; f32 color[4]; f32 metallic, roughness, receiveShadow, pad; f32 texInfo[4]; f32 emissive[4]; f32 fogColor[4]; f32 fogParams[4]; };
struct ShadowCB { Mat4 lightViewProj; };
struct ShadowInstanceGPU { Mat4 world; };
// Instancia do prepasso (80 B): matriz de mundo + (metalico, rugosidade, -, -), lido por prepass.hlsl para gravar o material no GBuf.
struct PrepassInstanceGPU { Mat4 world; f32 mat[4]; };
struct BloomCB { f32 srcSize[2]; f32 haloSize[2]; f32 dir[2]; f32 threshold, strength; };
struct SssSeparableCB { Mat4 viewProj; f32 screenInfo[4]; f32 blurDir[4]; };
struct SssMaskInstGPU { Mat4 world; f32 scatterRadius[4]; };
static_assert(sizeof(SssSeparableCB) == 96 && sizeof(SssMaskInstGPU) == 80, "layout do SSS separavel");
// Culling GPU (frustum_cull.hlsl): planos do frustum e descritor de lote (32 B, igual a CullBatch do HLSL).
struct CullCB { f32 planes[6][4]; };
struct CullBatchGPU { u32 first, count, indexCount, argsIndex; f32 sphere[4]; };
static_assert(sizeof(CullCB) == 96 && sizeof(CullBatchGPU) == 32 && sizeof(rhi::DrawIndexedIndirectArgs) == 20, "layout do culling GPU");
// Movimento + culling da cena persistente (motion_cull.hlsl): planos do frustum e o tempo uniforme (time[0]).
struct MotionCullCB { f32 planes[6][4]; f32 time[4]; };
static_assert(sizeof(MotionCullCB) == 112, "layout do cbuffer de movimento GPU");
// Oclusao por GPU (docs/planos/34): lote do passe de oclusores (occluder.hlsl), cbuffer do teste (occlusion_cull.hlsl) e da reducao HiZ.
// Piramide: no maximo kHizMaxLevels niveis (4096 px -> 13 niveis, o ultimo e cortado; o teste trata o nivel mais alto como conservador).
struct OccBatchCB { u32 first, pad[3]; f32 sphere[4]; f32 params[4]; };
struct OccCB { Mat4 view; f32 proj[4]; f32 screen[4]; };
struct HizCB { u32 dims[4]; };
inline constexpr u32 kHizMaxLevels = 12;
// Piramide HiZ de um tamanho de vista: niveis R32F (0 = profundidade linear dos oclusores) e o depth buffer do passe de oclusores.
// O RHI nao expoe vista de mip nem UAV de textura no compute: cada nivel e uma textura propria, reduzida por pixel shader e lida
// no compute com Texture2D.Load (setTexture em pipeline de compute). Ver docs/planos/34_OCLUSAO_GPU.md.
struct HizSet { rhi::TextureId lvl[kHizMaxLevels], depth; u32 n = 0; u64 lastUse = 0; };
static_assert(sizeof(OccBatchCB) == 48 && sizeof(OccCB) == 96 && sizeof(HizCB) == 16, "layout dos cbuffers da oclusao GPU");
static_assert(sizeof(FrameCB) == 256 && sizeof(ObjectCB) == 160 && sizeof(ShadowCB) == 64 && sizeof(ShadowInstanceGPU) == 64 && sizeof(BloomCB) == 32, "layout de cbuffer");
static_assert(sizeof(InstanceGPU) == sizeof(ObjectCB), "layout de instancia deve bater com ObjectCB");

// Particulas (particles.hlsl): um quad por particula (igual a tool::particles::QuadInstance, 32 B) e o pedido de desenho.
struct ParticleQuadGPU { f32 c[3]; f32 size; f32 rot; u32 color; u32 material; f32 temp; };
// Um lote de particulas de um efeito. `quads` fica valido ate o fim de GpuRenderer::end() (o renderer nao copia na chamada).
// shader: 0 = alfa (quads ja ordenados de tras para frente), 1 = aditivo, 2 = bloom (aditivo + brilho para o bloom).
struct ParticleDraw { const ParticleQuadGPU* quads = nullptr; u32 count = 0; u32 shader = 0; f32 emissive = 0; f32 soft = 0; bool is2D = false; };
struct PartCB {
  u32 first, is2D, hasSunExt, pad;
  f32 soft[4];
  f32 sunDirIntensity[4];
  f32 sunColor[4];
  f32 ambientColor[4];
};
// Visibilidade do sol por raio (sunvis.hlsl, SunCB): eixos da camera, direcao do sol, tamanho/projecao, parametros do raio e resolucao cheia.
struct SunVisCB { f32 eye[4], right[4], up[4], fwd[4], sunTo[4], size[4], params[4], fullSize[4]; };
static_assert(sizeof(SunVisCB) == 128, "layout do SunCB na GPU");
// Passe unificado de RT na GPU (rt_refl.hlsl): Reflexos + GI + AO + Sombras Locais (D3D12 DXR 1.1 e Vulkan RayQuery).
// budgetParams: orcamento de raios por distancia (GI e AO caem de cheio para um quarto entre x e y metros da camera).
struct RtReflCB { f32 eye[4], right[4], up[4], fwd[4], sunDir[4], sunColor[4], skyColor[4], sizeParams[4], aoGiParams[4], lightParams[4], budgetParams[4], emParams[4]; };
// Material por instancia do RT (DXR e Light Prism GPU usam o mesmo layout). layer = reservado (mantem 48 bytes).
struct RtInstInfo { f32 albedoRough[4], emissiveMetal[4], layer[4]; };
struct RtLocalLight { f32 posRadius[4], colorIntensity[4], dirScale[4], spotOffsetPad[4]; };
struct RtPixelOut { f32 refl[4], giAo[4]; };
// Triangulo emissor (amostragem direta de luz, MIS): v0 + arestas e1, e2 em espaco de mundo; emis = emissao linear.
// v0[3] = limite superior da CDF de escolha (busca binaria no shader) e e1[3] = probabilidade p do emissor (ver weightEmitters).
struct RtEmTri { f32 v0[4], e1[4], e2[4], emis[4]; };
static_assert(sizeof(RtEmTri) == 64, "layout do emissor RT (rt_lightprism.hlsl)");

// Escolha de emissor por potencia (MIS passo 3): p_k = (lum(emissao) * area) / soma. Triangulos mais brilhantes e maiores
// sao sorteados com mais frequencia; o estimador do shader divide pela p_k, entao continua sem vies.
inline f32 weightEmitters(std::vector<RtEmTri>& em) {
  if (em.empty()) return 0.f;
  std::vector<f32> w(em.size());
  f32 total = 0.f;
  for (std::size_t k = 0; k < em.size(); ++k) {
    const RtEmTri& t = em[k];
    const f32 cx = t.e1[1] * t.e2[2] - t.e1[2] * t.e2[1], cy = t.e1[2] * t.e2[0] - t.e1[0] * t.e2[2], cz = t.e1[0] * t.e2[1] - t.e1[1] * t.e2[0];
    const f32 area = 0.5f * std::sqrt(cx * cx + cy * cy + cz * cz);
    const f32 lum = 0.2126f * t.emis[0] + 0.7152f * t.emis[1] + 0.0722f * t.emis[2];
    w[k] = std::max(lum, 1e-6f) * area;
    total += w[k];
  }
  // Triangulos de area zero ficam com p = 0 e nunca sao sorteados (a CDF nao cresce neles).
  std::size_t lastPos = em.size();
  f32 cum = 0.f;
  for (std::size_t k = 0; k < em.size(); ++k) {
    const f32 p = total > 0.f ? w[k] / total : 1.f / static_cast<f32>(em.size());
    cum += p;
    em[k].e1[3] = p;
    em[k].v0[3] = cum;
    if (p > 0.f) lastPos = k;
  }
  // Erro de arredondamento nao pode deixar r1 perto de 1 cair depois do ultimo emissor com probabilidade.
  if (lastPos < em.size()) for (std::size_t k = lastPos; k < em.size(); ++k) em[k].v0[3] = 1.f;
  return total;
}
static_assert(sizeof(RtReflCB) == 192 && sizeof(RtInstInfo) == 48 && sizeof(RtLocalLight) == 64 && sizeof(RtPixelOut) == 32, "layout do RtRefl na GPU");
static_assert(sizeof(ParticleQuadGPU) == 32 && sizeof(PartCB) == 80, "layout das particulas na GPU");

// Constantes do skybox (skybox.hlsl, cbuffer SkyCB). Base da camera igual a do applySkybox da CPU.
struct SkyCB {
  f32 fwd[4];     // frente (unitario); w = tan(fovY / 2)
  f32 right[4];   // direita (unitario); w = aspecto do alvo
  f32 up[4];      // cima (unitario)
  f32 solid[4];   // cor dos lados sem imagem (0..1, bytes sRGB / 255)
  f32 size[4];    // xy = tamanho do alvo em pixels
  u32 hasA[4];    // lados 0..3 com imagem
  u32 hasB[4];    // lados 4..5 com imagem (x, y)
};
static_assert(sizeof(SkyCB) == 112, "layout do SkyCB na GPU");

// Pedido de skybox para o proximo end(): imagens dos 6 lados (+X, -X, +Y, -Y, +Z, -Z; nullptr = cor solida) e a cor solida.
struct SkyboxDraw { const Texture* faces[6] = {}; f32 solid[4] = {0.25f, 0.40f, 0.60f, 1.f}; };

struct PointShadowLightGPU { f32 posType[4]; f32 params[4]; Mat4 vp[6]; };
struct PointShadowGPU { u32 count; u32 pad[3]; PointShadowLightGPU lights[kMaxPointShadowLights]; };
static_assert(sizeof(PointShadowLightGPU) == 416 && sizeof(PointShadowGPU) == 16 + 4 * 416, "layout de PointShadowCB");
static_assert(sizeof(LightPrism::CsmGPU) == 352 && sizeof(LightPrism::Ibl::IblGPU) == 160, "layout dos cbuffers da Light Prism");

struct ProbeGiQualityParams {
  f32 wallMaskStrict = 1.f;
  f32 visSharpness = 3.f;
  f32 normalBiasScale = 1.f;
  f32 viewBiasScale = 1.f;
};

// Zona de tempo de GPU em escopo (RAII): marca o inicio no construtor e o fim no destrutor (ou em stop()). So faz algo com
// IDevice::setGpuTimers(true) num backend com timestamps; desligado custa uma chamada virtual no construtor e nenhuma depois.
// A zona vive no dispositivo, entao cobre varias listas de comandos (um passe com varios submits).
class GpuZoneScope {
public:
  GpuZoneScope(rhi::IDevice* dev, const char* name) : dev_(dev && dev->gpuTimersEnabled() ? dev : nullptr), cpu_(dev, name) { if (dev_) dev_->gpuZoneBegin(name); }
  ~GpuZoneScope() { stop(); }
  // Fecha a zona antes do fim do escopo.
  void stop() { if (dev_) { dev_->gpuZoneEnd(); dev_ = nullptr; } cpu_.stop(); }
  GpuZoneScope(const GpuZoneScope&) = delete;
  GpuZoneScope& operator=(const GpuZoneScope&) = delete;
private:
  rhi::IDevice* dev_;
  CpuPassScope cpu_;
};

inline const std::vector<std::string>& pbrUniformNames() {
  static const std::vector<std::string> n = {"FrameBuffer", "GlobalLightCB", "SunLightCB", "CsmCB", "IblCB", "ClusterGridCB", "PointShadowCB"};
  return n;
}
// Slot 11 ("NormalMap", normal map do material) so existe nos backends que compilam o HLSL; o GLSL 430 pre-gerado (OpenGL)
// ainda nao tem esse mapa, entao la o nome fica de fora e o material ignora normal map/tiling/cutoff.
inline constexpr u32 kNormalMapSlot = 11;
// Slot 13 ("SunVisMap", visibilidade do sol por raio, R32F): so existe no caminho HLSL (mesmo caso do normal map). Sem o efeito
// ligado, o slot recebe uma textura branca e o pbr usa as cascatas.
inline constexpr u32 kSunVisMapSlot = 13;
// Slot 14 ("GiMap", gi_probes.hlsl): luz das sondas por pixel. Desligada, recebe uma textura zerada (alfa 0 = ambiente de sempre).
inline constexpr u32 kGiMapSlot = 14;
inline const std::vector<std::string>& pbrTextureNames(bool withNormalMap = false) {
  static const std::vector<std::string> n = {"AlbedoMap", "CsmMap0", "CsmMap1", "CsmMap2", "CsmMap3", "PointShadowMap0", "PointShadowMap1", "PointShadowMap2", "PointShadowMap3", "AoMap", "IblBrdfLut"};
  static const std::vector<std::string> nn = [] { auto v = n; v.push_back("NormalMap"); v.push_back("ProbeAtlas"); v.push_back("SunVisMap"); v.push_back("GiMap"); return v; }();
  return withNormalMap ? nn : n;
}
inline const std::vector<rhi::ImmutableSampler>& pbrImmutableSamplers() {
  using rhi::FilterMode;
  using rhi::AddressMode;
  static const std::vector<rhi::ImmutableSampler> s = {
    {"TexNearest",   {FilterMode::Nearest,     AddressMode::Wrap, AddressMode::Wrap, 1}},
    {"TexBilinear",  {FilterMode::Bilinear,    AddressMode::Wrap, AddressMode::Wrap, 1}},
    {"TexTrilinear", {FilterMode::Trilinear,   AddressMode::Wrap, AddressMode::Wrap, 1}},
    {"TexAniso2",    {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 2}},
    {"TexAniso4",    {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 4}},
    {"TexAniso8",    {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 8}},
    {"TexAniso16",   {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 16}},
  };
  return s;
}

// Empacota forca do normal map (0..2) e alpha cutoff (0..1) em UM float exato (24 bits): forcaQ*1024 + cutoffQ, cada metade
// 0..1023. Vai em InstanceGPU.fogParams[3] (sobra do layout de 160 B); o VS do pbr.hlsl desfaz (UnpackNormalCutoff).
inline f32 packMaterialExtra(f32 normalStrength, f32 alphaCutoff) { return render::packMaterialExtra(normalStrength, alphaCutoff); }   // fonte unica em entity_manager.hpp
inline f32 packShadowAndSss(bool receiveShadow, u8 sssProfileIdx = 0u) { return render::packShadowAndSss(receiveShadow, sssProfileIdx); }
inline const std::vector<std::string>& pbrStorageNames() {
  static const std::vector<std::string> n = {"PointLightsBuffer", "SpotLightsBuffer", "LightGrid", "LightIndexList", "Instances", "SssProfiles"};
  return n;
}

class GpuRenderer {
public:
  ~GpuRenderer() { release(); }
  GpuRenderer() = default;
  GpuRenderer(const GpuRenderer&) = delete;
  GpuRenderer& operator=(const GpuRenderer&) = delete;
  void shutdown() { release(); }

private:
  struct DdgiSampleGpuCB {
    f32 cam[4], camRight[4], camUp[4], camFwd[4], params[4];
    f32 nearOriginSpacing[4]; i32 nearScrollGamma[4]; u32 nearDimMaxDist[4]; f32 nearAtlasInv[4];
    f32 farOriginSpacing[4];  i32 farScrollGamma[4];  u32 farDimMaxDist[4];  f32 farAtlasInv[4];
  };
  static_assert(sizeof(DdgiSampleGpuCB) == 208, "DdgiSampleGpuCB deve bater com cbuffer DdgiSampleCB (208 B)");
  struct DdgiClearGpuCB { u32 dimCount[4]; u32 atlasDim[4]; };
  static_assert(sizeof(DdgiClearGpuCB) == 32, "DdgiClearGpuCB deve bater com cbuffer DdgiClearCB (32 B)");
  struct DdgiCascadeGpu {
    LightPrism::Rt::DdgiVolumeState state;
    rhi::TextureId irrAtlas, distAtlas;
    rhi::BufferId probeStateBuf, probeListBuf, probeListCb, rayOutBuf, cb, recycledBuf, clearCb;
    u32 stateCap = 0, listCap = 0, rayCap = 0, recycledCap = 0;
    u32 irrW = 0, irrH = 0, distW = 0, distH = 0;
    bool initialized = false;
  };

public:
  bool init(rhi::IDevice& dev, std::unique_ptr<LightPrism::IGraphicsDevice> lp, const std::string& shaderDir, u32 w, u32 h) {
    release();
    if (!lp) { debug().report("TOOL-E142", Severity::Error, "dispositivo Light Prism indisponivel (backend sem Diligent)"); return false; }
    dev_ = &dev; lp_ = std::move(lp);
    const std::string hlslDir = shaderDir + "/hlsl";
    hlslDir_ = hlslDir;
    LightPrism::ClusterSystemDesc cd;
    cd.shaderDirectory = shaderDir + "/lightprism";
    cd.adaptiveIndexBudget = false;
    clusters_ = std::make_unique<LightPrism::ClusterSystem>(cd);

    std::string src;
    if (!loadHlsl(hlslDir, "pbr.hlsl", src)) { debug().report("TOOL-E140", Severity::Error, "nao achei pbr.hlsl em " + hlslDir); release(); return false; }
    // pbr_object.hlsl (pipeline legado) nao e mais compilado na abertura: nenhum pipeline o usava (~365 ms de compilacao medidos).
    std::string sh;
    if (!loadHlsl(hlslDir, "shadow.hlsl", sh)) { debug().report("TOOL-E140", Severity::Error, "nao achei shadow.hlsl em " + hlslDir); release(); return false; }
    std::string ssaoSrc, prepassSrc;
    if (!loadHlsl(hlslDir, "ssao.hlsl", ssaoSrc)) { debug().report("TOOL-E140", Severity::Error, "nao achei ssao.hlsl em " + hlslDir); release(); return false; }
    if (!loadHlsl(hlslDir, "prepass.hlsl", prepassSrc)) { debug().report("TOOL-E140", Severity::Error, "nao achei prepass.hlsl em " + hlslDir); release(); return false; }
    std::string shp, shClear;
    if (!loadHlsl(hlslDir, "shadow_point.hlsl", shp)) { debug().report("TOOL-E140", Severity::Error, "nao achei shadow_point.hlsl em " + hlslDir); release(); return false; }
    if (!loadHlsl(hlslDir, "shadow_clear.hlsl", shClear)) { debug().report("TOOL-E140", Severity::Error, "nao achei shadow_clear.hlsl em " + hlslDir); release(); return false; }

    const rhi::RenderCapabilities caps = dev.capabilities();
    const bool gl = dev.backend() == rhi::Backend::GLES;
    if (gl) {
      debug().report("TOOL-W142", Severity::Warning, "OpenGL: pipeline em GLSL 430 (gerado de HLSL). Pendente: bloom e sombra pontual ainda diferem do Vulkan; use Vulkan ou D3D12 para a versao final.");
      using rhi::FilterMode;
      using rhi::AddressMode;
      const rhi::SamplerDesc descs[7] = {
        {FilterMode::Nearest, AddressMode::Wrap, AddressMode::Wrap, 1},
        {FilterMode::Bilinear, AddressMode::Wrap, AddressMode::Wrap, 1},
        {FilterMode::Trilinear, AddressMode::Wrap, AddressMode::Wrap, 1},
        {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 2},
        {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 4},
        {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 8},
        {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 16},
      };
      for (size_t i = 0; i < 7; ++i) filterSamplers_[i] = dev.createSampler(descs[i]);
    }
    auto mk = [&](rhi::ShaderDesc d) -> rhi::ShaderId {
      if (!gl) return dev.createShader(d);
      std::ifstream in(shaderDir + "/glsl/" + d.name + ".430.glsl", std::ios::binary);
      if (!in) { debug().report("TOOL-E140", Severity::Error, "nao achei o GLSL '" + d.name + ".430.glsl' em " + shaderDir + "/glsl"); }
      d.source.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
      d.lang = rhi::ShaderLang::GLSL; d.entry = "main";
      return dev.createShader(d);
    };

    rhi::ShaderDesc vs; vs.stage = rhi::ShaderStage::Vertex; vs.entry = "VSMain"; vs.name = "pbr.vs"; vs.source = src; vs.separateSamplers = !gl;
    rhi::ShaderDesc ps; ps.stage = rhi::ShaderStage::Pixel; ps.entry = "PSMain"; ps.name = "pbr.ps"; ps.source = src; ps.separateSamplers = !gl;
    vs_ = mk(vs); ps_ = mk(ps);
    reversedZ_ = caps.supportsReversedZ;   // Reversed-Z (near 1.0 -> far 0.0, GREATER_EQUAL) em Vulkan/D3D12/D3D11 para 10-20 km sem z-fighting
    rhi::PipelineDesc pd; pd.vs = vs_; pd.ps = ps_; pd.name = "pbr";
    pd.depthReverse = reversedZ_;
    pd.layout = {{3, 0}, {3, 12}, {2, 24}}; pd.vertexStride = 32;
    pd.instanceIndexSlot = true;
    normalSlot_ = true;   // NormalMap ja declarado e amostrado em HLSL e pbr.ps.430.glsl (paridade OpenGL/Vulkan/D3D12)   // normal map do material so no HLSL (ver pbrTextureNames)
    pd.uniformNames = pbrUniformNames(); pd.textureNames = pbrTextureNames(normalSlot_); pd.storageNames = pbrStorageNames();
    if (!gl) pd.immutableSamplers = pbrImmutableSamplers();
    colorFmt_ = rhi::Format::RGBA8_SRGB;
    pd.color = colorFmt_;
    pipe_ = dev.createPipeline(pd);
    {   // variante dupla face (material.doubleSided): mesmo pipeline sem cull de faces
      rhi::PipelineDesc dd = pd; dd.name = "pbr_ds"; dd.cull = rhi::CullMode::None;
      pipeDs_ = dev.createPipeline(dd);
    }

    rhi::ShaderDesc emi = ps; emi.entry = "EmissionPS"; emi.name = "pbr.emi";
    emiPs_ = mk(emi);
    rhi::PipelineDesc ed; ed.vs = vs_; ed.ps = emiPs_; ed.name = "emission"; ed.depthWrite = false; ed.depthTest = true; ed.depthReverse = reversedZ_;
    ed.layout = pd.layout; ed.vertexStride = pd.vertexStride; ed.instanceIndexSlot = true; ed.color = rhi::Format::RGBA16F;
    ed.uniformNames = {"FrameBuffer"}; ed.textureNames.clear(); ed.storageNames = {"Instances"};
    emiPipe_ = dev.createPipeline(ed);

    rhi::PipelineDesc td = pd; td.name = "transparent"; td.blend = true; td.depthWrite = false;
    transPipe_ = dev.createPipeline(td);
    { rhi::PipelineDesc dd = td; dd.name = "transparent_ds"; dd.cull = rhi::CullMode::None; transPipeDs_ = dev.createPipeline(dd); }

    rhi::ShaderDesc svs = vs, sps = ps;
    svs.name = "shadow.vs"; sps.name = "shadow.ps"; svs.source = sh; sps.source = sh;
    svs.entry = "VSMain"; sps.entry = "PSMain";
    shVs_ = mk(svs); shPs_ = mk(sps);
    rhi::PipelineDesc sd; sd.vs = shVs_; sd.ps = shPs_; sd.name = "shadow"; sd.color = rhi::Format::R32F; sd.cull = rhi::CullMode::None;
    sd.layout = {{3, 0}}; sd.vertexStride = 32; sd.instanceIndexSlot = true; sd.uniformNames = {"ShadowBuffer"}; sd.storageNames = {"Instances"};
    shPipe_ = dev.createPipeline(sd);
    { rhi::PipelineDesc sds = sd; sds.name = "shadow_ds"; sds.cull = rhi::CullMode::None; shDsPipe_ = dev.createPipeline(sds); }

    rhi::ShaderDesc pvs = svs, pps = sps;
    pvs.name = "shadowpoint.vs"; pps.name = "shadowpoint.ps"; pvs.source = shp; pps.source = shp;
    ptVs_ = mk(pvs); ptPs_ = mk(pps);
    rhi::PipelineDesc pd2 = sd; pd2.vs = ptVs_; pd2.ps = ptPs_; pd2.name = "shadowpoint"; pd2.cull = rhi::CullMode::None;
    ptPipe_ = dev.createPipeline(pd2);
    rhi::ShaderDesc clearPs; clearPs.stage = rhi::ShaderStage::Pixel; clearPs.entry = "PSMain";
    clearPs.name = "shadowclear.ps"; clearPs.source = shClear; pointClearPs_ = mk(clearPs);

    rhi::ShaderDesc pre; pre.stage = rhi::ShaderStage::Vertex; pre.entry = "VSMain"; pre.name = "prepass.vs"; pre.source = prepassSrc;
    rhi::ShaderDesc prePs = pre; prePs.stage = rhi::ShaderStage::Pixel; prePs.entry = "PSMain"; prePs.name = "prepass.ps";
    preVs_ = mk(pre); prePs_ = mk(prePs);
    rhi::PipelineDesc pp; pp.vs = preVs_; pp.ps = prePs_; pp.name = "prepass"; pp.depthReverse = reversedZ_;
    pp.layout = {{3, 0}, {3, 12}, {2, 24}}; pp.vertexStride = 32; pp.instanceIndexSlot = true; pp.uniformNames = {"FrameBuffer"}; pp.storageNames = {"Instances"};
    pp.color = rhi::Format::RGBA16F; pp.cull = rhi::CullMode::Back;
    prePipe_ = dev.createPipeline(pp);

    // Entity Manager (EM2/EM3): VS com instancia por indirecao (VisIdx) e o MESMO pixel shader; so Vulkan/D3D12 (precisa de compute + indirect).
    emReady_ = false; emShadowReady_ = false;
    if (!gl && dev.supportsCompute() && dev.supportsIndirect()) {
      std::string emSrc;
      if (!loadHlsl(hlslDir, "entity_cull.hlsl", emSrc)) {
        debug().report("TOOL-W148", Severity::Warning, "nao achei entity_cull.hlsl em " + hlslDir + ": Entity Manager na GPU desligado");
      } else if (scene_.init(dev, emSrc)) {
        rhi::ShaderDesc evs = vs; evs.entry = "VSMainEm"; evs.name = "pbr.vsem";
        vsEm_ = dev.createShader(evs);
        rhi::ShaderDesc pvs2; pvs2.stage = rhi::ShaderStage::Vertex; pvs2.entry = "VSMainEm"; pvs2.name = "prepass.vsem"; pvs2.source = prepassSrc;
        preVsEm_ = dev.createShader(pvs2);
        if (!vsEm_.isNull() && !preVsEm_.isNull()) {
          rhi::PipelineDesc ep = pd; ep.vs = vsEm_; ep.name = "pbr_em"; ep.storageNames = pbrStorageNames(); ep.storageNames.push_back("VisIdx");
          pipeEm_ = dev.createPipeline(ep);
          rhi::PipelineDesc eds = ep; eds.name = "pbr_em_ds"; eds.cull = rhi::CullMode::None;
          pipeEmDs_ = dev.createPipeline(eds);
          rhi::PipelineDesc epp; epp.vs = preVsEm_; epp.ps = prePs_; epp.name = "prepass_em"; epp.depthReverse = reversedZ_;
          epp.layout = {{3, 0}, {3, 12}, {2, 24}}; epp.vertexStride = 32; epp.instanceIndexSlot = true;
          epp.uniformNames = {"FrameBuffer"}; epp.storageNames = {"EmInstances", "VisIdx"};
          epp.color = rhi::Format::RGBA16F; epp.cull = rhi::CullMode::Back;
          preEmPipe_ = dev.createPipeline(epp);
        }
        emReady_ = !pipeEm_.isNull() && !pipeEmDs_.isNull() && !preEmPipe_.isNull();
        if (emReady_) {
          rhi::ShaderDesc svem = svs; svem.entry = "VSMainEm"; svem.name = "shadow.vsem";
          rhi::ShaderDesc pvem = pvs; pvem.entry = "VSMainEm"; pvem.name = "shadowpoint.vsem";
          shVsEm_ = dev.createShader(svem); ptVsEm_ = dev.createShader(pvem);
          if (!shVsEm_.isNull() && !ptVsEm_.isNull()) {
            rhi::PipelineDesc esd = sd; esd.vs = shVsEm_; esd.name = "shadow_em";
            esd.storageNames = {"EmInstances", "VisIdx"};
            shEmPipe_ = dev.createPipeline(esd);
            rhi::PipelineDesc esds = esd; esds.name = "shadow_em_ds"; esds.cull = rhi::CullMode::None;
            shEmDsPipe_ = dev.createPipeline(esds);
            rhi::PipelineDesc epd = pd2; epd.vs = ptVsEm_; epd.name = "shadowpoint_em";
            epd.storageNames = {"EmInstances", "VisIdx"};
            ptEmPipe_ = dev.createPipeline(epd);
          }
          emShadowReady_ = !shEmPipe_.isNull() && !shEmDsPipe_.isNull() && !ptEmPipe_.isNull();
        }
      }
      if (!emReady_) debug().report("TOOL-W148", Severity::Warning, "Entity Manager na GPU indisponivel; usando o caminho CPU");
    }

    rhi::ShaderDesc fsv; fsv.stage = rhi::ShaderStage::Vertex; fsv.entry = "VSMain"; fsv.name = "ssao.vs"; fsv.source = ssaoSrc;
    rhi::ShaderDesc ssP = fsv; ssP.stage = rhi::ShaderStage::Pixel; ssP.entry = "SsaoMain"; ssP.name = "ssao.ps";
    rhi::ShaderDesc blP = fsv; blP.stage = rhi::ShaderStage::Pixel; blP.entry = "SsaoBlur"; blP.name = "ssaoblur.ps";
    fsVs_ = mk(fsv); ssaoPs_ = mk(ssP); blurPs_ = mk(blP);
    rhi::PipelineDesc clearDesc; clearDesc.vs = fsVs_; clearDesc.ps = pointClearPs_;
    clearDesc.name = "shadowclear"; clearDesc.layout = {{3, 0}}; clearDesc.vertexStride = 12;
    clearDesc.color = rhi::Format::R32F; clearDesc.depthTest = false; clearDesc.depthWrite = false; clearDesc.cull = rhi::CullMode::None;
    pointClearPipe_ = dev.createPipeline(clearDesc);

    rhi::PipelineDesc sp; sp.vs = fsVs_; sp.ps = ssaoPs_; sp.name = "ssao"; sp.layout = {{3, 0}}; sp.vertexStride = 12;
    sp.depth = rhi::Format::None;   // passe de tela cheia sem profundidade (o blur herda)
    sp.uniformNames = {"SsaoCB"}; sp.textureNames = {"GBuf"}; sp.color = rhi::Format::R8; sp.cull = rhi::CullMode::None;   // AO em 1 canal (0..1)
    ssaoPipe_ = dev.createPipeline(sp);
    rhi::PipelineDesc bp = sp; bp.ps = blurPs_; bp.name = "ssaoblur"; bp.textureNames = {"GBuf", "RawAo"};
    blurPipe_ = dev.createPipeline(bp);

    // GTAO em meia resolucao (gtao.hlsl) e GI por sondas (gi_probes.hlsl). No OpenGL, ou se falharem, ficam o SSAO e o ambiente uniforme.
    gtaoReady_ = giReady_ = false;
    if (!gl) {
      std::string aoSrc, giSrc;
      rhi::PipelineDesc hp = sp;
      if (loadHlsl(hlslDir, "gtao.hlsl", aoSrc)) {
        rhi::ShaderDesc d = ssP; d.source = aoSrc;
        d.entry = "GtaoMain"; d.name = "gtao.ps"; gtaoPs_ = mk(d);
        d.entry = "GtaoBlur"; d.name = "gtaoblur.ps"; gtaoBlurPs_ = mk(d);
        d.entry = "GtaoUpsample"; d.name = "gtaoup.ps"; gtaoUpPs_ = mk(d);
        hp.uniformNames = {"GtaoCB"};
        hp.ps = gtaoPs_; hp.name = "gtao"; hp.textureNames = {"GBuf"}; gtaoPipe_ = dev.createPipeline(hp);
        hp.textureNames = {"GBuf", "RawAo"};
        hp.ps = gtaoBlurPs_; hp.name = "gtaoblur"; gtaoBlurPipe_ = dev.createPipeline(hp);
        hp.ps = gtaoUpPs_; hp.name = "gtaoup"; gtaoUpPipe_ = dev.createPipeline(hp);
        gtaoCb_ = dev.createBuffer({sizeof(LightPrism::Gtao::GtaoGPU), rhi::BufferUsage::Uniform, true}, nullptr);
        gtaoReady_ = !gtaoPs_.isNull() && !gtaoBlurPs_.isNull() && !gtaoUpPs_.isNull() && !gtaoPipe_.isNull() && !gtaoBlurPipe_.isNull() && !gtaoUpPipe_.isNull() && !gtaoCb_.isNull();
      }
      if (loadHlsl(hlslDir, "gi_probes.hlsl", giSrc)) {
        rhi::ShaderDesc d = ssP; d.source = giSrc;
        d.entry = "GiMain"; d.name = "giprobes.ps"; giPs_ = mk(d);
        d.entry = "GiBlurH"; d.name = "giblurh.ps"; giBlurHPs_ = mk(d);
        d.entry = "GiBlurV"; d.name = "giblurv.ps"; giBlurVPs_ = mk(d);
        d.entry = "GiUpsample"; d.name = "giup.ps"; giUpPs_ = mk(d);
        hp.uniformNames = {"GiCB"}; hp.color = rhi::Format::RGBA16F;
        hp.ps = giPs_; hp.name = "giprobes"; hp.textureNames = {"GBuf"}; hp.storageNames = {"Probes"}; giPipe_ = dev.createPipeline(hp);
        hp.ps = giBlurHPs_; hp.name = "giblurh"; hp.textureNames = {"GBuf", "GiHalf"}; hp.storageNames = {}; giBlurHPipe_ = dev.createPipeline(hp);
        hp.ps = giBlurVPs_; hp.name = "giblurv"; hp.textureNames = {"GBuf", "GiHalf"}; hp.storageNames = {}; giBlurVPipe_ = dev.createPipeline(hp);
        hp.ps = giUpPs_; hp.name = "giup"; hp.textureNames = {"GBuf", "GiHalf"}; hp.storageNames = {}; giUpPipe_ = dev.createPipeline(hp);
        giCb_ = dev.createBuffer({sizeof(GiGPU), rhi::BufferUsage::Uniform, true}, nullptr);
        giReady_ = !giPs_.isNull() && !giBlurHPs_.isNull() && !giBlurVPs_.isNull() && !giUpPs_.isNull() &&
                   !giPipe_.isNull() && !giBlurHPipe_.isNull() && !giBlurVPipe_.isNull() && !giUpPipe_.isNull() && !giCb_.isNull();
      }
      if (!gtaoReady_) debug().report("TOOL-W155", Severity::Warning, "GTAO indisponivel (gtao.hlsl nao carregou ou o pipeline falhou); usando o SSAO");
      if (!giReady_) debug().report("TOOL-W156", Severity::Warning, "GI por sondas indisponivel (gi_probes.hlsl nao carregou ou o pipeline falhou); usando o ambiente uniforme");

      // LP-GI 2.0 (DDGI 2.0): compute shaders (clear/trace/relocate/blend) + half-res sampling/upsampling (ddgi_sample.hlsl).
      ddgi2Ready_ = false;
      ddgiDxrPipeReady_ = false;
      if (dev.supportsCompute()) {
        const std::string ddgiDir = shaderDir + "/lightprism/Rt/Ddgi2";
        std::string clSrc, trSrc, dxrSrc, rcSrc, biSrc, bdSrc, dsSrc;
        if (loadHlsl(ddgiDir, "DdgiTrace.compute.hlsl", trSrc) &&
            loadHlsl(ddgiDir, "DdgiRelocateClassify.compute.hlsl", rcSrc) &&
            loadHlsl(ddgiDir, "DdgiBlendIrradiance.compute.hlsl", biSrc) &&
            loadHlsl(ddgiDir, "DdgiBlendDistance.compute.hlsl", bdSrc) &&
            loadHlsl(hlslDir, "ddgi_sample.hlsl", dsSrc)) {
          auto mkCs = [&](const char* name, const std::string& s, bool sepSamplers, bool rayQuery = false) {
            rhi::ShaderDesc sd;
            sd.stage = rhi::ShaderStage::Compute;
            sd.entry = "main";
            sd.name = name;
            sd.source = s;
            sd.separateSamplers = sepSamplers;
            sd.rayQuery = rayQuery;
            return dev.createShader(sd);
          };
          if (loadHlsl(ddgiDir, "DdgiClear.compute.hlsl", clSrc)) {
            ddgiClearCs_ = mkCs("ddgi_clear.cs", clSrc, false);
            if (!ddgiClearCs_.isNull()) {
              rhi::PipelineDesc cp;
              cp.cs = ddgiClearCs_; cp.name = "ddgi_clear";
              cp.uniformNames = {"DdgiClearCB"};
              cp.storageNames = {"RecycledSlots"};
              cp.storageRWNames = {"g_ProbeState"};
              cp.textureRWNames = {"g_IrrAtlas", "g_DistAtlas"};
              ddgiClearPipe_ = dev.createPipeline(cp);
            }
          }
          ddgiTraceCs_ = mkCs("ddgi_trace.cs", trSrc, true);
          ddgiRelocCs_ = mkCs("ddgi_reloc.cs", rcSrc, false);
          ddgiBlendIrrCs_ = mkCs("ddgi_blend_irr.cs", biSrc, false);
          ddgiBlendDistCs_ = mkCs("ddgi_blend_dist.cs", bdSrc, false);

          if (!ddgiTraceCs_.isNull()) {
            rhi::PipelineDesc cp;
            cp.cs = ddgiTraceCs_; cp.name = "ddgi_trace";
            cp.uniformNames = {"DdgiCB", "DdgiProbeListCB"};
            cp.storageNames = {"TlasNodes", "BvhNodes", "BvhVerts", "BvhInst", "g_PointLights", "g_SpotLights", "g_ProbeState"};
            cp.textureNames = {"g_PrevIrrAtlas"};
            cp.storageRWNames = {"g_RayOut"};
            cp.immutableSamplers = {{"g_LinearClamp", {rhi::FilterMode::Bilinear, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}}};
            ddgiTracePipe_ = dev.createPipeline(cp);
          }
          if ((dev.backend() == rhi::Backend::D3D12 || dev.backend() == rhi::Backend::Vulkan) &&
              dev.supportsRayTracing() && loadHlsl(ddgiDir, "DdgiTraceDxr.compute.hlsl", dxrSrc)) {
            ddgiTraceDxrCs_ = mkCs("ddgi_trace_dxr.cs", dxrSrc, true, true);
            if (!ddgiTraceDxrCs_.isNull()) {
              rhi::PipelineDesc cp;
              cp.cs = ddgiTraceDxrCs_; cp.name = "ddgi_trace_dxr";
              cp.uniformNames = {"DdgiCB", "DdgiProbeListCB"};
              cp.storageNames = {"g_RtInst", "g_PointLights", "g_SpotLights", "g_ProbeState"};
              cp.textureNames = {"g_PrevIrrAtlas"};
              cp.storageRWNames = {"g_RayOut"};
              cp.accelNames = {"g_SceneTlas"};
              cp.immutableSamplers = {{"g_LinearClamp", {rhi::FilterMode::Bilinear, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}}};
              ddgiTraceDxrPipe_ = dev.createPipeline(cp);
            }
            ddgiDxrPipeReady_ = !ddgiTraceDxrCs_.isNull() && !ddgiTraceDxrPipe_.isNull();
          }
          if (!ddgiRelocCs_.isNull()) {
            rhi::PipelineDesc cp;
            cp.cs = ddgiRelocCs_; cp.name = "ddgi_reloc";
            cp.uniformNames = {"DdgiCB"};
            cp.storageNames = {"g_ProbeList", "g_RayResults"};
            cp.storageRWNames = {"g_ProbeState"};
            ddgiRelocPipe_ = dev.createPipeline(cp);
          }
          if (!ddgiBlendIrrCs_.isNull()) {
            rhi::PipelineDesc cp;
            cp.cs = ddgiBlendIrrCs_; cp.name = "ddgi_blend_irr";
            cp.uniformNames = {"DdgiCB"};
            cp.storageNames = {"g_ProbeList", "g_RayResults", "g_ProbeState"};
            cp.textureRWNames = {"g_IrrAtlas"};
            ddgiBlendIrrPipe_ = dev.createPipeline(cp);
          }
          if (!ddgiBlendDistCs_.isNull()) {
            rhi::PipelineDesc cp;
            cp.cs = ddgiBlendDistCs_; cp.name = "ddgi_blend_dist";
            cp.uniformNames = {"DdgiCB"};
            cp.storageNames = {"g_ProbeList", "g_RayResults", "g_ProbeState"};
            cp.textureRWNames = {"g_DistAtlas"};
            ddgiBlendDistPipe_ = dev.createPipeline(cp);
          }

          rhi::ShaderDesc dps = ssP;
          dps.source = dsSrc;
          dps.separateSamplers = true;
          dps.entry = "DdgiSamplePS"; dps.name = "ddgi_sample.ps"; ddgiSamplePs_ = mk(dps);
          dps.entry = "DdgiUpsamplePS"; dps.name = "ddgi_upsample.ps"; ddgiUpPs_ = mk(dps);

          rhi::PipelineDesc sp2 = hp;
          sp2.color = rhi::Format::RGBA16F;
          sp2.uniformNames = {"DdgiSampleCB"};
          sp2.ps = ddgiSamplePs_; sp2.name = "ddgi_sample";
          sp2.textureNames = {"GBuf", "NearIrrAtlas", "NearDistAtlas", "FarIrrAtlas", "FarDistAtlas"};
          sp2.storageNames = {"NearProbeState", "FarProbeState"};
          sp2.immutableSamplers = {{"LinearClamp", {rhi::FilterMode::Bilinear, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}}};
          ddgiSamplePipe_ = dev.createPipeline(sp2);

          rhi::PipelineDesc up2 = hp;
          up2.color = rhi::Format::RGBA16F;
          up2.uniformNames = {"DdgiSampleCB"};
          up2.ps = ddgiUpPs_; up2.name = "ddgi_upsample";
          up2.textureNames = {"GBuf", "GiHalf"};
          up2.storageNames = {};
          up2.immutableSamplers = {};
          ddgiUpPipe_ = dev.createPipeline(up2);

          ddgiSampleCb_ = dev.createBuffer({sizeof(DdgiSampleGpuCB), rhi::BufferUsage::Uniform, true}, nullptr);
          for (auto& cas : ddgiCascades_) {
            cas.cb = dev.createBuffer({sizeof(LightPrism::Rt::DdgiConstants), rhi::BufferUsage::Uniform, true}, nullptr);
            cas.probeListCb = dev.createBuffer({512u * sizeof(u32), rhi::BufferUsage::Uniform, true}, nullptr);
            cas.clearCb = dev.createBuffer({sizeof(DdgiClearGpuCB), rhi::BufferUsage::Uniform, true}, nullptr);
          }
          ddgi2Ready_ = !ddgiClearCs_.isNull() && !ddgiTraceCs_.isNull() && !ddgiRelocCs_.isNull() && !ddgiBlendIrrCs_.isNull() && !ddgiBlendDistCs_.isNull() &&
                        !ddgiSamplePs_.isNull() && !ddgiUpPs_.isNull() &&
                        !ddgiClearPipe_.isNull() && !ddgiTracePipe_.isNull() && !ddgiRelocPipe_.isNull() && !ddgiBlendIrrPipe_.isNull() && !ddgiBlendDistPipe_.isNull() &&
                        !ddgiSamplePipe_.isNull() && !ddgiUpPipe_.isNull() &&
                        !ddgiSampleCb_.isNull() && !ddgiCascades_[0].cb.isNull() && !ddgiCascades_[1].cb.isNull() &&
                        !ddgiCascades_[0].probeListCb.isNull() && !ddgiCascades_[1].probeListCb.isNull() &&
                        !ddgiCascades_[0].clearCb.isNull() && !ddgiCascades_[1].clearCb.isNull();
        }
      }
    }

    {
      std::string bloomSrc;
      if (!loadHlsl(hlslDir, "bloom.hlsl", bloomSrc)) { debug().report("TOOL-E140", Severity::Error, "nao achei bloom.hlsl em " + hlslDir); release(); return false; }
      rhi::ShaderDesc bs; bs.stage = rhi::ShaderStage::Pixel; bs.source = bloomSrc;
      bs.name = "bloom.thr"; bs.entry = "BloomThreshold"; bloomThrPs_ = mk(bs);
      bs.name = "bloom.blur"; bs.entry = "BloomBlur"; bloomBlurPs_ = mk(bs);
      bs.name = "bloom.comp"; bs.entry = "BloomComposite"; bloomCompPs_ = mk(bs);
      rhi::PipelineDesc tp; tp.vs = fsVs_; tp.ps = bloomThrPs_; tp.name = "bloomthr"; tp.layout = {{3, 0}}; tp.vertexStride = 12;
      tp.depth = rhi::Format::None;   // bloom: passes de tela cheia sem profundidade (blur e composicao herdam)
      tp.uniformNames = {"BloomCB"}; tp.textureNames = {"Src"}; tp.color = rhi::Format::RGBA16F; tp.cull = rhi::CullMode::None;
      bloomThrPipe_ = dev.createPipeline(tp);
      rhi::PipelineDesc bb = tp; bb.ps = bloomBlurPs_; bb.name = "bloomblur"; bb.textureNames = {"Halo"};
      bloomBlurPipe_ = dev.createPipeline(bb);
      rhi::PipelineDesc cp = tp; cp.ps = bloomCompPs_; cp.name = "bloomcomp"; cp.textureNames = {"Src", "Halo"}; cp.color = colorFmt_;
      bloomCompPipe_ = dev.createPipeline(cp);
      bloomCbThr_ = dev.createBuffer({sizeof(BloomCB), rhi::BufferUsage::Uniform, true}, nullptr);
      bloomCbH_ = dev.createBuffer({sizeof(BloomCB), rhi::BufferUsage::Uniform, true}, nullptr);
      bloomCbV_ = dev.createBuffer({sizeof(BloomCB), rhi::BufferUsage::Uniform, true}, nullptr);
      bloomCbComp_ = dev.createBuffer({sizeof(BloomCB), rhi::BufferUsage::Uniform, true}, nullptr);
    }

    // SSR (reflexo por tela, ssr.hlsl): passe de tela cheia entre as particulas e o bloom. Usa o VS do SSAO (mesmo
    // triangulo). Se o arquivo ou o pipeline falhar, o SSR fica desligado e o resto da engine segue igual.
    ssrReady_ = false;
    {
      std::string ssrSrc;
      if (loadHlsl(hlslDir, "ssr.hlsl", ssrSrc)) {
        rhi::ShaderDesc ssrDesc = fsv; ssrDesc.stage = rhi::ShaderStage::Pixel; ssrDesc.entry = "SsrMain";
        ssrDesc.name = "ssr.ps"; ssrDesc.source = ssrSrc;
        ssrPs_ = mk(ssrDesc);
        rhi::ShaderDesc ssrCompDesc = ssrDesc; ssrCompDesc.entry = "SsrCompMain"; ssrCompDesc.name = "ssr_comp.ps";
        ssrCompPs_ = mk(ssrCompDesc);
        rhi::PipelineDesc rp; rp.vs = fsVs_; rp.ps = ssrPs_; rp.name = "ssr"; rp.layout = {{3, 0}}; rp.vertexStride = 12;
        rp.depth = rhi::Format::None;   // tela cheia sem profundidade, como o bloom
        rp.uniformNames = {"SsrCB"}; rp.textureNames = {"GBuf", "Src"}; rp.color = rhi::Format::RGBA16F; rp.cull = rhi::CullMode::None;
        ssrPipe_ = dev.createPipeline(rp);
        rhi::PipelineDesc rcp = rp; rcp.ps = ssrCompPs_; rcp.name = "ssr_comp";
        rcp.textureNames = {"GBuf", "Src", "Refl"}; rcp.color = colorFmt_;
        ssrCompPipe_ = dev.createPipeline(rcp);
        ssrCb_ = dev.createBuffer({sizeof(SsrGPU), rhi::BufferUsage::Uniform, true}, nullptr);
        ssrReady_ = !ssrPs_.isNull() && !ssrCompPs_.isNull() && !ssrPipe_.isNull() && !ssrCompPipe_.isNull() && !ssrCb_.isNull();
      }
      if (!ssrReady_) debug().report("TOOL-W150", Severity::Warning, "SSR indisponivel (ssr.hlsl nao carregou ou o pipeline falhou); reflexo desligado");
    }

    // SSS separavel em espaco de tela (sss_separable.hlsl) + tabela de perfis SssProfiles (t22).
    sssReady_ = false;
    sssProfilesCpu_.fill(SssProfileGPU{});
    sssProfilesBuf_ = dev.createBuffer({64u * sizeof(SssProfileGPU), rhi::BufferUsage::Storage, true, static_cast<u32>(sizeof(SssProfileGPU))}, nullptr);
    if (!sssProfilesBuf_.isNull()) dev.updateBuffer(sssProfilesBuf_, sssProfilesCpu_.data(), sssProfilesCpu_.size() * sizeof(SssProfileGPU));
    if (!gl) {
      std::string sssSrc;
      if (loadHlsl(hlslDir, "sss_separable.hlsl", sssSrc)) {
        rhi::ShaderDesc mvs; mvs.stage = rhi::ShaderStage::Vertex; mvs.entry = "MaskVS"; mvs.name = "sss_mask.vs"; mvs.source = sssSrc;
        rhi::ShaderDesc mps = mvs; mps.stage = rhi::ShaderStage::Pixel; mps.entry = "MaskPS"; mps.name = "sss_mask.ps";
        rhi::ShaderDesc bvs = mvs; bvs.entry = "BlurVS"; bvs.name = "sss_blur.vs";
        rhi::ShaderDesc bhps = mps; bhps.entry = "BlurH_PS"; bhps.name = "sss_blur_h.ps";
        rhi::ShaderDesc bvps = mps; bvps.entry = "BlurV_PS"; bvps.name = "sss_blur_v.ps";
        sssMaskVs_ = mk(mvs); sssMaskPs_ = mk(mps);
        sssBlurVs_ = mk(bvs); sssBlurHPs_ = mk(bhps); sssBlurVPs_ = mk(bvps);
        rhi::PipelineDesc mp; mp.vs = sssMaskVs_; mp.ps = sssMaskPs_; mp.name = "sss_mask";
        mp.depthReverse = reversedZ_; mp.depthTest = true; mp.depthWrite = false;
        mp.layout = {{3, 0}, {3, 12}, {2, 24}}; mp.vertexStride = 32; mp.instanceIndexSlot = true;
        mp.uniformNames = {"SssCB"}; mp.storageNames = {"SssMaskInstances"};
        mp.color = rhi::Format::RGBA16F; mp.cull = rhi::CullMode::Back;
        sssMaskPipe_ = dev.createPipeline(mp);
        rhi::PipelineDesc mpd = mp; mpd.name = "sss_mask_ds"; mpd.cull = rhi::CullMode::None;
        sssMaskPipeDs_ = dev.createPipeline(mpd);
        rhi::PipelineDesc bp; bp.vs = sssBlurVs_; bp.ps = sssBlurHPs_; bp.name = "sss_blur_h";
        bp.depth = rhi::Format::None; bp.cull = rhi::CullMode::None;
        bp.layout = {{3, 0}}; bp.vertexStride = 12;
        bp.uniformNames = {"SssCB"}; bp.textureNames = {"SssMask", "GBuf", "Src"};
        bp.color = rhi::Format::RGBA16F;
        sssBlurHPipe_ = dev.createPipeline(bp);
        rhi::PipelineDesc bvp = bp; bvp.ps = sssBlurVPs_; bvp.name = "sss_blur_v"; bvp.color = colorFmt_;
        sssBlurVPipe_ = dev.createPipeline(bvp);
        sssCb_ = dev.createBuffer({sizeof(SssSeparableCB), rhi::BufferUsage::Uniform, true}, nullptr);
        sssReady_ = !sssMaskPipe_.isNull() && !sssBlurHPipe_.isNull() && !sssBlurVPipe_.isNull() && !sssCb_.isNull();
      }
    }

    // Vetores de movimento (motion.hlsl): passe de camera em tela cheia + passe dos objetos em movimento do EM. So os pipelines; o
    // alvo RG16F e criado quando setMotionVectorsWanted(true) (sem consumidor nada e criado nem desenhado).
    mvReady_ = false; mvObjReady_ = false;
    {
      std::string mvSrc;
      if (!gl && loadHlsl(hlslDir, "motion.hlsl", mvSrc)) {
        rhi::ShaderDesc d; d.stage = rhi::ShaderStage::Vertex; d.entry = "VSMain"; d.name = "motion.vs"; d.source = mvSrc;
        mvVs_ = mk(d);
        d.stage = rhi::ShaderStage::Pixel; d.entry = "MotionCamMain"; d.name = "motion.ps"; mvPs_ = mk(d);
        rhi::PipelineDesc cp; cp.vs = mvVs_; cp.ps = mvPs_; cp.name = "motion_cam"; cp.layout = {{3, 0}}; cp.vertexStride = 12;
        cp.depth = rhi::Format::None; cp.uniformNames = {"MotionCB"}; cp.textureNames = {"GBuf"}; cp.color = rhi::Format::RG16F; cp.cull = rhi::CullMode::None;
        mvCamPipe_ = dev.createPipeline(cp);
        mvCb_ = dev.createBuffer({sizeof(MotionGPU), rhi::BufferUsage::Uniform, true}, nullptr);
        mvReady_ = !mvVs_.isNull() && !mvPs_.isNull() && !mvCamPipe_.isNull() && !mvCb_.isNull();
        if (mvReady_) {   // FSR 4: profundidade R32F (o D32F do prepasso nao e legivel) e copia da saida do FFX (RGBA16F, alfa 0) para o alvo de cor
          rhi::ShaderDesc fd; fd.stage = rhi::ShaderStage::Pixel; fd.entry = "DepthCamMain"; fd.name = "motion.psdepth"; fd.source = mvSrc;
          mvDepthPs_ = mk(fd);
          fd.entry = "CopyMain"; fd.name = "motion.pscopy"; mvCopyPs_ = mk(fd);
          rhi::PipelineDesc dp = cp; dp.ps = mvDepthPs_; dp.name = "motion_depth"; dp.color = rhi::Format::R32F;
          mvDepthPipe_ = dev.createPipeline(dp);
          rhi::PipelineDesc yp = cp; yp.ps = mvCopyPs_; yp.name = "motion_copy"; yp.color = colorFmt_;
          mvCopyPipe_ = dev.createPipeline(yp);
        }
        if (mvReady_) {
          rhi::ShaderDesc o; o.stage = rhi::ShaderStage::Vertex; o.entry = "VSMainObj"; o.name = "motion.vsobj"; o.source = mvSrc;
          mvVsObj_ = mk(o);
          o.stage = rhi::ShaderStage::Pixel; o.entry = "MotionObjMain"; o.name = "motion.psobj"; mvPsObj_ = mk(o);
          rhi::PipelineDesc op; op.vs = mvVsObj_; op.ps = mvPsObj_; op.name = "motion_obj"; op.depthReverse = reversedZ_; op.depthWrite = false;
          op.layout = {{3, 0}, {3, 12}, {2, 24}}; op.vertexStride = 32; op.instanceIndexSlot = true; op.uniformNames = {"MotionCB"}; op.storageNames = {"Objs"};
          op.color = rhi::Format::RG16F; op.cull = rhi::CullMode::Back;
          mvObjPipe_ = dev.createPipeline(op);
          mvObjReady_ = !mvVsObj_.isNull() && !mvPsObj_.isNull() && !mvObjPipe_.isNull();
        }
      }
    }

    // Luz volumetrica (volumetric.hlsl): marcha em meia resolucao e juncao. Se algo falhar, fica desligada.
    volReady_ = false;
    {
      std::string vSrc;
      if (loadHlsl(hlslDir, "volumetric.hlsl", vSrc)) {
        rhi::ShaderDesc vd = fsv; vd.stage = rhi::ShaderStage::Pixel; vd.source = vSrc;
        vd.entry = "VolMarchMain"; vd.name = "volmarch.ps"; volMarchPs_ = mk(vd);
        vd.entry = "VolBlurMain"; vd.name = "volblur.ps"; volBlurPs_ = mk(vd);
        vd.entry = "VolApplyMain"; vd.name = "volapply.ps"; volApplyPs_ = mk(vd);
        rhi::PipelineDesc vp; vp.vs = fsVs_; vp.layout = {{3, 0}}; vp.vertexStride = 12;
        vp.depth = rhi::Format::None; vp.cull = rhi::CullMode::None;
        vp.ps = volMarchPs_; vp.name = "volmarch"; vp.color = rhi::Format::RGBA16F;
        vp.uniformNames = {"VolCB", "CsmCB", "PointShadowCB"};
        vp.textureNames = {"GBuf", "CsmMap0", "CsmMap1", "CsmMap2", "CsmMap3", "PointShadowMap0", "PointShadowMap1", "PointShadowMap2", "PointShadowMap3"};
        volMarchPipe_ = dev.createPipeline(vp);
        vp.uniformNames = {"VolCB"};
        vp.ps = volBlurPs_; vp.name = "volblur"; vp.textureNames = {"Vol"};
        volBlurPipe_ = dev.createPipeline(vp);
        vp.ps = volApplyPs_; vp.name = "volapply"; vp.color = colorFmt_; vp.textureNames = {"GBuf", "Src", "Vol"};
        volApplyPipe_ = dev.createPipeline(vp);
        volCb_ = dev.createBuffer({sizeof(VolGPU), rhi::BufferUsage::Uniform, true}, nullptr);
        volReady_ = !volMarchPs_.isNull() && !volBlurPs_.isNull() && !volApplyPs_.isNull() && !volMarchPipe_.isNull() && !volBlurPipe_.isNull() && !volApplyPipe_.isNull() && !volCb_.isNull();
      }
      if (!volReady_) debug().report("TOOL-W154", Severity::Warning, "Luz volumetrica indisponivel (volumetric.hlsl nao carregou ou o pipeline falhou); feixes desligados");
    }

    // Espelho planar (mirror.hlsl, docs/planos/54): composicao da imagem refletida por cima do plano. Usa o alfa do shader
    // e o teste de profundidade; sem escrita de profundidade. Se nao compilar, o espelho fica desligado.
    mirrorReady_ = false;
    if (!pipeDs_.isNull()) {
      std::string mirrorSrc;
      if (loadHlsl(hlslDir, "mirror.hlsl", mirrorSrc)) {
        rhi::ShaderDesc mv; mv.stage = rhi::ShaderStage::Vertex; mv.entry = "VSMain"; mv.name = "mirror.vs"; mv.source = mirrorSrc;
        rhi::ShaderDesc mp = mv; mp.stage = rhi::ShaderStage::Pixel; mp.entry = "MirrorMain"; mp.name = "mirror.ps";
        mirrorVs_ = mk(mv); mirrorPs_ = mk(mp);
        rhi::PipelineDesc mpd; mpd.vs = mirrorVs_; mpd.ps = mirrorPs_; mpd.name = "mirror";
        mpd.depthReverse = reversedZ_; mpd.depthWrite = false; mpd.depthTest = true; mpd.blend = true; mpd.cull = rhi::CullMode::None;
        mpd.layout = {{3, 0}, {3, 12}, {2, 24}}; mpd.vertexStride = 32;
        mpd.uniformNames = {"MirrorCB"}; mpd.textureNames = {"ReflTex"};
        mpd.color = colorFmt_;
        mirrorPipe_ = dev.createPipeline(mpd);
        mirrorReady_ = !mirrorVs_.isNull() && !mirrorPs_.isNull() && !mirrorPipe_.isNull();
      }
      if (!mirrorReady_) debug().report("TOOL-W151", Severity::Warning, "espelho planar indisponivel (mirror.hlsl nao carregou ou o pipeline falhou); reflexo de espelho desligado");
    }

    // FXAA na GPU (fxaa.hlsl em Vulkan/D3D12/D3D11 e fxaa.ps.430.glsl em OpenGL): 100% GPU sem fallback de CPU.
    fxaaReady_ = false;
    {
      std::string fxaaSrc;
      bool haveFxaa = false;
      if (gl) { std::ifstream f(shaderDir + "/glsl/fxaa.ps.430.glsl", std::ios::binary); haveFxaa = static_cast<bool>(f); }
      else haveFxaa = loadHlsl(hlslDir, "fxaa.hlsl", fxaaSrc);
      if (haveFxaa) {
        rhi::ShaderDesc fs; fs.stage = rhi::ShaderStage::Pixel; fs.source = fxaaSrc;
        fs.name = "fxaa.ps"; fs.entry = "FxaaMain"; fxaaPs_ = mk(fs);
        rhi::PipelineDesc fp; fp.vs = fsVs_; fp.ps = fxaaPs_; fp.name = "fxaa";
        fp.layout = {{3, 0}}; fp.vertexStride = 12; fp.depth = rhi::Format::None;
        fp.uniformNames = {"FxaaCB"}; fp.textureNames = {"Src"}; fp.color = colorFmt_; fp.cull = rhi::CullMode::None;
        fxaaPipe_ = dev.createPipeline(fp);
        fxaaCb_ = dev.createBuffer({16u, rhi::BufferUsage::Uniform, true}, nullptr);
        fxaaReady_ = !fxaaPs_.isNull() && !fxaaPipe_.isNull() && !fxaaCb_.isNull();
      }
    }

    // Pos-processamento na GPU (postfx.hlsl / postfx.ps.430.glsl): exposicao, contraste, saturacao, tint, vinheta e nitidez
    // num passe de tela cheia depois do FXAA. Sem o shader, o editor continua com applyPostFx da CPU.
    postFxReady_ = false;
    {
      std::string pfSrc;
      bool havePf = false;
      if (gl) { std::ifstream f(shaderDir + "/glsl/postfx.ps.430.glsl", std::ios::binary); havePf = static_cast<bool>(f); }
      else havePf = loadHlsl(hlslDir, "postfx.hlsl", pfSrc);
      if (havePf) {
        rhi::ShaderDesc fs; fs.stage = rhi::ShaderStage::Pixel; fs.source = pfSrc;
        fs.name = "postfx.ps"; fs.entry = "PostFxMain"; postFxPs_ = mk(fs);
        rhi::PipelineDesc fp; fp.vs = fsVs_; fp.ps = postFxPs_; fp.name = "postfx";
        fp.layout = {{3, 0}}; fp.vertexStride = 12; fp.depth = rhi::Format::None;
        fp.uniformNames = {"PostFxCB"}; fp.textureNames = {"Src"}; fp.color = colorFmt_; fp.cull = rhi::CullMode::None;
        postFxPipe_ = dev.createPipeline(fp);
        postFxCb_ = dev.createBuffer({160u, rhi::BufferUsage::Uniform, true}, nullptr);   // 10 x float4: grade + aberracao, filtro, P&B e mira
        postFxReady_ = !postFxPs_.isNull() && !postFxPipe_.isNull() && !postFxCb_.isNull();
      }
    }

    // Particulas (particles.hlsl; no OpenGL, os GLSL particles.*.430.glsl gerados por tools/shaders/build_glsl.py).
    // Opcional: sem o shader o renderer segue sem elas. Antes o OpenGL ficava sempre sem particulas (faltava o GLSL).
    partReady_ = false;
    {
      std::string partSrc;
      if (!gl && !loadHlsl(hlslDir, "particles.hlsl", partSrc)) {
        debug().report("TOOL-W146", Severity::Warning, "nao achei particles.hlsl em " + hlslDir + ": particulas desligadas");
      } else {
        rhi::ShaderDesc pv; pv.stage = rhi::ShaderStage::Vertex; pv.entry = "VSMain"; pv.name = "particles.vs"; pv.source = partSrc;
        rhi::ShaderDesc pp = pv; pp.stage = rhi::ShaderStage::Pixel;
        pp.entry = "PSAlpha"; pp.name = "particles.alpha"; partPsAlpha_ = mk(pp);
        pp.entry = "PSAdditive"; pp.name = "particles.add"; partPsAdd_ = mk(pp);
        pp.entry = "PSGlow"; pp.name = "particles.glow"; partPsGlow_ = mk(pp);
        partVs_ = mk(pv);
        // Teste de profundidade ligado, escrita desligada, sem cull (billboards). Slot 0 = FrameBuffer, 1 = PartBuffer.
        rhi::PipelineDesc q; q.vs = partVs_; q.name = "particles"; q.depthTest = true; q.depthWrite = false; q.depthReverse = reversedZ_; q.cull = rhi::CullMode::None;
        q.layout = {{3, 0}}; q.vertexStride = 12; q.uniformNames = {"FrameBuffer", "PartBuffer"}; q.textureNames = {"GBuf"}; q.storageNames = {"Quads"};
        q.color = colorFmt_;
        q.ps = partPsAlpha_; q.blend = true; partPipeAlpha_ = dev.createPipeline(q);
        q.ps = partPsAdd_; q.blend = false; q.blendAdditive = true; q.name = "particles_add"; partPipeAdd_ = dev.createPipeline(q);
        q.ps = partPsGlow_; q.color = rhi::Format::R11G11B10F; q.name = "particles_glow"; partPipeGlow_ = dev.createPipeline(q);
        static const float qv[12] = {-1.f, -1.f, 0.f, 1.f, -1.f, 0.f, 1.f, 1.f, 0.f, -1.f, 1.f, 0.f};
        static const u32 qi[6] = {0, 1, 2, 0, 2, 3};
        partVb_ = dev.createBuffer({sizeof qv, rhi::BufferUsage::Vertex, false}, qv);
        partIb_ = dev.createBuffer({sizeof qi, rhi::BufferUsage::Index, false}, qi);
        partCb_ = dev.createBuffer({sizeof(PartCB), rhi::BufferUsage::Uniform, true}, nullptr);
        partReady_ = !partPipeAlpha_.isNull() && !partPipeAdd_.isNull() && !partPipeGlow_.isNull() && !partVb_.isNull() && !partIb_.isNull() && !partCb_.isNull();
        if (!partReady_) debug().report("TOOL-W146", Severity::Warning, "pipelines de particulas indisponiveis: particulas desligadas");
      }
    }

    // Skybox de 6 imagens na GPU (skybox.hlsl; no OpenGL, skybox.ps.430.glsl). Opcional: sem o shader o editor segue
    // com o skybox da CPU (apps/editor/skybox.hpp). VS = o triangulo de tela cheia do SSAO (fsVs_).
    skyReady_ = false;
    {
      std::string skySrc;
      bool have = false;
      if (gl) { std::ifstream f(shaderDir + "/glsl/skybox.ps.430.glsl", std::ios::binary); have = static_cast<bool>(f); }
      else have = loadHlsl(hlslDir, "skybox.hlsl", skySrc);
      if (have) {
        rhi::ShaderDesc sps2; sps2.stage = rhi::ShaderStage::Pixel; sps2.entry = "PSMain"; sps2.name = "skybox.ps"; sps2.source = skySrc;
        skyPs_ = mk(sps2);
        if (!skyPs_.isNull()) {
          rhi::PipelineDesc k; k.vs = fsVs_; k.ps = skyPs_; k.name = "skybox"; k.layout = {{3, 0}}; k.vertexStride = 12;
          k.depth = rhi::Format::None; k.depthTest = false; k.depthWrite = false; k.cull = rhi::CullMode::None;
          k.color = colorFmt_; k.blendUnder = true;   // so o fundo (alfa 0) recebe o ceu
          k.uniformNames = {"SkyCB"}; k.textureNames = {"Face0", "Face1", "Face2", "Face3", "Face4", "Face5"};
          skyPipe_ = dev.createPipeline(k);
        }
        skyCb_ = dev.createBuffer({sizeof(SkyCB), rhi::BufferUsage::Uniform, true}, nullptr);
        skyReady_ = !skyPipe_.isNull() && !skyCb_.isNull();
      }
      if (!skyReady_) debug().report("TOOL-I147", Severity::Info, "skybox na GPU indisponivel neste backend: o editor usa o skybox da CPU");
    }

    // Culling de frustum por compute (fase 1, so o passe opaco). Opcional: se o backend nao tem compute/indirect ou o
    // shader falhar, o renderer segue no caminho CPU de sempre.
    if (dev.supportsCompute() && dev.supportsIndirect() && !gl) {
      std::string cullSrc;
      if (loadHlsl(hlslDir, "frustum_cull.hlsl", cullSrc)) {
        rhi::ShaderDesc cs; cs.stage = rhi::ShaderStage::Compute; cs.entry = "CullInstancesCS"; cs.name = "frustum_cull.cs"; cs.source = cullSrc;
        cullCs_ = dev.createShader(cs);
        if (!cullCs_.isNull()) {
          rhi::PipelineDesc cd2; cd2.cs = cullCs_; cd2.name = "frustum_cull";
          cd2.uniformNames = {"CullCB"}; cd2.storageNames = {"CullBatches", "SrcInstances"}; cd2.storageRWNames = {"DstInstances", "DrawArgs"};
          cullPipe_ = dev.createPipeline(cd2);
        }
        cullCb_ = dev.createBuffer({sizeof(CullCB), rhi::BufferUsage::Uniform, true}, nullptr);
      }
      if (cullPipe_.isNull() || cullCb_.isNull()) debug().report("TOOL-W143", Severity::Warning, "culling de frustum na GPU indisponivel; usando o caminho CPU");
      // Movimento + culling da cena persistente (experimento --gpu-motion). Opcional: sem ele persistentSupported() e falso.
      std::string motionSrc;
      if (loadHlsl(hlslDir, "motion_cull.hlsl", motionSrc)) {
        rhi::ShaderDesc ms; ms.stage = rhi::ShaderStage::Compute; ms.entry = "MotionCullCS"; ms.name = "motion_cull.cs"; ms.source = motionSrc;
        motionCs_ = dev.createShader(ms);
        if (!motionCs_.isNull()) {
          rhi::PipelineDesc md; md.cs = motionCs_; md.name = "motion_cull";
          md.uniformNames = {"MotionCullCB"}; md.storageNames = {"CullBatches", "SrcInstances", "Motion"}; md.storageRWNames = {"DstInstances", "DrawArgs"};
          motionPipe_ = dev.createPipeline(md);
        }
        motionCb_ = dev.createBuffer({sizeof(MotionCullCB), rhi::BufferUsage::Uniform, true}, nullptr);
      }
      initOcclusionGpu(dev, hlslDir);
    }

    // FSR 1 (EASU + RCAS em pixel shader). Opcional: em OpenGL (GLSL pre-gerado) ou se o shader/pipeline falhar, fica
    // indisponivel e o chamador cai no upscale de sempre (fsr1Available() == false).
    fsrOk_ = false; fsrWarned_ = false; fsrWhy_.clear();
    if (!gl) {
      fsrOk_ = fsr_.init(dev, hlslDir, colorFmt_);
      if (!fsrOk_) fsrWhy_ = fsr_.whyNot();
    } else fsrWhy_ = "OpenGL nao tem o FSR 1";

    // RT (sunvis, rt_refl, Light Prism RT): criado aqui, ou so quando um efeito de RT ligar (setLazyRt, ver buildRtPipelines).
    sunVisReady_ = false; rtReflReady_ = false; lpRtReady_ = false; rtPipesBuilt_ = false; rtWarmStarted_ = false;
    if (!lazyRt_) buildRtPipelines();

    // Acumulacao temporal do GI/AO do RT (rt_accum.hlsl): compute independente do backend de raios; sem ele o RT segue como antes.
    rtAccumReady_ = false;
    if (!gl && dev.supportsCompute()) {
      std::string acSrc;
      if (loadHlsl(hlslDir, "rt_accum.hlsl", acSrc)) {
        rhi::ShaderDesc acs; acs.stage = rhi::ShaderStage::Compute; acs.entry = "RtAccumCS"; acs.name = "rt_accum.cs"; acs.source = acSrc;
        rtAccumCs_ = dev.createShader(acs);
        if (!rtAccumCs_.isNull()) {
          rhi::PipelineDesc acp; acp.cs = rtAccumCs_; acp.name = "rt_accum";
          acp.uniformNames = {"RtAccumCB"}; acp.textureNames = {"GBuf", "Motion"};
          acp.storageNames = {"Cur", "HistPrev", "MetaPrev"}; acp.storageRWNames = {"HistOut", "MetaOut"};
          rtAccumPipe_ = dev.createPipeline(acp);
        }
        rtAccumCb_ = dev.createBuffer({sizeof(RtAccumCB), rhi::BufferUsage::Uniform, true}, nullptr);
      }
      rtAccumReady_ = !rtAccumCs_.isNull() && !rtAccumPipe_.isNull() && !rtAccumCb_.isNull();
    }

    // Deferred Shading (deferred_gbuf.hlsl + deferred_light.hlsl): opcional em backends HLSL; em OpenGL ou falha cai em Forward+.
    defReady_ = false; defWarned_ = false;
    if (!gl) {
      std::string dgSrc, dlSrc;
      if (loadHlsl(hlslDir, "deferred_gbuf.hlsl", dgSrc) && loadHlsl(hlslDir, "deferred_light.hlsl", dlSrc)) {
        rhi::ShaderDesc dvs; dvs.stage = rhi::ShaderStage::Vertex; dvs.entry = "VSMain"; dvs.name = "deferred_gbuf.vs"; dvs.source = dgSrc; dvs.separateSamplers = true;
        rhi::ShaderDesc dps = dvs; dps.stage = rhi::ShaderStage::Pixel; dps.entry = "PSMain"; dps.name = "deferred_gbuf.ps";
        defGbufVs_ = dev.createShader(dvs);
        defGbufPs_ = dev.createShader(dps);
        if (emReady_) {
          rhi::ShaderDesc dvem = dvs; dvem.entry = "VSMainEm"; dvem.name = "deferred_gbuf.vsem";
          defGbufVsEm_ = dev.createShader(dvem);
        }
        rhi::ShaderDesc lps; lps.stage = rhi::ShaderStage::Pixel; lps.entry = "PSMain"; lps.name = "deferred_light.ps"; lps.source = dlSrc; lps.separateSamplers = true;
        defLightPs_ = dev.createShader(lps);

        if (!defGbufVs_.isNull() && !defGbufPs_.isNull()) {
          rhi::PipelineDesc dg;
          dg.vs = defGbufVs_; dg.ps = defGbufPs_; dg.name = "deferred_gbuf";
          dg.depthReverse = reversedZ_; dg.depth = rhi::Format::D32F;
          dg.colorFormats = {rhi::Format::RGBA8_SRGB, rhi::Format::RGBA16F, rhi::Format::RGBA16F, rhi::Format::R32F};
          dg.layout = {{3, 0}, {3, 12}, {2, 24}}; dg.vertexStride = 32; dg.instanceIndexSlot = true;
          dg.uniformNames = {"FrameBuffer"};
          dg.textureNames = {"AlbedoMap", "NormalMap"};
          dg.storageNames = {"Instances"};
          dg.immutableSamplers = pbrImmutableSamplers();
          defGbufPipe_ = dev.createPipeline(dg);
          dg.name = "deferred_gbuf_ds"; dg.cull = rhi::CullMode::None;
          defGbufDsPipe_ = dev.createPipeline(dg);
          if (emReady_ && !defGbufVsEm_.isNull()) {
            rhi::PipelineDesc dge = dg;
            dge.vs = defGbufVsEm_; dge.name = "deferred_gbuf_em"; dge.cull = rhi::CullMode::Back;
            dge.storageNames = {"Instances", "VisIdx"};
            defGbufEmPipe_ = dev.createPipeline(dge);
            dge.name = "deferred_gbuf_em_ds"; dge.cull = rhi::CullMode::None;
            defGbufEmDsPipe_ = dev.createPipeline(dge);
          }
        }
        if (!defLightPs_.isNull()) {
          rhi::PipelineDesc dl;
          dl.vs = fsVs_; dl.ps = defLightPs_; dl.name = "deferred_light";
          dl.layout = {{3, 0}}; dl.vertexStride = 12;
          dl.depth = rhi::Format::None; dl.depthTest = false; dl.depthWrite = false; dl.cull = rhi::CullMode::None;
          dl.color = colorFmt_;
          dl.uniformNames = {"DeferredFrameCB", "GlobalLightCB", "SunLightCB", "CsmCB", "IblCB", "ClusterGridCB", "PointShadowCB"};
          dl.storageNames = {"PointLightsBuffer", "SpotLightsBuffer", "LightGrid", "LightIndexList", "SssProfiles"};
          dl.textureNames = {"CsmMap0", "CsmMap1", "CsmMap2", "CsmMap3", "PointShadowMap0", "PointShadowMap1", "PointShadowMap2", "PointShadowMap3",
                             "AoMap", "IblBrdfLut", "SunVisMap", "GiMap", "GBuffer0", "GBuffer1", "GBuffer2", "DepthTex"};
          dl.immutableSamplers = {{"TexBilinear", {rhi::FilterMode::Bilinear, rhi::AddressMode::Wrap, rhi::AddressMode::Wrap, 1}}};
          defLightPipe_ = dev.createPipeline(dl);
        }
        defFrameCb_ = dev.createBuffer({sizeof(DeferredFrameCB), rhi::BufferUsage::Uniform, true}, nullptr);
        defReady_ = !defGbufPipe_.isNull() && !defGbufDsPipe_.isNull() && !defLightPipe_.isNull() && !defFrameCb_.isNull() &&
                    (!emReady_ || (!defGbufEmPipe_.isNull() && !defGbufEmDsPipe_.isNull()));
      }
      if (!defReady_) debug().report("TOOL-W159", Severity::Warning, "Deferred shading indisponivel (deferred_gbuf/deferred_light nao carregou ou pipeline falhou); usando Forward+");
    }

    static const float fsTri[9] = {-1.f, -1.f, 0.f, 3.f, -1.f, 0.f, -1.f, 3.f, 0.f};
    static const u32 fsIdx[3] = {0, 1, 2};
    fsVb_ = dev.createBuffer({sizeof fsTri, rhi::BufferUsage::Vertex, false}, fsTri);
    fsIb_ = dev.createBuffer({sizeof fsIdx, rhi::BufferUsage::Index, false}, fsIdx);
    ssaoCb_ = dev.createBuffer({sizeof(LightPrism::Ssao::SsaoGPU), rhi::BufferUsage::Uniform, true}, nullptr);
    frameCb_ = dev.createBuffer({sizeof(FrameCB), rhi::BufferUsage::Uniform, true}, nullptr);
    objCb_ = dev.createBuffer({sizeof(ObjectCB), rhi::BufferUsage::Uniform, true}, nullptr);
    shCb_ = dev.createBuffer({sizeof(ShadowCB), rhi::BufferUsage::Uniform, true}, nullptr);
    csmCb_ = dev.createBuffer({sizeof(LightPrism::CsmGPU), rhi::BufferUsage::Uniform, true}, nullptr);
    iblCb_ = dev.createBuffer({sizeof(LightPrism::Ibl::IblGPU), rhi::BufferUsage::Uniform, true}, nullptr);

    {
      const LightPrism::Ibl::BrdfLut& lut = sharedBrdfLut();
      std::vector<u8> px(size_t(lut.size) * lut.size * 4);
      for (size_t t = 0; t < size_t(lut.size) * lut.size; ++t) {
        auto q = [](float v) { return static_cast<u8>(std::lround(std::clamp(v, 0.f, 1.f) * 255.f)); };
        px[t * 4 + 0] = q(lut.ab[t * 2 + 0]); px[t * 4 + 1] = q(lut.ab[t * 2 + 1]); px[t * 4 + 2] = 0; px[t * 4 + 3] = 255;
      }
      brdfTex_ = dev.createTexture({lut.size, lut.size, 1, rhi::Format::RGBA8, false}, px.data());
    }

    pointCb_ = dev.createBuffer({sizeof(PointShadowGPU), rhi::BufferUsage::Uniform, true}, nullptr);
    if (prePipe_.isNull() || ssaoPipe_.isNull() || blurPipe_.isNull() || pointClearPipe_.isNull() || fsVb_.isNull() || fsIb_.isNull() || ssaoCb_.isNull() || pipe_.isNull() || transPipe_.isNull() || shPipe_.isNull() || ptPipe_.isNull() || frameCb_.isNull() || objCb_.isNull() || shCb_.isNull() || csmCb_.isNull() || iblCb_.isNull() || pointCb_.isNull() || sssProfilesBuf_.isNull()) { release(); return false; }
    ensureShadowTargets(1024);
    ensurePointTargets(64);
    resize(w, h);
    return !color_.isNull();
  }

  // Indirect Light Probe: a luz indireta da sonda ativa (SH9 de irradiancia, E/pi, ja com a intensidade da sonda).
  // `weight` (0..1) mistura com o ambiente do ceu: 1 = so a sonda. Desligado, o ambiente volta a ser o da cena.
  void setIndirectProbe(bool on, const LightPrism::Ibl::Sh9& sh, f32 weight) {
    indirectOn_ = on && weight > 0.f;
    indirectSh_ = sh;
    indirectWeight_ = std::clamp(weight, 0.f, 1.f);
  }

  void resize(u32 w, u32 h) {
    if (!dev_) return;
    w_ = std::max(1u, w); h_ = std::max(1u, h);
    const u64 key = (static_cast<u64>(w_) << 32) | h_;
    auto it = targets_.find(key);
    if (it == targets_.end()) {
      Target t;
      t.color = dev_->createTexture({w_, h_, 1, colorFmt_, true}, nullptr);
      t.depth = dev_->createTexture({w_, h_, 1, rhi::Format::D32F, true}, nullptr);
      t.gbuf = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA16F, true}, nullptr);
      t.aoRaw = dev_->createTexture({w_, h_, 1, rhi::Format::R8, true}, nullptr);
      t.ao = dev_->createTexture({w_, h_, 1, rhi::Format::R8, true}, nullptr);
      const u32 hw = std::max(1u, w_ / 2), hh = std::max(1u, h_ / 2);
      t.bloomA = dev_->createTexture({hw, hh, 1, rhi::Format::RGBA16F, true}, nullptr);
      t.bloomB = dev_->createTexture({hw, hh, 1, rhi::Format::RGBA16F, true}, nullptr);
      t.out = dev_->createTexture({w_, h_, 1, colorFmt_, true}, nullptr);
      t.glow = dev_->createTexture({w_, h_, 1, rhi::Format::R11G11B10F, true}, nullptr);
      t.ssr = dev_->createTexture({w_, h_, 1, colorFmt_, true}, nullptr);   // saida do SSR (cor da cena + reflexo)
      it = targets_.emplace(key, t).first;
    }
    it->second.lastUse = frame_;
    color_ = it->second.color; depth_ = it->second.depth; gbuf_ = it->second.gbuf; aoRaw_ = it->second.aoRaw; ao_ = it->second.ao;
    bloomA_ = it->second.bloomA; bloomB_ = it->second.bloomB; outFull_ = it->second.out; glow_ = it->second.glow; ssr_ = it->second.ssr;
    sssMask_ = it->second.sssMask; sssTmp_ = it->second.sssTmp;
    defGbuf0_ = it->second.defGbuf0; defGbuf1_ = it->second.defGbuf1; defGbuf2_ = it->second.defGbuf2; defDepth_ = it->second.defDepth;
    for (auto i = targets_.begin(); i != targets_.end();) {
      const u64 age = frame_ - i->second.lastUse;
      // Os 2 ultimos tamanhos ficam (Scene e Game): recriar os alvos a cada troca de aba custava 17 a 29 ms.
      if ((targets_.size() > 2 && age > 120) || (targets_.size() > 3 && age >= 2)) { destroyTarget(i->second); i = targets_.erase(i); }
      else ++i;
    }
  }

  // reuse = permite cache de sombra por cascata; casterKey = assinatura dos casters SEM a camera (0 = desconhecida);
  // viewId = vista que chama (Scene/Game dividem os alvos de sombra; adiar so na mesma vista).
  bool setLighting(LightRig& rig, const Mat4& view, const Mat4& proj, bool reuse = false, u64 casterKey = 0, int viewId = -1) {
    if (!dev_ || !lp_) return false;
    CpuPassScope cpuLighting(dev_, "cpu:lighting");
    const LightFrame& fr = rig.frame();
    LightPrism::LightingSystem& sys = rig.system();
    if (!sys.UploadToGPU(*lp_, rig.lastView())) { lastError_ = "Light Prism: falha ao enviar as luzes para a GPU"; return false; }
    LightPrism::ClusterCamera cam = LightPrism::MakeClusterCamera(LightRig::toLp(view), LightRig::toLp(proj), w_, h_, cam_zNear_, cam_zFar_);
    // Passa a textura de profundidade da cena para permitir compactacao de clusters ativos via Z-Prepass quando disponivel
    if (!clusters_->Execute(*lp_, sys, rig.lastView(), cam)) { lastError_ = "Light Prism clusters: " + clusters_->LastError(); return false; }

    releaseImports();
    auto imp = [&](LightPrism::IGpuBuffer* b) -> rhi::BufferId {
      if (!b || !b->NativeHandle()) return kNullHandle;
      const rhi::BufferId h = dev_->importBuffer(b->NativeHandle());
      if (!h.isNull()) imports_.push_back(h);
      return h;
    };
    imp_.points = imp(sys.PointLightBuffer());
    imp_.spots = imp(sys.SpotLightBuffer());
    imp_.globals = imp(sys.GlobalsBuffer());
    imp_.sun = imp(sys.SunBuffer());
    imp_.grid = imp(clusters_->GridBuffer());
    imp_.cells = imp(clusters_->LightGridBuffer());
    imp_.indices = imp(clusters_->LightIndexBuffer());
    if (imp_.points.isNull() || imp_.spots.isNull() || imp_.globals.isNull() || imp_.sun.isNull() || imp_.grid.isNull() || imp_.cells.isNull() || imp_.indices.isNull()) {
      lastError_ = "Light Prism: buffers de luz indisponiveis"; return false;
    }

    const bool on = fr.shadows();
    const u32 count = on ? std::min<u32>(fr.csm.gpu.cascadeCount, LightPrism::kMaxCsmCascades) : 0u;
    const int res = on ? std::clamp(static_cast<int>(fr.csm.gpu.shadowMapSize), 128, 4096) : shRes_;
    const bool sameLayout = on && res == static_cast<int>(shW_) && count == shadowCount_;
    shadowOn_ = on; shadowCount_ = count;
    if (on) ensureShadowTargets(static_cast<u32>(res));
    const bool cacheInvalid = !on || !reuse || !sameLayout || !shadowValid_ || !csmKeyValid_ || casterKey == 0 || casterKey != csmCasterKey_;
    if (cacheInvalid) {
      csmCache_.Invalidate();
      csmKeyValid_ = false;
    }
    const u32 csmMask = on ? csmCache_.Update(fr.csm.gpu, false, 4) : 0u;
    LightPrism::CsmGPU csmGpu = fr.csm.gpu;   // copia: cascata reaproveitada precisa subir a matriz com que foi desenhada
    // Cache por cascata via LightPrism::CascadeCache: refaz so quando a matriz (texel snapping), layout ou assinatura de cena/luz muda.
    bool anyRender = false;
    for (u32 k = 0; k < count; ++k) {
      cascadeVp_[k] = toTool(fr.csm.gpu.cascades[k].viewProj);
      const LightPrism::CsmCascadeGPU& now = fr.csm.gpu.cascades[k];
      cascadeRender_[k] = (csmMask & (1u << k)) != 0u;
      if (cascadeRender_[k]) {
        cascadeRendered_[k] = now; anyRender = true;
        cascadeTexel_[k] = now.texelWorldSize;
        ++stats_.shadowCache.csmCascadesRendered;
      } else {
        ++stats_.shadowCache.csmCascadesReused;
        // shader amostra o mapa com a matriz usada para desenha-lo (viewProj/texel/profundidade; splits seguem os novos)
        LightPrism::CsmCascadeGPU& c = csmGpu.cascades[k];
        c.viewProj = cascadeRendered_[k].viewProj; c.texelWorldSize = cascadeRendered_[k].texelWorldSize; c.depthRange = cascadeRendered_[k].depthRange;
      }
    }
    if (on) {
      shadowView_ = viewId;
      csmCasterKey_ = casterKey;
      csmKeyValid_ = reuse && casterKey != 0;
    }
    shadowSkip_ = on && !anyRender;
    dev_->updateBuffer(csmCb_, &csmGpu, sizeof(LightPrism::CsmGPU));

    pointCount_ = std::min<u32>(static_cast<u32>(fr.shadowLights.size()), kMaxPointShadowLights);
    pointOn_ = pointCount_ > 0;
    pointRes_ = std::clamp<u32>(fr.pointShadowResolution, 64u, 1024u);
    if (pointOn_) ensurePointTargets(pointRes_);
    PointShadowGPU pg{};
    pg.count = pointCount_;
    for (u32 i = 0; i < pointCount_; ++i) {
      const ShadowLight& sl = fr.shadowLights[i];
      pointLights_[i] = sl;
      PointShadowLightGPU& L = pg.lights[i];
      L.posType[0] = sl.position.x; L.posType[1] = sl.position.y; L.posType[2] = sl.position.z;
      L.posType[3] = sl.type == LightType::Spot ? 1.f : 0.f;
      pointFaces_[i] = std::min<u32>(sl.faces, kMaxPointShadowFaces);
      L.params[0] = sl.nearZ; L.params[1] = static_cast<f32>(pointFaces_[i]); L.params[2] = static_cast<f32>(pointRes_); L.params[3] = 0.f;
      for (u32 f = 0; f < kMaxPointShadowFaces; ++f) { pointVp_[i][f] = sl.vp[f]; L.vp[f] = sl.vp[f]; }
    }
    dev_->updateBuffer(pointCb_, &pg, sizeof pg);
    // Indirect Light Probe: dentro do volume da sonda, a irradiancia dela substitui (com peso) a do ceu.
    LightPrism::Ibl::Sh9 ambientSh = fr.ambient;
    if (indirectOn_) for (int i = 0; i < 9; ++i) {
      const auto& a = ambientSh.c[i]; const auto& b = indirectSh_.c[i];
      ambientSh.c[i] = LightPrism::Vec3(a.x + (b.x - a.x) * indirectWeight_, a.y + (b.y - a.y) * indirectWeight_, a.z + (b.z - a.z) * indirectWeight_);
    }
    const LightPrism::Ibl::IblGPU ibl = LightPrism::Ibl::MakeIblGPU(ambientSh, 1.0f, 1);
    dev_->updateBuffer(iblCb_, &ibl, sizeof(ibl));

    rtBackend_ = std::clamp(fr.rtBackend, 0, 3);
    rtScale_ = std::clamp(fr.rtScale, 0, 2);
    rtDenoise_ = fr.rtDenoise;
    rtDenoiseStrength_ = std::clamp(fr.rtDenoiseStrength, 0.f, 1.f);
    rtTemporal_ = fr.rtTemporal;
    rtSun_ = fr.rtShadows;   // sombra do sol por raio na GPU (TLAS por quadro em end())
    rtSunSoftness_ = std::max(0.f, fr.rtShadowSoftness);
    rtSunSamples_ = std::clamp<u32>(fr.rtShadowSamples, 1u, 8u);
    rtRefl_ = fr.rtReflections;
    rtReflMaxDist_ = std::max(1.f, fr.rtReflectionDistance);
    rtReflStrength_ = fr.ssrStrength;
    rtReflRoughCutoff_ = fr.ssrRoughCutoff;
    rtReflBlur_ = fr.ssrBlur;
    rtAo_ = fr.rtAo; rtAoRays_ = std::clamp<u32>(fr.rtAoRays, 1u, 32u); rtAoRadius_ = std::max(0.05f, fr.rtAoRadius);
    rtGi_ = fr.rtGi; rtGiRays_ = std::clamp<u32>(fr.rtGiRays, 1u, 16u); rtGiDist_ = std::max(0.5f, fr.rtGiDistance);
    rtLocalShadows_ = fr.rtLocalShadowsGpu;
    if (lazyRt_ && !rtPipesBuilt_ && (rtSun_ || rtRefl_ || rtAo_ || rtGi_ || rtLocalShadows_)) ensureRtPipelines(false);
    rtSunHas_ = fr.hasSun;
    rtSunColor_ = {fr.sun.color.x, fr.sun.color.y, fr.sun.color.z};
    rtSunIntensity_ = fr.sun.intensity;
    rtSkyColor_ = {std::max(0.06f, ambientSh.c[0].x * 0.56f), std::max(0.06f, ambientSh.c[0].y * 0.56f), std::max(0.06f, ambientSh.c[0].z * 0.56f)};
    rtLayerMask_ = fr.rtLayerMask;
    sunTo_ = fr.sunToward; sunMaxDist_ = fr.rtShadowDistance;
    renderPath_ = fr.renderPath;
    partLightValid_ = true;
    partSunHas_ = fr.hasSun;
    {
      const Vec3 st = fr.hasSun ? fr.sunToward : Vec3{0.45f, 0.80f, 0.35f};
      const f32 len = std::sqrt(dot(st, st));
      partSunDir_ = (len > 1e-6f) ? Vec3{st.x / len, st.y / len, st.z / len} : Vec3{0.f, 1.f, 0.f};
    }
    partSunIntensity_ = fr.hasSun ? fr.sun.intensity : 0.f;
    partSunColor_ = {fr.sun.color.x, fr.sun.color.y, fr.sun.color.z};
    partAmbColor_ = {std::max(0.f, ibl.sh[0][0]), std::max(0.f, ibl.sh[0][1]), std::max(0.f, ibl.sh[0][2])};
    rtLightsCpu_.clear();
    if (rtLocalShadows_) {
      for (const auto& pl : fr.points) {
        if (rtLightsCpu_.size() >= 32) break;
        if (pl.intensity <= 0.f || pl.radius <= 0.f) continue;
        RtLocalLight l{};
        l.posRadius[0] = pl.position.x; l.posRadius[1] = pl.position.y; l.posRadius[2] = pl.position.z; l.posRadius[3] = pl.radius;
        l.colorIntensity[0] = pl.color.x; l.colorIntensity[1] = pl.color.y; l.colorIntensity[2] = pl.color.z; l.colorIntensity[3] = pl.intensity;
        rtLightsCpu_.push_back(l);
      }
      for (const auto& sl : fr.spots) {
        if (rtLightsCpu_.size() >= 32) break;
        if (sl.intensity <= 0.f || sl.radius <= 0.f) continue;
        RtLocalLight l{};
        l.posRadius[0] = sl.position.x; l.posRadius[1] = sl.position.y; l.posRadius[2] = sl.position.z; l.posRadius[3] = sl.radius;
        l.colorIntensity[0] = sl.color.x; l.colorIntensity[1] = sl.color.y; l.colorIntensity[2] = sl.color.z; l.colorIntensity[3] = sl.intensity;
        l.dirScale[0] = sl.direction.x; l.dirScale[1] = sl.direction.y; l.dirScale[2] = sl.direction.z; l.dirScale[3] = std::max(1e-4f, sl.spotScale);
        l.spotOffsetPad[0] = sl.spotOffset;
        rtLightsCpu_.push_back(l);
      }
    }
    rtLocalLightCount_ = static_cast<u32>(rtLightsCpu_.size());
    if (rtLightsCpu_.empty()) rtLightsCpu_.push_back(RtLocalLight{});   // garante SRV valido mesmo com 0 luzes locais
    if ((rtRefl_ || rtGi_ || rtAo_ || rtLocalShadows_ || rtSun_) && ensureBuffer(rtLightsBuf_, rtLightsCap_, rtLightsCpu_.size(), sizeof(RtLocalLight))) {
      dev_->updateBuffer(rtLightsBuf_, rtLightsCpu_.data(), rtLightsCpu_.size() * sizeof(RtLocalLight));
    }
    ssrOn_ = fr.ssrOn && ssrReady_;
    if (ssrOn_) {   // parametros do SSR deste quadro (a projecao vem da camera, como no SSAO)
      SsrGPU sg{};
      sg.proj00 = proj.m[0][0]; sg.proj11 = proj.m[1][1];
      sg.invW = 1.f / static_cast<float>(w_); sg.invH = 1.f / static_cast<float>(h_);
      sg.w = w_; sg.h = h_;
      sg.steps = std::clamp<u32>(fr.ssrSteps, 1u, 64u);
      sg.maxDist = fr.ssrMaxDist; sg.thickness = fr.ssrThickness; sg.strength = fr.ssrStrength;
      sg.roughCutoff = fr.ssrRoughCutoff; sg.blur = fr.ssrBlur;
      dev_->updateBuffer(ssrCb_, &sg, sizeof sg);
    }
    ddgiPointCount_ = static_cast<u32>(std::min<size_t>(fr.points.size(), 64u));
    ddgiSpotCount_ = static_cast<u32>(std::min<size_t>(fr.spots.size(), 64u));
    updateVolumetric(fr, view, proj);
    ssaoOn_ = fr.ssaoOn;
    aoMethod_ = std::clamp(fr.aoMethod, 0, 1);
    updateProbeGi(view, proj);
    updateDdgi2(view, proj);
    if (giOn_ || ddgi2On_) rtGi_ = false;   // as sondas ja trazem o ceu e a luz rebatida: somar a GI por raio contaria a mesma luz duas vezes
    // AO por raio so quando nada mais faz AO: GTAO/SSAO ou as sondas ja escurecem os cantos (os mesmos raios seriam pagos duas vezes).
    rtAoSkipped_ = rtAo_ && (ssaoOn_ || giOn_ || ddgi2On_);
    if (rtAoSkipped_) rtAo_ = false;
    if (gtaoActive()) {
      const LightPrism::Gtao::GtaoGPU gg = LightPrism::Gtao::MakeGtaoGPU(fr.gtao, w_, h_, proj.m[0][0], proj.m[1][1]);
      dev_->updateBuffer(gtaoCb_, &gg, sizeof gg);
    } else if (ssaoOn_) {
      float proj4[4][4];
      for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c) proj4[r][c] = proj.m[c][r];
      const LightPrism::Ssao::SsaoGPU sg = LightPrism::Ssao::MakeSsaoGPU(fr.ssao, w_, h_, proj4);
      dev_->updateBuffer(ssaoCb_, &sg, sizeof sg);
    }
    lastError_.clear();
    return true;
  }

  const std::string& lastError() const { return lastError_; }
  bool shadowPassSkipped() const { return shadowSkip_; }
  // Sombra do sol por raio ativa no ultimo quadro (TLAS montado e visibilidade gravada); usado pelo selftest.
  bool sunShadowActive() const { return sunVisActive_; }
  bool rtReflectionsActive() const { return rtReflActive_; }
  struct Ddgi2Settings {
    bool enabled = false;
    bool dualCascade = true;
    bool multiBounce = true;
    int gridPreset = 0;
    f32 intensity = 1.f;
    f32 minAmbient = 0.2f;
    f32 spacingNear = 1.5f;
    f32 spacingFar = 4.5f;
    u32 raysPerProbe = 64;
    u32 budget = 96;
    f32 hysteresis = 0.95f;
    f32 normalBiasScale = 1.f;
    f32 viewBiasScale = 0.8f;
    f32 visSharpness = 50.f;
    f32 contactGi = 0.f;
    Vec3 skyZenith{0.25f, 0.38f, 0.60f};
    Vec3 skyHorizon{0.55f, 0.65f, 0.75f};
    Vec3 skyGround{0.12f, 0.11f, 0.10f};
    Vec3 sunToLight{0.f, 1.f, 0.f};
    Vec3 sunIrradiance{0.f, 0.f, 0.f};
    bool hasSun = false;
    Vec3 focusPos{0.f, 0.f, 0.f};
    bool hasFocusPos = false;
  };
  bool ddgi2Available() const { return ddgi2Ready_; }
  bool ddgi2Active() const { return ddgi2On_; }
  bool ddgi2WarmingUp() const {
    if (!ddgi2Wanted_ || !ddgi2Ready_) return false;
    if (!ddgiCascades_[0].initialized || ddgiCascades_[0].state.DirtyCount() > 0u || ddgiCascades_[0].state.Frame() < 10u) return true;
    if (ddgi2Settings_.dualCascade && (!ddgiCascades_[1].initialized || ddgiCascades_[1].state.DirtyCount() > 0u || ddgiCascades_[1].state.Frame() < 10u)) return true;
    return false;
  }
  void setDdgi2Params(const Ddgi2Settings& s) {
    ddgi2Settings_ = s;
    ddgi2Wanted_ = s.enabled && ddgi2Ready_;
  }
  Vec3 ddgi2NearOrigin() const {
    if (!ddgiCascades_[0].initialized) return {0.f, 0.f, 0.f};
    const auto o = ddgiCascades_[0].state.Origin();
    return {o.x, o.y, o.z};
  }
  f32 ddgi2NearSpacing() const { return ddgiCascades_[0].initialized ? ddgiCascades_[0].state.Desc().spacing : ddgi2Settings_.spacingNear; }
  void ddgi2NearDim(u32& nx, u32& ny, u32& nz) const {
    if (!ddgiCascades_[0].initialized) {
      const int gp = std::clamp(ddgi2Settings_.gridPreset, 0, 2);
      static constexpr u32 kNx[3] = {16u, 24u, 32u};
      static constexpr u32 kNy[3] = {8u,  12u, 12u};
      static constexpr u32 kNz[3] = {16u, 24u, 32u};
      nx = kNx[gp]; ny = kNy[gp]; nz = kNz[gp];
      return;
    }
    const auto& d = ddgiCascades_[0].state.Desc();
    nx = d.nx; ny = d.ny; nz = d.nz;
  }
  // GI por sondas (gi_probes.hpp / DDGI 2.0). `fresh` = grade nova da thread das sondas, ou nullptr para seguir com a ultima. Chamar antes de setLighting.
  bool probeGiAvailable() const { return ddgi2Ready_ || giReady_; }
  bool probeGiActive() const { return ddgi2On_ || giOn_; }
  bool rtGiActive() const { return rtGi_; }
  bool rtAoActive() const { return rtAo_; }               // estado efetivo (apos a regra de AO duplicado)
  bool rtAoSkipped() const { return rtAoSkipped_; }       // RT AO pedido mas desligado por SSAO/GTAO ou GI por sondas
  // RT so na vista que importa (foco): false = esta vista nao traca raios neste quadro (Scene e Game visiveis ao mesmo tempo).
  // Chamar antes de begin(); o padrao e true. rtDispatchCount() conta os dispatches do passe de RT (selftest).
  void setRtViewActive(bool on) { rtViewActive_ = on; }
  u32 rtDispatchCount() const { return rtDispatchCount_; }
  bool gtaoActive() const { return ssaoOn_ && aoMethod_ == 0 && gtaoReady_; }
  bool gtaoAvailable() const { return gtaoReady_; }
  // Desliga o GI so neste quadro, mantendo a grade ja recebida (vista isolada do Mesh Editor; a Scene religa no quadro dela).
  void suspendProbeGi() { giWanted_ = false; ddgi2Wanted_ = false; }
  // `minAmbient` (0..1) = parte do ambiente da cena que fica em qualquer lugar.
  void setProbeGi(bool on, f32 intensity, const GiPublished* fresh, f32 minAmbient = 0.f, const ProbeGiQualityParams& quality = {}) {
    giWanted_ = on && giReady_;
    giIntensity_ = std::clamp(intensity, 0.f, 8.f); giMinAmbient_ = std::clamp(minAmbient, 0.f, 1.f);
    giGrid_.extra[0] = quality.wallMaskStrict;
    giGrid_.extra[1] = quality.visSharpness;
    giGrid_.extra[2] = quality.normalBiasScale;
    giGrid_.extra[3] = quality.viewBiasScale;
    giGrid_.dim[3] = static_cast<u32>(frame_);
    if (!on) { giHas_ = false; return; }   // ao religar, espera uma grade nova: a antiga pode ser de outra cena
    if (!giReady_ || !fresh || fresh->packed.empty()) return;
    const size_t rows = fresh->packed.size() / 4;
    // Storage + dynamic=true (USAGE_DYNAMIC + MAP_DISCARD): evita UpdateBuffer sincrono e barreira D3D12 a cada ~20 ms.
    if (!ensureBuffer(giBuf_, giCap_, rows, 16, rhi::BufferUsage::Storage, true)) { giHas_ = false; return; }
    dev_->updateBuffer(giBuf_, fresh->packed.data(), rows * 16);
    LightPrism::Rt::ProbeGridDesc d; d.spacing = fresh->spacing; d.TightVisibility();   // os mesmos recuos da CPU
    giGrid_.cam[3] = d.surfaceBias; giGrid_.fwd[3] = d.viewBias; giGrid_.params[2] = d.maxVisSigma;
    giGrid_.grid[0] = fresh->origin.x; giGrid_.grid[1] = fresh->origin.y; giGrid_.grid[2] = fresh->origin.z; giGrid_.grid[3] = fresh->spacing;
    giGrid_.dim[0] = fresh->nx; giGrid_.dim[1] = fresh->ny; giGrid_.dim[2] = fresh->nz;
    giHas_ = true;
  }
  // A luz volumetrica roda neste quadro (ha feixe de sol, janela ou luz local); usado pelo selftest.
  bool volumetricActive() const { return volOn_; }
  // ---- RT preguicoso (Q-023) ----
  // Os shaders de RT (DXC SM 6.5: sunvis, rt_refl; mais rt_lightprism) custam segundos na abertura mesmo com o RT desligado.
  // Com setLazyRt(true) (editor) o init nao os cria: o 1o quadro com algum efeito de RT ligado aquece os shaders numa thread
  // (cache em disco do dispositivo) e, quando prontos, os pipelines sao criados aqui (rapido: o shader vem do cache).
  // Ate la as flags *Ready_ ficam falsas e o RT e simplesmente pulado. Padrao: falso (testes criam tudo no init).
  void setLazyRt(bool on) { lazyRt_ = on; }
  bool rtPipelinesBuilt() const { return rtPipesBuilt_; }
  // block=true: espera o aquecimento e cria na hora (testes). block=false: avanca sem bloquear; chamar todo quadro enquanto o RT esta ligado.
  void ensureRtPipelines(bool block) {
    if (!dev_ || rtPipesBuilt_) return;
    if (!rtWarmStarted_) startRtWarm();
    if (rtWarmFut_.valid()) {
      if (!block && rtWarmFut_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
      rtWarmFut_.get();
    }
    buildRtPipelines();
  }
  // Pre-aquece shaders e PSOs de compute/RT em segundo plano antes do Play (nao bloqueia).
  // prepass, gtao, bloom, volumetric, fxaa, ssr, postFx, motion (e depth/copy do FSR4) e fsr1 ja sao compilados em init().
  void warmUpForPlay() {
    if (dev_ && lazyRt_ && !rtPipesBuilt_ && !rtWarmStarted_) startRtWarm();
  }

private:
  // Aquece (compila para o cache) os shaders e PSOs de compute de RT numa thread. Os descs DEVEM ser iguais aos de buildRtPipelines
  // (nome, entrada, estagio, fonte, rayQuery, slots): a chave do cache e o hash disso. Sem cache o aquecimento nao serve: nao lanca.
  void startRtWarm() {
    rtWarmStarted_ = true;
    const rhi::RenderCapabilities caps = dev_->capabilities();
    const bool gl = dev_->backend() == rhi::Backend::GLES;
    // Sem cache em disco (DILIGENT_NO_ARCHIVER), D3D12 e Vulkan ainda aquecem os shaders no cache em memoria da RHI fora da thread principal.
    if (!caps.supportsPersistentPsoCache && dev_->backend() != rhi::Backend::D3D12 && dev_->backend() != rhi::Backend::Vulkan) return;
    struct WarmEntry { rhi::ShaderDesc sd; rhi::PipelineDesc pd; bool isCompute = false; };
    std::vector<WarmEntry> v;
    auto addShader = [&](const char* file, rhi::ShaderStage st, const char* entry, const char* name, bool rq) {
      std::string src;
      if (!loadHlsl(hlslDir_, file, src)) return;
      WarmEntry e; e.sd.stage = st; e.sd.entry = entry; e.sd.name = name; e.sd.source = std::move(src); e.sd.rayQuery = rq;
      v.push_back(std::move(e));
    };
    auto addCompute = [&](const char* file, const char* entry, const char* name, bool rq, rhi::PipelineDesc pd) {
      std::string src;
      if (!loadHlsl(hlslDir_, file, src)) return;
      WarmEntry e; e.sd.stage = rhi::ShaderStage::Compute; e.sd.entry = entry; e.sd.name = name; e.sd.source = std::move(src); e.sd.rayQuery = rq;
      e.pd = std::move(pd); e.isCompute = true;
      v.push_back(std::move(e));
    };
    if ((dev_->backend() == rhi::Backend::D3D12 || dev_->backend() == rhi::Backend::Vulkan) && caps.supportsCompute && caps.supportsRayTracing) {
      {
        rhi::PipelineDesc svp; svp.name = "sunvis";
        svp.uniformNames = {"SunCB"}; svp.textureNames = {"GBuf"}; svp.storageRWNames = {"SunVis"}; svp.accelNames = {"SunTlas"};
        addCompute("sunvis.hlsl", "SunVisCS", "sunvis.cs", true, std::move(svp));
      }
      addShader("sunvis_copy.hlsl", rhi::ShaderStage::Pixel, "SunVisCopyPS", "sunvis.copy.ps", false);
      {
        rhi::PipelineDesc rrp; rrp.name = "rt_refl";
        rrp.uniformNames = {"RtReflCB"}; rrp.textureNames = {"GBuf", "Src"}; rrp.storageNames = {"RtInst", "RtLights", "LpEm"};
        rrp.storageRWNames = {"RtReflOut"}; rrp.accelNames = {"SceneTlas"};
        addCompute("rt_refl.hlsl", "RtReflCS", "rt_refl.cs", true, std::move(rrp));
      }
    }
    if (!gl && caps.supportsCompute) {
      {
        rhi::PipelineDesc lpp; lpp.name = "rt_lightprism";
        lpp.uniformNames = {"RtReflCB"}; lpp.textureNames = {"GBuf", "Src"};
        lpp.storageNames = {"BvhNodes", "BvhVerts", "BvhTriMat", "RtLights", "LpEm", "TlasNodes", "BvhInst"};
        lpp.storageRWNames = {"RtReflOut"};
        addCompute("rt_lightprism.hlsl", "RtLightPrismCS", "rt_lightprism.cs", false, std::move(lpp));
      }
      addShader("rt_refl_comp.hlsl", rhi::ShaderStage::Pixel, "RtReflCompPS", "rt_refl_comp.ps", false);
    }
    if (v.empty()) return;
    rhi::IDevice* d = dev_;
    const bool saveDiskCache = caps.supportsPersistentPsoCache;
    rtWarmFut_ = std::async(std::launch::async, [d, saveDiskCache, v = std::move(v)]() {
      bool any = false;
      for (const WarmEntry& e : v) {
        if (e.isCompute) any = d->precompileComputePipeline(e.sd, e.pd) || any;
        else any = d->precompileShader(e.sd) || any;
      }
      if (any && saveDiskCache) d->saveShaderCache();
    });
  }
  // Cria shaders e pipelines de RT (sunvis, rt_refl, Light Prism RT). Chamado uma vez: no init (modo normal) ou pelo ensureRtPipelines.
  void buildRtPipelines() {
    rtPipesBuilt_ = true;
    rhi::IDevice& dev = *dev_;
    const std::string& hlslDir = hlslDir_;
    const bool gl = dev.backend() == rhi::Backend::GLES;
    // Visibilidade do sol por raio (sunvis.hlsl, passo 3). So D3D12: o RayQuery precisa do DXC, e no Vulkan o Diligent compila HLSL
    // com glslang, que nao aceita RaytracingAccelerationStructure (falha de compilacao medida no selftest). Sem ele fica desligada.
    sunVisReady_ = false;
    // Ray query (sombra do sol) compila com DXC em D3D12 e Vulkan (SPIR-V); o glslang nao aceita RaytracingAccelerationStructure.
    if ((dev.backend() == rhi::Backend::D3D12 || dev.backend() == rhi::Backend::Vulkan) && dev.supportsCompute() && dev.supportsRayTracing()) {
      std::string svSrc;
      if (loadHlsl(hlslDir, "sunvis.hlsl", svSrc)) {
        rhi::ShaderDesc sv; sv.stage = rhi::ShaderStage::Compute; sv.entry = "SunVisCS"; sv.name = "sunvis.cs"; sv.source = svSrc;
        sv.rayQuery = true;   // RayQuery exige SM 6.5 (DXC)
        sunVisCs_ = dev.createShader(sv);
        if (!sunVisCs_.isNull()) {
          rhi::PipelineDesc svp; svp.cs = sunVisCs_; svp.name = "sunvis";
          svp.uniformNames = {"SunCB"}; svp.textureNames = {"GBuf"}; svp.storageRWNames = {"SunVis"}; svp.accelNames = {"SunTlas"};
          sunVisPipe_ = dev.createPipeline(svp);
        }
        sunVisCb_ = dev.createBuffer({sizeof(SunVisCB), rhi::BufferUsage::Uniform, true}, nullptr);
        // Passo de copia: buffer -> textura R32F (SunVisMap no pbr). Tela cheia com o VS do SSAO.
        std::string cpSrc;   // copia em arquivo proprio (sunvis_copy.hlsl): o PS nao carrega os recursos da compute
        if (loadHlsl(hlslDir, "sunvis_copy.hlsl", cpSrc)) {
          rhi::ShaderDesc cps; cps.stage = rhi::ShaderStage::Pixel; cps.entry = "SunVisCopyPS"; cps.name = "sunvis.copy.ps"; cps.source = cpSrc;
          sunVisCopyPs_ = dev.createShader(cps);
        }
        if (!sunVisCopyPs_.isNull()) {
          rhi::PipelineDesc cpd; cpd.vs = fsVs_; cpd.ps = sunVisCopyPs_; cpd.name = "sunvis_copy";
          cpd.layout = {{3, 0}}; cpd.vertexStride = 12; cpd.depth = rhi::Format::None;
          cpd.uniformNames = {"SunCB"}; cpd.textureNames = {"GBuf"}; cpd.storageNames = {"SunVisSrc"}; cpd.color = rhi::Format::R8; cpd.cull = rhi::CullMode::None;
          sunVisCopyPipe_ = dev.createPipeline(cpd);
        }
      }
      sunVisReady_ = !sunVisCs_.isNull() && !sunVisPipe_.isNull() && !sunVisCb_.isNull() && !sunVisCopyPipe_.isNull();
      if (!sunVisReady_) debug().report("TOOL-W152", Severity::Warning, "sombra do sol por raio indisponivel (sunvis.hlsl nao carregou ou o pipeline falhou)");

      // Reflexos/GI/AO/Sombras Locais por raio na GPU (rt_refl.hlsl + rt_refl_comp.hlsl): DXC SM 6.5 para D3D12 e Vulkan.
      rtReflReady_ = false;
      std::string rrSrc;
      if (loadHlsl(hlslDir, "rt_refl.hlsl", rrSrc)) {
        rhi::ShaderDesc rrs; rrs.stage = rhi::ShaderStage::Compute; rrs.entry = "RtReflCS"; rrs.name = "rt_refl.cs"; rrs.source = rrSrc;
        rrs.rayQuery = true;
        rtReflCs_ = dev.createShader(rrs);
        if (!rtReflCs_.isNull()) {
          rhi::PipelineDesc rrp; rrp.cs = rtReflCs_; rrp.name = "rt_refl";
          rrp.uniformNames = {"RtReflCB"}; rrp.textureNames = {"GBuf", "Src"}; rrp.storageNames = {"RtInst", "RtLights", "LpEm"};
          rrp.storageRWNames = {"RtReflOut"}; rrp.accelNames = {"SceneTlas"};
          rtReflPipe_ = dev.createPipeline(rrp);
        }
        rtReflCb_ = dev.createBuffer({sizeof(RtReflCB), rhi::BufferUsage::Uniform, true}, nullptr);
        std::string rrcSrc;
        if (loadHlsl(hlslDir, "rt_refl_comp.hlsl", rrcSrc)) {
          rhi::ShaderDesc rrc; rrc.stage = rhi::ShaderStage::Pixel; rrc.entry = "RtReflCompPS"; rrc.name = "rt_refl_comp.ps"; rrc.source = rrcSrc;
          rtReflCompPs_ = dev.createShader(rrc);
        }
        if (!rtReflCompPs_.isNull()) {
          rhi::PipelineDesc rcpd; rcpd.vs = fsVs_; rcpd.ps = rtReflCompPs_; rcpd.name = "rt_refl_comp";
          rcpd.layout = {{3, 0}}; rcpd.vertexStride = 12; rcpd.depth = rhi::Format::None;
          rcpd.uniformNames = {"RtReflCB"}; rcpd.textureNames = {"Src", "GBuf"}; rcpd.storageNames = {"RtReflSrc"};
          rcpd.color = colorFmt_; rcpd.cull = rhi::CullMode::None;
          rtReflCompPipe_ = dev.createPipeline(rcpd);
        }
      }
      rtReflReady_ = !rtReflCs_.isNull() && !rtReflPipe_.isNull() && !rtReflCb_.isNull() && !rtReflCompPipe_.isNull();
      if (!rtReflReady_) debug().report("TOOL-W153", Severity::Warning, "reflexos por raio na GPU indisponiveis (rt_refl.hlsl nao carregou ou o pipeline falhou)");
    }

    // Light Prism GPU BVH (rt_lightprism.hlsl): compute padrao SEM DXR/RayQuery. Funciona em D3D12, Vulkan e D3D11.
    lpRtReady_ = false;
    if (!gl && dev.supportsCompute()) {
      std::string lpSrc;
      if (loadHlsl(hlslDir, "rt_lightprism.hlsl", lpSrc)) {
        rhi::ShaderDesc lps; lps.stage = rhi::ShaderStage::Compute; lps.entry = "RtLightPrismCS"; lps.name = "rt_lightprism.cs"; lps.source = lpSrc;
        lpRtCs_ = dev.createShader(lps);
        if (!lpRtCs_.isNull()) {
          rhi::PipelineDesc lpp; lpp.cs = lpRtCs_; lpp.name = "rt_lightprism";
          lpp.uniformNames = {"RtReflCB"}; lpp.textureNames = {"GBuf", "Src"};
          lpp.storageNames = {"BvhNodes", "BvhVerts", "BvhTriMat", "RtLights", "LpEm", "TlasNodes", "BvhInst"};
          lpp.storageRWNames = {"RtReflOut"};
          lpRtPipe_ = dev.createPipeline(lpp);
        }
        if (rtReflCb_.isNull()) rtReflCb_ = dev.createBuffer({sizeof(RtReflCB), rhi::BufferUsage::Uniform, true}, nullptr);
        if (rtReflCompPipe_.isNull()) {
          std::string rrcSrc;
          if (loadHlsl(hlslDir, "rt_refl_comp.hlsl", rrcSrc)) {
            rhi::ShaderDesc rrc; rrc.stage = rhi::ShaderStage::Pixel; rrc.entry = "RtReflCompPS"; rrc.name = "rt_refl_comp.ps"; rrc.source = rrcSrc;
            rtReflCompPs_ = dev.createShader(rrc);
          }
          if (!rtReflCompPs_.isNull()) {
            rhi::PipelineDesc rcpd; rcpd.vs = fsVs_; rcpd.ps = rtReflCompPs_; rcpd.name = "rt_refl_comp";
            rcpd.layout = {{3, 0}}; rcpd.vertexStride = 12; rcpd.depth = rhi::Format::None;
            rcpd.uniformNames = {"RtReflCB"}; rcpd.textureNames = {"Src", "GBuf"}; rcpd.storageNames = {"RtReflSrc"};
            rcpd.color = colorFmt_; rcpd.cull = rhi::CullMode::None;
            rtReflCompPipe_ = dev.createPipeline(rcpd);
          }
        }
      }
      lpRtReady_ = !lpRtCs_.isNull() && !lpRtPipe_.isNull() && !rtReflCb_.isNull() && !rtReflCompPipe_.isNull();
      if (!lpRtReady_) debug().report("TOOL-W154", Severity::Warning, "Light Prism RT na GPU indisponivel (rt_lightprism.hlsl nao carregou ou o pipeline falhou)");
    }

    dev.saveShaderCache();   // compilacoes novas (primeira vez que o RT liga) vao para o disco
  }
public:
  bool rtReflectionsReady() const { return rtReflReady_; }
  bool rtLightPrismReady() const { return lpRtReady_; }
  bool rtLightPrismActive() const { return lpRtActive_; }

  // Envia os emissores de GI para a GPU (caminho DXR sem construir a BVH completa do Light Prism).
  void setLightPrismEmitters(std::vector<RtEmTri> em, u64 sig) {
    if (!dev_) return;
    if (lpEmValid_ && lpEmSig_ == sig) return;
    uploadEmitters(em, sig);
  }

  // Envia o FlatBvh da Light Prism para a GPU (so reenvia quando `sig` muda: custo 0 em cena estatica).
  // `prepVerts4` (opcional): os mesmos vertices ja em xyz0, prontos de um job em segundo plano (evita a conversao na thread principal).
  void setLightPrismBvh(const LightPrism::Rt::FlatBvh& flat, const std::vector<RtInstInfo>& triMats, u64 sig, const std::vector<f32>* prepVerts4 = nullptr) {
    if (!dev_ || !lpRtReady_) { lpBvhValid_ = false; return; }
    if (flat.Empty() || flat.verts.size() < 9 || triMats.empty()) { lpBvhValid_ = false; lpBvhSig_ = 0; return; }
    if (lpBvhValid_ && !lpTwoLevel_ && lpBvhSig_ == sig) return;
    const size_t nVerts = flat.verts.size() / 3;
    std::vector<f32> verts4Own;
    if (!(prepVerts4 && prepVerts4->size() == nVerts * 4)) {
      verts4Own.assign(nVerts * 4, 0.f);
      for (size_t i = 0; i < nVerts; ++i) {
        verts4Own[i * 4 + 0] = flat.verts[i * 3 + 0];
        verts4Own[i * 4 + 1] = flat.verts[i * 3 + 1];
        verts4Own[i * 4 + 2] = flat.verts[i * 3 + 2];
      }
    }
    const std::vector<f32>& verts4 = verts4Own.empty() ? *prepVerts4 : verts4Own;
    const u32 capN0 = lpBvhNodesCap_, capV0 = lpBvhVertsCap_, capM0 = lpBvhMatsCap_;
    const bool okN = ensureBuffer(lpBvhNodes_, lpBvhNodesCap_, flat.nodes.size(), sizeof(LightPrism::Rt::BvhNode));
    const bool okV = ensureBuffer(lpBvhVerts_, lpBvhVertsCap_, nVerts, sizeof(f32) * 4);
    const bool okM = ensureBuffer(lpBvhMats_, lpBvhMatsCap_, triMats.size(), sizeof(RtInstInfo));
    // Caminho plano = TLAS de uma folha + uma instancia identidade com material por triangulo: o shader e um so.
    LightPrism::Rt::BvhNode wrapNode{};
    for (int c = 0; c < 3; ++c) { wrapNode.bmin[c] = flat.nodes[0].bmin[c]; wrapNode.bmax[c] = flat.nodes[0].bmax[c]; }
    wrapNode.count = 1u;
    LightPrism::Rt::TlInst wrapInst{};
    wrapInst.w2o[0] = wrapInst.w2o[5] = wrapInst.w2o[10] = 1.f;
    wrapInst.flags = LightPrism::Rt::kTlPerTri;
    const bool okW = ensureBuffer(lpTlasNodes_, lpTlasCap_, 1, sizeof(LightPrism::Rt::BvhNode)) && ensureBuffer(lpInst_, lpInstCap_, 1, sizeof(LightPrism::Rt::TlInst));
    if (okN && okV && okM && okW) {
      // Veio do modo de dois niveis: o conteudo dos buffers e de outro formato, entao reenvia tudo (o espelho tambem e outro).
      const bool fromTwoLevel = lpTwoLevel_;
      lpTwoLevel_ = false;
      // Buffer recriado = envio inteiro; senao so os blocos que mudaram (ver uploadChanged).
      uploadChanged(lpBvhNodes_, lpMirrorNodes_, flat.nodes.data(), flat.nodes.size() * sizeof(LightPrism::Rt::BvhNode), fromTwoLevel || capN0 != lpBvhNodesCap_);
      uploadChanged(lpBvhVerts_, lpMirrorVerts_, verts4.data(), verts4.size() * sizeof(f32), fromTwoLevel || capV0 != lpBvhVertsCap_);
      uploadChanged(lpBvhMats_, lpMirrorMats_, triMats.data(), triMats.size() * sizeof(RtInstInfo), fromTwoLevel || capM0 != lpBvhMatsCap_);
      dev_->updateBuffer(lpTlasNodes_, &wrapNode, sizeof wrapNode);   // 32 e 96 bytes por envio: mais barato que comparar
      dev_->updateBuffer(lpInst_, &wrapInst, sizeof wrapInst);
      lpMirrorTlas_.clear(); lpMirrorInst_.clear();
      lpBvhValid_ = true; lpBvhSig_ = sig; lpTlasCount_ = 1u;
      // Lista de emissores (triangulos com emissao) na mesma ordem das folhas: alimenta a amostragem direta de luz do GI.
      std::vector<RtEmTri> em;
      const size_t nTris = std::min(triMats.size(), flat.verts.size() / 9);
      for (size_t k = 0; k < nTris; ++k) {
        const RtInstInfo& m = triMats[k];
        if (m.emissiveMetal[0] + m.emissiveMetal[1] + m.emissiveMetal[2] <= 0.f) continue;
        const f32* p = &flat.verts[k * 9];
        RtEmTri t{};
        for (int c = 0; c < 3; ++c) { t.v0[c] = p[c]; t.e1[c] = p[3 + c] - p[c]; t.e2[c] = p[6 + c] - p[c]; t.emis[c] = m.emissiveMetal[c]; }
        em.push_back(t);
      }
      uploadEmitters(em, sig);
    } else {
      lpBvhValid_ = false; lpBvhSig_ = 0; lpTlasCount_ = 0u;
    }
  }
  // BVH de dois niveis (TLAS por instancia + BLAS por malha, ver LightPrism/Rt/TwoLevel.hpp). A BLAS (nos e triangulos, concatenadas)
  // so sobe quando `blasGen` muda e so do primeiro elemento sujo ate o fim; TLAS e instancias (pequenos) sobem so nos blocos que mudaram.
  // O material vem da instancia: `BvhTriMat` fica como um buffer de 1 elemento (o shader exige o slot ligado).
  struct LpTwoLevelUpload {
    const LightPrism::Rt::BvhNode* blasNodes = nullptr; size_t blasNodeCount = 0;
    const f32* blasVerts4 = nullptr; size_t blasTriCount = 0;       // 12 floats por triangulo (3 x xyz0)
    u64 blasGen = 0; size_t blasDirtyNode = 0, blasDirtyTri = 0;    // a partir de onde mudou (so vale com blasGen novo)
    const LightPrism::Rt::BvhNode* tlasNodes = nullptr; size_t tlasNodeCount = 0;
    const LightPrism::Rt::TlInst* inst = nullptr; size_t instCount = 0;
  };
  bool setLightPrismTwoLevel(const LpTwoLevelUpload& up, u64 sig) {
    if (!dev_ || (!lpRtReady_ && !ddgi2Ready_)) { lpBvhValid_ = false; lpTlasCount_ = 0u; return false; }
    if (up.blasNodeCount == 0 || up.blasTriCount == 0 || up.tlasNodeCount == 0 || up.instCount == 0) { lpBvhValid_ = false; lpBvhSig_ = 0; lpTlasCount_ = 0u; return false; }
    if (lpBvhValid_ && lpTwoLevel_ && lpBvhSig_ == sig) return true;
    const u32 capN0 = lpBvhNodesCap_, capV0 = lpBvhVertsCap_, capM0 = lpBvhMatsCap_, capT0 = lpTlasCap_, capI0 = lpInstCap_;
    const bool ok = ensureBuffer(lpBvhNodes_, lpBvhNodesCap_, up.blasNodeCount, sizeof(LightPrism::Rt::BvhNode)) &&
                    ensureBuffer(lpBvhVerts_, lpBvhVertsCap_, up.blasTriCount * 3u, sizeof(f32) * 4) &&
                    ensureBuffer(lpBvhMats_, lpBvhMatsCap_, 1, sizeof(RtInstInfo)) &&
                    ensureBuffer(lpTlasNodes_, lpTlasCap_, up.tlasNodeCount, sizeof(LightPrism::Rt::BvhNode)) &&
                    ensureBuffer(lpInst_, lpInstCap_, up.instCount, sizeof(LightPrism::Rt::TlInst));
    if (!ok) { lpBvhValid_ = false; lpBvhSig_ = 0; lpTlasCount_ = 0u; return false; }
    const bool freshMode = !lpTwoLevel_ || !lpBvhValid_;   // veio do plano (ou do nada): o conteudo dos buffers e de outro formato
    if (freshMode || capM0 != lpBvhMatsCap_) {
      const RtInstInfo zero{};
      dev_->updateBuffer(lpBvhMats_, &zero, sizeof zero);
    }
    constexpr size_t kNodeB = sizeof(LightPrism::Rt::BvhNode), kTriB = sizeof(f32) * 12;
    const bool blasFull = freshMode || capN0 != lpBvhNodesCap_ || capV0 != lpBvhVertsCap_;
    if (blasFull) {
      dev_->updateBuffer(lpBvhNodes_, up.blasNodes, up.blasNodeCount * kNodeB);
      dev_->updateBuffer(lpBvhVerts_, up.blasVerts4, up.blasTriCount * kTriB);
    } else if (up.blasGen != lpBlasGen_) {
      if (up.blasDirtyNode < up.blasNodeCount) dev_->updateBufferRange(lpBvhNodes_, up.blasDirtyNode * kNodeB, up.blasNodes + up.blasDirtyNode, (up.blasNodeCount - up.blasDirtyNode) * kNodeB);
      if (up.blasDirtyTri < up.blasTriCount) dev_->updateBufferRange(lpBvhVerts_, up.blasDirtyTri * kTriB, up.blasVerts4 + up.blasDirtyTri * 12, (up.blasTriCount - up.blasDirtyTri) * kTriB);
    }
    lpBlasGen_ = up.blasGen;
    if (freshMode) { lpMirrorNodes_.clear(); lpMirrorNodes_.shrink_to_fit(); lpMirrorVerts_.clear(); lpMirrorVerts_.shrink_to_fit(); lpMirrorMats_.clear(); }
    // Buffer recriado ou vindo do modo plano = envio inteiro; senao so os blocos de 64 KB diferentes do ultimo envio.
    uploadChanged(lpTlasNodes_, lpMirrorTlas_, up.tlasNodes, up.tlasNodeCount * kNodeB, freshMode || capT0 != lpTlasCap_);
    uploadChanged(lpInst_, lpMirrorInst_, up.inst, up.instCount * sizeof(LightPrism::Rt::TlInst), freshMode || capI0 != lpInstCap_);
    lpTwoLevel_ = true; lpBvhValid_ = true; lpBvhSig_ = sig; lpTlasCount_ = static_cast<u32>(up.tlasNodeCount);
    return true;
  }
  bool lightPrismTwoLevel() const { return lpTwoLevel_ && lpBvhValid_; }
  bool shadowsActive() const { return shadowOn_; }
  // Testes e depuracao do GI do Light Prism: numero de triangulos emissores enviados e chave da amostragem direta.
  u32 lpEmitterCount() const { return lpEmCount_; }
  bool rtGiDirectLight() const { return rtGiDirect_; }
  // Verdadeiro quando o ultimo passe DXR ligou a amostragem direta de emissor no GI (lista de emissores enviada).
  bool rtDxrDirectEmitters() const { return rtDxrNee_; }
  void setRtGiDirectLight(bool on) { rtGiDirect_ = on; }

  void begin(const Camera& cam, Vec3 clear = {0.02f, 0.025f, 0.035f}, f32 clearAlpha = 1.f) {
    if (!dev_) return;
    ++frame_;
    cam_ = cam; clear_ = clear; clearAlpha_ = clearAlpha;
    cam_zNear_ = cam.nearZ; cam_zFar_ = cam.farZ;
    // FSR 4: so com upscaler nativo pronto, usuario com FSR ligado e render menor que a saida. Fora disso o jitter e sempre zero.
    fsr4Use_ = fsr4Wanted_ && fsr4_.dispatch && !fsr4Failed_ && fsrWant_ && (fsrOutW_ != w_ || fsrOutH_ != h_) && mvReady_ &&
               !mvDepthPipe_.isNull() && !mvCopyPipe_.isNull() && !gbuf_.isNull() && !cam.ortho;
    cam_.jitterX = cam_.jitterY = 0.f; fsr4JitPx_[0] = fsr4JitPx_[1] = 0.f;
    if (fsr4Use_) {
      const int vi = mvView_;
      int phases = fsr4_.phaseCount ? fsr4_.phaseCount(w_, fsrOutW_) : 0;
      if (phases <= 0) phases = render::fsrJitterPhaseCount(w_, fsrOutW_);
      fsr4Idx_[vi] = (fsr4Idx_[vi] + 1) % phases;
      render::fsrJitterPixels(fsr4Idx_[vi], phases, fsr4JitPx_[0], fsr4JitPx_[1]);
      render::jitterPixelsToNdc(fsr4JitPx_[0], fsr4JitPx_[1], w_, h_, cam_.jitterX, cam_.jitterY);
      const auto now = std::chrono::steady_clock::now();   // tempo desde o ultimo quadro DESTA vista (limitado: pausa/depurador nao pode virar passo gigante)
      fsr4Dt_ = fsr4T_[vi].time_since_epoch().count() == 0 ? 16.6f : std::clamp(std::chrono::duration<f32, std::milli>(now - fsr4T_[vi]).count(), 0.1f, 100.f);
      fsr4T_[vi] = now;
    }
    // Chave dos draws da CPU so com consumidor de velocidade (rtTemporalWanted vem do quadro anterior: setLighting roda depois de begin).
    mvKeyOn_ = (mvWanted_ || fsr4Use_ || rtTemporalWanted()) && mvReady_ && !cam.ortho;
    mvKey_ = 0; mvKeyOrd_ = 0;
    draws_.clear(); tdraws_.clear(); pdraws_.clear(); mirrors_.clear(); sssMaskDraws_.clear(); anyPhysicalSss_ = false; shadowOn_ = false; shadowSkip_ = false; open_ = true;
    skyWanted_ = false;   // o skybox vale por quadro (drawSkybox)
    stats_ = {};
    stats_.valid = true;
    if ((frame_ & 63) == 0) for (auto it = meshes_.begin(); it != meshes_.end();) {
      if (frame_ - it->second.lastUse > 1800) {
        freeMesh(it->second);
        it = meshes_.erase(it);
      } else ++it;
    }
  }

  void drawDynamic(u32 slot, const Mesh& m, const Mat4& world, const Material& mat) {
    if (!open_ || m.idx.empty()) return;
    GpuMesh& g = dynamicSlot(slot, m);
    if (g.index.isNull()) return;
    addDraw(makeDraw(&g, world, mat));
  }

  // Pede o desenho de um lote de particulas neste quadro (entre begin() e end()). Sem pipelines de particulas (OpenGL, shader
  // ausente) ou com o passe desligado (setParticlesEnabled), o pedido e ignorado.
  void drawParticles(const ParticleDraw& d) {
    if (!open_ || !partReady_ || !partEnabled_ || !d.quads || d.count == 0) return;
    pdraws_.push_back(d);
  }
  // Liga/desliga o passe de particulas (medicao A/B). Ligado por padrao.
  void setParticlesEnabled(bool on) { partEnabled_ = on; }
  bool particlesAvailable() const { return partReady_; }

  // ---- Skybox de 6 imagens na GPU ----
  // Pede o skybox no proximo end() (vale so para esse quadro: begin() limpa o pedido). Devolve false se o passe nao
  // existe neste backend: nesse caso o chamador aplica o skybox da CPU na imagem lida. Cameras ortograficas: nao chame.
  bool drawSkybox(const SkyboxDraw& s) {
    if (!open_ || !skyReady_) return false;
    sky_ = s; skyWanted_ = true;
    return true;
  }
  bool skyboxAvailable() const { return skyReady_; }
  // Particulas desenhadas no ultimo quadro (soma dos lotes).
  u32 particlesDrawn() const { return partDrawn_; }

  void draw(const Mesh& m, const Mat4& world, const Material& mat) {
    if (!open_) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    addDraw(makeDraw(&g, world, mat));
  }

  // Registra uma malha para o passe de mascara do SSS fisico (Burley separavel em espaco de tela).
  void drawSssMask(const Mesh& m, const Mat4& world, Vec3 scatterColor, f32 radius, bool doubleSided = false) {
    if (!open_ || m.idx.empty()) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    sssMaskDraws_.push_back({&g, world, scatterColor, radius, doubleSided});
  }

  // Espelho planar (docs/planos/54): desenha o objeto como draw() e, se `s.on`, marca a superficie plana para receber a
  // imagem refletida neste quadro. O plano sai da matriz de mundo (normal = eixo Y local); o objeto deve ser um plano.
  // Sem pipeline do espelho (OpenGL sem o GLSL, falha de compilacao) o pedido vira um draw() comum.
  void drawMirror(const Mesh& m, const Mat4& world, const Material& mat, const render::mirror::Settings& s) {
    if (!open_) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    const u32 drawIdx = mat.transparent() ? ~0u : static_cast<u32>(draws_.size());
    addDraw(makeDraw(&g, world, mat));
    if (s.on && mirrorReady_ && mirrors_.size() < kMaxMirrors) mirrors_.push_back({&g, world, s, drawIdx});
  }

  // Varias instancias da mesma malha de uma vez (lote). A malha e a textura sao resolvidas uma vez; cada instancia
  // recebe a sua matriz (worlds), a sua cor (albedo) e, se emissive nao for nullptr, a sua emissao. O resto do material
  // vem de `base`. Mesmo resultado de chamar draw() para cada instancia, com menos trabalho por instancia.
  // Consome um DrawBatch SoA de tool::particles_ecs como instancias 3D (Cube/Sphere/malha customizada) via drawMany,
  // reaproveitando buffers temporarios e aplicando alongamento vertical quando Stretch > 0.
  void drawParticleEcsMeshes(const particles_ecs::DrawBatch& b, const Mesh& shape, const Material& base,
                             bool lit, bool bloom, f32 emissiveGain, std::size_t maxCount = 65536) {
    if (!open_ || b.count == 0) return;
    const std::size_t n = std::min<std::size_t>(b.count, maxCount);
    ecsPartWorlds_.resize(n);
    ecsPartAlbedo_.resize(n);
    ecsPartEmissive_.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
      Mat4 w{};
      const f32 sz = b.size[i];
      const f32 sy = b.stretch ? std::max(sz, sz + b.stretch[i]) : sz;
      w.m[0][0] = sz; w.m[1][1] = sy; w.m[2][2] = sz;
      w.m[3][0] = b.px[i]; w.m[3][1] = b.py[i]; w.m[3][2] = b.pz[i];
      ecsPartWorlds_[i] = w;
      const u32 col = b.color[i];
      const Vec3 alb{static_cast<f32>(col & 0xffu) / 255.f,
                     static_cast<f32>((col >> 8) & 0xffu) / 255.f,
                     static_cast<f32>((col >> 16) & 0xffu) / 255.f};
      ecsPartAlbedo_[i] = alb;
      if (!lit) ecsPartEmissive_[i] = alb;
      else if (bloom) ecsPartEmissive_[i] = {alb.x * emissiveGain, alb.y * emissiveGain, alb.z * emissiveGain};
      else ecsPartEmissive_[i] = {0.f, 0.f, 0.f};
    }
    drawMany(shape, ecsPartWorlds_.data(), ecsPartAlbedo_.data(), ecsPartEmissive_.data(), n, base);
  }

  void drawMany(const Mesh& m, const Mat4* worlds, const Vec3* albedo, const Vec3* emissive, std::size_t n, const Material& base) {
    if (!open_ || n == 0) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    const Draw tmpl = makeDraw(&g, Mat4{}, base);
    std::vector<Draw>& q = base.transparent() ? tdraws_ : draws_;
    q.reserve(q.size() + n);
    for (std::size_t i = 0; i < n; ++i) {
      Draw d = tmpl;
      d.world = worlds[i];
      d.mat.albedo = albedo[i];
      if (emissive) d.mat.emissive = emissive[i];
      q.push_back(std::move(d));
    }
  }

  // Objeto do Entity Manager que projeta sombra: entra SO nas listas de sombra (CSM e pontual). O desenho opaco e o prepasso dele
  // saem do Entity Manager (EM3 move a sombra tambem). Mesmo resultado de draw() para a sombra.
  void drawShadowOnly(const Mesh& m, const Mat4& world, const Material& mat) {
    if (!open_ || !mat.castShadow) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    Draw d = makeDraw(&g, world, mat);
    d.shadowOnly = true;
    addDraw(std::move(d));
  }

  // ---------------------------------------------------------------------------------------------------------------
  // Entity Manager (docs/planos/40, EM2): o EntityManager e dono das instancias opacas; a copia na GPU e persistente (so o que mudou
  // sobe) e o culling por frustum + tamanho + LOD roda em compute, com draw indireto por (grupo, LOD) no prepasso e no opaco.
  // Valido em Vulkan/D3D12 (precisa de compute + indirect); no OpenGL e sem suporte entityManagerSupported() e falso.
  // Sombras, emissao, transparencia e o destaque de selecao seguem pelo caminho da CPU (draw/drawShadowOnly).
  bool entityManagerSupported() const { return dev_ && emReady_; }
  bool entityManagerShadowsSupported() const { return dev_ && emShadowReady_; }
  // Liga (em != nullptr) ou desliga o Entity Manager para os proximos end(). O ponteiro deve viver ate o fim do quadro.
  void setEntityManager(render::EntityManager* em) {
    const u64 uid = em ? em->uid() : 0u;
    if (uid != emUid_) { emUid_ = uid; resetMotionHistory(); }   // outro dono dos proxies = outra cena: sem quadro anterior
    em_ = em;
  }
  void setEntityCullSettings(const render::EmCullSettings& s) { emCull_ = s; }
  // O ultimo end() desenhou o Entity Manager (sincronizou, fez o culling e gravou os draws indiretos).
  bool entityManagerUsedLastFrame() const { return emFrame_; }
  // A sincronizacao com a GPU falhou no ultimo end() (falta de memoria/recurso): quem chama volta ao caminho da lista da CPU.
  bool entityManagerFailed() const { return emUpdateFailed_; }
  const render::GpuScene& entityScene() const { return scene_; }
  render::GpuScene& entityScene() { return scene_; }
  u32 entityDraws() const { return emDraws_; }   // draws indiretos (grupo, LOD) do ultimo quadro, no opaco

  // ---------------------------------------------------------------------------------------------------------------
  // Cena PERSISTENTE (experimento --gpu-motion, docs/planos/31). Os objetos opacos entram aqui UMA vez (criacao,
  // destruicao, troca de malha/material) e ficam na GPU: o buffer de instancias e imutavel, o movimento (seno/cosseno,
  // mesma formula de Editor::tickMovers) e o culling de frustum rodam no compute motion_cull.hlsl e o desenho e indireto.
  // Por quadro a CPU so grava o tempo uniforme, os argumentos indiretos zerados (20 B por lote) e o BatchCB de cada lote.
  // Limites: so passe opaco principal (sem sombras, prepasso/SSAO, emissao), sem destaque de selecao, malha/bounds lidos na gravacao.
  struct PersistentItem {
    const Mesh* mesh = nullptr;   // malha da instancia (o editor mantem o ponteiro vivo)
    Mat4 world;                   // matriz mundial na posicao BASE
    Material mat;
    f32 motion[4] = {0.f, 0.f, 0.f, 0.f};   // amplitude, frequencia, fase, t0; amplitude 0 = parado
  };

  // Verdadeiro se o backend roda o compute de movimento+culling (Vulkan/D3D12; nao o GL nem o Null).
  bool persistentSupported() const { return dev_ && !motionPipe_.isNull() && !motionCb_.isNull(); }
  bool persistentReady() const { return persistReady_; }
  u32 persistentCount() const { return persistCount_; }
  u32 persistentBatches() const { return static_cast<u32>(persistBatches_.size()); }
  // Tempo uniforme T (s) do movimento; chamado a cada quadro (unico dado por quadro, 4 B uteis).
  void setPersistentTime(f32 t) { persistTime_ = t; }
  // Bytes gravados na GPU na ultima gravacao da cena persistente e quantas gravacoes houve (deve ficar em 1 com cena estavel).
  u64 persistentBuildBytes() const { return persistBuildBytes_; }
  u64 persistentBuilds() const { return persistBuilds_; }
  // Bytes que a CPU grava por quadro no modo persistente (cbuffer + args indiretos).
  u64 persistentFrameBytes() const { return persistReady_ ? sizeof(MotionCullCB) + persistBatches_.size() * sizeof(rhi::DrawIndexedIndirectArgs) : 0u; }
  // Instancias visiveis pela GPU no ultimo quadro persistente nao e lido (leitura sincrona); o editor usa o que ja mede.

  // Grava a cena persistente (substitui a anterior). Devolve false (e deixa o modo desligado) se o backend nao suporta.
  bool setPersistentScene(const std::vector<PersistentItem>& items) {
    clearPersistentScene();
    if (!persistentSupported() || items.empty()) return false;
    if (white_.isNull()) white_ = makeWhite();
    struct Key { const Mesh* mesh; u64 tex; u32 idx; };
    std::vector<Key> keys;
    keys.reserve(items.size());
    for (size_t i = 0; i < items.size(); ++i) {
      const PersistentItem& it = items[i];
      if (!it.mesh || it.mesh->idx.empty()) continue;
      GpuMesh& g = upload(*it.mesh);
      if (g.index.isNull()) continue;
      keys.push_back({it.mesh, textureKey(makeDraw(&g, it.world, it.mat)), static_cast<u32>(i)});
    }
    if (keys.empty()) return false;
    // Agrupa por (malha, textura) como o planejador de lotes; ordem estavel preserva a ordem da cena dentro do lote.
    std::stable_sort(keys.begin(), keys.end(), [](const Key& a, const Key& b) { return a.mesh != b.mesh ? std::less<const Mesh*>()(a.mesh, b.mesh) : a.tex < b.tex; });
    const size_t n = keys.size();
    std::vector<InstanceGPU> inst(n);
    std::vector<f32> motion(n * 4);
    persistBatches_.clear();
    for (size_t k = 0; k < n; ++k) {
      const PersistentItem& it = items[keys[k].idx];
      GpuMesh& g = upload(*it.mesh);
      const Draw d = makeDraw(&g, it.world, it.mat);
      inst[k] = makeInstanceGPU(d, 1.f);
      std::memcpy(&motion[k * 4], it.motion, sizeof it.motion);
      const bool fresh = persistBatches_.empty() || keys[k].mesh != keys[k - 1].mesh || keys[k].tex != keys[k - 1].tex || persistBatches_.back().count >= 4096u;
      if (fresh) {
        PersistBatch pb;
        pb.mesh = it.mesh; pb.tex = d.tex; pb.ntex = d.ntex; pb.doubleSided = d.mat.doubleSided; pb.textureNearest = d.mat.textureNearest; pb.first = static_cast<u32>(k);
        persistBatches_.push_back(pb);
      }
      ++persistBatches_.back().count;
    }
    const size_t nb = persistBatches_.size();
    if (nb > 65535u) { persistBatches_.clear(); return false; }
    std::vector<CullBatchGPU> cb(nb);
    persistArgsCpu_.assign(nb, rhi::DrawIndexedIndirectArgs{});
    persistMaxCount_ = 0;
    for (size_t b = 0; b < nb; ++b) {
      const PersistBatch& pb = persistBatches_[b];
      const GpuMesh& g = upload(*pb.mesh);
      cb[b].first = pb.first; cb[b].count = pb.count; cb[b].indexCount = g.count; cb[b].argsIndex = static_cast<u32>(b);
      cb[b].sphere[0] = g.bounds.center[0]; cb[b].sphere[1] = g.bounds.center[1]; cb[b].sphere[2] = g.bounds.center[2];
      cb[b].sphere[3] = g.bounds.valid ? g.bounds.radius : -1.f;
      persistArgsCpu_[b].indexCount = g.count;
      persistArgsCpu_[b].firstInstance = pb.first;
      persistMaxCount_ = std::max(persistMaxCount_, pb.count);
    }
    persistInst_ = dev_->createBuffer({n * sizeof(InstanceGPU), rhi::BufferUsage::Storage, false, static_cast<u32>(sizeof(InstanceGPU))}, inst.data());
    persistMotion_ = dev_->createBuffer({n * 4 * sizeof(f32), rhi::BufferUsage::Storage, false, 16u}, motion.data());
    persistBatchBuf_ = dev_->createBuffer({nb * sizeof(CullBatchGPU), rhi::BufferUsage::Storage, false, static_cast<u32>(sizeof(CullBatchGPU))}, cb.data());
    persistCompact_ = dev_->createBuffer({n * sizeof(InstanceGPU), rhi::BufferUsage::StorageRW, false, static_cast<u32>(sizeof(InstanceGPU))}, nullptr);
    persistArgs_ = dev_->createBuffer({nb * sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false, 0u}, nullptr);
    if (persistInst_.isNull() || persistMotion_.isNull() || persistBatchBuf_.isNull() || persistCompact_.isNull() || persistArgs_.isNull()) { clearPersistentScene(); return false; }
    persistCount_ = static_cast<u32>(n);
    persistBuildBytes_ = n * (sizeof(InstanceGPU) + 16u) + nb * sizeof(CullBatchGPU);
    ++persistBuilds_;
    persistReady_ = true;
    return true;
  }

  void clearPersistentScene() {
    if (dev_) for (auto* h : {&persistInst_, &persistMotion_, &persistBatchBuf_, &persistCompact_, &persistArgs_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    persistBatches_.clear(); persistArgsCpu_.clear(); persistReady_ = false; persistFrame_ = false; persistCount_ = 0; persistMaxCount_ = 0;
  }

  rhi::TextureId textureFor(const Texture* t, f32& tw, f32& th, render::MipMode mode = render::MipMode::Color, f32 alphaCutoff = 0.5f) {
    tw = th = 0.f;
    if (!dev_ || !t || !t->valid() || t->id == 0) return white_;
    tw = static_cast<f32>(t->w); th = static_cast<f32>(t->h);
    const TexCacheKey key{t->id, mode};
    if (auto it = texs_.find(key); it != texs_.end()) return it->second;
    rhi::TextureId id = kNullHandle;
    const bool hasRgba = t->rgba.size() == static_cast<size_t>(t->w) * t->h * 4u;
    auto bcBlockBytes = [](rhi::Format fmt) -> size_t {
      switch (fmt) {
      case rhi::Format::BC1_UNORM:
      case rhi::Format::BC4_UNORM: return 8u;
      case rhi::Format::BC3_UNORM:
      case rhi::Format::BC5_UNORM: return 16u;
      default: return 0u;
      }
    };
    auto uploadBcMips = [&](const std::vector<std::vector<u8>>& mips, rhi::Format fmt) -> rhi::TextureId {
      const size_t blockBytes = bcBlockBytes(fmt);
      if (blockBytes == 0 || mips.empty() || mips.size() > render::mipLevelCount(t->w, t->h)) return kNullHandle;
      std::vector<const void*> subs(mips.size());
      u32 mw = t->w, mh = t->h;
      for (size_t i = 0; i < mips.size(); ++i) {
        if (mips[i].size() != static_cast<size_t>((mw + 3u) / 4u) * ((mh + 3u) / 4u) * blockBytes) return kNullHandle;
        subs[i] = mips[i].data();
        mw = std::max(1u, mw >> 1);
        mh = std::max(1u, mh >> 1);
      }
      return dev_->createTextureMips({t->w, t->h, static_cast<u32>(subs.size()), fmt, false}, subs.data());
    };
    if (t->hasBc1Mips()) id = uploadBcMips(t->bc1Mips, rhi::Format::BC1_UNORM);
    else if (t->hasBc3Mips()) id = uploadBcMips(t->bc3Mips, rhi::Format::BC3_UNORM);
    else if (t->hasBc4Mips()) id = uploadBcMips(t->bc4Mips, rhi::Format::BC4_UNORM);
    else if (t->hasBc5Mips()) id = uploadBcMips(t->bc5Mips, rhi::Format::BC5_UNORM);
    if (id.isNull()) {
      if (t->hasBc1()) {
        if (hasRgba) {
          auto mips = render::generateMips(t->rgba.data(), t->w, t->h, mode, alphaCutoff);
          std::vector<std::vector<u8>> bcMips(mips.size());
          std::vector<const void*> subs(1 + mips.size());
          subs[0] = t->bc1.data();
          for (size_t i = 0; i < mips.size(); ++i) {
            render::encodeBc1Fast(mips[i].rgba.data(), mips[i].w, mips[i].h, bcMips[i]);
            subs[1 + i] = bcMips[i].data();
          }
          id = dev_->createTextureMips({t->w, t->h, static_cast<u32>(subs.size()), rhi::Format::BC1_UNORM, false}, subs.data());
        } else {
          id = dev_->createTexture({t->w, t->h, 1, rhi::Format::BC1_UNORM, false}, t->bc1.data());
        }
      } else if (t->hasBc3()) {
        id = dev_->createTexture({t->w, t->h, 1, rhi::Format::BC3_UNORM, false}, t->bc3.data());
      } else if (t->hasBc4()) {
        if (hasRgba) {
          auto mips = render::generateMips(t->rgba.data(), t->w, t->h, mode, alphaCutoff);
          std::vector<std::vector<u8>> bcMips(mips.size());
          std::vector<const void*> subs(1 + mips.size());
          subs[0] = t->bc4.data();
          for (size_t i = 0; i < mips.size(); ++i) {
            render::encodeBc4Fast(mips[i].rgba.data(), mips[i].w, mips[i].h, bcMips[i]);
            subs[1 + i] = bcMips[i].data();
          }
          id = dev_->createTextureMips({t->w, t->h, static_cast<u32>(subs.size()), rhi::Format::BC4_UNORM, false}, subs.data());
        } else {
          id = dev_->createTexture({t->w, t->h, 1, rhi::Format::BC4_UNORM, false}, t->bc4.data());
        }
      } else if (t->hasBc5()) {
        id = dev_->createTexture({t->w, t->h, 1, rhi::Format::BC5_UNORM, false}, t->bc5.data());
      } else if (hasRgba) {
        auto mips = render::generateMips(t->rgba.data(), t->w, t->h, mode, alphaCutoff);
        std::vector<const void*> subs(1 + mips.size());
        subs[0] = t->rgba.data();
        for (size_t i = 0; i < mips.size(); ++i) subs[1 + i] = mips[i].rgba.data();
        id = dev_->createTextureMips({t->w, t->h, static_cast<u32>(subs.size()), rhi::Format::RGBA8, false}, subs.data());
      }
    }
    if (id.isNull()) { tw = th = 0.f; return white_; }
    texs_[key] = id;
    return id;
  }

  void end() {
    if (!open_ || !dev_) return;
    open_ = false;
    // Ordena por buffer de vertices (mesma ordem estavel de antes). Ordena INDICES de 4 B (chave pre-lida) e move cada Draw
    // (~230 B) uma unica vez, em vez de mover Draws inteiros ao longo de todas as passadas do stable_sort.
    // Se a lista ja esta em ordem (caso comum: uma malha so, ou objetos criados por malha) nem ha o que mover.
    {
      const size_t n = draws_.size();
      sortKeys_.resize(n);
      bool sorted = true;
      for (size_t i = 0; i < n; ++i) { sortKeys_[i] = draws_[i].mesh->vertex.index; if (i && sortKeys_[i] < sortKeys_[i - 1]) sorted = false; }
      if (!sorted) {
        sortOrder_.resize(n);
        for (size_t i = 0; i < n; ++i) sortOrder_[i] = static_cast<u32>(i);
        std::stable_sort(sortOrder_.begin(), sortOrder_.end(), [&](u32 a, u32 b) { return sortKeys_[a] < sortKeys_[b]; });
        // Aplica a permutacao NO LUGAR (seguindo ciclos): so um Draw temporario, sem segundo vetor de ~300 B/objeto
        // (a versao anterior guardava uma copia inteira e custava ~290 B por entidade de memoria privada).
        render::applyPermutationInPlace(draws_, sortOrder_);
      }
    }
    const Mat4 view = Mat4::lookAt(cam_.eye, cam_.target, cam_.up);
    const Mat4 proj = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), reversedZ_);
    const Mat4 vp = proj * view;
    // Vetores de movimento: so com consumidor, pipeline e GBuf (perspectiva). Vista ortografica reseta apenas a propria historia
    // e mantem o tracking do EM ativo enquanto algum consumidor de perspectiva precisar de velocidade.
    const bool mvConsumers = mvWanted_ || fsr4Use_ || rtTemporalWanted();
    mvOn_ = mvConsumers && mvReady_ && !gbuf_.isNull() && !cam_.ortho;
    mvActive_ = false; mvObjDrawn_ = 0; fsr4Ran_ = false; fsr4Reset_ = false;
    if (!mvOn_) { mvHist_[mvView_].reset(); for (auto& m : mvPrevCpu_) if (!m.empty()) m.clear(); }   // sem consumidor: nenhuma matriz guardada
    if (em_) em_->setMotionTracking((mvConsumers || (fsr4Wanted_ && fsr4_.dispatch && !fsr4Failed_ && fsrWant_)) && mvReady_ && !gbuf_.isNull() && mvObjReady_);
    const Mat4 vpFrustum = reversedZ_ ? (cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), false) * view) : vp;
    const render::Frustum cameraFrustum = render::frustumFromViewProj(vpFrustum.m, dev_->backend() != rhi::Backend::GLES);

    // Avaliacao paralela de frustum culling e flags de fila para milhares de objetos
    // Culling GPU ligado: a fila opaca principal recebe TODOS os opacos (o compute descarta os fora do frustum). O frustum
    // da CPU continua so para os passes que ainda nao usam o culling GPU (prepasso e emissao, fase 1): `prepass` = visivel.
    const bool gpuCull = gpuCullActive();
    const size_t drawTotal = draws_.size();
    queueItems_.resize(drawTotal);
    if (drawTotal > 0) {
      tool::parallelFor(drawTotal, 256, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
          const Draw& d = draws_[i];
          if (d.shadowOnly) {
            queueItems_[i] = {false, false, false, false, d.mat.castShadow && d.mesh->count > 0};
            continue;
          }
          const render::SphereBounds worldBounds = render::transformSphere(d.world.m, d.mesh->bounds);
          const bool cameraVisible = render::sphereInFrustum(cameraFrustum, worldBounds);
          const bool emissive = !(d.mat.emissive.x <= 0.f && d.mat.emissive.y <= 0.f && d.mat.emissive.z <= 0.f);
          // skipDepthPrepass tira o objeto do prepasso (SSAO e soft) sem tirar do desenho opaco.
          queueItems_[i] = {gpuCull || cameraVisible, false, cameraVisible && emissive, (!gpuCull || cameraVisible) && !d.mat.skipDepthPrepass, d.mat.castShadow && d.mesh->count > 0};
        }
      });
    }
    render::buildRenderQueues(queueItems_, renderQueues_);
    cpuVisibleOpaque_ = static_cast<u32>(renderQueues_.prepass.size());   // visiveis pelo frustum da CPU (referencia p/ comparar com a GPU)

    tdraws_.erase(std::remove_if(tdraws_.begin(), tdraws_.end(), [&](const Draw& d) {
      const render::SphereBounds worldBounds = render::transformSphere(d.world.m, d.mesh->bounds);
      return !render::sphereInFrustum(cameraFrustum, worldBounds);
    }), tdraws_.end());

    prepareSssFrame(cameraFrustum);

    if (!ensureBuffer(instBuf_, instCap_, std::max(renderQueues_.opaque.size(), tdraws_.size()), sizeof(InstanceGPU))) {
      lastError_ = "storage buffer de instancias indisponivel";
      releaseImports();
      return;
    }

    shadowCasters_.clear();
    shadowInstances_.clear();
    shadowCasters_.reserve(draws_.size());
    for (const Draw& d : draws_) {
      if (d.mat.castShadow && d.mesh->count > 0) shadowCasters_.push_back(&d);
    }
    shadowCasterBounds_.resize(shadowCasters_.size());
    if (!shadowCasters_.empty() && ((shadowOn_ && !shadowSkip_) || pointOn_)) {
      tool::parallelFor(shadowCasters_.size(), 512, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
          const Draw* d = shadowCasters_[i];
          shadowCasterBounds_[i] = render::transformSphere(d->world.m, d->mesh->bounds);
        }
      });
    }

    // ---- 0) Entity Manager: sobe so o que mudou ANTES das sombras (EM3 usa o mesmo buffer persistente em CSM, pontuais, prepasso e opaco) ----
    emFrame_ = false; emDraws_ = 0; emUpdateFailed_ = false;
    render::EmView emCamView{};
    if (em_ && emReady_) {
      { GpuZoneScope zone(dev_, "em_scatter"); emFrame_ = scene_.update(*em_); emUpdateFailed_ = !emFrame_; }
      if (emFrame_) {
        refreshEmGroupDraws();
        emCamView.frustum = cameraFrustum;
        emCamView.eye[0] = cam_.eye.x; emCamView.eye[1] = cam_.eye.y; emCamView.eye[2] = cam_.eye.z;
        emCamView.ortho = cam_.ortho;
        const Mat4 projEm = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_));
        emCamView.pxScale = cam_.ortho ? static_cast<f32>(h_) / std::max(cam_.orthoHeight, 1e-3f) : 0.5f * static_cast<f32>(h_) * projEm.m[1][1];
      }
    }
    // ---- TLAS do sol (sombra por raio): inclui draws_ e proxies do Entity Manager (filtrado por rtLayerMask_) ----
    { CpuPassScope cpuAccel(dev_, "cpu:accel"); buildSunAccel(); }
    const bool emShadows = emFrame_ && emShadowReady_;

    std::array<render::Frustum, LightPrism::kMaxCsmCascades> csmFrustums{};
    std::array<std::array<render::Frustum, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFrustums{};
    std::array<std::array<bool, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFaceDirty{};
    std::array<std::array<PointFaceSignature, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFaceSignatures{};
    for (u32 k = 0; k < shadowCount_ && shadowOn_ && !shadowSkip_; ++k) {
      if (!cascadeRender_[k]) continue;   // cascata reaproveitada/adiada: mantem o mapa anterior
      csmFrustums[k] = render::frustumFromViewProj(cascadeVp_[k].m, dev_->backend() != rhi::Backend::GLES);
      buildShadowQueue(csmQueues_[k], csmFrustums[k], true, shadowCasters_, true, cascadeTexel_[k]);
    }

    for (u32 i = 0; i < pointCount_ && pointOn_; ++i) {
      for (u32 f = 0; f < pointFaces_[i]; ++f) {
        pointFrustums[i][f] = render::frustumFromViewProj(pointVp_[i][f].m, dev_->backend() != rhi::Backend::GLES);
        ShadowQueue& queue = pointQueues_[i * kMaxPointShadowFaces + f];
        buildShadowQueue(queue, pointFrustums[i][f], false, shadowCasters_, false);
        PointFaceSignature signature = pointShadowFaceSignature(pointLights_[i], f, queue);
        if (emShadows) {
          signature.casters = (signature.casters ^ scene_.contentSerial()) * 1099511628211ull;
          signature.casters = (signature.casters ^ scene_.layoutSerial()) * 1099511628211ull;
        }
        pointFaceSignatures[i][f] = signature;
        PointFaceCache& cache = pointFaceCache_[i][f];
        pointFaceDirty[i][f] = !cache.valid || !(cache.signature == signature);
        if (pointFaceDirty[i][f]) {
          if (!cache.valid) {
            if (cache.targetResetPending) {
              ++stats_.shadowCache.pointFacesTargetReset;
              cache.targetResetPending = false;
            } else if (!cache.renderFailed) {
              ++stats_.shadowCache.pointFacesFirstUse;
            }
          } else if (cache.signature.light != signature.light) {
            ++stats_.shadowCache.pointFacesLightChanged;
          } else {
            ++stats_.shadowCache.pointFacesCastersChanged;
          }
          cache.valid = false;
          appendShadowInstances(queue);
        } else {
          ++stats_.shadowCache.pointFacesReused;
        }
      }
    }

    if (!shadowInstances_.empty()) {
      if (ensureBuffer(shadowInstBuf_, shadowInstCap_, shadowInstances_.size(), sizeof(ShadowInstanceGPU))) {
        dev_->updateBuffer(shadowInstBuf_, shadowInstances_.data(), shadowInstances_.size() * sizeof(ShadowInstanceGPU));
      }
    }

    // Garante buffer de indices identidade antes de abrir qualquer render pass (usado por instanceIndexSlot em todos os passes).
    const size_t maxInstNeeded = std::max({
        renderQueues_.opaque.size(),
        renderQueues_.prepass.size(),
        renderQueues_.emissive.size(),
        tdraws_.size(),
        sssMaskDraws_.size(),
        shadowInstances_.size(),
        static_cast<size_t>(persistReady_ ? persistCount_ : 0u),
        static_cast<size_t>(emFrame_ && em_ ? em_->visibleCapacity() : 0u),
        static_cast<size_t>(mvOn_ ? kMvMaxObjects : 0u)
    });
    if (maxInstNeeded > 0 && !ensureIdentityInstBuf(static_cast<u32>(std::min<size_t>(maxInstNeeded, 0xFFFFFFFFu)))) {
      lastError_ = "buffer de indices de instancia indisponivel";
      releaseImports();
      return;
    }

    // ---- 1) sombras CSM ----
    if (shadowOn_ && !shadowSkip_) {
      render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::CsmShadow)]};
      GpuZoneScope gpuZone(dev_, "shadow");   // tempo de GPU (CSM + pontual somam no mesmo nome)
      for (u32 k = 0; k < shadowCount_; ++k) {
        if (!cascadeRender_[k]) continue;
        bool emSh = false;
        if (emShadows) {
          render::EmView shView = emCamView;
          shView.frustum = csmFrustums[k];
          emSh = scene_.cull(shView, emCull_, true);
        }
        auto cl = dev_->beginCommands();
        cl->begin(shColor_[k], shDepth_, 1.f, 1.f, 1.f, 1.f);
        ShadowCB sc{};
        sc.lightViewProj = cascadeVp_[k];
        dev_->updateBuffer(shCb_, &sc, sizeof sc);
        const ShadowQueue& queue = csmQueues_[k];
        if (!queue.plan.batches.empty()) {
          rhi::PipelineId curSh = shPipe_;
          cl->setPipeline(curSh);
          cl->setUniform(0, shCb_);
          if (!shadowInstances_.empty()) cl->setStorage(0, shadowInstBuf_);
          for (const InstanceBatch& b : queue.plan.batches) {
            const Draw& d = *queue.orderedDraws[b.first];
            const rhi::PipelineId want = (d.mat.doubleSided && !shDsPipe_.isNull()) ? shDsPipe_ : shPipe_;
            if (want != curSh) {
              curSh = want;
              cl->setPipeline(curSh);
              cl->setUniform(0, shCb_);
              if (!shadowInstances_.empty()) cl->setStorage(0, shadowInstBuf_);
            }
            cl->setVertexBuffer(d.mesh->vertex); cl->setIndexBuffer(d.mesh->index);
            if (!identityInstBuf_.isNull()) cl->setInstanceBuffer(identityInstBuf_);
            recordDraw(*cl, render::RenderPassId::CsmShadow, d.mesh->count, b.count, static_cast<u32>(queue.instanceBase + b.first));
          }
        }
        if (emSh) {
          for (int sweep = 0; sweep < 2; ++sweep) {
            if (sweep == 1 && !emHasDs_) break;
            cl->setPipeline(sweep ? shEmDsPipe_ : shEmPipe_);
            cl->setUniform(0, shCb_);
            cl->setStorage(0, scene_.instances());
            cl->setStorage(1, scene_.visible());
            recordEmDraws(*cl, render::RenderPassId::CsmShadow, false, sweep, scene_.args(), &csmFrustums[k], true);
          }
        }
        cl->end(); dev_->submit(*cl);
      }
      shadowValid_ = true;
    }

    // ---- 1b) sombras Point/Spot ----
    bool anyPointFaceDirty = false;
    for (u32 i = 0; i < pointCount_; ++i)
      for (u32 f = 0; f < pointFaces_[i]; ++f) anyPointFaceDirty = anyPointFaceDirty || pointFaceDirty[i][f];
    if (pointOn_ && anyPointFaceDirty) {
      render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::PointShadow)]};
      GpuZoneScope gpuZone(dev_, "shadow");
      for (u32 i = 0; i < pointCount_; ++i) {
        for (u32 f = 0; f < pointFaces_[i]; ++f) {
          if (!pointFaceDirty[i][f]) continue;
          bool emSh = false;
          if (emShadows) {
            render::EmView shView = emCamView;
            shView.frustum = pointFrustums[i][f];
            emSh = scene_.cull(shView, emCull_, true);
          }
          const std::size_t errorsBefore = debug().count(Severity::Error);
          auto cl = dev_->beginCommands();
          if (!cl) {
            pointFaceCache_[i][f].renderFailed = true;
            ++stats_.shadowCache.pointFaceRenderFailures;
            continue;
          }
          cl->beginKeep(pointStrip_[i], pointDepth_);
          cl->clearDepth();
          cl->setViewport(0, f * pointRes_, pointRes_, pointRes_);
          cl->setScissor(0, f * pointRes_, pointRes_, pointRes_);
          cl->setPipeline(pointClearPipe_);
          cl->setVertexBuffer(fsVb_); cl->setIndexBuffer(fsIb_);
          recordDraw(*cl, render::RenderPassId::PointShadow, 3, 1);
          ShadowCB sc{};
          sc.lightViewProj = pointVp_[i][f];
          dev_->updateBuffer(shCb_, &sc, sizeof sc);
          const ShadowQueue& queue = pointQueues_[i * kMaxPointShadowFaces + f];
          if (!queue.plan.batches.empty()) {
            cl->setPipeline(ptPipe_);
            cl->setUniform(0, shCb_);
            cl->setStorage(0, shadowInstBuf_);
            for (const InstanceBatch& b : queue.plan.batches) {
              const Draw& d = *queue.orderedDraws[b.first];
              cl->setVertexBuffer(d.mesh->vertex); cl->setIndexBuffer(d.mesh->index);
              if (!identityInstBuf_.isNull()) cl->setInstanceBuffer(identityInstBuf_);
              recordDraw(*cl, render::RenderPassId::PointShadow, d.mesh->count, b.count, static_cast<u32>(queue.instanceBase + b.first));
            }
          }
          if (emSh) {
            cl->setPipeline(ptEmPipe_);
            cl->setUniform(0, shCb_);
            cl->setStorage(0, scene_.instances());
            cl->setStorage(1, scene_.visible());
            recordEmDraws(*cl, render::RenderPassId::PointShadow, false, -1, scene_.args(), &pointFrustums[i][f], true);
          }
          cl->end();
          dev_->submit(*cl);
          if (debug().count(Severity::Error) == errorsBefore) {
            PointFaceCache& cache = pointFaceCache_[i][f];
            cache.signature = pointFaceSignatures[i][f];
            cache.valid = true;
            cache.renderFailed = false;
            ++stats_.shadowCache.pointFacesRendered;
          } else {
            pointFaceCache_[i][f].renderFailed = true;
            ++stats_.shadowCache.pointFaceRenderFailures;
          }
        }
      }
    }

    // ---- 2) passe principal ----
    FrameCB fc{};
    fc.viewProj = vp; fc.view = view; fc.camera[0] = cam_.eye.x; fc.camera[1] = cam_.eye.y; fc.camera[2] = cam_.eye.z;
    // Sombra do sol por raio neste quadro (DXR/RayQuery): so roda quando o backend escolhido usa DXR (Auto/DXR/Hybrid).
    const bool dxrSunAllowed = (rtBackend_ != 1) && sunVisReady_ && !tlas_.isNull();
    sunVisActive_ = rtSun_ && dxrSunAllowed && !cam_.ortho && !gbuf_.isNull();
    fc.sunRt = sunVisActive_ ? 1.f : 0.f;
    fc.probeHalf[3] = static_cast<f32>(std::clamp(texFilter_, 0, 6));
    if (aerialFog_.enabled && aerialFog_.density > 0.f && aerialFog_.maxOpacity > 0.f) {
      fc.aerialColor[0] = aerialFog_.color.x; fc.aerialColor[1] = aerialFog_.color.y; fc.aerialColor[2] = aerialFog_.color.z;
      fc.aerialColor[3] = aerialFog_.density;
      fc.aerialParams[0] = aerialFog_.startDist; fc.aerialParams[1] = aerialFog_.heightBase;
      fc.aerialParams[2] = aerialFog_.heightFalloff; fc.aerialParams[3] = std::clamp(aerialFog_.maxOpacity, 0.f, 1.f);
    }
    for (int k = 0; k < 4; ++k) {
      fc.sssShadow[k] = sssShadow_[k];
      fc.sssNeutral[k] = sssNeutral_[k];
      fc.sssHighlight[k] = sssHighlight_[k];
    }
    { GpuZoneScope z(dev_, "upload"); dev_->updateBuffer(frameCb_, &fc, sizeof fc); }   // copias de buffers do quadro (fora das zonas dos passes)
    const f32 depthClear = reversedZ_ ? 0.f : 1.f;

    // ---- 1d) Entity Manager: culling de camera (frustum + tamanho + LOD) e oclusao Hi-Z (EM) para prepasso e opaco ----
    emOccFrame_ = false;
    emDrawVis_ = scene_.visible();
    emDrawArgs_ = scene_.args();
    if (emFrame_) {
      {
        GpuZoneScope zone(dev_, "cull");
        emFrame_ = scene_.cull(emCamView, emCull_, false);
      }
      if (emFrame_ && gpuOcc_ && occEmReady_ && !cam_.ortho) {
        emOccFrame_ = runEmGpuOcclusion(view, cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_)), emCamView.frustum);
        if (emOccFrame_) { emDrawVis_ = emOccVis_; emDrawArgs_ = emOccArgs_; }
      }
    }

    // ---- 1c) SSAO (e prepasso de profundidade tambem quando ha particulas com fade suave: "soft particles") ----
    bool softWanted = false;
    for (const ParticleDraw& pd : pdraws_) softWanted = softWanted || pd.soft > 0.f;
    softWanted = softWanted && !gbuf_.isNull();
    // Roteamento dos backends de RT na GPU: Auto (DXR -> Light Prism GPU), Light Prism GPU BVH, DXR/Vulkan RayQuery, ou Hybrid (DXR + Light Prism).
    const bool dxrScreenAvail = (rtBackend_ != 1) && dev_->supportsRayTracing() && rtReflReady_ && !tlas_.isNull() && !rtInstBuf_.isNull();
    const bool lpScreenAvail = lpRtReady_ && lpBvhValid_ && !lpBvhNodes_.isNull() && !lpBvhVerts_.isNull() && !lpBvhMats_.isNull() && !lpTlasNodes_.isNull() && !lpInst_.isNull();
    const bool useHybrid = (rtBackend_ == 3) && dxrScreenAvail && lpScreenAvail;
    const bool useDxr = !useHybrid && (rtBackend_ == 2 || (rtBackend_ == 0 && dxrScreenAvail)) && dxrScreenAvail;
    const bool useLp = !useHybrid && !useDxr && (rtBackend_ == 1 || rtBackend_ == 0) && lpScreenAvail;
    const bool anyScreenRtEffect = rtRefl_ || rtGi_ || rtAo_ || (rtLocalShadows_ && rtLocalLightCount_ > 0) || (useLp && rtSun_);
    const bool sunVisWanted = sunVisActive_;
    const bool rtScreenWanted = rtViewActive_ && anyScreenRtEffect && (useHybrid || useDxr || useLp) && !rtLightsBuf_.isNull() && !cam_.ortho && !gbuf_.isNull() && !ssr_.isNull();
    softReady_ = false;
    const bool sssWanted = anyPhysicalSss_ && !sssMaskDraws_.empty() && sssReady_ && !gbuf_.isNull();
    if (ssaoOn_ || softWanted || ssrOn_ || sunVisWanted || rtScreenWanted || volOn_ || mvOn_ || giOn_ || ddgi2On_ || sssWanted) {   // o SSR, o RT, o SSS, o DDGI2, a luz volumetrica e a velocidade tambem precisam do GBuf deste quadro
      planQueuedBatches(renderQueues_.prepass, prepassItemsScratch_, prepassPlan_, [&](u32 index) {
        return BatchItem{reinterpret_cast<u64>(draws_[index].mesh), 0u};
      }, 4096);
      prepassCpu_.resize(prepassPlan_.order.size());
      if (!prepassCpu_.empty()) {
        tool::parallelFor(prepassCpu_.size(), 256, [&](size_t b, size_t e) {
          for (size_t i = b; i < e; ++i) {
            const Draw& d = draws_[renderQueues_.prepass[prepassPlan_.order[i]]];
            prepassCpu_[i].world = d.world;
            prepassCpu_[i].mat[0] = d.mat.metallic; prepassCpu_[i].mat[1] = d.mat.roughness;
            prepassCpu_[i].mat[2] = 3.f; prepassCpu_[i].mat[3] = 0.f;   // caminho legado sem camadas: recebe e aparece nos reflexos
          }
        });
        if (ensureBuffer(prepassInstBuf_, prepassInstCap_, prepassCpu_.size(), sizeof(PrepassInstanceGPU))) {
          GpuZoneScope z(dev_, "upload");
          dev_->updateBuffer(prepassInstBuf_, prepassCpu_.data(), prepassCpu_.size() * sizeof(PrepassInstanceGPU));
        }
      }
      render::PassTimer prepassTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Prepass)]};
      GpuZoneScope prepassGpuZone(dev_, "prepass");   // tempo de GPU do prepasso (medicao da fase 0 do plano 48)
      auto pl = dev_->beginCommands();
      pl->begin(gbuf_, depth_, 0.f, 0.f, 0.f, 0.f, depthClear);
      pl->setPipeline(prePipe_);
      pl->setUniform(0, frameCb_);
      if (!prepassCpu_.empty()) pl->setStorage(0, prepassInstBuf_);
      for (const InstanceBatch& b : prepassPlan_.batches) {
        const Draw& d = draws_[renderQueues_.prepass[prepassPlan_.order[b.first]]];
        pl->setVertexBuffer(d.mesh->vertex); pl->setIndexBuffer(d.mesh->index);
        if (!identityInstBuf_.isNull()) pl->setInstanceBuffer(identityInstBuf_);
        recordDraw(*pl, render::RenderPassId::Prepass, d.mesh->count, b.count, b.first);
      }
      if (emFrame_) {   // Entity Manager: mesmas normais/profundidade, instancias por indirecao (com Hi-Z se ativo)
        pl->setPipeline(preEmPipe_);
        pl->setUniform(0, frameCb_);
        pl->setStorage(0, scene_.instances());
        pl->setStorage(1, emDrawVis_);
        recordEmDraws(*pl, render::RenderPassId::Prepass, false, -1, emDrawArgs_, emCull_.frustum ? &cameraFrustum : nullptr, false);
      }
      pl->end(); dev_->submit(*pl);
      prepassTimer.stop();
      prepassGpuZone.stop();   // a zona cobria o resto do bloco (SSAO, velocidade...) por estar no escopo; fecha aqui
      softReady_ = true;   // GBuf (w = profundidade linear de view) vale neste quadro
      if (mvOn_) runMotionVectors(view, proj, vp);   // velocidade logo apos o prepasso (usa o GBuf e o depth dele)
      if (sunVisWanted) { GpuZoneScope z(dev_, "sunvis"); dispatchSunVis(view); }   // visibilidade do sol por raio, logo apos o prepasso

      if (ddgi2On_) giTex_ = runDdgi2(view, proj);
      else giTex_ = giOn_ ? runProbeGi() : rhi::TextureId{kNullHandle};
      // Sem GTAO disponivel (OpenGL) ou com SSAO escolhido (aoMethod_ == 1), pula o GTAO por completo e roda o SSAO em resolucao cheia.
      const bool gtaoDone = gtaoActive() && runGtao();
      if (ssaoOn_ && !gtaoActive()) {
      render::PassTimer ssaoTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Ssao)]};
      GpuZoneScope gpuZone(dev_, "ssao");   // SSAO + blur (o prepasso fica fora)
      auto sc = dev_->beginCommands();
      sc->begin(aoRaw_, kNullHandle, 1.f, 1.f, 1.f, 1.f);
      sc->setPipeline(ssaoPipe_);
      sc->setUniform(0, ssaoCb_);
      sc->setTexture(0, gbuf_);
      sc->setVertexBuffer(fsVb_); sc->setIndexBuffer(fsIb_);
      recordDraw(*sc, render::RenderPassId::Ssao, 3, 1);
      sc->end(); dev_->submit(*sc);
      ssaoTimer.stop();

      render::PassTimer ssaoBlurTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::SsaoBlur)]};
      auto bl = dev_->beginCommands();
      bl->begin(ao_, kNullHandle, 1.f, 1.f, 1.f, 1.f);
      bl->setPipeline(blurPipe_);
      bl->setUniform(0, ssaoCb_);
      bl->setTexture(0, gbuf_);
      bl->setTexture(1, aoRaw_);
      bl->setVertexBuffer(fsVb_); bl->setIndexBuffer(fsIb_);
      recordDraw(*bl, render::RenderPassId::SsaoBlur, 3, 1);
      bl->end(); dev_->submit(*bl);
      } else if (!gtaoDone) {   // so o prepasso (particulas): sem oclusao ambiente, o AO fica em 1 (branco)
        auto cl = dev_->beginCommands();
        cl->begin(ao_, kNullHandle, 1.f, 1.f, 1.f, 1.f);
        cl->end(); dev_->submit(*cl);
      }
    } else {
      giTex_ = kNullHandle;
      auto cl = dev_->beginCommands();
      cl->begin(ao_, kNullHandle, 1.f, 1.f, 1.f, 1.f);
      cl->end(); dev_->submit(*cl);
    }
    if (giZero_.isNull()) { const u8 z[4] = {0, 0, 0, 0}; giZero_ = dev_->createTexture({1, 1, 1, rhi::Format::RGBA8, false}, z); }
    if (white_.isNull()) white_ = makeWhite();

    auto bindScene = [&](rhi::ICommandList* c, rhi::PipelineId p) {
      c->setPipeline(p);
      c->setUniform(0, frameCb_);
      c->setUniform(1, imp_.globals);
      c->setUniform(2, imp_.sun);
      c->setUniform(3, csmCb_);
      c->setUniform(4, iblCb_);
      c->setUniform(5, imp_.grid);
      c->setUniform(6, pointCb_);
      c->setStorage(0, imp_.points);
      c->setStorage(1, imp_.spots);
      c->setStorage(2, imp_.cells);
      c->setStorage(3, imp_.indices);
      c->setStorage(5, sssProfilesBuf_);
      for (u32 k = 0; k < 4; ++k) c->setTexture(1 + k, shColor_[k < shadowCount_ ? k : 0]);
      for (u32 i = 0; i < 4; ++i) c->setTexture(5 + i, pointStrip_[i < pointCount_ ? i : 0]);
      c->setTexture(9, ao_);
      c->setTexture(10, brdfTex_);
      if (normalSlot_) c->setTexture(kSunVisMapSlot, sunVisActive_ ? sunVisTex_ : white_);
      if (normalSlot_) c->setTexture(kGiMapSlot, giTex_.isNull() ? giZero_ : giTex_);
    };

    render::PassTimer opaqueTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)]};
    // Seleciona o RenderPath deste quadro: Forward (0), Forward+ (1), Deferred (2) ou Prism+ (3, Deferred automatico com >= 16 objetos).
    defFwdQueue_.clear();
    defFwdPlan_.order.clear();
    defFwdPlan_.batches.clear();
    const size_t totalSceneCount = draws_.size() + ((emFrame_ && em_) ? static_cast<size_t>(em_->size()) : 0u);
    bool wantDeferred = false;
    if (renderPath_ == RenderPath::Deferred) wantDeferred = true;
    else if (renderPath_ == RenderPath::PrismPlus) wantDeferred = (totalSceneCount >= 16u);
    const bool useDeferred = wantDeferred && defReady_ && ensureDeferredTargets();
    if (wantDeferred && !defReady_ && !defWarned_) {
      defWarned_ = true;
      debug().report("TOOL-W159", Severity::Warning, "Deferred/Prism+ caiu para Forward+ (pipelines deferred indisponiveis neste backend)");
    }
    if (useDeferred && !renderQueues_.opaque.empty()) {
      size_t keep = 0;
      for (size_t qi = 0; qi < renderQueues_.opaque.size(); ++qi) {
        const u32 drawIdx = renderQueues_.opaque[qi];
        const Draw& d = draws_[drawIdx];
        const bool deferOk = (d.mat.shaderMode == 0) && (d.mat.transmission <= 0.004f) && (d.mat.fogAmount <= 0.f) && !d.mat.sspEnabled;
        if (deferOk) {
          renderQueues_.opaque[keep++] = drawIdx;
        } else if (!gpuCull || render::sphereInFrustum(cameraFrustum, render::transformSphere(d.world.m, d.mesh->bounds))) {
          defFwdQueue_.push_back(drawIdx);
        }
      }
      renderQueues_.opaque.resize(keep);
    }

    // A lista do passe opaco so abre (begin) depois do compute de culling: dispatch nao pode ficar dentro de um render pass.
    planQueuedBatches(renderQueues_.opaque, opaqueItemsScratch_, opaquePlan_, [&](u32 index) {
      const Draw& d = draws_[index];
      const u64 meshId = reinterpret_cast<u64>(d.mesh);
      return BatchItem{meshId, textureKey(d)};
    }, 4096);

    // Empacotamento paralelo das instancias opacas no SSBO
    const size_t opaqueCount = opaquePlan_.order.size();
    instCpu_.resize(opaqueCount);
    if (opaqueCount > 0) {
      tool::parallelFor(opaqueCount, 256, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
          const u32 drawIdx = renderQueues_.opaque[opaquePlan_.order[i]];
          const Draw& d = draws_[drawIdx];
          instCpu_[i] = makeInstanceGPU(d, 1.f, drawSssSlots_[drawIdx]);
        }
      });
      if (!ensureBuffer(instBuf_, instCap_, instCpu_.size(), sizeof(InstanceGPU))) {
        lastError_ = "storage buffer de instancias indisponivel";
        releaseImports();
        return;
      }
      GpuZoneScope z(dev_, "upload");
      dev_->updateBuffer(instBuf_, instCpu_.data(), instCpu_.size() * sizeof(InstanceGPU));
    }
    if (useDeferred) {
      if (!defFwdQueue_.empty()) {
        planQueuedBatches(defFwdQueue_, defFwdItemsScratch_, defFwdPlan_, [&](u32 index) {
          const Draw& d = draws_[index];
          return BatchItem{reinterpret_cast<u64>(d.mesh), textureKey(d)};
        }, 4096);
        defFwdInstCpu_.resize(defFwdPlan_.order.size());
        for (size_t i = 0; i < defFwdPlan_.order.size(); ++i) {
          const u32 drawIdx = defFwdQueue_[defFwdPlan_.order[i]];
          defFwdInstCpu_[i] = makeInstanceGPU(draws_[drawIdx], 1.f, drawSssSlots_[drawIdx]);
        }
        if (!ensureBuffer(defFwdInstBuf_, defFwdInstCap_, defFwdInstCpu_.size(), sizeof(InstanceGPU))) {
          lastError_ = "storage buffer de instancias forward-fallback indisponivel";
          releaseImports();
          return;
        }
        GpuZoneScope z(dev_, "upload");
        dev_->updateBuffer(defFwdInstBuf_, defFwdInstCpu_.data(), defFwdInstCpu_.size() * sizeof(InstanceGPU));
      }
      DeferredFrameCB dc{};
      dc.invViewProj = invertMat4(vp);
      dc.view = view;
      dc.camera[0] = cam_.eye.x; dc.camera[1] = cam_.eye.y; dc.camera[2] = cam_.eye.z; dc.sunRt = fc.sunRt;
      for (int k = 0; k < 4; ++k) { dc.aerialColor[k] = fc.aerialColor[k]; dc.aerialParams[k] = fc.aerialParams[k]; }
      dc.screenSize[0] = static_cast<f32>(w_); dc.screenSize[1] = static_cast<f32>(h_);
      dc.isReversedZ = reversedZ_ ? 1.f : 0.f;
      GpuZoneScope z(dev_, "upload");
      dev_->updateBuffer(defFrameCb_, &dc, sizeof dc);
    }

    // Culling de frustum na GPU (fase 1: so este passe; sombras, prepasso, emissao e transparentes seguem no caminho CPU).
    // Fica ativo no quadro se o compute foi criado, ha lotes e o dispatch cabe (gy <= 65535 grupos); senao o quadro usa o
    // caminho CPU (a fila opaca pode ter instancias fora da tela, que a GPU recorta no rasterizador: so perde desempenho).
    gpuCullFrame_ = gpuCullActive() && opaqueCount > 0 && !opaquePlan_.batches.empty() && opaquePlan_.batches.size() <= 65535u;
    {
      GpuZoneScope cullZone(dev_, "cull");   // tempo de GPU dos computes de culling (so mede se algum rodar)
      if (gpuCullFrame_) gpuCullFrame_ = runGpuCull(opaqueCount, cameraFrustum);
      // Cena persistente: movimento + culling por compute, tambem fora do passe de render (o dispatch nao cabe dentro dele).
      persistFrame_ = persistReady_ && runPersistCull(cameraFrustum);
    }
    // Oclusao por GPU (HiZ): segundo estagio, sobre o que o frustum deixou passar. Zonas proprias: occ_depth, hiz e occlusion.
    // Sem ela (desligada, camera ortografica ou falta de recurso) o desenho usa a saida do frustum, como antes.
    gpuOccFrame_ = gpuCullFrame_ && gpuOcc_ && occReady_ && !cam_.ortho && runGpuOcclusion(opaqueCount, view, cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_)));
    drawCompact_ = gpuOccFrame_ ? occCompactBuf_ : compactBuf_;
    drawArgs_ = gpuOccFrame_ ? occArgsBuf_ : cullArgsBuf_;

    { GpuZoneScope z(dev_, "mirror"); renderMirrorPass(fc, opaqueCount, cameraFrustum, emCamView, bindScene); }   // espelhos: a cena vista pela camera espelhada (antes do opaco)
    GpuZoneScope opaqueZone(dev_, "opaque");
    if (useDeferred) {
      // 1) G-Buffer MRT (RGBA8 albedo+shadow, RGBA16F octN+rough+metal, RGBA16F emissive+sss/cc, R32F clip.z)
      const rhi::TextureId mrtTargets[4] = {defGbuf0_, defGbuf1_, defGbuf2_, defDepth_};
      const f32 mrtClears[4][4] = {{0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {depthClear, 0.f, 0.f, 0.f}};
      cl_ = dev_->beginCommands();
      cl_->beginMrt(mrtTargets, 4, depth_, mrtClears, softReady_ ? rhi::kDepthLoad : depthClear);
      cl_->setPipeline(defGbufPipe_);
      cl_->setUniform(0, frameCb_);
      if (opaqueCount > 0) cl_->setStorage(0, gpuCullFrame_ ? drawCompact_ : instBuf_);
      u32 batchIndex = 0;
      rhi::PipelineId curPipe = defGbufPipe_;
      for (const InstanceBatch& b : opaquePlan_.batches) {
        const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
        const rhi::PipelineId want = d.mat.doubleSided ? defGbufDsPipe_ : defGbufPipe_;
        if (want != curPipe) {
          curPipe = want;
          cl_->setPipeline(curPipe);
          cl_->setUniform(0, frameCb_);
          if (opaqueCount > 0) cl_->setStorage(0, gpuCullFrame_ ? drawCompact_ : instBuf_);
        }
        bindMaterialTextures(*cl_, d.tex, d.ntex, d.mat.textureNearest, 1u);
        cl_->setVertexBuffer(d.mesh->vertex); cl_->setIndexBuffer(d.mesh->index);
        if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
        if (gpuCullFrame_) {
          cl_->drawIndexedIndirect(drawArgs_, batchIndex * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
          stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(d.mesh->count, b.count);
        } else {
          recordDraw(*cl_, render::RenderPassId::Opaque, d.mesh->count, b.count, b.first);
        }
        ++batchIndex;
      }
      if (persistFrame_) {
        cl_->setPipeline(defGbufPipe_);
        cl_->setUniform(0, frameCb_);
        cl_->setStorage(0, persistCompact_);
        curPipe = defGbufPipe_;
        for (size_t pbi = 0; pbi < persistBatches_.size(); ++pbi) {
          const PersistBatch& pb = persistBatches_[pbi];
          const GpuMesh& g = upload(*pb.mesh);
          const rhi::PipelineId want = pb.doubleSided ? defGbufDsPipe_ : defGbufPipe_;
          if (want != curPipe) {
            curPipe = want;
            cl_->setPipeline(curPipe);
            cl_->setUniform(0, frameCb_);
            cl_->setStorage(0, persistCompact_);
          }
          bindMaterialTextures(*cl_, pb.tex, pb.ntex, pb.textureNearest, 1u);
          cl_->setVertexBuffer(g.vertex); cl_->setIndexBuffer(g.index);
          if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
          cl_->drawIndexedIndirect(persistArgs_, static_cast<u32>(pbi * sizeof(rhi::DrawIndexedIndirectArgs)));
          stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(g.count, pb.count);
        }
      }
      if (emFrame_) {
        for (int sweep = 0; sweep < 2; ++sweep) {
          if (sweep == 1 && !emHasDs_) break;
          cl_->setPipeline(sweep ? defGbufEmDsPipe_ : defGbufEmPipe_);
          cl_->setUniform(0, frameCb_);
          cl_->setStorage(0, scene_.instances());
          cl_->setStorage(1, emDrawVis_);
          recordEmDraws(*cl_, render::RenderPassId::Opaque, true, sweep, emDrawArgs_, emCull_.frustum ? &cameraFrustum : nullptr, false, 1u);
        }
      }
      cl_->end(); dev_->submit(*cl_); cl_.reset();

      // 2) Fullscreen Deferred Lighting -> color_ (sky pixels discard, preserving clear_ / clearAlpha_ for skybox)
      {
        auto dl = dev_->beginCommands();
        dl->begin(color_, kNullHandle, clear_.x, clear_.y, clear_.z, clearAlpha_);
        dl->setPipeline(defLightPipe_);
        dl->setUniform(0, defFrameCb_);
        dl->setUniform(1, imp_.globals);
        dl->setUniform(2, imp_.sun);
        dl->setUniform(3, csmCb_);
        dl->setUniform(4, iblCb_);
        dl->setUniform(5, imp_.grid);
        dl->setUniform(6, pointCb_);
        dl->setStorage(0, imp_.points);
        dl->setStorage(1, imp_.spots);
        dl->setStorage(2, imp_.cells);
        dl->setStorage(3, imp_.indices);
        dl->setStorage(4, sssProfilesBuf_);
        for (u32 k = 0; k < 4; ++k) dl->setTexture(k, shColor_[k < shadowCount_ ? k : 0]);
        for (u32 i = 0; i < 4; ++i) dl->setTexture(4 + i, pointStrip_[i < pointCount_ ? i : 0]);
        dl->setTexture(8, ao_);
        dl->setTexture(9, brdfTex_);
        dl->setTexture(10, sunVisActive_ ? sunVisTex_ : white_);
        dl->setTexture(11, giTex_.isNull() ? giZero_ : giTex_);
        dl->setTexture(12, defGbuf0_);
        dl->setTexture(13, defGbuf1_);
        dl->setTexture(14, defGbuf2_);
        dl->setTexture(15, defDepth_);
        dl->setVertexBuffer(fsVb_); dl->setIndexBuffer(fsIb_);
        recordDraw(*dl, render::RenderPassId::Opaque, 3, 1);
        dl->end(); dev_->submit(*dl);
      }

      // 3) Forward fallback for non-PBR shaderMode != 0, transmissive, per-object fog, or legacy SSP draws
      if (!defFwdPlan_.order.empty()) {
        auto fl = dev_->beginCommands();
        fl->beginKeep(color_, depth_);
        bindScene(fl.get(), pipe_);
        fl->setStorage(4, defFwdInstBuf_);
        rhi::PipelineId curFwd = pipe_;
        for (const InstanceBatch& b : defFwdPlan_.batches) {
          const Draw& d = draws_[defFwdQueue_[defFwdPlan_.order[b.first]]];
          const rhi::PipelineId want = (d.mat.doubleSided && !pipeDs_.isNull()) ? pipeDs_ : pipe_;
          if (want != curFwd) {
            curFwd = want;
            bindScene(fl.get(), curFwd);
            fl->setStorage(4, defFwdInstBuf_);
          }
          bindMaterialTextures(*fl, d.tex, d.ntex, d.mat.textureNearest);
          fl->setVertexBuffer(d.mesh->vertex); fl->setIndexBuffer(d.mesh->index);
          if (!identityInstBuf_.isNull()) fl->setInstanceBuffer(identityInstBuf_);
          recordDraw(*fl, render::RenderPassId::Opaque, d.mesh->count, b.count, b.first);
        }
        fl->end(); dev_->submit(*fl);
      }
    } else {
    cl_ = dev_->beginCommands();
    // Prepasso rodou: mantem o depth dele (early-Z). Pipelines opacos usam LESS_EQUAL/GREATER_EQUAL com escrita ligada,
    // entao o que nao esta no prepasso (skipDepthPrepass, persistente, diferencas de culling) ainda desenha certo.
    cl_->begin(color_, depth_, clear_.x, clear_.y, clear_.z, clearAlpha_, softReady_ ? rhi::kDepthLoad : depthClear);
    bindScene(cl_.get(), pipe_);
    // Caminho GPU: o VS le do buffer compactado (mesma faixa de cada lote, entao DrawIndexedIndirectArgs.firstInstance continua valendo).
    if (opaqueCount > 0) cl_->setStorage(4, gpuCullFrame_ ? drawCompact_ : instBuf_);

    u32 batchIndex = 0;
    rhi::PipelineId curPipe = pipe_;   // pipeline ligado agora (pipe_ ou a variante dupla face)
    for (const InstanceBatch& b : opaquePlan_.batches) {
      const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
      // Dupla face: troca para o pipeline sem cull (rebind da cena) quando o lote pede; volta ao normal no lote seguinte.
      {
        const rhi::PipelineId want = (d.mat.doubleSided && !pipeDs_.isNull()) ? pipeDs_ : pipe_;
        if (want != curPipe) {
          curPipe = want;
          bindScene(cl_.get(), curPipe);
          cl_->setStorage(4, gpuCullFrame_ ? drawCompact_ : instBuf_);
        }
      }
      bindMaterialTextures(*cl_, d.tex, d.ntex, d.mat.textureNearest);
      cl_->setVertexBuffer(d.mesh->vertex); cl_->setIndexBuffer(d.mesh->index);
      if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
      if (gpuCullFrame_) {
        // instanceCount vem da GPU; nas estatisticas entra o total do lote (limite superior, so a GPU sabe o visivel).
        cl_->drawIndexedIndirect(drawArgs_, batchIndex * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
        stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(d.mesh->count, b.count);
      } else {
        recordDraw(*cl_, render::RenderPassId::Opaque, d.mesh->count, b.count, b.first);
      }
      ++batchIndex;
    }
    // Cena persistente: um draw indireto por lote (instanceCount vem do compute); sem nenhum Draw montado na CPU.
    if (persistFrame_) {
      bindScene(cl_.get(), pipe_);
      cl_->setStorage(4, persistCompact_);
      curPipe = pipe_;
      for (size_t pbi = 0; pbi < persistBatches_.size(); ++pbi) {
        const PersistBatch& pb = persistBatches_[pbi];
        const GpuMesh& g = upload(*pb.mesh);
        const rhi::PipelineId want = (pb.doubleSided && !pipeDs_.isNull()) ? pipeDs_ : pipe_;
        if (want != curPipe) {
          curPipe = want;
          bindScene(cl_.get(), curPipe);
          cl_->setStorage(4, persistCompact_);
        }
        bindMaterialTextures(*cl_, pb.tex, pb.ntex, pb.textureNearest);
        cl_->setVertexBuffer(g.vertex); cl_->setIndexBuffer(g.index);
        if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
        cl_->drawIndexedIndirect(persistArgs_, static_cast<u32>(pbi * sizeof(rhi::DrawIndexedIndirectArgs)));
        stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(g.count, pb.count);
      }
    }
    // Entity Manager: um draw indireto por (grupo, LOD). Duas varreduras: face unica e dupla face (outro pipeline, sem cull).
    if (emFrame_) {
      for (int sweep = 0; sweep < 2; ++sweep) {
        if (sweep == 1 && !emHasDs_) break;
        bindScene(cl_.get(), sweep ? pipeEmDs_ : pipeEm_);
        cl_->setStorage(4, scene_.instances());
        cl_->setStorage(6, emDrawVis_);
        recordEmDraws(*cl_, render::RenderPassId::Opaque, true, sweep, emDrawArgs_, emCull_.frustum ? &cameraFrustum : nullptr, false);
      }
    }
    cl_->end(); dev_->submit(*cl_); cl_.reset();
    }
    renderMirrorComposite(vp, cam_.eye);   // espelhos: imagem refletida sobre o plano (antes dos transparentes)
    opaqueTimer.stop();
    opaqueZone.stop();

    // Passe de emissao: prepara e sobe emiInstBuf_ (USAGE_DEFAULT) fora do render pass (Vulkan proibe CopyBuffer dentro de pass).
    if (bloomOn_ && !glow_.isNull()) {
      render::PassTimer emissionTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Emission)]};
      bool emiReady = false;
      if (!emiPipe_.isNull()) {
        planQueuedBatches(renderQueues_.emissive, emissionItemsScratch_, emissionPlan_, [&](u32 index) {
          const Draw& d = draws_[index];
          return BatchItem{reinterpret_cast<u64>(d.mesh), 0};
        }, 4096);
        emiCpu_.resize(emissionPlan_.order.size());
        for (size_t i = 0; i < emissionPlan_.order.size(); ++i) {
          const Draw& d = draws_[renderQueues_.emissive[emissionPlan_.order[i]]];
          InstanceGPU inst{};
          std::memcpy(inst.world, &d.world, sizeof d.world);
          inst.emissive[0] = d.mat.emissive.x;
          inst.emissive[1] = d.mat.emissive.y;
          inst.emissive[2] = d.mat.emissive.z;
          emiCpu_[i] = inst;
        }
        if (!emiCpu_.empty() && ensureBuffer(emiInstBuf_, emiInstCap_, emiCpu_.size(), sizeof(InstanceGPU))) {
          dev_->updateBuffer(emiInstBuf_, emiCpu_.data(), emiCpu_.size() * sizeof(InstanceGPU));
          emiReady = true;
        }
      }
      auto gl = dev_->beginCommands();
      gl->begin(glow_, kNullHandle, 0.f, 0.f, 0.f, 0.f);
      if (emiReady) {
        gl->setTargets(glow_, depth_);
        gl->setPipeline(emiPipe_);
        gl->setUniform(0, frameCb_);
        gl->setStorage(0, emiInstBuf_);
        for (const InstanceBatch& b : emissionPlan_.batches) {
          const Draw& d = draws_[renderQueues_.emissive[emissionPlan_.order[b.first]]];
          gl->setVertexBuffer(d.mesh->vertex);
          gl->setIndexBuffer(d.mesh->index);
          if (!identityInstBuf_.isNull()) gl->setInstanceBuffer(identityInstBuf_);
          recordDraw(*gl, render::RenderPassId::Emission, d.mesh->count, b.count, b.first);
        }
      }
      gl->end(); dev_->submit(*gl);
    }

    // Skybox: preenche o fundo (alfa 0) logo depois dos opacos, ANTES de transparentes e particulas. Ele mistura "por baixo"
    // (pesado pelo alfa do destino); particulas aditivas nao gravam alfa, entao um skybox depois delas as cobria por inteiro
    // e elas so apareciam na frente de malhas (bug visto em 2026-11-28). Antes era feito na CPU depois da leitura
    // (~1,8 ms por quadro a 1280x720) e, com bloom ligado, nem aparecia (a composicao do bloom grava alfa 1 em tudo).
    if (skyWanted_ && skyReady_) { GpuZoneScope gpuZone(dev_, "skybox"); renderSkybox(); }

    // Passe transparente: usa buffer dedicado (transInstBuf_) para preservar integridade dos passes anteriores
    if (!tdraws_.empty() && !transPipe_.isNull()) {
      render::PassTimer transparentTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Transparent)]};
      GpuZoneScope gpuZone(dev_, "transparent");
      const Vec3 eye = cam_.eye;
      auto dist2 = [&](const Draw& d) { const Vec3 p = d.world.transformPoint({0, 0, 0}); const Vec3 q = p - eye; return dot(q, q); };
      // Sprites (alphaBlend) por ultimo e por `sortOrder`; o resto, do mais longe ao mais perto.
      // shortcut: sprite vs vidro 3D fica sempre "sprite na frente"; ordem total simples, trocar por camadas se precisar misturar.
      std::sort(tdraws_.begin(), tdraws_.end(), [&](const Draw& a, const Draw& b) {
        if (a.mat.alphaBlend != b.mat.alphaBlend) return b.mat.alphaBlend;
        if (a.mat.alphaBlend && a.mat.sortOrder != b.mat.sortOrder) return a.mat.sortOrder < b.mat.sortOrder;
        return dist2(a) > dist2(b);
      });
      transparentItemsScratch_.clear();
      transparentItemsScratch_.reserve(tdraws_.size());
      for (const Draw& d : tdraws_) {
        const u64 meshId = reinterpret_cast<u64>(d.mesh);
        transparentItemsScratch_.push_back({meshId, textureKey(d)});
      }
      planAdjacentInstanceBatches(transparentItemsScratch_, transparentPlan_, 4096);
      transCpu_.resize(transparentPlan_.order.size());
      for (size_t i = 0; i < transparentPlan_.order.size(); ++i) {
        const u32 tIdx = transparentPlan_.order[i];
        const Draw& d = tdraws_[tIdx];
        transCpu_[i] = makeInstanceGPU(d, d.mat.opacity, tdrawSssSlots_[tIdx]);
      }
      if (!transCpu_.empty()) {
        if (!ensureBuffer(transInstBuf_, transInstCap_, transCpu_.size(), sizeof(InstanceGPU))) {
          lastError_ = "storage buffer de instancias transparentes indisponivel";
          transparentTimer.stop();
          releaseImports();
          return;
        }
        dev_->updateBuffer(transInstBuf_, transCpu_.data(), transCpu_.size() * sizeof(InstanceGPU));
      }
      auto tl = dev_->beginCommands();
      tl->beginKeep(color_, depth_);
      bindScene(tl.get(), transPipe_);
      if (!transCpu_.empty()) tl->setStorage(4, transInstBuf_);
      rhi::PipelineId curTrans = transPipe_;
      for (const InstanceBatch& b : transparentPlan_.batches) {
        const Draw& d = tdraws_[transparentPlan_.order[b.first]];
        {   // dupla face: pipeline transparente sem cull (rebind da cena quando o lote muda)
          const rhi::PipelineId want = (d.mat.doubleSided && !transPipeDs_.isNull()) ? transPipeDs_ : transPipe_;
          if (want != curTrans) {
            curTrans = want;
            bindScene(tl.get(), curTrans);
            if (!transCpu_.empty()) tl->setStorage(4, transInstBuf_);
          }
        }
        bindMaterialTextures(*tl, d.tex, d.ntex, d.mat.textureNearest);
        tl->setVertexBuffer(d.mesh->vertex);
        tl->setIndexBuffer(d.mesh->index);
        if (!identityInstBuf_.isNull()) tl->setInstanceBuffer(identityInstBuf_);
        recordDraw(*tl, render::RenderPassId::Transparent, d.mesh->count, b.count, b.first);
      }
      tl->end(); dev_->submit(*tl);
    }

    // SSS fisico separavel em espaco de tela (Burley): mascara apenas malhas modo 1 e suaviza color_ antes de RT/SSR/particulas/bloom.
    if (sssWanted && softReady_) {
      GpuZoneScope gpuZone(dev_, "sss");
      runSssSeparable(view, proj);
    }

    // Passe de particulas: depois do opaco e do transparente, antes do bloom (o brilho das particulas entra no halo).
    partDrawn_ = 0;
    // Passe unificado de RT (DXR, Light Prism GPU BVH ou Hibrido DXR+LightPrism) + denoiser bilateral + SSR antes das particulas.
    rtReflActive_ = false; lpRtActive_ = false; rtAccumUsed_ = false;
    const bool rtScreenNow = rtScreenWanted && softReady_;
    const bool ssrNow = (!rtRefl_ || !rtViewActive_) && ssrOn_ && softReady_ && !ssr_.isNull();   // vista sem RT cai no SSR
    if (rtScreenNow && useHybrid) {
      // Modo Hibrido: DXR trata Reflexos (bit 0) e Sombra do Sol; Light Prism GPU BVH trata GI + AO + Sombras Locais (bits 1|2|3).
      const u32 dxrFlags = rtRefl_ ? 1u : 0u;
      const u32 lpFlags = (rtGi_ ? 2u : 0u) | (rtAo_ ? 4u : 0u) | ((rtLocalShadows_ && rtLocalLightCount_ > 0) ? 8u : 0u);
      rhi::TextureId curSrc = color_;
      if (dxrFlags != 0u && lpFlags != 0u && !outFull_.isNull()) {
        // Light Prism (GI+AO+Sombras Locais) primeiro, DXR Reflexos depois: evita que AO/GI escurecam ou contaminem o reflexo especular.
        { GpuZoneScope gpuZone(dev_, "rt_lp_giao"); dispatchRtPass(view, curSrc, outFull_, true, lpFlags); lpRtActive_ = true; }
        { GpuZoneScope gpuZone(dev_, "rt_dxr_refl"); dispatchRtPass(view, outFull_, ssr_, false, dxrFlags); rtReflActive_ = true; }
        partTarget_ = ssr_;
      } else if (dxrFlags != 0u) {
        { GpuZoneScope gpuZone(dev_, "rt_dxr_refl"); dispatchRtPass(view, curSrc, ssr_, false, dxrFlags); rtReflActive_ = true; }
        partTarget_ = ssr_;
      } else if (lpFlags != 0u) {
        if (ssrNow && !outFull_.isNull()) {
          { GpuZoneScope gpuZone(dev_, "rt_lp_giao"); dispatchRtPass(view, curSrc, outFull_, true, lpFlags); lpRtActive_ = true; }
          bool ssrOk = false;
          { GpuZoneScope gpuZone(dev_, "ssr"); ssrOk = runSsr(outFull_); }
          partTarget_ = ssrOk ? ssr_ : outFull_;
        } else {
          { GpuZoneScope gpuZone(dev_, "rt_lp_giao"); dispatchRtPass(view, curSrc, ssr_, true, lpFlags); lpRtActive_ = true; }
          partTarget_ = ssr_;
        }
      } else if (ssrNow) {
        bool ssrOk = false;
        { GpuZoneScope gpuZone(dev_, "ssr"); ssrOk = runSsr(color_); }
        partTarget_ = ssrOk ? ssr_ : color_;
      } else {
        partTarget_ = color_;
      }
    } else if (rtScreenNow) {
      const bool lp = useLp;
      u32 flags = (rtRefl_ ? 1u : 0u) | (rtGi_ ? 2u : 0u) | (rtAo_ ? 4u : 0u) | ((rtLocalShadows_ && rtLocalLightCount_ > 0) ? 8u : 0u);
      if (lp && rtSun_) flags |= 16u;
      if (ssrNow && !outFull_.isNull()) {
        { GpuZoneScope gpuZone(dev_, lp ? "rt_lightprism" : "rt_screen"); dispatchRtPass(view, color_, outFull_, lp, flags); if (lp) lpRtActive_ = true; else rtReflActive_ = true; }
        bool ssrOk = false;
        { GpuZoneScope gpuZone(dev_, "ssr"); ssrOk = runSsr(outFull_); }
        partTarget_ = ssrOk ? ssr_ : outFull_;
      } else {
        { GpuZoneScope gpuZone(dev_, lp ? "rt_lightprism" : "rt_screen"); dispatchRtPass(view, color_, ssr_, lp, flags); if (lp) lpRtActive_ = true; else rtReflActive_ = true; }
        partTarget_ = ssr_;
      }
    } else if (ssrNow) {
      bool ssrOk = false;
      { GpuZoneScope gpuZone(dev_, "ssr"); ssrOk = runSsr(color_); }
      partTarget_ = ssrOk ? ssr_ : color_;
    } else {
      partTarget_ = color_;
    }
    if (!pdraws_.empty() && partReady_ && partEnabled_) { GpuZoneScope gpuZone(dev_, "particles"); renderParticles(); }
    // Luz volumetrica por cima do que ja foi desenhado (inclusive particulas); a saida vira a entrada do bloom.
    if (volOn_) { GpuZoneScope gpuZone(dev_, "volumetric"); if (runVolumetric(partTarget_)) partTarget_ = volOut_; }
    // Entrada do bloom e do FXAA = o alvo com as particulas (a saida do SSR, ou a cor, sem SSR).
    postIn_ = partTarget_;
    out_ = postIn_;
    if (bloomOn_ && !bloomA_.isNull() && !bloomThrPipe_.isNull()) { { GpuZoneScope gpuZone(dev_, "bloom"); runBloom(); } out_ = outFull_; }
    // FSR 1: amplia a imagem renderizada (w_ x h_) para o tamanho de saida pedido; a leitura (readback) passa a vir dela.
    fsrActive_ = false;
    if (fsrWant_ && (fsrOutW_ != w_ || fsrOutH_ != h_)) {
      rhi::TextureId up;
      if (fsr4Use_) { GpuZoneScope gpuZone(dev_, "fsr4"); up = runFsr4(); fsr4Ran_ = !up.isNull(); }
      if (up.isNull() && fsrOk_) up = fsr_.run(out_, w_, h_, fsrOutW_, fsrOutH_, fsrSharp_);   // sem FSR 4 (ou ele falhou): FSR 1 de sempre
      if (!up.isNull()) { out_ = up; fsrActive_ = true; }
      else {   // falhou: desliga o FSR 1 e avisa UMA vez (o chamador amplia pelo caminho normal)
        fsrOk_ = false;
        if (fsrWhy_.empty()) fsrWhy_ = "falha ao rodar o FSR 1";
        if (!fsrWarned_) { fsrWarned_ = true; debug().report("TOOL-W144", Severity::Warning, "FSR 1 desligado: " + fsrWhy_); }
      }
    }
    if (fxaaOn_ && fxaaReady_) { GpuZoneScope gpuZone(dev_, "fxaa"); runFxaa(); }
    postFxApplied_ = false;
    if (postFxOn_ && postFxReady_) { GpuZoneScope gpuZone(dev_, "Post-processing"); postFxApplied_ = runPostFx(); }
    releaseImports();
    drawCount_ = static_cast<u32>(opaquePlan_.batches.size()) + emDraws_ + (useDeferred ? static_cast<u32>(defFwdPlan_.batches.size()) : 0u);
  }

  bool readback(std::vector<u8>& rgba, u32& w, u32& h) { return dev_ && dev_->readTexture(out_, rgba, w, h); }
  int readbackAsync(int slot, std::vector<u8>& rgba, u32& w, u32& h) { return dev_ ? dev_->readTextureAsync(out_, slot, rgba, w, h) : -1; }
  void setBloom(bool on, f32 threshold, f32 strength) { bloomOn_ = on; bloomThr_ = threshold; bloomStr_ = strength; }
  // Filtro global de texturas: 0=Nearest, 1=Bilinear, 2=Trilinear, 3..6=Anisotropic 2x..16x (padrao 5 = 8x).
  void setTextureFilter(int mode) { texFilter_ = std::clamp(mode, 0, 6); }
  int textureFilter() const { return texFilter_; }
  void setFxaa(bool on) { fxaaOn_ = on; }
  bool fxaaReady() const { return fxaaReady_; }
  // Pos-processamento de imagem na GPU (mesma matematica de applyPostFx). Vale so para o proximo end(); passe PostFx inativo para desligar.
  void setPostFx(const PostFx& fx) { postFxOn_ = fx.active(); postFx_ = fx; }
  bool postFxReady() const { return postFxReady_; }
  bool postFxApplied() const { return postFxApplied_; }   // o ultimo end() ja aplicou o pos-processamento na imagem entregue
  void setAerialFog(const AerialFogSettings& f) { aerialFog_ = f; }
  void setSssPrismatic(bool enabled, Vec3 shadow, Vec3 neutral, Vec3 highlight, f32 wrap, f32 strength) {
    sssShadow_[0] = shadow.x; sssShadow_[1] = shadow.y; sssShadow_[2] = shadow.z; sssShadow_[3] = std::clamp(wrap, 0.f, 1.f);
    sssNeutral_[0] = neutral.x; sssNeutral_[1] = neutral.y; sssNeutral_[2] = neutral.z; sssNeutral_[3] = std::clamp(strength, 0.f, 1.f);
    sssHighlight_[0] = highlight.x; sssHighlight_[1] = highlight.y; sssHighlight_[2] = highlight.z; sssHighlight_[3] = enabled ? 1.f : 0.f;
  }
  void setSssProfiles(const SssProfileGPU* profiles, u32 count, bool anyPhysicalSss) {
    sssProfilesCpu_.fill(SssProfileGPU{});
    const u32 n = profiles ? std::min(count, 64u) : 0u;
    if (n > 0) std::memcpy(sssProfilesCpu_.data(), profiles, static_cast<size_t>(n) * sizeof(SssProfileGPU));
    sssCallerCount_ = n;
    sssCallerAnyPhysical_ = anyPhysicalSss;
    sssCallerSet_ = true;
    sssProfilesDirty_ = true;
  }
  bool sssAvailable() const { return sssReady_; }
  bool reversedZ() const { return reversedZ_; }

  // Escopo 06: pre-processamento em segundo plano (worker thread) + hot-reload atomico de pbr.hlsl / surface_common.hlsl.
  bool requestPbrHotReload() {
    if (!dev_ || dev_->backend() == rhi::Backend::GLES || hlslDir_.empty()) return false;
    if (shaderReloadBusy_) return false;
    shaderReloadBusy_ = true;
    const std::string dir = hlslDir_;
    shaderReloadFut_ = std::async(std::launch::async, [dir]() -> std::string {
      std::string out;
      if (!loadHlsl(dir, "pbr.hlsl", out)) return {};
      return out;
    });
    return true;
  }
  // Retorna 0 = nada pronto, 1 = hot-reload aplicado com sucesso, -1 = erro de compilacao (mantem shaders anteriores intactos).
  int pollPbrHotReload(std::string* msgOut = nullptr) {
    if (!shaderReloadBusy_ || !shaderReloadFut_.valid()) return 0;
    if (shaderReloadFut_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return 0;
    shaderReloadBusy_ = false;
    const std::string src = shaderReloadFut_.get();
    if (!dev_ || src.empty()) {
      if (msgOut) *msgOut = "Shader reload failed: could not read pbr.hlsl / surface_common.hlsl";
      return -1;
    }
    const std::size_t errBefore = debug().count(Severity::Error);
    rhi::ShaderDesc vs; vs.stage = rhi::ShaderStage::Vertex; vs.entry = "VSMain"; vs.name = "pbr.vs"; vs.source = src; vs.separateSamplers = true;
    rhi::ShaderDesc ps; ps.stage = rhi::ShaderStage::Pixel; ps.entry = "PSMain"; ps.name = "pbr.ps"; ps.source = src; ps.separateSamplers = true;
    rhi::ShaderDesc emi = ps; emi.entry = "EmissionPS"; emi.name = "pbr.emi";
    const rhi::ShaderId nVs = dev_->createShader(vs);
    const rhi::ShaderId nPs = dev_->createShader(ps);
    const rhi::ShaderId nEmi = dev_->createShader(emi);
    rhi::ShaderId nVsEm = kNullHandle;
    if (emReady_) { rhi::ShaderDesc evs = vs; evs.entry = "VSMainEm"; evs.name = "pbr.vsem"; nVsEm = dev_->createShader(evs); }
    auto drop = [&](rhi::ShaderId s) { if (!s.isNull()) dev_->destroy(s); };
    auto dropP = [&](rhi::PipelineId p) { if (!p.isNull()) dev_->destroy(p); };
    if (nVs.isNull() || nPs.isNull() || nEmi.isNull() || (emReady_ && nVsEm.isNull()) || debug().count(Severity::Error) > errBefore) {
      drop(nVs); drop(nPs); drop(nEmi); drop(nVsEm);
      if (msgOut) *msgOut = "Shader compile error (previous working shaders kept active; see Console)";
      return -1;
    }
    rhi::PipelineDesc pd; pd.vs = nVs; pd.ps = nPs; pd.name = "pbr"; pd.depthReverse = reversedZ_;
    pd.layout = {{3, 0}, {3, 12}, {2, 24}}; pd.vertexStride = 32; pd.instanceIndexSlot = true;
    pd.uniformNames = pbrUniformNames(); pd.textureNames = pbrTextureNames(normalSlot_); pd.storageNames = pbrStorageNames();
    pd.immutableSamplers = pbrImmutableSamplers();
    pd.color = colorFmt_;
    const rhi::PipelineId nPipe = dev_->createPipeline(pd);
    rhi::PipelineDesc dd = pd; dd.name = "pbr_ds"; dd.cull = rhi::CullMode::None;
    const rhi::PipelineId nPipeDs = dev_->createPipeline(dd);
    rhi::PipelineDesc td = pd; td.name = "transparent"; td.blend = true; td.depthWrite = false;
    const rhi::PipelineId nTrans = dev_->createPipeline(td);
    rhi::PipelineDesc tds = td; tds.name = "transparent_ds"; tds.cull = rhi::CullMode::None;
    const rhi::PipelineId nTransDs = dev_->createPipeline(tds);
    rhi::PipelineDesc ed; ed.vs = nVs; ed.ps = nEmi; ed.name = "emission"; ed.depthWrite = false; ed.depthTest = true; ed.depthReverse = reversedZ_;
    ed.layout = pd.layout; ed.vertexStride = pd.vertexStride; ed.instanceIndexSlot = true; ed.color = rhi::Format::RGBA16F;
    ed.uniformNames = {"FrameBuffer"}; ed.storageNames = {"Instances"};
    const rhi::PipelineId nEmiPipe = dev_->createPipeline(ed);
    rhi::PipelineId nPipeEm = kNullHandle, nPipeEmDs = kNullHandle;
    if (emReady_) {
      rhi::PipelineDesc ep = pd; ep.vs = nVsEm; ep.name = "pbr_em"; ep.storageNames = pbrStorageNames(); ep.storageNames.push_back("VisIdx");
      nPipeEm = dev_->createPipeline(ep);
      rhi::PipelineDesc eds = ep; eds.name = "pbr_em_ds"; eds.cull = rhi::CullMode::None;
      nPipeEmDs = dev_->createPipeline(eds);
    }
    if (nPipe.isNull() || nTrans.isNull() || nEmiPipe.isNull() || (emReady_ && (nPipeEm.isNull() || nPipeEmDs.isNull()))) {
      dropP(nPipe); dropP(nPipeDs); dropP(nTrans); dropP(nTransDs); dropP(nEmiPipe); dropP(nPipeEm); dropP(nPipeEmDs);
      drop(nVs); drop(nPs); drop(nEmi); drop(nVsEm);
      if (msgOut) *msgOut = "Pipeline creation error during shader hot-reload (previous shaders kept)";
      return -1;
    }
    // Troca atomica: libera handles antigos e ativa os novos pipelines
    dropP(pipe_); dropP(pipeDs_); dropP(transPipe_); dropP(transPipeDs_); dropP(emiPipe_);
    drop(vs_); drop(ps_); drop(emiPs_);
    pipe_ = nPipe; pipeDs_ = nPipeDs; transPipe_ = nTrans; transPipeDs_ = nTransDs; emiPipe_ = nEmiPipe;
    vs_ = nVs; ps_ = nPs; emiPs_ = nEmi;
    if (emReady_) {
      dropP(pipeEm_); dropP(pipeEmDs_); drop(vsEm_);
      pipeEm_ = nPipeEm; pipeEmDs_ = nPipeEmDs; vsEm_ = nVsEm;
    }
    if (msgOut) *msgOut = "Shader hot-reload OK (pbr.hlsl + surface_common.hlsl)";
    return 1;
  }
  // ---- FSR 1 (upscale na GPU) ----
  // Pede (on) que end() amplie a cena renderizada em w x h para outW x outH com EASU + RCAS (sharpness 0..1).
  // So vale se fsr1Available(); se o chamador pedir sem suporte, avisa UMA vez e a imagem sai no tamanho de render.
  void setFsr1(bool on, f32 sharpness, u32 outW, u32 outH) {
    fsrWant_ = on; fsrSharp_ = sharpness; fsrOutW_ = outW; fsrOutH_ = outH;
    if (on && !fsrOk_ && !fsrWarned_) { fsrWarned_ = true; debug().report("TOOL-W144", Severity::Warning, "FSR 1 indisponivel neste backend: " + (fsrWhy_.empty() ? std::string("sem suporte") : fsrWhy_)); }
  }
  // O backend e os shaders suportam o FSR 1.
  bool fsr1Available() const { return fsrOk_; }

  // ---- FSR 4 (FidelityFX, Vulkan; docs/planos/motion_vectors.md passo 6b) ----
  // Entradas de um despacho do upscaler: texturas do RHI (o dono do backend as converte em imagens nativas), tudo em resolucao de render
  // exceto `output` (saida). Velocidade em UV (uvAnterior - uvAtual, y para baixo, SEM jitter): o FFX recebe motionScale = renderSize.
  struct Fsr4Frame {
    rhi::TextureId color, depth, motion, output;
    u32 renderW = 0, renderH = 0, outW = 0, outH = 0;
    f32 jitterX = 0.f, jitterY = 0.f;     // pixels de render, -0.5..0.5 (a projecao ja leva esse jitter)
    f32 deltaMs = 16.6f, nearZ = 0.1f, farZ = 100.f, fovY = 1.f;
    bool reset = false;                   // primeiro quadro, corte de camera, troca de cena, mudanca de tamanho, troca de vista
    bool depthInverted = false;           // Reversed-Z (o contexto FFX precisa ser criado com DEPTH_INVERTED)
  };
  // O renderer nao conhece o FFX: quem liga o upscaler (o editor) entrega o despacho e, se quiser, a contagem de fases do FFX.
  struct Fsr4Backend {
    std::function<bool(const Fsr4Frame&)> dispatch;          // nulo = sem FSR 4 nativo; devolve false se falhou (o renderer cai no FSR 1 e para de tentar)
    std::function<int(u32 renderW, u32 outW)> phaseCount;    // opcional: fases de jitter do FFX; sem ela usa a mesma conta do FFX (render::fsrJitterPhaseCount)
  };
  void setFsr4Backend(Fsr4Backend b) { fsr4_ = std::move(b); fsr4Failed_ = false; }
  // Liga o FSR 4 neste quadro (vale se o backend existe, setFsr1 pediu upscale e o render e menor que a saida). Desligado: nada muda.
  void setFsr4Wanted(bool on) { fsr4Wanted_ = on; }
  // Texturas de pos-processo criadas desde o inicio (Q-006). Em regime estavel o delta por quadro deve ser 0.
  u64 postTargetCreates() const { return sunVisLru_.creates() + fxaaLru_.creates() + postFxLru_.creates() + ssrHalfLru_.creates() + volHalfLru_.creates() + volBlurLru_.creates() + volLru_.creates() + gtaoRawLru_.creates() + gtaoBlurLru_.creates() + giHalfLru_.creates() + giBlurLru_.creates() + giLru_.creates() + fsr4Lru_.creates(); }
  bool fsr4Active() const { return fsr4Ran_; }             // o ultimo end() usou o FSR 4
  bool fsr4Jittering() const { return fsr4Use_; }          // o ultimo begin() aplicou jitter a projecao
  void fsr4JitterPixels(f32& x, f32& y) const { x = fsr4JitPx_[0]; y = fsr4JitPx_[1]; }
  void cameraJitterNdc(f32& x, f32& y) const { x = cam_.jitterX; y = cam_.jitterY; }
  // O ultimo end() entregou a imagem ampliada pelo FSR 1 (o readback tem outW x outH).
  bool fsr1Active() const { return fsrActive_; }
  const std::string& fsr1Why() const { return fsrWhy_; }
  rhi::TextureId colorTarget() const { return color_; }
  rhi::TextureId outputTexture() const { return out_; }   // alvo final (color_ ou fsrOut_), pronto para Zero-Copy na UI GPU
  rhi::TextureId depthTarget() const { return depth_; }
  // ---- Vetores de movimento (docs/planos/motion_vectors.md) ----
  // Um consumidor (acumulacao temporal do RT, FSR 4) liga com true; desligado (padrao) nada e criado nem desenhado. Vale a partir do
  // proximo end(). Precisa do GBuf (o prepasso roda sozinho se for preciso); camera ortografica fica sem velocidade.
  void setMotionVectorsWanted(bool on) { mvWanted_ = on; }
  // Acumulacao temporal do RT (passo 6a): peso minimo do quadro atual no blend (0.1 padrao; 1 = sem blend, mas com a semente por quadro:
  // so para teste/medicao do ruido bruto). rtAccumHistoryUsed(): o ultimo passe de acumulacao usou historia (falso no 1o quadro e apos reset).
  void setRtTemporalAlpha(f32 a) { rtTemporalAlpha_ = std::clamp(a, 0.02f, 1.f); }
  bool rtAccumHistoryUsed() const { return rtAccumUsed_; }
  // Q-199: captura do dataset do denoiser. Com armed = true, o proximo passe de RT com GI/AO (da vista pedida) roda SEM acumulacao
  // temporal e com a semente `seed`, e entrega o GI/AO bruto de 1 quadro (+ GBuf e cor pre-RT se wantAux). Parado, nada muda.
  struct RtDumpCap {
    bool armed = false, ready = false, fail = false, wantAux = false;
    u32 seed = 0;
    int view = -1;                    // -1 = qualquer vista; depois do 1o quadro o comando fixa a vista
    u32 w = 0, h = 0, fullW = 0, fullH = 0;
    bool lp = false;
    std::vector<f32> giao;            // w*h*4: rgb = GI somado, a = fator de AO (RtPixelOut.giAo)
    std::vector<f32> depth, normal, base, mat;   // w*h*{1,3,3,2}: profundidade de view, normal view-space, cor lit pre-RT, rough/metal
    f32 eye[3]{}, right[3]{}, up[3]{}, fwd[3]{}, proj[2]{};
    f32 denoiseStrength = 0.f; bool denoiseOn = false;
    std::string settings;             // trecho JSON com as configuracoes de RT
  };
  RtDumpCap& rtDump() { return rtDump_; }
  // Vista que vai desenhar neste quadro (0 = Scene, 1 = Game): cada uma guarda o proprio viewProj anterior. Chamar antes de begin().
  void setMotionView(int vi) { mvView_ = std::clamp(vi, 0, kMvViews - 1); }
  // Esquece o quadro anterior de todas as vistas (troca de cena, corte de camera conhecido): o proximo quadro sai com velocidade zero.
  void resetMotionHistory() { for (auto& h : mvHist_) h.reset(); resetMotionObjects(); }
  // Chave estavel do objeto para os draw()/drawMirror() seguintes (0 = sem rastreio). So conta com consumidor de velocidade; o editor
  // chama antes de cada entidade da lista da CPU. Pecas do mesmo objeto recebem a ordem de desenho como sufixo.
  void setMotionKey(u64 key) { mvKey_ = key; mvKeyOrd_ = 0; }
  // Teleporte / troca de cena: esquece as matrizes anteriores dos objetos da CPU (o quadro seguinte tem velocidade de objeto zero).
  void resetMotionObjects() { for (auto& m : mvPrevCpu_) m.clear(); }
  size_t motionCpuTracked() const { size_t n = 0; for (const auto& m : mvPrevCpu_) n += m.prev.size() + m.next.size(); return n; }
  // Alvo RG16F de velocidade em resolucao de render (convencao em motion_vectors.hpp); nulo se o ultimo end() nao gerou velocidade.
  rhi::TextureId motionTexture() const { return mvActive_ ? mvTex_ : kNullHandle; }
  // O passe de velocidade rodou no ultimo end() (nulo = nao houve passe nenhum).
  bool motionPassRan() const { return mvActive_; }
  // Quantos objetos em movimento do EM foram desenhados no passe de velocidade do ultimo end().
  u32 motionObjectsDrawn() const { return mvObjDrawn_; }
  u32 width() const { return w_; }
  u32 height() const { return h_; }
  u32 draws() const { return drawCount_; }
  // ---- Culling de frustum na GPU (compute + draw indireto), fase 1: so o passe opaco principal ----
  // Liga/desliga. Mesmo ligado, so vale se o backend tem compute+indirect e o shader foi criado (gpuCullActive()).
  void setGpuCulling(bool on) { gpuCull_ = on; }
  bool gpuCullActive() const { return gpuCull_ && dev_ && !cullPipe_.isNull() && !cullCb_.isNull(); }
  // O ultimo quadro usou o caminho GPU no passe opaco.
  bool gpuCullUsedLastFrame() const { return gpuCullFrame_; }
  // Opacos visiveis pelo frustum da CPU no ultimo quadro (referencia para comparar com a GPU).
  u32 cpuVisibleOpaque() const { return cpuVisibleOpaque_; }
  // Le da GPU (espera o fim do quadro: so para teste/bench) a soma de instanceCount dos draws indiretos do ultimo quadro.
  bool readGpuVisibleCount(u32& out) {
    out = 0;
    if (!gpuCullFrame_ || !dev_) return false;
    std::vector<u8> raw;
    const size_t nb = opaquePlan_.batches.size();
    if (!dev_->readBuffer(drawArgs_, raw) || raw.size() < nb * sizeof(rhi::DrawIndexedIndirectArgs)) return false;   // args finais (frustum + oclusao)
    for (size_t i = 0; i < nb; ++i) {
      rhi::DrawIndexedIndirectArgs a{};
      std::memcpy(&a, raw.data() + i * sizeof a, sizeof a);
      out += a.instanceCount;
    }
    return true;
  }
  // Medicao (TOOL_BENCH_SYNC=1): espera a GPU terminar o trabalho enviado, lendo de volta um buffer pequeno (args indiretos do ultimo
  // quadro; a leitura faz WaitForIdle). Sem isto o tempo por quadro e so o da CPU: com a CPU quase ociosa a GPU fica atras na fila.
  bool benchSync() {
    if (!dev_) return false;
    std::vector<u8> raw;
    if (persistReady_ && !persistArgs_.isNull()) return dev_->readBuffer(persistArgs_, raw);
    if (!emDrawArgs_.isNull()) return dev_->readBuffer(emDrawArgs_, raw);
    if (!drawArgs_.isNull()) return dev_->readBuffer(drawArgs_, raw);
    if (!cullArgsBuf_.isNull()) return dev_->readBuffer(cullArgsBuf_, raw);
    return false;
  }
  size_t cachedMeshes() const { return meshes_.size(); }
  const render::RenderViewStats& renderStats() const { return stats_; }
  const LightPrism::ClusterSystem* clusters() const { return clusters_.get(); }
  // Total de uploads do BatchCB desde a criacao (um por lote desenhado). Diferenca entre dois quadros = uploads por quadro.
  u64 batchCbUploads() const { return batchCbUploads_; }

  // ---- Oclusao por GPU (HiZ), docs/planos/34_OCLUSAO_GPU.md ----
  // Segundo estagio do culling dos opacos: depois do frustum, desenha os oclusores (filtro de 8 px) num alvo R32F de profundidade
  // linear, reduz a piramide HiZ (maximo por nivel) e testa a esfera de cada instancia contra ela. Conservador: na duvida, visivel.
  // Precisa do culling GPU ativo no quadro (compute + indirect) e de camera em perspectiva.
  void setGpuOcclusion(bool on) { gpuOcc_ = on; }
  // Os shaders e pipelines da oclusao existem (backend com compute + indirect, nao GL).
  bool gpuOcclusionAvailable() const { return dev_ && occReady_; }
  // O ultimo quadro rodou o teste de oclusao na GPU.
  bool gpuOcclusionUsedLastFrame() const { return gpuOccFrame_ || emOccFrame_; }
  // Le da GPU (espera o fim do quadro: so teste/bench) a posicao mundial (translacao da matriz) de cada instancia que o desenho
  // indireto final do passe opaco vai desenhar. Serve para conferir a oclusao objeto a objeto.
  bool readGpuVisiblePositions(std::vector<std::array<f32, 3>>& out) {
    out.clear();
    if (!gpuCullFrame_ || !dev_) return false;
    std::vector<u8> args, inst;
    const size_t nb = opaquePlan_.batches.size();
    if (!dev_->readBuffer(drawArgs_, args) || args.size() < nb * sizeof(rhi::DrawIndexedIndirectArgs)) return false;
    if (!dev_->readBuffer(drawCompact_, inst)) return false;
    for (size_t i = 0; i < nb; ++i) {
      rhi::DrawIndexedIndirectArgs a{};
      std::memcpy(&a, args.data() + i * sizeof a, sizeof a);
      for (u32 j = 0; j < a.instanceCount; ++j) {
        const size_t at = (static_cast<size_t>(opaquePlan_.batches[i].first) + j) * sizeof(InstanceGPU);
        if (at + sizeof(InstanceGPU) > inst.size()) return false;
        f32 world[16];
        std::memcpy(world, inst.data() + at, sizeof world);
        out.push_back({world[12], world[13], world[14]});
      }
    }
    return true;
  }

  // Libera a textura da GPU de um Texture::id que saiu do cache da CPU (recarga/edicao). Sem isso ficava orfa ate o fim.
  void forgetTexture(u64 id) {
    if (!dev_) return;
    bool erased = false;
    for (auto m : {render::MipMode::Color, render::MipMode::Normal, render::MipMode::AlphaCutoff}) {
      auto it = texs_.find({id, m});
      if (it != texs_.end()) { dev_->destroy(it->second); texs_.erase(it); erased = true; }
    }
    if (erased) emGroupSerial_ = ~0ull;   // os grupos do Entity Manager guardam handles de textura: refaz
  }
  size_t cachedTextures() const { return texs_.size(); }

  void forget(const Mesh& m) {
    auto it = meshes_.find(&m);
    if (it == meshes_.end()) return;
    dev_->destroy(it->second.vertex); dev_->destroy(it->second.index); meshes_.erase(it);
    emAccelValid_ = false;
  }

private:
  void recordDraw(rhi::ICommandList& commands, render::RenderPassId pass, u32 indexCount, u32 instances, u32 firstInstance = 0) {
    commands.drawIndexed(indexCount, instances, firstInstance);
    stats_.passes[static_cast<std::size_t>(pass)].recordDraw(indexCount, instances);
  }

  // blas e mutavel: e construido sob demanda (ensureBlas) a partir de um Draw, que guarda a malha como const.
  struct GpuMesh { rhi::BufferId vertex, index; mutable rhi::AccelId blas; u32 count = 0; const void* posKey = nullptr; size_t nVert = 0, nIdx = 0, vCap = 0, iCap = 0; u64 lastUse = 0; u32 rev = 0; bool dynamic = false; bool rewritable = false; render::SphereBounds bounds; Vec3 halfExtents{}; };
  struct Draw { const GpuMesh* mesh; Mat4 world; Material mat; rhi::TextureId tex; f32 tw, th; rhi::TextureId ntex; bool shadowOnly = false; /* entra so na lista de sombra: o Entity Manager desenha o opaco */ u64 mkey = 0; /* chave de movimento (0 = sem rastreio) */ };
  // Chave de lote de textura: nearest (1 bit) + albedo (31 bits) + normal map (31 bits) + dupla face (1 bit).
  // Instancias com chaves diferentes nunca entram no mesmo lote (textura/sampler/pipeline mudam por lote).
  static u64 textureKey(const Draw& d) {
    auto pack = [](const rhi::TextureId& t) -> u64 { return t.isNull() ? 0u : (static_cast<u64>(t.generation & 0x7FFFu) << 16) | (t.index & 0xFFFFu); };
    return (static_cast<u64>(d.mat.textureNearest ? 1u : 0u) << 63) | (pack(d.tex) << 32) | (pack(d.ntex) << 1) | (d.mat.doubleSided ? 1u : 0u);
  }
  template <typename T, typename = void> struct HasSssMode : std::false_type {};
  template <typename T> struct HasSssMode<T, std::void_t<decltype(std::declval<const T&>().mode)>> : std::true_type {};
  template <typename T, typename = void> struct HasSssProfileIdx : std::false_type {};
  template <typename T> struct HasSssProfileIdx<T, std::void_t<decltype(std::declval<const T&>().profileIdx)>> : std::true_type {};
  template <typename T, typename = void> struct HasSssToGpu : std::false_type {};
  template <typename T> struct HasSssToGpu<T, std::void_t<decltype(std::declval<const T&>().toGpu())>> : std::true_type {};

  static u8 localSssMode(const Material::LocalSss& s) {
    if constexpr (HasSssMode<Material::LocalSss>::value) {
      if (s.mode != 0) return static_cast<u8>(std::clamp(s.mode, 0, 2));
    }
    return s.enabled ? 2u : 0u;
  }
  static u8 localSssProfileIdx(const Material::LocalSss& s) {
    if constexpr (HasSssProfileIdx<Material::LocalSss>::value) {
      return s.profileIdx;
    } else {
      (void)s;
      return 0u;
    }
  }
  static SssProfileGPU localSssToGpu(const Material::LocalSss& s) {
    const u8 m = localSssMode(s);
    if (m == 0u) return SssProfileGPU{};
    if constexpr (HasSssToGpu<Material::LocalSss>::value && HasSssMode<Material::LocalSss>::value) {
      if (s.mode != 0) return s.toGpu();
    }
    SssProfileGPU g{};
    g.p0[0] = 2.f;
    g.p2[0] = s.shadow.x; g.p2[1] = s.shadow.y; g.p2[2] = s.shadow.z; g.p2[3] = std::clamp(s.wrap, 0.f, 1.f);
    g.p3[0] = s.neutral.x; g.p3[1] = s.neutral.y; g.p3[2] = s.neutral.z; g.p3[3] = std::clamp(s.strength, 0.f, 1.f);
    g.p4[0] = s.highlight.x; g.p4[1] = s.highlight.y; g.p4[2] = s.highlight.z; g.p4[3] = 0.f;
    return g;
  }
  struct SssMaskDraw { const GpuMesh* mesh = nullptr; Mat4 world{}; Vec3 scatterColor{1.f, 0.35f, 0.2f}; f32 radius = 0.012f; bool doubleSided = false; };
  void prepareSssFrame(const render::Frustum& cameraFrustum) {
    frameSssProfiles_ = sssProfilesCpu_;
    if (sssCallerCount_ == 0u) frameSssProfiles_[0] = SssProfileGPU{};
    u32 nextSlot = std::max<u32>(1u, sssCallerCount_);
    const u32 autoBase = nextSlot;
    bool anyPhys = sssCallerAnyPhysical_ || !sssMaskDraws_.empty();
    auto assignSlot = [&](const Material::LocalSss& s) -> u8 {
      const u8 idx = localSssProfileIdx(s);
      if (idx > 0u && idx < 64u) {
        const SssProfileGPU& prof = frameSssProfiles_[idx];
        if (prof.p0[0] > 0.5f && prof.p0[0] < 1.5f) anyPhys = true;
        return idx;
      }
      if (localSssMode(s) == 0u) return 0u;
      const SssProfileGPU g = localSssToGpu(s);
      if (g.p0[0] > 0.5f && g.p0[0] < 1.5f) anyPhys = true;
      for (u32 k = autoBase; k < nextSlot; ++k) {
        if (std::memcmp(&frameSssProfiles_[k], &g, sizeof g) == 0) return static_cast<u8>(k);
      }
      if (nextSlot < 64u) {
        frameSssProfiles_[nextSlot] = g;
        return static_cast<u8>(nextSlot++);
      }
      return 0u;
    };
    drawSssSlots_.assign(draws_.size(), 0u);
    for (size_t i = 0; i < draws_.size(); ++i) {
      const Draw& d = draws_[i];
      if (d.shadowOnly) continue;
      const u8 slot = assignSlot(d.mat.localSss);
      drawSssSlots_[i] = slot;
      if (slot > 0u) {
        const SssProfileGPU& prof = frameSssProfiles_[slot];
        if (prof.p0[0] > 0.5f && prof.p0[0] < 1.5f) {
          const render::SphereBounds wb = render::transformSphere(d.world.m, d.mesh->bounds);
          if (render::sphereInFrustum(cameraFrustum, wb)) {
            sssMaskDraws_.push_back({d.mesh, d.world, {prof.p1[0], prof.p1[1], prof.p1[2]}, prof.p0[1], d.mat.doubleSided});
          }
        }
      }
    }
    tdrawSssSlots_.assign(tdraws_.size(), 0u);
    for (size_t i = 0; i < tdraws_.size(); ++i) {
      tdrawSssSlots_[i] = assignSlot(tdraws_[i].mat.localSss);
    }
    anyPhysicalSss_ = anyPhys || !sssMaskDraws_.empty();
    if (!sssProfilesBuf_.isNull() && (nextSlot > autoBase || sssCallerSet_ || sssProfilesDirty_)) {
      GpuZoneScope z(dev_, "upload");
      dev_->updateBuffer(sssProfilesBuf_, frameSssProfiles_.data(), frameSssProfiles_.size() * sizeof(SssProfileGPU));
      sssProfilesDirty_ = false;
    }
  }
  void ensureSssTargets() {
    if (!dev_) return;
    const u64 key = (static_cast<u64>(w_) << 32) | h_;
    auto it = targets_.find(key);
    if (it == targets_.end()) return;
    if (it->second.sssMask.isNull()) it->second.sssMask = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA16F, true}, nullptr);
    if (it->second.sssTmp.isNull()) it->second.sssTmp = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA16F, true}, nullptr);
    sssMask_ = it->second.sssMask;
    sssTmp_ = it->second.sssTmp;
  }
  void runSssSeparable(const Mat4& view, const Mat4& proj) {
    if (!sssReady_ || sssMaskDraws_.empty() || gbuf_.isNull()) return;
    ensureSssTargets();
    if (sssMask_.isNull() || sssTmp_.isNull()) return;
    sssMaskInstCpu_.resize(sssMaskDraws_.size());
    for (size_t i = 0; i < sssMaskDraws_.size(); ++i) {
      const SssMaskDraw& d = sssMaskDraws_[i];
      sssMaskInstCpu_[i].world = d.world;
      sssMaskInstCpu_[i].scatterRadius[0] = std::max(d.scatterColor.x, 0.f);
      sssMaskInstCpu_[i].scatterRadius[1] = std::max(d.scatterColor.y, 0.f);
      sssMaskInstCpu_[i].scatterRadius[2] = std::max(d.scatterColor.z, 0.f);
      sssMaskInstCpu_[i].scatterRadius[3] = std::max(d.radius, 0.f);
    }
    if (!ensureBuffer(sssMaskInstBuf_, sssMaskInstCap_, sssMaskInstCpu_.size(), sizeof(SssMaskInstGPU))) return;
    dev_->updateBuffer(sssMaskInstBuf_, sssMaskInstCpu_.data(), sssMaskInstCpu_.size() * sizeof(SssMaskInstGPU));

    SssSeparableCB cb{};
    cb.viewProj = proj * view;
    cb.screenInfo[0] = static_cast<f32>(w_);
    cb.screenInfo[1] = static_cast<f32>(h_);
    cb.screenInfo[2] = cam_.ortho
      ? (static_cast<f32>(h_) / std::max(cam_.orthoHeight, 1e-3f))
      : (0.5f * static_cast<f32>(h_) * proj.m[1][1]);
    cb.screenInfo[3] = cam_.ortho ? 1.f : 0.f;
    dev_->updateBuffer(sssCb_, &cb, sizeof cb);

    {
      auto c = dev_->beginCommands();
      c->begin(sssMask_, depth_, 0.f, 0.f, 0.f, 0.f, rhi::kDepthLoad);
      rhi::PipelineId cur = sssMaskPipe_;
      c->setPipeline(cur);
      c->setUniform(0, sssCb_);
      c->setStorage(0, sssMaskInstBuf_);
      for (size_t i = 0; i < sssMaskDraws_.size(); ++i) {
        const SssMaskDraw& d = sssMaskDraws_[i];
        const rhi::PipelineId want = (d.doubleSided && !sssMaskPipeDs_.isNull()) ? sssMaskPipeDs_ : sssMaskPipe_;
        if (want != cur) {
          cur = want;
          c->setPipeline(cur);
          c->setUniform(0, sssCb_);
          c->setStorage(0, sssMaskInstBuf_);
        }
        c->setVertexBuffer(d.mesh->vertex);
        c->setIndexBuffer(d.mesh->index);
        if (!identityInstBuf_.isNull()) c->setInstanceBuffer(identityInstBuf_);
        c->drawIndexed(d.mesh->count, 1, static_cast<u32>(i));
      }
      c->end(); dev_->submit(*c);
    }

    cb.blurDir[0] = 1.f; cb.blurDir[1] = 0.f;
    dev_->updateBuffer(sssCb_, &cb, sizeof cb);
    fullscreenPass(sssTmp_, sssBlurHPipe_, sssCb_, {sssMask_, gbuf_, color_});

    cb.blurDir[0] = 0.f; cb.blurDir[1] = 1.f;
    dev_->updateBuffer(sssCb_, &cb, sizeof cb);
    fullscreenPass(color_, sssBlurVPipe_, sssCb_, {sssMask_, gbuf_, sssTmp_});
  }
  struct ShadowQueue { BatchPlan plan; std::vector<const Draw*> orderedDraws; size_t instanceBase = 0; };
  struct PointFaceSignature { u64 light = 0, casters = 0; bool operator==(const PointFaceSignature&) const = default; };
  struct PointFaceCache { PointFaceSignature signature{}; bool valid = false, targetResetPending = false, renderFailed = false; };
  struct Target { rhi::TextureId color, depth, gbuf, aoRaw, ao, bloomA, bloomB, out, glow, ssr, motion, fsrDepth, sssMask, sssTmp, defGbuf0, defGbuf1, defGbuf2, defDepth; u64 lastUse = 0; };   // motion: RG16F; sssMask/sssTmp: RGBA16F; defGbuf*/defDepth: lazy-created for Deferred
  struct Imports { rhi::BufferId points, spots, globals, sun, grid, cells, indices; };

  static Mat4 toTool(const LightPrism::Mat4& m) { Mat4 r; for (int c = 0; c < 4; ++c) for (int k = 0; k < 4; ++k) r.m[c][k] = m.m[k][c]; return r; }

  static render::SphereBounds meshSphere(const Mesh& m, Vec3* outHalfExtents = nullptr) {
    if (outHalfExtents) *outHalfExtents = {};
    if (m.pos.empty()) return {};
    Vec3 lo = m.pos.front(), hi = m.pos.front();
    auto finite = [](Vec3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); };
    if (!finite(lo)) return {};
    for (Vec3 p : m.pos) {
      if (!finite(p)) return {};
      lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
      hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    const Vec3 center{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f};
    f32 radius2 = 0.f;
    for (Vec3 p : m.pos) {
      const Vec3 d = p - center;
      radius2 = std::max(radius2, dot(d, d));
    }
    const f32 radius = std::sqrt(radius2);
    if (!finite(center) || !std::isfinite(radius)) return {};
    if (outHalfExtents) *outHalfExtents = {(hi.x - lo.x) * 0.5f, (hi.y - lo.y) * 0.5f, (hi.z - lo.z) * 0.5f};
    return {{center.x, center.y, center.z}, radius, true};
  }

  void buildShadowQueue(ShadowQueue& queue, const render::Frustum& frustum, bool csm,
                       const std::vector<const Draw*>& casters, bool appendInstances = true, f32 texelWorld = 0.f) {
    shadowItemsScratch_.clear();
    shadowDrawsScratch_.clear();
    queue.orderedDraws.clear();
    queue.plan.order.clear();
    queue.plan.batches.clear();
    queue.instanceBase = 0;
    const size_t n = casters.size();
    shadowDrawsScratch_.reserve(n);
    for (size_t i = 0; i < n; ++i) {
      if (!render::sphereInFrustumSides(frustum, shadowCasterBounds_[i])) continue;
      // CSM: caster menor que 1 texel da cascata nao deixa sombra visivel (so vale com bounds validos)
      if (csm && texelWorld > 0.f && shadowCasterBounds_[i].valid && shadowCasterBounds_[i].radius * 2.f < texelWorld) continue;
      shadowDrawsScratch_.push_back(casters[i]);
    }
    planQueuedBatches(shadowDrawsScratch_, shadowItemsScratch_, queue.plan, [csm](const Draw* d) {
      return BatchItem{reinterpret_cast<u64>(d->mesh), (csm && d->mat.doubleSided) ? 1u : 0u};
    }, 4096);
    queue.orderedDraws.reserve(queue.plan.order.size());
    for (u32 index : queue.plan.order) {
      queue.orderedDraws.push_back(shadowDrawsScratch_[index]);
    }
    if (appendInstances) appendShadowInstances(queue);
  }

  void appendShadowInstances(ShadowQueue& queue) {
    const size_t base = shadowInstances_.size();
    const size_t n = queue.orderedDraws.size();
    queue.instanceBase = base;
    if (n == 0) return;
    shadowInstances_.resize(base + n);
    if (n >= 2048) {
      tool::parallelFor(n, 512, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) shadowInstances_[base + i] = {queue.orderedDraws[i]->world};
      });
    } else {
      for (size_t i = 0; i < n; ++i) shadowInstances_[base + i] = {queue.orderedDraws[i]->world};
    }
  }

  PointFaceSignature pointShadowFaceSignature(const ShadowLight& light, u32 face, const ShadowQueue& queue) const {
    std::uint64_t lightHash = 1469598103934665603ull;
    std::uint64_t casterHash = 1469598103934665603ull;
    auto mixLightU = [&](std::uint64_t value) { lightHash ^= value; lightHash *= 1099511628211ull; };
    auto mixLightF = [&](float value) { std::uint32_t bits; std::memcpy(&bits, &value, sizeof bits); mixLightU(bits); };
    auto mixCasterU = [&](std::uint64_t value) { casterHash ^= value; casterHash *= 1099511628211ull; };
    auto mixCasterF = [&](float value) { std::uint32_t bits; std::memcpy(&bits, &value, sizeof bits); mixCasterU(bits); };
    mixLightU(pointRes_); mixLightU(light.faces); mixLightU(static_cast<u64>(light.type)); mixLightU(face);
    mixLightF(light.position.x); mixLightF(light.position.y); mixLightF(light.position.z);
    mixLightF(light.range); mixLightF(light.nearZ);
    const Mat4& vp = light.vp[face];
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixLightF(vp.m[c][r]);
    for (const Draw* d : queue.orderedDraws) {
      mixCasterU(reinterpret_cast<std::uintptr_t>(d->mesh->posKey));
      mixCasterU(d->mesh->nVert); mixCasterU(d->mesh->nIdx); mixCasterU(d->mesh->rev); mixCasterU(d->mesh->count);
      if (d->mesh->dynamic) mixCasterU(frame_);
      for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixCasterF(d->world.m[c][r]);
    }
    return {lightHash, casterHash};
  }

  static void packVertices(const Mesh& m, std::vector<f32>& v) {
    const size_t n = m.pos.size();
    v.resize(n * 8);
    const bool hasUv = m.uv.size() == n * 2;
    f32* dst = v.data();
    for (size_t i = 0; i < n; ++i, dst += 8) {
      dst[0] = m.pos[i].x; dst[1] = m.pos[i].y; dst[2] = m.pos[i].z;
      dst[3] = m.normal[i].x; dst[4] = m.normal[i].y; dst[5] = m.normal[i].z;
      dst[6] = hasUv ? m.uv[2 * i] : 0.f;
      dst[7] = hasUv ? m.uv[2 * i + 1] : 0.f;
    }
  }

  void freeMesh(GpuMesh& g) {
    if (!g.vertex.isNull()) dev_->destroy(g.vertex);
    if (!g.index.isNull()) dev_->destroy(g.index);
    dev_->destroyAccel(g.blas);
    const u64 lu = g.lastUse; g = GpuMesh{}; g.lastUse = lu;
  }

  // BLAS da malha estatica para ray tracing (sombra por ray query). Constroi uma vez por upload e espera a GPU (uso pontual).
  // Malhas dinamicas (dynamicSlot) nao entram: o BLAS seria refeito a cada quadro. Sem suporte a RT, nao faz nada.
  rhi::AccelId ensureBlas(const GpuMesh& g) const {
    if (!g.blas.isNull() || g.dynamic || g.vertex.isNull() || g.index.isNull() || !dev_->supportsRayTracing() || g.nVert < 3) return g.blas;
    rhi::AccelGeometry geo;
    geo.vertices = g.vertex; geo.vertexStride = 32u; geo.vertexCount = static_cast<u32>(g.nVert);   // 8 floats por vertice: posicao no inicio
    geo.indices = g.index; geo.indexCount = static_cast<u32>(g.nIdx); geo.indices16 = false;
    g.blas = dev_->buildBlas(geo);
    return g.blas;
  }

  // TLAS do sol (passo 2 da sombra por raio na GPU): uma instancia por malha estatica desenhada neste quadro, com a matriz de
  // mundo. O `userId` da instancia e o indice do Draw em draws_ (o passo de sombra o usa para achar o objeto). Malhas dinamicas
  // ficam de fora (o BLAS seria refeito a cada quadro). Liga so com fr.rtShadows (rtSun_); sem isso o TLAS e liberado.
  void buildSunAccel() {
    const bool ddgiDxrWanted = ddgi2Wanted_ && ddgiDxrPipeReady_;
    const bool needInstBuf = rtRefl_ || rtGi_ || rtAo_ || rtLocalShadows_ || ddgiDxrWanted;
    const bool anyRt = (rtBackend_ != 1) && (rtSun_ || needInstBuf);
    if (!anyRt || !dev_->supportsRayTracing()) { releaseSunAccel(); return; }
    static const bool forceEvery = [] { const char* v = std::getenv("TOOL_RT_TLAS_EVERY_FRAME"); return v && v[0] == '1'; }();

    // Dirty check rapido de draws_ + EM antes de copiar/re-hashar O(N) instancias.
    u64 drawSig = 1469598103934665603ull;
    auto mixDrawU = [&](u64 v) { drawSig ^= v; drawSig *= 1099511628211ull; };
    auto mixDrawF = [&](f32 v) { u32 bits; std::memcpy(&bits, &v, sizeof bits); mixDrawU(bits); };
    mixDrawU(rtLayerMask_);
    mixDrawU(draws_.size());
    for (const Draw& d : draws_) {
      if (d.mesh->dynamic || d.mesh->count == 0) continue;
      mixDrawU((static_cast<u64>(d.mesh->vertex.generation) << 32) | d.mesh->vertex.index);
      mixDrawU((static_cast<u64>(d.mesh->index.generation) << 32) | d.mesh->index.index);
      mixDrawU(d.mesh->count);
      for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixDrawF(d.world.m[c][r]);
      mixDrawU(d.mat.castShadow ? 1u : 0u);
      mixDrawU(d.mat.doubleSided ? 1u : 0u);
      mixDrawF(d.mat.albedo.x); mixDrawF(d.mat.albedo.y); mixDrawF(d.mat.albedo.z); mixDrawF(d.mat.roughness);
      mixDrawF(d.mat.emissive.x); mixDrawF(d.mat.emissive.y); mixDrawF(d.mat.emissive.z); mixDrawF(d.mat.metallic);
    }

    const bool emActive = emFrame_ && em_;
    const bool needNonCasters = rtRefl_ || rtGi_ || rtAo_ || ddgiDxrWanted;
    const u64 cSer = emActive ? scene_.contentSerial() : 0ull;
    const u64 lSer = emActive ? scene_.layoutSerial() : 0ull;
    const u64 uid = emActive ? em_->uid() : 0ull;
    const bool emCacheHit = emActive
      ? (lastEmActive_ && emAccelValid_ && emAccelUid_ == uid && emAccelContentSerial_ == cSer && emAccelLayoutSerial_ == lSer &&
         emAccelNonCasters_ == needNonCasters && emAccelLayerMask_ == rtLayerMask_)
      : !lastEmActive_;
    if (emCacheHit && drawSig == lastDrawSig_ && !tlas_.isNull() && !(forceEvery && dev_->backend() == rhi::Backend::D3D12) &&
        (!needInstBuf || (!rtInstBuf_.isNull() && rtInstSig_ == tlasSig_))) {
      return;
    }

    accelInst_.clear();
    rtInstCpu_.clear();
    for (size_t i = 0; i < draws_.size(); ++i) {
      const Draw& d = draws_[i];
      if (d.mesh->dynamic || d.mesh->count == 0) continue;
      const rhi::AccelId blas = ensureBlas(*d.mesh);
      if (blas.isNull()) continue;
      rhi::AccelInstance inst;
      inst.blas = blas;
      for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) inst.transform[r * 4 + c] = d.world.m[c][r];
      inst.userId = static_cast<u32>(rtInstCpu_.size());
      accelInst_.push_back(inst);
      RtInstInfo info{};
      info.albedoRough[0] = d.mat.albedo.x; info.albedoRough[1] = d.mat.albedo.y; info.albedoRough[2] = d.mat.albedo.z; info.albedoRough[3] = d.mat.roughness;
      info.emissiveMetal[0] = d.mat.emissive.x; info.emissiveMetal[1] = d.mat.emissive.y; info.emissiveMetal[2] = d.mat.emissive.z; info.emissiveMetal[3] = d.mat.metallic;
      info.layer[0] = d.mat.doubleSided ? 1.f : 0.f;
      rtInstCpu_.push_back(info);
    }
    if (emActive) {
      const rhi::BufferId megaVb = scene_.megaVb();
      const rhi::BufferId megaIb = scene_.megaIb();
      if (emBlasUid_ != uid || emBlasLayoutSerial_ != lSer || emBlasVb_ != megaVb || emBlasIb_ != megaIb) {
        releaseEmBlasCache();
        emBlasUid_ = uid;
        emBlasLayoutSerial_ = lSer;
        emBlasVb_ = megaVb;
        emBlasIb_ = megaIb;
      }
      if (!emAccelValid_ || emAccelUid_ != uid || emAccelContentSerial_ != cSer || emAccelLayoutSerial_ != lSer ||
          emAccelNonCasters_ != needNonCasters || emAccelLayerMask_ != rtLayerMask_) {
        emAccelInst_.clear();
        emRtInstCpu_.clear();
        const u32 nEm = em_->size();
        for (u32 p = 0; p < nEm; ++p) {
          const u32 fl = em_->flagsAt(p);
          if ((fl & render::kProxyVisible) == 0u) continue;
          if (!needNonCasters && (fl & render::kProxyCastShadow) == 0u) continue;
          const u32 lid = (fl >> 8u) & 63u;
          if ((rtLayerMask_ & (1ull << lid)) == 0ull) continue;
          const render::EmMeshId meshId = em_->meshAt(p);
          const render::EmMeshRecord& mr = em_->mesh(meshId);
          const render::GpuScene::MeshGpu* mg = scene_.meshGpu(meshId);
          if (!mg || megaVb.isNull() || megaIb.isNull() || mr.lodCount == 0 || mr.lod[0].indexCount < 3 || mr.combined.pos.size() < 3) continue;
          const u32 lod0VertCount = (mr.lodCount > 1 && mr.lod[1].baseVertex > mr.lod[0].baseVertex)
              ? static_cast<u32>(mr.lod[1].baseVertex - mr.lod[0].baseVertex)
              : static_cast<u32>(mr.srcVerts > 0 ? mr.srcVerts : mr.combined.pos.size());
          if (mg->vertexOffset < 0 || mr.lod[0].baseVertex < 0 || lod0VertCount < 3) continue;

          rhi::AccelId blas = kNullHandle;
          auto itBlas = emBlasCache_.find(meshId);
          if (itBlas != emBlasCache_.end() && itBlas->second.version == mg->version &&
              itBlas->second.vertexOffset == mg->vertexOffset && itBlas->second.indexOffset == mg->indexOffset &&
              !itBlas->second.blas.isNull()) {
            blas = itBlas->second.blas;
          } else {
            if (itBlas != emBlasCache_.end() && !itBlas->second.blas.isNull()) {
              dev_->destroyAccel(itBlas->second.blas);
            }
            rhi::AccelGeometry geo;
            geo.vertices = megaVb;
            geo.vertexStride = 32u;
            geo.vertexCount = lod0VertCount;
            geo.vertexOffsetBytes = static_cast<u64>(mg->vertexOffset + mr.lod[0].baseVertex) * 32ull;
            geo.indices = megaIb;
            geo.indexCount = mr.lod[0].indexCount;
            geo.indexOffsetBytes = static_cast<u64>(mg->indexOffset + mr.lod[0].firstIndex) * sizeof(u32);
            geo.indices16 = false;
            blas = dev_->buildBlas(geo);
            if (!blas.isNull()) emBlasCache_[meshId] = EmBlasEntry{blas, mg->version, mg->vertexOffset, mg->indexOffset};
            else if (itBlas != emBlasCache_.end()) emBlasCache_.erase(itBlas);
          }
          if (blas.isNull()) continue;

          rhi::AccelInstance inst;
          inst.blas = blas;
          const render::Mat34& wm = em_->worldAt(p);
          for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) inst.transform[r * 4 + c] = wm.c[c][r];
          inst.userId = 0;
          emAccelInst_.push_back(inst);
          const render::ProxyParams& pr = em_->paramsAt(p);
          RtInstInfo info{};
          info.albedoRough[0] = pr.color[0]; info.albedoRough[1] = pr.color[1]; info.albedoRough[2] = pr.color[2]; info.albedoRough[3] = pr.roughness;
          info.emissiveMetal[0] = pr.emissive[0]; info.emissiveMetal[1] = pr.emissive[1]; info.emissiveMetal[2] = pr.emissive[2]; info.emissiveMetal[3] = pr.metallic;
          info.layer[0] = em_->material(em_->materialAt(p)).doubleSided ? 1.f : 0.f;
          emRtInstCpu_.push_back(info);
        }
        emAccelUid_ = uid;
        emAccelContentSerial_ = cSer;
        emAccelLayoutSerial_ = lSer;
        emAccelNonCasters_ = needNonCasters;
        emAccelLayerMask_ = rtLayerMask_;
        emAccelValid_ = true;
      }
      const u32 baseId = static_cast<u32>(rtInstCpu_.size());
      const size_t nCached = emAccelInst_.size();
      accelInst_.reserve(accelInst_.size() + nCached);
      rtInstCpu_.reserve(rtInstCpu_.size() + nCached);
      for (size_t k = 0; k < nCached; ++k) {
        rhi::AccelInstance inst = emAccelInst_[k];
        inst.userId = baseId + static_cast<u32>(k);
        accelInst_.push_back(inst);
        rtInstCpu_.push_back(emRtInstCpu_[k]);
      }
    }
    if (accelInst_.empty()) { releaseSunAccel(); return; }
    const u32 n = static_cast<u32>(accelInst_.size());
    u64 sig = 1469598103934665603ull;
    auto mixU = [&](u64 v) { sig ^= v; sig *= 1099511628211ull; };
    auto mixF = [&](f32 v) { u32 bits; std::memcpy(&bits, &v, sizeof bits); mixU(bits); };
    mixU(rtLayerMask_);
    mixU(n);
    for (u32 i = 0; i < n; ++i) {
      const rhi::AccelInstance& a = accelInst_[i];
      mixU((static_cast<u64>(a.blas.generation) << 32) | a.blas.index);
      for (f32 f : a.transform) mixF(f);
      const RtInstInfo& m = rtInstCpu_[i];
      for (f32 f : m.albedoRough) mixF(f);
      for (f32 f : m.emissiveMetal) mixF(f);
      for (f32 f : m.layer) mixF(f);
    }
    // Q-005: so reconstroi quando a assinatura (BLAS + transformacoes + materiais) muda, em qualquer backend. Antes o D3D12
    // reconstruia todo quadro (selftest "gpu RT sun shadow (D3D12)" falhava sem isso; causa nao confirmada). Se esse selftest
    // voltar a falhar, TOOL_RT_TLAS_EVERY_FRAME=1 restaura o comportamento antigo para isolar a causa.
    const bool tlasChanged = tlas_.isNull() || tlasSig_ != sig;
    if (tlasChanged || (forceEvery && dev_->backend() == rhi::Backend::D3D12)) {
      if (!tlas_.isNull() && tlasCap_ < n) {
        dev_->destroyAccel(tlas_);
        tlas_ = kNullHandle;
        tlasCap_ = 0;
        tlasSig_ = 0;
      }
      if (tlas_.isNull()) tlasCap_ = n;
      tlas_ = dev_->buildTlas(accelInst_.data(), n, tlas_);
      if (tlas_.isNull()) { tlasCap_ = 0; tlasSig_ = 0; lastDrawSig_ = 0; lastEmActive_ = false; return; }
      tlasSig_ = sig;
    }
    if (needInstBuf && (tlasChanged || rtInstBuf_.isNull() || rtInstSig_ != sig)) {
      if (ensureBuffer(rtInstBuf_, rtInstCap_, rtInstCpu_.size(), sizeof(RtInstInfo))) {
        dev_->updateBuffer(rtInstBuf_, rtInstCpu_.data(), rtInstCpu_.size() * sizeof(RtInstInfo));
        rtInstSig_ = sig;
      }
    }
    lastDrawSig_ = drawSig;
    lastEmActive_ = emActive;
  }

  // Passo 3 da sombra por raio: grava a visibilidade do sol por pixel em sunVisBuf_ (1 = iluminado, 0 = na sombra), com o GBuf
  // deste quadro (prepasso) e o TLAS de buildSunAccel. A camera vem da matriz de vista: eixos nas linhas 0..2 (lookAt).
  // Chamada logo depois do prepasso; so com perspectiva (a reconstrucao da posicao nao vale para ortografica).
  void dispatchSunVis(const Mat4& view) {
    const u32 div = (rtScale_ == 2) ? 4u : ((rtScale_ == 1) ? 2u : 1u);
    const u32 svW = std::max(1u, (w_ + div - 1u) / div);
    const u32 svH = std::max(1u, (h_ + div - 1u) / div);
    if (!ensureBuffer(sunVisBuf_, sunVisCap_, static_cast<size_t>(svW) * svH, sizeof(f32), rhi::BufferUsage::StorageRW, false)) return;
    const Mat4 projNoRev = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), false);   // Proj00/Proj11 nao mudam com o Reversed-Z
    SunVisCB cb{};
    for (int k = 0; k < 3; ++k) {
      cb.right[k] = view.m[k][0];
      cb.up[k] = view.m[k][1];
      cb.fwd[k] = -view.m[k][2];   // a linha 2 da vista aponta para tras da camera
    }
    cb.eye[0] = cam_.eye.x; cb.eye[1] = cam_.eye.y; cb.eye[2] = cam_.eye.z;
    cb.sunTo[0] = sunTo_.x; cb.sunTo[1] = sunTo_.y; cb.sunTo[2] = sunTo_.z;
    cb.size[0] = static_cast<f32>(svW); cb.size[1] = static_cast<f32>(svH); cb.size[2] = projNoRev.m[0][0]; cb.size[3] = projNoRev.m[1][1];
    cb.params[0] = sunMaxDist_; cb.params[1] = 1.f; cb.params[2] = rtSunSoftness_; cb.params[3] = static_cast<f32>(rtSunSamples_);
    cb.fullSize[0] = static_cast<f32>(w_); cb.fullSize[1] = static_cast<f32>(h_);
    dev_->updateBuffer(sunVisCb_, &cb, sizeof cb);
    auto cl = dev_->beginCommands();
    cl->setPipeline(sunVisPipe_);
    cl->setUniform(0, sunVisCb_);
    cl->setTexture(0, gbuf_);
    cl->setStorageRW(0, sunVisBuf_);
    cl->setAccel(0, tlas_);
    cl->dispatch((svW + 7u) / 8u, (svH + 7u) / 8u, 1);

    // Copia o buffer para a textura R8/R32F (SunVisMap) em resolucao cheia.
    // Mesma lista da compute: o buffer vai de UAV (escrita) para SRV (leitura) com a transicao dentro da lista. Em listas
    // separadas a copia lia o buffer antes da compute terminar (medido: a sombra nao aparecia no pbr).
    sunVisTex_ = cachedTarget(sunVisLru_, w_, h_, rhi::Format::R8, false);   // por tamanho (Q-006): Scene e Game nao se destroem
    auto& cp = cl;
    cp->begin(sunVisTex_, kNullHandle, 1.f, 1.f, 1.f, 1.f);
    cp->setPipeline(sunVisCopyPipe_);
    cp->setUniform(0, sunVisCb_);
    cp->setTexture(0, gbuf_);
    cp->setStorage(0, sunVisBuf_);
    cp->setVertexBuffer(fsVb_); cp->setIndexBuffer(fsIb_);
    cp->drawIndexed(3, 1);
    cp->end(); dev_->submit(*cp);
  }

  // Passe unificado de RT na GPU (useLightPrism=false -> DXR/RayQuery; useLightPrism=true -> Light Prism GPU BVH).
  // Suporta escala de resolucao (Full/Half/Quarter) e denoiser matematico bilateral (depth + normal edge-aware).
  void dispatchRtPass(const Mat4& view, rhi::TextureId srcTex, rhi::TextureId dstTex, bool useLightPrism, u32 flags) {
    ++rtDispatchCount_;
    const u32 div = (rtScale_ == 2) ? 4u : ((rtScale_ == 1) ? 2u : 1u);
    const u32 rtW = std::max(1u, (w_ + div - 1u) / div);
    const u32 rtH = std::max(1u, (h_ + div - 1u) / div);
    if (!ensureBuffer(rtReflBuf_, rtReflCap_, static_cast<size_t>(rtW) * rtH, sizeof(RtPixelOut), rhi::BufferUsage::StorageRW, false)) return;
    // Garante um buffer valido de 1 elemento zerado para o slot "LpEm" mesmo quando DXR roda sem GI/BVH (evita TOOL-E135 -> fallbackToCpu).
    if (lpEmBuf_.isNull()) {
      if (!ensureBuffer(lpEmBuf_, lpEmCap_, 1, sizeof(RtEmTri))) return;
      const RtEmTri zero{};
      dev_->updateBuffer(lpEmBuf_, &zero, sizeof zero);
    }
    // Acumulacao temporal (passo 6a): so para o que tem ruido por quadro (GI, AO, sombra local, penumbra do sol do Light Prism), com a
    // velocidade deste quadro pronta. Sem ela a semente do ruido fica fixa (0): variar a semente sem acumular so faria cintilar.
    const bool dumpCap = rtDump_.armed && (flags & 30u) != 0u && (rtDump_.view < 0 || rtDump_.view == mvView_);   // Q-199: 1 quadro bruto, sem historia
    const bool accumOn = rtTemporal_ && rtAccumReady_ && (flags & 30u) != 0u && !motionTexture().isNull() && !dumpCap;
    const Mat4 projNoRev = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), false);
    RtReflCB cb{};
    for (int k = 0; k < 3; ++k) {
      cb.right[k] = view.m[k][0];
      cb.up[k] = view.m[k][1];
      cb.fwd[k] = -view.m[k][2];
    }
    // Bit 5 (32): amostragem direta de emissor no GI (Light Prism e DXR usam a mesma lista de emissores).
    // Bits 64/128 (so DXR, GI): acerto por tras = preto. Opt-in por TOOL_RT_DXR_BACKFACE=1 (sentido normal) ou 2 (invertido): a convencao de face frontal do DXR varia com o backend e nao foi medida.
    static const u32 dxrBackface = [] { const char* e = std::getenv("TOOL_RT_DXR_BACKFACE"); return e && e[0] == '1' ? 64u : (e && e[0] == '2' ? 192u : 0u); }();
    cb.eye[0] = cam_.eye.x; cb.eye[1] = cam_.eye.y; cb.eye[2] = cam_.eye.z; cb.eye[3] = static_cast<f32>(flags | (rtGiDirect_ ? 32u : 0u) | (useLightPrism ? 0u : dxrBackface));
    cb.right[3] = projNoRev.m[0][0];
    cb.up[3] = projNoRev.m[1][1];
    cb.fwd[3] = rtReflMaxDist_;
    cb.sunDir[0] = sunTo_.x; cb.sunDir[1] = sunTo_.y; cb.sunDir[2] = sunTo_.z; cb.sunDir[3] = rtSunIntensity_;
    cb.sunColor[0] = rtSunColor_.x; cb.sunColor[1] = rtSunColor_.y; cb.sunColor[2] = rtSunColor_.z; cb.sunColor[3] = rtSunHas_ ? 1.f : 0.f;
    cb.skyColor[0] = rtSkyColor_.x; cb.skyColor[1] = rtSkyColor_.y; cb.skyColor[2] = rtSkyColor_.z; cb.skyColor[3] = rtReflStrength_;
    cb.sizeParams[0] = static_cast<f32>(w_); cb.sizeParams[1] = static_cast<f32>(h_);
    cb.sizeParams[2] = rtReflRoughCutoff_; cb.sizeParams[3] = rtDenoiseStrength_;
    cb.aoGiParams[0] = static_cast<f32>(rtAoRays_); cb.aoGiParams[1] = rtAoRadius_;
    cb.aoGiParams[2] = static_cast<f32>(rtGiRays_); cb.aoGiParams[3] = rtGiDist_;
    cb.lightParams[0] = static_cast<f32>(rtLocalLightCount_);
    cb.lightParams[1] = static_cast<f32>(rtW);
    cb.lightParams[2] = static_cast<f32>(rtH);
    cb.lightParams[3] = rtDenoise_ ? 1.f : 0.f;
    // Orcamento por distancia do GI e da AO: ate 30 m usa todos os raios; a partir de 150 m cai para um quarto.
    cb.budgetParams[0] = 30.f; cb.budgetParams[1] = 150.f;
    // Numero de emissores para a amostragem direta. Se for 0, o shader mantem a emissao por acerto.
    cb.budgetParams[2] = static_cast<f32>(lpEmCount_);
    // Semente por quadro (w): 1..64 so com acumulacao; o shader soma 5.588 * w ao pixel nas sementes de GI/AO/emissor (Ign de quadro).
    cb.budgetParams[3] = dumpCap ? static_cast<f32>(rtDump_.seed) : (accumOn ? static_cast<f32>(1u + static_cast<u32>(frame_ % 64u)) : 0.f);
    cb.emParams[0] = (lpEmCount_ > 0) ? lpEmTotalPower_ : 0.f;
    cb.emParams[1] = cb.emParams[2] = cb.emParams[3] = 0.f;
    rtDxrNee_ = !useLightPrism && rtGiDirect_ && lpEmCount_ > 0 && (flags & 2u) != 0u && !lpEmBuf_.isNull();
    dev_->updateBuffer(rtReflCb_, &cb, sizeof cb);
    auto cl = dev_->beginCommands();
    if (useLightPrism) {
      cl->setPipeline(lpRtPipe_);
      cl->setUniform(0, rtReflCb_);
      cl->setTexture(0, gbuf_);
      cl->setTexture(1, srcTex);
      cl->setStorage(0, lpBvhNodes_);
      cl->setStorage(1, lpBvhVerts_);
      cl->setStorage(2, lpBvhMats_);
      cl->setStorage(3, rtLightsBuf_);
      cl->setStorage(4, lpEmBuf_);
      cl->setStorage(5, lpTlasNodes_);
      cl->setStorage(6, lpInst_);
      cl->setStorageRW(0, rtReflBuf_);
    } else {
      cl->setPipeline(rtReflPipe_);
      cl->setUniform(0, rtReflCb_);
      cl->setTexture(0, gbuf_);
      cl->setTexture(1, srcTex);
      cl->setStorage(0, rtInstBuf_);
      cl->setStorage(1, rtLightsBuf_);
      cl->setStorage(2, lpEmBuf_);
      cl->setStorageRW(0, rtReflBuf_);
      cl->setAccel(0, tlas_);
    }
    cl->dispatch((rtW + 7u) / 8u, (rtH + 7u) / 8u, 1);

    // O composite le o resultado do RT; com acumulacao, le a saida acumulada (so GI/AO mudam; o reflexo passa igual).
    rhi::BufferId compSrc = rtReflBuf_;
    if (accumOn) { const rhi::BufferId acc = recordRtAccum(*cl, rtW, rtH, useLightPrism, flags); if (!acc.isNull()) compSrc = acc; }
    else if ((flags & 30u) != 0u) rtAccum_[mvView_].valid = false;   // passe com ruido sem acumular: a historia ficaria velha (o de reflexo do Hibrido nao conta)

    cl->begin(dstTex, kNullHandle, 0.f, 0.f, 0.f, 1.f);
    cl->setPipeline(rtReflCompPipe_);
    cl->setUniform(0, rtReflCb_);
    cl->setTexture(0, srcTex);
    cl->setTexture(1, gbuf_);
    cl->setStorage(0, compSrc);
    cl->setVertexBuffer(fsVb_); cl->setIndexBuffer(fsIb_);
    recordDraw(*cl, render::RenderPassId::Ssr, 3, 1);
    cl->end(); dev_->submit(*cl);
    if (dumpCap) rtDumpCapture(cb, rtW, rtH, srcTex, useLightPrism);
  }

  // Q-199: le para a CPU o GI/AO bruto deste passe (e, se pedido, GBuf e cor pre-RT amostrados na resolucao do RT). Leitura sincrona:
  // so roda no comando rt.dump, nunca no uso normal.
  void rtDumpCapture(const RtReflCB& cb, u32 rtW, u32 rtH, rhi::TextureId srcTex, bool useLightPrism) {
    RtDumpCap& d = rtDump_;
    d.armed = false;
    const size_t n = static_cast<size_t>(rtW) * rtH;
    std::vector<u8> raw;
    if (!dev_->readBuffer(rtReflBuf_, raw) || raw.size() < n * sizeof(RtPixelOut)) { d.fail = true; return; }
    d.view = mvView_; d.w = rtW; d.h = rtH; d.fullW = w_; d.fullH = h_; d.lp = useLightPrism;
    d.giao.resize(n * 4);
    const RtPixelOut* po = reinterpret_cast<const RtPixelOut*>(raw.data());
    for (size_t i = 0; i < n; ++i) for (int c = 0; c < 4; ++c) d.giao[i * 4 + c] = po[i].giAo[c];
    if (d.wantAux) {
      std::vector<f32> gb, col; u32 gw = 0, gh = 0, cw = 0, ch = 0;
      const bool okG = dev_->readTextureRg16f(gbuf_, gb, gw, gh) && gw == w_ && gh == h_;
      const bool okC = dev_->readTextureRg16f(srcTex, col, cw, ch) && cw == w_ && ch == h_;
      if (!okG) { d.fail = true; return; }
      d.depth.assign(n, 0.f); d.normal.assign(n * 3, 0.f); d.base.assign(n * 3, 0.f); d.mat.assign(n * 2, 0.f);
      for (u32 y = 0; y < rtH; ++y) for (u32 x = 0; x < rtW; ++x) {
        // mesmo pixel cheio que o shader amostra para este pixel do RT
        const u32 fx = std::min(static_cast<u32>((x + 0.5f) * (static_cast<f32>(w_) / rtW)), w_ - 1u);
        const u32 fy = std::min(static_cast<u32>((y + 0.5f) * (static_cast<f32>(h_) / rtH)), h_ - 1u);
        const f32* g = &gb[(static_cast<size_t>(fy) * w_ + fx) * 4];
        const size_t i = static_cast<size_t>(y) * rtW + x;
        if (g[3] <= 0.f) continue;   // ceu: tudo zero
        d.depth[i] = g[3];
        f32 ex = g[0] * 2.f - 1.f, ey = g[1] * 2.f - 1.f, ez = 1.f - std::fabs(ex) - std::fabs(ey);   // OctDecode do shader
        if (ez < 0.f) { const f32 ox = (1.f - std::fabs(ey)) * (ex >= 0.f ? 1.f : -1.f), oy = (1.f - std::fabs(ex)) * (ey >= 0.f ? 1.f : -1.f); ex = ox; ey = oy; }
        const f32 inv = 1.f / std::max(1e-8f, std::sqrt(ex * ex + ey * ey + ez * ez));
        d.normal[i * 3] = ex * inv; d.normal[i * 3 + 1] = ey * inv; d.normal[i * 3 + 2] = ez * inv;
        const u32 zb = static_cast<u32>(g[2] + 0.5f);
        d.mat[i * 2] = static_cast<f32>(zb & 15u) / 15.f; d.mat[i * 2 + 1] = static_cast<f32>((zb >> 4) & 3u) / 3.f;
        if (okC) for (int c = 0; c < 3; ++c) d.base[i * 3 + c] = col[(static_cast<size_t>(fy) * w_ + fx) * 4 + c];
      }
    }
    for (int k = 0; k < 3; ++k) { d.right[k] = cb.right[k]; d.up[k] = cb.up[k]; d.fwd[k] = cb.fwd[k]; }
    d.eye[0] = cam_.eye.x; d.eye[1] = cam_.eye.y; d.eye[2] = cam_.eye.z;
    d.proj[0] = cb.right[3]; d.proj[1] = cb.up[3];
    d.denoiseOn = rtDenoise_; d.denoiseStrength = rtDenoiseStrength_;
    d.settings = "{\"rtBackend\":" + std::to_string(rtBackend_) + ",\"rtScale\":" + std::to_string(rtScale_) + ",\"rtAoRays\":" + std::to_string(rtAoRays_) +
                 ",\"rtGiRays\":" + std::to_string(rtGiRays_) + ",\"rtAoRadius\":" + std::to_string(rtAoRadius_) + ",\"rtGiDist\":" + std::to_string(rtGiDist_) +
                 ",\"rtGiDirect\":" + (rtGiDirect_ ? "true" : "false") + ",\"rtDenoise\":" + (rtDenoise_ ? "true" : "false") +
                 ",\"rtDenoiseStrength\":" + std::to_string(rtDenoiseStrength_) + ",\"rtFlags\":" + std::to_string(static_cast<u32>(cb.eye[3])) +
                 ",\"emitters\":" + std::to_string(lpEmCount_) + "}";
    d.ready = true;
  }

  // Grava o dispatch de rt_accum.hlsl na lista do RT (mesma lista: o buffer do RT passa de UAV a SRV com a transicao dentro dela).
  // Devolve o buffer acumulado deste quadro (o que o composite deve ler) ou nulo se falhou. A historia vale so se: o passo de velocidade
  // deste quadro teve quadro anterior valido (MotionHistory: nao e o 1o quadro, nem apos reset, corte de camera, troca de cena ou de
  // tamanho), o RT tem o mesmo tamanho e a mesma configuracao (backend/escala/efeitos) e a vista nao ficou parada por mais de 4 quadros.
  rhi::BufferId recordRtAccum(rhi::ICommandList& cl, u32 rtW, u32 rtH, bool useLightPrism, u32 flags) {
    RtAccumView& v = rtAccum_[mvView_];
    const size_t n = static_cast<size_t>(rtW) * rtH;
    bool ok = true;
    for (int i = 0; i < 2; ++i) {
      ok = ensureBuffer(v.color[i], v.colorCap[i], n, sizeof(RtPixelOut), rhi::BufferUsage::StorageRW, false) && ok;
      ok = ensureBuffer(v.meta[i], v.metaCap[i], n, sizeof(f32) * 4, rhi::BufferUsage::StorageRW, false) && ok;
    }
    if (!ok) { rtAccumUsed_ = false; v.valid = false; return kNullHandle; }
    const u32 sig = flags | (useLightPrism ? 256u : 0u) | (static_cast<u32>(rtScale_) << 9) | (static_cast<u32>(rtBackend_) << 11);
    const bool hist = v.valid && v.w == rtW && v.h == rtH && v.sig == sig && frame_ - v.lastFrame <= 4 && mvHist_[mvView_].hadPrev;
    RtAccumCB ac{};
    ac.sizeParams[0] = static_cast<f32>(rtW); ac.sizeParams[1] = static_cast<f32>(rtH);
    ac.sizeParams[2] = static_cast<f32>(w_); ac.sizeParams[3] = static_cast<f32>(h_);
    ac.accumParams[0] = rtTemporalAlpha_; ac.accumParams[1] = hist ? 1.f : 0.f;
    dev_->updateBuffer(rtAccumCb_, &ac, sizeof ac);
    const int wr = v.cur, rd = v.cur ^ 1;   // ping-pong: escreve em wr, le a saida do quadro anterior em rd
    cl.beginGpuZone("rt_accum");
    cl.setPipeline(rtAccumPipe_);
    cl.setUniform(0, rtAccumCb_);
    cl.setTexture(0, gbuf_);
    cl.setTexture(1, motionTexture());
    cl.setStorage(0, rtReflBuf_);
    cl.setStorage(1, v.color[rd]);
    cl.setStorage(2, v.meta[rd]);
    cl.setStorageRW(0, v.color[wr]);
    cl.setStorageRW(1, v.meta[wr]);
    cl.dispatch((rtW + 7u) / 8u, (rtH + 7u) / 8u, 1);
    cl.endGpuZone();
    v.w = rtW; v.h = rtH; v.sig = sig; v.lastFrame = frame_; v.valid = true; v.cur ^= 1;
    rtAccumUsed_ = hist;
    return v.color[wr];
  }

  void releaseEmBlasCache() {
    if (dev_) {
      for (auto& kv : emBlasCache_) {
        if (!kv.second.blas.isNull()) dev_->destroyAccel(kv.second.blas);
      }
    }
    emBlasCache_.clear();
    emBlasLayoutSerial_ = 0; emBlasUid_ = 0;
    emBlasVb_ = kNullHandle; emBlasIb_ = kNullHandle;
  }

  void releaseSunAccel() {
    if (!tlas_.isNull() && dev_) dev_->destroyAccel(tlas_);
    tlas_ = kNullHandle; tlasCap_ = 0; tlasSig_ = 0;
    lastDrawSig_ = 0; lastEmActive_ = false;
    emAccelInst_.clear(); emRtInstCpu_.clear();
    emAccelContentSerial_ = 0; emAccelLayoutSerial_ = 0; emAccelLayerMask_ = 0; emAccelUid_ = 0;
    emAccelValid_ = false; emAccelNonCasters_ = false;
    releaseEmBlasCache();
  }

  // Desenha os lotes de particulas pedidos no quadro. Teste de profundidade ligado e escrita desligada (nao tapam nada que
  // esta na frente e nao escondem outras particulas); alfa ja chega ordenado. Lotes "bloom" tambem somam (cor * emissive)
  // no alvo de brilho, que o bloom da engine borra e compoe.
  // Passe do skybox (ver skybox.hlsl): um triangulo de tela cheia sobre color_, blend "por baixo", sem profundidade.
  // Base da camera = a do applySkybox da CPU (frente, direita = frente x up, cima = direita x frente).
  // Passe do skybox para qualquer alvo e camera (principal ou espelho planar): blend "por baixo" sobre alfa 0.
  void renderSkyboxTo(rhi::TextureId target, u32 targetW, u32 targetH, const Camera& cam) {
    render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Skybox)]};
    auto unit = [](Vec3 v) { const f32 l = std::sqrt(dot(v, v)); return l > 0.f ? Vec3{v.x / l, v.y / l, v.z / l} : Vec3{0.f, 0.f, -1.f}; };
    auto crs = [](Vec3 a, Vec3 b) { return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
    const Vec3 f = unit(cam.target - cam.eye);
    const Vec3 r = unit(crs(f, cam.up));
    const Vec3 u = crs(r, f);
    SkyCB cb{};
    cb.fwd[0] = f.x; cb.fwd[1] = f.y; cb.fwd[2] = f.z; cb.fwd[3] = std::tan(cam.fovY * 0.5f);
    cb.right[0] = r.x; cb.right[1] = r.y; cb.right[2] = r.z; cb.right[3] = static_cast<f32>(targetW) / static_cast<f32>(std::max(1u, targetH));
    cb.up[0] = u.x; cb.up[1] = u.y; cb.up[2] = u.z;
    for (int i = 0; i < 4; ++i) cb.solid[i] = std::clamp(sky_.solid[i], 0.f, 1.f);
    // A CPU arredonda a cor solida para byte (x * 255 + 0,5): o mesmo aqui, para o byte final bater.
    for (int i = 0; i < 3; ++i) cb.solid[i] = std::floor(cb.solid[i] * 255.f + 0.5f) / 255.f;
    cb.size[0] = static_cast<f32>(targetW); cb.size[1] = static_cast<f32>(targetH);
    rhi::TextureId faces[6];
    for (int i = 0; i < 6; ++i) {
      f32 tw = 0.f, th = 0.f;
      const Texture* t = sky_.faces[i];
      const bool has = t && t->valid() && t->id != 0;
      faces[i] = has ? textureFor(t, tw, th) : white_;
      const u32 flag = (has && faces[i] != white_) ? 1u : 0u;   // falha no upload: cor solida
      if (i < 4) cb.hasA[i] = flag; else cb.hasB[i - 4] = flag;
    }
    dev_->updateBuffer(skyCb_, &cb, sizeof cb);
    auto c = dev_->beginCommands();
    c->beginKeep(target, kNullHandle);
    c->setPipeline(skyPipe_);
    c->setUniform(0, skyCb_);
    for (u32 i = 0; i < 6; ++i) c->setTexture(i, faces[i]);
    c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
    recordDraw(*c, render::RenderPassId::Skybox, 3, 1);
    c->end(); dev_->submit(*c);
  }

  void renderSkybox() { renderSkyboxTo(color_, w_, h_, cam_); }

  void renderParticles() {
    render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Particles)]};
    size_t total = 0;
    for (const ParticleDraw& d : pdraws_) total += d.count;
    if (!ensureBuffer(partBuf_, partCap_, total, sizeof(ParticleQuadGPU))) { lastError_ = "storage buffer de particulas indisponivel"; return; }
    // Um unico upload: com um lote so, direto da memoria do chamador; com varios, junta em partCpu_.
    if (pdraws_.size() == 1) {
      dev_->updateBuffer(partBuf_, pdraws_[0].quads, total * sizeof(ParticleQuadGPU));
    } else {
      partCpu_.resize(total);
      size_t at = 0;
      for (const ParticleDraw& d : pdraws_) { std::memcpy(partCpu_.data() + at, d.quads, d.count * sizeof(ParticleQuadGPU)); at += d.count; }
      dev_->updateBuffer(partBuf_, partCpu_.data(), total * sizeof(ParticleQuadGPU));
    }
    // Liga tudo que o pipeline precisa (o setPipeline zera os slots) e desenha o lote.
    auto drawBatch = [&](rhi::ICommandList& c, const ParticleDraw& d, u32 first, rhi::PipelineId pipe, bool glow) {
      c.setPipeline(pipe);
      c.setUniform(0, frameCb_);
      c.setStorage(0, partBuf_);
      c.setTexture(0, gbuf_);
      PartCB pc{};
      pc.first = first; pc.is2D = d.is2D ? 1u : 0u;
      pc.hasSunExt = partLightValid_ ? 1u : 0u;
      pc.soft[0] = d.soft; pc.soft[1] = glow ? d.emissive : 1.f; pc.soft[2] = softReady_ ? 1.f : 0.f;
      if (partLightValid_) {
        pc.sunDirIntensity[0] = partSunDir_.x; pc.sunDirIntensity[1] = partSunDir_.y; pc.sunDirIntensity[2] = partSunDir_.z;
        pc.sunDirIntensity[3] = partSunHas_ ? partSunIntensity_ : 0.f;
        pc.sunColor[0] = partSunColor_.x; pc.sunColor[1] = partSunColor_.y; pc.sunColor[2] = partSunColor_.z;
        pc.ambientColor[0] = partAmbColor_.x; pc.ambientColor[1] = partAmbColor_.y; pc.ambientColor[2] = partAmbColor_.z;
      }
      dev_->updateBuffer(partCb_, &pc, sizeof pc);
      c.setUniform(1, partCb_);
      c.setVertexBuffer(partVb_); c.setIndexBuffer(partIb_);
      recordDraw(c, render::RenderPassId::Particles, 6, d.count);
    };
    {
      auto c = dev_->beginCommands();
      c->beginKeep(partTarget_, depth_);
      u32 first = 0;
      for (size_t i = 0; i < pdraws_.size();) {
        ParticleDraw merged = pdraws_[i];
        size_t j = i + 1;
        while (j < pdraws_.size() && pdraws_[j].shader == merged.shader && pdraws_[j].is2D == merged.is2D &&
               std::fabs(pdraws_[j].soft - merged.soft) < 1e-5f) {
          merged.count += pdraws_[j].count;
          ++j;
        }
        drawBatch(*c, merged, first, merged.shader == 0 ? partPipeAlpha_ : partPipeAdd_, false);
        first += merged.count; partDrawn_ += merged.count;
        i = j;
      }
      c->end(); dev_->submit(*c);
    }
    bool anyGlow = false;
    for (const ParticleDraw& d : pdraws_) anyGlow = anyGlow || (d.shader == 2 && d.emissive > 0.f);
    if (anyGlow && bloomOn_ && !glow_.isNull()) {
      auto c = dev_->beginCommands();
      c->beginKeep(glow_, depth_);
      u32 first = 0;
      for (size_t i = 0; i < pdraws_.size();) {
        if (!(pdraws_[i].shader == 2 && pdraws_[i].emissive > 0.f)) { first += pdraws_[i].count; ++i; continue; }
        ParticleDraw merged = pdraws_[i];
        size_t j = i + 1;
        while (j < pdraws_.size() && pdraws_[j].shader == 2 && pdraws_[j].is2D == merged.is2D &&
               std::fabs(pdraws_[j].soft - merged.soft) < 1e-5f && std::fabs(pdraws_[j].emissive - merged.emissive) < 1e-5f) {
          merged.count += pdraws_[j].count;
          ++j;
        }
        drawBatch(*c, merged, first, partPipeGlow_, true);
        first += merged.count;
        i = j;
      }
      c->end(); dev_->submit(*c);
    }
  }

  void runFxaa() {
    const u32 ow = fsrActive_ ? fsrOutW_ : w_, oh = fsrActive_ ? fsrOutH_ : h_;
    if (ow == 0 || oh == 0) return;
    fxaaOut_ = cachedTarget(fxaaLru_, ow, oh, colorFmt_, false);
    if (fxaaOut_.isNull()) return;
    const f32 sizeInfo[4] = {static_cast<f32>(ow), static_cast<f32>(oh), 1.f / static_cast<f32>(ow), 1.f / static_cast<f32>(oh)};
    dev_->updateBuffer(fxaaCb_, sizeInfo, sizeof sizeInfo);
    auto c = dev_->beginCommands();
    c->begin(fxaaOut_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
    c->setPipeline(fxaaPipe_);
    c->setUniform(0, fxaaCb_);
    c->setTexture(0, out_);
    c->setVertexBuffer(fsVb_);
    c->setIndexBuffer(fsIb_);
    c->drawIndexed(3, 1);
    c->end();
    dev_->submit(*c);
    out_ = fxaaOut_;
  }

  // Pos-processamento na GPU: le out_ (depois do FXAA) e escreve em postFxOut_. Devolve true se o passe rodou.
  bool runPostFx() {
    const u32 ow = fsrActive_ ? fsrOutW_ : w_, oh = fsrActive_ ? fsrOutH_ : h_;
    if (ow == 0 || oh == 0 || out_.isNull()) return false;
    postFxOut_ = cachedTarget(postFxLru_, ow, oh, colorFmt_, false);
    if (postFxOut_.isNull()) return false;
    const PostFx fx = postFx_.clamped();   // campos novos limitados a faixas seguras (mesma regra da CPU)
    const bool doSat = std::abs(fx.saturation - 1.f) > 1e-3f, doTint = fx.tintStrength > 1e-3f, doVig = fx.vignette > 1e-3f;
    const f32 v0 = fx.vignetteSize * fx.vignetteSize;
    const bool doChroma = fx.chromatic > 1e-3f && fx.chromaticOffset > 1e-3f;   // aberracao ligada?
    const bool doCross = fx.crossStyle > 0 && fx.crossAlpha > 1e-3f;            // mira ligada?
    const f32 cb[40] = {
      static_cast<f32>(ow), static_cast<f32>(oh), 1.f / static_cast<f32>(ow), 1.f / static_cast<f32>(oh),
      std::exp2(fx.exposure), fx.contrast, doSat ? fx.saturation : 1.f, doTint ? fx.tintStrength : 0.f,
      fx.tint[0], fx.tint[1], fx.tint[2], doVig ? fx.vignette : 0.f,
      v0, 1.f / 1.2f, fx.sharpen > 1e-3f ? fx.sharpen * 0.8f : 0.f, 0.f,
      doChroma ? fx.chromatic * fx.chromaticOffset : 0.f, fx.grain > 1e-3f ? fx.grain : 0.f, static_cast<f32>(fx.grainSize), static_cast<f32>(fx.grainSeed),   // Chroma: deslocamento px, granulado, tamanho, semente
      fx.filterColor[0], fx.filterColor[1], fx.filterColor[2], fx.filterStrength > 1e-3f ? fx.filterStrength : 0.f,   // Filter: cor e forca
      fx.bw > 1e-3f ? fx.bw : 0.f, doCross ? static_cast<f32>(fx.crossStyle) : 0.f, fx.crossSize, fx.crossThickness,   // BwCross: P&B, estilo, tamanho, espessura
      fx.crossGap, doCross ? fx.crossAlpha : 0.f, 0.f, 0.f,                                                          // CrossA: vao, opacidade
      fx.crossColor[0], fx.crossColor[1], fx.crossColor[2], 0.f,                                                     // CrossCol: cor da mira
      0.f, 0.f, 0.f, 0.f};                                                                                          // Pad: reservado
    dev_->updateBuffer(postFxCb_, cb, sizeof cb);
    auto c = dev_->beginCommands();
    c->begin(postFxOut_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
    c->setPipeline(postFxPipe_);
    c->setUniform(0, postFxCb_);
    c->setTexture(0, out_);
    c->setVertexBuffer(fsVb_);
    c->setIndexBuffer(fsIb_);
    c->drawIndexed(3, 1);
    c->end();
    dev_->submit(*c);
    out_ = postFxOut_;
    return true;
  }

  // Passe do SSR: le a cor (color_) e o GBuf do prepasso, e escreve em ssr_ a cena com o reflexo por cima.
  // Alvos de cor e profundidade do espelho i, na escala pedida. Recriados quando a tela muda de tamanho.
  void ensureMirrorTargets(u32 i, f32 resScale) {
    const f32 sc = std::clamp(resScale, 0.25f, 1.f);
    const u32 rw = std::max(1u, static_cast<u32>(static_cast<f32>(w_) * sc));
    const u32 rh = std::max(1u, static_cast<u32>(static_cast<f32>(h_) * sc));
    if (reflW_[i] == rw && reflH_[i] == rh && !reflColor_[i].isNull()) return;
    for (auto* h : {&reflColor_[i], &reflDepth_[i]}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    reflColor_[i] = dev_->createTexture({rw, rh, 1, colorFmt_, true}, nullptr);
    reflDepth_[i] = dev_->createTexture({rw, rh, 1, rhi::Format::D32F, true}, nullptr);
    reflW_[i] = rw; reflH_[i] = rh;
    if (mirrorFrameCb_[i].isNull()) mirrorFrameCb_[i] = dev_->createBuffer({sizeof(FrameCB), rhi::BufferUsage::Uniform, true}, nullptr);
    if (mirrorCb_[i].isNull()) mirrorCb_[i] = dev_->createBuffer({sizeof(MirrorGPU), rhi::BufferUsage::Uniform, true}, nullptr);
  }

  // Passe de espelhos (antes do opaco). Para cada espelho ativo, visivel, dentro de maxDist e de frente para a camera:
  // renderiza no alvo do espelho tanto a lista da CPU quanto o Entity Manager / cena persistente (GPU) e o Skybox.
  template <class BindScene>
  void renderMirrorPass(const FrameCB& base, size_t opaqueCount, const render::Frustum& mainFrustum,
                        const render::EmView& mainEmView, BindScene&& bindScene) {
    for (u32 i = 0; i < kMaxMirrors; ++i) mirrorActive_[i] = false;
    const bool mirrorSky = skyWanted_ && skyReady_ && !cam_.ortho;
    const bool hasEm = emFrame_ && !pipeEmDs_.isNull();
    const bool hasPersist = persistFrame_ && !pipeDs_.isNull();
    const bool hasCpuOpaque = opaqueCount > 0 && !opaquePlan_.batches.empty() && !pipeDs_.isNull();
    if (!mirrorReady_ || mirrors_.empty() || (!hasCpuOpaque && !hasEm && !hasPersist && !mirrorSky)) return;
    struct Run { u32 first, count; const Draw* d; };
    bool anyEmCull = false, anyPersistCull = false;
    for (size_t mi = 0; mi < mirrors_.size() && mi < kMaxMirrors; ++mi) {
      const MirrorDraw& md = mirrors_[mi];
      if (!md.s.on || md.s.strength <= 0.f || md.s.maxDist <= 0.f) continue;
      // Descarta espelhos inteiramente alem de maxDist (onde fade = 0 em mirror.hlsl).
      if (md.mesh && md.mesh->bounds.valid) {
        const Vec3 mc = md.world.transformPoint({md.mesh->bounds.center[0], md.mesh->bounds.center[1], md.mesh->bounds.center[2]});
        const f32 msc = std::max({length(Vec3{md.world.m[0][0], md.world.m[0][1], md.world.m[0][2]}),
                                  length(Vec3{md.world.m[1][0], md.world.m[1][1], md.world.m[1][2]}),
                                  length(Vec3{md.world.m[2][0], md.world.m[2][1], md.world.m[2][2]})});
        if (length(cam_.eye - mc) - md.mesh->bounds.radius * msc >= md.s.maxDist) continue;
      }
      const u32 i = static_cast<u32>(mi);
      const render::mirror::Plane pl = render::mirror::planeOf(md.world);
      if (!render::mirror::cameraSeesFront(cam_.eye, pl)) continue;   // camera atras do espelho: sem imagem a mostrar

      // Filtro por instancia da CPU: usa centro da malha e meia-extensao projetada na normal (inclui objetos apoiados em y = 0)
      // e exclui o proprio objeto do espelho (md.drawIndex).
      std::vector<InstanceGPU> sel;
      std::vector<Run> runs;
      if (hasCpuOpaque) {
        for (const InstanceBatch& b : opaquePlan_.batches) {
          const u32 start = static_cast<u32>(sel.size());
          const Draw* first = nullptr;
          for (u32 k = b.first; k < b.first + b.count; ++k) {
            const u32 drawIdx = renderQueues_.opaque[opaquePlan_.order[k]];
            if (drawIdx == md.drawIndex) continue;
            const Draw& d = draws_[drawIdx];
            Vec3 at{d.world.m[3][0], d.world.m[3][1], d.world.m[3][2]};
            f32 extN = 0.f;
            if (d.mesh && d.mesh->bounds.valid) {
              at = d.world.transformPoint({d.mesh->bounds.center[0], d.mesh->bounds.center[1], d.mesh->bounds.center[2]});
              const Vec3 he = d.mesh->halfExtents;
              extN = std::fabs(dot(Vec3{d.world.m[0][0], d.world.m[0][1], d.world.m[0][2]}, pl.normal)) * he.x +
                     std::fabs(dot(Vec3{d.world.m[1][0], d.world.m[1][1], d.world.m[1][2]}, pl.normal)) * he.y +
                     std::fabs(dot(Vec3{d.world.m[2][0], d.world.m[2][1], d.world.m[2][2]}, pl.normal)) * he.z;
            }
            if (!render::mirror::receivesReflection(at, pl, md.s.cullRadius, extN)) continue;
            sel.push_back(instCpu_[k]);
            if (!first) first = &d;
          }
          if (first) runs.push_back({start, static_cast<u32>(sel.size()) - start, first});
        }
      }
      if (runs.empty() && !hasEm && !hasPersist && !mirrorSky) continue;
      ensureMirrorTargets(i, md.s.resScale);
      if (!runs.empty()) {
        if (!ensureBuffer(mirrorInstBuf_[i], mirrorInstCap_[i], sel.size(), sizeof(InstanceGPU))) runs.clear();
        else dev_->updateBuffer(mirrorInstBuf_[i], sel.data(), sel.size() * sizeof(InstanceGPU));
      }

      const render::mirror::MirroredCamera rc = render::mirror::mirroredCamera(cam_.eye, cam_.target, cam_.up, pl);
      Camera mc = cam_;
      mc.eye = rc.eye; mc.target = rc.target; mc.up = rc.up;
      if (md.s.cullRadius > 0.f) mc.farZ = std::min(mc.farZ, std::max(mc.nearZ + 0.1f, length(mc.eye - pl.point) + md.s.cullRadius));
      const Mat4 mview = Mat4::lookAt(mc.eye, mc.target, mc.up);
      const Mat4 mproj = mc.projection(static_cast<f32>(reflW_[i]), static_cast<f32>(reflH_[i]), reversedZ_);
      mirrorVp_[i] = mproj * mview;

      // Frustum da camera espelhada recortado pelo proprio plano do espelho (descarta objetos atras do espelho na GPU).
      render::Frustum mFrustum{};
      bool emMir = false, persistMir = false;
      if (hasEm || hasPersist) {
        const Mat4 mvpFr = reversedZ_ ? (mc.projection(static_cast<f32>(reflW_[i]), static_cast<f32>(reflH_[i]), false) * mview) : mirrorVp_[i];
        mFrustum = render::frustumFromViewProj(mvpFr.m, dev_->backend() != rhi::Backend::GLES);
        mFrustum.p[4] = {{pl.normal.x, pl.normal.y, pl.normal.z}, -dot(pl.normal, pl.point) - 1e-4f};
        if (hasEm) {
          render::EmView mv = mainEmView;
          mv.frustum = mFrustum;
          mv.eye[0] = mc.eye.x; mv.eye[1] = mc.eye.y; mv.eye[2] = mc.eye.z;
          mv.ortho = mc.ortho;
          const Mat4 projStd = mc.projection(static_cast<f32>(reflW_[i]), static_cast<f32>(reflH_[i]), false);
          mv.pxScale = mc.ortho ? static_cast<f32>(reflH_[i]) / std::max(mc.orthoHeight, 1e-3f) : 0.5f * static_cast<f32>(reflH_[i]) * projStd.m[1][1];
          render::EmCullSettings mCull = emCull_;
          mCull.frustum = true;
          emMir = scene_.cull(mv, mCull, false);
          anyEmCull = true;
        }
        if (hasPersist) {
          persistMir = runPersistCull(mFrustum);
          anyPersistCull = true;
        }
      }
      if (runs.empty() && !emMir && !persistMir && !mirrorSky) continue;

      FrameCB mfc = base;   // mesmas luzes, sombras e sondas do quadro; so a camera muda
      mfc.sunRt = 0.f;      // o espelho usa as cascatas: o mapa por raio e do quadro principal (outra camera e resolucao)
      mfc.viewProj = mirrorVp_[i]; mfc.view = mview;
      mfc.camera[0] = mc.eye.x; mfc.camera[1] = mc.eye.y; mfc.camera[2] = mc.eye.z;
      dev_->updateBuffer(mirrorFrameCb_[i], &mfc, sizeof mfc);

      const f32 depthClear = reversedZ_ ? 0.f : 1.f;
      auto c = dev_->beginCommands();
      // Limpa com alfa 0: o skybox refletido preenche apenas o fundo (blendUnder) e mirror.hlsl mascara o vazio quando nao ha skybox.
      c->begin(reflColor_[i], reflDepth_[i], clear_.x, clear_.y, clear_.z, 0.f, depthClear);
      if (!runs.empty()) {
        bindScene(c.get(), pipeDs_);                 // pipeline sem cull (dupla face): o reflexo inverte o sentido das faces
        c->setTexture(9, white_);                    // ao_ e da camera principal (outra vista/resolucao): usa AO neutro no reflexo
        if (normalSlot_) c->setTexture(kGiMapSlot, giZero_);   // a GI por pixel tambem
        c->setUniform(0, mirrorFrameCb_[i]);
        c->setStorage(4, mirrorInstBuf_[i]);
        for (const Run& r : runs) {
          bindMaterialTextures(*c, r.d->tex, r.d->ntex, r.d->mat.textureNearest);
          c->setVertexBuffer(r.d->mesh->vertex); c->setIndexBuffer(r.d->mesh->index);
          if (!identityInstBuf_.isNull()) c->setInstanceBuffer(identityInstBuf_);
          c->drawIndexed(r.d->mesh->count, r.count, r.first);
        }
      }
      if (persistMir) {
        bindScene(c.get(), pipeDs_);
        c->setTexture(9, white_);
        if (normalSlot_) c->setTexture(kGiMapSlot, giZero_);
        c->setUniform(0, mirrorFrameCb_[i]);
        c->setStorage(4, persistCompact_);
        for (size_t pbi = 0; pbi < persistBatches_.size(); ++pbi) {
          const PersistBatch& pb = persistBatches_[pbi];
          const GpuMesh& g = upload(*pb.mesh);
          bindMaterialTextures(*c, pb.tex, pb.ntex, pb.textureNearest);
          c->setVertexBuffer(g.vertex); c->setIndexBuffer(g.index);
          if (!identityInstBuf_.isNull()) c->setInstanceBuffer(identityInstBuf_);
          c->drawIndexedIndirect(persistArgs_, static_cast<u32>(pbi * sizeof(rhi::DrawIndexedIndirectArgs)));
        }
      }
      if (emMir) {
        bindScene(c.get(), pipeEmDs_);
        c->setTexture(9, white_);
        if (normalSlot_) c->setTexture(kGiMapSlot, giZero_);
        c->setUniform(0, mirrorFrameCb_[i]);
        c->setStorage(4, scene_.instances());
        c->setStorage(6, scene_.visible());
        recordEmDraws(*c, render::RenderPassId::Opaque, true, -1, scene_.args(), &mFrustum, false);
      }
      c->end(); dev_->submit(*c);
      if (mirrorSky) renderSkyboxTo(reflColor_[i], reflW_[i], reflH_[i], mc);
      mirrorActive_[i] = true;
    }
    // Restaura buffers de culling da camera principal quando algum espelho usou os mesmos buffers na GPU.
    if (anyEmCull) scene_.cull(mainEmView, emCull_, false);
    if (anyPersistCull) runPersistCull(mainFrustum);
  }

  // Composicao dos espelhos renderizados neste quadro: a imagem refletida sobre o plano, pelo alfa do mirror.hlsl.
  void renderMirrorComposite(const Mat4& vp, Vec3 eye) {
    if (!mirrorReady_) return;
    bool any = false;
    for (size_t mi = 0; mi < mirrors_.size() && mi < kMaxMirrors; ++mi) {
      if (!mirrorActive_[mi]) continue;
      const MirrorDraw& md = mirrors_[mi];
      MirrorGPU g{};
      g.world = md.world; g.vp = vp; g.reflVp = mirrorVp_[mi];
      g.params[0] = md.s.strength; g.params[1] = reversedZ_ ? 1.f : -1.f;
      g.params[2] = static_cast<f32>(reflW_[mi]); g.params[3] = static_cast<f32>(reflH_[mi]);
      g.eyeFade[0] = eye.x; g.eyeFade[1] = eye.y; g.eyeFade[2] = eye.z; g.eyeFade[3] = md.s.maxDist;
      dev_->updateBuffer(mirrorCb_[mi], &g, sizeof g);
      any = true;
    }
    if (!any) return;
    auto c = dev_->beginCommands();
    c->beginKeep(color_, depth_);
    c->setPipeline(mirrorPipe_);
    for (size_t mi = 0; mi < mirrors_.size() && mi < kMaxMirrors; ++mi) {
      if (!mirrorActive_[mi]) continue;
      const MirrorDraw& md = mirrors_[mi];
      c->setUniform(0, mirrorCb_[mi]);
      c->setTexture(0, reflColor_[mi]);
      c->setVertexBuffer(md.mesh->vertex); c->setIndexBuffer(md.mesh->index);
      c->drawIndexed(md.mesh->count, 1);
    }
    c->end(); dev_->submit(*c);
  }

  // Passe de velocidade (motion.hlsl): (a) camera em tela cheia a partir do GBuf.w e do viewProj do quadro anterior; (b) so os objetos
  // em movimento do EM, com teste de profundidade menor-igual contra o depth do prepasso. Limites: o objeto e desenhado no LOD 0
  // (se o culling escolheu um LOD mais grosso, a borda pode ficar so com o movimento de camera); o caminho legado (lista draws_ da
  // CPU) nao tem matriz anterior e fica so com o movimento de camera; mais de kMvMaxObjects objetos em movimento: o excedente tambem.
  void runMotionVectors(const Mat4& view, const Mat4& proj, const Mat4& vp) {
    GpuZoneScope zone(dev_, "motion");
    auto it = targets_.find((static_cast<u64>(w_) << 32) | h_);   // o alvo mora no cache por tamanho: Scene e Game nao se destroem
    if (it == targets_.end()) return;
    if (it->second.motion.isNull()) it->second.motion = dev_->createTexture({w_, h_, 1, rhi::Format::RG16F, true}, nullptr);
    mvTex_ = it->second.motion;
    if (mvTex_.isNull()) return;

    // Historia da vista: some se o tamanho mudou ou a vista ficou alguns quadros sem desenhar; corte de camera sai do step().
    const int vi = mvView_;
    if (mvHistW_[vi] != w_ || mvHistH_[vi] != h_ || frame_ - mvHistFrame_[vi] > 4) mvHist_[vi].reset();
    mvHistW_[vi] = w_; mvHistH_[vi] = h_; mvHistFrame_[vi] = frame_;
    // A historia e a velocidade usam o viewProj SEM jitter (o jitter nao e movimento); so a rasterizacao dos objetos usa o com jitter.
    Camera camU = cam_; camU.jitterX = camU.jitterY = 0.f;
    const Mat4 vpU = camU.projection(static_cast<f32>(w_), static_cast<f32>(h_), reversedZ_) * view;
    MotionGPU cb{};
    cb.viewProj = vp; cb.unjitViewProj = vpU;
    // dt real desde o ultimo quadro DESTA vista: o corte por giro e em graus/s, nao por quadro (FPS baixo nao zera a historia).
    const auto nowT = std::chrono::steady_clock::now();
    const f32 mvDt = mvHistT_[vi].time_since_epoch().count() ? std::chrono::duration<f32>(nowT - mvHistT_[vi]).count() : 1.f / 60.f;
    mvHistT_[vi] = nowT;
    cb.prevViewProj = mvHist_[vi].step(vpU, cam_.eye, normalize(cam_.target - cam_.eye), 25.f, mvDt);
    fsr4Reset_ = !mvHist_[vi].hadPrev;   // sem historia (primeiro quadro, corte de camera, tamanho, cena): o upscaler temporal tambem descarta a dele
    cb.invView = render::rigidInverse(view);
    cb.proj[0] = proj.m[0][0]; cb.proj[1] = proj.m[1][1];
    cb.invSize[0] = 1.f / static_cast<f32>(w_); cb.invSize[1] = 1.f / static_cast<f32>(h_);
    cb.jitter[0] = cam_.jitterX; cb.jitter[1] = cam_.jitterY;
    cb.depthAB[0] = proj.m[2][2]; cb.depthAB[1] = proj.m[3][2]; cb.depthFar[0] = reversedZ_ ? 0.f : 1.f;
    dev_->updateBuffer(mvCb_, &cb, sizeof cb);

    // Objetos que mudaram de matriz neste quadro (a lista pode repetir indices ou ficar velha depois de remove()).
    mvObjCpu_.clear(); mvArgsCpu_.clear();
    if (mvObjReady_ && emFrame_ && em_ && em_->motionTracking()) {
      mvMovedScratch_ = em_->movedList();
      std::sort(mvMovedScratch_.begin(), mvMovedScratch_.end());
      mvMovedScratch_.erase(std::unique(mvMovedScratch_.begin(), mvMovedScratch_.end()), mvMovedScratch_.end());
      for (const u32 d : mvMovedScratch_) {
        if (mvObjCpu_.size() >= kMvMaxObjects) break;
        if (d >= em_->size() || !em_->movedThisFrame(d) || !(em_->flagsAt(d) & render::kProxyVisible)) continue;
        rhi::DrawIndexedIndirectArgs a;
        if (!scene_.meshLod0(*em_, em_->meshAt(d), a)) continue;
        a.firstInstance = static_cast<u32>(mvObjCpu_.size());
        mvObjCpu_.push_back({render::toMat4(em_->worldAt(d)), render::toMat4(em_->prevWorldAt(d))});
        mvArgsCpu_.push_back(a);
      }
    }
    // Objetos da lista da CPU (selecionado, translucido, emissivo, partes, espelho): a matriz anterior vem da chave do draw. Entram depois
    // dos do EM no mesmo buffer (o teto kMvMaxObjects e dividido); so os que mudaram de matriz, desenhados com a malha propria.
    const size_t emCount = mvObjCpu_.size();
    mvCpuMesh_.clear();
    {
      render::MotionPrevWorlds& pw = mvPrevCpu_[vi];
      if (!mvHist_[vi].hadPrev) pw.clear();   // primeiro quadro, corte de camera, troca de cena: sem anterior
      auto track = [&](const std::vector<Draw>& q) {
        for (const Draw& d : q) {
          Mat4 prev;
          if (!d.mkey || !pw.track(d.mkey, d.world, prev) || mvObjCpu_.size() >= kMvMaxObjects || d.mesh->count == 0) continue;
          mvObjCpu_.push_back({d.world, prev}); mvCpuMesh_.push_back(d.mesh);
        }
      };
      track(draws_); track(tdraws_);
      pw.endFrame();
    }
    const size_t n = mvObjCpu_.size();
    if (n && (!ensureBuffer(mvObjBuf_, mvObjCap_, n, sizeof(MotionObjGPU)) ||
              !ensureBuffer(mvArgsBuf_, mvArgsCap_, n, sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false))) mvObjCpu_.clear();
    if (!mvObjCpu_.empty()) {
      dev_->updateBuffer(mvObjBuf_, mvObjCpu_.data(), mvObjCpu_.size() * sizeof(MotionObjGPU));
      if (!mvArgsCpu_.empty()) dev_->updateBuffer(mvArgsBuf_, mvArgsCpu_.data(), mvArgsCpu_.size() * sizeof(rhi::DrawIndexedIndirectArgs));
    }

    auto c = dev_->beginCommands();
    c->begin(mvTex_, kNullHandle, 0.f, 0.f, 0.f, 0.f);   // zero = sem movimento
    c->setPipeline(mvCamPipe_);
    c->setUniform(0, mvCb_);
    c->setTexture(0, gbuf_);
    c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
    c->drawIndexed(3, 1);
    c->end(); dev_->submit(*c);
    fsr4Depth_ = kNullHandle;
    if (fsr4Use_) {   // profundidade R32F (mesma convencao do depth real) para o FSR 4, a partir do GBuf
      if (it->second.fsrDepth.isNull()) it->second.fsrDepth = dev_->createTexture({w_, h_, 1, rhi::Format::R32F, true}, nullptr);
      fsr4Depth_ = it->second.fsrDepth;
      if (!fsr4Depth_.isNull()) {
        auto d = dev_->beginCommands();
        d->begin(fsr4Depth_, kNullHandle, 0.f, 0.f, 0.f, 0.f);
        d->setPipeline(mvDepthPipe_);
        d->setUniform(0, mvCb_);
        d->setTexture(0, gbuf_);
        d->setVertexBuffer(fsVb_); d->setIndexBuffer(fsIb_);
        d->drawIndexed(3, 1);
        d->end(); dev_->submit(*d);
      }
    }
    if (!mvObjCpu_.empty()) {
      auto o = dev_->beginCommands();
      o->beginKeep(mvTex_, depth_);
      o->setPipeline(mvObjPipe_);
      o->setUniform(0, mvCb_);
      o->setStorage(0, mvObjBuf_);
      if (!identityInstBuf_.isNull()) o->setInstanceBuffer(identityInstBuf_);
      if (emCount) o->setVertexBuffer(scene_.megaVertex()), o->setIndexBuffer(scene_.megaIndex());
      for (u32 k = 0; k < emCount; ++k) {   // um draw por objeto: Objs[i.iid] e o par de matrizes dele
        o->drawIndexedIndirect(mvArgsBuf_, k * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
      }
      for (size_t k = 0; k < mvCpuMesh_.size(); ++k) {   // lista da CPU: malha propria, firstInstance = indice em Objs
        o->setVertexBuffer(mvCpuMesh_[k]->vertex); o->setIndexBuffer(mvCpuMesh_[k]->index);
        o->drawIndexed(mvCpuMesh_[k]->count, 1, static_cast<u32>(emCount + k));
      }
      o->end(); dev_->submit(*o);
    }
    mvObjDrawn_ = static_cast<u32>(mvObjCpu_.size());
    mvActive_ = true;
  }

  // FSR 4: o backend grava o upscale (cor out_ em resolucao de render -> RGBA16F na de saida) e uma copia leva o resultado ao formato de cor
  // do renderer, com alfa 1 (o FFX nao escreve alfa). Devolve a textura final ou nulo (o chamador cai no FSR 1; falha de despacho desliga o FSR 4).
  rhi::TextureId runFsr4() {
    if (!mvActive_ || mvTex_.isNull() || fsr4Depth_.isNull() || out_.isNull()) return kNullHandle;
    const Fsr4Pair fp = fsr4Lru_.get(fsrOutW_, fsrOutH_, static_cast<u32>(colorFmt_), [&] {
      Fsr4Pair n;   // STORAGE no bruto: o FFX escreve por compute
      n.raw = dev_->createTexture({fsrOutW_, fsrOutH_, 1, rhi::Format::RGBA16F, true, true}, nullptr);
      n.final = dev_->createTexture({fsrOutW_, fsrOutH_, 1, colorFmt_, true}, nullptr);
      if (n.isNull()) { if (!n.raw.isNull()) dev_->destroy(n.raw); if (!n.final.isNull()) dev_->destroy(n.final); n = {}; }
      return n;
    }, [&](Fsr4Pair o) { dev_->destroy(o.raw); dev_->destroy(o.final); });
    if (fp.isNull()) return kNullHandle;
    fsr4Raw_ = fp.raw; fsr4Final_ = fp.final;
    Fsr4Frame f;
    f.color = out_; f.depth = fsr4Depth_; f.motion = mvTex_; f.output = fsr4Raw_;
    f.renderW = w_; f.renderH = h_; f.outW = fsrOutW_; f.outH = fsrOutH_;
    f.jitterX = fsr4JitPx_[0]; f.jitterY = fsr4JitPx_[1];
    f.deltaMs = fsr4Dt_; f.nearZ = cam_.nearZ; f.farZ = cam_.farZ; f.fovY = cam_.fovY;
    f.depthInverted = reversedZ_;
    f.reset = fsr4Reset_ || fsr4LastView_ != mvView_ || fsr4LastOutW_ != fsrOutW_ || fsr4LastOutH_ != fsrOutH_;   // troca de vista: o contexto FFX e um so
    fsr4LastView_ = mvView_; fsr4LastOutW_ = fsrOutW_; fsr4LastOutH_ = fsrOutH_;
    if (!fsr4_.dispatch(f)) {
      fsr4Failed_ = true;
      debug().report("TOOL-W146", Severity::Warning, "FSR 4 falhou ao despachar: usando FSR 1 a partir de agora");
      return kNullHandle;
    }
    auto c = dev_->beginCommands();
    c->begin(fsr4Final_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
    c->setPipeline(mvCopyPipe_);
    c->setUniform(0, mvCb_);
    c->setTexture(0, fsr4Raw_);
    c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
    c->drawIndexed(3, 1);
    c->end(); dev_->submit(*c);
    return fsr4Final_;
  }

  bool runSsr(rhi::TextureId srcTex) { return runSsr(srcTex, ssr_); }
  // Mesmo passe, com destino escolhido: traca raios em meia resolucao e compoe com profundidade em dstTex.
  bool runSsr(rhi::TextureId srcTex, rhi::TextureId dstTex) {
    const u32 hw = std::max(1u, w_ / 2u), hh = std::max(1u, h_ / 2u);
    const rhi::TextureId half = cachedTarget(ssrHalfLru_, hw, hh, rhi::Format::RGBA16F, false);
    if (half.isNull()) return false;
    render::PassTimer ssrTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Ssr)]};
    {
      auto c = dev_->beginCommands();
      c->begin(half, kNullHandle, 0.f, 0.f, 0.f, 0.f);
      c->setPipeline(ssrPipe_);
      c->setUniform(0, ssrCb_);
      c->setTexture(0, gbuf_);
      c->setTexture(1, srcTex);
      c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
      recordDraw(*c, render::RenderPassId::Ssr, 3, 1);
      c->end(); dev_->submit(*c);
    }
    auto c = dev_->beginCommands();
    c->begin(dstTex, kNullHandle, 0.f, 0.f, 0.f, 0.f);
    c->setPipeline(ssrCompPipe_);
    c->setUniform(0, ssrCb_);
    c->setTexture(0, gbuf_);
    c->setTexture(1, srcTex);
    c->setTexture(2, half);
    c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
    recordDraw(*c, render::RenderPassId::Ssr, 3, 1);
    c->end(); dev_->submit(*c);
    return true;
  }

  void fullscreenPass(rhi::TextureId target, rhi::PipelineId pipe, rhi::BufferId cb, std::initializer_list<rhi::TextureId> texs, rhi::BufferId storage = kNullHandle) {
    auto c = dev_->beginCommands();
    c->begin(target, kNullHandle, 0.f, 0.f, 0.f, 0.f);
    c->setPipeline(pipe);
    c->setUniform(0, cb);
    if (!storage.isNull()) c->setStorage(0, storage);
    u32 slot = 0;
    for (rhi::TextureId t : texs) c->setTexture(slot++, t);
    c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
    c->drawIndexed(3, 1);
    c->end(); dev_->submit(*c);
  }

  // GTAO: calculo e filtro em meia resolucao, ampliacao para ao_. False se um alvo nao pode ser criado.
  bool runGtao() {
    const u32 hw = std::max(1u, w_ / 2), hh = std::max(1u, h_ / 2);
    const rhi::TextureId raw = cachedTarget(gtaoRawLru_, hw, hh, rhi::Format::R8, false), blur = cachedTarget(gtaoBlurLru_, hw, hh, rhi::Format::R8, false);
    if (raw.isNull() || blur.isNull()) return false;
    GpuZoneScope gpuZone(dev_, "gtao");
    {
      render::PassTimer t{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Ssao)]};
      fullscreenPass(raw, gtaoPipe_, gtaoCb_, {gbuf_});
    }
    render::PassTimer t{stats_.passes[static_cast<std::size_t>(render::RenderPassId::SsaoBlur)]};
    fullscreenPass(blur, gtaoBlurPipe_, gtaoCb_, {gbuf_, raw});
    fullscreenPass(ao_, gtaoUpPipe_, gtaoCb_, {gbuf_, blur});
    return true;
  }

  // Parametros da GI por sondas deste quadro. Dentro de uma Indirect Light Probe posta pelo usuario, vale a sonda dele (pelo peso dela).
  void updateProbeGi(const Mat4& view, const Mat4& proj) {
    const f32 weight = indirectOn_ ? 1.f - indirectWeight_ : 1.f;
    giOn_ = giWanted_ && giHas_ && !cam_.ortho && !gbuf_.isNull() && weight > 0.f;
    if (!giOn_) return;
    GiGPU g = giGrid_;
    auto set = [](f32 (&d)[4], const Vec3& v) { d[0] = v.x; d[1] = v.y; d[2] = v.z; };
    set(g.cam, cam_.eye);
    set(g.right, Vec3{view.m[0][0], view.m[1][0], view.m[2][0]} * (1.f / proj.m[0][0])); g.right[3] = static_cast<f32>(w_);
    set(g.up, Vec3{view.m[0][1], view.m[1][1], view.m[2][1]} * (1.f / proj.m[1][1])); g.up[3] = static_cast<f32>(h_);
    set(g.fwd, Vec3{-view.m[0][2], -view.m[1][2], -view.m[2][2]});   // a linha 2 da vista aponta para tras
    g.dim[3] = static_cast<u32>(frame_);
    g.params[0] = giIntensity_; g.params[1] = weight * (1.f - giMinAmbient_);
    dev_->updateBuffer(giCb_, &g, sizeof g);
  }

  // Le a grade em meia resolucao e amplia. Nulo se um alvo nao pode ser criado: o quadro sai com o ambiente uniforme.
  rhi::TextureId runProbeGi() {
    const u32 hw = std::max(1u, w_ / 2), hh = std::max(1u, h_ / 2);
    const rhi::TextureId half = cachedTarget(giHalfLru_, hw, hh, rhi::Format::RGBA16F, false),
                         blur = cachedTarget(giBlurLru_, hw, hh, rhi::Format::RGBA16F, false),
                         full = cachedTarget(giLru_, w_, h_, rhi::Format::RGBA16F, false);
    if (half.isNull() || full.isNull()) return kNullHandle;
    GpuZoneScope gpuZone(dev_, "probe_gi");
    fullscreenPass(half, giPipe_, giCb_, {gbuf_}, giBuf_);
    if (!blur.isNull() && !giBlurHPipe_.isNull() && !giBlurVPipe_.isNull()) {
      fullscreenPass(blur, giBlurHPipe_, giCb_, {gbuf_, half});
      fullscreenPass(half, giBlurVPipe_, giCb_, {gbuf_, blur});
    }
    fullscreenPass(full, giUpPipe_, giCb_, {gbuf_, half});
    return full;
  }

  LightPrism::Rt::DdgiVolumeDesc makeDdgi2Desc(f32 spacing) const {
    LightPrism::Rt::DdgiVolumeDesc d;
    const int gp = std::clamp(ddgi2Settings_.gridPreset, 0, 2);
    static constexpr u32 kGridNx[3] = {16u, 24u, 32u};
    static constexpr u32 kGridNy[3] = {8u,  12u, 12u};
    static constexpr u32 kGridNz[3] = {16u, 24u, 32u};
    d.nx = kGridNx[gp]; d.ny = kGridNy[gp]; d.nz = kGridNz[gp];
    d.spacing = std::clamp(spacing, 0.25f, 64.f);
    d.raysPerProbe = std::clamp(ddgi2Settings_.raysPerProbe, 16u, 256u);
    d.hysteresis = std::clamp(ddgi2Settings_.hysteresis, 0.5f, 0.99f);
    d.normalBias = 0.25f * std::clamp(ddgi2Settings_.normalBiasScale, 0.1f, 4.f);
    d.viewBias = 0.8f * std::clamp(ddgi2Settings_.viewBiasScale, 0.1f, 4.f);
    d.visSharpness = std::clamp(ddgi2Settings_.visSharpness, 1.f, 64.f);
    d.maxDistance = 2.5f * d.spacing;
    d.multiBounce = ddgi2Settings_.multiBounce ? 0.85f : 0.f;
    d.classify = true;
    d.relocate = true;
    d.irradianceGamma = 5.0f;
    return d;
  }

  void updateDdgi2(const Mat4&, const Mat4&) {
    const f32 weight = indirectOn_ ? 1.f - indirectWeight_ : 1.f;
    ddgi2On_ = ddgi2Wanted_ && ddgi2Ready_ && !cam_.ortho && !gbuf_.isNull() && lpBvhValid_ && lpTwoLevel_ && weight > 0.f;
  }

  bool prepareDdgiCascade(DdgiCascadeGpu& c, const LightPrism::Rt::DdgiVolumeDesc& desc, const LightPrism::Vec3& focus) {
    const bool needInit = !c.initialized || c.state.Desc().nx != desc.nx || c.state.Desc().ny != desc.ny ||
                          c.state.Desc().nz != desc.nz || std::abs(c.state.Desc().spacing - desc.spacing) > 1e-4f;
    if (needInit) {
      c.state.Init(desc, focus);
      c.initialized = true;
    } else {
      c.state.Recenter(focus);
    }

    u32 irrW = 0u, irrH = 0u, distW = 0u, distH = 0u;
    c.state.AtlasSizeIrr(irrW, irrH);
    c.state.AtlasSizeDist(distW, distH);
    if (c.irrAtlas.isNull() || c.distAtlas.isNull() || c.irrW != irrW || c.irrH != irrH || c.distW != distW || c.distH != distH) {
      if (!c.irrAtlas.isNull()) { dev_->destroy(c.irrAtlas); c.irrAtlas = kNullHandle; }
      if (!c.distAtlas.isNull()) { dev_->destroy(c.distAtlas); c.distAtlas = kNullHandle; }
      c.irrAtlas = dev_->createTexture({irrW, irrH, 1, rhi::Format::RGBA16F, true, true}, nullptr);
      c.distAtlas = dev_->createTexture({distW, distH, 1, rhi::Format::RG16F, true, true}, nullptr);
      c.irrW = irrW; c.irrH = irrH; c.distW = distW; c.distH = distH;
      if (c.irrAtlas.isNull() || c.distAtlas.isNull()) return false;
      auto cl = dev_->beginCommands();
      cl->begin(c.irrAtlas, kNullHandle, 0.f, 0.f, 0.f, 0.f);
      cl->end();
      cl->begin(c.distAtlas, kNullHandle, 0.f, 0.f, 0.f, 0.f);
      cl->end();
      dev_->submit(*cl);
    }

    const u32 cap0 = c.stateCap;
    if (!ensureBuffer(c.probeStateBuf, c.stateCap, c.state.Count(), 16u, rhi::BufferUsage::StorageRW, false)) return false;
    const bool doFullReset = c.state.FullResetPending() || (cap0 != c.stateCap);
    if (doFullReset) {
      std::vector<f32> zeros(static_cast<size_t>(c.stateCap) * 4u, 0.f);
      dev_->updateBuffer(c.probeStateBuf, zeros.data(), zeros.size() * sizeof(f32));

      const u32 total = c.state.Count();
      if (total == 0u) {
        c.state.ClearRecycledSlots();
        c.state.ClearFullResetPending();
      } else if (!ddgiClearPipe_.isNull() && !c.clearCb.isNull() &&
                 ensureBuffer(c.recycledBuf, c.recycledCap, total, sizeof(u32), rhi::BufferUsage::Storage, true)) {
        std::vector<u32> allSlots(total);
        for (u32 i = 0u; i < total; ++i) allSlots[i] = i;
        dev_->updateBuffer(c.recycledBuf, allSlots.data(), static_cast<size_t>(total) * sizeof(u32));
        const DdgiClearGpuCB ccb{{desc.nx, desc.ny, desc.nz, total}, {c.irrW, c.irrH, c.distW, c.distH}};
        dev_->updateBuffer(c.clearCb, &ccb, sizeof ccb);
        auto cl = dev_->beginCommands();
        cl->setPipeline(ddgiClearPipe_);
        cl->setUniform(0, c.clearCb);
        cl->setStorage(0, c.recycledBuf);
        cl->setStorageRW(0, c.probeStateBuf);
        cl->setTextureRW(0, c.irrAtlas);
        cl->setTextureRW(1, c.distAtlas);
        cl->dispatch(total, 1u, 1u);
        cl->end();
        dev_->submit(*cl);
        c.state.ClearRecycledSlots();
        c.state.ClearFullResetPending();
      }
    }
    return true;
  }

  void dispatchDdgiCascade(DdgiCascadeGpu& c, const LightPrism::Rt::DdgiVolumeDesc& desc, u32 budget, u32 maxRaysOverride = 0u) {
    if (budget == 0u) return;
    constexpr u32 kDdgiMaxRaysPerFrame = 8192u;
    constexpr u32 kDdgiMaxRaysWarmup = 12288u;
    const bool dirty = c.state.DirtyCount() > 0u;
    const u32 maxRays = (maxRaysOverride > 0u) ? maxRaysOverride : (dirty ? kDdgiMaxRaysWarmup : kDdgiMaxRaysPerFrame);
    const u32 minCap = (maxRaysOverride > 0u) ? 4u : 16u;
    const u32 rayCappedBudget = std::clamp(maxRays / std::max(desc.raysPerProbe, 32u), minCap, 192u);
    if (dirty) budget = std::max(budget, rayCappedBudget);
    budget = std::min({budget, rayCappedBudget, c.state.Count(), 512u});

    // Hoist ALL ensureBuffer / updateBuffer calls BEFORE beginCommands() (RHI hygiene).
    const auto& recycled = c.state.RecycledSlots();
    const bool doClear = !recycled.empty() && !ddgiClearPipe_.isNull() && !c.clearCb.isNull();
    u32 clearCount = 0u;
    if (doClear) {
      clearCount = static_cast<u32>(recycled.size());
      if (ensureBuffer(c.recycledBuf, c.recycledCap, clearCount, sizeof(u32), rhi::BufferUsage::Storage, true)) {
        dev_->updateBuffer(c.recycledBuf, recycled.data(), static_cast<size_t>(clearCount) * sizeof(u32));
        const DdgiClearGpuCB ccb{{desc.nx, desc.ny, desc.nz, clearCount}, {c.irrW, c.irrH, c.distW, c.distH}};
        dev_->updateBuffer(c.clearCb, &ccb, sizeof ccb);
        c.state.ClearRecycledSlots();
      } else {
        clearCount = 0u;
      }
    }

    const u32 n = c.state.BuildDispatchList(budget, ddgiPackedScratch_, ddgiToroidalScratch_);
    bool doDispatch = false;
    if (n > 0u) {
      const size_t rayElems = static_cast<size_t>(n) * desc.raysPerProbe;
      if (ensureBuffer(c.probeListBuf, c.listCap, n, sizeof(u32), rhi::BufferUsage::Storage, true) &&
          ensureBuffer(c.rayOutBuf, c.rayCap, rayElems, 32u, rhi::BufferUsage::StorageRW, false)) {
        dev_->updateBuffer(c.probeListBuf, ddgiPackedScratch_.data(), static_cast<size_t>(n) * sizeof(u32));
        std::array<u32, 512> listCbCpu{};
        std::memcpy(listCbCpu.data(), ddgiPackedScratch_.data(), static_cast<size_t>(n) * sizeof(u32));
        dev_->updateBuffer(c.probeListCb, listCbCpu.data(), sizeof listCbCpu);

        LightPrism::Rt::DdgiConstants cb = c.state.BuildConstants(0u, n);
        cb.raysPerProbe = desc.raysPerProbe;
        cb.hysteresis = desc.hysteresis;
        cb.normalBias = desc.normalBias;
        cb.viewBias = desc.viewBias;
        cb.visSharpness = desc.visSharpness;
        cb.multiBounce = desc.multiBounce;
        if (ddgi2Settings_.multiBounce) cb.flags |= 4u;
        cb.sunToLight[0] = ddgi2Settings_.sunToLight.x; cb.sunToLight[1] = ddgi2Settings_.sunToLight.y; cb.sunToLight[2] = ddgi2Settings_.sunToLight.z;
        cb.hasSun = ddgi2Settings_.hasSun ? 1.f : 0.f;
        cb.sunIrradiance[0] = ddgi2Settings_.sunIrradiance.x; cb.sunIrradiance[1] = ddgi2Settings_.sunIrradiance.y; cb.sunIrradiance[2] = ddgi2Settings_.sunIrradiance.z;
        cb.skyZenith[0] = ddgi2Settings_.skyZenith.x; cb.skyZenith[1] = ddgi2Settings_.skyZenith.y; cb.skyZenith[2] = ddgi2Settings_.skyZenith.z;
        cb.skyHorizon[0] = ddgi2Settings_.skyHorizon.x; cb.skyHorizon[1] = ddgi2Settings_.skyHorizon.y; cb.skyHorizon[2] = ddgi2Settings_.skyHorizon.z;
        cb.skyGround[0] = ddgi2Settings_.skyGround.x; cb.skyGround[1] = ddgi2Settings_.skyGround.y; cb.skyGround[2] = ddgi2Settings_.skyGround.z;
        cb.numPointLights = ddgiPointCount_;
        cb.numSpotLights = ddgiSpotCount_;
        cb.tlasNodeCount = lpTlasCount_;
        dev_->updateBuffer(c.cb, &cb, sizeof cb);
        doDispatch = true;
      }
    }

    if (clearCount == 0u && !doDispatch) return;

    auto cl = dev_->beginCommands();
    if (clearCount > 0u) {
      cl->setPipeline(ddgiClearPipe_);
      cl->setUniform(0, c.clearCb);
      cl->setStorage(0, c.recycledBuf);
      cl->setStorageRW(0, c.probeStateBuf);
      cl->setTextureRW(0, c.irrAtlas);
      cl->setTextureRW(1, c.distAtlas);
      cl->dispatch(clearCount, 1u, 1u);
    }

    if (doDispatch) {
      const bool useDxr = dev_->supportsRayTracing() && (rtBackend_ != 1) && !tlas_.isNull() && !rtInstBuf_.isNull() && ddgiDxrPipeReady_;
      if (useDxr) {
        cl->setPipeline(ddgiTraceDxrPipe_);
        cl->setUniform(0, c.cb);
        cl->setUniform(1, c.probeListCb);
        cl->setStorage(0, rtInstBuf_);
        cl->setStorage(1, imp_.points);
        cl->setStorage(2, imp_.spots);
        cl->setStorage(3, c.probeStateBuf);
        cl->setTexture(0, c.irrAtlas);
        cl->setStorageRW(0, c.rayOutBuf);
        cl->setAccel(0, tlas_);
      } else {
        cl->setPipeline(ddgiTracePipe_);
        cl->setUniform(0, c.cb);
        cl->setUniform(1, c.probeListCb);
        cl->setStorage(0, lpTlasNodes_);
        cl->setStorage(1, lpBvhNodes_);
        cl->setStorage(2, lpBvhVerts_);
        cl->setStorage(3, lpInst_);
        cl->setStorage(4, imp_.points);
        cl->setStorage(5, imp_.spots);
        cl->setStorage(6, c.probeStateBuf);
        cl->setTexture(0, c.irrAtlas);
        cl->setStorageRW(0, c.rayOutBuf);
      }
      cl->dispatch((desc.raysPerProbe + 63u) / 64u, n, 1u);

      cl->setPipeline(ddgiRelocPipe_);
      cl->setUniform(0, c.cb);
      cl->setStorage(0, c.probeListBuf);
      cl->setStorage(1, c.rayOutBuf);
      cl->setStorageRW(0, c.probeStateBuf);
      cl->dispatch((n + 63u) / 64u, 1u, 1u);

      cl->setPipeline(ddgiBlendIrrPipe_);
      cl->setUniform(0, c.cb);
      cl->setStorage(0, c.probeListBuf);
      cl->setStorage(1, c.rayOutBuf);
      cl->setStorage(2, c.probeStateBuf);
      cl->setTextureRW(0, c.irrAtlas);
      cl->dispatch(n, 1u, 1u);

      cl->setPipeline(ddgiBlendDistPipe_);
      cl->setUniform(0, c.cb);
      cl->setStorage(0, c.probeListBuf);
      cl->setStorage(1, c.rayOutBuf);
      cl->setStorage(2, c.probeStateBuf);
      cl->setTextureRW(0, c.distAtlas);
      cl->dispatch(n, 1u, 1u);

      c.state.AdvanceFrame();
    }

    cl->end();
    dev_->submit(*cl);
  }

  rhi::TextureId runDdgi2(const Mat4& view, const Mat4& proj) {
    if (imp_.points.isNull() || imp_.spots.isNull() || lpTlasNodes_.isNull() || lpBvhNodes_.isNull() ||
        lpBvhVerts_.isNull() || lpInst_.isNull() || lpBvhMats_.isNull()) {
      return kNullHandle;
    }
    const Vec3 focusTool = ddgi2Settings_.hasFocusPos ? ddgi2Settings_.focusPos : cam_.eye;
    const LightPrism::Vec3 focus{focusTool.x, focusTool.y, focusTool.z};

    const LightPrism::Rt::DdgiVolumeDesc nearDesc = makeDdgi2Desc(ddgi2Settings_.spacingNear);
    const f32 farSpacing = std::max(nearDesc.spacing * 2.f, ddgi2Settings_.spacingFar);
    const LightPrism::Rt::DdgiVolumeDesc farDesc = makeDdgi2Desc(farSpacing);

    if (!prepareDdgiCascade(ddgiCascades_[0], nearDesc, focus)) return kNullHandle;
    const bool dual = ddgi2Settings_.dualCascade;
    if (dual && !prepareDdgiCascade(ddgiCascades_[1], farDesc, focus)) return kNullHandle;

    const u32 hw = std::max(1u, w_ / 2u), hh = std::max(1u, h_ / 2u);
    const rhi::TextureId half = cachedTarget(giHalfLru_, hw, hh, rhi::Format::RGBA16F, false),
                         blur = cachedTarget(giBlurLru_, hw, hh, rhi::Format::RGBA16F, false),
                         full = cachedTarget(giLru_, w_, h_, rhi::Format::RGBA16F, false);
    if (half.isNull() || full.isNull()) return kNullHandle;

    GpuZoneScope gpuZone(dev_, "probe_gi");

    const u32 totalBudget = std::clamp(ddgi2Settings_.budget, 16u, 512u);
    const bool farNeedsWork = dual && (ddgiCascades_[1].state.DirtyCount() > 0u || !ddgiCascades_[1].state.RecycledSlots().empty());
    if (farNeedsWork) {
      const u32 farBudget = std::max(4u, totalBudget / 4u);
      const u32 nearBudget = std::max(4u, totalBudget - farBudget);
      constexpr u32 kWarmupTotal = 12288u;
      dispatchDdgiCascade(ddgiCascades_[0], nearDesc, nearBudget, (kWarmupTotal * 3u) / 4u);
      dispatchDdgiCascade(ddgiCascades_[1], farDesc, farBudget, kWarmupTotal / 4u);
    } else if (!dual || ddgiCascades_[0].state.DirtyCount() > 0u) {
      if (dual && (frame_ & 3u) == 3u) {
        const u32 farBudget = std::max(4u, totalBudget / 4u);
        const u32 nearBudget = std::max(4u, totalBudget - farBudget);
        dispatchDdgiCascade(ddgiCascades_[0], nearDesc, nearBudget, 9216u);
        dispatchDdgiCascade(ddgiCascades_[1], farDesc, farBudget, 2048u);
      } else {
        dispatchDdgiCascade(ddgiCascades_[0], nearDesc, totalBudget);
      }
    } else {
      if ((frame_ & 1u) == 0u) dispatchDdgiCascade(ddgiCascades_[0], nearDesc, totalBudget);
      else dispatchDdgiCascade(ddgiCascades_[1], farDesc, totalBudget);
    }

    const f32 weight = indirectOn_ ? 1.f - indirectWeight_ : 1.f;
    DdgiSampleGpuCB scb{};
    auto setVec4 = [](f32 (&d)[4], const Vec3& v, f32 w) { d[0] = v.x; d[1] = v.y; d[2] = v.z; d[3] = w; };
    setVec4(scb.cam, cam_.eye, nearDesc.normalBias);
    setVec4(scb.camRight, Vec3{view.m[0][0], view.m[1][0], view.m[2][0]} * (1.f / proj.m[0][0]), static_cast<f32>(w_));
    setVec4(scb.camUp, Vec3{view.m[0][1], view.m[1][1], view.m[2][1]} * (1.f / proj.m[1][1]), static_cast<f32>(h_));
    setVec4(scb.camFwd, Vec3{-view.m[0][2], -view.m[1][2], -view.m[2][2]}, nearDesc.viewBias);
    scb.params[0] = std::clamp(ddgi2Settings_.intensity, 0.f, 8.f);
    scb.params[1] = weight * (1.f - std::clamp(ddgi2Settings_.minAmbient, 0.f, 1.f));
    scb.params[2] = dual ? 1.f : 0.f;
    scb.params[3] = std::clamp(ddgi2Settings_.contactGi, 0.f, 1.f);

    auto fillCascadeCb = [](const DdgiCascadeGpu& cas, const LightPrism::Rt::DdgiVolumeDesc& d,
                            f32 (&originSpacing)[4], i32 (&scrollGamma)[4], u32 (&dimMaxDist)[4], f32 (&atlasInv)[4]) {
      const LightPrism::Rt::DdgiConstants k = cas.state.BuildConstants(0u, 0u);
      originSpacing[0] = k.origin[0]; originSpacing[1] = k.origin[1]; originSpacing[2] = k.origin[2]; originSpacing[3] = k.spacing;
      scrollGamma[0] = k.scroll[0]; scrollGamma[1] = k.scroll[1]; scrollGamma[2] = k.scroll[2];
      std::memcpy(&scrollGamma[3], &d.irradianceGamma, sizeof(f32));
      dimMaxDist[0] = k.dim[0]; dimMaxDist[1] = k.dim[1]; dimMaxDist[2] = k.dim[2];
      const f32 maxD = d.EffectiveMaxDistance();
      std::memcpy(&dimMaxDist[3], &maxD, sizeof(f32));
      atlasInv[0] = k.irrAtlasInvSize[0]; atlasInv[1] = k.irrAtlasInvSize[1];
      atlasInv[2] = k.distAtlasInvSize[0]; atlasInv[3] = k.distAtlasInvSize[1];
    };
    fillCascadeCb(ddgiCascades_[0], nearDesc, scb.nearOriginSpacing, scb.nearScrollGamma, scb.nearDimMaxDist, scb.nearAtlasInv);
    if (dual) {
      fillCascadeCb(ddgiCascades_[1], farDesc, scb.farOriginSpacing, scb.farScrollGamma, scb.farDimMaxDist, scb.farAtlasInv);
    } else {
      fillCascadeCb(ddgiCascades_[0], nearDesc, scb.farOriginSpacing, scb.farScrollGamma, scb.farDimMaxDist, scb.farAtlasInv);
    }
    dev_->updateBuffer(ddgiSampleCb_, &scb, sizeof scb);

    const auto& nearC = ddgiCascades_[0];
    const auto& farC = dual ? ddgiCascades_[1] : ddgiCascades_[0];
    {
      auto c = dev_->beginCommands();
      c->begin(half, kNullHandle, 0.f, 0.f, 0.f, 0.f);
      c->setPipeline(ddgiSamplePipe_);
      c->setUniform(0, ddgiSampleCb_);
      c->setTexture(0, gbuf_);
      c->setTexture(1, nearC.irrAtlas);
      c->setTexture(2, nearC.distAtlas);
      c->setTexture(3, farC.irrAtlas);
      c->setTexture(4, farC.distAtlas);
      c->setStorage(0, nearC.probeStateBuf);
      c->setStorage(1, farC.probeStateBuf);
      c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
      c->drawIndexed(3, 1);
      c->end();
      dev_->submit(*c);
    }
    if (!blur.isNull() && !giBlurHPipe_.isNull() && !giBlurVPipe_.isNull() && !giCb_.isNull()) {
      GiGPU bg{};
      bg.right[3] = static_cast<f32>(w_);
      bg.up[3] = static_cast<f32>(h_);
      dev_->updateBuffer(giCb_, &bg, sizeof bg);
      fullscreenPass(blur, giBlurHPipe_, giCb_, {gbuf_, half});
      fullscreenPass(half, giBlurVPipe_, giCb_, {gbuf_, blur});
    }
    fullscreenPass(full, ddgiUpPipe_, ddgiSampleCb_, {gbuf_, half});
    return full;
  }

  // Parametros da luz volumetrica deste quadro (volumetric.hlsl) e se ha algo para desenhar.
  void updateVolumetric(const LightFrame& fr, const Mat4& view, const Mat4& proj) {
    volOn_ = volReady_ && !cam_.ortho && !gbuf_.isNull() && (fr.volSunOn || !fr.volLocals.empty() || !fr.volWindows.empty());
    if (!volOn_) return;
    constexpr f32 kLocalGain = 0.25f;   // escala artistica de ponto e spot: perto da lampada o feixe nao vira uma mancha branca
    auto set = [](f32 (&d)[4], const Vec3& v, f32 w) { d[0] = v.x; d[1] = v.y; d[2] = v.z; d[3] = w; };
    VolGPU g{};
    const Vec3 right{view.m[0][0], view.m[1][0], view.m[2][0]}, up{view.m[0][1], view.m[1][1], view.m[2][1]};
    const Vec3 fwd{-view.m[0][2], -view.m[1][2], -view.m[2][2]};   // a linha 2 da vista aponta para tras
    const auto now = std::chrono::steady_clock::now();
    if (volLast_.time_since_epoch().count() != 0) {
      // Limita dt para evitar salto se a luz volumetrica ficou desligada por muito tempo.
      const double dt = std::clamp(std::chrono::duration<double>(now - volLast_).count(), 0.0, 0.25);
      volPhase_ += dt * static_cast<double>(fr.volDustSpeed);
      volMotesPhase_ += dt * static_cast<double>(fr.volMotesSpeed);
    }
    volLast_ = now;
    set(g.cam, cam_.eye, static_cast<f32>(volPhase_));
    set(g.right, right * (1.f / proj.m[0][0]), static_cast<f32>(w_));
    set(g.up, up * (1.f / proj.m[1][1]), static_cast<f32>(h_));
    set(g.fwd, fwd, 1000.f);
    g.params[0] = static_cast<f32>(fr.volSteps); g.params[1] = static_cast<f32>(std::max<u32>(8u, fr.volSteps / 2u));
    g.params[2] = fr.volDust; g.params[3] = fr.volDustScale;

    // Alem da ultima cascata a sombra responde "iluminado": o feixe do sol para no fim dela.
    f32 sunEnd = fr.volSun.distance;
    if (shadowCount_ > 0) sunEnd = std::min(sunEnd, fr.csm.gpu.cascades[shadowCount_ - 1].splitFar);
    set(g.sunTo, sunTo_, sunEnd);
    set(g.sunColor, fr.volSunColor, fr.volSun.density);
    g.sunExtra[0] = fr.volSun.anisotropy;
    g.counts[2] = fr.volSunOn ? 1.f : 0.f;
    g.counts[3] = fr.volMotes ? 1.f : 0.f;
    g.motes[0] = fr.volMotesDensity; g.motes[1] = fr.volMotesSize;
    g.motes[2] = fr.volMotesBrightness; g.motes[3] = static_cast<f32>(volMotesPhase_);
    const f32 sz = dot(sunTo_, fwd);
    if (fr.volSunOn && sz > 1e-3f) {   // disco do sol: some quando sai bem da borda da tela
      const f32 su = 0.5f + 0.5f * proj.m[0][0] * dot(sunTo_, right) / sz, sv = 0.5f - 0.5f * proj.m[1][1] * dot(sunTo_, up) / sz;
      g.sunExtra[1] = su; g.sunExtra[2] = sv;
      g.sunExtra[3] = std::clamp((1.6f - std::max(std::fabs(su - 0.5f), std::fabs(sv - 0.5f))) * 2.f, 0.f, 1.f);
    }
    u32 nw = 0;
    for (const LightWindow& w : fr.volWindows) {
      BeamSpace b;
      if (nw >= kMaxLightWindows || !makeBeamSpace(w, sunTo_ * -1.f, b)) continue;
      auto& d = g.windows[nw++];
      set(d.u, b.u.n, b.u.w); set(d.v, b.v.n, b.v.w); set(d.t, b.t.n, b.t.w);
      set(d.color, w.tint, w.params.density);
      d.extra[0] = w.params.anisotropy;
    }
    u32 nl = 0;
    for (const VolumetricLocal& l : fr.volLocals) {
      if (nl >= kMaxVolumetricLocals) break;
      auto& d = g.locals[nl++];
      set(d.posRange, l.position, l.range);
      set(d.color, l.color * kLocalGain, l.params.density);
      set(d.dirCos, l.direction, l.spot ? l.cosOuter : -2.f);
      d.extra[0] = l.params.anisotropy; d.extra[1] = l.coneScale; d.extra[2] = l.coneOffset;
      d.extra[3] = static_cast<f32>(l.shadowSlot < static_cast<int>(pointCount_) ? l.shadowSlot : -1);
    }
    g.counts[0] = static_cast<f32>(nl); g.counts[1] = static_cast<f32>(nw);
    volOn_ = fr.volSunOn || nl > 0 || nw > 0;
    if (volOn_) dev_->updateBuffer(volCb_, &g, sizeof g);
  }

  // Marcha em meia resolucao e juncao com `src` em volOut_. False se um alvo nao pode ser criado: o chamador segue com `src`.
  bool runVolumetric(rhi::TextureId src) {
    const u32 hw = (w_ + 1) / 2, hh = (h_ + 1) / 2;
    const rhi::TextureId half = cachedTarget(volHalfLru_, hw, hh, rhi::Format::RGBA16F, false);
    const rhi::TextureId blur = cachedTarget(volBlurLru_, hw, hh, rhi::Format::RGBA16F, false);
    volOut_ = cachedTarget(volLru_, w_, h_, colorFmt_, false);
    if (half.isNull() || blur.isNull() || volOut_.isNull()) return false;
    if (white_.isNull()) white_ = makeWhite();
    {
      auto c = dev_->beginCommands();
      c->begin(half, kNullHandle, 0.f, 0.f, 0.f, 0.f);
      c->setPipeline(volMarchPipe_);
      c->setUniform(0, volCb_); c->setUniform(1, csmCb_); c->setUniform(2, pointCb_);
      c->setTexture(0, gbuf_);
      for (u32 k = 0; k < 4; ++k) {   // vaga sem mapa neste quadro recebe a textura branca; o shader nao a le
        c->setTexture(1 + k, k < shadowCount_ ? shColor_[k] : white_);
        c->setTexture(5 + k, k < pointCount_ ? pointStrip_[k] : white_);
      }
      c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
      c->drawIndexed(3, 1);
      c->end(); dev_->submit(*c);
    }
    {
      auto c = dev_->beginCommands();
      c->begin(blur, kNullHandle, 0.f, 0.f, 0.f, 0.f);
      c->setPipeline(volBlurPipe_);
      c->setUniform(0, volCb_);
      c->setTexture(0, half);
      c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
      c->drawIndexed(3, 1);
      c->end(); dev_->submit(*c);
    }
    auto c = dev_->beginCommands();
    c->begin(volOut_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
    c->setPipeline(volApplyPipe_);
    c->setUniform(0, volCb_);
    c->setTexture(0, gbuf_); c->setTexture(1, src); c->setTexture(2, blur);
    c->setVertexBuffer(fsVb_); c->setIndexBuffer(fsIb_);
    c->drawIndexed(3, 1);
    c->end(); dev_->submit(*c);
    return true;
  }

  void runBloom() {
    BloomCB base{};
    base.srcSize[0] = static_cast<f32>(w_); base.srcSize[1] = static_cast<f32>(h_);
    base.haloSize[0] = static_cast<f32>(std::max(1u, w_ / 2)); base.haloSize[1] = static_cast<f32>(std::max(1u, h_ / 2));
    base.threshold = 0.f; base.strength = bloomStr_;
    BloomCB hz = base; hz.dir[0] = 1.f; hz.dir[1] = 0.f;
    BloomCB vt = base; vt.dir[0] = 0.f; vt.dir[1] = 1.f;
    dev_->updateBuffer(bloomCbThr_, &base, sizeof base);
    dev_->updateBuffer(bloomCbH_, &hz, sizeof hz);
    dev_->updateBuffer(bloomCbV_, &vt, sizeof vt);
    dev_->updateBuffer(bloomCbComp_, &base, sizeof base);
    auto fullscreen = [&](rhi::ICommandList& c, render::RenderPassId pass) {
      c.setVertexBuffer(fsVb_); c.setIndexBuffer(fsIb_); recordDraw(c, pass, 3, 1);
    };
    {
      render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::BloomExtract)]};
      auto c = dev_->beginCommands();
      c->begin(bloomA_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
      c->setPipeline(bloomThrPipe_); c->setUniform(0, bloomCbThr_); c->setTexture(0, glow_);
      fullscreen(*c, render::RenderPassId::BloomExtract); c->end(); dev_->submit(*c);
    }
    {
      render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::BloomBlurH)]};
      auto c = dev_->beginCommands();
      c->begin(bloomB_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
      c->setPipeline(bloomBlurPipe_); c->setUniform(0, bloomCbH_); c->setTexture(0, bloomA_);
      fullscreen(*c, render::RenderPassId::BloomBlurH); c->end(); dev_->submit(*c);
    }
    {
      render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::BloomBlurV)]};
      auto c = dev_->beginCommands();
      c->begin(bloomA_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
      c->setPipeline(bloomBlurPipe_); c->setUniform(0, bloomCbV_); c->setTexture(0, bloomB_);
      fullscreen(*c, render::RenderPassId::BloomBlurV); c->end(); dev_->submit(*c);
    }
    // Segunda passada de blur mais ampla (passo 2 px): espalhamento atmosferico suave sem novas texturas.
    {
      BloomCB hz2 = base; hz2.dir[0] = 2.f; hz2.dir[1] = 0.f;
      BloomCB vt2 = base; vt2.dir[0] = 0.f; vt2.dir[1] = 2.f;
      dev_->updateBuffer(bloomCbH_, &hz2, sizeof hz2);
      dev_->updateBuffer(bloomCbV_, &vt2, sizeof vt2);
      auto c1 = dev_->beginCommands();
      c1->begin(bloomB_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
      c1->setPipeline(bloomBlurPipe_); c1->setUniform(0, bloomCbH_); c1->setTexture(0, bloomA_);
      fullscreen(*c1, render::RenderPassId::BloomBlurH); c1->end(); dev_->submit(*c1);
      auto c2 = dev_->beginCommands();
      c2->begin(bloomA_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
      c2->setPipeline(bloomBlurPipe_); c2->setUniform(0, bloomCbV_); c2->setTexture(0, bloomB_);
      fullscreen(*c2, render::RenderPassId::BloomBlurV); c2->end(); dev_->submit(*c2);
    }
    {
      render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::BloomComposite)]};
      auto c = dev_->beginCommands();
      c->begin(outFull_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
      c->setPipeline(bloomCompPipe_); c->setUniform(0, bloomCbComp_); c->setTexture(0, postIn_); c->setTexture(1, bloomA_);
      fullscreen(*c, render::RenderPassId::BloomComposite); c->end(); dev_->submit(*c);
    }
  }

  void releaseImports() {
    for (auto h : imports_) if (dev_) dev_->destroy(h);
    imports_.clear(); imp_ = Imports{};
  }

  GpuMesh& upload(const Mesh& m) {
    GpuMesh& g = meshes_[&m];
    g.lastUse = frame_;
    if (!g.vertex.isNull() && g.posKey == m.pos.data() && g.nVert == m.pos.size() && g.nIdx == m.idx.size() && g.rev == m.revision) return g;
    // Buffers regravaveis com folga, escritos pela fila de comandos, em dois casos:
    //  - a malha ja foi enviada e mudou: costuma mudar de novo, entao atualiza no lugar;
    //  - malha pequena: criar buffer com dados iniciais custa 1 a 3 ms cada no D3D12, qualquer que seja o tamanho (as 14 malhas da
    //    grade do Game levavam ~80 ms no primeiro quadro). A grande segue imutavel: a folga e a copia extra pesariam.
    constexpr size_t kSmallMesh = 2048;   // vertices ou indices
    if (!m.pos.empty() && !m.idx.empty() && (!g.vertex.isNull() || (m.pos.size() <= kSmallMesh && m.idx.size() <= kSmallMesh * 3))) return updateInPlace(g, m);
    freeMesh(g);
    packVertices(m, packBuf_);
    // Buffers estaticos ja nascem com BIND_RAY_TRACING quando a GPU tem ray tracing: o BLAS (ensureBlas) usa esses mesmos buffers.
    const bool rt = dev_->supportsRayTracing();
    g.vertex = dev_->createBuffer({packBuf_.size() * sizeof(f32), rhi::BufferUsage::Vertex, false, 0u, false, rt}, packBuf_.data());
    g.index = dev_->createBuffer({m.idx.size() * sizeof(u32), rhi::BufferUsage::Index, false, 0u, false, rt}, m.idx.data());
    g.count = static_cast<u32>(m.idx.size());
    g.posKey = m.pos.data(); g.nVert = m.pos.size(); g.nIdx = m.idx.size(); g.rev = m.revision;
    g.vCap = packBuf_.size() * sizeof(f32); g.iCap = m.idx.size() * sizeof(u32);
    g.bounds = meshSphere(m, &g.halfExtents);
    return g;
  }

  // Regrava a malha nos buffers dela (USAGE_DEFAULT: o conteudo vale entre quadros, ao contrario do dinamico, que exige Map todo quadro).
  // Continua "estatica" para o ray tracing: o BLAS antigo e descartado e ensureBlas o refaz quando precisar.
  GpuMesh& updateInPlace(GpuMesh& g, const Mesh& m) {
    packVertices(m, packBuf_);
    const size_t vb = packBuf_.size() * sizeof(f32), ib = m.idx.size() * sizeof(u32);
    const bool rt = dev_->supportsRayTracing();
    dev_->destroyAccel(g.blas);
    g.blas = {};
    const auto ensure = [&](rhi::BufferId& b, size_t& cap, size_t need, rhi::BufferUsage usage) {
      if (g.rewritable && !b.isNull() && need <= cap) return;
      if (!b.isNull()) dev_->destroy(b);
      const size_t newCap = (need + need / 2 + 3) & ~size_t{3};
      b = dev_->createBuffer({newCap, usage, false, 0u, false, rt}, nullptr);
      cap = b.isNull() ? 0 : newCap;   // falhou: a proxima chamada tenta criar de novo
    };
    ensure(g.vertex, g.vCap, vb, rhi::BufferUsage::Vertex);
    ensure(g.index, g.iCap, ib, rhi::BufferUsage::Index);
    g.rewritable = true;
    if (!g.vertex.isNull()) dev_->updateBuffer(g.vertex, packBuf_.data(), vb);
    if (!g.index.isNull()) dev_->updateBuffer(g.index, m.idx.data(), ib);
    g.count = g.vertex.isNull() || g.index.isNull() ? 0u : static_cast<u32>(m.idx.size());
    g.posKey = m.pos.data(); g.nVert = m.pos.size(); g.nIdx = m.idx.size(); g.rev = m.revision;
    g.bounds = meshSphere(m, &g.halfExtents);
    return g;
  }

  GpuMesh& dynamicSlot(u32 slot, const Mesh& m) {
    GpuMesh& g = dyn_[slot];
    g.lastUse = frame_;
    packVertices(m, packBuf_);
    const size_t vb = packBuf_.size() * sizeof(f32), ib = m.idx.size() * sizeof(u32);
    if (g.vertex.isNull() || vb > g.vCap) {
      if (!g.vertex.isNull()) dev_->destroy(g.vertex);
      g.vCap = std::max<size_t>(vb, g.vCap + g.vCap / 2);
      g.vertex = dev_->createBuffer({g.vCap, rhi::BufferUsage::Vertex, true}, nullptr);
    }
    if (g.index.isNull() || ib > g.iCap) {
      if (!g.index.isNull()) dev_->destroy(g.index);
      g.iCap = std::max<size_t>(ib, g.iCap + g.iCap / 2);
      g.index = dev_->createBuffer({g.iCap, rhi::BufferUsage::Index, true}, nullptr);
    }
    if (vb) dev_->updateBuffer(g.vertex, packBuf_.data(), vb);
    if (ib) dev_->updateBuffer(g.index, m.idx.data(), ib);
    g.count = static_cast<u32>(m.idx.size());
    g.posKey = m.pos.data(); g.nVert = m.pos.size(); g.nIdx = m.idx.size(); g.rev = m.revision; g.dynamic = true;
    g.bounds = meshSphere(m, &g.halfExtents);
    return g;
  }

  void ensureShadowTargets(u32 res) {
    if (shW_ == res && !shColor_[0].isNull()) return;
    for (auto& t : shColor_) if (!t.isNull()) dev_->destroy(t);
    if (!shDepth_.isNull()) dev_->destroy(shDepth_);
    for (u32 k = 0; k < LightPrism::kMaxCsmCascades; ++k) shColor_[k] = dev_->createTexture({res, res, 1, rhi::Format::R32F, true}, nullptr);
    shDepth_ = dev_->createTexture({res, res, 1, rhi::Format::D32F, true}, nullptr);
    shW_ = res; shRes_ = static_cast<int>(res); shadowValid_ = false;
    csmCache_.Invalidate(); csmKeyValid_ = false;
  }

  void ensurePointTargets(u32 res) {
    bool ready = pointW_ == res && !pointDepth_.isNull();
    for (const auto& t : pointStrip_) ready = ready && !t.isNull();
    if (ready) return;
    for (auto& light : pointFaceCache_) {
      for (PointFaceCache& face : light) {
        const bool hadCachedFace = face.valid;
        face = {};
        face.targetResetPending = hadCachedFace;
      }
    }
    for (auto& t : pointStrip_) if (!t.isNull()) dev_->destroy(t);
    if (!pointDepth_.isNull()) dev_->destroy(pointDepth_);
    for (auto& t : pointStrip_) t = dev_->createTexture({res, 6 * res, 1, rhi::Format::R32F, true}, nullptr);
    pointDepth_ = dev_->createTexture({res, 6 * res, 1, rhi::Format::D32F, true}, nullptr);
    pointW_ = res;
  }

  void release() {
    if (!dev_) return;
    if (rtWarmFut_.valid()) rtWarmFut_.wait();   // o std::async nao pode sobreviver ao dispositivo
    rtPipesBuilt_ = false; rtWarmStarted_ = false;
    fsr_.release(); fsrOk_ = false; fsrActive_ = false; fsrWant_ = false; fsr4_ = {}; fsr4Use_ = fsr4Wanted_ = fsr4Ran_ = false;
    releaseTargetCaches();
    releaseImports();
    for (auto& [k, g] : meshes_) freeMesh(g);
    meshes_.clear();
    for (auto& [k, g] : dyn_) freeMesh(g);
    dyn_.clear();
    for (auto& [k, t] : targets_) destroyTarget(t);
    targets_.clear(); color_ = depth_ = bloomA_ = bloomB_ = outFull_ = out_ = glow_ = ssr_ = postIn_ = partTarget_ = sssMask_ = sssTmp_ = defGbuf0_ = defGbuf1_ = defGbuf2_ = defDepth_ = kNullHandle;
    for (auto& [k, t] : texs_) dev_->destroy(t);
    texs_.clear();
    for (auto& s : filterSamplers_) if (!s.isNull()) { dev_->destroy(s); s = kNullHandle; }
    if (!white_.isNull()) { dev_->destroy(white_); white_ = kNullHandle; }
    clearPersistentScene();
    scene_.release(); em_ = nullptr; emReady_ = false; emShadowReady_ = false; emFrame_ = false; emGroupDraw_.clear(); emGroupSerial_ = ~0ull;
    for (auto* h : {&vsEm_, &preVsEm_, &shVsEm_, &ptVsEm_, &pipeEm_, &pipeEmDs_, &preEmPipe_, &shEmPipe_, &shEmDsPipe_, &ptEmPipe_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    for (auto* h : {&motionPipe_, &motionCs_, &motionCb_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    for (auto* h : {&mvVs_, &mvPs_, &mvVsObj_, &mvPsObj_, &mvCamPipe_, &mvObjPipe_, &mvCb_, &mvObjBuf_, &mvArgsBuf_, &mvDepthPs_, &mvCopyPs_, &mvDepthPipe_, &mvCopyPipe_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    mvObjCap_ = mvArgsCap_ = 0; mvReady_ = mvObjReady_ = mvActive_ = false; mvTex_ = kNullHandle;   // a textura e do cache de alvos (destroyTarget)
    for (auto* h : {&cullPipe_, &cullCs_, &cullCb_, &cullBatchBuf_, &compactBuf_, &cullArgsBuf_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    cullBatchCap_ = compactCap_ = cullArgsCap_ = 0; gpuCullFrame_ = false;
    for (auto* h : {&occVs_, &occPs_, &hizPs_, &occCs_, &occVsEm_, &occCsEm_, &occDepthPipe_, &occDepthEmPipe_, &hizPipe_, &occPipe_, &occEmPipe_, &occCb_, &occBatchCb_, &occCompactBuf_, &occArgsBuf_, &emOccVis_, &emOccArgs_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    for (auto& h : hizCb_) if (!h.isNull()) { dev_->destroy(h); h = kNullHandle; }
    for (auto& [k, s] : hizSets_) destroyHiz(s);
    hizSets_.clear(); occCompactCap_ = occArgsCap_ = emOccVisCap_ = emOccArgsCap_ = 0; occReady_ = false; occEmReady_ = false; gpuOccFrame_ = false; emOccFrame_ = false; drawCompact_ = drawArgs_ = emDrawVis_ = emDrawArgs_ = kNullHandle;
    for (u32 i = 0; i < kMaxMirrors; ++i) {
      for (auto* h : {&reflColor_[i], &reflDepth_[i], &mirrorFrameCb_[i], &mirrorCb_[i], &mirrorInstBuf_[i]}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
      mirrorActive_[i] = false; reflW_[i] = reflH_[i] = 0; mirrorInstCap_[i] = 0;
    }
    for (auto* h : {&mirrorPipe_, &mirrorVs_, &mirrorPs_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    mirrorReady_ = false; mirrors_.clear();
    for (auto* h : {&ssrCb_, &ssrPipe_, &ssrCompPipe_, &ssrPs_, &ssrCompPs_, &sssProfilesBuf_, &sssCb_, &sssMaskInstBuf_, &sssMaskPipe_, &sssMaskPipeDs_, &sssBlurHPipe_, &sssBlurVPipe_, &sssMaskVs_, &sssMaskPs_, &sssBlurVs_, &sssBlurHPs_, &sssBlurVPs_, &defGbufVs_, &defGbufVsEm_, &defGbufPs_, &defLightPs_, &defGbufPipe_, &defGbufDsPipe_, &defGbufEmPipe_, &defGbufEmDsPipe_, &defLightPipe_, &defFrameCb_, &defFwdInstBuf_, &frameCb_, &objCb_, &identityInstBuf_, &instBuf_, &emiInstBuf_, &transInstBuf_, &shadowInstBuf_, &prepassInstBuf_, &shCb_, &csmCb_, &iblCb_, &pointCb_, &brdfTex_, &shDepth_, &pointDepth_, &pipe_, &shPipe_, &shDsPipe_, &ptPipe_, &pointClearPipe_, &vs_, &ps_, &legacyVs_, &legacyPs_, &shVs_, &shPs_, &ptVs_, &ptPs_, &pointClearPs_,
                    &prePipe_, &ssaoPipe_, &blurPipe_, &fsVb_, &fsIb_, &ssaoCb_, &preVs_, &prePs_, &fsVs_, &ssaoPs_, &blurPs_,
                    &emiPipe_, &emiPs_, &transPipe_, &pipeDs_, &transPipeDs_, &bloomThrPipe_, &bloomBlurPipe_, &bloomCompPipe_, &bloomCbThr_, &bloomCbH_, &bloomCbV_, &bloomCbComp_, &bloomThrPs_, &bloomBlurPs_, &bloomCompPs_,
                    &partVs_, &partPsAlpha_, &partPsAdd_, &partPsGlow_, &partPipeAlpha_, &partPipeAdd_, &partPipeGlow_, &partVb_, &partIb_, &partCb_, &partBuf_,
                    &fxaaPs_, &fxaaPipe_, &fxaaCb_, &postFxPs_, &postFxPipe_, &postFxCb_,
                    &gtaoPs_, &gtaoBlurPs_, &gtaoUpPs_, &gtaoPipe_, &gtaoBlurPipe_, &gtaoUpPipe_, &gtaoCb_, &giPs_, &giBlurHPs_, &giBlurVPs_, &giUpPs_, &giPipe_, &giBlurHPipe_, &giBlurVPipe_, &giUpPipe_, &giCb_, &giBuf_, &giZero_,
                    &ddgiClearCs_, &ddgiTraceCs_, &ddgiTraceDxrCs_, &ddgiRelocCs_, &ddgiBlendIrrCs_, &ddgiBlendDistCs_, &ddgiSamplePs_, &ddgiUpPs_,
                    &ddgiClearPipe_, &ddgiTracePipe_, &ddgiTraceDxrPipe_, &ddgiRelocPipe_, &ddgiBlendIrrPipe_, &ddgiBlendDistPipe_, &ddgiSamplePipe_, &ddgiUpPipe_, &ddgiSampleCb_,
                    &volMarchPs_, &volBlurPs_, &volApplyPs_, &volMarchPipe_, &volBlurPipe_, &volApplyPipe_, &volCb_,
                    &skyPs_, &skyPipe_, &skyCb_, &sunVisCs_, &sunVisPipe_, &sunVisCb_, &sunVisBuf_, &sunVisCopyPs_, &sunVisCopyPipe_,
                    &rtReflCs_, &rtReflPipe_, &rtReflCb_, &rtReflBuf_, &rtReflCompPs_, &rtReflCompPipe_, &rtInstBuf_, &rtLightsBuf_,
                    &lpRtCs_, &lpRtPipe_, &lpBvhNodes_, &lpBvhVerts_, &lpBvhMats_, &lpTlasNodes_, &lpInst_, &lpEmBuf_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    for (auto& v : rtAccum_) { for (int i = 0; i < 2; ++i) for (auto* h : {&v.color[i], &v.meta[i]}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; } v = RtAccumView{}; }
    for (auto* h : {&rtAccumCs_, &rtAccumPipe_, &rtAccumCb_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    rtAccumReady_ = false; rtAccumUsed_ = false;
    sunVisReady_ = false; sunVisCap_ = 0; sunTo_ = {0.f, 1.f, 0.f}; sunMaxDist_ = 60.f; rtSunSoftness_ = 0.02f; rtSunSamples_ = 1;
    sunVisActive_ = false;
    rtReflReady_ = false; rtReflActive_ = false; lpRtReady_ = false; lpRtActive_ = false; lpBvhValid_ = false; lpBvhSig_ = 0; lpEmValid_ = false; lpEmSig_ = 0;
    rtRefl_ = false; rtAo_ = false; rtGi_ = false; rtLocalShadows_ = false;
    rtReflCap_ = 0; rtInstCap_ = 0; rtInstSig_ = 0; rtLightsCap_ = 0; lpBvhNodesCap_ = lpBvhVertsCap_ = lpBvhMatsCap_ = lpTlasCap_ = lpInstCap_ = 0; lpTwoLevel_ = false; lpBlasGen_ = 0; lpMirrorNodes_.clear(); lpMirrorVerts_.clear(); lpMirrorMats_.clear(); lpMirrorTlas_.clear(); lpMirrorInst_.clear(); lpEmCap_ = lpEmCount_ = 0; lpEmTotalPower_ = 0.f; rtLocalLightCount_ = 0; rtInstCpu_.clear(); rtLightsCpu_.clear();
    partCap_ = 0; partReady_ = false; partLightValid_ = false; partSunHas_ = false; pdraws_.clear(); partCpu_.clear();
    volPhase_ = 0.0; volMotesPhase_ = 0.0; volLast_ = {};
    defReady_ = false; defWarned_ = false; defFwdInstCap_ = 0; defFwdQueue_.clear(); defFwdInstCpu_.clear(); renderPath_ = RenderPath::ForwardPlus;
    gtaoReady_ = giReady_ = giWanted_ = giHas_ = giOn_ = false; aoMethod_ = 0; giCap_ = 0; giTex_ = kNullHandle;
    for (auto& cas : ddgiCascades_) {
      for (auto* h : {&cas.irrAtlas, &cas.distAtlas, &cas.probeStateBuf, &cas.probeListBuf, &cas.probeListCb, &cas.rayOutBuf, &cas.cb, &cas.recycledBuf, &cas.clearCb}) {
        if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
      }
      cas = DdgiCascadeGpu{};
    }
    ddgi2Ready_ = ddgi2Wanted_ = ddgi2On_ = ddgiDxrPipeReady_ = false;
    lpTlasCount_ = ddgiPointCount_ = ddgiSpotCount_ = 0u;
    ddgi2Settings_ = {}; ddgiPackedScratch_.clear(); ddgiToroidalScratch_.clear();
    fxaaReady_ = false;
    postFxReady_ = false; postFxOn_ = false; postFxApplied_ = false;
    skyReady_ = false; skyWanted_ = false;
    for (auto& t : shColor_) if (!t.isNull()) { dev_->destroy(t); t = kNullHandle; }
    for (auto& t : pointStrip_) if (!t.isNull()) { dev_->destroy(t); t = kNullHandle; }
    pointW_ = 0; pointOn_ = false; pointCount_ = 0; pointFaceCache_ = {};
    instCap_ = 0; emiInstCap_ = 0; transInstCap_ = 0; shadowInstCap_ = 0; prepassInstCap_ = 0; identityInstCap_ = 0; sssMaskInstCap_ = 0;
    sssReady_ = false; sssCallerCount_ = 0; sssCallerAnyPhysical_ = false; sssCallerSet_ = false; sssProfilesDirty_ = false; anyPhysicalSss_ = false;
    sssMaskDraws_.clear(); sssMaskInstCpu_.clear(); drawSssSlots_.clear(); tdrawSssSlots_.clear();
    instCpu_.clear(); emiCpu_.clear(); transCpu_.clear();
    clusters_.reset(); lp_.reset();
    releaseSunAccel(); accelInst_.clear(); rtSun_ = false;
    shW_ = 0; shRes_ = 0; shadowCount_ = 0; shadowValid_ = false;
    csmCache_.Invalidate(); csmCasterKey_ = 0; csmKeyValid_ = false;
    draws_.clear(); dev_ = nullptr;
  }

  rhi::IDevice* dev_ = nullptr;
  // Sombra do sol por raio (GPU): TLAS do quadro, capacidade dele, instancias montadas e se o quadro pediu o efeito.
  rhi::AccelId tlas_ = kNullHandle;
  u32 tlasCap_ = 0;
  u64 tlasSig_ = 0;
  u64 rtInstSig_ = 0;
  u64 lastDrawSig_ = 0;
  bool lastEmActive_ = false;
  std::vector<rhi::AccelInstance> accelInst_;
  u64 emAccelContentSerial_ = 0, emAccelLayoutSerial_ = 0, emAccelLayerMask_ = 0, emAccelUid_ = 0;
  bool emAccelValid_ = false, emAccelNonCasters_ = false;
  std::vector<rhi::AccelInstance> emAccelInst_;
  std::vector<RtInstInfo> emRtInstCpu_;
  struct EmBlasEntry { rhi::AccelId blas; u32 version = 0; i32 vertexOffset = 0; u32 indexOffset = 0; };
  std::unordered_map<u32, EmBlasEntry> emBlasCache_;
  u64 emBlasLayoutSerial_ = 0, emBlasUid_ = 0;
  rhi::BufferId emBlasVb_, emBlasIb_;
  bool rtSun_ = false;
  u64 rtLayerMask_ = ~0ull;
  // Visibilidade do sol por pixel (sunvis.hlsl): pipeline de compute, buffer de saida (um f32 por pixel) e o estado do quadro.
  rhi::ShaderId sunVisCs_;
  rhi::PipelineId sunVisPipe_;
  rhi::BufferId sunVisCb_, sunVisBuf_;
  u32 sunVisCap_ = 0;
  bool sunVisReady_ = false;
  rhi::ShaderId sunVisCopyPs_;          // passo de copia (buffer -> R32F)
  rhi::PipelineId sunVisCopyPipe_;
  rhi::TextureId sunVisTex_;            // SunVisMap: visibilidade por pixel na resolucao da tela
  bool sunVisActive_ = false;           // o quadro atual usa a visibilidade por raio (ver end())
  Vec3 sunTo_{0.f, 1.f, 0.f};   // direcao da superficie ate o sol (do LightFrame)
  f32 sunMaxDist_ = 60.f;       // alcance do raio de sombra em metros (do LightFrame)
  // Passe unificado de RT na GPU (DXR/RayQuery + Light Prism GPU BVH + Hibrido + Denoiser Bilateral + Escala de Resolucao).
  bool rtRefl_ = false, rtReflReady_ = false, rtReflActive_ = false, rtSunHas_ = false;
  bool lpRtReady_ = false, lpRtActive_ = false, lpBvhValid_ = false;
  bool lazyRt_ = false, rtPipesBuilt_ = false, rtWarmStarted_ = false;   // RT preguicoso (ver setLazyRt)
  std::future<void> rtWarmFut_;
  bool rtAo_ = false, rtGi_ = false, rtLocalShadows_ = false, rtDenoise_ = true;
  int rtBackend_ = 0, rtScale_ = 0;
  bool rtTemporal_ = false, rtAccumUsed_ = false, rtAccumReady_ = false;
  bool rtAoSkipped_ = false, rtViewActive_ = true;
  u32 rtDispatchCount_ = 0;
  f32 rtTemporalAlpha_ = 0.1f;
  RtDumpCap rtDump_;
  // Acumulacao temporal do RT: cbuffer igual a rt_accum.hlsl e a historia por vista (Scene/Game): saida acumulada e metadados
  // (profundidade, contagem, gbuf.xy) em ping-pong. Reset: ver recordRtAccum.
  struct RtAccumCB { f32 sizeParams[4]; f32 accumParams[4]; };
  struct RtAccumView {
    rhi::BufferId color[2], meta[2];
    u32 colorCap[2] = {0, 0}, metaCap[2] = {0, 0};
    u32 w = 0, h = 0, sig = 0;
    u64 lastFrame = 0;
    int cur = 0;
    bool valid = false;
  };
  RtAccumView rtAccum_[2];
  rhi::ShaderId rtAccumCs_;
  rhi::PipelineId rtAccumPipe_;
  rhi::BufferId rtAccumCb_;
  // O RT em modo temporal pede os vetores de movimento (como o FSR 4): ha efeito com ruido por quadro para acumular.
  bool rtTemporalWanted() const { return rtTemporal_ && (rtGi_ || rtAo_ || rtLocalShadows_ || rtSun_); }
  u32 rtAoRays_ = 16, rtGiRays_ = 2, rtSunSamples_ = 1, rtLocalLightCount_ = 0;
  f32 rtReflMaxDist_ = 50.f, rtReflStrength_ = 1.f, rtReflRoughCutoff_ = 0.55f, rtReflBlur_ = 1.f, rtSunIntensity_ = 1.f;
  f32 rtAoRadius_ = 0.6f, rtGiDist_ = 8.f, rtSunSoftness_ = 0.02f, rtDenoiseStrength_ = 0.85f;
  Vec3 rtSunColor_{1.f, 1.f, 1.f}, rtSkyColor_{0.25f, 0.35f, 0.5f};
  std::vector<RtInstInfo> rtInstCpu_;
  std::vector<RtLocalLight> rtLightsCpu_;
  rhi::BufferId rtInstBuf_, rtLightsBuf_, rtReflCb_, rtReflBuf_;
  rhi::BufferId lpEmBuf_;   // emissores para o GI do Light Prism (ver RtEmTri)
  u32 lpEmCap_ = 0, lpEmCount_ = 0;
  f32 lpEmTotalPower_ = 0.f;
  bool lpEmValid_ = false;
  u64 lpEmSig_ = 0;
  void uploadEmitters(std::vector<RtEmTri>& em, u64 sig) {
    lpEmTotalPower_ = weightEmitters(em);
    lpEmCount_ = static_cast<u32>(em.size());
    if (ensureBuffer(lpEmBuf_, lpEmCap_, std::max<size_t>(1, em.size()), sizeof(RtEmTri)) && !em.empty())
      dev_->updateBuffer(lpEmBuf_, em.data(), em.size() * sizeof(RtEmTri));
    lpEmValid_ = true;
    lpEmSig_ = sig;
  }
  // Amostragem direta de emissor no GI do Light Prism (MIS). Desligue com a variavel de ambiente TOOL_RT_GI_DIRECT=0 para comparar.
  static bool rtGiDirectFromEnv() { const char* v = std::getenv("TOOL_RT_GI_DIRECT"); return !(v && v[0] == '0'); }
  bool rtGiDirect_ = rtGiDirectFromEnv();
  bool rtDxrNee_ = false;   // ultimo passe DXR usou a amostragem direta de emissor (ver rtDxrDirectEmitters)
  rhi::BufferId lpBvhNodes_, lpBvhVerts_, lpBvhMats_;
  rhi::BufferId lpTlasNodes_, lpInst_;   // TLAS e instancias (sempre ligados; no modo plano sao 1 folha e 1 instancia)
  u32 rtInstCap_ = 0, rtLightsCap_ = 0, rtReflCap_ = 0;
  u32 lpBvhNodesCap_ = 0, lpBvhVertsCap_ = 0, lpBvhMatsCap_ = 0, lpTlasCap_ = 0, lpInstCap_ = 0;
  bool lpTwoLevel_ = false;   // o conteudo atual dos buffers da BVH e de dois niveis (senao plano)
  u64 lpBlasGen_ = 0;         // geracao das BLAS ja enviadas
  std::vector<u8> lpMirrorTlas_, lpMirrorInst_;
  // Copia na CPU do ultimo envio da BVH do Light Prism: um Refit mantem tamanho e ordem, entao so os blocos que mudaram sobem.
  std::vector<u8> lpMirrorNodes_, lpMirrorVerts_, lpMirrorMats_;
  // Envia so os blocos de 64 KB diferentes do ultimo envio. Com 100 mil instancias e um objeto andando, a BVH inteira (~30 MB)
  // custava ~10 ms por atualizacao no PCIe x4 da RX 6500 XT; o Refit muda poucos blocos (folhas do objeto e o caminho ate a raiz).
  void uploadChanged(rhi::BufferId buf, std::vector<u8>& mirror, const void* data, size_t bytes, bool full) {
    const u8* src = static_cast<const u8*>(data);
    if (full || mirror.size() != bytes) { dev_->updateBuffer(buf, data, bytes); mirror.assign(src, src + bytes); return; }
    constexpr size_t kChunk = 64u * 1024u;
    auto flush = [&](size_t a, size_t e) { dev_->updateBufferRange(buf, a, src + a, e - a); std::memcpy(mirror.data() + a, src + a, e - a); };
    size_t run = SIZE_MAX;
    for (size_t off = 0; off < bytes; off += kChunk) {
      const bool diff = std::memcmp(mirror.data() + off, src + off, std::min(kChunk, bytes - off)) != 0;
      if (diff && run == SIZE_MAX) run = off;
      else if (!diff && run != SIZE_MAX) { flush(run, off); run = SIZE_MAX; }
    }
    if (run != SIZE_MAX) flush(run, bytes);
  }
  u64 lpBvhSig_ = 0;
  rhi::ShaderId rtReflCs_, rtReflCompPs_, lpRtCs_;
  rhi::PipelineId rtReflPipe_, rtReflCompPipe_, lpRtPipe_;
  // FSR 1: passe, pedido do chamador e estado (disponivel / ativo no ultimo quadro / aviso ja dado).
  render::Fsr1Pass fsr_;
  bool fsrOk_ = false, fsrWant_ = false, fsrActive_ = false, fsrWarned_ = false;
  f32 fsrSharp_ = 0.2f; u32 fsrOutW_ = 0, fsrOutH_ = 0; std::string fsrWhy_;
  std::unique_ptr<LightPrism::IGraphicsDevice> lp_;
  std::unique_ptr<LightPrism::ClusterSystem> clusters_;
  rhi::ShaderId vs_, ps_, legacyVs_, legacyPs_, shVs_, shPs_, ptVs_, ptPs_, pointClearPs_, preVs_, prePs_, fsVs_, ssaoPs_, blurPs_;
  rhi::PipelineId prePipe_, ssaoPipe_, blurPipe_;
  rhi::BufferId fsVb_, fsIb_, ssaoCb_;
  rhi::PipelineId pipe_, shPipe_, shDsPipe_, ptPipe_, pointClearPipe_;
  u64 batchCbUploads_ = 0;
  rhi::BufferId frameCb_, objCb_, identityInstBuf_, instBuf_, emiInstBuf_, transInstBuf_, shadowInstBuf_, prepassInstBuf_, shCb_, csmCb_, iblCb_, pointCb_;
  u32 identityInstCap_ = 0, instCap_ = 0, emiInstCap_ = 0, transInstCap_ = 0, shadowInstCap_ = 0, prepassInstCap_ = 0;
  // Culling GPU: pipeline de compute, cbuffer de planos, descritores de lote, buffer compactado (UAV+SRV) e args indiretos.
  rhi::ShaderId cullCs_; rhi::PipelineId cullPipe_;
  rhi::BufferId cullCb_, cullBatchBuf_, compactBuf_, cullArgsBuf_;
  u32 cullBatchCap_ = 0, compactCap_ = 0, cullArgsCap_ = 0;
  std::vector<CullBatchGPU> cullBatchCpu_;
  std::vector<rhi::DrawIndexedIndirectArgs> cullArgsCpu_;
  bool gpuCull_ = true, gpuCullFrame_ = false;
  // Oclusao GPU (HiZ): pipelines, buffers do estagio 2, piramides por tamanho de vista e os buffers que o passe opaco desenha
  // (drawCompact_/drawArgs_ = saida do frustum, ou do teste de oclusao quando ele rodou no quadro).
  bool gpuOcc_ = false, gpuOccFrame_ = false, emOccFrame_ = false, occReady_ = false, occEmReady_ = false;
  rhi::ShaderId occVs_, occPs_, hizPs_, occCs_, occVsEm_, occCsEm_;
  rhi::PipelineId occDepthPipe_, occDepthEmPipe_, hizPipe_, occPipe_, occEmPipe_;
  rhi::BufferId occCb_, occBatchCb_, hizCb_[kHizMaxLevels], occCompactBuf_, occArgsBuf_, emOccVis_, emOccArgs_, drawCompact_, drawArgs_, emDrawVis_, emDrawArgs_;
  u32 occCompactCap_ = 0, occArgsCap_ = 0, emOccVisCap_ = 0, emOccArgsCap_ = 0;
  std::unordered_map<u64, HizSet> hizSets_;
  // Entity Manager (EM2): cena persistente na GPU (scene_), pipelines com VS por indirecao e o cache de texturas por grupo.
  render::GpuScene scene_;
  render::EntityManager* em_ = nullptr;
  render::EmCullSettings emCull_;
  rhi::ShaderId vsEm_, preVsEm_, shVsEm_, ptVsEm_;
  rhi::PipelineId pipeEm_, pipeEmDs_, preEmPipe_, shEmPipe_, shEmDsPipe_, ptEmPipe_;
  bool emReady_ = false, emShadowReady_ = false, emFrame_ = false, emHasDs_ = false, emUpdateFailed_ = false;
  u32 emDraws_ = 0;
  struct EmGroupDraw { rhi::TextureId tex, ntex; bool ds = false; bool nearest = false; };
  std::vector<EmGroupDraw> emGroupDraw_;
  u64 emGroupSerial_ = ~0ull;
  // Cena persistente (experimento --gpu-motion): pipeline de movimento+culling, buffers imutaveis e lotes fixos.
  struct PersistBatch { const Mesh* mesh = nullptr; rhi::TextureId tex, ntex; bool doubleSided = false; bool textureNearest = false; u32 first = 0, count = 0; };
  rhi::ShaderId motionCs_; rhi::PipelineId motionPipe_; rhi::BufferId motionCb_;
  rhi::BufferId persistInst_, persistMotion_, persistBatchBuf_, persistCompact_, persistArgs_;
  std::vector<PersistBatch> persistBatches_;
  std::vector<rhi::DrawIndexedIndirectArgs> persistArgsCpu_;
  bool persistReady_ = false, persistFrame_ = false;
  u32 persistCount_ = 0, persistMaxCount_ = 0;
  f32 persistTime_ = 0.f;
  u64 persistBuildBytes_ = 0, persistBuilds_ = 0;
  u32 cpuVisibleOpaque_ = 0;
  std::vector<InstanceGPU> instCpu_, emiCpu_, transCpu_;
  std::vector<Mat4> ecsPartWorlds_;
  std::vector<Vec3> ecsPartAlbedo_, ecsPartEmissive_;
  std::vector<PrepassInstanceGPU> prepassCpu_;
  std::array<ShadowQueue, LightPrism::kMaxCsmCascades> csmQueues_;
  std::array<ShadowQueue, kMaxPointShadowLights * kMaxPointShadowFaces> pointQueues_;
  std::vector<const Draw*> shadowCasters_, shadowDrawsScratch_;
  std::vector<render::SphereBounds> shadowCasterBounds_;
  std::vector<render::RenderQueueItem> queueItems_;
  render::RenderQueues renderQueues_;
  std::vector<BatchItem> opaqueItemsScratch_, prepassItemsScratch_, emissionItemsScratch_, transparentItemsScratch_, shadowItemsScratch_;
  BatchPlan opaquePlan_, prepassPlan_, emissionPlan_, transparentPlan_;
  std::vector<ShadowInstanceGPU> shadowInstances_;
  rhi::TextureId brdfTex_;
  bool indirectOn_ = false;                     // sonda de luz indireta ativa neste quadro (ver setIndirectProbe)
  LightPrism::Ibl::Sh9 indirectSh_{};           // SH9 da sonda (ja multiplicada pela intensidade)
  f32 indirectWeight_ = 0.f;
  rhi::TextureId pointStrip_[kMaxPointShadowLights], pointDepth_;
  u32 pointW_ = 0, pointCount_ = 0, pointRes_ = 512;
  bool pointOn_ = false, ssaoOn_ = false;
  // SSR: ligado neste quadro, e se o pipeline do ssr.hlsl existe (sem ele o reflexo fica desligado).
  bool ssrOn_ = false, ssrReady_ = false;
  // ---- Vetores de movimento (motion.hlsl) ----
  // MotionCB (208 B): igual ao cbuffer do shader. Objeto em movimento: mundo atual e anterior (128 B), lido por Objs[batchInfo.x].
  struct MotionGPU { Mat4 viewProj, unjitViewProj, prevViewProj, invView; f32 proj[2]; f32 invSize[2]; f32 jitter[2]; f32 depthAB[2]; f32 depthFar[4]; };
  static_assert(sizeof(MotionGPU) == 304, "layout do cbuffer MotionCB");
  struct MotionObjGPU { Mat4 world, prevWorld; };
  static constexpr int kMvViews = 2;            // Scene e Game
  static constexpr u32 kMvMaxObjects = 4096;    // objetos em movimento por quadro; o excedente fica so com o movimento de camera
  bool mvWanted_ = false, mvReady_ = false, mvObjReady_ = false;
  bool mvOn_ = false;                           // este quadro gera velocidade
  bool mvActive_ = false;                       // o ultimo end() gerou velocidade
  int mvView_ = 0;
  u32 mvObjDrawn_ = 0;
  u64 emUid_ = 0;
  render::MotionHistory mvHist_[kMvViews];
  render::MotionPrevWorlds mvPrevCpu_[kMvViews];   // mundo anterior dos draws da CPU com chave, por vista (vazio sem consumidor)
  u64 mvKey_ = 0; u32 mvKeyOrd_ = 0; bool mvKeyOn_ = false;
  std::vector<const GpuMesh*> mvCpuMesh_;          // malha de cada objeto da CPU no passe de velocidade (mesma ordem de mvObjCpu_ depois dos do EM)
  u32 mvHistW_[kMvViews] = {}, mvHistH_[kMvViews] = {};
  u64 mvHistFrame_[kMvViews] = {};
  std::chrono::steady_clock::time_point mvHistT_[kMvViews] = {};   // instante do ultimo step() de cada vista (dt do corte por giro)
  rhi::TextureId mvTex_;
  rhi::ShaderId mvVs_, mvPs_, mvVsObj_, mvPsObj_;
  rhi::PipelineId mvCamPipe_, mvObjPipe_, mvDepthPipe_, mvCopyPipe_;
  rhi::ShaderId mvDepthPs_, mvCopyPs_;
  // FSR 4 (passo 6b): backend, estado por vista e alvos. fsr4Use_ vale o quadro inteiro (decidido em begin()): jitter, velocidade e despacho andam juntos.
  Fsr4Backend fsr4_;
  bool fsr4Wanted_ = false, fsr4Use_ = false, fsr4Failed_ = false, fsr4Ran_ = false, fsr4Reset_ = false;
  int fsr4Idx_[2] = {-1, -1};                      // fase de jitter por vista (Scene e Game tem cameras independentes)
  f32 fsr4JitPx_[2] = {0.f, 0.f};                  // jitter deste quadro em pixels (o que o FFX recebe)
  f32 fsr4Dt_ = 16.6f; std::chrono::steady_clock::time_point fsr4T_[2]{};
  int fsr4LastView_ = -1; u32 fsr4LastOutW_ = 0, fsr4LastOutH_ = 0;
  rhi::TextureId fsr4Depth_, fsr4Raw_, fsr4Final_;  // profundidade R32F (res. de render), saida do FFX RGBA16F e a copia no formato de cor (res. de saida)
  // Q-006: alvos de pos-processo por tamanho (Scene e Game renderizam em tamanhos diferentes no mesmo quadro). Os membros
  // sunVisTex_/fxaaOut_/postFxOut_/volOut_/fsr4Raw_/fsr4Final_ apontam para a entrada da vista atual; quem libera e o cache.
  struct Fsr4Pair { rhi::TextureId raw, final; bool isNull() const { return raw.isNull() || final.isNull(); } };
  render::SizeLru<rhi::TextureId, 3> sunVisLru_, fxaaLru_, postFxLru_, ssrHalfLru_, volHalfLru_, volBlurLru_, volLru_, gtaoRawLru_, gtaoBlurLru_, giHalfLru_, giBlurLru_, giLru_;
  render::SizeLru<Fsr4Pair, 3> fsr4Lru_;
  // Cria o alvo (w, h, fmt) so se ainda nao existe para esse tamanho; devolve o handle (nulo se a criacao falhar).
  rhi::TextureId cachedTarget(render::SizeLru<rhi::TextureId, 3>& lru, u32 w, u32 h, rhi::Format fmt, bool storage) {
    return lru.get(w, h, static_cast<u32>(fmt) * 2u + (storage ? 1u : 0u),
                   [&] { return dev_->createTexture({w, h, 1, fmt, true, storage}, nullptr); },
                   [&](rhi::TextureId t) { dev_->destroy(t); });
  }
  void releaseTargetCaches() {
    auto drop = [&](rhi::TextureId t) { dev_->destroy(t); };
    sunVisLru_.clear(drop); fxaaLru_.clear(drop); postFxLru_.clear(drop); ssrHalfLru_.clear(drop); volHalfLru_.clear(drop); volBlurLru_.clear(drop); volLru_.clear(drop);
    gtaoRawLru_.clear(drop); gtaoBlurLru_.clear(drop); giHalfLru_.clear(drop); giBlurLru_.clear(drop); giLru_.clear(drop); giTex_ = kNullHandle;
    fsr4Lru_.clear([&](Fsr4Pair o) { dev_->destroy(o.raw); dev_->destroy(o.final); });
    sunVisTex_ = fxaaOut_ = postFxOut_ = volOut_ = fsr4Raw_ = fsr4Final_ = kNullHandle;
  }
  rhi::BufferId mvCb_, mvObjBuf_, mvArgsBuf_;
  u32 mvObjCap_ = 0, mvArgsCap_ = 0;
  std::vector<MotionObjGPU> mvObjCpu_;
  std::vector<rhi::DrawIndexedIndirectArgs> mvArgsCpu_;
  std::vector<u32> mvMovedScratch_;
  // ---- Espelho planar (docs/planos/54) ----
  static constexpr u32 kMaxMirrors = 4;   // espelhos por quadro: cada um renderiza a cena de novo, na sua escala
  struct MirrorDraw { const GpuMesh* mesh = nullptr; Mat4 world; render::mirror::Settings s; u32 drawIndex = ~0u; };
  struct MirrorGPU { Mat4 world, vp, reflVp; f32 params[4]; f32 eyeFade[4]; };   // igual ao cbuffer MirrorCB de mirror.hlsl
  static_assert(sizeof(MirrorGPU) == 224, "layout do cbuffer MirrorCB");
  std::vector<MirrorDraw> mirrors_;
  bool mirrorReady_ = false;
  rhi::ShaderId mirrorVs_, mirrorPs_;
  rhi::PipelineId mirrorPipe_;
  rhi::TextureId reflColor_[kMaxMirrors], reflDepth_[kMaxMirrors];
  u32 reflW_[kMaxMirrors] = {}, reflH_[kMaxMirrors] = {};
  rhi::BufferId mirrorFrameCb_[kMaxMirrors], mirrorCb_[kMaxMirrors], mirrorInstBuf_[kMaxMirrors];
  u32 mirrorInstCap_[kMaxMirrors] = {};
  Mat4 mirrorVp_[kMaxMirrors];
  bool mirrorActive_[kMaxMirrors] = {};
  // Parametros do SSR por quadro: 48 bytes, mesmo layout do cbuffer SsrCB de ssr.hlsl (linhas de 16 bytes).
  struct SsrGPU {
    float proj00, proj11;      // P00 e P11 da projecao
    float invW, invH;          // 1 / tamanho da imagem
    u32 w, h, steps;           // tamanho e passos do raio
    float maxDist;             // alcance do raio, metros de view
    float thickness, strength; // espessura aceita e intensidade maxima
    float roughCutoff, blur;   // rugosidade de corte e suavizacao 5-tap
  };
  static_assert(sizeof(SsrGPU) == 48, "SsrGPU deve ter o mesmo tamanho do cbuffer SsrCB (ssr.hlsl)");
  rhi::ShaderId ssrPs_, ssrCompPs_;
  rhi::PipelineId ssrPipe_, ssrCompPipe_;
  rhi::BufferId ssrCb_;
  // GTAO (gtao.hlsl) e GI por sondas (gi_probes.hlsl; GiGPU = cbuffer GiCB).
  bool gtaoReady_ = false;
  int aoMethod_ = 0;
  rhi::ShaderId gtaoPs_, gtaoBlurPs_, gtaoUpPs_;
  rhi::PipelineId gtaoPipe_, gtaoBlurPipe_, gtaoUpPipe_;
  rhi::BufferId gtaoCb_;
  struct GiGPU { f32 cam[4], right[4], up[4], fwd[4], grid[4]; u32 dim[4]; f32 params[4], extra[4]; };
  static_assert(sizeof(GiGPU) == 128, "layout do cbuffer GiCB");
  bool giReady_ = false, giWanted_ = false, giHas_ = false, giOn_ = false;
  f32 giIntensity_ = 1.f, giMinAmbient_ = 0.f;
  GiGPU giGrid_{};                      // parte fixa da grade atual; a camera entra a cada quadro
  rhi::ShaderId giPs_, giBlurHPs_, giBlurVPs_, giUpPs_;
  rhi::PipelineId giPipe_, giBlurHPipe_, giBlurVPipe_, giUpPipe_;
  rhi::BufferId giCb_, giBuf_;
  u32 giCap_ = 0;
  rhi::TextureId giTex_, giZero_;       // GiMap deste quadro (do cache de alvos) e a textura zerada
  // LP-GI 2.0 (DDGI 2.0): Dual-cascade compute GI + half-res sampling & upsampling.
  bool ddgi2Ready_ = false, ddgi2Wanted_ = false, ddgi2On_ = false, ddgiDxrPipeReady_ = false;
  u32 lpTlasCount_ = 0, ddgiPointCount_ = 0, ddgiSpotCount_ = 0;
  Ddgi2Settings ddgi2Settings_{};
  DdgiCascadeGpu ddgiCascades_[2];
  rhi::ShaderId ddgiClearCs_, ddgiTraceCs_, ddgiTraceDxrCs_, ddgiRelocCs_, ddgiBlendIrrCs_, ddgiBlendDistCs_, ddgiSamplePs_, ddgiUpPs_;
  rhi::PipelineId ddgiClearPipe_, ddgiTracePipe_, ddgiTraceDxrPipe_, ddgiRelocPipe_, ddgiBlendIrrPipe_, ddgiBlendDistPipe_, ddgiSamplePipe_, ddgiUpPipe_;
  rhi::BufferId ddgiSampleCb_;
  std::vector<u32> ddgiPackedScratch_, ddgiToroidalScratch_;
  // Luz volumetrica: mesmo layout do cbuffer VolCB de volumetric.hlsl.
  struct VolGPU {
    f32 cam[4], right[4], up[4], fwd[4], params[4], counts[4], sunTo[4], sunColor[4], sunExtra[4];
    struct { f32 posRange[4], color[4], dirCos[4], extra[4]; } locals[kMaxVolumetricLocals];
    struct { f32 u[4], v[4], t[4], color[4], extra[4]; } windows[kMaxLightWindows];
    f32 motes[4];
  };
  static_assert(sizeof(VolGPU) == 736, "layout do cbuffer VolCB");
  bool volOn_ = false, volReady_ = false;
  rhi::ShaderId volMarchPs_, volBlurPs_, volApplyPs_;
  rhi::PipelineId volMarchPipe_, volBlurPipe_, volApplyPipe_;
  rhi::BufferId volCb_;
  rhi::TextureId volOut_;
  std::chrono::steady_clock::time_point volLast_{};
  double volPhase_ = 0.0;        // fase acumulada da poeira (mudar velocidade nao causa salto)
  double volMotesPhase_ = 0.0;   // fase acumulada das particulas finas (motes) nos feixes
  // Particulas: pedidos do quadro, copia de juncao, shaders/pipelines e buffers (quads, quad unitario, indices, cbuffer).
  std::vector<ParticleDraw> pdraws_;
  std::vector<ParticleQuadGPU> partCpu_;
  rhi::ShaderId partVs_, partPsAlpha_, partPsAdd_, partPsGlow_;
  rhi::PipelineId partPipeAlpha_, partPipeAdd_, partPipeGlow_;
  rhi::BufferId partVb_, partIb_, partCb_, partBuf_;
  u32 partCap_ = 0, partDrawn_ = 0;
  bool partReady_ = false, partEnabled_ = true, softReady_ = false;
  bool partLightValid_ = false, partSunHas_ = false;
  Vec3 partSunDir_{0.f, 1.f, 0.f}, partSunColor_{1.f, 1.f, 1.f}, partAmbColor_{0.28f, 0.33f, 0.42f};
  f32 partSunIntensity_ = 0.f;
  // FXAA na GPU (fxaa.hlsl)
  rhi::ShaderId fxaaPs_;
  rhi::PipelineId fxaaPipe_;
  rhi::BufferId fxaaCb_;
  rhi::TextureId fxaaOut_;
  bool fxaaReady_ = false, fxaaOn_ = false;
  // Pos-processamento de imagem na GPU (postfx.hlsl)
  rhi::ShaderId postFxPs_;
  rhi::PipelineId postFxPipe_;
  rhi::BufferId postFxCb_;
  rhi::TextureId postFxOut_;
  bool postFxReady_ = false, postFxOn_ = false, postFxApplied_ = false;
  PostFx postFx_;
  // Skybox na GPU (renderSkybox): shader, pipeline, constantes e o pedido do quadro (drawSkybox).
  rhi::ShaderId skyPs_;
  rhi::PipelineId skyPipe_;
  rhi::BufferId skyCb_;
  SkyboxDraw sky_{};
  bool skyReady_ = false, skyWanted_ = false;
  std::array<std::array<PointFaceCache, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFaceCache_{};
  u32 pointFaces_[kMaxPointShadowLights] = {};
  ShadowLight pointLights_[kMaxPointShadowLights];
  Mat4 pointVp_[kMaxPointShadowLights][kMaxPointShadowFaces];
  std::vector<rhi::BufferId> imports_;
  Imports imp_{};
  struct TexCacheKey {
    u64 id = 0;
    render::MipMode mode = render::MipMode::Color;
    bool operator==(const TexCacheKey& o) const { return id == o.id && mode == o.mode; }
  };
  struct TexCacheHash {
    size_t operator()(const TexCacheKey& k) const noexcept {
      return std::hash<u64>{}(k.id) ^ (static_cast<size_t>(k.mode) * 0x9E3779B97F4A7C15ull);
    }
  };
  std::unordered_map<TexCacheKey, rhi::TextureId, TexCacheHash> texs_;
  std::array<rhi::SamplerId, 7> filterSamplers_{};
  int texFilter_ = 5;   // padrao: Anisotropic 8x
  rhi::SamplerId activeSampler(bool nearest) const {
    return filterSamplers_[static_cast<size_t>(nearest ? 0 : std::clamp(texFilter_, 0, 6))];
  }
  // OpenGL usa GLSL com sampler combinado; D3D12/D3D11/Vulkan usam samplers imutaveis na root signature.
  void bindMaterialTextures(rhi::ICommandList& c, rhi::TextureId albedo, rhi::TextureId normal, bool nearest, u32 normalSlot = kNormalMapSlot) const {
    const rhi::TextureId a = albedo.isNull() ? white_ : albedo;
    const rhi::TextureId n = normal.isNull() ? white_ : normal;
    if (dev_->backend() == rhi::Backend::GLES) {
      const rhi::SamplerId smp = activeSampler(nearest);
      c.setTextureSampler(0, a, smp);
      if (normalSlot_) c.setTextureSampler(normalSlot, n, smp);
    } else {
      c.setTexture(0, a);
      if (normalSlot_) c.setTexture(normalSlot, n);
    }
  }
  rhi::TextureId white_;
  rhi::TextureId makeWhite() { const u8 px[4] = {255, 255, 255, 255}; return dev_->createTexture({1, 1, 1, rhi::Format::RGBA8, false}, px); }
  Draw makeDraw(const GpuMesh* g, const Mat4& world, const Material& mat) {
    f32 tw = 0, th = 0;
    if (white_.isNull() && dev_) white_ = makeWhite();
    const render::MipMode albedoMode = mat.alphaCutoff > 0.f ? render::MipMode::AlphaCutoff : render::MipMode::Color;
    const rhi::TextureId tex = textureFor(mat.albedoMap, tw, th, albedoMode, mat.alphaCutoff > 0.f ? mat.alphaCutoff : 0.5f);
    // Normal map do material: so cria/usa textura se o pipeline tem o slot; sem mapa fica a textura branca (nao e lida: forca 0).
    f32 nw = 0, nh = 0;
    rhi::TextureId ntex = normalSlot_ && mat.normalMap ? textureFor(mat.normalMap, nw, nh, render::MipMode::Normal) : white_;
    if (nw <= 0.f) ntex = white_;   // textura invalida: sem normal map
    Draw d{g, world, mat, tex, tw, th, ntex};
    if (nw <= 0.f) d.mat.normalMap = nullptr;   // marca "sem mapa" (makeInstanceGPU zera a forca)
    return d;
  }
  rhi::TextureId shColor_[LightPrism::kMaxCsmCascades], shDepth_; u32 shW_ = 0; int shRes_ = 0;
  u32 shadowCount_ = 0;
  bool shadowOn_ = false, open_ = false, shadowSkip_ = false, shadowValid_ = false;
  Mat4 cascadeVp_[LightPrism::kMaxCsmCascades];
  // Cache por cascata (LightPrism::CascadeCache): ultimo viewProj/texel/profundidade desenhados e assinatura dos casters.
  LightPrism::CascadeCache csmCache_;
  LightPrism::CsmCascadeGPU cascadeRendered_[LightPrism::kMaxCsmCascades]{};
  u64 csmCasterKey_ = 0;
  f32 cascadeTexel_[LightPrism::kMaxCsmCascades]{};
  bool cascadeRender_[LightPrism::kMaxCsmCascades]{}, csmKeyValid_ = false;
  int shadowView_ = -1;
  std::string lastError_;
  Camera cam_; Vec3 clear_; f32 clearAlpha_ = 1.f; f32 cam_zNear_ = 0.1f, cam_zFar_ = 100.f;
  std::vector<Draw> draws_;
  std::vector<Draw> tdraws_;
  std::vector<u32> sortOrder_, sortKeys_;       // indices e chaves da ordenacao de draws_ em end()

  static InstanceGPU makeInstanceGPU(const Draw& d, f32 alpha, u8 sssSlot = 0u) {
    InstanceGPU inst;
    std::memcpy(inst.world, &d.world, sizeof inst.world);
    inst.color[0] = d.mat.albedo.x; inst.color[1] = d.mat.albedo.y; inst.color[2] = d.mat.albedo.z; inst.color[3] = alpha;
    inst.metallic = d.mat.metallic; inst.roughness = d.mat.roughness;
    const u8 profIdx = sssSlot ? sssSlot : localSssProfileIdx(d.mat.localSss);
    inst.receiveShadow = packShadowAndSss(d.mat.receiveShadow, profIdx);
    // Material avancado nas sobras do layout de 160 B: tiling xy em pad/texInfo.w, offset xy em emissive.w/fogColor.w,
    // forca do normal map + alpha cutoff empacotados em fogParams.w.
    inst.pad = d.mat.uvTiling[0];
    inst.texInfo[0] = d.tw; inst.texInfo[1] = d.th;
    inst.texInfo[2] = render::packShaderInfo(d.tw > 0.f, d.mat.shaderMode, d.mat.clearcoat, d.mat.transmission, 3u, d.mat.sspEnabled, d.mat.textureNearest, d.mat.alphaBlend);
    inst.texInfo[3] = d.mat.uvTiling[1];
    inst.emissive[0] = d.mat.emissive.x; inst.emissive[1] = d.mat.emissive.y; inst.emissive[2] = d.mat.emissive.z;
    inst.emissive[3] = d.mat.uvOffset[0];
    inst.fogColor[0] = d.mat.fogColor.x; inst.fogColor[1] = d.mat.fogColor.y; inst.fogColor[2] = d.mat.fogColor.z;
    inst.fogColor[3] = d.mat.uvOffset[1];
    inst.fogParams[0] = d.mat.fogStart; inst.fogParams[1] = d.mat.fogEnd; inst.fogParams[2] = d.mat.fogAmount;
    inst.fogParams[3] = packMaterialExtra(d.mat.normalMap ? d.mat.normalStrength : 0.f, d.mat.alphaCutoff);
    return inst;
  }

  bool ensureBuffer(rhi::BufferId& buf, u32& cap, size_t required, size_t stride,
                    rhi::BufferUsage usage = rhi::BufferUsage::Storage, bool dynamic = false, bool vertexBuffer = false) {
    if (required == 0) return true;
    if (required <= cap && !buf.isNull()) return true;
    u32 newCap = cap ? cap : 64u;
    while (newCap < required) newCap *= 2u;
    if (!buf.isNull()) dev_->destroy(buf);
    buf = dev_->createBuffer({static_cast<size_t>(newCap) * stride, usage, dynamic, usage == rhi::BufferUsage::Indirect ? 0u : static_cast<u32>(stride), vertexBuffer}, nullptr);
    cap = newCap;
    return !buf.isNull();
  }

  bool ensureIdentityInstBuf(u32 needed) {
    if (needed == 0) return true;
    if (needed <= identityInstCap_ && !identityInstBuf_.isNull()) return true;
    u32 cap = identityInstCap_ ? identityInstCap_ : 65536u;
    while (cap < needed) {
      if (cap > (0xFFFFFFFFu >> 1)) { cap = needed; break; }
      cap *= 2u;
    }
    if (!identityInstBuf_.isNull()) { dev_->destroy(identityInstBuf_); identityInstBuf_ = kNullHandle; }
    std::vector<u32> ids(cap);
    for (u32 i = 0; i < cap; ++i) ids[i] = i;
    identityInstBuf_ = dev_->createBuffer({static_cast<size_t>(cap) * sizeof(u32), rhi::BufferUsage::Vertex, false}, ids.data());
    identityInstCap_ = identityInstBuf_.isNull() ? 0u : cap;
    return !identityInstBuf_.isNull();
  }

  // Entity Manager: texturas e dupla face de cada grupo (refeito so quando a tabela de grupos muda ou um grupo vazio e reativado).
  void refreshEmGroupDraws() {
    const u64 serial = scene_.layoutSerial();
    const u32 ng = em_->groupCount();
    const bool layoutChanged = (serial != emGroupSerial_ || ng != emGroupDraw_.size());
    if (!layoutChanged && scene_.fullLast() == 0 && !scene_.bulkLast()) return;
    if (white_.isNull()) white_ = makeWhite();
    if (layoutChanged) {
      emGroupDraw_.assign(ng, EmGroupDraw{});
      emHasDs_ = false;
      emGroupSerial_ = serial;
    }
    for (u32 g : em_->activeGroups()) {
      if (g >= ng) continue;
      EmGroupDraw& d = emGroupDraw_[g];
      if (!d.tex.isNull()) continue;
      const render::EmMaterialKey& k = em_->material(em_->groups()[g].material);
      f32 tw = 0.f, th = 0.f;
      d.tex = k.albedo ? textureFor(static_cast<const Texture*>(k.albedo), tw, th, render::MipMode::Color) : white_;
      d.ntex = (normalSlot_ && k.normal) ? textureFor(static_cast<const Texture*>(k.normal), tw, th, render::MipMode::Normal) : white_;
      d.ds = k.doubleSided && !pipeEmDs_.isNull();
      d.nearest = k.textureNearest;
      emHasDs_ = emHasDs_ || d.ds;
    }
  }

  // Grava os draws indiretos do Entity Manager via Mega-Buffer Unificado (1 bind VB/IB por passe).
  void recordEmDraws(rhi::ICommandList& c, render::RenderPassId pass, bool withTex, int dsFilter, rhi::BufferId argsBuf,
                     const render::Frustum* frustum = nullptr, bool shadowSides = false, u32 normalSlot = kNormalMapSlot) {
    const rhi::BufferId vb = scene_.megaVertex(), ib = scene_.megaIndex();
    if (vb.isNull() || ib.isNull()) return;
    c.setVertexBuffer(vb); c.setIndexBuffer(ib);
    if (!identityInstBuf_.isNull()) c.setInstanceBuffer(identityInstBuf_);
    const auto& groups = em_->groups();
    for (u32 g : em_->activeGroups()) {
      if (g >= groups.size() || g >= emGroupDraw_.size()) continue;
      const render::EmGroup& gr = groups[g];
      const EmGroupDraw& gd = emGroupDraw_[g];
      if (gr.count == 0 || (dsFilter >= 0 && (gd.ds ? 1 : 0) != dsFilter)) continue;
      if (frustum && gr.count == 1u) {
        render::SphereBounds gs;
        if (em_->singleGroupSphere(g, gs)) {
          const bool inFr = shadowSides ? render::sphereInFrustumSides(*frustum, gs) : render::sphereInFrustum(*frustum, gs);
          if (!inFr) continue;
        }
      }
      const render::EmMeshRecord& mr = em_->mesh(gr.mesh);
      if (withTex) bindMaterialTextures(c, gd.tex, gd.ntex, gd.nearest, normalSlot);
      for (u32 l = 0; l < mr.lodCount; ++l) {
        c.drawIndexedIndirect(argsBuf, (g * render::kEmMaxLods + l) * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
        stats_.passes[static_cast<std::size_t>(pass)].recordDraw(mr.lod[l].indexCount, gr.count);
        if (pass == render::RenderPassId::Opaque) ++emDraws_;
      }
    }
  }

  // Roda o compute de culling dos lotes opacos (opaquePlan_) sobre instBuf_ -> compactBuf_ + args indiretos (cullArgsBuf_).
  // Chamado fora de qualquer render pass. Devolve false se algum recurso faltar (o quadro cai no caminho CPU).
  bool runGpuCull(size_t opaqueCount, const render::Frustum& fr) {
    const size_t nb = opaquePlan_.batches.size();
    if (!ensureBuffer(compactBuf_, compactCap_, opaqueCount, sizeof(InstanceGPU), rhi::BufferUsage::StorageRW, false) ||
        !ensureBuffer(cullBatchBuf_, cullBatchCap_, nb, sizeof(CullBatchGPU)) ||
        !ensureBuffer(cullArgsBuf_, cullArgsCap_, nb, sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false)) return false;
    cullBatchCpu_.resize(nb);
    cullArgsCpu_.assign(nb, rhi::DrawIndexedIndirectArgs{});
    u32 maxCount = 0;
    for (size_t i = 0; i < nb; ++i) {
      const InstanceBatch& b = opaquePlan_.batches[i];
      const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
      CullBatchGPU& cb = cullBatchCpu_[i];
      cb.first = b.first; cb.count = b.count; cb.indexCount = d.mesh->count; cb.argsIndex = static_cast<u32>(i);
      const render::SphereBounds& sb = d.mesh->bounds;
      cb.sphere[0] = sb.center[0]; cb.sphere[1] = sb.center[1]; cb.sphere[2] = sb.center[2];
      cb.sphere[3] = sb.valid ? sb.radius : -1.f;   // raio < 0 = bounds invalidos: nunca culla
      cullArgsCpu_[i].indexCount = d.mesh->count;   // instanceCount = 0: o compute acumula (atomico) so os visiveis
      cullArgsCpu_[i].firstInstance = b.first;
      maxCount = std::max(maxCount, b.count);
    }
    CullCB cc{};
    for (int p = 0; p < 6; ++p) { cc.planes[p][0] = fr.p[p].n[0]; cc.planes[p][1] = fr.p[p].n[1]; cc.planes[p][2] = fr.p[p].n[2]; cc.planes[p][3] = fr.p[p].d; }
    dev_->updateBuffer(cullCb_, &cc, sizeof cc);
    dev_->updateBuffer(cullBatchBuf_, cullBatchCpu_.data(), nb * sizeof(CullBatchGPU));
    dev_->updateBuffer(cullArgsBuf_, cullArgsCpu_.data(), nb * sizeof(rhi::DrawIndexedIndirectArgs));
    auto cs = dev_->beginCommands();
    cs->setPipeline(cullPipe_);
    cs->setUniform(0, cullCb_);
    cs->setStorage(0, cullBatchBuf_);
    cs->setStorage(1, instBuf_);
    cs->setStorageRW(0, compactBuf_);
    cs->setStorageRW(1, cullArgsBuf_);
    cs->dispatch((maxCount + 63u) / 64u, static_cast<u32>(nb), 1);   // x = instancias do lote (64 por grupo), y = lote
    dev_->submit(*cs);
    return true;
  }

  // ---- Oclusao por GPU: recursos ----
  // Piramide HiZ de um tamanho de vista: niveis R32F (0 = profundidade linear dos oclusores) e o depth buffer do passe de oclusores.
  // O RHI nao expoe vista de mip nem UAV de textura no compute: cada nivel e uma textura propria, reduzida por pixel shader e lida
  // no compute com Texture2D.Load (setTexture em pipeline de compute). Ver docs/planos/34_OCLUSAO_GPU.md.
  // Cria shaders, pipelines e cbuffers da oclusao GPU. Opcional: qualquer falha deixa occReady_ falso (o editor cai na oclusao CPU).
  void initOcclusionGpu(rhi::IDevice& dev, const std::string& hlslDir) {
    occReady_ = false;
    std::string odSrc, hzSrc, ocSrc;
    if (!loadHlsl(hlslDir, "occluder.hlsl", odSrc) || !loadHlsl(hlslDir, "hiz_reduce.hlsl", hzSrc) || !loadHlsl(hlslDir, "occlusion_cull.hlsl", ocSrc)) {
      debug().report("TOOL-W147", Severity::Warning, "shaders de oclusao GPU nao encontrados em " + hlslDir + ": oclusao GPU indisponivel");
      return;
    }
    rhi::ShaderDesc ov; ov.stage = rhi::ShaderStage::Vertex; ov.entry = "VSMain"; ov.name = "occluder.vs"; ov.source = odSrc;
    rhi::ShaderDesc op = ov; op.stage = rhi::ShaderStage::Pixel; op.entry = "PSMain"; op.name = "occluder.ps";
    occVs_ = dev.createShader(ov); occPs_ = dev.createShader(op);
    rhi::ShaderDesc hp; hp.stage = rhi::ShaderStage::Pixel; hp.entry = "HizReduce"; hp.name = "hiz_reduce.ps"; hp.source = hzSrc;
    hizPs_ = dev.createShader(hp);
    rhi::ShaderDesc oc; oc.stage = rhi::ShaderStage::Compute; oc.entry = "OcclusionCullCS"; oc.name = "occlusion_cull.cs"; oc.source = ocSrc;
    occCs_ = dev.createShader(oc);
    if (occVs_.isNull() || occPs_.isNull() || hizPs_.isNull() || occCs_.isNull() || fsVs_.isNull()) { debug().report("TOOL-W147", Severity::Warning, "falha ao compilar os shaders da oclusao GPU"); return; }
    rhi::PipelineDesc od; od.vs = occVs_; od.ps = occPs_; od.name = "occluder"; od.depthReverse = reversedZ_;
    od.layout = {{3, 0}, {3, 12}, {2, 24}}; od.vertexStride = 32;
    od.instanceIndexSlot = true;   // ATTRIB3 evita divergencia de SV_InstanceID com firstInstance no Vulkan
    od.uniformNames = {"FrameBuffer", "OccBatchBuffer"}; od.storageNames = {"Instances"};
    od.color = rhi::Format::R32F; od.cull = rhi::CullMode::Back;
    occDepthPipe_ = dev.createPipeline(od);
    rhi::PipelineDesc hd; hd.vs = fsVs_; hd.ps = hizPs_; hd.name = "hiz_reduce"; hd.layout = {{3, 0}}; hd.vertexStride = 12;
    hd.uniformNames = {"HizCB"}; hd.textureNames = {"Src"}; hd.color = rhi::Format::R32F; hd.depth = rhi::Format::None; hd.cull = rhi::CullMode::None; hd.depthTest = false; hd.depthWrite = false;
    hizPipe_ = dev.createPipeline(hd);
    rhi::PipelineDesc cd; cd.cs = occCs_; cd.name = "occlusion_cull";
    cd.uniformNames = {"OccCB"}; cd.storageNames = {"CullBatches", "SrcInstances"}; cd.storageRWNames = {"ArgsIn", "DstInstances", "DrawArgs"};
    for (u32 l = 0; l < kHizMaxLevels; ++l) cd.textureNames.push_back("Hiz" + std::to_string(l));
    occPipe_ = dev.createPipeline(cd);
    occCb_ = dev.createBuffer({sizeof(OccCB), rhi::BufferUsage::Uniform, true}, nullptr);
    occBatchCb_ = dev.createBuffer({sizeof(OccBatchCB), rhi::BufferUsage::Uniform, true}, nullptr);
    bool cbs = true;
    for (auto& b : hizCb_) { b = dev.createBuffer({sizeof(HizCB), rhi::BufferUsage::Uniform, true}, nullptr); cbs = cbs && !b.isNull(); }
    occReady_ = !occDepthPipe_.isNull() && !hizPipe_.isNull() && !occPipe_.isNull() && !occCb_.isNull() && !occBatchCb_.isNull() && cbs;
    occEmReady_ = false;
    if (occReady_) {
      rhi::ShaderDesc ove = ov; ove.entry = "VSMainEm"; ove.name = "occluder.vsem";
      rhi::ShaderDesc oce = oc; oce.entry = "EmOcclusionCullCS"; oce.name = "occlusion_cull_em.cs";
      occVsEm_ = dev.createShader(ove); occCsEm_ = dev.createShader(oce);
      if (!occVsEm_.isNull() && !occCsEm_.isNull()) {
        rhi::PipelineDesc ode = od; ode.vs = occVsEm_; ode.name = "occluder_em";
        ode.instanceIndexSlot = true;
        ode.storageNames = {"EmInstances", "VisIdx", "EmBounds"};
        occDepthEmPipe_ = dev.createPipeline(ode);
        rhi::PipelineDesc cde = cd; cde.cs = occCsEm_; cde.name = "occlusion_cull_em";
        cde.storageNames = {"EmGroups", "SrcInstances", "VisIn"};
        cde.storageRWNames = {"ArgsIn", "VisOut", "DrawArgs"};
        occEmPipe_ = dev.createPipeline(cde);
      }
      occEmReady_ = !occDepthEmPipe_.isNull() && !occEmPipe_.isNull();
    }
    if (!occReady_) debug().report("TOOL-W147", Severity::Warning, "pipelines da oclusao GPU indisponiveis; o editor usa a oclusao por CPU");
  }

  // Piramide do tamanho atual (cria na primeira vez e guarda por tamanho, como os alvos: Scene e Game alternam tamanhos).
  HizSet* ensureHiz() {
    const u64 key = (static_cast<u64>(w_) << 32) | h_;
    auto it = hizSets_.find(key);
    if (it == hizSets_.end()) {
      HizSet s;
      u32 lw = w_, lh = h_;
      while (s.n < kHizMaxLevels) {
        s.lvl[s.n] = dev_->createTexture({lw, lh, 1, rhi::Format::R32F, true}, nullptr);
        if (s.lvl[s.n].isNull()) break;
        ++s.n;
        if (lw == 1 && lh == 1) break;
        lw = std::max(1u, lw >> 1); lh = std::max(1u, lh >> 1);
      }
      s.depth = dev_->createTexture({w_, h_, 1, rhi::Format::D32F, true}, nullptr);
      if (s.n == 0 || s.depth.isNull()) { destroyHiz(s); return nullptr; }
      it = hizSets_.emplace(key, s).first;
    }
    it->second.lastUse = frame_;
    for (auto i = hizSets_.begin(); i != hizSets_.end();) {
      const u64 age = frame_ - i->second.lastUse;
      if ((hizSets_.size() > 2 && age > 120) || (hizSets_.size() > 3 && age >= 2)) { destroyHiz(i->second); i = hizSets_.erase(i); } else ++i;
    }
    return &it->second;
  }
  void destroyHiz(HizSet& s) {
    for (u32 l = 0; l < kHizMaxLevels; ++l) if (!s.lvl[l].isNull()) { dev_->destroy(s.lvl[l]); s.lvl[l] = kNullHandle; }
    if (!s.depth.isNull()) { dev_->destroy(s.depth); s.depth = kNullHandle; }
    s.n = 0;
  }

  // Oclusao Hi-Z na GPU para o Entity Manager: 1) desenha oclusores (>= 8 px, <= 2048 tris) em lvl[0]; 2) reduz piramide Hi-Z;
  // 3) EmOcclusionCullCS testa cada instancia visivel no frustum contra o Hi-Z e grava VisOut + DrawArgs (emOccVis_/emOccArgs_).
  bool runEmGpuOcclusion(const Mat4& view, const Mat4& proj, const render::Frustum& camFrustum) {
    constexpr f32 kOccluderMinPx = 8.f;
    if (!em_ || !occEmReady_) return false;
    const auto& groups = em_->groups();
    const u32 ng = static_cast<u32>(groups.size());
    if (ng == 0 || ng * render::kEmMaxLods > 65535u) return false;
    u32 maxCap = 0;
    bool hasOcc = false;
    for (u32 g : em_->activeGroups()) {
      if (g >= ng || g >= emGroupDraw_.size()) continue;
      const render::EmGroup& gr = groups[g];
      if (gr.count == 0) continue;
      maxCap = std::max(maxCap, gr.cap);
      const render::EmMeshRecord& mr = em_->mesh(gr.mesh);
      if (!emGroupDraw_[g].ds && mr.bounds.valid && mr.lod[0].indexCount / 3u <= kOccluderMaxTris) hasOcc = true;
    }
    if (!hasOcc || maxCap == 0 || (maxCap + 63u) / 64u > 65535u) return false;
    HizSet* hz = ensureHiz();
    if (!hz) return false;
    const u32 vcap = std::max(1u, em_->visibleCapacity());
    if (!ensureBuffer(emOccVis_, emOccVisCap_, vcap, sizeof(u32), rhi::BufferUsage::StorageRW, false, true) ||
        !ensureBuffer(emOccArgs_, emOccArgsCap_, ng * render::kEmMaxLods, sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false)) return false;
    const u32 W = w_, H = h_;
    const f32 pxScale = 0.5f * static_cast<f32>(H) * proj.m[1][1];
    {   // 1) profundidade linear dos oclusores do EM
      GpuZoneScope zone(dev_, "occ_depth");
      OccBatchCB ob{};
      ob.params[0] = pxScale; ob.params[1] = kOccluderMinPx; ob.params[2] = cam_zNear_;
      dev_->updateBuffer(occBatchCb_, &ob, sizeof ob);
      auto cl = dev_->beginCommands();
      cl->begin(hz->lvl[0], hz->depth, 1e30f, 0.f, 0.f, 0.f, reversedZ_ ? 0.f : 1.f);
      cl->setPipeline(occDepthEmPipe_);
      cl->setUniform(0, frameCb_);
      cl->setUniform(1, occBatchCb_);
      cl->setStorage(0, scene_.instances());
      cl->setStorage(1, scene_.visible());
      cl->setStorage(2, scene_.bounds());
      const rhi::BufferId vb = scene_.megaVertex(), ib = scene_.megaIndex();
      if (!vb.isNull() && !ib.isNull() && !identityInstBuf_.isNull()) {
        cl->setVertexBuffer(vb); cl->setIndexBuffer(ib);
        cl->setInstanceBuffer(identityInstBuf_);
        for (u32 g : em_->activeGroups()) {
          if (g >= ng || g >= emGroupDraw_.size()) continue;
          const render::EmGroup& gr = groups[g];
          if (gr.count == 0 || emGroupDraw_[g].ds) continue;
          if (emCull_.frustum && gr.count == 1u) {
            render::SphereBounds gs;
            if (em_->singleGroupSphere(g, gs) && !render::sphereInFrustum(camFrustum, gs)) continue;
          }
          const render::EmMeshRecord& mr = em_->mesh(gr.mesh);
          if (!mr.bounds.valid || mr.lod[0].indexCount / 3u > kOccluderMaxTris) continue;
          for (u32 l = 0; l < mr.lodCount; ++l) {
            cl->drawIndexedIndirect(scene_.args(), (g * render::kEmMaxLods + l) * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
          }
        }
      }
      cl->end(); dev_->submit(*cl);
      dev_->transitionToShaderResource(hz->lvl[0]);
    }
    {   // 2) reducao da piramide Hi-Z (maximo 2x2 por nivel)
      GpuZoneScope zone(dev_, "hiz");
      u32 sw = W, sh = H;
      for (u32 l = 1; l < hz->n; ++l) {
        const u32 dw = std::max(1u, sw >> 1), dh = std::max(1u, sh >> 1);
        HizCB hc{{sw, sh, dw, dh}};
        dev_->updateBuffer(hizCb_[l], &hc, sizeof hc);
        auto cl = dev_->beginCommands();
        cl->begin(hz->lvl[l], kNullHandle, 1e30f, 0.f, 0.f, 0.f);
        cl->setViewport(0, 0, dw, dh); cl->setScissor(0, 0, dw, dh);
        cl->setPipeline(hizPipe_);
        cl->setUniform(0, hizCb_[l]);
        cl->setTexture(0, hz->lvl[l - 1]);
        cl->setVertexBuffer(fsVb_); cl->setIndexBuffer(fsIb_);
        cl->drawIndexed(3, 1);
        cl->end(); dev_->submit(*cl);
        dev_->transitionToShaderResource(hz->lvl[l]);
        sw = dw; sh = dh;
      }
    }
    {   // 3) teste de oclusao no compute (EmOcclusionCullCS)
      GpuZoneScope zone(dev_, "occlusion");
      for (u32 l = 0; l < hz->n; ++l) dev_->transitionToShaderResource(hz->lvl[l]);
      scene_.resetArgs(emOccArgs_);
      OccCB oc{};
      oc.view = view;
      oc.proj[0] = proj.m[0][0]; oc.proj[1] = proj.m[1][1]; oc.proj[2] = cam_zNear_; oc.proj[3] = 1e-4f;
      oc.screen[0] = static_cast<f32>(W); oc.screen[1] = static_cast<f32>(H); oc.screen[2] = static_cast<f32>(hz->n);
      dev_->updateBuffer(occCb_, &oc, sizeof oc);
      auto cs = dev_->beginCommands();
      cs->setPipeline(occEmPipe_);
      cs->setUniform(0, occCb_);
      cs->setStorage(0, scene_.groups());
      cs->setStorage(1, scene_.instances());
      cs->setStorage(2, scene_.visible());
      cs->setStorageRW(0, scene_.args());
      cs->setStorageRW(1, emOccVis_);
      cs->setStorageRW(2, emOccArgs_);
      for (u32 l = 0; l < kHizMaxLevels; ++l) cs->setTexture(l, hz->lvl[std::min(l, hz->n - 1)]);
      cs->dispatch((maxCap + 63u) / 64u, ng * render::kEmMaxLods, 1);
      dev_->submit(*cs);
    }
    return true;
  }

  // Oclusao por GPU. Fora de qualquer render pass; roda DEPOIS de runGpuCull (usa compactBuf_, cullArgsBuf_ e cullBatchBuf_ dele).
  //  1) occ_depth: desenha os oclusores (so opacos, filtro de 8 px no VS) no nivel 0 do HiZ, com o buffer compactado do frustum;
  //  2) hiz      : reduz os niveis seguintes (maximo por 2x2);
  //  3) occlusion: compute que testa a esfera de cada instancia e compacta as que sobram em occCompactBuf_ + occArgsBuf_.
  // Devolve false (sem tocar no desenho) se faltar recurso ou nao houver oclusor: o quadro segue com a saida do frustum.
  // CONSERVADOR: lote de dupla face, malha densa (> kOccluderMaxTris) e bounds invalidos nao sao oclusores; o teste do compute
  // deixa visivel tudo que for duvidoso (ver occlusion_cull.hlsl). Nunca esconde um objeto visivel.
  bool runGpuOcclusion(size_t opaqueCount, const Mat4& view, const Mat4& proj) {
    constexpr f32 kOccluderMinPx = 8.f;      // idem: raio projetado minimo para um objeto ser oclusor
    const size_t nb = opaquePlan_.batches.size();
    if (nb == 0 || opaqueCount == 0) return false;
    // Lotes oclusores: malha com poucos triangulos, face unica, bounds validos. (O alpha cutoff e por instancia: o VS descarta.)
    std::vector<u32> occBatches;
    for (size_t i = 0; i < nb; ++i) {
      const InstanceBatch& b = opaquePlan_.batches[i];
      const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
      if (d.mesh->count / 3 > kOccluderMaxTris || d.mat.doubleSided || !d.mesh->bounds.valid) continue;
      occBatches.push_back(static_cast<u32>(i));
    }
    if (occBatches.empty()) return false;
    HizSet* hz = ensureHiz();
    if (!hz) return false;
    if (!ensureBuffer(occCompactBuf_, occCompactCap_, opaqueCount, sizeof(InstanceGPU), rhi::BufferUsage::StorageRW, false) ||
        !ensureBuffer(occArgsBuf_, occArgsCap_, nb, sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false) ||
        !ensureIdentityInstBuf(static_cast<u32>(std::min<size_t>(opaqueCount, 0xFFFFFFFFu)))) return false;
    const u32 W = w_, H = h_;
    {   // 1) profundidade dos oclusores (nivel 0)
      GpuZoneScope zone(dev_, "occ_depth");
      auto cl = dev_->beginCommands();
      cl->begin(hz->lvl[0], hz->depth, 1e30f, 0.f, 0.f, 0.f, reversedZ_ ? 0.f : 1.f);   // 1e30 = "sem oclusor" (o maximo do HiZ fica enorme: visivel)
      cl->setPipeline(occDepthPipe_);
      cl->setUniform(0, frameCb_);
      cl->setStorage(0, compactBuf_);
      cl->setInstanceBuffer(identityInstBuf_);
      for (u32 i : occBatches) {
        const InstanceBatch& b = opaquePlan_.batches[i];
        const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
        OccBatchCB bc{};
        bc.first = b.first;
        bc.sphere[0] = cullBatchCpu_[i].sphere[0]; bc.sphere[1] = cullBatchCpu_[i].sphere[1]; bc.sphere[2] = cullBatchCpu_[i].sphere[2]; bc.sphere[3] = cullBatchCpu_[i].sphere[3];
        bc.params[0] = 0.5f * static_cast<f32>(H) * proj.m[1][1]; bc.params[1] = kOccluderMinPx; bc.params[2] = cam_zNear_;
        dev_->updateBuffer(occBatchCb_, &bc, sizeof bc);
        cl->setUniform(1, occBatchCb_);
        cl->setVertexBuffer(d.mesh->vertex); cl->setIndexBuffer(d.mesh->index);
        cl->drawIndexedIndirect(cullArgsBuf_, i * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));   // instanceCount = o que o frustum deixou
      }
      cl->end(); dev_->submit(*cl);
      dev_->transitionToShaderResource(hz->lvl[0]);
    }
    {   // 2) piramide: cada nivel e o maximo 2x2 do anterior
      GpuZoneScope zone(dev_, "hiz");
      u32 sw = W, sh = H;
      for (u32 l = 1; l < hz->n; ++l) {
        const u32 dw = std::max(1u, sw >> 1), dh = std::max(1u, sh >> 1);
        HizCB hc{{sw, sh, dw, dh}};
        dev_->updateBuffer(hizCb_[l], &hc, sizeof hc);
        auto cl = dev_->beginCommands();
        cl->begin(hz->lvl[l], kNullHandle, 0.f, 0.f, 0.f, 0.f);
        cl->setPipeline(hizPipe_);
        cl->setUniform(0, hizCb_[l]);
        cl->setTexture(0, hz->lvl[l - 1]);
        cl->setVertexBuffer(fsVb_); cl->setIndexBuffer(fsIb_);
        cl->drawIndexed(3, 1);
        cl->end(); dev_->submit(*cl);
        dev_->transitionToShaderResource(hz->lvl[l]);
        sw = dw; sh = dh;
      }
    }
    {   // 3) teste de oclusao no compute
      GpuZoneScope zone(dev_, "occlusion");
      for (u32 l = 0; l < hz->n; ++l) dev_->transitionToShaderResource(hz->lvl[l]);
      OccCB oc{};
      oc.view = view;
      oc.proj[0] = proj.m[0][0]; oc.proj[1] = proj.m[1][1]; oc.proj[2] = cam_zNear_; oc.proj[3] = 1e-4f;
      oc.screen[0] = static_cast<f32>(W); oc.screen[1] = static_cast<f32>(H); oc.screen[2] = static_cast<f32>(hz->n);
      dev_->updateBuffer(occCb_, &oc, sizeof oc);
      dev_->updateBuffer(occArgsBuf_, cullArgsCpu_.data(), nb * sizeof(rhi::DrawIndexedIndirectArgs));   // indexCount, instanceCount = 0
      u32 maxCount = 0;
      for (size_t i = 0; i < nb; ++i) maxCount = std::max(maxCount, opaquePlan_.batches[i].count);
      auto cs = dev_->beginCommands();
      cs->setPipeline(occPipe_);
      cs->setUniform(0, occCb_);
      cs->setStorage(0, cullBatchBuf_);
      cs->setStorage(1, compactBuf_);
      cs->setStorageRW(0, cullArgsBuf_);
      cs->setStorageRW(1, occCompactBuf_);
      cs->setStorageRW(2, occArgsBuf_);
      for (u32 l = 0; l < kHizMaxLevels; ++l) cs->setTexture(l, hz->lvl[std::min(l, hz->n - 1)]);   // niveis acima do ultimo repetem o ultimo
      cs->dispatch((maxCount + 63u) / 64u, static_cast<u32>(nb), 1);
      dev_->submit(*cs);
    }
    return true;
  }

  // Movimento + culling da cena persistente: grava o tempo e os args zerados e despacha o compute (1 dispatch para todos os lotes).
  // Fora de qualquer render pass. Devolve false se algo faltar (o quadro simplesmente nao desenha a cena persistente).
  bool runPersistCull(const render::Frustum& fr) {
    const size_t nb = persistBatches_.size();
    if (nb == 0 || motionPipe_.isNull()) return false;
    for (size_t b = 0; b < nb; ++b) persistArgsCpu_[b].indexCount = upload(*persistBatches_[b].mesh).count;   // upload tambem renova lastUse da malha
    MotionCullCB cc{};
    for (int p = 0; p < 6; ++p) { cc.planes[p][0] = fr.p[p].n[0]; cc.planes[p][1] = fr.p[p].n[1]; cc.planes[p][2] = fr.p[p].n[2]; cc.planes[p][3] = fr.p[p].d; }
    cc.time[0] = persistTime_;
    dev_->updateBuffer(motionCb_, &cc, sizeof cc);
    dev_->updateBuffer(persistArgs_, persistArgsCpu_.data(), nb * sizeof(rhi::DrawIndexedIndirectArgs));
    auto cs = dev_->beginCommands();
    cs->setPipeline(motionPipe_);
    cs->setUniform(0, motionCb_);
    cs->setStorage(0, persistBatchBuf_);
    cs->setStorage(1, persistInst_);
    cs->setStorage(2, persistMotion_);
    cs->setStorageRW(0, persistCompact_);
    cs->setStorageRW(1, persistArgs_);
    cs->dispatch((persistMaxCount_ + 63u) / 64u, static_cast<u32>(nb), 1);
    dev_->submit(*cs);
    return true;
  }

  void addDraw(Draw&& d) {
    // Chave de movimento: objeto + ordem da peca (modelo com partes desenha varias vezes com a mesma chave). Sem consumidor fica 0 (sem custo).
    if (mvKeyOn_ && mvKey_ && !d.shadowOnly) d.mkey = mvKey_ * 1024u + std::min(mvKeyOrd_++, 1023u);
    (d.mat.transparent() ? tdraws_ : draws_).push_back(std::move(d));
  }
  rhi::PipelineId transPipe_;
  rhi::PipelineId pipeDs_, transPipeDs_;   // variantes sem cull (material dupla face); nulas = cai no pipeline normal
  bool normalSlot_ = false;                // pipeline tem o slot kNormalMapSlot (normal map)
  rhi::TextureId color_, depth_, gbuf_, aoRaw_, ao_;
  rhi::TextureId partTarget_;   // alvo das particulas deste quadro: a cor, ou a saida do SSR (ver o passe no render)
  rhi::TextureId ssr_, postIn_;   // ssr_: saida do SSR; postIn_: entrada do bloom e do FXAA (cor ou ssr_)
  rhi::TextureId glow_;
  rhi::ShaderId emiPs_; rhi::PipelineId emiPipe_;
  rhi::TextureId bloomA_, bloomB_, outFull_;
  rhi::TextureId out_;
  bool bloomOn_ = false; f32 bloomThr_ = 0.75f, bloomStr_ = 0.8f;
  bool reversedZ_ = false;
  AerialFogSettings aerialFog_{};
  f32 sssShadow_[4] = {0.25f, 0.18f, 0.35f, 0.3f};
  f32 sssNeutral_[4] = {0.7f, 0.6f, 0.55f, 1.f};
  f32 sssHighlight_[4] = {1.f, 0.95f, 0.8f, 0.f};
  std::string hlslDir_;
  bool shaderReloadBusy_ = false;
  std::future<std::string> shaderReloadFut_;
  render::RenderViewStats stats_{};
  rhi::ShaderId bloomThrPs_, bloomBlurPs_, bloomCompPs_;
  rhi::PipelineId bloomThrPipe_, bloomBlurPipe_, bloomCompPipe_;
  rhi::BufferId bloomCbThr_, bloomCbH_, bloomCbV_, bloomCbComp_;
  rhi::TextureId sssMask_, sssTmp_;
  rhi::BufferId sssProfilesBuf_, sssCb_, sssMaskInstBuf_;
  rhi::ShaderId sssMaskVs_, sssMaskPs_, sssBlurVs_, sssBlurHPs_, sssBlurVPs_;
  rhi::PipelineId sssMaskPipe_, sssMaskPipeDs_, sssBlurHPipe_, sssBlurVPipe_;
  std::array<SssProfileGPU, 64> sssProfilesCpu_{}, frameSssProfiles_{};
  std::vector<SssMaskDraw> sssMaskDraws_;
  std::vector<SssMaskInstGPU> sssMaskInstCpu_;
  std::vector<u8> drawSssSlots_, tdrawSssSlots_;
  u32 sssMaskInstCap_ = 0, sssCallerCount_ = 0;
  bool sssReady_ = false, sssCallerAnyPhysical_ = false, sssCallerSet_ = false, sssProfilesDirty_ = false, anyPhysicalSss_ = false;
  bool ensureDeferredTargets() {
    if (!dev_ || w_ == 0 || h_ == 0) return false;
    const u64 key = (static_cast<u64>(w_) << 32) | h_;
    auto it = targets_.find(key);
    if (it == targets_.end()) return false;
    Target& t = it->second;
    if (t.defGbuf0.isNull()) t.defGbuf0 = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA8_SRGB, true}, nullptr);
    if (t.defGbuf1.isNull()) t.defGbuf1 = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA16F, true}, nullptr);
    if (t.defGbuf2.isNull()) t.defGbuf2 = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA16F, true}, nullptr);
    if (t.defDepth.isNull()) t.defDepth = dev_->createTexture({w_, h_, 1, rhi::Format::R32F, true}, nullptr);
    defGbuf0_ = t.defGbuf0; defGbuf1_ = t.defGbuf1; defGbuf2_ = t.defGbuf2; defDepth_ = t.defDepth;
    return !defGbuf0_.isNull() && !defGbuf1_.isNull() && !defGbuf2_.isNull() && !defDepth_.isNull();
  }
  RenderPath renderPath_ = RenderPath::ForwardPlus;
  bool defReady_ = false, defWarned_ = false;
  rhi::ShaderId defGbufVs_, defGbufVsEm_, defGbufPs_, defLightPs_;
  rhi::PipelineId defGbufPipe_, defGbufDsPipe_, defGbufEmPipe_, defGbufEmDsPipe_, defLightPipe_;
  rhi::BufferId defFrameCb_, defFwdInstBuf_;
  u32 defFwdInstCap_ = 0;
  rhi::TextureId defGbuf0_, defGbuf1_, defGbuf2_, defDepth_;
  std::vector<u32> defFwdQueue_;
  std::vector<BatchItem> defFwdItemsScratch_;
  BatchPlan defFwdPlan_;
  std::vector<InstanceGPU> defFwdInstCpu_;
  void destroyTarget(Target& t) { dev_->destroy(t.ssr); dev_->destroy(t.glow); dev_->destroy(t.color); dev_->destroy(t.depth); dev_->destroy(t.gbuf); dev_->destroy(t.aoRaw); dev_->destroy(t.ao); dev_->destroy(t.bloomA); dev_->destroy(t.bloomB); dev_->destroy(t.out); if (!t.motion.isNull()) dev_->destroy(t.motion); if (!t.fsrDepth.isNull()) dev_->destroy(t.fsrDepth); if (!t.sssMask.isNull()) dev_->destroy(t.sssMask); if (!t.sssTmp.isNull()) dev_->destroy(t.sssTmp); if (!t.defGbuf0.isNull()) dev_->destroy(t.defGbuf0); if (!t.defGbuf1.isNull()) dev_->destroy(t.defGbuf1); if (!t.defGbuf2.isNull()) dev_->destroy(t.defGbuf2); if (!t.defDepth.isNull()) dev_->destroy(t.defDepth); }
  rhi::Format colorFmt_ = rhi::Format::RGBA8_SRGB;
  std::unordered_map<u64, Target> targets_;
  u64 frame_ = 0;
  std::unique_ptr<rhi::ICommandList> cl_;
  std::unordered_map<const Mesh*, GpuMesh> meshes_;
  std::unordered_map<u32, GpuMesh> dyn_;
  std::vector<f32> packBuf_;
  u32 w_ = 0, h_ = 0, drawCount_ = 0;
};

} // namespace tool
