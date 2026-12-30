# Parecer do Flow 016 — Promoção de Recursos do Editor para o SpriteUI Nativo

```
PLANO 026 — Promoção de recursos do editor para produtos nativos do SpriteUI
```

## RESUMO
Quem cria um jogo ou ferramenta com SpriteUI hoje perde recursos prontos que ficaram presos dentro de `apps/editor/`: roteamento de popups/modais, drag-and-drop multi-tipo, paletas com contraste WCAG, molduras com `?`/resize, casca 4-zonas, `ShapeList` e cache de texto. A proposta promove cada bloco em 2 tempos (primeiro nasce nativo e testado no `third_party/SpriteUi`; depois o editor passa a consumir) sem quebrar nada e mantendo regras exclusivas da ToolEngine no editor.

## HOJE
Hoje, quem tenta usar `SpriteUi` fora do editor encontra lacunas práticas:
- `Widgets/DragDrop.hpp:35` só aceita um `acceptedType` por alvo; o editor criou `apps/editor/drag_ref.hpp:35` para aceitar listas como `"asset-image hier-entity"`.
- `Widgets/Portal.hpp:20` já tem `ComputeSmartPopoverRect`, mas `hierarchy_panel.hpp:335`, `assets_spriteui.cpp:943`, `inspector_panel.cpp:700` e `settings_panel.hpp:331` ainda calculam clamp manual ou usam `4096.f`.
- `Input/InputRouter.hpp:97` já tem `TopmostAt`, mas falta uma sessão pronta de painéis com `AddPopup`/`AddModal`/`ConsumesOutsidePopup` (que hoje vive em `apps/editor/panel_router.hpp:78-110`).
- `Core/ThemeTokens.hpp:13` tem tokens fixos, enquanto paletas com presets, custom 5->8 tokens, fade suave e derivação WCAG AA vivem em `sui_palette.hpp` e `theme_colors.hpp`.
- `Widgets/WindowFrame.hpp:33` não tem botão `?`, `ResizeEdge` nem `WindowChromeHost` (que vivem em `window_frame.hpp` e `framed_window.hpp`).
- `Widgets/Toolbar.hpp` não tem a casca 4-zonas responsiva (`tool_editor_shell.hpp`) nem o builder `iconButton + separator` (`toolbar_row.hpp`).
- `Rendering/` não tem `ShapeList` (`view_shapes.hpp`), `Text/` não tem `TextLayoutCache` (`sui_panel.hpp`), e `view_painter.hpp` ignora `setFontScale` (`docs/painter/MAPA_DA_UI.md` seção 3).

## PROPOSTA
Migrar em **7 etapas** (da menor para a maior complexidade), sempre em **2 tempos**:
1. **Tempo A (SpriteUI nativo):** o recurso nasce em `third_party/SpriteUi/` sem dependência de SDL3/Editor/ECS/Project, preservando 100% da API antiga, com testes standalone em `spriteui_tests.py` e cabeçalho self-contained (`SPRITEUI_CHECK_HEADERS`).
2. **Tempo B (Editor consome):** `apps/editor/` passa a delegar ao recurso nativo e remove o código duplicado local, mantendo no editor apenas o que é regra da ToolEngine.

### Tabela: Editor hoje -> SpriteUI nativo

