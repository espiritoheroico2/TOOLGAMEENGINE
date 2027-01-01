// Fabrica de objetos da cena (Passo 1b do Processo 017): criacao, copia e script de objetos.
#include "editor_state.hpp"
#include "copy_links.hpp"

#include <utility>

namespace editor {

tool::Entity ObjectFactory::make(tool::Scene& scene, const char* name, bool withTransform) {
  tool::World& w = scene.world();
  tool::Entity e = w.create();
  Name n;
  const std::string finalName = uniqueEntityName(w, name ? name : "Object");
  std::snprintf(n.text, sizeof n.text, "%s", finalName.c_str());
  w.add<Name>(e, n);
  w.add<RenderLayerComp>(e, RenderLayerComp{kDefaultRenderLayerId});
  scene_layers::born(w, e);
  if (withTransform) w.add<Transform>(e);
  return e;
}

void ObjectFactory::attachScript(tool::Scene& scene, const Project& project, tool::Entity e) {
  tool::World& w = scene.world();
  const std::string rel = createScriptFile(project, w.get<Name>(e)->text);
  if (rel.empty()) {
    tool::logWarn("Could not create the script file for a new object.");
    return;
  }
  ScriptComp sc;
  ser::copyStr(sc.path, sizeof sc.path, rel);
  w.add<ScriptComp>(e, sc);
}

void ObjectFactory::cloneScript(tool::Scene& scene, const Project& project, tool::Entity c, const char* sourceName) {
  tool::World& w = scene.world();
  auto* sc = w.get<ScriptComp>(c);
  if (!sc) return;
  std::string text;
  const bool had = readScript(project, sc->path, text);
  const char* newName = w.get<Name>(c)->text;
  const std::string rel = createScriptFile(project, newName);
  sc->path[0] = 0;
  if (rel.empty()) return;
  // Se o script original era apenas o template padrao intocado, mantem o template gerado para o novo nome (PN-01).
  const bool isUntouchedTemplate = sourceName && text == scriptTemplate(sourceName);
  if (had && !isUntouchedTemplate) writeScript(project, rel, text);
  ser::copyStr(sc->path, sizeof sc->path, rel);
}

void ObjectFactory::releaseScript(tool::Scene& scene, const Project& project, tool::Entity e) {
  tool::World& w = scene.world();
  auto* sc = w.get<ScriptComp>(e);
  auto* n = w.get<Name>(e);
  if (!sc || !n || !sc->path[0]) return;
  bool shared = false;
  w.eachAlive([&](tool::Entity o) {   // inclui os dormentes: o arquivo deles nao pode ser apagado
    const ScriptComp* other = std::as_const(w).get<ScriptComp>(o);
    if (other && o != e && std::strcmp(other->path, sc->path) == 0) shared = true;
  });
  std::string text;
  if (!shared && readScript(project, sc->path, text) && text == scriptTemplate(n->text)) {
    std::error_code ec;
    fs::remove(project.resolve(sc->path), ec);
  }
}

tool::Entity ObjectFactory::makeMesh(tool::Scene& scene, const char* name, int shape, float x, float y, float z) {
  tool::Entity e = make(scene, name);
  auto* t = scene.world().get<Transform>(e);
  t->pos[0] = x; t->pos[1] = y; t->pos[2] = z;
  MeshRenderer m;
  m.shape = shape;
  scene.world().add<MeshRenderer>(e, m);
  return e;
}

tool::Entity ObjectFactory::makeSprite(tool::Scene& scene, const char* name, float x, float y, float z) {
  tool::Entity e = make(scene, name);
  auto* t = scene.world().get<Transform>(e);
  t->pos[0] = x; t->pos[1] = y; t->pos[2] = z;
  scene.world().add<SpriteRenderer>(e, SpriteRenderer{});
  syncSpriteMesh(scene.world(), e);
  return e;
}

tool::Entity ObjectFactory::makeCamera(tool::Scene& scene, bool principal) {
  tool::Entity e = make(scene, principal ? "Main Camera" : "Camera");
  auto* t = scene.world().get<Transform>(e);
  t->pos[1] = 2.5f; t->pos[2] = 7.f; t->rot[0] = -15.f;
  scene.world().add<CameraComp>(e);
  if (principal) {
    scene.world().addTag(e, scene.tag("Principal"));
    scene.world().get<CameraComp>(e)->soundEar = true;
  }
  tool::Entity ear = make(scene, "Audio Listener");
  scene.world().add<Parent>(ear, Parent{e});
  return e;
}

tool::Entity ObjectFactory::makeCamera2D(tool::Scene& scene) {
  tool::Entity e = makeCamera(scene, false);
  scene.world().get<CameraComp>(e)->ortho2D = true;
  if (auto* n = scene.world().get<Name>(e)) std::snprintf(n->text, sizeof n->text, "%s", "Camera 2D");
  return e;
}

tool::Entity ObjectFactory::makeCanvas(tool::Scene& scene) {
  tool::Entity e = make(scene, "Canvas");
  scene.world().add<CanvasComp>(e, FullCanvas());
  return e;
}

tool::Entity ObjectFactory::makeGlobalLight(tool::Scene& scene) {
  tool::Entity e = make(scene, "Global Light");
  scene.world().get<Transform>(e)->pos[1] = 6.f;
  scene.world().add<GlobalLight>(e);
  return e;
}

tool::Entity ObjectFactory::makePointLight(tool::Scene& scene) {
  tool::Entity e = make(scene, "Point Light");
  scene.world().get<Transform>(e)->pos[1] = 2.5f;
  tool::Light l;
  l.type = tool::LightType::Point;
  l.range = 12.f;
  l.intensity = 18.f;
  l.color = {1.f, 0.7f, 0.4f};
  l.castShadow = true;
  scene.world().add<LightComp>(e, LightComp{l});
  return e;
}

tool::Entity ObjectFactory::makeAudio(tool::Scene& scene, const std::string& clipRel) {
  tool::Entity e = make(scene, "Audio Source");
  AudioSource a;
  ser::copyStr(a.clip, sizeof a.clip, clipRel);
  scene.world().add<AudioSource>(e, a);
  if (!clipRel.empty()) ser::copyStr(scene.world().get<Name>(e)->text, sizeof(Name::text), fs::path(clipRel).stem().string());
  return e;
}

tool::Entity ObjectFactory::duplicate(Editor& ed, tool::Entity e, bool shareScript) {
  if (ed.isEntityManager(e)) {
    ed.statusLine = "The Entity Manager cannot be duplicated.";
    return e;
  }
  tool::World& w = ed.scene.world();
  if (!w.alive(e)) return {};
  std::vector<tool::Entity> order;
  std::vector<int> parentIdx;
  ed.collectSubtree(e, order, &parentIdx, true);
  const tool::Entity par = ed.parentOf(e);
  std::vector<tool::Entity> clones(order.size());
  tool::TagMask principal;
  for (const tool::TagId id : ed.tagIdsFor("Principal")) principal.set(id);
  NameIndex fresh;
  NameIndex& names = ed.playing ? ed.play.names : fresh;
  names.keep(w);   // lido antes de copiar: o nome do original ja conta como usado
  for (std::size_t i = 0; i < order.size(); ++i) {
    clones[i] = cloneEntity(w, order[i], principal);
    if (ed.playing && i > 0) continue;   // no jogo as partes guardam o nome: o script acha com me.child("Arm")
    if (auto* nm = w.get<Name>(clones[i])) {
      const std::string u = names.take(nm->text);
      std::snprintf(nm->text, sizeof nm->text, "%s", u.c_str());
    }
  }
  const auto* origNm = w.get<Name>(e);
  const std::string origName = origNm ? origNm->text : "";
  tool::Entity c = clones[0];
  if (!shareScript) cloneScript(ed.scene, ed.project, c, origName.c_str());
  if (auto* t = w.get<Transform>(c)) t->pos[0] += 0.5f;
  if (w.alive(par)) ed.setParent(c, par, false);
  for (std::size_t i = 1; i < clones.size(); ++i) {
    ed.setParent(clones[i], clones[static_cast<std::size_t>(parentIdx[i])], false);
  }
  copy_links::retarget(w, order, clones);
  return c;
}

}  // namespace editor
