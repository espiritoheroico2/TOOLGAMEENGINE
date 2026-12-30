# 21 — Jogos 2D, Canvas e camadas da Hierarchy

> Criado em 24/12/2026 a pedido do João, no [modelo de plano](MODELO_DE_PLANO.md). **Segunda versão:** a primeira foi reprovada pelo Juiz ([processo 027](../finalizados/027_PLANO_JOGOS_2D.md)). O passo a passo está na execução (em `C:\Notused`). A ordem entre planos fica no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md).

## 1. Objetivo

Fazer um jogo 2D sem contornar a engine: um personagem é **um** objeto com várias animações, o corpo não gira quando não deve, o HUD fica alinhado, e a fase grande se organiza em camadas na Hierarchy. A prova é o exemplo de plataforma refeito sem os contornos de hoje. Serve ao pilar "editor utilizável" (lei 4).

## 2. É necessário?

Provas tiradas do exemplo de plataforma, montado e jogado do começo ao fim em 24/12. Ele está em [`samples/Plataforma2D`](../../samples/Plataforma2D/LEIA-ME.md).

| Pedido do João | O que existe hoje | Prova |
|---|---|---|
| Sprite cortado deixa uma linha branca | A textura sempre se repete: na borda do recorte, o filtro mistura a célula vizinha ou o lado oposto | Linhas nas capturas; `gpu_renderer.hpp`, tabela de amostradores, todos `AddressMode::Wrap` |
| Várias animações no mesmo objeto | O Sprite Editor já grava vários clipes por imagem. Mas o script não troca de clipe, e o Inspector pede o nome digitado | `SpriteRenderer::animClip`; `ToolScriptCtx` sem nenhuma função de sprite; `inspector_panel_object.cpp`, linha "Animation clip" |
| Arquivo único de animações, lido pela engine | `<imagem>.sprite.json` ao lado de cada PNG, preso a uma imagem. O código fica no editor, não numa biblioteca | `sprite_anim.hpp`, `spriteAssetFor` |
| Rotação bloqueada, 2D e 3D, por eixo | Só uma caixa "Freeze rotation" para os três eixos. No 2D ela não funcionava em contato: corrigido, com o teste `newtoon_2d_frozen_rotation_survives_contacts` (BUG-315) | `PhysicsComp::freezeRotation`, `InvInertiaWorldSym` |
| Ver melhor as divisões da folha | A grade vem do objeto, não dos recortes: um arquivo com 8 recortes num objeto 1x1 não mostra divisão nenhuma | Parecer [Flow 007](../finalizados/flow/007_SPRITE_EDITOR_E_MESH_EDITOR.md) |
| Texto e imagem tortos no Canvas | O texto é desenhado a partir do topo da caixa, sem opção de alinhar: no HUD do exemplo ficou uns 8 px abaixo do ícone. O botão centraliza pelo tamanho da letra, não pela medida da fonte | `drawCanvas` em `view_overlays.hpp`, `UiKind::Text` e `label` |
| Abas de camada na Hierarchy | Não existem. As Render Layers do projeto são outra coisa: mandam em LOD, reflexo e câmera | `render_layers.hpp`, `RenderLayerComp`, `CameraComp::layerMask` |
| Botão que destaca a camada | Não existe. Há isolamento de um objeto na Scene | `isolatedRoot`, `hiddenInView` |
| Botão de tela cheia perto do Play | Não existe. O jogo exportado já roda sem painéis | `playerMode` em `main.cpp`; barra em `game_view_panel.hpp` |

Se nada for feito, cada jogo 2D repete os mesmos contornos, e fases grandes viram uma lista só.

## 3. Fora do escopo

Zona morta da câmera e âncora por elemento do Canvas (escolha da coordenação: o exemplo funciona sem elas; entram no [plano 05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md) se fizerem falta depois da E12). Mostrar e esconder telas já existe no Narrative (`ui_show`, `ui_hide`): a E12 só documenta. O fluxo do Mesh Editor foi analisado e o básico está completo: só os atalhos, os nomes dos botões e a ajuda entram, na E5. Tilemap, luz 2D, partículas 2D novas, prefabs (plano 05), animação com ossos (plano 10), pincéis do Sprite Editor (plano 09), dividir o renderizador (plano 03).

