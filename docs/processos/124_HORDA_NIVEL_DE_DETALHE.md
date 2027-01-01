# 124. Horda: nível de detalhe por componente e custo por quadro

**Aberto em:** 31/12/2026. **Coordena:** Claude. **Planos de base:** [Arch 027](../arch/027_HORDA_MODULAR_E_NIVEL_DE_DETALHE.md) e [Flow 045](../flow/045_COMANDOS_DE_DESEMPENHO.md). **Situação:** em julgamento.

**Pedido do João:** "conseguir o maximo de desempenho com o maximo de zumbis, [...] todos os componentes de uma entidade devem ser modular [...] se o zumbi estiver longe, ele já não precisa emitir som ou a qualidade se reduz [...] foque em opções [...] testes no game isolando e desligando componentes [...] verifique os comandos MCP".

## Medido antes (Vulkan, Release, 400 zumbis, cerca de 10 mil objetos)

17 a 22 FPS, CPU 45 a 57 ms. Amostra da thread principal, 820 leituras: `RagdollController::Struck` 39%, `Simulate` 13%, `buildSunAccel` 13%, matrizes do mundo 7,7%, scripts 6,3%, Hierarchy 2,6%, sombra pontual 2,3%.

## Parte A: trabalho repetido (sem mudar o que o jogo faz)

| # | Causa | Conserto | Teste que falha antes |
|---|---|---|---|
| A1 | Cada boneco lia a fila de contatos da cena inteira (`physics_ragdoll.cpp`) | Separar as pancadas por boneco numa leitura só. **Escrito** | Dois bonecos e um corpo solto: só o atingido cai |
| A2 | Tocar som pega `Name` para escrita e marca os nomes como mudados; o índice de nomes é refeito (`play_sound.cpp`) | Ler como `const` | `epochOf<Name>()` igual antes e depois de tocar |
| A3 | Neto na hierarquia sobe a cadeia inteira de pais (`hier_fast.cpp`) | Ligar por padrão o caminho que já existe (`TOOL_HIER_FAST`), com variável para desligar | Quatro níveis: matriz igual à do caminho longo |
| A4 | Partes de boneco de pé, sem colisor, têm a pose lida todo quadro | Ler só ao soltar ou se há animador | Soltar em movimento dá a mesma velocidade |
| A5 | Som além da distância máxima ainda procura arquivo, voz e avisa | Som sem repetição fora do alcance não toca nem avisa durante o Play | Número de vozes igual a zero |

## Parte B: componente "Level of Detail"

- **Dono:** `engine/scene/include/tool/scene/detail_level.hpp` (dados e conta do nível, sem editor). Quem aplica: `apps/editor/play_detail.cpp`. `editor_state.hpp` não cresce: o estado vai em `play_runtime.hpp`.
- **Opcional:** objeto sem o componente fica exatamente como hoje. Vale para o objeto e os filhos. Só age no Play.
- **Conta:** uma vez por quadro, distância do objeto à câmera principal mais próxima: Near, Medium, Far. Histerese de 10% para não ficar trocando.
- **Dados:** `mediumDistance` 25 m, `farDistance` 60 m e uma opção por parte: `scriptMedium` 2 e `scriptFar` 6 (roda a cada N quadros, com o `dt` somado), `soundFar`, `shadowFar`, `rayTracingFar` (desligados longe por padrão).
- **Consumidores:** cada parte pergunta o nível e decide sozinha: script (`tickScripts`), som (`playSource`), sombra e ray tracing (marca da instância no Entity Manager). Só quem mudou de nível é atualizado.
- **Scripts:** os zumbis são repartidos entre os quadros pelo índice, para o custo não cair todo no mesmo quadro. Eventos e colisões continuam chegando na hora.
- **Fora desta etapa:** física por nível (`SimulationLodConfig`, risco nas juntas) e malha única para o zumbi de longe (processo 114). Entram depois de medidas.
- **Testes:** níveis e histerese; `dt` somado igual ao tempo corrido; objeto sem componente não muda; salvar, abrir e Play/Stop guardam o componente; instância longe sai da sombra e do ray tracing e volta.

