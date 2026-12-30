# Processo 104: fechar os bugs abertos (30/12/2026)

Pedido do João: hoje, todos os bugs corrigidos e os pontos críticos dos agentes revisados. Quem coordena planeja, confere e testa; o Gemini programa. Se a cota dele acabar, entram subagentes Sonnet. Commit-base: `318292f` mais as mudanças ainda não commitadas da manhã.

## 1. Provas colhidas antes de mexer

Executável das 01:05, RX 6500 XT, cópia de `samples/Plataforma2D`, cena "Fase 1", interface na GPU. Uma execução por linha, então o número é indicação, não média.

| API e memória dinâmica | RAM em uso (working set) |
|---|---:|
| Vulkan, 64 MB (padrão atual) | 357 MB |
| Vulkan, 32 MB | 327 MB |
| Vulkan, 8 MB | 303 MB |
| D3D12 | 259 MB |

| Achado | Prova |
|---|---|
| **A correção do BUG-386 não tem efeito.** O padrão virou 32 em `rhi.hpp:424`, mas `CMakeLists.txt:33` e `:56` definem 64 para todos os alvos, e o cache de `out/` e de `build/editor-gpu` também guarda 64 | leitura e `CMakeCache.txt` |
| A memória dinâmica sozinha não leva à meta de 280 MB: com 8 MB ainda são 303 | tabela acima |
| Ajustes feitos no Play pelo Configuration Canvas ficam na cena e no projeto depois do Stop: `stopPlay` restaura os objetos, mas não `sceneInfo.render` nem `projSettings` | `config_canvas_runtime.hpp` (`handleEvent`), `editor_play_lifecycle.cpp` (`stopPlay`) |
| `stateMap()` guarda o retrato por ponteiro do editor e nunca esquece: o Reset de um Play posterior, ou de outra cena, volta para valores antigos | `config_canvas_runtime.hpp` (`stateFor`) |
| Objeto cujo nome começa com `#` ou `id:` (ex.: `#boss`) deixou de ser achado pelo Narrative: sem número válido, a busca devolve vazio em vez de tentar o nome | `scene_logic.cpp` (`resolveNarrativeTarget`) |
| `scene_determinism_same_frame` testa o renderizador de CPU, não a GPU; ele não prova nada sobre o BUG-384 | `tests/test_render.cpp:781` |

## 2. Lotes (um escritor por arquivo)

| Lote | O que fecha | Arquivos que pode editar |
|---|---|---|
| L1 | BUG-385, 386, 387 | `CMakeLists.txt` da raiz, `engine/rhi*`, `engine/render/src/gpu_renderer_init.cpp`, `apps/editor/editor_main_*.hpp`, `apps/editor/splash_state.hpp` |
| L2 | Os três defeitos novos da seção 1 (Configuration Canvas e Narrative) | `apps/editor/config_canvas_runtime.hpp`, `editor_play_lifecycle.cpp`, `scene_logic.cpp`, `tests/test_config_canvas.cpp`, `tests/test_narrative_manager_runtime.cpp` |
| L3 | BUG-384 | `engine/render/include/tool/render/gpu_renderer.hpp`, `gpu_renderer_passes_aux.cpp`, `volumetric_pass.cpp`, `editor_state_view.cpp`, `editor_render_scene.cpp`, um teste novo |
| L4 | Só leitura: suspeitas SUS-001 a 012, dívidas do Quadro do Seeker, planos e processos abertos | nenhum |

## 3. Aceite

1. Cada correção tem um teste que falha sem ela. Onde só a tela ou a medição provam, o documento diz isso.
2. BUG-386: medir de novo com o padrão da build e rodar uma cena pesada sem "Space in dynamic heap is exhausted". Meta: menos de 280 MB. Se não chegar, o bug continua aberto com o número real.
3. BUG-385: p99 menor que 6 ms no Vulkan. O `Flush()` depois do `Present` não sai (TOOL-E150).
4. BUG-387: segundo quadro da abertura em menos de 250 ms.
5. BUG-384: 20 execuções iguais, byte a byte.
6. Uma build, depois `ctest` de CPU, GPU, autoteste e verificadores sem falha.

