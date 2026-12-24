// Testes da casca 4-zonas, registro unico de ferramentas por dados e UndoStack (tool_editor_shell.hpp, plano 53).
#include "test_summary.hpp"
#include "tool_editor_shell.hpp"

#include <cstdio>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    ++gFailures;
    std::printf("FALHOU: %s\n", what);
  }
}

namespace ts = editor::tool_shell;

} // namespace

int main() {
  // 1) Layout 4-zonas com painel inferior aberto e recolhido.
  {
    const ts::Box win{0.f, 0.f, 900.f, 600.f};
    const ts::ShellLayout open = ts::computeLayout(win, true);
    Check(open.showLeft && open.showRight && open.showBottom && open.bottomOpen, "layout 900x600 aberto mostra todas as zonas");
    Check(open.viewport.w > 400.f && open.viewport.h > 300.f, "viewport central tem area util ampla");
    Check(open.left.x == 0.f && open.viewport.x == open.left.w, "esquerda precede a viewport sem sobrepor");
    Check(open.right.x == open.viewport.x + open.viewport.w, "direita encosta na borda direita da viewport");
    Check(open.bottomBody.h > 40.f, "painel inferior aberto possui corpo util");

    const ts::ShellLayout closed = ts::computeLayout(win, false);
    Check(!closed.bottomOpen && closed.bottomBody.empty(), "painel inferior recolhido esconde o corpo");
    Check(closed.viewport.h > open.viewport.h, "recolher o painel inferior devolve altura a viewport");

    // Janela muito estreita: protege a viewport escondendo laterais antes de zerar largura.
    const ts::ShellLayout tiny = ts::computeLayout({0.f, 0.f, 220.f, 180.f}, true);
    Check(tiny.viewport.w >= 140.f && tiny.viewport.h > 0.f, "janela estreita protege largura/altura da viewport");
  }

  // 2) Registro unico de ferramentas: validacao, filtragem por zona, tooltip e atalhos.
  {
    const ts::ToolSpec specs[] = {
      {1, ts::Zone::Top,    "File",  "Save",    0, "Ctrl+S",  ts::ToolKind::File, true},
      {2, ts::Zone::Left,   "Topo",  "Extrude", 1, "E",       ts::ToolKind::Manipulation, true},
      {3, ts::Zone::Bottom, "Paint", "Brush",   2, "Shift+B", ts::ToolKind::Paint, true},
    };
    Check(ts::validateRegistry(specs, 3), "registro valido passa na checagem de integridade");
    Check(ts::toolsInZone(specs, 3, ts::Zone::Left).size() == 1, "filtro por zona esquerda retorna apenas 1 item");
    Check(ts::formatTooltip("Extrudar", specs[1]) == "Extrudar (E)", "tooltip inclui atalho entre parenteses");
    Check(ts::matchToolShortcut(specs, 3, "s", true, false, false) == 1, "atalho Ctrl+S resolve ferramenta Save");
    Check(ts::matchToolShortcut(specs, 3, "E", false, false, false) == 2, "atalho E resolve ferramenta Extrude");
    Check(ts::matchToolShortcut(specs, 3, "b", false, true, false) == 3, "atalho Shift+B resolve ferramenta Brush");
    Check(ts::matchToolShortcut(specs, 3, "E", true, false, false) == -1, "modificador extra nao dispara atalho errado");

    // Regra da secao 0: manipulacao no painel direito deve falhar validacao.
    const ts::ToolSpec bad[] = {{1, ts::Zone::Right, "Err", "Bad", 0, "", ts::ToolKind::Manipulation, true}};
    Check(!ts::validateRegistry(bad, 1), "manipulacao na direita e rejeitada pelo validador");
  }

  // 2b) Barra esquerda: todas as ferramentas cabem numa janela de 900 px (as duas ultimas sumiam).
  {
    std::vector<ts::ToolSpec> many;
    for (int i = 0; i < 17; ++i) many.push_back({i + 1, ts::Zone::Left, i < 2 ? "A" : i < 5 ? "B" : i < 11 ? "C" : "D", "T", 0, "", ts::ToolKind::Manipulation, true});
    const auto tools = ts::toolsInZone(many.data(), many.size(), ts::Zone::Left);
    const auto used = [&](const ts::LeftBar& m) { return 2.f * m.pad + 17.f * m.size + 16.f * m.gap + 3.f * m.sep; };
    const ts::LeftBar low = ts::fitLeftBar(tools, 509.f), high = ts::fitLeftBar(tools, 900.f);
    Check(used(low) <= 509.f && low.size >= 20.f, "barra esquerda: 17 ferramentas cabem em 509 px, legiveis");
    Check(high.size == 28.f && used(high) <= 900.f, "barra esquerda: com espaco, tamanho cheio");
    Check(ts::fitLeftBar(tools, 50.f).size == ts::kLeftBarMin, "barra esquerda: ha um tamanho minimo");
  }

  // 3) Pilha generica de Undo/Redo.
  {
    ts::UndoStack<int> u(2);
    int val = 10;
    u.push(val); val = 20;
    u.push(val); val = 30;
    u.push(val); val = 40; // respeita teto de 2 passos (descarta 10)
    Check(u.undoCount() == 2 && u.canUndo() && !u.canRedo(), "UndoStack respeita limite maximo");
    Check(u.undo(val) && val == 30 && u.canRedo(), "primeiro undo volta para 30");
    Check(u.undo(val) && val == 20, "segundo undo volta para 20");
    Check(!u.undo(val) && val == 20, "terceiro undo nao passa do limite");
    Check(u.redo(val) && val == 30, "redo restaura 30");
    u.push(val); val = 99;
    Check(!u.canRedo(), "nova edicao limpa ramo de redo");
  }

  std::printf("[tool-editor-shell] resultados\n");
  return editor::tests::finish(gFailures);
}
