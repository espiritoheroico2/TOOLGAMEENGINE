#include "tool/render/ddgi_pass.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace tool::render {
namespace {

constexpr u32 kMaxListedProbes = 512u;   // tamanho de DdgiProbeListCB
constexpr rhi::Format kHalfFormat = rhi::Format::RGBA16F;

struct SampleCB {
  f32 cam[4], camRight[4], camUp[4], camFwd[4], params[4];
  struct Volume { f32 originSpacing[4]; i32 scrollGamma[4]; u32 dimMaxDist[4]; f32 atlasInv[4]; } nearC, farC;
};
static_assert(sizeof(SampleCB) == 208, "layout do DdgiSampleCB (ddgi_sample.hlsl)");
struct ClearCB { u32 dimCount[4]; u32 atlasDim[4]; };
static_assert(sizeof(ClearCB) == 32, "layout do DdgiClearCB (DdgiClear.compute.hlsl)");

rhi::ShaderId computeShader(rhi::IDevice& dev, const char* name, const std::string& source, bool separateSamplers = false, bool rayQuery = false) {
  rhi::ShaderDesc s;
  s.stage = rhi::ShaderStage::Compute; s.entry = "main"; s.name = name; s.source = source;
  s.separateSamplers = separateSamplers; s.rayQuery = rayQuery;
  return dev.createShader(s);
}

rhi::PipelineId computePipeline(rhi::IDevice& dev, const rhi::PipelineDesc& p) { return p.cs.isNull() ? rhi::PipelineId{} : dev.createPipeline(p); }

void set3(f32* d, const Vec3& v) { d[0] = v.x; d[1] = v.y; d[2] = v.z; }
void set4(f32 (&d)[4], const Vec3& v, f32 w) { set3(d, v); d[3] = w; }

}  // namespace

void DdgiPass::init(rhi::IDevice& dev, const Sources& src, rhi::ShaderId fullscreenVs, const MakeShader& /*makeShader*/) {
  release(dev);
  // Alocacao lazy (A3/SK-06): guarda apenas as fontes no boot; shaders, pipelines e buffers
  // so sao criados em ensureInitialized() no primeiro run() real com DDGI ligado.
  // Nao guarda makeShader porque em GpuRenderer::init ele captura variaveis locais por referencia.
  if (src.clear.empty() || src.trace.empty() || src.relocate.empty() ||
      src.blendIrradiance.empty() || src.blendDistance.empty() || src.sample.empty() || fullscreenVs.isNull()) {
    ready_ = false;
    return;
  }
  pendingSrc_ = src;
  fullscreenVs_ = fullscreenVs;
  hasHardwareSrc_ = !src.traceRays.empty();
  initialized_ = false;
  ready_ = true;
}

