#pragma once

// Janela Jogo em SpriteUI (tambem o modo --player, sem barra). A moldura e a SpriteUI, como na Scene. Cada camera
// principal vira uma celula: a imagem sai pelo elemento Image da biblioteca (Conter no letterbox, Preencher ou
// Esticar), e por cima vao as particulas, a grade e a UI do jogo. Os retangulos das celulas vem do
// game_view_model.hpp; o Editor monta as formas de cada celula e passa em Values. O painel desenha, trata os cliques
// dos botoes da UI (so no Play) e a barra de Play. Nao grava nada: os pedidos voltam em Requests.
//
// Exemplo: a UI "Vida" do jogo e um retangulo vermelho no canto de cima. Durante o Play, um clique nele devolve a
// acao "vida.cura" em Requests, e o Editor faz o mesmo que fazia antes. Com a janela em letterbox (16:9 numa area
// 4:3), a imagem fica no meio e as faixas pretas sao da janela, nao da imagem.
//
// Como funciona:
//   draw:        desenha o fundo, cada celula (imagem, sobreposicao) e a barra (se nao e o modo --player).
//   handleEvent: guarda o mouse e os cliques para o proximo draw (sem consumir nada).
//   touch:       o mesmo para os dedos, cada um com o seu numero (quem aperta o que: game_pointers.hpp).

#include "button_bar.hpp"
#include "game_fullscreen.hpp"
#include "game_pointers.hpp"
#include "window_palette.hpp"
#include "theme_colors.hpp"
#include "game_view_model.hpp"
#include "i18n.hpp"
#include "scene_view_model.hpp"
#include "spriteui_host.hpp"
#include "sui_panel.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"
#include "window_frame.hpp"
#include "window_help_icon.hpp"

#include "SpriteUi/Elements/Image.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"

#include "tool/debug/debug.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace editor::game_view_panel {

namespace gm = editor::game_view_model;
namespace vm = editor::scene_view_model;
namespace view = editor::view;
namespace SU = ToolEngine::SpriteUi;
namespace ST = ToolEngine::SpriteUi::Text;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace Elm = ToolEngine::SpriteUi::Elements;

inline constexpr float kToolbarH = 30.f;
inline constexpr float kPad = sui::kPanelPadding;
inline constexpr float kFont = 12.f;
inline constexpr float kTitleFont = editor::ui_type::kTitle;   // titulo da janela (negrito por duas passadas)
inline constexpr std::uint32_t kFirstCellSlot = 1;   // slot 0 e da Scene (SpriteUiSdlRenderer::setView)
inline view::Color kPanelFill = view::Rgba(14, 19, 28, 250);
inline view::Color kButtonFill = view::Rgba(33, 41, 54);
inline view::Color kButtonOn = view::Rgba(51, 92, 133);
inline view::Color kText = view::Rgba(233, 234, 238);
inline view::Color kOnText = view::Rgba(150, 190, 255);
inline view::Color kTextDim = view::Rgba(143, 144, 153);
inline view::Color kAccent = view::Rgba(64, 102, 178);
// Cores da paleta em uso (theme_colors.hpp), refeitas no inicio de draw(): trocar o tema repinta a janela.
// kHighlight (amarelo de selecao) e as cores dos eixos do gizmo ficam fixos: sao identidade, nao tema.
inline void refreshPalette() {
  const editor::theme_colors::Colors t = editor::theme_colors::Active();
  auto c = [](const editor::palette::Rgb& x) { return view::rgbaF(x.r, x.g, x.b, x.a); };
  kPanelFill = c(editor::theme_colors::WithAlpha(t.panel, 250.f / 255.f));
  kButtonFill = c(t.btn);
  kButtonOn = c(t.toggleOn);
  kText = c(t.text);
  kOnText = c(t.toggleOnText);
  kTextDim = c(t.textDim);
  kAccent = c(t.accent);
}

// Botao da UI do jogo: retangulo na janela e a acao que ele dispara.
struct UiHit {
  vm::Pixel a{}, b{};
  std::string action;
  game_pointers::Pad pad = game_pointers::Pad::None;
};

