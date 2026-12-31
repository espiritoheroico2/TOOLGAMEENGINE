// Autoteste do que um jogo 2D espera do Play: encostar avisa, o sensor deixa passar e apagar no contato nao quebra nada.
#pragma once

#include "editor_state.hpp"
#include "fx.hpp"
#include "view_overlays.hpp"

#include <algorithm>
#include <cmath>

namespace editor {

struct Game2DProbe {
  Editor& ed;
  // Caixa de 1 m com a Tool "On Collision" no modo pedido (-1 = sem Tool).
  tool::Entity box(const char* name, float x, float y, float mass, bool sensor, int mode) {
    const tool::Entity e = ed.makeSprite(name, x, y, 0.f);
    RigidBody2DComp body;
    body.mass = mass;
    body.sensor = sensor;
    ed.scene.world().add<RigidBody2DComp>(e, body);
    if (mode >= 0) {
      ToolsComp tools;
      tools.count = 1;
      tools.items[0].kind = static_cast<int>(ToolKind::OnCollision);
      tools.items[0].mode = mode;
      ed.scene.world().add<ToolsComp>(e, tools);
    }
    return e;
  }
  void script(tool::Entity e, const std::string& code) {
    ed.attachScript(e);
    writeScript(ed.project, ed.scene.world().get<ScriptComp>(e)->path, code);
  }
  float topSpeed(const char* name, int frames) {   // maior velocidade para cima
    float top = -1000.f;
    for (int i = 0; i < frames; ++i) {
      ed.tick(1.0 / 60.0);
      const auto it = ed.play.phys2d.indexOf.find(ed.findByName(name).index);
      if (it != ed.play.phys2d.indexOf.end()) top = std::max(top, ed.play.phys2d.rb[it->second].velocity.y);
    }
    return top;
  }
};

// O mesmo script no corpo 2D e no 3D: le velocidade e chao, conta quem encostou e apaga a moeda.
inline constexpr const char* kGame2DScript = R"C(#include "tool/core/script.hpp"
#include <string.h>
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  tool::Object self(ctx);
  const bool flat = strcmp(ctx->name, "G2Hero") == 0;
  self.game.set(flat ? "chao2" : "chao3", self.body.grounded() ? 1.0f : 0.0f);
  const char* fall = flat ? "queda2" : "queda3";
  if (self.body.velocityY() < self.game.get(fall)) self.game.set(fall, self.body.velocityY());
}
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* event) {
  tool::Object self(ctx);
  if (const char* other = tool::entered(event)) {
    tool::Object o(ctx, other);
    if (o.hasTag("G2Coins")) { self.game.add("moedas", 1); o.destroy(); }
    else self.game.add(strcmp(ctx->name, "G2Hero") == 0 ? "encostou2" : "encostou3", 1);
  }
  if (tool::left(event)) self.game.add("saiu", 1);
}
)C";

