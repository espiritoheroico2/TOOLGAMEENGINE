# 21 — Execução: jogos 2D, Canvas e camadas

> Escrito em 24/12/2026. Diz **como** e **em que ordem** fazer o [plano 21](21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md); o porquê, os limites e o aceite de cada etapa estão nas fichas de lá. **Nenhum lote começa sem a aprovação do Juiz.**

## 1. Regras

1. Um build por lote, Release, `--parallel 5`, editor fechado. Ninguém edita código durante o build.
2. Todo passo começa pelo teste vermelho. O vermelho é provado compilando só o teste, ou numa cópia fora do repositório; a pasta do projeto nunca guarda defeito de propósito.
3. Um escritor por arquivo. O bloco difícil é de quem coordena ou de um Sonnet; o mecânico, de um Haiku. Quem coordena lê o diff e repete os testes.
4. Arquivo acima de 1.200 linhas termina o lote **menor** do que começou. Medir antes e depois.
5. Lote com teste vermelho não passa para o seguinte. Nada vai para o Git: isso é do João.

## 2. Lotes

| Lote | Etapas | Resultado que dá para ver | Portão de saída |
|---|---|---|---|
| 1 | E0, E5, E1, E2 | Nada se perde; borda limpa; HUD reto | Os sete defeitos críticos do lote fechados; conta da lei 2 refeita |
| 2 | E3, E4, E6, E7 | Tela cheia; trava por eixo; herói com um objeto e três animações | Script da ABI 6 e cenas antigas iguais |
| 3 | E8, E9, E10, E11 | Folha com divisões; moeda e inimigo por contato; abas de camada | Bistro sem piora acima de 3% |
| 4 | E12 | Exemplo refeito e guia | Robô joga até a bandeira |

O Juiz julga ao fim de cada lote. O Flow repete a leitura do Sprite Editor ao fim do lote 3 e a do guia ao fim do 4.

## 3. Lote 1

| Passo | Etapa | Arquivo | O que muda | Teste que falha antes | Quem |
|---:|---|---|---|---|---|
| 1.1 | E0 | `project.hpp` | `kMaxSceneBytes` = 128 MiB, usado por `readTextFile` da cena e pela gravação; acima, `TOOL-xxx` e o arquivo antigo fica | `scene_above_8mb_opens_again` | Coordenação |
| 1.2 | E0 | `project.hpp`, linha do limite de 160 | Caminho longo de Narrative e de código é avisado e volta igual no arquivo | `long_scene_path_survives_round_trip` | Coordenação |
| 1.3 | E0 | novo `editor_quit.hpp`; `editor_menu_controller.hpp`; `main.cpp` | Ver contrato A | `quit_keeps_editor_open_when_save_fails` | Coordenação |
| 1.4 | E5 | novo `sprite_document.hpp`; `editor_view_sprite.cpp` | Uma impressão do conteúdo (recortes, pivôs, colisores, clipes) decide se grava; roda uma vez por ação, ao soltar | `sprite_collider_edit_is_saved` | Coordenação |
| 1.5 | E5 | `sprite_document.hpp` | Arquivo ilegível: `TOOL-xxx`, cópia `.bak`, janela só leitura até o João escolher | `sprite_unreadable_json_is_not_overwritten` | Coordenação |
| 1.6 | E5 | `sprite_slicing.hpp` | O histórico passa a guardar recortes **e** clipes | `sprite_clip_delete_is_undoable` | Sonnet |
| 1.7 | E5 | novo `editor_shortcuts.hpp`; `main.cpp` | Ver contrato B | `ctrl_z_in_sprite_editor_keeps_scene`, `ctrl_z_without_editor_focus_undoes_scene` | Coordenação |
| 1.8 | E5 | `sprite_slicing.hpp`, `editor_view_sprite.cpp` | Grade nova casa com a antiga pelo retângulo e mantém nome, pivô e colisor; reduzir ajusta; Alfa ganha "Aplicar" | `sprite_grid_change_keeps_names`, `sprite_resize_scales_slices`, `sprite_alpha_slices_can_animate` | Sonnet |
| 1.9 | E5 | `editor_view_sprite.cpp`, `editor_view_mesh.cpp` | "?" abre `sprite_editor` e `mesh_editor`, tópicos escritos pelo [Flow 008](../flow/008_AJUDA_2D_E_EDITORES.md); botões com o nome do que fazem | `sprite_help_button_opens_topic`, `mesh_help_button_opens_topic` | Haiku |
| 1.9b | E5 | `sprite_paint.hpp`, `sprite_paint_store.hpp` | BUG-045: guarda tamanho e data do arquivo ao abrir; se mudou fora, `TOOL-xxx` e pergunta antes de gravar | `sprite_paint_refuses_silent_overwrite` | Coordenação |
| 1.10 | E1 | novo `sprite_component.hpp`; `components.hpp` | Só mover: `SpriteRenderer`, `syncSpriteMesh`, leitura e gravação | Guarda, sem mudar: `test_sprite_anim`, `test_sprite_editor_10`, `test_sprite_side`, `test_sprite_slicing` | Haiku |
| 1.11 | E1 | `gpu_test` | A folha vermelha e verde, ampliada, reduzida e inteira: mede qual das três causas é | `sprite_edge_does_not_bleed` | Coordenação |
| 1.12 | E1 | novo `soft_sampling.hpp`; `soft_renderer.hpp`; `pbr.hlsl` e os `.glsl` gerados; `sprite_component.hpp` | Ver contrato C | o mesmo | Coordenação |
| 1.13 | E2 | novo `canvas_model.hpp`; `components.hpp` | Só mover: `UiElem`, `CanvasComp`, leitura e gravação | Guarda, sem mudar: `tests/test_canvas.cpp` e os nove `apps/editor/tests/test_canvas_*` | Haiku |
| 1.14 | E2 | novo `canvas_text_place.hpp`; `canvas_model.hpp`; `view_overlays.hpp`; Inspector; `prop.set` | Ver contrato D | `canvas_text_is_centered_by_font_metrics`, `canvas_align_rejects_invalid_values` | Coordenação |

