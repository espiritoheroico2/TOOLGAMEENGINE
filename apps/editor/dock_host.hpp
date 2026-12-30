#pragma once

// Host do docking das janelas SpriteUI (main.cpp). O modelo e as regras estao em dock_layout.hpp. Aqui ficam:
//  - o registro das janelas acopláveis (o host fala com cada uma por funcoes);
//  - o layout padrao, montado quando o dock esta vazio;
//  - o arraste do grip: o DockDragController so detecta o arraste; ao soltar, o host decide (dropAt). Soltar no titulo,
//    na barra de abas ou no centro de uma janela a junta como aba; nas bordas divide a folha naquela direcao; fora das
//    janelas, flutua;
//  - a faixa de abas e a guia de encaixe, desenhadas por cima de tudo (overlay).
// Quando o grip e pressionado, o host consome o clique: a janela nao inicia o proprio arraste. Assim a janela
// flutuante so muda de lugar ao soltar (floatAt), e a acoplada continua no dock ate o encaixe.
//
// Ordem por quadro (main.cpp): beginFrame, desenho das janelas com visible(), overlay() por ultimo.
// Eventos do ponteiro: onEvent antes das janelas; quando devolve true, a janela nao recebe o evento.

#include "theme_colors.hpp"
#include "dock_layout.hpp"
#include "resize_hover.hpp"
#include "ui_anim_color.hpp"   // troca de aba suave
#include "spriteui_host.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"
#include "window_frame.hpp"
#include "window_help_icon.hpp"

#include "SpriteUi/Widgets/DockInteraction.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace editor::dock_host {

namespace SU = ToolEngine::SpriteUi;
namespace SW = ToolEngine::SpriteUi::Widgets;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace view = editor::view;

// Converte o ponto da SpriteUI no ponto dos desenhos de view_shapes (mesmo significado, tipos distintos).
inline view::Pixel px(SU::Vec2 v) { return view::Pixel{v.x, v.y}; }

// Janelas SpriteUI acopláveis. Os ids sao estaveis: o modelo de dock os guarda.
// ShaderGraph, Fluid e SssCurve (janelas novas) ficam depois de SpriteEditor, pelo mesmo motivo.
// MeshEditor e SpriteEditor vao por ultimo: os ids das outras janelas (idOf) e os layouts salvos continuam iguais.
enum class Kind : std::uint32_t { Hierarchy, Scene, Game, Scenes, Assets, Console, Profiler, Inspector, Settings, Coding, Narrative, InputMap, Export, Help, TestMap, Node, MeshEditor, SpriteEditor, ShaderGraph, Fluid, SssCurve, AnimGraph, McpServer };
inline SU::UIHandle idOf(Kind k) { return SU::UIHandle{0xE0000010u + static_cast<std::uint32_t>(k), 1u}; }

inline constexpr float kStripFont = 12.f;
inline constexpr float kStripPad = 8.f;
// Abas na barra da moldura (mesma altura do cabecalho): depois do grip e do "?" ate antes de minimizar e X.
inline constexpr float kHeaderH = 30.f;
inline constexpr float kHelpReserve = 30.f;   // grip + "?" (quando nao ha grip medido)
inline constexpr float kCloseReserve = 8.f;   // margem a direita da barra agrupada
inline constexpr float kTabX = 18.f;          // botao X de cada aba (fecha a janela da aba)
inline constexpr float kTabMaxWidth = 200.f;
inline constexpr float kTabPadX = 6.f;       // folga horizontal interna de cada aba (grip e X ficam afastados da borda)
inline constexpr float kTabGripW = 14.f;     // grip de cada aba (seis pontos), antes do nome
inline constexpr float kTabEdge = 4.f;       // folga da barra de abas a esquerda (ela ocupa o cabecalho inteiro)
inline constexpr float kTabNameGap = 4.f;    // folga entre o nome e o X da aba
inline constexpr float kTabMinName = 20.f;   // espaco minimo do nome numa aba (com "..." quando o titulo nao cabe)
// Tudo da aba que nao e o nome: folga, grip, folga, X, folga. O nome ocupa a largura da aba menos isto.
inline constexpr float kTabOverhead = kTabPadX + kTabGripW + kTabNameGap + kTabX + kTabPadX;
inline constexpr float kTabMinWidth = kTabOverhead + kTabMinName;
inline constexpr float kEdgeHighlightW = 4.f;   // espessura do destaque da borda sob o mouse (ou redimensionada)

// Area do "?" da janela ativa na barra de abas: mesma posicao do "?" da moldura (depois do grip), para o clique chegar a ela.
inline SU::Rect helpRectOf(SU::Rect leaf) {
  using M = window_frame::Metrics;
  return {{leaf.position.x + M::kGripWidth + M::kHelpGap, leaf.position.y + (kHeaderH - M::kHelpSize) * 0.5f},
          {M::kHelpSize, M::kHelpSize}};
}
// Onde comecam as abas: logo depois do "?".
inline float tabsStartX(SU::Rect leaf) {
  const SU::Rect h = helpRectOf(leaf);
  return h.position.x + h.size.x + window_frame::Metrics::kHelpGap;
}

// Largura de cada aba pelo tamanho do titulo (textW = largura do titulo medida). Cada aba cabe o titulo inteiro, o grip e o X;
// se a soma passa de `avail`, todas encolhem juntas (o nome vira "..."), sem nunca ficar menor que grip + X + um pedaco do nome.
// Se nem o minimo cabe, divide igual: o nome some e sobram o grip e o X, sem sobreposicao.
inline std::vector<float> tabWidths(const std::vector<float>& textW, float avail) {
  std::vector<float> w;
  w.reserve(textW.size());
  float sum = 0.f;
  for (float t : textW) {
    const float v = std::clamp(kTabOverhead + std::max(0.f, t), kTabMinWidth, kTabMaxWidth);
    w.push_back(v);
    sum += v;
  }
  if (w.empty() || sum <= avail) return w;
  const float k = std::max(0.f, avail) / sum;
  float total = 0.f;
  for (float& v : w) {
    v = std::max(kTabMinWidth, v * k);
    total += v;
  }
  if (total > avail) {
    const float eq = std::max(0.f, avail) / static_cast<float>(w.size());
    for (float& v : w) v = eq;
  }
  return w;
}