## 4. Segunda rodada (30/12)

A primeira rodada entregou o código de L1, L2, L3 e da CI. A cota do Gemini acabou às 08:49, antes de R1 a R5 editarem algo. R1 e R2 foram cancelados, porque o L1 já cobre os dois; R3, R4 e R5 passaram para subagentes Sonnet, esforço médio. A auditoria L4 achou defeitos novos. Coluna "Confirmado": quem coordena abriu o código e viu o defeito.

| Lote | O que fecha | Confirmado |
|---|---|---|
| L5 (código pronto) | CI vermelha desde 28/12, pelo menos: o editor não compila com `TOOL_WITH_DILIGENT=OFF`, e `tool_tests` cai com `0xc0000409` no GitHub. Causa provável da queda: exceção de `directory_iterator` em `test_narrative.cpp`, ainda não reproduzida aqui | Sim, no registro da CI |
| L1 (código pronto) | BUG-386: padrão de 32 MB numa fonte só, páginas e pools menores no Vulkan. Risco declarado pelo próprio lote: pode parar em 295 a 315 MB | Causa do padrão sim; ganho só medindo |
| L1 (código pronto) | BUG-385: um envio e um `FinishFrame` a menos por quadro, e 4 imagens na swapchain, como no D3D12 | Repetição confirmada em `SwapChainVkImpl.cpp:704` e `:740`; efeito no p99 só medindo |
| L1 (código pronto) | BUG-387: o controle de jogo só é iniciado ao entrar no Play ou abrir o Input Map, e o logo é lido em paralelo | Só medindo |
| R4 | Regressão do L1 achada na conferência: os scripts deixaram de compilar em segundo plano ao abrir o projeto | Sim |
| R3 | BUG-384: lotes de desenho ordenados por endereço de memória, que muda a cada execução. Candidata a causa, não provada: em 6 execuções no Vulkan a cena saiu igual | Ordenação sim; ligação com o pixel não |
| R3 | `EffectBox` só com névoa não faz nada | Sim |
| R3 | Bloom desligaria com RT de tela inteira e SSR desligado | **Refutado:** `Full` só é saída quando outro passe escreve depois (`screen_plan.hpp:44-62`) |
| R3 (código pronto) | Achado no caminho: ao ordenar transparentes, a lista de perfis de SSS ficava na ordem velha | Sim |
| R5 | A cor da névoa da `EffectBox` não é salva nem aparece no Inspector | Sim |
| R3 | Partículas não aparecem no espelho (SUS-004) | Sim; fica só o plano: exige recortar o que está atrás do espelho, reordenar a fumaça e conferir na tela |
| R4 | O retrato do Play ignora entidades dormentes: as que já dormiam somem no Stop, e as que dormiram durante o Play sobram na cena | Sim |
| R4 | Corpos 2D parados não aproveitariam a guarda de repouso | Não: provar antes de corrigir |
| R5 | `ProjectilePool` reaproveita um projétil ativo sem invalidar o identificador antigo | Sim |
| R5 | Ponteiros de mods durante a chamada (SUS-010), texto por cima do Canvas seguinte (SUS-012), cor A da luz sem efeito (SUS-009) | Código lido; efeito não visto na tela |

**R5 pronto (30/12), por leitura do diff e teste à parte:** projéteis, mods, texto entre Canvas e cor da névoa têm teste que falha com o código antigo e passa com o novo. A cor A do sol saiu das Settings e do Inspector; a verificação dela roda só no autoteste. Falta ver na tela: destaque translúcido desenhado depois de um texto agora fica por cima dele. Fora do lote: o alfa das cores do ciclo do sol, no mesmo Inspector, também parece sem efeito.

**Falha de processo, registrada:** os lotes foram programados antes da sentença do Juiz, e R3 a R5 por subagentes genéricos. O João pediu os agentes dele. O Juiz julga cada lote antes da build; o Seeker audita depois.

