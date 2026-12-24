# Processo 003 — Newtoon: tamanho e honestidade da API

Aberto em 23/12/2026. Commit-base `a0d1326`; nenhum arquivo do réu tem mudança local.

## 1. Pedido do João

"Verifique se ainda existem monólitos. Mande o juiz analisar o newtoon e o spriteui."

## 2. Réu

Pasta `third_party/Newtoon`, só estes arquivos:

- `include/tool/physics/newtoon_world.hpp` (2.742 linhas): passo de simulação, colisão, solver, ilhas, sono e consultas.
- `include/tool/physics/newtoon_types.hpp` (439), trecho `Joint` (linha 395 em diante).
- `include/tool/physics/newtoon_modules.hpp` (191): ragdoll, veículo, tecido, ossos.
- `README.md`: o que a biblioteca promete.

Fora do processo: `newtoon_2d.hpp`, BVH, cascos, física na GPU (plano 13) e o editor.

## 3. Acusações

| # | Acusação | Prova |
|---|---|---|
| A1 | Monólito: 2.742 linhas num cabeçalho, contra 1.200 | `python tools/leis/check_laws.py`; `tools/leis/baseline.json`, lei 13 |
| A2 | Funções gigantes | `Step` tem 678 linhas (`newtoon_world.hpp:851`), `PrepareBodies` 182 (`:604`), `SolveIslandsHybrid` 151 (`:2389`), `SolveBatch4AoSoA` 127 (`:2197`), `BoxBox` 111 (`:1658`), `BuildSimdBatches` 102 (`:2023`), `UpdateIslandsAndSleepDense` 101 (`:2542`) |
| A3 | O README promete "Solver: juntas", mas `Joint` só existe como estrutura | `git grep -n "Joint" third_party/Newtoon/include`: só `newtoon_types.hpp:395-397` em diante; nenhuma leitura no solver |
| A4 | O README lista ragdoll, veículos, tecido, física esquelética e ossos. Conferir se cada um tem uso fora dos testes e se o teste prova o comportamento | `git grep -n "RagdollController\|VehicleSolver\|XPBDClothAndHairSolver\|SkeletalPhysicsSolver\|DynamicBone"` |
| A5 | O README fala em 65 testes | Contar com `out/bin/Release/tool_physics_tests.exe` |

## 4. Leis em jogo

1 e 7 (pronto de verdade), 13, 14 e 34 (tamanho), 18 (exposição ao jogo), 30, 39 (código morto), 47 e 55 (testes), 74 (medir), 136 (falha engolida). O Juiz pode acrescentar outras.

## 5. Defesa

O tamanho é dívida conhecida e congelada. O passo é sensível a desempenho: dividir sem medir pode piorar o tempo. A falta de solver de juntas já está no plano 04. Nada disso justifica o README.

## 6. Plano proposto para a correção (é isto que se julga)

1. README: tirar "juntas" e dizer o estado de cada módulo.
2. Dividir `newtoon_world.hpp` por fase, um arquivo por vez, sem mudar comportamento: consultas; geração de contatos (`BoxBox` e irmãs); solver SIMD; ilhas e sono; o que sobra é o orquestrador. `Step` vira uma função que chama uma função por fase.
3. A cada arquivo: teste de determinismo e `tool_physics_tests` iguais; banco de física antes e depois.

## 7. Critérios de aceite do plano

Nenhum arquivo acima de 1.200 linhas; nenhuma função acima de 100; determinismo bit a bit igual ao de antes; tempo do passo dentro de 3%.

## 8. Não verificado

Tempo atual do passo neste build; uso real dos módulos especializados; qualidade de cada teste.

## 9. Quem pode editar

**Ninguém nesta sessão de julgamento.** O Juiz só julga. Pode rodar `tool_physics_tests` e o verificador de leis; não compila.

## 10. Perguntas ao Juiz

1. As acusações A1 a A5 procedem? Prova por arquivo e linha.
2. Há defeito de comportamento no réu, e não só de tamanho? Só com prova.
3. O plano da seção 6 tem lacuna? A ordem dos cortes está certa, dado quem usa quem dentro da classe?

## 11. Sentença (23/12/2026) e conferência

**Réu: REPROVADO. Plano da seção 6: REPROVADO.** Quem coordena conferiu cada ponto abaixo no código.

| # | Veredito | Conferência |
|---|---|---|
| A1 | Procede | 2.742 linhas. O verificador sai com 0 só porque a dívida está congelada |
| A2 | Procede, e faltava uma | `PreSolveDense` (`newtoon_world.hpp:1913`) tem 91 linhas. São oito funções acima de 80, o limite da lei 34. O critério de 100 da seção 7 estava errado |
| A3 | Procede | Ninguém lê `Joint`. README corrigido |
| A4 | Procede | `RagdollController`, `VehicleSolver` e `WheelCollider`: nenhum uso e nenhum teste. Tecido/cabelo (XPBD) e ossos: só testes usam. README corrigido |
| A5 | Procede | São 67 testes, não 65. README corrigido |

**Defeito de comportamento:** nenhum provado. O Juiz não leu o miolo do `Step` linha a linha. Suspeita dele, sem prova: `RagdollController::Enable` muda a massa e não a inércia; ninguém chama essa função.

**Lei 92:** o monólito não estava no plano 14. Agora está (seção 4, ordem 13).

## 12. Plano, segunda versão (ainda não julgada; não entra em produção)

1. **Antes de cortar:** gravar o hash do estado de `test_newtoon_determinism` (600 corpos, 180 passos) e três rodadas de `tool_physics_boxes_bench` com 1.000 e 3.000 caixas; anotar a variação entre rodadas.
2. **Como dividir:** a classe continua uma só. Cada fase vira um cabeçalho `newtoon_world_<fase>.hpp` com funções membro definidas fora da classe. O estado interno continua privado e no mesmo lugar, então a memória não muda.
3. **Ordem:** consultas (`Raycast`, `RayBody`, `RayShape`); preparação (`MakeShape`, `Prepare`, `PrepareBodies`); contatos (`Collide`, `BoxBox` e irmãs); solver (`BuildSolverStorage` até `FlushSimdImpulsesAndBodies`); ilhas e sono. Só depois o `Step`: broadphase, narrowphase, CCD e integração viram funções membro, uma por vez.
4. **Funções:** nenhuma acima de 80 linhas sem justificativa escrita ao lado (lei 34).
5. **A cada corte:** `tool_physics_tests` e `tool_tests` (que tem `test_physics.cpp`), hash igual ao gravado, tempo dentro da variação medida no passo 1, com teto de 3%.
6. **No fim:** `python tools/leis/check_laws.py --baseline`.
7. **`Joint`, ragdoll e veículo:** ficam. Ao dividir o arquivo, só mudam de lugar. Cada um ganha teste quando for implementado.

**Decisão do João (23/12/2026): manter** `Joint`, `RagdollController`, `VehicleSolver` e `WheelCollider`. São importantes para o futuro da engine. Não remover como código morto (exceção à lei 39).
