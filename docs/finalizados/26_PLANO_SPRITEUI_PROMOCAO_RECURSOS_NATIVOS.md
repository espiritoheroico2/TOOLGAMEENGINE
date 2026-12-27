# Plano 26 — Promoção de Recursos do Editor para o SpriteUI Nativo

> Criado em 26/12/2026, a pedido do João, com análise técnica do Professor Flow.
> **Estratégia:** migração em 2 tempos por etapa — **(Tempo A)** nasce nativo em `third_party/SpriteUi/` com testes standalone (`python tools/testes/spriteui_tests.py`) e API antiga 100% preservada; **(Tempo B)** `apps/editor/` passa a consumir o recurso nativo e remove a duplicação local.

## Capa

### 1. Objetivo
Promover para `third_party/SpriteUi/` os recursos, widgets e utilitários de UI que hoje vivem apenas em `apps/editor/` (roteamento de painéis/popups, drag-and-drop multi-tipo, menus com flip/clamp, paletas com fade e contraste WCAG, molduras com `?`/resize, casca 4-zonas, `ShapeList` e cache de layout de texto). Assim, qualquer jogo ou aplicativo que use SpriteUI passa a ter esses recursos nativamente, sem depender de `Editor`, `ECS` ou `Project`. O editor fica mais enxuto e sem remendos locais.

### 2. É necessário?
Sim. Hoje o editor mantém pelo menos 8 blocos de UI genérica duplicados ou desconectados da biblioteca:
- `apps/editor/panel_router.hpp` (`addPopup`, `addModal`, `consumesOutsidePopup`) reimplementa sessão de ponteiro e barreira de popup sobre `InputRouter::TopmostAt`.
- `apps/editor/drag_ref.hpp` (`accepts` com tipos separados por espaço) duplica `Widgets/DragDrop.hpp` (`DragDropControl`), que só aceita 1 tipo por alvo.
- `hierarchy_panel.hpp:318-341`, `assets_spriteui.cpp:943-944`, `inspector_panel.cpp:700` e `settings_panel.hpp:331` fazem clamp manual (ou `dropWindow` de altura `4096.f`) em vez de usar `Widgets/Portal.hpp` (`ComputeSmartPopoverRect`).
- `sui_palette.hpp` e `theme_colors.hpp` implementam presets, paleta customizada, fade suave e papéis WCAG AA fora de `Core/ThemeTokens.hpp`.
- `window_frame.hpp` e `framed_window.hpp` adicionam botão `?`, resize por bordas e `placeIn` fora de `Widgets/WindowFrame.hpp`.
- `tool_editor_shell.hpp` e `toolbar_row.hpp` implementam casca 4-zonas e barra com ícones fora de `Widgets/Toolbar.hpp`.
- `view_shapes.hpp`, `view_painter.hpp` e `sui_panel.hpp` implementam `ShapeList` e cache de texto apenas no editor, e `ShapePainter` ignora `setFontScale` (`docs/painter/MAPA_DA_UI.md` seção 3).

Se nada for feito, cada novo painel do editor ou jogo feito na engine continuará copiando remendos locais, com bugs isolados (como popups presos ao painel ou texto que não escala).

### 3. Estado real

| Recurso | Hoje em `third_party/SpriteUi/` | Hoje em `apps/editor/` | Situação |
|---|---|---|---|
| Drag-and-drop tipado | `Widgets/DragDrop.hpp` (`DragDropControl`, 1 `acceptedType`) | `drag_ref.hpp` (`accepts` multi-tipo + `materialNameOf`) | Em parte |
| Popups/Menus flip & clamp | `Widgets/Portal.hpp` (`ComputeSmartPopoverRect`), `Widgets/Menu.hpp` | Clamp manual em `hierarchy_panel.hpp`, `assets_spriteui.cpp`, `inspector_panel.cpp`, `settings_panel.hpp` | Em parte |
| Roteamento painéis/popups | `Input/InputRouter.hpp` (`TopmostAt`), `MultiPointerRouter.hpp`, `Widgets/Popup.hpp`, `Widgets/Modal.hpp` | `panel_router.hpp` (`addPopup`, `addModal`, `consumesOutsidePopup`, `route`) | Em parte |
| Paletas, Fade e Contraste | `Core/ThemeTokens.hpp`, `Core/ColorContrast.hpp`, `Core/ColorMix.hpp` | `sui_palette.hpp`, `theme_colors.hpp`, `ui_tokens.hpp`, `ui_style.hpp` | Em parte |
| Moldura `?`, resize, chrome | `Widgets/WindowFrame.hpp`, `WindowFramePaint.hpp`, `FloatingWindows.hpp` | `window_frame.hpp`, `framed_window.hpp`, `dock_host.hpp`, `dock_layout.hpp` | Em parte |
| Casca 4-zonas e ToolbarRow | `Widgets/Toolbar.hpp` (`LayoutToolbar` + `ToolbarOverflow::Fit`) | `tool_editor_shell.hpp` (`computeLayout`, `fitLeftBar`), `toolbar_row.hpp` | Em parte |
| `ShapeList` e Cache de Texto | `Rendering/DrawList.hpp`, `Primitives.hpp`, `Text/TextLayout.hpp`, `Text/UIScale.hpp` | `view_shapes.hpp`, `view_painter.hpp` (`SDL3`), `sui_panel.hpp` (`Canvas` cache) | Não existe no core |