bool DdgiPass::ensureInitialized(rhi::IDevice& dev) {
  if (initialized_) return ready_;
  if (!ready_) return false;
  const Sources src = std::move(pendingSrc_);
  pendingSrc_ = {};
  const rhi::ShaderId fullscreenVs = fullscreenVs_;

  clearCs_ = computeShader(dev, "ddgi_clear.cs", src.clear);
  traceCs_ = computeShader(dev, "ddgi_trace.cs", src.trace, true);
  if (!src.traceRays.empty()) traceRaysCs_ = computeShader(dev, "ddgi_trace_dxr.cs", src.traceRays, true, true);
  relocCs_ = computeShader(dev, "ddgi_reloc.cs", src.relocate);
  blendIrrCs_ = computeShader(dev, "ddgi_blend_irr.cs", src.blendIrradiance);
  blendDistCs_ = computeShader(dev, "ddgi_blend_dist.cs", src.blendDistance);

  rhi::PipelineDesc clear; clear.cs = clearCs_; clear.name = "ddgi_clear";
  clear.uniformNames = {"DdgiClearCB"}; clear.storageNames = {"RecycledSlots"};
  clear.storageRWNames = {"g_ProbeState"}; clear.textureRWNames = {"g_IrrAtlas", "g_DistAtlas"};
  clearPipe_ = computePipeline(dev, clear);

  rhi::PipelineDesc trace; trace.cs = traceCs_; trace.name = "ddgi_trace";
  trace.uniformNames = {"DdgiCB", "DdgiProbeListCB"};
  trace.storageNames = {"TlasNodes", "BvhNodes", "BvhVerts", "BvhInst", "g_PointLights", "g_SpotLights", "g_ProbeState"};
  trace.textureNames = {"g_PrevIrrAtlas"}; trace.storageRWNames = {"g_RayOut"};
  trace.immutableSamplers = {{"g_LinearClamp", {rhi::FilterMode::Bilinear, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}}};
  tracePipe_ = computePipeline(dev, trace);
  trace.cs = traceRaysCs_; trace.name = "ddgi_trace_dxr";
  trace.storageNames = {"g_RtInst", "g_PointLights", "g_SpotLights", "g_ProbeState", "BvhVerts"};
  trace.accelNames = {"g_SceneTlas"};
  traceRaysPipe_ = computePipeline(dev, trace);

  rhi::PipelineDesc list; list.uniformNames = {"DdgiCB"};
  list.cs = relocCs_; list.name = "ddgi_reloc"; list.storageNames = {"g_ProbeList", "g_RayResults"}; list.storageRWNames = {"g_ProbeState"};
  relocPipe_ = computePipeline(dev, list);
  list.storageNames = {"g_ProbeList", "g_RayResults", "g_ProbeState"}; list.storageRWNames = {};
  list.cs = blendIrrCs_; list.name = "ddgi_blend_irr"; list.textureRWNames = {"g_IrrAtlas"};
  blendIrrPipe_ = computePipeline(dev, list);
  list.cs = blendDistCs_; list.name = "ddgi_blend_dist"; list.textureRWNames = {"g_DistAtlas"};
  blendDistPipe_ = computePipeline(dev, list);

  rhi::ShaderDesc ps; ps.stage = rhi::ShaderStage::Pixel; ps.source = src.sample; ps.separateSamplers = true;
  auto createPs = [&](const rhi::ShaderDesc& d) { return dev.createShader(d); };
  ps.entry = "DdgiSamplePS"; ps.name = "ddgi_sample.ps"; samplePs_ = createPs(ps);
  ps.entry = "DdgiBlurHPS"; ps.name = "ddgi_blur_h.ps"; blurHPs_ = createPs(ps);
  ps.entry = "DdgiBlurVPS"; ps.name = "ddgi_blur_v.ps"; blurVPs_ = createPs(ps);
  ps.entry = "DdgiUpsamplePS"; ps.name = "ddgi_upsample.ps"; upPs_ = createPs(ps);
  rhi::PipelineDesc sample = fullscreenPipeline("ddgi_sample", fullscreenVs, samplePs_, "DdgiSampleCB",
                                                {"GBuf", "NearIrrAtlas", "NearDistAtlas", "FarIrrAtlas", "FarDistAtlas"}, kHalfFormat);
  sample.storageNames = {"NearProbeState", "FarProbeState"};
  sample.immutableSamplers = {{"LinearClamp", {rhi::FilterMode::Bilinear, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}}};
  samplePipe_ = dev.createPipeline(sample);
  auto halfPipe = [&](const char* name, rhi::ShaderId shader) { return dev.createPipeline(fullscreenPipeline(name, fullscreenVs, shader, "DdgiSampleCB", {"GBuf", "GiHalf"}, kHalfFormat)); };
  blurHPipe_ = halfPipe("ddgi_blur_h", blurHPs_);
  blurVPipe_ = halfPipe("ddgi_blur_v", blurVPs_);
  upPipe_ = halfPipe("ddgi_upsample", upPs_);

  sampleCb_ = dev.createBuffer({sizeof(SampleCB), rhi::BufferUsage::Uniform, true}, nullptr);
  bool buffers = !sampleCb_.isNull();
  for (Cascade& c : cascades_) {
    c.cb = dev.createBuffer({sizeof(LightPrism::Rt::DdgiConstants), rhi::BufferUsage::Uniform, true}, nullptr);
    c.probeListCb = dev.createBuffer({kMaxListedProbes * sizeof(u32), rhi::BufferUsage::Uniform, true}, nullptr);
    c.clearCb = dev.createBuffer({sizeof(ClearCB), rhi::BufferUsage::Uniform, true}, nullptr);
    buffers = buffers && !c.cb.isNull() && !c.probeListCb.isNull() && !c.clearCb.isNull();
  }
  // O caminho por hardware e opcional: sem ele as sondas tracam na BVH da Light Prism.
  initialized_ = true;
  ready_ = buffers && !samplePs_.isNull() && !blurHPs_.isNull() && !blurVPs_.isNull() && !upPs_.isNull();
  for (rhi::PipelineId p : {clearPipe_, tracePipe_, relocPipe_, blendIrrPipe_, blendDistPipe_, samplePipe_, blurHPipe_, blurVPipe_, upPipe_}) ready_ = ready_ && !p.isNull();
  return ready_;
}

