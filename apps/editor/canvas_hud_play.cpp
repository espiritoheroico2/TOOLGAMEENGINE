// Reticulas do Canvas durante o Play: movimento da camera de cada jogador e os pedidos dos scripts.
#include "canvas_hud_play.hpp"

#include "canvas_hud.hpp"
#include "editor_state.hpp"

namespace editor::canvas_hud_play {

namespace {

bool isReticle(const UiElem& it) { return it.kind == static_cast<int>(UiKind::Reticle); }

// Camera do Canvas: a escolhida pelo nome, ou a do jogador 1 quando o Canvas aparece para todos.
tool::Entity cameraOf(Editor& ed, const CanvasComp& cv, const std::vector<tool::Entity>& cams) {
  if (!cv.camera[0]) return cams.empty() ? tool::Entity{} : cams.front();
  for (const tool::Entity e : cams) {
    const auto* n = std::as_const(ed.scene.world()).get<Name>(e);
    if (n && n->text == cv.camera) return e;
  }
  return tool::Entity{};
}

}  // namespace

void step(Editor& ed, const std::vector<tool::Entity>& cams, float dt) {
  tool::World& w = ed.scene.world();
  w.each<CanvasComp>([&](tool::Entity e, CanvasComp& cv) {
    if (!cv.visible || w.has<Inactive>(e)) return;
    const auto used = cv.items.begin() + std::clamp(cv.count, 0, kMaxUi);
    if (std::none_of(cv.items.begin(), used, isReticle)) return;
    const tool::Entity cam = cameraOf(ed, cv, cams);
    const auto* lens = w.alive(cam) ? std::as_const(w).get<CameraComp>(cam) : nullptr;
    if (!lens) return;
    const tool::Vec3 p = ed.cameraFor(cam).eye;
    const float at[3] = {p.x, p.y, p.z};
    for (auto it = cv.items.begin(); it != used; ++it) if (isReticle(*it)) canvas_hud::stepReticle(*it, at, lens->zoom > 1.05f, dt);
  });
}

bool command(Editor& ed, const std::string& canvas, const std::string& element, int op, float value) {
  const tool::Entity e = ed.findByName(canvas);
  CanvasComp* c = ed.scene.world().alive(e) ? ed.scene.world().get<CanvasComp>(e) : nullptr;
  if (!c) return false;
  for (int i = 0; i < c->count; ++i) {
    UiElem& it = c->items[i];
    if (!isReticle(it) || (element != it.name && element != it.id)) continue;
    if (op == 0) ToolEngine::SpriteUi::Elements::FireReticle(it.reticle);
    else it.reticleAim = value > 0.f;
    return true;
  }
  return false;
}

}  // namespace editor::canvas_hud_play
