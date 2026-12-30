# PLANO DE REVISÃO ARTÍSTICA DA UI — TRILOGIA UI/UX & 18 PRANCHAS

**Autor:** Painter (Leon)  
**Data:** 29/12/2026  
**Status:** Planejamento aprovado para estudo — **nenhum código C++/HLSL/JSON foi alterado**. Cada onda abaixo só entra em execução após zerarmos os bugs de GPU, abrir processo em `docs/processos/NNN_*.md` e receber `SENTENÇA: APROVADO` do Juiz.

---

## RESUMO (para quem nunca programou)

Este plano organiza o acabamento visual e ergonômico da interface da MGE (`SpriteUI` + Editor) em **4 ondas pequenas e independentes**. Primeiro arrumamos as cores, o contraste e o espaçamento (Onda 1); depois polimos molduras, cantos, ícones e estados dos botões (Onda 2); em seguida reduzimos atritos e cliques nas 4 janelas principais do editor (Onda 3); por fim levamos essas mesmas regras de leitura rápida e zonas seguras para o HUD de jogo (Onda 4).

---

## REGRAS DE ENGENHARIA E SEGURANÇA DO PLANO

1. **Melhoria genérica vai na biblioteca (`third_party/SpriteUi`), nunca como remendo no editor.**
2. **Lei 13 (teto de 1.200 linhas):** `apps/editor/scenes_spriteui.hpp` já tem **1.095 linhas** — qualquer mudança ali exige extração/divisão antes de crescer. `inspector_panel.cpp` (760), `inspector_panel.hpp` (728), `settings_panel.cpp` (716), `settings_panel.hpp` (579) e `hierarchy_panel.hpp` (560) têm margem, mas novas helpers devem ser pequenas.
3. **Lei 34:** toda função nova ou editada <= 80 linhas.
4. **Tradução e Tokens:** todo texto novo entra em `assets/lang/pt-BR.json` e `es.json`; toda medida/cor entra em tokens (`ThemeTokens.hpp` / `ThemePalette.hpp` / `ui_tokens.hpp`), nunca solta no painel.
5. **Orçamento de desempenho:** manter custo de CPU da UI <= 1 ms por quadro (`DirtyFlags` + `RenderListCache`, sem reconstruir atlas ou geometria todo frame).

---

## ONDA 1 — Tokens, Cores OKLCH & Contraste WCAG AA (`ThemeTokens` / `ThemePalette` / `ui_tokens.hpp`)

**Por que vem primeiro:** se a base de cor, contraste e espaçamento não estiver unificada, cada janela continua "falando um idioma visual diferente" (hoje `ui_tokens.hpp` ainda não está ligado aos painéis, e `ThemePalette.hpp` mistura cores com `MixSrgbStraight` em vez de OKLCH/Oklab).

**Fundamentação na Trilogia:**
- **Livro 3, Cap. 1 (1.1–1.3) & Bloco 21 (Regras 201–210)** + **`L3_Prancha_01_Teoria_Cor_OKLCH_e_Rampa_Tonal_50_950.jpg`:** substituir misturas sRGB lineares por OKLCH/Oklab e gerar rampas tonais de 11 degraus (`50–950`) com *hue shifting* sutil para evitar tons "sujos" ao clarear/escurecer.
- **Livro 3, Cap. 6 (6.1) & Bloco 27 (Regras 261–270)** + **`L3_Prancha_06_Design_Tokens_3_Camadas_e_Atomic_Design.jpg`:** tokens em 3 camadas (primitivos -> semânticos -> componente), ligando `SpriteUi::ThemeTokens` / `ThemePalette` ao `ui_tokens.hpp` e `theme_colors.hpp`.
- **Livro 1, Cap. 2 (2.3) & Cap. 4 (4.2, 4.4)** + **`L1_Prancha_02_Proporcao_Aurea_Fibonacci_e_Grid_8pt.jpg`** + **`L1_Prancha_04_Anatomia_Tipografica_Tabulares_e_MSDF.jpg`:** Grid Base-8 (`4 / 8 / 12 / 16 / 24 dp`), alinhamento de paddings (pedido direto do João) e **numerais tabulares** em valores dinâmicos (FPS, coordenadas, timers) para não "dançar" horizontalmente.
- **Livro 2, Cap. 5 (5.1–5.2)** + **`L2_Prancha_04_Daltonismo_Redundancia_Semantica_WCAG.jpg`:** contraste validado `>= 4,5:1` em texto e `>= 3,0:1` em controles/ícones nos 4 presets (`Dark blue`, `Graphite`, `Light`, `Night`) e no modo `Custom`.

