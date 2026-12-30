# Processo 106 — Painter: Mesh Editor (Selecao e Visibilidade)

Papel: Painter (`.claude/agents/painter.md`). Escopo: `Select None`, `Hide`, `Unhide` e `Isolate` no Mesh Editor (`docs/processos/002_MESH_EDITOR_FLUXO.md:15-16`).

## 1. Problema e prova no codigo

| Operacao | Modelo puro | ID / Dispatch no host | UI / Atalho / Visibilidade |
|---|---|---|---|
| `Select None` | **Existe** (`mesh_edit.hpp:97`, `mesh_edit_session.hpp:124`) | **Existe** (`mesh_editor_panel.hpp:76`, `editor_view_mesh.cpp:498`) | **Falta** botao e atalho `Alt+A` em `toolRegistry()` (`mesh_editor_panel.hpp:132-167`) |
| `Hide` | **Existe** (`mesh_edit.hpp:104-107`) | **So ID** (`mesh_editor_panel.hpp:81`); sem case em `editor_view_mesh.cpp:491-509` | **Falta** estado `hidden`, filtro no overlay/pick, botao, icone e atalho `H` |
| `Unhide` | **Existe** (`mesh_edit.hpp:108`) | **So ID** (`mesh_editor_panel.hpp:82`); sem case em `editor_view_mesh.cpp:491-509` | **Falta** estado `hidden`, botao, icone, estado desabilitado e atalho `Alt+H` |
| `Isolate` | **Existe** (`mesh_edit.hpp:109-112`) | **So ID** (`mesh_editor_panel.hpp:83`); sem case em `editor_view_mesh.cpp:491-509` | **Falta** estado `hidden`, filtro no overlay/pick, botao, icone e atalho `Shift+H` |

Outras provas: `editor_state.hpp:239-240` guarda `meshSel[3]`, sem mascara de ocultos (arquivo tem 1.194 linhas, limite Lei 13 = 1.200). `buildMeshOverlay` (`editor_view_mesh.cpp:36-131`) e `mesh_face_pick::triangleAt` (`mesh_face_pick.hpp:24-45`) nao filtram ocultos. `isActionEnabled` (`mesh_editor_panel.hpp:338-343`) so checa `canUndo`, `canRedo`, `canExtrude` e `hasMesh`. `tool_icons.hpp:20-73` nao tem icones de `SelectNone`, `Hide`, `Unhide` e `Isolate`.

## 2. Quem produz e quem consome o dado

- **Produtores:** cliques em `buildLeftBar` (`mesh_editor_panel.hpp:442-469`) e atalhos em `handleKeyEvent` -> `actionForKey` (`mesh_editor_panel_events.hpp:14-18`, `mesh_editor_panel.hpp:265-269`) geram `Requests::action`.
- **Estado (fonte unica):** novo `editor::mesh_vis::State` (em arquivo proprio, 1 membro em `Editor`) guarda `hidden[3]`, `owner` e pilha de desfazer sincronizada com `meshStep` (`mesh_edit_session.hpp:355-366`). `applyMeshSelAction` (`editor_view_mesh.cpp:491-509`) muta `ed.meshSel` e `ed.meshVis`.
- **Consumidores:** `drawMeshSui` (`editor_view_mesh.cpp:259-269`) preenche `Values::{hasSelection, hasHidden, hiddenCount, canUndo, canRedo}`; `buildMeshOverlay` (`editor_view_mesh.cpp:80-131`) e `mesh_face_pick::triangleAt` ocultam elementos escondidos; `MeshEditorPanel::isActionEnabled` controla estado desabilitado; `buildViewportCornerStats` (`mesh_editor_panel.hpp:644-654`) exibe contagem de ocultos (`| H:N`).

## 3. Mudanca minima, arquivo por arquivo, com assinaturas

