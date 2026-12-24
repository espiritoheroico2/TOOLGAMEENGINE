// Comandos de propriedade (prop.get, prop.set) e de tag. Usam a serializacao da cena como unica tabela de campos: o que a
// cena grava pode ser lido e alterado aqui, com os mesmos limites que valem ao abrir uma cena.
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

std::vector<std::string> split(const std::string& path) {
  std::vector<std::string> out(1);
  for (const char c : path) { if (c == '.') out.emplace_back(); else out.back() += c; }
  return out;
}

bool arrayIndex(const Json& j, const std::string& seg, std::size_t& i) {
  long long v = -1;
  if (!parseInt(seg, v) || v < 0 || static_cast<std::size_t>(v) >= j.items().size()) return false;
  i = static_cast<std::size_t>(v);
  return true;
}

const Json* find(const Json& j, const std::vector<std::string>& segs) {
  const Json* at = &j;
  for (const std::string& s : segs) {
    std::size_t i = 0;
    if (at->isArray() && arrayIndex(*at, s, i)) at = &at->items()[i];
    else if (at->has(s)) at = &(*at)[s];
    else return nullptr;
  }
  return at;
}

// Copia de `j` com o valor trocado. nullopt: o caminho passa por algo que nao existe (o ultimo nome pode ser novo).
std::optional<Json> withValue(const Json& j, const std::vector<std::string>& segs, std::size_t k, const Json& value) {
  if (k == segs.size()) return value;
  Json out = j;
  if (std::size_t i = 0; j.isArray() && arrayIndex(j, segs[k], i)) {
    auto sub = withValue(j.items()[i], segs, k + 1, value);
    if (!sub) return std::nullopt;
    out.at(i) = std::move(*sub);
    return out;
  }
  if (!j.isObject() || (!j.has(segs[k]) && k + 1 != segs.size())) return std::nullopt;
  auto sub = withValue(j[segs[k]], segs, k + 1, value);
  if (!sub) return std::nullopt;
  out.set(segs[k], std::move(*sub));
  return out;
}

const char* typeName(const Json& j) {
  return j.isNumber() ? "numero" : j.isBool() ? "true ou false" : j.isString() ? "texto" : j.isArray() ? "lista" : j.isObject() ? "objeto" : "nulo";
}

// Mesmo formato do valor atual: sem isto, uma cor com 2 numeros ou um texto no lugar de um numero viraria valor padrao calado.
std::string shapeError(const Json& want, const Json& now) {
  if (std::string_view(typeName(want)) != typeName(now)) return std::string("valor: esperado ") + typeName(now);
  if (want.isNumber() && !std::isfinite(static_cast<float>(want.asNumber()))) return "valor: numero grande demais";
  if (want.isArray() && !now.items().empty()) {
    if (!now.items()[0].isObject() && want.items().size() != now.items().size()) return "valor: esperada lista com " + std::to_string(now.items().size()) + " itens";
    for (const Json& it : want.items()) {
      if (std::string_view(typeName(it)) != typeName(now.items()[0])) return std::string("valor: a lista so aceita ") + typeName(now.items()[0]);
      if (it.isNumber() && !std::isfinite(static_cast<float>(it.asNumber()))) return "valor: numero grande demais";
    }
  }
  return {};
}

bool sameValue(const Json& a, const Json& b) {
  if (a.isNumber() && b.isNumber()) return static_cast<float>(a.asNumber()) == static_cast<float>(b.asNumber());
  if (a.isArray() && b.isArray() && a.items().size() == b.items().size()) {
    for (std::size_t i = 0; i < a.items().size(); ++i) if (!sameValue(a.items()[i], b.items()[i])) return false;
    return true;
  }
  if (a.isObject() && b.isObject()) {   // campos que o editor completa sozinho nao contam
    for (const auto& [k, v] : a.members()) if (!b.has(k) || !sameValue(v, b[k])) return false;
    return true;
  }
  return a.dump() == b.dump();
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

// O valor digitado: texto quando o campo e texto; senao JSON (numero, true/false, lista); o que nao for JSON e texto.
Json readValue(const std::string& raw, const Json* now) {
  if (now && now->isString()) return Json(raw);
  auto j = Json::parse(raw);
  return j ? std::move(*j) : Json(raw);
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

}  // namespace

void registerPropCommands(console_cmd::Registry& reg, Editor& ed) {
  Editor* E = &ed;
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
