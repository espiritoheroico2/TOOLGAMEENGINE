// Inicializacao, troca e recuperacao de API grafica, FSR4, FX ECS e ViewTex (Plano 29, E-E4).
#include "editor_state.hpp"

#include <algorithm>
#include <cstring>

namespace editor {

void ViewTex::attachGpu(tool::rhi::TextureId t, int nw, int nh) {
  sui::UiGpuSink* g = sui::ActiveUiGpu();
  if (!g || t.isNull() || nw <= 0 || nh <= 0) return;
  if (tex) { SDL_DestroyTexture(tex); tex = nullptr; }
  const std::uint64_t packed = static_cast<std::uint64_t>(t.index) | (static_cast<std::uint64_t>(t.generation) << 32);
  const bool alive = gpu != 0 && gen == g->generation();
  if (!alive || !external) {
    if (alive) g->destroyDynamic(gpu);
    gpu = g->attachExternalTexture(packed, nw, nh);
    gen = g->generation();
    external = true;
  } else {
    g->updateExternalTexture(gpu, packed, nw, nh);
  }
  w = nw; h = nh;
}

bool ViewTex::uploadIfNew(SDL_Renderer* r, const tool::u8* pixels, int nw, int nh, std::uint64_t frame) {
  if (frame != 0 && frame == serial && valid() && !external && w == nw && h == nh) return false;
  upload(r, pixels, nw, nh);
  serial = frame;
  return true;
}

void ViewTex::upload(SDL_Renderer* r, const tool::u8* pixels, int nw, int nh) {
  if (sui::UiGpuSink* g = sui::ActiveUiGpu()) {   // UI no Diligent: textura dinamica do backend
    if (tex) { SDL_DestroyTexture(tex); tex = nullptr; }
    const bool alive = gpu != 0 && gen == g->generation();
    if (!alive || external || w != nw || h != nh) {
      if (alive) g->destroyDynamic(gpu);
      gpu = g->createDynamic(nw, nh, pixels);
      gen = g->generation();
      external = false;
      w = nw; h = nh;
      return;   // createDynamic ja subiu os pixels
    }
    g->updateDynamic(gpu, pixels);
    return;
  }
  if (!tex || w != nw || h != nh) {
    if (tex) SDL_DestroyTexture(tex);
    tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, nw, nh);
    if (tex) SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);   // o modo e reaplicado todo quadro (opcao "pixel filter")
    w = nw; h = nh;
  }
  external = false;
  if (tex) SDL_UpdateTexture(tex, nullptr, pixels, nw * 4);
}