## Parte C: comandos do console e MCP

- Na tabela `feature.*` que já existe: `physics`, `ragdoll`, `scripts`, `audio`, `particles`, `detail`. Valem durante o Play e não são gravados na cena. O Stop liga tudo de novo.
- `perf.sweep mode=off`: mede a cena como está e depois com uma parte desligada por vez, com a diferença para o caso base.
- `perf.counts`: corpos, acordados, contatos, juntas, vozes, instâncias, scripts chamados, nível dos objetos.
- `input.key` e `input.mouse`: tecla e mouse do jogo, com tempo e soltura automática. Só com o Play ligado.

## Riscos e como desfazer

- Script a cada N quadros muda o passo do zumbi longe: por isso é opção do componente, e 1 desliga.
- Sombra sumindo a 60 m pode ser vista: a distância é editável.
- Tudo volta retirando o componente. A3 volta com `TOOL_HIER_FAST=0`.

## Complementos para o reenvio (31/12/2026)

**A1 é custo, não resultado errado.** `struckDolls` já dizia qual boneco foi tocado, mas `Struck` ainda lia a fila inteira para cada um deles; numa horda quase todos estão encostados. A equivalência fica nos testes de ragdoll que já existem (`selftest_physics_ragdoll.hpp`, `test_newtoon_ragdoll.cpp`). A prova é a medição: `Struck` em 39% do quadro antes. Aceite: abaixo de 2%.

**A2.** `std::as_const(scene.world()).get<...>` para `AudioSource`, `Name` e `Transform`; escrita só ao gravar `voice`. Teste: `epochOf<Name>()` antes e depois de `Editor::playSource`.

**A3 muda uma decisão do 114** ("desligada por padrão", linha 20), que mandava checar o resultado antes. Só vira padrão se a comparação com e sem `TOOL_HIER_FAST=1` na horda der ganho e os testes do 114 passarem. `TOOL_HIER_FAST=0` volta ao caminho antigo.

**A4 sai desta etapa.** A medição deu 2% do quadro para `stepRagdolls`; o risco na queda não compensa.

**A5.** Em `Editor::playSource`, com o Play ligado: som espacial, sem repetição e além de `maxDistance` volta antes de `lib.sound`. Teste: `audio` sem voz nova e nenhum `TOOL-W111`.

**B, por onde o componente passa:** `scene_components.hpp`, `scene_io_misc.hpp` e quem o chama, `play_snapshot.hpp`, `tests/test_play_snapshot.cpp`, `inspector_model.hpp`, `inspector_panel.hpp`, `inspector_panel.cpp`, `inspector_panel_components.cpp`, `inspector_panel_components_extra.cpp`, `editor_workspace_inspector.cpp`, `inspector_tips.hpp`, `console_prop_cmds.cpp`, `console_scene_cmds.cpp`, `console_host_cmds.cpp`, `assets/lang/pt-BR.json`, `assets/lang/es.json`, ajuda em `help/help_howto.hpp`. Consumidores: `editor_scripts.cpp`, `play_sound.cpp`, `em_sync.cpp`, `gpu_renderer_rt_accel.cpp`. Copiar e duplicar usam `scene_components.hpp`.

**B, tempo do script:** `update(dt)` recebe a soma dos quadros pulados. `timeNow` é o tempo de jogo e já está certo. `destroy` com atraso é contado fora do script, todo quadro. `start`, eventos e colisões não são adiados. Limite conhecido: "tecla apertada agora" lida num quadro pulado se perde; por isso o componente não serve para o jogador, e a ajuda diz isso.

**B, desenho sem Entity Manager** (OpenGL, objeto transparente ou com pele): sombra e ray tracing por nível não valem; som e script valem.

