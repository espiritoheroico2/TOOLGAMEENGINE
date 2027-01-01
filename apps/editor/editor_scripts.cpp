// Corpos de editor_scripts.hpp (scripts durante o Play).
#include "editor_scripts.hpp"
#include "canvas_hud_play.hpp"
#include "frame_input.hpp"
#include "physics2d_events.hpp"
#include "play_body_active.hpp"
#include "play_body_sync.hpp"
#include "play_queries.hpp"
#include "play_sound.hpp"
#include "scene_flow.hpp"
#include "script_children.hpp"

#include <SDL3/SDL.h>
#include "script_check.hpp"
#include "script_package.hpp"
#include "script_statics.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <memory>
#include <set>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace editor {

ScriptHost::Entry Editor::scriptEntryFor(tool::Entity e) {
  ScriptHost::Entry en;
  auto& w = scene.world();
  const ScriptComp* sc = w.get<ScriptComp>(e);
  const Name* n = w.get<Name>(e);
  en.entity = e.index; en.gen = e.generation;
  en.name = n ? std::string(n->text) : std::string("object");
  en.enabled = sc && sc->enabled;
  if (en.enabled) {
    const std::string sp(sc->path);
    en.path = sp;
    if (sp.size() >= 3 && sp.compare(sp.size() - 3, 3, ".js") == 0) {
      en.enabled = false;
      tool::logWarn("[" + en.name + "] Script JS legado ignorado (" + sp + "): converta para C++ (.tool.cpp).");
    } else if (!readScript(project, sp, en.source)) {
      en.enabled = false;
      tool::logWarn("Script file missing for '" + en.name + "': " + sp);
    }
  }
  // O modelo intocado do Entity Manager nao faz nada: nao vale uma DLL nem a espera do compilador no Play.
  if (en.source == entityManagerTemplate()) en.enabled = false;
  // M9: o valor das variaveis //[visible] editado no Inspector entra no codigo (so em memoria; mesma linha, sem mudar numeros de linha).
  if (en.enabled) if (const ScriptVars* sv = w.get<ScriptVars>(e)) en.source = applyScriptVars(en.source, *sv);
  return en;
}

std::vector<std::string> sceneScriptSources(const Project& project) {
  std::set<std::string> out;
  for (const std::string& name : project.listScenes()) {
    tool::Scene scene;
    SceneFile info;
    if (!loadSceneFile(project, scene, name, info)) continue;   // cena ilegivel nao abre no jogo tambem
    scene.world().eachRead<ScriptComp>([&](tool::Entity e, const ScriptComp& sc) {
      std::string text;
      if (!sc.enabled || !readScript(project, sc.path, text) || text == entityManagerTemplate()) return;
      if (const ScriptVars* sv = std::as_const(scene.world()).get<ScriptVars>(e)) text = applyScriptVars(text, *sv);
      out.insert(std::move(text));
    });
  }
  return {out.begin(), out.end()};
}

// Leituras da ABI 8: corpo, tags e variaveis do jogo.
static void bindScenes(Editor& ed) {
  ScriptHost& host = ed.scriptHost;
  host.requestScene = [&ed](const ToolSceneRequest& in) {
    const auto text = [](const char* s) { return std::string(s ? s : ""); };
    scene_flow::Request r;
    r.target = text(in.scene); r.id = in.id; r.change = in.change != 0;
    r.mini = text(in.miniScene); r.image = text(in.image); r.music = text(in.music);
    std::copy(std::begin(in.fade), std::end(in.fade), r.fade);
    r.leaveTime = in.leaveTime; r.minTime = in.minTime;
    return scene_flow::request(ed, std::move(r));
  };
  host.readSceneProgress = [&ed] { return scene_flow::progress(ed); };
  host.writeCanvasText = [&ed](const std::string& canvas, const std::string& element, const std::string& text) {
    return scene_flow::setCanvasText(ed, canvas, element, text);
  };
  // O indice e desta ligacao: cada Play liga de novo e comeca vazio.
  host.readChild = [&ed, parts = std::make_shared<ScriptChildren>()](const std::string& owner, const std::string& name) {
    return parts->find(ed, owner, name);
  };
  host.commandReticle = [&ed](const std::string& canvas, const std::string& element, int op, float value) {
    return canvas_hud_play::command(ed, canvas, element, op, value);
  };
}

