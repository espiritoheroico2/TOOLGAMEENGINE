PLANO 006 — Scenes (BUG-034) e Assets Assign (BUG-302)
Base: commit 990c90c | Data: 2026-12-26 | Autor: Painter (Leon)

RESUMO:
1. Na janela Cenas (BUG-034), os cinco botoes da barra de acoes (Novo, Abrir, Salvar, Apagar, Recarregar) eram espremidos numa unica linha quando a janela estava acoplada na barra lateral estreita, cortando os textos em portugues e espanhol. A correcao usa a linha com quebra automatica ja existente no arquivo e largura fixa de 96 px por botao.
2. Na janela Assets (BUG-302), a verificacao no codigo mostrou que o rotulo ("Assign to scene" / "Atribuir a cena") e a dica ("Adds the selected model or sound to the list of this scene...") ja correspondem ao comportamento real (adicionar a lista da cena). Vamos proteger esse alinhamento com teste de regressao.

USO:
- Janela Cenas: usuario abre o painel acoplado na lateral esquerda (22% da largura da tela, ~282 px em 1280x720) para criar, abrir, salvar, apagar ou recarregar cenas. Hoje os 5 botoes dividem ~255 px (~48 px cada), cortando "Apagar", "Recarregar", "Guardar", "Eliminar" e "Recargar".
- Janela Assets: usuario seleciona um modelo ou som e passa o mouse em "Assign to scene" para ler o que o botao faz antes de clicar.

O QUE JA ESTA BOM:
- `apps/editor/scenes_spriteui.hpp`: `wrapRowStyle()` (linhas 633-641) ja existe pronto; `Theme::kButtonWidth = 96.f` e `kButtonHeight = 32.f` respeitam alvo >= 24x24 px; `file_panel_colors.hpp` ja entrega contraste >= 4,5:1 em todas as 4 paletas.
- `apps/editor/assets_tips.hpp:43`, `assets_spriteui.cpp:876`, `editor_workspace_assets.cpp:352-358` e `assets/lang/{pt-BR,es}.json`: BUG-302 ja esta alinhado entre rotulo, dica, traducao e acao (`ed.assignAsset`).

ACHADOS:
1. BUG-034 — gravidade: atrapalha — o usuario ve botoes cortados ("Apa...", "Reca...", "Gua...") na largura padrao do dock lateral — prova: `apps/editor/dock_layout.hpp:36` (`kSideRatio = 0.22f` -> ~282 px em 1280 px), `apps/editor/scenes_spriteui.hpp:534-540` (`toolbar` usa `rowStyle` + `shareButtonStyle()`, resultando em ~48 px por botao).
2. BUG-034 (altura minima) — gravidade: incomoda — se `toolbar` quebrar para 2 linhas (+36 px) sem ajuste na altura minima em `setPanelSize`, a lista de cenas pode ficar com menos de `kMinRows` (3 linhas) em janelas baixas — prova: `apps/editor/scenes_spriteui.hpp:658-665` (`setPanelSize`) e `Theme::kMinPanelHeight` (`440.f`).
3. BUG-302 — gravidade: ja resolvido no codigo — `assets_spriteui.cpp:876` usa `T("Assign to scene")`, `assets_tips.hpp:43` descreve a lista da cena, `pt-BR.json:1157` / `es.json:1136` traduzem fielmente, e `editor_workspace_assets.cpp:354` chama `ed.assignAsset(it->rel)`. Falta apenas teste de regressao para impedir retorno do bug.

PROPOSTA:
Hoje (dock 282-340 px):
+------------------------------------+
| [Novo][Abri][Salv][Apag][Reca]     |  <- espremidos (~48-59 px), textos cortados
+------------------------------------+

Novo (dock 282-340 px):
+------------------------------------+
| [  Novo  ] [  Abrir ] [ Salvar ]   |  <- 96 x 32 px cada, sem corte
| [ Apagar ] [Recarregar]            |  <- quebra automatica (wrapRowStyle)
+------------------------------------+
(Na largura flutuante de 680 px, os 5 botoes continuam em 1 linha: 5*96 + 16 = 496 <= 656 px.)

