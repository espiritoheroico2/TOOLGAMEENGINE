#pragma once

// Janela Sprite Editor com layout 4-zonas e registro unico de ferramentas por dados (plano 53, secoes 0, 2 e 4).
//
// Layout obrigatorio (secao 0):
//   - Topo: Arquivo (Save PNG, Export JSON), Undo/Redo (Ctrl+Z / Ctrl+Y), Snap de pixel.
//   - Esquerda: Ferramentas de manipulacao (icone + tooltip com atalho).
//   - Centro: Viewport limpa (folha, grade/recortes, pivo, preview do colisor 2D e avisos no canto).
//   - Direita: Abas de configuracao (Slice, Pivot, Collider, Layers, Warnings) com ui_scrollbar.hpp.
//   - Inferior (recolhivel): Pintura (Pencil, Brush quadrado/redondo, Eraser, Fill com tolerancia, Eyedropper)
//     e Seletor de Cor RGBA com canal Alfa.
//
// O painel nao guarda o sprite: recebe `Values` e devolve `Requests` para o host (main.cpp / Editor).

#include "panel_frame.hpp"
#include "window_palette.hpp"
#include "theme_colors.hpp"
#include "i18n.hpp"
#include "scene_view_model.hpp"
#include "spriteui_host.hpp"
#include "sui_panel.hpp"
#include "sprite_anim.hpp"
#include "sprite_slicing.hpp"
#include "sprite_paint.hpp"
#include "tool_editor_shell.hpp"
#include "tool_icons.hpp"
#include "toolbar_row.hpp"
#include "ui_scrollbar.hpp"
#include "ui_style.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"
#include "window_frame.hpp"
#include "window_help_icon.hpp"

#include "SpriteUi/Elements/Image.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace editor::sprite_editor_panel {

namespace view = editor::view;
namespace vm = editor::scene_view_model;
namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace Elm = ToolEngine::SpriteUi::Elements;

inline constexpr float kPad = sui::kPanelPadding;
inline constexpr float kFont = 12.f;
inline constexpr float kSmallFont = 11.f;
inline constexpr float kBtnH = 22.f;
inline constexpr float kTitleFont = 12.f;
// Slot da imagem do sprite no SpriteUI (0 = Scene, 1..2 = Game, 3 = Mesh Editor).
inline constexpr std::uint32_t kSpriteSlot = 4;
static_assert(kSpriteSlot < sui::kViewSlots, "slot fora de kViewSlots: setView descarta e a imagem sai branca");
inline constexpr float kMaxZoom = 32.f;    // pixel art: um pixel da imagem chega a ocupar dezenas de pixels da tela
inline constexpr float kStripH = 76.f;     // faixa da fila de quadros (Animation strip) no pe da viewport

// Acoes do Sprite Editor. Cada ferramenta do registro unico aponta para um destes IDs.
enum class Action : std::uint8_t {
  None = 0,
  // Topo (Arquivo + Historico + Snap)
  PaintSave,
  ExportJson,
  Undo,
  Redo,
  ToggleSnapPixel,
  // Esquerda (Manipulacao)
  ModeSelect,
  TogglePivot,
  ToggleAlpha,
  DuplicateSlice,
  SelectAllSlices,
  CropToSlice,
  ResizeHalf,
  ResizeDouble,
  // Direita (Configuracao — Slice / Pivot / Collider / Layers)
  ColsMinus, ColsPlus,
  RowsMinus, RowsPlus,
  BatchRename,
  PivotCopyAll,
  TogglePivotUnits,
  ColliderNone, ColliderBox, ColliderCircle,
  ColliderOffXMinus, ColliderOffXPlus,
  ColliderOffYMinus, ColliderOffYPlus,
  LayerAdd, LayerRemove, LayerMergeDown, LayerFlatten,
  LayerOpMinus, LayerOpPlus,
  // Inferior (Pintura + Cor com Alfa)
  TogglePaint,
  PaintPencil,
  PaintBrush,
  PaintEraser,
  PaintFill,
  PaintEyedropper,
  ToggleBrushShape,
  BrushSizeMinus, BrushSizePlus,
  FillTolMinus, FillTolPlus,
  // Q-213: importar, linha/retangulo, pontos nomeados, clipes, fila de quadros e preview
  ImportImage, UseAssetImage,
  NewImage, NewWMinus, NewWPlus, NewHMinus, NewHPlus,   // Q-216: imagem nova (largura x altura) sem objeto Sprite
  PaintLine, PaintRect, ToggleShapeFill,
  PivotAdd, PivotRemove, PivotMain, PivotRename,
  ClipNew, ClipDelete, ClipRename, ClipFpsMinus, ClipFpsPlus, ClipSpeedMinus, ClipSpeedPlus, ClipLoop,
  FrameAdd, FrameDup, FrameDel, FrameLeft, FrameRight, FrameDurMinus, FrameDurPlus,
  PreviewPlay, PreviewBack, PreviewFwd, ToggleOnion,
};

// Registro unico de ferramentas do Sprite Editor (plano 53, secao 4 item 2).
// Painel superior, barra lateral esquerda, painel inferior, tooltips e atalhos leem esta lista.
inline const std::vector<tool_shell::ToolSpec>& toolRegistry() {
  using Z = tool_shell::Zone;
  using K = tool_shell::ToolKind;
  auto I = [](tool_icons::Icon ic) { return static_cast<std::uint8_t>(ic); };
  static const std::vector<tool_shell::ToolSpec> kTools = {
    // Topo: arquivo, desfazer/refazer, snap global
    {static_cast<int>(Action::ImportImage),     Z::Top,    "File",  "Import image", I(tool_icons::Icon::Import),   "Ctrl+I", K::File, true},
    {static_cast<int>(Action::PaintSave),       Z::Top,    "File",  "Save PNG",   I(tool_icons::Icon::Save),       "Ctrl+S", K::File, true},
    {static_cast<int>(Action::ExportJson),      Z::Top,    "File",  "Export",     I(tool_icons::Icon::Export),     "Ctrl+E", K::File, true},
    {static_cast<int>(Action::Undo),            Z::Top,    "Hist",  "Undo",       I(tool_icons::Icon::Undo),       "Ctrl+Z", K::Gizmo, true},
    {static_cast<int>(Action::Redo),            Z::Top,    "Hist",  "Redo",       I(tool_icons::Icon::Redo),       "Ctrl+Y", K::Gizmo, true},
    {static_cast<int>(Action::ToggleSnapPixel), Z::Top,    "Gizmo", "Snap",       I(tool_icons::Icon::Snap),       "G",      K::Gizmo, true},
    // Esquerda: manipulacao (selecao, fatiamento, pivo, duplicar, recorte)
    {static_cast<int>(Action::ModeSelect),      Z::Left,   "Sel",   "Select",     I(tool_icons::Icon::Select),     "V",       K::Manipulation, true},
    {static_cast<int>(Action::SelectAllSlices), Z::Left,   "Sel",   "Select All", I(tool_icons::Icon::SelectAll),  "Ctrl+A",  K::Manipulation, true},
    {static_cast<int>(Action::ToggleAlpha),     Z::Left,   "Slice", "Alpha",      I(tool_icons::Icon::Alpha),      "A",       K::Manipulation, true},
    {static_cast<int>(Action::DuplicateSlice),  Z::Left,   "Slice", "Duplicate",  I(tool_icons::Icon::Duplicate),  "Shift+D", K::Manipulation, true},
    {static_cast<int>(Action::TogglePivot),     Z::Left,   "Pivot", "Pivot",      I(tool_icons::Icon::Pivot),      "P",       K::Manipulation, true},
    {static_cast<int>(Action::CropToSlice),     Z::Left,   "Edit",  "Crop",       I(tool_icons::Icon::Crop),       "C",       K::Manipulation, true},
    // Esquerda: pintura (Q-216: antes ficava so na faixa inferior, que comeca fechada). Escolher uma liga o modo pintura.
    {static_cast<int>(Action::PaintPencil),     Z::Left,   "Paint", "Pencil",     I(tool_icons::Icon::Pencil),     "N",       K::Paint, true},
    {static_cast<int>(Action::PaintBrush),      Z::Left,   "Paint", "Brush",      I(tool_icons::Icon::Paint),      "B",       K::Paint, true},
    {static_cast<int>(Action::PaintEraser),     Z::Left,   "Paint", "Eraser",     I(tool_icons::Icon::Eraser),     "E",       K::Paint, true},
    {static_cast<int>(Action::PaintFill),       Z::Left,   "Paint", "Fill",       I(tool_icons::Icon::Fill),       "F",       K::Paint, true},
    {static_cast<int>(Action::PaintEyedropper), Z::Left,   "Paint", "Eyedropper", I(tool_icons::Icon::Eyedropper), "I",       K::Paint, true},
    {static_cast<int>(Action::PaintLine),       Z::Left,   "Paint", "Line",       I(tool_icons::Icon::Line),       "L",       K::Paint, true},
    {static_cast<int>(Action::PaintRect),       Z::Left,   "Paint", "Rectangle",  I(tool_icons::Icon::RectShape),  "R",       K::Paint, true},
  };
  return kTools;
}

// Dados do quadro que o host passa ao painel (nada e guardado entre quadros).
struct Values {
  bool shown = false;
  bool hasSprite = false;
  sui::ViewImage image;                       // SDL_Texture (--ui-sdl) ou textura dinamica da GPU
  float texW = 1.f, texH = 1.f;
  int cols = 1, rows = 1, frame = 0;
  float pivotX = 0.5f, pivotY = 0.5f;
  bool pivotMode = false;
  bool alphaMode = false;
  bool snapPixel = true;
  bool pivotInPixels = false;
  const std::vector<sprite_slicing::Rect>* regions = nullptr;
  const sprite_slicing::SpriteSheetDoc* sheet = nullptr;
  const std::vector<sprite_slicing::SliceWarning>* warnings = nullptr;
  int frameRegion = -1;
  std::string message;
  // Pintura, cor com alfa e camadas
  bool paintMode = false;
  int paintTool = 0;
  bool brushRound = false;
  int brushSize = 1;
  int fillTolerance = 0;
  std::uint8_t paintColor[4] = {255, 255, 255, 255};
  const std::vector<sprite_paint::Layer>* layers = nullptr;
  int activeLayer = 0;
  bool canUndo = false;
  bool canRedo = false;
  // Q-213: linha/retangulo em arraste, pontos nomeados, clipes, fila e preview. O host (main.cpp) e o dono dos dados.
  bool shapeFill = false;
  bool shapeActive = false;
  int shapeKind = 0;                          // 0 = linha, 1 = retangulo
  int shapeX0 = 0, shapeY0 = 0, shapeX1 = 0, shapeY1 = 0;
  int activePivot = 0;                        // ponto nomeado escolhido no recorte em edicao
  const std::vector<sprite_anim::Clip>* clips = nullptr;
  int clip = -1;                              // clipe escolhido
  int clipFrame = -1;                         // quadro escolhido na fila do clipe
  bool onion = false;
  bool previewPlaying = false;
  int previewFrame = -1;                      // indice na fila do clipe que o preview mostra
  std::string importNote;                     // dica curta ao lado do Import (ex.: nada selecionado)
};