### Primeira sentença do Juiz (30/12): L1, L2 e L5 REPROVADOS

Quem coordena conferiu cada acusação no código.

| Acusação | Conferência |
|---|---|
| Ajuste do Canvas no Play vai ao arquivo do projeto se um controle de Settings gravar antes do Stop | **Procede.** Conserto com o agente do R4 |
| Faltam testes para 385, 386 e 387; avisos calados em `readEnvU32` e no logo; laço de pastas e pasta temporária dos testes da CI | **Procede.** Conserto com um subagente Haiku |
| Falta medir, compilar e reproduzir a queda da CI | **Procede.** Só fecha depois da build |
| O número de descritores de ray tracing subiria de 0 para 16 | **Não procede.** O padrão é 256 e 64 (`GraphicsTypes.h:3924` e `:3936`), não 0 |
| `LoopGap` contado duas vezes | **Não procede.** São dois trechos seguidos |
| `startNewScene` poderia rodar com o Play ativo | **Não procede pelo caminho de cena nova:** `newScene` chama `stopPlay` antes |
| Ações `setPos`, `getParam` e o evento Save seriam recurso novo sem plano | **Não procede.** São a etapa 2 do PN-20, entregue pelo João de manhã; o lote só corrigiu defeitos nelas |

**R4 pronto (30/12), por leitura do diff; nenhum teste rodou ainda:** Play e Stop preservam objetos dormentes; ajuste do Canvas no Play não vai mais ao disco; scripts voltam a compilar ao abrir o projeto; o mapa estático do Canvas saiu. O lote também tirou um erro de compilação do L2 (`Project::open` não existe) que teria derrubado a build.

**Defeito novo, perda de dados:** com o streaming por região ligado, `saveAllEntities` pula as dormentes. Salvar a cena apagava do arquivo os objetos longe da câmera; desfazer, trocar de cena e renomear arquivo tinham o mesmo defeito. Conserto no lote R6 (Haiku).

**Limites anotados, não corrigidos:** a fila de compilação guarda um script; com três ou mais diferentes, os do meio esperam o primeiro Play. Se a janela Settings e depois o Canvas mudam o mesmo campo no mesmo Play, vale o valor de antes do Play.

### Segunda sentença do Juiz (30/12): R3, R5, L1 e L5 REPROVADOS por falta de prova

Nenhum defeito de código provado. Faltavam testes e havia duas funções acima de 80 linhas.

| Cobrança | Decisão de quem coordena |
|---|---|
| Teste da chave de ordem por malha, do relógio fixo da névoa e do aviso `TOOL-W207`; dividir `selfTestSettingsLayout` e o `main` de `test_script_vars.cpp` | **Acatada e feita.** Os três testes falharam com cópia alterada fora do projeto e passaram com o código real. As duas funções foram divididas sem perder verificação |
| Teste do aviso do logo, do laço de pastas em `test_narrative.cpp` e da pasta temporária em `test_audio.cpp` | **Declarado, sem teste.** O primeiro é uma linha de aviso; os outros dois são auxiliares dos próprios testes |
| Os lotes fecham sem a CI? | Não. A queda da CI só fecha com uma execução verde no GitHub, depois do commit do João |
| O `Flush()` depois do `Present` ainda é preciso? | Fica. Sem ele voltava o TOOL-E150 no Vulkan; tirar exige prova própria |

Suspeitas para medir depois: cópia da lista de mods a cada chamada, medida extra de texto no pintor e o endereço de memória na chave de reuso de sombra (`gpu_renderer_passes_aux.cpp:108`).

### Terceira sentença do Juiz (30/12): L2, R4 e R6 REPROVADOS