template <class Check>
inline void runGame2DScriptChecks(Editor& ed, Game2DProbe& probe, Check&& check) {
  clearScene(ed.scene, true);
  ed.sceneInfo.narrative.clear();
  probe.box("G2Floor", 0.f, 0.f, 0.f, false, -1);
  probe.script(probe.box("G2Hero", 0.f, 5.f, 1.f, false, -1), kGame2DScript);
  ed.scene.world().addTag(probe.box("G2Coin", 0.f, 3.f, 0.f, true, -1), ed.scene.tag("G2Coins"));
  probe.box("G2Air", 0.f, 3.8f, 0.f, true, -1);   // o heroi atravessa: entra e sai
  probe.box("G2Gate", 0.f, 1.8f, 0.f, true, -1);   // sensor que fica: entra e nao sai, porque o heroi para em cima do chao
  PhysicsComp still, falls;
  still.body = 0; falls.body = 1;
  ed.scene.world().add<PhysicsComp>(ed.makeMesh("G3Floor", 0, 50.f, 0.f, 0.f), still);
  const tool::Entity box3 = ed.makeMesh("G3Hero", 0, 50.f, 3.f, 0.f);
  ed.scene.world().add<PhysicsComp>(box3, falls);
  probe.script(box3, kGame2DScript);
  const std::size_t h0 = tool::debug().history().size();
  ed.startPlay();
  (void)uiFormat(ed, "Moedas {moedas}");   // a cena aparece antes do primeiro ON_START: ainda nao e erro de digitacao
  bool sameFrame = false, known = true;
  for (int i = 0; i < 120; ++i) {
    const bool had = ed.scene.world().alive(ed.findByName("G2Coin"));
    ed.tick(1.0 / 60.0);
    const bool has = ed.scene.world().alive(ed.findByName("G2Coin"));
    if (had && !has) sameFrame = uiFormat(ed, "{moedas}") == "1";
  }
  const auto v = [&](const char* n) { const auto it = ed.vars.find(n); if (it == ed.vars.end()) known = false; return it == ed.vars.end() ? -99.f : it->second; };
  std::string seen;   // na falha, mostra o que o script leu
  for (const char* n : {"chao2", "queda2", "chao3", "queda3", "moedas", "encostou2", "saiu", "encostou3"}) seen += std::string(" ") + n + "=" + std::to_string(v(n));
  check(v("chao2") == 1.f && v("queda2") < -3.f && v("chao3") == 1.f && v("queda3") < -3.f && known, ("script_reads_velocity_and_ground_2d_and_3d:" + seen).c_str());
  check(v("moedas") == 1.f && v("encostou2") == 3.f && v("saiu") == 1.f && v("encostou3") == 1.f, ("script_receives_enter_and_exit: each contact arrives once, in 2D and in 3D:" + seen).c_str());
  check(sameFrame, "script_variable_reaches_the_canvas_same_frame");
  (void)uiFormat(ed, "Vidas {vidaz}");
  (void)uiFormat(ed, "Vidas {vidaz}");
  int warned = 0;
  const auto hist = tool::debug().history();
  for (std::size_t i = std::min(h0, hist.size()); i < hist.size(); ++i) warned += hist[i].code == "TOOL-W171";
  check(warned == 1, "canvas_unknown_variable_warns_once");
  ed.stopPlay();
}

// BUG-017: entradas de Menu, List, Inventory e ListContainer devem expandir {nome} via ed.vars.
template <class Check>
inline void runCanvasEntryFormatChecks(Editor& ed, Check&& check) {
  ed.vars["ammo"] = 12.f;
  ed.vars["hp"] = 80.f;
  CanvasComp cv = FullCanvas();
  auto addWidget = [&](UiKind k, const char* entry) {
    UiElem& el = cv.items[cv.count++];
    el.kind = static_cast<int>(k);
    el.w = 0.4f; el.h = 0.4f; el.entryCount = 1;
    ser::copyStr(el.entries[0], sizeof el.entries[0], entry);
  };
  addWidget(UiKind::Menu, "Ammo {ammo}");
  addWidget(UiKind::List, "HP {hp}");
  addWidget(UiKind::Inventory, "{ammo}");
  addWidget(UiKind::ListContainer, "Bag {hp}");
  game_view_panel::Cell cell;
  view_overlays::drawCanvas(ed, cv, {0.f, 0.f, 800.f, 600.f}, false, -1, {}, cell);
  auto hasText = [&](const char* expected) {
    for (const view::Shape& s : cell.overlay.shapes()) {
      if (s.kind == view::ShapeKind::Text && s.text == expected) return true;
    }
    return false;
  };
  check(hasText("Ammo 12") && hasText("HP 80") && hasText("12") && hasText("Bag 80"),
        "canvas: {var} expands inside Menu, List, Inventory and ListContainer entries");
}