### Contratos dos passos difíceis

**A. Sair sem perder (1.3).** `bool closeSaving(Editor&)` grava a cena e as configurações e devolve se deu certo. É a única que grava na saída, com dois chamadores:
- **Pessoa** (menu e X da janela): "Sair" em `requestQuit` só marca o pedido. No quadro seguinte, já sem a primeira janela aberta, o laço chama `closeSaving`. Deu certo: `quit = true`. Falhou: o laço continua, o Console mostra o `TOOL-xxx` e uma segunda pergunta oferece "Sair sem salvar" ou "Voltar".
- **Automática** (`--console-script`, `--frames` e o banco de medição): continua gravando depois do laço, como hoje, se ninguém gravou ainda. Falhou: registra o `TOOL-xxx` e o programa termina com código diferente de zero.

O jogo exportado (`--player`) continua sem gravar nada, inclusive no Esc.

**B. Quem usa a tecla (1.7).** Vale a janela sob o ponteiro. **Mudou na execução:** o plano dizia "a última clicada", mas Sprite Editor e Mesh Editor já usavam a tecla com o ponteiro em cima e devolviam `true`; o laço principal é que ignorava a resposta. Uma segunda regra criaria dois donos. `editor_shortcuts.hpp` recebe a tecla e essa resposta; só com `false` o atalho vai para a cena. As janelas de código continuam como hoje: o campo de texto já segura a tecla.

**C. Limite da textura (1.12).** O retângulo do quadro já chega à placa em `uvXform` (tamanho e posição). Falta só o sinal "prenda dentro dele": vai no bit 7 do número que hoje leva "recebe sombra" e o perfil de pele (`material.z`, bits 0 a 6). `packShaderInfo` não serve: os 24 bits dele já têm dono, embora o comentário em `pbr.hlsl:275` só conte 19 (corrigir o comentário no mesmo passo). Todo leitor de `material.z` passa a isolar os seus bits. `Material` ganha `clampToRect`, ligado no mesmo lugar em que o sprite já liga `alphaBlend` (`editor_state.hpp:2062`, quando a forma é `kSpriteShape`; a linha muda, o arquivo não cresce). `packShadowAndSss` ganha o parâmetro no fim, com falso por padrão, e os dois escritores passam o valor do material: `makeProxyParams` (`entity_manager.hpp:140`) e a instância (`gpu_renderer.hpp:4501`), que passa pelo repasse de `gpu_renderer.hpp:289`: ele também ganha o parâmetro. `setProxySssProfile` (`entity_manager.hpp:129`), hoje sem chamador, preserva o bit. Teste de ida e volta dos bits junto do que já existe em `tests/test_render.cpp:1180`. A margem é de meio pixel da textura. Os `.glsl` são refeitos com `tools/shaders/build_glsl.py` e conferidos com `check_mirror.py` e `check_bindings.py`, inclusive a variante antiga. O renderizador de CPU segue a mesma regra. Sprite com repetição de propósito (tamanho maior que 1) não liga o sinal.

**C2. Cor dos pontos invisíveis (achado do 1.11).** A borda tinha uma segunda causa, que o plano não previa: o ponto com alfa 0 guarda uma cor, muitas vezes branca, e ela entra na suavização e nos mips. Prender o recorte não resolve isso. `alpha_fill.hpp` espalha a cor do desenho para esses pontos ao carregar a imagem, e só quando todos têm a mesma cor (sobra de exportação); com cores variadas a imagem fica como está, porque um material opaco pode usá-las. O cache comprimido subiu para a versão 2 e é refeito sozinho. A pintura do Sprite Editor continua lendo o arquivo original. A leitura também se alinha à grade do mip, para a célula vizinha não entrar com a imagem reduzida.

**D. Texto no centro (1.14).** Na recusa de valores, o `prop.set` segue a regra que já existia: nome desconhecido é recusado; número fora do limite é ajustado, e a resposta diz isso. O centro sai de ascendente e descendente, que `FontMetrics` já dá: é o que `ShapeList::textMiddle` faz no resto do editor. O teste mede os pixels da letra "H" desenhada; se o desvio passar de 1 px, o ajuste entra em `canvas_text_place.hpp`, não no teste. A biblioteca não informa altura de maiúscula, e ela não é necessária. O jogo exportado é o próprio `ToolEditor.exe` em modo jogador e desenha pelo mesmo `drawCanvas`; o teste prático exporta o exemplo e compara a imagem.

**Ordem.** Um passo por vez dentro de cada linha; as linhas podem andar juntas:

| Linha | Passos, em ordem | Arquivos só dela |
|---|---|---|
| Cena | 1.1, 1.2, 1.3, 1.7 | `project.hpp`, `main.cpp` |
| Sprite Editor | 1.4, 1.5, 1.6, 1.8, 1.9b, 1.9 | `editor_view_sprite.cpp`, `editor_view_mesh.cpp`, `sprite_slicing.hpp`, `sprite_paint*.hpp` |
| Componentes | 1.10, 1.13, 1.11, 1.12, 1.14 | `components.hpp`, `editor_state.hpp`, `entity_manager.hpp`, `gpu_renderer.hpp`, `pbr.hlsl`, `view_overlays.hpp` |

`readTextFile` mantém o limite de 8 MB para os outros leitores; só a cena pede o novo. O limite de 160 letras vale para Narrative e código (passo 1.2); os campos fixos de Animator e Rig, em `components.hpp`, ficam para o [plano 10](10_PLANO_ANIMACAO.md).

**Se a medição do 1.11 mostrar que a causa é o nível reduzido da textura (mip):** prender a coordenada não basta. O passo 1.12 passa a limitar também o nível pelo tamanho do recorte, e a ficha E1 é corrigida antes do código.

**Fechamento:** testes focados, build, `run_tests.py --completo`, o robô no exemplo 2D em Vulkan, D3D12 e OpenGL, medição da ficha, documentos e autos do Juiz.

## 4. Lote 2

Decisões do João ainda sem resposta; vale a recomendação do plano: D2 `.toolsprite`, D3 travar também a posição. As duas se desfazem trocando a extensão ou escondendo três caixas.

| Passo | Etapa | Arquivo | O que muda | Teste que falha antes | Quem |
|---:|---|---|---|---|---|
| 2.1 | E4 | Em `third_party/Newtoon/include/tool/physics/`: `newtoon_types.hpp`, `newtoon_world.hpp:441`, `newtoon_world_step.hpp` (185, 196, 452, 497 a 503), `newtoon_world_joints.hpp:443`, `newtoon_2d.hpp` (72 a 79, 473 a 477, 599 a 667) | Contrato F | `frozen_axis_never_rotates`, `free_axes_still_rotate`, `frozen_axes_survive_joints`, `frozen_position_holds_under_impulse` (3D e 2D), `frozen_position_holds_with_ccd_and_far_lod`, `frozen_axes_hold_in_vehicle` | Coordenação |
| 2.2 | E4 | novo `physics_axes.hpp` (nomes, leitura, gravação, linhas do Inspector); `components.hpp`, `editor_play.cpp:138` e `186`, `ecs_test.cpp:157`, `inspector_panel_components.cpp`, `console_prop_cmds.cpp` | Seis caixas no 3D (posição e rotação X, Y, Z) e três no 2D (X, Y e rotação) | `old_scene_freeze_reads_as_all_axes`, `axis_locks_round_trip` | Sonnet |
| 2.3 | E6 | novo `engine/sprite/include/tool/sprite/` com `slices.hpp`, `clips.hpp`, `sprite_file.hpp`; alvo em `engine/CMakeLists.txt`; `apps/editor/sprite_slicing.hpp`, `sprite_anim.hpp`; `apps/editor/json_text.hpp` vira só a inclusão do novo `engine/core/include/tool/core/json_text.hpp`; testes em `tests/test_sprite_file.cpp`, no alvo `sprite_file_tests` de `tests/CMakeLists.txt` | Contrato G. O que é puro em `sprite_slicing.hpp` e `sprite_anim.hpp` muda de casa; no editor ficam histórico, seleção e imã | `toolsprite_round_trip`, `toolsprite_rejects_bad_index`, `toolsprite_future_version_is_read_only`, `toolsprite_keeps_unknown_keys`, `toolsprite_limits` | Coordenação |
| 2.4 | E6 | `sprite_component.hpp`, novo `sprite_library.hpp` (quem lê o arquivo e guarda em memória), `sprite_document.hpp`, `editor_state.hpp` (só `spriteAssets_`, `spriteAssetFor` e as chamadas), `editor_view_sprite.cpp`, `assets_panel.hpp`, `export.hpp`, `console_asset_cmds.cpp`, `inspector_panel_object.cpp` | Contrato H | `sprite_file_replaces_json`, `sprite_convert_keeps_old_file`, `export_includes_sheets`, `sheet_switch_reuses_textures` | Sonnet |
| 2.5 | E7 | novo `sprite_play.hpp` (saem de `editor_state.hpp`: `startSpriteAnims`, `hasSpriteAnims` e `tickSpriteAnims`; `assignSpriteImage` fica), `native_script_api.hpp`, `script.hpp`, `script_host.hpp`, `editor_scripts.cpp`, `scene_logic.cpp`, `narrative_model.hpp`, `narrative_codegen.hpp`, `narrative_panel.hpp`, `inspector_panel_object.cpp:731` | Contrato I | `script_play_switches_clip`, `playing_same_clip_does_not_restart`, `unknown_clip_warns_with_object_and_list`, `clip_end_sends_event`, `abi6_script_ignores_sprite` | Coordenação |
| 2.6 | E3 | novo `game_fullscreen.hpp`; `game_view_panel.hpp`, `mainmenu_model.hpp:290`, `scene_view_panel.cpp:751`, `main.cpp` | Contrato J | `fullscreen_escape_leaves_and_keeps_playing`, `fullscreen_ends_on_stop`, `fullscreen_restores_window_size`, `fullscreen_survives_device_reset`, `fullscreen_canvas_click_hits_button` | Sonnet |
| 2.7 | — | `help_2d.hpp`, exemplo Plataforma2D (herói com um objeto e três animações), guias 09 e 13 | A ajuda diz o que existe | Teste da ajuda; robô | Coordenação |