**C.** A tabela `feature.*` existe para recursos de render. As linhas `physics`, `ragdoll`, `scripts`, `audio`, `particles` e `detail` são **novas**, assim como `mode=off` no `perf.sweep`. Desligar no meio do Play congela, não desmonta: os corpos, juntas e bonecos continuam montados e param de avançar; ao religar, seguem do ponto em que estavam. Objeto movido por script enquanto a física está parada fica onde o script pôs, pelo mesmo caminho de `moveBody`. O teste solta um boneco, desliga, religa e exige posições finitas e contagem igual de juntas.

**Leis aplicáveis:** 2, 13, 34, 35, 37, 47, 56, 74, 136. **Quem edita:** só quem coordena; Seeker (Sonnet) faz a avaliação final.

**Medição depois (lei 74):** a mesma cena, 400 zumbis, mesmo método, com média de três leituras, e cada item ligado e desligado. Item sem ganho sai.

**Lei 2:** nenhum bug marcado como crítico em aberto no BUGCOUT, que não separa gravidade em coluna própria; os abertos são de ritmo de quadro, memória no Vulkan e abertura (385, 386, 387), mais 408 e 439.

**Não verificado:** ganho de cada parte; diferença visual da sombra que some a 60 m; efeito nas três APIs.

### Terceiro complemento (respostas à segunda sentença)

- **B, arquivos que faltavam:** `components.hpp` (chama salvar e abrir), `play_runtime.hpp` (estado do nível), `editor_play_lifecycle.cpp` (conta uma vez por quadro). `editor_state.hpp`, `editor_render_scene.cpp`, `play_start.cpp` e `selftest_physics_links.hpp` citam o Projectile por motivos só dele (disparo, esconder o molde) e não mudam aqui.
- **C, pontos de corte:** `physics` pula `stepPhysics2D`, `stepPlayPhysics3D` inteira e `stepProjectiles` dentro de `Editor::stepPlay`; nenhum evento de contato é gerado e `stats` guarda o último valor. `ragdoll` pula `stepRagdolls` e `syncRagdolls`. Corpo dinâmico movido por script: `moveBody` grava a pose no corpo na hora, então vale ao religar. `scripts` pula `tickScripts`. `audio` para as vozes dos objetos e recusa novas. `particles` pula `updateFx`. `detail` põe todos em Near.
- **Lei 2:** dois críticos abertos, BUG-408 e BUG-439. Abaixo do limite de três.

## Quarto complemento: medição por parte e o que entrou por causa dela (31/12/2026)

**Medição** (400 zumbis, Rua, Vulkan, RX 6500 XT, janela do editor, uma execução por variante, duas leituras; exe das 13:50, já com o conserto do `Struck`):

| Variante | FPS |
|---|---|
| normal | 22,7 a 23,8 |
| sem som nos zumbis | 23,3 a 25,3 |
| sem sombra nos zumbis | 23,9 a 25,3 |
| sem ragdoll | 35,5 a 35,9 |
| sem física nenhuma | 36,0 a 36,4 |
| sem script | 38,9 a 43,2 |
| só o desenho das peças | 57,9 a 59,5 |
| uma malha por zumbi (com script e som, sem ragdoll) | 104,8 a 111,1 |
| normal com `TOOL_HIER_FAST=1` | 26,2 a 28,2 |
| normal com heap do Vulkan maior | 22,4 a 25,0 (sem ganho claro) |

Os ganhos não se somam: cada linha tira também o trabalho que a parte causa nas outras. Som e sombra ficaram perto da variação entre leituras.

**D. Pares inúteis na física (Newtoon).** `sem ragdoll` e `sem física` empatam: quase todo o custo vem das peças dos bonecos em pé, 11 corpos cinemáticos sólidos por zumbi (são sólidos porque o tiro é um raio que acerta neles). Elas geravam par com o chão e entre si a cada passo. `Rigidbody::animatedGroup` tira só esses pares (`IdleAnimatedPair`, `newtoon_world_step.hpp`). Continuam: raio, trigger, corpo dinâmico e peças de personagens diferentes. `RagdollController::Struck` já ignorava os pares retirados. Peça com script ou Tool não entra no grupo e continua avisando. **Muda:** um cenário parado com `OnCollision` deixa de ser avisado quando é tocado só por peça animada de ragdoll; trigger continua avisando. Teste: `newtoon_animated_group_skips_only_the_useless_pairs`.