### 4. Fora do escopo
- Regras específicas do editor ToolEngine: handles fixos (`kMenuBarHandle..kMcpServerHandle`), `dragref::materialNameOf`, tradução `editor::T`, persistência `editor_settings.json` / `editor_theme.json`, layout concreto das 22 janelas em `dock_host.hpp`.
- Migração de `SpriteUi::Elements::Image` / `Panel` no `SpriteEditorPanel` ou criação de novos painéis (fica nos planos 01 e 14).
- Mudança de backend RHI/SDL3 (o core do SpriteUI permanece agnóstico de plataforma e `SPRITEUI_BUILD_SDL3_ADAPTER=OFF` nos testes).

### 5. Depende de
- Conclusão do build/teste em andamento (`task-5853`).
- Aprovação explícita do Juiz nos autos (`docs/processos/048_FLOW_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md`) antes de editar qualquer arquivo `.hpp`/`.cpp`/`CMakeLists.txt`.

### 6. Etapas (ordem de menor risco para maior impacto)

| Etapa | Recurso promovido | Tamanho | O que libera | Situação |
|---|---|---|---|---|
| 1 | `DragDropControl` multi-tipo | P | Alvos aceitam lista de tipos (`"asset-image hier-entity"`); `drag_ref.hpp` vira wrapper fino com `materialNameOf` | Planejado |
| 2 | Popups e Menus com `PortalManager` / `ComputeSmartPopoverRect` | P | Elimina clamp manual e `dropWindow` 4096 em Hierarchy, Assets, Inspector e Settings | Planejado |
| 3 | `PanelInputSession` (roteamento de painéis, `AddPopup`, `AddModal`) | P | Qualquer app multi-painel tem barreira de popup/modal e captura por `PointerId`; `panel_router.hpp` delega ao nativo | Planejado |
| 4 | `ThemePalette` + `ThemeColors::From` + `UIScale` / `UITypography` | M | Presets, custom 5->8 tokens, fade OKLab/Linear, contraste WCAG AA e escala composta nativos no SpriteUI | Planejado |
| 5 | `WindowFrame` estendido (`?`, resize, `FitTitle`) + `WindowChromeHost` | M | Molduras com botão de ajuda opcional, resize por bordas e chrome reutilizável sem acoplamento ao editor | Planejado |
| 6 | `ToolLayoutShell` (4-zonas + `FitRailBar`) + `ToolbarRow` | M | Casca de editor/inventário in-game responsiva e barra com ícone+texto+separador nativas | Planejado |
| 7 | `ShapeList` + `ShapeDrawBuilder` + `TextLayoutCache` + escala no `ShapePainter` | G | API imediata de formas agnóstica de SDL, cache limitado de texto e correção da escala ignorada no `ShapePainter` | Planejado |