**Plano visual curto (SpriteUI — Trilogia `L2_Prancha_01/02/03/04/06`, `L3_Prancha_05`):**
- Wireframe `Zone::Left` hoje: `[Select All (A)] [Invert (Ctrl+I)] --- [Move (G)] ...`
- Proposto: `[Select All (A)] [Select None (Alt+A)] [Invert (Ctrl+I)] --- [Hide (H)] [Unhide (Alt+H)] [Isolate (Shift+H)] --- [Move (G)] ...` (grupos `"Sel"` e `"Vis"` em `toolRegistry()`, unica fonte de botoes, tooltips e atalhos; `fitLeftBar` em `tool_editor_shell.hpp:170` ajusta altura; alvos 28x28 >= 24px WCAG em tela padrao; estados normal/hover/ativo/desabilitado via `pf_.colors`).
- **Atalhos:** `Select None` = `Alt+A`; `Hide Selected` = `H`; `Unhide All` = `Alt+H`; `Isolate` = `Shift+H` (sem conflito em `mesh_editor_panel.hpp:132-167`).
- **Estado desabilitado:** `kActSelectNone`, `kActHideSel`, `kActIsolateSel` exigem `v.hasMesh && v.hasSelection`; `kActUnhideAll` exige `v.hasMesh && v.hasHidden`. Atalho em estado desabilitado nao grava passo de Undo.
- **Desfazer:** `mesh_vis::State` mantem `tool_shell::UndoStack<Snapshot>` (32 passos) e registro de ordem (`Mesh` vs `Vis`) para `Ctrl+Z`/`Ctrl+Y` (`meshStep`) desfazerem na ordem exata sem tocar no historico OBJ.

Arquivos (todos <= 1.200 linhas; funcoes <= 80 linhas):
1. **`apps/editor/mesh_edit_visibility.hpp` (novo, ~75L):**
   - `struct Snapshot { std::array<std::vector<std::uint8_t>, 3> sel, hidden; };`
   - `struct State { tool::Entity owner{}; std::vector<std::uint8_t> hidden[3]; tool_shell::UndoStack<Snapshot> undo{32}; std::vector<std::uint8_t> order, redoOrder; void syncOwner(tool::Entity e); bool anyHidden(int mode) const; std::size_t hiddenCount(int mode) const; void pushStep(const std::vector<std::uint8_t>(&sel)[3]); bool step(int dir, std::vector<std::uint8_t>(&sel)[3]); };`
   - `inline void hideAndClearSel(std::vector<std::uint8_t>& sel, std::vector<std::uint8_t>& hidden);`
   - `inline void isolateAndClearHidden(std::vector<std::uint8_t>& sel, std::vector<std::uint8_t>& hidden);`
   - `inline void selectAllVisible(std::vector<std::uint8_t>& sel, const std::vector<std::uint8_t>& hidden, std::size_t total);`
   - `inline void selectInvertVisible(std::vector<std::uint8_t>& sel, const std::vector<std::uint8_t>& hidden, std::size_t total);`
2. **`apps/editor/editor_state.hpp` (+2L -> 1.196L, <= 1.200L):** incluir `"mesh_edit_visibility.hpp"` e declarar `mesh_vis::State meshVis;` ao lado de `meshSel[3]` (`:240`).
3. **`apps/editor/tool_icons.hpp` (+28L):** adicionar `SelectNone`, `Hide`, `Unhide`, `Isolate` em `enum class Icon` (`:20-73`) e seus desenhos vetoriais (keylines 24dp, `L3_Prancha_05`) em `drawIcon`.
4. **`apps/editor/mesh_editor_panel.hpp` (+18L -> 965L):**
   - Em `toolRegistry()` (`:143-145`): adicionar `kActSelectNone` (`"Sel"`, `"Select None"`, `Alt+A`), `kActHideSel` (`"Vis"`, `"Hide Selected"`, `H`), `kActUnhideAll` (`"Vis"`, `"Unhide All"`, `Alt+H`), `kActIsolateSel` (`"Vis"`, `"Isolate"`, `Shift+H`).
   - Em `Values` (`:184`): `bool hasSelection = false, hasHidden = false; std::size_t hiddenCount = 0;`.
   - Em `isActionEnabled` (`:338-343`): checar `hasSelection` e `hasHidden`. Em `buildViewportCornerStats` (`:644-654`): concatenar `" | H:" + std::to_string(v.hiddenCount)` se `> 0`.
5. **`apps/editor/mesh_face_pick.hpp` (+5L -> 54L):** `std::vector<std::uint8_t> hidden;` em `Data` e pular triangulo oculto em `triangleAt` (`:31`).
6. **`apps/editor/editor_view_mesh.cpp` (+38L -> 727L) e `apps/editor/mesh_edit_session.hpp` (+10L -> 501L):**
   - `applyMeshSelAction` (`:491-509`): tratar `kActHideSel`, `kActUnhideAll`, `kActIsolateSel`; em `SelectAll`/`SelectInvert` usar `selectAllVisible`/`selectInvertVisible`; registrar passo em `ed.meshVis.pushStep`.
   - `buildMeshOverlay` (`:80-131`): pular vertices/arestas/faces ocultos e passar `v.faces.hidden`.
   - `drawMeshSui` (`:259-269`): preencher `hasSelection`, `hasHidden`, `hiddenCount` e combinar `canUndo`/`canRedo` com `ed.meshVis`.
   - `meshStep` (`mesh_edit_session.hpp:355-366`): consultar `ed.meshVis.order` para desfazer/refazer `Vis` ou `Mesh` na ordem correta (registrar `Mesh` em `meshPolyCommit` e `meshEditCommit`).
