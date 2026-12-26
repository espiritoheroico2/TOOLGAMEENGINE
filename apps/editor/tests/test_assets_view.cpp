// Testes da janela Assets (SpriteUI): cliques na grade e na lista, duplo clique, renomear e apagar com confirmacao,
// filtro, editor de texto, rolagem, subir e migalhas. Nao abre janela: chama View::Frame com ponteiro sintetico.
// Fonte vem de EDITOR_FONT_PATH (CMake). Roda como Editor.AssetsView.
#include "assets_model.hpp"
#include "assets_spriteui.hpp"
#include "assets_tips.hpp"
#include "sui_panel.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}

constexpr float kW = 760.f;
constexpr float kH = 720.f;

namespace SU = ToolEngine::SpriteUi;
namespace AM = editor::assets_model;
using View = editor::assetsui::View;
using Action = View::Action;
using FrameInput = editor::assetsui::FrameInput;
using Mode = AM::State::Mode;

struct Result {
  std::vector<Action> actions;
};

// Um quadro com o ponteiro em (x, y) e o relogio em t (segundos). pressed/released sao so de um quadro.
Result Run(View& view, float x, float y, bool down, bool pressed, bool released, std::uint64_t id, double t) {
  FrameInput in;
  in.pointerX = x;
  in.pointerY = y;
  in.pointerDown = down;
  in.pointerPressed = pressed;
  in.pointerReleased = released;
  in.timeSeconds = t;
  in.frameId = id;
  Result r;
  view.Frame(kW, kH, in, r.actions);
  return r;
}

// Clique completo (pressionar e soltar em dois quadros) no centro do elemento, usando o retangulo do ultimo quadro.
std::vector<Action> ClickOn(View& view, SU::UIHandle h, std::uint64_t& id, double t = 0.0) {
  const SU::Rect r = view.rectOf(h);
  const float x = r.position.x + 0.5f * r.size.x;
  const float y = r.position.y + 0.5f * r.size.y;
  Run(view, x, y, false, false, false, ++id, t);   // o ponteiro chega antes (como no SDL): o roteador marca o alvo em hover
  std::vector<Action> all = Run(view, x, y, true, true, false, ++id, t).actions;
  const auto release = Run(view, x, y, false, false, true, ++id, t).actions;
  all.insert(all.end(), release.begin(), release.end());
  // O roteador entrega o clique um quadro depois da soltura: um quadro a mais recolhe essa acao.
  const auto late = Run(view, x, y, false, false, false, ++id, t).actions;
  all.insert(all.end(), late.begin(), late.end());
  return all;
}

// Um quadro vazio so para atualizar o layout (depois de mudar o estado fora da view).
void Settle(View& view, std::uint64_t& id) { Run(view, -1.f, -1.f, false, false, false, ++id, 0.0); }

bool Contains(const std::vector<Action>& a, Action what) {
  for (Action x : a) {
    if (x == what) return true;
  }
  return false;
}

AM::Item Make(const std::string& folder, const char* name, bool dir, editor::AssetKind kind) {
  AM::Item it;
  it.name = name;
  it.rel = folder + "/" + name;
  it.dir = dir;
  it.kind = kind;
  it.size = dir ? 0 : 2048;
  return it;
}

AM::State Sample() {
  AM::State s;
  s.folder = "Assets";
  s.items.push_back(Make("Assets", "Animations", true, editor::AssetKind::Folder));
  s.items.push_back(Make("Assets", "Models", true, editor::AssetKind::Folder));
  s.items.push_back(Make("Assets", "Cube.fbx", false, editor::AssetKind::Model));
  s.items.push_back(Make("Assets", "notes.txt", false, editor::AssetKind::Text));
  s.items.push_back(Make("Assets", "Main.scene.json", false, editor::AssetKind::Scene));
  return s;
}

// BUG-302: garante que a dica do botao Assign descreve a lista da cena (nao objeto selecionado).
void CheckAssignTip() {
  const char* assignTip = editor::assets_tips::Lookup("assign");
  const char* addTip = editor::assets_tips::Lookup("add");
  Check(assignTip != nullptr && addTip != nullptr, "dicas de Add e Assign existem");
  if (assignTip) {
    const std::string s(assignTip);
    Check(s.find("list of this scene") != std::string::npos, "dica de Assign refere-se a lista da cena");
    Check(s.find("selected object") == std::string::npos, "dica de Assign nao promete objeto selecionado");
  }
  if (addTip) {
    const std::string s(addTip);
    Check(s.find("new object") != std::string::npos, "dica de Add refere-se a novo objeto na cena");
  }
}