// Uma camera principal: retangulo da celula, textura, modo de ajuste e as formas e botoes dela.
struct Cell {
  gm::Rect box{};
  gm::Rect image{};         // onde a imagem aparece, sem as faixas pretas (area da UI e dos toques)
  sui::ViewImage texture;   // imagem da camera (vazia: erro); SDL_Texture ou textura do Diligent
  float texW = 1.f, texH = 1.f;
  Elm::ImageFit fit = Elm::ImageFit::Stretch;
  view::ShapeList overlay;
  std::vector<UiHit> hits;
};

// Dados do quadro que o host passa ao painel (nada e guardado entre quadros).
struct Values {
  bool shown = false;
  bool player = false;      // --player: janela cheia, sem barra
  bool playing = false, paused = false;
  std::string cameraLabel;  // texto pronto da barra ("Principal cameras: 2 (vertical split)")
  std::string shapeLabel;   // formato da tela ("9:16"); o botao passa ao proximo
  std::string message;      // sem camera principal: aviso no centro
  std::vector<Cell> cells;
};

// Pedidos que o painel devolve ao host (Play/Pause/Step, acoes da UI do jogo, fechar, ajuda).
struct Requests {
  bool playToggle = false, pauseToggle = false, stepOnce = false, nextShape = false;
  game_pointers::Out screen;              // cliques nos botoes da UI do jogo e toques (so durante o Play)
  std::vector<std::string> heldActions;   // botoes da UI do jogo segurados agora (so durante o Play)
  std::vector<game_pointers::PadHold> pads;   // alavancas e direcionais segurados agora (idem)
  bool close = false, help = false;     // X e "?" da moldura (o host fecha ou abre a Help)
};

// Janela Game: moldura SpriteUI, barra Play/Pause/Step e uma celula por camera principal. Eventos de mouse entram numa fila e sao processados no draw, com os retangulos atuais.
class GamePanel {
public:
  GamePanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : text_{text}, painter_{text}, sdl_{sdl} {
    // Mesmas cores da moldura do Console e da Scene (window_frame.hpp).
  }
  GamePanel(const GamePanel&) = delete;
  GamePanel& operator=(const GamePanel&) = delete;

