// ToolEngine - jeito facil de escrever scripts, por cima de script.hpp. Opcional: a forma crua continua valendo, e as duas
// podem ser usadas no mesmo arquivo. So cabecalho, sem alocar memoria: custa o mesmo que chamar a ABI direto.
//   ON_START { game("score") = 0; }
//   ON_UPDATE(dt) { me.x += moveX() * 5 * dt; if (pressed("jump")) play("jump"); }
//   ON_EVENT(ev) { if (ev == "start_game") changeSceneOnLoad("Jogo", {.fade = Black}); }   // o fade e opcional
#pragma once
#include "tool/core/easy/base.hpp"
#include "tool/core/easy/canvas.hpp"
#include "tool/core/easy/input.hpp"
#include "tool/core/easy/objects.hpp"
#include "tool/core/easy/scene.hpp"
#include "tool/core/easy/time.hpp"

#define ON_START                                                                  \
  static void toolStart(tool::Me& me);                                            \
  extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* c) {         \
    tool::detail::Frame f(c); tool::Me me(c); toolStart(me); }                    \
  static void toolStart([[maybe_unused]] tool::Me& me)
#define ON_UPDATE(dt)                                                             \
  static void toolUpdate(tool::Me& me, float dt);                                 \
  extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* c, float d) { \
    tool::detail::Frame f(c); tool::Me me(c); toolUpdate(me, d < 0.05f ? d : 0.05f); } \
  static void toolUpdate([[maybe_unused]] tool::Me& me, float dt)
#define ON_EVENT(ev)                                                              \
  static void toolEvent(tool::Me& me, tool::Event ev);                            \
  extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* c, const char* n) { \
    tool::detail::Frame f(c); tool::Me me(c); toolEvent(me, tool::Event{n}); }    \
  static void toolEvent([[maybe_unused]] tool::Me& me, tool::Event ev)

using namespace tool;