| Recurso no `apps/editor/` | Já existe no `SpriteUi`? | Destino proposto | O que **fica** no editor |
|---|---|---|---|
| `drag_ref.hpp` (`press`, `motion`, `accepts`) | Sim, em parte (`Widgets/DragDrop.hpp`) | Estender `DragDropControl` com lista separada por espaço | `dragref::materialNameOf()` (regra de `Materials/*.mat.json`) |
| Menus de contexto + dropdowns (`hierarchy_panel.*`, `assets_spriteui.*`, `settings_panel.*`, `inspector_panel.*`) | Sim (`Widgets/Portal.hpp`, `Widgets/Menu.hpp`) | Adicionar `ComputeSubmenuRect` em `Portal.hpp` e adotar nos 4 painéis | Itens e ações específicas de entidade/asset/config |
| `panel_router.hpp` (`addPopup`, `addModal`, `consumesOutsidePopup`, `route`) | Sim, base (`InputRouter::TopmostAt`, `Popup.hpp`, `Modal.hpp`) | Novo `Input/PanelInputSession.hpp` | Constantes `kMenuBarHandle..kMcpServerHandle` |
| `sui_palette.hpp`, `theme_colors.hpp`, `ui_tokens.hpp`, `ui_style.hpp` | Sim, base (`ThemeTokens.hpp`, `ColorContrast.hpp`, `UIScale.hpp`) | Novo `Core/ThemePalette.hpp` + `ComposedUIScale` / `UITypography` em `Text/UIScale.hpp` | Persistência (`editor_theme.json`, `editor_settings.json`) e chaves de tradução |
| `window_frame.hpp`, `framed_window.hpp` | Sim, base (`Widgets/WindowFrame.hpp`, `FloatingWindows.hpp`) | Estender `WindowFrame` (`showHelpButton`, `ResizeEdge`, `FitTitle`) + novo `Widgets/WindowChromeHost.hpp` | `dock_host.hpp` (as 22 janelas do editor) e `dock_layout.hpp` (persistência/layout do editor) |
| `tool_editor_shell.hpp`, `toolbar_row.hpp` | Sim, base (`Widgets/Toolbar.hpp`) | Novo `Widgets/ToolLayoutShell.hpp` + `ToolbarRowLayout` em `Widgets/Toolbar.hpp` | `tool_icons.hpp`, `editor::T()`, tabela de `ToolSpec` do Sprite/Mesh Editor |
| `view_shapes.hpp`, `view_painter.hpp`, `sui_panel.hpp` (cache) | Não no core (`DrawList.hpp`, `TextLayout.hpp`) | Novos `Rendering/ShapeList.hpp`, `ShapeDrawBuilder.hpp`, `Text/TextLayoutCache.hpp` | Adaptador `SDL_Vertex`/`SDL_Texture`/`UiGpuSink` em `view_painter.hpp` e `sui_panel.hpp` |

---

## ITENS (Critérios 1 a 7)

### Item 1 — `drag_ref.hpp` -> `Widgets/DragDrop.hpp` (`DragDropControl`)
- **Decisão:** **mudar** (estender `DragDropControl` para aceitar lista separada por espaço; manter `materialNameOf` no editor).
- **1. Ajuda o usuário?** Sim. Quem faz um jogo com inventário quer dizer que o slot aceita `"weapon shield"` sem escrever parser próprio.
- **2. Funciona / prova:** Hoje `Widgets/DragDrop.hpp:35` tem `std::string acceptedType;` e só compara igualdade exata. `apps/editor/drag_ref.hpp:35-42` já resolve lista separada por espaço.
- **3. Limita expansão?** Não. Mantém compatibilidade total com 1 tipo ou string vazia.
- **4. Mexe em outros sistemas?** Não. Apenas `DragDrop` e `drag_ref.hpp`.
- **5. Desempenho:** Irrelevante (comparação de string curta só em movimento/soltura de drag).
- **6. Documentação/comentários:** Atualizar comentário de `DropTarget::acceptedType` em `DragDrop.hpp`.
- **7. Alinhamento blocos/código:** Não afeta Narrative, Animator ou Shader Nodes.

### Item 2 — Menus de contexto / dropdowns -> `Widgets/Portal.hpp` + `Widgets/Menu.hpp`
- **Decisão:** **sugerir + mudar** (`Portal.hpp` já resolve 90%; falta só `ComputeSubmenuRect` e o editor passar a usar).
- **1. Ajuda o usuário?** Sim. Elimina menus cortados na borda da tela.
- **2. Funciona / prova:** `Portal.hpp:20-69` (`ComputeSmartPopoverRect`) já faz flip vertical/horizontal e clamp. O editor ainda não usa: `hierarchy_panel.hpp:335-341` prende ao `rect_`, `inspector_panel.cpp:700` usa `4096.f`, `assets_spriteui.cpp:943` faz clamp manual.
- **3. Limita expansão?** Não; `ComputeSubmenuRect` completa o caso de submenus em cascata.
- **4. Mexe em outros sistemas?** Apenas os 4 painéis do editor no Tempo B.
- **5. Desempenho:** 4 contas aritméticas por popup aberto.
- **6. Documentação/comentários:** Documentar espaço de coordenadas (lógico da viewport) em `Portal.hpp`.
- **7. Alinhamento blocos/código:** Não afeta Narrative, Animator ou Shader Nodes.

