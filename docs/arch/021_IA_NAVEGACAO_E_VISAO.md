# 021: IA, navegação e visão

**Autor:** Architech. **Data:** 30/12/2026. **Situação:** proposta, sem código. **Processo:** 116. **Base:** [020](020_SINTAXE_INTUITIVA_ARQUITETURA.md) (ordem das etapas do João), `engine/ai`.
Nada foi compilado, executado ou medido aqui. Onde há número novo, é proposta. A biblioteca é **estendida**, não duplicada.

## 1. Inventário do que já existe

| Já faz | Onde |
|---|---|
| Passo fixo de 1/60 s, até 3 ticks por quadro, excesso contado | `engine/ai/include/tool/ai/systems.hpp:391-403` |
| Componentes POD: pose, direção, caminho, patrulha, perseguição, trilha, tráfego | `components.hpp:15-31` |
| Patrulha (laço, vai e volta, uma vez) e caminho por pontos | `systems.hpp:106-162` |
| Perseguir com distância de parada e de desistência | `systems.hpp:165-176` |
| Seguir trilha do líder | `systems.hpp:179-219` |
| Separação entre pedestres pela grade, aceleração limitada | `systems.hpp:222-252` |
| Corredor de 0,8 m em torno do caminho | `systems.hpp:269-279` |
| Trânsito: grafo de pistas, cruzamento, IDM | `systems.hpp:293-355`, `lane_graph.hpp`, `arbiter.hpp` |
| Grade densa XZ, célula de 4 m, consulta 3x3 | `spatial_grid.hpp:39-61` |
| Determinismo entre números de threads e hash de estado | `systems.hpp:2-3`, `:425-440` |
| Ligação ao editor, Play/Stop, `Transform` | `apps/editor/wb_ai_runtime.hpp:16-60`, `editor_play_lifecycle.cpp:176` |
| Fora da biblioteca: Tool `FollowTarget` (cola no alvo, atravessa parede) | `apps/editor/editor_play.cpp:362`, `follow_target_cache.hpp:37` |

| Não faz | Evidência |
|---|---|
| Fuga | não há componente nem sistema |
| Desvio de obstáculo estático | `steer` só olha outros agentes (`systems.hpp:230`) |
| Altura: rampa, degrau, queda, pulo | `integratePeds` só muda `x` e `z` (`:268-286`) |
| Percepção (radar, cone, parede) | `chase` conhece o alvo sempre (`:169`) |
| Busca de caminho | `AgentPath` recebe pontos prontos; `flowFieldId` reservado (`components.hpp:20`) |
| Uso fora do World Builder | os agentes são criados por `world_builder_cmds.hpp:130-175`; sem `bind` não há tick (`wb_ai_runtime.hpp:47`) |

Medido antes (documentos, não repetido): 300 carros e 1.200 pedestres, `aiTickMs` 1,968 (`docs/referencia/CHANGELOG.md:420`) e 2,223 em outra condição (`:386`; auditoria finalizada 01). Extrapolação linear, **não medida**: 10 mil agentes dariam cerca de 13 a 15 ms por tick.

## 2. Corda proposta

```mermaid
flowchart LR
  A["Agentes (SoA)"] --> G["Grade (1x por tick)"]
  G --> P["Percepcao: radar e cone, fatia 1/N"]
  P --> R["Lote de raios (paralelo, so leitura da Newtoon)"]
  R --> D["Decisao: estado e desejo, fatia 1/N"]
  D --> S["Desvio e separacao (todo tick)"]
  S --> M["Movimento e chao"]
  M --> T["Transform so de quem mudou"]
```

Entre o passo da física e o próximo, a Newtoon só é lida: as consultas são `const` e usam pilha local (`newtoon_world_query.hpp:8`, `newtoon_bvh.hpp:127`). Que rodem em paralelo sem estado escondido é **leitura**, a confirmar na IA2.

## 3. Desenho de custo (prioridade máxima)

| Regra | Como |
|---|---|
| SoA | arrays quentes em `AiWorld` (x, y, z, vx, vz, estado), como `pedX/pedZ/pedR` já fazem (`systems.hpp:43`, `:94-100`). Componentes continuam donos do salvamento e do snapshot |
| Nada aloca após aquecer | regra já escrita (`:3`) |
| Fatias | decisão e percepção a 10 Hz (`(indice + tick) % 6 == 0`); longe do ponto de interesse, 2 Hz. Movimento a 60 Hz. Fatia por **índice**, nunca por orçamento de tempo, senão perde o determinismo |
| Lote de raios | os sistemas enfileiram `RayReq{origem, direcao, alcance, mascara}`; um só `parallelFor` resolve; resultado lido no mesmo tick. Teto por tick, fila em rodízio. `parallelFor` aninhado roda em série (`parallel.hpp:105`) |
| Grade | `forRadius(x, z, r, max, fn)` novo, com teto de vizinhos, para o radar. Separação ganha teto (hoje percorre todos da célula) |
| `Transform` | escrever só quem andou. Hoje todos são marcados (`wb_ai_runtime.hpp:18-23`); acima de 4.096 mudanças a janela do ECS satura (`world.hpp:54`) e matrizes e Entity Manager voltam à varredura total (`editor_hier.cpp:119`) |
| Ordenar | `buildGrid` só ordena se preciso (`:92`); manter |

