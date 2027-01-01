# Plano 002 — Assets

Aberto em 24/12/2026. Commit-base `a06e68c` mais as mudanças locais, sem commit. Começa quando o plano 001 for entregue ao Juiz: uma janela por vez.

## 1. Pedido do João

"Manda o painter analisar a janela assets em seguida"

## 2. Réu

- `apps/editor/assets_spriteui.cpp` (975 linhas) e `.hpp` (504), `assets_panel.hpp` (168), `assets_model.hpp` (285), `assets_sprite_panel.hpp` (139), `assets_tips.hpp` (57) e `editor_workspace_assets.cpp` (434).
- De apoio, só leitura: `ui_tokens.hpp`, `theme.hpp`, `ui_style.hpp`, o SpriteUI e o [mapa da interface](../../painter/MAPA_DA_UI.md).

Fora: o que acontece com os arquivos no disco (renomear, duplicar, apagar) e as outras janelas.

## 3. Fase 1: análise, só leitura

1. Parecer no formato da ficha, neste arquivo (seção 8), com até 5 mudanças pequenas em ordem de impacto.
2. A parte desta janela no `MAPA_DA_UI.md`.
3. Pesquisa de dois ou três navegadores de arquivos de engines conhecidas, em `pesquisas/`, com links.
4. O que servir a todos, em `ATIVOS_SPRITEUI.md (item absorvido)`.

Tarefas a percorrer: achar um arquivo entre centenas; distinguir imagem, folha, `.toolsprite`, material, modelo, som e script só de olhar; importar; criar material e sprite; arrastar para a cena ou para o Inspector; pasta vazia; nome comprido; janela estreita e no dock.

Aceite: o mesmo do [plano 001](001_SPRITE_EDITOR.md), seção 3, e o que o Juiz cobrou lá: **o "antes" já medido** (tempo por quadro e número de formas, com 30 e 1.000 arquivos), as funções que passariam de 80 linhas e a lista completa das traduções.

## 4. Fase 2: mudança

**Bloqueada** até o Juiz aprovar o plano pequeno. Mudança de lugar ou de hábito vira pergunta ao João.

## 5. Já conhecido, não repetir

- O [Flow 005](../../flow/005_ASSETS_E_CRIACAO_DE_OBJETOS.md) analisou o **fluxo** desta janela: BUG-300 a BUG-305 seguem abertos e a fase 2 dele espera o João. O Painter cuida de ver e usar; onde os dois se tocam, cita o Flow.
- O plano 21 já acrescentou aqui o `.toolsprite`, com miniatura e duplo clique.

## 6. Leis em jogo

4, 13, 34, 47, 74 e 136.

## 7. Riscos e não verificado

- Tamanho: pequeno. Uma janela, um parecer.
- `assets_spriteui.cpp` tem 975 linhas: proposta que o leve perto de 1.200 precisa dizer o que sai.
- Custo da janela com muitos arquivos: não medido. Uso real pelo João: não observado.
- Na fase 1 o Painter escreve só em `docs/painter/` e na pasta temporária dele.

## 8. Parecer do Painter (fase 1, 25/12/2026)

`view` = `apps/editor/assets_spriteui.cpp`; `hpp` = `assets_spriteui.hpp`; `host` = `editor_workspace_assets.cpp`. Commit-base `a06e68c` mais mudancas locais.

### RESUMO

A janela tem altura fixa de cerca de 670 px. Onde ela mora por padrao (faixa de baixo) cabem cerca de 245: os botoes de abrir, renomear e apagar ficam fora da vista e o fim da pasta nao se alcanca. Depois disso vem: tipos parecidos, tema claro ilegivel em dois pontos e teclado quase sem uso.

### USO

| Tarefa | Hoje | Tropeco |
|---|---|---|
| Achar um arquivo | Rolar, ou Search | So a pasta atual; o filtro continua ligado ao trocar de pasta; nome cortado perde a extensao |
| Saber o tipo | Icone por cor e sigla | `.toolsprite` e `.toolanim` tem o mesmo desenho; script cai em "File"; material sem miniatura diz "TXT" |
| Importar | Import... ou soltar na janela | Funciona |
| Criar material | "New material" | Funciona; sprite novo nao se cria aqui |
| Arrastar | Imagem, modelo, material, animacao, rig | Som e `.toolsprite` nao saem da lista (`view:141-157`); soltar na Scene nao faz nada (Flow 005) |
| Renomear, apagar | Barra de baixo ou botao direito | Na faixa de baixo a barra nao aparece; pelo botao direito o nome vem vazio |