static void bindGameReads(Editor& ed) {
  ScriptHost& host = ed.scriptHost;
  bindScenes(ed);
  host.readBody = [&ed](const std::string& n, float v[3], bool& grounded, int& kind) {
    return readBody(ed.play, ed.findByName(n), v, grounded, kind);
  };
  host.readTag = [&ed](const std::string& n, const std::string& tag) {
    const auto& w = std::as_const(ed.scene.world());
    const auto id = ed.scene.tags().find(tag);
    return id != tool::kInvalidIndex && w.tagMask(ed.findByName(n)).test(id);
  };
  host.readTagged = [&ed](const std::string& tag, int index) {
    const auto& w = std::as_const(ed.scene.world());
    const auto id = ed.scene.tags().find(tag);
    std::string ref;
    if (id == tool::kInvalidIndex) return ref;
    w.eachEntity([&](tool::Entity e) {
      if (ref.empty() && w.tagMask(e).test(id) && !w.isDormant(e) && index-- == 0) ref = scriptRefOf(e.index, e.generation);
    });
    return ref;
  };
  host.readVar = [&ed](const std::string& n, float& v) {
    const auto it = ed.vars.find(n);
    if (it == ed.vars.end()) return false;
    v = it->second;
    return true;
  };
  host.writeVar = [&ed](const std::string& n, float v) { ed.vars[n] = v; };
  host.readParam = [&ed](const std::string& n, const std::string& param, float& outVal) {
    const auto& w = std::as_const(ed.scene.world());
    const tool::Entity t = ed.findByName(n);
    if (!w.alive(t)) return false;
    if (param == "active") { outVal = w.has<Inactive>(t) ? 0.f : 1.f; return true; }
    const Transform* tr = w.get<Transform>(t);
    if (!tr) return false;
    if (param == "pos.x") outVal = tr->pos[0];
    else if (param == "pos.y") outVal = tr->pos[1];
    else if (param == "pos.z") outVal = tr->pos[2];
    else if (param == "rot.x") outVal = tr->rot[0];
    else if (param == "rot.y") outVal = tr->rot[1];
    else if (param == "rot.z") outVal = tr->rot[2];
    else if (param == "scale.x") outVal = tr->scale[0];
    else if (param == "scale.y") outVal = tr->scale[1];
    else if (param == "scale.z") outVal = tr->scale[2];
    else return false;
    return true;
  };
  host.readAction = [&ed](const std::string& n, tool::ActionState& s) { return ed.inputMap.read(ed.input, n, s); };
  host.actionNames = [&ed] { return ed.inputMap.names(); };
  host.castPhysics = [&ed](std::uint32_t index, std::uint32_t gen, const ToolCastQuery& q, ToolCastHit& hit) {
    return castPhysics(ed, tool::Entity{index, gen}, q, hit);
  };
  host.readTouch = [&ed](int i, tool::Touch& t) {
    const auto& all = ed.screenInput.touches();
    if (i < 0 || static_cast<std::size_t>(i) >= all.size()) return false;
    t = all[static_cast<std::size_t>(i)];
    return true;
  };
}

void deliverContacts(Editor& ed, const std::vector<BodyContact>& contacts) {
  if (contacts.empty() || !ed.scriptHost.isOpen()) return;
  std::unordered_map<std::uint32_t, ScriptHost::Inst*> scripts;
  for (auto& in : ed.scriptHost.instances()) if (in->fnEvent) scripts[in->entity] = in.get();
  if (scripts.empty()) return;
  const auto& w = std::as_const(ed.scene.world());
  for (const BodyContact& c : contacts) {
    const auto it = scripts.find(c.self.index);
    if (it == scripts.end() || it->second->gen != c.self.generation || !w.alive(c.other)) continue;
    const Name* n = w.get<Name>(c.other);
    ed.scriptCall(*it->second, 1, 0.f, std::string(c.enter ? "enter:" : "exit:") + (n ? n->text : ""));
  }
  ed.applyScriptCmds();
  ed.scriptHost.found.clear();
}

