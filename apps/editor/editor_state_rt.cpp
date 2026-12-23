// Corpos de editor_state.hpp: assinatura da geometria do ray tracing.
#include "editor_state.hpp"

namespace editor {

std::uint64_t Editor::rtSignature(bool full) {
  const tool::World& cw = std::as_const(scene.world());
  const std::uint64_t isoKey = renderIsolated_ ? ((static_cast<std::uint64_t>(isolatedRoot.index) << 32) | isolatedRoot.generation) + 1u : 0u;
  auto makeKey = [&] {
    return std::array<std::uint64_t, 17>{cw.structuralEpoch(), cw.epochOf<Transform>(), cw.epochOf<Parent>(), cw.epochOf<MeshRenderer>(), cw.epochOf<Inactive>(),
                                         cw.epochOf<RenderLayerComp>(), cw.epochOf<MeshImportFix>(), cw.epochOf<MeshSlotsComp>(), lib.serial(), materials.serial(),
                                         lib.meshCount(), sceneInfo.render.lighting.rtLayerMask, isoKey, renderLayerMask_,
                                         (meshPreviewOn ? static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(meshPreviewFor)) : 0u) ^
                                         (polyLiveOn ? static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(polyLiveFor)) * 3u + 1u : 0u), sceneLoads,
                                         projSettings.renderLayers.reflectionSignature()};   // camada apagada/recriada muda hiddenInView/entityRenderLayer
  };
  if (rtSigCache_.valid && rtSigCache_.key == makeKey()) {
    // Malha editada no lugar (revision++) nao mexe em componente: confere so as malhas distintas usadas (poucas), nao as instancias.
    bool same = true;
    // Confere mesmo com meshesValid falso: um movimento zera o flag mas nao troca as malhas (isso muda a chave), e sem a conferencia
    // a edicao de malha depois de qualquer movimento nunca chegava ao RT.
    if (!rtSigCache_.meshes.empty()) for (const RtSigMesh& s : rtSigCache_.meshes) if (s.m->revision != s.revision || s.m->pos.size() != s.pos || s.m->idx.size() != s.idx) { same = false; break; }
    // Sem lista de malhas (a coleta ainda nao rodou) a chave basta: a coleta le as malhas no estado atual.
    if (same && (rtSigCache_.meshesValid || !full)) return rtSigCache_.sig;
  }
  if (!full) {
    // Mudou: a cena JA se sabe diferente, entao nao varre as instancias (17 ms com 100 mil): so um valor novo. Mudanca sem efeito
    // real (versao subiu sem alterar valor) custa um Refit a mais, nunca um resultado velho.
    std::uint64_t hs = 1469598103934665603ull;
    for (const std::uint64_t k : makeKey()) { hs ^= k; hs *= 1099511628211ull; }
    hs ^= ++rtSigCache_.changes; hs *= 1099511628211ull;
    rtSigCache_.key = makeKey(); rtSigCache_.sig = hs; rtSigCache_.valid = true; rtSigCache_.meshesValid = false;
    return hs;
  }
  ++rtSigFullHashes;
  rtSigCache_.meshes.clear();
  const tool::Mesh* lastMesh = nullptr;
  std::unordered_set<const tool::Mesh*> seen;
  std::uint64_t hs = 1469598103934665603ull;
  auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
  auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
  const std::uint64_t rtMask = sceneInfo.render.lighting.rtLayerMask;
  mixu(rtMask);
  scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
    if ((cw.has<Inactive>(e) || hiddenInView(e))) return;
    const auto* rl = cw.get<RenderLayerComp>(e);   // const: o get mutavel subiria a versao a cada chamada e anularia o cache
    const std::uint32_t lid = rl ? std::min<std::uint32_t>(rl->layerId, 63u) : 0u;
    if ((rtMask & (1ull << lid)) == 0ull) return;
    const tool::Mesh* m = meshOf(mr); if (!m) return;
    if (m != lastMesh) {
      lastMesh = m;
      if (seen.insert(m).second) rtSigCache_.meshes.push_back({m, m->revision, m->pos.size(), m->idx.size()});
    }
    mixu(e.index); mixu(e.generation); mixu(reinterpret_cast<std::uintptr_t>(m));
    mixu(m->revision); mixu(m->pos.size()); mixu(m->idx.size());
    const tool::Mat4 wm = drawMat(e);   // a coleta usa drawMat: pivo/eixos editados precisam invalidar a BVH
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixf(wm.m[c][r]);
    // Cor, emissao e material tambem entram: o RT le a cor base de cada triangulo.
    for (int c = 0; c < 3; ++c) { mixf(mr.color[c]); mixf(mr.emissive[c]); }
    mixf(mr.roughness); mixf(mr.metallic); mixu(static_cast<std::uint64_t>(mr.shaderMode));
  });
  // A chave e amostrada DEPOIS da varredura: se algum get mutavel subiu uma versao la dentro, o proximo quadro ve a versao nova.
  rtSigCache_.key = makeKey();
  rtSigCache_.sig = hs; rtSigCache_.valid = true; rtSigCache_.meshesValid = true;
  return hs;
}

} // namespace editor
