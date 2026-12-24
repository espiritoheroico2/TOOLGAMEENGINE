// ToolEngine Editor - comandos de console para cena, objeto, transform, componente, selecao e undo (Trilha 1B).
// Corpo tirado de console_scene_cmds.hpp; toda mutacao passa pelo UndoStack do Editor (Ctrl+Z igual ao da UI).
#include "console_scene_cmds.hpp"


#include "console_cmd.hpp"
#include "ecs_test.hpp"      // worldToParentLocal
#include "editor_hier.hpp"   // decomposeTRS
#include "scenes_ops.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace editor::scene_cmds {


using console_cmd::Arg;
using console_cmd::Command;
using console_cmd::Parsed;
using console_cmd::Perm;
using console_cmd::Result;
using console_cmd::fail;
using console_cmd::jsonEscape;
using console_cmd::okText;

namespace detail {

inline std::string trim(std::string_view s) {
  std::size_t a = 0;
  while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  std::size_t b = s.size();
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return std::string(s.substr(a, b - a));
}

inline std::string lower(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  return out;
}

inline bool parseInt(std::string_view s, long long& out) {
  const std::string t = trim(s);
  if (t.empty()) return false;
  char* end = nullptr;
  const long long v = std::strtoll(t.c_str(), &end, 10);
  if (end == t.c_str() || *end != '\0') return false;
  out = v;
  return true;
}

inline bool parseNum(std::string_view s, double& out) {
  const std::string t = trim(s);
  if (t.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end == t.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

inline bool parseBool01(std::string_view s, bool& out) {
  const std::string t = lower(trim(s));
  if (t == "1" || t == "true" || t == "on") { out = true; return true; }
  if (t == "0" || t == "false" || t == "off") { out = false; return true; }
  return false;
}

using console_cmd::jb;
using console_cmd::jn;
using console_cmd::q;

inline std::string v3Json(const float v[3]) {
  return "[" + jn(v[0]) + "," + jn(v[1]) + "," + jn(v[2]) + "]";
}

inline const std::string* arg(const Parsed& p, std::initializer_list<const char*> order, const char* target) {
  std::size_t posIdx = 0;
  for (const char* name : order) {
    const auto it = p.named.find(name);
    const std::string* val = nullptr;
    if (it != p.named.end()) val = &it->second;
    else if (posIdx < p.pos.size()) val = &p.pos[posIdx++];
    if (std::string_view(name) == target) return val;
  }
  return nullptr;
}

// Resolve objeto por nome exato ou por indice ("12" ou "#12"); nome tem prioridade se existir.
inline bool resolveTarget(Editor& ed, std::string_view raw, tool::Entity& out, std::string& err) {
  const std::string key = trim(raw);
  if (key.empty()) { err = "alvo vazio"; return false; }
  auto& w = ed.scene.world();
  bool found = false;
  w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
    if (!found && key == nm.text) { out = e; found = true; }
  });
  if (found) return true;

  std::string_view num = key;
  if (!num.empty() && num[0] == '#') num.remove_prefix(1);
  long long idx = -1;
  if (parseInt(num, idx) && idx >= 0 && idx <= 0xFFFFFFFFll) {
    const auto u = static_cast<std::uint32_t>(idx);
    if (w.aliveIndex(u)) {
      const tool::Entity cand{u, w.generationAt(u)};
      if (w.alive(cand)) { out = cand; return true; }
    }
  }
  err = "objeto nao encontrado: " + key;
  return false;
}

inline std::string entityName(const tool::World& w, tool::Entity e) {
  if (!w.alive(e)) return {};
  const Name* nm = w.get<Name>(e);
  return nm ? std::string(nm->text) : std::string();
}

// Garante estado base no UndoStack caso a sessao ainda nao tenha chamado undoReset (ex.: testes headless).
inline void beginSceneEdit(Editor& ed) {
  if (!ed.playing && ed.undoStack.current().data.empty()) ed.undoReset();
}

// Registra a edicao no mesmo caminho de Ctrl+Z e pede redesenho das vistas.
inline void commitSceneEdit(Editor& ed) {
  if (!ed.playing) ed.undoStack.commit(ed.captureState());
  ed.requestViews();
}

inline bool sceneDirty(Editor& ed) {
  if (ed.settingsDirty) return true;
  if (ed.undoStack.current().data.empty()) return false;
  return ed.undoStack.canUndo() || ed.undoStack.current().data != ed.captureState().data;
}

struct CompDesc {
  const char* name;
  bool removable;
  bool (*has)(const tool::World&, tool::Entity);
  bool (*add)(tool::World&, tool::Entity);
  bool (*rem)(tool::World&, tool::Entity);
};

template <class T>
bool hasComp(const tool::World& w, tool::Entity e) { return w.has<T>(e); }

template <class T>
bool addCompDefault(tool::World& w, tool::Entity e) {
  if (w.has<T>(e)) return false;
  w.add<T>(e, T{});
  return true;
}

template <class T>
bool remComp(tool::World& w, tool::Entity e) {
  if (!w.has<T>(e)) return false;
  w.remove<T>(e);
  return true;
}

inline bool addSpriteComp(tool::World& w, tool::Entity e) {
  if (w.has<SpriteRenderer>(e)) return false;
  w.add<SpriteRenderer>(e, SpriteRenderer{});
  syncSpriteMesh(w, e);
  return true;
}

inline bool addCanvasComp(tool::World& w, tool::Entity e) {
  if (w.has<CanvasComp>(e)) return false;
  w.add<CanvasComp>(e, FullCanvas());
  return true;
}

inline bool noAdd(tool::World&, tool::Entity) { return false; }
inline bool noRem(tool::World&, tool::Entity) { return false; }

inline const std::vector<CompDesc>& compTable() {
  static const std::vector<CompDesc> kTable = {
    {"Name", false, hasComp<Name>, noAdd, noRem},
    {"Transform", false, hasComp<Transform>, addCompDefault<Transform>, noRem},
    {"MeshRenderer", true, hasComp<MeshRenderer>, addCompDefault<MeshRenderer>, remComp<MeshRenderer>},
    {"SpriteRenderer", true, hasComp<SpriteRenderer>, addSpriteComp, remComp<SpriteRenderer>},
    {"Light", true, hasComp<LightComp>, addCompDefault<LightComp>, remComp<LightComp>},
    {"GlobalLight", true, hasComp<GlobalLight>, addCompDefault<GlobalLight>, remComp<GlobalLight>},
    {"Camera", true, hasComp<CameraComp>, addCompDefault<CameraComp>, remComp<CameraComp>},
    {"Physics", true, hasComp<PhysicsComp>, addCompDefault<PhysicsComp>, remComp<PhysicsComp>},
    {"SolidBody", true, hasComp<SolidBodyComp>, addCompDefault<SolidBodyComp>, remComp<SolidBodyComp>},
    {"RigidBody2D", true, hasComp<RigidBody2DComp>, addCompDefault<RigidBody2DComp>, remComp<RigidBody2DComp>},
    {"Joint", true, hasComp<JointComp>, addCompDefault<JointComp>, remComp<JointComp>},
    {"VehicleEngine", true, hasComp<VehicleEngineComp>, addCompDefault<VehicleEngineComp>, remComp<VehicleEngineComp>},
    {"VehicleController", true, hasComp<VehicleControllerComp>, addCompDefault<VehicleControllerComp>, remComp<VehicleControllerComp>},
    {"VehicleEngineAdvanced", true, hasComp<VehicleEngineAdvancedComp>, addCompDefault<VehicleEngineAdvancedComp>, remComp<VehicleEngineAdvancedComp>},
    {"VehicleControllerAdvanced", true, hasComp<VehicleControllerAdvancedComp>, addCompDefault<VehicleControllerAdvancedComp>, remComp<VehicleControllerAdvancedComp>},
    {"Wheel", true, hasComp<WheelComp>, addCompDefault<WheelComp>, remComp<WheelComp>},
    {"Ragdoll", true, hasComp<RagdollComp>, addCompDefault<RagdollComp>, remComp<RagdollComp>},
    {"Script", true, hasComp<ScriptComp>, addCompDefault<ScriptComp>, remComp<ScriptComp>},
    {"Audio", true, hasComp<AudioSource>, addCompDefault<AudioSource>, remComp<AudioSource>},
    {"Particles", true, hasComp<ParticleFxComp>, addCompDefault<ParticleFxComp>, remComp<ParticleFxComp>},
    {"Canvas", true, hasComp<CanvasComp>, addCanvasComp, remComp<CanvasComp>},
    {"LightProbe", true, hasComp<LightProbeComp>, addCompDefault<LightProbeComp>, remComp<LightProbeComp>},
    {"LightWindow", true, hasComp<LightWindowComp>, addCompDefault<LightWindowComp>, remComp<LightWindowComp>},
    {"PlanarMirror", true, hasComp<PlanarMirrorComp>, addCompDefault<PlanarMirrorComp>, remComp<PlanarMirrorComp>},
    {"Animator", true, hasComp<AnimatorComp>, addCompDefault<AnimatorComp>, remComp<AnimatorComp>},
    {"Rig", true, hasComp<RigComp>, addCompDefault<RigComp>, remComp<RigComp>},
    {"Tools", true, hasComp<ToolsComp>, addCompDefault<ToolsComp>, remComp<ToolsComp>},
    {"RenderLayer", true, hasComp<RenderLayerComp>, addCompDefault<RenderLayerComp>, remComp<RenderLayerComp>},
    {"Inactive", true, hasComp<Inactive>, addCompDefault<Inactive>, remComp<Inactive>},
    {"Locked", true, hasComp<Locked>, addCompDefault<Locked>, remComp<Locked>},
  };
  return kTable;
}

inline const CompDesc* findCompDesc(std::string_view name) {
  const std::string low = lower(trim(name));
  for (const auto& c : compTable()) {
    if (lower(c.name) == low) return &c;
  }
  return nullptr;
}

}  // namespace detail