**Plano pequeno (até 5 mudanças):**
1. **Rampa tonal OKLCH 50–950 na SpriteUI:** expandir `SpriteUi/Core/ColorMix.hpp` e `ThemePalette.hpp` com gerador de rampa tonal OKLCH (reaproveitando `AdjustLightnessOklch` / `MixOklabStraight` já existentes) para derivar `surface0..surface3`, `hover` e `pressed` sem cinza lavado.
2. **Escala de Grid 8pt e Raios Concêntricos em `ThemeTokens.hpp`:** adotar `SpacingScale` (`4, 8, 12, 16, 24, 32`) e `ConcentricRadius(outer, padding)` nos painéis que ainda usam números soltos (`kPanelPadding = 14`, `kBtnH = 22`).
3. **Ligar `ui_tokens.hpp` / `theme_colors.hpp` sem duplicar fonte da verdade:** consolidar leitura de tokens entre `ThemePalette.hpp`, `theme_colors.hpp` e `ui_style.hpp` (incluindo escala nos painéis que usam `ShapePainter`, hoje sem `setFontScale`).
4. **Numerais Tabulares em contadores e inspetores:** habilitar suporte/seleção de dígitos tabulares em `TextLayout.hpp` / `FontRenderMetadata.hpp` para telemetria, coordenadas e sliders numéricos.
5. **Auditoria automática de contraste:** ampliar `test_theme_colors.cpp` / `test_sui_palette.cpp` para validar `>= 4,5:1` (texto) e `>= 3,0:1` (bordas/controles) em todos os presets.

**Como testar e reverter:** rodar `ctest` (`Editor.UiTokens`, `Editor.SuiPalette`, `Editor.ThemeColors`) e `check_laws.py`. Reversão isolada por commit de camada de tokens sem alterar lógica de negócio.

---

## ONDA 2 — Molduras, Squircle G2, Ícones Keylines 24dp & Estados (`PanelSdf` / `Icon` / `NineSlice`)

**Por que vem em seguida:** com a paleta e o grid certos, elevamos a qualidade tátil das superfícies e controles — o usuário percebe imediatamente o estado de cada botão e distingue ícones sem hesitar.

**Fundamentação na Trilogia:**
- **Livro 3, Cap. 4 (4.2)** + **`L3_Prancha_04_Curvas_Bezier_Squircle_G2_e_Booleanas.jpg`:** substituir cantos G1 (arco circular com degrau de curvatura) por **Squircle G2** (continuidade de curvatura) em `PanelSdf.hpp` e `SpriteUI.hlsl`, mantendo custo analítico em 1 draw call.
- **Livro 3, Cap. 2 (2.1–2.2) & Cap. 3 (3.2)** + **`L3_Prancha_02_Anatomia_da_Luz_2D_e_4_Materiais_UI.jpg`** + **`L3_Prancha_03_Pipeline_Pintura_Icone_e_Moldura_NineSlice.jpg`:** borda superior luminosa sutil (*rim light* de 1 px), sombra analítica suave no SDF e definição clara de quando usar `PanelSdf` vs. `NineSlice` (**`L1_Prancha_03_Pilha_Z_Order_e_NineSlice_vs_SDF.jpg`**).
- **Livro 3, Cap. 5 (5.1–5.2)** + **`L3_Prancha_05_Engenharia_Icones_Keylines_24dp_e_Pixel_Grid.jpg`:** padronizar família de ícones (`Icon.hpp`) na grade **24×24 dp** (2 dp de padding, área útil 20×20 dp, espessura de traço uniforme e alinhamento ao *pixel grid*).
- **Livro 1, Cap. 3 (3.3)** + **Livro 2, Cap. 5 (5.2)** + **`L2_Prancha_04_Daltonismo_Redundancia_Semantica_WCAG.jpg`:** garantir os **6 estados completos** (`Normal`, `Hover`, `Pressed`, `FocusVisible`, `Disabled`, `Error/Selected`) com **redundância semântica** (ícone + contorno/padrão + texto, nunca só cor — essencial para daltonismo).

**Plano pequeno (até 5 mudanças):**
1. **Squircle G2 opcional/padrão em `PanelSdf.hpp` + `SpriteUI.hlsl`:** parametrizar suavidade G2 no shader SDF analítico sem render target extra.
2. **Sombra suave analítica e borda luminosa superior (1 px) no SDF:** diferenciar elevação (`Panel` vs. `FloatingWindow` vs. `PopupPortal`) respeitando a pilha `DrawOrder.hpp`.
3. **Matriz de 6 estados nos controles base (`Button`, `TextField`, `Dropdown`, `Toggle`):** garantir `FocusVisible` nítido para navegação por teclado (`>= 3:1`) e estado `Error` com ícone + borda + mensagem.
4. **Auditoria de Keylines 24×24 dp em `Icon.hpp`:** equalizar peso óptico (círculo 20, quadrado 18, retângulos 20×16 / 16×20) e travar espessura de traço única.
5. **Redundância semântica em semáforos e avisos (`good`/`warn`/`bad`):** acompanhar cor com glifo/forma distinta no status bar e inspetores.

