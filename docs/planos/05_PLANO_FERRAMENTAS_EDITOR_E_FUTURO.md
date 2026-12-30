# 05 — Ferramentas do editor: Mesh Editor, exportação, assets e decal

> Reestruturado em 23/12/2026 no formato do [modelo](MODELO_DE_PLANO.md). Código lido no disco. Nada foi compilado nem visto na tela.
> A ordem entre planos está no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). Texto anterior, com os lotes de 16 a 20/12: [versão antiga](../finalizados/planos_antes_2026-12-23/05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md).

## 1. Objetivo

Um Mesh Editor em que todo botão faz o que diz. Exportar sem travar o editor, com um jogo que roda em PC sem Visual Studio. Colar decals em objetos.

## 2. É necessário?

Sim:

- O usuário pediu "recursos bem estabelecidos e fluxo de trabalho decente" ([processo 001](../finalizados/001_MESH_EDITOR.md), seção 1) e um decal (lote de 18/12, versão antiga, §7).
- Há ações sem efeito no código (seção 3).
- O CHANGELOG diz que a exportação trava a interface.
- O jogo exportado compila os scripts na máquina do jogador.

## 3. Estado real

| Item | Situação | Onde |
|---|---|---|
| Operações de malha sem frestas, com UV e material | Pronto | `mesh_poly_ops.hpp`, `mesh_poly_cut.hpp` |
| Bevel e Loop Cut pela aresta; Link/More/Less; Delete por aresta; Dissolve; Tris to Quads | Pronto, falta ver na tela | `mesh_edit_session.hpp`, `editor_view_mesh.cpp` |
| Gizmo, seleção por caixa, X-Ray; editar malha na cena | Pronto, falta ver na tela | `mesh_editor_panel.hpp`, `scene_view_panel.cpp` |
| Contorno da seleção, olho oculta filhos, arrastar material, ponte MCP | Pronto | `showSelectionOutline`, `setHiddenTree`, `dropZone`, `mcp_bridge.hpp` |
| Reordenar abas; busca nos dropdowns; ordem de sprite | Pronto | `dock_host.hpp`, SpriteUI `Dropdown`, `components.hpp` |
| Hide, Unhide, Isolate | **Botão declarado, nada responde** | `kActHideSel`… (`mesh_editor_panel.hpp`) |
| Select None | **Responde, sem botão nem atalho** | `kActSelectNone` |
| UV Checker | **Só acende o botão** | `meshUvChecker` |
| Pivô "Cursor 3D" | **Sempre (0,0,0)** | `computePivot` |
| Prévia de modificadores | **Não existe** | `meshModifiersApply` |
| Desfazer Apply Transform | **Devolve a malha, não o Transform** | `editor_view_mesh.cpp` |
| Arrasto em malha densa | **Lento** | `polyShowMesh` |
| Exportação | **Na thread da interface** | `runExport` (`export_panel.hpp`) |
| Scripts no jogo exportado | **Precisam do compilador** | `compileCppToDll` (`script_host.hpp`) |
| Textura consertada | **Só volta se alguém recarregar** | `failedTex_` (`project.hpp`) |
| Decal; prefabs | **Não existem** | — |

## 4. Fora do escopo

| Assunto | Dono |
|---|---|
| Sprite Editor | [plano 09](09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md) |
| Animação, Animator, rig, mocap | [plano 10](10_PLANO_ANIMACAO.md) (lei 5: nada de animação avançada agora) |
| MCP e comandos | [plano 11](11_PLANO_MCP_FERRAMENTAS.md) |
| Colisão | [plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md) |
| Divisão do editor | [plano 01](01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) |

## 5. Depende de

- Plano 14 para a data de entrada.
- Etapas 2 a 6 dependem da etapa 1.
- Etapa 10 toca o renderizador: combinar com o [plano 03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md).

## 6. Etapas