void Editor::startScripts() {
  scriptDelayed.clear();
  std::vector<ScriptHost::Entry> list;
  scene.world().each<ScriptComp>([&](tool::Entity e, ScriptComp&) { list.push_back(scriptEntryFor(e)); });
  if (!list.empty() && !ScriptHost::compiledIn()) tool::logWarn("This build has no script runtime: scripts will not run.");
  // position("Nome"): le o Transform do objeto no momento da chamada (sem copia extra).
  scriptHost.lookup = [this](const std::string& n, float out[3]) {
    const tool::Entity t = findByName(n);
    if (!scene.world().alive(t)) return false;
    const Transform* tr = scene.world().get<Transform>(t);
    if (!tr) return false;
    std::memcpy(out, tr->pos, sizeof tr->pos);
    return true;
  };
  // Nome de objeto errado em um comando vira aviso TOOL-S005 (sem isso o comando some em silencio).
  // O achado fica guardado para a aplicacao do comando nao varrer a cena outra vez.
  scriptHost.exists = [this](const std::string& n) {
    const tool::Entity t = findByName(n);
    if (!scene.world().alive(t)) return false;
    scriptHost.found[n] = {t.index, t.generation};
    return true;
  };
  bindGameReads(*this);
  scriptHost.readLoose = [this](const std::string& n) { return ragdollLoose(*this, findByName(n)); };
  scriptHost.readSprite = [this](const std::string& n) {
    const tool::Entity t = findByName(n);
    const SpriteRenderer* s = scene.world().alive(t) ? scene.world().get<SpriteRenderer>(t) : nullptr;
    return s && s->animPlaying ? std::string(s->animClip) : std::string();
  };
  scriptHost.readVehicle = [this](const std::string& n, float& speed, float& rpm, int& gear) {
    VehicleState st;
    if (!vehicleState(*this, findByName(n), st)) return false;
    speed = st.speed; rpm = st.rpm; gear = st.gear;
    return true;
  };
  scriptHost.open(list);
  // Verificacao antes do Play: cada problema vai para o Console com o objeto e a linha.
  for (const ScriptHost::Entry& en : list) {
    if (!en.enabled) continue;
    for (const ScriptIssue& is : checkScriptSource(en.source, en.path)) {
      tool::debug().report(is.code.c_str(), is.sev,
                           "[" + en.name + "] line " + std::to_string(is.line) + (is.col > 0 ? ", col " + std::to_string(is.col) : std::string()) + ": " + is.msg,
                           "", is.line);
    }
  }
  std::unordered_map<std::string, int> users;   // static que muda e de todos os objetos com o mesmo arquivo
  for (const ScriptHost::Entry& en : list) {
    int line = 0;
    if (!en.enabled || en.path.empty() || ++users[en.path] != 2) continue;
    if (const std::string var = sharedStatic(en.source, line); !var.empty())
      tool::debug().report("TOOL-S013", tool::Severity::Warning, "[" + en.path + "] line " + std::to_string(line) + ": '" + var +
                           "' e static: todos os objetos com este script dividem o mesmo valor. Para um valor por objeto, use tool::state<T>(ctx).", "", line);
  }
  const auto running = std::count_if(list.begin(), list.end(), [](const ScriptHost::Entry& en) { return en.enabled; });
  if (running > 0) tool::logInfo("Scripts: " + std::to_string(running) + " object(s) with a script loaded for Play.");
}

// Verifica TODOS os scripts da cena (botao "Check scripts" do Console e comando "scripts"). Nao mexe no jogo.
void Editor::checkAllScripts() {
  std::vector<ScriptHost::Entry> list;
  scene.world().each<ScriptComp>([&](tool::Entity e, ScriptComp&) { list.push_back(scriptEntryFor(e)); });
  if (list.empty()) { tool::logInfo("Scripts: no object in the scene has a script."); return; }
  size_t errors = 0, warnings = 0;
  for (const ScriptHost::Entry& en : list) {
    const auto issues = checkScriptSource(en.source, en.path);
    if (issues.empty()) { tool::logInfo("[" + en.name + "] script OK"); continue; }
    for (const ScriptIssue& is : issues) {
      (is.sev == tool::Severity::Error ? errors : warnings)++;
      tool::debug().report(is.code.c_str(), is.sev,
                           "[" + en.name + "] line " + std::to_string(is.line) + (is.col > 0 ? ", col " + std::to_string(is.col) : std::string()) + ": " + is.msg,
                           "", is.line);
    }
  }
  const std::string sum = std::to_string(list.size()) + " script(s): " + std::to_string(errors) + " error(s), " + std::to_string(warnings) + " warning(s)";
  if (errors > 0) tool::logError("Scripts check: " + sum); else tool::logInfo("Scripts check: " + sum);
}

