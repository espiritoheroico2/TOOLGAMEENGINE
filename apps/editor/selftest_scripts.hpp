// Autotestes dos scripts C++ nativos no editor. O primeiro grupo saiu de selftest.hpp.
#pragma once
#include "editor_scripts.hpp"
#include "editor_state.hpp"
#include "frame_input.hpp"
#include "narrative_codegen.hpp"

#include <cmath>
#include <string>

namespace editor {

// Scripts 100% C++ nativos (DLL hot-reload): start/update, Transform direto, evento, erro isolado, Reload, instantiate
template <class Check>
inline void runScriptChecks(Editor& ed, Check&& check) {
  tool::World& w = ed.scene.world();
  const tool::Entity hero = ed.makeMesh("ScrHero", 0, 0, 0, 0);
  const tool::Entity target = ed.makeMesh("ScrTarget", 0, 0, 0, 0);
  const tool::Entity bad = ed.makeMesh("ScrBad", 0, 0, 0, 0);
  ed.attachScript(hero); ed.attachScript(bad);
  const std::string heroPath = w.get<ScriptComp>(hero)->path, badPath = w.get<ScriptComp>(bad)->path;
  writeScript(ed.project, heroPath,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "#include <cstring>\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) { ctx->logInfo(ctx->host, \"start ok\"); }\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[0] += 1.0f; }\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) { if (std::strcmp(name, \"cena3\") == 0) ctx->setPosition(ctx->host, \"ScrTarget\", 4.f, 4.f, 5.f); }\n");
  writeScript(ed.project, badPath, "this is broken C++ syntax {{{;\n");
  ed.startPlay();
  ed.tick(1.0 / 60.0);
  check(std::fabs(w.get<Transform>(hero)->pos[0] - 1.f) < 1e-4f, "native C++ script update moves its object directly");
  check(ed.scriptHost.statusOf(bad.index, bad.generation).rfind("error", 0) == 0, "a C++ script with a compile error stops only itself");
  check(ed.scriptHost.statusOf(hero.index, hero.generation).rfind("running", 0) == 0, "the other native C++ scripts keep running");
  ed.sendEvent("ScrHero", "cena3");
  ed.tick(1.0 / 60.0);
  check(std::fabs(w.get<Transform>(target)->pos[2] - 5.f) < 1e-4f, "ToolScript_OnEvent + setPosition moves another object by name");
  tool::Entity clone = ed.spawnCopy("ScrHero");
  check(w.alive(clone) && ed.scriptHost.statusOf(clone.index, clone.generation) != "not running", "instantiate creates a copy that gets its own C++ script instance");
  check(w.alive(clone) && std::string(w.get<ScriptComp>(clone)->path) == heroPath, "the copy shares the original C++ script file");
  ed.destroy(clone);
  writeScript(ed.project, badPath,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[1] = 2.0f; }\n");
  ed.startScripts();   // hot-reload da DLL
  ed.tick(1.0 / 60.0);
  check(std::fabs(w.get<Transform>(bad)->pos[1] - 2.f) < 1e-4f, "Hot-reload recompiles and reloads the fixed C++ script DLL");
  ed.stopPlay();
  check(!ed.scriptHost.isOpen(), "stopping Play unloads every native C++ script DLL");
  for (const char* n : {"ScrHero", "ScrTarget", "ScrBad"}) ed.destroy(ed.findByName(n));   // o Stop recriou os objetos
}

// BUG-020, BUG-021, BUG-023, BUG-024 e BUG-026: nomes repetidos, comando no mesmo quadro, aviso S005, timeNow zerado e molde desativado.
template <class Check>
inline void runScriptObjectBugChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  ed.selected = {};
  auto& w = ed.scene.world();
  const tool::Entity dup1 = ed.makeMesh("DupObj", 0, 0.f, 0.f, 0.f);
  const tool::Entity dup2 = ed.makeMesh("DupObj", 0, 0.f, 0.f, 0.f);
  ed.attachScript(dup2);
  writeScript(ed.project, w.get<ScriptComp>(dup2)->path,
      "#include \"tool/core/script.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) { tool::Object(ctx).position(7.f, 0.f, 0.f); }\n");

