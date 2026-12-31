// Contas da hierarquia usadas por editor_hier.cpp (processo 114, parte A).
#include "hier_fast_ops.hpp"

#include <algorithm>

namespace editor {
namespace {

const WorldMatSlot* cachedSlot(const Editor& ed, tool::Entity e) {
  if (e.index >= ed.renderWorldMatCache_.size()) return nullptr;
  const WorldMatSlot& s = ed.renderWorldMatCache_[e.index];
  return s.stamp == ed.renderWorldMatStamp_ && s.gen == static_cast<std::uint32_t>(e.generation) ? &s : nullptr;
}

}  // namespace

tool::Mat4 incrementalWorldMat(Editor& ed, tool::Entity e, const Transform& t) {
  const tool::World& w = ed.scene.world();
  const tool::Entity parent = ed.parentOf(e);
  if (!w.alive(parent)) return worldMatrix(t);
  const WorldMatSlot* ps = cachedSlot(ed, parent);
  // O pai pode mudar depois neste mesmo passo: ele empurra os filhos de novo, entao o valor final fica certo.
  if (ps && ed.wmLocal_.enabled) return ps->m * ed.wmLocal_.of(e.index, static_cast<std::uint32_t>(e.generation), t);
  if (ps && !w.alive(ed.parentOf(parent))) return ps->m * worldMatrix(t);
  return ed.worldMatWalk(e);
}

tool::Mat4 filledWorldMat(Editor& ed, tool::Entity e) {
  constexpr int kMaxDepth = 32;   // mesmo corte de worldMatWalk
  if (!ed.wmLocal_.enabled) return ed.worldMatWalk(e);
  const tool::World& w = ed.scene.world();
  tool::Entity chain[kMaxDepth];
  int n = 0;
  const WorldMatSlot* top = nullptr;
  for (tool::Entity cur = e; w.alive(cur); cur = ed.parentOf(cur)) {
    if ((top = cachedSlot(ed, cur)) != nullptr) break;
    // Ciclo, cadeia longa, pai dormente ou sem Transform: caso raro, vai pelo caminho de sempre.
    if (n == kMaxDepth || w.dormantAt(cur.index) || !w.hasByIndex<Transform>(cur.index)) return ed.worldMatWalk(e);
    chain[n++] = cur;
  }
  tool::Mat4 m;
  bool first = true;
  if (top) { m = top->m; first = false; }
  while (n > 0) {
    const tool::Entity cur = chain[--n];
    const tool::Mat4 local = worldMatrix(*w.getByIndex<Transform>(cur.index));
    m = first ? local : m * local;
    first = false;
    ed.renderWorldMatCache_[cur.index] = WorldMatSlot{m, static_cast<std::uint32_t>(cur.generation), ed.renderWorldMatStamp_};
  }
  return m;
}

std::size_t incrementalBudget(const Editor& ed, std::size_t transforms) {
  // Com a matriz local pronta cada filho custa uma multiplicacao: compensa seguir em vez de refazer a cena.
  if (ed.wmLocal_.enabled) return std::max<std::size_t>(8192, transforms * 2);
  return std::max<std::size_t>(8192, transforms / 4);
}

}  // namespace editor
