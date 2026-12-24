// Corpos de editor_scripts.hpp (scripts durante o Play).
#include "editor_scripts.hpp"
#include "frame_input.hpp"
#include "play_body_sync.hpp"

#include <SDL3/SDL.h>
#include "script_check.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <string_view>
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
  scriptHost.readLoose = [this](const std::string& n) { return ragdollLoose(*this, findByName(n)); };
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
        std::memcpy(t->pos, p, sizeof p); std::memcpy(t->rot, r, sizeof r); std::memcpy(t->scale, s, sizeof s);
      }
    }
  }
}

void Editor::tickScripts(float dt) {
  if (!scriptHost.isOpen()) return;
  auto& w = scene.world();
  scriptHost.setTime(scriptHost.now_ + static_cast<double>(dt));
  fillScriptInput();
  for (size_t i = 0; i < scriptDelayed.size();) {   // destroy com atraso
    scriptDelayed[i].second -= dt;
    if (scriptDelayed[i].second > 0.f) { ++i; continue; }
    const tool::Entity t = findByName(scriptDelayed[i].first);
    scriptDelayed.erase(scriptDelayed.begin() + static_cast<std::ptrdiff_t>(i));
    if (w.alive(t)) destroy(t);
  }
  for (auto& up : scriptHost.instances()) scriptCall(*up, 2, dt, std::string());
  applyScriptCmds();
  scriptHost.found.clear();   // o guardado vale so ate aplicar os comandos deste quadro
}

tool::Entity Editor::spawnCopy(const std::string& name, const std::string& newName, const float* pos) {
  auto& w = scene.world();
  const tool::Entity t = findByName(name);
  if (!w.alive(t)) return tool::Entity{};
  // "name" pode ser a referencia do proprio objeto: o Narrative recebe o nome do modelo.
  const Name* tn = std::as_const(w).get<Name>(t);
  const std::string templateName = tn ? std::string(tn->text) : name;
  const ScriptComp* orig = w.get<ScriptComp>(t);
  const std::string origPath = orig ? std::string(orig->path) : std::string();
  const tool::Entity c = duplicate(t);
  if (!newName.empty()) if (Name* nm = w.get<Name>(c)) ser::copyStr(nm->text, sizeof nm->text, newName);
  if (pos) if (Transform* tr = w.get<Transform>(c)) std::memcpy(tr->pos, pos, sizeof tr->pos);
  // A copia usa o MESMO arquivo de script (sem criar arquivos novos durante o Play): o clone roda em contexto proprio.
  if (ScriptComp* sc = w.get<ScriptComp>(c); sc && !origPath.empty()) {
    if (std::string(sc->path) != origPath) { std::error_code ec; fs::remove(project.resolve(std::string(sc->path)), ec); }
    ser::copyStr(sc->path, sizeof sc->path, origPath);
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

// Pedidos de componente: so os tipos seguros de trocar durante o Play (corpo de fisica e luz exigem novo Play).
void Editor::applyScriptCmds() {
  using K = ScriptHost::CmdKind;
  auto& w = scene.world();
  for (int pass = 0; pass < 8 && !scriptHost.cmds.empty(); ++pass) {
    std::vector<ScriptHost::Cmd> batch;
    batch.swap(scriptHost.cmds);
    for (const ScriptHost::Cmd& c : batch) {
      switch (c.kind) {
        case K::Send: sendEvent(c.a, c.b); break;
        case K::SetActive: setActiveByName(c.a, c.flag); break;
        case K::Instantiate: spawnCopy(c.a, c.b, c.flag ? c.v : nullptr); break;
        case K::Destroy:
          if (c.delay > 0.f) { scriptDelayed.push_back({c.a, c.delay}); break; }
          { const tool::Entity t = findByName(c.a); if (w.alive(t)) destroy(t); }
          break;
        case K::AddComp:
        case K::RemoveComp: {
          const tool::Entity t = findByName(c.a);
          if (!w.alive(t)) break;
          tool::ToolObject object = scene.object(t);
          const bool add = c.kind == K::AddComp;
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
            tool::logWarn("addComponent/removeComponent: '" + c.b + "' is not available from scripts (MeshRenderer, AudioSource, ParticleFxComp, PhysicsComp, CameraComp).");
          }
          break;
        }
        case K::SetPos: {
          const tool::Entity t = findByName(c.a);
          if (!w.alive(t)) break;
          if (Transform* tr = scene.object(t).component<Transform>()) {
            moveBody(play, t, tr->pos, tr->rot, c.v, tr->rot);
            std::memcpy(tr->pos, c.v, sizeof tr->pos);
          }
          break;
        }
        case K::SetRot: {
          const tool::Entity t = findByName(c.a);
          if (!w.alive(t)) break;
          if (Transform* tr = scene.object(t).component<Transform>()) {
            moveBody(play, t, tr->pos, tr->rot, tr->pos, c.v);
            std::memcpy(tr->rot, c.v, sizeof tr->rot);
          }
          break;
        }
        case K::Motor:
        case K::Drive:
        case K::Ragdoll:
        case K::Fly: applyLinkCmd(*this, c); break;
        case K::SetVel:
        case K::AddImpulse: {
          const tool::Entity t = findByName(c.a);
          if (!w.alive(t)) break;
          const bool vel = c.kind == K::SetVel;
          if (!(vel ? setBodyVelocity(play, t, c.v) : addBodyImpulse(play, t, c.v)))
            scriptHost.warn(nullptr, "TOOL-S010", std::string(vel ? "setVelocity" : "addImpulse") + ": o objeto '" + scriptHost.labelOf(c.a) +
                "' nao tem corpo dinamico neste Play (Inspector > Physics > Dynamic; copias criadas durante o Play nao tem corpo)");
          break;
        }
        case K::SetColor: {
          const tool::Entity t = findByName(c.a);
          if (!w.alive(t)) break;
          if (MeshRenderer* mr = scene.object(t).component<MeshRenderer>()) for (int i = 0; i < 3; ++i) mr->color[i] = std::clamp(c.v[i], 0.f, 1.f);
          break;
        }
        case K::SetMat: {   // setMaterialValue: so as propriedades aceitas pelo host (ver cbSetMat)
          const tool::Entity t = findByName(c.a);
          if (!w.alive(t)) break;
          MeshRenderer* mr = scene.object(t).component<MeshRenderer>();
          if (!mr) break;
          if (c.b == "roughness") mr->roughness = std::clamp(c.v[0], 0.f, 1.f);
          else if (c.b == "metallic") mr->metallic = std::clamp(c.v[0], 0.f, 1.f);
          else if (c.b == "emissive") mr->emissiveIntensity = std::max(0.f, c.v[0]);
          else if (c.b == "opacity") mr->opacity = std::clamp(c.v[0], 0.f, 1.f);
          break;
        }
      }
    }
  }
  if (!scriptHost.cmds.empty()) {
    tool::logWarn("Scripts: too many chained events in one frame; the rest was dropped.");
    scriptHost.cmds.clear();
  }
}

} // namespace editor