Ordem: 2.1 → 2.2 e, ao mesmo tempo, 2.3 → 2.4 → 2.5. O 2.6 não divide arquivo com nenhum, menos `main.cpp`, que só ele toca. `editor_state.hpp` e `main.cpp` têm saldo negativo no lote: `editor_state.hpp` perde pelo menos 40 linhas (hoje 3.695) e `main.cpp` termina com 2.208 ou menos: o que a tela cheia somar sai no mesmo passo, levando para `game_fullscreen.hpp` o trecho que escolhe as vistas (1312 a 1313 e 1538 a 1539). `components.hpp` (1.185) não pode passar de 1.200; por isso os eixos moram em `physics_axes.hpp`.

### Contratos do lote 2

**F. Eixos travados.**

- `Rigidbody` ganha `uint8_t lockedAxes`: bits 0 a 2 travam posição X, Y, Z; bits 3 a 5, rotação X, Y, Z, **do mundo**. `freezeRotation` continua e vale como os três de rotação; zero é o comportamento de hoje, bit a bit.
- Rotação: `InvInertiaWorldSym` **elimina** o eixo travado (complemento de Schur). Zerar só a linha e a coluna, como este contrato dizia, daria aos outros eixos mais giro do que a inércia permite; o teste `one_free_axis_uses_the_true_inertia` guarda a conta. Ela é a única fonte da inércia para **impulsos** (contato, junta e batida de veículo). O giro que os veículos escrevem direto (`newtoon_world_handling.hpp` 51, 115 e 135; `newtoon_world_drive.hpp` 112 e 158) não passa por ela.
- Uma função só, `Restrain(Rigidbody&)`, zera a velocidade linear e angular dos eixos travados. É chamada em todo lugar que escreve a velocidade: no fim da integração (no lugar da linha 503), depois de cada veículo e de cada empurrão de roda, na gravação do resultado da solução (antes do CCD) e no ramo de física distante, antes de mover.
- Posição: com a velocidade zerada, nem o CCD nem a integração movem o eixo. Falta a correção das juntas (`newtoon_world_joints.hpp:443`), que move a posição direto: o empurrão é multiplicado pela máscara do corpo. **Limite declarado:** o contato continua usando a massa inteira, então um corpo preso em X empurrado em X devolve menos força do que uma parede. Medir no teste e escrever no guia; massa por eixo mexeria em 74 pontos da biblioteca e não foi pedida.
- 2D: os mesmos bits, mas só X, Y e rotação Z têm efeito; os outros são ignorados e documentados.
- Determinismo: o teste que compara duas execuções continua igual com a máscara em zero. Custo: `newtoon_scale_test`, até 3%.
- Rotação por eixo do mundo é exata enquanto o corpo só gira no eixo livre. Com **dois** eixos livres, a composição pode inclinar o corpo; é assim também nas outras engines, e o guia diz.

**G. Arquivo `.toolsprite`.** Dono do formato: `engine/sprite`, que **vai** depender só de `engine/core`. Hoje não é assim: `sprite_slicing.hpp` inclui `json_text.hpp` e `tool_editor_shell.hpp`, e `SpriteSheetDoc` guarda o `UndoStack` do editor. O passo 2.3 começa por: `jsonEscape` vai para `engine/core/include/tool/core/json_text.hpp`; `SpriteSheetDoc`, com histórico e seleção, fica no editor e usa os tipos da biblioteca.

- Campos da ficha E6. `sprites[]` aponta a folha por índice; `animations[]` aponta o recorte por índice. Índice fora da lista recusa o arquivo inteiro com `TOOL-E012`, o caminho e o índice: nada é adivinhado.
- Limites conferidos antes de reservar memória. Número que não é finito é recusado.
- Chave desconhecida, na raiz e em cada item, é guardada e regravada. Versão maior: abre, avisa e não grava.
- Gravação: arquivo temporário e troca de nome, como a da cena.

**H. Quem manda no sprite.**

- `SpriteRenderer` ganha `spriteFile` (caminho). Vazio: tudo como hoje. Preenchido: o `.sprite.json` da imagem **não é lido nem gravado**, e a textura desenhada é a da folha do quadro atual.
- `sprite_library.hpp` passa a ser o único leitor para **uso**: chave é o caminho, relê quando a data muda, esvazia ao trocar de projeto. Migra: `spriteAssets_` e `spriteAssetFor` (`editor_state.hpp:3597` a `3610`). Não migra: o documento aberto no Sprite Editor (`spriteDoc` e `spriteSheet`), que é a cópia em edição; ao gravar, ele avisa a biblioteca. Trabalho novo, porque hoje não leem o arquivo: lista de clipes no Inspector, ícone na janela Assets e exportação.
- Troca de folha usa `lib.texture` por caminho; mil trocas entre duas folhas deixam duas texturas.
- "Criar arquivo de sprite" lê o `.sprite.json` e grava o novo ao lado, sem apagar o antigo; se já existir um `.toolsprite` com o nome, usa outro nome.
- Pivô e colisor do quadro: uma caixa por objeto, desligada por padrão. Colisor só troca entre passos da física, e só se o tamanho mudou.
- Quadros de clipe continuam apontando recortes por índice dentro do arquivo; apagar um recorte ajusta os índices no mesmo passo do desfazer.