### 7. Decisões do usuário
1. **Manter `dragref::materialNameOf` em `apps/editor/`?** Recomendação: **Sim** — depende da convenção `<projeto>/Materials/*.mat.json`, que é do editor. Consequência: `SpriteUi` continua 100% agnóstico de projeto.
2. **Manter `ShapeList` agnóstico de SDL3 no core do `SpriteUi`?** Recomendação: **Sim** — `ShapeList` e `ShapeDrawBuilder` ficam no core; `SDL_Vertex`/`SDL_Texture` ficam no adaptador do editor ou em `SPRITEUI_BUILD_SDL3_ADAPTER`. Consequência: `spriteui_tests.py` continua rodando headless sem SDL3.
3. **Estratégia em 2 tempos (Tempo A nativo -> Tempo B adoção no editor)?** Recomendação: **Sim** — evita regressão visual no editor enquanto a biblioteca ganha testes unitários primeiro.

---

## Ficha — Etapa 1: `DragDropControl` multi-tipo

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Permitir que `DropTarget` aceite múltiplos tipos separados por espaço (ex.: `"asset-image hier-entity"`), preservando 100% da API atual de `DragDropControl`, e migrar `apps/editor/drag_ref.hpp` para usá-lo. |
| **Por que agora** | `Widgets/DragDrop.hpp:35` só aceita 1 tipo exato (`acceptedType`) ou vazio, obrigando o editor a manter `apps/editor/drag_ref.hpp:35-42` (`accepts`) paralelo ao modelo oficial. Menor risco possível para abrir o ciclo. |
| **Arquivos** | **Tempo A:** `third_party/SpriteUi/include/SpriteUi/Widgets/DragDrop.hpp`, `third_party/SpriteUi/src/Widgets/DragDrop.cpp`, teste unitário em `third_party/SpriteUi/tests/`. **Tempo B:** `apps/editor/drag_ref.hpp` (mantém `materialNameOf` no editor). |
| **Passos** | 1. Adicionar helper `AcceptsTypeList(std::string_view accepted, std::string_view type)` em `DragDrop` (compatível com `acceptedType` único ou vazio). 2. Adicionar testes no SpriteUI cobrindo lista separada por espaço, prefixos parciais (`"asset"` não casa `"asset-image"`) e compatibilidade legada. 3. Validar `spriteui_tests.py` e `SPRITEUI_CHECK_HEADERS`. 4. No Tempo B, fazer `drag_ref.hpp` delegar `accepts`/`press`/`motion` ao `DragDropControl` ou `AcceptsTypeList`. |
| **Testes** | `DragDrop.MultiTypeAccepts`: falha antes porque `"asset-image hier-entity"` não casa com `"hier-entity"`; passa após a mudança. |
| **Medição** | Não se aplica (comparação de string curta em evento de ponteiro; O(N) no tamanho da string de tipos, < 64 bytes). |
| **Aceite** | - [ ] `DragDropControl` passa nos 47+ testes existentes + novo teste multi-tipo.<br>- [ ] `drag_ref.hpp` sem regressão ao arrastar asset/entidade para o Inspector. |
| **Riscos** | Match parcial por substring (ex.: `"mat"` casar `"asset-material"`). Mitigação: exigir fronteira por espaço/início/fim, igual a `drag_ref.hpp:37-40`. |
| **Como reverter** | Reverter `DragDrop::Accepts` para igualdade exata e restaurar `drag_ref.hpp`. |
| **Leis** | Lei 13 (arquivos < 150 linhas), Lei 34 (funções <= 80 linhas), `SPRITEUI_CHECK_HEADERS`. |

---