void DdgiPass::release(rhi::IDevice& dev) {
  auto drop = [&](auto& h) { if (!h.isNull()) { dev.destroy(h); h = kNullHandle; } };
  for (auto* s : {&clearCs_, &traceCs_, &traceRaysCs_, &relocCs_, &blendIrrCs_, &blendDistCs_, &samplePs_, &blurHPs_, &blurVPs_, &upPs_}) drop(*s);
  for (auto* p : {&clearPipe_, &tracePipe_, &traceRaysPipe_, &relocPipe_, &blendIrrPipe_, &blendDistPipe_, &samplePipe_, &blurHPipe_, &blurVPipe_, &upPipe_}) drop(*p);
  drop(sampleCb_);
  for (Cascade& c : cascades_) {
    for (auto* t : {&c.irrAtlas, &c.distAtlas}) drop(*t);
    for (auto* b : {&c.probeStateBuf, &c.probeListBuf, &c.probeListCb, &c.rayOutBuf, &c.cb, &c.recycledBuf, &c.clearCb}) drop(*b);
    c = Cascade{};
  }
  settings_ = {};
  pendingSrc_ = {};
  fullscreenVs_ = kNullHandle;
  hasHardwareSrc_ = false;
  initialized_ = false;
  packed_.clear(); toroidal_.clear();
  ready_ = false;
}

bool DdgiPass::warmingUp() const {
  if (!wanted()) return false;
  auto young = [](const Cascade& c) { return !c.initialized || c.state.DirtyCount() > 0u || c.state.Frame() < 10u; };
  return young(cascades_[0]) || (settings_.dualCascade && young(cascades_[1]));
}

Vec3 DdgiPass::nearOrigin() const {
  if (!cascades_[0].initialized) return {0.f, 0.f, 0.f};
  const auto o = cascades_[0].state.Origin();
  return {o.x, o.y, o.z};
}

DdgiGridDim DdgiPass::nearDim() const {
  if (!cascades_[0].initialized) return ddgiGridDim(settings_.gridPreset);
  const Desc& d = cascades_[0].state.Desc();
  return {d.nx, d.ny, d.nz};
}

DdgiPass::Desc DdgiPass::makeDesc(f32 spacing) const {
  Desc d;
  const DdgiGridDim g = ddgiGridDim(settings_.gridPreset);
  d.nx = g.x; d.ny = g.y; d.nz = g.z;
  d.spacing = std::clamp(spacing, 0.25f, 64.f);
  d.raysPerProbe = std::clamp(settings_.raysPerProbe, 16u, 256u);
  d.hysteresis = std::clamp(settings_.hysteresis, 0.5f, 0.998f);
  d.normalBias = 0.25f * std::clamp(settings_.normalBiasScale, 0.1f, 4.f);
  d.viewBias = 0.8f * std::clamp(settings_.viewBiasScale, 0.1f, 4.f);
  d.visSharpness = std::clamp(settings_.visSharpness, 1.f, 64.f);
  d.maxDistance = 2.5f * d.spacing;
  d.multiBounce = settings_.multiBounce ? 0.85f : 0.f;
  d.classify = true;
  d.relocate = true;
  d.irradianceGamma = 5.0f;
  return d;
}

