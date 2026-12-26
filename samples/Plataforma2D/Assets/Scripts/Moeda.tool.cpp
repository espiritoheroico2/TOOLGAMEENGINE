// Moeda: um sensor (Rigidbody 2D com "Trigger"). Some quando o heroi encosta e avisa o placar (bloco "moeda" do Narrative).
#include "tool/core/script.hpp"
#include <string.h>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* evento) {
  const char* quem = tool::entered(evento);
  if (!quem || strcmp(quem, "Heroi") != 0) return;
  tool::Object(ctx, "Heroi").send("moeda");
  tool::Object(ctx).active = false;
}