// Texto que cabe em maxW: o proprio titulo, ou o inicio dele com "..." no fim; vazio se nem o "..." cabe. `measure` mede em pixels.
template <class Measure>
inline std::string fitText(const std::string& s, float maxW, Measure measure) {
  if (maxW <= 0.f || s.empty()) return {};
  if (measure(s) <= maxW) return s;
  const std::string dots = "...";
  std::size_t n = s.size();
  while (n > 0) {
    --n;
    while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0u) == 0x80u) --n;   // nao corta no meio de um caractere UTF-8
    const std::string t = s.substr(0, n) + dots;
    if (measure(t) <= maxW) return t;
  }
  return measure(dots) <= maxW ? dots : std::string{};
}

// O que o host precisa de cada janela. As funcoes sao preenchidas pelo main.cpp com os paineis ja criados.
struct Window {
  SU::UIHandle id{};
  std::function<std::string()> title;                         // nome na faixa de abas (traduzido ao desenhar)
  std::function<bool()> open;                                 // a flag do Editor (ed.showX)
  std::function<void()> close;                                // fecha a janela (flag do Editor = false)
  std::function<std::optional<SU::Rect>()> frame;             // moldura no ultimo quadro (nullopt: nao desenhada)
  std::function<SU::Rect()> grip;                             // grip no ultimo quadro
  std::function<void(std::optional<SU::Rect>)> setDock;       // area da folha, ou nullopt (flutuante)
  std::function<void(SU::Vec2)> floatAt;                      // sai do dock no ponto dado
  std::function<window_frame::Frame*()> frameState;           // moldura: redimensiona pelas bordas (nullptr: nao)
  bool wasOpen = false;                                       // estava aberta no quadro anterior (host)
};

