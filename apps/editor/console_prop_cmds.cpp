// Comandos de propriedade (prop.get, prop.set) e de tag. Usam a serializacao da cena como unica tabela de campos: o que a
// cena grava pode ser lido e alterado aqui, com os mesmos limites que valem ao abrir uma cena.
#include "console_json_field.hpp"
#include "console_scene_cmds.hpp"
#include "console_scene_util.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace editor::scene_cmds {
namespace {

using namespace detail;
using tool::Json;

template <class T>
void copyComp(tool::World& w, tool::Entity dst, tool::Entity src) {
  if (const T* p = std::as_const(w).get<T>(src)) { T value = *p; w.add<T>(dst, std::move(value)); }
}

struct Group {
  const char* key;    // chave da cena
  const char* comp;   // nome em comp.add
  void (*copy)(tool::World&, tool::Entity dst, tool::Entity src);
};

// Fora da lista, de proposito: nome, pai, script, camada, ativo e cadeado tem comandos proprios.
constexpr Group kGroups[] = {
    {"transform", "Transform", copyComp<Transform>},
    {"mesh", "MeshRenderer", copyComp<MeshRenderer>},
    {"sprite", "SpriteRenderer", copyComp<SpriteRenderer>},
    {"light", "Light", copyComp<LightComp>},
    {"globalLight", "GlobalLight", copyComp<GlobalLight>},
    {"camera", "Camera", copyComp<CameraComp>},
    {"physics", "Physics", copyComp<PhysicsComp>},
    {"solidBody", "SolidBody", copyComp<SolidBodyComp>},
    {"rigidbody2d", "RigidBody2D", copyComp<RigidBody2DComp>},
    {"joint", "Joint", copyComp<JointComp>},
    {"vehicle", "VehicleEngine", copyComp<VehicleEngineComp>},
    {"vehicleController", "VehicleController", copyComp<VehicleControllerComp>},
    {"vehicleEngineAdvanced", "VehicleEngineAdvanced", copyComp<VehicleEngineAdvancedComp>},
    {"vehicleControllerAdvanced", "VehicleControllerAdvanced", copyComp<VehicleControllerAdvancedComp>},
    {"wheel", "Wheel", copyComp<WheelComp>},
    {"ragdoll", "Ragdoll", copyComp<RagdollComp>},
    {"projectile", "Projectile", copyComp<tool::scene::ProjectileComp>},
    {"detailLevel", "DetailLevel", copyComp<tool::scene::DetailLevelComp>},
    {"audio", "Audio", copyComp<AudioSource>},
    {"particlesFx", "Particles", copyComp<ParticleFxComp>},
    {"canvas", "Canvas", copyComp<CanvasComp>},
    {"lightProbe", "LightProbe", copyComp<LightProbeComp>},
    {"lightWindow", "LightWindow", copyComp<LightWindowComp>},
    {"planarMirror", "PlanarMirror", copyComp<PlanarMirrorComp>},
    {"animator", "Animator", copyComp<AnimatorComp>},
    {"rigComp", "Rig", copyComp<RigComp>},
};

const Group* findGroup(const std::string& key) {
  const std::string low = lower(key);
  const auto it = std::find_if(std::begin(kGroups), std::end(kGroups), [&](const Group& g) { return lower(g.key) == low || lower(g.comp) == low; });
  return it == std::end(kGroups) ? nullptr : it;
}

std::string groupNames() {
  std::string out;
  for (const Group& g : kGroups) out += std::string(out.empty() ? "" : ", ") + g.key;
  return out;
}

Result propGet(Editor& ed, const Parsed& p) {
  const std::string* tg = arg(p, {"target", "path"}, "target");
  if (!tg) return fail("missing_arg", "uso: prop.get <target> [componente[.campo]]");
  tool::Entity e{};
  std::string err;
  if (!resolveTarget(ed, *tg, e, err)) return fail("not_found", err);
  const Json all = saveEntity(ed.scene, e);
  const std::string* path = arg(p, {"target", "path"}, "path");
  if (!path) return okText("prop.get " + *tg, all.dump());
  std::vector<std::string> segs = split(*path);
  if (const Group* g = findGroup(segs[0])) segs[0] = g->key;
  const Json* v = find(all, segs);
  if (!v) return fail("not_found", "sem valor em " + *path + ": campo inexistente ou no valor padrao (a cena so grava alguns quando mudam)");
  return okText("prop.get " + *path + " = " + v->dump(), "{\"path\":" + q(*path) + ",\"value\":" + v->dump() + "}");
}

Result propSet(Editor& ed, const Parsed& p) {
  const std::string* tg = arg(p, {"target", "path", "value"}, "target");
  const std::string* path = arg(p, {"target", "path", "value"}, "path");
  const std::string* raw = arg(p, {"target", "path", "value"}, "value");
  if (!tg || !path || !raw) return fail("missing_arg", "uso: prop.set <target> <componente.campo> <valor>");
  if (ed.playing) return fail("denied", "pare o Play antes: o que muda no Play se perde no Stop");
  tool::Entity e{};
  std::string err;
  if (!resolveTarget(ed, *tg, e, err)) return fail("not_found", err);
  std::vector<std::string> segs = split(*path);
  const Group* g = findGroup(segs[0]);
  if (!g || segs.size() < 2) return fail("bad_arg", "path: use componente.campo; componentes: " + groupNames());
  segs[0] = g->key;
  const Json all = saveEntity(ed.scene, e);
  if (!all.has(g->key)) return fail("not_found", std::string("o objeto nao tem ") + g->comp + "; use comp.add");
  const Json* now = find(all, segs);
  const Json want = readValue(*raw, now);
  if (now) if (const std::string bad = shapeError(want, *now); !bad.empty()) return fail("bad_arg", bad);
  const auto edited = withValue(all, segs, 0, want);
  if (!edited) return fail("bad_arg", "campo inexistente: " + *path);

  // Passa pela leitura da cena num objeto temporario: e ela que conhece os campos e os limites.
  auto& w = ed.scene.world();
  Json only = Json::object();
  only.set(g->key, (*edited)[g->key]);
  const tool::Entity tmp = loadEntity(ed.scene, only);
  const Json after = saveEntity(ed.scene, tmp);
  const Json* got = find(after, segs);
  if (!now) {
    if (got) err = shapeError(want, *got);
    else err = "campo inexistente, ou ja esta no valor padrao: " + *path;
  }
  // Texto que voltou diferente e nao foi so cortado no limite: a leitura nao conhece esse nome (ex.: alignX "meio").
  if (err.empty() && got && want.isString() && got->isString() && want.asString().rfind(got->asString(), 0) != 0)
    err = "valor desconhecido em " + *path + ": " + want.asString() + " (a leitura usaria " + got->asString() + ")";
  if (!err.empty()) { w.destroy(tmp); return fail("bad_arg", err); }
  beginSceneEdit(ed);
  g->copy(w, e, tmp);
  w.destroy(tmp);
  if (w.has<SpriteRenderer>(e)) syncSpriteMesh(w, e);
  commitSceneEdit(ed);
  const std::string value = got ? got->dump() : std::string("null");   // null: voltou ao padrao, que a cena nao grava
  const bool adjusted = got && !sameValue(want, *got);
  return okText("prop.set " + *path + " = " + value + (adjusted ? " (ajustado ao limite)" : ""),
                "{\"path\":" + q(*path) + ",\"value\":" + value + ",\"adjusted\":" + jb(adjusted) + "}");
}

std::string tagsJson(Editor& ed, tool::Entity e) {
  const tool::TagMask m = ed.scene.world().tagMask(e);
  std::string out = "[";
  for (tool::TagId i = 0; i < ed.scene.tags().size(); ++i) if (m.test(i)) out += std::string(out.size() > 1 ? "," : "") + q(std::string(ed.scene.tags().name(i)));
  return out + "]";
}

Result tagEdit(Editor& ed, const Parsed& p, bool add) {
  const std::string* tg = arg(p, {"target", "tag"}, "target");
  const std::string* tag = arg(p, {"target", "tag"}, "tag");
  if (!tg || !tag || trim(*tag).empty()) return fail("missing_arg", add ? "uso: tag.add <target> <tag>" : "uso: tag.remove <target> <tag>");
  tool::Entity e{};
  std::string err;
  if (!resolveTarget(ed, *tg, e, err)) return fail("not_found", err);
  auto& w = ed.scene.world();
  const std::string name = trim(*tag);
  const tool::TagId id = add ? ed.scene.tag(name) : ed.scene.tags().find(name);
  if (id == tool::kInvalidIndex) return add ? fail("error", "limite de tags da cena atingido") : fail("not_found", "tag nao existe: " + name);
  if (w.hasTag(e, id) != add) {
    beginSceneEdit(ed);
    if (add) w.addTag(e, id); else w.removeTag(e, id);
    commitSceneEdit(ed);
  }
  return okText(std::string(add ? "tag.add " : "tag.remove ") + name, "{\"index\":" + std::to_string(e.index) + ",\"tags\":" + tagsJson(ed, e) + "}");
}

// ---------- Camadas da cena (abas da Hierarchy, scene_layers.hpp) ----------
Result layerRefused(const std::string& err) { return fail("bad_arg", "TOOL-E015: " + err); }

bool layerArg(Editor& ed, const std::string& text, std::uint32_t& id, std::string& err) {
  if (scene_layers::resolve(ed.scene.world(), text, id)) return true;
  scene_layers::refuse(err, "no such layer: " + text);
  return false;
}

Result layerList(Editor& ed) {
  const auto& w = std::as_const(ed.scene.world());
  std::vector<SceneLayer> all{{0, "Default"}};
  if (const SceneLayers* t = scene_layers::table(w)) all.insert(all.end(), t->items.begin(), t->items.end());
  std::string json, text = "layer.list:";
  for (const SceneLayer& l : all) {
    std::size_t n = 0;
    w.eachAlive([&](tool::Entity e) { n += scene_layers::layerOf(w, e) == l.id; });
    json += std::string(json.empty() ? "" : ",") + "{\"id\":" + std::to_string(l.id) + ",\"name\":" + q(l.name) + ",\"objects\":" + std::to_string(n) + "}";
    text += " " + l.name + " (" + std::to_string(n) + ")";
  }
  return okText(text, "{\"layers\":[" + json + "]}");
}

// op: 'c' cria, 'r' renomeia, 'd' apaga. Cada um e um passo de desfazer.
Result layerEdit(Editor& ed, const Parsed& p, char op) {
  // Criar so tem o nome: com {"layer", "name"} o texto sem rotulo cairia em "layer".
  const std::string* first = op == 'c' ? arg(p, {"name"}, "name") : arg(p, {"layer", "name"}, "layer");
  const std::string* name = op == 'c' ? first : arg(p, {"layer", "name"}, "name");
  if (!first || (op == 'r' && !name)) return fail("missing_arg", op == 'c' ? "uso: layer.create <name>" : op == 'r' ? "uso: layer.rename <layer> <name>" : "uso: layer.delete <layer>");
  if (ed.playing) return fail("denied", "pare o Play antes: o que muda no Play se perde no Stop");
  auto& w = ed.scene.world();
  std::uint32_t id = 0;
  std::string err;
  if (op != 'c' && !layerArg(ed, *first, id, err)) return layerRefused(err);
  beginSceneEdit(ed);
  if (op == 'c') id = scene_layers::create(w, ed.ensureEntityManager(), *name, err);
  const bool done = op == 'c' ? id != 0 : op == 'r' ? scene_layers::rename(w, id, *name, err) : scene_layers::remove(w, id, err);
  if (!done) return layerRefused(err);
  commitSceneEdit(ed);
  return okText(std::string(op == 'c' ? "layer.create " : op == 'r' ? "layer.rename " : "layer.delete ") + (name ? *name : *first), "{\"id\":" + std::to_string(id) + "}");
}

Result setSceneLayer(Editor& ed, const Parsed& p) {
  const std::string* tg = arg(p, {"target", "layer"}, "target");
  const std::string* ly = arg(p, {"target", "layer"}, "layer");
  if (!tg || !ly) return fail("missing_arg", "uso: obj.set_scene_layer <target> <layer>");
  if (ed.playing) return fail("denied", "pare o Play antes: o que muda no Play se perde no Stop");
  tool::Entity e{};
  std::string err;
  if (!resolveTarget(ed, *tg, e, err)) return fail("not_found", err);
  std::uint32_t id = 0;
  if (!layerArg(ed, *ly, id, err)) return layerRefused(err);
  std::vector<tool::Entity> sub;
  ed.collectSubtree(e, sub);   // os filhos vao junto, como ao arrastar para a aba
  beginSceneEdit(ed);
  for (const tool::Entity t : sub) scene_layers::put(ed.scene.world(), t, id);
  commitSceneEdit(ed);
  return okText("obj.set_scene_layer: " + *ly, "{\"index\":" + std::to_string(e.index) + ",\"layerId\":" + std::to_string(id) + ",\"objects\":" + std::to_string(sub.size()) + "}");
}

void registerLayerCommands(console_cmd::Registry& reg, Editor& ed) {
  Editor* E = &ed;
  reg.add(Command{"layer.list", "layer", "lista as camadas da cena (abas da Hierarchy) e quantos objetos cada uma tem", Perm::Read, {},
                  [E](const Parsed&) { return layerList(*E); }});
  reg.add(Command{"layer.create", "layer", "cria uma camada da cena: name (ate 32 letras)", Perm::Edit, {Arg{"name", true, "nome da camada"}},
                  [E](const Parsed& p) { return layerEdit(*E, p, 'c'); }});
  reg.add(Command{"layer.rename", "layer", "renomeia uma camada da cena: layer name", Perm::Edit, {Arg{"layer", true, "id ou nome"}, Arg{"name", true, "nome novo"}},
                  [E](const Parsed& p) { return layerEdit(*E, p, 'r'); }});
  reg.add(Command{"layer.delete", "layer", "apaga uma camada; os objetos dela voltam para Default: layer", Perm::Edit, {Arg{"layer", true, "id ou nome"}},
                  [E](const Parsed& p) { return layerEdit(*E, p, 'd'); }});
  reg.add(Command{"obj.set_scene_layer", "obj", "poe o objeto e os filhos numa camada da cena: target layer (id, nome ou Default)", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"layer", true, "id ou nome da camada"}},
                  [E](const Parsed& p) { return setSceneLayer(*E, p); }});
}

}  // namespace

