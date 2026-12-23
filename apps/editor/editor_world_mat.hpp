// editor_world_mat.hpp - matrizes de mundo por objeto. Ficam inline porque o laco do quadro (renderScene, sincronizacao do
// Entity Manager) chama uma vez por objeto. Incluido SO no fim de editor_state.hpp (precisa do Editor completo).
#pragma once

namespace editor {

inline tool::Entity Editor::parentOf(tool::Entity e) {
  const auto* p = std::as_const(scene.world()).get<Parent>(e);   // leitura: nao sobe a versao do componente
  return p && scene.world().alive(p->e) && p->e != e ? p->e : tool::Entity{};
}

// Matriz de mundo SEM cache: sobe ate a raiz multiplicando (world = P_n * ... * P_1 * local; ciclos cortados em 32 niveis).
inline tool::Mat4 Editor::worldMatWalk(tool::Entity e) {
  auto& w = scene.world();
  tool::Mat4 m; bool first = true; tool::Entity cur = e;
  for (int depth = 0; depth < 32 && w.alive(cur); ++depth) {
    const Transform* t = std::as_const(w).get<Transform>(cur);   // leitura: nao sobe a versao
    if (t) { m = first ? worldMatrix(*t) : worldMatrix(*t) * m; first = false; }
    cur = parentOf(cur);
    if (!w.alive(cur)) break;
  }
  return m;
}

// Com o cache ativo (durante renderScene) esta funcao e SOMENTE LEITURA: acerto devolve a matriz pre-calculada em
// beginWorldMatFrame (todos os niveis); erro (entidade criada depois, sem Transform, adormecida) calcula sem gravar.
// Nada de resize/escrita aqui: seguro para chamar de varias threads enquanto beginWorldMatFrame nao roda.
// Matriz usada so para DESENHAR a malha: aplica o ajuste de pivo/eixos do objeto (MeshImportFix) por cima da matriz de mundo.
// A hierarquia, a selecao e o gizmo seguem usando worldMat(), entao o ajuste nao muda os filhos nem o ponto do gizmo.
inline tool::Mat4 Editor::drawMat(tool::Entity e) {
  const tool::Mat4 w = worldMat(e);
  const auto* fx = std::as_const(scene.world()).get<MeshImportFix>(e);   // leitura: o get mutavel subiria a versao a cada quadro
  return fx ? w * importFixMatrix(*fx) : w;
}

inline tool::Mat4 Editor::worldMat(tool::Entity e) {
  if (renderWorldMatCacheActive_) {
    const std::size_t slotIdx = static_cast<std::size_t>(e.index);
    if (slotIdx < renderWorldMatCache_.size()) {
      const WorldMatSlot& s = renderWorldMatCache_[slotIdx];
      if (s.stamp == renderWorldMatStamp_ && s.gen == static_cast<std::uint32_t>(e.generation)) return s.m;
    }
    worldMatMisses_.fetch_add(1, std::memory_order_relaxed);   // falha de cache: o bench mostra quantas por quadro (nao esconde custo)
    return worldMatWalk(e);
  }

  auto& w = scene.world();
  tool::Mat4 m; bool first = true; tool::Entity cur = e;
  // sobe ate a raiz multiplicando: world = P_n * ... * P_1 * local
  for (int depth = 0; depth < 32 && w.alive(cur); ++depth) {
    const Transform* t = std::as_const(w).get<Transform>(cur);
    if (t) { m = first ? worldMatrix(*t) : worldMatrix(*t) * m; first = false; }
    cur = parentOf(cur);
    if (!w.alive(cur)) break;
  }
  return m;
}

inline tool::Vec3 Editor::worldPos(tool::Entity e) {
  if (!scene.world().has<Parent>(e)) { const Transform* t = std::as_const(scene.world()).get<Transform>(e); return t ? tool::Vec3{t->pos[0], t->pos[1], t->pos[2]} : tool::Vec3{}; }
  const tool::Mat4 m = worldMat(e); return {m.m[3][0], m.m[3][1], m.m[3][2]};
}

} // namespace editor