7. **Traducoes (`assets/lang/pt-BR.json` e `assets/lang/es.json`, <= +40%):**
   - `"Select None"` -> pt-BR: `"Desmarcar"` | es: `"Desmarcar"`
   - `"Hide Selected"` -> pt-BR: `"Ocultar seleção"` | es: `"Ocultar selección"`
   - `"Unhide All"` -> pt-BR: `"Mostrar tudo"` | es: `"Mostrar todo"`
   - `"Isolate"` -> pt-BR: `"Isolar"` | es: `"Aislar"`

## 4. Testes que falham antes e passam depois

1. **`apps/editor/tests/test_mesh_editor_10.cpp` (`Editor.MeshEditor10`):**
   - `toolRegistry()` contem `kActSelectNone`, `kActHideSel`, `kActUnhideAll`, `kActIsolateSel` com atalhos `Alt+A`, `H`, `Alt+H`, `Shift+H` e `actionForKey` resolve os 4 (falha hoje: retorna `-1`).
   - `mesh_vis::hideAndClearSel` oculta selecionados e limpa `sel`; `selectAllVisible`/`selectInvertVisible` nao marcam ocultos; `mesh_vis::State::step(-1/+1)` desfaz e refaz `Hide`/`Isolate`/`Select None` restaurando `sel` e `hidden`.
   - `isActionEnabled`: sem selecao, `kActSelectNone`/`kActHideSel`/`kActIsolateSel` retornam `false`; sem ocultos, `kActUnhideAll` retorna `false`.
2. **`apps/editor/tests/test_mesh_editor_overlay.cpp` (`Editor.MeshOverlay`):**
   - `mesh_face_pick::triangleAt` ignora triangulo marcado em `Data::hidden` e acerta a face de tras visivel (falha hoje: `hidden` nao existe).

## 5. Riscos, limites e como reverter

- **Risco 1 (altura da barra esquerda):** 21 botoes em `Zone::Left` reduzem o tamanho abaixo de 24px em janelas com `left.h < 580px` (`fitLeftBar`). Mitigacao: aceito pelo `fitLeftBar`, ou mover `Hide/Unhide/Isolate` para a barra superior se o Joao preferir.
- **Risco 2 (escopo visual do Hide/Isolate):** este plano oculta no overlay e no picking (sem alterar a geometria 3D da cena); ocultar triangulos no render 3D (`updateMeshTexture`) depende da decisao aberta em `docs/processos/002_MESH_EDITOR_FLUXO.md:27`.
- **Risco 3 (ordem de Undo):** se uma edicao de malha nao chamar o registro de ordem (`Mesh`), `Ctrl+Z` pode desfazer fora de ordem; mitigar centralizando o registro em `meshPolyCommit` e `meshEditCommit`.
- **Nao verificado:** contraste e lint (`mge_bot.py ui-contrast`, `ui-lint`, `ui-i18n`), compilacao/execucao de testes (build ativa; terminal bloqueado) e comportamento em "Editar malha na cena" (`scene_view_panel.cpp` nao lido).
- **Como reverter:** remover `apps/editor/mesh_edit_visibility.hpp` e reverter os trechos listados na secao 3 nos 6 arquivos editados e nos 2 JSONs de idioma.

## 6. Parecer do Juiz

