#include "diligent_device_internal.hpp"
#include "tool/rhi/present_policy.hpp"

namespace tool::rhi {

DiligentDevice::~DiligentDevice() {
  saveShaderCache();
  { std::lock_guard<std::mutex> g(warmMu_); warm_.clear(); warmShaderMap_.clear(); warmPsos_.clear(); warmTexs_.clear(); warmTexCount_.store(0, std::memory_order_release); }
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
  stateCache_.Release();
#endif
  if (ctx) { ctx->Flush(); ctx->WaitForIdle(); ctx->InvalidateState(); }
  for (auto& s : gpuSlots_) { s.samples.clear(); s.used = 0; }
  externalNudge.Release();
  texViews_.clear(); graveyard_.clear(); pipelines_.clear(); objs_.clear();
  tlasMeta_.clear(); tlasInstNames_.clear();
  tlasInstBuf_.Release(); tlasScratchBuf_.Release(); blasScratchBuf_.Release();
  tlasInstCap_ = tlasScratchCap_ = blasScratchCap_ = 0;
  staging_.Release(); readBufStaging_.Release(); readBufStagingCap_ = 0; asyncSlots_.clear(); fence_.Release(); frameFence_.Release();
#if TOOL_HAS_OPENGL
  glWindow_.release();
#endif
  if (device) device->IdleGPU();
  swapchain.Release();
  if (ctx) { ctx->Flush(); ctx->WaitForIdle(); }
  ctx.Release();
  if (device) { device->IdleGPU(); device->ReleaseStaleResources(true); }
  device.Release();
}

std::string DiligentDevice::lossReason() const {
  [[maybe_unused]] const auto hex = [](long hr) { char t[16]; std::snprintf(t, sizeof t, "0x%08lX", static_cast<unsigned long>(hr)); return std::string(t); };
#if TOOL_HAS_VULKAN
  if (kind == Backend::Vulkan) {
    dl::RefCntAutoPtr<dl::IRenderDeviceVk> rd(device, dl::IID_RenderDeviceVk);
    const VkResult r = rd ? rd->GetDeviceStatus() : VK_SUCCESS;
    return r == VK_SUCCESS ? std::string() : "VkResult " + std::to_string(static_cast<int>(r));
  }
#endif
#if TOOL_HAS_D3D12
  if (kind == Backend::D3D12) {
    dl::RefCntAutoPtr<dl::IRenderDeviceD3D12> rd(device, dl::IID_RenderDeviceD3D12);
    const HRESULT hr = rd ? rd->GetD3D12Device()->GetDeviceRemovedReason() : S_OK;
    return hr == S_OK ? std::string() : "HRESULT " + hex(hr);
  }
#endif
#if TOOL_HAS_D3D11
  if (kind == Backend::D3D11) {
    dl::RefCntAutoPtr<dl::IRenderDeviceD3D11> rd(device, dl::IID_RenderDeviceD3D11);
    const HRESULT hr = rd ? rd->GetD3D11Device()->GetDeviceRemovedReason() : S_OK;
    return hr == S_OK ? std::string() : "HRESULT " + hex(hr);
  }
#endif
  return {};
}

bool DiligentDevice::isLost() {
  if (lost_) return true;
  const std::string why = lossReason();
  if (why.empty()) return false;
  lost_ = true;
  debug().report("TOOL-E155", Severity::Error, std::string("dispositivo grafico perdido (") + toString(kind) + ", " + why + ")");
  return true;
}

void DiligentDevice::beginFrame() {
  using Clock = std::chrono::steady_clock;
  presentTimes_ = {};
  const auto tWait = Clock::now();
  if (!isLost() && frameFence_ && frameFenceValue_ > maxFramesInFlight_) frameFence_->Wait(frameFenceValue_ - maxFramesInFlight_);
  presentTimes_.gpuWait = std::chrono::duration<double, std::milli>(Clock::now() - tWait).count();
  stats_ = {}; frameActive_ = true; ++frameNo_;
  gpuFrameIdx_ = gpuOpen("frame_total");
  const dl::Uint64 done = frameFence_ ? frameFence_->GetCompletedValue() : 0;
  graveyard_.erase(graveyard_.begin(), std::find_if(graveyard_.begin(), graveyard_.end(), [done](const Grave& g) { return g.fence > done; }));
}

void DiligentDevice::present() {
  if (isLost()) { gpuFrameIdx_ = kNoZone; presentTimes_ = {}; last_ = stats_; stats_ = {}; return; }
  using Clock = std::chrono::steady_clock;
  const auto msSince = [](Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); };
  auto t = Clock::now();
  const bool doPresent = swapchain && presentToWindow_;
#if TOOL_HAS_OPENGL
  if (kind == Backend::GLES && doPresent && !glWindow_.present(device, ctx, swapchain)) err("OpenGL: a copia do quadro para a janela falhou");
#endif
  if (gpuFrameIdx_ != kNoZone && gpuOn_) { GpuSlot& gs = gpuCurrentSlot(); if (gpuFrameIdx_ < gs.used) { ctx->EndQuery(gs.samples[gpuFrameIdx_].q1); gs.samples[gpuFrameIdx_].ended = true; } }
  gpuFrameIdx_ = kNoZone;
  if (!frameFence_) { dl::FenceDesc fd; fd.Name = "tool frame fence"; device->CreateFence(fd, &frameFence_); }
  if (frameFence_) ctx->EnqueueSignal(frameFence_, ++frameFenceValue_);
  // SwapChain primary em Vulkan/D3D12 ja faz Flush(), FinishFrame() e ReleaseStaleResources() dentro de Present().
  // doPresent garante swapchain nao nula, por isso GetDesc() so roda com ela.
  const auto [presentDoesFlush, presentDidFinish] = presentPolicy(kind, doPresent, doPresent && swapchain->GetDesc().IsPrimary);
  if (!presentDoesFlush) {
    ctx->Flush(); ++stats_.flushCount;
    presentTimes_.flush = msSince(t); t = Clock::now();
  } else {
    presentTimes_.flush = 0.0;
  }
  presentTimes_.postFlush = 0.0;
  if (doPresent) {
    swapchain->Present(vsync_ ? 1u : 0u);
    presentTimes_.swap = msSince(t); t = Clock::now();
    if (kind == Backend::Vulkan) {
      ctx->Flush(); // Present() no Diligent Vulkan enfileira comandos; sem Flush(), FinishFrame() acusa TOOL-E150.
      presentTimes_.postFlush = msSince(t); t = Clock::now();
    }
  } else {
    presentTimes_.swap = 0.0;
  }
  if (!presentDidFinish) {
    ctx->FinishFrame();
    if (!doPresent) device->ReleaseStaleResources();
  }
  last_ = stats_; stats_ = {};
  gpuEndFrame();
  presentTimes_.finish = msSince(t);
}

