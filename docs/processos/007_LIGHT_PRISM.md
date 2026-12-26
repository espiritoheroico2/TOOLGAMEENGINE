# Processo 007 — Light Prism

Aberto em 24/12/2026. Commit-base `39955c9`; o réu não tem mudança local.

## 1. Pedido do João

"coloca o juiz para auditar o light prism"

## 2. Réu

- **A biblioteca** `third_party/LightPrism`: `include/`, `src/`, `shaders/`, `tests/`, `CMakeLists.txt`, `README.md`, `CHANGELOG.md`, `docs/`.
- **O shader da engine que usa a biblioteca:** `assets/shaders/hlsl/rt_lightprism.hlsl`.

Fora do processo: `engine/render/` (divisão no [plano 19](../planos/19_PLANO_DIVISAO_DE_ARQUIVOS_E_REVISAO_DAS_LEIS.md)), as telas do editor e as decisões que o João já deixou em espera (SDF, ReSTIR, froxels, atlas de sombra). Defeito visto ali vira denúncia.

## 3. Provas

Testes próprios da biblioteca compilados **fora do repositório** em 24/12/2026, Release, MSVC, com `LP_BUILD_TESTS` e `LP_BUILD_SOFT` ligados:

- `ctest`: **14 de 16 passam**. Falham `lp_probe_grid_tests` (4.013 falhas) e `lp_two_level_tests` (1 falha).
- `lp_two_level_tests`: `tests/test_two_level.cpp:140` exige mais de 100 acertos e houve 94. As comparações do mesmo caso dão 0 diferenças.
- `lp_probe_grid_tests`: as últimas falhas são em `tests/test_probe_grid.cpp:286` e `:290`. A saída termina em "canto com caixa: min 0.00, max 181451.27x, degrau 33365.96x".
- O compilador dá avisos C4834 (valor de retorno ignorado), C4244, C4324 e C4996. A origem de cada um não foi separada.

`python tools/shaders/check_mirror.py`: 24 shaders espelhados em `assets/shaders/lightprism`, 0 diferentes.

## 4. Acusações

| # | Acusação | Prova |
|---|---|---|
| A1 | Dois testes da biblioteca falham e o README diz, sem ressalva, que os 16 a validam | Seção 3; `README.md` ("Testes sem GPU") |
| A2 | Nenhum teste próprio roda na rotina da engine | `CMakeLists.txt:52-53` da raiz desliga `LP_BUILD_TESTS` e `LP_BUILD_SOFT`; `run_tests.py --completo` só cobre a SpriteUI |
| A3 | `ProbeGrid` e os shaders dele (`ProbeTrace`, `ProbeUpdateSH`, `ProbeRelocateClassify`, `ProbeGrid.hlsli`) sobraram do GI antigo, removido da engine em 23/12. São 745 linhas de C++ e perto de 1.240 de shader, copiadas também em `assets/`. Quem ainda usa a grade: três testes de `tests/test_render.cpp` (linhas 898, 1014 e 1072) | `git grep` em `engine`, `apps`, `assets` e `tools`; [plano 08](../planos/08_PLANO_GI_LIGHTPRISM_V2.md), etapa 2 |
| A4 | Funções acima de 80 linhas | C++: `ProbeGrid::Irradiance` 206, `ProbeGrid::UpdateOne` 202, `SoftRenderer` 106, `ProbeGrid::Recenter` 89, `ShadowAtlas::AllocateFrame` 87, `CreateComputePipeline` 85, `ComputeCsm` 83. Shader: `RtLightPrismCS` 252, `DdgiTraceDxr` 236, `DdgiTrace` 222 |
| A5 | `DdgiTraceDxr.compute.hlsl` inventa a direção da superfície atingida: a luz rebatida difere entre os dois modos de raio | BUG-040; plano 08, etapa 3 |
| A6 | Tabela "Roadmap" do README desatualizada: diz "HLSL não compilado" de shaders que a engine compila | `README.md`, "Roadmap" |
| A7 | Cinco cabeçalhos que só os testes usam: `MemoryBudget`, `Sdf`, `PlanarShadow`, `Vsm`, `Fog` | Busca por `#include` em `engine` e `apps` |