## 4. Depende de

- Build com a correção do BUG-315: pronto em 24/12, com o herói em pé a partida toda.
- Decisões D1 a D4; cada ficha diz de qual depende.

**Lei 2 (no máximo três defeitos críticos abertos para começar recurso novo).** Crítico é o defeito que **perde ou estraga trabalho do usuário sem volta**. Há dez abertos: BUG-018, 045, 298, 300, 301, 311, 312, 322, 323 e 325. O lote 1 fecha sete (E0: 298, 311, 312; E5: 045, 322, 323, 325). Sobram três: BUG-018 (script preso, [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md)), BUG-300 e 301 (renomear, Flow 005). Ficam fora por não perderem trabalho: BUG-299 (só preferências do editor), BUG-027 (custo de disco) e BUG-324 (tem desfazer; a E5 corrige mesmo assim). A conta é refeita na entrada do lote 2.

**Lei 76 (ossos do glTF antes de recurso novo de animação).** A lei fala do importador de modelos, de linha do tempo e de máquina de estados com ossos. Trocar o quadro de uma folha não usa nada disso, e o tocador já existe. O João pediu esse recurso por nome em 24/12; por isso E6 e E7 seguem.

**Lei 13 (arquivo acima de 1.200 linhas não cresce).** Toda etapa que toca num deles tira antes, para arquivo próprio, mais linhas do que põe:

| Arquivo | Linhas | O que sai | Etapa |
|---|---:|---|---|
| `components.hpp` | 1.541 | Sprite (`SpriteRenderer`, `syncSpriteMesh`, leitura e gravação) para `sprite_component.hpp` | E1 |
| `components.hpp` | | Canvas (`UiElem`, `CanvasComp`, leitura e gravação) para `canvas_model.hpp` | E2 |
| `editor_state.hpp` | 3.698 | Tocador de sprite (`spriteAssetFor` a `tickSpriteAnims`) para `sprite_play.hpp` | E7 |
| `main.cpp` | 2.212 | Atalhos globais para `editor_shortcuts.hpp`; a saída do editor para `editor_quit.hpp` | E5 e E0 |
| `soft_renderer.hpp` | 1.209 | Leitura de textura para `soft_sampling.hpp` | E1 |
| `sprite_editor_panel.hpp` | 1.566 | Desenho da folha para `sprite_sheet_overlay.hpp` | E8 |

**Donos.** E5 e E8 passam do plano 09 para cá; E6 e E7, do [plano 10](10_PLANO_ANIMACAO.md), que continua dono de ossos e linha do tempo.

## 5. Etapas

Os números são nomes; a ordem é a da primeira coluna. Correções primeiro.

| Ordem | Etapa | Tipo | Situação | Tam. | Depende de | Libera |
|---:|---|---|---|---|---|---|
| 1 | E0. Salvar sem perder a cena | Correção | Feita em 24/12 (build 30) | P | — | Lei 2 |
| 2 | E5. Sprite Editor sem perder trabalho | Correção | Feita em 24/12 (build 30) | M | — | Lei 2; E6 e E8 |
| 3 | E1. Borda limpa dos sprites | Correção | Feita em 24/12 (build 30) | P | — | Folhas e fundos sem linha |
| 4 | E2. Texto e imagem alinhados no Canvas | Correção | Feita em 24/12 (build 30) | M | — | HUD reto |
| 5 | E3. Jogar em tela cheia | Novo | Feita (build 31); testada no build 33 | P | E0 | Ver o jogo como o jogador vê |
| 6 | E4. Trava por eixo | Novo | Feita (build 31); testada no build 33 | P | D3 | Personagem 3D em pé |
| 7 | E6. Arquivo `.toolsprite` | Novo | Feita (build 31); testada no build 33 | M | E5, D2 | Um personagem, um arquivo |
| 8 | E7. Trocar de animação no jogo | Novo | Feita (build 31); testada no build 33 | M | E6 | Um objeto por personagem |
| 9 | E8. Divisões visíveis | Novo | Feita; testada no build 33, falta ver na tela | M | E5, E6 | Montar animação sem adivinhar |
| 10 | E9. Script 2D | Novo | Feita; testada no build 34, sem falha | M | E7 | Sem cálculo por distância |
| 11 | E10. Camadas na Hierarchy | Novo | Feita; testada no build 33, falta ver na tela | M | D1 | Fase organizada |
| 12 | E11. Destaque da camada na Scene | Novo | Feita; testada no build 33, falta ver na tela e medir o custo | P | E10 | Ver só o que importa |
| 13 | E12. Exemplo refeito e guia | Prova | Exemplo e ajuda refeitos; falta jogar até a bandeira | P | E1 a E10, D4 | Prova final |