template <class Check>
inline void runGame2DChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  Game2DProbe probe{ed};
  const float* g = ed.sceneInfo.physics.gravity;
  check(g[0] == 0.f && g[1] == -9.81f && g[2] == 0.f, "2D game checks start with straight gravity: no earlier test left it changed");

  clearScene(ed.scene, true);
  probe.box("G2Floor", 0.f, 0.f, 0.f, false, -1);
  probe.box("G2Ball", 0.f, 2.f, 3.f, false, 3);   // quica a 5 m/s, com massa 3: a velocidade nao pode depender da massa
  ed.startPlay();
  const float up = probe.topSpeed("G2Ball", 90);
  check(up > 4.f && up < 6.f, "on_collision_tool_works_in_2d: the bounce tool throws the body up at its speed");
  check(ed.play.phys2d.world->GetCollisionEvents().empty(), "on_collision_tool_works_in_2d: the 2D events do not pile up");
  ed.stopPlay();

  clearScene(ed.scene, true);
  probe.box("G2Hero", 0.f, 2.f, 1.f, false, 1);   // apaga em quem encosta
  probe.box("G2CoinA", -0.4f, 0.f, 0.f, true, 2);   // e a moeda tambem se apaga: dois pedidos para o mesmo objeto
  probe.box("G2CoinB", 0.4f, 0.f, 0.f, true, 2);
  ed.startPlay();
  for (int i = 0; i < 90; ++i) ed.tick(1.0 / 60.0);
  const auto alive = [&](const char* name) { return ed.scene.world().alive(ed.findByName(name)); };
  check(alive("G2Hero") && !alive("G2CoinA") && !alive("G2CoinB"), "contact_2d_survives_destroyed_object: both coins leave and the hero stays");
  const Transform* t = ed.scene.world().get<Transform>(ed.findByName("G2Hero"));
  check(t && t->pos[1] < -1.f, "contact_2d_survives_destroyed_object: the hero fell through the sensors");
  ed.stopPlay();

  // Ponte que some: quem dormia em cima cai; ligada outra vez, volta a segurar.
  clearScene(ed.scene, true);
  probe.box("G2Bridge", 0.f, 0.f, 0.f, false, -1);
  probe.box("G2Hero", 0.f, 1.2f, 1.f, false, -1);
  const auto heroY = [&] { const Transform* tr = ed.scene.world().get<Transform>(ed.findByName("G2Hero")); return tr ? tr->pos[1] : -100.f; };
  ed.startPlay();
  probe.topSpeed("G2Hero", 120);
  const float rest = heroY();
  ed.setActiveByName("G2Hero", false);
  probe.topSpeed("G2Hero", 30);
  const float hidden = heroY();
  ed.setActiveByName("G2Hero", true);
  probe.topSpeed("G2Hero", 30);
  check(rest > 0.9f && std::fabs(hidden - rest) < 0.02f && std::fabs(heroY() - rest) < 0.05f, "inactive_2d_body_leaves_the_physics: it waits where it was and comes back");
  ed.setActiveByName("G2Bridge", false);
  probe.topSpeed("G2Hero", 60);
  check(heroY() < rest - 1.f, "inactive_2d_body_leaves_the_physics: a hidden bridge no longer holds anyone");
  ed.stopPlay();

  const std::string narrative = ed.sceneInfo.narrative;
  const std::string sceneName = ed.sceneInfo.name, sceneScript = ed.sceneInfo.script;
  // O script escreve depois do tickNarrative; o grafo recolhe no quadro seguinte e nao pode gravar o valor velho por cima.
  ed.sceneInfo.name = "G2Score"; ed.sceneInfo.narrative.clear(); ed.sceneInfo.script.clear();
  const bool graph = ed.ensureSceneCode();
  ed.startPlay();
  ed.tick(1.0 / 60.0);
  ed.vars["score"] = 5.f;
  for (int i = 0; i < 5; ++i) ed.tick(1.0 / 60.0);
  const float kept = ed.vars["score"];
  ed.uiEvents.push_back("add_score");
  ed.tick(1.0 / 60.0);
  check(graph && kept == 5.f && ed.vars["score"] == 6.f, "script_variable_survives_the_narrative");
  ed.stopPlay();
  ed.sceneInfo.narrative.clear(); ed.sceneInfo.script.clear();

  runGame2DScriptChecks(ed, probe, check);
  runCanvasEntryFormatChecks(ed, check);
  ed.sceneInfo.name = sceneName; ed.sceneInfo.script = sceneScript;
  ed.sceneInfo.narrative = narrative;
  ed.restoreState(before);
}

}  // namespace editor