## 5. Leis em jogo

1, 5, 7, 13, 14, 34, 39, 46, 47, 55, 56, 66, 74, 92, 99, 113, 129, 136, 140. O Juiz pode acrescentar outras.

## 6. Defesa

- Nenhum arquivo da biblioteca passa de 1.200 linhas; o maior é `ProbeGrid.cpp`, com 745.
- O espelho dos shaders é conferido no `ctest` (`Shaders.Mirror`).
- A5 é conhecida e tem etapa escrita no plano 08.
- A7: SDF está em espera por decisão do João; os outros são parte pública da biblioteca. Sem uso não quer dizer sem valor, e ele não pediu remoção.
- As falhas de A1 já estavam no Bugcout como "reconferir" (BUG-057 e BUG-058). Agora estão provadas.

## 7. Plano (é isto que se julga)

Um passo por vez, em grupos de arquivos separados. Cada passo se desfaz sozinho, voltando os arquivos dele ao commit-base. **Dono:** quem coordena. **Entrada na fila:** depois dos itens B e C do [plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md).

| Passo | O que muda | Critério de aceite |
|---|---|---|
| 1 | **A1, dois níveis:** descobrir por que são 94 acertos e não mais de 100. Se a cena do teste tem poucos raios úteis, ela ganha mais raios; o limite não baixa | `lp_two_level_tests` passa, com mais de 100 acertos e 0 diferenças |
| 2 | **A1, sondas:** achar a causa do valor 181.451 vezes maior que a referência. Se for a biblioteca, corrige-se `ProbeGrid.cpp`; se for a referência do teste, corrige-se a referência | `lp_probe_grid_tests` passa sem mudar nenhum limite |
| 3 | **A2:** `tools/testes/` ganha um script igual ao da SpriteUI, chamado por `run_tests.py --completo` | O modo completo mostra 16 de 16; falha proposital, em cópia fora do repositório, é acusada |
| 4 | **A6 e README:** a tabela diz o que a engine usa hoje | Cada linha confere com o código |
| 5 | **A5:** é a etapa 3 do plano 08; não se repete aqui | O teste daquela etapa |
| 6 | **A4:** uma função por vez, só as que a engine usa: `RtLightPrismCS`, `DdgiTrace`, `DdgiTraceDxr`, `ComputeCsm`, `AllocateFrame`, `CreateComputePipeline` | Até 80 linhas; imagens iguais no `pass_snapshot_test` das três APIs; tempo de GPU dentro da variação de três medidas |

**A3 é decisão do João:** o `ProbeGrid` fica como referência de CPU ou vai para `C:\Notused`. Se sair, o passo 2 deixa de existir.

## 8. Não verificado

- Linux, macOS e outros compiladores; o backend próprio da biblioteca em placa de vídeo.
- A causa das falhas de A1.
- O GI na tela depois de 23/12.

## 9. Quem pode editar

**Ninguém nesta sessão.** O Juiz lê, julga e devolve a sentença no texto da resposta. Sem compilar, sem git que mude algo, sem abrir o editor e sem criar arquivo em lugar nenhum: outro trabalho está sendo escrito e compilado na mesma pasta.

## 10. Perguntas ao Juiz

1. A1 a A7 procedem?
2. Qual a causa provável das duas falhas de A1? Mostre arquivo e linha.
3. Há defeito de comportamento que os autos não citam? Só com arquivo, linha e a entrada que provoca. Comece por `ShadowAtlas.hpp`, `ClusterSystem.cpp`, `TwoLevel.hpp`, `Bvh.cpp` e `DdgiVolume.cpp`, que a engine usa.
4. O plano da seção 7 tem lacuna? Se tiver, escreva a frase que a fecha.

## 11. Sentença e conferência (24/12/2026)

**REPROVADO; plano REPROVADO por lacunas.** Nada do réu foi corrigido ainda.

