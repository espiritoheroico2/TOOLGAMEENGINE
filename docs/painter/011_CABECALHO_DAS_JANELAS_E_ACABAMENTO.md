# PLANO 011 — Cabeçalho das Janelas, Acabamento de Barras e Ações Imediatas (Ondas 1–2)

**Autor:** Painter (Leon) | **Data:** 30/12/2026 | **Status:** Proposta (sem edição de código; aguarda Juiz)

## RESUMO (para quem nunca programou)
Hoje as janelas mostram dois círculos desencontrados atrás do "?" porque a moldura base desenha um círculo cinza em cima do puxador e cada janela desenha outro por cima. Também há textos colados nas barras verticais da barra de status, títulos em alturas diferentes entre janelas e a barra inferior da Scene cortando o botão "GameMode". Este plano unifica o cabeçalho num único desenho na biblioteca `SpriteUI`, alinha os textos e lista 5 melhorias imediatas dos livros de UI/UX com ganho visível.

## ACHADOS (arquivo:linha lidos)
1. **Impede/Incomoda — Dois círculos desencontrados no "?"**: `third_party/SpriteUi/src/Widgets/WindowFramePaint.cpp:74-80` desenha o 1º disco chamando `WindowFrameHelpRect` sem `leftInset` (cai no padrão `8.0f`, `third_party/SpriteUi/include/SpriteUi/Widgets/WindowFrame.hpp:97`), sobrepondo o grip (`0..14 px`). Além disso, `apps/editor/window_palette.hpp:22-33` não define `colors.helpBubble`, deixando o cinza claro linear `{0.20,0.22,0.28}` (`WindowFramePaint.hpp:29`). Em seguida, cada painel desenha um 2º disco em `leftInset = 18` (`apps/editor/window_frame.hpp:40,112,255`) com cor escura: `hierarchy_panel.cpp:812`, `console_panel.hpp:757`, `profiler_panel.hpp:355`, `scenes_spriteui.hpp:907`, `framed_window.hpp:145`, `scene_view_panel.cpp:212`, `mesh_editor_panel.hpp:858`, `sprite_editor_panel.hpp:637`, `game_view_panel.hpp:367`. Agravante: `assets_spriteui.hpp:81` e `scenes_spriteui_style.hpp:42` usam `kHelpSize = 18.f`, enquanto `window_frame.hpp:40` usa `22.f`.
2. **Atrapalha — "?" sem círculo visível nos grupos com abas (`Scene/Game`, `Console/Profiler`)**: `apps/editor/dock_host.hpp:296-306` pinta `stripFill` (`headerActive`, sRGB ~0.151 no tema Dark blue) por cima do 1º disco e desenha o disco `helpBubble` (`ThemePalette.hpp:295`, sRGB ~0.195), contraste ~1,18:1 (abaixo de 3:1; Livro 2, Bloco 16, Regra 159).
3. **Incomoda — Terceiro "?" pontilhado na barra da Scene**: `apps/editor/scene_view_panel.cpp:794-802` desenha um anel fino de 16 px (`ShapeKind::Ring` feito de segmentos de linha em `view_painter.hpp:307-313`) com "?" para dicas de câmera, duplicando o "?" da moldura.
4. **Incomoda — Título e "?" desalinhados na vertical e glifo centrado pela linha**: há 4 fórmulas distintas: `(h - kTitleFont)*0.5` (`framed_window.hpp:148`, `scene_view_panel.cpp:215`, `mesh_editor_panel.hpp:861`, `sprite_editor_panel.hpp:640`, `game_view_panel.hpp:370`), `(h - lineHeight)*0.5` (`hierarchy_panel.cpp:816`, `scenes_spriteui.hpp:910`), deslocamento fixo `-4.f` no "?" (`hierarchy_panel.cpp:818`), e `textMiddle` via `layout.size.y` (`view_painter.hpp:273`). `TextLayout.hpp:26` já fornece `GlyphQuad::bounds` (caixa real do glifo) para centrar opticamente (Livro 1, Bloco 2, Regra 017).
5. **Atrapalha — Textos colados nos separadores da barra de status**: `apps/editor/statusbar_panel.hpp:64-80` desenha o filete de 1 px exatamente em `x` (0 px após o texto anterior) e só soma `kSeparatorGap` (12 px) depois dele, produzindo `scene: Main|entities: 48|errors`.
6. **Atrapalha — Barra flutuante da Scene cortada à direita ("GameMode")**: `apps/editor/scene_view_panel.cpp:804-856` prende `x0` em `img.x + 4` quando `width > img.w - 8`, deixando `Snap to contact` e `GameMode` fora do recorte em 1600×900.