sui::ViewImage ViewTex::image(bool nearest) const {
  sui::ViewImage v;
  if (tex) {
    SDL_SetTextureScaleMode(tex, nearest ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    v.sdl = tex;
  } else if (valid()) {
    v.gpu = gpu;
  }
  v.linear = !nearest;
  return v;
}

void ViewTex::destroy() {
  if (tex) SDL_DestroyTexture(tex);
  tex = nullptr;
  if (sui::UiGpuSink* g = sui::ActiveUiGpu(); g && gpu != 0 && gen == g->generation()) g->destroyDynamic(gpu);
  gpu = 0;
  external = false;
  serial = 0;
  viewSerial = 0;
  w = h = 0;
}

bool Editor::fsr4Supported() const {
#if defined(TOOL_EDITOR_GPU)
  if (apiActive == 0 || !gpuDev) return false;
  if (gpuDev->backend() == tool::rhi::Backend::D3D12) return gpu.fsr1Available();
  return fsrSupport.fsr4Ready();
#else
  return false;
#endif
}

bool Editor::frameGenSupported() const {
#if defined(TOOL_EDITOR_GPU)
  return fsrSupport.frameGenReady();
#else
  return false;
#endif
}

float Editor::renderScaleNow() const {
  RenderSettings r = sceneInfo.render;
  r.fsr1 = fsr1Usable();
  r.fsr4 = false;
  const float base = effectiveRenderScale(r, renderScale);
  return (drsOn && apiActive != 0) ? std::min(base, drs.scale()) : base;
}

void Editor::probeFsr4() {
  if (!gpuDev) return;
  fsrSupport.probe(*gpuDev);
#if defined(TOOL_EDITOR_GPU)
  gpu.setFsr4Backend(fsrSupport.backend(*gpuDev));   // vazio sem FSR 4 nativo (D3D12, GPU sem suporte): o renderer fica com o FSR 1
#endif
}

bool Editor::fsr4Native() const {
#if defined(TOOL_EDITOR_GPU)
  return apiActive != 0 && gpuDev && gpuDev->backend() == tool::rhi::Backend::Vulkan && fsrSupport.fsr4Ready();
#else
  return false;
#endif
}

const tool::u8* Editor::finishView(std::vector<tool::u8>& dst, const tool::u8* src, int rw, int rh, int w, int h) {
  const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4;
  dst.resize(n);
  if (rw == w && rh == h) std::memcpy(dst.data(), src, n);
  else {
    static const tool::UpscaleFilter filters[4] = {tool::UpscaleFilter::Bilinear, tool::UpscaleFilter::Bilinear, tool::UpscaleFilter::Bicubic, tool::UpscaleFilter::Lanczos2};
    ZoneTimer zt(prof, Zone::PostFx);
    tool::upscaleRgba(src, rw, rh, dst.data(), w, h, filters[std::clamp(upscaleMode, 0, 3)]);
  }
  if (aaMode == 1 && apiActive == 0) { ZoneTimer zt(prof, Zone::PostFx); tool::fxaaRgba(dst.data(), w, h, aaScratch); }
  return dst.data();
}

void Editor::fxEcsReleaseGpu() {
#if defined(TOOL_EDITOR_GPU)
  if (fxEcsWorld) fxEcsWorld->setBackend(&tool::particles_ecs::cpuBackend());
  fxEcsGpu.reset();
#endif
}

void Editor::fxEcsSyncBackend() {
  if (!fxEcsWorld) fxEcsWorld = std::make_unique<tool::particles_ecs::ParticleWorld>(kFxEcsWorldBudget);
#if defined(TOOL_EDITOR_GPU)
  if (apiActive != 0 && gpuDev && gpuDev->supportsCompute()) {
    if (!fxEcsGpu) fxEcsGpu = std::make_unique<tool::particles_ecs::GpuBackend>(*gpuDev);
    if (fxEcsGpu && fxEcsGpu->ready()) {
      fxEcsWorld->setBackend(fxEcsGpu.get());
      return;
    }
  }
  fxEcsWorld->setBackend(&tool::particles_ecs::cpuBackend());
#endif
}

std::size_t Editor::fxRuntimeAlive(const FxRuntime& rt) const {
  if (rt.usingEcs && fxEcsWorld) {
    if (const auto* ec = fxEcsWorld->get(rt.ecsHandle)) return ec->pool.alive();
    return 0;
  }
  if (rt.fluidSim) return rt.fluidSim->alive();   // fluido: as particulas vivas da simulacao SPH
  if (rt.ribbon.alive()) return rt.ribbon.count();
  return rt.sys ? rt.sys->alive() : 0;
}

void Editor::attachView(ViewTex& t, int slot) {
  tool::rhi::TextureId img = lastGpuViewTex;
  const bool copy = severalViews();
  if (copy) {
    img = gpuDev->copyTexture(lastGpuViewTex, viewCopy_[slot]);
    if (img.isNull()) { viewCopyFailed_ = true; viewCopyRetryFrame_ = prof.frameIndex + 60; return; }
    viewCopyFailed_ = false;
    viewCopy_[slot] = img;
  } else {
    gpuOutOwner = &t;
  }
  t.attachGpu(img, viewOutW, viewOutH);
  t.ownImage = copy;
  t.viewSerial = viewsDirtySerial_;
}

const char* Editor::zeroCopyBlocker(int vi) const {
  if (!uiGpuActive) return "UI is not on the GPU device";
  if (apiActive == 0) return "Software (CPU) renderer";
  if (softScaling()) return "software upscaling/AA";
  if (renderViewHasCpuPost_) return "post-processing runs on the CPU (GPU post-fx unavailable or TOOL post-fx CPU flag)";
  if (needViewPixels) return "bench needs CPU pixels";
  if (severalViews() && active3dViews < 0) return "several views and no on-screen view count";
  if (severalViews() && viewCopyFailed_ && prof.frameIndex < viewCopyRetryFrame_) return "GPU copy of the view failed (retrying)";
  if (skyActive() && !skyOnGpu_[vi]) return "skybox images are drawn by the CPU";
  if (devFlags().dump) return "dump flag";
  return nullptr;
}

void Editor::waitRtBvhAsync() {
  if (rtBvhFuture_.valid()) rtBvhFuture_.wait();
  rtBvhInFlight_ = false;
  rtBvhInFlightSig_ = 0;
}

void Editor::shutdownGpu() {
  waitRtBvhAsync();
  if (uiHook && uiGpuActive) { uiHook(UiPhase::DetachGpu); uiGpuActive = false; }   // o backend de UI usa o dispositivo: sai antes
  lastGpuViewTex = {};
  for (auto& c : viewCopy_) c = {};   // morrem com o dispositivo
  viewCopyFailed_ = false;
  gpuOutOwner = nullptr;
  if (glCtx && gpuWin) SDL_GL_MakeCurrent(gpuWin, glCtx);   // o OpenGL precisa do contexto ativo para liberar recursos
  gpu.setEntityManager(nullptr);
  emFailed_ = false;
  gpuMotionKeyValid_ = false; gpuMotionBuildFailed_ = false;
  gpu.shutdown();   // libera recursos antes do dispositivo
  lpGpuSentSig_ = 0;
  lpEmSentSig_ = 0;
  lpEmSentValid_ = false;
  rt2SentSig_ = 0; rt2EmDirty_ = true;   // dispositivo novo: a BVH de dois niveis e os emissores sobem de novo
  rtLastFlat_ = LightPrism::Rt::FlatBvh{};
  rtLastLeafMats_.clear();
  rtLastFlatValid_ = false;
  lightRig.releaseGpu();   // solta os buffers Diligent do LightingSystem antes de destruir o dispositivo
  fsrSupport.release();    // o contexto FFX usa o VkDevice: cai antes do dispositivo
  fxEcsReleaseGpu();       // baixa estado e solta buffers de compute de particulas ECS antes de destruir o dispositivo
  gpuDev.reset();
  if (glCtx) { SDL_GL_DestroyContext(glCtx); glCtx = nullptr; }
  if (gpuWin) { SDL_DestroyWindow(gpuWin); gpuWin = nullptr; }
  apiActive = 0;
  for (int i = 0; i < 2; ++i) {
    gpuPixels[i].clear();
    gpuPixW[i] = gpuPixH[i] = 0;
  }
  shadowSigs.invalidateGpu();
  gpuBadFrames = 0;
}

void Editor::fallbackToCpu(const std::string& reason) {
  if (gpuDev && gpuDev->isLost()) return;   // nao e falha do renderizador: applyPendingApi recria o dispositivo
  tool::logWarn("TOOL-W212 " + reason);   // sem isto a queda de FPS aparecia sem explicacao no log
  gpuBadFrames = 0;
  if (uiGpuActive) {
    // Com UI no Diligent ativa, evita destruir uiGpu no meio da gravacao do quadro; aplica no inicio do proximo quadro.
    fallbackReason_ = reason;   // com motivo, a troca e automatica: applyApi nao mexe na escolha gravada
    apiPending = 0;
    apiPendingFrames = 1;
    apiStatus = reason;
    return;
  }
  fallbackReason_ = reason;
  applyApi(0);
}

void Editor::beginRenderStatsFrame() {
  probeStepDone_ = false;   // libera um passo de captura de sonda neste quadro
  renderFrameStats.beginFrame();
  if (gpuDev) gpuDev->beginFrame();
}

void Editor::requestApi(int choice) {
  apiRequested = choice;
  apiByUser = true;
  if (choice == apiChoice && apiPending < 0) return;   // ja e essa a API: nada a fazer
  apiPending = choice;
  apiPendingFrames = 0;
  apiStatus = std::string("Switching to ") + apiName(choice) + "...";
}

bool Editor::recoverLostDevice() {
  if (!gpuDev || !gpuDev->isLost()) return false;
  const auto now = std::chrono::steady_clock::now();
  const double since = lastDeviceLoss_.time_since_epoch().count() == 0 ? -1.0 : std::chrono::duration<double>(now - lastDeviceLoss_).count();
  lastDeviceLoss_ = now;
  const int requested = fallbackReason_.empty() ? apiPending : -1;   // fallbackReason_ preenchido = troca automatica, nao do usuario
  const int target = editor::apiAfterDeviceLoss(apiActive, requested, since);
  apiPending = -1; apiPendingFrames = 0;
  if (target == 0 && requested != 0) fallbackReason_ = "Software (CPU) - the graphics driver reset twice in a row (see Console)";
  tool::logWarn(std::string("Graphics device lost: recreating on ") + apiName(target));
  applyApi(target);
  return true;
}

void Editor::applyPendingApi() {
  if (recoverLostDevice()) return;
  if (apiPending < 0) return;
  if (apiPendingFrames++ < 1) return;
  const int c = apiPending;
  apiPending = -1;
  apiPendingFrames = 0;
  applyApi(c);
}

tool::Entity Editor::entityManager() {
  tool::Entity found{};
  scene.world().eachRead<EntityManagerTag>([&](tool::Entity e, const EntityManagerTag&) { if (!scene.world().alive(found)) found = e; });
  return found;
}

tool::Entity Editor::ensureEntityManager() {
  tool::World& w = scene.world();
  tool::Entity em = entityManager();
  if (!w.alive(em)) {
    em = make("Entity Manager");
    w.add<EntityManagerTag>(em, EntityManagerTag{});
  }
  std::vector<tool::Entity> extra;   // copias da marca (cena editada a mao): so o primeiro vale
  w.eachRead<EntityManagerTag>([&](tool::Entity e, const EntityManagerTag&) { if (e != em) extra.push_back(e); });
  for (tool::Entity e : extra) w.remove<EntityManagerTag>(e);
  linkEntityManagerScript(project, w, em);
  return em;
}

} // namespace editor
