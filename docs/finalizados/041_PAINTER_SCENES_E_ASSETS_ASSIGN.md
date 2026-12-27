# PROCESSO 041 — Painter: BUG-034 (Scenes) e BUG-302 (Assets Assign)

- **Agente:** Painter (Leon)
- **Juiz:** Juiz-2 (`2bbc9d8d-7da7-4a0c-99ce-8954d69ea91f`)
- **Base:** `990c90c`
- **Plano:** `docs/painter/006_SCENES_E_ASSETS_ASSIGN.md`
- **Status:** APROVADO (AUDITORIA POS-ENTREGA DO JUIZ-2)

---

## 1. Escopo e Conformidade com as Leis

### Arquivos analisados (somente leitura)
- `apps/editor/scenes_spriteui.hpp` (1219 linhas — **Lei 13:** > 1.200 linhas, saldo de linhas da edicao sera `<= 0`)
- `apps/editor/assets_tips.hpp` (57 linhas)
- `apps/editor/assets_spriteui.cpp` (978 linhas)
- `apps/editor/editor_workspace_assets.cpp` (426 linhas)
- `apps/editor/dock_host.hpp`, `apps/editor/dock_layout.hpp`, `apps/editor/file_panel_colors.hpp`, `apps/editor/sui_palette.hpp`, `apps/editor/ui_style.hpp`
- `assets/lang/pt-BR.json`, `assets/lang/es.json`
- `apps/editor/tests/test_scenes_view.cpp`, `apps/editor/tests/test_assets_view.cpp`

### Funcoes > 80L (Lei 34 — INTACTAS)
Verificado via `python tools/leis/function_lines.py`:
- `apps/editor/scenes_spriteui.hpp`: `Frame` (112L), `handleClick` (82L), `addContent` (168L) — **nao serao tocadas**.
- `apps/editor/assets_spriteui.cpp`: `View::Frame` (122L), `View::handleClick` (108L), `View::addContent` (158L) — **nao serao tocadas**.
- `apps/editor/editor_workspace_assets.cpp`: `applyAssetsActions` (112L) — **nao sera tocada**.
- `apps/editor/tests/test_scenes_view.cpp`: `main` (254L) — **nao crescera** (o caso 11 sera extraido para `CheckToolbarWrap`, reduzindo `main()`).
- `apps/editor/tests/test_assets_view.cpp`: `main` (171L) — **nao crescera** (as 2 linhas finais serao substituidas por `return FinishAssetsViewTests();`, reduzindo `main()` em 1 linha).
- Arquivos de `039` e `040` — **nao serao tocados**.

### Funcoes editadas (todas <= 80L)
1. `apps/editor/scenes_spriteui.hpp`:
   - `buildTree()` (~45L): troca `toolbar` de `rowStyle(Theme::kButtonHeight)` para `wrapRowStyle()` e os 5 botoes (`new_`, `open_`, `save_`, `delete_`, `reload_`) de `shareButtonStyle()` para `fixedButtonStyle(Theme::kButtonWidth)`.
   - `setPanelSize(float width, float height)` (~8L -> ~13L): calcula o numero de linhas da `toolbar` para `width` (`perRow = max(1, floor((availW + kGapIn) / (kButtonWidth + kGapIn)))`) e soma `(rows - 1) * (Theme::kButtonHeight + Theme::kGapIn)` ao minimo `Theme::kMinPanelHeight`, mantendo `listBox_` com pelo menos `kMinRows` (3 linhas) quando a barra quebra.
   - Controle de linhas (Lei 13): o arquivo tem 1219 linhas; a edicao enxuga comentarios redundantes nas linhas alteradas para manter o total `<= 1219` linhas.
2. `apps/editor/tests/test_scenes_view.cpp`:
   - Nova funcao `CheckToolbarWrap(const editor::sui::TextAtlasSet&)` (`<= 50L`): recebe o antigo bloco 11 (reduzindo `main()` de ~254L para ~228L) e valida que:
     - em `280 px` e `340 px` (dock estreito): cada botao tem `96 x 32 px` (>= 24x24 px), quebra em multiplas linhas dentro da largura util do painel e sem sobreposicao;
     - em `680 px` (largura flutuante padrao): todos os 5 botoes ficam em 1 unica linha.
3. `apps/editor/tests/test_assets_view.cpp`:
   - Novas funcoes `CheckAssignTip()` (`<= 30L`) e `FinishAssetsViewTests()` (`<= 10L`): `main()` passa a terminar com `return FinishAssetsViewTests();` (reduzindo `main()` de 171L para 170L), e `CheckAssignTip()` valida `editor::assets_tips::Lookup("assign")` e `Lookup("add")` (confirmando que `"assign"` aponta para a lista da cena e nao para objeto selecionado).

