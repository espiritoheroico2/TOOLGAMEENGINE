# 04 — ECS, física (Newtoon), colisões e escala

> Reestruturado em 23/12/2026 no formato do [modelo](MODELO_DE_PLANO.md). Código lido no disco. Nada foi compilado, medido ou visto na tela. Revisão de 24/12: pancada, `MoveKinematic` e motor de veículo na biblioteca, com testes; editor sem build.
> A ordem entre planos está no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). Texto anterior: [versão antiga](../finalizados/planos_antes_2026-12-23/04_PLANO_ECS_FISICA_E_ESCALA.md).

## 1. Objetivo

Scripts que movem e empurram objetos físicos. Cenários côncavos (sala, terreno importado) que colidem pela forma real. Saber até quantos objetos móveis a engine aguenta.

## 2. É necessário?

Sim, por leitura de código:

- **Resolvido em 23/12 (etapa 1):** a física reescrevia o `Transform` de um corpo dinâmico e os scripts não a avisavam, então o movimento do script era desfeito. Reproduzido por teste antes da correção.
- Modelo importado colide como caixa ou, com "Simplified hull", como casco convexo (`editor_play.cpp`). Os dois fecham os buracos: não se entra numa sala.
- `ChangeTracker` satura em 4.096 mudanças (`world.hpp`). Depois disso, os consumidores varrem tudo.

## 3. Estado real

| Item | Situação | Onde |
|---|---|---|
| Caixa, esfera, cilindro e casco convexo | Pronto | `ShapeType`, `newtoon_world.hpp` |
| Ilhas e sono | Pronto | `UpdateIslandsAndSleepDense` |
| Raycast 3D e 2D com camadas | Pronto | `PhysicsWorld::Raycast`, `newtoon_2d.hpp` |
| Física 2D no Play | Pronto | `buildPhysics2D`, `stepPhysics2D` (`editor_play.cpp`) |
| Interpolação visual | Pronto | `GetInterpolatedTransforms` |
| Determinismo (1, 3 ou todas as threads) | Pronto | `tests/test_newtoon_determinism.cpp` |
| `castShadow` por objeto no Inspector | Pronto | `inspector_panel_object.cpp` |
| Passos da física no profiler e no console | Pronto | `perf.snapshot` (`physSteps`) |
| `MeshRenderer` com até 160 B | Pronto | `components.hpp` |
| Raio de simulação | Pronto | `updateSimulationRadiusParallel` |
| Malha triangular estática | **Não existe** | — |
| `SphereCast`, `BoxCast`, `CapsuleCast`, colisor cápsula | **Não existe** | — |
| Juntas 3D (fixa, dobradiça, bola; limite, motor, quebra, mola) | Pronto na física, no Inspector e no Play | `newtoon_world_joints.hpp`, `physics_links.cpp` |
| Ragdoll montado com peças da cena | Pronto na biblioteca; no editor, lista de membros e soltar por pancada em andamento | `newtoon_ragdoll.hpp`, componente `RagdollComp`. `wake` e `Struck(...)` dizem quando a pancada solta o boneco (24/12) |
| Batida: impulso `impactForce` em kg·m/s; corpo rápido (CCD) com evento e quique | Pronto na biblioteca e no editor (24/12) | `tests/test_newtoon_impact.cpp` |
| Corpo cinemático (`MoveKinematic`): empurra, carrega e entra em gatilho | Pronto na biblioteca, com 3 testes (24/12); o editor ainda não chama | `newtoon_world_kinematic.hpp`; `tests/test_newtoon_kinematic.cpp` |
| Veículo com rodas por raio | Pronto; teclado, controle ou script | `newtoon_world_vehicles.hpp`, componentes `VehicleComp` e `WheelComp` |
| Motor de veículo: marchas, hélice, casco na água, asas | Pronto na biblioteca e no editor (componente Vehicle Engine, 7 presets) | `newtoon_drive.hpp`, `newtoon_world_drive.hpp`; `tests/test_newtoon_drive.cpp` |
| Controle do veículo: resposta, direção na velocidade, velocidade máxima, velocímetro | Pronto (24/12); componente Vehicle Controller, 6 presets | `newtoon_handling.hpp`; `vehicle_tuning_comps.hpp` |
| Helicóptero: rotor, efeito solo, piloto automático | Pronto (24/12); tipo "Helicopter" do Vehicle Engine | `newtoon_world_handling.hpp`; cena 7 de `samples/Fisica` |
| Simulação realista: diferencial, 4x4, turbo, ABS, tração, estabilidade, marcha manual, freio de mão | Pronto (24/12); Vehicle Engine Advanced e Vehicle Controller Advanced | `newtoon_drive.hpp`; cena 8 de `samples/Fisica` |
| Vento da cena | **Só na física** (`PhysicsWorld::wind`); falta campo na cena, rajadas e efeito em partículas | Futuro, pedido em 24/12 |
| Juntas 2D | **Não existe** | — |
| Velocidade, impulso, `setMotor`, `drive` e `setRagdoll` na API de script | Pronto | `native_script_api.hpp`, versão 5; forma por objeto em `script.hpp` |
| `player.ragdoll.trigger()` e `player.ragdoll.enable` na API de script | Em andamento; a API vai para a versão 5 (hoje é a 4) | — |
| Raycast e colisão na API de script | **Não existe** | — |
| `CharacterController` | **Não existe** | — |
| `SimLod` | Só os testes usam | `engine/scene/.../sim_lod.hpp` |

