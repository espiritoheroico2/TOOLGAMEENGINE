# 13 — Newtoon na GPU (experimento, desligado por padrão)

> Reestruturado em 23/12/2026 no [modelo de plano](MODELO_DE_PLANO.md). Base: [estudo](../estudos/NEWTOON_GPU.md). Tabelas de buffers, passes e interface estão na [versão antiga](../finalizados/planos_antes_2026-12-23/13_PLANO_NEWTOON_GPU.md). Está **fora da fila** do [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). Conferido lendo o código; nada foi rodado.

## 1. Objetivo

Ter milhares de corpos simples sem pesar na CPU. Com a opção desligada, o jogo fica exatamente como hoje.

## 2. É necessário?

**Ainda não se sabe.** A fase 0 decide. Se a CPU já bastar para a cena que o usuário quer, o plano para.

| O que já foi medido (RX 6500 XT, estudo) | 10 mil esferas | 100 mil esferas |
|---|---|---|
| Protótipo na GPU, sem esperar, Vulkan | 0,23 ms | 2,22 ms |
| Newtoon na CPU | cerca de 9,3 ms | cerca de 56,9 ms |

A comparação não é justa: o protótipo só tem esferas iguais, sem rotação, sem repouso, sem raycast e sem eventos. Com caixas empilhadas, o Newtoon levou cerca de 3,5 ms (1.000) e 5,9 ms (3.000). Falta medir a GPU **junto com o render**.

## 3. Estado real

| Item | Situação |
|---|---|
| `engine/physics_gpu`, opção na interface | Não existem |
| Protótipo de esferas | `tests/gpu_sphere_physics_bench.cpp`, sem `add_test` |
| Versão dividida CPU/GPU | Testada e descartada (`tests/hybrid_physics_bench.cpp`) |
| Determinismo da CPU | Há teste com 600 corpos (`tests/test_newtoon_determinism.cpp`) |
| Zonas de física no Profiler | Existem (`Physics simulation` e subzonas) |

## 4. Fora do escopo

Melhorias do Newtoon na CPU (dormir pilhas, alocações, AVX2): [plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md) e seção 10 do estudo. Tecido e cabelo: [plano 17](17_PLANO_CABELOS.md). Eventos da GPU para scripts: não planejado.

## 5. Depende de

Plano 14 concluído, decisões D1 e D2, e o resultado de cada portão.

## 6. Etapas e portões

| Ordem | Fase | Tam. | Vai se | Não vai se |
|---:|---|---|---|---|
| 1 | **0a. A CPU basta?** | P | Física passa do teto de D2 na cena alvo | Cabe no teto: **o plano para** |
| 2 | **0b. Sobra GPU?** | P | Folga de 1,5 ms ou mais no p95 | Sem folga: a física pioraria o FPS |
| 3 | 1. Solver com qualidade, só em `tests/` | G | Atende tempo e qualidade | Passa de 4 ms depois de otimizar |
| 4 | 2. Módulo e desenho | G | Sombra e culling corretos, sem vazamento | Quebra o caminho normal do Entity Manager |
| 5 | 3. Botão | M | Desligado é igual a antes | — |

Guardadas: 3b (`Simulate on` por objeto e limite de corpos), só se alguém precisar escolher; 4 (terreno), só com uso real.

## 7. Decisões do usuário

| Decisão | Recomendação | Consequência |
|---|---|---|
| D1. Que corpos vão para a GPU | Só **visuais** (detritos, com emissor próprio), como o estudo | A alternativa do plano antigo classifica `PhysicsComp`: mais automática, mas scripts e raycast deixam de ver corpos do jogo sem o usuário pedir |
| D2. Cena alvo e teto de CPU | 5 mil corpos ativos; física até 3 ms no p95 | Define se o plano continua |
| D3. Levar ao pilar "escala comprovada" (lei 4) | Só depois da fila do plano 14 | Enquanto isso, nada de código |

## 8. O que o botão promete

`Newtoon on GPU (experimental)`, em Settings > Physics, desligado. A escolha vale do Play ao Stop. O painel diz: corpos da GPU não são vistos por scripts, raycast nem triggers; não empurram os da CPU; não entram no ray tracing na primeira versão; não podem ser selecionados no Play. Sem compute (modo CPU ou OpenGL, que não tem compute no renderizador), o botão fica desabilitado com o motivo.

## 9. Fichas

### F0. Medir (portões 0a e 0b)

