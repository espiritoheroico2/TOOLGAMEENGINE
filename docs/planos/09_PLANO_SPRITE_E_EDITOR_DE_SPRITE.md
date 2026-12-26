# 09 — Sprite e Editor de Sprite

> Reestruturado em 23/12/2026 no [modelo de plano](MODELO_DE_PLANO.md). A ordem entre planos fica no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O diagnóstico e o desenho antigos estão na [versão antiga](../finalizados/planos_antes_2026-12-23/09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md). Tudo aqui foi conferido lendo o código. Nada foi compilado nem visto na tela.

> **Transferido em 24/12/2026:** gravação dos recortes, desfazer de clipes, grade sem perder nomes, divisões da folha e o arquivo único de animações passaram para o [plano 21](21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) (etapas E4, E5 e E6). Aqui ficam a pintura e a vista.

## 1. Objetivo

Pintar e recortar sprites sem perder trabalho. Ter as ferramentas comuns de pixel art. Usar os controles do SpriteUI, e não controles feitos à mão.

## 2. É necessário?

| Problema | Prova | Se nada for feito |
|---|---|---|
| Pintura não salva some (**corrigido em 23/12; visto na tela ao trocar de objeto e voltar**) | `editor_view_sprite.cpp` carregava a imagem quando o caminho muda, e `sprite_paint::begin` descarta camadas e desfazer sem olhar `dirty` | Trocar o objeto selecionado apaga o trabalho, sem aviso |
| Desfazer sem limite de memória | `State::history` guarda até 64 cópias de todas as camadas. Conta: 2048 × 2048 × 4 = 16 MiB por camada; 64 cópias = 1 GiB por camada (não medido) | Falta de memória em imagem grande |
| Controles duplicados | `color_popup.hpp` tem 48 cores e arrasto próprios; o Sprite Editor tem 4 barras RGBA e 8 cores próprias. `ColorPickerControl` e `ToolbarControl` já existem | Três seletores de cor para manter |
| Editor incompleto | Pedido do usuário "melhorar Sprite Editor (visual + uso)" ([plano 05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md), seção 6.2 e 2.3) | O pedido fica aberto |
| Arquivo acima do limite | `sprite_editor_panel.hpp` tem 1.570 linhas | Ele não pode crescer (lei 13) |

## 3. Estado real

| Item | Situação | Onde |
|---|---|---|
| Sprite branco (Inspector) | Feito | `InspectorPanel::spriteSection()`, com `assetRowStr` e `syncSprite` |
| Sprite branco (shader) | Feito | teste `spriteKeepsTexture` em `apps/gpu_test/material_texture_checks.hpp` |
| `ColorPicker` com paleta e ponteiro, e `Toolbar` | Feito no SpriteUi | testes `SpriteUI.ColorPicker` e `SpriteUI.Toolbar` |
| Lápis, pincel, borracha, balde, conta-gotas, linha, retângulo, camadas, recorte, 2x e 0,5x | Feito | `sprite_paint.hpp` |
| `color_popup.hpp` | Em parte: usa o modelo de cor, mas não usa `OnPointer` nem `Swatches()` | usado pelo Inspector, Settings e Shader Nodes |
| `CanvasViewport`, `LayerList`, `ResizeDialog` | Não existem | SpriteUi |
| Dureza, opacidade do pincel, pixel-perfect, elipse, seleção e mover, bilinear, tela com âncora | Não existem | `sprite_paint.hpp` (tamanho vai só até 32) |
| Editor montado com widgets | Não feito | `sprite_editor_panel.hpp` desenha com `view::ShapeList` |

## 4. Fora do escopo

Animação e pivô por quadro no Play: [plano 10](10_PLANO_ANIMACAO.md). Comandos MCP de sprite: [plano 11](11_PLANO_MCP_FERRAMENTAS.md). Fatiamento avançado, 9-slice, atlas e colisor poligonal: backlog do plano 05.