**I. Animação pelo script.**

- `TOOL_SCRIPT_API_VERSION` sobe para 7, com campos novos só no fim: `spritePlay(host, alvo, clipe, reiniciar)`, `spriteSet(host, alvo, campo, valor)` para lado e velocidade, `spriteClip(host, alvo)` para ler. `tool::Object::sprite` só os chama com `apiVersion >= 7`. O texto devolvido por `spriteClip` vale até o próximo comando do mesmo quadro, como `name`.
- Sintaxe: `player.sprite.play("correndo")`, `player.sprite.restart("pulo")`, `player.sprite.flip = true`, `player.sprite.speed = 1.5f`, `if (player.sprite.playing("pulo"))`.
- Pedir o clipe que já toca não faz nada. Clipe que não existe: `TOOL-E013` uma vez por objeto e nome, com a lista dos que existem; a animação atual continua.
- Os comandos vão para a fila que já existe (`CmdKind`) e são aplicados depois da varredura.
- Fim de clipe sem repetição: evento `anim:<nome>` no mesmo caminho de `sendEvent`, uma vez.
- Narrative: ação "Play sprite animation" com objeto e clipe, na mesma função.

**J. Tela cheia.** `game_fullscreen.hpp` guarda `Off`, `Entering`, `On` e o tamanho anterior da janela; não conhece painéis.

- Entrar: se parado, dá Play; só entra depois que o Play começou. A janela vai para sem borda no monitor atual (`SDL_SetWindowFullscreen`); se a SDL recusar, `TOOL-E014` e o editor segue em janela.
- Ligado: o laço usa o mesmo caminho sem painéis de `playerMode`, por uma pergunta só, `gameOnly = playerMode || fullscreen.on()`. Em `main.cpp`:
  - passam a usar `gameOnly` (desenho e eventos): 804, 1116, 1312, 1313, 1538, 1539, 1942, 1976, 2012, 2013 e 2016;
  - continuam com `playerMode` (jogo exportado, gravação e saída): 162, 190, 254, 360, 555, 1242, 1247, 1287, 1509, 1973 e 2177. A 555 diz se a interface foi carregada, o que não muda ao entrar em tela cheia.
- Sair: Esc, botão da barra, Stop, erro de script e troca de cena. Esc é consumido no começo do laço de eventos, antes de `frameInput().onEvent` (`main.cpp:995`): não chega ao jogo nem a `globalShortcut`. **Sem F11:** não foi pedido, e scripts podem usar essa tecla. O jogo continua tocando, menos no Stop.
- Barra: aparece com o mouse nos 4 px de cima e some 1,5 s depois; tem Pausar e Sair.
- Fechar a janela em tela cheia segue o contrato A.
- Medir o FPS do exemplo e do Bistro no painel e em tela cheia, na mesma resolução.

### Portão do lote 2

Build único; testes completos; cenas antigas e o Bistro com imagem e tempo iguais; robô em Vulkan, D3D12 e OpenGL com o herói de um objeto só; duas trocas de tela cheia seguidas em cada API; nenhum `TOOL-xxx` novo no Console do exemplo.

## 5. Lote 3

D1 segue a recomendação: camadas próprias da cena, sem ligação com as RenderLayers (que decidem o que cada câmera desenha). Desfaz-se escondendo a barra.

| Passo | Etapa | Arquivo | O que muda | Teste que falha antes | Quem |
|---:|---|---|---|---|---|
| 3.1 | E8 | novo `sprite_sheet_overlay.hpp`; `sprite_editor_panel.hpp` (sai `buildGridAndDoc`, linhas 1169 a 1231; só encolhe), `editor_view_sprite.cpp` | Contrato K | `sprite_overlay_uses_real_slices`, `sprite_overlay_marks_the_clip_in_order`, `sprite_label_hides_when_it_does_not_fit`, `drag_over_cells_makes_a_clip`, `pivot_follows_the_real_slice` | Sonnet |
| 3.2 | E9 | novo `physics2d_events.hpp` (tira do laço de `editor_play.cpp:377` a 402 a parte comum aos dois mundos); `components.hpp` (`RigidBody2DComp::sensor`), `editor_play.cpp`, Inspector | Contrato L | `on_collision_tool_works_in_2d`, `sensor_2d_does_not_push`, `contact_2d_enter_and_exit_once`, `contact_2d_survives_destroyed_object` | Coordenação |
| 3.3 | E9 | `engine/core/include/tool/core/native_script_api.hpp` (ABI 8) e `script.hpp` da mesma pasta; `script_host.hpp`, `editor_scripts.cpp` | Contrato L | `script_reads_velocity_and_ground_2d_and_3d`, `script_receives_enter_and_exit`, `abi7_script_ignores_contact` | Coordenação |
| 3.4 | E9 | `fx.hpp:16`, `scene_logic.cpp`, mesmos arquivos do 3.3 | Contrato M | `script_variable_reaches_the_canvas_same_frame`, `script_variable_survives_the_narrative`, `canvas_unknown_variable_warns_once` | Coordenação |
| 3.5 | E10 | novo `scene_layers.hpp`; `project.hpp` (cena), `components.hpp` (só uma linha de leitura e uma de gravação), comandos do Console e MCP | Contrato N | `scene_layers_round_trip`, `old_scene_has_no_layers`, `delete_layer_returns_objects_to_default`, `set_scene_layer_refuses_bad_input` | Sonnet |
| 3.6 | E10 | novo `hierarchy_layers_bar.cpp` (entra em `CMakeLists.txt:46`); `hierarchy_item.hpp` (camada da linha), `editor_workspace_hierarchy.cpp:120` (preenche), `hierarchy_filter.hpp`, `hierarchy_panel.hpp`, `hierarchy_panel_search.cpp`, `view_shapes.hpp` (rotação do texto) | Contrato N | `layer_filter_keeps_parent_as_path`, `layer_and_search_together`, `drop_on_layer_tab_moves_children_and_undoes`, `rotated_text_fits_the_tab` | Sonnet, depois do 3.5 |
| 3.7 | E11 | `scene_view_panel.hpp` e `.cpp` (botão), `editor_state_view.cpp` (a função do fator), `editor_state.hpp` (só um membro e uma declaração). Saem de `editor_state.hpp` para `editor_state_view.cpp` os corpos de `setEntityRenderLayer` e `sanitizeDeletedRenderLayers` (linhas 1297 a 1314): saldo de cerca de -15 | Contrato O | `layer_highlight_factor`, `layer_highlight_never_reaches_game_view` | Coordenação |
| 3.8 | — | ajuda, guia 09, traduções | A ajuda diz o que existe | Teste da ajuda | Coordenação |

