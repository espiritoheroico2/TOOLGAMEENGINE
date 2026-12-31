#pragma once

// Janela Scene em SpriteUI. A moldura (titulo, foco, docking e o "?") e a SpriteUI (window_frame.hpp), como nas outras
// janelas. A area da cena tambem e SpriteUI: a imagem sai pelo elemento Image da biblioteca (modo Esticar); por cima, a grade, os objetos
// cortados, o gizmo, a barra de ferramentas, a barra flutuante e o menu de contexto do objeto. Regras e contas ficam
// em scene_view_model.hpp; o que o painel precisa do Editor chega em Values (um quadro) e o que ele pede volta em
// Requests. O painel nunca grava na cena.
//
// Exemplo: o gizmo de mover segue a Caixa azul. Com a Caixa selecionada e a ponta do eixo X arrastada 40 px, o
// painel calcula o novo X com scene_view_model::dragEdit e devolve a posicao em Requests; o Editor grava e
// desfaz como antes.
//
// Os eventos de mouse e teclado entram em uma fila (handleEvent) e sao tratados em draw, com os dados do quadro
// atual. handleEvent devolve true so para o que e da moldura (X, "?", minimizar, grip); o resto segue para a fila.
//
// Como funciona:
//   handleEvent: guarda o evento na fila (mouse, Esc para fechar o menu).
//   draw:        trata a fila (botoes, gizmo, menu), monta as formas e desenha: imagem, sobreposicoes, barras e menu.

#include "window_palette.hpp"
#include "theme_colors.hpp"
#include "i18n.hpp"
#include "selection_style.hpp"
#include "scene_transform_menu.hpp"
#include "canvas_edit.hpp"
#include "canvas_division.hpp"
#include "canvas_regions.hpp"
#include "scene_view_model.hpp"
#include "mesh_editor_panel.hpp"   // modo "editar malha na cena": reusa Values/Requests e o desenho do Mesh Editor
#include "spriteui_host.hpp"
#include "sui_panel.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"
#include "window_frame.hpp"
#include "ui_style.hpp"

#include "SpriteUi/Elements/Image.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Widgets/Menu.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace editor::scene_view_panel {

namespace vm = editor::scene_view_model;
namespace stm = editor::scene_transform_menu;
namespace view = editor::view;
namespace SU = ToolEngine::SpriteUi;
namespace ST = ToolEngine::SpriteUi::Text;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace Wd = ToolEngine::SpriteUi::Widgets;
namespace Elm = ToolEngine::SpriteUi::Elements;

// Q-198: escala do editor (ui_style.hpp, ui_type): barra 32, botao 24, fonte 12, grade de 4 px.
inline constexpr float kToolbarH = editor::ui_type::kBarH;
inline constexpr float kPad = sui::kPanelPadding;
inline constexpr float kFont = editor::ui_type::kBody;
inline constexpr float kTitleFont = editor::ui_type::kTitle;   // titulo da janela (negrito por duas passadas)
inline constexpr float kBtnH = editor::ui_type::kControlH;
inline constexpr float kLayersPad = 24.f;   // folga do botao Layers: o icone fica na da esquerda
inline constexpr float kFloatH = editor::ui_type::kBarH;
inline constexpr float kFloatMargin = 12.f;
inline constexpr float kSliderW = 110.f;
inline constexpr float kRowH = 24.f;
inline constexpr float kSepH = 8.f;
inline constexpr float kMenuW = 210.f;
inline constexpr float kClickSlop = 4.f;   // botao direito sem arrastar (px): abre o menu de contexto
inline constexpr std::uint32_t kSceneSlot = 0;   // slot de textura da cena (SpriteUiSdlRenderer::setView)

// Cores em RGBA 0..255.
inline view::Color kPanelFill = view::Rgba(14, 19, 28, 250);
inline view::Color kPanelEdge = view::Rgba(51, 61, 77);
inline view::Color kButtonFill = view::Rgba(33, 41, 54);
inline view::Color kButtonOn = view::Rgba(51, 92, 133);
inline view::Color kText = view::Rgba(233, 234, 238);
inline view::Color kTextDim = view::Rgba(143, 144, 153);
inline view::Color kAccent = view::Rgba(64, 102, 178);
inline view::Color kOnText = view::Rgba(150, 190, 255);   // texto de botao ligado (toggleOnText): o destaque vai no texto, nao no fundo
inline view::Color kField = view::Rgba(20, 24, 32);
inline view::Color kMenuFill = view::Rgba(12, 16, 24, 250);
inline view::Color kFloatFill = view::Rgba(14, 19, 28, 230);
inline constexpr view::Color kHighlight = view::Rgba(255, 235, 90);

