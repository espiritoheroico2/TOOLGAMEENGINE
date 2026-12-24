// Heroi: A/D ou setas andam, Espaco/W/seta para cima pula (segurar pula mais alto), R recomeca.
// O placar fica no Narrative: aqui so saem avisos (moeda, inimigo, dano, chegada, recomecar).
#include "tool/core/script.hpp"
#include <math.h>
#include <stdio.h>

//[visible]
float velocidade = 6.0f;
//[visible]
float pulo = 12.5f;

static const int kMoedas = 19, kInimigos = 4;
static const float kChegada = 79.0f, kQueda = -5.0f;
static const float kVolta[][2] = {{-4.0f, 0.7f}, {16.5f, 0.7f}, {31.2f, 1.7f}, {42.2f, 0.7f}, {64.2f, 0.7f}};   // onde renasce em cada chao

static bool livre = true, inimigoVivo[kInimigos];
static float antes[2], noChao = 0.0f, folga = 0.0f, pedido = 0.0f, protegido = 0.0f;
static int desenho = 0;

static bool tecla(ToolScriptCtx* c, const char* a, const char* b) { return c->keyDown(c->host, a) || c->keyDown(c->host, b); }
static bool apertou(ToolScriptCtx* c, const char* a) { return c->keyPressed(c->host, a); }

static void mostra(ToolScriptCtx* ctx, int qual) {   // 1 parado, 2 correndo, 3 pulando, 0 nenhum (piscando)
  if (qual == desenho) return;
  static const char* kNomes[] = {"Heroi parado", "Heroi correndo", "Heroi pulando"};
  if (desenho) tool::Object(ctx, kNomes[desenho - 1]).active = false;
  if (qual) tool::Object(ctx, kNomes[qual - 1]).active = true;
  desenho = qual;
}

static void vaiPara(ToolScriptCtx* ctx, float x, float y) {
  ctx->pos[0] = antes[0] = x;
  ctx->pos[1] = antes[1] = y;
  tool::Object(ctx).body.velocity(0, 0, 0);
  noChao = folga = pedido = 0.0f;
}

static void comeca() {
  livre = true;
  protegido = 0.0f;
  for (bool& v : inimigoVivo) v = true;
}

static void inimigos(ToolScriptCtx* ctx, float vy) {
  tool::Object self(ctx);
  for (int i = 0; i < kInimigos; ++i) {
    char nome[24];
    float p[3];
    snprintf(nome, sizeof nome, "Inimigo %d", i + 1);
    if (!inimigoVivo[i] || !ctx->lookupPos(ctx->host, nome, p)) continue;
    const float dx = ctx->pos[0] - p[0], dy = ctx->pos[1] - p[1];
    if (fabsf(dx) > 0.8f || fabsf(dy) > 0.98f) continue;
    if (vy < -1.0f && dy > 0.45f) {                       // caiu em cima: derrota e quica
      inimigoVivo[i] = false;
      tool::Object(ctx, nome).active = false;
      self.body.velocity(0, 9.0f, 0);
      self.send("inimigo");
    } else if (protegido <= 0.0f) {
      protegido = 1.5f;
      self.body.velocity(dx < 0 ? -7.0f : 7.0f, 7.0f, 0);
      self.send("dano");
    }
  }
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  comeca();
  desenho = 1;
  antes[0] = ctx->pos[0];
  antes[1] = ctx->pos[1];
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* evento) {
  if (evento[0] == 'p') livre = false;                    // "parar": acabou o jogo
  if (evento[0] != 'r') return;                           // "recomecar"
  char nome[24];
  for (int i = 1; i <= kMoedas; ++i) { snprintf(nome, sizeof nome, "Moeda %d", i); tool::Object(ctx, nome).active = true; }
  for (int i = 1; i <= kInimigos; ++i) { snprintf(nome, sizeof nome, "Inimigo %d", i); tool::Object(ctx, nome).active = true; }
  comeca();
  vaiPara(ctx, kVolta[0][0], kVolta[0][1]);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (dt <= 0.0f) return;
  tool::Object self(ctx);
  if (apertou(ctx, "R")) { self.send("recomecar"); return; }

  // A ABI nao le velocidade nem contato: saem do quanto o corpo andou. Parado em Y por 50 ms = no chao.
  const float vx = (ctx->pos[0] - antes[0]) / dt, vy = (ctx->pos[1] - antes[1]) / dt;
  antes[0] = ctx->pos[0];
  antes[1] = ctx->pos[1];
  noChao = fabsf(vy) < 0.4f ? noChao + dt : 0.0f;
  folga = noChao > 0.05f ? 0.1f : folga - dt;             // ainda pula logo depois de sair da beirada
  protegido -= dt;

  float quer = 0.0f;
  if (livre) quer = (tecla(ctx, "D", "Right") ? 1.0f : 0.0f) - (tecla(ctx, "A", "Left") ? 1.0f : 0.0f);
  if (protegido < 1.2f) self.body.impulse((quer * velocidade - vx) * fminf(1.0f, 12.0f * dt), 0, 0);   // massa 1; o empurrao do dano dura 0,3 s
  if (quer != 0.0f) ctx->scale[0] = quer;                 // vira o desenho

  const bool segura = tecla(ctx, "Space", "W") || tecla(ctx, "Up", "Up");
  pedido = livre && (apertou(ctx, "Space") || apertou(ctx, "W") || apertou(ctx, "Up")) ? 0.12f : pedido - dt;
  if (pedido > 0.0f && folga > 0.0f) {
    self.body.impulse(0, pulo, 0);
    pedido = folga = noChao = 0.0f;
  } else if (vy > 4.0f && !segura && protegido <= 0.0f) {
    self.body.impulse(0, -40.0f * dt, 0);                 // soltou cedo: pulo mais baixo
  }

  if (livre) inimigos(ctx, vy);
  if (ctx->pos[1] < kQueda) {
    int k = 0;
    while (k + 1 < 5 && ctx->pos[0] > kVolta[k + 1][0]) ++k;
    if (livre) self.send("dano");
    vaiPara(ctx, kVolta[k][0], kVolta[k][1]);
    protegido = 1.5f;
  }
  if (livre && ctx->pos[0] > kChegada) { livre = false; self.send("chegada"); }

  const bool pisca = protegido > 0.0f && fmodf(protegido, 0.2f) < 0.08f;
  mostra(ctx, pisca ? 0 : folga <= 0.0f ? 3 : fabsf(quer) > 0.0f ? 2 : 1);
}
