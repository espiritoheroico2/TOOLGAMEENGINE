// Gestos do ponteiro no host do dock (dock_host.hpp): grip arrasta, borda redimensiona, e o gesto se repete.
// Sem janela: o host so usa SDL_Event e geometria; o SDL e carregado so para o destrutor do renderizador.
// Roda no ctest como Editor.DockHost.
#include "dock_host.hpp"
#include "scene_view_panel.hpp"
#include "statusbar_panel.hpp"

#include <algorithm>
#include <cstdio>

namespace dh = editor::dock_host;
namespace SU = ToolEngine::SpriteUi;

namespace {

int gFailures = 0;  // Quantidade de verificacoes que falharam.
int gChecks = 0;  // Quantidade de verificacoes feitas.

// Imprime ok/FALHOU para a verificacao e conta as falhas.
void Check(bool ok, const char* what) {
  ++gChecks;
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}

// Evento sintetico de botao esquerdo do mouse (apertar ou soltar) na posicao dada.
SDL_Event Button(bool down, float x, float y) {
  SDL_Event e{};
  e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
  e.button.button = SDL_BUTTON_LEFT;
  e.button.x = x;
  e.button.y = y;
  return e;
}

// Evento sintetico de movimento do mouse; `held` simula o botao esquerdo apertado.
SDL_Event Motion(float x, float y, bool held) {
  SDL_Event e{};
  e.type = SDL_EVENT_MOUSE_MOTION;
  e.motion.x = x;
  e.motion.y = y;
  e.motion.state = held ? SDL_BUTTON_LMASK : 0;
  return e;
}

}  // namespace

// Roda os testes do host do dock: arraste do grip (flutuar), redimensionar pela borda duas vezes e geometria das abas.
// 7. Etapa 3: barra de status com >= 8 px antes e depois de cada filete separador de 1 px.
void testStatusBarGaps(const editor::sui::TextAtlasSet& text, editor::sui::SpriteUiSdlRenderer& sdl) {
  editor::statusbar::StatusBarPanel bar(text, sdl);
  editor::statusbar::Info info;
  info.scene = "Main";
  info.entities = 48;
  info.frameMs = 16.6;
  const auto items = bar.buildItems(info, [](const char* s) { return s; }, 1.0, 1200.f, 800.f, 24.f);
  std::vector<float> sepX;
  for (const auto& it : items) {
    if (it.textureSlice == ToolEngine::SpriteUi::Rendering::WhiteTextureSlice &&
        it.layout.resolvedSize.x == 1.f && it.layout.resolvedSize.y > 4.f) {
      sepX.push_back(it.layout.resolvedPosition.x);
    }
  }
  Check(!sepX.empty(), "barra de status tem separadores verticais de 1 px");
  bool gapOk = !sepX.empty();
  for (float sx : sepX) {
    float maxRightBefore = 0.f;
    float minLeftAfter = 1e9f;
    for (const auto& it : items) {
      if (it.layout.resolvedSize.x >= 1100.f) continue;   // ignora fundo e filete horizontal do topo
      const float x0 = it.layout.resolvedPosition.x;
      const float x1 = x0 + it.layout.resolvedSize.x;
      if (x1 <= sx + 0.01f && x1 > maxRightBefore) maxRightBefore = x1;
      if (x0 >= sx + 1.f - 0.01f && x0 < minLeftAfter) minLeftAfter = x0;
    }
    std::printf("  filete em %.2f: %.2f px antes, %.2f px depois\n", sx, sx - maxRightBefore, minLeftAfter - sx - 1.f);
    // O espaco e de 8 px entre avancos de texto; a caixa do glifo passa do avanco em menos de 1 px (borda do atlas).
    if ((sx - maxRightBefore) <= 7.f || (minLeftAfter - (sx + 1.f)) <= 7.f) gapOk = false;
  }
  Check(gapOk, "barra de status tem >= 8 px antes e depois de cada filete");
}