// O que o Editor sabe de um objeto sob o mouse. O painel so guarda o id e devolve nos pedidos.
struct Probe {
  bool found = false;
  std::uint64_t id = 0;
  std::string name;
  bool locked = false;
  bool hidden = false;
};

// Acoes do menu de contexto da cena (o alvo e o id do objeto do clique).
enum class CtxAct : std::uint8_t { Inspector, Focus, Duplicate, Delete, SnapToContact, ToggleHidden, ToggleLocked };

// Objeto selecionado neste quadro. present = ha Transform e o objeto esta vivo.
struct Selection {
  bool present = false;
  bool locked = false;
  bool hasParent = false;
  std::array<float, 3> pos{}, rot{}, scale{1.f, 1.f, 1.f};
  tool::Vec3 worldPos{};
  tool::Mat4 world{};       // matriz de mundo do objeto (eixos do espaco Local)
  tool::Mat4 parentInv{};   // inversa da matriz de mundo do pai (so com hasParent)
};

// Dados do Editor para um quadro. Ordem de pintura por cima da imagem: particulas (below), grade (grid), objetos
// cortados, icones e fisica (above), e por ultimo o gizmo, que o painel desenha sozinho.
struct Values {
  bool shown = false;
  tool::Camera cam{};
  sui::ViewImage texture;   // imagem renderizada da cena (vazia: marcador de erro); SDL_Texture ou textura do Diligent
  float texW = 1.f, texH = 1.f;
  bool playing = false, paused = false, freeFly = false, ctrlDown = false;
  bool canvasElementSelected = false;   // ha um elemento de canvas selecionado (a tecla Delete nao vale para o objeto)
  bool showGrid = false, showGizmos = false, showCulled = false, showPostFx = false;
  int selectionStyle = 0;       // SelectionStyle: 0 contorno, 1 caixa, 2 nada
  bool altHeld = false;         // Alt seguro: a camera olha em volta ate soltar
  bool gameMode = false;        // barra flutuante: camera da Scene usa recursos da camera de jogo (layers, culling, post-fx)
  bool spotlight = false;       // barra flutuante: so a camada aberta na Hierarchy em evidencia
  bool canvasShown = true;      // barra flutuante: os Canvas aparecem na Scene (o jogo nao muda)
  bool spotlightReady = false;  // ha uma camada aberta (em "All" o botao fica desligado)
  bool showColliders = false;   // barra flutuante: "Ver collision shape" (sceneInfo.physics.drawColliders)
  int gizmoMode = 0;
  bool localSpace = false;   // Q: gizmo e arrasto seguem os eixos do objeto (false = eixos do mundo)
  bool snapOn = false;
  float snapStep = 0.25f;
  Selection sel;
  // Canvas da UI de jogo, desenhados sobre a cena (o Editor passa todos; a janela desenha os visiveis).
  struct CanvasBox {
    std::uint64_t id = 0;
    tool::canvas::Layout layout;
    tool::canvas::Screen ref;
    bool selected = false;
    bool visible = true;    // "Mostrar na Scene" ligado e objeto nao escondido pelo olho
    bool locked = false;    // cadeado: o canvas nao se move, nao redimensiona e nao edita pontos nem linhas
    std::vector<canvas_division::Point> divisions;   // pontos de divisao (cruzes)
    std::vector<canvas_division::Line> divisionLines;   // linhas entre pontos
    canvas_regions::Regions regions;                    // numero de cada regiao do canvas
  };
  std::vector<CanvasBox> canvases;
  bool selCanvas = false;    // a selecao e um Canvas: mostra o botao Edit canvas
  bool canvasEdit = false;   // modo Edit canvas: clicar e arrastar move ou redimensiona o canvas
  bool divisionAdd = false;  // modo Adicionar ponto: o clique dentro do canvas selecionado coloca uma cruz
  int selDivision = -1;      // ponto de divisao selecionado no canvas selecionado (-1: nenhum)
  bool divisionLine = false; // modo Linha: dois cliques em pontos ligam uma linha
  bool dottedLine = false;   // estilo das linhas novas: pontilhada
  int selLine = -1;          // linha selecionada (-1: nenhuma)
  int lineFrom = -1;         // primeiro ponto escolhido no modo Linha (-1: nenhum)
  // Editar malha na cena: `mesh` traz pontos/arestas ja projetados NA JANELA (mesmo Values do Mesh Editor isolado).
  bool canEditMesh = false;  // o selecionado tem malha: mostra a fileira Object/Vertex/Edge/Face
  bool meshEdit = false;     // modo ligado: o mouse edita elementos em vez de mover o objeto
  mesh_editor_panel::Values mesh;
  view::ShapeList below;
  view::ShapeList grid;   // vazio quando a grade esta desligada
  view::ShapeList above;
  std::function<Probe(vm::Pixel)> probe;
};

