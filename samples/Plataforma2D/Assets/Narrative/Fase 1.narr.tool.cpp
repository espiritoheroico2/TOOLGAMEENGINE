// ============================================================================
// Gerado automaticamente pelo Narrative Code — Grafo: Fase 1.narr
// Hierarquia inata: 1.State -> 2.Start -> 3.Input/Triggers -> 4.Update -> 5.Events -> 6.Cleanup
// ============================================================================
#include <tool/core/native_script_api.hpp>
#include <cstring>

// === FASE 1: DECLARACOES E ESTADO ===
struct NarrativeState {
  float v_jogando = 1.000f;
  float v_moedas = 0.000f;
  float v_pontos = 0.000f;
  float v_tempo = 120.000f;
  float v_vidas = 3.000f;
  bool latch_n1_0 = false;
  bool latch_n2_0 = false;
  bool latch_n3_0 = false;
  bool latch_n4_0 = false;
  bool latch_n6_0 = false;
  float t_n6_1 = 0.0f;
  bool latch_n7_0 = false;
  bool latch_n8_0 = false;
  bool latch_n9_0 = false;
  bool latch_n10_0 = false;
  bool latch_n11_0 = false;
  int lastSaveSlot = 0;
};
static NarrativeState gState;

// === FASE 2: CRIACAO E INICIALIZACAO ===
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  gState = NarrativeState{};
  const float dt = 0.0f; (void)dt;
  // [node: n5_0 | type: start]
  // [node: n5_1 | type: emit]
  if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, "segundo");
  // [node: scene | type: start]
}

// === FASE 3 (ENTRADAS/GATILHOS) & FASE 4 (LOOPS/UPDATE) ===
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  (void)ctx; (void)dt;
  // [Fase 3 | OnVar: vidas <=]
  if (!gState.latch_n8_0 && gState.v_vidas <= 0.000f) {
    gState.latch_n8_0 = true;
    // [node: n8_1 | type: set]
    gState.v_jogando = 0.000f;
    // [node: n8_2 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] ui_hide: HUD");
    // [node: n8_3 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] ui_show: Tela derrota");
    // [node: n8_4 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] send: Heroi|parar");
  }
  // [Fase 3 | OnVar: tempo <=]
  if (!gState.latch_n9_0 && gState.v_tempo <= 0.000f) {
    gState.latch_n9_0 = true;
    // [node: n9_1 | type: set]
    gState.v_jogando = 0.000f;
    // [node: n9_2 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] ui_hide: HUD");
    // [node: n9_3 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] ui_show: Tela derrota");
    // [node: n9_4 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] send: Heroi|parar");
  }
}

// === FASE 5: EVENTOS E CALLBACKS ===
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* ev) {
  if (!ev) return; const float dt = 0.0f; (void)dt;
  if (std::strcmp(ev, "jogar_de_novo") == 0) {
    // [node: n10_1 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] send: Heroi|recomecar");
  }
  if (std::strcmp(ev, "recomecar") == 0) {
    // [node: n11_1 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] ui_hide: Tela vitoria");
    // [node: n11_2 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] ui_hide: Tela derrota");
    // [node: n11_3 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] ui_show: HUD");
    // [node: n11_4 | type: set]
    gState.v_vidas = 3.000f;
    // [node: n11_5 | type: set]
    gState.v_moedas = 0.000f;
    // [node: n11_6 | type: set]
    gState.v_pontos = 0.000f;
    // [node: n11_7 | type: set]
    gState.v_tempo = 120.000f;
    // [node: n11_8 | type: set]
    gState.v_jogando = 1.000f;
  }
  if (std::strcmp(ev, "moeda") == 0) {
    // [node: n1_1 | type: add]
    gState.v_moedas += 1.000f;
    // [node: n1_2 | type: add]
    gState.v_pontos += 100.000f;
  }
  if (std::strcmp(ev, "inimigo") == 0) {
    // [node: n2_1 | type: add]
    gState.v_pontos += 200.000f;
  }
  if (std::strcmp(ev, "dano") == 0) {
    // [node: n3_1 | type: add]
    gState.v_vidas += -1.000f;
  }
  if (std::strcmp(ev, "chegada") == 0) {
    // [node: n4_1 | type: set]
    gState.v_jogando = 0.000f;
    // [node: n4_2 | type: add]
    gState.v_pontos += 1000.000f;
    // [node: n4_3 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] ui_hide: HUD");
    // [node: n4_4 | type: action]
    if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, "[Narrative Action] ui_show: Tela vitoria");
  }
  if (std::strcmp(ev, "segundo") == 0) {
    // [node: n6_1 | type: delay]
    gState.t_n6_1 += dt;
    if (gState.t_n6_1 >= 1.000f) {
      gState.t_n6_1 = 0.0f;
      // [node: n6_2 | type: emit]
      if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, "segundo");
    }
  }
  if (std::strcmp(ev, "segundo") == 0) {
    // [node: n7_1 | type: branch]
    if ((gState.v_jogando == 1.000f)) {
      // [node: n7_2 | type: add]
      gState.v_tempo += -1.000f;
    }
  }
}

// === FASE 6: LIMPEZA E ENCERRAMENTO ===
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Cleanup(ToolScriptCtx* ctx) {
  (void)ctx; const float dt = 0.0f; (void)dt;
}
