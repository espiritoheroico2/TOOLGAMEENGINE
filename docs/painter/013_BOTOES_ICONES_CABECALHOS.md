# PLANO 013 — Botoes, icones e cabecalhos do editor (so analise)

**Autor:** Painter (Leon) | **Data:** 31/12/2026 | **Status:** Analise, sem edicao de codigo. Aguarda Juiz.
**Fonte lida:** projeto original (`git grep`), copia `bancada/obra` para a pesquisa de biblioteca. Nenhuma build, teste ou editor foi executado.

## RESUMO (para quem nunca programou)
Cada janela do editor desenha seus proprios botoes. Sao 23 funcoes de botao separadas, em 18 arquivos, cada uma com sua regra de altura, espaco e alinhamento. Por isso um botao "Play" fica com 22 px de altura num painel e 24 px em outro, e os espacos entre botoes variam de 3 a 9 px. A biblioteca SpriteUI ja tem um layout de barra (`ToolbarRowLayout`), mas so o Mesh Editor o usa. A correcao certa e uma funcao unica na biblioteca, chamada por todos os paineis.

## 1. Botoes mal dispostos ou descentralizados

Medidas em px a 100% de escala. Altura padrao de controle: 24 px (`third_party/SpriteUi/include/SpriteUi/Text/UIScale.hpp:37`).

| # | arquivo:linha | O que esta errado | Causa |
|---|---|---|---|
| 1 | `apps/editor/inspector_panel_rows.cpp:266-270` | Rotulo do botao alinhado a esquerda (`x+8`) e vertical com `y+5` fixo; largura fixa 110/140/160 px deixa espaco morto a direita | Botao desenhado a mao, sem medir texto nem centralizar |
| 2 | `apps/editor/inspector_panel_object.cpp:78,81,103,213,384` | Segundo botao da mesma linha em `+30`, `+88`, `+24`, `+52`, `+6` px; o gap padrao da grade e `kGap = 8` (`inspector_panel.hpp:265`) | Posicao em numero magico por linha, sem somar largura anterior |
| 3 | `apps/editor/inspector_panel_components.cpp:174-182` | "Play effect", "Pause effect", "Stop and clear", "Burst now" em `x`, `x+88`, `x+176`, `x+88` com larguras 84/84/100 | Mesmo problema: posicao fixa, largura diferente |
| 4 | `apps/editor/mesh_editor_panel.hpp:563,572,600,607,613,636,644` | Gap entre botoes ora 3 px (`bw+3`), ora 4 px (`bw+4`), na mesma aba | Constante repetida em cada linha, sem valor unico |
| 5 | `apps/editor/mesh_editor_panel.hpp:562-681` | Botoes de 22 px de altura; fonte 11 px; rotulos cortados ("Recalc Nrm", "Del Loose", "Cursor -> Sel") | Altura e fonte proprias, fora da escala de controle de 24 px |
| 6 | `apps/editor/scene_view_panel.cpp:780-790` e `:829-831` | Mesma barra de jogo usa padding de 9 px (linha 1) e 8 px (linha 2); gap fixo de 4 px | Dois valores de padding na mesma area |
| 7 | `apps/editor/game_view_panel.hpp:56-59,409-416` | Botoes de 22 px com padding de 18 px total; barra de 30 px; gap 4 px | Funcao `addButton` propria (`:409`) |
| 8 | `apps/editor/shader_graph_panel.hpp:343,352,446,461,467-472` | Botoes de 18, 20 e 24 px de altura na mesma coluna; passo vertical de 19 px (`:352`); gap de 3 px (`:343,446,467`) | Tres alturas e dois gaps no mesmo painel |
| 9 | `apps/editor/animator_graph_panel.hpp:225-227,361-401` | Larguras fixas (70, 90, 60, 52, 110, 22) sem medir o texto; alturas 20, 22, 24 | Funcao `button` propria (`:247`) |
| 10 | `apps/editor/input_map_panel.hpp:428-445,482-508` | Botoes de largura fixa (200, 150, 110, 26, 66, 120); "x" de 26 px; alturas `y+1`, `y+2` | `toolButton` propria (`:537`) |
| 11 | `apps/editor/narrative_panel.hpp:238-280` | Botoes "+", "-", "x" de 22/24/46/56 px; "Fire" de 56 px | `graphButton`, `button`, `smallButton` (`:284,302,308`) |
| 12 | `apps/editor/hierarchy_panel.cpp:845-847` | Botoes ja medidos pelo texto, mas altura e gap vem de `ui_type` (`hierarchy_panel.hpp:118,133`); tooltip nao confirmado (nao li o trecho de dica) | Bom, mas nao e a mesma regra dos outros paineis |
| 13 | `apps/editor/console_panel.hpp:658-661` | "Clear", "Check scripts", "Copy", "Auto-scroll" ao lado do titulo; sem icone, sem tooltip | `addButton` propria (`:642`) |
| 14 | `apps/editor/fluid_panel.hpp:179-182,236-237` | Play/Step/Reset/+Emitter em 66/66/66/92 px fixos; "On"/"Off"/"Remove" em 48/54 px | `button` (`:272`) e `smallButton` (`:279`) |
| 15 | `apps/editor/assets_spriteui.cpp:844-853,958-966` | Botoes da barra usam texto alternativo ("+Folder" no modo compacto) em vez de icone | Ja usam SpriteUI, mas o rotulo muda com o tamanho |