// Pedidos ao Editor. Cada campo so vem preenchido quando algo mudou neste quadro.
struct Requests {
  bool playToggle = false, pauseToggle = false, stepOnce = false, snapToContact = false;
  std::optional<bool> grid, gizmos, culled, postFx, snapOn, localSpace, gameMode;
  std::optional<bool> spotlight, canvasShown;
  std::optional<bool> colliders;   // novo valor de "Ver collision shape" (barra flutuante)
  std::optional<int> gizmoMode;
  std::optional<int> selectionStyle;   // proximo estilo do destaque
  std::optional<float> snapStep;
  std::optional<std::uint64_t> select;
  std::optional<std::array<float, 3>> pos, rot, scale;   // arrasto do gizmo: Transform novo do quadro
  std::optional<std::pair<CtxAct, std::uint64_t>> ctx;   // item escolhido no menu de contexto
  bool deleteSelected = false;                           // tecla Delete sobre a imagem
  // Modo Edit canvas: liga/desliga, e o arrasto do canvas neste quadro (delta em pixels desde o quadro anterior).
  struct CanvasDrag {
    std::uint64_t id = 0;
    float dx = 0.f, dy = 0.f;
    canvas_edit::Grip grip = canvas_edit::Grip::None;
    canvas_edit::Ppu ppu{};
  };
  std::optional<bool> canvasEdit;
  std::optional<CanvasDrag> canvasDrag;
  // Pontos de divisao do canvas: colocar (Add), arrastar (Move) ou apagar (Remove). Fracao do canvas, 0..1.
  enum class DivisionOp : std::uint8_t { Add, Move, Remove };
  // Pedido de edicao de ponto de divisao do canvas (id do canvas, operacao, indice e posicao em fracao).
  struct DivisionEdit {
    std::uint64_t id = 0;
    DivisionOp op = DivisionOp::Add;
    std::size_t index = 0;
    float x = 0.f, y = 0.f;
  };
  std::optional<DivisionEdit> division;
  // Linhas entre pontos: escolher um ponto no modo Linha (Pick), apagar a linha selecionada (Remove).
  enum class LineOp : std::uint8_t { Pick, Remove };
  // Pedido de edicao de linha entre pontos de divisao (id do canvas, operacao e indice).
  struct LineEdit {
    std::uint64_t id = 0;
    LineOp op = LineOp::Pick;
    std::size_t index = 0;   // Pick: indice do ponto; Remove: indice da linha
  };
  std::optional<LineEdit> line;
  std::optional<bool> divisionLine, dottedLine;
  std::optional<int> selLine, lineFrom;
  std::optional<bool> divisionAdd;
  std::optional<int> selDivision;
  std::optional<int> meshEditMode;                        // -1 = Object (sai do modo malha); 0/1/2 = Vertex/Edge/Face (entra)
  mesh_editor_panel::Requests mesh;                       // gestos do modo malha (selecao, caixa, gizmo, extrude): o host aplica
  bool close = false, help = false;                       // X e "?" da moldura (o host fecha ou abre a Help)
};

