// Corpos de scene_logic.hpp (codigo da cena e Narrative no Play).
#include "physics2d_events.hpp"
#include "scene_logic.hpp"
#include "narrative_codegen.hpp"
#include "play_sound.hpp"
#include "script.hpp"
#include "scene_flow.hpp"

#include <algorithm>

#include <unordered_map>

namespace editor {

namespace {
// Fila de eventos emitidos pelo bloco "emit" do Narrative (separada de uiEvents para nao re-disparar tickNarrative).
struct Emitted { std::string event, target; };
std::unordered_map<const Editor*, std::vector<Emitted>> gNarrEmitted;
std::unordered_map<const Editor*, std::vector<Emitted>> gNarrContacts;   // event = "enter:<outro>", target = de quem e a batida

// Quem recebe um evento: "*" (todos), "tag:<tag>" ou o nome de um objeto.
std::vector<tool::Entity> eventTargets(Editor& ed, const std::string& to) {
  auto& w = ed.scene.world();
  std::vector<tool::Entity> dest;
  if (to == "*") w.eachEntity([&](tool::Entity e) { dest.push_back(e); });
  else if (to.rfind("tag:", 0) == 0) {
    const tool::TagId id = ed.scene.tags().find(to.substr(4));
    if (id != tool::kInvalidIndex) w.eachEntity([&](tool::Entity e) { if (w.tagMask(e).test(id)) dest.push_back(e); });
  } else if (const tool::Entity e = ed.findByName(to); w.alive(e)) dest.push_back(e);
  return dest;
}

void callScripts(Editor& ed, const std::vector<tool::Entity>& dest, const std::string& ev) {
  for (std::size_t i = 0; i < ed.scriptHost.instances().size(); ++i) {
    auto& in = *ed.scriptHost.instances()[i];
    const auto same = [&](tool::Entity d) { return d.index == in.entity && d.generation == in.gen; };
    if (std::any_of(dest.begin(), dest.end(), same)) ed.scriptCall(in, 1, 0.f, ev);
  }
}

tool::Entity resolveNarrativeTarget(Editor& ed, const std::string& target) {
  return ed.findByName(target);
}

bool applyNarrativeTransformOrParam(Editor& ed, const std::string& name, const std::string& arg) {
  const bool isVec = (name == "setPos" || name == "setRot" || name == "setScale");
  if (name != "select" && !isVec && name != "getParam") return false;
  auto& w = ed.scene.world();
  const size_t bar = arg.find('|');
  const std::string targetName = arg.substr(0, bar);
  const tool::Entity t = resolveNarrativeTarget(ed, targetName);
  if (name == "select") {
    if (w.alive(t)) ed.selected = t;
    else tool::logWarn("[narrative] select: object '" + targetName + "' not found");
    return true;
  }
  if (bar == std::string::npos) {
    tool::logWarn("[narrative] " + name + ": invalid argument '" + arg + "' (missing '|')");
    return true;
  }
  if (!w.alive(t)) {
    tool::logWarn("[narrative] " + name + ": object '" + targetName + "' not found");
    return true;
  }
  const std::string rest = arg.substr(bar + 1);
  if (isVec) {
    float v[3] = {};
    if (!narrative_code::detail::parseNarrativeVec3(rest, v)) {
      tool::logWarn("[narrative] " + name + ": invalid vector '" + rest + "' (expected x,y,z, with a dot for decimals)");
      return true;
    }
    if (auto* tr = w.get<Transform>(t)) {
      float* dst = (name == "setPos") ? tr->pos : (name == "setRot") ? tr->rot : tr->scale;
      dst[0] = v[0]; dst[1] = v[1]; dst[2] = v[2];
    } else {
      tool::logWarn("[narrative] " + name + ": object '" + targetName + "' has no Transform");
    }
    return true;
  }
  const size_t bar2 = rest.find('|');
  if (bar2 == std::string::npos) {
    tool::logWarn("[narrative] getParam: invalid argument '" + arg + "' (expected Object|param|var)");
    return true;
  }
  const std::string param = rest.substr(0, bar2), varName = rest.substr(bar2 + 1);
  if (varName.empty()) {
    tool::logWarn("[narrative] getParam: empty variable name in '" + arg + "'");
    return true;
  }
  float val = 0.f;
  if (param == "active") val = w.has<Inactive>(t) ? 0.f : 1.f;
  else if (const auto* tr = std::as_const(w).get<Transform>(t)) {
    if (param == "pos.x") val = tr->pos[0]; else if (param == "pos.y") val = tr->pos[1]; else if (param == "pos.z") val = tr->pos[2];
    else if (param == "rot.x") val = tr->rot[0]; else if (param == "rot.y") val = tr->rot[1]; else if (param == "rot.z") val = tr->rot[2];
    else if (param == "scale.x") val = tr->scale[0]; else if (param == "scale.y") val = tr->scale[1]; else if (param == "scale.z") val = tr->scale[2];
    else { tool::logWarn("[narrative] getParam: unknown param '" + param + "'"); return true; }
  } else {
    tool::logWarn("[narrative] getParam: object '" + targetName + "' has no Transform");
    return true;
  }
  ed.vars[varName] = val;
  if (ed.narrRun && ed.narrRun->rt) ed.narrRun->rt->setVar(varName, static_cast<double>(val));
  return true;
}
} // namespace

// Garante grafo + codigo da cena (cria se faltar). Retorna true se algo foi criado.
bool Editor::ensureSceneCode() {
  if (!safeName(sceneInfo.name)) return false;
  bool made = false;
  if (sceneInfo.narrative.empty()) sceneInfo.narrative = sceneGraphRel(sceneInfo.name);
  if (sceneInfo.script.empty()) sceneInfo.script = sceneScriptRel(sceneInfo.name);
  const fs::path g = project.resolve(sceneInfo.narrative);
  if (!g.empty() && !fs::exists(g)) {
    static const char* kDefault = R"({"version":1,"variables":{"score":{"type":"number","value":0}},"nodes":[
 {"id":"start1","type":"start","x":40,"y":40},
 {"id":"log1","type":"action","name":"log","arg":"Scene started","x":300,"y":40},
 {"id":"click1","type":"trigger","event":"add_score","mode":"reactivable","x":40,"y":200},
 {"id":"save1","type":"savepoint","slot":"slot1","x":300,"y":200}],
 "links":[{"from":"start1","to":"log1"},{"from":"click1","to":"save1"}]})";
    made |= writeTextFile(g, kDefault);
  }
  const fs::path sp = project.resolve(sceneInfo.script);
  if (!sp.empty() && !fs::exists(sp) && scriptPathOk(project, sceneInfo.script)) {
    made |= writeScript(project, sceneInfo.script,
      "// Scene code for \"" + sceneInfo.name + "\" - attached to the scene automatically.\n"
      "// When you press Play, the engine runs this scene's Narrative Controller graph:\n//   " + sceneInfo.narrative + "\n"
      "// Triggers: Start (once), Update (every frame), Create (object name). Blocks: SavePoint / LoadPoint.\n"
      "// Game UI buttons fire a Narrative event with the same name as the button's \"Event name\".\n"
      "export function start(scene) {\n  scene.runNarrative(\"" + sceneInfo.narrative + "\");\n}\n\n"
      "export function update(scene, dt) {\n  // per-frame code for this scene (the script runtime is planned; the graph already runs natively)\n}\n");
  }
  return made;
}

