// Arrumacao da Hierarchy: o objeto "Canvas Group" e "Organize objects" (camadas prontas). So mexe em nomes, pais de
// Canvas e camadas: posicao e fisica dos objetos ficam como estao.
#include "editor_state.hpp"
#include "lock_state.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace editor {
namespace {

constexpr const char* kCanvasGroup = "Canvas Group";

std::vector<tool::Entity> rootCanvases(Editor& ed) {
  std::vector<tool::Entity> out;
  std::as_const(ed.scene.world()).eachRead<CanvasComp>([&](tool::Entity e, const CanvasComp&) {
    if (!ed.scene.world().alive(ed.parentOf(e))) out.push_back(e);
  });
  return out;
}

tool::Entity canvasGroup(Editor& ed) {
  const tool::World& w = std::as_const(ed.scene.world());
  tool::Entity out{};
  w.eachRead<Name>([&](tool::Entity e, const Name& n) {
    if (!w.alive(out) && std::strcmp(n.text, kCanvasGroup) == 0 && !w.has<CanvasComp>(e)) out = e;
  });
  return out;
}

// Camada pronta de um objeto raiz; os filhos seguem a raiz.
const char* layerFor(const tool::World& w, tool::Entity e, tool::Entity group) {
  if (e == group || w.has<CanvasComp>(e)) return "Hud";
  if (w.has<ParticleFxComp>(e)) return "Efx";
  if (w.has<RagdollComp>(e) || w.has<AnimatorComp>(e) || (w.has<ScriptComp>(e) && w.has<PhysicsComp>(e))) return "Characters";
  return "Environment";
}

}  // namespace

void Editor::groupCanvases() {
  const std::vector<tool::Entity> loose = rootCanvases(*this);
  tool::Entity group = canvasGroup(*this);
  tool::World& w = scene.world();
  if (loose.empty() || (loose.size() < 2 && !w.alive(group))) return;
  if (!w.alive(group)) group = make(kCanvasGroup);
  for (const tool::Entity e : loose) if (!isLocked(w, e)) setParent(e, group, true);
}

tool::Entity Editor::makeCanvas() {
  const tool::Entity e = ObjectFactory::makeCanvas(scene);
  if (!playing) groupCanvases();
  return e;
}

int Editor::organizeObjects(std::string& err) {
  groupCanvases();
  tool::World& w = scene.world();
  const tool::Entity group = canvasGroup(*this), keeper = ensureEntityManager();
  std::vector<tool::Entity> roots;
  w.eachAlive([&](tool::Entity e) {
    if (!(e == keeper) && !w.alive(parentOf(e)) && !isLocked(w, e)) roots.push_back(e);
  });
  int moved = 0;
  for (const tool::Entity root : roots) {
    const char* name = layerFor(w, root, group);
    std::uint32_t id = 0;
    if (!scene_layers::resolve(w, name, id) && (id = scene_layers::create(w, keeper, name, err)) == 0) return moved;
    std::vector<tool::Entity> sub;
    collectSubtree(root, sub);
    for (const tool::Entity e : sub) {
      if (scene_layers::layerOf(w, e) != 0u) continue;   // ja tem camada: quem escolheu foi o usuario
      if (!scene_layers::assign(w, e, id, err)) return moved;
      ++moved;
    }
  }
  return moved;
}

}  // namespace editor