## Ficha — Etapa 2: Popups e Menus com `PortalManager` / `ComputeSmartPopoverRect`

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Unificar o posicionamento de menus de contexto e dropdowns do editor sobre `Widgets/Portal.hpp` (`ComputeSmartPopoverRect`) e `Widgets/Menu.hpp`, eliminando clamps manuais e `dropWindow` de altura `4096.f`. |
| **Por que agora** | `Portal.hpp:20-69` já resolve flip vertical/horizontal e clamp com margem na viewport, mas `hierarchy_panel.hpp:318-341`, `assets_spriteui.cpp:943-944`, `inspector_panel.cpp:700` e `settings_panel.hpp:331` ainda calculam retângulos à mão (com `contextMenuBox` preso a `rect_` em vez da viewport). |
| **Arquivos** | **Tempo A:** `third_party/SpriteUi/include/SpriteUi/Widgets/Portal.hpp` (adicionar helper `ComputeSubmenuRect(Rect parentItem, Vec2 submenuSize, Rect viewport, float margin)` para cascata lateral com flip esquerda/direita), testes em `third_party/SpriteUi/tests/`. **Tempo B:** `apps/editor/hierarchy_panel.hpp`, `apps/editor/assets_spriteui.cpp`, `apps/editor/inspector_panel.cpp`, `apps/editor/settings_panel.hpp`. |
| **Passos** | 1. Adicionar `ComputeSubmenuRect` em `Portal.hpp` (tenta à direita do item pai; se estourar `viewport`, vira à esquerda; faz clamp vertical). 2. Testar flip horizontal e vertical no SpriteUI standalone. 3. No Tempo B, substituir os cálculos manuais nos 4 painéis do editor por `ComputeSmartPopoverRect` / `ComputeSubmenuRect` usando a viewport real. |
| **Testes** | `Portal.SubmenuFlipLeftAndClamp`: falha antes (não existe helper de submenu lateral); passa depois. Conferência visual no editor em janela `800x600`. |
| **Medição** | Não se aplica (4 operações aritméticas por popup aberto). |
| **Aceite** | - [ ] Menu de contexto perto da borda direita/inferior abre sem cortar.<br>- [ ] Dropdown do Inspector não usa mais altura mágica `4096.f`.<br>- [ ] Testes standalone do SpriteUI passam. |
| **Riscos** | Coordenada local vs tela ao passar `viewport` para `ComputeSmartPopoverRect`. Mitigação: documentar e padronizar espaço lógico da janela. |
| **Como reverter** | Manter `ComputeSmartPopoverRect` intacto e reverter o uso no painel afetado. |
| **Leis** | Lei 13 (todos < 910 linhas), Lei 34 (funções <= 80 linhas). |

---

## Ficha — Etapa 3: `PanelInputSession` (roteamento de painéis, `AddPopup`, `AddModal`)

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Promover o roteamento de painéis, barreira de popup/modal e captura por `PointerId` de `apps/editor/panel_router.hpp` para `SpriteUi::Input::PanelInputSession` (sobre `UIEventRouter::TopmostAt`). |
| **Por que agora** | `panel_router.hpp` (150 linhas) tem zero dependência de SDL/ECS — apenas os handles `kMenuBarHandle..kMcpServerHandle` são do editor. Qualquer jogo com HUD + inventário + popup modal precisa exatamente de `AddPopup`, `AddModal`, `ConsumesOutsidePopup` e `Route(Deliver/HoverOff/Skip)`. |
| **Arquivos** | **Tempo A:** Novo `third_party/SpriteUi/include/SpriteUi/Input/PanelInputSession.hpp` + `src/Input/PanelInputSession.cpp` + `third_party/SpriteUi/CMakeLists.txt` + testes em `third_party/SpriteUi/tests/`. **Tempo B:** `apps/editor/panel_router.hpp` (vira `using PanelRouter = SU::Input::PanelInputSession;` + constantes `kMenuBarHandle..kMcpServerHandle`). |
| **Passos** | 1. Criar `PanelInputSession` em `SpriteUi::Input` com `BeginFrame`, `Add`, `MayReceive`, `AddPopup`, `AddModal`, `PopupOpen`, `CaptureOwner`, `ConsumesOutsidePopup`, `BeginPress`/`EndPress`/`PressOwner`, `Route`, `CoveredByAny`. 2. Adicionar testes de multi-toque, modal acima de popup e `HoverOff` fora da área. 3. No Tempo B, `panel_router.hpp` passa a aliasar `PanelInputSession`. |
| **Testes** | `PanelInputSession.ModalBlocksPopupAndHoverOff`: garante que modal com `zOrder` maior bloqueia popup abaixo e envia `HoverOff` no `Move`. |
| **Medição** | Não se aplica (mesma complexidade linear de `UIEventRouter::TopmostAt`, ~15–30 alvos por quadro). |
| **Aceite** | - [ ] `panel_router.hpp` reduzido aos handles do editor + alias.<br>- [ ] Clique fora de popup fecha o popup sem vazar para o painel de trás.<br>- [ ] Dois ponteiros simultâneos não roubam captura um do outro. |
| **Riscos** | Diferença de tipo `PointerId` (`uint64_t` no editor vs `uint32_t` em `UIInputSnapshot`). Mitigação: usar `std::uint64_t` em `PanelInputSession` para suportar `SDL_FingerID + 1`. |
| **Como reverter** | Remover `PanelInputSession` do CMake e restaurar a implementação inline em `panel_router.hpp`. |
| **Leis** | Lei 13, Lei 34, `SPRITEUI_CHECK_HEADERS`. |