**Como testar e reverter:** testes unitários de `PanelSdf` (CPU reference) + inspeção visual de capturas após build liberada. Reversão por flag de estilo (`CornerStyle::Rounded` vs. `Squircle`) ou rollback do shader.

---

## ONDA 3 — Fluxo UX nas 4 Janelas Principais (`Hierarchy`, `Inspector`, `Scenes`, `Settings`)

**Por que só agora:** com tokens, contraste e estados sólidos, atacamos o fluxo humano real nas 4 janelas mais usadas do editor, uma janela por sub-etapa, mantendo estabilidade absoluta.

**Fundamentação na Trilogia:**
- **Livro 2, Cap. 1 (1.3)** + **`L2_Prancha_01_Ciclo_de_Acao_Norman_e_Dois_Golfos.jpg`:** encurtar o Golfo da Execução (significantes claros de clique/arraste) e o Golfo da Avaliação (feedback imediato após cada ação).
- **Livro 2, Cap. 2 (2.1–2.4)** + **`L2_Prancha_02_Leis_Fitts_Hick_Hyman_e_Doherty.jpg`:** alvos confortáveis `>= 24×24` dp (Lei de Fitts), agrupamento de opções para evitar paralisia (Lei de Hick-Hyman), atalhos convencionais `Ctrl+Z`, `ESC`, `Tab` (Lei de Jakob) e resposta `<= 100–400 ms` (Limiar de Doherty, com budget de UI `<= 1 ms` de CPU).
- **Livro 2, Cap. 3 (3.1–3.4) & Cap. 4 (4.1–4.3)** + **`L2_Prancha_03_Arquitetura_Informacao_e_Formularios_Undo.jpg`:** hierarquia rasa, divulgação progressiva (*progressive disclosure*), estados vazios construtivos e validação inline sem sustos.
- **Livro 2, Cap. 6 (6.1–6.3) & Cap. 7 (7.1)** + **`L2_Prancha_05_Navegacao_Espacial_Focus_Trap_Multimodal.jpg`** + **`L2_Prancha_06_10_Heuristicas_Nielsen_5_Usuarios_SUS.jpg`:** `FocusTrap` em modais/menus, navegação por teclado coerente e verificação pelas 10 Heurísticas de Nielsen + Checklist de 15 Pontos (Livro 1, Cap. 7.2).

**Plano pequeno (1 sub-onda por janela, em ordem de impacto):**
1. **`Hierarchy` (`apps/editor/hierarchy_panel.hpp`):** alinhar ícones de visibilidade/camada ao grid 8pt, melhorar feedback de *drag & drop* (linha de inserção clara) e garantir que o menu de criação/contexto escape do clipping via `UILayer::Popup` sem prender em `rect_`.
2. **`Inspector` (`apps/editor/inspector_panel.hpp` / `.cpp`):** aplicar proximidade da Gestalt (rótulo mais perto do seu campo do que do grupo seguinte), numerais tabulares nos campos numéricos, divulgação progressiva em seções avançadas e limite real de altura em `dropWindow()` (em vez de `4096.f` fixo).
3. **`Settings` (`apps/editor/settings_panel.hpp` / `.cpp` / `_input.cpp`):** organizar abas/categorias pela Lei de Hick-Hyman (menos escolhas simultâneas por tela), mostrar prévia ao vivo das rampas/tokens da Onda 1 e corrigir popups que hoje ficam recortados por `kWindowClip`.
4. **`Scenes` (`apps/editor/scenes_spriteui.hpp` — atenção à Lei 13: 1.095 linhas!):** antes de qualquer ajuste visual, extrair helpers/subview para ficar bem abaixo de 1.200 linhas; depois aplicar estado vazio construtivo ("Nenhuma cena encontrada — criar primeira cena"), alvos `>= 24×24` e consistência de cores com `file_panel_colors.hpp`.

**Como testar e reverter:** testes de roteamento/input (`panel_router`, `ctest`), `check_laws.py` e `function_lines.py` após cada janela. Como cada janela é um módulo separado, qualquer regressão reverte só aquela janela.

---

## ONDA 4 — HUD de Jogo & Safe Zones (`Canvas` + `SpriteUI`)

**Por que por último:** o editor é a ferramenta diária de criação; consolidados os fundamentos na SpriteUI, aplicamos a arquitetura de HUD de jogo com custo mínimo de frame.