void Editor::openSceneNarrative() {
  if (sceneInfo.narrative.empty()) return;
  const fs::path g = project.resolve(sceneInfo.narrative);
  if (!g.empty() && narrative.path() != g.string()) narrative.open(g.string());
  narrative.setScene(sceneInfo.name); // bloco padrao da cena (nome da cena, indestrutivel)
}

// Tambem resolve o alvo de comando de script (referencia do proprio objeto); ver script_targets.hpp.
tool::Entity Editor::findByName(const std::string& n) {
  return findScriptTarget<Name, tool::Entity>(scene.world(), n, scriptHost.found, nameIndex);
}

void queueNarrativeContacts(Editor& ed, const std::vector<BodyContact>& contacts) {
  if (contacts.empty() || !ed.narrRun || !ed.narrRun->rt->wantsContacts()) return;
  const auto& w = std::as_const(ed.scene.world());
  const auto nameOf = [&](tool::Entity e) { const Name* n = w.alive(e) ? w.get<Name>(e) : nullptr; return std::string(n ? n->text : ""); };
  for (const BodyContact& c : contacts) gNarrContacts[&ed].push_back({(c.enter ? "enter:" : "exit:") + nameOf(c.other), nameOf(c.self)});
}

void Editor::startNarrative() {
  narrRun.reset();
  gNarrEmitted[this].clear();   // sobra de outro Play ou da cena anterior, mesmo que esta nao tenha grafo
  gNarrContacts[this].clear();
  if (sceneInfo.narrative.empty()) return;
  const fs::path g = project.resolve(sceneInfo.narrative);
  if (g.empty()) return;
  tool::Json graph;
  if (narrative.path() == g.string()) graph = narrative.graph();   // o que esta na tela (inclusive sem salvar)
  else {
    std::string text;
    const bool read = readTextFile(g, text);
    const auto j = read ? tool::Json::parse(text) : std::nullopt;
    if (!j) {
      tool::debug().report("TOOL-W209", tool::Severity::Warning, (read ? "Narrative: invalid graph file: " : "Narrative: could not read the graph file: ") + sceneInfo.narrative);
      return;
    }
    graph = *j;
  }
  auto run = std::make_unique<NarrRun>(); std::string err;
  if (!tool::narr::Compiler().compile(graph, run->prog, err)) { statusLine = "Narrative: " + err; tool::logError(statusLine); return; }
  run->rt = std::make_unique<tool::narr::Runtime>(run->prog);
  tool::narr::Runtime* rt = run->rt.get();
  rt->setActionHandler([this](const std::string& name, const std::string& arg) { narrativeAction(name, arg); });
  rt->setEmitHandler([this](const std::string& ev, const std::string& to) { gNarrEmitted[this].push_back({ev, to}); });
  rt->setSaveHandler([this, rt](const std::string& slot) { if (!safeName(slot)) return; const fs::path p = project.root / "Saves" / (slot + ".save.json"); std::error_code ec; fs::create_directories(p.parent_path(), ec); if (rt->saveToFile(p.string())) tool::logInfo("Narrative: saved " + slot); });
  narrRun = std::move(run);
  for (size_t i = 0; i < rt->varNames().size(); ++i) {   // variavel que ja existe veio da cena anterior: ela vence o valor inicial
    const std::string& n = rt->varNames()[i];
    if (const auto [it, fresh] = vars.try_emplace(n, static_cast<float>(rt->varAt(i))); !fresh) rt->setVar(n, static_cast<double>(it->second));
  }
  rt->fire("Start");
  syncNarrativeVars();
}