| Acusação | Decisão de quem coordena |
|---|---|
| `scene.info`, comando de leitura, esvazia o pool do jogo durante o Play | **Procede.** Conserto em andamento |
| `buildSceneScripts` pula calado o script que não consegue ler | **Procede.** Vira aviso com código |
| Renomear arquivo usado por objeto dormente não tem teste | **Procede.** Teste em andamento |
| Se a Settings grava exatamente o valor que o Canvas deixou, o Stop volta ao valor antigo | **Aceito como limite.** Só ocorre se a pessoa confirma o número que já está na tela |
| No Play, a lista de uso de um arquivo pode incluir objeto que o jogo já apagou | **Aceito como limite.** Erra para o lado seguro (avisa a mais) e some no Stop |

Suspeita para depois: na física 2D, o objeto dormente ainda recebe a pose; na 3D, não.

### Ficha dos lotes (cobrada pelo Juiz na admissão)

| Lote | Leis principais | Arquivos fora do óbvio | Não verificado |
|---|---|---|---|
| L1: 385, 386, 387 | 37, 47, 74, 133 | `project_watch.hpp` e seu teste (entregues de manhã), `present_policy.hpp`, `gamepad_start_policy.hpp`, `check_engine_invariants.py`, `test_rhi_buffer_range.cpp` | p99, RAM, segundo quadro, D3D12 rodando |
| L2: Canvas e Narrative | 34, 47, 59 | `scene_logic.cpp`, `editor_scene_file.cpp`, `apps/editor/CMakeLists.txt` | Vazamento para o projeto (com o R4), tela |
| L5: CI | 37, 46, 136 | `selftest_rhi.hpp`, `selftest_*.cpp`, `tests/main.cpp` | Compilar sem Diligent; a queda na CI não foi reproduzida |
| R3: render | 47, 56, 74 | `effect_fog.hpp`, `scene_determinism_gpu_test.cpp`, `test_effect_box.cpp`, `test_instance_batch.cpp`, `test_volumetric_pass.cpp` | 20 execuções iguais na GPU, névoa na tela |
| R4: Play | 47, 59, 74 | `world.hpp` (`eachAlive`), `test_project_watch.cpp`, `test_play_body_sync.cpp` | Testes, Play na tela |
| R6: dormentes ao salvar | 47, 59 | `components.hpp` (`eachSavedEntity`), `project.hpp`, `asset_refs.cpp`, `console_asset_cmds.cpp`, `editor_play_lifecycle.cpp` | Testes; Hierarchy, contagem por tag e ocultar subárvore ainda ignoram dormentes |
| R5: bibliotecas e Settings | 47, 56 | `test_mod.cpp`, `test_projectile_pool.cpp`, `test_canvas_text_place.cpp`, `test_script_vars.cpp`, `scene_file_reference.txt` | Inspector, Settings e texto na tela |

`selftest_scripts.hpp` pertence à manhã. O código novo dos avisos (`TOOL-W207` e logo) não tem teste próprio: depende de driver e de arquivo ausente.

## 5. Lista de planos e processos: corrigir e finalizar

Só entram correções e o que falta para fechar recurso já feito. Recurso novo e processo pausado ficam de fora. Base: auditoria L4, revista pelo Arch em 30/12; o que depende de medir está dito.

### Corrigir

| Ordem | Trabalho | Dono | Situação |
|---:|---|---|---|
| 1 | BUG-385, 386 e 387: chegar às metas | [088](088_VULKAN_P99_RAM_E_ABERTURA.md) | Abertos, com número novo na seção 6 |
| 2 | BUG-408: confirmar a CI verde | Este processo | Espera o commit do João |
| 3 | ASan com o editor na CI e teste de DLL separado (SK-25) | Plano 14, bloco H | Falta fazer |
| 4 | Bateria dos antigos: ASan, timers de GPU no Vulkan (SUS-011), pilhas que não dormem (SUS-007) | [089](089_MEDICOES_E_ANTIGOS_PARA_FECHAR.md) | Falta rodar |
| 5 | BUG-411: código gerado do Narrative igual ao Play do editor | [105](../finalizados/105_FLOW_NARRATIVE_CODIGO_IGUAL_AO_PLAY.md) | **Fechado em 30/12** e arquivado |
| 6 | Espera ao abrir a vista Game (SUS-002) | [Plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) | Falta medir |
| 7 | Primeiro Play espera a compilação dos scripts | Plano novo, com o Flow | Visto no código. A lista antiga citava SK-20, que é outro assunto e já foi corrigido |
| 8 | Ruído do ray tracing ao girar rápido (SUS-006) e partículas fora do espelho (SUS-004) | [Plano 08](../planos/08_PLANO_GI_LIGHTPRISM_V2.md) | Falta plano próprio |