// Comandos de cena: abrir, salvar, criar, renomear e apagar cenas.
static void registerSceneFileCommands(console_cmd::Registry& reg, Editor& ed) {
  using namespace detail;
  Editor* E = &ed;

  // ================================================================== Grupo 1: Cena
  reg.add(Command{"scene.info", "scene", "dados da cena atual (nome, caminho, dirty, entidades, play, modo)", Perm::Read, {},
                  [E](const Parsed&) -> Result {
    const std::string path = E->sceneInfo.name.empty() ? std::string() : E->project.scenePath(E->sceneInfo.name).generic_string();
    const bool dirty = sceneDirty(*E);
    const std::size_t ents = E->scene.world().liveCount();
    const char* mode = E->sceneInfo.twoD ? "2d" : "3d";
    const std::string data = "{\"name\":" + q(E->sceneInfo.name) + ",\"path\":" + q(path) + ",\"dirty\":" + jb(dirty) +
                             ",\"entities\":" + std::to_string(ents) + ",\"playing\":" + jb(E->playing) +
                             ",\"paused\":" + jb(E->paused) + ",\"mode\":" + q(mode) + "}";
    return okText("scene.info: " + E->sceneInfo.name + " (" + mode + ", " + std::to_string(ents) + " entidades)", data);
  }});

  reg.add(Command{"scene.scenes", "scene", "lista as cenas do projeto e a cena atual", Perm::Read, {},
                  [E](const Parsed&) -> Result {
    const auto list = E->project.listScenes();
    std::string arr = "[";
    for (std::size_t i = 0; i < list.size(); ++i) arr += std::string(i ? "," : "") + q(list[i]);
    arr += "]";
    return okText("scene.scenes: " + std::to_string(list.size()) + " cenas",
                  "{\"current\":" + q(E->sceneInfo.name) + ",\"scenes\":" + arr + "}");
  }});

  reg.add(Command{"scene.save", "scene", "salva a cena atual (ou com outro nome)", Perm::Edit,
                  {Arg{"name", false, "nome opcional da cena"}},
                  [E](const Parsed& p) -> Result {
    if (const std::string* nm = arg(p, {"name"}, "name")) {
      if (!safeName(*nm)) return fail("bad_arg", "nome de cena invalido: " + *nm);
      E->sceneInfo.name = *nm;
    }
    if (!safeName(E->sceneInfo.name)) return fail("missing_arg", "cena sem nome; informe name");
    const bool ok = E->saveScene();
    if (!ok) return fail("error", E->statusLine.empty() ? "falha ao salvar cena" : E->statusLine);
    const std::string path = E->project.scenePath(E->sceneInfo.name).generic_string();
    return okText("scene.save: " + E->sceneInfo.name,
                  "{\"name\":" + q(E->sceneInfo.name) + ",\"path\":" + q(path) + ",\"saved\":true}");
  }});

  // fechamento: exigir confirmacao quando a cena atual estiver suja e force != 1
  reg.add(Command{"scene.open", "scene", "abre uma cena do projeto; force=1 descarta mudancas nao salvas", Perm::Danger,
                  {Arg{"name", true, "nome da cena"}, Arg{"force", false, "0 ou 1 (padrao 0)"}},
                  [E](const Parsed& p) -> Result {
    const std::string* nm = arg(p, {"name", "force"}, "name");
    if (!nm || !safeName(*nm)) return fail("bad_arg", "nome de cena invalido");
    bool force = false;
    if (const std::string* f = arg(p, {"name", "force"}, "force")) {
      if (!parseBool01(*f, force)) return fail("bad_arg", "force: 0 ou 1");
    }
    std::error_code ec;
    if (!std::filesystem::exists(E->project.scenePath(*nm), ec)) return fail("not_found", "cena nao encontrada: " + *nm);
    if (!E->openScene(*nm, !force)) return fail("error", E->statusLine.empty() ? "falha ao abrir cena" : E->statusLine);
    E->requestViews();
    return okText("scene.open: " + *nm,
                  "{\"name\":" + q(*nm) + ",\"entities\":" + std::to_string(E->scene.world().liveCount()) + "}");
  }});

  // fechamento: exigir confirmacao se a cena atual estiver suja
  reg.add(Command{"scene.new", "scene", "cria uma nova cena: name [mode=3d|2d]", Perm::Danger,
                  {Arg{"name", true, "nome da nova cena"}, Arg{"mode", false, "3d ou 2d (padrao 3d)"}},
                  [E](const Parsed& p) -> Result {
    const std::string* nm = arg(p, {"name", "mode"}, "name");
    if (!nm || !safeName(*nm)) return fail("bad_arg", "nome de cena invalido");
    bool twoD = false;
    if (const std::string* m = arg(p, {"name", "mode"}, "mode")) {
      const std::string lm = lower(trim(*m));
      if (lm == "2d") twoD = true;
      else if (lm != "3d") return fail("bad_arg", "mode: 3d ou 2d");
    }
    std::error_code ec;
    if (std::filesystem::exists(E->project.scenePath(*nm), ec)) return fail("exists", "cena ja existe: " + *nm);
    if (!E->newScene(*nm, twoD)) return fail("error", E->statusLine.empty() ? "falha ao criar cena" : E->statusLine);
    E->requestViews();
    const std::string path = E->project.scenePath(*nm).generic_string();
    return okText("scene.new: " + *nm, "{\"name\":" + q(*nm) + ",\"path\":" + q(path) + "}");
  }});

  reg.add(Command{"scene.rename", "scene", "renomeia um arquivo de cena: from to", Perm::Edit,
                  {Arg{"from", true, "nome atual"}, Arg{"to", true, "novo nome"}},
                  [E](const Parsed& p) -> Result {
    const std::string* from = arg(p, {"from", "to"}, "from");
    const std::string* to = arg(p, {"from", "to"}, "to");
    if (!from || !to) return fail("missing_arg", "uso: scene.rename <from> <to>");
    std::string err;
    if (!scenes_ops::RenameSceneFile(E->project, *from, *to, err)) return fail("error", err);
    if (E->sceneInfo.name == *from) E->sceneInfo.name = *to;
    E->refreshScenes();
    return okText("scene.rename: " + *from + " -> " + *to, "{\"from\":" + q(*from) + ",\"to\":" + q(*to) + "}");
  }});

  // fechamento: exigir confirmacao
  reg.add(Command{"scene.delete", "scene", "apaga o arquivo de uma cena fechada do disco", Perm::Danger,
                  {Arg{"name", true, "nome da cena"}},
                  [E](const Parsed& p) -> Result {
    const std::string* nm = arg(p, {"name"}, "name");
    if (!nm || !safeName(*nm)) return fail("bad_arg", "nome de cena invalido");
    if (*nm == E->sceneInfo.name) return fail("bad_arg", "nao e possivel apagar a cena aberta");
    std::string err;
    if (!scenes_ops::DeleteSceneFile(E->project, *nm, err)) return fail("error", err);
    E->refreshScenes();
    return okText("scene.delete: " + *nm, "{\"deleted\":" + q(*nm) + "}");
  }});
}