void Editor::syncNarrativeVars() {
  if (!narrRun) return;
  const auto& names = narrRun->rt->varNames();
  for (size_t i = 0; i < names.size(); ++i) vars[names[i]] = static_cast<float>(narrRun->rt->varAt(i));
}

// Leva ao grafo o que o jogo mudou neste quadro. A lista fica pronta antes: um gatilho pode mudar outra variavel, e o
// valor antigo dela, ainda em `vars`, nao pode apagar essa mudanca.
template <class Vars>
static void applyGameVars(tool::narr::Runtime& rt, const Vars& vars) {
  std::vector<std::pair<std::string, double>> changed;
  const auto& names = rt.varNames();
  for (size_t i = 0; i < names.size(); ++i)
    if (const auto it = vars.find(names[i]); it != vars.end() && it->second != static_cast<float>(rt.varAt(i)))
      changed.emplace_back(names[i], static_cast<double>(it->second));
  for (const auto& [name, value] : changed) rt.setVar(name, value);
}

// events: eventos de UI (botoes) deste quadro. Ordem: variaveis da UI -> narrativa, eventos, Update, carregamento pendente, variaveis -> UI.
void Editor::tickNarrative(float dt, const std::vector<std::string>& events) {
  if (!narrRun) return;
  tool::narr::Runtime& rt = *narrRun->rt;
  applyGameVars(rt, vars);
  rt.beginTick();
  for (const std::string& ev : events) rt.fire(ev);
  rt.fire("Update"); rt.update(static_cast<double>(dt));
  { std::vector<std::string> pend; pend.swap(narrPending); for (const std::string& ev : pend) rt.fire(ev); }   // eventos das acoes send/spawn, fora do update
  { std::vector<Emitted> hits; hits.swap(gNarrContacts[this]); for (const Emitted& h : hits) rt.fireContact(h.event, h.target); }
  if (const std::string slot = rt.takePendingLoad(); !slot.empty() && safeName(slot)) {
    const fs::path p = project.root / "Saves" / (slot + ".save.json");
    if (rt.loadFromFile(p.string())) tool::logInfo("Narrative: loaded " + slot); else tool::logWarn("Narrative: no valid save in slot '" + slot + "'");
  }
  syncNarrativeVars();
}

