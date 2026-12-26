// Animator e Rig do Play: arquivos .toolanim e .toolrig, instancias dos objetos da cena e dos criados com o jogo andando.
// O avanco por quadro (tickAnimators, tickRigs) fica em editor_state.hpp e pula quem esta desativado.
#include "editor_hier.hpp"
#include "editor_state.hpp"

namespace editor {
namespace {
void warnFile(const std::string& rel, const char* what) {
  tool::debug().report("TOOL-W173", tool::Severity::Warning, std::string(what) + " ignorado: '" + rel + "' nao existe ou nao pode ser lido");
}
}  // namespace

std::shared_ptr<const tool::anim::Graph> Editor::animGraph(const std::string& rel) {
  if (rel.empty()) return nullptr;
  if (const auto it = animGraphs_.find(rel); it != animGraphs_.end()) return it->second;
  std::shared_ptr<const tool::anim::Graph> g;
  std::string text;
  if (readTextFile(project.resolve(rel), text)) if (auto parsed = tool::anim::fromText(text)) g = std::make_shared<const tool::anim::Graph>(std::move(*parsed));
  if (!g) warnFile(rel, "Animator");
  return animGraphs_.emplace(rel, std::move(g)).first->second;
}

std::shared_ptr<const tool::anim::Rig> Editor::rigFile(const std::string& rel) {
  if (rel.empty()) return nullptr;
  if (const auto it = rigFiles_.find(rel); it != rigFiles_.end()) return it->second;
  std::shared_ptr<const tool::anim::Rig> r;
  std::string text;
  if (readTextFile(project.resolve(rel), text)) if (auto parsed = tool::anim::rigFromText(text)) r = std::make_shared<const tool::anim::Rig>(std::move(*parsed));
  if (!r) warnFile(rel, "Rig");
  return rigFiles_.emplace(rel, std::move(r)).first->second;
}

// O objeto desativado entra tambem: quando alguem o ativar, ele anima.
void Editor::startAnimators() {
  animGraphs_.clear(); animInsts_.clear();   // le o arquivo de novo: o usuario pode ter editado antes do Play
  scene.world().eachRead<AnimatorComp>([&](tool::Entity e, const AnimatorComp& a) {
    if (a.enabled) if (auto g = animGraph(a.graph)) animInsts_.push_back(animplay::makeInst(e, a, std::move(g)));
  });
  pauseLooseAnimators(*this);
}

void Editor::startRigs() {
  rigFiles_.clear(); rigInsts_.clear();
  std::vector<tool::Entity> todo;
  scene.world().eachRead<RigComp>([&](tool::Entity e, const RigComp& r) { if (r.enabled) todo.push_back(e); });
  for (tool::Entity e : todo) addRig(e);
  tickRigs();
}

// A malha original e copiada antes de o meshOf ser desviado.
void Editor::addRig(tool::Entity e) {
  MeshRenderer* mr = scene.world().get<MeshRenderer>(e);   // nao-const: sobe a epoca e o em_sync reavalia (objeto vai para o caminho de CPU)
  const tool::Mesh* base = mr ? meshOf(*mr) : nullptr;
  const RigComp* rc = std::as_const(scene.world()).get<RigComp>(e);
  auto in = base && rc ? rigplay::makeInst(e, rigFile(rc->rig), *base) : nullptr;
  if (!in) {
    if (rc && rc->rig[0]) statusLine = std::string("Rig skipped (missing file or vertex count differs from mesh): ") + rc->rig;
    return;
  }
  in->mr = mr;
  rigInsts_.push_back(std::move(in));
}

void Editor::joinAnimation(tool::Entity copy) {
  std::vector<tool::Entity> tree;
  collectSubtree(copy, tree);
  const tool::World& w = scene.world();
  for (tool::Entity e : tree) {
    if (const AnimatorComp* a = w.get<AnimatorComp>(e); a && a->enabled)
      if (auto g = animGraph(a->graph)) animInsts_.push_back(animplay::makeInst(e, *a, std::move(g)));
    if (const RigComp* r = w.get<RigComp>(e); r && r->enabled) addRig(e);
  }
}

}  // namespace editor