## 6. Decisões do João

| # | Pergunta | Recomendação | Consequência |
|---|---|---|---|
| D1 | As abas usam as Render Layers que já existem, ou uma camada própria da cena? | **Camada própria da cena** (parecer do Flow) | Render Layer é do projeto e manda em LOD, reflexo e câmera: arrumar a lista mudaria a imagem. O custo é ter dois nomes; a antiga passa a aparecer sempre como "Camada de render" |
| D2 | Nome da extensão do arquivo de sprite | **`.toolsprite`**, igual a `.toolanim` e `.toolrig` | O `.sprite.json` antigo continua abrindo para sempre |
| D3 | Travar também a posição por eixo? | **Sim, na mesma etapa** | Um jogo "2,5D" trava o Z. Custo pequeno, porque passa pelos mesmos pontos |
| D4 | Limites da câmera e fundo com profundidade | **Limites na Tool "Follow"**, que já segue com suavização; profundidade como script pronto | Pouco código novo; o script de câmera do exemplo some |

As quatro estão **em aberto**. O João autorizou, para quando não responder, seguir a opção mais segura pelas leis; é a da coluna "Recomendação". Qualquer uma pode ser trocada até a etapa começar.

## 7. Fichas

Em toda ficha, o aceite inclui: autoteste e `python tools/testes/run_tests.py --completo` verdes, `check_laws.py` em 0, texto na ajuda com um exemplo e linha no CHANGELOG. "Ruído" é a variação entre três medições iguais; piora aceita, até 3%.

### E0 — Salvar sem perder a cena

| Campo | Conteúdo |
|---|---|
| Objetivo | Fechar o editor nunca descarta uma cena que não foi gravada, e o que o editor grava ele abre |
| Por que agora | O editor sai do laço, tenta gravar e fecha mesmo se falhar; a leitura recusa acima de 8 MB e a gravação não |
| Arquivos | Saída do laço em `main.cpp`, novo `editor_quit.hpp`, `project.hpp` (`readTextFile`, gravação da cena), `components.hpp` (caminhos de 160 letras) |
| Passos | 1. Na saída, gravar **antes** de aceitar fechar; se falhar, a janela continua aberta, com o motivo e as opções "Tentar de novo" e "Sair sem salvar" (BUG-298). 2. Um só limite de tamanho para gravar e abrir cena, 128 MiB, com aviso `TOOL-xxx` acima dele, sem apagar o arquivo antigo (BUG-312). 3. Caminho longo demais avisa e é preservado no arquivo (BUG-311) |
| Testes | `quit_keeps_editor_open_when_save_fails` (arquivo protegido), `scene_above_8mb_opens_again`, `long_scene_path_survives_round_trip`. Os três falham hoje |
| Medição | Abrir e salvar uma cena de 10 MB; anotar o tempo |
| Aceite | Nenhum dos três casos perde dado; sair normal continua sem perguntas |
| Riscos | Prender o usuário no editor: "Sair sem salvar" sempre existe |
| Como reverter | Três correções independentes |
| Leis | 37, 47, 129, 136 |

### E1 — Borda limpa dos sprites