  const tool::Entity molde = ed.makeMesh("Molde", 0, 0.f, 0.f, 0.f);
  w.add<Inactive>(molde, Inactive{});
  ed.attachScript(molde);
  writeScript(ed.project, w.get<ScriptComp>(molde)->path,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) { ctx->pos[1] = 3.f; }\n");

  const tool::Entity spawner = ed.makeMesh("Spawner", 0, 0.f, 0.f, 0.f);
  ed.attachScript(spawner);
  writeScript(ed.project, w.get<ScriptComp>(spawner)->path,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {\n"
      "  float p[3] = {1.f, 0.f, 0.f};\n"
      "  ctx->spawnCopy(ctx->host, \"Molde\", \"Bala1\", p);\n"
      "  ctx->setPosition(ctx->host, \"Bala1\", 5.f, 0.f, 0.f);\n"
      "  ctx->destroyObject(ctx->host, \"NaoExisteDel\", 0.f);\n"
      "  ctx->spawnCopy(ctx->host, \"NaoExisteCopy\", \"X\", nullptr);\n"
      "}\n");

  const tool::Entity clockObj = ed.makeMesh("ClockObj", 0, 0.f, 0.f, 0.f);
  ed.attachScript(clockObj);
  writeScript(ed.project, w.get<ScriptComp>(clockObj)->path,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[2] = static_cast<float>(ctx->timeNow); }\n");

  const size_t h0 = tool::debug().history().size();
  auto hasWarn = [&](const char* code, const char* substr) {
    const auto hist = tool::debug().history();
    for (size_t i = h0; i < hist.size(); ++i)
      if (hist[i].code == code && hist[i].message.find(substr) != std::string::npos) return true;
    return false;
  };
  ed.startPlay();
  for (int i = 0; i < 30; ++i) ed.tick(1.0 / 60.0);
  check(std::fabs(w.get<Transform>(dup1)->pos[0]) < 1e-4f && std::fabs(w.get<Transform>(dup2)->pos[0] - 7.f) < 1e-4f,
        "BUG-020: selfRef targets only the script owner when names repeat");
  const tool::Entity bala = ed.findByName("Bala1");
  check(w.alive(bala) && !w.has<Inactive>(bala) && std::fabs(w.get<Transform>(bala)->pos[0] - 5.f) < 1e-4f &&
        std::fabs(w.get<Transform>(bala)->pos[1] - 3.f) < 1e-4f,
        "BUG-021/BUG-026: spawnCopy from inactive template spawns active and accepts same-frame commands");
  check(hasWarn("TOOL-S005", "destroyObject") && hasWarn("TOOL-S005", "spawnCopy"),
        "BUG-023: destroyObject and spawnCopy with invalid target warn TOOL-S005");
  check(w.get<Transform>(ed.findByName("ClockObj"))->pos[2] > 0.3f, "BUG-024: Play 1 advances script timeNow");
  ed.stopPlay();
  check(ed.scriptHost.now_ == 0.0, "BUG-024: stopPlay resets ScriptHost::now_ to zero");
  ed.startPlay();
  check(ed.scriptHost.now_ == 0.0, "BUG-024: startPlay keeps ScriptHost::now_ at zero before first tick");
  ed.tick(1.0 / 60.0);
  check(w.get<Transform>(ed.findByName("ClockObj"))->pos[2] < 0.05f, "BUG-024: Play 2 restarts script timeNow near zero");
  ed.stopPlay();
  ed.restoreState(before);
}

// Script x fisica, teclas e variaveis [visible] no Play de verdade (DLL compilada, corpo no mundo Newtoon).
template <class Check>
inline void runScriptPlayChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  ed.selected = {};
  const std::string head = "#include \"tool/core/native_script_api.hpp\"\n";
  const std::string start = "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) ";
  const std::string update = "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) ";
  auto body = [&](const char* name, float x, const std::string& code, bool gravity = false) {
    const tool::Entity e = ed.makeMesh(name, 0, x, 20.f, 0.f);
    PhysicsComp p; p.body = 1; p.useGravity = gravity;
    ed.scene.world().add<PhysicsComp>(e, p);
    if (!code.empty()) { ed.attachScript(e); writeScript(ed.project, ed.scene.world().get<ScriptComp>(e)->path, head + code); }
    return e;
  };
  auto pos = [&](const char* name, int axis) {
    const Transform* t = ed.scene.world().get<Transform>(ed.findByName(name));
    return t ? t->pos[axis] : -1000.f;
  };
  (void)body("BodyTele", 0.f, start + "{ ctx->pos[0] = 5.f; }\n");
  (void)body("BodySlide", 20.f, update + "{ ctx->pos[0] += 2.f * dt; }\n", true);
  (void)body("BodyFall", 40.f, "", true);
  (void)body("BodyCmd", 60.f, start + "{ ctx->setPosition(ctx->host, \"BodyFar\", 90.f, 30.f, 0.f); ctx->setVelocity(ctx->host, \"BodyCmd\", 3.f, 0.f, 0.f); ctx->addImpulse(ctx->host, \"NoBody\", 1.f, 0.f, 0.f); }\n");
  (void)body("BodyFar", 80.f, "");
  const tool::Entity noBody = ed.makeMesh("NoBody", 0, 100.f, 20.f, 0.f);
  ed.attachScript(noBody);
  writeScript(ed.project, ed.scene.world().get<ScriptComp>(noBody)->path, head + "//[visible]\nstatic float step = 1.f;\n" + update +
      "{ (void)dt; if (ctx->keyPressed(ctx->host, \"c\")) ctx->pos[2] += step; if (ctx->keyDown(ctx->host, \"Banana\")) ctx->pos[2] = 99.f; }\n");
  ScriptVars* sv = ed.refreshScriptVars(noBody);
  const bool listed = sv && sv->items.size() == 1 && std::string(sv->items[0].name) == "step";
  check(listed, "[visible] on a C++ script variable shows it in the Inspector");
  if (listed) sv->items[0].num = 2.5f;