// 8. Etapa 4: barra flutuante da Scene quebra em 2 linhas quando estreita (img.w = 640) sem cortar GameMode.
void testFloatingBarTwoRows() {
  const editor::sui::Box img{0.f, 30.f, 640.f, 400.f};
  const auto lay = editor::scene_view_panel::ComputeFloatingBarLayout(500.f, 360.f, img, 0.f, 0.f);
  Check(lay.twoLines && lay.h == 2.f * editor::scene_view_panel::kFloatH, "barra flutuante da Scene quebra em 2 linhas em 640 px");
  Check(lay.x0 >= img.x + 4.f && lay.x0 + lay.w <= img.x + img.w - 4.f, "barra flutuante de 2 linhas cabe inteira em 640 px");
  // Limite exato: a alca de 26 px tambem conta. 26 + 500 + 360 + 4 = 890, entao 892 ja nao cabe com a folga de 8.
  const auto edge = editor::scene_view_panel::ComputeFloatingBarLayout(500.f, 360.f, {0.f, 30.f, 892.f, 400.f}, 0.f, 0.f);
  Check(edge.twoLines, "barra flutuante conta a alca de arraste ao decidir a quebra");
  const auto wide = editor::scene_view_panel::ComputeFloatingBarLayout(500.f, 360.f, {0.f, 30.f, 900.f, 400.f}, 0.f, 0.f);
  Check(!wide.twoLines && wide.x0 + wide.w <= 896.f, "barra flutuante fica em uma linha quando cabe");
}

// 9. Item 4: GlyphOrigin centra "?" pela caixa real da tinta dentro do disco de 22x22.
void testHelpGlyphCentered(const editor::sui::TextAtlasSet& text) {
  const SU::Rect box{{100.f, 50.f}, {22.f, 22.f}};
  const auto line = text.line("?", 12.f);
  const auto& ql = *line;
  const SU::Vec2 qo = editor::window_help_icon::GlyphOrigin(box, ql);
  const SU::Rect ink = editor::window_help_icon::InkBounds(ql);
  const float cx = qo.x + ink.position.x + ink.size.x * 0.5f;
  const float cy = qo.y + ink.position.y + ink.size.y * 0.5f;
  Check(std::fabs(cx - 111.f) < 0.01f && std::fabs(cy - 61.f) < 0.01f, "GlyphOrigin centra a tinta do '?' no centro do disco 22x22");
}

// 3. Geometria pura das abas: largura pelo titulo, X sempre com espaco proprio, "..." no lugar de sobrepor.
void testTabGeometry() {
  const std::vector<float> fit = dh::tabWidths({40.f, 60.f}, 1000.f);
  Check(fit.size() == 2 && fit[0] == dh::kTabOverhead + 40.f && fit[1] == dh::kTabOverhead + 60.f, "aba tem a largura do titulo mais grip e X");
  const std::vector<float> longTitle = dh::tabWidths({900.f}, 1000.f);
  Check(longTitle[0] == dh::kTabMaxWidth, "titulo enorme e limitado a largura maxima da aba");
  const std::vector<float> tight = dh::tabWidths({80.f, 80.f, 80.f}, 300.f);
  float tightSum = 0.f;
  for (float v : tight) tightSum += v;
  Check(tightSum <= 300.f + 0.01f, "abas encolhem juntas para caber na barra");
  bool allMin = true;
  for (float v : tight) allMin = allMin && v >= dh::kTabMinWidth - 0.01f;
  Check(allMin, "aba encolhida mantem espaco para grip, X e um pedaco do nome");
  const std::vector<float> tiny = dh::tabWidths({80.f, 80.f, 80.f, 80.f}, 100.f);
  float tinySum = 0.f;
  for (float v : tiny) tinySum += v;
  Check(tinySum <= 100.01f, "barra minuscula: abas dividem a largura sem passar dela");
  auto measure = [](const std::string& t) { return static_cast<float>(t.size()) * 7.f; };
  Check(dh::fitText("Hierarchy", 200.f, measure) == "Hierarchy", "titulo que cabe fica inteiro");
  const std::string cut = dh::fitText("Hierarchy", 50.f, measure);
  Check(cut.size() >= 3 && cut.substr(cut.size() - 3) == "..." && measure(cut) <= 50.f, "titulo longo vira texto com ... que cabe na faixa");
  Check(dh::fitText("Hierarchy", 0.f, measure).empty(), "faixa de largura 0 nao desenha o nome (nunca sem limite)");
  Check(dh::fitText("Hierarchy", 10.f, measure).empty(), "nem o ... cabe: nada e desenhado");
  const SU::Rect leaf{{100.f, 50.f}, {600.f, 400.f}};
  const SU::Rect help = dh::helpRectOf(leaf);
  Check(dh::tabsStartX(leaf) > help.position.x + help.size.x, "abas comecam depois do ? (sem sobrepor)");
}