void DiligentDevice::setGpuTimers(bool on) {
  if (!on) { gpuOn_ = false; return; }
  if (!gpuSupported_) {
    if (!gpuWarned_) { gpuWarned_ = true; debug().report("TOOL-W205", Severity::Warning, std::string("tempo de GPU: backend ") + toString(kind) + " sem consultas de timestamp neste RHI; zonas devolvem 0"); }
    gpuOn_ = false; return;
  }
  gpuOn_ = true;
}

void DiligentDevice::gpuZoneBegin(const char* name) {
  const size_t i = gpuOpen(name);
  if (i != kNoZone) gpuStack_.push_back(i);
}

size_t DiligentDevice::gpuOpen(const char* name) {
  if (!gpuOn_ || !name) return kNoZone;
  GpuSlot& s = gpuCurrentSlot();
  if (s.used == s.samples.size()) {
    GpuSample ns;
    dl::QueryDesc qd; qd.Name = "tool gpu zone"; qd.Type = dl::QUERY_TYPE_TIMESTAMP;
    device->CreateQuery(qd, &ns.q0); device->CreateQuery(qd, &ns.q1);
    if (!ns.q0 || !ns.q1) { gpuOn_ = false; debug().report("TOOL-W205", Severity::Warning, "tempo de GPU: falha ao criar consulta de timestamp; medicao desligada"); return kNoZone; }
    s.samples.push_back(std::move(ns));
  }
  GpuSample& g = s.samples[s.used];
  g.name = name; g.ended = false;
  ctx->EndQuery(g.q0);
  return s.used++;
}

void DiligentDevice::gpuZoneEnd() {
  if (!gpuOn_ || gpuStack_.empty()) return;
  GpuSlot& s = gpuCurrentSlot();
  const size_t i = gpuStack_.back(); gpuStack_.pop_back();
  if (i >= s.samples.size()) return;
  ctx->EndQuery(s.samples[i].q1);
  s.samples[i].ended = true;
}

double DiligentDevice::gpuZoneMs(const char* name) const {
  if (!name) return 0.0;
  double sum = 0.0;
  for (const auto& z : gpuResolved_) if (z.first == name) sum += z.second;
  return sum;
}

TextureId DiligentDevice::backbuffer() {
  if (!swapchain) return kNullHandle;
  if (backbufferHandle_.isNull()) { backbufferHandle_ = ids_.create(); kinds_[backbufferHandle_.index] = Kind::Backbuffer; }
  return backbufferHandle_;
}

Format DiligentDevice::backbufferFormat() const {
  if (!swapchain) return Format::RGBA8;
  switch (swapchain->GetDesc().ColorBufferFormat) {
  case dl::TEX_FORMAT_BGRA8_UNORM: case dl::TEX_FORMAT_BGRA8_UNORM_SRGB: return Format::BGRA8;
  case dl::TEX_FORMAT_RGBA8_UNORM_SRGB: return Format::RGBA8_SRGB;
  default: return Format::RGBA8;
  }
}