| Campo | Conteúdo |
|---|---|
| Objetivo | Responder "vai" ou "não vai" aos dois portões |
| Por que agora | Sem estes números, todo o resto é aposta |
| Arquivos | Nenhum da engine muda. Usa `ecs.spawn ... physics=1`, `perf.snapshot`, `perf.bench` e o protótipo |
| Passos | 1. **Usuário confirma o Radeon Anti-Lag desligado** (ligado, a cena Main caiu de cerca de 125 para 43 FPS). 2. Cena alvo com 1, 3, 5 e 10 mil corpos. 3. Zona de física no p50 e p95, com corpos acordados e depois dormindo, duas rodadas. 4. Aplicar o portão 0a. 5. Se passar: rodar o protótipo junto com a cena Main e medir a folga |
| Testes | Não se aplica: só medição |
| Medição | D3D12 e Vulkan. Antes: tabela da seção 2, que não separa corpos acordados na mesma cena |
| Aceite | Tabela no estudo e decisão escrita |
| Riscos | Caixas que dormem escondem o custo; medir os dois estados |
| Como reverter | Não se aplica |
| Leis | 4, 74, 79 |

### F1. Solver com qualidade

| Campo | Conteúdo |
|---|---|
| Objetivo | Esfera e caixa com rotação, atrito e repouso, no chão e em caixas estáticas |
| Por que agora | Só depois de F0 dizer "vai" |
| Arquivos | Só `tests/`: novo `tests/physics_gpu_test.cpp` e shaders do protótipo |
| Passos | 1. Testes de sanidade. 2. Grade por hash. 3. Contatos Jacobi/XPBD com subpassos ([artigo XPBD](https://matthias-research.github.io/pages/publications/XPBD.pdf); o PDF não pôde ser lido nesta revisão: não verificado). 4. Rotação e atrito. 5. Caixas. 6. Repouso por corpo. 7. Somas em ponto fixo, como no protótipo. 8. No máximo 8 storage buffers por pipeline no Vulkan AMD |
| Testes | Sem NaN; nada atravessa o chão; 3 execuções idênticas sem estouro de contatos; sobreposição até 5% (esferas) e 2% (caixas); 90% dormindo em 5 s. Falham antes: com 10 mil esferas o protótipo tem 6,4% de sobreposição, e não tem caixas |
| Medição | 10 mil corpos em até 3 ms, D3D12 e Vulkan, com validação |
| Aceite | Todos os testes e a meta; senão, parar acima de 4 ms |
| Riscos | Pilhas altas ficam moles; o alvo é quantidade, não torres |
| Como reverter | Apagar o teste; a engine não mudou |
| Leis | 75, 103 |

### F2. Módulo e desenho

| Campo | Conteúdo |
|---|---|
| Objetivo | `engine/physics_gpu` desenhando 20 mil corpos sem leitura de volta |
| Por que agora | Só depois de F1 |
| Arquivos | Novo `engine/physics_gpu`; `entity_manager.hpp` e a cópia na GPU; culling e sombras. O Newtoon não passa a depender de GPU |
| Passos | 1. **Fechar o contrato lendo o código.** Hoje o Entity Manager remove trocando com o último, então o índice denso muda: é preciso uma faixa reservada ou uma tabela. 2. A sincronização da CPU pula a faixa. 3. A GPU grava instâncias e limites de culling. 4. Barreiras entre física, culling e desenho. 5. Interpolar entre a pose anterior e a atual. 6. Cenário e até 512 cópias cinemáticas |
| Testes | `physics_gpu_slot_survives_removal`; corpo em movimento continua visível e com sombra; 20 ciclos de Play/Stop sem crescer memória. Falham antes: o módulo não existe |
| Medição | 20 mil corpos em até 2 ms por passo com 90% dormindo; registrar também todos acordados. Sem compute assíncrono, divide a fila com o desenho |
| Aceite | Imagem certa em D3D12 e Vulkan; cena sem corpos de GPU igual a antes |
| Riscos | Corpo sumir por limite de culling antigo; contatos demais: descartar, contar e avisar com `TOOL-xxx` |
| Como reverter | Módulo fora do build; faixa reservada vazia |
| Leis | 16, 28, 45, 68 |

### F3. Botão

| Campo | Conteúdo |
|---|---|
| Objetivo | Ligar e desligar pelo usuário, com contadores |
| Por que agora | O botão só entra quando fizer efeito de verdade |
| Arquivos | `project.hpp` (`PhysicsSettings`, chave `gpuEnabled`), `settings_panel.hpp`, console `settings.get/set`, tradução. Novo arquivo para a classificação |
| Passos | 1. Teste de cena antiga. 2. Chave, ausente = desligado. 3. Caixa em Settings com o texto da seção 8. 4. Contadores lidos com atraso. 5. Excedente e falta de suporte ficam na CPU, com aviso |
| Testes | `physics_gpu_old_scene_is_off`; um teste por motivo de exclusão (código puro); botão desabilitado em OpenGL. Falham antes |
| Medição | Ligado e desligado: média, p99, GPU e memória, 3 rodadas. Desligado: igual a antes, dentro da variação |
| Aceite | Contadores batem com a GPU; OpenGL cai para a CPU com aviso; MCP lê a chave |
| Riscos | Usuário achar que o jogo quebrou: o painel explica os limites |
| Como reverter | Opção desligada é o padrão |
| Leis | 7, 28, 67, 126 |