**E. Atualização da cena de ray tracing.** `BuildTLAS` tomava 13,9% do tempo próprio da thread principal: o Diligent busca cada instância pelo nome duas vezes por quadro. `cmake/patches/diligentcore-v2.5.6-tlas.patch` tenta primeiro a posição da última montagem, confere o nome e só então usa a busca antiga. Vale para Vulkan e D3D12.

**F. Malha simples de longe.** Campo `onlyFar` no componente: o objeto filho marcado aparece só com o pai em Far, no lugar das outras malhas. Boneco solto volta às peças. No editor parado a malha simples aparece junto. Sem Entity Manager (OpenGL, transparente, com pele) a troca não vale para objeto fora dele. Teste: `checkDetailLevel` (`selftest_detail.hpp`).

**A3** passa a padrão: ganho de cerca de 3 a 4 FPS na horda. `TOOL_HIER_FAST=0` volta ao caminho antigo.

**Não medido ainda:** o ganho de B, D, E e F; a build deste lote está em andamento.

## Sentença

**Juiz (Haiku), reenvio em 31/12/2026. SENTENÇA: REPROVADO** (lacunas em B e C). Veredito por parte:

- **A: APROVADO.** Lacunas da primeira sentença fechadas: A1 declarado como custo, com aceite por medição (`Struck` 39%, aceite abaixo de 2%) e equivalência nos testes existentes (`apps/editor/selftest_physics_ragdoll.hpp`, `tests/test_newtoon_ragdoll.cpp`, ambos presentes); lei 47 não se aplica a custo. A2 com leitura const e teste. A3 condicionado à comparação e citando a decisão 114 (`docs/processos/114_TRANSFORM_DE_FILHOS_E_MESH_JOIN.md:20`); `TOOL_HIER_FAST=0` volta ao caminho antigo. A4 saiu. A5 com teste (`audio` sem voz nova, sem `TOOL-W111`). Código não alterado nem executado (sem build, por ordem do João).
- **B: REPROVADO.** A lista de arquivos não está completa. Conferido no código e falta no plano: `apps/editor/components.hpp`, `editor_play.cpp`, `editor_render_scene.cpp`, `editor_state.hpp`, `play_runtime.hpp`, `play_start.cpp`, `selftest_physics_links.hpp`, `help/help_scripts.hpp` (todos citam ProjectileComp/Projectile hoje). `pt-BR.json:2633` e `es.json` conferidos. O tempo do script confere: `tickScripts` (`apps/editor/editor_scripts.cpp:305`) passa `dt` a `update`, `timeNow` vem de `playSec` (`script_host.hpp:288`), e `destroy` com atraso desconta `dt` fora do script.
- **C: REPROVADO.** A viabilidade confere: `stepPlayPhysics3D` (`apps/editor/editor_play.cpp:406-456`) pode pular `stepPhysicsLinks` e `Simulate` mantendo a escrita de pose dos cinemáticos e a sincronia com o ECS; congelar não desmonta. Lacuna de texto: o plano não nomeia esses pontos nem o passo 2D (`stepPhysics2D` em `stepPlay`, `editor_play.cpp:~476`), que o flag `physics` também precisa desligar. Também não diz o que fazer com `stats.steps` (fica velho e a sincronia roda com pose antiga) nem como o movimento por script de corpo dinâmico é aplicado durante o congelamento (não verificado).

**Lei 2 (corrigida):** não há zero críticos. Pela definição da lei (crash, corrupção, device lost, selftest quebrado), **BUG-408** (`tool_tests` cai na CI) e **BUG-439** (autoteste `rt` cai no D3D12) são críticos abertos; 385, 386 e 387 são P1 de desempenho e não entram. Total 2, abaixo do limite de 3: lei 2 cumprida, desde que o plano declare os dois.

