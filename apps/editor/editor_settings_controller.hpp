#pragma once

// Controlador da janela Settings (SpriteUI): estado de roteamento/janela, DSL de linhas do formulario,
// construtores das secoes, despacho de pedidos (applyFormRequest), snapshot Values, autoteste de layout
// (selfTestSettingsLayout) e alvo de mudancas (SettingsEditorTarget).
//
// Inclusao em apps/editor/main.cpp: incluir no topo junto aos demais #include "..." (fora de `namespace {`).

#include "assets_panel.hpp"
#include "config_preset.hpp"
#include "editor_persistence.hpp"
#include "editor_state.hpp"
#include "free_values.hpp"
#include "game_screen_save.hpp"
#include "i18n.hpp"
#include "ntbc_import.hpp"
#include "panel_router.hpp"
#include "press_owner.hpp"
#include "selftest.hpp"
#include "settings_bridge.hpp"
#include "settings_changes.hpp"
#include "settings_form.hpp"
#include "settings_model.hpp"
#include "settings_panel.hpp"
#include "skybox.hpp"
#include "sui_palette.hpp"
#include "sui_panel.hpp"
#include "tooltip.hpp"
#include "ui_anim_color.hpp"
#include "ui_style.hpp"
#include "usability_hints.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

// ======================================================================================================
// 1. Estado de janela, roteamento de ponteiro e camada de tooltip
// ======================================================================================================

extern bool gSettingsFrame;                     // a janela Configuracoes esta aberta neste quadro
extern editor::sui::Box gSettingsRect;                // area da janela (faixa e conteudo), em pixels
extern editor::panel_router::PanelRouter gPanelRouter;  // quem recebe ponteiro quando paineis SpriteUI se sobrepoem
extern editor::press_owner::PressOwner gPressOwner;     // clique tomado por menu/lista/aba/janela nao atravessa para a Scene/Game

// Eventos de ponteiro (os que o roteador decide). Teclado nao passa por ele.
inline bool isPointerEvent(const SDL_Event& e) {
  return e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_WHEEL;
}
inline float pointerX(const SDL_Event& e) {
  if (e.type == SDL_EVENT_MOUSE_MOTION) return e.motion.x;
  if (e.type == SDL_EVENT_MOUSE_WHEEL) return e.wheel.mouse_x;
  return e.button.x;
}
inline float pointerY(const SDL_Event& e) {
  if (e.type == SDL_EVENT_MOUSE_MOTION) return e.motion.y;
  if (e.type == SDL_EVENT_MOUSE_WHEEL) return e.wheel.mouse_y;
  return e.button.y;
}

// Camada de tooltip no fim do quadro, por cima de tudo: desenha o balao do Settings (tip) e, se dado, o da janela Scenes.
// Usa a mesma fonte ja carregada (TextAtlasSet) e o mesmo renderizador SpriteUI das janelas.
struct TooltipLayer {
  editor::tooltip::Tooltip tip;                         // balao do Settings
  editor::sui::Canvas canvas;
  editor::sui::SpriteUiSdlRenderer& sdl;
  ToolEngine::SpriteUi::Rendering::RenderExtractor extractor;
  ToolEngine::SpriteUi::Rendering::FramePacket packet;
  std::uint64_t frameId = 0;

  TooltipLayer(const editor::sui::TextAtlasSet& text, editor::sui::SpriteUiSdlRenderer& r)
      : canvas{text}, sdl{r} {}

  // `extra`: outro Tooltip a desenhar no mesmo quadro (o da Scenes); pode ser nullptr.
  bool draw(SDL_Renderer* renderer, float w, float h, editor::tooltip::Tooltip* extra);
};

// Chamar uma vez por quadro antes de settingsValues(): aplica no ed.sceneInfo o arquivo escolhido no dialogo.
void applyPendingConfigPick(editor::Editor& ed);

