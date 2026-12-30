# PLANO 012 — Seleção Múltipla (Hierarchy, Scene, Assets e Inspector)

**Autor:** Painter (Leon) | **Status:** Proposta (aguarda Juiz; nenhum código alterado)  
**Bases:** Trilogia UI/UX (L1, L2, L3), `PREFERENCIAS_DO_JOAO.md`, `140_LEIS_DE_ENGENHARIA.md` (Leis 13, 25, 34, 46, 55).

## 1. RESUMO (para quem nunca programou)
Hoje o editor só permite pegar um objeto ou arquivo por vez, obrigando a repetir apagar, mover ou organizar item por item. Este plano adiciona seleção múltipla com clique, Ctrl, Shift e retângulo de arraste na Hierarchy, na Scene e no Assets, com gizmo de grupo, contorno em todos e um único Ctrl+Z por ação. Tudo nasce em 4 etapas independentes, sem quebrar nenhum código antigo e sem pesar em cenas de 100 mil objetos.

## 2. ACHADOS (arquivo:linha lidos)
1. **Impede** — Só 1 entidade selecionada no editor: `apps/editor/editor_state.hpp:166` (`tool::Entity selected`, arquivo com 1.196 linhas — **Lei 13** proíbe crescer).
2. **Impede** — `HierarchyModel` e `HierarchyPanel` só marcam 1 linha e botões Duplicate/Delete operam em 1 id: `apps/editor/hierarchy_model.hpp:100-115`, `apps/editor/hierarchy_panel.cpp:409-449`.
3. **Impede** — `ScenePanel::onLeftDown` só dispara `probe` de 1 objeto (`apps/editor/scene_view_panel.cpp:365-373`); já o Mesh Editor tem caixa pronta em `apps/editor/mesh_edit.hpp:305-336` (`BoxRect`, `boxSelectIds`, `applyBoxOp`) e `apps/editor/scene_view_panel.cpp:597-603`.
4. **Impede** — Assets guarda 1 único `std::string selected` (`apps/editor/assets_model.hpp:181`).
5. **Atrapalha** — `UndoState` só salva `int selected = -1` (`apps/editor/undo.hpp:18`), embora `UndoStack::commit` já agrupe toda mutação entre cliques num único passo (`apps/editor/undo.hpp:28`).
6. **Atrapalha** — Console/MCP `select.get`/`select.set` só leem/escrevem `E->selected` (`apps/editor/console_scene_cmds.cpp:898-928`); `Inspector::Context` só aceita 1 objeto (`apps/editor/inspector_panel.hpp:97-115`).
7. **Incomoda** — Ajuda da Hierarchy descreve apenas seleção única (`apps/editor/help/help_windows.hpp:150-210`); avisar o Flow ao entregar cada etapa.

## 3. ARQUITETURA E REGRAS DE INTERAÇÃO (Trilogia UI/UX)
- **Fonte única sem mexer nos 317 usos:** manter `Editor::selected` como objeto principal e criar `apps/editor/selection_set.hpp` (`SelectionSet`: vetor estável + `unordered_set` O(1), `primary()`, `anchor()`, `rootsOnly()`). Um único ponto `syncSelection(Editor&)` (início do quadro, `setPrimary`, `Play/Stop`, troca de cena, `restoreState`) detecta se código legado escreveu em `ed.selected` direto (via `lastSyncedPrimary`), limpa mortos (`!world.alive`) e mantém os dois alinhados. `Editor` ganha apenas `SelectionSet*` ou membro fora de `editor_state.hpp` (respeitando Lei 13).
- **Retângulo genérico na `SpriteUi`:** promover `third_party/SpriteUi/Widgets/MarqueeSelect.hpp` (retângulo, limiar de arraste `6 px`, modos Substituir/Somar/Alternar, desenho com `accent_primary` + borda `2 px` + badge numérico) — **L3 Bloco 28 Regra 280** (Regra dos Três: Hierarchy, Scene, Assets, Mesh Editor), **L1 Bloco 4 Regra 034**, **L1 Bloco 6 Regra 059**, **L2 Bloco 14 Regra 140** (limiar 5–8 dp).
- **Conflito de gestos (regra exata — L2 Bloco 12 Regra 115, Lei de Jakob):**
  - *Hierarchy:* arrastar **sobre linha** (sem Alt) = reordenar/reparentar (se a linha já está na seleção, arrasta **todos os `rootsOnly`**); arrastar **em área vazia** (abaixo das linhas ou margem livre) **ou Alt+arrastar** sobre linhas = retângulo. Clique = substitui; `Ctrl+clique` = alterna; `Shift+clique` = intervalo visível (`anchor..row`).
  - *Scene:* botão esquerdo sobre alça do gizmo = gizmo (prioridade 1); clique curto (`< 6 px`) = `probe` único (`Shift` soma, `Ctrl` alterna); arrastar botão esquerdo fora do gizmo (`>= 6 px`) = retângulo (`Shift` soma, `Ctrl` alterna). Órbita/pan/voo permanecem no botão direito / meio / `Alt+arrastar`. `ESC` cancela arraste (**L2 Bloco 15 Regra 147**).
  - *Assets:* arrastar no fundo da lista/grade = retângulo; arrastar item já selecionado = leva todos; `Ctrl`/`Shift` = alterna/intervalo.
