# Plano 001 — Sprite Editor

Aberto em 24/12/2026. Commit-base `a06e68c` mais as mudanças locais, sem commit.

## 1. Pedido do João

"assim que criar o painter, mande ele analisar e revisar as janelas do editor, uma de cada. começando pelo sprite editor."

## 2. Réu

- `apps/editor/sprite_editor_panel.hpp` (1.566 linhas) e `editor_view_sprite.cpp`.
- Identidade na abertura (SHA-256, 12 primeiros): painel `21aef3663acd`, vista `33b2dd1266d3`. O passo 3.1 do plano 21 está mudando os dois; o parecer diz qual versão leu.
- De apoio, só leitura: `sprite_document.hpp`, `ui_tokens.hpp`, `theme.hpp`, `ui_style.hpp` e os componentes do SpriteUI que a janela usa.

Fora: o formato `.toolsprite`, a sintaxe dos scripts e as outras janelas.

## 3. Fase 1: análise (é isto que se julga agora)

Só leitura do código. O Painter entrega:

1. `docs/painter/MAPA_DA_UI.md`, com diagramas Mermaid: onde moram temas, medidas, fontes, escala, componentes e janelas, e quem usa quem. Só o que ele leu; o resto fica marcado "a mapear".
2. O parecer do Sprite Editor, no formato da ficha, dentro deste arquivo, com até 5 mudanças pequenas em ordem de impacto.
3. Pesquisa de dois ou três editores de sprite conhecidos, em `docs/painter/pesquisas/`, com links.

4. O que pode virar melhoria do próprio SpriteUI, em `docs/painter/MELHORIAS_SPRITEUI.md`. O Juiz avalia cada item.

| Item | Aceite |
|---|---|
| Achados | Cada um com arquivo e linha ou número; o que a pessoa sente vem primeiro |
| Contraste | Calculado nos seis temas de `theme.hpp` (Dark, Light, Midnight, Forest, Ember e High contrast), com o par de cores de cada conta |
| Custo | A medição que já existe, com a fonte; o que não houver fica "não medido" |
| Plano pequeno | Cada mudança tem arquivos, teste que falharia antes, custo esperado e como reverter |

## 4. Fase 2: mudança

**Bloqueada.** Só depois de o Juiz aprovar o plano pequeno da fase 1. Mudança de lugar que obrigue o João a reaprender a janela vira pergunta a ele.

## 5. Já em andamento, não repetir

O passo 3.1 do [plano 21](../planos/21_EXECUCAO.md) está mudando esta janela agora: contorno dos recortes reais, número, faixas por animação, arrastar para criar animação e botões de encaixe. Contrato K. O Painter avalia o conjunto contando com isso.

Defeitos de perda de trabalho já foram tratados no lote 1, a partir do [Flow 007](../flow/007_SPRITE_EDITOR_E_MESH_EDITOR.md).

## 6. Leis em jogo

4, 13, 34, 47, 74 e 136, mais as que o Juiz acrescentar. O pilar da lei 4 é "editor utilizável".

## 7. Não verificado

- Custo da janela aberta, em ms.
- O arquivo do painel tem 1.566 linhas e já passa do limite da lei 13. A dívida é conhecida (onda 5 do plano 19): nenhuma proposta pode aumentá-lo.
- Uso real pelo João: não há gravação nem observação dele trabalhando nesta janela.

## 8. Quem pode editar

Na fase 1, o Painter escreve só em `docs/painter/`. Cópia visual e programas de estudo vão para `C:/Users/espir/AppData/Local/Temp/claude/s/810860203891/scratchpad/painter`. Lá ele pode compilar o próprio programa de desenho, isolado; não compila o projeto.

## 9. Riscos e tamanho

- Tamanho: pequeno. Uma janela, um parecer, um mapa parcial.
- Risco de propor o que o passo 3.1 já entrega. Resposta: a seção 5.
- Risco de julgar por gosto. Resposta: cada achado tem prova e o que a pessoa sente.
- Defeitos abertos nesta janela (lei 2): o BUG-330 (sem objeto Sprite selecionado, Cols, Rows e pivôs não fazem nada e não avisam). Não perde trabalho; entra no parecer.

## 10. Parecer do Painter (fase 1)

```
PLANO 001 — Sprite Editor
```

Versao lida: painel `2a50e1908841` (1.537 linhas), vista `33b2dd1266d3`, sobreposicao `561ecad739bf`. O passo 3.1 ainda estava em andamento (o painel mudou durante a analise). Numeros de linha sao dessa versao; `painel` = `apps/editor/sprite_editor_panel.hpp`.

### RESUMO

A janela faz muito e as divisoes novas da folha ajudam. Mas em tela pequena botoes ficam um em cima do outro ou somem, passar o mouse apaga o texto do botao e a folha sobra com pouco espaco. Sao consertos pequenos, sem mudar nada de lugar.

### USO

| Tarefa | Hoje | Tropeco |
|---|---|---|
| Cortar a folha | Aba Slice, Cols/Rows no - e + | 10 cliques de 1x1 a 8x4; sem objeto Sprite nada acontece e nada avisa (BUG-330) |
| Criar animacao | Aba Anim, arrastar, "+New" (passo 3.1) | "+Frame" fica na fila de baixo, "+New" na aba a direita |
| Ver a animacao | "Play" na fila, FPS na aba Anim | Sem tecla para tocar ou andar um quadro |
| Pintar e gravar | Ferramenta a esquerda, cor embaixo, "Save image" | Alvos de cor minusculos |
| Ver de perto | Roda, - e +, "Fit" | "Fit" nao aparece na janela padrao de 1280x720 |