## 2. Botoes de texto que devem virar icone

Icone sem texto exige tooltip e nome acessivel (`ariaLabel`/`name`) em todos os casos.

Icones existentes: `tool_icons::Icon` (`apps/editor/tool_icons.hpp:19-80`, vetorial, `drawIcon`); `ui_icons::Icon` (`apps/editor/ui_icons.hpp:18`, bitmap 12x12). Nao existe atlas de icones de botao: o atlas de sprites da hierarquia (olho, cadeado) fica em `hierarchy_panel.hpp:170-173`.

| # | arquivo:linha | Texto atual | Icone sugerido | Existe? (simbolo) |
|---|---|---|---|---|
| 1 | `hierarchy_panel.cpp:845` | "+ Create" | Plus | Sim: `tool_icons::Icon::Plus` |
| 2 | `hierarchy_panel.cpp:846` | "Duplicate" | Duplicate | Sim: `tool_icons::Icon::Duplicate` |
| 3 | `hierarchy_panel.cpp:847` | "Delete" | Delete | Sim: `tool_icons::Icon::Delete` |
| 4 | `game_view_panel.hpp:396-409` | "Play", "Stop", "Pause", "Resume" | Play, Stop, Pause | Nao: criar `Play`, `Pause`, `Stop` |
| 5 | `game_view_panel.hpp:396,409` | "Full screen", "Exit full screen" | Fullscreen | Nao: criar `Fullscreen` |
| 6 | `game_view_panel.hpp:396-409` | "Step" | Step (seta com barra) | Nao: criar `Step` |
| 7 | `scene_view_panel.cpp:829-831` | "Move (W)", "Rotate (E)", "Scale (R)" | Move, Rotate, Scale | Sim: `Icon::Move`, `Icon::Rotate`, `Icon::Scale` |
| 8 | `scene_view_panel.cpp:829` | "Magnet" | Snap (ima em U) | Sim: `Icon::Snap` |
| 9 | `scene_view_panel.cpp:795-797` | "Vertex (1)", "Edge (2)", "Face (3)" | Vertex, Edge, Face | Sim: `Icon::Vertex/Edge/Face` |
| 10 | `scene_view_panel.cpp:787,788,790` | "Grid", "Gizmos", "Post-fx" | Grid; Gizmos e Post-fx: criar | Grid sim; criar `Gizmos`, `PostFx` |
| 11 | `console_panel.hpp:658` | "Clear" | Delete (lixeira) | Sim: `Icon::Delete` |
| 12 | `console_panel.hpp:659-660` | "Check scripts", "Copy" | Check: criar; Copy: criar | Nao |
| 13 | `console_panel.hpp:661` | "Auto-scroll" | ChevronDown com barra | Parcial: `Icon::ChevronDown` (criar a barra) |
| 14 | `fluid_panel.hpp:179-182` | "Play/Pause", "Step", "Reset", "+ Emitter" | Play/Pause, Step, Reset, Plus | Plus sim: `Icon::Plus`; Reset sim: `ui_icons::Icon::Reset`; Play/Pause/Step: criar |
| 15 | `animator_graph_panel.hpp:225,226,283,399` | "Save", "+ State", "+ Param", "+ Condition" | Save, Plus | Sim: `Icon::Save`, `Icon::Plus` |
| 16 | `animator_graph_panel.hpp:227` | "Fit" | Fit (moldura com cantos) | Nao (criar) |
| 17 | `animator_graph_panel.hpp:361,363` | "<", ">" (clip) | ChevronUp/Down virado | Parcial: criar `ChevronLeft/Right` |
| 18 | `animator_graph_panel.hpp:368,401,395` | "Delete state", "Delete transition", "x" | Delete; "x" vira Close | Delete sim; Close: criar |
| 19 | `coding_panel.hpp:524` | "Save" | Save | Sim: `Icon::Save` |
| 20 | `script_window.hpp:291-294` | "Save", "Snippets", "Close" | Save; Close (X): criar | Save sim; Close nao |
| 21 | `narrative_panel.hpp:243,276,280` | "+", "-" | Plus, Minus | Sim: `Icon::Plus`, `Icon::Minus` |
| 22 | `narrative_panel.hpp:238`, `inspector_panel_components.cpp:767,950` | "x" | Close (X) | Nao: criar `Close` |
| 23 | `input_map_panel.hpp:428,507,508` | "+ Add controller map", "+ Add button", "+ Add axis" | Plus | Sim: `Icon::Plus` |
| 24 | `input_map_panel.hpp:430` | "Reset to defaults" | Reset | Sim: `ui_icons::Icon::Reset` |
| 25 | `input_map_panel.hpp:486` | "Invert" | Invert | Sim: `Icon::Invert` |
| 26 | `mesh_editor_panel.hpp:571,572,577,578,581` | "Move -/+", "Scale -/+", "Rotate 15" | Minus/Plus; Scale; Rotate | Sim: `Icon::Minus/Plus/Scale/Rotate` |
| 27 | `mesh_editor_panel.hpp:613` | "Del Loose" | Delete | Sim: `Icon::Delete` |
| 28 | `mesh_editor_panel.hpp:616` | "Remove Doubles" | Merge | Sim: `Icon::Merge` |
| 29 | `mesh_editor_panel.hpp:635-637` | "+Mirror", "+Decim", "+Tri" | Mirror; Decim e Tri: criar | Mirror sim |
| 30 | `mesh_editor_panel.hpp:612` | "Recalc Nrm" | Normals | Sim: `Icon::Normals` |
| 31 | `assets_spriteui.cpp:851-853` | "New folder", "New text file", "New material" | Folder; Text: criar; Material | Folder: `ui_icons::Icon::Folder`; Material sim: `Icon::Material` |
| 32 | `assets_spriteui.cpp:850,958` | "Import...", "Save" | Import; Save | Sim: `Icon::Import`, `Icon::Save` |
| 33 | `assets_spriteui.cpp:962` | "Rename..." | Pencil | Sim: `Icon::Pencil` |
| 34 | `assets_spriteui.cpp:964-966` | "Add to scene", "Assign to scene", "Delete" | Plus; Assign: criar; Delete | Plus, Delete sim |
| 35 | `profiler_panel.hpp:378` | "Export data" | Export | Sim: `Icon::Export` |
| 36 | `inspector_panel_components.cpp:174-182` | "Play effect", "Pause effect", "Stop and clear", "Burst now", "Load effect", "Save effect" | Play, Pause, Stop; Import; Save | Save/Import sim; Play/Pause/Stop criar |
| 37 | `inspector_panel_components_extra.cpp:25-35,88,186,234,256` | "Edit script", "Remove", "Stop", "Remove Projectile" | Pencil, Delete, Stop | Pencil, Delete sim |