// Entrada do quadro para os scripts: teclas mantidas, teclas pressionadas neste quadro e movimento do mouse.
// Nomes das teclas: script_keys.hpp. Entrada do quadro: frame_input.hpp.
constexpr bool keyIs(const char* name, SDL_Scancode sc) {
  for (const ScriptKey& k : kScriptKeys) if (std::string_view(k.name) == name && k.scancode == static_cast<int>(sc)) return true;
  return false;
}
static_assert(keyIs("A", SDL_SCANCODE_A) && keyIs("Z", SDL_SCANCODE_Z) && keyIs("1", SDL_SCANCODE_1) && keyIs("0", SDL_SCANCODE_0) &&
              keyIs("Enter", SDL_SCANCODE_RETURN) && keyIs("Escape", SDL_SCANCODE_ESCAPE) && keyIs("Backspace", SDL_SCANCODE_BACKSPACE) &&
              keyIs("Tab", SDL_SCANCODE_TAB) && keyIs("Space", SDL_SCANCODE_SPACE) && keyIs("Minus", SDL_SCANCODE_MINUS) &&
              keyIs("Equals", SDL_SCANCODE_EQUALS) && keyIs("LeftBracket", SDL_SCANCODE_LEFTBRACKET) && keyIs("RightBracket", SDL_SCANCODE_RIGHTBRACKET) &&
              keyIs("Backslash", SDL_SCANCODE_BACKSLASH) && keyIs("Semicolon", SDL_SCANCODE_SEMICOLON) && keyIs("Apostrophe", SDL_SCANCODE_APOSTROPHE) &&
              keyIs("Grave", SDL_SCANCODE_GRAVE) && keyIs("Comma", SDL_SCANCODE_COMMA) && keyIs("Period", SDL_SCANCODE_PERIOD) &&
              keyIs("Slash", SDL_SCANCODE_SLASH) && keyIs("CapsLock", SDL_SCANCODE_CAPSLOCK) && keyIs("F1", SDL_SCANCODE_F1) &&
              keyIs("F12", SDL_SCANCODE_F12) && keyIs("Insert", SDL_SCANCODE_INSERT) && keyIs("Home", SDL_SCANCODE_HOME) &&
              keyIs("PageUp", SDL_SCANCODE_PAGEUP) && keyIs("Delete", SDL_SCANCODE_DELETE) && keyIs("End", SDL_SCANCODE_END) &&
              keyIs("PageDown", SDL_SCANCODE_PAGEDOWN) && keyIs("Right", SDL_SCANCODE_RIGHT) && keyIs("Left", SDL_SCANCODE_LEFT) &&
              keyIs("Down", SDL_SCANCODE_DOWN) && keyIs("Up", SDL_SCANCODE_UP) && keyIs("KpDivide", SDL_SCANCODE_KP_DIVIDE) &&
              keyIs("KpMultiply", SDL_SCANCODE_KP_MULTIPLY) && keyIs("KpMinus", SDL_SCANCODE_KP_MINUS) && keyIs("KpPlus", SDL_SCANCODE_KP_PLUS) &&
              keyIs("KpEnter", SDL_SCANCODE_KP_ENTER) && keyIs("Kp1", SDL_SCANCODE_KP_1) && keyIs("Kp0", SDL_SCANCODE_KP_0) &&
              keyIs("KpPeriod", SDL_SCANCODE_KP_PERIOD) && keyIs("Ctrl", SDL_SCANCODE_LCTRL) && keyIs("Ctrl", SDL_SCANCODE_RCTRL) &&
              keyIs("Shift", SDL_SCANCODE_LSHIFT) && keyIs("Shift", SDL_SCANCODE_RSHIFT) && keyIs("Alt", SDL_SCANCODE_LALT) &&
              keyIs("Alt", SDL_SCANCODE_RALT), "script_keys.hpp fora de acordo com o SDL");