### O QUE JA ESTA BOM (fica)

Quatro zonas com lugares fixos; fila de quadros junto da folha; linha dupla e numero nos recortes; cor **e** ordem na animacao escolhida; atalhos numa tabela so; dica com o atalho na barra de cima e na esquerda; aviso quando nao ha Sprite; o "?" abre a ajuda.

### ACHADOS

| N | Gravidade | O que a pessoa sente | Prova |
|---|---|---|---|
| 1 | impede | Na janela estreita o zoom cobre o "Redo" e o "Snap" some; na padrao, "Fit" e fundo claro/escuro nao existem | painel:758 (`vx > row.x() + 110`); desenho em 800x600 e 1280x720 (janela 832x468: so "Divs") |
| 2 | atrapalha | Ao passar o mouse, o nome do botao quase some | painel:789 e 808 (texto sobre o destaque): 1,27 a 3,97:1 nas 10 paletas |
| 3 | atrapalha | A folha fica pequena e as ferramentas encolhem, mesmo sem pintar | painel:1459 (`bottomOpen_ = true`); area da folha 560x230 em 1280x720 e 248x228 em 800x600; botoes da esquerda com 20 e 14 px (`tool_editor_shell.hpp:170`) |
| 4 | atrapalha | Em portugues, quase toda a janela esta em ingles | painel:804-822: `smallButton` e abas sem `T()`; "Import image", "Save image", "Save sprite", "Select", "Snap" sem chave em `pt-BR.json` |
| 5 | atrapalha | A lista da direita escreve por cima do cabecalho de baixo e, rolada, por cima das abas | painel:840 aceita linha cortada e 654 nao recorta; no desenho de 1920x1080 "sprite_14" sai sobre "Brush & Color" |
| 6 | atrapalha | Aumentar o texto ou a escala em Appearance nao muda nada aqui | `view_painter.hpp:206`: `ShapePainter` sem `setFontScale`; alturas fixas (painel:62) |
| 7 | atrapalha | Sem objeto Sprite, Cols, Rows e pivo nao reagem (BUG-330) | `editor_view_sprite.cpp:502` (`if (!sp) return;`) |
| 8 | atrapalha | No tema claro, aviso e rodape da folha quase nao se leem | aviso 1,45:1; selo "WxH" 1,77:1 (preset Light) e 2,98:1 (tema Light), painel:1357 |
| 9 | incomoda | Nao da para saber qual aba ou linha esta escolhida | so muda o fundo: 1,23 a 1,38:1 |
| 10 | incomoda | Canais de cor e amostras dificeis de acertar | painel:1164 (9 px, passo 13) e 1180 (12 px, passo 14/16) |
| 11 | incomoda | O selo "256x128 px" cobre um recorte | painel:1357; desenho em 1280x720 |
| 12 | incomoda | "Col", "Lay", "Warn", "->", "Dup" sem dica | painel:822; so barra de cima, esquerda e recortes tem dica |

### PROPOSTA

```
HOJE (800x600)                              PROPOSTO
+-----------------------------------+       +-----------------------------------+
| [Import][Save img][Save spr]|[Und]|       | [I][S][E] [U][R] [Sn]  [bg][Fit][Divs][-][+]
|   [Redo]-][+]S   (sobrepostos)    |       +--+------------------+-------------+
+--+------------------+-------------+       |  | folha            | abas        |
|  | folha 248x228    | abas        |       |  | 248x298          | so linhas   |
|14|                  | lista vaza  |       |19|                  | inteiras    |
|px+------------------+ para baixo  |       |px+------------------+             |
|  | fila             |             |       |  | fila             |             |
+--+------------------+-------------+       +--+------------------+-------------+
| v Brush & Color (aberta, 96 px)   |       | ^ Brush & Color (26 px)           |
+-----------------------------------+       +-----------------------------------+
```

Nada muda de lugar. Prototipo em cores nao foi feito: sao medidas, uma cor e textos (ficha, "mudanca pequena").

### PLANO PEQUENO

| N | Mudanca | Arquivos | Teste que falha antes | Custo | Reverter |
|---|---|---|---|---|---|
| 1 | Barra de cima nunca se sobrepoe: reserva zoom e botoes da vista; sem espaco, botoes so com icone (a dica ja tem o nome) e o status sai primeiro | novo `sprite_editor_topbar.hpp` (sai `buildTopBar`; o painel so encolhe); novo `tests/test_sprite_editor_layout.cpp` e alvo no `CMakeLists.txt` | `sprite_topbar_never_overlaps` e `sprite_topbar_keeps_fit`, em 520, 832 e 1248 de largura | o mesmo numero de formas | voltar a funcao ao painel |
| 2 | Mouse em cima usa `btnHover` (superficie + 14% do texto) com contorno de destaque: 8,5 a 13:1 | `panel_frame.hpp` (campo novo; o Mesh Editor nao muda), painel:789 e 808 | `sprite_hover_text_contrast` >= 4,5 nas paletas | um contorno so no botao sob o mouse | 2 linhas |
| 3 | Faixa de cor recolhida fora da pintura; abre ao escolher ferramenta de pintura, e o clique no cabecalho continua mandando (**depende da pergunta 1**) | painel | `sprite_bottom_closed_outside_paint`: folha com 300 px de altura em 1280x720 (hoje 230) | menos formas | 1 linha |
| 4 | Textos pelo `T()`, com `pt-BR` e `es`; conferir que cabem no botao (**pergunta 2**) | painel, `assets/lang/pt-BR.json`, `es.json`; o Flow ajusta a ajuda, que cita "Save sprite" | `sprite_labels_are_translated` | uma consulta por rotulo por quadro; nao medido | tirar `T()` |
| 5 | Lista da direita so desenha e aceita clique em linha inteira | painel:840 | `sprite_right_list_stays_inside_panel` | menos formas | 1 linha |