---

## Ficha — Etapa 4: `ThemePalette`, `ThemeColors::From` e `UIScale` / `UITypography`

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Promover para `SpriteUi::Core` o sistema de paletas (`Presets`, `Custom` 5->8 tokens, `Fade` com `EaseOutCubic` e `MixFn`), a derivação semântica WCAG AA (`ThemeColors::From`) e unificar `ui_style`/`ui_type` com `Text/UIScale.hpp`. |
| **Por que agora** | `Core/ThemeTokens.hpp` e `Core/ColorContrast.hpp` já existem no SpriteUI, mas falta a ponte prática que `sui_palette.hpp` e `theme_colors.hpp` fazem no editor (incluindo `toggleOnText` com contraste >= 4.5:1 e `Signature()` para invalidar caches). Além disso, `ui_tokens.hpp` ficou desconectado por falta de integração nativa. |
| **Arquivos** | **Tempo A:** Novo `third_party/SpriteUi/include/SpriteUi/Core/ThemePalette.hpp` (e `.cpp` se necessário), extensão em `Text/UIScale.hpp` (`ComposedUIScale(textSetting, interfaceFactor)` e `UITypographyMetrics` com grade 4px), `CMakeLists.txt`, testes em `third_party/SpriteUi/tests/`. **Tempo B:** `apps/editor/sui_palette.hpp`, `apps/editor/theme_colors.hpp`, `apps/editor/ui_style.hpp` delegam ao nativo; avaliar remoção/absorção de `ui_tokens.hpp` se não houver consumidor ativo. |
| **Passos** | 1. Promover `Palette`, `CustomPalette`, `PaletteFade` e `ThemeColors::From(palette)` usando `SpriteUi::EnsureContrast` e `ColorMix.hpp` diretamente (sem wrapper `ToVec4`). 2. Adicionar `ComposedUIScale` e constantes `UITypography` em `UIScale.hpp`. 3. Testar contraste >= 4.5:1 em todos os presets e transição `TickFade` no SpriteUI standalone. 4. No Tempo B, fazer `sui_palette.hpp` e `theme_colors.hpp` consumirem o nativo. |
| **Testes** | `ThemePalette.ContrastAndFade`: verifica que todos os presets atingem contraste >= 4.5:1 em `text/panel` e `toggleOnText/toggleOn`, e que `TickFade` converge para `1.0`. |
| **Medição** | Não se aplica (`From()` roda só na troca de tema ou assinatura; `Signature()` faz hash FNV-1a de 24 floats). |
| **Aceite** | - [ ] 4 presets + `Custom` + `Fade` disponíveis em app standalone SpriteUI.<br>- [ ] Troca de tema no editor idêntica pixel a pixel ao atual. |
| **Riscos** | `sui_palette.hpp` usa sRGB reto enquanto `ThemeTokens.hpp` usa linear pré-multiplicado. Mitigação: documentar explicitamente `sRGB straight` em `ThemePalette` e fornecer `ToLinearPremultiplied(Palette)`. |
| **Como reverter** | Manter `ThemeTokens.hpp` inalterado; reverter wrappers em `sui_palette.hpp` e `theme_colors.hpp`. |
| **Leis** | Lei 13, Lei 34, `SPRITEUI_CHECK_HEADERS`. |

---