void Editor::fillScriptInput() {
  ScriptHost::InputState& in = scriptHost.input;
  in.held.clear(); in.pressed.clear(); in.mouseDx = in.mouseDy = 0.f;
  if (scene_flow::covering(*this)) return;   // no meio de uma troca de cena ninguem joga
  const editor::FrameInput& f = editor::frameInput();
  for (const ScriptKey& k : kScriptKeys) {
    if (f.down(static_cast<SDL_Scancode>(k.scancode))) in.held.push_back(k.name);
    if (f.pressed[k.scancode]) in.pressed.push_back(k.name);
  }
  for (size_t b = 0; b < std::size(kScriptMouseKeys); ++b) {
    if (f.held[b]) in.held.push_back(kScriptMouseKeys[b]);
    if (f.clicked[b]) in.pressed.push_back(kScriptMouseKeys[b]);
  }
  in.mouseDx = f.mdx; in.mouseDy = f.mdy;
}

// Copia o Transform do objeto para o JS, roda start (se preciso), evento ou update, e copia o Transform de volta.
void Editor::scriptCall(ScriptHost::Inst& in, int what, float dt, const std::string& ev) {
  auto& w = scene.world();
  tool::Entity e; e.index = in.entity; e.generation = in.gen;
  if (in.failed || !w.alive(e) || w.has<Inactive>(e)) return;
  const Transform* ct = std::as_const(w).get<Transform>(e);
  if (!ct) return;
  scriptHost.pushTransform(in, ct->pos, ct->rot, ct->scale);
  if (!in.started) scriptHost.callStart(in);
  if (what == 1) scriptHost.callEvent(in, ev);
  else if (what == 2) scriptHost.callUpdate(in, dt);
  if (in.failed) return;
  float p[3], r[3], s[3];
  if (scriptHost.pullTransform(in, p, r, s)) {
    ct = std::as_const(w).get<Transform>(e);
    if (ct && (std::memcmp(ct->pos, p, sizeof p) != 0 || std::memcmp(ct->rot, r, sizeof r) != 0 || std::memcmp(ct->scale, s, sizeof s) != 0)) {
      if (Transform* t = w.get<Transform>(e)) {
        moveBody(play, e, t->pos, t->rot, p, r);
        const bool sized = std::memcmp(t->scale, s, sizeof s) != 0;
        std::memcpy(t->pos, p, sizeof p); std::memcpy(t->rot, r, sizeof r); std::memcpy(t->scale, s, sizeof s);
        if (sized) resizeBody(*this, e);
      }
    }
  }
}

void Editor::tickScripts(float dt) {
  if (!scriptHost.isOpen() || !play.test.on.scripts) return;
  auto& w = scene.world();
  scriptHost.setTime(playSec);   // tempo de jogo: zera a cada Play
  fillScriptInput();
  play.castTraces.clear();
  for (size_t i = 0; i < scriptDelayed.size();) {   // destroy com atraso
    scriptDelayed[i].second -= dt;
    if (scriptDelayed[i].second > 0.f) { ++i; continue; }
    const tool::Entity t = scriptDelayed[i].first;
    scriptDelayed.erase(scriptDelayed.begin() + static_cast<std::ptrdiff_t>(i));
    if (w.alive(t)) destroy(t);
  }
  for (auto& up : scriptHost.instances()) {
    tool::Entity e; e.index = up->entity; e.generation = up->gen;
    float step = dt;
    if (play.detail.scriptTurn(e, step)) scriptCall(*up, 2, step, std::string());
  }
  applyScriptCmds();
  scriptHost.found.clear();   // o guardado vale so ate aplicar os comandos deste quadro
}