### Item 3 — `panel_router.hpp` -> `Input/PanelInputSession.hpp`
- **Decisão:** **mudar** (promover a classe genérica; manter os `UIHandle` do editor em `panel_router.hpp`).
- **1. Ajuda o usuário?** Sim. Qualquer jogo com HUD + menu de pausa + inventário precisa de `AddPopup`, `AddModal` e `Route` (`Deliver/HoverOff/Skip`) sem reescrever z-order.
- **2. Funciona / prova:** `panel_router.hpp:49-148` depende apenas de `SpriteUi/Input/InputRouter.hpp` e `<vector>`. Nenhum acoplamento com o editor.
- **3. Limita expansão?** Não; suporta múltiplos ponteiros (`PointerId` `uint64_t`) e camadas arbitrárias.
- **4. Mexe em outros sistemas?** Não. `InputRouter.hpp` não muda; `PanelInputSession` apenas o compõe.
- **5. Desempenho:** Mesmo custo de `TopmostAt` (varredura linear de ~15–30 retângulos por evento).
- **6. Documentação/comentários:** Portar os comentários claros de `panel_router.hpp` para `PanelInputSession.hpp`.
- **7. Alinhamento blocos/código:** Não afeta Narrative, Animator ou Shader Nodes.

### Item 4 — `sui_palette.hpp`, `theme_colors.hpp`, `ui_tokens.hpp`, `ui_style.hpp` -> `Core/ThemePalette.hpp` + `Text/UIScale.hpp`
- **Decisão:** **mudar** (promover paletas + derivação WCAG + escala composta; `ui_tokens.hpp` fica absorvido/documentado).
- **1. Ajuda o usuário?** Sim. Dá tema claro/escuro/customizável com transição suave e contraste garantido (>= 4.5:1) pronto para uso.
- **2. Funciona / prova:** `sui_palette.hpp:1-177` não depende de nada do editor. `theme_colors.hpp:8` já depende apenas de `SpriteUi/Core/ColorContrast.hpp`! `ui_style.hpp:34` define `textSetting() * interfaceFactor()`. `ui_tokens.hpp:4` está desconectado.
- **3. Limita expansão?** Não; presets e `Custom` são dados separados da derivação `From()`.
- **4. Mexe em outros sistemas?** No Tempo B, `sui_palette.hpp`, `theme_colors.hpp` e `ui_style.hpp` viram fachadas para o nativo; persistência JSON continua no editor.
- **5. Desempenho:** `From()` e `Signature()` rodam apenas na troca de paleta ou por hash barato; `Fade` mistura 8 cores durante 0.2s.
- **6. Documentação/comentários:** Deixar explícito que `ThemePalette` usa sRGB straight (como `ColorContrast.hpp`) e oferecer `ToLinearPremultiplied` para `DrawList`.
- **7. Alinhamento blocos/código:** Não afeta Narrative, Animator ou Shader Nodes.