// Comandos de objeto: criar, apagar, renomear, duplicar, reparentar e buscar.
static void registerObjectCommands(console_cmd::Registry& reg, Editor& ed) {
  using namespace detail;
  Editor* E = &ed;

  // ================================================================== Grupo 1: Objetos
  reg.add(Command{"obj.create", "obj", "cria objeto na cena: name [shape=empty|cube|sphere|plane|cylinder|cone|capsule|light|camera|sprite|canvas|particles|audio|probe|mirror] [x y z] [parent]",
                  Perm::Edit,
                  {Arg{"name", true, "nome do objeto"}, Arg{"shape", false, "forma ou tipo"}, Arg{"x", false, ""}, Arg{"y", false, ""}, Arg{"z", false, ""}, Arg{"parent", false, "pai (nome ou indice)"}},
                  [E](const Parsed& p) -> Result {
    const std::string* nm = arg(p, {"name", "shape", "x", "y", "z", "parent"}, "name");
    if (!nm || trim(*nm).empty()) return fail("missing_arg", "falta argumento: name");
    std::string shape = "empty";
    if (const std::string* sh = arg(p, {"name", "shape", "x", "y", "z", "parent"}, "shape")) shape = lower(trim(*sh));

    double xyz[3] = {0.0, 0.0, 0.0};
    const char* axes[3] = {"x", "y", "z"};
    for (int i = 0; i < 3; ++i) {
      if (const std::string* s = arg(p, {"name", "shape", "x", "y", "z", "parent"}, axes[i])) {
        if (!parseNum(*s, xyz[i])) return fail("bad_arg", std::string(axes[i]) + ": numero esperado");
      }
    }

    tool::Entity parent{};
    if (const std::string* ps = arg(p, {"name", "shape", "x", "y", "z", "parent"}, "parent"); ps && !trim(*ps).empty()) {
      std::string err;
      if (!resolveTarget(*E, *ps, parent, err)) return fail("not_found", err);
    }

    // Valida shape antes de mutar o ECS para nao deixar objeto orfao em erro.
    int kind = -1;
    if (shape == "empty") kind = 0;
    else if (shape == "cube") kind = 1;
    else if (shape == "sphere") kind = 2;
    else if (shape == "plane") kind = 3;
    else if (shape == "cylinder") kind = 4;
    else if (shape == "cone") kind = 5;
    else if (shape == "capsule") kind = 6;
    else if (shape == "light") kind = 7;
    else if (shape == "camera") kind = 8;
    else if (shape == "sprite") kind = 9;
    else if (shape == "canvas") kind = 10;
    else if (shape == "particles") kind = 11;
    else if (shape == "audio") kind = 12;
    else if (shape == "probe") kind = 13;
    else if (shape == "mirror") kind = 14;
    else return fail("bad_arg", "shape invalido: " + shape);

    beginSceneEdit(*E);
    const std::string cleanName = trim(*nm);
    const float fx = static_cast<float>(xyz[0]), fy = static_cast<float>(xyz[1]), fz = static_cast<float>(xyz[2]);
    tool::Entity e{};
    switch (kind) {
      case 0: e = E->make(cleanName.c_str()); break;
      case 1: e = E->makeMesh(cleanName.c_str(), 0, fx, fy, fz); break;
      case 2: e = E->makeMesh(cleanName.c_str(), 1, fx, fy, fz); break;
      case 3: e = E->makeMesh(cleanName.c_str(), 2, fx, fy, fz); break;
      case 4: e = E->makeMesh(cleanName.c_str(), 4, fx, fy, fz); break;
      case 5: e = E->makeMesh(cleanName.c_str(), 5, fx, fy, fz); break;
      case 6: e = E->makeMesh(cleanName.c_str(), 6, fx, fy, fz); break;
      case 7: {
        e = E->make(cleanName.c_str());
        tool::Light l; l.type = tool::LightType::Point; l.range = 12.f; l.intensity = 18.f; l.color = {1.f, 0.7f, 0.4f}; l.castShadow = true;
        E->scene.world().add<LightComp>(e, LightComp{l});
        break;
      }
      case 8: {
        e = E->makeCamera(false);
        ser::copyStr(E->scene.world().get<Name>(e)->text, sizeof(Name::text), cleanName);
        break;
      }
      case 9: e = E->makeSprite(cleanName.c_str(), fx, fy, fz); break;
      case 10: e = E->make(cleanName.c_str()); E->scene.world().add<CanvasComp>(e, FullCanvas()); break;
      case 11: e = E->make(cleanName.c_str()); E->scene.world().add<ParticleFxComp>(e, ParticleFxComp{}); break;
      case 12: e = E->make(cleanName.c_str()); E->scene.world().add<AudioSource>(e, AudioSource{}); break;
      case 13: e = E->make(cleanName.c_str()); E->scene.world().add<LightProbeComp>(e, LightProbeComp{}); break;
      case 14: {
        e = E->makeMesh(cleanName.c_str(), 2, fx, fy, fz);
        E->scene.world().add<PlanarMirrorComp>(e, PlanarMirrorComp{});
        break;
      }
      default: break;
    }

    if (auto* t = E->scene.world().get<Transform>(e)) { t->pos[0] = fx; t->pos[1] = fy; t->pos[2] = fz; }
    if (E->scene.world().alive(parent)) E->setParent(e, parent, false);
    E->selected = e;
    commitSceneEdit(*E);

    const std::string createdName = entityName(E->scene.world(), e);
    const std::string parJson = E->scene.world().alive(parent) ? std::to_string(parent.index) : std::string("null");
    return okText("obj.create: " + createdName + " #" + std::to_string(e.index),
                  "{\"index\":" + std::to_string(e.index) + ",\"name\":" + q(createdName) + ",\"parent\":" + parJson + "}");
  }});

  // fechamento: exigir confirmacao
  reg.add(Command{"obj.delete", "obj", "apaga um objeto (e filhos se children=1)", Perm::Danger,
                  {Arg{"target", true, "nome ou indice"}, Arg{"children", false, "1 ou 0 (padrao 1)"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "children"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    bool delChildren = true;
    if (const std::string* c = arg(p, {"target", "children"}, "children")) {
      if (!parseBool01(*c, delChildren)) return fail("bad_arg", "children: 0 ou 1");
    }
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    if (E->isEntityManager(e)) return fail("denied", "o Entity Manager nao pode ser apagado");

    beginSceneEdit(*E);
    auto& w = E->scene.world();
    std::vector<std::uint32_t> deletedIds;
    if (delChildren) {
      std::vector<tool::Entity> sub;
      E->collectSubtree(e, sub);
      for (tool::Entity s : sub) if (w.alive(s) && !E->isEntityManager(s)) deletedIds.push_back(s.index);
      E->destroy(e);
    } else {
      // Solta os filhos diretos mantendo a posicao mundial antes de destruir so o alvo.
      const tool::Entity grandParent = E->parentOf(e);
      std::vector<tool::Entity> directChildren;
      w.eachRead<Parent>([&](tool::Entity ch, const Parent& par) {
        if (par.e == e && w.alive(ch)) directChildren.push_back(ch);
      });
      for (tool::Entity ch : directChildren) E->setParent(ch, grandParent, true);
      deletedIds.push_back(e.index);
      E->destroy(e);
    }
    commitSceneEdit(*E);

    std::string arr = "[";
    for (std::size_t i = 0; i < deletedIds.size(); ++i) arr += std::string(i ? "," : "") + std::to_string(deletedIds[i]);
    arr += "]";
    return okText("obj.delete: " + std::to_string(deletedIds.size()) + " objeto(s)", "{\"deleted\":" + arr + "}");
  }});

  reg.add(Command{"obj.rename", "obj", "renomeia um objeto: target name", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"name", true, "novo nome"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "name"}, "target");
    const std::string* nm = arg(p, {"target", "name"}, "name");
    if (!tg || !nm) return fail("missing_arg", "uso: obj.rename <target> <name>");
    const std::string nextName = trim(*nm);
    if (nextName.empty()) return fail("bad_arg", "name nao pode ser vazio");
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);

    beginSceneEdit(*E);
    Name* n = E->scene.world().get<Name>(e);
    if (!n) return fail("error", "objeto sem componente Name");
    const std::string oldName = n->text;
    ser::copyStr(n->text, sizeof(n->text), nextName);
    commitSceneEdit(*E);

    return okText("obj.rename: " + oldName + " -> " + std::string(n->text),
                  "{\"index\":" + std::to_string(e.index) + ",\"oldName\":" + q(oldName) + ",\"name\":" + q(n->text) + "}");
  }});

  reg.add(Command{"obj.duplicate", "obj", "duplica um objeto: target [name] [x y z]", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"name", false, "nome da copia"}, Arg{"x", false, ""}, Arg{"y", false, ""}, Arg{"z", false, ""}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "name", "x", "y", "z"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    tool::Entity src{};
    std::string err;
    if (!resolveTarget(*E, *tg, src, err)) return fail("not_found", err);
    if (E->isEntityManager(src)) return fail("denied", "o Entity Manager nao pode ser duplicado");

    double xyz[3] = {0.0, 0.0, 0.0};
    bool hasPos[3] = {false, false, false};
    const char* axes[3] = {"x", "y", "z"};
    for (int i = 0; i < 3; ++i) {
      if (const std::string* s = arg(p, {"target", "name", "x", "y", "z"}, axes[i])) {
        if (!parseNum(*s, xyz[i])) return fail("bad_arg", std::string(axes[i]) + ": numero esperado");
        hasPos[i] = true;
      }
    }
    const std::string* newName = arg(p, {"target", "name", "x", "y", "z"}, "name");

    beginSceneEdit(*E);
    const tool::Entity copy = E->duplicate(src);
    if (!E->scene.world().alive(copy)) return fail("error", "falha ao duplicar objeto");
    if (newName && !trim(*newName).empty()) {
      if (auto* n = E->scene.world().get<Name>(copy)) ser::copyStr(n->text, sizeof(n->text), trim(*newName));
    }
    if (hasPos[0] || hasPos[1] || hasPos[2]) {
      if (auto* t = E->scene.world().get<Transform>(copy)) {
        if (hasPos[0]) t->pos[0] = static_cast<float>(xyz[0]);
        if (hasPos[1]) t->pos[1] = static_cast<float>(xyz[1]);
        if (hasPos[2]) t->pos[2] = static_cast<float>(xyz[2]);
      }
    }
    E->selected = copy;
    commitSceneEdit(*E);

    const std::string cname = entityName(E->scene.world(), copy);
    return okText("obj.duplicate: " + cname + " #" + std::to_string(copy.index),
                  "{\"sourceIndex\":" + std::to_string(src.index) + ",\"index\":" + std::to_string(copy.index) + ",\"name\":" + q(cname) + "}");
  }});

  reg.add(Command{"obj.reparent", "obj", "define ou remove o pai do objeto: target [parent] [keepWorld=1|0]", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"parent", false, "pai (vazio/root = solta)"}, Arg{"keepWorld", false, "1 ou 0 (padrao 1)"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "parent", "keepWorld"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);

    tool::Entity par{};
    if (const std::string* ps = arg(p, {"target", "parent", "keepWorld"}, "parent")) {
      const std::string t = lower(trim(*ps));
      if (!t.empty() && t != "none" && t != "root" && t != "null") {
        if (!resolveTarget(*E, *ps, par, err)) return fail("not_found", err);
      }
    }
    bool keepWorld = true;
    if (const std::string* kw = arg(p, {"target", "parent", "keepWorld"}, "keepWorld")) {
      if (!parseBool01(*kw, keepWorld)) return fail("bad_arg", "keepWorld: 0 ou 1");
    }
    auto& w = E->scene.world();
    if (w.alive(par) && E->isDescendant(par, e)) return fail("bad_arg", "reparent criaria ciclo na hierarquia");
    if (!w.get<Transform>(e)) return fail("error", "objeto sem Transform");

    beginSceneEdit(*E);
    if (!E->setParent(e, par, keepWorld)) return fail("error", "falha ao definir pai");
    commitSceneEdit(*E);

    const std::string parJson = w.alive(par) ? std::to_string(par.index) : std::string("null");
    return okText("obj.reparent: #" + std::to_string(e.index) + " -> pai " + parJson,
                  "{\"index\":" + std::to_string(e.index) + ",\"parent\":" + parJson + "}");
  }});

  reg.add(Command{"obj.find", "obj", "busca objetos por nome, componente, tag e estado ativo", Perm::Read,
                  {Arg{"query", false, "trecho do nome"}, Arg{"component", false, "nome do componente"}, Arg{"tag", false, "nome da tag"}, Arg{"active", false, "all, 1 ou 0"}, Arg{"max", false, "1..10000 (padrao 100)"}},
                  [E](const Parsed& p) -> Result {
    std::string queryLow;
    if (const std::string* qv = arg(p, {"query", "component", "tag", "active", "max"}, "query")) queryLow = lower(trim(*qv));

    const CompDesc* compFilter = nullptr;
    if (const std::string* cf = arg(p, {"query", "component", "tag", "active", "max"}, "component"); cf && !trim(*cf).empty()) {
      compFilter = findCompDesc(*cf);
      if (!compFilter) return fail("bad_arg", "componente desconhecido: " + *cf);
    }

    bool hasTagFilter = false;
    tool::TagId tagId = tool::kInvalidIndex;
    if (const std::string* tf = arg(p, {"query", "component", "tag", "active", "max"}, "tag"); tf && !trim(*tf).empty()) {
      hasTagFilter = true;
      tagId = E->scene.tags().find(trim(*tf));
    }

    int activeMode = -1; // -1 = all, 1 = active, 0 = inactive
    if (const std::string* af = arg(p, {"query", "component", "tag", "active", "max"}, "active")) {
      const std::string la = lower(trim(*af));
      if (la == "all" || la.empty()) activeMode = -1;
      else if (la == "1" || la == "true") activeMode = 1;
      else if (la == "0" || la == "false") activeMode = 0;
      else return fail("bad_arg", "active: all, 1 ou 0");
    }

    long long maxN = 100;
    if (const std::string* mx = arg(p, {"query", "component", "tag", "active", "max"}, "max")) {
      if (!parseInt(*mx, maxN) || maxN < 1 || maxN > 10000) return fail("bad_arg", "max: inteiro de 1 a 10000");
    }

    const auto& w = std::as_const(E->scene.world());
    std::size_t total = 0, shown = 0;
    std::string arr = "[";
    w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
      if (!queryLow.empty() && lower(nm.text).find(queryLow) == std::string::npos) return;
      if (compFilter && !compFilter->has(w, e)) return;
      if (hasTagFilter && (tagId == tool::kInvalidIndex || !w.tagMask(e).test(tagId))) return;
      const bool isAct = !w.has<Inactive>(e);
      if (activeMode == 1 && !isAct) return;
      if (activeMode == 0 && isAct) return;
      ++total;
      if (static_cast<long long>(shown) >= maxN) return;
      const tool::Entity par = E->parentOf(e);
      const std::string parJson = w.alive(par) ? std::to_string(par.index) : std::string("null");
      arr += std::string(shown ? "," : "") + "{\"index\":" + std::to_string(e.index) + ",\"name\":" + q(nm.text) + ",\"parent\":" + parJson + "}";
      ++shown;
    });
    arr += "]";
    return okText("obj.find: " + std::to_string(total) + " encontrado(s)",
                  "{\"total\":" + std::to_string(total) + ",\"matches\":" + arr + "}");
  }});
}