  const size_t h0 = tool::debug().history().size();
  auto reported = [&](const char* code) { const auto hist = tool::debug().history(); for (size_t i = h0; i < hist.size(); ++i) if (hist[i].code == code) return true; return false; };
  ed.startPlay();
  for (int i = 0; i < 60; ++i) {
    frameInput().pressed[SDL_SCANCODE_C] = i == 10;
    ed.tick(1.0 / 60.0);
  }
  frameInput().pressed[SDL_SCANCODE_C] = false;
  check(std::fabs(pos("BodyTele", 0) - 5.f) < 0.01f, "script teleports a dynamic body and physics keeps it there");
  check(std::fabs(pos("BodySlide", 0) - 22.f) < 0.05f && std::fabs(pos("BodySlide", 1) - pos("BodyFall", 1)) < 0.05f && pos("BodyFall", 1) < 17.f,
        "script moves a dynamic body on X while gravity keeps pulling it on Y");
  check(std::fabs(pos("BodyFar", 0) - 90.f) < 0.01f && std::fabs(pos("BodyFar", 1) - 30.f) < 0.01f, "setPosition moves another dynamic body");
  check(std::fabs(pos("BodyCmd", 0) - 63.f) < 0.2f, "setVelocity moves a dynamic body at that speed");
  check(reported("TOOL-S010"), "addImpulse on an object without a dynamic body warns (S010)");
  check(std::fabs(pos("NoBody", 2) - 2.5f) < 1e-4f, "key C is read (in lower case too) and the Inspector value reaches the C++ script");
  check(reported("TOOL-S004"), "a key name that does not exist warns (S004)");
  ed.stopPlay();
  ed.restoreState(before);
  runScriptObjectBugChecks(ed, check);
}

