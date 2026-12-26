#pragma once

// Janela Mesh Editor com layout 4-zonas, registro unico de ferramentas por dados e UI polida
// (plano 53, secoes 0, 1, 4 e 6.5).
//
// Layout obrigatorio:
//   - Topo: Arquivo (Save, Export OBJ/glTF), Undo/Redo (Ctrl+Z/Ctrl+Y), Modos (Vertice/Aresta/Face),
//     Gizmos (Local/Global, Snap), Vistas (Front/Right/Top/Frame, Wireframe, X-Ray).
//   - Esquerda: Trilho de manipulacao (28x28, hover, indicador lateral ativo e tooltip com atalho).
//   - Centro: Viewport limpa com fundo escuro contrastado, overlay e pilula de estatisticas no canto.
//   - Direita: Abas de configuracao (Props, Mod, UV, Mat, Stats) com ui_scrollbar.hpp.
//   - Inferior (recolhivel): Textura / Xadrez UV e area de pintura.
//
// O painel nao guarda a camera nem a malha: recebe `Values` e devolve `Requests` para o host.

#include "mesh_edit.hpp"
#include "mesh_face_pick.hpp"
#include "panel_frame.hpp"
#include "window_palette.hpp"
#include "theme_colors.hpp"
#include "i18n.hpp"
#include "scene_view_model.hpp"
#include "tool_editor_shell.hpp"
#include "tool_icons.hpp"
#include "toolbar_row.hpp"
#include "spriteui_host.hpp"
#include "sui_panel.hpp"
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
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace editor::mesh_editor_panel {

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
// Slot da imagem da malha no SpriteUI: 0 = Scene e 1..2 = Game (ver game_view_panel.hpp).
inline constexpr std::uint32_t kMeshSlot = 3;
// Modos de selecao da malha: 0 = vertice, 1 = aresta, 2 = face.
inline constexpr int kModeCount = 3;
// Distancia maxima (pixels) entre o clique e um elemento para ele ser escolhido.
inline constexpr float kPickRadius = 8.f;

// Operacoes do Mesh Editor (kActExtrude..kActSave preservam os valores originais).
inline constexpr int kActExtrude = 0;
inline constexpr int kActUndo = 1;
inline constexpr int kActRedo = 2;
inline constexpr int kActSave = 3;
inline constexpr int kActExportObj = 4;
inline constexpr int kActExportGltf = 5;
inline constexpr int kActSelectAll = 6;
inline constexpr int kActSelectNone = 7;
inline constexpr int kActSelectInvert = 8;
inline constexpr int kActSelectLinked = 9;
inline constexpr int kActSelectMore = 10;
inline constexpr int kActSelectLess = 11;
inline constexpr int kActHideSel = 12;
inline constexpr int kActUnhideAll = 13;
inline constexpr int kActIsolateSel = 14;
inline constexpr int kActInset = 15;
inline constexpr int kActBevel = 16;
inline constexpr int kActLoopCut = 17;
inline constexpr int kActSubdivide = 18;
inline constexpr int kActFillHoles = 19;
inline constexpr int kActMergeCenter = 20;
inline constexpr int kActRemoveDoubles = 21;
inline constexpr int kActDissolve = 22;
inline constexpr int kActDeleteFaces = 23;
inline constexpr int kActRecalcNormals = 24;
inline constexpr int kActFlipNormals = 25;
inline constexpr int kActShadeSmooth = 26;
inline constexpr int kActShadeFlat = 27;
inline constexpr int kActDeleteLoose = 28;
inline constexpr int kActMovePos = 29;
inline constexpr int kActMoveNeg = 30;
inline constexpr int kActRotatePos = 31;
inline constexpr int kActScaleUp = 32;
inline constexpr int kActScaleDown = 33;
inline constexpr int kActToggleSnap = 34;
inline constexpr int kActCycleMirrorAxis = 35;
inline constexpr int kActCyclePivot = 36;
inline constexpr int kActToggleWireframe = 37;
inline constexpr int kActToggleXRay = 38;
inline constexpr int kActViewFront = 39;
inline constexpr int kActViewRight = 40;
inline constexpr int kActViewTop = 41;
inline constexpr int kActFrameSel = 42;
inline constexpr int kActModAddMirror = 43;
inline constexpr int kActModAddDecimate = 44;
inline constexpr int kActModAddTriangulate = 45;
inline constexpr int kActModApplyAll = 46;
inline constexpr int kActModClear = 47;
inline constexpr int kActToggleUvChecker = 48;
inline constexpr int kActUvRotate90 = 49;
inline constexpr int kActUvScaleUp = 50;
inline constexpr int kActMatAddSlot = 51;
inline constexpr int kActMatAssign = 52;
inline constexpr int kActMatSelect = 53;
inline constexpr int kActApplyTransform = 54;
// P3a: o trilho esquerdo escolhe o modo do gizmo (G/R/S); os passos fixos continuam na aba Props (kActMovePos etc.).
inline constexpr int kActGizmoMove = 55;
inline constexpr int kActGizmoRotate = 56;
inline constexpr int kActGizmoScale = 57;
inline constexpr int kActTrisToQuads = 58;
inline constexpr int kActCursorToSel = 59;
inline constexpr int kActCursorToOrigin = 60;
// A acao muda a malha ou os materiais do objeto? Num objeto trancado so passam selecao, vista, salvar e exportar.
constexpr bool actionEditsMesh(int a) {
  return a == kActExtrude || a == kActUndo || a == kActRedo || (a >= kActInset && a <= kActScaleDown) || (a >= kActModAddMirror && a <= kActModClear) ||
         (a >= kActUvRotate90 && a <= kActMatAssign) || a == kActApplyTransform || a == kActTrisToQuads;
}
// Distancia (pixels) acima da qual o arrasto no vazio vira caixa de selecao (abaixo disso e um clique).
inline constexpr float kDragThreshold = 4.f;

// Registro unico de ferramentas do Mesh Editor (plano 53, secao 4 item 2).
inline const std::vector<tool_shell::ToolSpec>& toolRegistry() {
  using Z = tool_shell::Zone;
  using K = tool_shell::ToolKind;
  auto I = [](tool_icons::Icon ic) { return static_cast<std::uint8_t>(ic); };
  static const std::vector<tool_shell::ToolSpec> kTools = {
    // Topo: Arquivo, Historico, Gizmo/Snap, Vistas
    {kActSave,            Z::Top,  "File",  "Save scene", I(tool_icons::Icon::Save),      "Ctrl+S", K::File, true},
    {kActExportObj,       Z::Top,  "File",  "Export OBJ", I(tool_icons::Icon::Export),    "",       K::File, true},
    {kActExportGltf,      Z::Top,  "File",  "Export glTF", I(tool_icons::Icon::Export),    "",       K::File, true},
    {kActUndo,            Z::Top,  "Hist",  "Undo",      I(tool_icons::Icon::Undo),      "Ctrl+Z", K::Gizmo, true},
    {kActRedo,            Z::Top,  "Hist",  "Redo",      I(tool_icons::Icon::Redo),      "Ctrl+Y", K::Gizmo, true},
    {kActToggleSnap,      Z::Top,  "Gizmo", "Snap",      I(tool_icons::Icon::Snap),      "",       K::Gizmo, true},
    {kActToggleWireframe, Z::Top,  "View",  "Wire",      I(tool_icons::Icon::Wireframe), "Z",      K::Gizmo, true},
    {kActToggleXRay,      Z::Top,  "View",  "X-Ray",     I(tool_icons::Icon::XRay),      "Alt+Z",  K::Gizmo, true},
    {kActFrameSel,        Z::Top,  "View",  "Frame",     I(tool_icons::Icon::Camera),    "F",      K::Gizmo, true},
    // Esquerda: Manipulacao (Selecao, Transformacao, Topologia, Limpeza)
    {kActSelectAll,       Z::Left, "Sel",   "Select All",   I(tool_icons::Icon::SelectAll), "A",      K::Manipulation, true},
    {kActSelectInvert,    Z::Left, "Sel",   "Invert",       I(tool_icons::Icon::Invert),    "Ctrl+I", K::Manipulation, true},
    {kActGizmoMove,       Z::Left, "Xform", "Move",         I(tool_icons::Icon::Move),      "G",      K::Manipulation, true},
    {kActGizmoRotate,     Z::Left, "Xform", "Rotate",       I(tool_icons::Icon::Rotate),    "R",      K::Manipulation, true},
    {kActGizmoScale,      Z::Left, "Xform", "Scale",        I(tool_icons::Icon::Scale),     "S",      K::Manipulation, true},
    {kActExtrude,         Z::Left, "Topo",  "Extrude",      I(tool_icons::Icon::Extrude),   "E",      K::Manipulation, true},
    {kActInset,           Z::Left, "Topo",  "Inset",        I(tool_icons::Icon::Inset),      "I",      K::Manipulation, true},
    {kActBevel,           Z::Left, "Topo",  "Bevel",        I(tool_icons::Icon::Bevel),       "Ctrl+B", K::Manipulation, true},
    {kActLoopCut,         Z::Left, "Topo",  "Loop Cut",     I(tool_icons::Icon::LoopCut),      "Ctrl+R", K::Manipulation, true},
    {kActSubdivide,       Z::Left, "Topo",  "Subdivide",    I(tool_icons::Icon::Subdivide), "",       K::Manipulation, true},
    {kActFillHoles,       Z::Left, "Topo",  "Fill Holes",   I(tool_icons::Icon::FillHoles),      "",       K::Manipulation, true},
    {kActMergeCenter,     Z::Left, "Clean", "Merge",        I(tool_icons::Icon::Merge),     "M",      K::Manipulation, true},
    {kActFlipNormals,     Z::Left, "Clean", "Flip Normals", I(tool_icons::Icon::Normals),   "Alt+N",  K::Manipulation, true},
    {kActRemoveDoubles,   Z::Left, "Clean", "Weld",         I(tool_icons::Icon::Weld),     "Alt+M",  K::Manipulation, true},   // merge by distance (Q-224)
    {kActDissolve,        Z::Left, "Clean", "Dissolve",     I(tool_icons::Icon::Dissolve),    "Ctrl+X", K::Manipulation, true},   // vertices/arestas/faces (Q-224)
    {kActTrisToQuads,     Z::Left, "Clean", "Tris to Quads", I(tool_icons::Icon::Face),     "Alt+J",  K::Manipulation, true},
    {kActDeleteFaces,     Z::Left, "Clean", "Delete",       I(tool_icons::Icon::Delete),    "Del",    K::Manipulation, true},
    // Inferior (recolhivel): Textura / UV Checker
    {kActToggleUvChecker, Z::Bottom, "Tex", "UV Checker",   I(tool_icons::Icon::UV),        "",       K::Paint, true},
  };
  return kTools;
}

// Dados do quadro que o host passa ao painel (nada e guardado entre quadros).
struct Values {
  bool shown = false;
  bool hasMesh = false;
  int mode = 0;                          // 0 = vertice, 1 = aresta, 2 = face
  sui::ViewImage image;
  float texW = 1.f, texH = 1.f;
  std::string message;
  std::string note;
  std::vector<vm::Pixel> px, pxB;
  std::vector<vm::Pixel> contourA, contourB;   // contorno da area selecionada no modo Face
  std::vector<std::uint32_t> ids;
  mesh_face_pick::Data faces;            // modo Face: malha projetada, para o clique em qualquer ponto da face
  std::vector<std::uint8_t> sel;
  bool canExtrude = false, canUndo = false, canRedo = false;
  bool modalActive = false;              // Q-223: operador modal (E/I) em curso: o painel engole mouse e teclado ate confirmar/cancelar
  // Estados 1.0 adicionais (com padroes seguros para retrocompatibilidade).
  bool snapOn = false;
  bool wireframe = false;
  bool xray = false;
  bool uvChecker = false;
  int mirrorAxis = -1;                   // -1=Off, 0=X, 1=Y, 2=Z
  int pivotMode = 0;                     // 0=Median, 1=Cursor3D, 2=Indiv
  mesh_edit::MeshStats stats{};
  mesh_edit::MeshDiagnostics diag{};
  mesh_edit::Bounds bounds{};
  float selEdgesLen = 0.f;
  const std::vector<mesh_edit::Modifier>* modifiers = nullptr;
  const mesh_edit::MaterialTable* materials = nullptr;
  int activeMatSlot = 0;
  // P3a: gizmo da selecao. `gizmo` traz origem (pivo no mundo), comprimento e eixos; `cam` e `area` projetam na janela.
  bool gizmoOk = false;                  // ha selecao e o pivo esta na frente da camera
  int gizmoMode = 0;                     // 0 = mover, 1 = girar, 2 = escalar
  bool gizmoLocal = false;               // eixos do objeto (Local) em vez do mundo
  vm::Gizmo gizmo{};
  tool::Camera cam{};
  vm::Area area{};                       // retangulo da imagem da malha na janela (mesma conta do overlay)
};

// Pedidos que o painel devolve ao host.
struct Requests {
  int setMode = -1;
  float orbitX = 0.f, orbitY = 0.f;
  float zoom = 0.f;
  bool close = false, help = false;
  bool select = false;
  int selectIndex = -1;
  bool selectAdd = false;
  int action = -1;
  int selectMatSlot = -1;
  // P3a: caixa de selecao resolvida (ids dos elementos dentro do retangulo) e a operacao: 0 substitui, 1 soma, 2 subtrai.
  bool box = false;
  std::vector<std::uint32_t> boxIds;
  int boxOp = 0;
  // P3a: arrasto do gizmo. gizmoPhase: 0 nada, 1 inicio, 2 atualiza. gizmoEnd: 0 nada, 3 soltou (grava), 4 cancelou.
  // O inicio ja traz o mouse atual: o host comeca e atualiza no mesmo quadro.
  int gizmoPhase = 0;
  int gizmoEnd = 0;
  int gizmoHandle = -1;                  // alca (vm::Handle) sob o mouse no inicio
  vm::Pixel gizmoStartMouse{}, gizmoMouse{};
  vm::Gizmo gizmo{};                     // gizmo (com centro na tela) no inicio do arrasto
  vm::Projection gizmoProj{};            // projecao congelada no inicio do arrasto
  tool::Vec3 gizmoEye{};
  bool gizmoCtrl = false;                // Ctrl segurado: liga o ima
  int gizmoMode = 0;
  bool gizmoLocal = false;
  // Q-223: entrada do operador modal. opDx = pixels do mouse no quadro; opKeys = digitos/./-/'\b'; opEnd: 1 confirma, 2 cancela.
  float opDx = 0.f;
  std::string opKeys;
  int opEnd = 0;
};

// Arrasto acima do limiar vira caixa de selecao; ate o limiar (inclusive) e clique de selecao (sem caixa e sem historico).
inline bool isBoxDrag(float dx, float dy) { return dx * dx + dy * dy > kDragThreshold * kDragThreshold; }

// Operacao da caixa pelos modificadores: Ctrl subtrai (2), Shift soma (1), nenhum substitui (0).
inline int boxOpFor(bool ctrl, bool shift) { return ctrl ? 2 : (shift ? 1 : 0); }

// Arestas unicas (a < b) de uma lista de triangulos: uma aresta compartilhada por dois triangulos aparece uma vez.
inline std::vector<std::pair<std::uint32_t, std::uint32_t>> uniqueEdges(const std::vector<std::uint32_t>& idx) {
  std::vector<std::uint64_t> keys;
  keys.reserve(idx.size());
  for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
    for (std::size_t k = 0; k < 3; ++k) {
      const std::uint32_t a = idx[t + k], b = idx[t + (k + 1) % 3];
      if (a == b) continue;
      keys.push_back(a < b ? (std::uint64_t{a} << 32) | b : (std::uint64_t{b} << 32) | a);
    }
  std::sort(keys.begin(), keys.end());
  keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
  std::vector<std::pair<std::uint32_t, std::uint32_t>> out;
  out.reserve(keys.size());
  for (const std::uint64_t key : keys)
    out.push_back({static_cast<std::uint32_t>(key >> 32), static_cast<std::uint32_t>(key & 0xffffffffu)});
  return out;
}

// Distancia de um ponto ao segmento ab, em pixels.
inline float segmentDistance(vm::Pixel p, vm::Pixel a, vm::Pixel b) {
  const float vx = b.x - a.x, vy = b.y - a.y, len2 = vx * vx + vy * vy;
  const float t = len2 > 0.f ? std::clamp(((p.x - a.x) * vx + (p.y - a.y) * vy) / len2, 0.f, 1.f) : 0.f;
  const float dx = a.x + vx * t - p.x, dy = a.y + vy * t - p.y;
  return std::sqrt(dx * dx + dy * dy);
}

// Indice (em Values::px) do elemento mais proximo do clique, ou -1 se nenhum estiver a menos de kPickRadius.
inline int nearestIndex(const Values& v, vm::Pixel p) {
  const bool segments = v.pxB.size() == v.px.size();
  int best = -1;
  float bestD = kPickRadius;
  for (std::size_t i = 0; i < v.px.size(); ++i) {
    const float d = segments ? segmentDistance(p, v.px[i], v.pxB[i]) : std::hypot(p.x - v.px[i].x, p.y - v.px[i].y);
    if (d <= bestD) { bestD = d; best = static_cast<int>(i); }
  }
  return best;
}

// Id do elemento clicado (-1 = nenhum). No modo Face vale a face sob o mouse; com X-Ray o marcador proximo vem antes,
// porque e o unico jeito de escolher uma face de tras.
inline int pickId(const Values& v, vm::Pixel p) {
  const int i = nearestIndex(v, p);
  const int mark = i >= 0 && static_cast<std::size_t>(i) < v.ids.size() ? static_cast<int>(v.ids[static_cast<std::size_t>(i)]) : -1;
  if (v.mode != 2 || (v.xray && mark >= 0)) return mark;
  const int face = mesh_face_pick::triangleAt(v.faces, p.x, p.y);
  return face >= 0 ? face : mark;
}

class MeshEditorPanel {
public:
  MeshEditorPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : painter_{text}, sdl_{sdl} {}
  MeshEditorPanel(const MeshEditorPanel&) = delete;
  MeshEditorPanel& operator=(const MeshEditorPanel&) = delete;

  static std::string sdlKeyName(SDL_Keycode key) {
    if (key >= SDLK_A && key <= SDLK_Z) return std::string(1, static_cast<char>('A' + (key - SDLK_A)));
    if (key >= SDLK_0 && key <= SDLK_9) return std::string(1, static_cast<char>('0' + (key - SDLK_0)));
    if (key == SDLK_DELETE) return "Del";
    return {};
  }

  // Acao da tabela de atalhos para a tecla (-1 = nenhuma). Compartilhada com a Scene em modo "editar malha".
  static int actionForKey(SDL_Keycode key, SDL_Keymod mod) {
    const auto& reg = toolRegistry();
    return tool_shell::matchToolShortcut(reg.data(), reg.size(), sdlKeyName(key), (mod & SDL_KMOD_CTRL) != 0,
                                         (mod & SDL_KMOD_SHIFT) != 0, (mod & SDL_KMOD_ALT) != 0);
  }

  // Pontos/arestas do modo atual e contorno da selecao. Estatico: a Scene desenha igual sobre a cena real.
  static void addElements(const Values& v, view::ShapeList& out) {
    const bool lines = v.mode == 1 && v.pxB.size() == v.px.size();
    for (std::size_t i = 0; i < v.px.size(); ++i) {
      const bool on = i < v.sel.size() && v.sel[i] != 0;
      if (lines) out.line(v.px[i], v.pxB[i], on ? 2.5f : (v.wireframe ? 1.4f : 1.f), on ? kSelEdge : kEdge);
      else out.circleFilled(v.px[i], on ? 4.f : 2.5f, on ? (v.mode == 2 ? kSelFace : kSelVert) : kDot);
    }
    const std::size_t nc = std::min(v.contourA.size(), v.contourB.size());
    for (std::size_t i = 0; i < nc; ++i) out.line(v.contourA[i], v.contourB[i], 2.5f, kSelFace);
  }

  // Retangulo da caixa de selecao em andamento: preenchimento translucido e borda.
  static void addBoxShape(const mesh_edit::BoxRect& r, view::ShapeList& out) {
    out.rectFilled({r.x0, r.y0}, {r.x1, r.y1}, view::Rgba(90, 150, 255, 40), 0.f);
    const view::Color edge = view::Rgba(120, 175, 255, 230);
    out.line({r.x0, r.y0}, {r.x1, r.y0}, 1.f, edge);   // topo
    out.line({r.x1, r.y0}, {r.x1, r.y1}, 1.f, edge);   // direita
    out.line({r.x1, r.y1}, {r.x0, r.y1}, 1.f, edge);   // base
    out.line({r.x0, r.y1}, {r.x0, r.y0}, 1.f, edge);   // esquerda
  }

  // Gizmo no pivo da selecao: tracos do modelo da Scene (vm::strokes), pontas de seta/quadrado e o centro.
  // `dragged` = alca em arrasto (-1 nenhuma); sem arrasto, `hover` liga o realce da alca sob `mouse`.
  static void addGizmoShape(const Values& v, int dragged, bool hover, vm::Pixel mouse, view::ShapeList& out) {
    const vm::Projection proj = vm::Projection::make(v.cam, v.area);
    vm::Gizmo g = v.gizmo;
    if (!proj.point(g.origin, g.center)) return;   // pivo atras da camera
    const vm::Mode mode = static_cast<vm::Mode>(std::clamp(v.gizmoMode, 0, 2));
    vm::Handle shown = vm::Handle::None;           // alca destacada: a arrastada ou a que esta sob o mouse
    if (dragged >= 0) shown = static_cast<vm::Handle>(dragged);
    else if (hover) shown = vm::hitTest(proj, g, mode, mouse);
    for (const vm::Stroke& s : vm::strokes(proj, g, mode, shown)) out.line(s.a, s.b, s.highlighted ? 3.5f : 2.5f, handleColor(s.handle, s.highlighted));
    if (mode != vm::Mode::Rotate) {
      for (int i = 0; i < 3; ++i) {
        vm::Pixel tip{};
        if (!proj.point(g.origin + g.axes[static_cast<std::size_t>(i)] * g.len, tip)) continue;
        const vm::Handle h = static_cast<vm::Handle>(i);
        const view::Color col = handleColor(h, shown == h);
        if (mode == vm::Mode::Move) {   // mover: seta em V na ponta
          const float dx = tip.x - g.center.x, dy = tip.y - g.center.y, l = std::max(1.f, std::hypot(dx, dy));
          const float ux = dx / l, uy = dy / l;
          const vm::Pixel back{tip.x - ux * 10.f, tip.y - uy * 10.f};
          out.line(tip, {back.x - uy * 5.f, back.y + ux * 5.f}, 2.5f, col);
          out.line(tip, {back.x + uy * 5.f, back.y - ux * 5.f}, 2.5f, col);
        } else {                         // escalar: quadrado na ponta
          out.rectFilled({tip.x - 5.f, tip.y - 5.f}, {tip.x + 5.f, tip.y + 5.f}, col, 0.f);
        }
      }
    }
    const view::Color c = mode == vm::Mode::Scale && shown == vm::Handle::Center ? view::Rgba(255, 235, 120, 255) : view::Rgba(255, 255, 255, 220);
    out.rectFilled({g.center.x - 3.f, g.center.y - 3.f}, {g.center.x + 3.f, g.center.y + 3.f}, c, 0.f);   // centro (escala uniforme)
  }

  // Operador modal (Q-223): enquanto ativo, nada chega aos outros gestos. Mouse = valor, clique/Enter = ok, Esc/direito = cancela.
  bool handleModalEvent(const SDL_Event& e) {
    switch (e.type) {
      case SDL_EVENT_KEY_DOWN: {
        const SDL_Keycode k = e.key.key;
        if (k == SDLK_ESCAPE) pendingOpEnd_ = 2;
        else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) pendingOpEnd_ = 1;
        else if (k == SDLK_BACKSPACE) pendingOpKeys_ += '\b';
        else if (k >= SDLK_0 && k <= SDLK_9) pendingOpKeys_ += static_cast<char>('0' + (k - SDLK_0));
        else if (k >= SDLK_KP_0 && k <= SDLK_KP_9) pendingOpKeys_ += static_cast<char>('0' + (k - SDLK_KP_0));
        else if (k == SDLK_PERIOD || k == SDLK_KP_PERIOD) pendingOpKeys_ += '.';
        else if (k == SDLK_MINUS || k == SDLK_KP_MINUS) pendingOpKeys_ += '-';
        return true;
      }
      case SDL_EVENT_MOUSE_MOTION:
        mouse_ = {e.motion.x, e.motion.y};
        pendingOpDx_ += e.motion.xrel;
        return true;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        pendingOpEnd_ = e.button.button == SDL_BUTTON_LEFT ? 1 : 2;
        return true;
      case SDL_EVENT_MOUSE_BUTTON_UP: case SDL_EVENT_KEY_UP: case SDL_EVENT_MOUSE_WHEEL:
        return true;
      default: return false;
    }
  }

  bool handleEvent(const SDL_Event& e) {
    if (modalActive_ && visible_ && handleModalEvent(e)) return true;
    switch (e.type) {
      case SDL_EVENT_KEY_DOWN:
        if (visible_ && gest_ != Gest::None && e.key.key == SDLK_ESCAPE) {   // Esc cancela o arrasto do gizmo ou a caixa
          cancelGesture();
          return true;
        }
        if (visible_ && rect_.contains(mouse_.x, mouse_.y)) {
          // Teclas 1, 2, 3 trocam modo Vertice / Aresta / Face (padrao Blender).
          if (e.key.key == SDLK_1) { pendingMode_ = 0; return true; }
          if (e.key.key == SDLK_2) { pendingMode_ = 1; return true; }
          if (e.key.key == SDLK_3) { pendingMode_ = 2; return true; }
          const int hit = actionForKey(e.key.key, e.key.mod);
          if (hit >= 0) { pendingAction_ = hit; return true; }
        }
        break;
      case SDL_EVENT_MOUSE_MOTION:
        mouse_ = {e.motion.x, e.motion.y};
        if (rightScrollBar_.pointerMove(mouse_.x, mouse_.y, rightScroll_)) return true;
        if (orbiting_) { pendingOrbitX_ += e.motion.xrel; pendingOrbitY_ += e.motion.yrel; }
        if (gest_ == Gest::Gizmo) gizmoMovePending_ = true;                 // gizmo: o host recalcula a previa neste quadro
        else if (gest_ == Gest::None && leftInBody_ && isBoxDrag(mouse_.x - pressAt_.x, mouse_.y - pressAt_.y))
          gest_ = Gest::Box;                                                // passou do limiar fora do gizmo: vira caixa
        break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button == SDL_BUTTON_LEFT) {
          if (frameDown(e.button.x, e.button.y)) return true;
          if (zoomInBox_.contains(e.button.x, e.button.y)) { pendingZoom_ += 2.f; return true; }
          if (zoomOutBox_.contains(e.button.x, e.button.y)) { pendingZoom_ -= 2.f; return true; }
          if (rightScrollBar_.pointerDown(e.button.x, e.button.y, rightScroll_)) return true;
          if (layout_.bottomHeader.contains(e.button.x, e.button.y)) {
            bottomOpen_ = !bottomOpen_;
            return true;
          }
          for (const auto& tb : tabButtons_) {
            if (tb.box.contains(e.button.x, e.button.y)) {
              rightTab_ = tb.tab;
              rightScroll_ = 0.f;
              return true;
            }
          }
          for (const auto& mb : matSlotButtons_) {
            if (mb.box.contains(e.button.x, e.button.y)) {
              pendingMatSlot_ = mb.slot;
              return true;
            }
          }
          pressedMode_ = modeAt(e.button.x, e.button.y);
          if (pressedMode_ >= 0) return true;
          pressedAction_ = actionAt(e.button.x, e.button.y);
          if (pressedAction_ >= 0) return true;
          leftInBody_ = body_.contains(e.button.x, e.button.y);
          pressAt_ = {e.button.x, e.button.y};
          if (leftInBody_ && gz_.ok) {   // apertou sobre uma alca do gizmo: comeca o arrasto do gizmo (nao e clique nem caixa)
            const vm::Handle hot = vm::hitTest(gz_.proj, gz_.g, vm::Mode{static_cast<std::uint8_t>(gz_.mode)}, pressAt_);
            if (hot != vm::Handle::None) {
              gest_ = Gest::Gizmo;
              gzDrag_ = gz_;                      // congela gizmo e projecao do inicio
              gizmoHandle_ = static_cast<int>(hot);
              gizmoStartMouse_ = pressAt_;
              gizmoStartPending_ = true;
              leftInBody_ = false;
              return true;
            }
          }
        } else if (e.button.button == SDL_BUTTON_RIGHT || e.button.button == SDL_BUTTON_MIDDLE) {
          if (gest_ != Gest::None) { cancelGesture(); return true; }   // botao direito durante o arrasto cancela
          if (body_.contains(e.button.x, e.button.y)) { orbiting_ = true; return true; }
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_LEFT) {
          rightScrollBar_.pointerUp();
          if (pressedMode_ >= 0) {
            if (modeAt(e.button.x, e.button.y) == pressedMode_) pendingMode_ = pressedMode_;
            pressedMode_ = -1;
            return true;
          }
          if (pressedAction_ >= 0) {
            if (actionAt(e.button.x, e.button.y) == pressedAction_) pendingAction_ = pressedAction_;
            pressedAction_ = -1;
            return true;
          }
          if (gest_ == Gest::Gizmo) {   // soltou o gizmo: ultima atualizacao e fim (o host grava um unico passo)
            mouse_ = {e.button.x, e.button.y};
            gizmoMovePending_ = true;
            gizmoEndPending_ = 3;
            gest_ = Gest::None;
            return true;
          }
          if (gest_ == Gest::Box) {     // soltou a caixa: o ponto final decide o retangulo, os modificadores a operacao
            const SDL_Keymod mods = SDL_GetModState();
            boxRect_ = mesh_edit::makeBox(pressAt_.x, pressAt_.y, e.button.x, e.button.y);
            boxOp_ = boxOpFor((mods & SDL_KMOD_CTRL) != 0, (mods & SDL_KMOD_SHIFT) != 0);
            pendingBox_ = true;
            gest_ = Gest::None;
            leftInBody_ = false;
            return true;
          }
          if (leftInBody_) {
            leftInBody_ = false;
            const float dx = e.button.x - pressAt_.x, dy = e.button.y - pressAt_.y;
            if (!isBoxDrag(dx, dy)) {
              pendingPick_ = true;
              pickAt_ = {e.button.x, e.button.y};
              pickAdd_ = (SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT)) != 0;
            }
          }
        }
        if (e.button.button == SDL_BUTTON_RIGHT || e.button.button == SDL_BUTTON_MIDDLE) orbiting_ = false;
        break;
      case SDL_EVENT_MOUSE_WHEEL:
        if (visible_ && layout_.right.contains(mouse_.x, mouse_.y)) {
          rightScroll_ = ui_scrollbar::clampScroll(rightScroll_ - e.wheel.y * 28.f, rightContentH_, rightViewH_);
          return true;
        }
        if (body_.contains(mouse_.x, mouse_.y)) { pendingZoom_ += e.wheel.y; return true; }
        break;
      default: break;
    }
    return false;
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

  // Monta a moldura e o layout 4-zonas; devolve a caixa da viewport central.
  sui::Box prepare(float winW, float winH) {
    frame_.placeIn(winW, winH, dock_, std::max(480.f, winW * 0.65f), std::max(340.f, winH * 0.65f));
    const ToolEngine::SpriteUi::Rect c = frame_.content();
    rect_ = frame_.minimized() ? sui::Box{} : sui::Box{c.position.x, c.position.y, c.size.x, c.size.y};
    layout_ = tool_shell::computeLayout({rect_.x, rect_.y, rect_.w, rect_.h}, bottomOpen_);
    body_ = {layout_.viewport.x, layout_.viewport.y, layout_.viewport.w, layout_.viewport.h};
    return body_;
  }

  bool draw(SDL_Renderer* renderer, const Values& v, Requests& out) {
    pf_.colors.refresh();
    out.close = closeRequested_;
    out.help = helpRequested_;
    closeRequested_ = helpRequested_ = false;
    visible_ = v.shown;
    if (!visible_) {
      if (gest_ == Gest::Gizmo) out.gizmoEnd = 4;   // janela fechada no meio do arrasto: o host descarta a previa
      gest_ = Gest::None;
      gizmoStartPending_ = gizmoMovePending_ = pendingBox_ = false;
      gizmoEndPending_ = 0;
      gz_ = {};
      orbiting_ = leftInBody_ = pendingPick_ = false;
      pendingOrbitX_ = pendingOrbitY_ = pendingZoom_ = 0.f;
      pendingMode_ = pressedMode_ = -1;
      pendingAction_ = pressedAction_ = -1;
      pendingMatSlot_ = -1;
      modalActive_ = false;
      pendingOpDx_ = 0.f; pendingOpKeys_.clear(); pendingOpEnd_ = 0;
      frame_.reset();
      return true;
    }
    out.orbitX = pendingOrbitX_; out.orbitY = pendingOrbitY_; out.zoom = pendingZoom_;
    pendingOrbitX_ = pendingOrbitY_ = pendingZoom_ = 0.f;
    out.setMode = pendingMode_;
    pendingMode_ = -1;
    out.action = pendingAction_;
    pendingAction_ = -1;
    out.opDx = std::exchange(pendingOpDx_, 0.f);   // operador modal: o host soma o arrasto, digita e confirma
    out.opKeys = std::move(pendingOpKeys_);
    pendingOpKeys_.clear();
    out.opEnd = std::exchange(pendingOpEnd_, 0);
    modalActive_ = v.modalActive;
    out.selectMatSlot = std::exchange(pendingMatSlot_, -1);
    // Gizmo da selecao: guarda o do quadro para o proximo clique (hitTest no handleEvent).
    gz_ = {};
    if (v.hasMesh && v.gizmoOk) {
      gz_.g = v.gizmo;
      gz_.proj = vm::Projection::make(v.cam, v.area);
      gz_.ok = gz_.proj.point(gz_.g.origin, gz_.g.center);   // atras da camera: sem gizmo
      gz_.mode = std::clamp(v.gizmoMode, 0, 2);
      gz_.local = v.gizmoLocal;
      gz_.eye = v.cam.eye;
    }
    // Arrasto do gizmo: inicio/atualizacao e fim viram pedidos. O gizmo e a projecao sao os congelados no inicio.
    if (gizmoStartPending_ || gizmoMovePending_ || gizmoEndPending_ != 0) {
      out.gizmoPhase = gizmoStartPending_ ? 1 : (gizmoMovePending_ ? 2 : 0);
      out.gizmoEnd = gizmoEndPending_;
      out.gizmoHandle = gizmoHandle_;
      out.gizmoStartMouse = gizmoStartMouse_;
      out.gizmoMouse = mouse_;
      out.gizmo = gzDrag_.g;
      out.gizmoProj = gzDrag_.proj;
      out.gizmoEye = gzDrag_.eye;
      out.gizmoMode = gzDrag_.mode;
      out.gizmoLocal = gzDrag_.local;
      out.gizmoCtrl = (SDL_GetModState() & SDL_KMOD_CTRL) != 0;
      gizmoStartPending_ = gizmoMovePending_ = false;
      gizmoEndPending_ = 0;
    }
    // Caixa de selecao solta: resolve os ids dentro do retangulo (preso ao corpo da viewport).
    if (pendingBox_) {
      pendingBox_ = false;
      if (v.hasMesh) {
        mesh_edit::BoxRect r = boxRect_;
        r.x0 = std::max(r.x0, body_.x); r.y0 = std::max(r.y0, body_.y);
        r.x1 = std::min(r.x1, body_.x + body_.w); r.y1 = std::min(r.y1, body_.y + body_.h);
        out.box = true;
        out.boxOp = boxOp_;
        out.boxIds = mesh_edit::boxSelectIds(v.px, v.pxB, v.ids, r);
      }
    }
    if (pendingPick_) {
      pendingPick_ = false;
      out.select = true;
      out.selectAdd = pickAdd_;
      out.selectIndex = pickId(v, pickAt_);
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
    // Fundo mais escuro na viewport central para dar profundidade e separar as 4 zonas (secao 6.5).
    if (body_.w > 0.f && body_.h > 0.f) {
      list.items.push_back(sui::Canvas::solidItem(body_.x, body_.y, body_.w, body_.h,
                                                  view::premultiplied(pf_.colors.viewportBg), 0.f, list.owner, 0u, list.paint++));
    }
    if (v.hasMesh && v.image && body_.w >= 1.f && body_.h >= 1.f) {
      sdl_.setView(kMeshSlot, v.image);
      appendImage(v, list);
    }

    modes_.clear();
    actions_.clear();
    tabButtons_.clear();
    matSlotButtons_.clear();
    hoverTooltip_.clear();

    buildTopBar(v, chrome);
    if (layout_.showLeft) buildLeftBar(v, chrome);
    if (layout_.showRight) buildRightPanel(v, chrome);
    if (layout_.showBottom) buildBottomPanel(v, chrome);
    buildOverlay(v, chrome);
    if (v.hasMesh) buildViewportCornerStats(v, chrome);

    if (!v.hasMesh && !v.message.empty()) {
      chrome.text({body_.x + body_.w * 0.5f, body_.y + body_.h * 0.5f - 8.f},
                  v.message, kFont, pf_.colors.textDim, true, std::max(40.f, body_.w - 24.f));
    }
    if (!v.note.empty()) {
      chrome.text({body_.x + kPad, body_.y + body_.h - 42.f}, v.note, kSmallFont, pf_.colors.textDim, false, body_.w - 2.f * kPad);
    }
    if (!hoverTooltip_.empty()) drawTooltip(chrome);
    if (framed) buildHeader(chrome);
    painter_.append(chrome, 0u, list);
    return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
  }

private:
  static sui::Box toSui(const tool_shell::Box& b) { return {b.x, b.y, b.w, b.h}; }

  bool isActionEnabled(const Values& v, int act) const {
    if (act == kActUndo) return v.canUndo;
    if (act == kActRedo) return v.canRedo;
    if (act == kActExtrude) return v.canExtrude;
    return v.hasMesh;
  }

  bool isActionActive(const Values& v, int act) const {
    if (act == kActToggleSnap) return v.snapOn;
    if (act == kActToggleWireframe) return v.wireframe;
    if (act == kActToggleXRay) return v.xray;
    if (act == kActToggleUvChecker) return v.uvChecker;
    if (act == kActGizmoMove) return v.gizmoMode == 0;     // P3a: botao do modo ativo do gizmo fica aceso
    if (act == kActGizmoRotate) return v.gizmoMode == 1;
    if (act == kActGizmoScale) return v.gizmoMode == 2;
    return false;
  }

  sui::Box smallButton(view::ShapeList& out, float x, float y, float w, float h,
                       const std::string& label, int act, bool active = false, bool enabled = true) {
    const sui::Box b{x, y, w, h};
    const bool hov = enabled && act >= 0 && b.contains(mouse_.x, mouse_.y);
    const view::Color bg = active ? pf_.colors.buttonOn : (hov ? pf_.colors.accent : pf_.colors.button);
    out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, bg, ui_style::buttonRadius());
    out.text({b.x + b.w * 0.5f, b.y + (b.h - kSmallFont) * 0.5f}, label, kSmallFont,
             enabled ? pf_.colors.text : pf_.colors.textDim, true, b.w - 4.f);
    if (act >= 0) actions_.push_back({b, act, enabled});
    return b;
  }

  // Topo: modos (Vertice/Aresta/Face) + acoes de Arquivo, Undo/Redo, Gizmos e Vistas lidos do registro unico.
  void buildTopBar(const Values& v, view::ShapeList& out) {
    const sui::Box bar = toSui(layout_.top);
    out.line({bar.x, bar.y + bar.h}, {bar.x + bar.w, bar.y + bar.h}, 1.f, pf_.colors.border);
    const float y = bar.y + (bar.h - kBtnH) * 0.5f;
    toolbar_row::ToolbarRow row{out, painter_, bar.x + kPad, y,
                                {pf_.colors.button, pf_.colors.buttonOn, pf_.colors.text, pf_.colors.textDim}};
    const tool_icons::Icon modeIcons[kModeCount] = {tool_icons::Icon::Vertex, tool_icons::Icon::Edge, tool_icons::Icon::Face};
    const char* labels[kModeCount] = {"Vertex", "Edge", "Face"};
    for (int m = 0; m < kModeCount; ++m) {
      const sui::Box b = row.iconButton(labels[m], modeIcons[m], {.active = v.mode == m});
      modes_.push_back({b, m});
    }
    row.separator();
    const auto& reg = toolRegistry();
    const auto topTools = tool_shell::toolsInZone(reg.data(), reg.size(), tool_shell::Zone::Top);
    const char* prevGroup = nullptr;
    for (const tool_shell::ToolSpec* spec : topTools) {
      if (row.x() > bar.x + bar.w - 116.f) break;
      if (prevGroup && std::string_view(prevGroup) != spec->group) row.separator();
      prevGroup = spec->group;
      const bool en = spec->implemented && isActionEnabled(v, spec->id);
      const bool on = isActionActive(v, spec->id);
      const sui::Box b = row.iconButton(spec->label, static_cast<tool_icons::Icon>(spec->icon), {.active = on, .dim = !en});
      actions_.push_back({b, spec->id, en});
      if (b.contains(mouse_.x, mouse_.y)) hoverTooltip_ = tool_shell::formatTooltip(editor::T(spec->label), *spec);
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

  // Esquerda: trilho vertical de manipulacao (botoes 28x28, indicador ativo, hover e tooltip com atalho).
  void buildLeftBar(const Values& v, view::ShapeList& out) {
    const sui::Box left = toSui(layout_.left);
    out.line({left.x + left.w, left.y}, {left.x + left.w, left.y + left.h}, 1.f, pf_.colors.border);
    const auto& reg = toolRegistry();
    const auto leftTools = tool_shell::toolsInZone(reg.data(), reg.size(), tool_shell::Zone::Left);
    const auto [sz, gap, sep, pad] = tool_shell::fitLeftBar(leftTools, left.h);
    float y = left.y + pad;
    const float x = left.x + (left.w - sz) * 0.5f;
    const char* prevGroup = nullptr;
    for (const tool_shell::ToolSpec* spec : leftTools) {
      if (prevGroup && std::string_view(prevGroup) != spec->group) {
        out.line({left.x + 6.f, y + 1.f}, {left.x + left.w - 6.f, y + 1.f}, 1.f, pf_.colors.border);
        y += sep;
      }
      prevGroup = spec->group;
      if (y + sz > left.y + left.h) break;
      const bool en = spec->implemented && isActionEnabled(v, spec->id);
      const bool on = isActionActive(v, spec->id);
      const sui::Box b{x, y, sz, sz};
      const bool hov = en && b.contains(mouse_.x, mouse_.y);
      const view::Color bg = on ? pf_.colors.buttonOn : (hov ? pf_.colors.accent : pf_.colors.button);
      const view::Color ink = en ? pf_.colors.text : pf_.colors.textDim;
      out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, bg, ui_style::buttonRadius());
      if (on) out.rectFilled({left.x + 1.f, b.y + 4.f}, {left.x + 4.f, b.y + b.h - 4.f}, pf_.colors.accent, 1.5f);
      tool_icons::drawIcon(out, static_cast<tool_icons::Icon>(spec->icon), b, ink);
      actions_.push_back({b, spec->id, en});
      if (b.contains(mouse_.x, mouse_.y)) hoverTooltip_ = tool_shell::formatTooltip(editor::T(spec->label), *spec);
      y += sz + gap;
    }
  }

  // Aba Props do painel direito (<= 80L, Lei 34).
  template <class VisFn>
  void buildRightPropsTab(const Values& v, view::ShapeList& out, float cx, float cw, float& y, VisFn&& vis) {
    if (vis(y, 16.f)) out.text({cx, y}, "Views", kSmallFont, pf_.colors.textDim);
    y += 18.f;
    if (vis(y, 22.f)) {
      const float bw = (cw - 6.f) / 3.f;
      smallButton(out, cx, y, bw, 22.f, "Front", kActViewFront, false, v.hasMesh);
      smallButton(out, cx + bw + 3.f, y, bw, 22.f, "Right", kActViewRight, false, v.hasMesh);
      smallButton(out, cx + (bw + 3.f) * 2.f, y, bw, 22.f, "Top", kActViewTop, false, v.hasMesh);
    }
    y += 28.f;
    if (vis(y, 16.f)) out.text({cx, y}, "Transform & Pivot", kSmallFont, pf_.colors.textDim);
    y += 18.f;
    if (vis(y, 22.f)) {
      const float bw = (cw - 4.f) * 0.5f;
      smallButton(out, cx, y, bw, 22.f, "Move -", kActMoveNeg, false, v.hasMesh);
      smallButton(out, cx + bw + 4.f, y, bw, 22.f, "Move +", kActMovePos, false, v.hasMesh);
    }
    y += 26.f;
    if (vis(y, 22.f)) {
      const float bw = (cw - 4.f) * 0.5f;
      smallButton(out, cx, y, bw, 22.f, "Scale -", kActScaleDown, false, v.hasMesh);
      smallButton(out, cx + bw + 4.f, y, bw, 22.f, "Scale +", kActScaleUp, false, v.hasMesh);
    }
    y += 26.f;
    if (vis(y, 22.f)) smallButton(out, cx, y, cw, 22.f, "Rotate 15", kActRotatePos, false, v.hasMesh);
    y += 26.f;
    static constexpr const char* kPivNames[3] = {"Pivot: Median", "Pivot: Cursor 3D", "Pivot: Indiv"};
    static constexpr const char* kMirNames[4] = {"Mirror: Off", "Mirror: X", "Mirror: Y", "Mirror: Z"};
    if (vis(y, 22.f)) smallButton(out, cx, y, cw, 22.f, kPivNames[std::clamp(v.pivotMode, 0, 2)], kActCyclePivot);
    y += 26.f;
    if (vis(y, 22.f)) {
      const float bw = (cw - 4.f) * 0.5f;
      smallButton(out, cx, y, bw, 22.f, "Cursor -> Sel", kActCursorToSel, false, v.hasMesh);
      smallButton(out, cx + bw + 4.f, y, bw, 22.f, "Cursor -> 0", kActCursorToOrigin);
    }
    y += 26.f;
    if (vis(y, 22.f)) smallButton(out, cx, y, cw, 22.f, kMirNames[std::clamp(v.mirrorAxis + 1, 0, 3)], kActCycleMirrorAxis, v.mirrorAxis >= 0);
    y += 28.f;
    if (vis(y, 16.f)) out.text({cx, y}, "Selection & Cleanup", kSmallFont, pf_.colors.textDim);
    y += 18.f;
    if (vis(y, 22.f)) {
      const float bw = (cw - 6.f) / 3.f;
      smallButton(out, cx, y, bw, 22.f, "Link", kActSelectLinked, false, v.hasMesh);
      smallButton(out, cx + bw + 3.f, y, bw, 22.f, "More", kActSelectMore, false, v.hasMesh);
      smallButton(out, cx + (bw + 3.f) * 2.f, y, bw, 22.f, "Less", kActSelectLess, false, v.hasMesh);
    }
    y += 26.f;
    if (vis(y, 22.f)) {
      const float bw = (cw - 4.f) * 0.5f;
      smallButton(out, cx, y, bw, 22.f, "Smooth", kActShadeSmooth, false, v.hasMesh);
      smallButton(out, cx + bw + 4.f, y, bw, 22.f, "Flat", kActShadeFlat, false, v.hasMesh);
    }
    y += 26.f;
    if (vis(y, 22.f)) {
      const float bw = (cw - 4.f) * 0.5f;
      smallButton(out, cx, y, bw, 22.f, "Recalc Nrm", kActRecalcNormals, false, v.hasMesh);
      smallButton(out, cx + bw + 4.f, y, bw, 22.f, "Del Loose", kActDeleteLoose, false, v.hasMesh);
    }
    y += 26.f;
    if (vis(y, 22.f)) smallButton(out, cx, y, cw, 22.f, "Remove Doubles", kActRemoveDoubles, false, v.hasMesh);
    y += 26.f;
    if (vis(y, 22.f)) smallButton(out, cx, y, cw, 22.f, "Apply Transform", kActApplyTransform, false, v.hasMesh);
    y += 28.f;
    if (v.bounds.valid && vis(y, 34.f)) {
      char buf[96];
      std::snprintf(buf, sizeof(buf), "Box: %.2f x %.2f x %.2f m", v.bounds.size.x, v.bounds.size.y, v.bounds.size.z);
      out.text({cx, y}, buf, kSmallFont, pf_.colors.textDim);
      std::snprintf(buf, sizeof(buf), "Edge len: %.3f m", v.selEdgesLen);
      out.text({cx, y + 16.f}, buf, kSmallFont, pf_.colors.textDim);
    }
    y += 38.f;
  }

  // Aba Modificadores do painel direito (<= 80L, Lei 34).
  template <class VisFn>
  void buildRightModTab(const Values& v, view::ShapeList& out, float cx, float cw, float& y, VisFn&& vis) {
    if (vis(y, 22.f)) {
      const float bw = (cw - 6.f) / 3.f;
      smallButton(out, cx, y, bw, 22.f, "+Mirror", kActModAddMirror, false, v.hasMesh);
      smallButton(out, cx + bw + 3.f, y, bw, 22.f, "+Decim", kActModAddDecimate, false, v.hasMesh);
      smallButton(out, cx + (bw + 3.f) * 2.f, y, bw, 22.f, "+Tri", kActModAddTriangulate, false, v.hasMesh);
    }
    y += 26.f;
    if (vis(y, 22.f)) {
      const float bw = (cw - 4.f) * 0.5f;
      const bool hasM = v.modifiers && !v.modifiers->empty();
      smallButton(out, cx, y, bw, 22.f, "Apply All", kActModApplyAll, false, v.hasMesh && hasM);
      smallButton(out, cx + bw + 4.f, y, bw, 22.f, "Clear", kActModClear, false, hasM);
    }
    y += 28.f;
    if (v.modifiers && !v.modifiers->empty()) {
      for (std::size_t i = 0; i < v.modifiers->size(); ++i) {
        if (vis(y, 22.f)) {
          const auto& mod = (*v.modifiers)[i];
          const char* name = mod.kind == mesh_edit::ModifierKind::Mirror ? "Mirror"
                           : mod.kind == mesh_edit::ModifierKind::Decimate ? "Decimate (50%)" : "Triangulate";
          out.rectFilled({cx, y}, {cx + cw, y + 20.f}, pf_.colors.button, 3.f);
          out.text({cx + 6.f, y + 4.f}, std::to_string(i + 1) + ". " + name, kSmallFont, pf_.colors.text);
        }
        y += 24.f;
      }
    } else if (vis(y, 18.f)) {
      out.text({cx, y}, "No active modifiers", kSmallFont, pf_.colors.textDim);
      y += 20.f;
    }
  }

  // Abas UV, Materiais e Stats do painel direito (<= 80L, Lei 34).
  template <class VisFn>
  void buildRightMatStatsTab(const Values& v, view::ShapeList& out, float cx, float cw, float& y, VisFn&& vis) {
    if (rightTab_ == 2) {
      if (vis(y, 22.f)) smallButton(out, cx, y, cw, 22.f, v.uvChecker ? "UV Checker: ON" : "UV Checker: OFF", kActToggleUvChecker, v.uvChecker, v.hasMesh);
      y += 28.f;
      if (vis(y, 22.f)) {
        const float bw = (cw - 4.f) * 0.5f;
        smallButton(out, cx, y, bw, 22.f, "Rot UV 90", kActUvRotate90, false, v.hasMesh);
        smallButton(out, cx + bw + 4.f, y, bw, 22.f, "Scale UV +", kActUvScaleUp, false, v.hasMesh);
      }
      y += 28.f;
    } else if (rightTab_ == 3) {
      if (vis(y, 22.f)) {
        const float bw = (cw - 6.f) / 3.f;
        smallButton(out, cx, y, bw, 22.f, "+Slot", kActMatAddSlot, false, v.hasMesh);
        smallButton(out, cx + bw + 3.f, y, bw, 22.f, "Assign", kActMatAssign, false, v.hasMesh);
        smallButton(out, cx + (bw + 3.f) * 2.f, y, bw, 22.f, "Select", kActMatSelect, false, v.hasMesh);
      }
      y += 28.f;
      if (v.materials) for (std::size_t i = 0; i < v.materials->slots.size(); ++i) {
        if (vis(y, 22.f)) {
          const auto& sl = v.materials->slots[i];
          const sui::Box mb{cx, y, cw, 22.f};
          out.rectFilled({mb.x, mb.y}, {mb.x + mb.w, mb.y + mb.h},
                         static_cast<int>(i) == v.activeMatSlot ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
          out.rectFilled({mb.x + 4.f, mb.y + 4.f}, {mb.x + 18.f, mb.y + 18.f},
                         view::Rgba(static_cast<std::uint8_t>(sl.baseColor[0] * 255.f),
                                    static_cast<std::uint8_t>(sl.baseColor[1] * 255.f),
                                    static_cast<std::uint8_t>(sl.baseColor[2] * 255.f), 255), 2.f);
          out.text({mb.x + 24.f, mb.y + 5.f}, sl.name, kSmallFont, pf_.colors.text, false, mb.w - 28.f);
          matSlotButtons_.push_back({mb, static_cast<int>(i)});
        }
        y += 26.f;
      }
    } else {
      auto line = [&](const std::string& t, bool warn = false) {
        if (vis(y, 18.f)) out.text({cx, y}, t, kSmallFont, warn ? view::Rgba(255, 196, 72, 255) : pf_.colors.text);
        y += 18.f;
      };
      line("Vertices: " + std::to_string(v.stats.vertices) + " (sel " + std::to_string(v.stats.selVertices) + ")");
      line("Edges:    " + std::to_string(v.stats.edges) + " (sel " + std::to_string(v.stats.selEdges) + ")");
      line("Faces:    " + std::to_string(v.stats.faces) + " (sel " + std::to_string(v.stats.selFaces) + ")");
      y += 8.f;
      line("Diagnostics:");
      line("  Non-manifold: " + std::to_string(v.diag.nonManifoldEdges), v.diag.nonManifoldEdges > 0);
      line("  Boundary:     " + std::to_string(v.diag.boundaryEdges));
      line("  Degenerate:   " + std::to_string(v.diag.degenerateFaces), v.diag.degenerateFaces > 0);
      line("  Loose verts:  " + std::to_string(v.diag.looseVertices), v.diag.looseVertices > 0);
    }
  }

  // Direita: abas de configuracao (Props, Mod, UV, Mat, Stats) com ui_scrollbar.hpp.
  void buildRightPanel(const Values& v, view::ShapeList& out) {
    const sui::Box r = toSui(layout_.right);
    out.line({r.x, r.y}, {r.x, r.y + r.h}, 1.f, pf_.colors.border);
    static constexpr const char* kTabs[5] = {"Props", "Mod", "UV", "Mat", "Stats"};
    const float tabH = 22.f, tabW = (r.w - 8.f) / 5.f;
    for (int i = 0; i < 5; ++i) {
      const sui::Box tb{r.x + 4.f + i * tabW, r.y + 4.f, tabW - 2.f, tabH};
      const bool hov = tb.contains(mouse_.x, mouse_.y);
      out.rectFilled({tb.x, tb.y}, {tb.x + tb.w, tb.y + tb.h},
                     rightTab_ == i ? pf_.colors.buttonOn : (hov ? pf_.colors.accent : pf_.colors.button), ui_style::buttonRadius());
      out.text({tb.x + tb.w * 0.5f, tb.y + (tb.h - kSmallFont) * 0.5f}, kTabs[i], kSmallFont, pf_.colors.text, true);
      tabButtons_.push_back({tb, i});
    }
    const float viewTop = r.y + tabH + 10.f;
    rightViewH_ = std::max(1.f, r.y + r.h - viewTop - 6.f);
    const float cx = r.x + 6.f, cw = std::max(40.f, r.w - 14.f - ui_scrollbar::kWidth);
    float y = viewTop - rightScroll_;
    const float yStart = y;
    auto vis = [&](float ry, float rh) { return ry + rh >= viewTop && ry <= viewTop + rightViewH_; };
    if (rightTab_ == 0) buildRightPropsTab(v, out, cx, cw, y, vis);
    else if (rightTab_ == 1) buildRightModTab(v, out, cx, cw, y, vis);
    else buildRightMatStatsTab(v, out, cx, cw, y, vis);
    rightContentH_ = std::max(0.f, y - yStart);
    rightScroll_ = ui_scrollbar::clampScroll(rightScroll_, rightContentH_, rightViewH_);
    rightScrollBar_.layout({r.x + r.w - ui_scrollbar::kWidth - ui_scrollbar::kInset, viewTop, ui_scrollbar::kWidth, rightViewH_},
                           rightContentH_, rightViewH_);
    for (const auto& q : rightScrollBar_.quads(palette::active(), rightScroll_))
      if (q.rect.w > 0.f && q.rect.h > 0.f)
        out.rectFilled({q.rect.x, q.rect.y}, {q.rect.x + q.rect.w, q.rect.y + q.rect.h}, view::rgbaF(q.color.r, q.color.g, q.color.b, 0.85f), 3.f);
  }

  // Inferior recolhivel: Textura / Xadrez UV (#92).
  void buildBottomPanel(const Values& v, view::ShapeList& out) {
    const sui::Box hdr = toSui(layout_.bottomHeader);
    out.line({hdr.x, hdr.y}, {hdr.x + hdr.w, hdr.y}, 1.f, pf_.colors.border);
    out.rectFilled({hdr.x, hdr.y}, {hdr.x + hdr.w, hdr.y + hdr.h}, pf_.colors.button, 0.f);
    tool_icons::drawIcon(out, layout_.bottomOpen ? tool_icons::Icon::ChevronDown : tool_icons::Icon::ChevronUp,
                         {hdr.x + 4.f, hdr.y + 4.f, 18.f, 18.f}, pf_.colors.text);
    out.text({hdr.x + 26.f, hdr.y + (hdr.h - kSmallFont) * 0.5f},
             layout_.bottomOpen ? "Texture & Paint" : "Texture & Paint (click to expand)",
             kSmallFont, pf_.colors.text);
    if (!layout_.bottomOpen || layout_.bottomBody.empty()) return;

    const sui::Box body = toSui(layout_.bottomBody);
    const auto& reg = toolRegistry();
    const auto botTools = tool_shell::toolsInZone(reg.data(), reg.size(), tool_shell::Zone::Bottom);
    float x = body.x + kPad;
    const float y = body.y + 8.f;
    for (const tool_shell::ToolSpec* spec : botTools) {
      const bool on = isActionActive(v, spec->id);
      const sui::Box b{x, y, 98.f, 24.f};
      out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, on ? pf_.colors.buttonOn : pf_.colors.button, ui_style::buttonRadius());
      tool_icons::drawIcon(out, static_cast<tool_icons::Icon>(spec->icon), {b.x + 3.f, b.y + 2.f, 20.f, 20.f}, pf_.colors.text);
      out.text({b.x + 26.f, b.y + 6.f}, spec->label, kSmallFont, pf_.colors.text);
      actions_.push_back({b, spec->id, v.hasMesh});
      x += 106.f;
    }
    out.text({x + 6.f, y + 6.f}, "Vertex/Texture Paint brushes enter in post-1.0 (plan 53 #83-#91)", kSmallFont, pf_.colors.textDim);
  }

  void buildViewportCornerStats(const Values& v, view::ShapeList& out) const {
    const std::size_t issues = v.diag.nonManifoldEdges + v.diag.degenerateFaces + v.diag.looseVertices;
    std::string info = "V:" + std::to_string(v.stats.vertices) + " E:" + std::to_string(v.stats.edges) +
                       " F:" + std::to_string(v.stats.faces);
    if (issues > 0) info += "  |  ! " + std::to_string(issues) + " issue";
    const float pw = painter_.measure(info, kSmallFont) + 14.f;
    const float px = body_.x + 8.f, py = body_.y + body_.h - 24.f;
    out.rectFilled({px, py}, {px + pw, py + 18.f}, view::Rgba(18, 20, 26, 205), 4.f);
    out.text({px + 7.f, py + 3.f}, info, kSmallFont,
             issues > 0 ? view::Rgba(255, 196, 72, 255) : pf_.colors.textDim);
  }

  void drawTooltip(view::ShapeList& out) const {
    const float tw = painter_.measure(hoverTooltip_, kSmallFont) + 12.f;
    const float tx = std::clamp(mouse_.x + 12.f, rect_.x + 4.f, std::max(rect_.x + 4.f, rect_.x + rect_.w - tw - 4.f));
    const float ty = std::clamp(mouse_.y - 22.f, rect_.y + 4.f, std::max(rect_.y + 4.f, rect_.y + rect_.h - 22.f));
    out.rectFilled({tx, ty}, {tx + tw, ty + 18.f}, view::Rgba(24, 26, 32, 240), 3.f);
    out.text({tx + 6.f, ty + 3.f}, hoverTooltip_, kSmallFont, view::Rgba(240, 244, 250, 255));
  }

  void buildOverlay(const Values& v, view::ShapeList& out) const {
    if (!v.hasMesh) return;
    addElements(v, out);
    if (v.gizmoOk) addGizmoShape(v, gest_ == Gest::Gizmo ? gizmoHandle_ : -1, gest_ == Gest::None && body_.contains(mouse_.x, mouse_.y), mouse_, out);
    if (gest_ == Gest::Box) addBoxShape(mesh_edit::makeBox(pressAt_.x, pressAt_.y, mouse_.x, mouse_.y), out);
  }

  // Cor da alca: realce amarelo se destacada, senao vermelho/verde/azul por eixo (como na janela Scene).
  static view::Color handleColor(vm::Handle h, bool hi) {
    if (hi) return view::Rgba(255, 235, 120, 255);
    switch (h) {
      case vm::Handle::X: return view::Rgba(235, 70, 70, 255);
      case vm::Handle::Y: return view::Rgba(90, 220, 90, 255);
      case vm::Handle::Z: return view::Rgba(80, 120, 245, 255);
      default: return view::Rgba(230, 230, 230, 255);
    }
  }

  // Cancela caixa ou arrasto do gizmo (Esc ou botao direito): o host descarta a previa sem gravar.
  void cancelGesture() {
    if (gest_ == Gest::Gizmo) { gizmoEndPending_ = 4; gizmoStartPending_ = gizmoMovePending_ = false; }
    gest_ = Gest::None;
    leftInBody_ = false;
  }

  void appendImage(const Values& v, view::PaintList& list) const {
    Elm::ImageSource src;
    src.textureSlice = sui::kViewSliceBase + kMeshSlot;
    src.textureSize = {v.texW, v.texH};
    src.loaded = static_cast<bool>(v.image);
    src.fit = Elm::ImageFit::Contain;
    const SU::Rect content{{body_.x, body_.y}, {body_.w, body_.h}};
    const std::vector<SR::UIRenderItem> built =
        Elm::BuildImageSourceItems(list.owner, content, src, {1.f, 1.f, 1.f, 1.f}, Elm::ImageStyle{}, 1u, 0.f, list.paint);
    list.paint += built.size() + 1;
    list.items.insert(list.items.end(), built.begin(), built.end());
  }

  bool frameDown(float x, float y) {
    const window_frame::Event ev = frame_.buttonAt({x, y});
    if (ev == window_frame::Event::Close) closeRequested_ = true;
    if (ev == window_frame::Event::Help) helpRequested_ = true;
    return ev != window_frame::Event::None;
  }

  [[nodiscard]] int modeAt(float x, float y) const {
    for (const ModeButton& b : modes_)
      if (b.box.contains(x, y)) return b.mode;
    return -1;
  }

  [[nodiscard]] int actionAt(float x, float y) const {
    for (const ActionButton& b : actions_)
      if (b.enabled && b.box.contains(x, y)) return b.action;
    return -1;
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
    out.text({tx, ty}, editor::T("Mesh Editor"), kTitleFont, pf_.colors.text);
    out.text({tx + 0.7f, ty}, editor::T("Mesh Editor"), kTitleFont, pf_.colors.text);
    const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
    for (int c = 0; c < 2; ++c) {
      for (int r = 0; r < 3; ++r) {
        const vm::Pixel a{cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r)};
        out.rectFilled(a, {a.x + 2.f, a.y + 2.f}, pf_.colors.textDim);
      }
    }
  }

  struct ModeButton { sui::Box box; int mode = 0; };
  struct ActionButton { sui::Box box; int action = -1; bool enabled = true; };
  struct TabButton { sui::Box box; int tab = 0; };
  struct MatSlotButton { sui::Box box; int slot = 0; };

  inline static view::Color kDot = view::Rgba(200, 205, 215, 255);
  inline static view::Color kEdge = view::Rgba(170, 200, 235, 200);
  inline static view::Color kSelVert = view::Rgba(255, 200, 40, 255);
  inline static view::Color kSelEdge = view::Rgba(255, 225, 110, 255);
  inline static view::Color kSelFace = view::Rgba(255, 140, 60, 255);

  sui::Box rect_{};
  sui::Box body_{};
  tool_shell::ShellLayout layout_{};
  bool bottomOpen_ = false;
  int rightTab_ = 0;         // 0=Props, 1=Mod, 2=UV, 3=Mat, 4=Stats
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
  bool orbiting_ = false;
  float pendingOrbitX_ = 0.f, pendingOrbitY_ = 0.f, pendingZoom_ = 0.f;
  int pendingMode_ = -1;
  int pressedMode_ = -1;
  int pendingAction_ = -1;
  bool modalActive_ = false;
  float pendingOpDx_ = 0.f;
  std::string pendingOpKeys_;
  int pendingOpEnd_ = 0;
  int pressedAction_ = -1;
  int pendingMatSlot_ = -1;
  bool leftInBody_ = false;
  // P3a: gesto do botao esquerdo no corpo: nada, arrasto do gizmo ou caixa de selecao.
  enum class Gest : std::uint8_t { None, Gizmo, Box };
  // Copia do gizmo do quadro (para o hitTest do clique) com projecao, modo e eixos.
  struct GizmoCache {
    bool ok = false;
    vm::Gizmo g{};
    vm::Projection proj{};
    int mode = 0;
    bool local = false;
    tool::Vec3 eye{};
  };
  Gest gest_ = Gest::None;
  GizmoCache gz_{};                     // gizmo do ultimo quadro
  GizmoCache gzDrag_{};                 // gizmo congelado no inicio do arrasto
  int gizmoHandle_ = -1;
  vm::Pixel gizmoStartMouse_{};
  bool gizmoStartPending_ = false, gizmoMovePending_ = false;
  int gizmoEndPending_ = 0;             // 0 nada, 3 soltou, 4 cancelou
  bool pendingBox_ = false;
  mesh_edit::BoxRect boxRect_{};
  int boxOp_ = 0;
  bool pendingPick_ = false;
  bool pickAdd_ = false;
  vm::Pixel pressAt_{};
  vm::Pixel pickAt_{};
  vm::Pixel mouse_{};
  std::string hoverTooltip_;

  std::vector<ModeButton> modes_;
  std::vector<ActionButton> actions_;
  std::vector<TabButton> tabButtons_;
  std::vector<MatSlotButton> matSlotButtons_;
  sui::Box zoomOutBox_{}, zoomInBox_{};

  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

} // namespace editor::mesh_editor_panel
