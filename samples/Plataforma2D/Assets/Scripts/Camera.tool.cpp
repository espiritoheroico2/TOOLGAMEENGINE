// Camera 2D: segue o heroi com suavidade, sem mostrar fora da fase, e move os fundos mais devagar (profundidade).
#include "tool/core/script.hpp"
#include <math.h>

//[visible]
float minX = 1.0f;
//[visible]
float maxX = 74.0f;
//[visible]
float suavidade = 6.0f;

static float prende(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float heroi[3];
  if (!ctx->lookupPos(ctx->host, "Heroi", heroi)) return;
  const float k = 1.0f - expf(-suavidade * dt);
  ctx->pos[0] += (prende(heroi[0] + 1.5f, minX, maxX) - ctx->pos[0]) * k;
  ctx->pos[1] += (prende(heroi[1] + 0.8f, 3.4f, 6.0f) - ctx->pos[1]) * k;
  const float x = ctx->pos[0], y = ctx->pos[1];
  tool::Object(ctx, "Ceu").position(x, y, -9.0f);
  tool::Object(ctx, "Montanhas").position(6.0f + x * 0.85f, 2.6f + (y - 3.4f) * 0.8f, -8.0f);
  tool::Object(ctx, "Colinas").position(14.0f + x * 0.6f, 0.3f + (y - 3.4f) * 0.5f, -7.0f);
}