void registerPropCommands(console_cmd::Registry& reg, Editor& ed) {
  Editor* E = &ed;
  registerLayerCommands(reg, ed);
  reg.add(Command{"prop.get", "prop", "le as propriedades de um objeto: target [componente[.campo]] (ex.: Cubo mesh.color)", Perm::Read,
                  {Arg{"target", true, "nome ou indice"}, Arg{"path", false, "componente ou componente.campo"}},
                  [E](const Parsed& p) { return propGet(*E, p); }});
  reg.add(Command{"prop.set", "prop", "altera uma propriedade: target componente.campo valor (ex.: Cubo mesh.color [1,0,0]); prop.get mostra os campos", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"path", true, "componente.campo"}, Arg{"value", true, "numero, true/false, texto ou lista sem espacos"}},
                  [E](const Parsed& p) { return propSet(*E, p); }});
  reg.add(Command{"tag.add", "tag", "poe uma tag no objeto: target tag", Perm::Edit, {Arg{"target", true, "nome ou indice"}, Arg{"tag", true, "nome da tag"}},
                  [E](const Parsed& p) { return tagEdit(*E, p, true); }});
  reg.add(Command{"tag.remove", "tag", "tira uma tag do objeto: target tag", Perm::Edit, {Arg{"target", true, "nome ou indice"}, Arg{"tag", true, "nome da tag"}},
                  [E](const Parsed& p) { return tagEdit(*E, p, false); }});
}

}  // namespace editor::scene_cmds