## ANTES E DEPOIS (wireframe)
```
CABECALHO (ANTES)                          CABECALHO (DEPOIS — 1 fonte na SpriteUI)
[ :o( ? ) Hierarchy              - X ]     [ ::  (?)  Hierarchy              - X ]
  ^1o disco no grip + 2o disco torto         ^grip ^1 disco (>=3:1), "?" centrado pela ink box

BARRA DE STATUS (ANTES)                    BARRA DE STATUS (DEPOIS — Grid 8pt)
[ scene: Main|entities: 48|errors: 0 ]     [ scene: Main  |  entities: 48  |  errors: 0 ]

BARRA SCENE (ANTES, 1600x900)              BARRA SCENE (DEPOIS)
[ Move Rotate ... Snap to contact GameM|   [ Move Rotate ... | Snap | GameMode ] (compacta ou 2 linhas)
```

## MUDANÇAS EM ETAPAS PEQUENAS
Todas respeitam Lei 13 (`scenes_spriteui.hpp` tem 1.182 linhas: apenas remoção de código duplicado; `editor_state.hpp` não é tocado) e Lei 34 (funções <= 80 linhas).

### Etapa 1 — Unificar disco "?" e alinhamento óptico na `SpriteUI`
- **Regras da Trilogia:** Livro 1, Bloco 2, Regra 017 (alinhamento óptico) e Bloco 3, Regra 023 (eixo único); Livro 2, Bloco 16, Regra 159 (contraste >= 3:1 em controles) e Bloco 17, Regra 161 (alvo >= 24 px via margem); Livro 3, Bloco 25, Regra 243 (alinhamento ao pixel grid).
- **Arquivos e funções:**
  - `third_party/SpriteUi/include/SpriteUi/Widgets/WindowFrame.hpp` e `src/Widgets/WindowFrame.cpp`: adicionar `float helpLeftInset = 8.0f;` em `WindowFrameMetrics` (padrão preserva API legada) e usá-lo em `WindowFrameHelpRect`/`WindowFrameTitleRect`.
  - `third_party/SpriteUi/include/SpriteUi/Text/TextLayout.hpp` (+ `.cpp`): adicionar helper puro `ComputeInkBounds(const TextLayoutResult&)` (união dos `GlyphQuad::bounds`) para centrar glifo único ("?") pela caixa real do glifo e não por `lineHeight`.
  - `third_party/SpriteUi/src/Widgets/WindowFramePaint.cpp`: `BuildWindowFrameItems` desenha o único disco "?" usando `metrics.helpLeftInset` (ou o editor desliga o desenho duplicado local).
  - `apps/editor/window_frame.hpp` (`metrics_`), `apps/editor/window_palette.hpp` (`Standard()` preenchendo `c.helpBubble` com contraste >= 3:1 sobre `headerActive`), `apps/editor/dock_host.hpp` (`overlayDockedTabs` usando o mesmo `helpBubble` contrastado e `ComputeInkBounds`), e remover `BuildCircleItems` / `circleFilled` duplicados em `hierarchy_panel.cpp`, `console_panel.hpp`, `profiler_panel.hpp`, `scenes_spriteui.hpp`, `framed_window.hpp`, `scene_view_panel.cpp`, `mesh_editor_panel.hpp`, `sprite_editor_panel.hpp`, `game_view_panel.hpp`; unificar `kHelpSize = 22.f` em `assets_spriteui.hpp:81` e `scenes_spriteui_style.hpp:42`.