Prioridade: os botoes de transporte (Play/Pause/Stop/Step/Fullscreen) aparecem em tres lugares (Game View, Scene View, Particle FX). Um conjunto de 5 icones novos resolve os tres de uma vez.

## 3. Grupos de opcoes sem cabecalho

Cabecalho sugerido em ingles, conforme o texto da interface.

| # | arquivo:linha | Grupo sem cabecalho | Cabecalho sugerido |
|---|---|---|---|
| 1 | `inspector_panel_components.cpp:174-182` | Botoes de efeito (Play/Pause/Burst/Load/Save) dentro de Particle FX, sem legenda antes deles | "Playback" e "File" |
| 2 | `inspector_panel_physics.cpp:188-192` | "Add body part" e "Fill with the children" dentro de Ragdoll | "Body parts" |
| 3 | `inspector_panel_object.cpp:76-81,101-103` | "Create from object", "Clear", "Delete", "Generate normal" dentro da secao de material | "Material" e "Normal map" |
| 4 | `sss_curve_panel.hpp:193-194,254` | "Enabled", "Reset" e "Edit World" sem legenda | "Subsurface" |
| 5 | `input_map_panel.hpp:428-430` | Botoes de criar e resetar, sem legenda de grupo | "Controller maps" |
| 6 | `shader_graph_panel.hpp:414-417,476` | "Add Parameter node", "Delete parameter", "Delete node" sem legenda | "Node" |
| 7 | `mesh_editor_panel.hpp:562-564,571-578` | Grupos "Views" e "Move/Scale" ja tem legenda, mas usam kSmallFont 11 px e a legenda nao aparece quando `vis` e falso | Manter; so padronizar |

Suspeita, nao confirmada: `fluid_panel.hpp:179-182` e `narrative_panel.hpp:238-255` sem legenda de grupo; nao li a janela inteira.

## 4. Causa comum e funcao unica proposta

**Onde o calculo de posicao de botao esta hoje:** 23 funcoes proprias em 18 arquivos, com cerca de 290 linhas que chamam botao:

