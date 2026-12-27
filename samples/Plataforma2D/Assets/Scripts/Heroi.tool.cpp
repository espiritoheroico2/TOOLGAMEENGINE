// Heroi: A/D, setas ou analogico andam; Espaco, W, seta para cima ou o botao A do controle pulam (segurar pula mais
// alto); R recomeca. Botoes do Canvas com os eventos jump, moveX- e moveX+ tambem valem.
// O placar fica no Narrative: aqui so saem avisos (moeda, inimigo, dano, chegada, recomecar).
#include "tool/core/script.hpp"
#include <math.h>
#include <string.h>

//[visible]
float velocidade = 6.0f;
//[visible]
float pulo = 12.5f;

static const float kQueda = -5.0f;
static const float kVolta[][2] = {{-4.0f, 0.7f}, {16.5f, 0.7f}, {31.2f, 1.7f}, {42.2f, 0.7f}, {64.2f, 0.7f}};   // onde renasce em cada chao

static bool livre = true;
static float folga = 0.0f, pedido = 0.0f, protegido = 0.0f;

static bool tecla(ToolScriptCtx* c, const char* a, const char* b) { return c->keyDown(c->host, a) || c->keyDown(c->host, b); }
static bool apertou(ToolScriptCtx* c, const char* a) { return c->keyPressed(c->host, a); }

static void vaiPara(ToolScriptCtx* ctx, float x, float y) {
  ctx->pos[0] = x;
  ctx->pos[1] = y;
  tool::Object(ctx).body.velocity(0, 0, 0);
  folga = pedido = 0.0f;
}

// Encostou num inimigo: quem cai em cima derrota e quica; de lado, leva dano.
static void bateu(ToolScriptCtx* ctx, tool::Object inimigo, const char* nome) {
  tool::Object self(ctx);
  float p[3];
  if (!ctx->lookupPos(ctx->host, nome, p)) return;
  if (self.body.velocityY() < -1.0f && ctx->pos[1] - p[1] > 0.45f) {
    inimigo.active = false;
    self.body.velocity(0, 9.0f, 0);
    self.send("inimigo");
  } else if (protegido <= 0.0f) {
    protegido = 1.5f;
    self.body.velocity(ctx->pos[0] < p[0] ? -7.0f : 7.0f, 7.0f, 0);
    self.send("dano");
  }
}

static void recomeca(ToolScriptCtx* ctx) {
  for (int i = 0; auto o = tool::Object::withTag(ctx, "moeda", i); ++i) o.active = true;
  for (int i = 0; auto o = tool::Object::withTag(ctx, "inimigo", i); ++i) o.active = true;
  livre = true;
  protegido = 0.0f;
  vaiPara(ctx, kVolta[0][0], kVolta[0][1]);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx*) {
  livre = true;
  folga = pedido = protegido = 0.0f;
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* evento) {
  if (strcmp(evento, "parar") == 0) livre = false;        // o Narrative avisa: acabou o jogo
  if (strcmp(evento, "recomecar") == 0) recomeca(ctx);
  const char* quem = tool::entered(evento);
  if (!quem || !livre) return;
  tool::Object outro(ctx, quem);
  if (outro.hasTag("inimigo")) bateu(ctx, outro, quem);
  else if (strcmp(quem, "Bandeira") == 0) { livre = false; tool::Object(ctx).send("chegada"); }
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (dt <= 0.0f) return;
  tool::Object self(ctx);
  if (apertou(ctx, "R")) { self.send("recomecar"); return; }

  const float vx = self.body.velocityX(), vy = self.body.velocityY();
  folga = self.body.grounded() && vy < 1.0f ? 0.1f : folga - dt;             // ainda pula logo depois de sair da beirada
  protegido -= dt;

  float quer = 0.0f;
  if (livre) {
    quer = self.input.axis("moveX");
    if (quer == 0.0f) quer = (tecla(ctx, "D", "Right") ? 1.0f : 0.0f) - (tecla(ctx, "A", "Left") ? 1.0f : 0.0f);
    quer = fmaxf(-1.0f, fminf(1.0f, quer));
  }
  if (protegido < 1.2f) self.body.impulse((quer * velocidade - vx) * fminf(1.0f, 12.0f * dt), 0, 0);   // massa 1; o empurrao do dano dura 0,3 s
  if (quer != 0.0f) self.sprite.flip = quer < 0.0f;       // olha para onde anda

  const bool segura = self.input.down("jump") || tecla(ctx, "W", "Up");
  pedido = livre && (self.input.pressed("jump") || apertou(ctx, "W") || apertou(ctx, "Up")) ? 0.12f : pedido - dt;
  if (pedido > 0.0f && folga > 0.0f) {
    self.body.impulse(0, pulo, 0);
    pedido = folga = 0.0f;
  } else if (vy > 4.0f && !segura && protegido <= 0.0f) {
    self.body.impulse(0, -40.0f * dt, 0);                 // soltou cedo: pulo mais baixo
  }

  if (ctx->pos[1] < kQueda) {
    int k = 0;
    while (k + 1 < 5 && ctx->pos[0] > kVolta[k + 1][0]) ++k;
    if (livre) self.send("dano");
    vaiPara(ctx, kVolta[k][0], kVolta[k][1]);
    protegido = 1.5f;
  }

  const bool pisca = protegido > 0.0f && fmodf(protegido, 0.2f) < 0.08f;
  ctx->setMaterialValue(ctx->host, ctx->name, "opacity", pisca ? 0.2f : 1.0f);
  // As tres animacoes estao no mesmo arquivo (heroi.toolsprite). Pedir a que ja toca nao a reinicia.
  self.sprite.play(folga <= 0.0f ? "pulando" : quer != 0.0f ? "correndo" : "parado");
}