## 4. Comportamentos

**Radar:** alvos de uma máscara dentro de `raio`, pelo grid; devolve os K mais próximos (K até 8), empate pelo menor índice.
**Cone de visão:** `alcance`, `meio-ângulo`, `altura`. Ordem do mais barato ao mais caro: distância ao quadrado, depois produto escalar com o `yaw` (sem `acos`), depois altura, por fim **um raio** até o alvo para a parede. Visto guarda `ultimaPosicao` e o tick.
**Perseguir:** alvo visto, vai até ele; perdido, vai à última posição; depois de `memoria` segundos, volta à patrulha.
**Fugir:** 8 direções pontuadas (afasta da ameaça, livre de parede); histerese para não tremer. Encurralado: para e avisa o estado.
**Patrulhar:** a rota de hoje, mais desvio.
**Desvio local:** 3 raios curtos (frente e laterais) por decisão; se bloqueado, escolhe entre 8 direções a livre mais próxima do desejo e a mantém por um tempo.
**Chão:** um raio para baixo por tick perto do ponto de interesse, a cada 6 ticks longe; interpola `y`.

### Limites (propostas, todos configuráveis)

| Limite | Valor | Teste de física |
|---|---|---|
| Degrau subido andando | até 0,4 m | raio para baixo à frente |
| Inclinação | até 45 graus (`normal.y >= 0,7`, o mesmo corte de `newtoon_2d.hpp:581`) | normal do chão |
| Pulo sobre obstáculo | altura até 1,2 m e profundidade até 1,5 m, `v = sqrt(2gh)` (cerca de 4,9 m/s) | raio baixo bate, raio alto passa, há chão do outro lado |
| Queda | até 3 m; acima disso é borda e o agente não vai | raio para baixo à frente |

Agente continua **cinemático** (pose, não corpo rígido): milhares de corpos acordados custariam o solver. Quem precisa ser empurrado vira corpo por opção, fora deste plano.

## 5. Determinismo

Garantido entre 1 e N threads na mesma máquina e binário: cada agente escreve só o próprio dado, lê o congelado do tick anterior, raios não dependem de ordem, casts desempatam pela menor entidade (`newtoon_world_cast.hpp:244-266`). O empate do `Raycast` comum depende da ordem da árvore: conferir na IA2. **Não** é garantido entre CPUs ou compiladores diferentes (ponto flutuante). Estado novo (memória de alvo, pulo em curso) entra no `stateHash` e no snapshot do Play (`wb_ai_runtime.hpp:87-117`).

## 6. Quando o desvio local não basta

Labirinto, parede em U, porta atrás do agente, vários andares: o desvio local prende. Sinal: `preso` (andou menos de 0,5 m em 2 s) exposto ao script e contado em `AiStats`.

| Opção | Quando | Juízo |
|---|---|---|
| Pontos de rota postos pelo criador (já existe) | agora | cobre patrulha em labirinto |
| Grade de ocupação 2,5D cozida dos corpos estáticos, com campo de fluxo por alvo (usa o `flowFieldId` reservado) | etapa IA7 | melhor para multidão: um cálculo por alvo serve a todos |
| Malha de navegação (por exemplo Recast) | depois, plano próprio | dependência nova, cozimento e várias camadas; só com jogo que precise |

## 7. Ligação com o criador

A E3c do plano 020 (`chase` em linha reta no `easy.hpp`) segue como está: simples, sem ABI. A IA desta biblioteca chega ao script depois, por componente `Agente` e chamadas sobre ele (nomes são do Flow), com ABI no próximo número livre após 21, registrado no 020. Para isso o runtime deixa de se chamar `wb` e passa a ligar em qualquer cena com agente, calculando a caixa da grade no Play.

## 8. Etapas

Cada uma: teste vermelho antes, medição antes e depois, Release, mediana de 3, métrica p99 por sistema, com o relógio do próprio `tool_ai_bench` (seção 10). Cena: chão 200x200 m, 200 obstáculos, semente fixa. Reverter: um commit por etapa. Executável novo sem janela: `tool_ai_bench` (1 mil, 10 mil, 50 mil).