Ordem: 3.1 anda junto com o 3.2, porque não dividem arquivo. O 3.5 divide `components.hpp` com o 3.2 e só começa depois dele; a partir daí anda junto com 3.3 e 3.4. O 3.6 vem depois do 3.5, e o 3.7 por último, porque mede. `components.hpp` tem 1.187 linhas: 3.2 e 3.5 somam no máximo 10, e o `SceneLayerComp` mora em `scene_layers.hpp`.

Onde ficam os testes (cada `.cpp` e cada arquivo de teste novo ganha alvo em `apps/editor/CMakeLists.txt`, no molde de `editor_sprite_play_tests`; os `selftest_*.hpp` entram pelo arquivo que os chama):

| Testes | Arquivo | Alvo |
|---|---|---|
| Os cinco do 3.1 | `apps/editor/tests/test_sprite_sheet_overlay.cpp` | `Editor.SpriteSheetOverlay` |
| `sensor_2d_does_not_push`, `contact_2d_enter_and_exit_once` | `tests/test_newtoon_2d.cpp` | os testes da Newtoon, já existentes |
| `on_collision_tool_works_in_2d`, `contact_2d_survives_destroyed_object`, `script_receives_enter_and_exit`, `script_variable_survives_the_narrative`, `script_variable_reaches_the_canvas_same_frame`, `canvas_unknown_variable_warns_once`, `layer_highlight_never_reaches_game_view` | `apps/editor/selftest_game_2d.hpp` (novo), chamado por `selftest_play.cpp` | `--selftest-suite play` |
| `script_reads_velocity_and_ground_2d_and_3d`, `abi7_script_ignores_contact` | `tests/test_script_objects.cpp` | já existente |
| Os quatro do 3.5, `layer_filter_keeps_parent_as_path`, `layer_and_search_together`, `layer_highlight_factor` | `apps/editor/tests/test_scene_layers.cpp` | `Editor.SceneLayers` |
| `drop_on_layer_tab_moves_children_and_undoes`, `rotated_text_fits_the_tab` | `apps/editor/selftest_scene_layers.hpp` (novo), chamado por `selftest_content.cpp` | `--selftest-suite content` |

### Contratos do lote 3

**K. Divisões da folha.** `sprite_sheet_overlay.hpp` recebe a folha, os clipes, o clipe escolhido, a escala e o estado de pintura e pivô (pivô, modo, forma, cor, textura e zoom), e devolve o que desenhar; não guarda estado e não conhece a SDL.

- Destino de cada bloco de `buildGridAndDoc`: grade, realce do quadro, recortes e colisores vão para o arquivo novo; a grade de pixels e a prévia de linha e retângulo são da pintura e vão para uma função própria, no mesmo arquivo novo, sem mudar nada; a cruz do pivô do objeto vai junto com o realce e passa a usar o recorte de verdade. O modo Alfa (`buildRegions`, linha 629) continua como está e não recebe as divisões. `buildPivotOverlay` fica no painel.
- O contorno vem de `SpriteSheetDoc::slices`. A grade de `cols` por `rows` só aparece quando não há recorte nenhum. É o defeito de hoje: a grade vem do objeto, e um arquivo com cortes diferentes mostra linhas no lugar errado.
- Duas linhas, escura por fora e clara por dentro, 1 ponto cada, com espessura fixa na tela em qualquer zoom: a folha pode ser clara ou escura.
- Número do recorte (a posição na lista, a mesma da fila de quadros) no canto, com fundo; some quando o recorte tem menos de 22 por 14 pontos na tela.
- Cada animação tem uma cor, pela posição na lista, de oito fixas. Recorte usado ganha uma faixa de 3 pontos na base por animação, até quatro; a quinta em diante vira "+". Cor nunca é o único sinal: com uma animação escolhida, os quadros dela mostram a **ordem** (1, 2, 3) e os outros recortes recebem um véu.
- Passar o mouse mostra nome, tamanho e animações. Usa a dica que o painel já tem.
- Arrastar com a ferramenta de seleção sobre várias células, na aba "Anim", marca os recortes na ordem de leitura (linha, depois coluna). "+New" com recortes marcados cria a animação com eles; "+Frame" põe todos no fim. Um passo só no desfazer. Oito quadros: de 16 cliques para um arraste e um clique.
- Fundo xadrez, escuro ou claro, e "Fit": botões na barra de cima. O botão "Divs" desliga tudo menos a seleção. Os três ficam em `editor_settings.json`.
- Só o que está visível é desenhado. Meta: 500 recortes abaixo de 1 ms, medido no teste.

