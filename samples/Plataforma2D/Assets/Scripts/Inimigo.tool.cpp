// Inimigo: vai e volta em torno do centro. Quem decide se ele machuca ou e derrotado e o script do heroi.
#include "tool/core/script.hpp"
#include <math.h>

//[visible]
float centro = 0.0f;
//[visible]
float alcance = 3.0f;
//[visible]
float velocidade = 2.0f;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (alcance <= 0.0f) return;
  const float volta = 4.0f * alcance;                                          // caminho de ida e volta
  const float t = fmodf(static_cast<float>(ctx->timeNow) * velocidade, volta);
  ctx->pos[0] = centro + (t < volta * 0.5f ? t - alcance : 3.0f * alcance - t);
}