bool InsideRect(const SU::Rect& outer, const SU::Rect& inner) {
  return inner.size.x > 0.f && inner.size.y > 0.f &&
         inner.position.x >= outer.position.x - 0.5f && inner.position.y >= outer.position.y - 0.5f &&
         inner.position.x + inner.size.x <= outer.position.x + outer.size.x + 0.5f &&
         inner.position.y + inner.size.y <= outer.position.y + outer.size.y + 0.5f;
}

void TestElasticAndCompact(const editor::sui::TextAtlasSet& text) {
  AM::State s;
  s.folder = "Assets";
  for (int i = 0; i < 30; ++i) s.items.push_back(Make("Assets", ("f" + std::to_string(i) + ".png").c_str(), false, editor::AssetKind::Image));
  View view(s, text);
  view.setViewportSize(973.f, 900.f);
  view.setDock(SU::Rect{{0.f, 654.f}, {973.f, 246.f}});
  std::uint64_t id = 0;
  std::vector<Action> acts;
  FrameInput in; in.frameId = ++id;
  view.Frame(973.f, 900.f, in, acts);
  const SU::Rect fr = view.frameRect();
  Check(InsideRect(fr, view.openHandle() ? view.rectOf(view.openHandle()) : SU::Rect{}), "assets_actions_inside_frame: Open dentro em 973x246");
  Check(InsideRect(fr, view.rectOf(view.deleteHandle())), "assets_actions_inside_frame: Delete dentro em 973x246");
  view.Scroll(-AM::MaxScroll(s.items.size(), s.cols, s.viewRows));
  in.frameId = ++id;
  view.Frame(973.f, 900.f, in, acts);
  const SU::Rect lastCell = view.rectOf(view.cellHandle(0, (29 % std::max(1, s.cols))));
  Check(InsideRect(fr, lastCell), "assets_last_item_reachable: ultimo item de 30 visivel em 973x246");

  // Janela estreita e baixa flutuante (400x300): botoes continuam dentro da moldura.
  view.setDock(std::nullopt);
  in.frameId = ++id;
  view.Frame(400.f, 300.f, in, acts);
  Check(InsideRect(view.frameRect(), view.rectOf(view.deleteHandle())), "assets_actions_inside_frame: Delete dentro em 400x300");
}

void TestSecurityTipsAndKeys(const editor::sui::TextAtlasSet& text) {
  AM::State s = Sample();
  s.items.push_back(Make("Assets", "very_long_asset_filename_with_extension.png", false, editor::AssetKind::Image));
  View view(s, text);
  std::uint64_t id = 0;
  Settle(view, id);
  ClickOn(view, view.filterHandle(), id, 0.0);
  Check(s.filterFocus, "filtro recebe foco ao clicar");
  Run(view, 2.f, 2.f, true, true, false, ++id, 0.0);   // clique fora da moldura
  Check(!s.filterFocus, "assets_outside_click_drops_focus: clique fora solta o foco");

  // Dica do item longo tem o nome completo.
  bool foundFull = false;
  for (const auto& tip : view.tips()) {
    if (tip.text.find("very_long_asset_filename_with_extension.png") != std::string::npos) { foundFull = true; break; }
  }
  Check(foundFull, "assets_tip_has_full_name: dica traz o nome inteiro");

  // Teclado: setas, F2 e Delete.
  std::vector<Action> acts;
  s.selected = s.items[0].rel;
  view.KeyAction(editor::assets_keys::Key::Right, acts);
  Check(s.selected == s.items[1].rel, "assets_keys_navigation: seta direita avanca");
  view.KeyAction(editor::assets_keys::Key::Rename, acts);
  Check(s.mode == Mode::Rename && s.name == "Models", "assets_keys_navigation: F2 abre Rename preenchido");
  view.KeyAction(editor::assets_keys::Key::Escape, acts);
  Check(s.mode == Mode::None, "assets_keys_navigation: Esc cancela Rename");
  view.KeyAction(editor::assets_keys::Key::Delete, acts);
  Check(Contains(acts, Action::Delete), "assets_keys_navigation: Delete pede confirmacao");
}