### Finalizar o que já existe

| Ordem | Trabalho | Dono | O que falta |
|---:|---|---|---|
| 1 | Newtoon: juntas e divisão | [005](005_NEWTOON_JUNTAS_E_DIVISAO.md) | Medição de escala; ampliar o teste de determinismo (SK-17); novo julgamento |
| 2 | Mesh Editor: tela | [002](002_MESH_EDITOR_FLUXO.md) | Completar os autos e julgar. Os botões estão programados no [106](106_PAINTER_MESH_EDITOR_SELECAO_E_VISIBILIDADE.md), em build |
| 3 | SpriteUI | [006](006_SPRITEUI_SEGUNDO_JULGAMENTO.md) | Itens C1 e C2 e novo julgamento |
| 4 | Ajuda do Narrative | Flow | **Feito em 30/12**, junto com o 105 |
| 5 | Light Prism | Plano 08 | Usar o `ShadowAtlas` no renderizador (hoje são 4 faixas fixas) |

**Saíram da lista, por orientação do Arch:** `perf.feature_weight` (049, recurso novo), a divisão de ECS e pilares da Lei 4 (022 e 050, refatoração grande), texturas embutidas do glTF (o Arch aponta o 079, já concluído; não conferido no código) e o 064 (pausado).

### Esperam decisão do João

| Processo | Decisão |
|---|---|
| [035](035_FLOW_PARTICULAS.md) e [045](045_FLOW_PARTICULAS_IMAGEM_SHADER_MESH.md) | Qual dos dois sistemas de partículas fica |
| [047](047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md) | D1 e D2 do botão e do joystick virtual |
| [063](063_PAINTER_INSPECTOR_E_CONTROLES_TOUCH.md) | Duas escolhas de uso |

## 6. Resultado (30/12)

Build Release feita depois das 13:16, com todos os consertos do Seeker e os BUG-416 a 419, achados numa segunda leitura do Gemini e conferidos no código.

| Prova | Resultado |
|---|---|
| `ctest` de CPU | 191 de 191 |
| `ctest` de GPU | 19 aprovados e 1 pulado (`window_api_switch`), que passou ao rodar de novo sozinho |
| Autoteste do editor, sete partes | 1.673 checagens, 0 falhas |
| SpriteUI | 55 de 55, na build das 11:13; a biblioteca não mudou depois |
| Build sem Diligent (causa da CI) | Compila; 166 de 166, antes dos consertos do Seeker |
| Leis, invariantes, ciclos, traduções | 0 pioras, 0 erros, 0 ciclos, 0 faltas |

### Medições

Plataforma2D "Fase 1", 1280x720, interface na GPU, mediana de três execuções salvo indicação.

| Medida | Antes | Agora | Meta | Decisão |
|---|---:|---:|---:|---|
| RAM, Vulkan (D3D12: 256 MB) | 357 MB | 315 MB | < 280 | BUG-386 aberto |
| p99, Vulkan, 5 execuções alternadas | 7,8 a 11,8 ms | mediana 8,0; faixa geral de 5,2 a 12,6 | < 6 ms | BUG-385 aberto |
| Segundo quadro, `Meu Jogo2`, Vulkan | 655 ms, medido no D3D12 | 421 a 435 ms | < 250 ms | BUG-387 aberto |
| Segundo quadro, `Meu Jogo2`, D3D12 | 655 ms | 474 a 499 ms | < 250 ms | BUG-387 aberto |