## 5. Depende de

Plano 14: E1 é a ordem 2 da fila; o resto, a ordem 12. Decisões D1 e D2 para E1 e E2.

## 6. Etapas

| Ordem | Etapa | Situação | Tam. | Libera |
|---:|---|---|---|---|
| 1 | E1. Não perder pintura | Pronto; falta ver na tela o aviso ao sair | P | Usar o editor sem medo |
| 2 | E2. Limite do desfazer | Não feito | P | Imagens grandes |
| 3 | E3. Um só seletor de cor | Em parte | M | E4 |
| 4 | E4. Barra e cor do editor com widgets | Não feito | M | Arquivo menor |
| 5 | E5. `CanvasViewport` | Não feito | M | E8 |
| 6 | E6. `LayerList` | Não feito | M | Reordenar camadas |
| 7 | E7. Pincel moderno | Não feito | M | E8 |
| 8 | E8. Elipse, seleção e mover | Não feito | M | — |
| 9 | E9. Redimensionar e layout final | Não feito | M | Fecha o plano |

## 7. Decisões do usuário

| Decisão | Recomendação | Consequência |
|---|---|---|
| D1. Ao trocar de imagem com pintura não salva | **Aplicada em 23/12 pela recomendação; o usuário ainda pode mudar.** Guardar em memória por imagem e avisar ao fechar o editor | Sem janela no meio da seleção. A alternativa é perguntar na hora |
| D2. Teto de memória do desfazer | 256 MiB (16 passos numa camada 2048 × 2048) | Menos memória dá menos passos |

## 8. Fichas

### E1. Não perder pintura

| Campo | Conteúdo |
|---|---|
| Objetivo | Voltar à imagem A e achar a pintura e o desfazer como estavam |
| Por que agora | Perda de trabalho vista no código (seção 2) |
| Arquivos | Produz: `sprite_paint::State`. Consome: `editor_view_sprite.cpp` (`loadSpritePaintSource`). Novo: `apps/editor/sprite_paint_store.hpp`. Muda: a confirmação de fechar, em `main.cpp`, sem crescer o arquivo |
| Passos | 1. Escrever o teste. 2. Criar a gaveta: caminho → `State` sujo. 3. Ao trocar de imagem, guardar se sujo e devolver se existir. 4. Salvar tira da gaveta. 5. Fechar o editor com itens na gaveta mostra os nomes e pede confirmação |
| Testes | `sprite_paint_keeps_unsaved_copy` em `test_sprite_editor_10.cpp`: pintar A, abrir B, voltar a A. Falha hoje: `begin` recria A a partir do arquivo |
| Medição | Não se aplica: só muda na troca de imagem |
| Aceite | Teste verde. Na tela: pintar, selecionar outro sprite, voltar; fechar o editor mostra o aviso |
| Riscos | Imagem alterada por fora enquanto guardada: comparar largura e altura e avisar. Memória soma com E2 |
| Como reverter | Commit único; o teste fica |
| Leis | 47, 59 |

**Feito em 23/12:**

- `sprite_paint_store.hpp`: ao trocar de imagem, a pintura não salva fica guardada e volta com camadas e desfazer. Teste em `test_sprite_editor_10.cpp`; com o comportamento antigo, 6 verificações falham.
- Sair pelo menu ou pelo X cita as imagens não salvas (`requestQuit`). Trocar de projeto também pergunta (`openPendingProject`), porque os caminhos são relativos e a pintura cairia numa imagem de mesmo nome do outro projeto.
- Renomear a imagem ou a pasta leva a pintura junto. No mesmo ponto havia outro defeito: `updateReferences` não corrigia a imagem do sprite nem a textura do objeto na cena aberta. Corrigido.

**Limites que ficaram:**