// Uma vez por quadro: aplica o modo do projeto (muda ao abrir projeto, no Settings ou ao trocar de API). No modo CPU as
// texturas ficam em RGBA8: descomprimir cada leitura no processador custaria mais do que a memoria que poupa.
void syncTextureCompression(editor::Editor& ed);

// ======================================================================================================
// 6. Snapshot Values e SelfTest de layout
// ======================================================================================================

editor::settings_panel::Values settingsValues(editor::Editor& ed,
                                                     const editor::settings_panel::SettingsPanel* panel = nullptr);

// Selftest da reorganizacao do Settings (docs/planos/settings_reorganizacao.md): quais grupos e opcoes ficam em cada
// categoria e em que ordem. Roda dentro do runSelfTest (selftest.hpp) com o Editor do teste.
void selfTestSettingsLayout(editor::Editor& ed, const editor::SelfTestCheck& check);

// ======================================================================================================
// 7. Alvo SettingsEditorTarget (settings_changes.hpp)
// ======================================================================================================

// Alvo dos pedidos da janela Configuracoes (settings_changes.hpp): cada metodo grava um campo no Editor
// (marca o modo de janela como sujo, troca de API pelo applyApi etc.).
struct SettingsEditorTarget {
  editor::Editor& ed;
  int apiRequested() const { return ed.apiRequested; }
  void setTab(int i) { ed.settingsTab = i; }
  void setPalette(int i);
  // Grava uma cor da paleta Custom. Trocar uma cor-base recalcula os tokens; trocar um token so muda ele.
  void setCustomColor(int index, float value);
  void syncThemeBase() { editor::syncThemeBaseFrom(ed); }
  // Aplica um arquivo de tema da lista: as cores-base vem do arquivo, a paleta vira Custom.
  void setThemeFile(int i);
  void applyApi(int api) { ed.requestApi(api); ed.settingsDirty = true; }   // pedido: a troca acontece no inicio do proximo quadro
  void setResMode(int i) { ed.projSettings.screen.resMode = i; saveScreen(); }
  void setCustomW(int w) { ed.projSettings.screen.customW = w; saveScreen(); }
  void setCustomH(int h) { ed.projSettings.screen.customH = h; saveScreen(); }
  void saveScreen() { saveGameScreen(ed); }
  void setRenderScale(float s) { ed.renderScale = s; ed.renderScaleSet = true; ed.settingsDirty = true; }
  void setUpscale(int i) { ed.upscaleMode = i; ed.settingsDirty = true; }
  void setAa(int i) { ed.aaMode = i; ed.settingsDirty = true; }
  void setTextureFilter(int i) { ed.sceneInfo.render.textureFilter = ::editor::clampTextureFilter(i); ed.settingsDirty = true; ed.requestViews(); }
  void setPixelFilter(bool on) { ed.pixelFilter = on; ed.settingsDirty = true; }
  void setVsync(bool on) { ed.vsync = on; ed.fpsDirty = true; ed.settingsDirty = true; }
  void setFps(int i) { ed.fpsMode = (i >= 1 && i <= 3) ? i : 4; ed.fpsDirty = true; ed.settingsDirty = true; }
  void setShadows(bool on) { ed.sceneInfo.render.lighting.shadows = on; ed.settingsDirty = true; }
  void setRayTracing(bool on) { ed.sceneInfo.render.lighting.rayTracing = on; ed.settingsDirty = true; }
  void setRtAo(bool on) { ed.sceneInfo.render.lighting.rtAo = on; ed.settingsDirty = true; }
  void setRtShadows(bool on) { ed.sceneInfo.render.lighting.rtShadows = on; ed.settingsDirty = true; }
  void setShadowQuality(int i);
  void setChunkCacheMax(int value);
  void setButtonRadius(float value);
  void setWindowRadius(float value);
  // Linhas genericas (settings_form.hpp): Game, Physics, Optimizing, Language, Lighting, Tags e Project.
  void setForm(int id, float value, bool on, int index, const std::string& text);
  void setTextScale(float value);
  void setInterfaceScale(float value);
  void setIdleRendering(bool on);
};