  // Eventos do SDL. A moldura (X, "?", minimizar, grip) e tratada aqui; o resto vai para a fila do jogo.
  // Devolve true quando o evento foi da moldura.
  // O SDL cria um mouse a partir do primeiro dedo: ele vale para a moldura e para saber onde o ponteiro esta, mas o
  // corpo ja recebe o dedo por touch(), e um toque nao pode contar duas vezes.
  bool handleEvent(const SDL_Event& e) {
    switch (e.type) {
      case SDL_EVENT_MOUSE_MOTION:
        if (e.motion.which == SDL_TOUCH_MOUSEID) mouse_ = {e.motion.x, e.motion.y};
        else queue_.push_back({In::Kind::Move, 0, e.motion.x, e.motion.y});
        break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button == SDL_BUTTON_LEFT) {
          if (!bare_ && frameDown(e.button.x, e.button.y)) return true;   // sem moldura, o lugar antigo dela e do jogo
          if (e.button.which != SDL_TOUCH_MOUSEID) queue_.push_back({In::Kind::Down, 0, e.button.x, e.button.y});
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_LEFT && e.button.which != SDL_TOUCH_MOUSEID) queue_.push_back({In::Kind::Up, 0, e.button.x, e.button.y});
        break;
      default: break;
    }
    return false;
  }

  // Um dedo na janela, em pixels. O chamador so entrega o comeco se o jogo e o que esta por cima no ponto.
  void touch(const game_pointers::Event& e) { queue_.push_back(e); }
  // Solta tudo sem clicar (a janela perdeu o foco).
  void cancelPointers() { cancel_ = true; }
  [[nodiscard]] bool containsPoint(float x, float y) const { return visible_ && rect_.contains(x, y); }

  // Area dada pelo dock (folha, sem a faixa de abas). nullopt: a janela flutua na posicao em que estava.
  void setDock(std::optional<ToolEngine::SpriteUi::Rect> dock) { dock_ = dock; }
  [[nodiscard]] bool docked() const { return frame_.docked(); }
  [[nodiscard]] ToolEngine::SpriteUi::Rect frameRect() const { return frame_.rect(); }
  [[nodiscard]] ToolEngine::SpriteUi::Rect gripRect() const { return frame_.gripRect(); }
  window_frame::Frame* frameState() { return &frame_; }
  [[nodiscard]] window_frame::Frame& frame() { return frame_; }
  [[nodiscard]] const window_frame::Frame& frame() const { return frame_; }
  // Sai do dock na posicao `at` (flutuante). A janela segue o ponteiro depois disso.
  void floatAt(ToolEngine::SpriteUi::Vec2 at) {
    dock_.reset();
    frame_.undock(at);
  }

  // Monta a moldura na janela (winW x winH) e devolve o corpo (abaixo do cabecalho, com a barra). Minimizada,
  // o corpo some (area vazia). O modo --player nao usa isto: o chamador passa a janela inteira com setBody.
  sui::Box prepare(float winW, float winH) {
    bare_ = false;
    frame_.placeIn(winW, winH, dock_, std::max(320.f, winW * 0.6f), std::max(240.f, winH * 0.6f));
    const ToolEngine::SpriteUi::Rect c = frame_.content();
    rect_ = frame_.minimized() ? sui::Box{} : sui::Box{c.position.x, c.position.y, c.size.x, c.size.y};
    return rect_;
  }
  void setBody(sui::Box body) {
    rect_ = body;
    bare_ = true;
  }
  void setBody(sui::Box body, SDL_Window* win) { setBody(applyWindowSafeArea(win, body)); }

  // Margens de area segura (notch e barras de gestos no Android) sobre o retangulo do jogo.
  struct SafeAreaInsets {
    float left = 0.f, top = 0.f, right = 0.f, bottom = 0.f;
  };
  static sui::Box applySafeAreaInsets(sui::Box body, SafeAreaInsets in) {
    const float l = std::max(0.f, in.left), t = std::max(0.f, in.top);
    const float r = std::max(0.f, in.right), b = std::max(0.f, in.bottom);
    return {body.x + l, body.y + t, std::max(0.f, body.w - l - r), std::max(0.f, body.h - t - b)};
  }
  static sui::Box applyWindowSafeArea(SDL_Window* win, sui::Box body) {
#if defined(__ANDROID__) || defined(TOOL_TARGET_ANDROID)
    if (!win) return body;
    int w = 0, h = 0;
    SDL_Rect safe{};
    if (!SDL_GetWindowSize(win, &w, &h) || w <= 0 || h <= 0 || !SDL_GetWindowSafeArea(win, &safe)) return body;
    const SafeAreaInsets in{
        static_cast<float>(safe.x),
        static_cast<float>(safe.y),
        static_cast<float>(w - (safe.x + safe.w)),
        static_cast<float>(h - (safe.y + safe.h)),
    };
    return applySafeAreaInsets(body, in);
#else
    (void)win;
    return body;
#endif
  }
  [[nodiscard]] bool hovered() const { return visible_ && rect_.contains(mouse_.x, mouse_.y); }   // ponteiro sobre o painel (foco do RT)

  // Desenha a moldura (fora do --player) e o corpo na area `rect_`. Os cliques de UI saem em `out`.
  bool draw(SDL_Renderer* renderer, const Values& v, Requests& out) {
    refreshPalette();
    out.close = closeRequested_;
    out.help = helpRequested_;
    closeRequested_ = helpRequested_ = false;
    visible_ = v.shown;
    if (!visible_) {
      queue_.clear();
      pointers_.cancelAll(out.screen);
      frame_.reset();
      return true;
    }
    for (const In& ev : queue_) process(ev, v, out);
    queue_.clear();
    if (std::exchange(cancel_, false)) pointers_.cancelAll(out.screen);
    out.heldActions = pointers_.held(v.cells);
    out.pads = pointers_.pads(v.cells);
    if (!v.playing) {   // fora do Play o botao so muda de cor
      out.screen = {};
      out.heldActions.clear();
      out.pads.clear();
    }

    const sui::Box rect = rect_;
    const bool framed = !v.player && frame_.placed();
    const sui::Box bar{rect.x, rect.y, rect.w, v.player ? 0.f : kToolbarH};
    std::vector<SR::ClipRectGPU> clips = clipsFor(rect, v);
    if (framed) {   // o clip 0 cobre a moldura inteira: o cabecalho tambem aparece
      const ToolEngine::SpriteUi::Rect f = frame_.rect();
      clips[0] = {f.position.x, f.position.y, f.position.x + f.size.x, f.position.y + f.size.y};
    }
    view::PaintList list;
    list.owner = sui::handleFor(0);
    list.clips = &clips;
    if (framed) {
      ToolEngine::SpriteUi::Widgets::WindowFrameState st;
      st.active = true;
      st.dragging = frame_.dragging();
      st.docked = frame_.docked();
      frameColors_ = editor::window_palette::Standard();
      auto frameItems = ToolEngine::SpriteUi::Widgets::BuildWindowFrameItems(list.owner, frame_.rect(), frame_.metrics(), st, frameColors_, -2.f, list.paint);
      list.paint += frameItems.size() + 1;
      list.items.insert(list.items.end(), frameItems.begin(), frameItems.end());
    }
    sui::Canvas::appendBody(list.items, rect.x, rect.y, rect.w, rect.h, view::premultiplied(kPanelFill), 0.f, list.owner, 0u, list.paint);
    for (std::size_t i = 0; i < v.cells.size(); ++i) {
      const Cell& c = v.cells[i];
      const auto clip = static_cast<std::uint32_t>(i + 1);
      sdl_.setView(static_cast<std::uint32_t>(kFirstCellSlot + i), c.texture);
      appendCellImage(c, i, clip, list);
      painter_.append(c.overlay, clip, list);
    }
    view::ShapeList chrome;
    buttons_.clear();   // sem barra, nenhum botao antigo continua clicavel
    if (!v.player) buildToolbar(v, bar, chrome);
    else if (gameFullscreen().barVisible()) buildFullscreenBar(v, rect, chrome);
    if (v.cells.empty() && !v.message.empty()) {
      chrome.text({rect.x + rect.w * 0.5f, rect.y + rect.h * 0.5f - 8.f}, v.message, kFont, kTextDim, true, rect.w - 24.f);
    }
    if (framed) buildHeader(chrome);
    painter_.append(chrome, 0u, list);
    return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
  }

  // Botao de UI sob o mouse (ou -1) e botoes apertados na celula `cell`. Para pintar o estado do botao.
  [[nodiscard]] int hoverHit(std::size_t cell) const { return cell == hoverCell_ ? hoverIndex_ : -1; }
  [[nodiscard]] std::vector<int> pressedHits(std::size_t cell) const { return pointers_.pressedIn(cell); }