PLANO PEQUENO:
1. Em `apps/editor/scenes_spriteui.hpp`:
   - `buildTree()` (:534-540): trocar `rowStyle(Theme::kButtonHeight)` por `wrapRowStyle()` e `shareButtonStyle()` por `fixedButtonStyle(Theme::kButtonWidth)` nos 5 botoes (`new_`, `open_`, `save_`, `delete_`, `reload_`).
   - `setPanelSize()` (:658-665): somar `(rows - 1) * (Theme::kButtonHeight + Theme::kGapIn)` ao minimo `Theme::kMinPanelHeight` quando `width` exigir quebra de linha na `toolbar`. Manter total do arquivo <= 1219 linhas (Lei 13: arquivo > 1.200 linhas nao cresce).
   - Teste: `apps/editor/tests/test_scenes_view.cpp` — extrair o caso 11 de `main()` para a funcao auxiliar `CheckToolbarWrap(const editor::sui::TextAtlasSet&)` (`<= 80L`), diminuindo `main()` (Lei 34), validando larguras `340 px`, `280 px` e `680 px`.
   - Custo esperado: zero (apenas layout estatico na arvore ja existente).
   - Como reverter: restaurar `rowStyle` e `shareButtonStyle()` em `buildTree()` e `setPanelSize()`.
2. Em `apps/editor/tests/test_assets_view.cpp`:
   - Criar `CheckAssignTip()` (`<= 30L`) e `FinishAssetsViewTests()` (`<= 10L`) chamando `CheckAssignTip()`, substituindo as 2 linhas finais de `main()` por `return FinishAssetsViewTests();` (assim `main()` diminui em 1 linha, cumprindo a Lei 34). Validar `editor::assets_tips::Lookup("assign")` e `Lookup("add")` para `BUG-302`.
   - Custo esperado: zero em runtime (apenas teste unitario).
   - Como reverter: remover o bloco de teste adicionado.

ACESSIBILIDADE:
- Alvos: cada botao da toolbar em `Scenes` passa a ter `96 x 32 px` (>= 24 x 24 px WCAG 2.2 AA) em qualquer largura de janela.
- Contraste WCAG 2.2 AA calculado nas 4 paletas (`sui_palette.hpp` + `file_panel_colors.hpp`):
  - Dark blue: texto/botao = 11,21:1 | texto/primario = 5,36:1 | texto/perigo = 8,02:1
  - Graphite: texto/botao = 10,90:1 | texto/primario = 5,19:1 | texto/perigo = 7,77:1
  - Light: texto/botao = 14,54:1 | texto/primario = 7,42:1 | texto/perigo = 9,30:1
  - Night: texto/botao = 12,46:1 | texto/primario = 5,23:1 | texto/perigo = 8,28:1
  Todos >= 4,5:1.
- Foco/teclado e tooltips mantidos intactos.

CUSTO:
- Estatico: +0 alocacoes, +0 draw calls.
- Medicao em runtime: NAO VERIFICADO (regra sem builds automaticas neste ciclo).

PERGUNTAS AO JOAO:
Nenhuma (BUG-034 tem solucao direta com `wrapRowStyle()` ja existente; BUG-302 ja esta alinhado no codigo atual).

NAO VERIFICADO:
- Compilacao e execucao de `Editor.ScenesView` e `Editor.AssetsView` (proibido rodar build/binarios neste ciclo).
- Captura visual de tela em PT-BR/ES/EN (sem execucao do binario).

ENTREGA:
- Commit-base: `990c90c`
- Arquivos editados:
  - `apps/editor/scenes_spriteui.hpp` (1219L -> 1214L): `buildTree()` (:534-540) e `setPanelSize()` (:645-656)
  - `apps/editor/tests/test_scenes_view.cpp`: `CheckToolbarWrap()` (:120-159) e `main()` (254L -> 221L)
  - `apps/editor/tests/test_assets_view.cpp`: `CheckAssignTip()` (:98-112), `FinishAssetsViewTests()` (:114-118) e `main()` (171L -> 170L)
- Decisoes: usado `wrapRowStyle()` ja existente em `scenes_spriteui.hpp` + `fixedButtonStyle(96.f)` e ajuste de altura minima em `setPanelSize()`; `BUG-302` ja estava alinhado no runtime e recebeu teste de regressao.
- Riscos: compilacao e execucao dos binarios de teste nao executadas neste ciclo (regra sem builds automaticas).
- Como reverter: reverter as edicoes nos 3 arquivos acima (`git checkout -- apps/editor/scenes_spriteui.hpp apps/editor/tests/test_scenes_view.cpp apps/editor/tests/test_assets_view.cpp` pelo operador).