O painel nao cresce em nenhuma. Fora das 5, para planos proprios: escala de texto (achado 6), BUG-330 (7), contraste do tema claro (8), alvos, teclado e estado escolhido (9 a 12).

### ACESSIBILIDADE

Contraste por script (replica `theme_colors::From` e `deriveTokens`). Os 6 temas de `theme.hpp` foram lidos como tema aplicado (5 cores-base); os 4 presets sao os que a janela usa de fabrica. Texto pede 4,5:1; parte de controle, 3:1.

| Paleta | apagado/painel | texto/mouse em cima (hoje) | ligado/botao | aviso/painel | apagado/selo |
|---|---|---|---|---|---|
| Dark | 4,50 #7E8083/#17171A | 2,71 #E6E8ED/#428CF5 | 1,35 #434345/#2F2F35 | 10,83 | 4,70 |
| Light | **3,20** #85868A/#F0F0F2 | 3,79 #1A1C21/#2973E6 | 1,23 #D8D9DA/#EFEFF2 | **1,45** #FFBE46/#F0F0F2 | **2,98** #85868A/#3B3D42 |
| Midnight | **4,40** #71788C/#0A0D1A | 3,33 #D9E3FF/#7366F2 | 1,32 #383A41/#20263A | 11,72 | 4,30 |
| Forest | 4,61 #79857A/#121A14 | 1,92 #E0F0E0/#4CC26B | 1,35 #424642/#28352A | 10,78 | 4,82 |
| Ember | 4,51 #867D78/#1A1414 | 2,32 #F2E6DB/#F57333 | 1,34 #44403F/#372B28 | 10,99 | 4,65 |
| High contrast | 5,28 #808080/#000000 | **1,27** #FFFFFF/#FFE61A | 1,38 #363636/#1E1E1E | 12,71 | 4,78 |
| Dark blue (preset) | 7,55 | 2,89 #EEF2F8/#388FFA | 1,37 | 10,91 | 7,83 |
| Graphite (preset) | 6,69 | 2,79 | 1,36 | 10,86 | 6,97 |
| Light (preset) | 5,47 | 3,97 | 1,23 | **1,48** | **1,77** #5C626F/#3B3D43 |
| Night (preset) | 6,97 | 2,59 | 1,35 | 11,85 | 6,76 |

Texto principal sobre painel: 14,6 a 21:1 (passa). Daltonismo: a faixa de cor das animacoes **nao escolhidas** depende da cor (vermelho e verde se confundem); a dica diz o nome. Teclado: so atalhos de ferramenta, com o ponteiro na janela; abas, listas, fila e botoes da direita nao tem foco. Alvos: - e + de 20 px passam pelo espaco em volta; canais, amostras e a barra esquerda a 14 px nao passam.

### CUSTO

Antes: **nao medido** (nem a janela no Profiler, zona "Panels"). O teste de 500 recortes do passo 3.1 nao foi rodado por mim. Depois: medir com o Profiler, mesma cena e tamanho, tres vezes.

### PERGUNTAS AO JOAO

1. Faixa de pincel e cor: (a) recolhida fora da pintura; (b) aberta como hoje. Recomendo (a).
2. Nomes da janela em portugues: (a) traduzir, mantendo "Sprite" e "FPS"; (b) manter ingles como termo tecnico. Recomendo (a).
3. Janela estreita: (a) botoes de cima so com icone; (b) segunda linha de botoes. Recomendo (a): nao rouba altura da folha.

### NAO VERIFICADO

Editor nao foi aberto; janela encaixada no dock; escala de 125% a 200% na tela; espanhol; `--ui-sdl` contra GPU (o desenho usou o renderizador de software do SDL, sem dados do host: sem avisos, camadas vazias, sem mensagem de sem Sprite); mouse em cima desenhado (a conta e pelo codigo); Mesh Editor; custo; uso real pelo Joao; testes novos nao escritos.

### ENTREGA

Commit-base `a06e68c` mais mudancas locais. Escrito so em `docs/painter/`: este parecer, `MAPA_DA_UI.md`, `pesquisas/2026-12-24_editores_de_sprite.md`, dois itens em `MELHORIAS_SPRITEUI.md`. Programa de estudo em `.../scratchpad/painter/` (temporario). Nenhum codigo do projeto mudou. Reverter: apagar esses textos.

## 11. Complemento da fase 2 (25/12/2026)