| # | Entrega | Teste nomeado | Critério (proposta) |
|---|---|---|---|
| IA0 | bancada e linha de base do que existe; `AiTick` separado por sistema | `ai_bench_baseline_is_deterministic` | 3 corridas com menos de 5% de variação; números gravados |
| IA1 | SoA quente, `Transform` só do que mudou, teto de vizinhos | `ai_idle_agents_write_no_transform`; hash igual antes e depois em cena antiga | 10 mil: não piora a IA0; parados não saturam a janela |
| IA2 | lote de raios paralelo | `ai_ray_batch_matches_serial_1_to_8_threads` | 10 mil raios: ganho medido com 4 threads ou mais; senão, registrar e manter em série |
| IA3 | radar e cone com parede, fatias | `ai_cone_does_not_see_through_wall`, `ai_radar_returns_nearest_k` | custo extra: 1 mil até 0,3 ms; 10 mil até 2 ms; 50 mil até 8 ms |
| IA4 | perseguir com memória, fugir, desvio local | `ai_chaser_goes_around_box`, `ai_flee_leaves_corner` | total: 1 mil até 1 ms; 10 mil até 6 ms |
| IA5 | chão, degrau, rampa, queda | `ai_climbs_30_refuses_60`, `ai_steps_0_4`, `ai_stops_at_ledge` | 10 mil até 8 ms |
| IA6 | pulo sobre obstáculo baixo | `ai_jumps_1m_wall_not_2m` | 10 mil até 8 ms |
| IA7 | grade de navegação e campo de fluxo | `ai_maze_reaches_goal` | cozimento 200x200 m até 500 ms; 10 mil no mesmo alvo até 8 ms |
| IA8 | componente no editor, script e blocos (com Flow e Painter) | `editor_agent_play_stop_restores_hash` | sem piora nas etapas anteriores |

**50 mil a 60 quadros é alvo sem prova.** Se a IA4 passar do teto, a saída é movimento a 30 Hz para agentes longe e pose interpolada, medida antes de adotar. Atenção: com tick acima de 16 ms o acumulador roda até 3 por quadro (`systems.hpp:392`) e piora o próprio quadro; a IA0 mede e a IA1 limita a 1 nesse caso.

## 9. Não verificado

Custo de um raio na Newtoon com muitos corpos; segurança das consultas em paralelo; `lane_graph.hpp` e `arbiter.hpp` lidos só pelo uso; obstáculos móveis (o desvio local os vê pelo raio, a grade da IA7 não); IA 2D (fora deste plano); limites da seção 4 nunca testados em jogo.

## 10. Respostas à primeira sentença (30/12, vale sobre o texto acima)

**Alvo que some:** o alvo é lido por índice e geração. Apagado ou desativado no meio do quadro, ele vale até o fim do tick já congelado; no tick seguinte o agente esquece o alvo, zera a memória dele (não vai à última posição de quem deixou de existir) e volta à patrulha, ou para se não tiver rota. Teste: `ai_target_removed_mid_tick`.

**Arquivos (leis 13 e 15):** `systems.hpp` só recebe a chamada das etapas. Código novo em `perception.hpp`, `avoidance.hpp`, `ground.hpp` e `flow_field.hpp`, na mesma pasta. `tool_ai` continua dependendo só de `tool_ecs`: os raios entram por uma função que recebe o lote inteiro (`RayBatchFn`), ligada à Newtoon por `wb_ai_runtime.hpp`. Os testes usam um mundo falso de caixas. Nenhum tipo da Newtoon chega à IA nem ao script (lei 18).

| Etapa | O que muda |
|---|---|
| IA0 | `tool_ai_bench` usa `std::chrono::steady_clock` por sistema, lido em volta de cada chamada, e calcula p50 e p99 ele mesmo; não depende do profiler do editor. Mede só com o PC sem build |
| IA1 | são dois limites diferentes, os dois valem: 4.096 escritas saturam a janela do ECS (`world.hpp:54`); acima de `max(2048, n/8)` o editor refaz todas as matrizes (`editor_hier.cpp:115`) |
| IA2 | raio que não coube no tick fica na fila e conta em `AiStats::raysDeferred`; fila cheia conta em `raysDropped` e avisa uma vez com `TOOL-` |
| IA3 | a grade de hoje só tem pedestres. O radar usa uma segunda grade, com posição, máscara e índice de quem pode ser visto. `forRadius` visita todas as células que o raio cobre |
| IA5 | corte da rampa em `normal.y >= 0.7071` (45 graus). Dos dois lados: rampa de 44 sobe e de 46 recusa; degrau de 0,39 m sobe e de 0,41 m recusa; queda de 2,9 m aceita e de 3,1 m recusa |
| IA6 | muro de 1,19 m pula e de 1,21 m recusa; obstáculo com 1,49 m de profundidade pula e com 1,51 m recusa |