## 4. Fora do escopo

| Assunto | Dono |
|---|---|
| Física na GPU | [plano 13](13_PLANO_NEWTOON_GPU.md) |
| Colisão por SDF (estudo) | [plano 16](16_ESTUDO_SDF.md) |
| Ossos e animação; ragdoll preso ao esqueleto de um modelo | [plano 10](10_PLANO_ANIMACAO.md) |
| Editor de malha | [plano 05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md) |

## 5. Depende de

- Plano 14 para a data de entrada.
- As etapas 2 e 3 não dependem das 4 e 5.
- Decisões D1 e D2 para os itens guardados.

## 6. Etapas

| # | Etapa | Situação | Tamanho | Libera |
|---|---|---|---|---|
| 1 | Script move e empurra corpo dinâmico | **Feita em 23/12**; falta ver na tela | M | Jogabilidade por script |
| 2 | Matriz de escala (só medir) | Pronta | M | Etapa 3 |
| 3 | Fim da varredura total na saturação | Depois da 2 | M | Muitos corpos sem custo O(N) |
| 4 | Malha estática no Newtoon | Pronta | G | Etapa 5 |
| 5 | Malha estática no editor | Depois da 4 | M | Cenários côncavos |

---

### Etapa 1 — Script move e empurra corpo dinâmico

| Campo | Conteúdo |
|---|---|
| Objetivo | `ctx->pos` num corpo dinâmico teleporta. `setVelocity` e `addImpulse` empurram. |
| Por que agora | A física sobrescreve a escrita do script (seção 2). O usuário não recebe aviso. |
| Arquivos | Produz: `script_host.hpp` (comandos) e `editor_scripts.cpp` (aplica `Transform`). Consome: `editor_play.cpp` (`play.tf`, `play.rb`). Muda: `engine/core/include/tool/core/native_script_api.hpp` (versão 3, campos novos **no fim** da struct), `script_check.hpp`, `help_content.hpp` (não pode crescer). Novo: `apps/editor/play_body_sync.cpp`. |
| Passos | 1. Escrever o teste 1 e ver falhar.<br>2. Criar uma função única `syncBodyFromTransform(entidade)`: grava em `play.tf` e chama `NotifyBodyDirty`.<br>3. Trocar as cópias dessa lógica nas Tools por ela.<br>4. Chamá-la depois de `pullTransform` e dos comandos `setPosition`/`setRotation`.<br>5. Acrescentar `setVelocity` e `addImpulse` (alvo por nome), com `WakeUp`.<br>6. Subir `TOOL_SCRIPT_API_VERSION` para 3. Ela já entra na chave do cache da DLL.<br>7. Atualizar a ajuda. |
| Testes | No `selftest_play.cpp`: `script_teleports_dynamic_body` (falha hoje: a pose volta); `script_set_velocity_moves_body` e `script_add_impulse_wakes_body` (hoje nem compilam). Alvo sem corpo: aviso `TOOL-xxx` com o nome, sem queda. |
| Medição | Tempo da zona de script com 100 scripts escrevendo posição. Antes: não medido; medir no passo 1. Meta: sem passo acima de 3%. |
| Aceite | ☐ Três testes passam. ☐ Tools continuam iguais (`ctest` e selftest). ☐ Projeto com script antigo compila. ☐ Na tela: caixa dinâmica movida e empurrada por script. |
| Riscos | Script que escreve a mesma posição todo quadro trava o corpo: só sincronizar quando o valor muda. Teleporte para dentro de outro corpo gera empurrão forte. |
| Como reverter | Um commit. A ABI volta para 2; o cache de DLL recompila sozinho. |
| Leis | 37, 38, 47, 56, 136. |

**Resultado (23/12).** `play_body_sync.cpp` é o único lugar que leva a escrita de um script ou de uma Tool até o corpo.