| # | Etapa | Tamanho | Libera |
|---|---|---|---|
| 1 | Ver o Mesh Editor na tela e fechar o processo 001 | P | Etapas 2 a 6 |
| 2 | Select None, UV Checker e Cursor 3D | P | — |
| 3 | Hide, Unhide, Isolate | M | — |
| 4 | Desfazer Apply Transform | P | — |
| 5 | Prévia de modificadores | M | — |
| 6 | Arrasto em malha densa | M | Modelos grandes |
| 7 | Exportar sem travar | M | — |
| 8 | Jogo exportado sem compilador | M | Entregar o jogo a outra pessoa |
| 9 | Textura consertada volta sozinha | P | — |
| 10 | Decal | G | — |
| 11 | Jogo Pong, quando a engine estiver estável | M | Tutorial completo na ajuda |
| 12 | Cadeado vale para os filhos | P | — |
| 13 | Destaque do selecionado: três modos, com botão na Scene | P | — |
| 14 | Ícone da Hierarchy recolhe e marca | P | — |
| 15 | Busca e filtro na Hierarchy | M | — |
| 16 | Alt: toque liga o modo livre, segurar olha em volta | P | — |

As etapas 7, 8 e 9 não dependem das outras.

---

### Etapa 1 — Ver na tela e fechar o processo 001

| Campo | Conteúdo |
|---|---|
| Objetivo | Lista de defeitos vistos com o mouse, e a última pendência do Juiz resolvida. |
| Por que agora | Nada do Mesh Editor foi visto na tela ([processo 002](../processos/002_MESH_EDITOR_FLUXO.md), §5). |
| Arquivos | `docs/processos/001` e `002`. Teste "tris to quads" da malha salva, em `selftest_mesh.hpp` (já tem mudança sem commit). |
| Passos | 1. **Feito em 23/12:** com o Tris to Quads desligado numa cópia fora do repositório, os dois testes falham.<br>2. No editor: Bevel e Loop Cut por arrasto e por valor; `Esc`; seleção após cada operação; faces visíveis no modo Face.<br>3. Repetir em "editar malha na cena".<br>4. Anotar cada defeito com os passos. |
| Testes | A prova do passo 1. Cada defeito novo ganha teste na sua correção. |
| Medição | Não se aplica: é conferência. |
| Aceite | ☐ Teste visto falhar. ☐ Processo 002 com os autos completos. ☐ Lista entregue ao usuário. |
| Riscos | Aparecer defeito grande e mudar a ordem. |
| Como reverter | Não se aplica. |
| Leis | 1, 7, 47. |

### Etapa 2 — Select None, UV Checker e Cursor 3D

| Campo | Conteúdo |
|---|---|
| Objetivo | Os três fazem o que o nome diz. |
| Por que agora | Seção 3. Processo 002, F2. |
| Arquivos | `mesh_editor_panel.hpp` (1.165 linhas; código novo em arquivo próprio), `editor_view_mesh.cpp`, `mesh_edit.hpp` (`computePivot`). |
| Passos | 1. Botão e `Alt+A` para Select None, na tabela de atalhos.<br>2. UV Checker: desenhar a prévia com textura xadrez gerada em memória, sem gravar no material.<br>3. Cursor 3D: conforme D2. O mais simples é tirar a opção do ciclo até existir um cursor.<br>4. Atualizar a ajuda. |
| Testes | `mesh_alt_a_clears_selection` (falha hoje); `mesh_uv_checker_changes_preview` (hash da prévia muda e volta; falha hoje); pivô: o ciclo não oferece opção sem efeito. |
| Medição | Não se aplica: sem caminho quente novo. |
| Aceite | ☐ Testes passam. ☐ O arquivo do objeto não muda ao ligar o xadrez. ☐ Na tela: os três. |
| Riscos | Xadrez vazar para a vista Scene. |
| Como reverter | Um commit por item. |
| Leis | 7, 39, 112. |

### Etapa 3 — Hide, Unhide, Isolate

| Campo | Conteúdo |
|---|---|
| Objetivo | `H` esconde a seleção, `Alt+H` mostra tudo, `Shift+H` isola. |
| Por que agora | Os três comandos existem sem código (processo 002, F1). |
| Arquivos | Novo: `apps/editor/mesh_hidden.hpp` (máscara por face). Muda: `editor_view_mesh.cpp` (overlay e clique), `mesh_edit_session.hpp` (limpar ao trocar de topologia ou de objeto), tabela de atalhos. |
| Passos | 1. Testes falhando.<br>2. Máscara por face; vértice e aresta escondem se todas as faces deles escondem.<br>3. Overlay, clique e caixa ignoram o escondido.<br>4. Operações só agem no que se vê.<br>5. A máscara não vai para o arquivo. |
| Testes | `mesh_hide_removes_from_pick`; `mesh_unhide_restores_all`; `mesh_isolate_keeps_only_selection`; `mesh_save_keeps_hidden_faces` (nada se perde no OBJ). |
| Medição | Não se aplica. |
| Aceite | ☐ Testes passam. ☐ Salvar e reabrir traz a malha inteira. ☐ Na tela: os três atalhos nos três modos. |
| Riscos | Operação apagar geometria escondida. O teste de salvar cobre. |
| Como reverter | Um commit. |
| Leis | 39, 47, 114. |