- `animator_graph_panel.hpp:247` (`button`), `coding_panel.hpp:511`, `console_panel.hpp:642`
- `fluid_panel.hpp:272,279`, `game_view_panel.hpp:409`, `hierarchy_panel.cpp:861`, `input_map_panel.hpp:537`
- `inspector_panel.hpp:492` e `inspector_panel_rows.cpp:266` (`button`, ~60 chamadas)
- `mesh_editor_panel.hpp:471`, `narrative_panel.hpp:284,302,308`, `scene_view_panel.cpp:735`
- `scenes_spriteui.hpp:647` e `assets_spriteui.cpp:539` (`paintButton`), `script_window.hpp:367`
- `shader_graph_panel.hpp:493,552`, `sprite_editor_panel.hpp:457`, `sss_curve_panel.hpp:279`
- `toolbar_row.hpp:51` (`iconButton`), o unico que usa `ToolbarRowLayout`

**Biblioteca ja tem parte da solucao:** `third_party/SpriteUi/include/SpriteUi/Widgets/Toolbar.hpp:136-154` (`ToolbarRowLayout::NextButton`, com icone e medicao de texto injetada). Os padroes de `apps/editor/toolbar_row.hpp:39-41` (22 px, fonte 12, gap 4, pad 14) sao os mesmos de `ToolbarRowMetrics` (`Toolbar.hpp:127+`): o editor repete o padrao da biblioteca em vez de usa-lo.

**Assinatura proposta (biblioteca, nova opcao nasce com o comportamento de hoje):**

```cpp
// third_party/SpriteUi/include/SpriteUi/Widgets/ButtonRow.hpp
struct ButtonSpec {
    std::string_view label;      // texto ja traduzido
    std::string_view tooltip;    // dica; obrigatorio quando o icone vier sem texto
    int icon = -1;               // indice do icone; -1 = sem icone
    bool active = false, enabled = true, danger = false;
};
enum class RowAlign { Start, Center, End };
// Devolve a caixa de cada botao; mesma regra de altura, gap e padding em todo painel.
std::vector<ButtonPlacement> LayoutButtonRow(Rect bar, std::span<const ButtonSpec> specs,
                                             const ButtonRowMetrics& metrics, MeasureTextFn measure,
                                             RowAlign align = RowAlign::Start);
```

A altura e o gap saem de `ButtonRowMetrics` (valores de `ui_tokens`/`ui_type`), nunca de numero magico no painel.

**Chamadores que migrariam:** os 23 pontos da lista acima, mais os 290 usos. Migracao por janela, com teste de posicao fixa (regra: posicao fixa de teste so muda com motivo escrito).

## 5. Ordem de execucao pelo maior ganho visivel

1. Criar `ButtonRow` na biblioteca (aditivo, sem mudar o comportamento atual) e migrar o Game View e o Scene View: mesmos 4 icones de transporte e a barra de jogo fica unica.
2. Migrar o Inspector `button` (um helper so cobre ~60 chamadas): tira o espaco morto e os numeros magicos de `+30/+88/+24/+52/+6`.
3. Icones novos de transporte e de fechar (Play, Pause, Stop, Step, Fullscreen, Close, Fit) em `tool_icons.hpp`.
4. Padronizar altura e gap do Mesh Editor e do Shader Graph (3 e 4 px; 18/20/24 px).
5. Cabecalhos dos 6 grupos da secao 3, com texto em `pt-BR.json` e `es.json`.

## ACESSIBILIDADE (esboco; nao calculado)

- Icone sem texto precisa de tooltip e nome acessivel. Hoje os tooltips existem na Inspector (`tipAt`) e no Assets (`addTip`); nao confirmei nos outros paineis.
- Alvo de clique: 22 px em varias janelas (Game View, Mesh Editor, Input Map) e abaixo do minimo de 24 px do plano. Os 18 px do Shader Graph ficam abaixo tambem.
- Contraste dos botoes nao foi calculado (nao rodei `ui-contrast`).

## NAO VERIFICADO

- Nao rodei `python tools/bot/mge_bot.py ui-lint` nem `ui-i18n`; os numeros sao de leitura de codigo.
- Nao li `sprite_editor_right_tabs.hpp` (43 chamadas), `start_screen_spriteui.hpp`, `scenes_spriteui.hpp` por inteiro, nem `coding_panel` alem da barra.
- Nao medi px renderizados; as larguras sao as constantes do codigo, sem texto medido.
- Nao vi a janela rodando. As posicoes de texto (`y+5`) sao suposicao ate medir o `kBody` em 100%.
- A pergunta de gosto: texto ou icone sozinho na barra principal? Recomendo icone com texto ao lado nas acoes frequentes (Play, Save, Add), e so icone com tooltip nas acoes repetidas dentro de listas (x, lixeira).