### O QUE JA ESTA BOM (fica)

Moldura igual a das outras janelas; "Import..." como unica acao principal; pastas primeiro e ordem por nome; miniaturas de imagem e material com orcamento por quadro; rolagem unica do editor; dicas em todos os controles; confirmacao antes de apagar; soltar arquivo do computador.

### ACHADOS

| N | Gravidade | O que a pessoa sente | Prova |
|---|---|---|---|
| 1 | impede | Na faixa de baixo, os cinco botoes de acao, o campo de nome e o status ficam fora da janela | `hpp` `kPanelHeight` fixo (32 + 96 + 64 + 384 + 20 + 48 = 644, mais cabecalho); folha = 28% da altura (`dock_layout.hpp:37`, janela de 1600x900, `main.cpp:223`) |
| 1b | atrapalha | Na janela baixa, icones e nomes sao desenhados fora da moldura | desenho na faixa; `view`, `addContent`: itens com `NoClipIndex`, fora do recorte que `Frame` aplica so aos outros |
| 2 | impede | Os ultimos arquivos da pasta nunca aparecem: a rolagem acha que ha 14 linhas (ou 4 de icones) na tela | `assets_model.hpp` `kListRows`, `kIconRows`, `MaxScroll`. Conta: 30 arquivos em icones, na faixa, so sao clicaveis ate o 12o (a linha do 13o ao 18o e desenhada abaixo da moldura, onde `Panel::inside` recusa o clique) |
| 3 | atrapalha | Digitar no editor de texto e fechar (Close, "<" ou X) perde o que foi escrito, sem aviso | `host:405` (`CloseText`), `host:412` (`Close`) |
| 4 | atrapalha | Depois de usar Search, as teclas continuam indo para o filtro mesmo apos clicar fora | `filterFocus` so muda em `handleClick` (`view`); clique fora nao chega (`assets_sprite_panel.hpp:39-47`). Por leitura |
| 5 | atrapalha | Renomear pelo botao direito abre o campo vazio | `view`, menu: `AM::Begin(state_, Rename)` sem `BaseName` |
| 6 | atrapalha | Sprite, animacao, script e material se confundem; nome longo nao se le em lugar nenhum | `hpp` `drawItemIcon`, `drawIcon`; `itemTipId` so diz o tipo; sem miniatura de `.toolsprite` (`main.cpp:1607-1620`, diferente do que a secao 5 diz) |
| 7 | atrapalha | No tema claro, "Delete" do menu some com o mouse em cima e as siglas dos icones quase nao se leem | 1,01:1 (menu); siglas 1,84 a 2,91:1 |
| 8 | atrapalha | Janela estreita corta "Delete" e "Cancel" | botoes de largura fixa: acoes 5 x 140 = 700 px (`hpp`), linhas sem encolher |
| 9 | atrapalha | Nao ha F2, Delete, setas, Backspace para subir nem Esc | `assets_sprite_panel.hpp:74-90` so Backspace e Enter em campo |
| 10 | incomoda | Na lista, a 14a linha invade a barra de acoes em 8 px | 14 x 28 = 392 > `kGridHeight` 384 |
| 11 | incomoda | Mensagens em ingles; "Folder" e "Copy path" sem traducao | status escrito sem `T()` (`host`, `assets_model.hpp` `NameProblemFor`); chaves ausentes nos dois idiomas |
| 12 | incomoda | Selecionado difere do fundo so pela cor | 1,84 a 2,17:1 |

Ja no Flow 005 (nao refazer): renomear perde ligacoes (BUG-300, 301), "Assign" (BUG-302), duplicar extensao dupla (BUG-303), arrastar para o Inspector (BUG-305), abrir script. A tela depende deles nos botoes Assign, Duplicate e Rename: nada aqui muda o que eles fazem.

### PROPOSTA