// Comandos de transform: posicao, rotacao e escala, locais e globais.
static void registerTransformCommands(console_cmd::Registry& reg, Editor& ed) {
  using namespace detail;
  Editor* E = &ed;

  // ================================================================== Grupo 2: Transform
  reg.add(Command{"transform.get", "transform", "le pos/rot/scale do objeto no espaco local ou world", Perm::Read,
                  {Arg{"target", true, "nome ou indice"}, Arg{"space", false, "local ou world (padrao local)"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "space"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    bool worldSpace = false;
    if (const std::string* sp = arg(p, {"target", "space"}, "space")) {
      const std::string ls = lower(trim(*sp));
      if (ls == "world") worldSpace = true;
      else if (ls != "local") return fail("bad_arg", "space: local ou world");
    }
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    const Transform* t = std::as_const(E->scene.world()).get<Transform>(e);
    if (!t) return fail("error", "objeto sem Transform");
    float pos[3], rot[3], scl[3];
    if (worldSpace) decomposeTRS(E->worldMat(e), pos, rot, scl);
    else { for (int i = 0; i < 3; ++i) { pos[i] = t->pos[i]; rot[i] = t->rot[i]; scl[i] = t->scale[i]; } }
    return okText("transform.get: pos=" + v3Json(pos) + " rot=" + v3Json(rot) + " scale=" + v3Json(scl),
                  "{\"pos\":" + v3Json(pos) + ",\"rot\":" + v3Json(rot) + ",\"scale\":" + v3Json(scl) + "}");
  }});

  reg.add(Command{"transform.set_pos", "transform", "define a posicao do objeto: target x y z [space=local|world]", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"x", true, ""}, Arg{"y", true, ""}, Arg{"z", true, ""}, Arg{"space", false, "local ou world"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "x", "y", "z", "space"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    double v[3] = {0, 0, 0};
    const char* axes[3] = {"x", "y", "z"};
    for (int i = 0; i < 3; ++i) {
      const std::string* s = arg(p, {"target", "x", "y", "z", "space"}, axes[i]);
      if (!s || !parseNum(*s, v[i])) return fail("bad_arg", std::string(axes[i]) + ": numero esperado");
    }
    bool worldSpace = false;
    if (const std::string* sp = arg(p, {"target", "x", "y", "z", "space"}, "space")) {
      const std::string ls = lower(trim(*sp));
      if (ls == "world") worldSpace = true;
      else if (ls != "local") return fail("bad_arg", "space: local ou world");
    }
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    Transform* t = E->scene.world().get<Transform>(e);
    if (!t) return fail("error", "objeto sem Transform");

    beginSceneEdit(*E);
    const float wpos[3] = {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
    const tool::Entity par = E->parentOf(e);
    if (worldSpace && E->scene.world().alive(par)) {
      worldToParentLocal(E->worldMat(par), wpos, t->pos);
    } else {
      t->pos[0] = wpos[0]; t->pos[1] = wpos[1]; t->pos[2] = wpos[2];
    }
    commitSceneEdit(*E);
    return okText("transform.set_pos: " + v3Json(t->pos),
                  "{\"index\":" + std::to_string(e.index) + ",\"pos\":" + v3Json(t->pos) + "}");
  }});

  reg.add(Command{"transform.translate", "transform", "soma deslocamento a posicao: target dx dy dz [space=local|world]", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"dx", true, ""}, Arg{"dy", true, ""}, Arg{"dz", true, ""}, Arg{"space", false, "local ou world"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "dx", "dy", "dz", "space"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    double d[3] = {0, 0, 0};
    const char* axes[3] = {"dx", "dy", "dz"};
    for (int i = 0; i < 3; ++i) {
      const std::string* s = arg(p, {"target", "dx", "dy", "dz", "space"}, axes[i]);
      if (!s || !parseNum(*s, d[i])) return fail("bad_arg", std::string(axes[i]) + ": numero esperado");
    }
    bool worldSpace = false;
    if (const std::string* sp = arg(p, {"target", "dx", "dy", "dz", "space"}, "space")) {
      const std::string ls = lower(trim(*sp));
      if (ls == "world") worldSpace = true;
      else if (ls != "local") return fail("bad_arg", "space: local ou world");
    }
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    Transform* t = E->scene.world().get<Transform>(e);
    if (!t) return fail("error", "objeto sem Transform");

    beginSceneEdit(*E);
    const tool::Entity par = E->parentOf(e);
    if (worldSpace && E->scene.world().alive(par)) {
      const tool::Vec3 wp = E->worldPos(e);
      const float nextW[3] = {wp.x + static_cast<float>(d[0]), wp.y + static_cast<float>(d[1]), wp.z + static_cast<float>(d[2])};
      worldToParentLocal(E->worldMat(par), nextW, t->pos);
    } else {
      t->pos[0] += static_cast<float>(d[0]); t->pos[1] += static_cast<float>(d[1]); t->pos[2] += static_cast<float>(d[2]);
    }
    commitSceneEdit(*E);
    return okText("transform.translate: " + v3Json(t->pos),
                  "{\"index\":" + std::to_string(e.index) + ",\"pos\":" + v3Json(t->pos) + "}");
  }});

  reg.add(Command{"transform.set_rot", "transform", "define rotacao local em graus: target x y z", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"x", true, ""}, Arg{"y", true, ""}, Arg{"z", true, ""}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "x", "y", "z"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    double v[3] = {0, 0, 0};
    const char* axes[3] = {"x", "y", "z"};
    for (int i = 0; i < 3; ++i) {
      const std::string* s = arg(p, {"target", "x", "y", "z"}, axes[i]);
      if (!s || !parseNum(*s, v[i])) return fail("bad_arg", std::string(axes[i]) + ": numero esperado");
    }
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    Transform* t = E->scene.world().get<Transform>(e);
    if (!t) return fail("error", "objeto sem Transform");

    beginSceneEdit(*E);
    t->rot[0] = static_cast<float>(v[0]); t->rot[1] = static_cast<float>(v[1]); t->rot[2] = static_cast<float>(v[2]);
    commitSceneEdit(*E);
    return okText("transform.set_rot: " + v3Json(t->rot),
                  "{\"index\":" + std::to_string(e.index) + ",\"rot\":" + v3Json(t->rot) + "}");
  }});

  reg.add(Command{"transform.rotate", "transform", "soma rotacao local em graus: target dx dy dz", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"dx", true, ""}, Arg{"dy", true, ""}, Arg{"dz", true, ""}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "dx", "dy", "dz"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    double d[3] = {0, 0, 0};
    const char* axes[3] = {"dx", "dy", "dz"};
    for (int i = 0; i < 3; ++i) {
      const std::string* s = arg(p, {"target", "dx", "dy", "dz"}, axes[i]);
      if (!s || !parseNum(*s, d[i])) return fail("bad_arg", std::string(axes[i]) + ": numero esperado");
    }
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    Transform* t = E->scene.world().get<Transform>(e);
    if (!t) return fail("error", "objeto sem Transform");

    beginSceneEdit(*E);
    t->rot[0] += static_cast<float>(d[0]); t->rot[1] += static_cast<float>(d[1]); t->rot[2] += static_cast<float>(d[2]);
    commitSceneEdit(*E);
    return okText("transform.rotate: " + v3Json(t->rot),
                  "{\"index\":" + std::to_string(e.index) + ",\"rot\":" + v3Json(t->rot) + "}");
  }});

  reg.add(Command{"transform.set_scale", "transform", "define escala local: target x [y z] (so x = uniforme)", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"x", true, ""}, Arg{"y", false, ""}, Arg{"z", false, ""}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "x", "y", "z"}, "target");
    const std::string* sx = arg(p, {"target", "x", "y", "z"}, "x");
    const std::string* sy = arg(p, {"target", "x", "y", "z"}, "y");
    const std::string* sz = arg(p, {"target", "x", "y", "z"}, "z");
    if (!tg || !sx) return fail("missing_arg", "uso: transform.set_scale <target> <x> [y z]");
    double x = 1.0, y = 1.0, z = 1.0;
    if (!parseNum(*sx, x)) return fail("bad_arg", "x: numero esperado");
    if (!sy && !sz) { y = x; z = x; }
    else if (sy && sz) {
      if (!parseNum(*sy, y)) return fail("bad_arg", "y: numero esperado");
      if (!parseNum(*sz, z)) return fail("bad_arg", "z: numero esperado");
    } else {
      return fail("missing_arg", "informe y e z juntos, ou apenas x para escala uniforme");
    }
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    Transform* t = E->scene.world().get<Transform>(e);
    if (!t) return fail("error", "objeto sem Transform");

    beginSceneEdit(*E);
    t->scale[0] = static_cast<float>(x); t->scale[1] = static_cast<float>(y); t->scale[2] = static_cast<float>(z);
    commitSceneEdit(*E);
    return okText("transform.set_scale: " + v3Json(t->scale),
                  "{\"index\":" + std::to_string(e.index) + ",\"scale\":" + v3Json(t->scale) + "}");
  }});

  reg.add(Command{"transform.look_at", "transform", "gira o objeto para olhar para o ponto (x, y, z)", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"x", true, ""}, Arg{"y", true, ""}, Arg{"z", true, ""}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "x", "y", "z"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    double v[3] = {0, 0, 0};
    const char* axes[3] = {"x", "y", "z"};
    for (int i = 0; i < 3; ++i) {
      const std::string* s = arg(p, {"target", "x", "y", "z"}, axes[i]);
      if (!s || !parseNum(*s, v[i])) return fail("bad_arg", std::string(axes[i]) + ": numero esperado");
    }
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    Transform* t = E->scene.world().get<Transform>(e);
    if (!t) return fail("error", "objeto sem Transform");

    float fromPos[3] = {t->pos[0], t->pos[1], t->pos[2]};
    float toPos[3] = {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
    const tool::Entity par = E->parentOf(e);
    if (E->scene.world().alive(par)) {
      worldToParentLocal(E->worldMat(par), toPos, toPos);
    }
    double dx = static_cast<double>(toPos[0]) - fromPos[0];
    double dy = static_cast<double>(toPos[1]) - fromPos[1];
    double dz = static_cast<double>(toPos[2]) - fromPos[2];
    const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 1e-6) return fail("bad_arg", "ponto alvo coincide com a posicao do objeto");
    dx /= len; dy /= len; dz /= len;
    constexpr double kRad2Deg = 57.29577951308232;

    beginSceneEdit(*E);
    t->rot[0] = static_cast<float>(std::asin(std::clamp(dy, -1.0, 1.0)) * kRad2Deg);
    t->rot[1] = static_cast<float>(std::atan2(-dx, -dz) * kRad2Deg);
    t->rot[2] = 0.f;
    commitSceneEdit(*E);
    return okText("transform.look_at: " + v3Json(t->rot),
                  "{\"index\":" + std::to_string(e.index) + ",\"rot\":" + v3Json(t->rot) + "}");
  }});
}