Responde as lacunas do [processo 028](../processos/028_PAINTER.md), secao 5. Onde diferir da secao 10, vale esta. Nenhum codigo do projeto mudou. Passo 3.1 terminado; painel `2a50e1908841`, **1.537 linhas** (`wc -l`), vista `33b2dd1266d3`, sobreposicao `561ecad739bf`.

Decisoes: pergunta 1, Joao ("Sigo a sua recomendacao": faixa recolhida); perguntas 2 (traduzir, mantendo "Sprite" e "FPS") e 3 (so icones na janela estreita), coordenacao.

### 11.1 O antes

Maquina: Xeon E5-2666 v3 2,9 GHz (20 processadores logicos), 32 GB, Windows 11; sem `cl`, `cmake`, `ctest` ou editor rodando no inicio. Release `/O2 -MT`, painel real com o renderizador de software do SDL. 50 quadros de aquecimento e 500 medidos, 3 vezes.

"Montar" vai do inicio de `draw()` ate antes de `drawPaintList`: e a base do aceite. "Com raster" inclui o desenho por software (nao e o caminho da GPU: so referencia). Relogio e contador de formas foram postos numa **copia** do painel na pasta temporaria.

Comando (na raiz, com `W` = pasta `painter` temporaria): `CRT=-MT LIBS="<SpriteUI, SpriteUI_TextStb e SDL3-static de out/_deps e as do Windows>" python3 $N/ut.py $W/bench.cpp`.

"Mouse" = ponteiro no meio da folha. Cada celula: menor a maior das 3 vezes, em ms.

| Caso (janela; area da folha) | Recortes | Ponteiro | Montar, media | Montar, p95 | Com raster, media | Formas |
|---|---|---|---|---|---|---|
| tela 800x600 (520x390; 248x228) | 32 | fora | 0,27-0,29 | 0,34-0,40 | 14,0-14,7 | 697 |
| | 32 | mouse | 0,29-0,29 | 0,35-0,37 | 14,3-14,9 | 699 |
| | 500 | fora | 2,29-2,36 | 3,06-3,09 | 21,4-21,8 | 4.869 |
| | 500 | mouse | 2,30-2,36 | 2,99-3,21 | 21,4-21,8 | 4.871 |
| janela 832x468 (tela 1280x720; 560x230) | 32 | fora | 0,42-0,51 | 0,75-0,90 | 24,7-25,5 | 925 |
| | 32 | mouse | 0,36-0,44 | 0,46-0,84 | 24,9-26,1 | 927 |
| | 500 | fora | 2,37-2,42 | 3,20-3,29 | 33,1-33,5 | 4.974 |
| | 500 | mouse | 1,98-2,29 | 2,99-3,11 | 31,3-33,2 | 4.976 |
| tela 1920x1080 (1248x702; 976x464) | 32 | fora | 0,56-0,63 | 0,63-0,76 | 65,0-65,9 | 1.574 |
| | 32 | mouse | 0,55-0,56 | 0,61-0,63 | 65,7-66,9 | 1.576 |
| | 500 | fora | 2,44-2,70 | 2,93-3,32 | 80,1-81,8 | 6.418 |
| | 500 | mouse | 2,36-2,45 | 3,08-3,40 | 78,7-79,3 | 6.420 |

Lido: com 500 recortes a janela monta em cerca de 2,4 ms, **acima** da meta da ficha (1 ms para todos os paineis). Nenhuma das 5 mudancas trata disso; fica para plano proprio. A variacao entre vezes chega a 20% (janela 832x468, 32): o "depois" roda antes e depois alternados, na mesma sessao. Aceite: media do depois dentro da faixa ou abaixo do maximo do antes.

### 11.2 Mudanca 1: barra com prioridade no SpriteUI

API (`Widgets/Toolbar.hpp`), tudo no fim das estruturas e neutro por padrao:

```cpp
enum class ToolbarOverflow : std::uint8_t { None, Fit };        // None = hoje
enum class ToolbarItemForm : std::uint8_t { Full, Compact, Hidden };

struct ToolbarItem {            // ...campos de hoje...
    float extent = 0.0f;        // tamanho no eixo da barra; 0 = style.itemWidth (ou itemHeight)
    float compactExtent = 0.0f; // so icone; 0 = nao tem forma curta
    std::uint8_t priority = 0;  // menor perde primeiro
    bool trailing = false;      // encosta no fim da barra
};
struct ToolbarStyle {           // ...campos de hoje...
    ToolbarOverflow overflow = ToolbarOverflow::None;
};
struct ToolbarLayout {          // ...campos de hoje...
    std::vector<ToolbarItemForm> forms;   // alinhado com itemRects
};
// Assinatura igual a de hoje; continua pura.
[[nodiscard]] ToolbarLayout LayoutToolbar(Rect bounds, const ToolbarControl&, const ToolbarStyle& = {}) noexcept;
```

Quando falta espaco (`Fit`):
1. Encurta (`compactExtent > 0`) em ordem crescente de prioridade; empate, o de indice maior.
2. Ainda nao cabe: esconde na mesma ordem. Escondido tem retangulo vazio, que `HitTest` e `BuildToolbarItems` de hoje ja ignoram (`Toolbar.cpp:205`).
3. Separador sem item visivel de um dos lados some.

