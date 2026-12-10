# Usabilidade do SpriteUI no editor

Análise feita em 2026-11-22 a partir do código, sem captura de tela nem medição de tempo (não há GPU aqui).
Cada item diz o que foi corrigido, o que ficou para depois e o que precisa de medição na sua máquina.

## 1. Corrigido nesta rodada

| Problema relatado | Causa encontrada | Correção |
|---|---|---|
| Renomear e criar cena não fazem nada | `scenes_panel.hpp` trata `SDL_EVENT_TEXT_INPUT`, mas nunca chama `SDL_StartTextInput`. Sem isso o SDL não envia o texto digitado, então o nome nunca entra e a confirmação falha em silêncio. | `draw()` liga `SDL_StartTextInput` quando o campo de nome ganha foco e desliga quando perde. |
| `+` e `-` de recolher/expandir pequenos | O sinal era uma barra de 12×2 px, sem fundo. | Botão redondo de 22 px com sinal de 12×3 px. O cabeçalho inteiro já era clicável. |
| Combos quadrados e outros redondos | O combo recebia raio de 3 px (`buttonRadius`), quase reto. Botão, painel e campo de texto usam o raio cheio. | Combos de Settings com raio de metade da altura (formato de pílula). |
| Sem hover amarelo nos cabeçalhos e combos | O painel de Settings não guarda a posição do ponteiro, então nenhum elemento sabe que está sob o mouse. | Cabeçalho com cor de destaque (`theme.accent`) e combo sob o ponteiro pintado com a mesma cor. |

Teste: `ctest --preset editor` passa (44/44). O hover e a forma dos componentes não foram vistos na tela.

## 2. Ainda não corrigido

### 2.1 Seções de Settings sem conteúdo
- Em SpriteUI, **Lighting, Physics, Game, Optimizing e Language** mostram "Não disponível".
- O código ImGui dessas seções ainda existe em `apps/editor/main.cpp` (`drawLightingTab`, `drawLanguageTab`, `drawGameTab`) e `apps/editor/extra_ui.hpp` (`drawPhysicsTab`). Só que o ImGui desenha apenas a aba ativa (`settingsTab`), e o painel SpriteUI usa seções recolhíveis, então essas seções ficam sem chance de aparecer.
- Tags e Project também saíram da janela.
- **Decisão pendente:** (A) deixar o ImGui desenhar o corpo de cada seção abaixo do cabeçalho SpriteUI, rápido mas mantém o ImGui vivo; ou (B) portar cada seção para controles SpriteUI, mais trabalho, mas remove o ImGui de vez, que é o objetivo do `arquivo/05_REMOVER_IMGUI.md`. (feito; verificado no codigo em 2026-12-06: apps/editor/main.cpp:3088 — opção B aplicada, grep `ImGui::` = 0)

### 2.2 Tema personalizado com nome
- Já existe `apps/editor/theme.hpp`, com `ThemeFile::save` e `load` em `assets/themes/*.json`. Ele guarda 5 cores base, arredondamento e escala, com um nome.
- Falta: cores por elemento (painel, botão, campo, combo, texto, destaque, hover), editor de cores na janela Appearance e opção "Custom" que aplica e salva.
- Dependência: o tema precisa ser aplicado a todos os elementos, então depende de a troca de tema estar rápida (item 2.4).

### 2.3 Janela Cenas: layout
- Ainda não redesenhada. Os botões de ação e o campo de nome estão empilhados sem hierarquia visual clara. Proposta: barra superior com "Nova cena" e "Salvar", lista no centro, ações da cena selecionada numa faixa fixa embaixo.

### 2.4 Troca de tema lenta ou travando (não medido)
Hipóteses pelo código, a confirmar com o Profiler:
- `layoutSections` roda **duas vezes por quadro** em `SettingsPanel::draw()` (uma para medir o conteúdo, outra para o layout final). Isso dobra o trabalho de layout de cada quadro, mesmo sem mudança.
- `refreshColors()` cria um `sui::Theme{}` novo a cada quadro.
- A troca de tema também refaz as métricas (`applyMetrics`) e o estilo do ImGui de uma vez, e isso pode travar o quadro seguinte.

### 2.5 Demais elementos sem hover
- Checkbox, radio e slider da Settings ainda não mudam de cor sob o mouse.
- Os botões de Cenas já têm `buttonHover`, mas não foram revisados nas outras janelas.

## 3. Como verificar na sua máquina
1. Abrir Scenes, clicar em "Nova cena", digitar um nome e confirmar: a cena deve ser criada.
2. Em Settings, passar o mouse sobre o cabeçalho de uma seção e sobre um combo: ambos devem ficar na cor de destaque.
3. Conferir se os combos estão em pílula e se o `+`/`-` aparece nítido.
4. Trocar o tema três vezes seguidas e anotar se há atraso (Profiler, zona de desenho do editor).