```
PROCESSO 106 — Mesh Editor: Select None, Hide, Unhide e Isolate
SENTENÇA: REPROVADO
LEIS:
- Lei 13 — cumprida — editor_state.hpp vai de 1.194 para 1.196 linhas (<= 1.200) e logica nova vai para mesh_edit_visibility.hpp.
- Lei 34 — cumprida — todas as funcoes propostas cabem em <= 80 linhas.
- Lei 39 — cumprida — elimina acoes mortas kActHideSel/kActUnhideAll/kActIsolateSel (mesh_editor_panel.hpp:81-83).
- Lei 47 / 55 — cumprida no plano — casos objetivos em test_mesh_editor_10.cpp e test_mesh_editor_overlay.cpp, headless.
- Lei 1 / 7 / 120 — VIOLADAS (lacunas abaixo) — plano ainda nao fecha o fluxo real de uso e falta verificacao obrigatoria.
LACUNAS:
1. Ocultar so no overlay/picking sem esconder a face no render 3D (updateMeshTexture) viola a expectativa do usuario em modelagem: no modo Face, a face "oculta" continua bloqueando a visao da geometria atras dela. Falta decisao do Joao (002_MESH_EDITOR_FLUXO.md:27) ou filtro de indices no render do Mesh Editor.
2. "Editar malha na cena" (editor_view_mesh.cpp:158-184) compartilha buildMeshOverlay e actionForKey, mas scene_view_panel.cpp nao foi verificado: risco de atalhos H/Alt+H/Shift+H/Alt+A conflitarem com a janela Scene.
3. Barra esquerda com 21 botoes cai abaixo de 24px (WCAG 2.2) em janelas < 900px de altura (defeito ja visto em 002_MESH_EDITOR_FLUXO.md:36).
4. Verificacoes obrigatorias do Painter/Juiz (mge_bot.py ui-contrast, ui-lint, ui-i18n, precheck) nao foram executadas (build ativa).
CORRECOES NO PLANO (para re-submissao):
- Verificar conflito de atalhos em scene_view_panel.cpp antes de codificar.
- Mover Hide/Unhide/Isolate para a barra superior (ou confirmar com Joao) para manter alvos >= 24px na barra esquerda.
- Definir com Joao se Hide/Isolate filtram tambem a malha renderizada em updateMeshTexture (so na edicao, sem salvar no OBJ).
- Rodar mge_bot.py (ui-contrast, ui-lint, ui-i18n, precheck) e os testes apos o fim da build.
NÃO VERIFICADO: scene_view_panel.cpp, contraste/lint via mge_bot.py, build e execucao de CTest.
COMO REVERTER: nao ha codigo editado; apagar docs/processos/106_PAINTER_MESH_EDITOR_SELECAO_E_VISIBILIDADE.md.
```

## 7. Conferência de quem coordena (30/12)

O parecer da seção 6 foi escrito pelo mesmo Gemini que fez o plano, no papel do Juiz. Não é julgamento independente. **Não liberado.** Faltam as lacunas 1 a 3 da seção 6. Direção dada, com base na delegação do João: `Hide` e `Isolate` escondem a face também no desenho do Mesh Editor, só durante a edição e sem gravar no OBJ; os três botões vão para a barra de cima. Falta conferir os atalhos em "Editar malha na cena".

## 8. Versão final do plano (30/12) — substitui as seções 2 e 3 onde divergir

Lacunas da seção 6 fechadas lendo o código:

- **Atalhos na janela Scene:** `scene_view_panel.cpp:625` chama a mesma `actionForKey`, e só depois de `1`, `2`, `3` e do modo Extrude. `H` não é usado por nenhum painel do editor. Sem conflito achado.
- **Barra:** `Select None` fica na esquerda, junto de `Select All`. `Hide`, `Unhide` e `Isolate` vão para a barra de cima, grupo `View`.
- **Desenho:** `Editor::meshOf` já troca a malha mostrada durante o arrasto (`editor_render_helpers.cpp:89`). O mesmo ponto entrega a malha sem as faces ocultas, só enquanto a vista do Mesh Editor é desenhada (`meshStudioView`).

Decisões que deixam o plano menor:

1. **Uma fonte de verdade:** uma máscara de triângulos ocultos (`hiddenTri`). Vértice ou aresta some quando todos os triângulos que o usam estão ocultos. Não há máscara por modo.
2. **Ocultar em qualquer modo:** esconde as faces inteiras que tocam a seleção; no modo Face, as faces selecionadas. **Isolar** esconde todas as outras.
3. **Fora do desfazer:** `Ctrl+Z` não desfaz ocultar; quem reverte é `Unhide All`. Isso elimina o Risco 3.
4. **Troca de topologia ou de objeto limpa a máscara**, porque o índice velho não vale na malha nova. Mover pontos não limpa.
5. **Não grava nada** em cena, OBJ ou desfazer. A janela Scene e o jogo continuam mostrando a malha inteira.
6. `Select All` e `Invert` ignoram o que está oculto.

**Liberado para programar em 30/12 por quem coordena**, com base na delegação do João. A conferência do Juiz do projeto fica para depois do código, junto com os testes.

## 9. Resultado (30/12, build das 16:33)

- Selftest: 1.686 checagens, 0 falhas. `Editor.HelpModel` **reprovou**: o lote criou um segundo tópico de ajuda `mesh_editor`, e já existia um em `help_2d.hpp`. A cópia saiu e o que era novo foi para o tópico original. Falta repetir o teste na próxima build.
- Seleção por material segue sem teste próprio. Falta o Juiz.