- **Teste que falha antes:** teste unitário em `SpriteUi` verificando (a) `WindowFrameHelpRect` com `helpLeftInset = 18` não colide com `WindowGripRect(0..14)`, (b) `BuildWindowFrameItems` emite exatamente 1 item de disco para `"?"`, e (c) `ComputeInkBounds("?")` difere de `lineHeight` e centra o glifo.
- **Como reverter:** reverter o commit da Etapa 1; o campo novo tem default `8.0f`, sem quebra de ABI/API.

### Etapa 2 — Alinhamento vertical único de cabeçalhos + remover 3º "?" da Scene
- **Regras da Trilogia:** Livro 1, Bloco 3, Regra 023 (alinhamento em eixo único) e Regra 024 (linha de base consistente); Livro 2, Bloco 13, Regra 130 (estabilidade espacial) e Bloco 19, Regra 185 (tooltip sem poluir).
- **Arquivos e funções:** criar helper único em `apps/editor/window_help_icon.hpp` (`HeaderTitleY(head, lineHeight)` e `HelpGlyphOrigin(help, inkBounds)`) chamado pelos painéis listados acima; em `apps/editor/scene_view_panel.cpp:794-802` (`buildToolbar`), remover o anel pontilhado "?" e mover `navHint` para o tooltip do "?" da moldura da Scene.
- **Teste que falha antes:** teste sem janela comparando `HeaderTitleY` entre `Canvas` e `ShapePainter` (diferença <= 0,5 px) e verificando ausência de `ShapeKind::Ring` na toolbar da Scene.
- **Como reverter:** reverter o commit da Etapa 2.

### Etapa 3 — Respiro simétrico nos separadores da barra de status
- **Regras da Trilogia:** Livro 1, Cap. 2.3 / Bloco 3, Regra 021 (Grid Base-8: 8 px antes e 8 px depois do filete) e Regra 027 (divisor sutil com espaço negativo).
- **Arquivos e funções:** `apps/editor/statusbar_panel.hpp` (`rebuild`, linhas 64-85): somar `kSeparatorPad` (`8.f`) antes do filete `1 px` e `kSeparatorPad` (`8.f`) depois dele, mantendo `kDotGap = 8.f` (múltiplo de 4/8).
- **Teste que falha antes:** teste unitário de layout da `StatusBarPanel` verificando distância >= 8 px entre o fim de cada segmento e o `x` do separador vertical seguinte.
- **Como reverter:** reverter `apps/editor/statusbar_panel.hpp`.

### Etapa 4 — Responsividade da barra flutuante da Scene (sem cortar "GameMode")
- **Regras da Trilogia:** Livro 1, Bloco 3, Regra 029 (largura mínima sem colisão) e Bloco 5, Regra 050 (overflow intencional); Livro 2, Bloco 16, Regra 153 (sobreviver a escala/largura menor).
- **Arquivos e funções:** `apps/editor/scene_view_panel.cpp` (`buildFloatingBar`, `floatingBarWidth`, linhas 804-856): quando `width > img.w - 8.f`, quebrar a barra flutuante em 2 linhas alinhadas (linha 1: gizmo/snap/espaço; linha 2: slider + `Snap to contact` + `GameMode`), recalculando `floatRect_.h`.
- **Teste que falha antes:** teste em `scene_view_panel` com `img.w = 640` verificando que `btn.box.x + btn.box.w <= img.x + img.w - 4.f` para `Btn::GameMode`.
- **Como reverter:** reverter `apps/editor/scene_view_panel.cpp`.