**L. Contato e leitura em 2D.** A Newtoon já produz `grounded` e `GetCollisionEvents`; o editor não lê.

- `sensor` no corpo 2D vira `Collider2D::isTrigger`. Padrão falso; só vai ao arquivo quando ligado. Sensor não empurra e não conta como chão.
- De quem é o evento: os índices `a` e `b` de `CollisionEvent2D` são posições nos vetores do mundo 2D, e `play.phys2d.ents[i]` devolve o objeto, como `play.ents[i]` no 3D. A função recebe os eventos e o vetor de objetos; não conhece o mundo.
- Uma função percorre os eventos dos dois mundos e entrega ao mesmo lugar: Tool "On Collision" (com o filtro por tag de hoje), script e Narrative. No 2D a ação "quicar" usa o impulso do corpo 2D.
- Entrega **depois** do passo e **antes** de `ClearEvents`. Os eventos do quadro são copiados antes, porque um script pode apagar objetos; objeto que não está mais vivo é pulado dos dois lados.
- Script: `ToolScript_OnEvent` recebe `enter:<nome do outro>` e `exit:<nome do outro>`. Nome cortado para caber nos 64 caracteres do evento. Só quem tem script recebe, para não encher filas: os eventos **não** passam por `sendEvent`, que também avisa o Narrative e o Console. O Narrative recebe `enter:<nome>` só do objeto que tiver a Tool "On Collision" com a ação nova "Avisar o Narrative".
- "Stay" não é entregue. A entrega acontece uma vez por quadro, no fim de `stepPlay`, com os dois mundos parados, e os pedidos do script valem no mesmo quadro. Na biblioteca: `tool::entered(evento)` e `tool::left(evento)` devolvem o nome do outro, ou nada.
- ABI 8, campos só no fim: `bodyState(host, alvo, saida)` com velocidade (3), no chão e o tipo do corpo; vale em 2D e 3D. Sintaxe: `self.body.velocityX()`, `velocityY()`, `velocityZ()` e `self.body.grounded()`. Sem corpo: zeros, falso e `TOOL-S010` uma vez.
- "No chão" já existe nos dois mundos: `newtoon_types.hpp:215`, marcado em `newtoon_world_contacts.hpp:323` e `327` (3D), e `newtoon_2d.hpp:555` (2D). O editor só lê.
- `findByTag(tag, i)` e `hasTag(nome, tag)` entram na mesma ABI.
- Medida: mil corpos 2D com e sem eventos; meta, até 5% no passo.

**M. Variáveis do jogo.** A loja é `Editor::vars` (`editor_state.hpp:482`): é dela que o Canvas lê (`fx.hpp:16`), e nela escrevem os botões e o velocímetro. O Narrative tem a cópia dele: no começo de `tickNarrative` recebe o que mudou em `vars`, e no fim (`syncNarrativeVars`) grava a dele por cima.

- A ordem de hoje já serve e não pode mudar: `tickNarrative` (`editor_state.hpp:3645`) roda antes de `tickScripts` (3646). A escrita do script cai em `vars` depois dele, aparece no Canvas do mesmo quadro e o Narrative a recolhe no começo do quadro seguinte. Escrever entre o começo e o fim de `tickNarrative` seria apagado. `script_variable_survives_the_narrative` guarda essa ordem.

- `ctx->varGet(nome, padrão)` e `ctx->varSet(nome, valor)`; na biblioteca, `self.game.get("moedas")` e `self.game.set("moedas", 3)`. O nome segue a regra de nomes do Narrative.
- **Mudança na execução (24/12):** a escrita vale na hora, não na fila. Com a fila, duas moedas no mesmo quadro leriam o mesmo total e uma se perderia. Por isso há também `self.game.add("moedas", 1)`. O Canvas, montado depois dos scripts e da física, já mostra o valor no mesmo quadro. Variável que não existe é criada durante o Play e some no Stop.
- `{nome}` sem variável: `TOOL-W171`, uma vez por texto e por Play, com o nome do Canvas; na tela continua o 0 de hoje (`fx.hpp:16`). O código está livre (conferido em 24/12). Fora do Play não avisa.

**N. Camadas da cena.** `scene_layers.hpp` é o único dono: `SceneLayers{ lista de {id, nome}, próximo id }` na cena e `SceneLayerComp{ id }` no objeto.