| Acusação | Juiz | Conferência de quem coordena |
|---|---|---|
| A1 | Procede em parte. `lp_two_level_tests` tem 94 acertos e **0 diferenças**: a cena depois de compactar tem só um tetraedro e um cubo (`test_two_level.cpp:209-211`), poucos alvos. `lp_probe_grid_tests`: 4.013 falhas, causa não provada | Cena lida: confere. O defeito do primeiro é do teste, não da biblioteca |
| A2 | Procede | Confere |
| A3 | Em parte: `tests/test_render.cpp` ainda usa a grade | Confere; os autos já diziam |
| A4 | Procede | Contagem dos autos |
| A5 | Procede (`DdgiTraceDxr.compute.hlsl:103`) | É o BUG-040 |
| A6 | Procede | Confere |
| A7 | Procede, lista incompleta: faltam `ShadowAtlas` e `Restir` | Não conferi os dois |

**Defeito novo, D1 (BUG-280):** com duas vistas na tela (Scene e Game), o limite de luzes por região nunca se ajusta. `ClusterSystem.cpp:180` só aceita as estatísticas se a vista anterior for a mesma, e com duas vistas ela nunca é. Se faltar espaço, luzes somem em parte da tela. Confirmado por leitura; falta o teste. Correção: guardar as estatísticas por vista.

**Suspeita, D2:** `Bvh.cpp:273` corta o número da profundidade em 128, mas a árvore continua funda; a pilha da travessia (`:305`) poderia estourar. Ninguém construiu uma árvore assim ainda.

**Risco, D3:** `TwoLevel.hpp:118-124`, `Remove` pode compactar sozinho e mudar deslocamentos que o chamador guardou.

### Plano, segunda versão

| Passo | O que muda | Critério de aceite |
|---|---|---|
| 0 | Medir a base: tempo de GPU e imagem de `RtLightPrismCS`, `DdgiTrace` e `DdgiTraceDxr`, que o `pass_snapshot_test` não cobre | Três medidas por shader, guardadas no processo |
| 1 | D1: estatísticas por vista | Teste com duas vistas alternadas: falha hoje e passa depois |
| 2 | A1, dois níveis: mais objetos na cena compactada | De 94 para mais de 100 acertos, 0 diferenças; limite intacto |
| 3 | A1, sondas: achar a causa | De 4.013 falhas para 0 sem mudar limite. **Depende da decisão sobre A3** |
| 4 | A2: script chamado por `run_tests.py --completo`; opções `LP_BUILD_TESTS` e `LP_BUILD_SOFT` ligadas só nessa pasta de build | 16 de 16. Depende de 2 e 3 |
| 5 | D2: medir a profundidade com triângulos em tamanhos que dobram | Profundidade medida; se passar de 128, corrigir a construção |
| 6 | A6, README, CHANGELOG e BOOK | Cada linha confere com o código |
| 7 | A5: etapa 3 do plano 08 | O teste nomeado naquela etapa |
| 8 | A4: funções longas, uma por vez. `AllocateFrame` sai da lista: só os testes a usam | Até 80 linhas; imagem e tempo iguais aos do passo 0 |

**A3 continua sendo decisão do João**, sabendo que tirar a grade exige reescrever três testes de `tests/test_render.cpp`.

## 12. Atualização para julgamento da segunda versão do plano (25/12/2026 — v2, lacunas da sentença fechadas)

Correção expressa da defesa: o registro anterior errou ao dizer que D1 (`BUG-280`) já estava pronto (`statsSameView = haveLastView && lastViewKey == key;` em `ClusterSystem.cpp:180` é exatamente o defeito!), citou o arquivo inexistente `test_bvh.cpp` (os testes reais são `test_rt.cpp` e `test_bvh_flat.cpp`), e incluiu A5 (`BUG-040`), que é tecnicamente impossível só nos shaders sem o buffer de normais em `engine/render/src/ddgi_pass.cpp` (volta para a Etapa 3 do Plano 08).