```
HOJE (faixa de baixo, 973x246)          PROPOSTO (so quando a altura util < 480)
+---------------------------------+     +---------------------------------------------+
| [<][Assets][Models]             |     | [<][Assets][Models] [Search......] [=][#]   |
| [Import][New folder][...][=][#] |     | icone icone icone icone icone icone icone |#|
| [Search.......................] |     | nome  nome  nome  nome  nome  nome  nome  |#|
| icone icone icone  (cortado)    |     | [Import][+Folder][+Text][+Mat] | [Open][Add][Assign][Rename][Del]
+- - - - - fora da janela - - - - +     +---------------------------------------------+
  grade, Open..Delete, nome, status       nome e confirmacao ocupam a barra de baixo;
                                          status aparece sobre o rodape da grade, so quando ha texto
```

Janela alta (flutuante ou folha grande): **nada muda de lugar**. So passam a valer a grade elastica e as colunas pela largura. Prototipo em cores nao foi feito: sao os mesmos controles e cores.

### PLANO PEQUENO (ordem = ordem de execucao)

| N | Mudanca | Achados | Arquivos | Teste que falha antes (`tests/test_assets_view.cpp` e `test_assets_model.cpp`) | Reverter |
|---|---|---|---|---|---|
| 1 | Grade elastica: linhas e colunas pela area real; lista nunca passa da grade | 2, 10 | novo `assets_layout.hpp`; `assets_model.hpp`, `view`, `hpp` | `assets_last_item_reachable` (30 e 1.000 em 973x246); `assets_list_rows_inside_grid`; `assets_nothing_drawn_outside_frame` (achado 1b) | voltar as constantes |
| 2 | Forma compacta com altura util < 480; botoes encolhem em largura pequena (texto com "...", dica inteira) | 1, 8 | `assets_layout.hpp`, `view`, `hpp` | `assets_actions_inside_frame` (973x246, 400x300, 760x700); `assets_tall_layout_unchanged` (retangulos de hoje em 760x700) | `compact` sempre falso |
| 3 | Seguranca: Close/"<"/X com texto alterado pergunta antes (**pergunta 2**); clique fora e Esc soltam o foco; Rename do menu traz o nome; trocar de pasta limpa o filtro | 3, 4, 5 | `assets_model.hpp`, `view`, `assets_sprite_panel.hpp`, `host`; `lang/*.json` | `assets_close_dirty_text_asks`; `assets_outside_click_drops_focus`; `assets_menu_rename_prefills`; `assets_folder_change_clears_filter` | por item, 1 funcao cada |
| 4 | Ver o tipo: desenho proprio para sprite, script e material; corte no meio mantendo a extensao; dica com nome inteiro e tamanho; siglas em tinta escura fixa; "Delete" do menu com `colors_.text`; contorno de 2 px no selecionado | 6, 7, 12 | novo `assets_icons.hpp` (saem `draw*Icon` do `hpp`), `view`; `lang/*.json` | `assets_long_name_keeps_extension`; `assets_tip_has_full_name`; `assets_light_contrast` (>= 4,5 em siglas e menu, >= 3 no contorno, 4 presets); `assets_sprite_icon_differs_from_anim` | voltar os desenhos |
| 5 | Teclado com o mouse sobre a janela: Enter abre, F2, Delete (com a confirmacao), Backspace sobe, setas andam; mensagens por `T()` | 9, 11 | novo `assets_keys.hpp`; `assets_sprite_panel.hpp`, `assets_model.hpp`, `host`; `lang/*.json` | `assets_keys_*` (uma por tecla); `assets_delete_key_ignored_outside`; `assets_status_keys_translated` | tirar o `case` das teclas |

Fora das 5, plano proprio: busca em subpastas (**pergunta 3**), miniatura de `.toolsprite`, arrastar som e sprite (com o Flow), tamanho do icone, escala de texto.

### API NOVA

Na SpriteUI: **nenhuma**. No editor, puro e testavel:

```cpp
namespace editor::assets_layout {
struct Metrics {
  bool compact = false;                 // altura util < kCompactBelow (480)
  int cols = 6, rows = 4;               // celulas inteiras que cabem; minimo 1
  float rowHeight = 96.f, iconSize = 56.f;
  float gridHeight = 384.f, buttonWidth = 140.f;
};
[[nodiscard]] Metrics Compute(float contentW, float contentH, bool iconView) noexcept;
}
// assets_model.hpp
struct State { /* ... */ int cols = kIconCols; int viewRows = kIconRows; std::string textSaved; };
[[nodiscard]] inline bool TextDirty(const State& s) noexcept;          // text != textSaved
[[nodiscard]] inline int MaxScroll(std::size_t count, int cols, int rows) noexcept;
[[nodiscard]] inline std::string CutMiddle(std::string_view name, std::size_t keepBytes);  // corta em limite UTF-8
// assets_keys.hpp
enum class Key : std::uint8_t { Open, Rename, Delete, Up, Left, Right, Above, Below, Escape };
// devolve o indice selecionado novo (ou o mesmo)
[[nodiscard]] inline std::size_t Step(std::size_t i, std::size_t count, int cols, Key k) noexcept;
```