| Campo | Conteúdo |
|---|---|
| Objetivo | Nenhum pixel de fora do recorte aparece na borda, em qualquer zoom |
| Por que agora | O João apontou a linha nos sprites cortados; BUG-317 |
| Arquivos | Produz: `syncSpriteMesh` (`components.hpp`). Consome: material e shaders `pbr.*`, `prepass`, e o caminho do `SoftRenderer` |
| Passos | 1. Medir a origem: repetição, célula vizinha ou nível reduzido (mip). 2. Levar o retângulo do recorte ao shader e prender a coordenada meio pixel para dentro. 3. Tirar o encolhimento feito à mão no exemplo |
| Testes | `sprite_edge_does_not_bleed` em `gpu_test`: folha de duas células, vermelha e verde; o quad da vermelha não pode ter verde. Outro com sprite inteiro, topo vermelho e base verde. Ampliado e reduzido, nas três APIs. Falham hoje |
| Medição | Tempo do passe opaco e transparente na cena de teste, antes e depois; meta: diferença dentro do ruído |
| Oráculo | O `SoftRenderer` desenha a mesma cena, e a GPU tem de bater com ele |
| Aceite | Testes verdes; exemplo sem linhas; imagens de referência dos outros materiais idênticas |
| Riscos | Material 3D que repete textura não pode mudar: só o sprite passa o retângulo |
| Como reverter | Recorte cheio (0,0,1,1) desliga a trava |
| Leis | 47, 73, 74 |

### E2 — Texto e imagem alinhados no Canvas

| Campo | Conteúdo |
|---|---|
| Objetivo | Todo elemento com texto escolhe esquerda, centro ou direita; topo, meio ou base; e margem interna |
| Por que agora | O João apontou o desalinhamento; no HUD do exemplo, o texto fica uns 8 px abaixo do ícone; BUG-321 |
| Arquivos | `UiElem` (leitura e gravação em `components.hpp`), `view_overlays.hpp` (`drawCanvas`), `view_shapes.hpp` (`textMiddle` já existe), Inspector do Canvas, `prop.set` do MCP |
| Passos | 1. Função única `placeText(caixa, alinhamento, margem, medida)` em `canvas_text_place.hpp`, usada por texto, painel e botão, no jogo e na prévia. 2. Campos `alignX`, `alignY`, `padding`. 3. Botões no Inspector. 4. Texto novo nasce no meio; texto de cena antiga fica onde está. 5. `prop.set` recusa alinhamento desconhecido e margem fora de 0 a 1.000, com `TOOL-xxx` |
| Testes | `canvas_text_is_centered_by_font_metrics`: caixa de 60, o centro entre ascendente e descendente da fonte a no máximo 1 px do centro da caixa, em três tamanhos; `canvas_old_scene_keeps_text_position` (guarda: passa hoje e tem de continuar); `canvas_align_rejects_invalid_values`; ida e volta do JSON. O primeiro falha hoje no botão |
| Medição | Não se aplica: é conta de posição. Conferir na tela em 720p, 1080p e 1440p |
| Aceite | HUD do exemplo: centro do ícone e do texto com diferença de até 1 px, medido na captura |
| Riscos | Mudar a posição do texto de jogos existentes: por isso o padrão antigo é mantido na leitura |
| Como reverter | Alinhamento topo-esquerda com margem zero é o desenho de hoje |
| Leis | 47, 129, 134 |

### E3 — Jogar em tela cheia

| Campo | Conteúdo |
|---|---|
| Objetivo | Um botão ao lado de Play e Pause mostra só o jogo, na tela inteira; Esc ou um botão na tela volta |
| Por que agora | Pedido do João em 24/12 |
| Arquivos | `game_view_panel.hpp` e barra de cima (botão), novo `game_fullscreen.hpp` (estado, com entrar, atualizar e sair explícitos, e barra que some), `main.cpp` (só chama; o caminho sem painéis já existe em `playerMode`) |
| Passos | 1. Estado único "tela cheia", fora de `playerMode`, para Esc não fechar o editor. 2. Janela sem borda no monitor onde o editor está, pela SDL. 3. Só a vista do jogo é desenhada, com o HUD na resolução cheia. 4. Barra no topo, com Sair e Pausar, aparece ao mover o mouse para cima e some depois. 5. Com o jogo parado, o botão dá Play e entra. 6. Stop, erro de script e troca de cena saem da tela cheia. |
| Testes | `fullscreen_escape_leaves_and_keeps_playing`, `fullscreen_ends_on_stop`, `fullscreen_restores_window_size`, `fullscreen_survives_device_reset`, clique no Canvas acerta o botão em tela cheia. Falham hoje: o estado não existe |
| Medição | FPS do exemplo e do Bistro no painel e em tela cheia |
| Aceite | Entra e sai sem perder tamanho, posição nem painéis, nas três APIs e com dois monitores |
| Riscos | O jogo pode usar Esc: em tela cheia, Esc sai primeiro, e a ajuda diz isso. Recriar a cadeia de imagens pode piscar |
| Como reverter | Botão não usado; o editor em janela não muda |
| Leis | 19, 23 |