**Fundamentação na Trilogia:**
- **Livro 1, Cap. 1 (1.1)** + **`L1_Prancha_01_Zonas_Percepcao_Visual_HUD.jpg`:** respeitar visão foveal (centro limpo para ação/mira), parafoveal (alertas críticos de vida/munição) e periférica (minimapa, status secundário).
- **Livro 1, Cap. 5 (5.1–5.2)** + **`L1_Prancha_05_4_Dimensoes_UI_Jogos_e_Safe_Zones_HUD.jpg`:** as 4 dimensões da UI (diegética, não-diegética, espacial, meta), **ancoragem em 9 pontos** e **Safe Zones (90% Title Safe / 93% Action Safe)** com clamp opcional para ultrawide (16:9).
- **Livro 1, Cap. 6 (6.2–6.3)** + **`L1_Prancha_06_Fisica_Animacao_Molas_e_Timing_Budget.jpg`:** microinterações com molas amortecidas (`Spring.hpp`), timing budget `<= 250 ms` para transições de HUD e suporte a `ReducedMotion` (`UIConfig.hpp`).

**Plano pequeno (até 4 mudanças):**
1. **Ancoragem 9-pontos e `SafeZoneLayout` em `SpriteUi/Layout/LayoutPatterns.hpp`:** suporte nativo a `ActionSafe` (93%) / `TitleSafe` (90%) e `CanvasConfig.hpp`.
2. **Enums semânticos de `DrawOrder.hpp`:** faixas nomeadas (`HudBase`, `Panel`, `FloatingWindow`, `PopupPortal`, `ModalScrim`, `Tooltip`) evitando colisões de Z-Order.
3. **Barra segmentada / rastro de dano (`ProgressBar.hpp`):** suporte leve a *trailing damage* com mola (`Spring.hpp`) sem alocações por frame.
4. **Perfil de `ReducedMotion`:** desligar ou simplificar oscilações/molas quando o jogador preferir movimento reduzido.

**Como testar e reverter:** testes de layout/ancoragem e `Spring` na suíte `SpriteUi`, além de medição de tempo de frame (`<= 1 ms` CPU) no `GamePanel` / runtime.

---

## PERGUNTAS OBJETIVAS PARA O JOÃO (Direção Artística)

1. **Estilo dos cantos dos painéis e botões (Onda 2):**
   - **Opção A:** **Squircle G2 suave** (cantos contínuos estilo macOS/Figma, visual moderno e orgânico).
   - **Opção B:** **Chanfro técnico / arredondamento discreto** (cantos retos com raio pequeno de `4 px`, visual mais industrial/IDE clássica).
   - *Recomendação do Leon:* **Opção A (Squircle G2)** com raio moderado (`6–8 px` em painéis, `4–6 px` em botões), pois reduz o "degrau" visual sem perder a sobriedade de ferramenta técnica.

2. **Densidade padrão do Editor (`Inspector` e `Hierarchy`, Onda 1/3):**
   - **Opção A:** **Confortável (Grid 8pt generoso)** — mais respiro entre grupos (`16 px` entre seções, `8 px` entre linhas), mais fácil de ler cansado, porém mostra um pouco menos de itens por tela.
   - **Opção B:** **Compacta (Grid 4pt/8pt denso)** — mantém mais campos visíveis ao mesmo tempo, com respiro mínimo de `4 px` entre irmãos e `12 px` entre grupos.
   - *Recomendação do Leon:* **Opção B para o `Inspector` e `Hierarchy`** (onde densidade útil economiza rolagem) e **Opção A para `Settings` e modais** (onde leitura calma evita erros).

3. **Direção de identidade cromática dos 4 presets oficiais (Onda 1):**
   - **Opção A:** **Manter os 4 presets atuais** (`Dark blue`, `Graphite`, `Light`, `Night`) apenas recalibrando suas rampas em OKLCH e contraste WCAG AA.
   - **Opção B:** **Recalibrar os 4 presets + adicionar 1 tema assinatura da MGE** (ex.: *Slate/Âmbar* ou *Grafite/Ciano* de alto conforto noturno).
   - *Recomendação do Leon:* **Opção A na Onda 1** (estabilidade e zero surpresa primeiro) e avaliar o tema assinatura só depois que os 4 presets passarem no contraste automático.

---

## NÃO VERIFICADO (Etapa 100% leitura + planejamento)

- Nenhuma compilação (`cmake --build`), execução de `ToolEditor.exe` ou captura de tela foi feita nesta etapa.
- Os valores exatos de contraste WCAG de cada par de cor atual em `ThemePalette.hpp` / `ui_tokens.hpp` e o tempo real de CPU (`<= 1 ms`) serão medidos pelos testes na abertura da Onda 1.