// Pedidos ao host no fim do quadro.
struct Requests {
  Action action = Action::None;
  int pickFrame = -1;
  int pickRegion = -1;
  int pickSlice = -1;
  bool pickMultiCtrl = false;
  bool pickMultiShift = false;
  bool setPivot = false;
  float pivotX = 0.5f, pivotY = 0.5f;
  int pivotPreset = -1;             // 0..8 (grade 3x3)
  int selectLayer = -1;
  int toggleLayerVis = -1;
  bool setColor = false;
  std::uint8_t color[4] = {255, 255, 255, 255};
  int newW = 0, newH = 0;           // com Action::NewImage: tamanho escolhido
  bool close = false, help = false;
  bool paintBegin = false, paintEnd = false;
  std::vector<std::pair<int, int>> paintPts;
  // Q-213
  int clipSelect = -1, frameSelect = -1, pivotSelect = -1;
  int frameMoveFrom = -1, frameMoveTo = -1;   // arrastar quadro da fila
  bool pivotDragBegin = false;                // o arraste comecou: o host guarda o undo
  bool pivotDragMoved = false;                // pivotDragX/Y valem neste quadro
  int pivotDragIdx = -1;                      // ponto nomeado arrastado (indice na lista do recorte)
  float pivotDragX = 0.f, pivotDragY = 0.f;   // posicao normalizada dentro do recorte
  int renameTarget = 0;                       // 1 = clipe, 2 = ponto nomeado (com renameCommit)
  bool renameCommit = false;
  std::string renameText;
};

class SpriteEditorPanel {
public:
  SpriteEditorPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : painter_{text}, sdl_{sdl} {}
  SpriteEditorPanel(const SpriteEditorPanel&) = delete;
  SpriteEditorPanel& operator=(const SpriteEditorPanel&) = delete;

  // Converte tecla SDL em nome compativel com `tool_shell::matchToolShortcut`.
  static std::string sdlKeyName(SDL_Keycode key) {
    if (key >= SDLK_A && key <= SDLK_Z) return std::string(1, static_cast<char>('A' + (key - SDLK_A)));
    if (key >= SDLK_0 && key <= SDLK_9) return std::string(1, static_cast<char>('0' + (key - SDLK_0)));
    if (key == SDLK_DELETE) return "Del";
    return {};
  }

