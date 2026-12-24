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

| Passo | Etapa | Resumo | Depende de |
|---:|---|---|---|
| 2.1 | E4 | Máscara de eixos na Newtoon 3D e 2D, com os testes de eixo e de junta | lote 1 |
| 2.2 | E4 | `PhysicsComp`, `RigidBody2DComp`, Inspector e leitura das cenas antigas | 2.1 |
| 2.3 | E6 | Biblioteca `engine/sprite`: formato, limites, leitura e gravação | lote 1, D2 |
| 2.4 | E6 | `SpriteRenderer` com o arquivo; Sprite Editor, Assets e exportação | 2.3 |
| 2.5 | E7 | `sprite_play.hpp` sai de `editor_state.hpp`; ABI 7; `tool::Object::sprite`; Narrative | 2.4 |
| 2.6 | E3 | Tela cheia | lote 1 |

## 5. Lote 3

| Passo | Etapa | Resumo | Depende de |
|---:|---|---|---|
| 3.1 | E8 | `sprite_sheet_overlay.hpp`: contorno, número, faixa por animação, arrastar para criar | 2.4 |
| 3.2 | E9 | Eventos 2D na Tool "On Collision", sensor, chão e velocidade; ABI 8 | 2.5 |
| 3.3 | E9 | Variáveis do jogo no script e aviso de `{nome}` errado | 3.2 |
| 3.4 | E10 | `scene_layers.hpp`: dados, desfazer, gravação e MCP | D1 |
| 3.5 | E10 | Barra de abas na Hierarchy | 3.4 |
| 3.6 | E11 | Destaque na Scene, medido no Bistro antes de escolher o caminho | 3.4 |

## 6. Lote 4

Refazer o exemplo com o que os lotes 1 a 3 entregaram, escrever `help/help_2d.hpp` a partir dele, compilar todo código do guia no teste e jogar com o robô até a bandeira.

As fichas dos lotes 2 e 3 são detalhadas passo a passo, como a do lote 1, **antes** de cada um começar, com os números de linha do código daquele dia, e voltam ao Juiz.

## 7. Como parar e como voltar

Cada lote é independente: parar no fim de qualquer um deixa o projeto inteiro e testado. Para voltar, o João desfaz o commit do lote.