bool DdgiPass::createAtlases(rhi::IDevice& dev, Cascade& c) {
  u32 irrW = 0u, irrH = 0u, distW = 0u, distH = 0u;
  c.state.AtlasSizeIrr(irrW, irrH);
  c.state.AtlasSizeDist(distW, distH);
  if (!c.irrAtlas.isNull() && !c.distAtlas.isNull() && c.irrW == irrW && c.irrH == irrH && c.distW == distW && c.distH == distH) return true;
  for (auto* t : {&c.irrAtlas, &c.distAtlas}) if (!t->isNull()) { dev.destroy(*t); *t = kNullHandle; }
  c.irrAtlas = dev.createTexture({irrW, irrH, 1, rhi::Format::RGBA16F, true, true}, nullptr);
  c.distAtlas = dev.createTexture({distW, distH, 1, rhi::Format::RG16F, true, true}, nullptr);
  c.irrW = irrW; c.irrH = irrH; c.distW = distW; c.distH = distH;
  if (c.irrAtlas.isNull() || c.distAtlas.isNull()) return false;
  auto cl = dev.beginCommands();
  for (rhi::TextureId t : {c.irrAtlas, c.distAtlas}) { cl->begin(t, kNullHandle, 0.f, 0.f, 0.f, 0.f); cl->end(); }
  dev.submit(*cl);
  return true;
}

// Sobe a lista de vagas que mudaram de lugar no mundo e precisam perder o dado antigo.
bool DdgiPass::uploadClearList(rhi::IDevice& dev, Cascade& c, const Desc& desc, const std::vector<u32>& slots) {
  if (!growBuffer(dev, c.recycledBuf, c.recycledCap, slots.size(), sizeof(u32), rhi::BufferUsage::Storage, true)) return false;
  dev.updateBuffer(c.recycledBuf, slots.data(), slots.size() * sizeof(u32));
  const ClearCB cb{{desc.nx, desc.ny, desc.nz, static_cast<u32>(slots.size())}, {c.irrW, c.irrH, c.distW, c.distH}};
  dev.updateBuffer(c.clearCb, &cb, sizeof cb);
  return true;
}

void DdgiPass::recordClear(rhi::ICommandList& cl, const Cascade& c, u32 count) const {
  cl.setPipeline(clearPipe_);
  cl.setUniform(0, c.clearCb);
  cl.setStorage(0, c.recycledBuf);
  cl.setStorageRW(0, c.probeStateBuf);
  cl.setTextureRW(0, c.irrAtlas);
  cl.setTextureRW(1, c.distAtlas);
  cl.dispatch(count, 1u, 1u);
}

bool DdgiPass::prepare(rhi::IDevice& dev, Cascade& c, const Desc& desc, const LightPrism::Vec3& focus) {
  const Desc& now = c.state.Desc();
  if (!c.initialized || now.nx != desc.nx || now.ny != desc.ny || now.nz != desc.nz || std::abs(now.spacing - desc.spacing) > 1e-4f) {
    c.state.Init(desc, focus);
    c.initialized = true;
  } else {
    c.state.Recenter(focus);
  }
  if (!createAtlases(dev, c)) return false;

  const u32 capBefore = c.stateCap;
  if (!growBuffer(dev, c.probeStateBuf, c.stateCap, c.state.Count(), 16u, rhi::BufferUsage::StorageRW, false)) return false;
  if (!c.state.FullResetPending() && capBefore == c.stateCap) return true;
  const std::vector<f32> zeros(static_cast<size_t>(c.stateCap) * 4u, 0.f);
  dev.updateBuffer(c.probeStateBuf, zeros.data(), zeros.size() * sizeof(f32));
  const u32 total = c.state.Count();
  if (total > 0u) {
    std::vector<u32> all(total);
    for (u32 i = 0u; i < total; ++i) all[i] = i;
    if (!uploadClearList(dev, c, desc, all)) return true;   // o reset segue pendente para o proximo quadro
    auto cl = dev.beginCommands();
    recordClear(*cl, c, total);
    dev.submit(*cl);
  }
  c.state.ClearRecycledSlots();
  c.state.ClearFullResetPending();
  return true;
}

