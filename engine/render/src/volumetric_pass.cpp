#include "tool/render/volumetric_pass.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "tool/render/lighting.hpp"

namespace tool::render {
namespace {

// Mesmo layout do cbuffer VolCB de volumetric.hlsl.
struct VolGPU {
  f32 cam[4], right[4], up[4], fwd[4], params[4], counts[4], sunTo[4], sunColor[4], sunExtra[4];
  struct { f32 posRange[4], color[4], dirCos[4], extra[4]; u32 shadow[4]; } locals[kMaxVolumetricLocals];
  struct { f32 u[4], v[4], t[4], color[4], extra[4]; } windows[kMaxLightWindows];
  f32 motes[4];
};
static_assert(sizeof(VolGPU) == 800, "layout do cbuffer VolCB");

thread_local double gVolFixedDt = -1.0;

double readEnvFixedDtSeconds() {
  if (const char* v = std::getenv("TOOL_FIXED_DT"); v && *v) {
    char* end = nullptr;
    const double s = std::strtod(v, &end);
    if (end != v && std::isfinite(s) && s >= 0.0) return s;
  }
  if (const char* d = std::getenv("TOOL_DETERMINISTIC"); d && d[0] == '1' && d[1] == '\0') return 1.0 / 60.0;
  return -1.0;
}

// Caminho quente: o ambiente e lido uma vez por processo.
double envFixedDtSeconds() {
  static const double dt = readEnvFixedDtSeconds();
  return dt;
}

}  // namespace

namespace detail {

double stepVolumetricClock(std::chrono::steady_clock::time_point& last) {
  const double fixedDt = gVolFixedDt >= 0.0 ? gVolFixedDt : envFixedDtSeconds();
  if (fixedDt >= 0.0) {
    // Modo deterministico: 1o quadro mantem fase 0 e os seguintes avancam passo fixo.
    const double dt = last.time_since_epoch().count() != 0 ? std::clamp(fixedDt, 0.0, 0.25) : 0.0;
    last = std::chrono::steady_clock::time_point{std::chrono::steady_clock::duration{1}};
    return dt;
  }
  const auto now = std::chrono::steady_clock::now();
  // Limita dt para evitar salto se a luz volumetrica ficou desligada por muito tempo.
  const double dt = last.time_since_epoch().count() != 0
      ? std::clamp(std::chrono::duration<double>(now - last).count(), 0.0, 0.25)
      : 0.0;
  last = now;
  return dt;
}

double volumetricFixedDtOverride(double dtSeconds) {
  const double prev = gVolFixedDt;
  gVolFixedDt = dtSeconds;
  return prev;
}

double resolveFixedDtSeconds(double explicitDt) {
  if (explicitDt >= 0.0) return explicitDt;
  return envFixedDtSeconds();
}

}  // namespace detail

void VolumetricPass::init(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat,
                          const MakeShader& makeShader) {
  release(dev);
  colorFmt_ = colorFormat;
  rhi::ShaderDesc d; d.stage = rhi::ShaderStage::Pixel; d.source = hlsl;
  d.entry = "VolMarchMain"; d.name = "volmarch.ps"; marchPs_ = makeShader(d);
  d.entry = "VolBlurMain"; d.name = "volblur.ps"; blurPs_ = makeShader(d);
  d.entry = "VolApplyMain"; d.name = "volapply.ps"; applyPs_ = makeShader(d);
  rhi::PipelineDesc p = fullscreenPipeline("volmarch", fullscreenVs, marchPs_, "VolCB",
      {"GBuf", "CsmMap0", "CsmMap1", "CsmMap2", "CsmMap3", "PointShadowMap0", "PointShadowMap1", "PointShadowMap2", "PointShadowMap3"},
      rhi::Format::RGBA16F);
  p.uniformNames = {"VolCB", "CsmCB", "PointShadowCB"};
  marchPipe_ = dev.createPipeline(p);
  blurPipe_ = dev.createPipeline(fullscreenPipeline("volblur", fullscreenVs, blurPs_, "VolCB", {"Vol"}, rhi::Format::RGBA16F));
  applyPipe_ = dev.createPipeline(fullscreenPipeline("volapply", fullscreenVs, applyPs_, "VolCB", {"GBuf", "Src", "Vol"}, colorFmt_));
  cb_ = dev.createBuffer({sizeof(VolGPU), rhi::BufferUsage::Uniform, true}, nullptr);
  ready_ = !marchPs_.isNull() && !blurPs_.isNull() && !applyPs_.isNull() && !marchPipe_.isNull() && !blurPipe_.isNull() &&
           !applyPipe_.isNull() && !cb_.isNull();
}

void VolumetricPass::release(rhi::IDevice& dev) {
  for (Handle* h : {&marchPs_, &blurPs_, &applyPs_, &marchPipe_, &blurPipe_, &applyPipe_, &cb_}) {
    if (!h->isNull()) dev.destroy(*h);
    *h = kNullHandle;
  }
  dropTargets(dev, halfLru_); dropTargets(dev, blurLru_); dropTargets(dev, outLru_);
  ready_ = false;
  phase_ = 0.0; motesPhase_ = 0.0; last_ = {};
}

bool VolumetricPass::update(rhi::IDevice& dev, const Frame& f) {
  const LightFrame& fr = f.light;
  // Camera ortografica e GBuf nulo sao filtrados pelo renderer.
  if (!ready_ || !(fr.volSunOn || !fr.volLocals.empty() || !fr.volWindows.empty())) return false;
  constexpr f32 kLocalGain = 0.25f;   // escala artistica de ponto e spot: perto da lampada o feixe nao vira uma mancha branca
  auto set = [](f32 (&d)[4], const Vec3& v, f32 w) { d[0] = v.x; d[1] = v.y; d[2] = v.z; d[3] = w; };
  VolGPU g{};
  const Mat4& view = f.view;
  const Mat4& proj = f.proj;
  const Vec3 right{view.m[0][0], view.m[1][0], view.m[2][0]}, up{view.m[0][1], view.m[1][1], view.m[2][1]};
  const Vec3 fwd{-view.m[0][2], -view.m[1][2], -view.m[2][2]};   // a linha 2 da vista aponta para tras
  const double dt = detail::stepVolumetricClock(last_);
  phase_ += dt * static_cast<double>(fr.volDustSpeed);
  motesPhase_ += dt * static_cast<double>(fr.volMotesSpeed);
  set(g.cam, f.eye, static_cast<f32>(phase_));
  set(g.right, right * (1.f / proj.m[0][0]), static_cast<f32>(f.width));
  set(g.up, up * (1.f / proj.m[1][1]), static_cast<f32>(f.height));
  set(g.fwd, fwd, 1000.f);
  g.params[0] = static_cast<f32>(fr.volSteps); g.params[1] = static_cast<f32>(std::max<u32>(8u, fr.volSteps / 2u));
  g.params[2] = fr.volDust; g.params[3] = fr.volDustScale;

  // Alem da ultima cascata a sombra responde "iluminado": o feixe do sol para no fim dela.
  f32 sunEnd = fr.volSun.distance;
  if (f.csmCount > 0) sunEnd = std::min(sunEnd, fr.csm.gpu.cascades[f.csmCount - 1].splitFar);
  set(g.sunTo, f.sunToward, sunEnd);
  set(g.sunColor, fr.volSunColor, fr.volSun.density);
  g.sunExtra[0] = fr.volSun.anisotropy;
  g.counts[2] = fr.volSunOn ? 1.f : 0.f;
  g.counts[3] = fr.volMotes ? 1.f : 0.f;
  g.motes[0] = fr.volMotesDensity; g.motes[1] = fr.volMotesSize;
  g.motes[2] = fr.volMotesBrightness; g.motes[3] = static_cast<f32>(motesPhase_);
  const f32 sz = dot(f.sunToward, fwd);
  if (fr.volSunOn && sz > 1e-3f) {   // disco do sol: some quando sai bem da borda da tela
    const f32 su = 0.5f + 0.5f * proj.m[0][0] * dot(f.sunToward, right) / sz, sv = 0.5f - 0.5f * proj.m[1][1] * dot(f.sunToward, up) / sz;
    g.sunExtra[1] = su; g.sunExtra[2] = sv;
    g.sunExtra[3] = std::clamp((1.6f - std::max(std::fabs(su - 0.5f), std::fabs(sv - 0.5f))) * 2.f, 0.f, 1.f);
  }
  u32 nw = 0;
  for (const LightWindow& w : fr.volWindows) {
    BeamSpace b;
    if (nw >= kMaxLightWindows || !makeBeamSpace(w, f.sunToward * -1.f, b)) continue;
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
    const bool hasMap = l.shadowSlot >= 0 && l.shadowSlot < static_cast<int>(f.pointCount);
    d.shadow[0] = hasMap ? static_cast<u32>(l.shadowSlot) : 0u; d.shadow[1] = hasMap ? 1u : 0u;
  }
  g.counts[0] = static_cast<f32>(nl); g.counts[1] = static_cast<f32>(nw);
  if (!(fr.volSunOn || nl > 0 || nw > 0)) return false;
  dev.updateBuffer(cb_, &g, sizeof g);
  return true;
}

void VolumetricPass::declare(RenderGraph& graph, const Bits& b) {
  graph.add({"volumetric march", b.gbuf, b.half});
  graph.add({"volumetric blur", b.half, b.blur});
  graph.add({"volumetric apply", b.gbuf | b.source | b.blur, b.out});
}

rhi::TextureId VolumetricPass::run(rhi::IDevice& dev, const Images& im, const Shadows& shadows, const FullscreenTriangle& tri,
                                   u32 width, u32 height, PassStats* stat) {
  const u32 hw = (width + 1) / 2, hh = (height + 1) / 2;
  const rhi::TextureId half = cachedTarget(dev, halfLru_, hw, hh, rhi::Format::RGBA16F);
  const rhi::TextureId blur = cachedTarget(dev, blurLru_, hw, hh, rhi::Format::RGBA16F);
  const rhi::TextureId out = cachedTarget(dev, outLru_, width, height, colorFmt_);
  if (half.isNull() || blur.isNull() || out.isNull()) return kNullHandle;
  drawFullscreen(dev, tri, half, {0.f, 0.f, 0.f, 0.f}, marchPipe_, {cb_, shadows.csm, shadows.point},
                 {im.gbuf, im.csm[0], im.csm[1], im.csm[2], im.csm[3], im.point[0], im.point[1], im.point[2], im.point[3]}, kNullHandle, stat);
  drawFullscreen(dev, tri, blur, {0.f, 0.f, 0.f, 0.f}, blurPipe_, {cb_}, {half}, kNullHandle, stat);
  drawFullscreen(dev, tri, out, {0.f, 0.f, 0.f, 1.f}, applyPipe_, {cb_}, {im.gbuf, im.source, blur}, kNullHandle, stat);
  return out;
}

}  // namespace tool::render