### E4 — Trava por eixo

| Campo | Conteúdo |
|---|---|
| Objetivo | No 3D, marcar cada eixo de rotação (X, Y, Z). No 2D, a única rotação que existe é em torno de Z, e ela já tem trava. Se a D3 for aceita, travar também a posição: X, Y, Z no 3D; X, Y no 2D |
| Por que agora | Pedido do João: "bloqueio de rotação por eixos é importante" |
| Depende da decisão | D3 |
| Arquivos | Newtoon primeiro: `newtoon_types.hpp`, `InvInertiaWorldSym` e a integração (`newtoon_world_step.hpp`), `newtoon_2d.hpp`. Depois `PhysicsComp`, `RigidBody2DComp`, `editor_play.cpp` e Inspector |
| Passos | 1. Máscara de eixos **do mundo** na biblioteca; `freezeRotation` vira "os três". 2. Inércia projetada nos eixos livres. 3. Junta, veículo e ragdoll usam a mesma função. 4. Editor grava a máscara; cena antiga com a caixa marcada lê como os três |
| Testes | `frozen_axis_never_rotates` (cada eixo, batida fora do centro, 240 passos), `free_axes_still_rotate`, `frozen_axes_survive_joints`, `old_scene_freeze_reads_as_all_axes`, `frozen_position_2d_holds_under_impulse`. O vermelho é de comportamento: a mesma cena com a trava de hoje, que prende os três, não deixa o eixo livre girar. Guarda: `newtoon_2d_frozen_rotation_survives_contacts` e os testes de determinismo que já existem |
| Medição | `newtoon_scale_test` antes e depois; meta: até 3% |
| Aceite | Cápsula 3D anda e bate sem tombar, mas vira no Y; testes atuais da Newtoon verdes |
| Riscos | Inércia projetada errada injeta energia: medir a velocidade angular máxima no teste |
| Como reverter | Máscara zero é o comportamento atual |
| Leis | 17, 47, 74, 75 |

### E5 — Sprite Editor sem perder trabalho

| Campo | Conteúdo |
|---|---|
| Objetivo | O que se faz no Sprite Editor fica gravado, pode ser desfeito e não mexe na cena por engano |
| Por que agora | Achados do Flow, conferidos no código: só ações de clipe e de ponto gravam o arquivo; colisor, nome, grade e desfazer se perdem ao trocar de imagem |
| Arquivos | `editor_view_sprite.cpp` (`saveSpriteAsset`, `applySprite*`), `sprite_slicing.hpp`, `main.cpp` (atalhos), `mesh_editor_panel.hpp` (o botão de ajuda), `help/help_windows.hpp` |
| Passos | 1. Um só ponto compara o arquivo com o estado e grava toda mudança. 2. Arquivo ilegível nunca é regravado: avisa com `TOOL-xxx` e guarda cópia. 3. Apagar clipe entra no desfazer. 4. Ctrl+S, Z e Y vão só para a janela em foco; hoje a cena desfaz junto. 5. Mudar a grade com nomes, pivôs ou clipes pede confirmação e mantém o que ainda serve. 6. Reduzir a imagem ajusta os recortes. 7. Recorte por Alfa ganha "Aplicar" e vira recortes de verdade. 8. Uma seleção só, com ou sem objeto na cena. 9. O botão "?" das duas janelas abre um tópico que existe |
| Testes | `sprite_collider_edit_is_saved`, `sprite_unreadable_json_is_not_overwritten`, `sprite_clip_delete_is_undoable`, `ctrl_z_in_sprite_editor_keeps_scene`, `sprite_resize_scales_slices`, `sprite_alpha_slices_can_animate`, `sprite_grid_change_keeps_names`, `sprite_help_button_opens_topic`. Todos falham hoje, por leitura; provar vermelho antes de corrigir |
| Medição | Tempo de gravar com 500 recortes; meta: abaixo de 5 ms, uma vez por ação, não por quadro |
| Aceite | Cada ação da janela sobrevive a trocar de imagem e voltar |
| Riscos | Gravar durante um arraste: grava ao soltar |
| Como reverter | O formato não muda; o arquivo antigo abre igual |
| Leis | 2, 37, 47, 136 |