// Dono do docking: registra as janelas, monta/restaura o layout, trata arraste/redimensionamento/abas e desenha o overlay por cima de tudo.
class Host {
 public:
  Host(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : text_{text}, painter_{text}, sdl_{sdl} {}
  Host(const Host&) = delete;
  Host& operator=(const Host&) = delete;

  void add(Window w) { windows_.push_back(std::move(w)); }

  // Inicio do quadro: area do dock (janela sem menu e sem barra de status) e sincronizacao das janelas.
  // Janela fechada sai do dock. Janela aberta fora do dock flutua. Janela aberta no dock recebe a area da folha
  // (so a aba ativa e desenhada; as outras ficam no dock).
  void beginFrame(SU::Rect area, int winW, int winH) {
    area_ = area;
    winW_ = static_cast<float>(winW);
    winH_ = static_cast<float>(winH);
    model_.setArea(area);
    if (model_.empty()) buildDefault();
    applyPendingGestures();
    for (Window& w : windows_) {
      if (!w.open()) {
        if (model_.contains(w.id)) model_.remove(w.id);
        w.wasOpen = false;
        continue;
      }
      // Janela que acabou de abrir entra no grupo de abas ativo e vira a aba selecionada (evita "janela fantasma"
      // escondida atras de outra aba ou perdida fora da tela). Se ja estava no dock, apenas seleciona e traz a frente.
      if (!w.wasOpen) {
        if (!model_.contains(w.id)) model_.attach(w.id, lastActive_);
        model_.select(w.id);
        lastActive_ = w.id;
        raise(w.id);
      }
      w.wasOpen = true;
    }
    // Depois dos attach acima: no primeiro quadro, janelas abertas fora do layout salvo (ex.: Narrative Controller)
    // entravam como aba ativa e escondiam a Scene. Selecionando por ultimo, a Scene e a aba que aparece ao abrir.
    selectSceneAtStartup();
    for (Window& w : windows_) {
      if (!w.open()) continue;
      if (!model_.contains(w.id)) {
        w.setDock(std::nullopt);
        continue;
      }
      if (model_.active(w.id)) w.setDock(model_.contentRect(w.id));
    }
  }

  // A janela deve ser desenhada neste quadro: aberta e (flutuante ou a aba ativa da folha).
  // Janela solta (fora do dock). A ordem de desenho usa isso: acopladas primeiro, soltas por ultimo.
  [[nodiscard]] bool floating(SU::UIHandle id) const { return !model_.contains(id); }

  // Desenha a janela? Aberta e (flutuante ou aba ativa da folha).
  [[nodiscard]] bool visible(SU::UIHandle id, bool open) const {
    if (!open) return false;
    return !model_.contains(id) || model_.active(id);
  }

  // Traz a janela para a frente: vira a aba ativa do grupo dela (flutuante ja esta visivel). Usado pelo console (view.show).
  void show(SU::UIHandle id) {
    if (model_.contains(id)) model_.select(id);
    else raise(id);
  }
  // Poe `b` ao lado de `a`, metade do espaco para cada (view.show both). So a organizacao em memoria muda. Falso se `a` nao esta no dock.
  bool showSideBySide(SU::UIHandle a, SU::UIHandle b) {
    if (!model_.contains(a)) return false;
    if (model_.contains(b)) (void)model_.remove(b);
    if (!model_.split(a, SW::DockSlot::Right, 0.5f, b)) return false;
    model_.select(a);
    return true;
  }

  // Eventos do ponteiro, antes das janelas. True quando o host consumiu o clique (faixa de abas ou grip).
  // Dono unico do ponteiro para as janelas: arraste, redimensionamento, divisorias, cursor e destaque da borda.
  // Movimento so guarda a posicao; o redimensionamento e aplicado uma vez por quadro (applyPendingGestures).
  bool onEvent(const SDL_Event& e) {
    switch (e.type) {
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button == SDL_BUTTON_LEFT) return pressed({e.button.x, e.button.y});
        return false;
      case SDL_EVENT_MOUSE_MOTION:
        pointer_ = {e.motion.x, e.motion.y};
        // Sem botao apertado, um gesto em andamento ficou sem soltura (ex.: soltou fora da janela): encerra agora.
        if (gestureActive() && e.motion.state == 0) {
          cancelGestures(pointer_);
          return false;
        }
        if (reorder_.IsValid()) reorderMove(pointer_);
        if (drag_.IsPressed()) drag_.Move(pointer_);
        if (resizing_) pendingResize_ = true;
        if (divider_) pendingDivider_ = true;
        if (!gestureActive()) {
          updateHover();
          return false;
        }
        return true;   // gesto do host em andamento: o movimento nao chega aos paineis
      case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_LEFT) return released({e.button.x, e.button.y});
        return false;
      case SDL_EVENT_WINDOW_FOCUS_LOST:
        cancelGestures(pointer_);
        return false;
      default: return false;
    }
  }

  // Abas da folha dentro da barra da moldura da janela ativa: faixa entre o "?" e a borda direita.
  // Cada aba tem a largura do proprio titulo (tabWidths). Nao cria barra nova. Nullopt se a folha tem uma so janela.
  struct TabCells {
    float x0 = 0.f, x1 = 0.f;
    std::vector<float> w;   // largura de cada aba
    // Posicao X onde comeca a aba i (soma das larguras anteriores).
    [[nodiscard]] float x(std::size_t i) const {
      float v = x0;
      for (std::size_t k = 0; k < i && k < w.size(); ++k) v += w[k];
      return v;
    }
    // Indice da aba sob a coordenada x (presa as pontas).
    [[nodiscard]] std::size_t indexAt(float px) const {
      float v = x0;
      for (std::size_t k = 0; k < w.size(); ++k) {
        v += w[k];
        if (px < v) return k;
      }
      return w.empty() ? 0 : w.size() - 1;
    }
  };
  // Calcula a faixa de abas da folha (limites e largura de cada uma); nullopt se a folha tem so uma janela.
  [[nodiscard]] std::optional<TabCells> tabCells(const SW::DockLeafRect& leaf) const {
    const std::vector<SU::UIHandle> tabs = model_.tabsOf(leaf.leaf);
    if (tabs.size() < 2) return std::nullopt;
    const float right = leaf.bounds.position.x + leaf.bounds.size.x - kCloseReserve;
    const float left = tabsStartX(leaf.bounds);
    std::vector<float> textW;
    textW.reserve(tabs.size());
    for (SU::UIHandle t : tabs) textW.push_back(painter_.measure(titleOf(t), kStripFont));
    TabCells c;
    c.x0 = left;
    c.w = tabWidths(textW, std::max(0.f, right - left));
    c.x1 = c.x(c.w.size());
    return c;
  }

  // Camada 1 do overlay do dock: APENAS as barras de abas das janelas acopladas (docked).
  // Deve ser desenhada DEPOIS das janelas acopladas (pass 0) e ANTES das janelas flutuantes (pass 1),
  // para que nenhuma aba do dock cubra a moldura de uma janela flutuante.
  bool overlayDockedTabs(SDL_Renderer* renderer) {
    view::ShapeList shapes;
    const editor::theme_colors::Colors pal = editor::theme_colors::Active();
    auto col = [](const editor::palette::Rgb& x, float alpha = 1.f) { return view::rgbaF(x.r, x.g, x.b, alpha); };
    const view::Color stripFill = col(pal.headerActive), accent = col(pal.accent), textC = col(pal.text), dimC = col(pal.textDim);
    const editor::palette::Rgb tabOnRgb = editor::palette::mixRgb(pal.surface, pal.text, 0.12f), tabOffRgb = pal.headerInactive;
    for (const SW::DockLeafRect& leaf : model_.leaves()) {
      const std::optional<TabCells> c = tabCells(leaf);
      if (!c) continue;
      const std::vector<SU::UIHandle> tabs = model_.tabsOf(leaf.leaf);
      const float y = leaf.bounds.position.y;
      shapes.rectFilled({leaf.bounds.position.x, y}, {leaf.bounds.position.x + leaf.bounds.size.x - kCloseReserve, y + kHeaderH},
                        stripFill);
      for (const Window& w : windows_) {
        if (!(w.id == leaf.leaf) || !w.grip) continue;
        const SU::Rect g = w.grip();
        if (g.size.x > 0.f) shapes.rectFilled(px(g.position), px({g.position.x + g.size.x, g.position.y + g.size.y}), stripFill);
      }
      const SU::Rect hr = helpRectOf(leaf.bounds);
      const view::Pixel hc{hr.position.x + hr.size.x * 0.5f, hr.position.y + hr.size.y * 0.5f};
      const editor::palette::Rgb hb = editor::window_help_icon::BubbleRgb(hr);   // neutro; destaque so no hover
      shapes.circleFilled(hc, hr.size.x * 0.5f, view::rgbaF(hb.r, hb.g, hb.b, 1.f));
      const SU::Vec2 qo = editor::window_help_icon::GlyphOrigin(hr, *text_.line("?", kStripFont));
      shapes.text({qo.x, qo.y}, "?", kStripFont, textC);
      for (std::size_t i = 0; i < tabs.size(); ++i) {
        const float x = c->x(i);
        const float tw = c->w[i];
        const bool on = tabs[i] == leaf.leaf;
        // Troca de aba: o fundo mistura (OKLab) e o filete do destaque cresce a partir do centro. Aba que ja
        // aparece ativa nao anima (startAtTarget); so a troca.
        const float k = editor::uianim::level(editor::uianim::key(editor::uianim::kDockTab, tabs[i].Pack()), on, true);
        shapes.rectFilled({x, y}, {x + tw - 1.f, y + kHeaderH}, col(editor::uianim::mix(tabOffRgb, tabOnRgb, k)));
        if (k > 0.01f) {
          const float half = (tw - 1.f) * 0.5f * k, mid = x + (tw - 1.f) * 0.5f;
          shapes.rectFilled({mid - half, y + kHeaderH - 2.f}, {mid + half, y + kHeaderH}, accent);
        }
        const float gx = x + kTabPadX, gy = y + (kHeaderH - 12.f) * 0.5f;
        for (int colIdx = 0; colIdx < 2; ++colIdx) {
          for (int row = 0; row < 3; ++row) {
            const float dx = gx + static_cast<float>(colIdx) * 4.f, dy = gy + static_cast<float>(row) * 4.f;
            shapes.rectFilled({dx, dy}, {dx + 2.f, dy + 2.f}, dimC);
          }
        }
        const float midY = y + kHeaderH * 0.5f;
        const float nameX = x + kTabPadX + kTabGripW;
        const float nameW = std::max(0.f, tw - kTabOverhead);
        const std::string name = fitText(titleOf(tabs[i]), nameW, [this](const std::string& t) { return painter_.measure(t, kStripFont); });
        if (!name.empty()) shapes.textMiddle({nameX, midY}, name, kStripFont, textC, false, nameW);
        shapes.textMiddle({x + tw - kTabPadX - kTabX * 0.5f, midY}, "X", kStripFont, dimC, true, kTabX);
      }
    }
    if (shapes.shapes().empty()) return true;
    const std::vector<SR::ClipRectGPU> clips{{0.f, 0.f, winW_, winH_}};
    view::PaintList list;
    list.owner = sui::handleFor(0);
    painter_.append(shapes, 0u, list);
    return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
  }

  // Camada 2 do overlay do dock: guia de encaixe (aba ou divisao lateral/topo/base), contorno da janela arrastada
  // e destaque de redimensionamento. Desenhada por cima de TODAS as janelas (acopladas e flutuantes).
  bool overlayDrag(SDL_Renderer* renderer) {
    view::ShapeList shapes;
    const editor::theme_colors::Colors pal = editor::theme_colors::Active();
    auto col = [](const editor::palette::Rgb& x, float alpha = 1.f) { return view::rgbaF(x.r, x.g, x.b, alpha); };
    if (drag_.IsDragging()) {
      const Drop d = dropAt(pointer_, activeWin_);
      if ((d.tab || d.split) && d.zone.size.x > 0.f && d.zone.size.y > 0.f) {
        shapes.rectFilled(px(d.zone.position), px({d.zone.position.x + d.zone.size.x, d.zone.position.y + d.zone.size.y}),
                          col(pal.accent, 115.f / 255.f));
      }
      const SU::Vec2 a{pointer_.x - grabOffset_.x, pointer_.y - grabOffset_.y};
      shapes.rectFilled(px(a), px({a.x + grabSize_.x, a.y + grabSize_.y}), col(pal.accent, 40.f / 255.f));
    }
    addResizeHighlight(shapes);
    if (shapes.shapes().empty()) return true;
    const std::vector<SR::ClipRectGPU> clips{{0.f, 0.f, winW_, winH_}};
    view::PaintList list;
    list.owner = sui::handleFor(0);
    painter_.append(shapes, 0u, list);
    return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
  }

  // Compatibilidade: desenha as duas camadas em sequencia (usado por testes antigos).
  bool overlay(SDL_Renderer* renderer) {
    return overlayDockedTabs(renderer) && overlayDrag(renderer);
  }

  [[nodiscard]] const dock_layout::Model& model() const { return model_; }

  // Volta ao layout padrao (menu Janela > Restaurar layout). Vale no proximo quadro.
  void resetDefault() {
    model_.clear();
    buildDefault();
  }

  // Salva a organizacao atual (abas, divisoes e tamanhos). False se o arquivo nao pode ser escrito.
  [[nodiscard]] bool save(const std::string& path) const {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << model_.serialize();
    return static_cast<bool>(f);
  }

  // Carrega uma organizacao salva. False se o arquivo nao existe ou nao e valido (o dock fica como estava).
  bool load(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return model_.deserialize(text, [this](SU::UIHandle h) { return isRegistered(h); });
  }

 private:
  // Janela registrada com esse id, ou nullptr.
  Window* find(SU::UIHandle id) {
    for (Window& w : windows_) {
      if (w.id == id) return &w;
    }
    return nullptr;
  }

  // Titulo (ja traduzido) da janela, ou vazio se nao registrada.
  std::string titleOf(SU::UIHandle id) const {
    for (const Window& w : windows_) {
      if (w.id == id) return w.title ? w.title() : std::string{};
    }
    return "";
  }

  // Z-order: a camada do dock fica embaixo; janelas flutuantes ficam por cima dela, e entre elas a tocada por ultimo
  // fica no topo. A busca de grip e de borda segue essa ordem, para pegar a janela que o usuario ve.
  [[nodiscard]] std::vector<Window*> hitOrder() {
    std::vector<Window*> order;
    order.reserve(windows_.size());
    for (Window& w : windows_) order.push_back(&w);
    auto rank = [this](const Window* w) -> std::size_t {
      const auto it = std::find(raised_.begin(), raised_.end(), w->id);
      return it == raised_.end() ? 0 : static_cast<std::size_t>(it - raised_.begin()) + 1;
    };
    std::stable_sort(order.begin(), order.end(), [&](const Window* a, const Window* b) {
      const bool floatA = !model_.contains(a->id), floatB = !model_.contains(b->id);
      if (floatA != floatB) return floatA;   // flutuante fica por cima do dock
      return rank(a) > rank(b);              // entre iguais, a tocada por ultimo primeiro
    });
    return order;
  }

  // Marca a janela como a tocada por ultimo (topo do seu grupo de z-order).
  void raise(SU::UIHandle id) {
    raised_.erase(std::remove(raised_.begin(), raised_.end(), id), raised_.end());
    raised_.push_back(id);
  }

  // Janela desenhada neste quadro (esta no dock como aba ativa, ou flutua). Grip de aba inativa nao e clicavel.
  [[nodiscard]] bool visibleNow(const Window& w) const { return !model_.contains(w.id) || model_.active(w.id); }

  // Ponto dentro do retangulo (borda direita/inferior exclusiva).
  static bool inside(SU::Rect r, SU::Vec2 p) {
    return p.x >= r.position.x && p.x < r.position.x + r.size.x && p.y >= r.position.y && p.y < r.position.y + r.size.y;
  }

  // Alvo do encaixe sob o ponto:
  // - Titulo/barra de abas ou miolo (centro 50%) -> junta como aba (d.tab = true).
  // - Bordas externas (25% esquerda, direita, topo, base) -> divide a folha naquela direcao (d.split = true).
  struct Drop {
    bool overLeaf = false;   // o ponto esta sobre uma janela acoplada (visivel, sem janela solta por cima)
    bool tab = false;        // zona que junta em aba (titulo, barra de abas ou centro)
    bool split = false;      // zona de borda que divide a folha (esquerda, direita, cima, baixo)
    SW::DockSlot splitSlot = SW::DockSlot::Center;
    SU::UIHandle leaf{};     // folha alvo (janela visivel dela)
    SU::Rect zone{};         // zona do encaixe (para o destaque visual durante o arraste)
    SU::UIHandle floatTarget{};  // janela solta cujo titulo recebe o arraste: ela entra no dock e junta a aba
  };
  // Descobre o alvo de encaixe sob o ponteiro durante o arraste (nada se uma janela solta cobre o ponto).
  [[nodiscard]] Drop dropAt(SU::Vec2 p, SU::UIHandle dragged) {
    Drop d;
    if (const std::optional<SU::UIHandle> ft = floatTargetAt(p, dragged)) {
      // Soltar no titulo de uma janela solta: as duas viram abas do mesmo grupo.
      const Window* fw = find(*ft);
      const std::optional<SU::Rect> f = fw ? fw->frame() : std::nullopt;
      if (!f) return d;
      const SU::Rect title{f->position, {f->size.x, std::min(kHeaderH, f->size.y)}};
      if (inside(title, p)) {
        d.tab = true;
        d.leaf = *ft;
        d.floatTarget = *ft;
        d.zone = title;
      }
      return d;
    }
    for (const SW::DockLeafRect& leaf : model_.leaves()) {
      if (!inside(leaf.bounds, p)) continue;
      d.overLeaf = true;
      d.leaf = leaf.leaf;
      const SU::Vec2 s = leaf.bounds.size, o = leaf.bounds.position;
      // Agrupar em abas: soltar na faixa de abas/titulo da janela (ou no titulo de uma janela solta, acima) ou no
      // miolo (centro 50% da folha). As bordas externas (25% de cada lado) dividem a folha pelo lado mais proximo.
      const SU::Rect header{o, {s.x, std::min(kHeaderH, s.y)}};
      if (inside(header, p)) {
        d.tab = true;
        d.zone = header;
      } else if (s.x > 0.f && s.y > 0.f) {
        // Normalizado pelas dimensoes da folha: 0 = borda esquerda/topo, 1 = direita/base.
        const float nx = (p.x - o.x) / s.x;
        const float ny = (p.y - o.y) / s.y;
        if (nx >= 0.25f && nx <= 0.75f && ny >= 0.25f && ny <= 0.75f) {
          d.tab = true;
          d.zone = {{o.x + s.x * 0.25f, o.y + s.y * 0.25f}, {s.x * 0.5f, s.y * 0.5f}};
          break;
        }
        // Bordas externas: escolhe o lado mais proximo.
        const float distLeft = nx;
        const float distRight = 1.f - nx;
        const float distTop = ny;
        const float distBottom = 1.f - ny;
        const float best = std::min({distLeft, distRight, distTop, distBottom});
        d.split = true;
        if (best == distLeft) {
          d.splitSlot = SW::DockSlot::Left;
          d.zone = {o, {s.x * 0.35f, s.y}};
        } else if (best == distRight) {
          d.splitSlot = SW::DockSlot::Right;
          d.zone = {{o.x + s.x * 0.65f, o.y}, {s.x * 0.35f, s.y}};
        } else if (best == distTop) {
          d.splitSlot = SW::DockSlot::Top;
          d.zone = {o, {s.x, s.y * 0.35f}};
        } else {
          d.splitSlot = SW::DockSlot::Bottom;
          d.zone = {{o.x, o.y + s.y * 0.65f}, {s.x, s.y * 0.35f}};
        }
      }
      break;
    }
    return d;
  }

 public:
  // Ha uma janela solta (flutuante, desenhada) sob o ponto? Ela fica por cima do dock: a faixa de abas e as divisorias
  // que estao por baixo dela nao recebem o clique. Sem isto, uma janela solta sobre a faixa de abas nao podia ser
  // arrastada de volta (o clique pegava a aba de baixo) e, sem arraste, nao havia como acopla-la de novo.
  // `except`: janela ignorada (a que esta sendo arrastada nao cobre o proprio alvo).
  [[nodiscard]] bool floatingAt(SU::Vec2 p, SU::UIHandle except = {}) { return floatTargetAt(p, except).has_value(); }

  // Q-208: ordem de empilhamento para o roteador de ponteiro (maior = mais por cima) e moldura da janela desenhada.
  [[nodiscard]] float zRank(SU::UIHandle id) {
    const std::vector<Window*> order = hitOrder();   // topo primeiro
    for (std::size_t i = 0; i < order.size(); ++i)
      if (order[i]->id == id) return static_cast<float>(order.size() - i);
    return 0.f;
  }
  [[nodiscard]] std::optional<SU::Rect> frameOf(SU::UIHandle id) {
    Window* w = find(id);
    return w && w->open() && visibleNow(*w) ? w->frame() : std::nullopt;
  }

  // Janela solta (mais por cima) sob o ponto, ou nada. Usada pelo encaixe: soltar no titulo dela junta as duas em abas.
  [[nodiscard]] std::optional<SU::UIHandle> floatTargetAt(SU::Vec2 p, SU::UIHandle except = {}) {
    for (Window* wp : hitOrder()) {
      const Window& w = *wp;
      if (w.id == except) continue;
      if (!w.open() || !visibleNow(w) || model_.contains(w.id)) continue;
      const std::optional<SU::Rect> f = w.frame();
      if (f && inside(*f, p)) return w.id;
    }
    return std::nullopt;
  }

 private:

  // Clique: faixa de abas troca a aba ativa; grip inicia o gesto de arraste. Devolve true se consumiu o clique.
  bool pressed(SU::Vec2 p) {
    pointer_ = p;
    const bool overFloat = floatingAt(p);
    // Cada aba tem o seu grip: arrastar por ele tira so aquela aba do grupo.
    for (const SW::DockLeafRect& leaf : model_.leaves()) {
      if (overFloat) break;
      const std::vector<SU::UIHandle> tabs = model_.tabsOf(leaf.leaf);
      const std::optional<TabCells> c = tabCells(leaf);
      if (!c) continue;
      for (std::size_t i = 0; i < tabs.size(); ++i) {
        const float x = c->x(i);
        if (!inside(tabGripRect(leaf, x), p)) continue;
        drag_.BeginPress(tabs[i], p, true);
        activeWin_ = tabs[i];
        lastActive_ = tabs[i];
        raise(tabs[i]);
        grabOffset_ = {p.x - leaf.bounds.position.x, p.y - leaf.bounds.position.y};
        grabSize_ = leaf.bounds.size;
        return true;
      }
    }
    for (const SW::DockLeafRect& leaf : model_.leaves()) {
      if (overFloat) break;
      const std::optional<TabCells> c = tabCells(leaf);
      if (!c) continue;
      const SU::Rect strip{{c->x0, leaf.bounds.position.y}, {c->x1 - c->x0, kHeaderH}};
      if (!inside(strip, p)) continue;
      const std::vector<SU::UIHandle> tabs = model_.tabsOf(leaf.leaf);
      const std::size_t index = c->indexAt(p.x);
      const float localX = p.x - c->x(index);
      if (localX >= c->w[index] - kTabPadX - kTabX) {   // X da aba: fecha a janela dela
        for (Window& w : windows_) {
          if (w.id == tabs[index] && w.close) { w.close(); return true; }
        }
      }
      model_.select(tabs[index]);
      lastActive_ = tabs[index];
      raise(tabs[index]);
      reorder_ = tabs[index];   // corpo da aba: se o mouse andar na barra, reordena (ver reorderMove)
      reorderStart_ = p;
      return true;
    }
    // Bordas de janela flutuante (vem antes de tudo que esta embaixo dela), de cima para baixo.
    for (Window* wp : hitOrder()) {
      Window& w = *wp;
      if (!w.open() || !visibleNow(w) || model_.contains(w.id)) continue;
      window_frame::Frame* state = w.frameState ? w.frameState() : nullptr;
      if (state && state->beginResize(p)) {
        resizeMask_ = state->edgeAt(p);
        resizing_ = true;
        resizeWin_ = w.id;
        activeWin_ = w.id;
        lastActive_ = w.id;
        raise(w.id);
        return true;
      }
    }
    // Divisoria entre folhas do dock (nao vale sob uma janela solta).
    if (SW::UIDockNode* d = overFloat ? nullptr : model_.dividerAt(p)) {
      divider_ = d;
      return true;
    }
    for (Window* wp : hitOrder()) {
      Window& w = *wp;
      if (!w.open() || !visibleNow(w)) continue;
      const std::optional<SU::Rect> f = w.frame();
      if (!f || inGroup(w.id) || !inside(w.grip(), p)) continue;   // grip de aba agrupada fica oculto
      drag_.BeginPress(w.id, p, model_.contains(w.id));
      activeWin_ = w.id;
      lastActive_ = w.id;
      raise(w.id);
      grabOffset_ = {p.x - f->position.x, p.y - f->position.y};
      grabSize_ = f->size;
      return true;
    }
    return false;
  }

  // Area do grip de uma aba (a faixa inteira da aba responde ao grip, para ser facil de acertar).
  [[nodiscard]] SU::Rect tabGripRect(const SW::DockLeafRect& leaf, float x) const {
    return {{x, leaf.bounds.position.y}, {kTabGripW, kHeaderH}};
  }

  // A janela esta numa folha com duas ou mais abas: o grip do cabecalho dela nao vale (o da aba vale).
  [[nodiscard]] bool inGroup(SU::UIHandle id) const {
    if (!model_.contains(id)) return false;
    for (const SW::DockLeafRect& leaf : model_.leaves()) {
      const std::vector<SU::UIHandle> tabs = model_.tabsOf(leaf.leaf);
      if (tabs.size() >= 2 && std::find(tabs.begin(), tabs.end(), id) != tabs.end()) return true;
    }
    return false;
  }

  // Solta: o controlador escolhe Dock, Tab ou Float. Float tira a janela do dock e a deixa no ponto de soltura.
  // Devolve true quando havia um arraste (o clique de soltura nao vai para as janelas).
  bool released(SU::Vec2 p) {
    pointer_ = p;
    if (resizing_) {
      if (Window* w = find(resizeWin_)) {
        if (window_frame::Frame* f = w->frameState ? w->frameState() : nullptr) f->pointerUp();
      }
      resizing_ = false;
      pendingResize_ = false;   // o movimento ja acumulado nao pode ser aplicado depois da soltura
      return true;
    }
    if (divider_) {
      divider_ = nullptr;
      pendingDivider_ = false;
      return true;
    }
    if (reorder_.IsValid()) {   // fim do arraste de aba: a ordem ja foi aplicada ao vivo
      reorder_ = {};
      return true;
    }
    if (!drag_.IsPressed()) return false;
    const bool wasDragging = drag_.IsDragging();
    (void)model_.release(drag_, p);   // encerra o gesto; a decisao e do host (dropAt): so titulo/abas/centro juntam
    if (!wasDragging) return false;
    Window* w = find(activeWin_);
    if (!w) return true;
    const SU::Vec2 at{p.x - grabOffset_.x, p.y - grabOffset_.y};
    const Drop d = dropAt(p, w->id);
    // A janela solta que recebeu o arraste entra no dock antes da aba, para o grupo existir.
    if (d.floatTarget.IsValid() && !model_.contains(d.floatTarget)) (void)model_.attach(d.floatTarget, {});
    if (d.tab) {
      const std::vector<SU::UIHandle> mine = model_.tabsOf(d.leaf);
      if (d.leaf == w->id || std::find(mine.begin(), mine.end(), w->id) != mine.end()) return true;   // soltou no proprio grupo
      SW::DockDropResult r;
      r.action = SW::DockAction::Tab;
      r.targetLeaf = d.leaf;
      if (model_.contains(w->id)) model_.remove(w->id);     // sai da folha antiga antes de entrar na nova
      if (!model_.apply(w->id, r)) w->floatAt(at);          // alvo sumiu: a janela fica solta
    } else if (d.split) {
      // Divide a folha alvo na direcao escolhida (Esquerda/Direita/Topo/Base).
      const std::vector<SU::UIHandle> mine = model_.tabsOf(d.leaf);
      if (d.leaf == w->id && mine.size() < 2) return true;  // unica janela da folha: nao divide em si mesma
      SU::UIHandle targetLeaf = d.leaf;
      if (targetLeaf == w->id) {
        // Tirando uma aba do proprio grupo para dividir ao lado: usa outra aba do grupo como ancora.
        for (SU::UIHandle other : mine) {
          if (!(other == w->id)) { targetLeaf = other; break; }
        }
      }
      if (model_.contains(w->id)) model_.remove(w->id);
      SW::DockDropResult r;
      r.action = SW::DockAction::Dock;
      r.targetLeaf = targetLeaf;
      r.slot = d.splitSlot;
      if (!model_.apply(w->id, r)) w->floatAt(at);
    } else {
      if (model_.contains(w->id)) model_.remove(w->id);     // fora de qualquer janela: flutua no ponto
      w->floatAt(at);
    }
    return true;
  }

  bool gestureActive() const { return drag_.IsPressed() || reorder_.IsValid() || resizing_ || divider_ != nullptr; }

  // Arraste de aba dentro da barra: ao cruzar o meio da aba vizinha, troca a ordem na hora.
  // Saiu da faixa do cabecalho (vertical): vira o arraste normal de destacar/re-docar, a partir do ponto do clique.
  void reorderMove(SU::Vec2 p) {
    for (const SW::DockLeafRect& leaf : model_.leaves()) {
      const std::vector<SU::UIHandle> tabs = model_.tabsOf(leaf.leaf);
      const auto at = std::find(tabs.begin(), tabs.end(), reorder_);
      if (at == tabs.end()) continue;
      const bool inBar = p.y >= leaf.bounds.position.y && p.y < leaf.bounds.position.y + kHeaderH;
      if (!inBar) {
        drag_.BeginPress(reorder_, reorderStart_, true);
        activeWin_ = lastActive_ = reorder_;
        grabOffset_ = {reorderStart_.x - leaf.bounds.position.x, reorderStart_.y - leaf.bounds.position.y};
        grabSize_ = leaf.bounds.size;
        reorder_ = {};
        return;
      }
      const std::optional<TabCells> c = tabCells(leaf);
      if (!c) return;
      const std::size_t cur = static_cast<std::size_t>(at - tabs.begin());
      const std::size_t to = c->indexAt(p.x);
      const float mid = c->x(to) + c->w[to] * 0.5f;   // so troca depois do meio da vizinha: evita vai-e-volta
      if ((to > cur && p.x >= mid) || (to < cur && p.x <= mid)) (void)model_.moveTab(reorder_, to);
      return;
    }
    reorder_ = {};   // a aba sumiu (fechada/movida): encerra
  }

  // Aplica no quadro o movimento acumulado: a moldura redimensionada e a divisoria movida.
  void applyPendingGestures() {
    if (pendingResize_) {
      pendingResize_ = false;
      if (Window* w = find(resizeWin_)) {
        if (window_frame::Frame* f = w->frameState ? w->frameState() : nullptr) f->pointerMove(pointer_);
      }
    }
    if (pendingDivider_) {
      pendingDivider_ = false;
      if (divider_) model_.moveDivider(divider_, pointer_);
    }
  }

  // Encerra qualquer gesto de redimensionamento. Solta todas as molduras, para nenhuma continuar seguindo o mouse.
  void endGestures() {
    for (Window& w : windows_) {
      if (window_frame::Frame* f = w.frameState ? w.frameState() : nullptr) f->pointerUp();
    }
    resizing_ = false;
    pendingResize_ = false;
    pendingDivider_ = false;
    divider_ = nullptr;
    reorder_ = {};
  }

  // Gesto interrompido (soltura perdida ou janela sem foco): termina o arraste na posicao atual e solta os gestos.
  void cancelGestures(SU::Vec2 p) {
    pointer_ = p;
    if (drag_.IsPressed()) (void)released(p);
    endGestures();
  }

  // Cursor e destaque sob o mouse, sem gesto: divisoria do dock ou borda de janela flutuante.
  void updateHover() {
    hoverWin_ = {};
    hoverMask_ = 0;
    hoverDivider_ = nullptr;
    resize_hover::CursorShape shape = resize_hover::CursorShape::Arrow;
    if (SW::UIDockNode* d = model_.dividerAt(pointer_)) {
      hoverDivider_ = d;
      shape = resize_hover::DividerCursor(d->splitDirection == SU::LayoutDirection::Row);
    } else {
      for (Window& w : windows_) {
        if (!w.open() || !visibleNow(w) || model_.contains(w.id)) continue;
        window_frame::Frame* f = w.frameState ? w.frameState() : nullptr;
        const int m = f ? f->edgeAt(pointer_) : 0;
        if (m == 0) continue;
        hoverWin_ = w.id;
        hoverMask_ = m;
        shape = resize_hover::EdgeCursor(m);
        break;
      }
    }
    setCursor(shape);
  }

  // Troca o cursor do SDL so quando a forma muda (cache dos cursores de sistema).
  void setCursor(resize_hover::CursorShape shape) {
    if (shape == cursor_) return;
    cursor_ = shape;
    static SDL_Cursor* cache[5] = {};
    const auto i = static_cast<std::size_t>(shape);
    static constexpr SDL_SystemCursor kSys[5] = {SDL_SYSTEM_CURSOR_DEFAULT, SDL_SYSTEM_CURSOR_EW_RESIZE, SDL_SYSTEM_CURSOR_NS_RESIZE,
                                                 SDL_SYSTEM_CURSOR_NWSE_RESIZE, SDL_SYSTEM_CURSOR_NESW_RESIZE};
    if (!cache[i]) cache[i] = SDL_CreateSystemCursor(kSys[i]);
    if (cache[i]) SDL_SetCursor(cache[i]);
  }

  // Destaque: a borda sob o mouse (ou a que esta sendo redimensionada) e a divisoria sob o mouse (ou a movida)
  // ficam com uma faixa mais grossa e brilhante.
  void addResizeHighlight(view::ShapeList& shapes) {
    const editor::theme_colors::Colors pal = editor::theme_colors::Active();
    const editor::palette::Rgb hi = editor::palette::mixRgb(pal.accent, pal.text, 0.3f);
    const view::Color bright = view::rgbaF(hi.r, hi.g, hi.b, 235.f / 255.f);
    if (resizing_) {
      if (Window* w = find(resizeWin_)) {
        if (const std::optional<SU::Rect> f = w->frame()) {
          const resize_hover::Highlight h = resize_hover::EdgeHighlight(*f, resizeMask_, kEdgeHighlightW);
          for (std::size_t i = 0; i < h.count; ++i) shapes.rectFilled(px(h.rects[i].position), px({h.rects[i].position.x + h.rects[i].size.x, h.rects[i].position.y + h.rects[i].size.y}), bright);
        }
      }
    } else if (hoverMask_ != 0 && !gestureActive()) {
      if (Window* w = find(hoverWin_)) {
        if (const std::optional<SU::Rect> f = w->frame()) {
          const resize_hover::Highlight h = resize_hover::EdgeHighlight(*f, hoverMask_, kEdgeHighlightW);
          for (std::size_t i = 0; i < h.count; ++i) shapes.rectFilled(px(h.rects[i].position), px({h.rects[i].position.x + h.rects[i].size.x, h.rects[i].position.y + h.rects[i].size.y}), bright);
        }
      }
    }
    SW::UIDockNode* d = divider_ ? divider_ : (gestureActive() ? nullptr : hoverDivider_);
    if (d && d->isSplit) {
      const bool row = d->splitDirection == SU::LayoutDirection::Row;
      const float r = std::clamp(d->splitRatio, 0.05f, 0.95f);
      const float at = row ? d->bounds.position.x + d->bounds.size.x * r : d->bounds.position.y + d->bounds.size.y * r;
      const SU::Rect hl = resize_hover::DividerHighlight(d->bounds, row, at, kEdgeHighlightW);
      shapes.rectFilled(px(hl.position), px({hl.position.x + hl.size.x, hl.position.y + hl.size.y}), bright);
    }
  }

  // Primeiro quadro com a Scene aberta: ela fica no dock e como aba ativa do grupo dela. Vale tanto para o layout padrao
  // quanto para um layout salvo (so a aba ativa muda; posicoes, divisoes e tamanhos salvos ficam como estao).
  // Uma vez so: depois disso a escolha de aba e do usuario.
  void selectSceneAtStartup() {
    if (!sceneStartupPending_) return;
    const SU::UIHandle scene = idOf(Kind::Scene);
    bool open = false;
    for (const Window& w : windows_) {
      if (w.id == scene && w.open()) open = true;
    }
    if (!open) return;   // Scene fechada: nada a fazer (e tenta de novo se ela abrir no primeiro quadro)
    sceneStartupPending_ = false;
    if (!model_.contains(scene)) (void)model_.attach(scene, lastActive_);   // layout salvo sem a Scene: entra num grupo
    (void)model_.select(scene);
  }

  // Layout padrao: Hierarquia (em cima) e Scenes (embaixo) a esquerda; Scene e Game em abas no centro, em cima;
  // Console, Profiler e Assets em abas embaixo do centro; Inspector (em cima) e Settings (embaixo) a direita.
  // So entram as janelas registradas e abertas. Sem Scene aberta, o dock fica vazio e as janelas flutuam.
  void buildDefault() {
    auto has = [&](Kind k) {
      for (const Window& w : windows_) {
        if (w.id == idOf(k) && w.open()) return true;
      }
      return false;
    };
    if (!has(Kind::Scene)) return;
    model_.place(idOf(Kind::Scene));
    model_.setArea(area_);
    if (has(Kind::Inspector)) {
      model_.split(idOf(Kind::Scene), SW::DockSlot::Right, dock_layout::kSideRatio, idOf(Kind::Inspector));
      if (has(Kind::Settings)) model_.split(idOf(Kind::Inspector), SW::DockSlot::Bottom, 0.5f, idOf(Kind::Settings));
    }
    if (has(Kind::Hierarchy)) {
      model_.split(idOf(Kind::Scene), SW::DockSlot::Left, dock_layout::kSideRatio, idOf(Kind::Hierarchy));
      if (has(Kind::Scenes)) model_.split(idOf(Kind::Hierarchy), SW::DockSlot::Bottom, 0.5f, idOf(Kind::Scenes));
    }
    if (has(Kind::Console)) model_.split(idOf(Kind::Scene), SW::DockSlot::Bottom, dock_layout::kBottomRatio, idOf(Kind::Console));
    tabInto(Kind::Scene, Kind::Game, has);
    tabInto(Kind::Scene, Kind::Coding, has);
    tabInto(Kind::Scene, Kind::MeshEditor, has);     // Mesh Editor e Sprite Editor abrem como abas de Scene (padrao do dono)
    tabInto(Kind::Scene, Kind::SpriteEditor, has);
    tabInto(Kind::Console, Kind::Profiler, has);
    tabInto(Kind::Console, Kind::Assets, has);
    // A ultima aba adicionada fica ativa; o padrao abre Scene e Console (a primeira de cada grupo).
    if (has(Kind::Scene)) model_.select(idOf(Kind::Scene));
    if (has(Kind::Console)) model_.select(idOf(Kind::Console));
    model_.setArea(area_);
  }

  // Poe a janela `w` como aba da folha de `target` (o mesmo que soltar no centro da folha).
  template <class Has>
  void tabInto(Kind target, Kind w, Has& has) {
    if (!has(w) || !has(target)) return;
    SW::DockDropResult drop;
    drop.action = SW::DockAction::Tab;
    drop.targetLeaf = idOf(target);
    model_.apply(idOf(w), drop);
  }

  // Esse id pertence a uma janela registrada? (usado ao restaurar um layout salvo).
  bool isRegistered(SU::UIHandle id) const {
    for (const Window& w : windows_) {
      if (w.id == id) return true;
    }
    return false;
  }

  dock_layout::Model model_;
  SW::DockDragController drag_{};
  SU::UIHandle activeWin_{};
  SU::UIHandle reorder_{};      // aba sendo reordenada na barra (invalida = sem gesto)
  SU::Vec2 reorderStart_{};     // onde o clique comecou: ancora do arraste se virar destacar
  bool sceneStartupPending_ = true;   // a Scene ainda nao foi selecionada no inicio (selectSceneAtStartup)
  SU::UIHandle lastActive_{};   // ultimo grupo tocado: janela nova entra nele
  std::vector<SU::UIHandle> raised_;   // ordem de ativacao (o fim e a janela tocada por ultimo)
  SU::UIHandle resizeWin_{};    // janela flutuante sendo redimensionada pela borda
  int resizeMask_ = 0;          // bordas que o redimensionamento em curso move (mascara de Frame::edgeAt)
  bool resizing_ = false;
  bool pendingResize_ = false;  // o ponteiro andou: a moldura e atualizada uma vez no proximo quadro
  bool pendingDivider_ = false;
  SW::UIDockNode* divider_ = nullptr;   // divisoria entre folhas sendo arrastada
  SU::UIHandle hoverWin_{};     // janela cuja borda esta sob o mouse (sem gesto)
  int hoverMask_ = 0;
  SW::UIDockNode* hoverDivider_ = nullptr;   // divisoria sob o mouse (sem gesto)
  resize_hover::CursorShape cursor_ = resize_hover::CursorShape::Arrow;
  SU::Vec2 grabOffset_{};
  SU::Vec2 grabSize_{};
  SU::Vec2 pointer_{};
  SU::Rect area_{};
  float winW_ = 0.f, winH_ = 0.f;
  std::vector<Window> windows_;
  const sui::TextAtlasSet& text_;
  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

}  // namespace editor::dock_host