// Comandos de componente: adicionar, remover e editar componentes.
static void registerComponentCommands(console_cmd::Registry& reg, Editor& ed) {
  using namespace detail;
  Editor* E = &ed;

  // ================================================================== Grupo 3: Componentes
  reg.add(Command{"comp.list", "comp", "lista os componentes presentes em um objeto", Perm::Read,
                  {Arg{"target", true, "nome ou indice"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target"}, "target");
    if (!tg) return fail("missing_arg", "falta argumento: target");
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    const auto& w = std::as_const(E->scene.world());
    std::string arr = "[", txt;
    bool first = true;
    for (const auto& c : compTable()) {
      if (!c.has(w, e)) continue;
      arr += std::string(first ? "" : ",") + q(c.name);
      txt += std::string(first ? "" : ", ") + c.name;
      first = false;
    }
    arr += "]";
    const std::string nm = entityName(w, e);
    return okText("comp.list " + nm + ": [" + txt + "]",
                  "{\"index\":" + std::to_string(e.index) + ",\"name\":" + q(nm) + ",\"components\":" + arr + "}");
  }});

  reg.add(Command{"comp.types", "comp", "lista todos os tipos de componente suportados", Perm::Read, {},
                  [](const Parsed&) -> Result {
    std::string arr = "[";
    const auto& tbl = compTable();
    for (std::size_t i = 0; i < tbl.size(); ++i) {
      arr += std::string(i ? "," : "") + "{\"name\":" + q(tbl[i].name) + ",\"removable\":" + jb(tbl[i].removable) + "}";
    }
    arr += "]";
    return okText("comp.types: " + std::to_string(tbl.size()) + " tipos", "{\"types\":" + arr + "}");
  }});

  reg.add(Command{"comp.add", "comp", "adiciona um componente ao objeto: target type", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"type", true, "nome do componente"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "type"}, "target");
    const std::string* tp = arg(p, {"target", "type"}, "type");
    if (!tg || !tp) return fail("missing_arg", "uso: comp.add <target> <type>");
    const CompDesc* desc = findCompDesc(*tp);
    if (!desc) return fail("bad_arg", "componente desconhecido: " + *tp);
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);

    beginSceneEdit(*E);
    const bool added = desc->add(E->scene.world(), e);
    if (added) commitSceneEdit(*E);
    return okText(std::string("comp.add ") + desc->name + (added ? " adicionado" : " ja presente"),
                  "{\"index\":" + std::to_string(e.index) + ",\"type\":" + q(desc->name) + ",\"added\":" + jb(added) + "}");
  }});

  reg.add(Command{"comp.remove", "comp", "remove um componente do objeto: target type", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"type", true, "nome do componente"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "type"}, "target");
    const std::string* tp = arg(p, {"target", "type"}, "type");
    if (!tg || !tp) return fail("missing_arg", "uso: comp.remove <target> <type>");
    const CompDesc* desc = findCompDesc(*tp);
    if (!desc) return fail("bad_arg", "componente desconhecido: " + *tp);
    if (!desc->removable) return fail("bad_arg", std::string("componente nao removivel: ") + desc->name);
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);

    beginSceneEdit(*E);
    const bool removed = desc->rem(E->scene.world(), e);
    if (removed) commitSceneEdit(*E);
    return okText(std::string("comp.remove ") + desc->name + (removed ? " removido" : " ausente"),
                  "{\"index\":" + std::to_string(e.index) + ",\"type\":" + q(desc->name) + ",\"removed\":" + jb(removed) + "}");
  }});

  reg.add(Command{"obj.set_active", "obj", "ativa ou desativa o objeto (e subarvore): target active=0|1", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"active", true, "0 ou 1"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "active"}, "target");
    const std::string* ac = arg(p, {"target", "active"}, "active");
    if (!tg || !ac) return fail("missing_arg", "uso: obj.set_active <target> <0|1>");
    bool active = true;
    if (!parseBool01(*ac, active)) return fail("bad_arg", "active: 0 ou 1");
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);

    beginSceneEdit(*E);
    E->setHiddenTree(e, !active);
    commitSceneEdit(*E);
    return okText("obj.set_active: " + std::string(active ? "1" : "0"),
                  "{\"index\":" + std::to_string(e.index) + ",\"active\":" + jb(active) + "}");
  }});

  reg.add(Command{"obj.set_locked", "obj", "trava ou destrava o objeto no editor: target locked=0|1", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"locked", true, "0 ou 1"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "locked"}, "target");
    const std::string* lk = arg(p, {"target", "locked"}, "locked");
    if (!tg || !lk) return fail("missing_arg", "uso: obj.set_locked <target> <0|1>");
    bool locked = false;
    if (!parseBool01(*lk, locked)) return fail("bad_arg", "locked: 0 ou 1");
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);

    beginSceneEdit(*E);
    auto& w = E->scene.world();
    if (locked && !w.has<Locked>(e)) w.add<Locked>(e, Locked{});
    else if (!locked && w.has<Locked>(e)) w.remove<Locked>(e);
    commitSceneEdit(*E);
    return okText("obj.set_locked: " + std::string(locked ? "1" : "0"),
                  "{\"index\":" + std::to_string(e.index) + ",\"locked\":" + jb(locked) + "}");
  }});

  reg.add(Command{"obj.set_layer", "obj", "define a RenderLayer do objeto (por id ou nome): target layer", Perm::Edit,
                  {Arg{"target", true, "nome ou indice"}, Arg{"layer", true, "id ou nome da camada"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target", "layer"}, "target");
    const std::string* ly = arg(p, {"target", "layer"}, "layer");
    if (!tg || !ly) return fail("missing_arg", "uso: obj.set_layer <target> <layer>");
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);

    const RenderLayerDef* def = nullptr;
    long long lid = -1;
    if (parseInt(*ly, lid) && lid >= 0 && lid < static_cast<long long>(kMaxRenderLayers)) {
      def = E->projSettings.renderLayers.findById(static_cast<std::uint32_t>(lid));
    } else {
      def = E->projSettings.renderLayers.findByName(trim(*ly));
    }
    if (!def) return fail("not_found", "camada nao encontrada: " + *ly);

    beginSceneEdit(*E);
    E->setEntityRenderLayer(e, def->id);
    commitSceneEdit(*E);
    return okText("obj.set_layer: " + def->name + " (" + std::to_string(def->id) + ")",
                  "{\"index\":" + std::to_string(e.index) + ",\"layerId\":" + std::to_string(def->id) + ",\"layerName\":" + q(def->name) + "}");
  }});
}