### Etapa 4 — Desfazer Apply Transform

| Campo | Conteúdo |
|---|---|
| Objetivo | Um `Ctrl+Z` devolve a malha **e** posição, rotação e escala de antes. |
| Por que agora | Processo 002, F4: o objeto fica deformado duas vezes ou perde a transformação. |
| Arquivos | `editor_view_mesh.cpp` (`kActApplyTransform`), histórico da malha em `mesh_edit_session.hpp` (`meshRing`), desfazer da cena (`undoStack`). |
| Passos | 1. Teste falhando.<br>2. O passo do histórico guarda o `Transform` anterior, só nesta operação.<br>3. Desfazer e refazer aplicam os dois juntos.<br>4. Conferir que o `undoStack` da cena não cria um segundo passo para a mesma ação. |
| Testes | `mesh_apply_transform_undo_restores_object` (falha hoje): aplicar, desfazer, refazer; conferir vértices e `Transform` nos três momentos, e depois de salvar e reabrir. |
| Medição | Não se aplica. |
| Aceite | ☐ Teste passa. ☐ Na tela: um só `Ctrl+Z`, objeto igual ao de antes. |
| Riscos | Dois históricos (malha e cena) fora de ordem. |
| Como reverter | Um commit. |
| Leis | 47, 56, 128. |

### Etapa 5 — Prévia de modificadores

| Campo | Conteúdo |
|---|---|
| Objetivo | Ver Mirror, Decimate e Triangulate antes de clicar em Apply. |
| Por que agora | Processo 002, F3. |
| Arquivos | `mesh_edit_session.hpp` (`meshModifiersApply`, `polyShowMesh` com `preview`), `mesh_editor_panel.hpp` (só um interruptor). |
| Passos | 1. Testes falhando.<br>2. Ao mudar a pilha, aplicar numa cópia e mostrar como prévia.<br>3. Recalcular só quando a pilha ou a malha mudar, nunca por quadro.<br>4. Fechar, trocar de objeto ou salvar descarta a prévia.<br>5. Operação de edição com prévia ligada: desligar a prévia antes. |
| Testes | `mesh_modifier_preview_does_not_write` (malha e arquivo iguais); `mesh_modifier_preview_matches_apply` (mesmo `hash()`). |
| Medição | Tempo de um recálculo com Mirror em 9 mil e 40 mil triângulos. Antes: não há prévia. Meta: abaixo de 100 ms em 40 mil (proposta). |
| Aceite | ☐ Testes passam. ☐ Na tela: ligar, mudar eixo, desligar. |
| Riscos | Salvar a prévia por engano. O primeiro teste cobre. |
| Como reverter | Interruptor desligado por padrão. |
| Leis | 47, 74, 112. |

### Etapa 6 — Arrasto em malha densa

| Campo | Conteúdo |
|---|---|
| Objetivo | Arrastar pontos sem engasgo em 9 mil triângulos e usável em 40 mil. |
| Por que agora | Medido fora do editor, só CPU: cerca de 13 ms por quadro com 9 mil e 52 ms com 40 mil (processo 002, F5). O overlay desliga acima de 20 mil elementos. |
| Arquivos | `mesh_edit_session.hpp` (`polyShowMesh`), `editor_view_mesh.cpp` (topologia e overlay). |
| Passos | 1. Medir **dentro do editor** por zona: topologia, `toMesh`, envio, overlay.<br>2. Em mover, girar e escalar, a topologia não muda: calcular uma vez no começo do arrasto.<br>3. Atualizar só posições e normais dos pontos mexidos.<br>4. Medir de novo. Só então pensar em Bevel/Loop Cut, que mudam a topologia. |
| Testes | `mesh_drag_reuses_topology`: contador de montagem da topologia sobe 1 por arrasto, não 1 por quadro (falha hoje). `mesh_drag_result_unchanged`: `hash()` final igual ao atual. |
| Medição | Esfera de 9 mil e de 40 mil triângulos. Meta (proposta): quadro abaixo de 16,7 ms com 9 mil e 33 ms com 40 mil. |
| Aceite | ☐ Testes passam. ☐ Números antes e depois escritos. ☐ Na tela: arrasto, soltar, `Ctrl+Z`. |
| Riscos | Normais erradas durante o arrasto. |
| Como reverter | Um commit. |
| Leis | 13, 47, 74. |