## Ficha — Etapa 5: `WindowFrame` estendido (`?`, resize, `FitTitle`) + `WindowChromeHost`

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Incorporar em `Widgets/WindowFrame.hpp` os recursos que o editor adicionou por fora: botão opcional de Ajuda (`?`), detecção de borda para redimensionamento (`ResizeEdge`), ajuste de título (`FitTitle`) e `WindowChromeHost` agnóstico. |
| **Por que agora** | `window_frame.hpp` (284 linhas) e `framed_window.hpp` (177 linhas) duplicam cálculo de `helpRect()`, `titleTextX()`, `resizeEdgeAt()` e acoplamento dock/floating que deveriam pertencer ao `WindowFrame` da biblioteca. |
| **Arquivos** | **Tempo A:** `third_party/SpriteUi/include/SpriteUi/Widgets/WindowFrame.hpp` + `.cpp`, `WindowFramePaint.hpp` (suporte opcional a `showHelpButton`), novo `Widgets/WindowChromeHost.hpp`, testes em `third_party/SpriteUi/tests/`. **Tempo B:** `apps/editor/window_frame.hpp` e `apps/editor/framed_window.hpp` passam a usar o nativo. |
| **Passos** | 1. Estender `WindowFrameMetrics` com `showHelpButton = false` (padrão `false` mantém geometria atual 100% intacta!), `helpButtonSize`, `helpGap`, `resizeBand`. 2. Adicionar `WindowFrameHelpRect`, `WindowFrameResizeEdgeAt` e `WindowFrameFitTitle`. 3. Criar `WindowChromeHost` (gerencia `placeIn` dock/floating, `minimized`, `userSize` e `keepInside` sem SDL). 4. Testar standalone e depois migrar `window_frame.hpp` / `framed_window.hpp`. |
| **Testes** | `WindowFrame.HelpAndResizeBand`: falha antes (não há `HelpRect` nem `ResizeEdgeAt`); passa após. Testes legados de `WindowFrame` continuam passando com `showHelpButton = false`. |
| **Medição** | Não se aplica (cálculo geométrico puro em retângulos). |
| **Aceite** | - [ ] `WindowFrame` com `showHelpButton = false` gera exatamente os mesmos retângulos de antes.<br>- [ ] `Console`, `Inspector`, `Settings`, `Scene` e `Game` mantêm `?`, grip, minimizar, X e resize pelas bordas. |
| **Riscos** | Quebrar posição do título em testes antigos do `WindowFrame`. Mitigação: `showHelpButton = false` por padrão. |
| **Como reverter** | Reverter adições em `WindowFrame.hpp` e restaurar cálculo local em `window_frame.hpp`. |
| **Leis** | Lei 13, Lei 34, `SPRITEUI_CHECK_HEADERS`. |

---

## Ficha — Etapa 6: `ToolLayoutShell` (4-zonas + `FitRailBar`) + `ToolbarRow`

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Promover a casca responsiva 4-zonas (`Top`, `Left`, `Viewport`, `Right`, `Bottom` recolhível) e `fitLeftBar` de `tool_editor_shell.hpp`, além do builder `ToolbarRow` (`iconButton` + `separator`) integrado a `Widgets/Toolbar.hpp`. |
| **Por que agora** | `tool_editor_shell.hpp:1-200` é 100% puro (sem SDL, sem ECS) e resolve um problema universal de editores in-game e ferramentas: proteger a viewport quando a janela encolhe e encolher botões da barra lateral antes de cortar. |
| **Arquivos** | **Tempo A:** Novo `third_party/SpriteUi/include/SpriteUi/Widgets/ToolLayoutShell.hpp` + `.cpp`, extensão em `Widgets/Toolbar.hpp` (helper de `ToolbarRowLayout` com `iconButton` + `separator` + `active`/`dim`), `CMakeLists.txt`, testes em `third_party/SpriteUi/tests/`. **Tempo B:** `apps/editor/tool_editor_shell.hpp` e `apps/editor/toolbar_row.hpp` delegam ao nativo. |
| **Passos** | 1. Criar `ToolLayoutShell` com `ShellZone`, `ShellMetrics`, `ComputeShellLayout`, `FitRailBar`. 2. Adicionar `ToolbarRowLayout` em `Widgets/Toolbar.hpp` usando função de medição de texto injetada (sem depender de STB/SDL). 3. Testar janelas estreitas/baixas (ex.: `320x240`) no SpriteUI standalone. 4. Migrar `tool_editor_shell.hpp` e `toolbar_row.hpp` (mantendo `editor::T` e `tool_icons` no editor). |
| **Testes** | `ToolLayoutShell.ProtectsViewportOnTinyWindow`: garante que `Right` e `Bottom` recolhem/somem antes da `Viewport` ficar menor que `minViewportW/H`, e `FitRailBar` encolhe até `minButtonSize`. |
| **Medição** | Não se aplica (cálculo de layout O(N) no número de botões da barra). |
| **Aceite** | - [ ] `SpriteEditor` e `MeshEditor` preservam layout 4-zonas idêntico.<br>- [ ] `Editor.ToolEditorShell` continua verde. |
| **Riscos** | `ToolSpec::label` no editor usa `editor::T(label)`. Mitigação: `ToolLayoutShell` não traduz strings; apenas recebe `std::string_view` já traduzida ou medida pelo chamador. |
| **Como reverter** | Remover `ToolLayoutShell` do SpriteUI e manter `tool_editor_shell.hpp` autônomo. |
| **Leis** | Lei 13, Lei 34, `SPRITEUI_CHECK_HEADERS`. |

