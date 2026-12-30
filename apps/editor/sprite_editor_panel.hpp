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
#include "sprite_editor_topbar.hpp"
#include "sprite_slicing.hpp"
#include "sprite_paint.hpp"
#include "sprite_sheet_overlay.hpp"
#include "tool_editor_shell.hpp"
#include "tool_icons.hpp"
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
namespace so = editor::sprite_sheet_overlay;
namespace tb = editor::sprite_editor_topbar;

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
  PivotAdd, PivotRemove, PivotMain, PivotRename, AlphaApply,
  ClipNew, ClipDelete, ClipRename, ClipFpsMinus, ClipFpsPlus, ClipSpeedMinus, ClipSpeedPlus, ClipLoop,
  FrameAdd, FrameDup, FrameDel, FrameLeft, FrameRight, FrameDurMinus, FrameDurPlus,
  PreviewPlay, PreviewBack, PreviewFwd, ToggleOnion,
  FitView, ToggleDivs, ToggleSheetBg,   // vista da folha: so do painel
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
    {static_cast<int>(Action::PaintSave),       Z::Top,    "File",  "Save image", I(tool_icons::Icon::Save),       "Ctrl+S", K::File, true},
    {static_cast<int>(Action::ExportJson),      Z::Top,    "File",  "Save sprite", I(tool_icons::Icon::Export),     "Ctrl+E", K::File, true},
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
  std::vector<int> mark;            // recortes marcados por um arraste na aba Anim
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

// Onde as abas da direita escrevem suas linhas: y corre para baixo; so entra o que aparece na vista.
struct RightRows {
  float y = 0.f;
  float contentX = 0.f, contentW = 0.f;
  float viewTop = 0.f, viewH = 0.f;
  // So linha inteira: meia linha escreveria por cima das abas ou do cabecalho de baixo (nao ha recorte aqui).
  [[nodiscard]] bool visible(float ry, float rh) const { return ry >= viewTop && ry + rh <= viewTop + viewH; }
};

class SpriteEditorPanel {
public:
  SpriteEditorPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : text_{text}, painter_{text}, sdl_{sdl} {}
  SpriteEditorPanel(const SpriteEditorPanel&) = delete;
  SpriteEditorPanel& operator=(const SpriteEditorPanel&) = delete;

  // Converte tecla SDL em nome compativel com `tool_shell::matchToolShortcut`.
  static std::string sdlKeyName(SDL_Keycode key) {
    if (key >= SDLK_A && key <= SDLK_Z) return std::string(1, static_cast<char>('A' + (key - SDLK_A)));
    if (key >= SDLK_0 && key <= SDLK_9) return std::string(1, static_cast<char>('0' + (key - SDLK_0)));
    if (key == SDLK_DELETE) return "Del";
    return {};
  }

  bool handleEvent(const SDL_Event& e);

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
  // O ultimo quadro desenhado (formas, zonas e caixas clicaveis), para os testes de layout.
  [[nodiscard]] const view::ShapeList& shapes() const { return pf_.chrome; }
  [[nodiscard]] const tool_shell::ShellLayout& layout() const { return layout_; }
  [[nodiscard]] std::vector<std::pair<Action, sui::Box>> buttonBoxes() const {
    std::vector<std::pair<Action, sui::Box>> out;
    for (const Button& b : buttons_) out.emplace_back(b.action, b.box);
    for (const sui::Box& z : {zoomOutBox_, zoomInBox_}) out.emplace_back(Action::None, z);   // - e + nao sao acoes
    return out;
  }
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
    relayout();
    return body_;
  }

  bool draw(SDL_Renderer* renderer, const Values& v, Requests& out);

  // Caixa da imagem na viewport: centrada, com zoom e o deslocamento do arraste (botao do meio ou direito).
  [[nodiscard]] sui::Box imageBox(const sui::Box& body, float texW, float texH, float zoom = 1.f) const {
    const float s = std::min(body.w / std::max(1.f, texW), body.h / std::max(1.f, texH)) * std::clamp(zoom, 0.25f, kMaxZoom);
    const float w = texW * s, h = texH * s;
    return {body.x + (body.w - w) * 0.5f + pan_.x, body.y + (body.h - h) * 0.5f + pan_.y, w, h};
  }