// Retangulo da imagem (sem a barra) em coordenadas da janela.
inline sui::Box imageArea(sui::Box rect) { return {rect.x, rect.y + kToolbarH, rect.w, std::max(0.f, rect.h - kToolbarH)}; }

// Posicao e quebra em 2 linhas da barra flutuante da Scene quando nao cabe em uma linha so.
struct FloatingBarLayout {
  bool twoLines = false;
  float x0 = 0.f, y = 0.f, w = 0.f, h = 0.f;
  float row2X = 0.f, row2Y = 0.f;   // onde a segunda metade comeca (na mesma linha ou na de baixo)
};

inline FloatingBarLayout ComputeFloatingBarLayout(float row1W, float row2W, const sui::Box& img,
                                                  float offsetX, float offsetY) noexcept {
  const float singleW = row1W + row2W + 4.f;
  const bool two = 26.f + singleW > img.w - 8.f;   // 26 = alca de arraste
  const float w = two ? std::max(26.f + row1W, 26.f + row2W) + 4.f : 26.f + singleW;
  const float h = two ? 2.f * kFloatH : kFloatH;
  const float x0 = std::clamp(img.x + kFloatMargin + offsetX, img.x + 4.f,
                              std::max(img.x + 4.f, img.x + img.w - w - 4.f));
  const float y = std::clamp(img.y + img.h - kFloatMargin - h + offsetY, img.y + 4.f,
                             std::max(img.y + 4.f, img.y + img.h - h - 4.f));
  return {two, x0, y, w, h, x0 + 26.f + (two ? 0.f : row1W), two ? (y + kFloatH) : y};
}

// Janela Scene: moldura SpriteUI com barra (Play/Pause/Step, grade, gizmos, modos, snap), imagem da cena 3D, gizmo de mover/girar/escalar, menu de contexto e edicao de canvas. Eventos entram numa fila e sao processados no draw.
class ScenePanel {
public:
  ScenePanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : text_{text}, painter_{text}, sdl_{sdl} {
    // Mesmas cores da moldura do Console (window_frame.hpp, janelas SpriteUI).
  }
  ScenePanel(const ScenePanel&) = delete;
  ScenePanel& operator=(const ScenePanel&) = delete;

  // Eventos do SDL. A moldura (X, "?", minimizar, grip) e tratada aqui; o resto vai para a fila da cena.
  // Devolve true quando o evento foi da moldura.
  bool handleEvent(const SDL_Event& e);

  // Monta a moldura na janela inteira (winW x winH) e devolve o corpo (abaixo do cabecalho): a area da cena.
  // Chame antes de montar os Values, porque a imagem depende desta area. Minimizada, o corpo some (area vazia).
  void setDock(std::optional<SU::Rect> dock) { dock_ = dock; }
  [[nodiscard]] bool docked() const { return frame_.docked(); }
  [[nodiscard]] SU::Rect frameRect() const { return frame_.rect(); }
  [[nodiscard]] SU::Rect gripRect() const { return frame_.gripRect(); }
  // Moldura de posicao e tamanho: o host do dock a usa para redimensionar pelas bordas.
  window_frame::Frame* frameState() { return &frame_; }
  // Tira a janela do dock e a coloca flutuando no ponto dado.
  void floatAt(SU::Vec2 at) {
    dock_.reset();
    frame_.undock(at);
  }

  // Posiciona a moldura (flutuante ou no dock) e devolve a area de conteudo; vazia se minimizada.
  sui::Box prepare(float winW, float winH);

  // Desenha a moldura e o corpo. Os pedidos saem em `out`; X e "?" sao pedidos de janela (close, help).
  bool draw(SDL_Renderer* renderer, const Values& v, Requests& out);

  // Ponteiro sobre a imagem da cena no ultimo quadro.
  [[nodiscard]] bool hovered() const { return visible_ && imageArea(rect_).contains(mouse_.x, mouse_.y); }
  [[nodiscard]] bool dragging() const { return dragging_ || mg_ != MGest::None; }   // gesto de malha tambem segura a camera

private:
  // Evento de mouse/teclado enfileirado (movimento, apertar, soltar, Esc) com posicao.
  struct In {
    enum class Kind : std::uint8_t { Move, Down, Up, Escape, Key };
    Kind kind = Kind::Move;
    int button = 0;
    float x = 0.f, y = 0.f;
    SDL_Keycode key = 0;   // Key: tecla e modificadores do momento
    SDL_Keymod mod = 0;
  };