// Lista de sondas e constantes do quadro. False = falta memoria.
bool DdgiPass::uploadProbes(rhi::IDevice& dev, Cascade& c, const Desc& desc, const Scene& scene, u32 count) {
  if (!growBuffer(dev, c.probeListBuf, c.listCap, count, sizeof(u32), rhi::BufferUsage::Storage, true) ||
      !growBuffer(dev, c.rayOutBuf, c.rayCap, static_cast<size_t>(count) * desc.raysPerProbe, 32u, rhi::BufferUsage::StorageRW, false)) return false;
  dev.updateBuffer(c.probeListBuf, packed_.data(), static_cast<size_t>(count) * sizeof(u32));
  std::array<u32, kMaxListedProbes> list{};
  const size_t copyCount = std::min<size_t>({static_cast<size_t>(count), packed_.size(), kMaxListedProbes});
  std::memcpy(list.data(), packed_.data(), copyCount * sizeof(u32));
  dev.updateBuffer(c.probeListCb, list.data(), sizeof list);

  const Settings& s = settings_;
  LightPrism::Rt::DdgiConstants cb = c.state.BuildConstants(0u, count);
  cb.raysPerProbe = desc.raysPerProbe;
  cb.hysteresis = desc.hysteresis;
  cb.normalBias = desc.normalBias;
  cb.viewBias = desc.viewBias;
  cb.visSharpness = desc.visSharpness;
  cb.multiBounce = desc.multiBounce;
  if (s.multiBounce) cb.flags |= 4u;
  cb.hasSun = s.hasSun ? 1.f : 0.f;
  set3(cb.sunToLight, s.sunToLight); set3(cb.sunIrradiance, s.sunIrradiance);
  set3(cb.skyZenith, s.skyZenith); set3(cb.skyHorizon, s.skyHorizon); set3(cb.skyGround, s.skyGround);
  cb.numPointLights = scene.pointCount;
  cb.numSpotLights = scene.spotCount;
  cb.tlasNodeCount = scene.tlasNodeCount;
  dev.updateBuffer(c.cb, &cb, sizeof cb);
  return true;
}

void DdgiPass::recordTrace(rhi::ICommandList& cl, const Cascade& c, const Scene& scene) const {
  const bool rays = scene.hardware() && hardwareReady();
  cl.setPipeline(rays ? traceRaysPipe_ : tracePipe_);
  cl.setUniform(0, c.cb);
  cl.setUniform(1, c.probeListCb);
  u32 slot = 0;
  if (rays) {
    cl.setStorage(slot++, scene.rayInstances);
  } else {
    for (rhi::BufferId b : {scene.tlasNodes, scene.bvhNodes, scene.bvhVerts, scene.instances}) cl.setStorage(slot++, b);
  }
  for (rhi::BufferId b : {scene.points, scene.spots, c.probeStateBuf}) cl.setStorage(slot++, b);
  if (rays && !scene.bvhVerts.isNull()) cl.setStorage(slot++, scene.bvhVerts);
  cl.setTexture(0, c.irrAtlas);
  cl.setStorageRW(0, c.rayOutBuf);
  if (rays) cl.setAccel(0, scene.tlas);
}

