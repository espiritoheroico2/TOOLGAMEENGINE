// Corpos de editor_state.hpp: imagem de uma vista (Scene, Game, Mesh).
#include "editor_state.hpp"

namespace editor {

void Editor::setEntityRenderLayer(tool::Entity e, std::uint32_t layerId) {
  tool::World& w = scene.world();
  if (!w.alive(e)) return;
  if (!projSettings.renderLayers.findById(layerId)) layerId = kDefaultRenderLayerId;
  std::vector<tool::Entity> sub;
  collectSubtree(e, sub);
  for (tool::Entity t : sub) {
    if (auto* rl = w.get<RenderLayerComp>(t)) rl->layerId = layerId;
    else w.add<RenderLayerComp>(t, RenderLayerComp{layerId});
  }
}

void Editor::sanitizeDeletedRenderLayers() {
  scene.world().each<RenderLayerComp>([&](tool::Entity, RenderLayerComp& rl) {
    if (!projSettings.renderLayers.findById(rl.layerId)) rl.layerId = kDefaultRenderLayerId;
  });
}

const tool::u8* Editor::renderView(const tool::Camera& cam, int w, int h, Zone zone,
                           const tool::PostFx* fx, std::size_t gameGridSlot, std::uint64_t layerMask) {
  gpuOutOwner = nullptr;   // esta vista vai sobrescrever gpu.out_
  const std::uint64_t prevLayerMask = renderLayerMask_;
  renderLayerMask_ = layerMask;
  struct LayerMaskRestore { std::uint64_t& m; std::uint64_t prev; ~LayerMaskRestore() { m = prev; } } layerMaskGuard{renderLayerMask_, prevLayerMask};
  // Exposicao externa da sonda (EV): soma no pos-processamento desta vista. Copia local: o fx da cena nao muda.
  tool::PostFx probeFx;
  if (!meshStudioView && std::abs(probeExposureEv_) > 1e-4f) {
    if (fx) probeFx = *fx;
    probeFx.enabled = true;
    probeFx.exposure += probeExposureEv_;
    fx = &probeFx;
  }
  if (!probeBaking_ && !probeStepDone_) { probeStepDone_ = true; bakeAutoProbes(); captureProbeFace(); }   // um passo de captura por quadro, antes da vista
  const tool::u8* out = nullptr;
  const int vi = zone == Zone::GameRender ? 1 : 0;                       // vista: 0 = Scene, 1 = Game
  gpu.setRtViewActive(rtViewShouldTrace(vi));   // Scene e Game juntas: so a vista em foco traca raios
  tool::SoftRenderer& renderer = vi ? rendererGame : rendererScene;      // cada vista tem o seu renderizador CPU
  viewOutW = w; viewOutH = h;   // renderScene troca por fsrOutW/H se o FSR 1 entregou a imagem ampliada
  {
    ZoneTimer zt(prof, zone);
    pendingFx_ = (fx && fx->active()) ? fx : nullptr;
    gpuPostDone_ = false;
    // Sem GPU de pos-processamento (Software ou shader ausente), o zero-copy fica desligado: a CPU precisa da imagem.
    renderViewHasCpuPost_ = pendingFx_ && !gpuPostPossible();
    viewStale_ = false;
    viewSerial = ++viewSerialNext_;
    out = renderScene(cam, w, h, vi, gameGridSlot);
    renderViewHasCpuPost_ = false;
    pendingFx_ = nullptr;
  }
  if (viewStale_) return out;   // mesmos pixels do quadro anterior: ceu e pos da CPU ja estao neles (aplicar de novo somaria o efeito)
  // Tamanho real do buffer devolvido (o FSR 1 amplia na GPU antes da leitura).
  const int ow = viewOutW, oh = viewOutH;
  // Imagem que veio da GPU com o skybox ja desenhado la: nada a fazer na CPU.
  const bool skyDoneOnGpu = apiActive != 0 && out == gpuPixels[vi].data() && skyOnGpu_[vi];
  if (out && skyActive() && !cam.ortho && !skyDoneOnGpu) { // skybox de imagens (CPU): preenche so o fundo (alfa 0), antes do pos-processamento
    ZoneTimer zt(prof, Zone::Sky);
    tool::u8* px = (apiActive != 0 && out == gpuPixels[vi].data()) ? gpuPixels[vi].data() : renderer.pixelsMutable();
    SkyTextures skyTex{};
    for (size_t i = 0; i < 6; ++i) if (sceneInfo.sky.face[i][0]) skyTex[i] = lib.texture(sceneInfo.sky.face[i]); // cache no AssetLib
    applySkybox(px, ow, oh, cam, sceneInfo.sky, skyTex);
    out = px;
  }
  // Bloom da CPU (o da GPU roda dentro do GpuRenderer, em end()). Depois do ceu e antes do pos-processamento.
  if (out && sceneInfo.render.lighting.bloom && !cam.ortho && !(apiActive != 0 && out == gpuPixels[vi].data())) {   // camera 2D: sem bloom
    ZoneTimer zt(prof, Zone::PostFx);
    const tool::LightingSettings& L = sceneInfo.render.lighting;
    tool::u8* px = renderer.pixelsMutable();
    tool::applyGlowRgba8(px, static_cast<unsigned>(w), static_cast<unsigned>(h), renderer.glowLinear(), L.bloomStrength); // so o que emite brilha
    out = px;
  }
  if (out && fx && fx->active() && !(gpuPostDone_ && apiActive != 0 && out == gpuPixels[vi].data())) {
    ZoneTimer zt(prof, Zone::PostFx);
    tool::u8* px = (apiActive != 0 && out == gpuPixels[vi].data()) ? gpuPixels[vi].data() : renderer.pixelsMutable();
    tool::applyPostFx(px, ow, oh, *fx);
    out = px;
  }
  return out;
}

} // namespace editor