  // Botoes da barra e da barra flutuante. O id diz o que o clique faz.
  enum class Btn : std::uint8_t { PlayStop, Pause, Full, Step, Grid, Gizmos, Culled, PostFx, SelStyle, GameMode, Colliders, Spotlight, CanvasShown, Mode0, Mode1, Mode2, Magnet, Space, SnapContact, EditCanvas, AddPoint, RemovePoint, AddLine, DottedLine, RemoveLine, MeshObj, MeshVert, MeshEdge, MeshFace };
  // Botao da barra: caixa, acao e se esta habilitado.
  struct Button {
    sui::Box box;
    Btn id;
    bool enabled;
  };
  // Item do menu de contexto: acao e se vale para a selecao atual.
  struct CtxSlot {
    CtxAct act;
    bool valid;
  };

  // ---------- Entrada (roda em draw, com os dados do quadro) ----------
  void process(const In& ev, const Values& v, const sui::Box& img, Requests& out);

  // Clique na moldura: X e "?" viram pedidos do proximo draw; o grip inicia o arraste. True: o clique foi da moldura.
  bool frameDown(float x, float y);

  // Titulo em negrito (duas passadas), circulo do "?" e grip (2 colunas x 3 pontos). Os botoes minimizar e X sao
  // desenhados pela moldura (BuildWindowFrameItems).
  void buildHeader(view::ShapeList& out);

  // Botao esquerdo apertado: menu de contexto aberto escolhe linha; senao botoes da barra, alca do gizmo, edicao de canvas ou selecao por clique.
  void onLeftDown(vm::Pixel p, const Values& v, const sui::Box& img, Requests& out);

  // Clique num botao da barra ou da barra flutuante.
  // Modo Edit canvas: clique sobre um canvas seleciona-o; sobre o canvas ja selecionado, o corpo ou o canto comeca
  // o arrasto. True: o clique foi do canvas (nao vai para o objeto da cena).
  bool startCanvas(vm::Pixel p, const Values& v, const sui::Box& img, Requests& out);

  // Caixa de cada canvas visivel sobre a cena: contorno (o selecionado em destaque) e, no modo Edit canvas, a alca
  // do canto. Fica por cima da cena e abaixo do gizmo.
  void buildCanvases(const Values& v, const sui::Box& img, view::ShapeList& out) const;

  // Executa o botao da barra: preenche o pedido ao host (Play, Pause, modos, snap, espaco...).
  void press(Btn b, const Values& v, Requests& out);

  // Comeca o arrasto se o mouse esta sobre uma alca do gizmo do objeto selecionado.
  bool startGizmo(vm::Pixel p, const Values& v);

  // Quadro de arrasto: o Transform novo sai em Requests, so quando o resultado muda.
  void updateDrag(const Values& v, Requests& out);

  // Menu de contexto do objeto sob o mouse. Sem objeto, nao abre nada.
  void openMenu(vm::Pixel p, const Values& v, Requests& out);

  // ---------- Editar malha na cena ----------
  // Os elementos ja chegam projetados na janela (Values::mesh); aqui so se acham gestos (clique, caixa, gizmo, extrude) e
  // eles voltam em Requests::mesh, o mesmo formato do Mesh Editor isolado: o host aplica com as mesmas funcoes.
  [[nodiscard]] static bool meshOn(const Values& v) { return v.meshEdit && v.mesh.hasMesh; }

  // Inicio do quadro: guarda o gizmo de malha do quadro (para o clique achar a alca) e acompanha o operador modal do host.
  void meshFrameBegin(const Values& v, Requests& out);

  // Fim da fila: monta o arrasto do gizmo (fase 1 no inicio, 2 depois; a projecao e o gizmo vao congelados) e o delta do modal.
  void meshFrameEnd(const Values& v, Requests& out);

  void meshCancel(Requests& out);