// BUG-032 e BUG-033: clique de botao do Canvas e emit do Narrative chegam ao script sem loop infinito.
template <class Check>
inline void runCanvasAndNarrativeEventChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  const std::string prevName = ed.sceneInfo.name, prevNarr = ed.sceneInfo.narrative, prevScript = ed.sceneInfo.script;
  clearScene(ed.scene, true);
  ed.selected = {};
  ed.sceneInfo.name = "EvTest"; ed.sceneInfo.narrative = "Narrative/EvTest.narrative.json"; ed.sceneInfo.script.clear();
  const fs::path g = ed.project.resolve(ed.sceneInfo.narrative);
  writeTextFile(g,
    R"({"version":1,"variables":{},"nodes":[
      {"id":"s1","type":"start","x":40,"y":40},
      {"id":"e1","type":"emit","event":"ev_emit","x":220,"y":40},
      {"id":"e3","type":"emit","event":"ev_emit","target":"EvOther","x":220,"y":110},
      {"id":"t1","type":"trigger","event":"ev_emit","mode":"reactivable","x":40,"y":180},
      {"id":"e2","type":"emit","event":"ev_emit","x":220,"y":180}],
      "links":[{"from":"s1","to":"e1"},{"from":"s1","to":"e3"},{"from":"t1","to":"e2"}]})");
  const tool::Entity other = ed.makeMesh("EvOther", 0, 3, 0, 0);   // alvo do e3: o script do EvScr nao pode receber esse
  const tool::Entity scr = ed.makeMesh("EvScr", 0, 0, 0, 0);
  ed.attachScript(scr);
  writeScript(ed.project, ed.scene.world().get<ScriptComp>(scr)->path,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "#include <cstring>\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {\n"
      "  if (std::strcmp(name, \"ev_emit\") == 0) ctx->pos[0] += 1.0f;\n"
      "  if (std::strcmp(name, \"btn_click\") == 0) ctx->pos[1] += 1.0f;\n"
      "}\n");
  ed.attachScript(other);
  writeScript(ed.project, ed.scene.world().get<ScriptComp>(other)->path,
      "#include \"tool/core/easy.hpp\"\nON_START { lockMouse(); }\nON_EVENT(ev) { if (ev == \"ev_emit\") me.x += 1; }\n");
  ed.startPlay();
  ed.uiEvents.push_back("btn_click");
  for (int i = 0; i < 4; ++i) ed.tick(1.0 / 60.0);
  const Transform* tr = ed.scene.world().get<Transform>(ed.findByName("EvScr"));
  check(tr && std::fabs(tr->pos[0] - 1.f) < 1e-4f && ed.uiEvents.empty(),
        "narrative emit reaches ToolScript_OnEvent once without looping back into Narrative");
  check(tr && std::fabs(tr->pos[1] - 1.f) < 1e-4f, "canvas button uiEvents reaches ToolScript_OnEvent");
  const Transform* ot = ed.scene.world().get<Transform>(ed.findByName("EvOther"));
  check(ot && std::fabs(ot->pos[0] - 5.f) < 1e-4f, "narrative emit with a target reaches only that object (once for all, once for the target)");
  check(ed.scriptHost.mouseWanted, "lockMouse: the script asks for the mouse");
  ed.destroy(other);   // some durante a espera do destroy(segundos); outro com o mesmo nome nasce e tem de ficar
  const tool::Entity twin = ed.makeMesh("EvOther", 0, 0, 0, 0);
  ed.scriptHost.cmds.push_back({ScriptHost::CmdKind::Destroy, "EvOther", "", false, 0.05f});
  ed.applyScriptCmds();
  ed.destroy(twin);
  ed.makeMesh("EvOther", 0, 0, 0, 0);
  for (int i = 0; i < 8; ++i) ed.tick(1.0 / 60.0);
  check(ed.scene.world().alive(ed.findByName("EvOther")), "destroy(seconds) never takes a newer object with the same name");
  ed.stopPlay();
  std::error_code ec; fs::remove(g, ec);
  ed.sceneInfo.name = prevName; ed.sceneInfo.narrative = prevNarr; ed.sceneInfo.script = prevScript;
  ed.restoreState(before);
}