int main() {
  namespace wf = editor::window_frame;

  constexpr int kWinW = 1600, kWinH = 900;
  editor::sui::TextAtlasSet text;
  text.load("", 1.f);   // fonte embutida: as abas medem os titulos
  editor::sui::SpriteUiSdlRenderer sdl;
  dh::Host host(text, sdl);

  // Janela de teste: a moldura e a unica fonte de geometria; o host manda a area do dock em setDock.
  wf::Frame frame;
  frame.placeIn(kWinW, kWinH, std::nullopt, 400.f, 300.f, 100.f);
  bool floated = false;
  dh::Window w;
  w.id = dh::idOf(dh::Kind::Hierarchy);
  w.open = [] { return true; };
  w.close = [] {};
  w.frame = [&frame] { return std::optional<SU::Rect>(frame.rect()); };
  w.grip = [&frame] { return frame.gripRect(); };
  w.setDock = [&frame](std::optional<SU::Rect> d) { frame.placeIn(kWinW, kWinH, d, 400.f, 300.f, 100.f); };
  w.floatAt = [&frame, &floated](SU::Vec2 at) {
    frame.undock(at);
    floated = true;
  };
  w.frameState = [&frame] { return &frame; };
  host.add(w);

  const SU::Rect area{{0.f, 0.f}, {static_cast<float>(kWinW), 800.f}};   // faixa de baixo fica fora do dock (barra de status)
  host.beginFrame(area, kWinW, kWinH);
  host.beginFrame(area, kWinW, kWinH);

  // 1. Grip de uma janela no dock: pressionar, arrastar para longe e soltar tira a janela do dock (flutua).
  const SU::Rect grip = frame.gripRect();
  const float gx = grip.position.x + grip.size.x * 0.5f, gy = grip.position.y + grip.size.y * 0.5f;
  Check(grip.size.x > 0.f && grip.size.y > 0.f, "grip existe no quadro");
  Check(host.onEvent(Button(true, gx, gy)), "grip consome o clique");
  // Soltar fora de qualquer folha (abaixo da area do dock) flutua; dentro da folha e so reorganizacao.
  Check(host.onEvent(Motion(700.f, 850.f, true)), "movimento com grip preso e consumido pelo host");
  Check(host.onEvent(Button(false, 700.f, 850.f)), "soltura consumida pelo host");
  Check(floated, "soltar longe do dock flutua a janela");
  host.beginFrame(area, kWinW, kWinH);

  // 2. Redimensionar pela borda direita da janela flutuante, duas vezes seguidas.
  for (int round = 0; round < 2; ++round) {
    const SU::Rect r = frame.rect();
    const float edgeX = r.position.x + r.size.x - 2.f, midY = r.position.y + r.size.y * 0.5f;
    const float before = frame.rect().size.x;
    Check(host.onEvent(Button(true, edgeX, midY)), "borda consome o clique");
    Check(host.onEvent(Motion(edgeX + 60.f, midY, true)), "movimento na borda consumido");
    host.beginFrame(area, kWinW, kWinH);
    Check(frame.rect().size.x > before + 30.f, "largura segue o ponteiro no quadro seguinte");
    Check(host.onEvent(Button(false, edgeX + 60.f, midY)), "soltura da borda consumida");
    host.beginFrame(area, kWinW, kWinH);
    const float after = frame.rect().size.x;
    // Depois de soltar, mover o mouse nao pode mais mudar a janela.
    (void)host.onEvent(Motion(edgeX + 200.f, midY, false));
    host.beginFrame(area, kWinW, kWinH);
    Check(frame.rect().size.x == after, "depois de soltar a janela nao segue mais o mouse");
  }

  testTabGeometry();

  // 4. Janela solta volta ao dock, mesmo quando esta por cima da faixa de abas de um grupo.
  {
    struct W {
      wf::Frame frame;
      bool open = true;
    };
    W wa, wb, wc;
    dh::Host h2(text, sdl);
    auto reg = [&](W& win, dh::Kind k, const char* title) {
      dh::Window d;
      d.id = dh::idOf(k);
      d.title = [title] { return std::string(title); };
      d.open = [&win] { return win.open; };
      d.close = [&win] { win.open = false; };
      d.frame = [&win] { return std::optional<SU::Rect>(win.frame.rect()); };
      d.grip = [&win] { return win.frame.gripRect(); };
      d.setDock = [&win](std::optional<SU::Rect> r) { win.frame.placeIn(kWinW, kWinH, r, 400.f, 300.f, 100.f); };
      d.floatAt = [&win](SU::Vec2 at) { win.frame.undock(at); };
      d.frameState = [&win] { return &win.frame; };
      h2.add(d);
    };
    reg(wa, dh::Kind::Hierarchy, "Hierarchy");
    reg(wb, dh::Kind::Console, "Console");
    reg(wc, dh::Kind::Assets, "Assets");
    h2.beginFrame(area, kWinW, kWinH);
    h2.beginFrame(area, kWinW, kWinH);
    constexpr float kHeaderHalf = dh::kHeaderH * 0.5f;
    // Arrasta uma janela solta pelo grip ate (x, y) e solta la.
    auto dragTo = [&](W& win, float x, float y) {
      const SU::Rect g = win.frame.gripRect();
      const float gx = g.position.x + g.size.x * 0.5f, gy = g.position.y + g.size.y * 0.5f;
      (void)h2.onEvent(Button(true, gx, gy));
      (void)h2.onEvent(Motion(x, y, true));
      (void)h2.onEvent(Button(false, x, y));
      h2.beginFrame(area, kWinW, kWinH);
    };
    const SU::UIHandle idA = dh::idOf(dh::Kind::Hierarchy), idB = dh::idOf(dh::Kind::Console), idC = dh::idOf(dh::Kind::Assets);
    Check(h2.model().tabsOf(idA).size() == 3, "tres janelas abertas viram abas de uma folha");
    const auto leaves0 = h2.model().leaves();
    const SU::Rect leaf0 = leaves0.front().bounds;
    {
      const auto cells = h2.tabCells(leaves0.front());
      Check(cells.has_value() && cells->w.size() == 3, "barra de abas com tres abas");
      Check(cells.has_value() && cells->x1 <= leaf0.position.x + leaf0.size.x - dh::kCloseReserve + 0.01f, "abas terminam antes da borda direita da folha");
    }
    {
      const auto cells = h2.tabCells(leaves0.front());
      const float tx = cells->x(1) + dh::kTabGripW * 0.5f, ty = leaf0.position.y + dh::kHeaderH * 0.5f;
      Check(h2.onEvent(Button(true, tx, ty)), "grip da aba consome o clique");
      (void)h2.onEvent(Motion(tx + 40.f, 850.f, true));
      (void)h2.onEvent(Button(false, tx + 40.f, 850.f));
      h2.beginFrame(area, kWinW, kWinH);
      Check(h2.floating(idB) && !h2.model().contains(idB), "aba arrastada para fora do dock vira janela solta");
      Check(h2.model().tabsOf(idA).size() == 2, "as outras duas continuam em abas");
    }
    {
      // Janela solta com o grip exatamente sobre o grip da primeira aba (caso que antes pegava a aba de baixo).
      const auto cells = h2.tabCells(h2.model().leaves().front());
      const SU::Rect leaf = h2.model().leaves().front().bounds;
      const float tx = cells->x(0) + dh::kTabGripW * 0.5f, ty = leaf.position.y + dh::kHeaderH * 0.5f;
      const SU::Rect g = wb.frame.gripRect();
      wb.frame.undock({wb.frame.rect().position.x + (tx - (g.position.x + g.size.x * 0.5f)),
                       wb.frame.rect().position.y + (ty - (g.position.y + g.size.y * 0.5f))});
      h2.beginFrame(area, kWinW, kWinH);
      const SU::Rect g2 = wb.frame.gripRect();
      const float px = g2.position.x + g2.size.x * 0.5f, py = g2.position.y + g2.size.y * 0.5f;
      Check(h2.onEvent(Button(true, px, py)), "grip da janela solta consome o clique");
      const float cx = leaf.position.x + leaf.size.x * 0.5f, cy = leaf.position.y + leaf.size.y * 0.5f;
      (void)h2.onEvent(Motion(cx, cy, true));
      (void)h2.onEvent(Button(false, cx, cy));
      h2.beginFrame(area, kWinW, kWinH);
      Check(h2.model().contains(idB), "janela solta, solta no centro do dock, volta como aba");
      Check(h2.model().tabsOf(idA).size() == 3, "a folha volta a ter tres abas");
      Check(h2.model().contains(idA) && h2.model().contains(idC), "as outras abas continuam no dock");
    }
    // Folha que contem a aba `tab`. Quando uma borda divide o dock, o grupo de idA pode mudar de folha.
    auto leafOfTab = [&](SU::UIHandle tab) {
      for (const auto& l : h2.model().leaves()) {
        const std::vector<SU::UIHandle> t = h2.model().tabsOf(l.leaf);
        if (std::find(t.begin(), t.end(), tab) != t.end()) return l;
      }
      return h2.model().leaves().front();
    };
    // Arranca a aba `t` pela grip (ela vira janela solta). Funciona em qualquer folha: usa a posicao dela na barra.
    auto floatTab = [&](SU::UIHandle t) {
      const auto leaf = leafOfTab(t);
      const std::vector<SU::UIHandle> tabs = h2.model().tabsOf(leaf.leaf);
      const std::size_t i = static_cast<std::size_t>(std::find(tabs.begin(), tabs.end(), t) - tabs.begin());
      const auto cells = h2.tabCells(leaf);
      if (!cells) return t;   // folha sem faixa de abas (uma janela so): nada a arrancar; a verificacao acima falha
      const float tx = cells->x(i) + dh::kTabGripW * 0.5f, ty = leaf.bounds.position.y + dh::kHeaderH * 0.5f;
      (void)h2.onEvent(Button(true, tx, ty));
      (void)h2.onEvent(Motion(tx + 40.f, 850.f, true));
      (void)h2.onEvent(Button(false, tx + 40.f, 850.f));
      h2.beginFrame(area, kWinW, kWinH);
      return t;
    };
    auto floatLastTab = [&]() { return floatTab(h2.model().tabsOf(idA).back()); };
    {
      // Janela solta no centro do dock volta como aba (teste acima); agora ela flutua de novo e volta pelo titulo.
      const SU::UIHandle t = floatLastTab();
      Check(h2.floating(t), "outra aba solta tambem flutua");
      W& fw = t == idC ? wc : wb;
      const SU::Rect gA = leafOfTab(idA).bounds;
      dragTo(fw, gA.position.x + gA.size.x * 0.9f, gA.position.y + kHeaderHalf);
      Check(h2.model().contains(t) && h2.model().tabsOf(idA).size() == 3, "janela solta, solta no titulo de outra, vira aba");
    }
    {
      // Janela solta na borda esquerda da folha: divide o dock e a janela vira uma folha nova.
      const SU::UIHandle t = floatLastTab();
      W& fw = t == idC ? wc : wb;
      const SU::Rect gA = leafOfTab(idA).bounds;
      dragTo(fw, gA.position.x + 6.f, gA.position.y + gA.size.y * 0.5f);
      Check(h2.model().contains(t) && h2.model().leaves().size() == 2, "borda: divide a folha e a janela vira folha nova");
      Check(h2.model().tabsOf(idA).size() == 2, "a folha original mantem as outras duas abas");
    }
    {
      // A barra de abas continua trocando a aba ativa pelo clique no nome.
      const SU::Rect lf = leafOfTab(idA).bounds;
      const auto cells = h2.tabCells(leafOfTab(idA));
      const std::vector<SU::UIHandle> tabs = h2.model().tabsOf(idA);
      const float tx = cells->x(0) + dh::kTabPadX + dh::kTabGripW + 4.f, ty = lf.position.y + kHeaderHalf;
      (void)h2.onEvent(Button(true, tx, ty));
      (void)h2.onEvent(Button(false, tx, ty));
      Check(h2.model().active(tabs[0]), "clicar no nome da primeira aba a ativa");
    }
    {
      // Janela solta no centro da folha de idA: junta ao grupo como aba. A janela e a que a divisao da borda separou.
      const std::vector<SU::UIHandle> grupo = h2.model().tabsOf(idA);
      // A janela separada pela borda (fora do grupo) esta numa folha de uma aba so: nao tem faixa de abas, entao e
      // arrastada pelo grip do proprio quadro. A que ficou no grupo e a outra.
      const SU::UIHandle t = std::find(grupo.begin(), grupo.end(), idC) == grupo.end() ? idC : idB;
      {
        W& fo = t == idC ? wc : wb;
        const SU::Rect g = fo.frame.gripRect();
        const float gx = g.position.x + g.size.x * 0.5f, gy = g.position.y + g.size.y * 0.5f;
        (void)h2.onEvent(Button(true, gx, gy));
        (void)h2.onEvent(Motion(gx + 40.f, 850.f, true));
        (void)h2.onEvent(Button(false, gx + 40.f, 850.f));
        h2.beginFrame(area, kWinW, kWinH);
      }
      Check(h2.floating(t), "janela separada pela borda flutua de novo ao ser arrastada");
      W& fw = t == idC ? wc : (t == idB ? wb : wa);
      const SU::Rect gA = leafOfTab(idA).bounds;
      dragTo(fw, gA.position.x + gA.size.x * 0.5f, gA.position.y + gA.size.y * 0.5f);
      Check(h2.model().contains(t) && h2.model().tabsOf(idA).size() == 3, "solta no centro: volta ao grupo como aba");
    }
  }

  // 5. Scene ao iniciar (F3): no primeiro quadro a Scene e a aba ativa do grupo dela, mesmo com outra janela aberta
  //    fora do layout padrao (ex.: Narrative Controller). Depois disso a escolha de aba e do usuario: uma janela
  //    aberta mais tarde vira a aba ativa e a Scene nao volta sozinha.
  {
    struct W {
      wf::Frame frame;
      bool open = true;
    };
    W wScene, wGame, wConsole, wNarr, wLate;
    wLate.open = false;   // abre so depois do primeiro quadro
    dh::Host h3(text, sdl);
    auto reg = [&](W& win, dh::Kind k, const char* title) {
      dh::Window d;
      d.id = dh::idOf(k);
      d.title = [title] { return std::string(title); };
      d.open = [&win] { return win.open; };
      d.close = [&win] { win.open = false; };
      d.frame = [&win] { return std::optional<SU::Rect>(win.frame.rect()); };
      d.grip = [&win] { return win.frame.gripRect(); };
      d.setDock = [&win](std::optional<SU::Rect> r) { win.frame.placeIn(kWinW, kWinH, r, 400.f, 300.f, 100.f); };
      d.floatAt = [&win](SU::Vec2 at) { win.frame.undock(at); };
      d.frameState = [&win] { return &win.frame; };
      h3.add(d);
    };
    // A ordem importa: a janela extra e tratada depois da Scene e entra no grupo dela, o caso que escondia a Scene.
    reg(wGame, dh::Kind::Game, "Game");
    reg(wConsole, dh::Kind::Console, "Console");
    reg(wScene, dh::Kind::Scene, "Scene");
    reg(wNarr, dh::Kind::Narrative, "Narrative Controller");
    reg(wLate, dh::Kind::Settings, "Settings");
    const SU::UIHandle idScene = dh::idOf(dh::Kind::Scene), idNarr = dh::idOf(dh::Kind::Narrative), idLate = dh::idOf(dh::Kind::Settings);
    h3.beginFrame(area, kWinW, kWinH);
    Check(h3.model().contains(idScene) && h3.model().active(idScene), "ao iniciar: a Scene esta no dock e e a aba ativa");
    Check(h3.model().contains(idNarr) && !h3.model().active(idNarr), "ao iniciar: a janela extra entra no dock sem esconder a Scene");
    h3.beginFrame(area, kWinW, kWinH);
    Check(h3.model().active(idScene), "segundo quadro: a Scene continua ativa");
    wLate.open = true;
    h3.beginFrame(area, kWinW, kWinH);
    h3.beginFrame(area, kWinW, kWinH);
    Check(h3.model().contains(idLate) && h3.model().active(idLate) && !h3.model().active(idScene),
          "janela aberta depois vira a aba ativa: a selecao inicial da Scene vale uma vez so");
  }

  // 6. Q-190: so a vista visivel renderiza (main.cpp usa host.visible). Game na aba de tras ou fechada = invisivel; lado a lado = as duas.
  {
    struct W {
      wf::Frame frame;
      bool open = true;
    };
    W wScene, wGame;
    dh::Host h4(text, sdl);
    auto reg = [&](W& win, dh::Kind k, const char* title) {
      dh::Window d;
      d.id = dh::idOf(k);
      d.title = [title] { return std::string(title); };
      d.open = [&win] { return win.open; };
      d.close = [&win] { win.open = false; };
      d.frame = [&win] { return std::optional<SU::Rect>(win.frame.rect()); };
      d.grip = [&win] { return win.frame.gripRect(); };
      d.setDock = [&win](std::optional<SU::Rect> r) { win.frame.placeIn(kWinW, kWinH, r, 400.f, 300.f, 100.f); };
      d.floatAt = [&win](SU::Vec2 at) { win.frame.undock(at); };
      d.frameState = [&win] { return &win.frame; };
      h4.add(d);
    };
    reg(wScene, dh::Kind::Scene, "Scene");
    reg(wGame, dh::Kind::Game, "Game");
    const SU::UIHandle idS = dh::idOf(dh::Kind::Scene), idG = dh::idOf(dh::Kind::Game);
    h4.beginFrame(area, kWinW, kWinH);
    h4.beginFrame(area, kWinW, kWinH);
    for (int f = 0; f < 5; ++f) {   // varios quadros: a aba de tras nunca vira visivel sozinha
      h4.beginFrame(area, kWinW, kWinH);
      Check(h4.visible(idS, wScene.open) && !h4.visible(idG, wGame.open), "Game em aba de tras do grupo da Scene: nao visivel (0 desenho)");
    }
    h4.show(idG);
    h4.beginFrame(area, kWinW, kWinH);
    Check(h4.visible(idG, wGame.open) && !h4.visible(idS, wScene.open), "trocar de aba: so a Game fica visivel");
    wGame.open = false;
    Check(!h4.visible(idG, wGame.open), "Game fechada: nao visivel");
    wGame.open = true;
    Check(h4.showSideBySide(idS, idG), "lado a lado: o dock aceita");
    h4.beginFrame(area, kWinW, kWinH);
    Check(h4.visible(idS, wScene.open) && h4.visible(idG, wGame.open), "lado a lado: Scene e Game visiveis ao mesmo tempo");
  }

  testStatusBarGaps(text, sdl);
  testFloatingBarTwoRows();
  testHelpGlyphCentered(text);

  std::printf("\n%d de %d verificacoes passaram\n", gChecks - gFailures, gChecks);
  return gFailures == 0 ? 0 : 1;
}