- O corpo anda a **diferença** que o script escreveu, não a pose absoluta. O `Transform` guarda a pose interpolada; copiá-la faria o corpo frear a cada quadro.
- Num quadro sem passo fixo (tela acima de 60 Hz), o movimento é somado à pose desenhada. Sem isso, o objeto tremia.
- Escrever a mesma pose não acorda o corpo. Corpo fora do raio de simulação guarda o pedido e continua parado.
- Vale também para a física 2D.

Limites conhecidos: escala mudada por script não muda o colisor; objeto criado por `spawnCopy` durante o Play não tem corpo; chunk de voxels não acompanha. Suspeita sem prova: o corpo 2D de um objeto apagado no Play pode continuar colidindo.

### Etapa 2 — Matriz de escala (só medir)

| Campo | Conteúdo |
|---|---|
| Objetivo | Uma tabela atual: parado, movendo e com física, nas duas APIs. |
| Por que agora | O plano 14 aceitou o item. Os números de movimento são antigos (Vulkan: 10 mil 24,71 ms; 50 mil 104,04; 100 mil 221,09, CHANGELOG). |
| Arquivos | Sem código, salvo se um contador faltar em `bench_report.hpp`. Resultado neste plano. |
| Passos | 1. Editor Release, sozinho na máquina.<br>2. Casos: `--instances N`, `--ecs-mover N`, `--ecs N`, com `--bench-frames 300 --bench-dt 0.016667`.<br>3. N = 10 mil, 50 mil, 100 mil, 1 milhão.<br>4. D3D12 e Vulkan, 3 rodadas, mediana.<br>5. Anotar p50, p95, p99, RAM privada, `incSyncs`, `fullSyncs`, tempo de física.<br>6. Caso que não terminar em tempo útil: escrever isso. |
| Testes | Não se aplica: é medição. |
| Medição | Os próprios números. Antes: tabela antiga; cena parada com Entity Manager, 1 milhão: 5,2 ms (Vulkan) e 5,8 ms (D3D12). |
| Aceite | ☐ 24 casos preenchidos ou com motivo. ☐ Escrito qual zona domina em cada N. ☐ Nenhuma promessa de escala sem número. |
| Riscos | Falta de RAM com 1 milhão. Fechar o que puder; parar se o PC começar a paginar. |
| Como reverter | Não se aplica. |
| Leis | 25, 63, 74. |

### Etapa 3 — Fim da varredura total na saturação

| Campo | Conteúdo |
|---|---|
| Objetivo | Com 5 a 100 mil corpos acordados, o `EntityManager` e as matrizes atualizam só quem mudou. |
| Por que agora | Confirmado no plano 14: acima de 4.096, `changedSince` devolve falso; `em_sync.cpp` faz sincronização completa e `editor_hier.cpp` refaz todas as matrizes. O ganho possível sai da etapa 2. |
| Arquivos | Produz: `engine/ecs/include/tool/ecs/world.hpp` (`ChangeTracker`) e o sync da física (`play_runtime.hpp`). Consome: `em_sync.cpp`, `editor_hier.cpp`. |
| Passos | 1. Se a etapa 2 mostrar que a varredura custa menos de 5% do quadro, **parar** e registrar.<br>2. Escrever os testes.<br>3. Tentar o mais simples: limite proporcional ao número de entidades (ex.: `n/4`), com o mesmo teto de reconstrução dos consumidores.<br>4. Medir o custo da escrita em paralelo (o limite existe porque o registro dobrava o tempo do solver).<br>5. Se piorar, a física entrega a lista de corpos movidos direto aos dois consumidores, sem passar pelo log. |
| Testes | `change_tracker_lists_8000_writes` (`tests/test_ecs.cpp`): 8 mil escritas devem ser enumeráveis; falha hoje. `em_physics_10k_incremental` no selftest: `fullSyncs` não sobe depois do 1º quadro; falha hoje. Mais um: imagem igual à da sincronização completa (`TOOL_INC=0`). |
| Medição | `--ecs 10000` e `--ecs 50000`, D3D12 e Vulkan. Antes: etapa 2. Meta: `fullSyncs` parado e p50 menor; solver no máximo 3% mais lento. |
| Aceite | ☐ Testes passam. ☐ Imagem igual. ☐ Na tela: 10 mil caixas caindo, sem objeto parado no lugar errado. |
| Riscos | Objeto "esquecido" na posição antiga. O `TOOL_INC=0` compara. |
| Como reverter | `TOOL_INC=0` desliga o incremental; o commit reverte o resto. |
| Leis | 22, 47, 74. |