// O Stop devolve a cena mesmo quando so um script (sem fisica, animacao ou logica pronta) mexeu nela.
template <class Check>
inline void runPlayRestoreChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  ed.selected = {};
  const tool::Entity e = ed.makeMesh("OnlyScript", 0, 0, 0, 0);
  ed.attachScript(e);
  writeScript(ed.project, ed.scene.world().get<ScriptComp>(e)->path,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[0] += 1.0f; }\n");
  auto x = [&] {
    const Transform* t = ed.scene.world().get<Transform>(ed.findByName("OnlyScript"));
    return t ? t->pos[0] : -1.f;
  };
  ed.startPlay();
  ed.tick(1.0 / 60.0);
  check(std::fabs(x() - 1.f) < 1e-4f, "play restore: the script moves its object during Play");
  const auto rescue = tool::Json::parse(sceneFileText(ed.sceneInfo, ed.play.snapshotJson()));
  check(rescue && (*rescue)["entities"].isArray() && (*rescue)["name"].asString() == ed.sceneInfo.name, "play restore: the recovery text is a complete scene file");
  ed.stopPlay();
  check(std::fabs(x()) < 1e-4f, "play restore: Stop undoes what a script changed in a scene without physics");
  ed.restoreState(before);
  runCanvasAndNarrativeEventChecks(ed, check);
  runNarrativeCodegenParityCheck(ed, check);
  runNarrativeTimingParityCheck(ed, check);
  runColliderRoundTripCheck(ed, check);
}

// BUG-438: o Inspector oferece cinco colisores, e a leitura da cena trocava cilindro e capsula por esfera.
template <class Check>
inline void runColliderRoundTripCheck(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  PhysicsComp pill;
  pill.collider = 4;
  ed.scene.world().add<PhysicsComp>(ed.makeMesh("PillBody", 0, 0, 0, 0), pill);
  ed.restoreState(ed.captureState());
  const PhysicsComp* back = ed.scene.world().get<PhysicsComp>(ed.findByName("PillBody"));
  check(back && back->collider == 4, "scene file: a capsule collider is still a capsule after loading");
  ed.restoreState(before);
}