// O texto do evento e o que o usuario escreveu no botao ou no bloco. O Narrative ja o recebeu em tickNarrative.
void Editor::deliverUiEvents(const std::vector<std::string>& evs) {
  const auto toEveryone = [this](const std::string& ev) {
    if (ev.empty()) return;
    for (std::size_t i = 0; i < scriptHost.instances().size(); ++i) scriptCall(*scriptHost.instances()[i], 1, 0.f, ev);
  };
  for (const std::string& ev : evs) toEveryone(ev);
  // Eventos emitidos pelo Narrative via "emit" (no Start ou no tickNarrative) chegam aos scripts no mesmo quadro,
  // sem passar por uiEvents nem voltar para tickNarrative/narrPending (evita re-disparo e loop infinito).
  if (auto it = gNarrEmitted.find(this); it != gNarrEmitted.end() && !it->second.empty()) {
    std::vector<Emitted> emitted;
    emitted.swap(it->second);
    for (const Emitted& e : emitted) {
      if (e.target.empty() || e.target == "*") { toEveryone(e.event); continue; }
      const std::vector<tool::Entity> dest = eventTargets(*this, e.target);
      if (dest.empty()) scriptHost.warn(nullptr, "TOOL-S005", "Narrative emit '" + e.event + "': object '" + e.target + "' not found");
      callScripts(*this, dest, e.event);
    }
  }
}

// Acoes disponiveis nos blocos do grafo (action, spawn, destroy, move, particle, ui, audio, material, camera, dialogue, quest, damage).
// Acoes que ligam ou desligam interface, particulas e som. Falso = a acao nao e desta familia.
static bool applyNarrativeSwitch(Editor& ed, const std::string& name, const std::string& arg) {
  enum class What { Sound, Canvas, Particles };
  static constexpr struct { const char* name; What what; bool on; bool logged; } kSwitches[] = {
      {"audio", What::Sound, true, false},         {"sound_play", What::Sound, true, false},       {"sound_stop", What::Sound, false, false},
      {"ui", What::Canvas, true, true},            {"ui_show", What::Canvas, true, false},         {"ui_hide", What::Canvas, false, false},
      {"particle", What::Particles, true, true},   {"particles_on", What::Particles, true, false}, {"particles_off", What::Particles, false, false}};
  const auto* s = std::find_if(std::begin(kSwitches), std::end(kSwitches), [&](const auto& it) { return name == it.name; });
  if (s == std::end(kSwitches)) return false;
  if (s->logged) tool::logInfo("[narrative:" + name + "] " + arg);
  if (s->what == What::Sound) { soundCommand(ed, arg, s->on); return true; }
  auto& w = ed.scene.world();
  const tool::Entity t = resolveNarrativeTarget(ed, arg.substr(0, arg.find('|')));   // "ui" traz "Objeto|texto"
  if (!w.alive(t)) return true;
  if (s->what == What::Canvas) { if (auto* u = w.get<CanvasComp>(t)) u->visible = s->on; }
  else if (auto* p = w.get<ParticleFxComp>(t)) p->emit(s->on);
  return true;
}

// "scene_load" prepara e "scene_change" troca: "Jogo|miniScene=Minigame|fade=black". Falso = outra acao.
static bool applyNarrativeScene(Editor& ed, const std::string& name, const std::string& arg) {
  if (name != "scene_load" && name != "scene_change") return false;
  std::string wrong;
  const scene_flow::Request r = scene_flow::parseRequest(arg, name == "scene_change", &wrong);
  if (!wrong.empty()) tool::logWarn("[narrative] " + name + ": unknown option '" + wrong + "'");
  scene_flow::request(ed, r);
  return true;
}