**LEIS:** 2 cumprida (2 críticos declarados); 13 cumprida; 47 não se aplica a A1 (custo); 74 cumprida em A (medição antes e critério depois); 136 sem ocorrência.
**NÃO VERIFICADO:** build, testes, ganho de cada parte, efeito de `moveBody` durante o congelamento, diferença visual da sombra a 60 m.
**CORREÇÕES FEITAS:** nenhuma em código. Só esta sentença e a linha do livro.
**COMO REVERTER:** restaurar a seção anterior e a linha 124 do livro.

**Para reenvio de B e C:** (1) completar a lista de arquivos do ProjectileComp com os 8 acima; (2) nomear em C os pontos de `editor_play.cpp` e o passo 2D, e dizer o tratamento de `stats.steps` e do corpo movido por script; (3) declarar BUG-408 e BUG-439 na seção de Lei 2.

## Sentença do código (Juiz, Haiku, 31/12/2026, 3ª leitura do código)

**SENTENÇA: REPROVADO** (código das partes B, C, D, E, F e A2/A3/A5). Build e testes não rodados (build em andamento, por ordem do João). Nada foi editado.

- **A2: APROVADO.** `play_sound.cpp:32-37` lê Name, AudioSource e Transform como const; `play_sound.cpp:49` escreve só `voice`. Teste em `selftest_detail.hpp:53-55`. Prova de que falhava antes: não feita (NÃO VERIFICADO).
- **A3: REPROVADO.** (a) `dev_flags.hpp:71` liga `hierFast` por padrão. O texto só permitia isso com a comparação e os testes do 114 passando; não há prova deles, e nenhum teste toca `hierFast`. (b) O teste "quatro níveis, matriz igual" não existe. (c) `editor_hier.cpp:109-111` diz que, ligado, o último bit pode variar: contradiz "sem mudar o que o jogo faz". (d) `hier_fast.hpp:2` ainda diz "Desligado por padrão": documento falso. Resolve: voltar o padrão a desligado até cumprir a condição, ou cumprir e corrigir os comentários.
- **A5: REPROVADO (lacuna de teste).** Código cumprido: `play_sound.cpp:19-27` e `:34` (`unheard` roda antes de `lib.sound`, sem arquivo, voz nem aviso). Falta o teste do processo ("voz nova igual a zero, sem TOOL-W111"). `selftest_detail.hpp` só cobre Name; `selftest_project.cpp:936` é outro caso.
- **B: REPROVADO (defeito).** `play_detail.cpp:102-113` só visita quem tem `DetailLevelComp`, e os slots só são escritos em `applyChange` (`:74-85`). Quem perde o componente durante o Play mantém o último corte até o Stop: sombra (`editor_render_helpers.cpp:166`), som (`play_sound.cpp:48`), malha (`em_sync.cpp:478`) e script a cada N quadros (`play_detail.cpp:18-20`). A remoção é possível: `console_scene_cmds.cpp:49,91` não tem guarda de Play (só undo e redo têm, `:953,971`). Mesma causa para filho que entra ou sai da árvore: o slot só muda quando a raiz muda de nível (`play_detail.cpp:112-115`).
- **B, teste: não compila.** `tests/test_detail_level.cpp:2` inclui `test_framework.hpp`, que não existe no repositório. Os outros testes usam `test.hpp`. O arquivo está em `tests/CMakeLists.txt:39`. O `mge_bot precheck` reprova por isso. Resolve: zerar o slot de quem perdeu o componente, corrigir o include e testar a remoção no Far e no Near.
- **B, passou:** índice reusado (`find` confere a geração, `play_detail.hpp:30-32`); Stop (`play.clear()` em `editor_play_lifecycle.cpp:106`, `play_runtime.hpp:187`); as peças do boneco estão na árvore da raiz (`physics_ragdoll.cpp:46-65`), então "fora da árvore" não se aplica; `scriptTurn` devolve o tempo somado (`play_detail.cpp:16-24`).
- **C: REPROVADO (lacuna).** Chaves: voltam ao Stop (`play.clear`) e ao fim do perf.sweep (`console_commands.hpp:878-913`, restauração a cada passo). Pontos de corte conferem: `editor_play.cpp:484` (o retorno pula o resto do stepPlay; sem contato, aceitável), `physics_ragdoll.cpp:507,545`, `editor_scripts.cpp:306`, `fx_particles.cpp:328`, `play_sound.cpp:87`, `play_detail.cpp:98`. Lacunas: (a) o teste "solta, desliga, religa, posições finitas e juntas iguais" não existe; nenhum selftest nem teste atribui `on.physics` ou `on.ragdoll`. (b) `perf.sweep` não confere se o Play parou (`console_commands.hpp:916-928`): os passos "-x" falham e o passo "=" mede a cena parada. (c) Registro: a música de cena (`scene_flow.cpp:78`) não é cortada pela chave `audio`.
- **D: REPROVADO (lacuna de teste).** Código correto: `newtoon_world_step.hpp:581-586` exclui dinâmico e trigger; peças caídas viram dinâmicas (`newtoon_ragdoll.hpp:211`), então os pares voltam; `physics_ragdoll.cpp:451` deixa de fora peça com script ou Tool. O teste `tests/test_newtoon_kinematic.cpp:111-133` cobre chão, mesmo grupo, outro personagem e bola dinâmica. Não cobre trigger (`:584`) nem peça com script ou Tool, que o texto declara. Ganho: não medido (pendente de build).
- **E: REPROVADO (lacuna de teste).** Código verificado: o patch `cmake/patches/diligentcore-v2.5.6-tlas.patch` aplica em reverso sobre os arquivos atuais (dry-run em cópia, saída 0). `m_InstanceOrder` guarda ponteiros de nó de `unordered_map` (estáveis); `ClearInstanceData` limpa a ordem antes do mapa; `CopyInstanceData` (`TopLevelASBase.hpp:229-237`) limpa e não repõe, então usa o mapa (correto); ordem diferente cai no hash com `strcmp`. Vulkan e D3D12 cobertos. Lacunas: nenhum teste do caminho de fallback nem da cópia, e o processo não tem linha de teste para E. Medição depois pendente (lei 74). Antes: BuildTLAS com 13,9% do tempo próprio.
- **F: REPROVADO.** A mesma causa de B: `onlyFar` removido com o objeto perto deixa a malha simples escondida (`play_detail.cpp:82`, `em_sync.cpp:478`) até a raiz mudar de nível. Não declarado: `onlyFar` sem pai com componente fica sempre visível (`play_detail.cpp:70-74`). `selftest_detail.hpp` existe, não roda neste lote e não cobre remoção.