- **385:** nos quadros lentos, todas as zonas de CPU crescem cerca de 2x juntas, também no D3D12. Isso não aponta para o Vulkan. Hipótese, sem prova: o plano de energia "Equilibrado" do Windows baixa a frequência do processador. Três quadros em voo deram mediana de 6,1 ms contra 8,0, mas uma execução chegou a 10. O padrão continua 2.
- **387:** no Vulkan, os maiores trechos são iluminação (177 ms), fim do quadro (114), sondas de GI (62), materiais (41) e a janela Scenes (32).
- **386:** em todas as execuções medidas não apareceu "Space in dynamic heap is exhausted". Não houve teste de carga dedicado ao heap de 32 MB.

### Revisão dos agentes

| Agente | Achado | Decisão |
|---|---|---|
| Painter | Configuration Canvas com textos fixos em inglês e abas de até 20 px | **Corrigido:** traduzido, mínimo de 24 px |
| Painter | Cor A do ciclo do sol ainda aparecia no Inspector | **Corrigido** |
| Painter | Destaque translúcido desenhado depois do texto fica por cima dele | **Mantido.** Vale a ordem de desenho; o próprio Painter não achou caso real no projeto |
| Painter | "Save" grava só os ajustes do projeto; os da cena voltam no Stop | Aceito como está; melhorar o rótulo depende de escolha do João |
| Flow | `move` ignorava valor inválido sem avisar | **Corrigido**, com teste |
| Flow | Ações sem equivalente no código gerado | BUG-411, aberto |
| Flow | Objeto chamado `#12` perde para o índice 12 | Limite aceito; entra na ajuda do Narrative |
| Arch | Itens repetidos, pausados e de recurso novo na lista | Seção 5 refeita |
| Seeker | [P0] `obj.delete` mantendo os filhos apagava os filhos dormentes | **Corrigido** (BUG-413), com teste |
| Seeker | [P1] Arquivo de script de objeto dormente podia ser apagado | **Corrigido** (BUG-414), com teste |
| Seeker | Camadas e ocultar ignoravam dormentes | **Corrigido** (BUG-415), com teste. A contagem por camada e a limpeza ao carregar não têm teste próprio |
| Seeker | Com o vigia de scripts, todo Play remontava a cena para gravar a recuperação | **Corrigido:** grava direto da cena. O ganho não foi medido |
| Seeker | Testes de `test_instance_batch`, `test_rhi_buffer_range` e da partida por controle não caem se o uso for retirado do editor | Dívida aceita |
| Seeker | `#N` no Narrative pode acertar outro objeto se o índice for reaproveitado | Suspeita, sem prova |

### BUG-384 e a prova dos objetos dormentes

- **BUG-384 fechado:** a vista `Scene` saiu igual, byte a byte, em 60 execuções do editor ("3 Carro" e `Meu Jogo2`; Vulkan 20 e 20, D3D12 10 e 10). Só mudaram números do Profiler e do rodapé. O pixel original não foi reproduzido antes do conserto; a ordem por endereço de memória é a causa provável.
- **Falha minha no teste do 413:** a primeira versão chamava `obj.delete` com a permissão `Edit`. O comando era recusado e o teste falhava pelo motivo errado. Corrigido e provado de novo com o comando antigo, num executável ligado fora do repositório.
- **Sentença do Seeker:** nota 7, INAPTO enquanto o 413 existisse. Ele não auditou de novo depois do conserto.

### Limites e o que não foi verificado

- Partículas no espelho (SUS-004) têm só a suspeita confirmada no código.
- `SetProcessInformation` e prioridade já existem em `os_perf.hpp`; não foi testado se valem durante a medição.
- O aviso do logo e `TOOL-W208` não têm teste próprio.
- Uma rotina de medição minha apagou `Projeto Final/build/diag/bug384_pass_dump.txt` e a pasta vazia. Era arquivo de diagnóstico, gerado de novo por `TOOL_DUMP_BUG384=1`.

**Como reverter:** os lotes não foram commitados; cada um está na lista de arquivos da seção 4. `TOOL_DYNAMIC_HEAP_MB=64` volta ao heap antigo sem recompilar.
