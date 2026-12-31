// ToolEngine - Tipos POD, contratos de GPU e estruturas auxiliares do GpuRenderer.
#pragma once
#include "tool/render/entity_manager.hpp"
#include "tool/render/gpu_geometry_cache.hpp"
#include "tool/render/instance_batch.hpp"
#include "tool/render/lazy_target.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/occlusion.hpp"
#include "tool/render/pass_cpu_log.hpp"
#include "tool/rhi/rhi.hpp"

#include "LightPrism/Shadow/CascadeCache.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace tool {

using render::BatchItem;
using render::BatchPlan;
using render::InstanceBatch;
using render::InstanceGPU;
using render::planInstanceBatches;
using render::kOccluderMaxTris;   // traz o limite unico de oclusor para o namespace tool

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
  f32 camera[3]; f32 sunRt = 0;   // SunShadowPlan::shaderMode
  f32 aerialColor[4] = {0.f, 0.f, 0.f, 0.f};   // rgb = cor linear, w = density (0 = desligado)
  f32 aerialParams[4] = {0.f, 0.f, 0.f, 0.f};  // x = startDist, y = heightBase, z = heightFalloff, w = maxOpacity
  f32 probeCenter[4] = {0.f, 0.f, 0.f, 0.f};   // reservado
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
// Culling GPU (frustum_cull.hlsl): planos do frustum e descritor de lote (32 B, igual a CullBatch do HLSL).
struct CullCB { f32 planes[6][4]; };
struct CullBatchGPU { u32 first, count, indexCount, argsIndex; f32 sphere[4]; };
static_assert(sizeof(CullCB) == 96 && sizeof(CullBatchGPU) == 32 && sizeof(rhi::DrawIndexedIndirectArgs) == 20, "layout do culling GPU");
// Movimento + culling da cena persistente (motion_cull.hlsl): planos do frustum e o tempo uniforme (time[0]).
struct MotionCullCB { f32 planes[6][4]; f32 time[4]; };
static_assert(sizeof(MotionCullCB) == 112, "layout do cbuffer de movimento GPU");
// Oclusao por GPU (docs/planos/34): lote do passe de oclusores, cbuffer do teste e da reducao HiZ.
struct OccBatchCB { u32 first, pad[3]; f32 sphere[4]; f32 params[4]; };
struct OccCB { Mat4 view; f32 proj[4]; f32 screen[4]; };
struct HizCB { u32 dims[4]; };
inline constexpr u32 kHizMaxLevels = 12;
struct HizSet { rhi::TextureId lvl[kHizMaxLevels], depth; u32 n = 0; u64 lastUse = 0; };
static_assert(sizeof(OccBatchCB) == 48 && sizeof(OccCB) == 96 && sizeof(HizCB) == 16, "layout dos cbuffers da oclusao GPU");
static_assert(sizeof(FrameCB) == 256 && sizeof(ObjectCB) == 160 && sizeof(ShadowCB) == 64 && sizeof(ShadowInstanceGPU) == 64, "layout de cbuffer");
static_assert(sizeof(InstanceGPU) == sizeof(ObjectCB), "layout de instancia deve bater com ObjectCB");

// Visibilidade do sol por raio (sunvis.hlsl, SunCB).
struct SunVisCB { f32 eye[4], right[4], up[4], fwd[4], sunTo[4], size[4], params[4], fullSize[4]; };
static_assert(sizeof(SunVisCB) == 128, "layout do SunCB na GPU");
// Passe unificado de RT na GPU (rt_refl.hlsl).
struct RtReflCB { f32 eye[4], right[4], up[4], fwd[4], sunDir[4], sunColor[4], skyColor[4], sizeParams[4], aoGiParams[4], lightParams[4], budgetParams[4], emParams[4]; };
struct RtInstInfo { f32 albedoRough[4], emissiveMetal[4], layer[4]; };
struct RtLocalLight { f32 posRadius[4], colorIntensity[4], dirScale[4], spotOffsetPad[4]; };
struct RtPixelOut { f32 refl[4], giAo[4]; };
struct RtEmTri { f32 v0[4], e1[4], e2[4], emis[4]; };
static_assert(sizeof(RtEmTri) == 64, "layout do emissor RT (rt_lightprism.hlsl)");

// Escolha de emissor por potencia (MIS passo 3): p_k = (lum(emissao) * area) / soma.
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
  std::size_t lastPos = em.size();
  f32 cum = 0.f;
  for (std::size_t k = 0; k < em.size(); ++k) {
    const f32 p = total > 0.f ? w[k] / total : 1.f / static_cast<f32>(em.size());
    cum += p;
    em[k].e1[3] = p;
    em[k].v0[3] = cum;
    if (p > 0.f) lastPos = k;
  }
  if (lastPos < em.size()) for (std::size_t k = lastPos; k < em.size(); ++k) em[k].v0[3] = 1.f;
  return total;
}
static_assert(sizeof(RtReflCB) == 192 && sizeof(RtInstInfo) == 48 && sizeof(RtLocalLight) == 64 && sizeof(RtPixelOut) == 32, "layout do RtRefl na GPU");