  // Botao esquerdo no modo malha: alca do gizmo (Shift = extrude das faces), senao clique/caixa de selecao.
  void meshLeftDown(vm::Pixel p, const Values& v, Requests& out);

  void meshLeftUp(vm::Pixel p, const Values& v, const sui::Box& img, Requests& out);

  // Teclas com o mouse sobre a cena: operador modal (digitos, Enter) ou 1/2/3 e a tabela de atalhos do Mesh Editor.
  void meshKey(const In& ev, const Values& v, Requests& out);

  // Elementos, gizmo e caixa sobre a imagem, desenhados pelas mesmas funcoes do Mesh Editor isolado, mais uma dica.
  void addMeshOverlay(const Values& v, const sui::Box& img, view::ShapeList& out) const;

  // ---------- Geometria ----------
  [[nodiscard]] static vm::Area areaOf(const sui::Box& img) { return {img.x, img.y, img.w, img.h}; }
  // Gizmo do objeto selecionado: origem, comprimento dos eixos (pela distancia da camera) e eixos locais ou do mundo.
  [[nodiscard]] vm::Gizmo gizmoOf(const Values& v) const;
  [[nodiscard]] static vm::Mode modeOf(const Values& v) { return static_cast<vm::Mode>(std::clamp(v.gizmoMode, 0, 2)); }

  // Botao habilitado sob o ponto, se houver.
  [[nodiscard]] std::optional<Btn> buttonAt(vm::Pixel p) const;

  // Linha do menu sob o ponto, ou -1. Cada item e uma linha; separadores tem altura propria e nao sao clicaveis.
  [[nodiscard]] int rowAt(vm::Pixel p) const;

  // Converte a posicao X do mouse no slider do snap no passo de grade pedido.
  void setSnapFromX(float x, Requests& out) {
    const float t = std::clamp((x - sliderBox_.x) / std::max(1.f, sliderBox_.w), 0.f, 1.f);
    out.snapStep = stm::snapStepFromSlider(t);
  }

  // ---------- Montagem das formas ----------
  // Gizmo do objeto selecionado, so do modo ativo: eixos (linhas), anel (linhas) ou pontas com quadrado (escala).
  // Mover: cada ponta tem duas linhas em V (seta). Escala: quadrado na ponta. Centro: quadrado branco.
  void addGizmo(const Values& v, const vm::Projection& proj, view::ShapeList& out) const;

  // Ponta de seta: duas linhas saindo da ponta, para tras e para os lados (V).
  static void addArrowHead(view::ShapeList& out, vm::Pixel from, vm::Pixel tip, view::Color col);

  // Alca sob o mouse (so com o mouse na imagem, fora de arrasto e fora do modo de jogo: ver addGizmo).
  [[nodiscard]] vm::Handle hotHandle(const vm::Projection& proj, const vm::Gizmo& g, vm::Mode mode) const {
    if (!hovered()) return vm::Handle::None;
    return vm::hitTest(proj, g, mode, mouse_);
  }

  // Cor da alca do gizmo: realce se sob o mouse, senao vermelho/verde/azul por eixo.
  static view::Color handleColor(vm::Handle h, bool highlighted);

  // Imagem da cena pelo elemento Image da biblioteca, modo Esticar (a textura cobre a area da imagem).
  void appendImage(const Values& v, const sui::Box& img, view::PaintList& list) const;

  // ---------- Barra de ferramentas (topo) e barra flutuante (embaixo, sobre a imagem) ----------
  // Q-198: "Move (W)" vira rotulo "Move" + tecla "W" (keycap); funciona tambem com o rotulo traduzido.
  // A tecla e o ultimo "(...)" curto no fim do texto; sem ele, key fica vazio e label e o texto inteiro.
  static void splitKey(const std::string& full, std::string& label, std::string& key);

  // Largura de um botao (a mesma conta para desenhar e para somar a barra flutuante).
  float buttonWidth(const std::string& full, float pad) const;

  static view::Color mixColor(view::Color a, view::Color b, float t) {
    auto ch = [&](int s) { return static_cast<int>(static_cast<float>((a >> s) & 255u) * (1.f - t) + static_cast<float>((b >> s) & 255u) * t + 0.5f); };
    return view::Rgba(ch(0), ch(8), ch(16), ch(24));
  }

