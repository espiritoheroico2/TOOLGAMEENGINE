// Autoteste da entrada do jogo: scripts leem acoes do Mapa de botoes (tecla, controle e botao do Canvas) e toques.
#pragma once
#include "editor_scripts.hpp"
#include "editor_state.hpp"

#include <cmath>
#include <string>

namespace editor {

inline Transform inputProbeTick(Editor& ed) {
  ed.tick(1.0 / 60.0);
  const Transform* t = ed.scene.world().get<Transform>(ed.findByName("InputProbe"));
  return t ? *t : Transform{};
}

inline bool inputProbeSame(float a, float b) { return std::fabs(a - b) < 1e-3f; }

template <class Check>
inline void checkKeyboardAndPadInput(Editor& ed, tool::Entity e, Check&& check) {
  Transform t = inputProbeTick(ed);
  check(ed.scriptHost.statusOf(e.index, e.generation).rfind("running", 0) == 0 && inputProbeSame(t.pos[0], 0.f),
        "input actions: the script compiles and starts at rest");
  ed.rawInput.keys[7] = true;    // D = moveX+
  ed.rawInput.keys[44] = true;   // Space = jump
  t = inputProbeTick(ed);
  check(inputProbeSame(t.pos[0], 1.f) && inputProbeSame(t.pos[1], 1.f),
        "input actions: the keyboard moves and jumps in the same frame it is pressed");
  t = inputProbeTick(ed);
  check(inputProbeSame(t.pos[1], 1.f), "input actions: pressed lasts one frame only");
  ed.rawInput = tool::RawInput{};
  t = inputProbeTick(ed);
  check(inputProbeSame(t.pos[0], 0.f) && inputProbeSame(t.pos[1], 11.f), "input actions: releasing the key is seen once");

  auto& pad = ed.rawInput.pads[0];
  pad.connected = true;
  pad.axes[0] = -1.f;
  pad.buttons[0] = true;
  t = inputProbeTick(ed);
  check(inputProbeSame(t.pos[0], -1.f) && inputProbeSame(t.pos[1], 12.f),
        "input actions: the gamepad stick and button reach the script");
  ed.rawInput = tool::RawInput{};
  (void)inputProbeTick(ed);   // soltou: 22
}

template <class Check>
inline void checkScreenAndPauseInput(Editor& ed, std::size_t h0, Check&& check) {
  namespace gp = editor::game_pointers;
  using TK = gp::TouchEvent::Kind;
  gp::Out tap;
  tap.pressed = {"jump", "jogar_de_novo"};
  ed.screenInput.feed(tap, {"moveX+"}, false);   // um botao segurado e outro tocado e ja solto
  Transform t = inputProbeTick(ed);
  check(inputProbeSame(t.pos[0], 1.f) && inputProbeSame(t.pos[1], 23.f),
        "input actions: two Canvas buttons work at the same time, even with a quick tap");
  ed.screenInput.feed({}, {}, false);
  t = inputProbeTick(ed);
  check(inputProbeSame(t.pos[0], 0.f) && inputProbeSame(t.pos[1], 33.f),
        "input actions: letting go of the Canvas buttons releases the actions");

  gp::Out fingers;
  fingers.touches = {{TK::Begin, 5, 0.25f, 0.75f}, {TK::Begin, 6, 0.5f, 0.5f}};
  ed.screenInput.feed(fingers, {}, false);
  t = inputProbeTick(ed);
  check(inputProbeSame(t.pos[2], 2.f) && inputProbeSame(t.scale[0], 0.25f) && inputProbeSame(t.scale[1], 0.75f),
        "input actions: the script sees two fingers and where they are");
  fingers.touches = {{TK::End, 5}, {TK::End, 6}};
  ed.screenInput.feed(fingers, {}, false);
  (void)inputProbeTick(ed);
  t = inputProbeTick(ed);
  check(inputProbeSame(t.pos[2], 0.f), "input actions: the touches end");

  ed.paused = true;
  fingers.touches = {{TK::Begin, 7, 0.5f, 0.5f}};
  fingers.pressed = {"jump"};
  ed.screenInput.feed(fingers, {}, true);
  (void)inputProbeTick(ed);
  ed.paused = false;
  t = inputProbeTick(ed);
  check(inputProbeSame(t.pos[1], 33.f) && inputProbeSame(t.pos[2], 0.f),
        "input actions: what starts while paused does not act later");

  bool warned = false;
  const auto history = tool::debug().history();
  for (std::size_t i = h0; i < history.size(); ++i) warned = warned || history[i].code == "TOOL-S012";
  check(warned && inputProbeSame(t.pos[0], 0.f), "input actions: an action that is not in the Input Map warns (S012)");
}

template <class Check>
inline void runInputActionChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  const InputMap mapBefore = ed.inputMap;
  const bool injectBefore = ed.injectInput;
  clearScene(ed.scene, true);
  ed.selected = {};
  ed.inputMap = InputMap::defaults();
  ed.injectInput = true;
  ed.rawInput = tool::RawInput{};
  const tool::Entity e = ed.makeMesh("InputProbe", 0, 0, 0, 0);
  ed.attachScript(e);
  // x = eixo; y soma 1 por aperto e 10 por soltura; z = toques; a escala guarda a posicao do primeiro toque.
  writeScript(ed.project, ed.scene.world().get<ScriptComp>(e)->path,
      "#include \"tool/core/script.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {\n"
      "  tool::Object self(ctx);\n"
      "  ctx->pos[0] = self.input.axis(\"moveX\");\n"
      "  if (self.input.pressed(\"jump\")) ctx->pos[1] += 1.0f;\n"
      "  if (self.input.released(\"jump\")) ctx->pos[1] += 10.0f;\n"
      "  ctx->pos[2] = 0.0f;\n"
      "  for (int i = 0; auto t = self.input.touch(i); ++i) { ctx->pos[2] += 1.0f; if (i == 0) { ctx->scale[0] = t.x; ctx->scale[1] = t.y; } }\n"
      "  if (self.input.down(\"naoExiste\")) ctx->pos[0] = 99.0f;\n"
      "}\n");
  const std::size_t h0 = tool::debug().history().size();

  ed.startPlay();
  checkKeyboardAndPadInput(ed, e, check);
  checkScreenAndPauseInput(ed, h0, check);
  ed.stopPlay();
  ed.rawInput = tool::RawInput{};
  ed.injectInput = injectBefore;
  ed.inputMap = mapBefore;
  ed.applyInputMap();
  ed.restoreState(before);
}

}  // namespace editor