### E6 — Arquivo `.toolsprite`

| Campo | Conteúdo |
|---|---|
| Objetivo | Um arquivo em `Assets` guarda o personagem inteiro: uma ou mais folhas, recortes, pivôs, colisão e todas as animações |
| Por que agora | Pedido do João: um arquivo só, formato novo, em Assets |
| Depende da decisão | D2 |
| Arquivos | Novo `engine/sprite` (formato, leitura, gravação e reprodução, vindos de `sprite_anim.hpp`, sem dependência do editor). Consomem: `SpriteRenderer`, Sprite Editor, janela Assets, exportação, MCP |
| Formato | JSON com `format`, `version`, `sheets[]` (imagem, largura, altura), `sprites[]` (folha, nome, retângulo, pivôs, colisor) e `animations[]` (nome, quadros por segundo, velocidade, repetição, quadros com duração). Chave desconhecida é preservada na gravação |
| Colisor e pivô | Guardados por recorte. O jogo hoje não lê nenhum dos dois; usar no corpo e no desenho é opção por objeto, desligada em cena antiga |
| Passos | 1. Mover o módulo puro para a biblioteca, com os testes. 2. Ler e gravar o formato novo; validar limites (arquivo é entrada não confiável). 3. `SpriteRenderer` guarda o caminho do arquivo; vazio = como hoje. 4. Quadro de outra folha troca a textura. A dona das texturas continua sendo a biblioteca de assets do editor (`lib.texture`, por caminho): o arquivo e o objeto só guardam caminhos, nunca um recurso de GPU. 5. "Criar arquivo de sprite" converte o `.sprite.json` sem apagar o antigo. 6. Ícone, duplo clique e arrastar na janela Assets. 7. Exportação leva o arquivo e as imagens dele. 8. Opção "usar pivô e colisor do quadro" |
| Limites | Arquivo de até 8 MB, 64 folhas, 4.096 recortes, 256 animações, 1.024 quadros por animação; acima disso, `TOOL-xxx` |
| Versão futura | Abre o que entende, avisa e fica só leitura, para não apagar o que não conhece (lei 134) |
| Testes | Ida e volta; arquivo cortado e índice fora da folha são recusados com `TOOL-xxx`; versão futura abre e não é regravada; trocar de folha mil vezes não aumenta o número de texturas; `.sprite.json` antigo dá o mesmo resultado; exportação inclui as folhas |
| Medição | Tempo de abrir com 200 quadros; meta: abaixo de 5 ms |
| Aceite | Projeto antigo abre e toca igual; personagem com duas folhas anima |
| Riscos | Duas fontes da verdade: com `.toolsprite` definido, o `.sprite.json` não é lido nem gravado |
| Como reverter | Campo vazio volta ao caminho antigo |
| Leis | 17, 68, 129, 134 |

### E7 — Trocar de animação no jogo

| Campo | Conteúdo |
|---|---|
| Objetivo | Uma linha no script troca a animação e o lado do boneco |
| Por que agora | Pedido do João; sem isso o exemplo precisou de três objetos para um herói; BUG-319 |
| Arquivos | `editor_state.hpp` (`tickSpriteAnims`, que sai para `sprite_play.hpp`), `native_script_api.hpp` (campos no fim, ABI 7), `script.hpp`, `script_host.hpp`, `editor_scripts.cpp`, Narrative (`scene_logic.cpp`), Inspector |
| Passos | 1. `player.sprite.play("correndo")`, `.flip`, `.speed` e leitura do clipe atual. 2. Pedir o clipe que já toca **não** o reinicia; `restart` reinicia. 3. Aviso `anim:nome` ao terminar clipe sem repetição. 4. Ação igual no Narrative. 5. No Inspector, lista dos clipes no lugar do texto. 6. Clipe inexistente, hoje parado em silêncio, vira `TOOL-xxx` com o objeto e os nomes que existem |
| Testes | `script_play_switches_clip`, `playing_same_clip_does_not_restart`, `unknown_clip_warns_with_object_and_list`, script da ABI 6 ainda carrega |
| Medição | Mil sprites animados: tempo do quadro antes e depois |
| Aceite | O herói do exemplo é um objeto só, com três animações |
| Riscos | Troca dentro da varredura do ECS: aplicar na fila de comandos, como os outros |
| Como reverter | Campos novos no fim da estrutura; script antigo não os usa |
| Leis | 17, 37, 129 |