void DdgiPass::update(rhi::IDevice& dev, Cascade& c, const Desc& desc, const Scene& scene, u32 budget, u32 maxRays) {
  const bool warmup = c.state.DirtyCount() > 0u, split = maxRays > 0u;
  if (!split) maxRays = warmup ? ddgiWarmupRays(settings_.frameRays) : settings_.frameRays;
  budget = std::min(ddgiProbesPerFrame(budget, desc.raysPerProbe, maxRays, split ? 4u : 16u, warmup), c.state.Count());

  // Buffers antes da lista de comandos: atualizar no meio dela trocaria o dado de um passe ja gravado.
  u32 clearCount = static_cast<u32>(c.state.RecycledSlots().size());
  if (clearCount > 0u) {
    if (uploadClearList(dev, c, desc, c.state.RecycledSlots())) c.state.ClearRecycledSlots();
    else clearCount = 0u;
  }
  const u32 n = c.state.BuildDispatchList(budget, packed_, toroidal_);
  const bool trace = n > 0u && uploadProbes(dev, c, desc, scene, n);
  if (clearCount == 0u && !trace) return;

  auto cl = dev.beginCommands();
  if (clearCount > 0u) recordClear(*cl, c, clearCount);
  if (trace) {
    recordTrace(*cl, c, scene);
    cl->dispatch((desc.raysPerProbe + 63u) / 64u, n, 1u);

    cl->setPipeline(relocPipe_);
    cl->setUniform(0, c.cb);
    cl->setStorage(0, c.probeListBuf);
    cl->setStorage(1, c.rayOutBuf);
    cl->setStorageRW(0, c.probeStateBuf);
    cl->dispatch((n + 63u) / 64u, 1u, 1u);

    for (const auto& [pipe, atlas] : {std::pair{blendIrrPipe_, c.irrAtlas}, std::pair{blendDistPipe_, c.distAtlas}}) {
      cl->setPipeline(pipe);
      cl->setUniform(0, c.cb);
      cl->setStorage(0, c.probeListBuf);
      cl->setStorage(1, c.rayOutBuf);
      cl->setStorage(2, c.probeStateBuf);
      cl->setTextureRW(0, atlas);
      cl->dispatch(n, 1u, 1u);
    }
    c.state.AdvanceFrame();
  }
  dev.submit(*cl);
}

// Reparte o quadro entre as cascatas: a proxima tem prioridade, e a distante nunca fica parada.
void DdgiPass::updateAll(rhi::IDevice& dev, const Desc& nearDesc, const Desc& farDesc, const Scene& scene, u64 frame) {
  Cascade& nearC = cascades_[0]; Cascade& farC = cascades_[1];
  const bool dual = settings_.dualCascade;
  const u32 total = std::clamp(settings_.budget, 16u, 512u), farShare = std::max(4u, total / 4u), nearShare = std::max(4u, total - farShare);
  const u32 rays = settings_.frameRays;
  if (dual && (farC.state.DirtyCount() > 0u || !farC.state.RecycledSlots().empty())) {
    const u32 warm = ddgiWarmupRays(rays);
    update(dev, nearC, nearDesc, scene, nearShare, warm * 3u / 4u);
    update(dev, farC, farDesc, scene, farShare, warm / 4u);
  } else if (dual && nearC.state.DirtyCount() > 0u && (frame & 3u) == 3u) {
    update(dev, nearC, nearDesc, scene, nearShare, rays / 8u * 9u);
    update(dev, farC, farDesc, scene, farShare, rays / 4u);
  } else if (dual && nearC.state.DirtyCount() == 0u && (frame & 1u) != 0u) {
    update(dev, farC, farDesc, scene, total);
  } else {
    update(dev, nearC, nearDesc, scene, total);
  }
}