## ONDAS 1 E 2 DA TRILOGIA: O QUE JÁ EXISTE VS. ATÉ 5 AÇÕES JÁ EXECUTÁVEIS
**Já existe no código (lido):**
- `MixOklabStraight`, `AdjustLightnessOklch`, `DeriveHoverColor`, `DerivePressedColor` (`third_party/SpriteUi/include/SpriteUi/Core/ColorMix.hpp:15-28`).
- `ThemeTokens::spaceScale` (`4,8,12,16,24`) e `ConcentricRadius` (`ThemeTokens.hpp:26,44`).
- `ThemeColors::From` com `EnsureContrast` WCAG AA em `toggleOnText` (`ThemePalette.hpp:263-298`).
- `EvaluatePanelSdf` arredondado (`PanelSdf.hpp:21`) e `devicePixelScale` pixel-snapping (`TextLayout.hpp:58`).

**Top 5 itens das Ondas 1–2 prontos para executar já (alto ganho visível, baixo custo):**
1. **Trocar `MixSrgbStraight` por `MixOklabStraight`/`AdjustLightnessOklch` em `ThemePalette.hpp:263-295`** (Livro 3, Bloco 21, Regra 202 e Regra 208): elimina superfícies e estados de hover "acinzentados/sujos" em todos os 4 temas de uma vez.
2. **Contraste >= 3:1 automático para `helpBubble`, `hairline` e borda de `field` em `ThemePalette.hpp:280-295`** (Livro 2, Bloco 16, Regra 159): torna visíveis o disco do "?" nas abas e os limites dos campos de texto sem mudar o estilo.
3. **Filete superior luminoso de 1 px (Top Inner Highlight) em `WindowFramePaint.cpp` / `Panel`** (Livro 3, Bloco 22, Regra 215): dá separação tátil imediata entre janelas e superfícies no tema escuro sem render target extra.
4. **Numerais tabulares (avanço fixo de dígitos `'0'..'9'`) no `TextLayout` da SpriteUI** (Livro 1, Bloco 5, Regra 046): para de tremer FPS, coordenadas e timers no Inspector/StatusBar/Profiler.
5. **Squircle G2 opcional em `PanelSdf.hpp` + `SpriteUI.hlsl`** (Livro 3, Bloco 24, Regra 234): cantos contínuos sem degrau óptico mantendo 1 único draw call.

## CUSTO POR QUADRO
- **Não medido** (sem build nem execução nesta etapa).
- **Estimativa:** Etapas 1–2 **reduzem** itens de render (removem 1 `UIRenderItem` de disco duplicado por janela + ~24 segmentos de linha do anel na Scene); Etapa 3–4 têm custo zero extra em steady state (`StatusBarPanel` só remonta em mudança). Meta mantida: todos os painéis <= 1 ms CPU/quadro, zero alocações novas por quadro.

## PERGUNTAS AO JOÃO
1. **Barra flutuante da Scene quando a janela é estreita (Etapa 4):**
   - **Opção A (Recomendada):** quebrar em 2 linhas compactas (todos os botões visíveis sem clique extra).
   - **Opção B:** manter 1 linha e esconder os últimos botões num menu `...`.
2. **Bolinha do "?" nos grupos com abas (`Scene/Game`, `Console/Profiler`):**
   - **Opção A (Recomendada):** mesmo círculo neutro visível (contraste >= 3:1) igual às janelas individuais, acendendo no hover.
   - **Opção B:** apenas o glifo "?" limpo sem círculo em todas as janelas (círculo só no hover).

## NÃO VERIFICADO
- Nenhuma compilação, captura, `ctest`, `spriteui_tests.py` ou `mge_bot.py ui-contrast/ui-lint/ui-i18n` foi executada (build em andamento; sem terminal).
- Cabeçalhos de `inspector_panel.cpp` e `settings_panel.cpp` (delegados a `framed_window.hpp` / `window_frame.hpp`) e `SpriteUI.hlsl` não foram abertos linha a linha; devem ser conferidos antes da execução da Etapa 1 e do item 5 das Ondas 1–2.