- A gaveta não tem teto de memória; entra na E2.
- Se outro programa mudar o arquivo enquanto a pintura está guardada, o editor não avisa, e salvar por cima apaga a mudança de fora.
- A pintura guardada vive só na memória: se o editor cair, ela se perde.
- Recortes da folha não foram verificados: só a pintura é guardada.

### E2. Limite do desfazer

| Campo | Conteúdo |
|---|---|
| Objetivo | O desfazer do sprite nunca passar do teto de D2 |
| Por que agora | Conta da seção 2. A memória real não foi medida |
| Arquivos | `tool_editor_shell.hpp` (`UndoStack`, usado por outros: o limite em bytes é opcional), `sprite_paint.hpp` (informa o tamanho do `Snapshot`) |
| Passos | 1. Medir a memória com 64 traços em 2048 × 2048. 2. Teste. 3. `UndoStack` descarta os passos mais antigos quando a soma passa do teto, mantendo pelo menos 1. 4. Repetir a medida |
| Testes | `sprite_undo_respects_byte_budget`: teto pequeno e 10 operações; a soma fica dentro. Falha hoje porque não há teto. Os testes atuais de desfazer seguem verdes |
| Medição | RAM do processo, 2048 × 2048, uma camada, 64 traços. Antes: a medir. Meta: crescimento até o teto de D2 |
| Aceite | Teste verde, medida registrada, Ctrl+Z e Ctrl+Y funcionam na tela |
| Riscos | Outros usuários de `UndoStack` mudarem de comportamento; sem teto informado, nada muda |
| Como reverter | Não informar o teto |
| Leis | 25, 74 |

### E3. Um só seletor de cor

| Campo | Conteúdo |
|---|---|
| Objetivo | `color_popup.hpp` só abrir, posicionar e desenhar; ponteiro e paleta ficam no SpriteUi |
| Por que agora | Lógica duplicada (seção 2). E4 usa o mesmo widget |
| Arquivos | Produz a cor: `ColorPickerControl`. Consomem o popup: `inspector_panel.hpp`, `settings_panel.hpp`, `shader_graph_panel.hpp`, `selftest_world.cpp` |
| Passos | 1. Teste. 2. Pôr as 48 cores em `SetSwatches`. 3. Usar `LayoutColorPicker` com `showPalette`. 4. Trocar o `pointer()` próprio por `OnPointer`. 5. Apagar `swatchColor`, `swatchRect` e o arrasto próprio |
| Testes | `color_popup_uses_widget_palette`: após `open`, o controle tem 48 cores. Falha hoje: tem 0 |
| Medição | Não se aplica: mesmo desenho, sem caminho quente novo |
| Aceite | Arquivo menor. Autoteste verde. Na tela, nos três consumidores: área SV, matiz, alfa, HEX, amostra |
| Riscos | Cor sem alfa hoje esconde a faixa A; conferir que continua assim |
| Como reverter | Commit único |
| Leis | 13, 39 |

### E4. Barra e cor do editor com widgets

| Campo | Conteúdo |
|---|---|
| Objetivo | Ferramentas na `Toolbar` à esquerda; cor no `ColorPicker` embaixo |
| Por que agora | 4 barras e 8 cores feitas à mão; os widgets já existem |
| Arquivos | `sprite_editor_panel.hpp` (consome; tem de diminuir). Novos: `sprite_editor_tools.hpp` e `sprite_editor_color.hpp`. `editor_view_sprite.cpp` continua recebendo `Requests` |
| Passos | 1. Extrair `buildLeftBar` para o arquivo novo, sem mudar nada. 2. Trocar por `ToolbarControl` com atalhos. 3. Extrair `buildBottomPanel`. 4. Trocar barras e amostras por `ColorPickerControl`. 5. Apagar `channelBoxes_` e `swatches_` |
| Testes | `sprite_editor_toolbar_selects_tool`: clique no retângulo do item gera a `Action` certa. Falha hoje: não há item de `Toolbar` |
| Medição | CPU da interface com o Sprite Editor aberto e parado, D3D12. Antes: a medir. Meta: não subir mais de 5% |
| Aceite | Todos os atalhos e ferramentas funcionam. Capturas em 1280×720 e 1920×1080 sem sobreposição |
| Riscos | Foco de teclado: atalho dispara ao digitar no HEX. O campo em edição consome a tecla primeiro |
| Como reverter | Um commit por passo |
| Leis | 13, 34 |