---

## Ficha — Etapa 7: `ShapeList`, `ShapeDrawBuilder`, `TextLayoutCache` e escala no `ShapePainter`

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Promover `view_shapes.hpp` (`ShapeList` + `FitAspect`) para `SpriteUi::Rendering::ShapeList` (sem SDL3), criar `ShapeDrawBuilder` puro para gerar `DrawList` + `TriRun` genérico (sem `SDL_Vertex`) com suporte a `fontScale`, e promover o cache limitado de texto de `sui_panel.hpp` para `SpriteUi::Text::TextLayoutCache`. |
| **Por que agora** | `ShapeList` é a API mais ergonômica do projeto para desenhar HUD, gizmos e painéis customizados, mas hoje está presa a `apps/editor/` e `ShapePainter` ignora `setFontScale` (`docs/painter/MAPA_DA_UI.md` seção 3). Além disso, `sui_panel.hpp` implementa um cache de layout de texto que falta no `SpriteUi::Text`. |
| **Arquivos** | **Tempo A:** Novos `third_party/SpriteUi/include/SpriteUi/Rendering/ShapeList.hpp`, `ShapeDrawBuilder.hpp` + `.cpp`, `third_party/SpriteUi/include/SpriteUi/Text/TextLayoutCache.hpp` + `.cpp`, `CMakeLists.txt`, testes em `third_party/SpriteUi/tests/`. **Tempo B:** `apps/editor/view_shapes.hpp`, `apps/editor/view_painter.hpp` (passa a receber `fontScale` e usar `ShapeList`/`ShapeDrawBuilder` nativos, mantendo apenas o adaptador SDL3/GPU) e `apps/editor/sui_panel.hpp` (usa `TextLayoutCache`). |
| **Passos** | 1. Criar `ShapeList` e `FitAspect` em `SpriteUi::Rendering` usando `SpriteUi::Vec2` e `std::uint32_t` RGBA8 (ou `Vec4`). 2. Criar `TextLayoutCache` com limite de entradas, `CacheStats` (`hits/misses/evictions`) e invalidação automática quando `fontScale` ou `atlasRevision` mudam. 3. Criar `ShapeDrawBuilder` que converte `ShapeList` em `DrawList` + lista agnóstica de triângulos/imagens (`ShapeTriBatch`), aplicando `fontScale` nos textos. 4. Testar standalone no SpriteUI. 5. No Tempo B, ligar `view_shapes.hpp`, `view_painter.hpp` (corrigindo a escala de texto no `Sprite Editor` e `Mesh Editor`) e `sui_panel.hpp`. |
| **Testes** | `ShapeList.FitAspectAndFadeFrom`, `TextLayoutCache.InvalidatesOnScaleChange`, `ShapeDrawBuilder.AppliesFontScale`: todos falham antes (não existem no SpriteUI); passam após. |
| **Medição** | Medir taxa de hit do `TextLayoutCache` em quadro repetido (> 95% após 1º quadro) e verificar que `ShapeList` de 1.000 formas não aloca por forma após warm-up. |
| **Aceite** | - [ ] `SpriteUi` compila sem SDL3 (`SPRITEUI_BUILD_SDL3_ADAPTER=OFF`).<br>- [ ] Texto desenhado por `ShapePainter` no `Sprite Editor` escala com `ui_style::textScale()`.<br>- [ ] `DrawList` + triângulos preservam ordem exata de pintura. |
| **Riscos** | Quebrar posição de texto em `Sprite Editor` / `Mesh Editor` ao ativar `fontScale`. Mitigação: padrão `fontScale = 1.0f` no `ShapeDrawBuilder`; no editor, ativar `ui_style::textScale()` com conferência visual em `100%` e `150%`. |
| **Como reverter** | Manter `fontScale = 1.0f` no `view_painter.hpp` ou reverter o wrapper para a implementação anterior. |
| **Leis** | Lei 13, Lei 34, `SPRITEUI_CHECK_HEADERS`. |