### E8 — Sprite Editor: divisões visíveis

| Campo | Conteúdo |
|---|---|
| Objetivo | Ver na folha cada recorte, o número dele e as animações a que pertence |
| Por que agora | Pedido do João; hoje a grade não mostra os recortes do arquivo |
| Arquivos | `sprite_editor_panel.hpp` (só encolhe), novo `sprite_sheet_overlay.hpp` |
| Passos | 1. Contorno duplo, claro e escuro, tirado dos recortes de verdade, com espessura fixa na tela. 2. Número no canto, que some quando não cabe. 3. Cor e faixa por animação; quadros da animação escolhida em destaque, com a ordem, e o resto apagado. 4. Passar o mouse mostra nome e tamanho. 5. Tira de quadros embaixo, com arrastar para ordenar. 6. Arrastar sobre várias células e "Nova animação": hoje pôr 8 quadros custa 16 cliques. 7. Fundo xadrez, escuro ou claro, e "Enquadrar" |
| Testes | `sprite_overlay_uses_real_slices` (falha hoje: a grade vem do objeto); folha antiga abre igual; modelo puro: quais recortes destacar, ordem, e rótulo que cabe. Captura em folha clara, escura e com 200 recortes |
| Medição | Desenho da janela com 500 recortes; meta: abaixo de 1 ms |
| Aceite | Conferência na tela pelo João |
| Riscos | Poluir folha pequena: há opção de ligar e desligar |
| Como reverter | Opção "divisões" desligada |
| Leis | 13, 74 |

### E9 — Script 2D: chão, contato, velocidade e placar

| Campo | Conteúdo |
|---|---|
| Objetivo | Tirar do exemplo os cálculos de chão e de distância |
| Por que agora | O exemplo calcula chão e contato na mão; BUG-318 e 320 |
| Arquivos | `newtoon_2d.hpp` já produz `grounded` e `GetCollisionEvents`, mas ninguém lê: `editor_play.cpp` só entrega os do mundo 3D à Tool "On Collision". Mudam `editor_play.cpp`, `play_runtime.hpp`, `native_script_api.hpp` (ABI 8, campos no fim), `script.hpp`, `scene_logic.cpp`, `fx.hpp` |
| Passos | 1. Ler velocidade e "no chão", em 2D e 3D. 2. Corpo 2D "sensor" (não empurra). 3. Eventos de entrar e sair, com o nome do outro, os mesmos no Narrative. 4. Ler e escrever as variáveis do jogo, que o Canvas mostra; `{nome}` que não existe avisa uma vez, em vez de mostrar 0 calado. 5. Testar e procurar por tag. 6. A Tool "On Collision", pronta e sem código, passa a valer no 2D |
| Testes | `on_collision_tool_works_in_2d` (falha hoje); entra e sai uma vez por contato; sensor não empurra; objeto apagado no meio do contato; variável escrita aparece no Canvas no mesmo quadro; `canvas_unknown_variable_warns_once` (falha hoje); scripts das ABIs 6 e 7 continuam carregando |
| Medição | Mil corpos 2D com eventos ligados; meta: menos de 5% de piora no passo |
| Aceite | Moeda e inimigo do exemplo sem conta de distância |
| Riscos | Evento durante a simulação: entregar depois do passo |
| Como reverter | Sem sensor nem leitura, nada muda |
| Leis | 17, 47, 74 |

### E10 — Camadas na Hierarchy