### E5. `CanvasViewport`

| Campo | Conteúdo |
|---|---|
| Objetivo | Zoom no ponto do cursor, com a conta de tela ↔ pixel num lugar só |
| Por que agora | Hoje a roda muda `zoom_` sem ajustar `pan_`: a imagem cresce pelo centro. `imageBox` é chamado em vários pontos |
| Arquivos | Novos: `third_party/SpriteUi/include/SpriteUi/Widgets/CanvasViewport.hpp`, `src/Widgets/CanvasViewport.cpp`, `tests/test_canvas_viewport.cpp`. Consome: `sprite_editor_panel.hpp` |
| Passos | 1. Modelo: zoom, pan, `screenToPixel`, `pixelToScreen`. 2. Testes. 3. Fundo quadriculado e grade. 4. Editor usa o modelo. 5. Apagar `imageBox` |
| Testes | `SpriteUI.CanvasViewport`: ida e volta com zoom 0,25x a 64x e erro menor que 1e-4; o pixel sob o cursor não muda ao dar zoom. Falha antes: o widget não existe e o zoom atual move o pixel |
| Medição | Desenho da grade em 2048 × 2048 com zoom alto. Antes: a medir. Meta: não piorar |
| Aceite | Zoom ancorado na tela; pintar no pixel certo em todos os zooms |
| Riscos | Erro de meio pixel na pintura; o teste de ida e volta cobre |
| Como reverter | Commit único; o widget pode ficar sem uso até corrigir |
| Leis | 40, 74 |

### E6. `LayerList`

| Campo | Conteúdo |
|---|---|
| Objetivo | Ver nome, ocultar, mudar opacidade e reordenar camadas |
| Por que agora | `moveLayer` existe em `sprite_paint.hpp`, mas a interface não tem como chamar; opacidade só em passos de 10% |
| Arquivos | Novos: `Widgets/LayerList.hpp/.cpp` e `tests/test_layer_list.cpp` no SpriteUi. Consomem: `sprite_editor_panel.hpp` (bloco sai do arquivo) e `editor_view_sprite.cpp` |
| Passos | 1. Modelo e eventos (selecionar, olho, opacidade, subir, descer, adicionar, remover, mesclar, achatar). 2. Testes. 3. Ligar aos pedidos. 4. Apagar os botões antigos |
| Testes | `SpriteUI.LayerList`: subir a última não faz nada; descer troca a ordem; o olho não muda a seleção. Falha antes: não existe |
| Medição | Não se aplica: a lista tem poucas linhas |
| Aceite | Reordenar muda a imagem composta e o Ctrl+Z desfaz |
| Riscos | Arrastar a opacidade gerar um passo de desfazer por pixel do mouse; guardar um só por arrasto |
| Como reverter | Commit único |
| Leis | 13, 47 |

### E7. Pincel moderno