| Item | Estado real / destino neste lote | Prova |
|---|---|---|
| D1 (BUG-280: estatísticas adaptativas com 2 vistas) | **A corrigir neste lote** | `third_party/LightPrism/src/Cluster/ClusterSystem.cpp:151,175-201`: com vistas A, B, A, B, `lastViewKey == key` é sempre falso e `AdaptBudget` nunca ajusta `maxIndices` |
| A1 (`test_two_level.cpp`: cena após compactar) | **A corrigir neste lote** | `third_party/LightPrism/tests/test_two_level.cpp:140,208-214`: apenas 2 objetos após `Compact()` (94 acertos < 100) |
| D2 (`Bvh.cpp`: profundidade real <= `kStackSize`) | **A corrigir neste lote** | `third_party/LightPrism/src/Rt/Bvh.cpp:41,139,273,329,365,415,450`: trunca `m_depth` sem limitar árvore; 4 pilhas `stack[kStackSize]` |
| A5 (BUG-040: `DdgiTraceDxr.compute.hlsl`) | **Retirado deste lote -> Etapa 3 do Plano 08** | HLSL SM 6.5 `RayQuery` não entrega vértices/normais; `engine/render/src/ddgi_pass.cpp:54-56,245-247` não liga buffer de normais (fora da competência de 007) |
| A3 (`ProbeGrid`) | **CONSULTA AO JOÃO (fora de edição)** | Manter `ProbeGrid` e corrigir 4.013 falhas, OU mover para `C:\Notused` e reescrever 3 testes em `tests/test_render.cpp` |

### Escopo liberado para julgamento e implementação neste lote (somente D1, A1 e D2)

1. **D1 (`ClusterSystem.cpp` + `tests/test_cluster_system.cpp`):** guardar estado adaptativo por `ViewKey` (`budgetOverride`, `calmFrames`, `lastClusters`, `lastMaxIndices`) e, no início de `Execute`, consumir `ReadbackStats` aplicando-o à vista `lastViewKey` que produziu aquele readback **antes** de `UpdateGrid(cam)` trocar `grid` para a nova vista. Adicionar teste alternando duas vistas (`640x360` e `1280x720`) com `requestedIndices > maxIndices` e provando que ambas crescem o orçamento.
2. **A1 (`tests/test_two_level.cpp`):** em `TestRevisionAndCompaction`, instanciar mais objetos das BLAS vivas após `Compact()` para ultrapassar 100 acertos com 0 divergências, mantendo `CHECK(hits > 100)` intacto.
3. **D2 (`src/Rt/Bvh.cpp` + `tests/test_rt.cpp`):** forçar nó folha em `BuildSah` (`:41`) e `CollapseLbvh` (`:139`) quando `depth >= kStackSize` (garantindo profundidade real <= 128 sem perder triângulos), adicionar guarda defensiva `sp < kStackSize` nas 4 travessias (`:329`, `:365`, `:415`, `:450`), e adicionar teste em `tests/test_rt.cpp` com > 150 triângulos sobrepostos em progressão geométrica (`1.08^i`), provando `MaxDepth() <= 128` e 0 divergências contra `IntersectBruteForce`.
4. **Arquivos liberados após `APROVADO`:** `third_party/LightPrism/src/Cluster/ClusterSystem.cpp`, `third_party/LightPrism/tests/test_cluster_system.cpp`, `third_party/LightPrism/tests/test_two_level.cpp`, `third_party/LightPrism/src/Rt/Bvh.cpp`, `third_party/LightPrism/tests/test_rt.cpp`.
5. **Leis aplicáveis:** 1, 13, 14, 34, 37, 47, 56, 74, 113, 129, 136.
6. **Critérios de aceite:** nenhuma lacuna em D1, A1 e D2; todas as funções alteradas <= 80 linhas; 3 testes de regressão escritos; `python tools/leis/check_laws.py` sai com 0.
7. **Denúncias fora deste lote:** `assets/shaders/hlsl/rt_refl.hlsl` (normal inventada -> Plano 08 Etapa 3) e `TwoLevel.hpp:296,328` (guarda defensiva em `TraceBlas`/`TraceTlas` para `TlView` externo).
8. **Não verificado:** compilação, execução de `lp_*_tests`, medição GPU do passo 0 e A3 (`ProbeGrid`, aguardando decisão do João).
9. **Como reverter:** desfazer somente as linhas nos 5 arquivos liberados acima.