tool::Entity Editor::spawnCopy(const std::string& name, const std::string& newName, const float* pos, tool::Entity shooter) {
  auto& w = scene.world();
  const tool::Entity t = findByName(name);
  if (!w.alive(t)) return tool::Entity{};
  if (playing && w.has<tool::scene::ProjectileComp>(t)) { fireProjectile(*this, t, shooter, pos); return tool::Entity{}; }
  // "name" pode ser a referencia do proprio objeto: o Narrative recebe o nome do modelo.
  const Name* tn = std::as_const(w).get<Name>(t);
  const std::string templateName = tn ? std::string(tn->text) : name;
  const tool::Entity c = duplicate(t, true);   // a copia usa o mesmo arquivo de script e roda em contexto proprio
  setHiddenTree(c, false);   // o molde pode ficar desativado, escondido na cena
  if (!newName.empty()) if (Name* nm = w.get<Name>(c)) ser::copyStr(nm->text, sizeof nm->text, newName);
  if (const Name* nm = std::as_const(w).get<Name>(c)) scriptHost.found[nm->text] = {c.index, c.generation};   // comandos seguintes: a copia, nao um xara antigo
  if (pos) if (Transform* tr = w.get<Transform>(c)) std::memcpy(tr->pos, pos, sizeof tr->pos);
  if (playing) {
    joinAnimation(c);
    syncPlayBodies(*this);   // copia nasce com corpo fisico pronto no mesmo quadro
  }
  onCreated(c, templateName);
  if (scriptHost.isOpen() && w.get<ScriptComp>(c)) {
    ScriptHost::Entry en = scriptEntryFor(c);
    scriptHost.add(en);
  }
  return c;
}

// Junta, carro, barco/aviao e ragdoll: quem executa e physics_links.
static void applyLinkCmd(Editor& ed, const ScriptHost::Cmd& c) {
  using K = ScriptHost::CmdKind;
  const tool::Entity t = ed.findByName(c.a);
  if (!ed.scene.world().alive(t)) return;
  bool ok = false;
  const char* what = "";
  if (c.kind == K::Motor) { ok = setJointMotor(ed, t, c.v[0]); what = "setMotor: '%s' nao tem junta do tipo dobradica neste Play"; }
  else if (c.kind == K::Drive) { ok = driveVehicle(ed, t, c.v[0], c.v[1], c.v[2]); what = "drive: '%s' nao tem um veiculo funcionando neste Play"; }
  else if (c.kind == K::Fly) { ok = flyVehicle(ed, t, c.v[0], c.v[1], c.v[2], c.v[3]); what = "fly: '%s' nao tem um aviao ou helicoptero funcionando neste Play"; }
  else { ok = setRagdoll(ed, t, c.v[0] != 0.f); what = "setRagdoll: '%s' nao tem um ragdoll funcionando neste Play"; }
  if (!ok) ed.scriptHost.warn(nullptr, "TOOL-S011", F(what, ed.scriptHost.labelOf(c.a).c_str()));
}

// player.sprite: clipe, lado e velocidade.
static void applySpriteCmd(Editor& ed, const ScriptHost::Cmd& c) {
  const tool::Entity t = ed.findByName(c.a);
  tool::World& w = ed.scene.world();
  if (!w.alive(t)) return;
  if (c.kind == ScriptHost::CmdKind::SpritePlay) { ed.playSprite(t, c.b, c.flag); return; }
  SpriteRenderer* s = w.get<SpriteRenderer>(t);
  if (!s) { ed.scriptHost.warn(nullptr, "TOOL-S011", "sprite: '" + ed.scriptHost.labelOf(c.a) + "' nao tem o componente Sprite"); return; }
  if (c.b == "speed") { s->animSpeed = std::clamp(c.v[0], 0.f, 8.f); return; }
  bool& side = c.b == "flipY" ? s->flipY : s->flipX;
  if (side == (c.v[0] != 0.f)) return;
  side = !side;
  syncSpriteMesh(w, t);
}