### Item 5 — `window_frame.hpp`, `framed_window.hpp` -> `Widgets/WindowFrame.hpp` + `Widgets/WindowChromeHost.hpp` (e `dock_host.hpp` / `dock_layout.hpp`)
- **Decisão:** **mudar** em `WindowFrame`/`ChromeHost`; **manter e documentar** `dock_host.hpp` e `dock_layout.hpp` no editor (`Widgets/Docking.hpp` e `FloatingWindows.hpp` já existem no SpriteUI; `dock_host` é a lista concreta das 22 janelas do editor).
- **1. Ajuda o usuário?** Sim. Jogos com janelas flutuantes ganham botão `?`, resize por bordas e `ChromeHost` pronto.
- **2. Funciona / prova:** `window_frame.hpp:42-119` reimplementa `helpRect()`, `resizeBand` e `placeIn` sobre `WindowFrameMetrics`. `framed_window.hpp:36-119` encapsula `prepare/hide/handleEvent/draw`.
- **3. Limita expansão?** Não se `showHelpButton = false` for o padrão em `WindowFrameMetrics` (preserva 100% da geometria atual).
- **4. Mexe em outros sistemas?** `dock_host.hpp` usa `frameState()`/`gripRect()` de `framed_window.hpp`; mantendo esses métodos no `Chrome`, nada quebra.
- **5. Desempenho:** Irrelevante (geometria de retângulos).
- **6. Documentação/comentários:** Documentar no `WindowFrame.hpp` a ordem dos botões no cabeçalho (`grip`, `?` opcional, título, minimizar, fechar).
- **7. Alinhamento blocos/código:** Não afeta Narrative, Animator ou Shader Nodes.

### Item 6 — `tool_editor_shell.hpp`, `toolbar_row.hpp` -> `Widgets/ToolLayoutShell.hpp` + `Widgets/Toolbar.hpp`
- **Decisão:** **mudar** (promover casca 4-zonas e `ToolbarRowLayout`; manter `tool_icons.hpp` e `editor::T` no editor).
- **1. Ajuda o usuário?** Sim. Qualquer editor in-game (níveis, diálogo, partículas) precisa de viewport protegida no centro e barras laterais que encolhem sem cortar botões.
- **2. Funciona / prova:** `tool_editor_shell.hpp:1-180` é 100% puro e já testado em `Editor.ToolEditorShell`. `toolbar_row.hpp:1-72` precisa apenas de callback de medição de texto para ser agnóstico.
- **3. Limita expansão?** Não. `Zone` e `ShellMetrics` são extensíveis sem quebrar o layout padrão.
- **4. Mexe em outros sistemas?** Apenas `SpriteEditor` e `MeshEditor` no Tempo B.
- **5. Desempenho:** O(N) no número de ferramentas (< 30).
- **6. Documentação/comentários:** Documentar prioridade de encolhimento (`Bottom` recolhe/oculta -> `Right` oculta -> `Left` oculta, protegendo `Viewport`).
- **7. Alinhamento blocos/código:** Não afeta Narrative, Animator ou Shader Nodes.

### Item 7 — `view_shapes.hpp`, `view_painter.hpp`, `sui_panel.hpp` -> `Rendering/ShapeList.hpp`, `ShapeDrawBuilder.hpp`, `Text/TextLayoutCache.hpp`
- **Decisão:** **mudar** (promover `ShapeList`, `ShapeDrawBuilder` sem SDL3 e `TextLayoutCache`; corrigir `fontScale` ignorado no `ShapePainter`).
- **1. Ajuda o usuário?** Sim. Hoje desenhar um círculo, linha ou texto centralizado em SpriteUI exige montar `PrimitiveItem` e `TextLayout` na mão. Com `ShapeList`, vira uma linha por forma.
- **2. Funciona / prova:** `view_shapes.hpp:1-120` é 100% puro (só usa `Pixel`/`Area` de `scene_view_model.hpp`, facilmente substituídos por `SpriteUi::Vec2`/`Rect`). `sui_panel.hpp:83-112` tem `cache_` e `CacheStats` prontos. `docs/painter/MAPA_DA_UI.md:45` prova que `view_painter.hpp:206` (`ShapePainter`) ignora `setFontScale`.
- **3. Limita expansão?** Não, desde que `ShapeDrawBuilder` emita `DrawList` + `TriRun` genérico (agnóstico de SDL3) para que qualquer backend (SDL3, Diligent, Vulkan) desenhe triângulos e imagens.
- **4. Mexe em outros sistemas?** No Tempo B, `view_painter.hpp` passa a aplicar `fontScale` (precisa conferência visual no `Sprite Editor` e `Mesh Editor`).
- **5. Desempenho:** `TextLayoutCache` evita recalcular shaping de texto todo quadro (> 95% cache hit esperado em UI estática).
- **6. Documentação/comentários:** Explicar claramente o modelo imediato (`ShapeList` -> `ShapeDrawBuilder` -> `DrawList` + triângulos) e a ordem de pintura preservada.
- **7. Alinhamento blocos/código:** `view_shapes.hpp` é usado por `ScenePanel`, `GamePanel`, `SpriteEditor`, `MeshEditor`; manter assinatura compatível no wrapper do editor preserva tudo.