| Campo | Conteúdo |
|---|---|
| Objetivo | Uma barra vertical à esquerda da Hierarchy, com abas deitadas (All, Environment, Characters, Efx, Hud), filtra a lista. É opcional e a cena continua uma só |
| Por que agora | Pedido do João, opcional por definição |
| Depende da decisão | D1 |
| Arquivos | Novos: `scene_layers.hpp` (lista de camadas da cena e número por objeto, com leitura e gravação), `hierarchy_layers_bar.cpp` (desenho). Mudam: `project.hpp` (gravar), `hierarchy_filter.hpp`, desfazer, MCP (`obj.set_scene_layer`) |
| Passos | 1. Aba "All" sempre existe e é o padrão. 2. Botão "+" cria camada; na primeira vez oferece o conjunto pronto. 3. Clicar filtra a lista; pai de outra camada aparece apagado, só como caminho, como já faz a busca. 4. Arrastar objeto para a aba muda a camada, com desfazer; os filhos vão junto. A cena só grava a camada quando ela não é a padrão. 5. Objeto criado com uma aba aberta nasce nela. 6. Renomear e apagar; ao apagar, os objetos voltam para Default. 7. Barra escondida por opção; estado guardado por projeto |
| Testes | Filtro com pai em outra camada; arrastar e desfazer; apagar camada com objetos; busca e camada juntas; `obj.set_scene_layer` recusa nome vazio, camada inexistente e a 65ª camada, com `TOOL-xxx`; projeto antigo abre em "All" com a mesma lista |
| Medição | Hierarchy com 10 mil objetos; meta: sem piora com "All", abaixo de 1 ms filtrando |
| Aceite | Conferência na tela; teclado e leitura do nome inteiro na dica |
| Riscos | Objeto "sumido" por filtro esquecido: a aba ativa fica marcada e a lista diz quantos estão ocultos. Selecionar na Scene um objeto de outra camada mostra em qual ele está |
| Como reverter | Barra escondida; cena sem camadas é gravada como hoje |
| Leis | 23, 129, 134 |

### E11 — Destaque da camada na Scene

| Campo | Conteúdo |
|---|---|
| Objetivo | Botão com ícone de camadas na barra flutuante: a camada ativa fica normal e as outras, apagadas |
| Por que agora | Pedido do João; só faz sentido com a E10 |
| Depende da decisão | D1 |
| Arquivos | `scene_view_panel.hpp` (barra), `editor_state_view.cpp`, `hiddenInView` como modelo do ponto único |
| Passos | 1. Fator de destaque por objeto, só na vista Scene. 2. Sprite: menos opacidade. Malha 3D: cor puxada para cinza, sem trocar de passe, para não mudar a ordem de desenho. 3. Com a aba "All", o botão fica desligado e a dica diz por quê |
| Testes | Fator correto por camada; Game, exportação e captura do jogo não mudam; caminho com Entity Manager na GPU e sem ele dão a mesma imagem |
| Medição | Bistro, nas três APIs, ligado e desligado; desligado, até 3% |
| Aceite | Conferência na tela em 2D e 3D |
| Riscos | O caminho rápido da GPU não conhece o fator: medir antes de decidir entre levar o fator ou usar o caminho comum |
| Como reverter | Botão desligado |
| Leis | 74, 136 |

### E12 — Exemplo refeito e guia

| Campo | Conteúdo |
|---|---|
| Objetivo | `samples/Plataforma2D` sem nenhum contorno, e um guia do zero ao jogo pronto |
| Por que agora | É a prova das outras etapas |
| Depende da decisão | D4 |
| Arquivos | `samples/Plataforma2D`, novo `help/help_2d.hpp`, `editor_play.cpp` (limites do "Follow") |
| Passos | 1. Herói com um objeto e um `.toolsprite`. 2. Moeda e inimigo com sensor. 3. Camadas usadas. 4. Câmera com a Tool "Follow", mais limites; fundo com profundidade como script pronto. 5. Guia em `apps/editor/help/help_2d.hpp` |
| Testes | Robô joga até a bandeira; todo código do guia é compilado |
| Medição | Linhas de script e objetos, antes e depois |
| Aceite | O João monta e joga seguindo o guia |
| Riscos | O guia envelhecer: o código dele sai do próprio exemplo |
| Como reverter | O exemplo anterior continua no Git |
| Leis | 57, 97 |