namespace {

void applyScriptCompCmd(Editor& ed, tool::Entity t, const ScriptHost::Cmd& c) {
  tool::ToolObject object = ed.scene.object(t);
  const bool add = c.kind == ScriptHost::CmdKind::AddComp;
  if (c.b == "MeshRenderer") {
    if (add) object.tryAdd<MeshRenderer>(MeshRenderer{});
    else object.remove<MeshRenderer>();
  } else if (c.b == "AudioSource") {
    if (add) object.tryAdd<AudioSource>(AudioSource{});
    else object.remove<AudioSource>();
  } else if (c.b == "ParticleFxComp" || c.b == "ParticleComp") {   // "ParticleComp" (nome antigo) continua aceito e vira ParticleFxComp
    if (add) object.tryAdd<ParticleFxComp>(ParticleFxComp{});
    else object.remove<ParticleFxComp>();
  } else if (c.b == "PhysicsComp") {
    if (add) object.tryAdd<PhysicsComp>(PhysicsComp{});
    else object.remove<PhysicsComp>();
  } else if (c.b == "CameraComp") {
    if (add) object.tryAdd<CameraComp>(CameraComp{});
    else object.remove<CameraComp>();
  } else {
    ed.scriptHost.warn(nullptr, "TOOL-S018", "addComponent/removeComponent: '" + c.b + "' nao pode ser trocado por script (use MeshRenderer, AudioSource, ParticleFxComp, PhysicsComp ou CameraComp)");
  }
}

void applyScriptMaterialCmd(Editor& ed, tool::Entity t, const ScriptHost::Cmd& c) {
  using K = ScriptHost::CmdKind;
  MeshRenderer* mr = ed.scene.object(t).component<MeshRenderer>();
  if (!mr) {
    ed.scriptHost.warn(nullptr, "TOOL-S011", std::string(c.kind == K::SetColor ? "color" : "material") + ": '" + ed.scriptHost.labelOf(c.a) + "' nao tem malha");
    return;
  }
  if (c.kind == K::SetColor) {
    for (int i = 0; i < 3; ++i) mr->color[i] = std::clamp(c.v[i], 0.f, 1.f);
  } else if (c.b == "roughness") mr->roughness = std::clamp(c.v[0], 0.f, 1.f);
  else if (c.b == "metallic") mr->metallic = std::clamp(c.v[0], 0.f, 1.f);
  else if (c.b == "emissive") mr->emissiveIntensity = std::max(0.f, c.v[0]);
  else if (c.b == "opacity") mr->opacity = std::clamp(c.v[0], 0.f, 1.f);
}

void applyScriptMotionOrMatCmd(Editor& ed, tool::Entity t, const ScriptHost::Cmd& c) {
  using K = ScriptHost::CmdKind;
  if (c.kind == K::SetPos || c.kind == K::SetRot || c.kind == K::SetScale || c.kind == K::MoveBy) {
    if (Transform* tr = ed.scene.object(t).component<Transform>()) {
      if (c.kind == K::SetPos) { moveBody(ed.play, t, tr->pos, tr->rot, c.v, tr->rot); std::memcpy(tr->pos, c.v, sizeof tr->pos); }
      else if (c.kind == K::SetRot) { moveBody(ed.play, t, tr->pos, tr->rot, tr->pos, c.v); std::memcpy(tr->rot, c.v, sizeof tr->rot); }
      else if (c.kind == K::SetScale) {
        // Fisica precisa ser redimensionada junto com a escala (evita BUG-041).
        const bool sized = std::memcmp(tr->scale, c.v, sizeof tr->scale) != 0;
        std::memcpy(tr->scale, c.v, sizeof tr->scale);
        if (sized) resizeBody(ed, t);
      } else {
        const float nextPos[3] = {tr->pos[0] + c.v[0], tr->pos[1] + c.v[1], tr->pos[2] + c.v[2]};
        moveBody(ed.play, t, tr->pos, tr->rot, nextPos, tr->rot);
        std::memcpy(tr->pos, nextPos, sizeof tr->pos);
      }
    }
    return;
  }
  if (c.kind == K::SetVel || c.kind == K::AddImpulse) {
    const bool vel = c.kind == K::SetVel;
    const auto apply = [&] { return vel ? setBodyVelocity(ed.play, t, c.v) : addBodyImpulse(ed.play, t, c.v); };
    if (!apply() && (syncPlayBodies(ed), !apply()))   // copia deste quadro: o corpo nasce aqui
      ed.scriptHost.warn(nullptr, "TOOL-S010", std::string(vel ? "setVelocity" : "addImpulse") + ": o objeto '" + ed.scriptHost.labelOf(c.a) +
          "' nao tem corpo dinamico neste Play (Inspector > Physics > Dynamic)");
    return;
  }
  applyScriptMaterialCmd(ed, t, c);
}

// Liga e desliga: Canvas, particulas e som.
void applySwitchCmd(Editor& ed, const ScriptHost::Cmd& c) {
  using K = ScriptHost::CmdKind;
  if (c.kind == K::SetSoundPlaying) { soundCommand(ed, c.a, c.flag); return; }
  auto& w = ed.scene.world();
  const tool::Entity t = ed.findByName(c.a);
  if (!w.alive(t)) return;
  const auto missing = [&](const char* what, const char* component) {
    ed.scriptHost.warn(nullptr, "TOOL-S011", std::string(what) + ": '" + ed.scriptHost.labelOf(c.a) + "' nao tem o componente " + component);
  };
  if (c.kind == K::SetCanvasVisible) {
    if (auto* u = w.get<CanvasComp>(t)) u->visible = c.flag; else missing("show/hide", "Canvas");
  } else if (auto* p = w.get<ParticleFxComp>(t)) p->emit(c.flag);
  else missing("particles", "Particle System");
}

// layer("nome") e fov/zoom: a copia do Play guarda os dois componentes, entao o Stop devolve o que era.
void applyViewCmd(Editor& ed, const ScriptHost::Cmd& c) {
  auto& w = ed.scene.world();
  const tool::Entity t = ed.findByName(c.a);
  if (!w.alive(t)) return;
  if (c.kind == ScriptHost::CmdKind::SetLayer) {
    if (const RenderLayerDef* l = ed.projSettings.renderLayers.findByName(c.b)) ed.setEntityRenderLayer(t, l->id);
    else ed.scriptHost.warn(nullptr, "TOOL-S020", "layer: o projeto nao tem a camada de renderizacao '" + c.b + "'");
    return;
  }
  auto* cam = w.get<CameraComp>(t);
  if (!cam) {
    ed.scriptHost.warn(nullptr, "TOOL-S011", "fov/zoom: '" + ed.scriptHost.labelOf(c.a) + "' nao tem o componente Camera");
    return;
  }
  if (c.v[0] > 0.f) cam->fovDeg = std::clamp(c.v[0], 1.f, 170.f);
  if (c.v[1] > 0.f) cam->zoom = std::clamp(c.v[1], 1.f, 40.f);
}

void applySingleScriptCmd(Editor& ed, const ScriptHost::Cmd& c) {
  using K = ScriptHost::CmdKind;
  auto& w = ed.scene.world();
  switch (c.kind) {
    case K::Send: ed.sendEvent(c.a, c.b); break;
    case K::SetActive: ed.setActiveByName(c.a, c.flag); break;
    case K::Instantiate: ed.spawnCopy(c.a, c.b, c.flag ? c.v : nullptr, {c.by, c.byGen}); break;
    case K::Destroy:
      if (const tool::Entity t = ed.findByName(c.a); w.alive(t)) {
        if (c.delay > 0.f) ed.scriptDelayed.push_back({t, c.delay});   // o objeto, nao o nome: outro igual pode nascer na espera
        else ed.destroy(t);
      }
      break;
    case K::AddComp:
    case K::RemoveComp:
      if (const tool::Entity t = ed.findByName(c.a); w.alive(t)) applyScriptCompCmd(ed, t, c);
      break;
    case K::Motor: case K::Drive: case K::Ragdoll: case K::Fly: applyLinkCmd(ed, c); break;
    case K::SpritePlay: case K::SpriteSet: applySpriteCmd(ed, c); break;
    case K::SetLayer: case K::SetLens: applyViewCmd(ed, c); break;
    case K::SetCanvasVisible: case K::SetParticlesPlaying: case K::SetSoundPlaying: applySwitchCmd(ed, c); break;
    case K::SetPos: case K::SetRot: case K::SetScale: case K::MoveBy:
    case K::SetVel: case K::AddImpulse: case K::SetColor: case K::SetMat:
      if (const tool::Entity t = ed.findByName(c.a); w.alive(t)) applyScriptMotionOrMatCmd(ed, t, c);
      break;
  }
}

}  // namespace

// Pedidos de componente: so os tipos seguros de trocar durante o Play (corpo de fisica e luz exigem novo Play).
void Editor::applyScriptCmds() {
  for (int pass = 0; pass < 8 && !scriptHost.cmds.empty(); ++pass) {
    std::vector<ScriptHost::Cmd> batch;
    batch.swap(scriptHost.cmds);
    scriptHost.clearBorn();
    for (const ScriptHost::Cmd& c : batch) applySingleScriptCmd(*this, c);
  }
  if (!scriptHost.cmds.empty()) {
    scriptHost.warn(nullptr, "TOOL-S017", "eventos e copias em cadeia demais num quadro: " + std::to_string(scriptHost.cmds.size()) + " pedido(s) descartado(s). Um evento responde ao outro sem fim?");
    scriptHost.cmds.clear();
  }
}

} // namespace editor
