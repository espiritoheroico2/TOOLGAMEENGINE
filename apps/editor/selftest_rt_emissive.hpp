// Autoteste: no GI por DXR, um objeto que se move nao faz a engine varrer a cena atras de quem emite luz (o FPS caia com 10 mil objetos).
#pragma once
#include "editor_state.hpp"

#include <cstdio>

namespace editor {

template <class Check>
void selfTestRtEmissive(Editor& ed, const Check& check) {
#if TOOL_EDITOR_GPU
  if (!ed.gpuDev || !ed.gpuDev->supportsRayTracing() || !ed.gpu.rtReflectionsReady()) { check(true, "RT emissores: pulado, esta API nao tem DXR"); return; }
  const tool::LightingSettings saved = ed.sceneInfo.render.lighting;
  tool::LightingSettings& ls = ed.sceneInfo.render.lighting;
  ls.probeGi = false; ls.rayTracing = true; ls.rtGi = true; ls.rtBackend = 2;
  const tool::Entity lamp = ed.makeMesh("RtLampada", 0, 0.f, 1.f, 0.f), mover = ed.makeMesh("RtMovel", 0, 2.f, 1.f, 0.f);
  const auto glow = [&](tool::Entity e, float k) { MeshRenderer* m = ed.scene.world().get<MeshRenderer>(e); m->emissionOn = k > 0.f; m->emissiveIntensity = k; };
  glow(lamp, 4.f);
  tool::Camera cam; cam.eye = {3.f, 2.5f, 4.5f}; cam.target = {0.f, 0.5f, 0.f};
  const auto frame = [&] { (void)ed.renderView(cam, 64, 64, Zone::GameRender, nullptr); };
  const auto has = [&](tool::Entity e) { for (const tool::Entity i : ed.rtEmissive_.items) if (i == e) return true; return false; };
  frame(); frame();
  const std::uint64_t scans = ed.rtEmissive_.scans, sent = ed.lpEmSentSig_;
  check(ed.rtEmissive_.valid && has(lamp) && !has(mover), "RT emissores: a lista tem a lampada e nao tem o objeto comum");
  ed.scene.world().get<Transform>(mover)->pos[0] += 1.f; frame();
  check(ed.rtEmissive_.scans == scans && ed.lpEmSentSig_ == sent, "RT emissores: mover um objeto comum nao varre a cena nem reenvia a luz");
  ed.scene.world().get<Transform>(lamp)->pos[0] += 1.f; frame();
  check(ed.rtEmissive_.scans == scans && ed.lpEmSentSig_ != sent, "RT emissores: mover a lampada reenvia a luz sem varrer a cena");
  glow(mover, 2.f); frame();
  check(has(mover), "RT emissores: um objeto que passa a brilhar entra na lista");
  glow(lamp, 0.f); frame();
  check(!has(lamp), "RT emissores: a lampada apagada sai da lista");
  // Material de Shader Graph: o brilho muda com o tempo sem subir versao nenhuma, entao fica na lista mesmo apagado.
  material_asset::MaterialAsset graphMat; graphMat.name = "SelfTestRtGraph"; graphMat.shaderGraph = "SelfTestRtGraph.tshader";
  std::string err;
  const bool saved2 = material_asset::save(ed.project.root.string(), graphMat, err);
  ed.materials.invalidate();
  ed.scene.world().get<MeshRenderer>(lamp)->setMaterialName("SelfTestRtGraph"); frame();
  check(saved2 && has(lamp), "RT emissores: objeto com Shader Graph fica na lista mesmo apagado");
  ed.destroy(lamp); ed.destroy(mover);
  ls = saved;
#else
  (void)ed; (void)check;
#endif
}

}  // namespace editor