## 4. Animações e cores da SpriteUI no editor (2026-12-09, não compilado ainda)
- `apps/editor/ui_anim.hpp` (estado, sem SpriteUI) e `ui_anim_color.hpp` (mistura OKLab, `Core/ColorMix.hpp`).
- Anima: botões e linhas da Hierarchy (hover, seleção), cabeçalhos/toggles/botões do Settings (toggle desliza), troca de aba do dock (fundo + filete) e troca de tema (~0,2 s).
- Liga/desliga: Settings > Interface > "UI animations" (`uiAnimations`). Capturas headless ficam sem animação.
- Pendente: hover das abas do dock, itens de menu, abrir/fechar janela (fade/escala), Spring (hoje só ease-out cúbica).
- Verificar: `Editor.UiAnim` no ctest; passar o mouse na Hierarchy e trocar o tema; com idle rendering, o editor deve voltar a dormir após ~0,2 s.

## 5. Animações no Inspector e no Console (2026-12-09, não compilado ainda)
- Inspector: cabeçalho de seção (fundo, círculo e sinal +/-) e contorno dos campos numéricos/texto fazem fade no hover. Id = posição no conteúdo (soma a rolagem).
- Console: botões (fundo, pressionado continua instantâneo) e hover das linhas de log (id = índice da mensagem).
- Pendente: Assets (o desenho está em `assets_spriteui.hpp`, fora deste lote) e botões SpriteUI do Inspector (estado próprio da biblioteca).

## 6. Anel de carregamento na abertura do projeto (2026-12-09, não compilado ainda)
- Depois da tela de início o projeto abre de forma síncrona; agora `loadStep`/`loadProgress` (main.cpp) desenham um anel girando no centro, com as cores do tema (`palette::active()`: fundo `panel`, trilho `border`, arco `accent`), no máximo 30 vezes por segundo.
- Geometria pura em `apps/editor/load_spinner.hpp` (triângulos, sem SDL). Janela no SDL: `SDL_RenderGeometry`. Janela do Diligent (UI na GPU): um quadro só com o anel via `UiGpuBackend::drawGeometry` + `flush` + `endFrame` do dispositivo. Headless não desenha.
- Pendente: texto da etapa e porcentagem na tela (hoje a etapa vai no título da janela; a abertura não conhece o total).
- Verificar: `Editor.LoadSpinner` no ctest; abrir um projeto pesado e ver o anel girar com SDL e com `--ui-gpu`.

## 7. Passada de acabamento do editor, Q-198 (2026-12-10, não compilado ainda)
Direção: editor para criar jogos 3D, do mundo ao desempenho. Caráter exato, calmo, de bancada. Neutros grafite que se adaptam a cada tema; o destaque do tema é raro. A viewport é o elemento claro; o gráfico do Profiler é o segundo momento. Assinatura: atalhos como teclas (keycaps) e a bolinha de estado do FPS na barra de status.

Regras (valem para todo painel novo):
- **Tipografia** (`ui_type` em `ui_style.hpp`): três tamanhos, 11 (legenda, keycap), 12 (corpo), 14 (título, negrito) e dois pesos (normal e negrito por duas passadas de 0,7 px). Linha de lista 28 (Hierarchy, Assets, Scenes), botão/campo 24, barra 32. O slider "Text" da Hierarchy continua e multiplica linha e fonte; o padrão agora é igual aos outros painéis.
- **Grade de 4 px**: dentro de um grupo 4, entre grupos 8 a 12. Mesma coisa, mesmo tamanho (botões da barra do Scenes têm largura única).
- **Destaque**: só uma ação primária por painel usa preenchimento (`buttonPrimary`: Open no Scenes, Import no Assets). Ligado/ativo = degrau de superfície (`toggleOn`) mais texto na cor do destaque (`toggleOnText`). O "?" da moldura é neutro (`helpBubble`) e só vai ao destaque no hover. Seleção de linha usa destaque baixo.
- **Linhas finas**: contorno e divisor de painel, moldura, tooltip e menus usam `hairline` (texto a ~14% sobre o painel), nunca o token `border` cheio.
- **Keycap** (`keycap.hpp`): todo atalho mostrado é um retângulo arredondado com hairline e texto apagado; "Ctrl+S" vira duas teclas. Duas portas: `view::ShapeList` e `sui::Canvas`.
- **Bolinha de status** (`statusbar_model.hpp`): FPS >= 55 bom, >= 30 atenção, abaixo ruim (`good/warn/bad` do tema); o número ocupa um espaço de largura fixa para o texto não tremer.
- **Texto cortado**: nunca sem saída. `Canvas::addTextTip` (ou `overflow_tips.hpp` direto) registra o texto inteiro e o balao global o mostra no hover; descrições longas quebram em linhas (`addParagraph`).
- **Movimento**: hover e liga/desliga usam `ui_anim` (mesma curva e ~0,12 s); sem quique de escala, sem animação em laço (só o anel de carregamento). `uianim::setEnabled(false)` deixa tudo instantâneo.
- Novos papéis em `theme_colors.hpp`, todos derivados da paleta: `hairline`, `toggleOn`, `toggleOnText`, `keycapBg`, `keycapText`, `helpBubble`, `good`, `warn`, `bad`.
- Correção: na barra da Hierarchy o slider "Text" ficava sempre a 150 px da direita e cobria "Duplicate" em painel estreito; agora só usa o espaço que sobra e some se não couber.
- Verificar: capturas antes/depois a 1600x900 (Hierarchy, Scene, Scenes, Settings, Profiler, barra de status) nos 4 temas; `Editor.ThemeColors` e `Editor.StatusBarModel` no ctest.