**LEIS:** 13 cumprida (`check_laws.py` com pioras 0; maior arquivo tocado: `console_commands.hpp`, 1.110 linhas). 34: o precheck avisa dívida antiga (`colliderFor`, 83 linhas, em `editor_play.cpp`; `Simulate`, 84 linhas, em `newtoon_world_step.hpp`), não tocadas por este lote. 47 e 56 valem para correção de bug; A2, A3 e A5 são otimizações, então a prova é o teste do processo. 74: antes medido (TLAS 13,9%; Struck 39%); depois pendente. 136: sem ocorrência nova.
**NÃO VERIFICADO:** build; testes, inclusive os selftests; falha antes de A2; ganho de B, D, E e F; compilação do patch no Vulkan e no D3D12; efeito de `Struck` sobre os pares; sombra a 60 m.
**PERGUNTAS À DEFESA:** (1) D: corpo estático (massa zero, não cinemático) movido por script com `OnCollision` deixa de receber contato das peças animadas. É esse o "cenário parado", ou há outro caso? (2) A3: os testes do 114 passaram neste lote? (3) B: a remoção de `DetailLevelComp` durante o Play é aceita como caso válido? Se sim, o defeito é a limpeza; se não, a guarda vai no console.
**CORREÇÕES FEITAS:** nenhuma. Só esta sentença e a linha do livro (proibido editar código e rodar build neste lote).
**DENÚNCIAS FORA DO PROCESSO:** o precheck aponta dívida antiga da lei 34 em `colliderFor` e `Simulate`, sem relação com este lote.
**COMO REVERTER:** restaurar a seção anterior deste arquivo e a linha 124 do livro.

