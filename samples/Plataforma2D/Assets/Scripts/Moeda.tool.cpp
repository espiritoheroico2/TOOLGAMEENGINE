// Moeda: some quando o heroi encosta e avisa o placar (bloco "moeda" do Narrative).
#include "tool/core/script.hpp"
#include <math.h>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float heroi[3];
  if (!ctx->lookupPos(ctx->host, "Heroi", heroi)) return;
  if (fabsf(heroi[0] - ctx->pos[0]) > 0.65f || fabsf(heroi[1] - ctx->pos[1]) > 0.95f) return;
  tool::Object(ctx, "Heroi").send("moeda");
  tool::Object(ctx).active = false;
}