A grade monta `kMaxRows` x `kMaxCols` nos (14 x 6 hoje). Passa a 24 x 12: `cols` e `rows` nunca passam disso. Nao medido o custo dos nos a mais; o teste de tempo decide.

### TEXTOS

| Chave | pt-BR | es |
|---|---|---|
| Folder | Pasta | Carpeta |
| Copy path | Copiar caminho | Copiar ruta |
| +Folder | +Pasta | +Carpeta |
| +Text | +Texto | +Texto |
| +Material | +Material | +Material |
| Discard changes? | Descartar as alterações? | ¿Descartar los cambios? |
| The text was not saved: | O texto não foi salvo: | El texto no se guardó: |
| Discard | Descartar | Descartar |
| File too large to edit here (60 KB limit) | Arquivo grande demais para editar aqui (limite de 60 KB) | Archivo demasiado grande para editar aquí (límite de 60 KB) |
| Could not read the file. | Não foi possível ler o arquivo. | No se pudo leer el archivo. |
| Failed to create the file. | Não foi possível criar o arquivo. | No se pudo crear el archivo. |
| Failed to save. | Não foi possível salvar. | No se pudo guardar. |
| Assigned to scene: | Atribuído à cena: | Asignado a la escena: |
| Invalid name (no / \ : * ? " < > \|). | Nome inválido (sem / \ : * ? " < > \|). | Nombre no válido (sin / \ : * ? " < > \|). |
| A file with that name already exists. | Já existe um arquivo com esse nome. | Ya existe un archivo con ese nombre. |

"Saved." e as demais chaves da janela ja existem nos dois arquivos (conferido por script: faltavam so "Folder" e "Copy path"). "Cancel" ja existe. As mensagens de `renameAsset` e `deleteAsset` ficam para o Flow 005.

### TAMANHO (leis 13 e 34)

| Arquivo | Antes | Previsao |
|---|---|---|
| `assets_spriteui.cpp` | 975 | cerca de 900 (sai menu de contexto e barras) |
| `assets_spriteui.hpp` | 504 | cerca de 390 (saem os icones) |
| `assets_model.hpp` | 285 | cerca de 320 |
| `assets_sprite_panel.hpp` | 139 | cerca de 180 |
| `editor_workspace_assets.cpp` | 434 | cerca de 440 |
| `assets_layout.hpp`, `assets_icons.hpp`, `assets_keys.hpp` | 0 | cerca de 60, 150, 60 |
| novo `assets_spriteui_menu.cpp` | 0 | cerca de 110 |

| Funcao acima de 80 linhas | Antes | Depois |
|---|---|---|
| `View::Frame` (`view`) | 122 | ate 80: sai o menu de contexto para `assets_spriteui_menu.cpp` |
| `View::addContent` | 158 | ate 80: `addBars`, `addNameRow`, `addStatus` |
| `View::handleClick` | 108 | ate 80: `clickCell`, `clickToolbar` |
| `applyAssetsActions` (`host`) | 128 | ate 80: `duplicateAsset` e `newMaterial` viram funcoes. `duplicateAsset` so muda de lugar (BUG-303 e do Flow) |

Funcao nova: ate 80 linhas. O corte e o primeiro passo, sem mudar desenho (os testes de hoje provam).

### ARQUIVOS A LIBERAR

Em `apps/editor/`: `assets_spriteui.{hpp,cpp}`, `assets_spriteui_menu.cpp` (novo), `assets_layout.hpp`, `assets_icons.hpp`, `assets_keys.hpp` (novos), `assets_model.hpp`, `assets_sprite_panel.hpp`, `editor_workspace_assets.cpp`, `assets_tips.hpp` (dicas novas), `CMakeLists.txt` (o `.cpp` novo entra em `tool_editor`, `editor_assets_capture` e `editor_assets_view_tests`), `tests/test_assets_view.cpp`, `tests/test_assets_model.cpp`, `tools/assets_capture.cpp`; `assets/lang/pt-BR.json`, `es.json`. `main.cpp` nao muda. Ajuda (do Flow): contar as teclas, a forma compacta e a pergunta ao fechar texto.

### ORDEM E REVERSAO

0 corte das funcoes; depois 1, 2, 3, 4, 5. Cada passo tem o seu teste, visto falhar antes, e se reverte desfazendo so os seus arquivos. O `test_assets_view.cpp` usa `MaxScroll(n, false)`: a chamada muda para a assinatura nova, com o mesmo valor esperado na janela alta. No fim: `python tools/testes/run_tests.py`.

### ACESSIBILIDADE

Contraste calculado por script (mesmas formulas de `theme_colors`; cores de `file_panel_colors.hpp`), 4 presets.

| Par | Dark blue | Graphite | Light | Night |
|---|---|---|---|---|
| texto / botao | 11,21 | 10,90 | 14,54 | 12,46 |
| apagado / painel (status) | 7,55 | 6,69 | 5,47 | 6,97 |
| apagado / selecionado (coluna de tipo) | 3,25 | **2,85** | **3,28** | **2,95** |
| erro / painel | 5,63 | 5,60 | 4,54 | 6,30 |
| "Delete" do menu / fundo | 9,65 | 9,60 | **1,67** | 10,48 |
| "Delete" do menu / mouse em cima | 4,82 | 4,75 | **1,01** | 5,25 |
| siglas dos icones (pior / melhor) | 5,54 / 8,79 | 5,51 / 8,75 | **1,84 / 2,91** | 6,02 / 9,55 |
| selecionado contra o vizinho (pede 3) | **2,04** | **2,04** | **1,84** | **2,17** |

A mudanca 4 cobre menu, siglas e selecionado; na lista, o tipo do item selecionado passa a `text` (6,7:1 ou mais). Alvos: botoes de 32 px; "<" 40 x 32; passam. Daltonismo: o tipo do icone nao pode depender da cor (mudanca 4 da forma a cada um).

### CUSTO

Antes, medido em 25/12/2026: painel real (`View::Frame`) fora do editor, Release `/O2 -MT`, sem `cl.exe` rodando antes e depois; 3 blocos de 500 quadros apos 50 cada; ponteiro fora. Duas rodadas; a tabela da o menor e o maior.

| Caso | 30 arquivos (ms por quadro) | 1.000 arquivos | Formas |
|---|---|---|---|
| Flutuante 760, icones | 1,00 a 1,18 | 0,56 a 0,66 | 856 |
| Flutuante, lista | 0,49 a 0,83 | 0,38 a 0,43 | 887 |
| Faixa 973x246, icones | 0,54 a 0,62 | 0,50 a 0,64 | 1.023 |

Na faixa: janela de y=630 a 876; primeira celula de 797 a 893; botao "Open" em y=1189 (313 px abaixo do fim da janela). O primeiro caso medido (30, icones) sai mais caro que o de 1.000: tem cara de aquecimento do processo, e nao foi isolado. Nao entra: ler a pasta (`syncAssetsPanel`), miniaturas, desenho na GPU. Sozinha a janela gasta de 0,4 a 1,2 ms, contra a meta de 1 ms para todos os paineis.

Aceite: media do depois dentro da faixa do antes ou abaixo, mesma maquina e programa, alternando antes e depois. Comando (na raiz; `W` = pasta temporaria `painter`; `LIBS` = SpriteUI, SpriteUI_TextStb e SDL3-static de `out/_deps` e as do Windows): `CRT=-MT LIBS="..." python $W/ut2.py $W/as.cpp apps/editor/assets_spriteui.cpp`.

### PERGUNTAS AO JOAO

1. Na faixa de baixo: (a) forma compacta (Search sobe, botoes numa linha so embaixo); (b) manter as linhas e so rolar a janela inteira. **Recomendo (a)**: em (b) as acoes continuam escondidas.
2. Fechar texto alterado: (a) perguntar; (b) salvar sozinho. **Recomendo (a)**.
3. Search: (a) procurar tambem nas subpastas, em plano proprio; (b) so a pasta atual. **Recomendo (a)**.

### NAO VERIFICADO

Editor nao aberto; os achados 3, 4 e 5 sao por leitura; a altura da faixa (973x246) e conta (28% de ~876), nao observada no editor; escala de 125 a 200%; espanhol na tela; GPU (`--ui-sdl` contra GPU); nada foi implementado nem prototipado; desenhos feitos: faixa de baixo e menu no tema claro (o programa nao mostra o editor em volta); uso real do Joao nao observado; Godot e Unreal lidos so em parte.

### ENTREGA

Commit-base `a06e68c` mais mudancas locais. Escrito so em `docs/painter/` (este parecer, `MAPA_DA_UI.md` secao 7, `pesquisas/2026-12-25_navegadores_de_arquivos.md`) e na pasta temporaria. Nenhum codigo do projeto mudou. Nada novo em `ATIVOS_SPRITEUI.md (item absorvido)`: o item 1 (barra com prioridade) serviria aqui, mas o plano nao depende dele. Na temporaria ficam `as.cpp` e `ut2.py`, para medir o depois. Uma vez compilei com um `cl.exe` ainda rodando (parou na ligacao, nada foi medido), contra a regra do pedido. Reverter: apagar esses textos.

### CONTRASTE POR PAR (processo 031, mudanca 4)

Presets de `apps/editor/sui_palette.hpp:34-50` (`kPresets`, a aba Appearance), **nao** os temas de `theme.hpp`: o "Light" daqui tem superficie #FDFDFE e texto #181B20 (texto sobre botao #181B20 / #EBEBED = 14,54; o 14,27 do processo e do "Light" de `theme.hpp`). Misturas como em `file_panel_colors.hpp::FromPalette`; fundo normal do menu = `panel` (`window_palette.hpp:25`); icones como em `assets_spriteui.hpp` (`drawIcon`, `drawAudioIcon`, `drawAnimIcon`). "Depois": "Delete" em `colors_.text`, tinta fixa #12141A nos icones, contorno em `accent`. Refeito por script a partir do arquivo dos presets.

| Preset | Par | Hoje: texto / fundo | Razao | Depois: texto / fundo | Razao |
|---|---|---|---|---|---|
| Dark blue | "Delete" do menu, normal | #FFA6A6 / #13161E | 9.65 | #EEF2F8 / #13161E | 16.03 |
| Dark blue | "Delete" do menu, mouse em cima | #FFA6A6 / #70383F | 4.82 | #EEF2F8 / #70383F | 8.02 |
| Dark blue | sigla/desenho 3D | #13161E / #5A96E6 | 5.95 | #12141A / #5A96E6 | 6.08 |
| Dark blue | sigla/desenho SCN | #13161E / #BE6EDC | 5.54 | #12141A / #BE6EDC | 5.65 |
| Dark blue | sigla/desenho IMG | #13161E / #E67878 | 6.29 | #12141A / #E67878 | 6.42 |
| Dark blue | sigla/desenho TXT | #13161E / #AAAAB4 | 7.83 | #12141A / #AAAAB4 | 8.00 |
| Dark blue | sigla/desenho nota (som) | #13161E / #6EC882 | 8.79 | #12141A / #6EC882 | 8.98 |
| Dark blue | sigla/desenho figura (anim/sprite) | #13161E / #E6953C | 7.49 | #12141A / #E6953C | 7.65 |
| Dark blue | selecionado x vizinho (pede 3) | #2A5389 / #1E232D | 2.04 | #388FFA / #1E232D | 4.86 |
| Dark blue | contorno x miolo selecionado | #2A5389 / #2A5389 | 1.00 | #388FFA / #2A5389 | 2.39 |
| Graphite | "Delete" do menu, normal | #FFA6A6 / #16171A | 9.60 | #EEF0F3 / #16171A | 15.69 |
| Graphite | "Delete" do menu, mouse em cima | #FFA6A6 / #72393C | 4.75 | #EEF0F3 / #72393C | 7.77 |
| Graphite | sigla/desenho 3D | #16171A / #5A96E6 | 5.93 | #12141A / #5A96E6 | 6.08 |
| Graphite | sigla/desenho SCN | #16171A / #BE6EDC | 5.51 | #12141A / #BE6EDC | 5.65 |
| Graphite | sigla/desenho IMG | #16171A / #E67878 | 6.26 | #12141A / #E67878 | 6.42 |
| Graphite | sigla/desenho TXT | #16171A / #AAAAB4 | 7.80 | #12141A / #AAAAB4 | 8.00 |
| Graphite | sigla/desenho nota (som) | #16171A / #6EC882 | 8.75 | #12141A / #6EC882 | 8.98 |
| Graphite | sigla/desenho figura (anim/sprite) | #16171A / #E6953C | 7.45 | #12141A / #E6953C | 7.65 |
| Graphite | selecionado x vizinho (pede 3) | #2D5487 / #222428 | 2.04 | #3C90FB / #222428 | 4.89 |
| Graphite | contorno x miolo selecionado | #2D5487 / #2D5487 | 1.00 | #3C90FB / #2D5487 | 2.40 |
| Light | "Delete" do menu, normal | #FFA6A6 / #F1F2F5 | 1.67 | #181B20 / #F1F2F5 | 15.47 |
| Light | "Delete" do menu, mouse em cima | #FFA6A6 / #ECAFAF | 1.01 | #181B20 / #ECAFAF | 9.30 |
| Light | sigla/desenho 3D | #F1F2F5 / #5A96E6 | 2.71 | #12141A / #5A96E6 | 6.08 |
| Light | sigla/desenho SCN | #F1F2F5 / #BE6EDC | 2.91 | #12141A / #BE6EDC | 5.65 |
| Light | sigla/desenho IMG | #F1F2F5 / #E67878 | 2.56 | #12141A / #E67878 | 6.42 |
| Light | sigla/desenho TXT | #F1F2F5 / #AAAAB4 | 2.06 | #12141A / #AAAAB4 | 8.00 |
| Light | sigla/desenho nota (som) | #F1F2F5 / #6EC882 | 1.84 | #12141A / #6EC882 | 8.98 |
| Light | sigla/desenho figura (anim/sprite) | #F1F2F5 / #E6953C | 2.15 | #12141A / #E6953C | 7.65 |
| Light | selecionado x vizinho (pede 3) | #9BC0F6 / #FDFDFE | 1.84 | #2475EB / #FDFDFE | 4.29 |
| Light | contorno x miolo selecionado | #9BC0F6 / #9BC0F6 | 1.00 | #2475EB / #9BC0F6 | 2.34 |
| Night | "Delete" do menu, normal | #FFA6A6 / #0B0C0F | 10.48 | #E9ECF1 / #0B0C0F | 16.54 |
| Night | "Delete" do menu, mouse em cima | #FFA6A6 / #6A3336 | 5.25 | #E9ECF1 / #6A3336 | 8.28 |
| Night | sigla/desenho 3D | #0B0C0F / #5A96E6 | 6.47 | #12141A / #5A96E6 | 6.08 |
| Night | sigla/desenho SCN | #0B0C0F / #BE6EDC | 6.02 | #12141A / #BE6EDC | 5.65 |
| Night | sigla/desenho IMG | #0B0C0F / #E67878 | 6.84 | #12141A / #E67878 | 6.42 |
| Night | sigla/desenho TXT | #0B0C0F / #AAAAB4 | 8.51 | #12141A / #AAAAB4 | 8.00 |
| Night | sigla/desenho nota (som) | #0B0C0F / #6EC882 | 9.55 | #12141A / #6EC882 | 8.98 |
| Night | sigla/desenho figura (anim/sprite) | #0B0C0F / #E6953C | 8.14 | #12141A / #E6953C | 7.65 |
| Night | selecionado x vizinho (pede 3) | #2F4E82 / #15171C | 2.17 | #4F91FF / #15171C | 5.85 |
| Night | contorno x miolo selecionado | #2F4E82 / #2F4E82 | 1.00 | #4F91FF / #2F4E82 | 2.70 |

O contorno passa 3:1 contra a celula vizinha nos 4 presets (e o que o teste mede) e **nao passa** contra o miolo selecionado (2,34 a 2,70): a forma do contorno e a pista, o miolo so reforca. Nos presets escuros a tinta fixa muda pouco os icones (no Night cai um pouco, ainda acima de 5,6). Os desenhos novos de sprite, script e material ainda nao tem cor definida: entram no mesmo teste. Vizinho com o mouse em cima: nao calculado.
