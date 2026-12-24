// Anda no lugar por 3 s, cai por 4 s e levanta de novo. Enquanto o ragdoll esta solto a fisica manda: o script nao anima.
#include "tool/core/script.hpp"
#include <math.h>

static float relogio = 0.0f;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx*) { relogio = 0.0f; }

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  tool::Object ator(ctx);
  const float antes = relogio;
  relogio = fmodf(relogio + dt, 7.0f);
  if (antes < 3.0f && relogio >= 3.0f) ator.ragdoll.trigger();      // cai
  if (relogio < antes) ator.ragdoll.enable = false;                 // levanta onde caiu
  if (relogio >= 3.0f) return;
  const float passo = 35.0f * sinf(antes * 7.0f);
  tool::Object(ctx, "Coxa E Ator").rotation(passo, 0, 0);
  tool::Object(ctx, "Coxa D Ator").rotation(-passo, 0, 0);
  tool::Object(ctx, "Canela E Ator").rotation(-0.5f * fabsf(passo), 0, 0);
  tool::Object(ctx, "Canela D Ator").rotation(-0.5f * fabsf(passo), 0, 0);
  tool::Object(ctx, "Braco E Ator").rotation(-passo, 0, 0);
  tool::Object(ctx, "Braco D Ator").rotation(passo, 0, 0);
}