## DEVOLVIDO AO PLANEJADOR
- Etapa 7 exige conferência visual no `Sprite Editor` e `Mesh Editor` ao ligar `fontScale` no `ShapePainter` (hoje `ShapePainter` ignora a escala de fonte configurada em `Settings > Appearance`).
- `ui_tokens.hpp` hoje não está ligado a nenhum painel (`MAPA_DA_UI.md` seção 2); decidir se será removido após a Etapa 4 ou mantido como referência histórica.

## MUDANÇAS FEITAS
Nenhuma nesta rodada (modo somente leitura em código devido ao build `task-5853` em andamento e aguardando sentença do Juiz nos autos `048`).

## ENSINO
Imagine que você está criando um **jogo de sobrevivência** com inventário, barra de vida e menu de contexto ao clicar com o botão direito num item. Veja como o SpriteUI nativo passará a resolver isso em poucas linhas, sem copiar código do editor:

### 1. Arrastar poção para slot de equipamento (`DragDropControl` multi-tipo)
```cpp
using namespace ToolEngine::SpriteUi::Widgets;

DragDropControl drag;
// Na mochila, o jogador segura o clique numa poção:
drag.PointerDown(potionHandle, mousePos, {"item-consumable", "potion_hp_small"});

// Alvos na tela: slot de poção aceita consumível OU comida; slot de espada só arma:
DropTarget targets[] = {
    {quickSlot1, {100, 500, 48, 48}, "item-consumable item-food"},
    {weaponSlot, {160, 500, 48, 48}, "item-weapon"},
};
drag.PointerMove(mousePos, targets);
if (auto drop = drag.PointerUp(mousePos, targets)) {
    // drop->target == quickSlot1, drop->payload.data == "potion_hp_small"
}
```

### 2. Menu de contexto que nunca sai da tela (`ComputeSmartPopoverRect` + `ComputeSubmenuRect`)
```cpp
using namespace ToolEngine::SpriteUi::Widgets;

Rect viewport{{0, 0}, {1280, 720}};
Rect anchor{{mousePos.x, mousePos.y}, {1, 1}};
Rect menuBox = ComputeSmartPopoverRect(anchor, {180, 140}, viewport, 4.0f);
// Se o menu abriu perto da borda direita, o submenu vira para a esquerda sozinho:
Rect subBox = ComputeSubmenuRect(itemRect, {160, 90}, viewport, 4.0f);
```

### 3. HUD de vida e mira com `ShapeList`
```cpp
using namespace ToolEngine::SpriteUi::Rendering;

ShapeList hud;
hud.panel({20, 20}, {220, 44}, 6.0f, rgbaF(0.08f, 0.09f, 0.12f, 0.9f), rgbaF(0.3f, 0.35f, 0.45f, 1.f));
hud.rectFilled({24, 24}, {24 + 192 * hpRatio, 40}, rgbaF(0.85f, 0.22f, 0.25f, 1.f), 4.0f);
hud.textMiddle({120, 32}, "HP 85/100", 12.f, 0xFFFFFFFFu, /*centered=*/true);
```

## NÃO VERIFICADO
- Compilação e execução de `python tools/testes/spriteui_tests.py` (nenhum código C++/CMake foi editado ou compilado nesta rodada).
- Compilação e execução de `ToolEditor.exe` (build `task-5853` em curso; proibido rodar builds).
- Conferência visual da escala de texto no `Sprite Editor` e `Mesh Editor` após Etapa 7.

## COMO REVERTER
Nenhuma alteração de código foi feita. Caso uma etapa futura precise de rollback após aprovada e aplicada, cada etapa mantém a API legada intacta (Tempo A) e usa wrappers finos no editor (Tempo B), podendo ser revertida individualmente por etapa.