### Etapa 4 — Malha estática no Newtoon

| Campo | Conteúdo |
|---|---|
| Objetivo | Caixa, esfera, cilindro e convexo colidem com uma malha de triângulos parada. Raycast também. |
| Por que agora | Não há colisor côncavo (`ShapeType`; [plano 16](16_ESTUDO_SDF.md) confirma). O campo `customMesh` de `Collider` não é usado. |
| Arquivos | Novo: `third_party/Newtoon/include/tool/physics/newtoon_trimesh.hpp` (BVH por malha e testes por triângulo; reusar `newtoon_bvh.hpp`). Muda: `newtoon_types.hpp` (`ShapeType::TriMesh`), `newtoon_world.hpp` (2.742 linhas: **não pode crescer**; mover antes um bloco para fora). Novo teste: `tests/test_newtoon_trimesh.cpp`. |
| Passos | 1. Testes abaixo, falhando.<br>2. BVH montada uma vez por malha, compartilhada entre instâncias.<br>3. Esfera × triângulo. Compilar.<br>4. Convexo (caixa incluída) × triângulo, reusando o teste convexo atual.<br>5. Raycast contra a malha.<br>6. Tratar aresta interna, para o corpo não tropeçar em piso plano.<br>7. Só corpo estático. Malha em corpo dinâmico: recusar com aviso. |
| Testes | `sphere_rests_inside_concave_bowl`; `box_slides_on_flat_two_triangle_floor` (sem pulo na diagonal); `ball_enters_room_through_door`; `ray_hits_trimesh`; `trimesh_dynamic_body_is_refused`; determinismo 1 × N threads. Todos falham hoje. |
| Medição | `tool_physics_boxes_bench` com piso de malha de 2 mil e 50 mil triângulos, contra piso de caixa. Antes: piso de caixa, medir no passo 1. Meta: narrowphase menos de 1,5 vez a do piso de caixa (proposta). |
| Aceite | ☐ Testes passam. ☐ Testes antigos da Newtoon iguais. ☐ Sem atravessar com queda de 10 m. |
| Riscos | Corpo rápido atravessa parede fina: o CCD já existe (24/12); testar com malha fina e registrar o limite. Custo alto em malha densa. |
| Como reverter | O tipo novo só existe se alguém pedir. Um commit por passo. |
| Leis | 13, 46, 47, 75. |

### Etapa 5 — Malha estática no editor

| Campo | Conteúdo |
|---|---|
| Objetivo | No Inspector, um corpo sólido pode usar "Malha" como colisor. |
| Por que agora | Sem isto a etapa 4 não chega ao usuário. |
| Arquivos | Produz: `components.hpp` (`SolidBodyComp.collider = 3`; 1.589 linhas, mudar sem crescer). Consome: `editor_play.cpp` (montagem do corpo), `inspector_panel_components.cpp`, `view_overlays.hpp` (desenho do colisor). |
| Passos | 1. Teste de salvar e reabrir, falhando.<br>2. Aceitar o valor 3; cena antiga continua igual.<br>3. Montar o corpo com a malha do objeto e a escala.<br>4. Opção na lista do Inspector (SpriteUI), só para corpo sólido.<br>5. "Ver collision shape" desenha os triângulos, com o mesmo teto do overlay.<br>6. Atualizar a ajuda. |
| Testes | `solid_trimesh_saves_and_reloads`; `play_ball_stays_inside_concave_model` (falha hoje: caixa e casco fecham o modelo). |
| Medição | Tempo de entrar no Play com um modelo grande (um do projeto de teste). Antes: com caixa e com casco, medir. Meta: menos de 1 s a mais (proposta). |
| Aceite | ☐ Testes passam. ☐ Salvar, fechar, abrir: opção mantida. ☐ Na tela: bola rola dentro de um modelo côncavo. |
| Riscos | Escala negativa inverte as faces. Testar. |
| Como reverter | Voltar a opção para "Auto". Um commit. |
| Leis | 7, 47, 112, 128. |

---

### Defeitos da biblioteca achados pelo Flow (24/12)

Corpo que dorme ignora empurrão em Release, força que depende do FPS, aviso falso de saída da colisão e outros oito. Provas, ordem aprovada e conferência no [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md). Nenhum foi corrigido ainda; as correções vêm logo depois do bloco A do [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md).

## 7. A medir (sem etapa até haver prova)