Garantia: nenhum par de itens visiveis se sobrepoe e todos ficam dentro de `bounds`. Com `None` e campos no padrao, os retangulos sao os de hoje. O rotulo continua com o chamador (`Toolbar.hpp:111`), que desenha texto so em `Full`.

Testes em `third_party/SpriteUi/tests/test_toolbar.cpp` (falham antes: os campos nao existem, e o de varredura falha no layout de hoje): `TestDefaultsUnchanged`, `TestShortensByPriority`, `TestHidesWhenStillTooNarrow`, `TestTrailingSticksToEnd`, `TestNeverOverlapsAtAnyWidth` (0 a 600 px). Depois, `python tools/testes/spriteui_tests.py` inteiro.

Uso no editor: `sprite_editor_topbar.hpp` monta os itens a partir de `toolRegistry()`, mede o rotulo (`extent` = 36 + texto; `compactExtent` = 26), guarda o `ToolbarControl` e so o refaz se idioma ou estado mudar, chama `LayoutToolbar` com `Fit` e desenha com a `ShapeList`, como hoje. O clique continua no `buttons_` do painel. Prioridade: status 0 (sem forma curta), Snap 10, Redo 11, Undo 12, Save sprite 13, Save image 14, Import 15; `-`, `+`, Fit, Divs e fundo 200, `trailing`. `toolbar_row.hpp` e o Mesh Editor nao mudam.

Conta por soma das larguras medidas (nao desenhada): tudo so com icone mais os botoes da vista = cerca de 440 px, cabe nos 492 uteis da janela de 520. Em portugues a 832 px, encurtam Snap, Redo e Undo.

Testes do editor: `sprite_topbar_never_overlaps` e `sprite_topbar_keeps_fit` (520, 832 e 1248; en, pt-BR, es).

### 11.3 Mudanca 2 e item 2: contraste

Na biblioteca, novo cabecalho `include/SpriteUi/Core/ColorContrast.hpp`, so `inline`. A SpriteUI nao tem tipo `Color`: usa `Vec4`. Entrada em **sRGB reto** (como `ToolbarStyle`), nunca linear; alfa ignorado (quem tem transparencia compoe antes).

```cpp
namespace ToolEngine::SpriteUi {
[[nodiscard]] inline float RelativeLuminance(Vec4 srgb) noexcept;              // WCAG 2.x
[[nodiscard]] inline float ContrastRatio(Vec4 a, Vec4 b) noexcept;             // 1 a 21
[[nodiscard]] inline Vec4 EnsureContrast(Vec4 fg, Vec4 bg, Vec4 toward, float minRatio) noexcept;
    // ate 12 passos de 25% em sRGB reto rumo a `toward`; alfa 1; igual ao editor hoje
}
```