void DiligentDevice::backbufferSize(u32& w, u32& h) const {
  if (!swapchain) { w = h = 0; return; }
  if (auto* rtv = swapchain->GetCurrentBackBufferRTV()) {
    if (auto* tex = rtv->GetTexture()) {
      const auto& td = tex->GetDesc();
      w = static_cast<u32>(td.Width);
      h = static_cast<u32>(td.Height);
      return;
    }
  }
  const auto& sd = swapchain->GetDesc();
  w = static_cast<u32>(sd.Width);
  h = static_cast<u32>(sd.Height);
}

bool DiligentDevice::supportsCompute() const {
  if (!device) return false;
  return device->GetDeviceInfo().Features.ComputeShaders == dl::DEVICE_FEATURE_STATE_ENABLED;
}

RenderCapabilities DiligentDevice::capabilities() const {
  RenderCapabilities c;
  c.supportsCompute = supportsCompute();
  c.supportsIndirect = supportsIndirect();
  c.supportsRayTracing = supportsRayTracing();
  c.supportsInlineRT = c.supportsRayTracing;
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
  c.supportsPersistentPsoCache = (kind == Backend::Vulkan || kind == Backend::D3D12) && stateCache_ != nullptr;
#else
  c.supportsPersistentPsoCache = false;
#endif
  c.supportsReversedZ = (kind != Backend::GLES);
  c.supportsBindless = (kind == Backend::D3D12 || kind == Backend::Vulkan);
  c.supportsAsyncCompute = false;
  c.maxIndirectDraws = (kind == Backend::Vulkan ? 1u : 65535u);
  return c;
}

DiligentDevice::GpuSlot& DiligentDevice::gpuCurrentSlot() {
  GpuSlot& s = gpuSlots_[gpuFrame_ % kGpuSlots];
  if (s.frame != gpuFrame_) {
    if (!s.resolved) for (size_t i = 0; i < s.used; ++i) { s.samples[i].q0->Invalidate(); if (s.samples[i].ended) s.samples[i].q1->Invalidate(); }
    s.used = 0; s.frame = gpuFrame_; s.resolved = false;
  }
  return s;
}

bool DiligentDevice::gpuResolveSlot(GpuSlot& s) {
  for (size_t i = 0; i < s.used; ++i) if (!s.samples[i].ended) return false;
  std::vector<std::pair<std::string, double>> out;
  for (size_t i = 0; i < s.used; ++i) {
    dl::QueryDataTimestamp a, b;
    if (!s.samples[i].q0->GetData(&a, sizeof a, false) || !s.samples[i].q1->GetData(&b, sizeof b, false)) return false;
    const double ms = (a.Frequency && b.Frequency && b.Counter >= a.Counter) ? static_cast<double>(b.Counter - a.Counter) * 1000.0 / static_cast<double>(b.Frequency) : 0.0;
    if (s.samples[i].name == "frame_total" && a.Frequency) {
      if (gpuPrevFrame_ + 1 == s.frame && a.Counter >= gpuPrevEnd_) gpuIdleMs_ = static_cast<double>(a.Counter - gpuPrevEnd_) * 1000.0 / static_cast<double>(a.Frequency);
      gpuPrevEnd_ = b.Counter; gpuPrevFrame_ = s.frame;
    }
    bool merged = false;
    for (auto& z : out) if (z.first == s.samples[i].name) { z.second += ms; merged = true; break; }
    if (!merged) out.emplace_back(s.samples[i].name, ms);
  }
  for (size_t i = 0; i < s.used; ++i) { s.samples[i].q0->Invalidate(); s.samples[i].q1->Invalidate(); }
  s.resolved = true;
  if (s.frame >= gpuResolvedFrame_) {
    double total = 0.0;
    for (size_t k = 0; k < out.size(); ++k) if (out[k].first == "frame_total") { total = out[k].second; out.erase(out.begin() + static_cast<std::ptrdiff_t>(k)); break; }
    if (++gpuResolvedNow_ == 1) { gpuFrameMs_ = total; gpuResolved_ = std::move(out); }
    else {
      const double k = 1.0 / gpuResolvedNow_;
      gpuFrameMs_ += (total - gpuFrameMs_) * k;
      for (auto& z : gpuResolved_) z.second *= 1.0 - k;
      for (auto& n : out) {
        auto it = std::find_if(gpuResolved_.begin(), gpuResolved_.end(), [&](const auto& z) { return z.first == n.first; });
        if (it != gpuResolved_.end()) it->second += n.second * k; else gpuResolved_.emplace_back(std::move(n.first), n.second * k);
      }
    }
    gpuResolvedFrame_ = s.frame;
  }
  return true;
}

void DiligentDevice::gpuEndFrame() {
  gpuStack_.clear();
  ++gpuFrame_;
  gpuResolvedNow_ = 0;
  if (!gpuOn_) return;
  for (u64 age = kGpuSlots - 1; age >= 1; --age) {
    if (gpuFrame_ < age) continue;
    GpuSlot& s = gpuSlots_[(gpuFrame_ - age) % kGpuSlots];
    if (s.frame == gpuFrame_ - age && !s.resolved && s.used > 0) gpuResolveSlot(s);
  }
}

} // namespace tool::rhi