| Item | Como conferir |
|---|---|
| Caixas que não dormem (registro antigo: 771 de 1.000 e 2.683 de 3.000 acordadas após 10 s) | Rodar `tool_physics_boxes_bench`. Se continuar, abrir etapa de repouso por ilha |
| Custo do solver e da busca de pares (registro de 24/11: ~51% e ~26%; [estudo](../estudos/FISICA_OTIMIZACAO.md)) | Contadores de `PhysicsWorld::stats` em Release |
| `std::vector<Pt> localPts` alocado por bloco de 128 pares | Contar alocações no passo |
| Cópia AoS ↔ SoA acima de 5% do passo | Medir `BuildSolverStorage` e `Flush` |
| Precisão longe da origem (em 8 km o passo do `float` é ~1 mm, conta de IEEE 754; tremor não visto) | Cena a 1, 8 e 32 km, câmera e física, na tela |
| Partida com 100 mil a 1 milhão de entidades | Cronometrar na etapa 2 |
| Diferença de 1 pixel entre processos (registro antigo) | Duas capturas da mesma cena |
| Reflexão pela normal na Tool `OnCollision`; colisor automático de sprite | Play na cena 2D |

Não repetir sem fato novo: warm starting e broad-phase árvore contra árvore (já rejeitados).

## 8. Ideias guardadas

| Ideia | Quando voltar |
|---|---|
| Cápsula, `SphereCast`, `BoxCast`, `CapsuleCast` | Junto com o controlador de personagem (D1). Hoje ninguém consome |
| `CharacterController` (degrau, rampa, deslizar) | D1 |
| Matriz de camadas de colisão em Settings; raycast e `OnCollision` na API de script | Quando um jogo de exemplo precisar |
| `SimLod` ligado à IA, animação e física | Depois da etapa 3, com medição (ou remover) |
| **Sistema com complemento por entidade** (ideia do João, 24/12): milhares de NPCs rodam em grupo, num código só; alguns têm um código próprio que complementa o sistema, sem sair do grupo. Detalhes abaixo | Depois das etapas 1 a 5 do [Flow 002](../flow/002_OBJETOS_E_COMPONENTES.md), com medição |
| Grupos de corpos rígidos | Só se a cópia AoS/SoA passar de 5% |
| Setores de 64 bits para mundo grande | Se a precisão longe falhar na tela |
| Malha como colisor dinâmico (decomposição convexa) | Sem prova |

### Sistema com complemento por entidade (anotado, sem etapa)

Pedido do João: "alguns objetos podem entrar na categoria sistema, ou seja, ele pode ter um codigo, mas esse codigo entra como um complemento do sistema para aquela entidade especifica, ela ainda faz parte da matrix e funciona como as outras, como um npc."

Como é hoje, por leitura do código:

- Objeto novo nasce **sem** script; ele só entra pelo botão do Inspector.
- Duplicar copia o arquivo do script para cada cópia, salvo quando se pede o compartilhado. Cada arquivo diferente vira uma DLL: ruim para multidão.
- Cada objeto com script recebe uma chamada própria por quadro. O custo com milhares **não foi medido**.

Três níveis a estudar:

| Nível | Exemplo | Código |
|---|---|---|
| Só dados | Pedra, grama, cenário | Nenhum |
| Grupo | Multidão, tropa, tráfego | Um sistema percorre todos de uma vez |
| Grupo com complemento | O NPC que dá a missão | O sistema continua cuidando dele; o código próprio só acrescenta ou troca uma parte |

Perguntas em aberto: que parte o complemento pode trocar (andar, decidir, reagir); quem manda quando os dois escrevem o mesmo dado; NPC longe roda menos vezes; o que o complemento pode fazer sem impedir várias threads; quanto custa entrar e sair do grupo.

Medir primeiro: 1 mil, 10 mil e 100 mil objetos com script individual contra um sistema único.

## 9. Decisões do usuário

| # | Pergunta | Recomendação | Consequência |
|---|---|---|---|
| D1 | Quer controlador de personagem? | Sim, depois da etapa 5. Ele pede cápsula e `CapsuleCast`. | Vira três etapas novas. Sem isso, o personagem segue com as Tools `Move` e `Jump`. |
| D2 | Quer juntas? **Respondida e feita** (23/12/2026): juntas, ragdoll e rodas. | — | Exemplo pronto em `samples/Fisica`; limites no [processo 005](../processos/005_NEWTOON_JUNTAS_E_DIVISAO.md), seção 8. |
| D3 | Qual escala é a meta? | Decidir depois da etapa 2. | A meta de 1 milhão movendo não foi atingida no registro antigo. |
| D4 | Ragdoll, veículo e corpo cinemático: onde ficam? | **Decidido por João em 24/12:** o recurso nasce na biblioteca (Newtoon); o editor só usa. `trigger` é chamada de script, não zona na cena. | O editor não tem regra própria para isso. Sem build do editor ainda. |