// Comandos de selecao basica: ler e definir a selecao.
static void registerSelectionCommands(console_cmd::Registry& reg, Editor& ed) {
  using namespace detail;
  Editor* E = &ed;

  // ================================================================== Grupo 19 (basico): Selecao
  reg.add(Command{"select.get", "select", "retorna o objeto e o elemento de UI selecionados", Perm::Read, {},
                  [E](const Parsed&) -> Result {
    const auto& w = std::as_const(E->scene.world());
    const bool hasSel = w.alive(E->selected);
    const std::string nm = hasSel ? entityName(w, E->selected) : std::string();
    const std::string idxJson = hasSel ? std::to_string(E->selected.index) : std::string("null");
    const std::string uiCanvas = w.alive(E->selectedUiElem.canvas) ? std::to_string(E->selectedUiElem.canvas.index) : std::string("null");
    return okText(hasSel ? ("select.get: " + nm + " #" + std::to_string(E->selected.index)) : "select.get: (nenhum)",
                  "{\"selectedIndex\":" + idxJson + ",\"name\":" + q(nm) +
                  ",\"uiElem\":{\"canvas\":" + uiCanvas + ",\"index\":" + std::to_string(E->selectedUiElem.index) + "}}");
  }});

  reg.add(Command{"select.set", "select", "seleciona um objeto (vazio ou none limpa a selecao)", Perm::Edit,
                  {Arg{"target", false, "nome ou indice"}},
                  [E](const Parsed& p) -> Result {
    const std::string* tg = arg(p, {"target"}, "target");
    if (!tg || trim(*tg).empty() || lower(trim(*tg)) == "none" || lower(trim(*tg)) == "null") {
      E->selected = {};
      E->selectedUiElem = {};
      E->requestViews();
      return okText("select.set: (nenhum)", "{\"selectedIndex\":null,\"name\":\"\"}");
    }
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(*E, *tg, e, err)) return fail("not_found", err);
    E->selected = e;
    E->selectedUiElem = {};
    E->requestViews();
    const std::string nm = entityName(E->scene.world(), e);
    return okText("select.set: " + nm + " #" + std::to_string(e.index),
                  "{\"selectedIndex\":" + std::to_string(e.index) + ",\"name\":" + q(nm) + "}");
  }});
}