  // Botao: fundo neutro; ligado = um degrau de superficie com texto na cor do destaque (nao preenche com o destaque).
  // Hover e liga/desliga andam pelo mesmo ui_anim (mesma curva em todo o editor). Largura pelo texto + margem.
  void addSpotlightButton(view::ShapeList& out, float& cursor, float y, const Values& v);
  void addButton(view::ShapeList& out, float& cursor, float y, float h, const std::string& full, Btn id, bool active, bool enabled, float pad);

  // Monta a barra fixa do topo (Play/Stop, Pause, Step, grade, gizmos, modos...).
  void buildToolbar(const Values& v, view::ShapeList& out);

  // Monta a barra flutuante sobre a imagem (arrastavel), se a imagem for grande o bastante.
  void buildFloatingBar(const Values& v, const sui::Box& img, view::ShapeList& out);

  // Largura total da barra flutuante, somando os botoes conforme o estado.
  float floatingBarWidth(const Values& v) const;

  // Menu de contexto (modelo Wd::MenuControl): fundo de painel, linhas e destaque.
  void buildPopup(const sui::Box& img, view::ShapeList& out);

  // ---------- Estado ----------
  sui::Box rect_{};
  bool visible_ = false;
  vm::Pixel mouse_{};
  std::vector<In> queue_;

  bool dragging_ = false;
  bool canvasDragging_ = false;   // arrasto de canvas em curso (Edit canvas)
  bool divisionDragging_ = false; // arrasto de um ponto de divisao em curso
  std::uint64_t divisionId_ = 0;
  std::size_t divisionIndex_ = 0;
  canvas_edit::Box divisionBox_{};   // caixa do canvas (em pixels de janela) no inicio do arrasto
  bool canvasUp_ = false;         // soltou no meio do quadro: o arrasto acaba depois de mandar o ultimo delta
  std::uint64_t canvasId_ = 0;
  canvas_edit::Grip canvasGrip_ = canvas_edit::Grip::None;
  canvas_edit::Ppu canvasPpu_{};
  vm::Pixel canvasLast_{};
  vm::DragStart start_{};
  std::string readout_;
  bool sliderDrag_ = false;
  bool floatDragging_ = false;
  vm::Pixel floatOffset_{};
  vm::Pixel floatDragStart_{};
  vm::Pixel floatDragOrigin_{};
  bool rightDown_ = false;
  vm::Pixel rightStart_{};

  // Modo malha: gesto do botao esquerdo (nada, gizmo, caixa ou operador modal) e o gizmo do quadro / congelado no inicio do arrasto.
  enum class MGest : std::uint8_t { None, Gizmo, Box, Extrude };
  struct MeshGizmoCache {
    bool ok = false;
    vm::Gizmo g{};
    vm::Projection proj{};
    int mode = 0;
    bool local = false;
    tool::Vec3 eye{};
  };
  MGest mg_ = MGest::None;
  MeshGizmoCache mgz_{}, mgzDrag_{};
  int mgHandle_ = -1;
  vm::Pixel mgStartMouse_{}, mPress_{};
  float mgLastX_ = 0.f;
  bool mgStart_ = false;       // proximo quadro leva a fase 1 (inicio do arrasto)
  bool mgArm_ = false;         // extrude pedido neste quadro: o host abre o operador antes de o painel cobrar modalActive
  bool mBodyDown_ = false;     // apertou fora do gizmo: clique ou caixa

  Wd::MenuControl ctx_;
  std::vector<CtxSlot> ctxActs_;
  std::vector<std::pair<sui::Box, bool>> menuRows_;
  std::uint64_t ctxTarget_ = 0;
  vm::Pixel ctxPos_{};

  std::vector<Button> buttons_;
  sui::Box sliderBox_{};
  sui::Box floatRect_{};   // fundo da barra flutuante (o clique nele nao vai para a cena)
  sui::Box floatDragHandle_{};

  const sui::TextAtlasSet& text_;
  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  window_frame::Frame frame_;
  std::optional<SU::Rect> dock_;
  Wd::WindowFrameColors frameColors_{};
  bool closeRequested_ = false;
  bool helpRequested_ = false;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

}  // namespace editor::scene_view_panel