| Campo | Conteúdo |
|---|---|
| Objetivo | Tamanho 1 a 64, dureza, opacidade e traço pixel-perfect |
| Por que agora | Item 2B do plano aprovado em 20/12; pintura avançada no backlog 2.3 do plano 05 |
| Arquivos | `sprite_paint.hpp` (produz), `editor_view_sprite.cpp` e painel de propriedades (consomem), `test_sprite_editor_10.cpp` |
| Passos | 1. Testes. 2. Máscara do traço atual, composta sobre a cópia anterior ao traço. 3. Opacidade. 4. Dureza. 5. Pixel-perfect. 6. Tamanho até 64. 7. Sliders do SpriteUi |
| Testes | `brush_opacity_does_not_accumulate` (passar duas vezes no mesmo traço dá o mesmo valor); `brush_soft_edge`; `pixel_perfect_has_no_L`. Falham antes: os campos não existem |
| Medição | Tempo de um traço longo em 2048 × 2048. Hoje `strokeSegment` recompõe a imagem inteira por segmento: medir. Meta: um quadro abaixo de 16,7 ms |
| Aceite | Testes verdes; pincel com dureza 1 e opacidade 1 pinta igual ao atual |
| Riscos | Recompor tudo a cada ponto travar. Se a medida passar da meta, recompor só o retângulo sujo |
| Como reverter | Valores padrão mantêm o pincel atual; commit único |
| Leis | 33, 74 |

### E8. Elipse, seleção e mover

| Campo | Conteúdo |
|---|---|
| Objetivo | Desenhar elipse; selecionar um retângulo, mover e desfazer |
| Por que agora | Item 2B do plano aprovado em 20/12 |
| Arquivos | `sprite_paint.hpp`; novo `sprite_paint_select.hpp`; `sprite_editor_tools.hpp` (itens da barra) |
| Passos | 1. Testes. 2. Elipse no mesmo caminho de `beginShape`/`commitShape`. 3. Seleção retangular. 4. Mover com prévia. 5. Confirmar ou cancelar com Esc |
| Testes | `ellipse_is_symmetric`; `move_selection_is_undoable`. Falham antes: não existem |
| Medição | Não se aplica além da de E7 |
| Aceite | Elipse cheia e contorno; mover não perde pixels fora da seleção; Esc volta ao início |
| Riscos | Seleção presa ao trocar de camada ou imagem; a troca cancela a seleção |
| Como reverter | Commit único |
| Leis | 47 |

### E9. Redimensionar e layout final

| Campo | Conteúdo |
|---|---|
| Objetivo | Mudar imagem (vizinho ou bilinear) e tela (9 âncoras) numa janela; editor no layout final |
| Por que agora | Só há 2x e 0,5x (`ResizeHalf`, `ResizeDouble`); itens 2A e 3A do plano |
| Arquivos | `sprite_paint.hpp` (`resizeBilinear`, `resizeCanvas`); novos `Widgets/ResizeDialog.hpp/.cpp` e teste; `main.cpp`/roteador de painéis (camada modal, sem crescer o arquivo); `sprite_editor_panel.hpp` |
| Passos | 1. Testes das duas funções. 2. Diálogo sobre `ModalControl`. 3. Ligar. 4. Ajustar o layout: barra à esquerda, tela no centro, pincel e camadas à direita, cor e quadros embaixo. 5. Conferir se o arquivo ficou abaixo de 1.200 linhas |
| Testes | `resize_canvas_nine_anchors` (8×8 → 16×16, pixels no lugar); `resize_bilinear_interpolates`; `SpriteUI.ResizeDialog` (trava de proporção, Esc cancela). Falham antes: não existem |
| Medição | Abrir e aplicar em 2048 × 2048. Antes: a medir |
| Aceite | Salvar depois de redimensionar atualiza a textura na vista Game. Capturas em duas resoluções e nas três APIs |
| Riscos | Textura da GPU com o tamanho antigo; `reloadTexture` já é chamado ao salvar, conferir com tamanho novo. Recortes fora da imagem: ajustar como o recorte já faz |
| Como reverter | Um commit por passo |
| Leis | 7, 13 |

## 9. A medir

- Custo do Sprite Editor parado (a meta antiga de 4 ms não tem medição de antes).
- Se o `.png` salvo sem compressão (`encodePng`) incomoda pelo tamanho.

## 10. Ideias guardadas

Pressão de mesa digitalizadora; laço e varinha; modos de mesclagem; paletas `.pal`/`.gpl`/`.ase`; onion skin com várias cores.