// Constantes do skybox (skybox.hlsl, cbuffer SkyCB).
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

struct SkyboxDraw { const Texture* faces[6] = {}; f32 solid[4] = {0.25f, 0.40f, 0.60f, 1.f}; };

struct PointShadowLightGPU { f32 posType[4]; f32 params[4]; Mat4 vp[6]; };
struct PointShadowGPU { u32 count; u32 pad[3]; PointShadowLightGPU lights[kMaxPointShadowLights]; };
static_assert(sizeof(PointShadowLightGPU) == 416 && sizeof(PointShadowGPU) == 16 + 4 * 416, "layout de PointShadowCB");
static_assert(sizeof(LightPrism::CsmGPU) == 352 && sizeof(LightPrism::Ibl::IblGPU) == 160, "layout dos cbuffers da Light Prism");

// Vetores de movimento (motion.hlsl): cbuffer MotionCB e instancia em movimento.
struct MotionGPU { Mat4 viewProj, unjitViewProj, prevViewProj, invView; f32 proj[2]; f32 invSize[2]; f32 jitter[2]; f32 depthAB[2]; f32 depthFar[4]; };
static_assert(sizeof(MotionGPU) == 304, "layout do cbuffer MotionCB");
struct MotionObjGPU { Mat4 world, prevWorld; };

// Espelho planar (mirror.hlsl): cbuffer MirrorCB.
struct MirrorGPU { Mat4 world, vp, reflVp; f32 params[4]; f32 eyeFade[4]; };
static_assert(sizeof(MirrorGPU) == 224, "layout do cbuffer MirrorCB");

// Acumulacao temporal do RT (rt_accum.hlsl): cbuffer e historia por vista.
struct RtAccumCB { f32 sizeParams[4]; f32 accumParams[4]; };
struct RtAccumView {
  rhi::BufferId color[2], meta[2];
  u32 colorCap[2] = {0, 0}, metaCap[2] = {0, 0};
  u32 w = 0, h = 0, sig = 0;
  u64 lastFrame = 0;
  int cur = 0;
  bool valid = false;
};

// Estruturas internas de fila e alvos do GpuRenderer.
struct GpuDraw { const render::GpuMesh* mesh; Mat4 world; Material mat; rhi::TextureId tex; f32 tw, th; rhi::TextureId ntex; bool shadowOnly = false; u64 mkey = 0; };
struct SssMaskDraw { const render::GpuMesh* mesh = nullptr; Mat4 world{}; Vec3 scatterColor{1.f, 0.35f, 0.2f}; f32 radius = 0.012f; bool doubleSided = false; };
struct ShadowQueue { BatchPlan plan; std::vector<const GpuDraw*> orderedDraws; size_t instanceBase = 0; };
struct PointFaceSignature { u64 light = 0, casters = 0; bool operator==(const PointFaceSignature&) const = default; };
struct PointFaceCache { PointFaceSignature signature{}; render::ShadowMapMark mark{}; bool valid = false, targetResetPending = false, renderFailed = false; };
struct GpuTarget { render::LazyTarget aoRaw, ao, bloomA, bloomB, out, glow, ssr, sssMask, sssTmp; rhi::TextureId color, depth, gbuf, motion, fsrDepth, defGbuf0, defGbuf1, defGbuf2, defDepth; u64 lastUse = 0; };
struct GpuImports { rhi::BufferId points, spots, globals, sun, grid, cells, indices; };

// Zona de tempo de GPU em escopo (RAII).
class GpuZoneScope {
public:
  GpuZoneScope(rhi::IDevice* dev, const char* name) : dev_(dev && dev->gpuTimersEnabled() ? dev : nullptr), cpu_(dev, name) { if (dev_) dev_->gpuZoneBegin(name); }
  ~GpuZoneScope() { stop(); }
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
inline constexpr u32 kNormalMapSlot = 11;
inline constexpr u32 kSunVisMapSlot = 13;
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
inline f32 packMaterialExtra(f32 normalStrength, f32 alphaCutoff) { return render::packMaterialExtra(normalStrength, alphaCutoff); }
inline const std::vector<std::string>& pbrStorageNames() {
  static const std::vector<std::string> n = {"PointLightsBuffer", "SpotLightsBuffer", "LightGrid", "LightIndexList", "Instances", "SssProfiles"};
  return n;
}

} // namespace tool