private:
  using In = game_pointers::Event;   // mouse ou dedo, com a posicao em pixels

  // Trata um evento da fila: o movimento do mouse atualiza o hover; apertar aciona a barra ou a UI do jogo.
  void process(const In& ev, const Values& v, Requests& out) {
    const vm::Pixel p{ev.x, ev.y};
    if (ev.id == game_pointers::kMouse) {
      mouse_ = p;
      if (ev.kind == In::Kind::Move) updateHover(v, p);
    }
    if (ev.kind == In::Kind::Down && buttonAt(p, out)) return;
    pointers_.handle(ev, v.cells, out.screen);
  }

  // Botoes da barra. Devolve true se o clique foi num deles.
  bool buttonAt(vm::Pixel p, Requests& out) {
    for (const Button& b : buttons_) {
      if (!b.box.contains(p.x, p.y)) continue;
      switch (b.id) {
        case Btn::PlayStop: out.playToggle = true; break;
        case Btn::Pause: out.pauseToggle = true; break;
        case Btn::Step: out.stepOnce = true; break;
        case Btn::Shape: out.nextShape = true; break;
        case Btn::Full: gameFullscreen().toggle(); break;
        case Btn::ExitFull: gameFullscreen().requestExit(); break;
      }
      return true;
    }
    // O fundo da barra da tela cheia tambem segura o clique: nao chega ao botao do jogo por baixo.
    return bare_ && gameFullscreen().barVisible() && p.y < rect_.y + kToolbarH;
  }

  // Atualiza qual elemento da UI do jogo esta sob o mouse. Vale tambem fora do Play (cor de hover do botao).
  void updateHover(const Values& v, vm::Pixel p) {
    hoverCell_ = static_cast<std::size_t>(-1);
    hoverIndex_ = -1;
    if (const auto hit = game_pointers::hitAt(v.cells, p.x, p.y)) {
      hoverCell_ = hit->cell;
      hoverIndex_ = static_cast<int>(hit->index);
    }
  }

  // Clip 0 = janela; clip i+1 = celula i (cada imagem e cada overlay fica dentro da propria celula).
  static std::vector<SR::ClipRectGPU> clipsFor(const sui::Box& rect, const Values& v) {
    std::vector<SR::ClipRectGPU> clips{{rect.x, rect.y, rect.x + rect.w, rect.y + rect.h}};
    for (const Cell& c : v.cells) clips.push_back({c.box.x, c.box.y, c.box.x + c.box.w, c.box.y + c.box.h});
    return clips;
  }

  // Imagem da celula: Conter (letterbox), Preencher ou Esticar, pelo elemento Image da biblioteca.
  void appendCellImage(const Cell& c, std::size_t index, std::uint32_t clip, view::PaintList& list) const {
    if (c.box.w < 1.f || c.box.h < 1.f) return;
    Elm::ImageSource src;
    src.textureSlice = sui::kViewSliceBase + kFirstCellSlot + static_cast<std::uint32_t>(index);
    src.textureSize = {c.texW, c.texH};
    src.loaded = static_cast<bool>(c.texture);
    src.fit = c.fit;
    const SU::Rect content{{c.box.x, c.box.y}, {c.box.w, c.box.h}};
    const std::vector<SR::UIRenderItem> built =
        Elm::BuildImageSourceItems(list.owner, content, src, {1.f, 1.f, 1.f, 1.f}, Elm::ImageStyle{}, clip, 0.f, list.paint);
    list.paint += built.size() + 1;
    list.items.insert(list.items.end(), built.begin(), built.end());
  }

  // Barra: Play/Stop, Pause/Resume, Step (com o jogo pausado) e o texto das cameras.
  enum class Btn : std::uint8_t { PlayStop, Pause, Step, Shape, Full, ExitFull };
  // Botao da barra: caixa na tela e qual acao ele dispara.
  struct Button {
    sui::Box box;
    Btn id;
  };

  // Clique na moldura: X e "?" viram pedidos do proximo draw; o grip inicia o arraste. True: foi da moldura.
  bool frameDown(float x, float y) {
    const window_frame::Event ev = frame_.buttonAt({x, y});
    if (ev == window_frame::Event::Close) closeRequested_ = true;
    if (ev == window_frame::Event::Help) helpRequested_ = true;
    return ev != window_frame::Event::None;
  }

  // Titulo em negrito (duas passadas), circulo do "?" e grip (2 colunas x 3 pontos).
  void buildHeader(view::ShapeList& out) {
    const ToolEngine::SpriteUi::Rect head = frame_.header();
    const ToolEngine::SpriteUi::Rect grip = frame_.gripRect();
    const ToolEngine::SpriteUi::Rect help = frame_.helpRect();
    const editor::scene_view_model::Pixel hc{help.position.x + help.size.x * 0.5f, help.position.y + help.size.y * 0.5f};
    const editor::palette::Rgb hb = editor::window_help_icon::BubbleRgb(help);
    out.circleFilled(hc, help.size.x * 0.5f, view::rgbaF(hb.r, hb.g, hb.b, 1.f));
    const SU::Vec2 qo = editor::window_help_icon::GlyphOrigin(help, *text_.line("?", kFont));
    out.text({qo.x, qo.y}, "?", kFont, kText);
    const float tx = frame_.titleTextX();
    const float ty = head.position.y + (head.size.y - kTitleFont) * 0.5f;
    out.text({tx, ty}, editor::T("Game"), kTitleFont, kText);
    out.text({tx + 0.7f, ty}, editor::T("Game"), kTitleFont, kText);
    const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
    for (int c = 0; c < 2; ++c) {
      for (int r = 0; r < 3; ++r) {
        const editor::scene_view_model::Pixel a{cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r)};
        out.rectFilled(a, {a.x + 2.f, a.y + 2.f}, kTextDim);
      }
    }
  }

  // Monta a barra: Play/Stop, Pause/Resume (so jogando), Step (so pausado) e o texto das cameras.
  void buildToolbar(const Values& v, const sui::Box& bar, view::ShapeList& out) {
    using I = tool_icons::Icon;
    button_bar::Row row;
    row.icon(id(Btn::PlayStop), v.playing ? I::Stop : I::Play, v.playing ? T("Stop") : T("Play"), v.playing);
    if (v.playing) addPause(row, v);
    if (v.playing && v.paused) row.icon(id(Btn::Step), I::Step, T("Step"));
    row.icon(id(Btn::Full), I::Fullscreen, T("Full screen"), gameFullscreen().armed() || gameFullscreen().on());
    row.group().text(id(Btn::Shape), v.shapeLabel);
    const float x = drawRow(out, bar, row) + 12.f;
    out.text({x, bar.y + (bar.h - kFont) * 0.5f}, v.cameraLabel, kFont, kTextDim, false, std::max(1.f, bar.x + bar.w - kPad - x));
  }

  // Barra da tela cheia, por cima do jogo: so Pausar e Sair.
  void buildFullscreenBar(const Values& v, const sui::Box& rect, view::ShapeList& out) {
    out.rectFilled({rect.x, rect.y}, {rect.x + rect.w, rect.y + kToolbarH}, kPanelFill);
    button_bar::Row row;
    addPause(row, v);
    row.text(id(Btn::ExitFull), T("Exit full screen")).icon = static_cast<int>(tool_icons::Icon::Close);
    drawRow(out, {rect.x, rect.y, rect.w, kToolbarH}, row);
  }

  static int id(Btn b) { return static_cast<int>(b); }
  static void addPause(button_bar::Row& row, const Values& v) {
    row.icon(id(Btn::Pause), v.paused ? tool_icons::Icon::Play : tool_icons::Icon::Pause, v.paused ? T("Resume") : T("Pause"), v.paused);
  }

  // Desenha a fila, guarda as caixas para o clique e devolve onde o ultimo botao termina.
  float drawRow(view::ShapeList& out, const sui::Box& bar, const button_bar::Row& row) {
    const sui::Box in{bar.x + kPad, bar.y, bar.w - 2.f * kPad, bar.h};
    for (const button_bar::Placed& p : button_bar::draw(out, painter_, in, row, {kButtonFill, kButtonOn, kText, kOnText, kTextDim, kAccent}, {uianim::kGameBtn, mouse_.x, mouse_.y}))
      buttons_.push_back({p.box, static_cast<Btn>(p.id)});
    return buttons_.back().box.x + buttons_.back().box.w;
  }

  sui::Box rect_{};
  bool visible_ = false;
  bool bare_ = false;   // corpo na janela inteira (jogo exportado ou tela cheia)
  window_frame::Frame frame_;
  ToolEngine::SpriteUi::Widgets::WindowFrameColors frameColors_{};
  std::optional<ToolEngine::SpriteUi::Rect> dock_;
  bool closeRequested_ = false;
  bool helpRequested_ = false;
  std::vector<In> queue_;
  vm::Pixel mouse_{};
  game_pointers::Pointers pointers_;   // botoes e toques em andamento, um dono por ponteiro
  bool cancel_ = false;
  std::size_t hoverCell_ = static_cast<std::size_t>(-1);
  int hoverIndex_ = -1;
  std::vector<Button> buttons_;

  const sui::TextAtlasSet& text_;
  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

}  // namespace editor::game_view_panel