---

## 2. Evidencias Tecnicas

### BUG-034 (Scenes — botoes cortados)
- Layout padrao (`apps/editor/dock_host.hpp:877` + `apps/editor/dock_layout.hpp:36`): `Scenes` fica na lateral esquerda com `kSideRatio = 0.22f`.
- Em `1280 x 720`: largura da folha = `281,6 px`; largura util interna = `281,6 - 2 - 24 = 255,6 px`.
- Com `rowStyle` + `shareButtonStyle()`, os 5 botoes recebem `(255,6 - 16) / 5 = 47,9 px` (`39,9 px` uteis para texto), cortando `"Apagar"`, `"Recarregar"`, `"Guardar"`, `"Eliminar"`, `"Recargar"`.
- Com `wrapRowStyle()` (ja presente em `scenes_spriteui.hpp:633-641`) + `fixedButtonStyle(Theme::kButtonWidth)` (`96.f` px -> `88.f` px uteis para texto), o maior rotulo (`"Recarregar"`, 10 caracteres em 12 px) cabe com folga em EN, PT-BR e ES, quebrando para 2-3 linhas em largura estreita e mantendo 1 linha em `680 px`.

### BUG-302 (Assets — botao Assign)
- `apps/editor/assets_spriteui.cpp:876`: `button(assign_, T("Assign to scene"));`
- `assets/lang/pt-BR.json:1307`: `"Assign to scene": "Atribuir à cena"` | `assets/lang/es.json:1286`: `"Assign to scene": "Asignar a la escena"`.
- `apps/editor/assets_tips.hpp:43`: `{"assign", "Adds the selected model or sound to the list of this scene, so it loads together with it."}`
- `assets/lang/pt-BR.json:1157`: `"Põe o modelo ou som selecionado na lista desta cena, para ele carregar junto com ela."`
- `assets/lang/es.json:1136`: `"Agrega el modelo o sonido seleccionado a la lista de esta escena, para que se cargue junto con ella."`
- `apps/editor/editor_workspace_assets.cpp:352-358`: `case A::Assign:` chama `ed.assignAsset(it->rel)` (adiciona `it->rel` em `sceneInfo.assets`).
- Conclusao: o codigo ja esta 100% consistente entre rotulo, dica, traducao e comportamento. Resta apenas o teste de regressao em `test_assets_view.cpp`.

### Acessibilidade (WCAG 2.2 AA)
- Alvos: `96 x 32 px` (>= 24 x 24 px).
- Contraste calculado nas 4 paletas (`sui_palette.hpp` + `file_panel_colors.hpp`): minimo `5,19:1` (`text/buttonPrimary` no Graphite) e maximo `16,54:1` (`text/panel` no Night) — todos >= `4,5:1`.

### Verificacoes ja executadas (sem build)
- `python tools/leis/check_laws.py`: `Divida conhecida (lei: casos): 13: 13, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`
- `python tools/leis/function_lines.py apps/editor/scenes_spriteui.hpp apps/editor/assets_spriteui.cpp apps/editor/editor_workspace_assets.cpp`: mapeadas todas as funcoes > 80L (nenhuma sera tocada).

---

## 3. Pedido ao Juiz-2
Solicito julgamento do plano `docs/painter/006_SCENES_E_ASSETS_ASSIGN.md` e autorizacao (`SENTENÇA: APROVADO`) para aplicar as edicoes em `apps/editor/scenes_spriteui.hpp`, `apps/editor/tests/test_scenes_view.cpp` e `apps/editor/tests/test_assets_view.cpp`.

---

## 4. Entrega e Verificacao Estatica Pos-Edicao

- `apps/editor/scenes_spriteui.hpp`: `1219L -> 1214L` (-5L, Lei 13 cumprida). Editadas apenas `buildTree()` e `setPanelSize()` (`<= 80L`).
- `apps/editor/tests/test_scenes_view.cpp`: extraida `CheckToolbarWrap()` (`40L`), `main()` reduzido de `254L` para `221L`.
- `apps/editor/tests/test_assets_view.cpp`: criadas `CheckAssignTip()` (`15L`) e `FinishAssetsViewTests()` (`5L`), `main()` reduzido de `171L` para `170L`.
- `python tools/leis/check_laws.py`: `Divida conhecida (lei: casos): 13: 13, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`
- `python tools/leis/function_lines.py apps/editor/scenes_spriteui.hpp apps/editor/tests/test_scenes_view.cpp apps/editor/tests/test_assets_view.cpp`: nenhuma funcao `> 80L` foi aumentada ou criada.
- `NAO VERIFICADO`: compilacao e execucao de `Editor.ScenesView` e `Editor.AssetsView` (proibido pelas regras deste ciclo).