- **Filtros e segurança:** escondidos (`Inactive`/`hiddenInView`) e trancados (`Locked`/pai trancado) **nunca entram** no retângulo. Pai e filho juntos: transformar/reparentar/trocar camada atua **só nos `rootsOnly`** (evita delta duplo). Ações em lote viram **1 único Undo** (**L2 Bloco 15 Regra 141**).
- **Acessibilidade e leitura:** seleção marcada por cor (`accent`) **+ borda `2 px` + badge `"N selecionados"`** (**L1 Bloco 6 Regras 053–054**, **L2 Bloco 11 Regra 108**, **L2 Bloco 16 Regra 151**); `Ctrl+A`, `Shift+Setas`, `Delete`, `Ctrl+D` operáveis por teclado (**L2 Bloco 17 Regra 163**, **L2 Bloco 18 Regra 171**).

## 4. WIREFRAME (ANTES -> DEPOIS)
```
ANTES (1 por vez)                          DEPOIS (multi-selecao + badge + retangulo)
[Hierarchy]         [Scene]                [Hierarchy]             [Scene]
> [Player]          .----.                 > [Player]   *2 sel.*   + - - - - - + (marquee)
  [Enemy_01]        |[o] | (1 contorno)      [Enemy_01] ========   | [o]  [o]  | (contorno em todos)
  [Enemy_02]        '----'                   [Enemy_02] ========   |   \ + /   | (pivo no meio)
                                             . - - - - - - .       + - - - - - +
[Inspector]         [Assets]               [Inspector]             [Assets]
Name: Enemy_01      [mat_a.json]           [ 2 selecionados ]      [mat_a]* [mat_b]*  (2 sel.)
Pos: 1.0 0.0 2.0    [mat_b.json]           Active [v] Lock [ ]     Arrastar leva ambos
                                           Layer: [-- misto --]
                                           Delta Pos: 0, 0, 0
```

## 5. ETAPAS PEQUENAS (cada uma útil sozinha)

### Etapa 1 — `SelectionSet` + `MarqueeSelect` (SpriteUi) + Hierarchy + Undo + Console
- **Arquivos:** `third_party/SpriteUi/Widgets/MarqueeSelect.hpp` (novo), `apps/editor/selection_set.hpp` (novo), `apps/editor/selection_ops.hpp` (novo: `syncSelection`, `rootsOnly`, lote apagar/duplicar/esconder/trancar/reparentar/camada), `apps/editor/hierarchy_model.hpp`, `apps/editor/hierarchy_panel.hpp`/`.cpp`, `apps/editor/undo.hpp`, `apps/editor/console_scene_cmds.cpp`, `apps/editor/main.cpp` (só chamada a `syncSelection` e ações em lote). *Zero linhas novas em `editor_state.hpp` (extrair membro auxiliar se preciso).*
- **Funções:** `SelectionSet::set/toggle/addRange/rootsOnly`, `syncSelection(Editor&)`, `HierarchyPanel::onDown/onMotion/onUp` (retângulo + `Ctrl`/`Shift` + arraste múltiplo), `select.get`/`select.set` (retorna `selectedIndices` + compatível com `selectedIndex`).
- **Teste que falha antes:** `Editor.SelectionSet` (novo em `tests/`): testa `syncSelection` após escrita direta em `ed.selected`, morte de entidade, `rootsOnly` com pai+filho, `Undo` restaurando 3 entidades, e `MarqueeSelect` (SpriteUi).
- **Reverter:** remover os 3 headers novos e reverter chamadas em `hierarchy_*`, `undo.hpp` e `console_scene_cmds.cpp`.

### Etapa 2 — Retângulo na Scene + Contorno em Todos + Gizmo de Grupo
- **Arquivos:** `apps/editor/scene_view_panel.hpp`/`.cpp`, `apps/editor/scene_view_model.hpp`, `apps/editor/scene_selection_box.hpp` (novo: projeção frustum/AABB no soltar), `apps/editor/selection_ops.hpp`, `apps/editor/main.cpp` (envio de `Selection` de grupo e lista de contornos).
- **Funções:** `ScenePanel::onLeftDown/process/onLeftUp` (reaproveitando `MarqueeSelect`), `computeGroupPivot(rootsOnly)`, `applyGroupGizmoDelta(pos/rot/scale)` em torno do pivô médio (rotação via Rodrigues como `mesh_edit.hpp:339`), `boxPickEntities` filtrando `Inactive`/`Locked`.
- **Teste que falha antes:** `Editor.SceneBoxSelect`: 5 entidades (1 escondida, 1 trancada, 1 pai+filho dentro da caixa, 1 fora) -> seleciona 3 (ignora escondida/trancada), move gizmo `(+2,0,0)` -> pai move +2 e filho não move +4, 1 `undo()` volta tudo.
- **Reverter:** desligar flag de retângulo em `ScenePanel` e reverter `scene_selection_box.hpp`.