// O mesmo grafo no Play e no C++ gerado: espera, variavel com histerese (BUG-432) e grupo dao o mesmo resultado.
template <class Check>
inline void runNarrativeTimingParityCheck(Editor& ed, Check&& check) {
  const auto g = tool::Json::parse(
      R"({"version":1,"variables":{"hp":{"value":100},"late":{"value":0},"low":{"value":0},"grp":{"value":0}},"nodes":[
        {"id":"s","type":"start"}, {"id":"d","type":"delay","seconds":0.2}, {"id":"l","type":"add","var":"late","value":1},
        {"id":"v","type":"onvar","var":"hp","op":"<","value":50,"hysteresis":10,"mode":"reactivable"}, {"id":"w","type":"add","var":"low","value":1},
        {"id":"g1","type":"trigger","event":"go","mode":"reactivable","group":1}, {"id":"a1","type":"add","var":"grp","value":1},
        {"id":"g2","type":"trigger","event":"go","mode":"reactivable","group":1}, {"id":"a2","type":"add","var":"grp","value":1}
      ],"links":[{"from":"s","to":"d"},{"from":"d","to":"l"},{"from":"v","to":"w"},{"from":"g1","to":"a1"},{"from":"g2","to":"a2"}]})");
  if (!g) { check(false, "narrative timing parity: graph text"); return; }
  const std::string prevNarr = ed.sceneInfo.narrative;
  for (const bool generated : {false, true}) {
    const UndoState before = ed.captureState();
    clearScene(ed.scene, true);
    ed.vars.clear();
    const std::string rel = "Narrative/TimingParity.narrative.json";
    ed.sceneInfo.narrative = generated ? std::string() : rel;
    writeTextFile(ed.project.resolve(rel), g->dump());
    if (generated) {
      const tool::Entity e = ed.makeMesh("Runner", 0, 0, 0, 0);
      ed.attachScript(e);
      writeScript(ed.project, ed.scene.world().get<ScriptComp>(e)->path, editor::narrative_code::transpile(*g, "timing").cppSource);
      ed.vars["hp"] = 100.f;
    }
    ed.startPlay();
    const auto frames = [&](int n) { for (int i = 0; i < n; ++i) ed.tick(1.0 / 60.0); };
    frames(6);
    const bool early = ed.vars["late"] == 0.f;
    frames(14);
    const bool waited = ed.vars["late"] == 1.f;
    for (const float hp : {40.f, 55.f, 40.f, 70.f, 40.f}) { ed.vars["hp"] = hp; frames(2); }   // 55 nao passa de 50 + 10: nao rearma
    ed.uiEvents.push_back("go"); frames(2);
    ed.uiEvents.push_back("go"); frames(2);
    const std::string who = generated ? "generated C++" : "graph";
    check(early && waited, ("narrative timing parity: a delay after Start waits and fires once, in the " + who).c_str());
    check(ed.vars["low"] == 2.f, ("narrative timing parity: a variable trigger rearms past the hysteresis, in the " + who).c_str());
    check(ed.vars["grp"] == 2.f, ("narrative timing parity: one trigger per group and frame, in the " + who).c_str());
    ed.stopPlay();
    std::error_code ec; fs::remove(ed.project.resolve(rel), ec);
    ed.sceneInfo.narrative = prevNarr;
    ed.restoreState(before);
  }
}

// Paridade Narrative codegen x Play: transpile -> compile -> ScriptHost, incluindo setScale fisico e moveBy.
template <class Check>
inline void runNarrativeCodegenParityCheck(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  const tool::Entity box = ed.makeMesh("Box", 0, 1.f, 2.f, 0.f);
  ed.scene.world().add<PhysicsComp>(box, PhysicsComp{});
  const tool::Entity runner = ed.makeMesh("Runner", 0, 0, 0, 0);
  ed.attachScript(runner);
  const auto g = tool::Json::parse(
      R"({"version":1,"variables":{},"nodes":[
        {"id":"s","type":"start"},
        {"id":"a1","type":"action","name":"setScale","arg":"Box|2,3,4"},
        {"id":"a2","type":"action","name":"move","arg":"Box|1,0,-1"},
        {"id":"a3","type":"action","name":"getParam","arg":"Box|pos.x|bx"}
      ],"links":[{"from":"s","to":"a1"},{"from":"a1","to":"a2"},{"from":"a2","to":"a3"}]})");
  const auto tr = g ? editor::narrative_code::transpile(*g, "parity") : editor::narrative_code::TranspileResult{};
  check(tr.ok, "narrative parity: transpile succeeds");
  writeScript(ed.project, ed.scene.world().get<ScriptComp>(runner)->path, tr.cppSource);
  ed.startPlay();
  ed.tick(1.0 / 60.0);
  const Transform* bt = ed.scene.world().get<Transform>(ed.findByName("Box"));
  check(bt && std::fabs(bt->scale[0] - 2.f) < 1e-4f && std::fabs(bt->scale[1] - 3.f) < 1e-4f && std::fabs(bt->scale[2] - 4.f) < 1e-4f,
        "narrative parity: setScale updates Box scale and physics body");
  check(bt && std::fabs(bt->pos[0] - 2.f) < 1e-4f && std::fabs(bt->pos[2] + 1.f) < 1e-4f,
        "narrative parity: moveBy applies relative offset");
  check(ed.vars.count("bx") && std::fabs(ed.vars["bx"] - 1.f) < 1e-4f,
        "narrative parity: getParam reads Box initial pos.x from start of frame");
  ed.stopPlay();
  ed.restoreState(before);
}

}  // namespace editor