- O id é um número que não se repete na cena; o nome pode mudar. Id 0 é "Default" e não é gravado. Limite: 64 camadas e 32 caracteres no nome.
- Cena sem camadas é gravada byte a byte como hoje. Id desconhecido no arquivo vira Default com aviso, sem recusar a cena.
- Aba "All" sempre existe, é a primeira e é o padrão. Primeira vez no "+": oferece o conjunto Environment, Characters, Efx e Hud, ou uma camada vazia.
- Filtrar não esconde nada na Scene nem no jogo: muda só a lista. Pai de outra camada aparece apagado, como caminho, pela mesma regra da busca. O rodapé diz quantos estão ocultos.
- Objeto novo nasce na aba aberta; em "All", em Default. Filho criado nasce na camada do pai. Arrastar para a aba muda o objeto e os filhos, com um passo de desfazer. Duplicar copia a camada.
- Apagar camada devolve os objetos a Default, no mesmo passo de desfazer. A lista de camadas entra no desfazer porque mora na cena.
- Selecionar na Scene um objeto de outra camada não troca de aba: a aba dele fica sublinhada.
- Barra: 26 pontos, texto deitado, uma aba por camada; se não cabe, rola com a roda. Nome inteiro na dica. Setas do teclado mudam de aba com a barra em foco. Escondida por padrão em projeto que não tem camadas; liga pelo menu da Hierarchy. O SpriteUI já gira retângulos (`Transform2D::rotationRadians`), mas a lista de formas do editor (`text`) não expõe isso: entra um parâmetro de rotação nela, usando o que a biblioteca tem, com teste de que o texto deitado cabe na aba.
- MCP e Console: `layer.list`, `layer.create`, `layer.rename`, `layer.delete` e `obj.set_scene_layer`. Nome vazio, repetido, camada que não existe e a 65ª são recusados com `TOOL-E015`.

**O. Destaque na Scene.** Botão com ícone de camadas na barra flutuante. Vale só na vista Scene; Game, tela cheia, exportação e captura nunca recebem.

- Fator por objeto: 1 na camada da aba aberta, 0,25 nas outras. Com "All", o botão fica desligado e a dica diz por quê.
- Sprite, texto e Canvas: a opacidade é multiplicada pelo fator. Malha 3D: a cor é puxada para cinza, sem trocar de passe nem de ordem.
- O caminho rápido da GPU (Entity Manager) não conhece o fator. Com o destaque **desligado** ele não muda nada. **Ligado**, a Scene usa o caminho comum: é uma ajuda de edição, e assim o formato da GPU não cresce. Se o Bistro cair mais de 30% com o destaque ligado, a decisão volta ao plano antes de seguir.
- Meta desligado: até 3% no Bistro, nas três APIs.

**Medido (24/12, Newtoon isolado, 1.001 corpos 2D empilhados, 400 passos, mediana de 7):** só limpar os avisos 2,945 ms por passo; ler e limpar 2,983 ms (+1,3%, limite 5%). Antes, sem limpar, sobravam 10.927 avisos na memória depois de 400 passos. Não inclui a entrega ao script.

### Portão do lote 3

Build único; testes completos; cena sem camadas gravada igual byte a byte; Bistro com imagem e tempo iguais com tudo desligado; script das ABIs 6 e 7 carregando; moeda do exemplo por sensor; Flow relê o Sprite Editor.

### Situação em 25/12 (build 32)

| Verificação | Resultado |
|---|---|
| Testes de processador | 172 de 172 |
| Autotestes `project`, `content`, `render`, `world`, `rt` | sem falha |
| Autoteste `play` | **11 falhas em 508** |
| Autoteste `light`, imagens de referência, tela, FPS, Bistro | não rodados |

As 11 falhas vieram de três causas, achadas rodando os comandos e uma cena de sonda no editor:

1. `layer.create` não lia o nome (BUG-342). Derrubava 8 verificações das camadas.
2. Na física 2D, quem pousava quicava (BUG-343). A correção da sobreposição ficava na velocidade; faltava a passada `RelaxContacts`. Custo medido: cerca de 8% com 2.000 caixas (8,1 para 8,9 ms). Derrubava 2.
3. O teste do destaque não tinha luz na cena, então a caixa sairia preta. É a hipótese: só o próximo build confirma.

A medição do item 2 revelou o BUG-344. Os consertos estão no código, com teste que falhava antes nos dois casos de física. O build 33 confirmou as causas 1 e 3; a 2 está provada nos testes da biblioteca, mas não explicava as duas falhas do `play` (abaixo).

### Situação em 25/12 (build 33, 02:14)

| Verificação | Resultado |
|---|---|
| Testes de processador | 173 de 173 |
| Testes de placa de vídeo | 18 de 18 |
| SpriteUI | 48 de 48 |
| Autotestes `project` 263, `content` 75, `render` 90, `world` 80, `rt` 154, `light` 370 | sem falha |
| Autoteste `play` | 2 falhas em 508 no build 33 (BUG-345); **sem falha em 509 no build 34** |
| Tela, FPS, Bistro, tela cheia real, imagens de referência | não rodados |

**BUG-345, resolvido em 25/12.** Medindo passo a passo, o chão nunca some: os heróis pousam e são puxados de lado até cair pela borda. Um teste anterior gravava gravidade em X e Z na cena e não a devolvia. O teste de scripts já se protegia disso trocando a física; o de jogos 2D, não. Agora quem muda a gravidade a devolve, a proteção antiga saiu, e o teste de jogos 2D confere a gravidade antes de começar. A suposição anterior, de que o chão sumia, estava errada.

## 6. Lote 4

Refazer o exemplo com o que os lotes 1 a 3 entregaram, escrever `help/help_2d.hpp` a partir dele, compilar todo código do guia no teste e jogar com o robô até a bandeira.

As fichas dos lotes 2 e 3 são detalhadas passo a passo, como a do lote 1, **antes** de cada um começar, com os números de linha do código daquele dia, e voltam ao Juiz.

## 7. Como parar e como voltar

Cada lote é independente: parar no fim de qualquer um deixa o projeto inteiro e testado. Para voltar, o João desfaz o commit do lote.