void DdgiPass::uploadSample(rhi::IDevice& dev, const View& v, const Desc& nearDesc, const Desc& farDesc) {
  const bool dual = settings_.dualCascade;
  SampleCB cb{};
  set4(cb.cam, v.eye, nearDesc.normalBias);
  set4(cb.camRight, Vec3{v.view.m[0][0], v.view.m[1][0], v.view.m[2][0]} * (1.f / v.proj.m[0][0]), static_cast<f32>(v.width));
  set4(cb.camUp, Vec3{v.view.m[0][1], v.view.m[1][1], v.view.m[2][1]} * (1.f / v.proj.m[1][1]), static_cast<f32>(v.height));
  set4(cb.camFwd, Vec3{-v.view.m[0][2], -v.view.m[1][2], -v.view.m[2][2]}, nearDesc.viewBias);   // a linha 2 da vista aponta para tras
  cb.params[0] = std::clamp(settings_.intensity, 0.f, 8.f);
  cb.params[1] = v.weight * (1.f - std::clamp(settings_.minAmbient, 0.f, 1.f));
  cb.params[2] = dual ? 1.f : 0.f;
  cb.params[3] = std::clamp(settings_.contactGi, 0.f, 1.f);
  auto fill = [](SampleCB::Volume& out, const Cascade& c, const Desc& d) {
    const LightPrism::Rt::DdgiConstants k = c.state.BuildConstants(0u, 0u);
    const f32 maxDist = d.EffectiveMaxDistance();
    for (int i = 0; i < 3; ++i) { out.originSpacing[i] = k.origin[i]; out.scrollGamma[i] = k.scroll[i]; out.dimMaxDist[i] = k.dim[i]; }
    out.originSpacing[3] = k.spacing;
    std::memcpy(&out.scrollGamma[3], &d.irradianceGamma, sizeof(f32));   // o shader le estes dois como float
    std::memcpy(&out.dimMaxDist[3], &maxDist, sizeof(f32));
    for (int i = 0; i < 2; ++i) { out.atlasInv[i] = k.irrAtlasInvSize[i]; out.atlasInv[2 + i] = k.distAtlasInvSize[i]; }
  };
  fill(cb.nearC, cascades_[0], nearDesc);
  fill(cb.farC, cascades_[dual ? 1 : 0], dual ? farDesc : nearDesc);
  dev.updateBuffer(sampleCb_, &cb, sizeof cb);
}

bool DdgiPass::run(rhi::IDevice& dev, const Scene& scene, const View& v, rhi::TextureId half, const FullscreenTriangle& tri, PassStats* stat) {
  if (!ready_ || !ensureInitialized(dev) || !scene.valid() || half.isNull() || (!hardwareReady() && !scene.software())) return false;
  const Vec3 at = settings_.hasFocusPos ? settings_.focusPos : v.eye;
  const LightPrism::Vec3 focus{at.x, at.y, at.z};
  const Desc nearDesc = makeDesc(settings_.spacingNear);
  const Desc farDesc = makeDesc(std::max(nearDesc.spacing * 2.f, settings_.spacingFar));
  if (!prepare(dev, cascades_[0], nearDesc, focus)) return false;
  if (settings_.dualCascade && !prepare(dev, cascades_[1], farDesc, focus)) return false;
  updateAll(dev, nearDesc, farDesc, scene, v.frame);
  uploadSample(dev, v, nearDesc, farDesc);

  const Cascade& nearC = cascades_[0];
  const Cascade& farC = cascades_[settings_.dualCascade ? 1 : 0];
  auto c = dev.beginCommands();
  c->begin(half, kNullHandle, 0.f, 0.f, 0.f, 0.f);
  c->setPipeline(samplePipe_);
  c->setUniform(0, sampleCb_);
  u32 slot = 0;
  for (rhi::TextureId t : {v.gbuf, nearC.irrAtlas, nearC.distAtlas, farC.irrAtlas, farC.distAtlas}) c->setTexture(slot++, t);
  c->setStorage(0, nearC.probeStateBuf);
  c->setStorage(1, farC.probeStateBuf);
  c->setVertexBuffer(tri.vertex); c->setIndexBuffer(tri.index);
  c->drawIndexed(3, 1);
  if (stat) stat->recordDraw(3, 1);
  c->end();
  dev.submit(*c);
  return true;
}

void DdgiPass::resolve(rhi::IDevice& dev, rhi::TextureId gbuf, rhi::TextureId half, rhi::TextureId blur, rhi::TextureId full, const FullscreenTriangle& tri, PassStats* stat) {
  auto pass = [&](rhi::PipelineId pipe, rhi::TextureId from, rhi::TextureId to) { drawFullscreen(dev, tri, to, {0.f, 0.f, 0.f, 0.f}, pipe, {sampleCb_}, {gbuf, from}, kNullHandle, stat); };
  if (!blur.isNull()) { pass(blurHPipe_, half, blur); pass(blurVPipe_, blur, half); }
  pass(upPipe_, half, full);
}

}  // namespace tool::render