### Etapa 7 — Exportar sem travar

| Campo | Conteúdo |
|---|---|
| Objetivo | A janela responde durante a exportação, mostra o andamento e permite cancelar. |
| Por que agora | `runExport` chama `exportGame` na thread da interface. A compressão leva cerca de 5,4 s por imagem 4096×4096 (CHANGELOG). |
| Arquivos | Produz: `export.hpp` (`exportGame`) e `texture_cache.hpp` (`package`, já recebe um sinal de parada interno). Consome: `export_panel.hpp`. Novo: `apps/editor/export_job.hpp`. |
| Passos | 1. Testes falhando.<br>2. Salvar cena e projeto na thread principal, como hoje.<br>3. Rodar a cópia e a compressão em outra thread, sem tocar no `Editor`; não usar o pool do quadro (como o `Compressor`).<br>4. Barra de andamento e botão Cancelar em SpriteUI.<br>5. Cancelado ou com erro: não deixar pasta com `export.json`.<br>6. Recusar segunda exportação ao mesmo tempo; ao fechar o editor, cancelar e esperar. |
| Testes | `export_job_returns_at_once`; `export_job_cancel_leaves_no_package`; `export_job_output_equals_sync` (mesmos arquivos). |
| Medição | Projeto com texturas sem cache. Antes: maior quadro = a exportação inteira (medir). Meta: nenhum quadro acima de 100 ms. |
| Aceite | ☐ Testes passam. ☐ Na tela: mover janela e cancelar durante a exportação; jogo exportado abre. |
| Riscos | Editar arquivo do projeto durante a cópia. Avisar na janela. |
| Como reverter | Um commit; volta a chamada direta. |
| Leis | 65, 93, 112, 136. |

### Etapa 8 — Jogo exportado sem compilador