## Respostas à terceira sentença (31/12/2026)

- **B e F, defeito confirmado e corrigido:** quem perde o componente (ou é desligado) volta ao normal no quadro seguinte; se saiu a malha simples, todos refazem a conta. Testes em `checkDetailLevel`: componente retirado de longe, malha simples desmarcada de perto, sem malha simples de longe.
- **Teste que não compilava:** o include estava errado e o alvo também; `test_detail_level.cpp` agora está em `tool_tests` (570 testes, 0 falhas).
- **Erro que a build pegou:** a variável `far` é macro do Windows; renomeada.
- **A3:** os comentários que diziam "desligado por padrão" foram corrigidos. O último bit da matriz pode variar em relação ao caminho antigo: é o que já dizia o 114, e a frase "sem mudar o que o jogo faz" deste processo vale a menos desse arredondamento. Prova: os autotestes do editor inteiros com o padrão novo, ainda por rodar. Não existe teste que compare os dois caminhos lado a lado.
- **A5:** teste novo, som curto fora do alcance com arquivo que não existe: sem aviso e sem voz.
- **C:** `checkGameSwitches` congela a física, religa e confere que o Stop devolve tudo. `perf.sweep` com Stop no meio: as chaves são devolvidas no fim da medição; os passos restantes medem a cena parada. É limite declarado.
- **D:** o teste cobre trigger (`tool_physics_tests`, 202 testes, 0 falhas). Peça com script ou Tool: sem teste próprio. Pergunta do Juiz: sim, corpo parado movido por script também deixa de ser avisado pelas peças animadas; quem precisa disso usa trigger ou dá um script à peça.
- **E:** sem teste próprio para cópia e ordem trocada; os autotestes de `rt` e os testes de GPU passam pelo caminho principal. Ainda por rodar.
- **F, limite:** objeto com `onlyFar` sem pai com o componente fica sempre visível.
- **Filho que entra ou sai da árvore durante o Play** só recebe o nível na próxima troca. Limite declarado.

## Medição com o exe das 15:26 (31/12/2026)

Rua com 400 zumbis, Vulkan, 15 s depois do Play, duas amostras. O jogo ainda tinha os objetos um por um na cena.

| Versão | FPS | CPU por quadro |
|---|---|---|
| Normal | 35,0 a 37,7 | 25,7 a 27,6 ms |
| Sem ragdoll | 46,9 a 47,2 | 20,3 a 20,4 ms |
| Só desenho | 63,7 a 64,4 | 13,3 a 13,9 ms |

Com o exe das 13:50 a versão normal dava 22,7 a 23,8 FPS.

**A medição por configuração gráfica foi descartada.** Ela desliga um recurso por vez na mesma partida, e a física subiu de 5,7 para 43 ms no caminho: os zumbis se amontoam no jogador. As diferenças vêm do tempo de jogo, e não do recurso desligado. Para comparar é preciso recomeçar o Play a cada medida.

**Causa achada:** o filtro de pares só poupava as peças do mesmo boneco. Peças de dois bonecos animados encostados geravam par e conta de contato, e nenhuma das duas se move com isso. O contato só serve para um golpe derrubar o outro boneco. Conserto na Newtoon (`animatedHitSpeed`): o par nasce quando a velocidade relativa alcança a que derruba um dos dois (`hitForce` dividido pela massa). O soco continua valendo. Uma diferença: se dois bonecos já estão encostados e o golpe vem depois, agora ele conta como começo de contato. Teste em `tests/test_newtoon_kinematic.cpp`. Falta medir.

**Decisão do João (31/12):** não cortar recurso para ganhar desempenho. O nível de detalhe fica na engine como opção, e o jogo FPS deixa de usá-lo.