Teste `tests/test_color_contrast.cpp` (preto/branco 21,00; branco/branco 1,00; #777777 no branco 4,48; #767676 4,54; vermelho puro 4,00; azul puro 8,59; simetria; `EnsureContrast` que ja cumpre nao muda nada).

`theme_colors.hpp`: `Luminance`, `Contrast` e `EnsureContrast` mantem nome e assinatura e passam a converter `Rgb` para `Vec4` e chamar a biblioteca. **Prova ja feita** com um prototipo: nas 10 paletas, 1.000 pares, maior diferenca de razao 0,000000000 e 0 resultados diferentes (bit a bit) em `EnsureContrast`. O teste `test_theme_colors.cpp` guarda os `toggleOnText` de hoje. O alvo `editor_theme_colors_tests` passa a ligar `SpriteUi::SpriteUI` (so cabecalho) e o comentario "sem SpriteUI" muda.

No painel: `panel_frame.hpp` ganha `buttonHover` (= `btnHover`); linhas 789 e 808 usam-no, com contorno de destaque. Contraste do texto: 8,5 a 13:1. Teste `sprite_hover_text_contrast` (>= 4,5 nas 10 paletas).

### 11.4 Mudanca 3: faixa de pincel e cor

Regra, so no painel, sem gravar em arquivo:

| Momento | Faixa |
|---|---|
| Abrir o editor | recolhida |
| Entrar na pintura (escolher qualquer ferramenta de pintura) | abre sozinha |
| Trocar de uma ferramenta de pintura para outra | fica como esta |
| Sair da pintura (tecla V ou "Select") | recolhe sozinha |
| Clique no cabecalho, pintando ou nao | inverte, e vale ate a proxima entrada ou saida da pintura |

"Pintando" = `paintMode_` (`v.paintMode && v.hasSprite`). Fechar e reabrir a janela nao conta como entrada se a pintura ja estava ligada.

Codigo: `bottomOpen_` nasce `false`; funcao pura `bottomAfterPaint(aberta, pintavaAntes, pinta)` (devolve `pinta` se mudou, senao `aberta`) em `sprite_editor_topbar.hpp`. Em `draw()`, a linha que ja define `paintMode_` vira `syncPaint(...)`, que aplica a regra e refaz o layout **no mesmo quadro** (as linhas de layout de `prepare` viram `relayout()`), sem a funcao `draw` crescer.

Testes (falham antes): `sprite_bottom_closed_outside_paint` (nasce fechada; folha 70 px mais alta: 300 em 1280x720), `sprite_bottom_opens_on_paint`, `sprite_bottom_tool_switch_keeps_state`, `sprite_bottom_header_click_holds_until_mode_changes`. Reverter: inicial `true` e tirar `syncPaint`.

### 11.5 Mudanca 4: traducao

Onde entra: `smallButton` traduz o rotulo num lugar so (todos sao fixos); abas e `out.text` chamam `T()`. Frases com numero sao **concatenadas** (`T("Cols") + ": " + n`): nenhum formato `%d` vem do arquivo de idioma, para uma traducao errada nao virar erro de memoria. Ficam sem chave: "Sprite", "FPS", "Px", "Norm", R G B A, as iniciais TL..BR e os atalhos.

Largura medida com o `ShapePainter` e a fonte do editor (11 pt; 12 na barra). Cabem todas, com tres cuidados:
- "Round"/"Square": "Quadrado" mede 50 e "Cuadrado" 49, botao util de 40. O botao passa de 44 a 58 e o resto da linha anda 14 px.
- "Play": "Reproducir" mede 54, util 42. O botao passa de 46 a 62.
- "Light bg"/"Dark bg", hoje traduzidas, **cortam** (59 e 67 px em 42): o valor muda para "Claro" e "Escuro"/"Oscuro". "Round" usa "Redon.".

Custo de `T()`: 100 chamadas = 0,018 a 0,020 ms (media; p95 ate 0,021). Com cerca de 60 por quadro, perto de 0,012 ms, 4% de montar a janela de 32 recortes, dentro da variacao. `tr()` guarda a chave vista num `std::set` e aloca para chave longa (`i18n.hpp:87`): medido junto, nao mudado aqui.

Teste: `sprite_labels_are_translated` (cada chave abaixo existe em pt-BR e es e cabe no botao). A ajuda (do Flow) cita "Save sprite" e "Save image" em `help_2d.hpp`.

**Chaves novas (62)**, nos dois arquivos:

| Chave | pt-BR | es |
|---|---|---|
| Import image | Importar imagem | Importar imagen |
| Save image | Salvar imagem | Guardar imagen |
| Save sprite | Salvar sprite | Guardar sprite |
| Snap | Encaixe | Ajuste a píxel |
| Select | Selecionar | Seleccionar |
| Select All | Selecionar tudo | Seleccionar todo |
| Crop | Aparar | Recortar |
| Pencil | Lápis | Lápiz |
| Eraser | Borracha | Borrador |
| Fill | Balde | Rellenar |
| Eyedropper | Conta-gotas | Cuentagotas |
| Rectangle | Retângulo | Rectángulo |
| Slice | Cortar | Corte |
| Col | Col. | Col. |
| Lay | Cam. | Capas |
| Anim | Anim. | Anim. |
| Warn | Avisos | Avisos |
| Use asset | Usar asset | Usar asset |
| New W | Nova L | Nueva An |
| New H | Nova A | Nueva Al |
| New image | Nova imagem | Nueva imagen |
| Cols | Colunas | Columnas |
| Apply | Aplicar | Aplicar |
| Resize 0.5x | Reduzir 0,5x | Reducir 0,5x |
| Resize 2x | Ampliar 2x | Ampliar 2x |
| Slices | Recortes | Recortes |
| Pivot 9-Pos | Pivô em 9 posições | Pivote en 9 posiciones |
| Mode: Pixels | Modo: pixels | Modo: píxeles |
| Mode: 0..1 | Modo: 0..1 | Modo: 0..1 |
| Copy Pivot to All | Copiar pivô para todos | Copiar pivote a todos |
| Named points | Pontos nomeados | Puntos con nombre |
| +Add | +Novo | +Nuevo |
| Main | Princ. | Princ. |
| Del | Apag. | Borr. |
| Only the main pivot (Add creates points) | Só o pivô principal (+Novo cria pontos) | Solo el pivote principal (+Nuevo crea) |
| Circle | Círculo | Círculo |
| +New | +Novo | +Nuevo |
| Merge | Mesclar | Combinar |
| No clips. +New, then pick slices in the strip. | Sem animação: +Novo e marque. | Sin animación: +Nuevo y marque. |
| Play: Once | Tocar: uma vez | Reproducir: una vez |
| Play: Ping-pong | Tocar: vai e volta | Reproducir: ida y vuelta |
| Play: Loop | Tocar: em ciclo | Reproducir: en bucle |
| slice | recorte | recorte |
| Pick a frame in the strip | Escolha um quadro na fila | Elija un cuadro en la fila |
| Time | Tempo | Tiempo |
| auto | auto | auto |
| No warnings | Sem avisos | Sin avisos |
| warning(s) | aviso(s) | aviso(s) |
| Overlap | Sobrepostos | Superpuestos |
| Empty slice | Recorte vazio | Recorte vacío |
| Brush & Color (RGBA) | Pincel e cor (RGBA) | Pincel y color (RGBA) |
| Brush & Color (click to expand) | Pincel e cor (clique para abrir) | Pincel y color (clic para abrir) |
| Round | Redon. | Redon. |
| Sz | T | T |
| Tol | Tol | Tol |
| Solid | Cheio | Lleno |
| Onion | Cebola | Cebolla |
| +Frame | +Quadro | +Cuadro |
| Dup | Dupl. | Dupl. |
| No clip: Anim tab > +New | Sem animação: aba Anim. > +Novo | Sin animación: pestaña Anim. > +Nuevo |
| Enter = ok, Esc = cancel | Enter = ok, Esc = cancela | Enter = ok, Esc = cancela |
| warn | aviso | aviso |

**Mudam de valor (2):**

| Chave | pt-BR | es |
|---|---|---|
| Light bg | Claro | Claro |
| Dark bg | Escuro | Oscuro |

**Ja existem, o painel so passa a usar (26):** Undo = Desfazer / Deshacer; Redo = Refazer / Rehacer; Alpha = Alfa / Alfa; Duplicate = Duplicar / Duplicar; Pivot = Pivô / Pivote; Brush = Pincel / Pincel; Line = Linha / Línea; Import... = Importar... / Importar...; Rows = Linhas / Filas; Rename = Renomear / Renombrar; All = Tudo / Todo; Name = Nome / Nombre; Off = Desligado / Desactivado; Box = Caixa / Caja; Offset X = Deslocamento X / Desplaz. X; Offset Y = Deslocamento Y / Desplaz. Y; Flat = Plana / Plana; Opacity = Opacidade / Opacidad; Speed = Velocidade / Velocidad; Frame = Quadro / Cuadro; Square = Quadrado / Cuadrado; Edge = Aresta / Arista; Play = Tocar / Reproducir; Pause = Pausar / Pausar; Divs = Divisões / Divisiones; Fit = Ajustar / Ajustar. A chave "Sprite Editor" ja e usada.

### 11.6 Mudanca 5 e tamanho (leis 13 e 34)

`buildRightPanel` tem **292 linhas** (817 a 1108). A mudanca 5 troca uma linha (840): `ry >= viewTop && ry + rh <= viewTop + rightViewH_`. A mudanca 4 troca textos na mesma linha. Para a funcao **diminuir**, um corte pequeno: o bloco da aba Warn (1078 a 1095, so texto, sem botao) vai para `sprite_editor_warn_tab.hpp` como `float appendWarnTab(...)`: a funcao cai para cerca de 275. `draw()` (164) e `handleEvent` (214) nao crescem. Testes: `sprite_right_list_stays_inside_panel`; a aba Warn e movida sem mudar o desenho (mesmas formas antes e depois).

| Arquivo | Antes | Previsao |
|---|---|---|
| `sprite_editor_panel.hpp` | 1.537 | cerca de 1.495 (sai `buildTopBar`, 45, e a aba Warn, 18; entram cerca de 20). Teto: menor que 1.537 |
| `buildRightPanel` | 292 | cerca de 275 |
| `sprite_editor_topbar.hpp` | 0 | cerca de 110 |
| `sprite_editor_warn_tab.hpp` | 0 | cerca de 30 |
| `Toolbar.cpp` | 241 | cerca de 320 |

### 11.7 Arquivos, ordem e reversao

Alem da lista do processo 028, **precisam entrar**: `third_party/SpriteUi/src/Widgets/Toolbar.cpp` (o layout mora ali, nao no cabecalho), `third_party/SpriteUi/CMakeLists.txt` (alvo do teste de contraste), `tests/test_toolbar.cpp` e `tests/test_color_contrast.cpp` da biblioteca, `apps/editor/sprite_editor_warn_tab.hpp` e `apps/editor/tests/test_theme_colors.cpp`. `toolbar_row.hpp` sai da lista.

Ordem, cada passo com o seu teste: contraste na biblioteca; barra na biblioteca; depois 2, 5 (com o corte), 3, 1 e 4. Cada um se reverte sozinho, desfazendo os seus arquivos.

### 11.8 Visto a mais e nao verificado

- Com a area da folha ate 260 px de largura, **a fila de quadros some inteira** (painel:486): e o caso da tela 800x600. O wireframe da secao 10 a mostrava ali; estava errado. A mudanca 3 nao resolve (e largura). Fica para plano proprio.
- Nao verificado: nada das 5 mudancas foi escrito nem desenhado (so o contraste tem prototipo); custo no editor real e na GPU; escala 125 a 200%; larguras da barra pela soma, nao pelo desenho; `spriteui_tests.py` nao rodado.

## 12. Correcoes depois do terceiro julgamento (25/12/2026, coordenacao)

Onde diferir da secao 11, vale esta.

### 12.1 Mudanca 2: conta por paleta

Texto (`text`) sobre `btnHover` (superficie e texto misturados a 14%), pela formula da WCAG 2.x. "Hoje" e o texto sobre a cor de destaque.

| Paleta | Texto | Fundo novo | Hoje | Depois |
|---|---|---|---:|---:|
| Dark | #E6E8ED | #3F3F44 | 2,71 | 8,52 |
| Light | #1A1C21 | #DDDDE0 | 3,79 | 12,58 |
| Midnight | #D9E3FF | #30364B | 3,33 | 9,36 |
| Forest | #E0F0E0 | #38453A | 1,92 | 8,55 |
| Ember | #F2E6DB | #473A37 | 2,32 | 8,81 |
| High contrast | #FFFFFF | #313131 | 1,27 | 13,04 |
| Dark blue | #EEF2F8 | #3B404A | 2,89 | 9,28 |
| Graphite | #EEF0F3 | #3E4045 | 2,79 | 9,04 |
| Light (preset) | #181B20 | #DDDEDF | 3,97 | 12,81 |
| Night | #E9ECF1 | #33353A | 2,59 | 10,40 |

A coordenacao rodou a conta de novo em 25/12, num programa a parte que copia as cores de `theme.hpp`. O teste `sprite_hover_text_contrast` refaz a mesma conta com as paletas do proprio editor.

### 12.2 Item 2 do SpriteUI: prova dentro do projeto

A prova dos 1.000 pares foi feita num prototipo temporario e nao conta como prova: ninguem consegue repeti-la. Ela vira o teste `contrast_library_matches_editor_formula`, em `apps/editor/tests/test_theme_colors.cpp`: guarda uma copia da formula de hoje e a compara com a da biblioteca, bit a bit, nas 10 paletas e em todos os pares de cor de cada uma. Comando: `ctest --test-dir out -C Release -R Editor.ThemeColors`, que tem de rodar exatamente um teste. Se der diferenca, a mudanca nao entra.

### 12.3 Mudanca 4: o que muda de lugar

A frase "Nada muda de lugar" da secao 10 vale para as mudancas 2 e 5. Na 4, duas linhas andam, porque o texto traduzido **corta** no botao de hoje:

| Botao | Hoje | Depois | Efeito |
|---|---:|---:|---|
| Round / Square | 44 px | 58 px | o resto da linha anda 14 px |
| Play / Pause | 46 px | 62 px | o resto da linha anda 16 px |

Em ingles as posicoes tambem mudam: largura unica para todos os idiomas, para o lugar do botao nao depender da lingua. O teste `sprite_labels_are_translated` confere tambem que a ultima peca de cada linha continua dentro do painel em 520, 832 e 1248 px.

### 12.4 Mudanca 5: uma funcao por aba

`buildRightPanel` deixa de ter 292 linhas. Cada aba vira uma funcao membro, definida em `sprite_editor_right_tabs.hpp` (novo, incluido no fim do painel); `sprite_editor_warn_tab.hpp` sai da lista.

| Funcao | Linhas de hoje | Tamanho |
|---|---|---:|
| `appendSliceTab` | 842 a 902 | 61 |
| `appendPivotTab` | 903 a 957 | 55 |
| `appendColliderTab` | 958 a 980 | 23 |
| `appendLayersTab` | 981 a 1012 | 32 |
| `appendAnimTab` | 1013 a 1077 | 65 |
| `appendWarnTab` | 1078 a 1095 | 18 |
| `buildRightPanel` (faixa de abas, recorte, rolagem) | o resto | cerca de 45 |

Todas recebem `const Values&`, a `ShapeList` e um `RightRows` com o que hoje sao variaveis locais: `y`, `contentX`, `contentW`, `viewTop`, `viewH` e `visible(ry, rh)`, onde entra a conta corrigida. O painel cai para cerca de 1.260 linhas.

E mudanca de lugar, sem mudar o desenho: o teste `sprite_right_tabs_draw_the_same` grava a lista de formas das seis abas antes de mover e compara depois. A correcao da lista vem em passo separado, com `sprite_right_list_stays_inside_panel`.

Ordem: contraste na biblioteca; barra na biblioteca; mudanca 2; mover as abas; 5; 3; 1; 4.

## 13. Execucao (25/12/2026)

Feito, na ordem da 12.4, com teste vermelho antes (na mudanca 1 da 12.4, "mover as abas", a prova e a assinatura gravada antes e igual depois): contraste na SpriteUI, barra com prioridade na SpriteUI, mudanca 2, abas em `sprite_editor_right_tabs.hpp`, 5, 3, 1 e 4. Nada ficou pela metade no codigo.

| Medida | Antes | Depois |
|---|---|---|
| `sprite_editor_panel.hpp` | 1.537 linhas | 1.351 |
| Maior funcao de aba | `buildRightPanel`, 292 | `appendAnimTab`, 71 |
| Folha em 1280x720, fora da pintura | 230 px | 300 px |
| Folha em 800x600 | 248x228 | 248x298 |
| Tempo de montar a janela | tabela 11.1 | **nao medido** (desligamento do computador interrompeu a medida) |

Testes rodados, compilados isolados: `test_sprite_editor_layout` (novo), `test_q216_q217`, `test_theme_colors`, `test_sprite_sheets`, `test_sprite_sheet_overlay`, todos com 0 falhas; SpriteUI `spriteui_tests.py` 48 de 48; `check_laws.py` 0 pioras; `check_translations.py` 0 sem traducao; 33 `.cpp` que incluem `theme_colors.hpp` compilados so em sintaxe, 0 erros. Desenho conferido em 800x600 e 1280x720.

Visto a mais:
- Em portugues a 832 px, "Salvar sprite" tambem fica so com o icone, porque o status so some depois de todos encurtarem (regra da 11.2).
- As chaves novas "Snap", "Select", "Select All", "Del" e "Merge" tambem traduzem o Mesh Editor, que antes as mostrava em ingles. A barra dele nao encurta; em espanhol ("Ajuste a pixel", 46 px a mais) pode encostar no zoom em janela estreita. Nao desenhado.
- A ajuda cita "Save sprite" e "Save image" em ingles (Flow).

Nao verificado: tempo "depois"; editor aberto; dock; escala 125 a 200%; GPU; Mesh Editor desenhado; `ctest` do projeto (falta o build; o item 2 do Juiz pede `ctest --test-dir out -C Release -R Editor.ThemeColors`).