| Campo | Conteúdo |
|---|---|
| Objetivo | Jogo com scripts roda num Windows sem Visual Studio. |
| Por que agora | A DLL é compilada na hora, no cache temporário (`ToolEngine_CppScripts`). O pacote não leva a DLL nem os cabeçalhos da engine. |
| Arquivos | Produz: `export.hpp` (compila e copia para `Data/ScriptCache`). Consome: `script_host.hpp` (`compileCppToDll` olha primeiro essa pasta). |
| Passos | 1. Testes falhando.<br>2. No export, compilar cada `.tool.cpp` e copiar `script_<hash>.dll`.<br>3. Erro de compilação para a exportação, com o nome do script.<br>4. No jogador, usar a DLL do pacote; sem ela, `TOOL-xxx` claro.<br>5. A DLL criada com `/LD` usa o runtime estático (`/MT`) por padrão, segundo a [documentação da Microsoft](https://learn.microsoft.com/en-us/cpp/build/reference/md-mt-ld-use-run-time-library). Conferir as dependências da DLL gerada. |
| Testes | `export_includes_script_dll`; `player_uses_packaged_dll_without_compiler` (busca do compilador desligada no teste); `export_fails_on_script_error`. |
| Medição | Tempo de exportar com 0 e 10 scripts. Antes: medir. Meta: registrar. |
| Aceite | ☐ Testes passam. ☐ Script roda num PC ou máquina virtual sem Visual Studio (**precisa do usuário**). |
| Riscos | A chave da DLL mudar entre editor e jogador. Linux fica fora: hoje o código só compila no Windows. |
| Como reverter | Um commit; o jogo volta a compilar na hora. |
| Leis | 37, 47, 136. |

### Etapa 9 — Textura consertada volta sozinha

| Campo | Conteúdo |
|---|---|
| Objetivo | Arrumar o arquivo fora do editor basta. |
| Por que agora | CHANGELOG: o vigia de arquivos ainda não recarrega a textura que falhou. |
| Arquivos | Produz: `project.hpp` (`failedTex_`; 1.110 linhas, limite 1.200). Consome: quem lê `assetsRevision()` e o foco da janela (`main.cpp`, não pode crescer). |
| Passos | 1. Teste falhando.<br>2. Guardar data e tamanho do arquivo quando falha.<br>3. Quando a revisão dos assets subir, chamar `reloadTexture` só para os que mudaram. |
| Testes | `texture_fixed_on_disk_reloads` (`tests/test_model_textures.cpp`): falha, consertar, subir a revisão, conferir. Arquivo ainda ruim: não repete o erro a cada quadro. |
| Medição | Não se aplica: só olha arquivos que falharam. |
| Aceite | ☐ Teste passa. ☐ Na tela: consertar um PNG com o editor aberto. |
| Riscos | Ler arquivo pela metade: a próxima mudança tenta de novo. |
| Como reverter | Um commit. |
| Leis | 47, 136. |

### Etapa 10 — Decal

| Campo | Conteúdo |
|---|---|
| Objetivo | Um objeto decal projeta uma imagem numa caixa e acompanha a forma da malha. |
| Por que agora | Pedido do usuário de 18/12. Não há `DecalComp`. |
| Arquivos | Novos: `decal_comp.hpp` (dados, salvar, Inspector) e `decal_pass.hpp`. Muda: coleta da cena (como `LightComp`), `pbr.hlsl` e o GLSL gerado, `components.hpp` (só o gancho, sem crescer). |
| Passos | 1. Plano curto do shader: limite de 8 buffers dinâmicos no Vulkan já está cheio em `pbr_object`, então usar buffer não dinâmico.<br>2. Componente e salvar/reabrir.<br>3. Passar até N decals à GPU (N pequeno, com aviso no excesso).<br>4. Projeção em caixa no `PSMain`, antes da luz. Primeiro D3D12 e Vulkan.<br>5. OpenGL e CPU: paridade ou aviso de "não suportado".<br>6. Gizmo da caixa e ajuda. |
| Testes | `decal_saves_and_reloads`; `decal_changes_only_inside_box` (imagem); `check_bindings.py` passa; cena sem decal com imagem idêntica à atual. |
| Medição | Bistro, Vulkan 4,47 a 4,54 ms e D3D12 4,02 a 4,05 ms (processo 001). Meta: sem decal, sem mudança; com 8 decals, menos de 0,3 ms (proposta). |
| Aceite | ☐ Testes passam. ☐ Na tela: decal numa esfera e numa parede, movendo o objeto. |
| Riscos | Binding novo quebrar o Vulkan AMD ou o OpenGL. Decal manchar objeto atrás. |
| Como reverter | Sem decals na cena, o shader não muda o resultado. Um commit por passo. |
| Leis | 7, 13, 47, 48, 74. |

---

### Etapa 11 — Jogo Pong

| Campo | Conteúdo |
|---|---|
| Objetivo | Um Pong completo, jogável do menu ao fim da partida, feito só com o que a engine oferece a quem a usa. |
| Por que agora | Pedido do usuário em 23/12: fazer o Pong **quando a engine estiver estável o suficiente, sem bugs e instabilidades**. |
| Quando começa | As quatro condições juntas:<br>1. Dois builds seguidos com testes completos e nenhuma falha.<br>2. Conferência na tela (T1 do plano 14) sem defeito aberto que impeça criar cena, selecionar, escrever script, dar Play, salvar e reabrir.<br>3. 30 minutos de Play sem fechar sozinho e sem a memória crescer.<br>4. Exportar abre um jogo que roda. |
| Arquivos | Projeto novo, fora dos projetos do usuário. Nenhum arquivo da engine muda: o que faltar vira defeito ou etapa própria. |
| Passos | 1. Cena com campo, duas raquetes, bola, câmera e placar.<br>2. Script da raquete: W/S e setas, sem sair do campo.<br>3. Script da bola: rebate nas paredes e nas raquetes; o ângulo depende do ponto do toque; acelera a cada toque.<br>4. Placar até 11, som de toque e de ponto.<br>5. Menu com um ou dois jogadores, pausa e tela de fim.<br>6. Adversário do computador com erro proposital, para poder perder.<br>7. Exportar e jogar fora do editor.<br>8. Escrever o tutorial na ajuda, com os passos reais. |
| Testes | Autoteste que roda a partida sem janela: a bola não atravessa a raquete na velocidade máxima, o placar sobe uma vez por ponto e a partida acaba em 11. |
| Medição | FPS e pior quadro no Play, em Vulkan e D3D12. |
| Aceite | ☐ Uma partida inteira no editor e outra no jogo exportado. ☐ Alguém segue o tutorial do zero e chega ao mesmo jogo. |
| Riscos | A física desfaz o movimento que um script dá a um corpo dinâmico (plano 04, etapa 1). O Pong não depende disso: raquetes e bola andam por script. |
| Como reverter | Apagar a pasta do projeto. |
| Leis | 7, 47, 55. |

### Etapa 12 — Cadeado vale para os filhos (P)

**Pronto em 24/12/2026:** testado e visto na tela (Vulkan, tema escuro). `lock_state.hpp` responde sozinho para Hierarchy, Scene, Inspector, Mesh Editor e Console. Trancado também não entra nem sai de um pai trancado. Scripts continuam podendo mudar o objeto.

| Campo | Conteúdo |
|---|---|
| Objetivo | Trancar um objeto tranca tudo que está dentro dele. |
| Por que agora | Pedido do João em 24/12. Hoje `ToggleLocked` põe `Locked` só no objeto (`editor_workspace_hierarchy.cpp`); a Scene e o Inspector fazem o mesmo. |
| Decisão | O filho **herda**: está trancado se ele ou qualquer pai tiver o cadeado. Copiar o cadeado para cada filho perderia o estado de quem já estava trancado antes. |
| Arquivos | Novo: `lock_state.hpp` com uma pergunta só, `isLocked`. Passam a usá-la: Hierarchy, Scene, Inspector, Mesh Editor e console. |
| Passos | 1. Listar todo lugar que lê `Locked`. 2. Trocar pela pergunta única. 3. Filho herdado mostra o cadeado apagado, com a dica "trancado pelo pai". |
| Testes | Trancar o pai: neto não move, não apaga, não muda de pai; destrancar o pai devolve cada filho ao estado próprio. Falha hoje. |
| Medição | Hierarquia com 10 mil objetos: a pergunta sobe a árvore; comparar o tempo do painel antes e depois. |
| Aceite | ☐ Na tela, com três níveis. ☐ Salvar e reabrir mantém. |
| Riscos | Clicar na Scene num filho trancado: hoje um objeto trancado pode ser selecionado; isso não muda. |
| Como reverter | A pergunta única volta a olhar só o próprio objeto. |

### Etapa 13 — Destaque do objeto selecionado: achar e desligar (P)

**Pronto em 24/12/2026:** testado e visto na tela (Vulkan, tema escuro). Botão "Selection" na barra da Scene e lista em Settings: Outline, Box e Nothing. O clareamento de 25% saiu (BUG-016). **Diferente do plano:** o contorno é calculado na CPU, a partir dos triângulos (`silhouette.hpp`), com cache; não usa a profundidade. Limites: ele aparece através de paredes, com a mesma força; acima de 60 mil triângulos a Scene mostra a caixa. O custo no Bistro não foi medido.

| Campo | Conteúdo |
|---|---|
| Objetivo | Escolher como o objeto selecionado aparece, na própria janela Scene. |
| Por que agora | Pedido do João em 24/12. **A opção existe**, mas longe: Settings > "Mostrar contorno de seleção no objeto" (`showSelectionOutline`). Ele não a encontrou, então ela está no lugar errado. Além disso, a caixa é a do volume, não a forma do objeto, e a cor do objeto clareia 25% mesmo com a opção desligada. |
| Decisão | Botão na barra da Scene com três modos: **contorno na forma do objeto**, **caixa** e **nada**. O padrão passa a ser o contorno, que era o pedido original. |
| Arquivos | `scene_view_panel.*`, `view_overlays.hpp` (`buildSelection`), `editor_persistence.hpp`, `renderScene` (o clareamento), Settings e traduções. |
| Passos | 1. Um modo só, lido pelos três desenhos. 2. Botão na barra. 3. Contorno pela silhueta, reusando a profundidade do objeto; se custar mais que 0,2 ms, ficha própria no plano 03. 4. Configuração antiga desligada vira "nada". |
| Testes | Modo "nada": nenhum pixel muda ao selecionar. Falha hoje por causa do clareamento. |
| Medição | Tempo de GPU com e sem contorno, no Bistro. |
| Aceite | ☐ Os três modos na tela, com objeto importado, sprite e grupo. |
| Riscos | Objeto fino ou atrás de parede: decidir se o contorno atravessa a parede (proposta: sim, mais fraco). |
| Como reverter | O modo caixa continua sendo o desenho atual. |

### Etapa 14 — Ícone da Hierarchy recolhe e marca (P)

**Pronto em 24/12/2026:** testado e visto na tela (Vulkan, tema escuro). Os presos ficam em `hierarchy_pins.json`, na pasta do projeto, separados por cena. Um arquivo que não dá para ler não é sobrescrito.

| Campo | Conteúdo |
|---|---|
| Objetivo | Clicar no ícone geométrico recolhe o objeto e o deixa marcado em amarelo. |
| Por que agora | Pedido do João em 24/12. O recolher já existe pela seta (`collapsed_`); o ícone hoje não responde ao clique. |
| Comportamento | Clique no ícone: recolhe e **impede de expandir**; nome amarelo e ícone com borda amarela. Outro clique solta. Seta, teclado e "revelar o selecionado" não abrem um item preso. |
| Arquivos | `hierarchy_model.hpp` (conjunto de presos), `hierarchy_panel.cpp` (área do clique, cor e borda). |
| Testes | Preso não abre pela seta nem ao selecionar um filho na Scene; soltar devolve o estado de antes. |
| Aceite | ☐ Tema claro e escuro: o amarelo tem de ser legível nos dois. ☐ O estado é guardado com o projeto, não na cena. |
| Riscos | Selecionar na Scene um filho escondido: o pai preso ganha um sinal de "o selecionado está aqui dentro". |
| Como reverter | Tirar a área de clique. |

### Etapa 15 — Busca e filtro na Hierarchy (M)

**Pronto em 24/12/2026:** testado e visto na tela (Vulkan, tema escuro). Áudio ganhou o losango (`diamond`) e partículas, três pontos (`dots`). Medido com 10 mil objetos: de 40 a 60 ms por tecla para 0,7 a 2,9 ms, depois de corrigir a montagem da árvore na SpriteUI (`TreeControl::Assign`). O `obj.find` do Console ainda não usa o filtro.

| Campo | Conteúdo |
|---|---|
| Objetivo | Achar objetos escrevendo o nome ou a forma do ícone. |
| Por que agora | Pedido do João em 24/12. Hoje só o menu "+ Create" tem busca. |
| Regras | Texto comum: nome contém, sem diferenciar maiúsculas. Palavras de forma, em português e inglês, seguem os ícones de hoje: `circle` = objetos, `tri` = luzes, `quad` = Canvas, `ring` = câmeras. Também valem os tipos: `light`, `camera`, `audio`, `particle`, `canvas`, `mesh`, `script`. Juntar com espaço: `tri bar` = luzes com "bar" no nome. Entre aspas é sempre nome: `"tri"`. `help` escreve as regras no Console. |
| Atenção | Áudio e partícula usam hoje o **mesmo círculo** dos objetos, só com outra cor. `circle` traria os três. Proposta: dar ícone próprio a áudio e partícula antes do filtro. |
| Arquivos | Novo: `hierarchy_filter.hpp` (lê o texto e responde sim ou não, sem interface). Muda: `hierarchy_model.hpp`, `hierarchy_panel.cpp`, Console, ajuda e traduções. O console pode reusar o filtro em `obj.find`. |
| Passos | 1. Leitor do texto com testes. 2. Campo no topo, com X e Esc. 3. Pais do resultado aparecem apagados, para mostrar onde ele está. 4. `help`. |
| Testes | Cada regra; aspas; nada encontrado; limpar devolve a árvore igual, inclusive presos e recolhidos. |
| Medição | Digitar com 10 mil objetos: até 4 ms por tecla. |
| Aceite | ☐ Na tela, no Bistro. ☐ Selecionar um resultado e limpar mantém a seleção visível. |
| Riscos | Objeto chamado "help" ou "tri": aspas resolvem, e a ajuda diz isso. |
| Como reverter | Esconder o campo. |

### Etapa 16 — Alt: toque entra no modo livre, segurar olha em volta (P)

**Pronto em 24/12/2026:** testado e visto na tela (Vulkan, tema escuro). A decisão fica em `alt_gesture.hpp`, com teste para toque, segurar e perda de foco.

| Campo | Conteúdo |
|---|---|
| Objetivo | Segurar Alt gira a visão como em jogo de primeira pessoa e soltar volta ao normal. Tocar e soltar continua ligando o modo livre. |
| Por que agora | Pedido do João em 24/12. Hoje o modo livre liga **ao apertar** (`editor_view_scene.cpp`, `sceneKeysAndNavigation`), então não dá para distinguir os dois gestos. |
| Comportamento | Ao apertar, a visão já responde ao mouse. Ao soltar: menos de 0,2 s e mouse quase parado = toque, liga o modo livre; senão, volta. "Volta ao normal" quer dizer que o mouse é devolvido e a câmera **fica onde está**. WASD também move enquanto segura. |
| Arquivos | Novo: `alt_gesture.hpp` (decide toque ou segurar, sem interface). Muda: `editor_view_scene.cpp`, `main.cpp` (captura do mouse), ajuda. |
| Testes | Toque; segurar com e sem mouse; Alt+Tab no meio; soltar fora da janela; Alt+clique do Mesh Editor continua igual. |
| Aceite | ☐ Na tela, com mouse real, nas duas formas. |
| Riscos | Perder o "soltar" ao trocar de janela deixaria o mouse preso: a perda de foco encerra o gesto. |
| Como reverter | Voltar a ligar ao apertar. |

## 7. A medir (sem etapa até haver prova)

| Item | Como conferir |
|---|---|
| Wireframe no modo Vértice e Face (só engrossa linhas no modo Aresta) | Etapa 1 |
| Picos na primeira miniatura de material | Profiler |
| Tema claro, docking e scrollbars | Olhar na tela |
| Modelos importados reais no Mesh Editor | Abrir um FBX e um glTF |

## 8. Ideias guardadas

| Ideia | Quando voltar |
|---|---|
| Prefabs e variantes (`Assets/Prefabs`, reusando `saveEntity`/`loadEntity`) | D3. O lote 4 do plano 11 só expõe comandos |
| **Pedido do usuário:** fontes do projeto; escala e texto de UI por script; layout automático; texto rico; localização no jogo | Com um jogo de exemplo |
| Color Picker com alfa em todos os campos; paleta no projeto | Se o usuário notar falta |
| Fechar o modo 2D; Tool `Move` em XY; segundo Pong, em 3D | Depois da etapa 11 |
| Knife, Bisect, Bridge, Spin; Subdivision, Solidify, Array; UV unwrap e pintura | Depois das etapas 1 a 6 |
| Snap por superfície; edição em lote; Level Maker; terreno; streaming; LOD na importação | Depois de prefabs |
| GUID e `.meta` para assets; opções de importação por textura | Quando renomear quebrar um projeto |
| Mapas de rugosidade/metálico/emissão nos Shader Nodes; grafo animado | Com o plano 03 |
| Partículas avançadas e VFX Graph | Sem prova |
| Áudio: HRTF, oclusão, Doppler, reverb no editor (a biblioteca já tem) | Depois de o usuário ouvir o som novo |
| Depurador de scripts; hot reload no Linux; acessibilidade; plugins; Web/Mobile | Sem prova |
| Navmesh e IA | Sem prova |
| IA local: denoiser (portão: ≤ 1 ms em 1080p e sem rastro), mapas PBR, imagem para 3D, autocompletar | Depois da base (plano 14, bloco H) |

## 9. Decisões do usuário

| # | Pergunta | Recomendação | Consequência |
|---|---|---|---|
| D1 | Hide/Isolate valem só na edição ou também na cena? | Só na edição. | Na cena, seria preciso salvar a máscara. |
| D2 | Cursor 3D: tirar ou construir? | Tirar por enquanto. | Construir é mais uma etapa P/M. |
| D3 | Prefabs entram na fila? | Sim, depois da etapa 8. | Vira uma etapa G. Sem isso, o MCP de prefabs não anda. |
| D4 | Exemplo Pong como prova do fluxo de jogo? | **Decidido em 23/12: sim, quando a engine estiver estável** (etapa 11). | Mostra o que falta na UI e nos scripts com prova real. |