// Comandos de desfazer e refazer.
static void registerUndoRedoCommands(console_cmd::Registry& reg, Editor& ed) {
  using namespace detail;
  Editor* E = &ed;

  // ================================================================== Grupo 20: Undo / Redo
  reg.add(Command{"undo.status", "undo", "estado da pilha de desfazer/refazer", Perm::Read, {},
                  [E](const Parsed&) -> Result {
    const bool cu = E->undoStack.canUndo(), cr = E->undoStack.canRedo();
    const std::size_t uc = E->undoStack.undoCount(), rc = E->undoStack.redoCount();
    return okText("undo.status: undo=" + std::to_string(uc) + " redo=" + std::to_string(rc),
                  "{\"canUndo\":" + std::string(jb(cu)) + ",\"canRedo\":" + jb(cr) +
                  ",\"undoCount\":" + std::to_string(uc) + ",\"redoCount\":" + std::to_string(rc) + ",\"fileUndoCount\":0}");
  }});

  reg.add(Command{"undo.run", "undo", "desfaz N passos (padrao 1) usando o mesmo UndoStack do Ctrl+Z", Perm::Edit,
                  {Arg{"steps", false, "1..100 (padrao 1)"}},
                  [E](const Parsed& p) -> Result {
    if (E->playing) return fail("error", "nao e possivel desfazer durante o Play");
    long long steps = 1;
    if (const std::string* s = arg(p, {"steps"}, "steps")) {
      if (!parseInt(*s, steps) || steps < 1 || steps > 100) return fail("bad_arg", "steps: inteiro de 1 a 100");
    }
    long long undone = 0;
    for (long long i = 0; i < steps; ++i) {
      if (!E->undo()) break;
      ++undone;
    }
    return okText("undo.run: " + std::to_string(undone) + " passo(s)",
                  "{\"undone\":" + std::to_string(undone) + ",\"undoCount\":" + std::to_string(E->undoStack.undoCount()) +
                  ",\"redoCount\":" + std::to_string(E->undoStack.redoCount()) + "}");
  }});

  reg.add(Command{"redo.run", "undo", "refaz N passos (padrao 1) usando o mesmo UndoStack do Ctrl+Y", Perm::Edit,
                  {Arg{"steps", false, "1..100 (padrao 1)"}},
                  [E](const Parsed& p) -> Result {
    if (E->playing) return fail("error", "nao e possivel refazer durante o Play");
    long long steps = 1;
    if (const std::string* s = arg(p, {"steps"}, "steps")) {
      if (!parseInt(*s, steps) || steps < 1 || steps > 100) return fail("bad_arg", "steps: inteiro de 1 a 100");
    }
    long long redone = 0;
    for (long long i = 0; i < steps; ++i) {
      if (!E->redo()) break;
      ++redone;
    }
    return okText("redo.run: " + std::to_string(redone) + " passo(s)",
                  "{\"redone\":" + std::to_string(redone) + ",\"undoCount\":" + std::to_string(E->undoStack.undoCount()) +
                  ",\"redoCount\":" + std::to_string(E->undoStack.redoCount()) + "}");
  }});
}

void registerSceneCommands(console_cmd::Registry& reg, Editor& ed) {
  registerSceneFileCommands(reg, ed);
  registerObjectCommands(reg, ed);
  registerTransformCommands(reg, ed);
  registerComponentCommands(reg, ed);
  registerSelectionCommands(reg, ed);
  registerUndoRedoCommands(reg, ed);
}

}  // namespace editor::scene_cmds