namespace editor {

// --- Tela cheia: a ligacao com a SDL (o estado esta em game_fullscreen.hpp) ---
inline FullscreenWindow sdlFullscreenWindow(SDL_Window* w) {
  return {[w](bool on) {
            if (!SDL_SetWindowFullscreen(w, on)) return false;
            SDL_SyncWindow(w);   // a troca e assincrona: o estado e o tamanho so valem depois
            return true;
          },
          [w] { return (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN) != 0; },
          [w](int& width, int& height, bool& maximized) {
            SDL_GetWindowSize(w, &width, &height);
            maximized = (SDL_GetWindowFlags(w) & SDL_WINDOW_MAXIMIZED) != 0;
          },
          [w](int width, int height) { SDL_SetWindowSize(w, width, height); }};
}

// Uma vez por quadro, depois do tick e antes das vistas. Ed: o Editor (template para nao puxar editor_state.hpp).
template <class Ed>
inline void stepFullscreen(Ed& ed, SDL_Window* w) {
  GameFullscreen& fs = gameFullscreen();
  static std::size_t errorsSeen = 0;
  const std::size_t errors = tool::debug().count(tool::Severity::Error);
  bool scriptError = false;
  if (fs.on() && errors > errorsSeen) {   // erro novo de script (TOOL-S... ou TOOL-C...) sai da tela cheia
    const auto history = tool::debug().history();
    std::size_t left = errors - errorsSeen;
    for (auto it = history.rbegin(); it != history.rend() && left > 0; ++it) {
      if (it->severity != tool::Severity::Error) continue;
      --left;
      scriptError = scriptError || it->code.starts_with("TOOL-S") || it->code.starts_with("TOOL-C");
    }
  }
  errorsSeen = errors;
  if (fs.state() == GameFullscreen::State::Off) return;
  float mx = 0.f, my = -1.f;
  if (SDL_GetMouseFocus() == w) SDL_GetMouseState(&mx, &my);
  const bool wasOn = fs.on();
  const FullscreenAction action = fs.update(sdlFullscreenWindow(w), {ed.playing, ed.sceneLoads, scriptError, my, static_cast<double>(SDL_GetTicksNS()) * 1e-9});
  if (action == FullscreenAction::Failed) {
    ed.statusLine = std::string(T("Full screen failed: ")) + SDL_GetError();
    tool::debug().report("TOOL-E014", tool::Severity::Error, ed.statusLine);
  }
  if (fs.on() && !wasOn) SDL_StopTextInput(w);   // um campo do editor em foco nao pode engolir o teclado do jogo
  if (fs.on()) ed.viewPolicyViews = 0;   // o jogo sozinho usa a resolucao cheia
  if (fs.on() != wasOn || action != FullscreenAction::None) ed.requestFrame();
}

// Antes de qualquer consumidor do evento: o Esc que sai da tela cheia nao chega ao jogo nem aos atalhos.
inline bool fullscreenEscape(const SDL_Event& e) {
  if (e.type != SDL_EVENT_KEY_DOWN || e.key.key != SDLK_ESCAPE || !gameFullscreen().consumeEsc()) return false;
  SDL_ResetKeyboard();   // o script tambem le a tecla mantida
  return true;
}

// Em tela cheia, teclado e mouse sao so do jogo: os paineis escondidos nao os recebem.
inline bool fullscreenInput(const SDL_Event& e) {
  return gameFullscreen().on() && e.type >= SDL_EVENT_KEY_DOWN && e.type <= SDL_EVENT_MOUSE_WHEEL;
}

}  // namespace editor