  bool handleEvent(const SDL_Event& e) {
    // Renomear clipe/ponto: o texto digitado fica no painel ate Enter (confirma) ou Esc (cancela).
    if (renaming_) {
      if (e.type == SDL_EVENT_TEXT_INPUT && e.text.text) {
        if (renameBuf_.size() < 32) renameBuf_ += e.text.text;
        return true;
      }
      if (e.type == SDL_EVENT_KEY_DOWN) {
        if (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) { renameCommit_ = true; stopRename(); }
        else if (e.key.key == SDLK_ESCAPE) { renameTarget_ = 0; stopRename(); }
        else if (e.key.key == SDLK_BACKSPACE && !renameBuf_.empty()) {
          do renameBuf_.pop_back(); while (!renameBuf_.empty() && (static_cast<unsigned char>(renameBuf_.back()) & 0xC0) == 0x80);   // UTF-8
        }
        return true;
      }
    }
    switch (e.type) {
      case SDL_EVENT_KEY_DOWN:
        // Atalhos lidos da tabela unica (so quando o ponteiro esta sobre a janela).
        if (visible_ && rect_.contains(mouse_.x, mouse_.y)) {
          const std::string kn = sdlKeyName(e.key.key);
          const bool ctrl = (e.key.mod & SDL_KMOD_CTRL) != 0;
          const bool shift = (e.key.mod & SDL_KMOD_SHIFT) != 0;
          const bool alt = (e.key.mod & SDL_KMOD_ALT) != 0;
          const auto& reg = toolRegistry();
          const int hit = tool_shell::matchToolShortcut(reg.data(), reg.size(), kn, ctrl, shift, alt);
          if (hit > 0) {
            pendingAction_ = static_cast<Action>(hit);
            return true;
          }
        }
        break;
      case SDL_EVENT_MOUSE_MOTION:
        mouse_ = {e.motion.x, e.motion.y};
        if (panning_) { pan_.x += e.motion.xrel; pan_.y += e.motion.yrel; return true; }
        if (rightScrollBar_.pointerMove(mouse_.x, mouse_.y, rightScroll_)) return true;
        if (dragChannel_ >= 0) {
          updateChannelDrag(mouse_.x);
          return true;
        }
        if (dragPivot_ >= 0 && sliceScreen_.w > 1.f && sliceScreen_.h > 1.f) {
          pivotDragPos_ = {std::clamp((mouse_.x - sliceScreen_.x) / sliceScreen_.w, 0.f, 1.f),
                           std::clamp((mouse_.y - sliceScreen_.y) / sliceScreen_.h, 0.f, 1.f)};
          pivotDragMoved_ = true;
          return true;
        }
        if (strokeDown_) strokeScreen_.push_back(mouse_);
        break;
      case SDL_EVENT_MOUSE_WHEEL:
        if (visible_ && layout_.right.contains(mouse_.x, mouse_.y)) {
          rightScroll_ = ui_scrollbar::clampScroll(rightScroll_ - e.wheel.y * 28.f, rightContentH_, rightViewH_);
          return true;
        }
        if (visible_ && strip_.contains(mouse_.x, mouse_.y)) {
          stripScroll_ = std::max(0.f, stripScroll_ - e.wheel.y * 40.f);
          return true;
        }
        if (visible_ && body_.contains(mouse_.x, mouse_.y)) {
          zoom_ = std::clamp(zoom_ * (e.wheel.y > 0.f ? 1.15f : (1.f / 1.15f)), 0.25f, kMaxZoom);
          return true;
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if ((e.button.button == SDL_BUTTON_MIDDLE || e.button.button == SDL_BUTTON_RIGHT) && body_.contains(e.button.x, e.button.y)) {
          panning_ = true;   // arrastar a imagem (zoom alto: chegar nas bordas)
          return true;
        }
        if (e.button.button == SDL_BUTTON_LEFT) {
          if (frameDown(e.button.x, e.button.y)) return true;
          if (zoomInBox_.contains(e.button.x, e.button.y)) { zoom_ = std::clamp(zoom_ * 1.25f, 0.25f, kMaxZoom); return true; }
          if (zoomOutBox_.contains(e.button.x, e.button.y)) { zoom_ = std::clamp(zoom_ / 1.25f, 0.25f, kMaxZoom); return true; }
          if (rightScrollBar_.pointerDown(e.button.x, e.button.y, rightScroll_)) return true;
          // Clique no cabecalho do painel inferior recolhe/expande a faixa de tamanho e cor (nao mexe no modo pintura).
          if (layout_.bottomHeader.contains(e.button.x, e.button.y)) {
            bottomOpen_ = !bottomOpen_;
            return true;
          }
          // Clique nas barras de canal RGBA (seletor de cor com alfa).
          for (int c = 0; c < 4; ++c) {
            if (channelBoxes_[c].contains(e.button.x, e.button.y)) {
              dragChannel_ = c;
              updateChannelDrag(e.button.x);
              return true;
            }
          }
          // Swatches rapidos de cor.
          for (const auto& sw : swatches_) {
            if (sw.box.contains(e.button.x, e.button.y)) {
              pendingColor_ = sw.rgba;
              return true;
            }
          }
          // Abas do painel direito.
          for (const auto& tb : tabButtons_) {
            if (tb.box.contains(e.button.x, e.button.y)) {
              rightTab_ = tb.tab;
              rightScroll_ = 0.f;
              return true;
            }
          }
          // Matriz 3x3 de pivo.
          for (const auto& pb : pivotButtons_) {
            if (pb.box.contains(e.button.x, e.button.y)) {
              pendingPivotPreset_ = pb.preset;
              return true;
            }
          }
          // Lista de camadas (selecao / visibilidade).
          for (const auto& lb : layerButtons_) {
            if (lb.visBox.contains(e.button.x, e.button.y)) {
              pendingToggleLayerVis_ = lb.index;
              return true;
            }
            if (lb.rowBox.contains(e.button.x, e.button.y)) {
              pendingSelectLayer_ = lb.index;
              return true;
            }
          }
          // Lista de recortes na aba Slice.
          for (const auto& sb : sliceRowButtons_) {
            if (sb.box.contains(e.button.x, e.button.y)) {
              pendingPickSlice_ = sb.index;
              const SDL_Keymod mod = SDL_GetModState();
              pendingPickCtrl_ = (mod & SDL_KMOD_CTRL) != 0;
              pendingPickShift_ = (mod & SDL_KMOD_SHIFT) != 0;
              return true;
            }
          }
          // Lista de clipes (aba Anim) e de pontos nomeados (aba Pivot).
          for (const auto& cb : clipRowButtons_) {
            if (cb.box.contains(e.button.x, e.button.y)) { pendingClipSelect_ = cb.index; return true; }
          }
          for (const auto& pb : pivotRowButtons_) {
            if (pb.box.contains(e.button.x, e.button.y)) { pendingPivotSelect_ = pb.index; return true; }
          }
          // Fila de quadros: pressionar escolhe; arrastar ate outra celula reordena (resolvido ao soltar).
          for (const auto& fc : frameCells_) {
            if (fc.box.contains(e.button.x, e.button.y)) {
              dragFrame_ = fc.index;
              pendingFrameSelect_ = fc.index;
              return true;
            }
          }
          pressedAction_ = actionAt(e.button.x, e.button.y);
          if (pressedAction_ != Action::None) return true;
          // Pivo nomeado sob o ponteiro (modo Pivot): comeca o arraste do ponto.
          if (pivotMode_ && body_.contains(e.button.x, e.button.y)) {
            int best = -1;
            float bestD = 10.f * 10.f;
            for (const auto& h : pivotHandles_) {
              const float dx = h.pos.x - e.button.x, dy = h.pos.y - e.button.y;
              if (dx * dx + dy * dy <= bestD) { bestD = dx * dx + dy * dy; best = h.index; }
            }
            if (best >= 0) {
              dragPivot_ = best;
              pendingPivotSelect_ = best;
              pivotDragBegin_ = true;
              return true;
            }
          }
          if (paintMode_ && body_.contains(e.button.x, e.button.y)) {
            strokeDown_ = true;
            strokeBeginPending_ = true;
            strokeScreen_.push_back({e.button.x, e.button.y});
            return true;
          }
          leftInBody_ = body_.contains(e.button.x, e.button.y);
          pressAt_ = {e.button.x, e.button.y};
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_UP:
        if (panning_ && (e.button.button == SDL_BUTTON_MIDDLE || e.button.button == SDL_BUTTON_RIGHT)) { panning_ = false; return true; }
        if (e.button.button == SDL_BUTTON_LEFT) {
          rightScrollBar_.pointerUp();
          if (dragChannel_ >= 0) { dragChannel_ = -1; return true; }
          if (dragPivot_ >= 0) { dragPivot_ = -1; pivotDragEnded_ = true; return true; }
          if (dragFrame_ >= 0) {
            for (const auto& fc : frameCells_) {
              if (fc.box.contains(e.button.x, e.button.y)) {
                if (fc.index != dragFrame_) { pendingMoveFrom_ = dragFrame_; pendingMoveTo_ = fc.index; }
                break;
              }
            }
            dragFrame_ = -1;
            return true;
          }
          if (strokeDown_) {
            strokeDown_ = false;
            strokeEndPending_ = true;
            return true;
          }
          if (pressedAction_ != Action::None) {
            if (actionAt(e.button.x, e.button.y) == pressedAction_) pendingAction_ = pressedAction_;
            pressedAction_ = Action::None;
            return true;
          }
          if (leftInBody_) {
            leftInBody_ = false;
            const float dx = e.button.x - pressAt_.x, dy = e.button.y - pressAt_.y;
            if (dx * dx + dy * dy <= 16.f) {
              pendingClick_ = true;
              clickAt_ = {e.button.x, e.button.y};
              const SDL_Keymod mod = SDL_GetModState();
              pendingPickCtrl_ = (mod & SDL_KMOD_CTRL) != 0;
              pendingPickShift_ = (mod & SDL_KMOD_SHIFT) != 0;
            }
          }
        }
        break;
      default: break;
    }
    return false;
  }

  // True se o ponteiro esta sobre a janela (o host usa para decidir onde um arquivo solto vai).
  [[nodiscard]] bool containsPoint(float x, float y) const { return visible_ && rect_.contains(x, y); }

  // Recorte em edicao (pontos nomeados, pivo): o da celula escolhida na grade; no modo Alfa, o recorte ativo. -1 = nenhum.
  [[nodiscard]] static int editSliceIndex(const Values& v) {
    if (!v.sheet) return -1;
    const int n = static_cast<int>(v.sheet->slices.size());
    const int i = (!v.alphaMode && v.frame >= 0 && v.frame < n) ? v.frame : v.sheet->activeIndex;
    return (i >= 0 && i < n) ? i : -1;
  }

  [[nodiscard]] bool visible() const { return visible_; }
  void setDock(std::optional<ToolEngine::SpriteUi::Rect> dock) { dock_ = dock; }
  [[nodiscard]] bool docked() const { return frame_.docked(); }
  [[nodiscard]] ToolEngine::SpriteUi::Rect frameRect() const { return frame_.rect(); }
  [[nodiscard]] ToolEngine::SpriteUi::Rect gripRect() const { return frame_.gripRect(); }
  window_frame::Frame* frameState() { return &frame_; }
  [[nodiscard]] window_frame::Frame& frame() { return frame_; }
  [[nodiscard]] const window_frame::Frame& frame() const { return frame_; }
  void floatAt(ToolEngine::SpriteUi::Vec2 at) { dock_.reset(); frame_.undock(at); }

  // Calcula a moldura e o layout 4-zonas; devolve a caixa central da viewport.
  sui::Box prepare(float winW, float winH) {
    frame_.placeIn(winW, winH, dock_, std::max(460.f, winW * 0.65f), std::max(340.f, winH * 0.65f));
    const ToolEngine::SpriteUi::Rect c = frame_.content();
    rect_ = frame_.minimized() ? sui::Box{} : sui::Box{c.position.x, c.position.y, c.size.x, c.size.y};
    layout_ = tool_shell::computeLayout({rect_.x, rect_.y, rect_.w, rect_.h}, bottomOpen_);
    body_ = {layout_.viewport.x, layout_.viewport.y, layout_.viewport.w, layout_.viewport.h};
    strip_ = {};
    if (body_.h > kStripH + 120.f && body_.w > 260.f) {   // fila de quadros no pe da viewport (some em janela pequena)
      strip_ = {body_.x, body_.y + body_.h - kStripH, body_.w, kStripH};
      body_.h -= kStripH;
    }
    return body_;
  }

  bool draw(SDL_Renderer* renderer, const Values& v, Requests& out) {
    pf_.colors.refresh();
    out.close = closeRequested_;
    out.help = helpRequested_;
    closeRequested_ = helpRequested_ = false;
    visible_ = v.shown;
    paintMode_ = v.paintMode && v.hasSprite;
    pivotMode_ = v.pivotMode;
    std::copy_n(v.paintColor, 4, lastColor_.begin());

    if (!visible_) {
      pendingAction_ = pressedAction_ = Action::None;
      pendingClick_ = leftInBody_ = false;
      strokeDown_ = strokeBeginPending_ = strokeEndPending_ = false;
      strokeScreen_.clear();
      dragChannel_ = -1;
      if (renaming_) stopRename();
      panning_ = false;
      dragPivot_ = dragFrame_ = -1;
      frame_.reset();
      return true;
    }

    out.action = pendingAction_;
    pendingAction_ = Action::None;
    switch (out.action) {   // tamanho da imagem nova: so do painel (dobra/divide, 8..2048)
      case Action::NewWMinus: newW_ = std::max(8, newW_ / 2); out.action = Action::None; break;
      case Action::NewWPlus: newW_ = std::min(2048, newW_ * 2); out.action = Action::None; break;
      case Action::NewHMinus: newH_ = std::max(8, newH_ / 2); out.action = Action::None; break;
      case Action::NewHPlus: newH_ = std::min(2048, newH_ * 2); out.action = Action::None; break;
      case Action::NewImage: out.newW = newW_; out.newH = newH_; break;
      default: break;
    }
    if (out.action == Action::ClipRename && v.clips && v.clip >= 0 && v.clip < static_cast<int>(v.clips->size())) {
      startRename(1, (*v.clips)[static_cast<std::size_t>(v.clip)].name);
      out.action = Action::None;
    } else if (out.action == Action::PivotRename) {
      const int si = editSliceIndex(v);
      if (si >= 0 && v.activePivot >= 0 && v.activePivot < static_cast<int>(v.sheet->slices[static_cast<std::size_t>(si)].pivots.size()))
        startRename(2, v.sheet->slices[static_cast<std::size_t>(si)].pivots[static_cast<std::size_t>(v.activePivot)].name);
      out.action = Action::None;
    }
    if (renameCommit_) {
      renameCommit_ = false;
      out.renameCommit = true;
      out.renameTarget = renameTarget_;
      out.renameText = renameBuf_;
      renameTarget_ = 0;
    }
    out.clipSelect = std::exchange(pendingClipSelect_, -1);
    out.frameSelect = std::exchange(pendingFrameSelect_, -1);
    out.pivotSelect = std::exchange(pendingPivotSelect_, -1);
    out.frameMoveFrom = std::exchange(pendingMoveFrom_, -1);
    out.frameMoveTo = std::exchange(pendingMoveTo_, -1);
    if (dragPivot_ >= 0 || pivotDragBegin_) {
      out.pivotDragIdx = dragPivot_;
      out.pivotDragBegin = std::exchange(pivotDragBegin_, false);
      if (pivotDragMoved_) { out.pivotDragMoved = true; out.pivotDragX = pivotDragPos_.x; out.pivotDragY = pivotDragPos_.y; pivotDragMoved_ = false; }
      else if (!out.pivotDragBegin) out.pivotDragIdx = -1;   // parado: nada a fazer
    }
    pivotDragEnded_ = false;
    out.pivotPreset = std::exchange(pendingPivotPreset_, -1);
    out.selectLayer = std::exchange(pendingSelectLayer_, -1);
    out.toggleLayerVis = std::exchange(pendingToggleLayerVis_, -1);
    out.pickSlice = std::exchange(pendingPickSlice_, -1);
    out.pickMultiCtrl = pendingPickCtrl_;
    out.pickMultiShift = pendingPickShift_;
    if (pendingColor_) {
      out.setColor = true;
      for (int c = 0; c < 4; ++c) out.color[c] = (*pendingColor_)[c];
      pendingColor_.reset();
    }
    out.paintBegin = std::exchange(strokeBeginPending_, false);
    out.paintEnd = std::exchange(strokeEndPending_, false);
    if (!strokeScreen_.empty()) {
      const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
      for (const vm::Pixel& p : strokeScreen_) {
        const float u = (p.x - img.x) / std::max(1.f, img.w) * v.texW;
        const float t = (p.y - img.y) / std::max(1.f, img.h) * v.texH;
        out.paintPts.push_back({static_cast<int>(std::floor(u)), static_cast<int>(std::floor(t))});
      }
      strokeScreen_.clear();
    }
    if (pendingClick_) {
      pendingClick_ = false;
      resolveClick(v, out);
    }

    const sui::Box rect = rect_;
    const bool framed = frame_.placed();
    const ToolEngine::SpriteUi::Rect fr = frame_.rect();
    pf_.begin(rect, body_, framed ? &fr : nullptr, sui::handleFor(0));
    auto& clips = pf_.clips;
    auto& list = pf_.list;
    view::ShapeList& chrome = pf_.chrome;
    if (framed) {
      ToolEngine::SpriteUi::Widgets::WindowFrameState st;
      st.active = true;
      st.dragging = frame_.dragging();
      st.docked = frame_.docked();
      auto frameItems = ToolEngine::SpriteUi::Widgets::BuildWindowFrameItems(
          list.owner, frame_.rect(), frame_.metrics(), st, pf_.colors.frame, -2.f, list.paint);
      list.paint += frameItems.size() + 1;
      list.items.insert(list.items.end(), frameItems.begin(), frameItems.end());
    }
    sui::Canvas::appendBody(list.items, rect.x, rect.y, rect.w, rect.h,
                                                view::premultiplied(pf_.colors.panel), 0.f, list.owner, 0u, list.paint);
    // Fundo mais escuro na viewport central para destacar a folha de sprites e separar as 4 zonas (secao 6.5).
    if (body_.w > 0.f && body_.h > 0.f) {
      list.items.push_back(sui::Canvas::solidItem(body_.x, body_.y, body_.w, body_.h,
                                                  view::premultiplied(pf_.colors.viewportBg), 0.f, list.owner, 0u, list.paint++));
    }
    if (v.hasSprite && v.image && body_.w >= 1.f && body_.h >= 1.f) {
      sdl_.setView(kSpriteSlot, v.image);
      appendImage(v, list);
    }
    if (strip_.w > 0.f && strip_.h > 0.f) {   // fundo da fila (opaco, cobre o que sobra da imagem com zoom) e as miniaturas dos quadros
      list.items.push_back(sui::Canvas::solidItem(strip_.x, strip_.y, strip_.w, strip_.h, view::premultiplied(pf_.colors.panel), 0.f,
                                                  list.owner, 0u, list.paint++));
      if (v.hasSprite && v.image) appendStripImages(v, list);
    }

    buttons_.clear();
    tabButtons_.clear();
    pivotButtons_.clear();
    layerButtons_.clear();
    sliceRowButtons_.clear();
    clipRowButtons_.clear();
    pivotRowButtons_.clear();
    swatches_.clear();
    for (auto& cb : channelBoxes_) cb = {};
    hoverTooltip_.clear();

    // Constroi as 4 zonas a partir do layout calculado e do registro unico.
    buildTopBar(v, chrome);
    if (layout_.showLeft) buildLeftBar(v, chrome);
    if (layout_.showRight) buildRightPanel(v, chrome);
    if (layout_.showBottom) buildBottomPanel(v, chrome);

    // Viewport central: grade ou recortes + pivo + colisor + badge de avisos no canto.
    if (v.hasSprite) {
      if (v.alphaMode && v.regions) buildRegions(v, chrome);
      else buildGridAndDoc(v, chrome);
      buildPivotOverlay(v, chrome);
      buildViewportCornerStats(v, chrome);
    } else if (!v.message.empty()) {
      chrome.text({body_.x + body_.w * 0.5f, body_.y + body_.h * 0.5f - 8.f},
                  v.message, kFont, pf_.colors.textDim, true, std::max(40.f, body_.w - 24.f));
    }

    buildStrip(v, chrome);
    if (renaming_) drawRenameBox(chrome);
    if (!hoverTooltip_.empty()) drawTooltip(chrome);
    if (framed) buildHeader(chrome);
    painter_.append(chrome, 0u, list);
    return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
  }

  // Caixa da imagem na viewport: centrada, com zoom e o deslocamento do arraste (botao do meio ou direito).
  [[nodiscard]] sui::Box imageBox(const sui::Box& body, float texW, float texH, float zoom = 1.f) const {
    const float s = std::min(body.w / std::max(1.f, texW), body.h / std::max(1.f, texH)) * std::clamp(zoom, 0.25f, kMaxZoom);
    const float w = texW * s, h = texH * s;
    return {body.x + (body.w - w) * 0.5f + pan_.x, body.y + (body.h - h) * 0.5f + pan_.y, w, h};
  }

private:
  static sui::Box toSui(const tool_shell::Box& b) { return {b.x, b.y, b.w, b.h}; }

  void updateChannelDrag(float mx) {
    if (dragChannel_ < 0 || dragChannel_ > 3) return;
    const sui::Box& b = channelBoxes_[dragChannel_];
    if (b.w <= 1.f) return;
    const float t = std::clamp((mx - b.x) / b.w, 0.f, 1.f);
    std::array<std::uint8_t, 4> next = lastColor_;
    next[static_cast<std::size_t>(dragChannel_)] = static_cast<std::uint8_t>(std::lround(t * 255.f));
    pendingColor_ = next;
  }

  bool isToolActive(const Values& v, Action a) const {
    switch (a) {
      case Action::TogglePivot: return v.pivotMode;
      case Action::ToggleAlpha: return v.alphaMode;
      case Action::ToggleSnapPixel: return v.snapPixel;
      case Action::ModeSelect: return !v.pivotMode && !v.paintMode;
      case Action::PaintPencil: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Pencil);
      case Action::PaintBrush: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Brush);
      case Action::PaintEraser: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Eraser);
      case Action::PaintFill: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Fill);
      case Action::PaintEyedropper: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Eyedropper);
      case Action::PaintLine: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Line);
      case Action::PaintRect: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Rect);
      case Action::PreviewPlay: return v.previewPlaying;
      case Action::ToggleOnion: return v.onion;
      default: return false;
    }
  }

  bool isToolEnabled(const Values& v, Action a) const {
    if (a == Action::Undo) return v.canUndo;
    if (a == Action::Redo) return v.canRedo;
    if (a == Action::PaintSave || a == Action::ExportJson || a == Action::CropToSlice || a == Action::DuplicateSlice)
      return v.hasSprite;
    if (a == Action::ImportImage) return true;   // sempre: e assim que o sprite ganha a primeira imagem
    return true;
  }

  void appendImage(const Values& v, view::PaintList& list) const {
    Elm::ImageSource src;
    src.textureSlice = sui::kViewSliceBase + kSpriteSlot;
    src.textureSize = {v.texW, v.texH};
    src.loaded = static_cast<bool>(v.image);
    src.fit = Elm::ImageFit::Contain;
    const sui::Box ib = imageBox(body_, v.texW, v.texH, zoom_);
    const SU::Rect content{{ib.x, ib.y}, {ib.w, ib.h}};   // zoom e arraste valem para a imagem tambem (o recorte 1 limita a viewport)
    const std::vector<SR::UIRenderItem> built =
        Elm::BuildImageSourceItems(list.owner, content, src, {1.f, 1.f, 1.f, 1.f}, Elm::ImageStyle{}, 1u, 0.f, list.paint);
    list.paint += built.size() + 1;
    list.items.insert(list.items.end(), built.begin(), built.end());
  }

  // Barra superior (Arquivo + Undo/Redo + Snap) lida da tabela unica.
  void buildTopBar(const Values& v, view::ShapeList& out) {
    const sui::Box bar = toSui(layout_.top);
    out.line({bar.x, bar.y + bar.h}, {bar.x + bar.w, bar.y + bar.h}, 1.f, pf_.colors.border);
    const float y = bar.y + (bar.h - kBtnH) * 0.5f;
    toolbar_row::ToolbarRow row{out, painter_, bar.x + kPad, y,
                                {pf_.colors.button, pf_.colors.buttonOn, pf_.colors.text, pf_.colors.textDim}};
    const auto& reg = toolRegistry();
    const auto topTools = tool_shell::toolsInZone(reg.data(), reg.size(), tool_shell::Zone::Top);
    const char* prevGroup = nullptr;
    for (const tool_shell::ToolSpec* spec : topTools) {
      if (prevGroup && std::string_view(prevGroup) != spec->group) row.separator();
      prevGroup = spec->group;
      const Action a = static_cast<Action>(spec->id);
      const bool en = spec->implemented && isToolEnabled(v, a);
      const bool on = isToolActive(v, a);
      const sui::Box b = row.iconButton(spec->label, static_cast<tool_icons::Icon>(spec->icon), {.active = on, .dim = !en});
      if (on) tool_icons::strokeRect(out, {b.x, b.y}, {b.x + b.w, b.y + b.h}, 1.5f, pf_.colors.accent);
      if (en) buttons_.push_back({b, a});
      if (b.contains(mouse_.x, mouse_.y)) hoverTooltip_ = tool_shell::formatTooltip(editor::T(spec->label), *spec);
    }
    const std::string status = std::to_string(v.cols) + "x" + std::to_string(v.rows) + " #" + std::to_string(v.frame)
                             + " " + std::to_string(static_cast<int>(std::round(zoom_ * 100.f))) + "%";
    if (row.x() + 120.f < bar.x + bar.w) {
      out.text({row.x() + 8.f, y + (kBtnH - kFont) * 0.5f}, status, kFont, pf_.colors.textDim);
    }
    // Botoes de zoom (- / +) no canto direito da barra superior.
    zoomOutBox_ = {bar.x + bar.w - 56.f, y, 24.f, kBtnH};
    zoomInBox_ = {bar.x + bar.w - 28.f, y, 24.f, kBtnH};
    auto drawZoomBtn = [&](const sui::Box& b, const char* lbl) {
      const bool hot = b.contains(mouse_.x, mouse_.y);
      out.rectFilled({b.x - 1.f, b.y - 1.f}, {b.x + b.w + 1.f, b.y + b.h + 1.f}, pf_.colors.border, 5.f);
      out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, hot ? pf_.colors.buttonOn : pf_.colors.button, 4.f);
      out.text({b.x + b.w * 0.5f, b.y + (b.h - kFont) * 0.5f}, lbl, kFont, pf_.colors.text, true);
    };
    drawZoomBtn(zoomOutBox_, "-");
    drawZoomBtn(zoomInBox_, "+");
  }

  // Barra lateral esquerda: apenas ferramentas de manipulacao (botoes 28x28, indicador ativo, hover e tooltip).
  void buildLeftBar(const Values& v, view::ShapeList& out) {
    const sui::Box left = toSui(layout_.left);
    out.line({left.x + left.w, left.y}, {left.x + left.w, left.y + left.h}, 1.f, pf_.colors.border);
    const auto& reg = toolRegistry();
    const auto leftTools = tool_shell::toolsInZone(reg.data(), reg.size(), tool_shell::Zone::Left);
    // Cabe todas as ferramentas (manipulacao + pintura): em janela baixa os botoes encolhem em vez de sumir.
    float need = 12.f;
    for (std::size_t i = 0; i < leftTools.size(); ++i) need += 28.f + 5.f + ((i > 0 && std::string_view(leftTools[i - 1]->group) != leftTools[i]->group) ? 8.f : 0.f);
    const bool tight = need > left.h;
    const float sz = tight ? 22.f : 28.f, gap = tight ? 2.f : 5.f, sep = tight ? 4.f : 8.f;
    float y = left.y + (tight ? 4.f : 8.f);
    const float x = left.x + (left.w - sz) * 0.5f;
    const char* prevGroup = nullptr;
    for (const tool_shell::ToolSpec* spec : leftTools) {
      if (prevGroup && std::string_view(prevGroup) != spec->group) {
        out.line({left.x + 6.f, y + 1.f}, {left.x + left.w - 6.f, y + 1.f}, 1.f, pf_.colors.border);
        y += sep;
      }
      prevGroup = spec->group;
      if (y + sz > left.y + left.h - 4.f) break;
      const Action a = static_cast<Action>(spec->id);
      const bool en = spec->implemented && isToolEnabled(v, a);
      const bool on = isToolActive(v, a);
      const sui::Box b{x, y, sz, sz};
      const bool hov = en && b.contains(mouse_.x, mouse_.y);
      const view::Color bg = on ? pf_.colors.buttonOn : (hov ? pf_.colors.accent : pf_.colors.button);
      const view::Color ink = en ? pf_.colors.text : pf_.colors.textDim;
      out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, bg, ui_style::buttonRadius());
      if (on) {
        out.rectFilled({left.x + 1.f, b.y + 4.f}, {left.x + 4.f, b.y + b.h - 4.f}, pf_.colors.accent, 1.5f);
        tool_icons::strokeRect(out, {b.x, b.y}, {b.x + b.w, b.y + b.h}, 1.5f, pf_.colors.accent);   // contorno: ferramenta ativa clara
      }
      tool_icons::drawIcon(out, static_cast<tool_icons::Icon>(spec->icon), b, ink);
      if (en) buttons_.push_back({b, a});
      if (b.contains(mouse_.x, mouse_.y)) hoverTooltip_ = tool_shell::formatTooltip(editor::T(spec->label), *spec);
      y += sz + gap;
    }
  }

  // Botao compacto com estado de hover reutilizado no painel direito e inferior.
  sui::Box smallButton(view::ShapeList& out, float x, float y, float w, float h,
                       const std::string& label, Action a, bool active = false, bool enabled = true) {
    const sui::Box b{x, y, w, h};
    const bool hov = enabled && a != Action::None && b.contains(mouse_.x, mouse_.y);
    const view::Color bg = active ? pf_.colors.buttonOn : (hov ? pf_.colors.accent : pf_.colors.button);
    out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, bg, ui_style::buttonRadius());
    out.text({b.x + b.w * 0.5f, b.y + (b.h - kSmallFont) * 0.5f}, label, kSmallFont,
             enabled ? pf_.colors.text : pf_.colors.textDim, true, b.w - 4.f);
    if (enabled && a != Action::None) buttons_.push_back({b, a});
    return b;
  }

  // Painel direito: configuracao em abas (Slice, Pivot, Col, Layers, Warn) + ui_scrollbar.hpp.
  void buildRightPanel(const Values& v, view::ShapeList& out) {
    const sui::Box r = toSui(layout_.right);
    out.line({r.x, r.y}, {r.x, r.y + r.h}, 1.f, pf_.colors.border);

    // Faixa de abas no topo do painel direito.
    static constexpr const char* kTabs[6] = {"Slice", "Pivot", "Col", "Lay", "Anim", "Warn"};
    const float tabH = 22.f;
    const float tabW = (r.w - 8.f) / 6.f;
    for (int i = 0; i < 6; ++i) {
      const sui::Box tb{r.x + 4.f + i * tabW, r.y + 4.f, tabW - 2.f, tabH};
      out.rectFilled({tb.x, tb.y}, {tb.x + tb.w, tb.y + tb.h},
                     rightTab_ == i ? pf_.colors.buttonOn : pf_.colors.button, ui_style::buttonRadius());
      out.text({tb.x + tb.w * 0.5f, tb.y + (tb.h - kSmallFont) * 0.5f}, kTabs[i], kSmallFont, pf_.colors.text, true);
      tabButtons_.push_back({tb, i});
    }

    const float viewTop = r.y + tabH + 10.f;
    rightViewH_ = std::max(1.f, r.y + r.h - viewTop - 6.f);
    const float contentX = r.x + 6.f;
    const float contentW = std::max(40.f, r.w - 14.f - ui_scrollbar::kWidth);
    float y = viewTop - rightScroll_;
    const float yStart = y;

    auto visibleRow = [&](float ry, float rh) { return ry + rh >= viewTop && ry <= viewTop + rightViewH_; };

    if (rightTab_ == 0) { // --- Aba Slice (Fatiamento + Lista de recortes) ---
      if (visibleRow(y, 20.f)) {   // Q-213: a imagem do sprite vem do disco (dialogo) ou do asset selecionado no painel Assets
        smallButton(out, contentX, y, contentW * 0.48f, 20.f, "Import...", Action::ImportImage);
        smallButton(out, contentX + contentW * 0.52f, y, contentW * 0.48f, 20.f, "Use asset", Action::UseAssetImage);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "New W: " + std::to_string(newW_), kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::NewWMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::NewWPlus);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "New H: " + std::to_string(newH_), kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::NewHMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::NewHPlus);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) smallButton(out, contentX, y, contentW, 20.f, "New image", Action::NewImage);
      y += 24.f;
      if (!v.importNote.empty()) {
        if (visibleRow(y, 16.f)) out.text({contentX, y}, v.importNote, kSmallFont, pf_.colors.textDim, false, contentW);
        y += 18.f;
      }
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "Cols: " + std::to_string(v.cols), kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ColsMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ColsPlus);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "Rows: " + std::to_string(v.rows), kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::RowsMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::RowsPlus);
      }
      y += 26.f;
      if (visibleRow(y, 20.f)) {
        smallButton(out, contentX, y, contentW * 0.48f, 20.f, "Rename", Action::BatchRename, false, v.hasSprite);
        smallButton(out, contentX + contentW * 0.52f, y, contentW * 0.48f, 20.f, "All", Action::SelectAllSlices, false, v.hasSprite);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        smallButton(out, contentX, y, contentW * 0.48f, 20.f, "Resize 0.5x", Action::ResizeHalf, false, v.hasSprite);
        smallButton(out, contentX + contentW * 0.52f, y, contentW * 0.48f, 20.f, "Resize 2x", Action::ResizeDouble, false, v.hasSprite);
      }
      y += 26.f;
      if (v.sheet && !v.sheet->slices.empty()) {
        if (visibleRow(y, 16.f)) out.text({contentX, y}, "Slices (" + std::to_string(v.sheet->slices.size()) + ")", kSmallFont, pf_.colors.textDim);
        y += 18.f;
        for (std::size_t i = 0; i < v.sheet->slices.size(); ++i) {
          if (visibleRow(y, 20.f)) {
            const auto& sl = v.sheet->slices[i];
            const sui::Box sb{contentX, y, contentW, 20.f};
            out.rectFilled({sb.x, sb.y}, {sb.x + sb.w, sb.y + sb.h},
                           sl.selected ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
            out.text({sb.x + 5.f, sb.y + 4.f}, sl.name, kSmallFont, pf_.colors.text, false, sb.w - 10.f);
            sliceRowButtons_.push_back({sb, static_cast<int>(i)});
          }
          y += 22.f;
        }
      }
    } else if (rightTab_ == 1) { // --- Aba Pivot (9 posicoes + Px/Norm + Copiar) ---
      if (visibleRow(y, 16.f)) out.text({contentX, y}, "Pivot 9-Pos", kSmallFont, pf_.colors.textDim);
      y += 18.f;
      const float cell = 24.f;
      const float gx = contentX + (contentW - cell * 3.f - 8.f) * 0.5f;
      static constexpr const char* kP9[9] = {"TL", "T", "TR", "L", "C", "R", "BL", "B", "BR"};
      for (int p = 0; p < 9; ++p) {
        const float px = gx + (p % 3) * (cell + 4.f);
        const float py = y + (p / 3) * (cell + 4.f);
        if (visibleRow(py, cell)) {
          const sui::Box pb{px, py, cell, cell};
          out.rectFilled({pb.x, pb.y}, {pb.x + pb.w, pb.y + pb.h}, pf_.colors.button, 3.f);
          out.text({pb.x + pb.w * 0.5f, pb.y + 6.f}, kP9[p], kSmallFont, pf_.colors.text, true);
          pivotButtons_.push_back({pb, p});
        }
      }
      y += (cell + 4.f) * 3.f + 8.f;
      if (visibleRow(y, 18.f)) {
        char buf[64];
        if (v.pivotInPixels) std::snprintf(buf, sizeof(buf), "Px: %.1f, %.1f", v.pivotX * v.texW / std::max(1, v.cols), v.pivotY * v.texH / std::max(1, v.rows));
        else std::snprintf(buf, sizeof(buf), "Norm: %.2f, %.2f", v.pivotX, v.pivotY);
        out.text({contentX, y}, buf, kSmallFont, pf_.colors.text);
      }
      y += 22.f;
      if (visibleRow(y, 20.f)) smallButton(out, contentX, y, contentW, 20.f, v.pivotInPixels ? "Mode: Pixels" : "Mode: 0..1", Action::TogglePivotUnits);
      y += 24.f;
      if (visibleRow(y, 20.f)) smallButton(out, contentX, y, contentW, 20.f, "Copy Pivot to All", Action::PivotCopyAll, false, v.hasSprite);
      y += 24.f;
      // Q-213: pontos nomeados do recorte (ex.: hand, feet). Arraste no viewport (modo Pivot); * = principal.
      if (visibleRow(y, 16.f)) out.text({contentX, y}, "Named points", kSmallFont, pf_.colors.textDim);
      y += 18.f;
      const int psi = editSliceIndex(v);
      const bool havePs = psi >= 0;
      if (visibleRow(y, 20.f)) {
        const float bw = (contentW - 9.f) / 4.f;
        smallButton(out, contentX, y, bw, 20.f, "+Add", Action::PivotAdd, false, havePs);
        smallButton(out, contentX + (bw + 3.f), y, bw, 20.f, "Name", Action::PivotRename, false, havePs);
        smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Main", Action::PivotMain, false, havePs);
        smallButton(out, contentX + (bw + 3.f) * 3.f, y, bw, 20.f, "Del", Action::PivotRemove, false, havePs);
      }
      y += 24.f;
      if (havePs) {
        const auto& pl = v.sheet->slices[static_cast<std::size_t>(psi)].pivots;
        if (pl.empty() && visibleRow(y, 16.f)) out.text({contentX, y}, "Only the main pivot (Add creates points)", kSmallFont, pf_.colors.textDim, false, contentW);
        if (pl.empty()) y += 18.f;
        for (std::size_t i = 0; i < pl.size(); ++i) {
          if (visibleRow(y, 20.f)) {
            const sui::Box rb{contentX, y, contentW, 20.f};
            out.rectFilled({rb.x, rb.y}, {rb.x + rb.w, rb.y + rb.h}, static_cast<int>(i) == v.activePivot ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
            out.text({rb.x + 5.f, rb.y + 4.f}, (pl[i].main ? "* " : "  ") + pl[i].name, kSmallFont, pf_.colors.text, false, rb.w - 10.f);
            pivotRowButtons_.push_back({rb, static_cast<int>(i)});
          }
          y += 22.f;
        }
      }
    } else if (rightTab_ == 2) { // --- Aba Collider 2D (Caixa / Circulo + Offset) ---
      const auto activeKind = (v.sheet && v.sheet->activeIndex >= 0 && v.sheet->activeIndex < static_cast<int>(v.sheet->slices.size()))
          ? v.sheet->slices[static_cast<std::size_t>(v.sheet->activeIndex)].collider.kind
          : sprite_slicing::ColliderKind::None;
      if (visibleRow(y, 20.f)) {
        const float bw = (contentW - 6.f) / 3.f;
        smallButton(out, contentX, y, bw, 20.f, "Off", Action::ColliderNone, activeKind == sprite_slicing::ColliderKind::None);
        smallButton(out, contentX + bw + 3.f, y, bw, 20.f, "Box", Action::ColliderBox, activeKind == sprite_slicing::ColliderKind::Box);
        smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Circle", Action::ColliderCircle, activeKind == sprite_slicing::ColliderKind::Circle);
      }
      y += 26.f;
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "Offset X", kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ColliderOffXMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ColliderOffXPlus);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "Offset Y", kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ColliderOffYMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ColliderOffYPlus);
      }
      y += 26.f;
    } else if (rightTab_ == 3) { // --- Aba Layers (Camadas + Opacidade + Mesclar + Achatar) ---
      if (visibleRow(y, 20.f)) {
        const float bw = (contentW - 6.f) / 3.f;
        smallButton(out, contentX, y, bw, 20.f, "+New", Action::LayerAdd, false, v.hasSprite);
        smallButton(out, contentX + bw + 3.f, y, bw, 20.f, "Merge", Action::LayerMergeDown, false, v.hasSprite);
        smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Flat", Action::LayerFlatten, false, v.hasSprite);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        const int opPct = (v.layers && v.activeLayer >= 0 && v.activeLayer < static_cast<int>(v.layers->size()))
            ? static_cast<int>(std::lround((*v.layers)[static_cast<std::size_t>(v.activeLayer)].opacity * 100.f))
            : 100;
        out.text({contentX, y + 4.f}, "Opacity: " + std::to_string(opPct) + "%", kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::LayerOpMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::LayerOpPlus);
      }
      y += 26.f;
      if (v.layers) {
        for (int i = static_cast<int>(v.layers->size()) - 1; i >= 0; --i) {
          if (visibleRow(y, 22.f)) {
            const auto& L = (*v.layers)[static_cast<std::size_t>(i)];
            const sui::Box vb{contentX, y, 20.f, 20.f};
            const sui::Box rb{contentX + 24.f, y, std::max(20.f, contentW - 24.f), 20.f};
            out.rectFilled({vb.x, vb.y}, {vb.x + vb.w, vb.y + vb.h}, L.visible ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
            out.text({vb.x + 10.f, vb.y + 4.f}, L.visible ? "V" : "-", kSmallFont, pf_.colors.text, true);
            out.rectFilled({rb.x, rb.y}, {rb.x + rb.w, rb.y + rb.h}, i == v.activeLayer ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
            out.text({rb.x + 5.f, rb.y + 4.f}, L.name, kSmallFont, pf_.colors.text, false, rb.w - 8.f);
            layerButtons_.push_back({vb, rb, i});
          }
          y += 24.f;
        }
      }
    } else if (rightTab_ == 4) { // --- Aba Anim (Q-213): clipes, fps, velocidade, loop e duracao por quadro ---
      const bool have = v.clips && v.clip >= 0 && v.clip < static_cast<int>(v.clips->size());
      if (visibleRow(y, 20.f)) {
        const float bw = (contentW - 6.f) / 3.f;
        smallButton(out, contentX, y, bw, 20.f, "+New", Action::ClipNew, false, v.hasSprite);
        smallButton(out, contentX + bw + 3.f, y, bw, 20.f, "Name", Action::ClipRename, false, have);
        smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Del", Action::ClipDelete, false, have);
      }
      y += 26.f;
      if (v.clips) {
        for (std::size_t i = 0; i < v.clips->size(); ++i) {
          if (visibleRow(y, 20.f)) {
            const auto& c = (*v.clips)[i];
            const sui::Box rb{contentX, y, contentW, 20.f};
            out.rectFilled({rb.x, rb.y}, {rb.x + rb.w, rb.y + rb.h}, static_cast<int>(i) == v.clip ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
            out.text({rb.x + 5.f, rb.y + 4.f}, c.name + "  (" + std::to_string(c.frames.size()) + ")", kSmallFont, pf_.colors.text, false, rb.w - 10.f);
            clipRowButtons_.push_back({rb, static_cast<int>(i)});
          }
          y += 22.f;
        }
        if (v.clips->empty()) {
          if (visibleRow(y, 16.f)) out.text({contentX, y}, "No clips. +New, then pick slices in the strip.", kSmallFont, pf_.colors.textDim, false, contentW);
          y += 20.f;
        }
      }
      if (have) {
        const auto& c = (*v.clips)[static_cast<std::size_t>(v.clip)];
        y += 4.f;
        char buf[48];
        if (visibleRow(y, 20.f)) {
          std::snprintf(buf, sizeof buf, "FPS: %.0f", c.fps);
          out.text({contentX, y + 4.f}, buf, kSmallFont, pf_.colors.text);
          smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ClipFpsMinus);
          smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ClipFpsPlus);
        }
        y += 24.f;
        if (visibleRow(y, 20.f)) {
          std::snprintf(buf, sizeof buf, "Speed: %.2fx", c.speed);
          out.text({contentX, y + 4.f}, buf, kSmallFont, pf_.colors.text);
          smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ClipSpeedMinus);
          smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ClipSpeedPlus);
        }
        y += 24.f;
        if (visibleRow(y, 20.f)) {
          const char* ln = c.loop == sprite_anim::LoopMode::Once ? "Play: Once" : c.loop == sprite_anim::LoopMode::PingPong ? "Play: Ping-pong" : "Play: Loop";
          smallButton(out, contentX, y, contentW, 20.f, ln, Action::ClipLoop);
        }
        y += 26.f;
        const bool fr = v.clipFrame >= 0 && v.clipFrame < static_cast<int>(c.frames.size());
        if (visibleRow(y, 16.f)) {
          if (fr) std::snprintf(buf, sizeof buf, "Frame %d (slice %d)", v.clipFrame + 1, c.frames[static_cast<std::size_t>(v.clipFrame)].slice);
          else std::snprintf(buf, sizeof buf, "Pick a frame in the strip");
          out.text({contentX, y}, buf, kSmallFont, pf_.colors.textDim);
        }
        y += 18.f;
        if (fr && visibleRow(y, 20.f)) {
          const float d = c.frames[static_cast<std::size_t>(v.clipFrame)].duration;
          if (d > 0.f) std::snprintf(buf, sizeof buf, "Time: %.2fs", d); else std::snprintf(buf, sizeof buf, "Time: auto");
          out.text({contentX, y + 4.f}, buf, kSmallFont, pf_.colors.text);
          smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::FrameDurMinus);
          smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::FrameDurPlus);
        }
        if (fr) y += 26.f;
      }
    } else { // --- Aba Warn (Avisos de sobreposicao e recorte vazio) ---
      const std::size_t nWarn = v.warnings ? v.warnings->size() : 0;
      if (visibleRow(y, 18.f)) {
        out.text({contentX, y}, nWarn == 0 ? "No warnings" : (std::to_string(nWarn) + " warning(s)"), kSmallFont,
                 nWarn == 0 ? pf_.colors.textDim : view::Rgba(255, 190, 70, 255));
      }
      y += 22.f;
      if (v.warnings) {
        for (const auto& w : *v.warnings) {
          if (visibleRow(y, 18.f)) {
            const std::string msg = w.kind == sprite_slicing::SliceWarning::Kind::Overlap
                ? ("Overlap: #" + std::to_string(w.sliceA) + " & #" + std::to_string(w.sliceB))
                : ("Empty slice #" + std::to_string(w.sliceA));
            out.text({contentX, y}, msg, kSmallFont, view::Rgba(255, 190, 70, 255), false, contentW);
          }
          y += 18.f;
        }
      }
    }

    rightContentH_ = std::max(0.f, y - yStart);
    rightScroll_ = ui_scrollbar::clampScroll(rightScroll_, rightContentH_, rightViewH_);
    rightScrollBar_.layout({r.x + r.w - ui_scrollbar::kWidth - ui_scrollbar::kInset, viewTop, ui_scrollbar::kWidth, rightViewH_},
                           rightContentH_, rightViewH_);
    for (const auto& q : rightScrollBar_.quads(palette::active(), rightScroll_)) {
      if (q.rect.w > 0.f && q.rect.h > 0.f) {
        out.rectFilled({q.rect.x, q.rect.y}, {q.rect.x + q.rect.w, q.rect.y + q.rect.h},
                       view::rgbaF(q.color.r, q.color.g, q.color.b, 0.85f), 3.f);
      }
    }
  }

  // Painel inferior recolhivel: tamanho/forma do pincel + seletor de cor RGBA com canal Alfa (#61).
  void buildBottomPanel(const Values& v, view::ShapeList& out) {
    const sui::Box hdr = toSui(layout_.bottomHeader);
    out.line({hdr.x, hdr.y}, {hdr.x + hdr.w, hdr.y}, 1.f, pf_.colors.border);
    out.rectFilled({hdr.x, hdr.y}, {hdr.x + hdr.w, hdr.y + hdr.h}, pf_.colors.button, 0.f);
    tool_icons::drawIcon(out, layout_.bottomOpen ? tool_icons::Icon::ChevronDown : tool_icons::Icon::ChevronUp,
                         {hdr.x + 4.f, hdr.y + 2.f, 18.f, 18.f}, pf_.colors.text);
    out.text({hdr.x + 26.f, hdr.y + (hdr.h - kSmallFont) * 0.5f},
             layout_.bottomOpen ? "Brush & Color (RGBA)" : "Brush & Color (click to expand)",
             kSmallFont, pf_.colors.text);
    if (!layout_.bottomOpen || layout_.bottomBody.empty()) return;

    const sui::Box body = toSui(layout_.bottomBody);
    const float x = body.x + kPad;
    const float y0 = body.y + 6.f;

    // Forma, tamanho e tolerancia do balde: duas linhas a esquerda (as ferramentas ficam na coluna esquerda da janela).
    float x1 = x;
    smallButton(out, x1, y0, 44.f, 20.f, v.brushRound ? "Round" : "Square", Action::ToggleBrushShape);
    x1 += 48.f;
    out.text({x1, y0 + 4.f}, "Sz:" + std::to_string(v.brushSize), kSmallFont, pf_.colors.textDim);
    x1 += 36.f;
    smallButton(out, x1, y0, 18.f, 20.f, "-", Action::BrushSizeMinus);
    smallButton(out, x1 + 20.f, y0, 18.f, 20.f, "+", Action::BrushSizePlus);
    const float y1 = y0 + 26.f;
    x1 = x;
    out.text({x1, y1 + 4.f}, "Tol:" + std::to_string(v.fillTolerance), kSmallFont, pf_.colors.textDim);
    x1 += 44.f;
    smallButton(out, x1, y1, 18.f, 20.f, "-", Action::FillTolMinus);
    smallButton(out, x1 + 20.f, y1, 18.f, 20.f, "+", Action::FillTolPlus);
    smallButton(out, x1 + 44.f, y1, 44.f, 20.f, v.shapeFill ? "Solid" : "Edge", Action::ToggleShapeFill);   // retangulo cheio ou contorno
    x1 += 46.f;

    // Seletor de cor RGBA com canal Alfa (#61) a direita da faixa inferior.
    const float pickerX = x1 + 50.f;
    if (pickerX + 140.f <= body.x + body.w) {
      // Amostra da cor atual (com fundo xadrez para evidenciar o canal alfa).
      const sui::Box prev{pickerX, y0, 32.f, 48.f};
      out.rectFilled({prev.x, prev.y}, {prev.x + prev.w, prev.y + prev.h}, view::Rgba(170, 170, 170, 255), 3.f);
      out.rectFilled({prev.x, prev.y}, {prev.x + prev.w * 0.5f, prev.y + prev.h * 0.5f}, view::Rgba(110, 110, 110, 255), 0.f);
      out.rectFilled({prev.x + prev.w * 0.5f, prev.y + prev.h * 0.5f}, {prev.x + prev.w, prev.y + prev.h}, view::Rgba(110, 110, 110, 255), 0.f);
      out.rectFilled({prev.x, prev.y}, {prev.x + prev.w, prev.y + prev.h},
                     view::Rgba(v.paintColor[0], v.paintColor[1], v.paintColor[2], v.paintColor[3]), 3.f);

      static constexpr const char* kChNames[4] = {"R", "G", "B", "A"};
      const view::Color kChCol[4] = {
        view::Rgba(220, 70, 70, 255), view::Rgba(70, 200, 90, 255),
        view::Rgba(70, 140, 235, 255), view::Rgba(220, 220, 220, 255),
      };
      const float sliderX = pickerX + 40.f;
      const float sliderW = std::min(130.f, std::max(50.f, body.x + body.w - sliderX - 42.f));
      for (int c = 0; c < 4; ++c) {
        const float sy = y0 + c * 13.f;
        out.text({sliderX - 12.f, sy}, kChNames[c], kSmallFont, pf_.colors.textDim);
        const sui::Box sb{sliderX, sy + 2.f, sliderW, 9.f};
        channelBoxes_[c] = sb;
        out.rectFilled({sb.x, sb.y}, {sb.x + sb.w, sb.y + sb.h}, pf_.colors.button, 2.f);
        const float fillW = sb.w * (static_cast<float>(v.paintColor[c]) / 255.f);
        if (fillW > 0.5f) out.rectFilled({sb.x, sb.y}, {sb.x + fillW, sb.y + sb.h}, kChCol[c], 2.f);
        out.text({sb.x + sb.w + 4.f, sy}, std::to_string(v.paintColor[c]), kSmallFont, pf_.colors.textDim);
      }

      // Swatches rapidos se sobrar largura.
      const float swX = sliderX + sliderW + 34.f;
      if (swX + 56.f <= body.x + body.w) {
        static constexpr std::array<std::array<std::uint8_t, 4>, 8> kPalette = {{
          {255, 255, 255, 255}, {0, 0, 0, 255}, {230, 60, 60, 255}, {60, 200, 90, 255},
          {65, 140, 240, 255}, {245, 210, 60, 255}, {200, 90, 230, 255}, {255, 255, 255, 128},
        }};
        for (int i = 0; i < 8; ++i) {
          const sui::Box sw{swX + (i % 4) * 14.f, y0 + (i / 4) * 16.f, 12.f, 12.f};
          out.rectFilled({sw.x, sw.y}, {sw.x + sw.w, sw.y + sw.h},
                         view::Rgba(kPalette[i][0], kPalette[i][1], kPalette[i][2], kPalette[i][3]), 2.f);
          swatches_.push_back({sw, kPalette[i]});
        }
      }
    }
  }

  // Grade, recortes do documento, pivo em cruz (#27) e preview de colisor 2D (#38).
  void buildGridAndDoc(const Values& v, view::ShapeList& out) const {
    const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
    const float cw = img.w / static_cast<float>(std::max(1, v.cols));
    const float ch = img.h / static_cast<float>(std::max(1, v.rows));
    for (int c = 0; c <= v.cols; ++c) out.line({img.x + cw * c, img.y}, {img.x + cw * c, img.y + img.h}, 1.f, kGrid);
    for (int r = 0; r <= v.rows; ++r) out.line({img.x, img.y + ch * r}, {img.x + img.w, img.y + ch * r}, 1.f, kGrid);
    const int fc = v.frame % std::max(1, v.cols), fr = v.frame / std::max(1, v.cols);
    const float x0 = img.x + cw * fc, y0 = img.y + ch * fr;
    if (!v.paintMode) out.rectFilled({x0, y0}, {x0 + cw, y0 + ch}, kFrame);   // pintando: o veu tingiria as cores pintadas
    // Cruz do pivo (#27)
    const float px = x0 + cw * v.pivotX, py = y0 + ch * v.pivotY;
    const view::Color pc = v.pivotMode ? kPivotOn : kPivot;
    out.line({px - 7.f, py}, {px + 7.f, py}, 1.5f, pc);
    out.line({px, py - 7.f}, {px, py + 7.f}, 1.5f, pc);
    out.circle({px, py}, 5.f, kPivotRing, 1.f);

    // Grade de pixels (so com zoom: cada pixel da imagem com 7 px de tela ou mais) e previa de linha/retangulo.
    const float pw = img.w / std::max(1.f, v.texW), ph = img.h / std::max(1.f, v.texH);
    if (pw >= 7.f && ph >= 7.f) {
      const view::Color gc = view::Rgba(255, 255, 255, 36);
      const float ya = std::max(img.y, body_.y), yb = std::min(img.y + img.h, body_.y + body_.h);
      const float xa = std::max(img.x, body_.x), xb = std::min(img.x + img.w, body_.x + body_.w);
      const int ix0 = std::max(0, static_cast<int>(std::floor((body_.x - img.x) / pw))), ix1 = std::min(static_cast<int>(v.texW), static_cast<int>(std::ceil((body_.x + body_.w - img.x) / pw)));
      const int iy0 = std::max(0, static_cast<int>(std::floor((body_.y - img.y) / ph))), iy1 = std::min(static_cast<int>(v.texH), static_cast<int>(std::ceil((body_.y + body_.h - img.y) / ph)));
      for (int x = ix0; x <= ix1; ++x) out.line({img.x + pw * x, ya}, {img.x + pw * x, yb}, 1.f, gc);
      for (int y = iy0; y <= iy1; ++y) out.line({xa, img.y + ph * y}, {xb, img.y + ph * y}, 1.f, gc);
    }
    if (v.shapeActive && v.paintMode) {
      const view::Color sc = view::Rgba(v.paintColor[0], v.paintColor[1], v.paintColor[2], 255);
      const float ax = img.x + (static_cast<float>(v.shapeX0) + 0.5f) * pw, ay = img.y + (static_cast<float>(v.shapeY0) + 0.5f) * ph;
      const float bx = img.x + (static_cast<float>(v.shapeX1) + 0.5f) * pw, by = img.y + (static_cast<float>(v.shapeY1) + 0.5f) * ph;
      if (v.shapeKind == 1) {
        if (v.shapeFill) out.rectFilled({std::min(ax, bx) - pw * 0.5f, std::min(ay, by) - ph * 0.5f}, {std::max(ax, bx) + pw * 0.5f, std::max(ay, by) + ph * 0.5f}, view::Rgba(v.paintColor[0], v.paintColor[1], v.paintColor[2], 110));
        out.line({ax, ay}, {bx, ay}, 1.5f, sc); out.line({bx, ay}, {bx, by}, 1.5f, sc);
        out.line({bx, by}, {ax, by}, 1.5f, sc); out.line({ax, by}, {ax, ay}, 1.5f, sc);
      } else {
        out.line({ax, ay}, {bx, by}, 1.5f, sc);
      }
    }

    // Preview dos recortes e colisores 2D do documento (#38).
    if (v.sheet && !v.sheet->slices.empty()) {
      const float sx = img.w / std::max(1.f, v.texW), sy = img.h / std::max(1.f, v.texH);
      for (const auto& sl : v.sheet->slices) {
        const vm::Pixel a{img.x + sl.rect.x * sx, img.y + sl.rect.y * sy};
        const vm::Pixel b{a.x + sl.rect.w * sx, a.y + sl.rect.h * sy};
        if (sl.selected && !v.paintMode) out.rectFilled(a, b, view::Rgba(90, 220, 140, 40));
        if (sl.collider.kind == sprite_slicing::ColliderKind::Box) {
          const float cx = (a.x + b.x) * 0.5f + sl.collider.offsetX * sx;
          const float cy = (a.y + b.y) * 0.5f + sl.collider.offsetY * sy;
          const float hw = sl.collider.width * 0.5f * sx, hh = sl.collider.height * 0.5f * sy;
          out.line({cx - hw, cy - hh}, {cx + hw, cy - hh}, 1.5f, kCollider);
          out.line({cx + hw, cy - hh}, {cx + hw, cy + hh}, 1.5f, kCollider);
          out.line({cx + hw, cy + hh}, {cx - hw, cy + hh}, 1.5f, kCollider);
          out.line({cx - hw, cy + hh}, {cx - hw, cy - hh}, 1.5f, kCollider);
        } else if (sl.collider.kind == sprite_slicing::ColliderKind::Circle) {
          const float cx = (a.x + b.x) * 0.5f + sl.collider.offsetX * sx;
          const float cy = (a.y + b.y) * 0.5f + sl.collider.offsetY * sy;
          out.circle({cx, cy}, sl.collider.radius * std::min(sx, sy), kCollider, 1.5f);
        }
      }
    }
  }

  // Pontos nomeados do recorte em edicao: cruz + nome, o principal em amarelo, o ativo com anel. Guarda as alcas para arrastar.
  void buildPivotOverlay(const Values& v, view::ShapeList& out) {
    pivotHandles_.clear();
    sliceScreen_ = {};
    const int si = editSliceIndex(v);
    if (!v.hasSprite || si < 0) return;
    const auto& sl = v.sheet->slices[static_cast<std::size_t>(si)];
    const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
    const float sx = img.w / std::max(1.f, v.texW), sy = img.h / std::max(1.f, v.texH);
    sliceScreen_ = {img.x + static_cast<float>(sl.rect.x) * sx, img.y + static_cast<float>(sl.rect.y) * sy,
                    static_cast<float>(sl.rect.w) * sx, static_cast<float>(sl.rect.h) * sy};
    if (!(v.pivotMode || rightTab_ == 1) || sl.pivots.empty()) return;
    for (std::size_t i = 0; i < sl.pivots.size(); ++i) {
      const auto& p = sl.pivots[i];
      const float nx = p.main ? sl.pivotX : p.x, ny = p.main ? sl.pivotY : p.y;   // o principal segue pivotX/pivotY (codigo antigo escreve la)
      const vm::Pixel c{sliceScreen_.x + nx * sliceScreen_.w, sliceScreen_.y + ny * sliceScreen_.h};
      if (!body_.contains(c.x, c.y)) continue;
      const bool act = static_cast<int>(i) == v.activePivot;
      const view::Color col = p.main ? kPivotOn : (act ? pf_.colors.accent : kPivot);
      out.line({c.x - 8.f, c.y}, {c.x + 8.f, c.y}, 1.5f, col);
      out.line({c.x, c.y - 8.f}, {c.x, c.y + 8.f}, 1.5f, col);
      out.circle(c, act ? 7.f : 5.f, act ? pf_.colors.accent : kPivotRing, 1.5f);
      out.text({c.x + 10.f, c.y - 14.f}, p.name, kSmallFont, col);
      pivotHandles_.push_back({c, static_cast<int>(i)});
    }
  }

  // Miniatura de um recorte (uv da folha) dentro de `b`. Fica na lista de itens (por baixo dos textos e contornos do chrome).
  void appendSliceImage(const Values& v, view::PaintList& list, int slice, const sui::Box& b, float alpha) const {
    if (!v.sheet || slice < 0 || slice >= static_cast<int>(v.sheet->slices.size()) || v.texW < 1.f || v.texH < 1.f) return;
    const sprite_slicing::Rect& r = v.sheet->slices[static_cast<std::size_t>(slice)].rect;
    if (r.w <= 0 || r.h <= 0) return;
    Elm::ImageSource src;
    src.textureSlice = sui::kViewSliceBase + kSpriteSlot;
    src.textureSize = {static_cast<float>(r.w), static_cast<float>(r.h)};
    src.uv[0] = static_cast<float>(r.x) / v.texW;
    src.uv[1] = static_cast<float>(r.y) / v.texH;
    src.uv[2] = static_cast<float>(r.w) / v.texW;
    src.uv[3] = static_cast<float>(r.h) / v.texH;
    src.loaded = true;
    src.fit = Elm::ImageFit::Contain;
    const std::vector<SR::UIRenderItem> built = Elm::BuildImageSourceItems(
        list.owner, SU::Rect{{b.x, b.y}, {b.w, b.h}}, src, {alpha, alpha, alpha, alpha}, Elm::ImageStyle{}, 0u, 0.f, list.paint);
    list.paint += built.size() + 1;
    list.items.insert(list.items.end(), built.begin(), built.end());
  }

  static constexpr float kCellW = 40.f, kCellH = 40.f;
  [[nodiscard]] sui::Box previewBox() const { return {strip_.x + 6.f, strip_.y + 30.f, 44.f, kCellH}; }
  [[nodiscard]] sui::Box cellBox(int i) const {
    return {strip_.x + 6.f + 52.f + static_cast<float>(i) * (kCellW + 4.f) - stripScroll_, strip_.y + 30.f, kCellW, kCellH};
  }
  [[nodiscard]] bool cellVisible(const sui::Box& b) const { return b.x >= strip_.x + 6.f + 50.f && b.x + b.w <= strip_.x + strip_.w - 2.f; }

  void appendStripImages(const Values& v, view::PaintList& list) const {
    if (!v.clips || v.clip < 0 || v.clip >= static_cast<int>(v.clips->size())) return;
    const sprite_anim::Clip& c = (*v.clips)[static_cast<std::size_t>(v.clip)];
    const int n = static_cast<int>(c.frames.size());
    if (v.previewFrame >= 0 && v.previewFrame < n) {
      const sui::Box pb = previewBox();
      if (v.onion && n > 1) appendSliceImage(v, list, c.frames[static_cast<std::size_t>((v.previewFrame + n - 1) % n)].slice, pb, 0.35f);   // casca de cebola: o quadro anterior, fraco
      appendSliceImage(v, list, c.frames[static_cast<std::size_t>(v.previewFrame)].slice, pb, 1.f);
    }
    for (int i = 0; i < n; ++i) {
      const sui::Box b = cellBox(i);
      if (cellVisible(b)) appendSliceImage(v, list, c.frames[static_cast<std::size_t>(i)].slice, b, 1.f);
    }
  }

  // Fila de quadros (Animation strip): transporte, edicao da fila e as celulas com arrastar para reordenar.
  void buildStrip(const Values& v, view::ShapeList& out) {
    frameCells_.clear();
    if (!(strip_.w > 0.f && strip_.h > 0.f)) return;
    out.line({strip_.x, strip_.y}, {strip_.x + strip_.w, strip_.y}, 1.f, pf_.colors.border);
    const sprite_anim::Clip* clip = (v.clips && v.clip >= 0 && v.clip < static_cast<int>(v.clips->size()))
        ? &(*v.clips)[static_cast<std::size_t>(v.clip)] : nullptr;
    const int n = clip ? static_cast<int>(clip->frames.size()) : 0;
    const bool selOk = clip && v.clipFrame >= 0 && v.clipFrame < n;
    const float right = strip_.x + strip_.w - 4.f;
    float x = strip_.x + 6.f;
    const float y0 = strip_.y + 5.f;
    auto place = [&](float w, const char* label, Action a, bool active, bool enabled) {
      if (x + w > right) return;
      smallButton(out, x, y0, w, 20.f, label, a, active, enabled);
      x += w + 4.f;
    };
    place(46.f, v.previewPlaying ? "Pause" : "Play", Action::PreviewPlay, v.previewPlaying, n > 0);
    place(22.f, "<", Action::PreviewBack, false, n > 0);
    place(22.f, ">", Action::PreviewFwd, false, n > 0);
    place(52.f, "Onion", Action::ToggleOnion, v.onion, true);
    x += 8.f;
    place(56.f, "+Frame", Action::FrameAdd, false, clip != nullptr);
    place(36.f, "Dup", Action::FrameDup, false, selOk);
    place(34.f, "Del", Action::FrameDel, false, selOk);
    place(26.f, "<-", Action::FrameLeft, false, selOk && v.clipFrame > 0);
    place(26.f, "->", Action::FrameRight, false, selOk && v.clipFrame + 1 < n);
    if (x + 80.f < right) {
      char buf[96];
      if (clip) std::snprintf(buf, sizeof buf, "%s  %.0f fps  %.2fs", clip->name.c_str(), clip->fps, sprite_anim::cycleSeconds(*clip) / std::max(0.01f, clip->speed));
      else std::snprintf(buf, sizeof buf, "No clip: Anim tab > +New");
      out.text({x + 4.f, y0 + 4.f}, buf, kSmallFont, pf_.colors.textDim, false, right - x - 4.f);
    }
    const sui::Box pb = previewBox();
    tool_icons::strokeRect(out, {pb.x, pb.y}, {pb.x + pb.w, pb.y + pb.h}, 1.f, pf_.colors.border);
    if (!clip) return;
    for (int i = 0; i < n; ++i) {
      const sui::Box b = cellBox(i);
      if (!cellVisible(b)) continue;
      frameCells_.push_back({b, i});
      const bool sel = i == v.clipFrame;
      const bool cur = i == v.previewFrame && v.previewPlaying;
      tool_icons::strokeRect(out, {b.x, b.y}, {b.x + b.w, b.y + b.h}, sel ? 2.f : 1.f, sel ? pf_.colors.accent : pf_.colors.border);
      if (cur) out.rectFilled({b.x, b.y + b.h - 3.f}, {b.x + b.w, b.y + b.h}, view::Rgba(90, 220, 140, 255), 0.f);
      const auto& fr = clip->frames[static_cast<std::size_t>(i)];
      out.text({b.x + 3.f, b.y + 1.f}, std::to_string(fr.slice), kSmallFont, view::Rgba(255, 255, 255, 230));
      if (fr.duration > 0.f) { char d[16]; std::snprintf(d, sizeof d, "%.2f", fr.duration); out.text({b.x + 2.f, b.y + b.h - 14.f}, d, 9.f, view::Rgba(255, 220, 120, 255)); }
      if (dragFrame_ >= 0 && dragFrame_ != i && b.contains(mouse_.x, mouse_.y))   // alvo do arraste: barra de insercao
        out.rectFilled({b.x - 3.f, b.y}, {b.x - 1.f, b.y + b.h}, pf_.colors.accent, 0.f);
    }
  }

  void startRename(int target, const std::string& text) {
    renaming_ = true;
    renameTarget_ = target;
    renameBuf_ = text;
    renameCommit_ = false;
    if (SDL_Window* w = SDL_GetKeyboardFocus()) SDL_StartTextInput(w);
  }
  void stopRename() {
    renaming_ = false;
    if (SDL_Window* w = SDL_GetKeyboardFocus()) SDL_StopTextInput(w);
  }
  // Campo de texto no topo do painel direito enquanto renomeia.
  void drawRenameBox(view::ShapeList& out) const {
    const sui::Box r = toSui(layout_.right.empty() ? layout_.viewport : layout_.right);
    const sui::Box b{r.x + 4.f, r.y + 30.f, std::max(120.f, r.w - 8.f), 24.f};
    out.rectFilled({b.x - 1.f, b.y - 1.f}, {b.x + b.w + 1.f, b.y + b.h + 1.f}, pf_.colors.accent, 4.f);
    out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, pf_.colors.panel, 4.f);
    out.text({b.x + 6.f, b.y + 6.f}, renameBuf_ + "_", kSmallFont, pf_.colors.text, false, b.w - 12.f);
    out.text({b.x + 2.f, b.y + b.h + 2.f}, "Enter = ok, Esc = cancel", kSmallFont, pf_.colors.textDim);
  }

  void buildViewportCornerStats(const Values& v, view::ShapeList& out) const {
    const std::size_t nw = v.warnings ? v.warnings->size() : 0;
    std::string info = std::to_string(static_cast<int>(v.texW)) + "x" + std::to_string(static_cast<int>(v.texH)) + " px";
    if (nw > 0) info += "  |  ! " + std::to_string(nw) + " warn";
    const float pw = painter_.measure(info, kSmallFont) + 14.f;
    const float px = body_.x + 8.f, py = body_.y + body_.h - 24.f;
    out.rectFilled({px, py}, {px + pw, py + 18.f}, view::Rgba(18, 20, 26, 205), 4.f);
    out.text({px + 7.f, py + 3.f}, info, kSmallFont,
             nw > 0 ? view::Rgba(255, 196, 72, 255) : pf_.colors.textDim);
  }

  void buildRegions(const Values& v, view::ShapeList& out) const {
    const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
    const float sx = img.w / std::max(1.f, v.texW), sy = img.h / std::max(1.f, v.texH);
    for (std::size_t i = 0; i < v.regions->size(); ++i) {
      const sprite_slicing::Rect& r = (*v.regions)[i];
      const vm::Pixel a{img.x + r.x * sx, img.y + r.y * sy}, b{a.x + r.w * sx, a.y + r.h * sy};
      if (static_cast<int>(i) == v.frameRegion) out.rectFilled(a, b, kFrame);
      out.line(a, {b.x, a.y}, 1.f, kGrid);
      out.line({b.x, a.y}, b, 1.f, kGrid);
      out.line(b, {a.x, b.y}, 1.f, kGrid);
      out.line({a.x, b.y}, a, 1.f, kGrid);
    }
  }

  void drawTooltip(view::ShapeList& out) const {
    const float tw = painter_.measure(hoverTooltip_, kSmallFont) + 12.f;
    const float tx = std::clamp(mouse_.x + 12.f, rect_.x + 4.f, std::max(rect_.x + 4.f, rect_.x + rect_.w - tw - 4.f));
    // Abaixo do cursor: acima, a barra do topo prendia a dica em cima do proprio botao (bug do "Save PNG"). Sem espaco embaixo, vai para cima.
    const bool fitsBelow = mouse_.y + 22.f + 18.f <= rect_.y + rect_.h;
    const float ty = fitsBelow ? mouse_.y + 22.f : std::max(rect_.y + 4.f, mouse_.y - 26.f);
    out.rectFilled({tx, ty}, {tx + tw, ty + 18.f}, view::Rgba(24, 26, 32, 240), 3.f);
    out.text({tx + 6.f, ty + 3.f}, hoverTooltip_, kSmallFont, view::Rgba(240, 244, 250, 255));
  }

  void resolveRegionClick(const Values& v, const sui::Box& img, Requests& out) {
    const float px = (clickAt_.x - img.x) / img.w * v.texW, py = (clickAt_.y - img.y) / img.h * v.texH;
    for (std::size_t i = 0; i < v.regions->size(); ++i) {
      const sprite_slicing::Rect& r = (*v.regions)[i];
      if (px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h) { out.pickRegion = static_cast<int>(i); return; }
    }
  }

  void resolveClick(const Values& v, Requests& out) {
    if (!v.hasSprite) return;
    const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
    const float x = clickAt_.x, y = clickAt_.y;
    if (x < img.x || x > img.x + img.w || y < img.y || y > img.y + img.h) return;
    if (v.alphaMode && v.regions) { resolveRegionClick(v, img, out); return; }
    const float u = (x - img.x) / img.w * static_cast<float>(v.cols);
    const float t = (y - img.y) / img.h * static_cast<float>(v.rows);
    const int col = std::clamp(static_cast<int>(u), 0, v.cols - 1);
    const int row = std::clamp(static_cast<int>(t), 0, v.rows - 1);
    if (v.pivotMode) {
      out.setPivot = true;
      out.pivotX = std::clamp(u - static_cast<float>(col), 0.f, 1.f);
      out.pivotY = std::clamp(t - static_cast<float>(row), 0.f, 1.f);
      if (col != v.frame % v.cols || row != v.frame / v.cols) out.setPivot = false;
    } else {
      out.pickFrame = row * v.cols + col;
    }
  }

  bool frameDown(float x, float y) {
    const window_frame::Event ev = frame_.buttonAt({x, y});
    if (ev == window_frame::Event::Close) closeRequested_ = true;
    if (ev == window_frame::Event::Help) helpRequested_ = true;
    return ev != window_frame::Event::None;
  }

  [[nodiscard]] Action actionAt(float x, float y) const {
    for (const Button& b : buttons_)
      if (b.box.contains(x, y)) return b.action;
    return Action::None;
  }

  void buildHeader(view::ShapeList& out) {
    const ToolEngine::SpriteUi::Rect head = frame_.header();
    const ToolEngine::SpriteUi::Rect grip = frame_.gripRect();
    const ToolEngine::SpriteUi::Rect help = frame_.helpRect();
    const vm::Pixel hc{help.position.x + help.size.x * 0.5f, help.position.y + help.size.y * 0.5f};
    const editor::palette::Rgb hb = editor::window_help_icon::BubbleRgb(help);
    out.circleFilled(hc, help.size.x * 0.5f, view::rgbaF(hb.r, hb.g, hb.b, 1.f));
    out.text({hc.x, hc.y - kFont * 0.62f}, "?", kFont, pf_.colors.text, true);
    const float tx = frame_.titleTextX();
    const float ty = head.position.y + (head.size.y - kTitleFont) * 0.5f;
    out.text({tx, ty}, editor::T("Sprite Editor"), kTitleFont, pf_.colors.text);
    out.text({tx + 0.7f, ty}, editor::T("Sprite Editor"), kTitleFont, pf_.colors.text);
    const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
    for (int c = 0; c < 2; ++c) {
      for (int r = 0; r < 3; ++r) {
        const vm::Pixel a{cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r)};
        out.rectFilled(a, {a.x + 2.f, a.y + 2.f}, pf_.colors.textDim);
      }
    }
  }

  struct Button { sui::Box box; Action action = Action::None; };
  struct TabButton { sui::Box box; int tab = 0; };
  struct PivotButton { sui::Box box; int preset = 0; };
  struct LayerButton { sui::Box visBox; sui::Box rowBox; int index = 0; };
  struct SliceRowButton { sui::Box box; int index = 0; };
  struct SwatchButton { sui::Box box; std::array<std::uint8_t, 4> rgba{}; };

  inline static view::Color kGrid = view::Rgba(120, 200, 255, 170);
  inline static view::Color kFrame = view::Rgba(255, 200, 40, 60);
  inline static view::Color kPivot = view::Rgba(255, 90, 90, 255);
  inline static view::Color kPivotOn = view::Rgba(255, 220, 60, 255);
  inline static view::Color kPivotRing = view::Rgba(20, 20, 20, 220);
  inline static view::Color kCollider = view::Rgba(80, 240, 140, 230);

  sui::Box rect_{};
  sui::Box body_{};
  tool_shell::ShellLayout layout_{};
  int newW_ = 64, newH_ = 64;   // tamanho da proxima imagem nova
  bool bottomOpen_ = true;   // faixa inferior recolhivel: tamanho do pincel e cor (as ferramentas ficam na coluna esquerda)
  int rightTab_ = 0;          // 0=Slice, 1=Pivot, 2=Col, 3=Layers, 4=Warn
  float rightScroll_ = 0.f;
  float rightContentH_ = 0.f;
  float rightViewH_ = 1.f;
  ui_scrollbar::Scrollbar rightScrollBar_;

  bool visible_ = false;
  window_frame::Frame frame_;
  panel_frame::PanelFrame pf_;
  std::optional<ToolEngine::SpriteUi::Rect> dock_;
  bool closeRequested_ = false;
  bool helpRequested_ = false;
  Action pendingAction_ = Action::None;
  Action pressedAction_ = Action::None;
  int pendingPivotPreset_ = -1;
  int pendingSelectLayer_ = -1;
  int pendingToggleLayerVis_ = -1;
  int pendingPickSlice_ = -1;
  bool pendingPickCtrl_ = false;
  bool pendingPickShift_ = false;
  std::optional<std::array<std::uint8_t, 4>> pendingColor_;
  std::array<std::uint8_t, 4> lastColor_{255, 255, 255, 255};
  int dragChannel_ = -1;
  std::array<sui::Box, 4> channelBoxes_{};

  bool leftInBody_ = false;
  bool pendingClick_ = false;
  bool paintMode_ = false;
  bool strokeDown_ = false;
  bool strokeBeginPending_ = false;
  bool strokeEndPending_ = false;
  std::vector<vm::Pixel> strokeScreen_;
  vm::Pixel pressAt_{};
  vm::Pixel clickAt_{};
  vm::Pixel mouse_{};
  std::string hoverTooltip_;

  std::vector<Button> buttons_;
  std::vector<TabButton> tabButtons_;
  std::vector<PivotButton> pivotButtons_;
  std::vector<LayerButton> layerButtons_;
  std::vector<SliceRowButton> sliceRowButtons_;
  std::vector<SwatchButton> swatches_;
  sui::Box zoomOutBox_{}, zoomInBox_{};
  float zoom_ = 1.f;
  vm::Pixel pan_{};                 // deslocamento da imagem (arrastar com o botao do meio ou direito)
  bool panning_ = false;
  bool pivotMode_ = false;
  // Q-213: fila de quadros, listas de clipes e pontos, arraste de pontos e renomear.
  sui::Box strip_{};
  float stripScroll_ = 0.f;
  struct FrameCell { sui::Box box; int index = 0; };
  struct PivotHandle { vm::Pixel pos; int index = 0; };
  std::vector<FrameCell> frameCells_;
  std::vector<SliceRowButton> clipRowButtons_;
  std::vector<SliceRowButton> pivotRowButtons_;
  std::vector<PivotHandle> pivotHandles_;
  sui::Box sliceScreen_{};          // retangulo do recorte em edicao na tela (para normalizar o arraste dos pontos)
  int dragFrame_ = -1, dragPivot_ = -1;
  bool pivotDragBegin_ = false, pivotDragMoved_ = false, pivotDragEnded_ = false;
  struct Norm { float x = 0.f, y = 0.f; };
  Norm pivotDragPos_{};
  int pendingClipSelect_ = -1, pendingFrameSelect_ = -1, pendingPivotSelect_ = -1;
  int pendingMoveFrom_ = -1, pendingMoveTo_ = -1;
  bool renaming_ = false, renameCommit_ = false;
  int renameTarget_ = 0;
  std::string renameBuf_;

  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

} // namespace editor::sprite_editor_panel