void Editor::narrativeAction(const std::string& name, const std::string& arg) {
  auto& w = scene.world();
  if (name == "log") tool::logInfo("[narrative] " + arg);
  else if (name == "spawn") spawnCopy(arg);
  else if (name == "destroy") { const tool::Entity t = resolveNarrativeTarget(*this, arg); if (w.alive(t)) destroy(t); }
  else if (name == "send") { const size_t bar = arg.find('|'); sendEvent(arg.substr(0, bar), bar == std::string::npos ? std::string() : arg.substr(bar + 1)); }
  else if (name == "setActive") {
    const size_t bar = arg.find('|'); const std::string v = bar == std::string::npos ? "" : arg.substr(bar + 1);
    const tool::Entity t = resolveNarrativeTarget(*this, arg.substr(0, bar));
    const bool on = (v == "1" || v == "true");
    if (w.alive(t)) { if (on && w.has<Inactive>(t)) w.remove<Inactive>(t); else if (!on && !w.has<Inactive>(t)) w.add<Inactive>(t, Inactive{}); }
  } else if (name == "playSprite") {   // "Heroi|correndo" ou "#0|correndo"
    const size_t bar = arg.find('|');
    const tool::Entity t = resolveNarrativeTarget(*this, arg.substr(0, bar));
    if (w.alive(t)) playSprite(t, bar == std::string::npos ? std::string() : arg.substr(bar + 1), false);
    else tool::logWarn("[narrative] playSprite: object '" + arg.substr(0, bar) + "' not found (use Object|animation)");
  }
  else if (applyNarrativeSwitch(*this, name, arg) || applyNarrativeScene(*this, name, arg)) {}
  else if (name == "move") {
    const size_t bar = arg.find('|');
    const tool::Entity t = resolveNarrativeTarget(*this, arg.substr(0, bar));
    float d[3] = {};
    auto* tr = w.alive(t) ? w.get<Transform>(t) : nullptr;
    if (!tr) tool::logWarn("[narrative] move: object '" + arg.substr(0, bar) + "' not found or without Transform");
    else if (bar == std::string::npos || !narrative_code::detail::parseNarrativeVec3(arg.substr(bar + 1), d))
      tool::logWarn("[narrative] move: invalid argument '" + arg + "' (expected Object|x,y,z, with a dot for decimals)");
    else for (int i = 0; i < 3; ++i) tr->pos[i] += d[i];
  } else if (applyNarrativeTransformOrParam(*this, name, arg)) {
  } else if (name == "material" || name == "camera" || name == "dialogue" || name == "quest" || name == "damage") {
    tool::logInfo("[narrative:" + name + "] " + arg);
  }
  else tool::logWarn("[narrative] unknown action '" + name + "'");
}

// Um objeto foi criado durante o Play: dispara "Create:<nome>" (e "Create:<modelo>" se veio de um spawn) e "Create".
// Entra na fila: o disparo acontece depois do quadro (nao reentra no runtime que pode estar executando).
void Editor::onCreated(tool::Entity e, const std::string& templateName) {
  if (!narrRun || !scene.world().alive(e)) return;
  if (const auto* n = scene.world().get<Name>(e)) narrPending.push_back(std::string("Create:") + n->text);
  if (!templateName.empty()) narrPending.push_back("Create:" + templateName);
  narrPending.push_back("Create");
}

// "send": evento para um objeto pelo nome, por "tag:<tag>" ou "*" (todos). Entrega na fila do objeto (scripts leem)
// e tambem dispara gatilhos do Narrative com o mesmo nome.
void Editor::sendEvent(const std::string& to, const std::string& ev) {
  if (ev.empty()) return;
  if (ev.size() > 64) { scriptHost.warn(nullptr, "TOOL-S015", "sendEvent: the event '" + ev.substr(0, 24) + "...' has more than 64 characters and was not sent"); return; }
  const std::vector<tool::Entity> dest = eventTargets(*this, to);
  for (tool::Entity e : dest) { auto& q = objectInbox[e.index]; if (q.size() < 64) q.push_back(ev); }
  callScripts(*this, dest, ev);
  narrPending.push_back(ev);
  tool::logInfo("[send] " + ev + " -> " + std::to_string(dest.size()) + " object(s)");
}

// Inspector "Active" e acao "setActive": objeto desativado nao desenha, nao simula, nao tem luz nem sombra.
void Editor::setActiveByName(const std::string& n, bool on) {
  auto& w = scene.world(); const tool::Entity e = findByName(n); if (!w.alive(e)) return;
  if (on) { if (w.has<Inactive>(e)) w.remove<Inactive>(e); }
  else if (!w.has<Inactive>(e)) w.add<Inactive>(e, Inactive{});
}

// Abre os assets da lista da cena. De cada modelo, so as texturas dos nos que algum objeto usa.
void Editor::preloadSceneAssets() {
  std::map<std::string, std::vector<int>> used;
  scene.world().each<MeshRenderer>([&](tool::Entity, MeshRenderer& mr) {
    if (mr.shape == 3 && mr.node >= 0) used[mr.modelPath()].push_back(mr.node);
  });
  for (auto& a : sceneInfo.assets) {
    const auto k = tool::assets::isModelExtension(a) ? 1 : tool::isAudioExtension(fs::path(a).extension().string()) ? 2 : 0;
    if (k == 1 && sceneInfo.twoD) continue;   // cena 2D: malhas 3D (pesadas) nao sao carregadas ao abrir
    if (loadProgress && k != 0) loadProgress("loading " + a);
    if (k == 1) { lib.model(a); lib.loadNodeTextures(a, used[a]); } else if (k == 2) lib.sound(a);
  }
}

} // namespace editor