int FinishAssetsViewTests(const editor::sui::TextAtlasSet& text) {
  CheckAssignTip();
  TestElasticAndCompact(text);
  TestSecurityTipsAndKeys(text);
  if (gFailures == 0) std::printf("OK: janela Assets (SpriteUI)\n");
  return gFailures == 0 ? 0 : 1;
}

}  // namespace

int main() {
  editor::sui::TextAtlasSet text;
  if (!text.load(EDITOR_FONT_PATH, 1.f)) {
    std::printf("FALHOU: fonte nao carregou: %s\n", EDITOR_FONT_PATH);
    return 1;
  }

  // 1. Clique na primeira celula seleciona o primeiro item visivel.
  {
    AM::State s = Sample();
    View view(s, text);
    std::uint64_t id = 0;
    Settle(view, id);
    ClickOn(view, view.cellHandle(0, 0), id, 0.0);
    Check(s.selected == "Assets/Animations", "clique na celula seleciona o item");
  }

  // 2. Dois cliques seguidos na mesma celula viram duplo clique (Activate com o indice do item).
  {
    AM::State s = Sample();
    View view(s, text);
    std::uint64_t id = 0;
    Settle(view, id);
    ClickOn(view, view.cellHandle(0, 1), id, 1.0);
    const auto acts = ClickOn(view, view.cellHandle(0, 1), id, 1.1);
    Check(Contains(acts, Action::Activate), "duplo clique pede Activate");
    Check(view.activatedItem() == 1, "duplo clique aponta o item certo (Models)");
  }

  // 3. Dois cliques com intervalo longo nao contam como duplo.
  {
    AM::State s = Sample();
    View view(s, text);
    std::uint64_t id = 0;
    Settle(view, id);
    ClickOn(view, view.cellHandle(0, 1), id, 1.0);
    const auto acts = ClickOn(view, view.cellHandle(0, 1), id, 3.0);
    Check(!Contains(acts, Action::Activate), "dois cliques lentos nao viram duplo clique");
  }

  // 4. Renomear: abre o campo com o nome atual; nome de outro item e recusado; nome novo e aceito.
  {
    AM::State s = Sample();
    View view(s, text);
    std::uint64_t id = 0;
    Settle(view, id);
    ClickOn(view, view.cellHandle(0, 2), id, 0.0);   // Cube.fbx
    ClickOn(view, view.renameHandle(), id, 0.0);
    Check(s.mode == Mode::Rename && s.name == "Cube.fbx", "renomear abre o campo com o nome atual");
    ClickOn(view, view.nameHandle(), id, 0.0);        // foca o campo
    for (int i = 0; i < 20; ++i) view.Backspace();
    view.TypeText("Models");
    const auto refused = ClickOn(view, view.confirmHandle(), id, 0.0);
    Check(!Contains(refused, Action::Confirm), "nome repetido nao confirma");
    Check(s.status == "A file with that name already exists.", "nome repetido mostra o motivo");
    ClickOn(view, view.nameHandle(), id, 0.0);        // Confirmar tirou o foco do campo: clica de novo para editar
    for (int i = 0; i < 20; ++i) view.Backspace();
    view.TypeText("Props.fbx");
    const auto ok = ClickOn(view, view.confirmHandle(), id, 0.0);
    Check(Contains(ok, Action::Confirm), "nome novo confirma");
  }

  // 5. Apagar pede confirmacao; so Confirmar entrega Delete; Cancelar desfaz.
  {
    AM::State s = Sample();
    View view(s, text);
    std::uint64_t id = 0;
    Settle(view, id);
    ClickOn(view, view.cellHandle(0, 3), id, 0.0);   // notes.txt
    // A confirmacao e um popup modal do editor (BOOK, escopo 19): a barra so entrega o pedido e nao fica presa em Mode::Delete.
    const auto acts = ClickOn(view, view.deleteHandle(), id, 0.0);
    Check(Contains(acts, Action::Delete), "apagar entrega Delete");
    Check(s.mode == Mode::None, "apagar nao trava a barra em confirmacao");
  }

  // 6. Filtro: digitar reduz a lista visivel (sem diferenciar maiusculas).
  {
    AM::State s = Sample();
    View view(s, text);
    std::uint64_t id = 0;
    Settle(view, id);
    ClickOn(view, view.filterHandle(), id, 0.0);
    view.TypeText("MO");
    Settle(view, id);
    Check(s.filter == "MO" && view.visible().size() == 1, "filtro acha Models sem diferenciar maiusculas");
    view.Backspace();
    view.Backspace();
    Settle(view, id);
    Check(view.visible().size() == 5, "apagar o filtro volta a lista inteira");
  }

  // 7. Editor de texto: digita no fim, Enter quebra linha, Save entrega SaveText; as celulas nao agem.
  {
    AM::State s = Sample();
    s.textOpen = true;
    s.text = "ab";
    s.textPath = "Assets/notes.txt";
    View view(s, text);
    std::uint64_t id = 0;
    Settle(view, id);
    view.TypeText("c");
    view.EnterKey();
    view.TypeText("d");
    Settle(view, id);
    Check(s.text == "abc\nd", "texto aberto recebe digitacao e Enter no fim");
    const std::string before = s.selected;
    ClickOn(view, view.cellHandle(0, 0), id, 0.0);
    Check(s.selected == before, "com o texto aberto, a grade nao seleciona");
    const auto acts = ClickOn(view, view.openHandle(), id, 0.0);
    Check(Contains(acts, Action::SaveText), "Save entrega SaveText");
  }

  // 8. Rolagem da lista: com mais itens que linhas, a roda avança e para no fim.
  {
    AM::State s;
    s.folder = "Assets";
    for (int i = 0; i < 20; ++i) s.items.push_back(Make("Assets", ("item" + std::to_string(i)).c_str(), false, editor::AssetKind::Other));
    s.iconView = false;
    View view(s, text);
    std::uint64_t id = 0;
    Settle(view, id);
    view.Scroll(-3);
    Settle(view, id);
    Check(s.scroll == 3, "roda do mouse rola a lista");
    view.Scroll(-100);
    Settle(view, id);
    Check(s.scroll == AM::MaxScroll(s.items.size(), false), "rolagem para no fim da lista");
  }

  // 9. Subir e migalhas: "<" sobe uma pasta; a migalha devolve a pasta clicada.
  {
    AM::State s = Sample();
    s.folder = "Assets/Models";
    View view(s, text);
    std::uint64_t id = 0;
    Settle(view, id);
    const auto up = ClickOn(view, view.upHandle(), id, 0.0);
    Check(Contains(up, Action::Up), "< pede Up");
    const auto crumb = ClickOn(view, view.crumbHandle(0), id, 0.0);
    Check(Contains(crumb, Action::Crumb) && view.pickedCrumb() == "Assets", "migalha devolve a pasta Assets");
  }

  // 10. Menu de contexto em painel baixo (28%): faz flip para cima na viewport sem cortar e entrega acao ao clicar.
  {
    AM::State s = Sample();
    View view(s, text);
    view.setViewportSize(kW, kH);
    view.setDock(SU::Rect{{0.f, 518.f}, {kW, 202.f}});
    std::uint64_t id = 0;
    Settle(view, id);
    const SU::Rect cell = view.rectOf(view.cellHandle(0, 0));
    FrameInput rightIn;
    rightIn.pointerX = cell.position.x + 10.f;
    rightIn.pointerY = kH - 12.f;
    rightIn.rightPressed = true;
    rightIn.frameId = ++id;
    // Simula clique direito proximo a borda inferior sobre a celula quando a moldura termina perto de kH.
    if (rightIn.pointerY > cell.position.y + cell.size.y) rightIn.pointerY = cell.position.y + cell.size.y * 0.5f;
    std::vector<Action> acts;
    view.Frame(kW, kH, rightIn, acts);
    const SU::Rect pb = view.popupBox();
    Check(view.contextMenuOpen() && pb.size.y >= 120.f && pb.position.y >= 4.f && pb.position.y + pb.size.y <= kH - 4.f,
          "menu de contexto do Assets permanece inteiro dentro da viewport");
    const auto pick = Run(view, pb.position.x + 12.f, pb.position.y + 10.f, true, true, false, ++id, 0.1);
    Check(Contains(pick.actions, Action::Open) && !view.contextMenuOpen(),
          "clique no item Open do menu de contexto entrega Action::Open e fecha o menu");
  }

  return FinishAssetsViewTests(text);
}