### Etapa 3 — Seleção Múltipla no Assets
- **Arquivos:** `apps/editor/assets_model.hpp`, `apps/editor/assets_spriteui.hpp` (e `.cpp` se existir), `apps/editor/assets_sprite_panel.hpp`.
- **Funções:** `AM::State::selectedSet` + `anchor`, `AM::Toggle/SelectRange/SelectRect`, `assetsui::View` usando `MarqueeSelect` no fundo da grade/lista; arraste de item selecionado leva toda a lista; `Delete`/`Duplicate` em lote (1 confirmação para exclusão destrutiva — **L2 Bloco 15 Regra 142**).
- **Teste que falha antes:** `Editor.AssetsMultiSelect`: `Ctrl+clique`, `Shift+clique`, retângulo em grade/lista e `AfterDelete` removendo vários caminhos.
- **Reverter:** manter `State::selected` como único usado no `View` e remover `selectedSet`.

### Etapa 4 — Inspector em Grupo (mínimo da 1ª entrega) + Aviso ao Flow
- **Arquivos:** `apps/editor/inspector_panel.hpp`/`.cpp`, `apps/editor/inspector_multi.hpp` (novo, <= 250 linhas para respeitar Lei 13/34), `apps/editor/assets/lang/pt-BR.json` e `es.json`.
- **Mínimo da 1ª entrega:** cabeçalho `"N objetos selecionados"` (badge tabular, **L1 Bloco 5 Regra 046**), **Ativo** (estado misto `—`), **Trancado** (misto `—`), **Camada de Render** (misto `—`) e **Transform** (valor comum ou `—`, edição aplica delta relativo aos `rootsOnly` num só Undo).
- **Teste que falha antes:** `Editor.InspectorMulti`: 2 objetos com `active` diferente exibem estado misto; marcar `active=false` altera ambos e `undo()` restaura ambos.
- **Ajuda (Flow):** atualizar `apps/editor/help/help_windows.hpp` (Hierarchy, Scene, Assets, Inspector) com `Ctrl`/`Shift`/retângulo e gizmo de grupo.
- **Reverter:** desviar `inspector_panel` de volta para renderizar só `ed.selected` quando `count > 1`.

## 6. CUSTO POR QUADRO (meta <= 1 ms; cenas de 100 mil objetos)
- **Parado (0 ms extra):** `SelectionSet` é O(1) para `empty/size/contains`; Hierarchy só testa `contains` nas ~20–40 linhas visíveis (`VisibleRange`); Scene só desenha contorno dos objetos selecionados e 1 gizmo no pivô médio. Zero alocação por quadro (**Lei 25**, **L2 Bloco 12 Regra 116**).
- **Durante arraste do retângulo:** 1 quad preenchido + 4 linhas de borda no overlay (1 lote, < 0,02 ms).
- **Ao soltar o retângulo na Scene (100k objetos):** 1 varredura única por `denseView<Transform>` com descarte rápido por frustum/plano da caixa (paralelizável se > 16k), sem alocar durante o arraste.

## 7. PERGUNTAS AO JOÃO (só o que muda o comportamento)
1. **No retângulo da Scene, quando o objeto entra na seleção?**
   - **A (Recomendação do Leon):** Centro/pivô do objeto dentro do retângulo (padrão rápido e previsível em cenas densas de 100k objetos, igual ao `boxSelectIds` do Mesh Editor).
   - **B:** Qualquer pedaço da caixa envolvente (AABB) tocando o retângulo (mais fácil de pegar objetos grandes, porém pega objetos de fundo sem querer).
2. **Na Hierarchy, arrastar sobre uma linha já selecionada vs. iniciar retângulo:**
   - **A (Recomendação do Leon):** Arrastar em espaço vazio ou `Alt+arrastar` abre retângulo; arrastar sobre linha reordena/reparenta (leva todos se a linha já estiver selecionada). Zero quebra de hábito atual.
   - **B:** Arrastar no texto da linha abre retângulo e só arrastar pelo ícone/alça reordena/reparenta.

## 8. NÃO VERIFICADO
- Nenhuma compilação, `ctest`, `spriteui_tests.py`, `mge_bot.py ui-contrast/ui-lint/ui-i18n` ou medição de FPS real em cena de 100k foi executada (modo só leitura com build em andamento).
- Não foram abertos `apps/editor/main.cpp` (despacho de `Requests` de Hierarchy/Scene) nem o passo GPU que desenha o contorno de seleção (`SelectionStyle::Outline`), a serem conferidos na abertura da Etapa 1 e Etapa 2.