private:
  // Zonas da janela e a fila de quadros no pe da viewport (que some em janela pequena).
  void relayout() {
    layout_ = tool_shell::computeLayout({rect_.x, rect_.y, rect_.w, rect_.h}, bottomOpen_);
    body_ = {layout_.viewport.x, layout_.viewport.y, layout_.viewport.w, layout_.viewport.h};
    strip_ = {};
    if (body_.h > kStripH + 120.f && body_.w > 260.f) {
      strip_ = {body_.x, body_.y + body_.h - kStripH, body_.w, kStripH};
      body_.h -= kStripH;
    }
  }

  // Aplica a regra da faixa de pincel e refaz as zonas no mesmo quadro. Janela fechada nao conta como mudanca de modo.
  void syncPaint(bool painting) {
    paintMode_ = painting;
    if (!visible_) return;
    const bool open = tb::bottomAfterPaint(bottomOpen_, paintSeen_, painting);
    paintSeen_ = painting;
    if (open == bottomOpen_) return;
    bottomOpen_ = open;
    relayout();
  }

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

  // Barra superior (Arquivo, historico, Snap, status e vista). Quem encurta ou some: sprite_editor_topbar.hpp.
  [[nodiscard]] std::vector<tb::Entry> topEntries() const {
    std::vector<tb::Entry> out;
    for (const tool_shell::ToolSpec& spec : toolRegistry())
      if (spec.side == tool_shell::Zone::Top) out.push_back({spec.id, &spec, spec.label, 0.f, tb::toolPriority(spec.label), false});
    out.push_back({tb::kStatus, nullptr, "", painter_.measure(tb::kStatusWidest, kFont) + 4.f, 0, false});
    auto view = [&](Action a, const char* label, float w) {
      out.push_back({static_cast<int>(a), nullptr, label, w, tb::kViewPriority, true});
    };
    view(Action::ToggleSheetBg, sheetView_.lightBg ? "Light bg" : "Dark bg", 46.f);
    view(Action::FitView, "Fit", 60.f);
    view(Action::ToggleDivs, "Divs", 56.f);
    out.push_back({tb::kZoomOut, nullptr, "-", 24.f, tb::kViewPriority, true});
    out.push_back({tb::kZoomIn, nullptr, "+", 24.f, tb::kViewPriority, true});
    return out;
  }

  void buildTopBar(const Values& v, view::ShapeList& out) {
    const sui::Box bar = toSui(layout_.top);
    out.line({bar.x, bar.y + bar.h}, {bar.x + bar.w, bar.y + bar.h}, 1.f, pf_.colors.border);
    const sui::Box area{bar.x + kPad, bar.y + (bar.h - kBtnH) * 0.5f, std::max(0.f, bar.w - kPad - 4.f), kBtnH};
    const std::vector<tb::Entry> entries = topEntries();
    const std::vector<tb::Placed> placed = topBar_.layout(area, entries, painter_);
    topBar_.drawSeparators(out, pf_.colors.textDim);
    zoomOutBox_ = zoomInBox_ = {};
    for (std::size_t i = 0; i < entries.size(); ++i) {
      const tb::Entry& e = entries[i];
      const sui::Box& b = placed[i].box;
      if (b.w <= 0.f) continue;
      if (e.tool) buildTopTool(v, out, *e.tool, placed[i]);
      else if (e.id == tb::kStatus) buildTopStatus(v, out, b);
      else if (e.id == tb::kZoomOut) drawZoomButton(out, zoomOutBox_ = b, e.label);
      else if (e.id == tb::kZoomIn) drawZoomButton(out, zoomInBox_ = b, e.label);
      else smallButton(out, b.x, b.y, b.w, b.h, e.label, static_cast<Action>(e.id), e.id == static_cast<int>(Action::ToggleDivs) && sheetView_.divs);
    }
  }

  void buildTopTool(const Values& v, view::ShapeList& out, const tool_shell::ToolSpec& spec, const tb::Placed& p) {
    const Action a = static_cast<Action>(spec.id);
    const bool en = spec.implemented && isToolEnabled(v, a);
    const bool on = isToolActive(v, a);
    const sui::Box& b = p.box;
    tb::drawTool(out, p, spec, on ? pf_.colors.buttonOn : pf_.colors.button, en ? pf_.colors.text : pf_.colors.textDim);
    if (on) tool_icons::strokeRect(out, {b.x, b.y}, {b.x + b.w, b.y + b.h}, 1.5f, pf_.colors.accent);
    if (en) buttons_.push_back({b, a});
    if (b.contains(mouse_.x, mouse_.y)) hoverTooltip_ = tool_shell::formatTooltip(editor::T(spec.label), spec);
  }

  void buildTopStatus(const Values& v, view::ShapeList& out, const sui::Box& b) const {
    const std::string status = std::to_string(v.cols) + "x" + std::to_string(v.rows) + " #" + std::to_string(v.frame)
                             + " " + std::to_string(static_cast<int>(std::round(zoom_ * 100.f))) + "%";
    out.text({b.x + 4.f, b.y + (kBtnH - kFont) * 0.5f}, status, kFont, pf_.colors.textDim);
  }

  // Botoes de zoom (- / +) no canto direito da barra superior.
  void drawZoomButton(view::ShapeList& out, const sui::Box& b, const char* label) const {
    const bool hot = b.contains(mouse_.x, mouse_.y);
    out.rectFilled({b.x - 1.f, b.y - 1.f}, {b.x + b.w + 1.f, b.y + b.h + 1.f}, pf_.colors.border, 5.f);
    out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, hot ? pf_.colors.buttonOn : pf_.colors.button, 4.f);
    out.text({b.x + b.w * 0.5f, b.y + (b.h - kFont) * 0.5f}, label, kFont, pf_.colors.text, true);
  }

  // Barra lateral esquerda: apenas ferramentas de manipulacao (botoes 28x28, indicador ativo, hover e tooltip).
  // Eventos (sprite_editor_events.hpp).
  bool handleRenameEvent(const SDL_Event& e);
  bool handleKeyDownEvent(const SDL_Event& e);
  bool handleMouseMotionEvent(const SDL_Event& e);
  bool handleMouseWheelEvent(const SDL_Event& e);
  bool handleMouseDownPanelTargets(float mx, float my);
  bool handleMouseDownEvent(const SDL_Event& e);
  bool handleMouseUpEvent(const SDL_Event& e);

  // Ciclo draw e pintura da viewport (sprite_editor_canvas_paint.hpp).
  void consumePendingRequests(const Values& v, Requests& out);
  void drawWindowBackground(const Values& v, view::PaintList& list, bool framed);
  void buildLeftBar(const Values& v, view::ShapeList& out);

  // Botao compacto com estado de hover reutilizado no painel direito e inferior.
  sui::Box smallButton(view::ShapeList& out, float x, float y, float w, float h,
                       const std::string& label, Action a, bool active = false, bool enabled = true) {
    const sui::Box b{x, y, w, h};
    const bool hov = enabled && a != Action::None && b.contains(mouse_.x, mouse_.y);
    const view::Color bg = active ? pf_.colors.buttonOn : (hov ? pf_.colors.buttonHover : pf_.colors.button);
    out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, bg, ui_style::buttonRadius());
    if (hov && !active) tool_icons::strokeRect(out, {b.x, b.y}, {b.x + b.w, b.y + b.h}, 1.f, pf_.colors.accent);
    out.text({b.x + b.w * 0.5f, b.y + (b.h - kSmallFont) * 0.5f}, editor::T(label.c_str()), kSmallFont,
             enabled ? pf_.colors.text : pf_.colors.textDim, true, b.w - 4.f);
    if (enabled && a != Action::None) buttons_.push_back({b, a});
    return b;
  }

  // Uma funcao por aba da direita (sprite_editor_right_tabs.hpp); cada uma avanca rows.y.
  void appendSliceTab(const Values& v, view::ShapeList& out, RightRows& rows);
  void appendPivotTab(const Values& v, view::ShapeList& out, RightRows& rows);
  void appendColliderTab(const Values& v, view::ShapeList& out, RightRows& rows);
  void appendLayersTab(const Values& v, view::ShapeList& out, RightRows& rows);
  void appendAnimTab(const Values& v, view::ShapeList& out, RightRows& rows);
  void appendWarnTab(const Values& v, view::ShapeList& out, RightRows& rows);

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
      out.text({tb.x + tb.w * 0.5f, tb.y + (tb.h - kSmallFont) * 0.5f}, editor::T(kTabs[i]), kSmallFont, pf_.colors.text, true);
      tabButtons_.push_back({tb, i});
    }

    const float viewTop = r.y + tabH + 10.f;
    rightViewH_ = std::max(1.f, r.y + r.h - viewTop - 6.f);
    const float contentX = r.x + 6.f;
    const float contentW = std::max(40.f, r.w - 14.f - ui_scrollbar::kWidth);
    RightRows rows{viewTop - rightScroll_, contentX, contentW, viewTop, rightViewH_};
    const float yStart = rows.y;
    switch (rightTab_) {
      case 0: appendSliceTab(v, out, rows); break;
      case 1: appendPivotTab(v, out, rows); break;
      case 2: appendColliderTab(v, out, rows); break;
      case 3: appendLayersTab(v, out, rows); break;
      case 4: appendAnimTab(v, out, rows); break;
      default: appendWarnTab(v, out, rows); break;
    }

    rightContentH_ = std::max(0.f, rows.y - yStart);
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

  void buildBottomPanel(const Values& v, view::ShapeList& out);

  [[nodiscard]] so::Input sheetInput(const Values& v) const {
    const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
    return {v.sheet, v.clips, v.clip, {img.x, img.y, img.w, img.h}, {body_.x, body_.y, body_.w, body_.h},
            v.texW, v.texH, v.cols, v.rows, v.frame, editSliceIndex(v), sheetView_.divs, v.paintMode, v.pivotMode, v.pivotX, v.pivotY};
  }
  // Arraste marca recortes so com a ferramenta de selecao, na aba Anim.
  [[nodiscard]] bool canMark(const Values& v) const { return rightTab_ == 4 && !v.paintMode && !v.pivotMode && !v.alphaMode; }

  void appendSheet(const Values& v, view::PaintList& list);
  void buildPivotOverlay(const Values& v, view::ShapeList& out);
  void appendSliceImage(const Values& v, view::PaintList& list, int slice, const sui::Box& b, float alpha) const;
  static constexpr float kCellW = 40.f, kCellH = 40.f;
  [[nodiscard]] sui::Box previewBox() const { return {strip_.x + 6.f, strip_.y + 30.f, 44.f, kCellH}; }
  [[nodiscard]] sui::Box cellBox(int i) const {
    return {strip_.x + 6.f + 52.f + static_cast<float>(i) * (kCellW + 4.f) - stripScroll_, strip_.y + 30.f, kCellW, kCellH};
  }
  [[nodiscard]] bool cellVisible(const sui::Box& b) const { return b.x >= strip_.x + 6.f + 50.f && b.x + b.w <= strip_.x + strip_.w - 2.f; }
  void appendStripImages(const Values& v, view::PaintList& list) const;
  void buildStrip(const Values& v, view::ShapeList& out);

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
    out.text({b.x + 2.f, b.y + b.h + 2.f}, editor::T("Enter = ok, Esc = cancel"), kSmallFont, pf_.colors.textDim);
  }

  void buildViewportCornerStats(const Values& v, view::ShapeList& out) const {
    const std::size_t nw = v.warnings ? v.warnings->size() : 0;
    std::string info = std::to_string(static_cast<int>(v.texW)) + "x" + std::to_string(static_cast<int>(v.texH)) + " px";
    if (nw > 0) info += "  |  ! " + std::to_string(nw) + " " + editor::T("warn");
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
    if (v.alphaMode && v.regions) { resolveRegionClick(v, img, out); return; }
    const so::Click k = so::resolveClick(sheetInput(v), clickAt_);
    out.setPivot = k.setPivot;
    out.pivotX = k.pivotX;
    out.pivotY = k.pivotY;
    if (k.slice < 0) return;
    out.pickSlice = k.slice;   // um clique limpa a marcacao; Ctrl/Shift somam
    out.pickFrame = k.frame;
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
    const SU::Vec2 qo = editor::window_help_icon::GlyphOrigin(help, *text_.line("?", kFont));
    out.text({qo.x, qo.y}, "?", kFont, pf_.colors.text);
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

  sui::Box rect_{};
  sui::Box body_{};
  tool_shell::ShellLayout layout_{};
  int newW_ = 64, newH_ = 64;   // tamanho da proxima imagem nova
  bool bottomOpen_ = false;  // faixa inferior recolhivel: tamanho do pincel e cor (abre sozinha ao pintar)
  bool paintSeen_ = false;   // pintava no ultimo quadro visivel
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
  bool pendingDrag_ = false;
  so::SheetView& sheetView_ = so::sheetView();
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
  tb::TopBar topBar_;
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

  const sui::TextAtlasSet& text_;
  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

} // namespace editor::sprite_editor_panel

#include "sprite_editor_events.hpp"         // despacho de eventos SDL
#include "sprite_editor_canvas_paint.hpp"   // pintura da viewport e barras
#include "sprite_editor_right_tabs.hpp"     // as seis abas da direita
