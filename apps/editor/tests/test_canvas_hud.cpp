// Estilo, reticula e toque do Canvas: ida e volta no JSON, abertura pela velocidade da camera e dedo virando eixo.
#include "canvas_hud.hpp"
#include "canvas_elems_model.hpp"
#include "game_screen_input.hpp"

#include <cmath>
#include <cstdio>

namespace {
int failed = 0;
void check(bool ok, const char* what) { if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] %s\n", what); } }
bool near(float a, float b, float e = 0.05f) { return std::fabs(a - b) <= e; }
struct P { float x, y; };
struct Hit { P a, b; std::string action; editor::game_pointers::Pad pad; };
struct Box { float x, y, w, h; };
struct Cell { std::vector<Hit> hits; Box image; };

void jsonKeepsReticles() {
  using namespace editor;
  CanvasComp a;
  int sel = -1;
  const int i = canvas_elems::Add(a, static_cast<int>(UiKind::Reticle), sel);
  UiElem& e = a.items[static_cast<std::size_t>(i)];
  check(near(e.x + e.w * 0.5f, 0.5f) && near(e.y + e.h * 0.5f, 0.5f) && e.reticle.items.size() == 1, "reticula nasce no meio da tela com uma mira");
  auto rifle = ToolEngine::SpriteUi::Elements::MakeReticle(ToolEngine::SpriteUi::Elements::ReticlePattern::Chevron, "Rifle");
  rifle.openMove = 33.f; rifle.color[0] = 0.25f; rifle.hideOnAim = true;
  (void)e.reticle.Add(rifle);
  check(e.reticle.Select("Rifle"), "escolhe pelo nome");
  a.items[static_cast<std::size_t>(canvas_elems::Add(a, static_cast<int>(UiKind::Button), sel))].skin = 7;
  CanvasComp b;
  readItems(itemsJson(a), b);
  const auto* s = b.items[0].reticle.Current();
  check(s && s->name == "Rifle" && s->openMove == 33.f && near(s->color[0], 0.25f, 0.001f) && s->hideOnAim, "a mira ativa volta do arquivo inteira");
  check(b.items[0].reticle.items.size() == 2 && b.items[1].skin == 7, "a lista e o estilo voltam do arquivo");
  check(!itemsJson(a).items()[1].has("reticle"), "botao nao grava reticula");
}

void cameraSpeedOpensReticle() {
  editor::UiElem e;
  editor::initUiKind(e, static_cast<int>(editor::UiKind::Reticle));   // abertura inteira a 6 m/s
  float at[3] = {100.f, 1.7f, 5.f};
  editor::canvas_hud::stepReticle(e, at, false, 1.f / 60.f);
  check(e.reticle.open == 0.f, "o primeiro quadro so guarda a posicao");
  for (int i = 0; i < 60; ++i) { at[0] += 6.f / 60.f; editor::canvas_hud::stepReticle(e, at, false, 1.f / 60.f); }
  const float run = e.reticle.open;
  check(near(run, 10.f, 0.3f), "correndo a 6 m/s abre tudo");
  at[0] += 500.f;
  editor::canvas_hud::stepReticle(e, at, false, 1.f / 60.f);
  check(e.reticle.open < run, "renascer longe nao abre a mira");
  for (int i = 0; i < 90; ++i) editor::canvas_hud::stepReticle(e, at, false, 1.f / 60.f);
  check(e.reticle.open < 0.1f, "parado fecha");
  for (int i = 0; i < 60; ++i) { at[1] -= 5.f / 60.f; editor::canvas_hud::stepReticle(e, at, false, 1.f / 60.f); }
  check(e.reticle.open > 15.f, "caindo abre como no ar");
}

void fingerDrivesAxes() {
  namespace gp = editor::game_pointers;
  const std::vector<Cell> cells{{{{{0.f, 0.f}, {200.f, 200.f}, "move", gp::Pad::Stick}, {{300.f, 0.f}, {400.f, 100.f}, "jump", gp::Pad::None}}, {0.f, 0.f, 800.f, 600.f}}};
  gp::Pointers ptr;
  gp::Out out;
  ptr.handle({gp::Event::Kind::Down, 1, 100.f, 100.f}, cells, out);
  ptr.handle({gp::Event::Kind::Down, 2, 350.f, 50.f}, cells, out);
  ptr.handle({gp::Event::Kind::Move, 1, 500.f, 100.f}, cells, out);   // o dedo sai da caixa e a alavanca continua cheia
  const auto held = ptr.held(cells);
  const auto pads = ptr.pads(cells);
  check(held.size() == 1 && held[0] == "jump" && out.pressed.size() == 1, "a alavanca nao aparece como botao");
  check(pads.size() == 1 && near(pads[0].x, 1.f) && near(pads[0].y, 0.f) && near(pads[0].knobX, 1.f), "dedo todo a direita: eixo 1");
  editor::GameScreenInput screen;
  editor::InputMap map = editor::InputMap::defaults();
  tool::InputSystem in;
  map.apply(in);
  screen.feed(out, held, false, pads);
  check(screen.pad("move") && !screen.pad("look"), "o desenho acha a alavanca pela acao");
  screen.step(map, in);
  in.update(tool::RawInput{});
  tool::ActionState st;
  check(map.read(in, "moveX", st) && near(st.value, 1.f), "moveX recebe a forca do dedo");
  gp::Out up;
  ptr.handle({gp::Event::Kind::Up, 1, 100.f, 100.f}, cells, up);
  check(up.clicks.empty() && ptr.pads(cells).empty(), "soltar a alavanca nao clica");
}

void skinsDrawInTheCanvasList() {
  editor::UiElem e;
  editor::initUiKind(e, static_cast<int>(editor::UiKind::Button));
  std::size_t last = 0;
  for (e.skin = 1; e.skin <= editor::canvas_hud_json::kSkins; ++e.skin) {
    editor::view::ShapeList out;
    (void)editor::canvas_hud::drawSkin(out, e, {10.f, 10.f}, {110.f, 40.f}, {});
    check(!out.shapes().empty(), "todo estilo desenha");
    last += out.shapes().size();
  }
  check(last > 40, "os estilos tem varias formas");
}
}  // namespace

int main() {
  jsonKeepsReticles();
  cameraSpeedOpensReticle();
  fingerDrivesAxes();
  skinsDrawInTheCanvasList();
  std::printf("canvas hud: %s\n", failed ? "FALHOU" : "ok");
  return failed ? 1 : 0;
}
