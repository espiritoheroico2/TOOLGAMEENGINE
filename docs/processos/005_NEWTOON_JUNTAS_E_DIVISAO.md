# Processo 005 — Newtoon: divisão feita, juntas, ragdoll e veículo prontos

Aberto em 23/12/2026, depois do [003](003_NEWTOON.md) (réu e plano reprovados). Commit-base `a0d1326`; as mudanças estão na pasta, sem commit.

## 1. Pedido do João

"Então finalize esses recursos. Faça testes com eles no final. Faça melhorias no Newtoon com base na análise do Juiz e melhore ele até ter a aprovação." Os recursos são juntas, ragdoll e rodas. Depois: "falo de testes praticos", como juntar objetos, montar um ragdoll de formas primitivas e um carro com cubo e cilindro.

## 2. Réu

- `third_party/Newtoon/include/tool/physics/`: `newtoon_world.hpp` e os oito `newtoon_world_*.hpp`; `newtoon_joints.hpp`, `newtoon_vehicle.hpp`, `newtoon_ragdoll.hpp`, `newtoon_types.hpp`, `newtoon_modules.hpp`; as funções `Step` de `newtoon_2d.hpp` e `ConvexCollide` de `newtoon_convex.hpp`.
- `third_party/Newtoon/README.md`.
- `tests/test_newtoon_kinematic.cpp`, `_joints.cpp`, `_vehicle.cpp`, `_ragdoll.cpp`.

Fora do processo: a ligação com o editor (`apps/editor/physics_link*`), a física na GPU (plano 13) e os documentos gerais, que serão atualizados depois do build.

## 3. O que cada acusação do 003 virou

| # | Antes | Agora |
|---|---|---|
| A1 | `newtoon_world.hpp` com 2.742 linhas | Nove arquivos; o maior tem 678 linhas |
| A2 | Oito funções acima de 80 linhas | Nenhuma nos arquivos do réu. `Step` do 2D (265) e `ConvexCollide` (112), que os autos do 003 não citavam, também foram divididas |
| A3 | `Joint` era só uma estrutura | Junta fixa, dobradiça e bola, com limite, motor, quebra e mola |
| A4 | Ragdoll e veículo sem uso e sem teste | Implementados dentro do passo, com testes. XPBD, `SkeletalPhysicsSolver` e `DynamicBone` seguem só com teste, e o README diz isso |
| A5 | README com número errado | 101 testes, contados na saída do programa |

## 4. Provas

| Prova | Como repetir | Resultado |
|---|---|---|
| Testes de física | `C:/Users/espir/AppData/Local/Temp/claude/s/810860203891/scratchpad/nt/out_new_suite/t.exe` (já compilado com o código atual) | 101 testes, 0 falhas |
| Versão independente da engine | `C:/Users/espir/AppData/Local/Temp/claude/s/810860203891/scratchpad/nt/out_new_sta/t.exe` | 0 falhas |
| Compila como C++17 | Mesmo teste com `/std:c++17`, sem arquivos da engine | 0 erros, 0 falhas |
| Mesmo resultado 3D | `out_old_golden/t.exe` contra `out_new_gold/t.exe`, na mesma pasta `nt` | Hash igual em 4 cenas (pilha, ilhas, misto, LOD) |
| Mesmo resultado 2D | `out_old_g2/t.exe` contra `out_new_g2/t.exe` | Hash igual em 3 cenas |
| Tempo | Os mesmos quatro programas, três rodadas alternadas | Diferença dentro da variação entre rodadas. Pilha: 5,7 / 6,3 / 5,8 ms antes e 5,5 / 5,5 / 5,6 depois |
| Leis medidas por ferramenta | `python tools/leis/check_laws.py` | 0 pioras; `newtoon_world.hpp` saiu da dívida |

## 5. Defeitos achados e corrigidos, com teste que falhava antes

| Defeito | Teste |
|---|---|
| Estático contra cinemático derrubava o programa (já existia antes) | `test_newtoon_kinematic.cpp` |
| Direção positiva virava para a esquerda | `test_newtoon_vehicle.cpp` |
| Carro e chão dinâmico não dormiam juntos | `newtoon_vehicle_and_dynamic_ground_sleep_together` |
| Carro capotava sozinho em curva rápida, em chão plano. **Só o teste prático achou** | `newtoon_vehicle_does_not_roll_over_in_a_fast_turn` |

O teste do capotamento, rodado contra a cópia do código anterior, dá 2 falhas; no código atual, 0.

## 6. Testes práticos (projeto `samples/Fisica`, no editor de verdade, Vulkan)

- **Juntas:** corrente de 7 cubos com peso balança; bola abre a porta; hélice gira com motor; placa quebra quando a bola pesada cai nela.
- **Ragdoll:** boneco de caixas, cilindros e esfera cai na escada; outro fica em pé até levar a bola de demolição. As partes seguem unidas.
- **Carro:** cubo com quatro cilindros acelera até 16 m/s, sobe a rampa, salta e derruba as caixas. Capotou na curva; a correção foi provada no teste automático e **ainda não foi repetida no editor**, porque depende do próximo build.

## 7. Leis em jogo

1, 7, 13, 14, 30, 34, 37, 39, 47, 55, 56, 74, 92, 136, 140. O Juiz pode acrescentar outras.

Lei 39: por decisão do João, juntas, ragdoll e rodas ficam. XPBD e ossos não têm uso no editor; os donos são o [plano 10](../planos/10_PLANO_ANIMACAO.md) e o [plano 17](../planos/17_PLANO_CABELOS.md).

## 8. Limites conhecidos (também no README)

- Juntas só no 3D.
- As juntas de uma ilha são resolvidas em uma thread.
- A roda é um raio; ignora só o próprio chassi.
- Junta rígida cede pouco sob muita carga: viga de 4 m desce 7 mm; corrente de 12 elos estica até cerca de 1 cm.
- O raio de simulação pode acordar corpo preso por junta fora do raio.

## 9. Critérios de aceite

Os do plano da seção 12 do 003: nenhum arquivo acima de 1.200 linhas; nenhuma função acima de 80; hashes iguais; tempo dentro da variação; README verdadeiro; cada recurso com teste de comportamento.

## 10. Não verificado

- Linux e macOS.
- Compilador diferente do MSVC.
- Determinismo entre máquinas diferentes.
- Custo com centenas de ragdolls ou carros.

## 11. Quem pode editar

O Juiz pode corrigir testes e documentos do réu. Código em `include/`: só quem coordena, porque há build pendente.

## 12. Atualização dos autos (24/12/2026)

O João fez o commit: o réu agora é o do commit `39955c9`. **Esta seção vale mais que as seções 1, 6 e 11 quando houver diferença.**

- Entraram depois dos autos: `newtoon_drive.hpp`, `newtoon_handling.hpp`, `newtoon_world_drive.hpp`, `newtoon_world_handling.hpp` e `newtoon_world_vehicles.hpp` (motor, dirigibilidade e helicóptero), mais os testes deles (`tests/test_newtoon_drive.cpp`, `test_newtoon_handling.cpp`, se existirem com outro nome, o Juiz diz qual). Fazem parte do réu.
- Os defeitos do [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) foram corrigidos em 24/12. O Juiz confere se cada um tem teste.
- As seis cenas de física foram vistas na tela em 24/12, inclusive o carro depois da correção do capotamento.
- Última rodada (24/12): 165 de 165 testes da Newtoon.
- Este julgamento é **só leitura** para `third_party/Newtoon/include/`, testes e documentos do projeto: há outro trabalho em curso. O Juiz devolve a sentença no relatório; quem coordena a registra.

## 13. Sentença e conferência (24/12/2026)

**REPROVADO.** Os recursos funcionam (165 de 165 testes, exemplo do README e compilação em C++17), mas a biblioteca aceitava dado inválido em silêncio.

| # | Ponto do Juiz | Conferência de quem coordena | Situação |
|---|---|---|---|
| 1 | O hash da cena `misto` mudou em relação ao `a0d1326` | Procede como fato. A mudança é a da correção de corpo rápido (CCD) de 24/12, já dita no CHANGELOG. A seção 3 vale só para a divisão dos arquivos. Não isolei a causa linha a linha | Explicado, sem correção |
| 2 | `RagdollController::Enable` aceita pai inexistente | Repetido: devolvia `true` | **Corrigido**, com teste |
| 3 | `AddVehicle` aceita chassi inexistente sem avisar | Repetido. O corpo pode ser criado depois, então o aviso sai no `Simulate` | **Corrigido**, com teste |
| 4 | NaN na pose ou na velocidade é zerado sem aviso | Repetido | **Corrigido**, com teste. O editor ainda não mostra esse aviso |
| 4b | NaN nas medidas do colisor: o corpo atravessa o chão | Repetido (y = -1,95) | **Aberto:** BUG-279. Conferir no caminho quente exige medir antes (lei 74) |
| 5 | `customMesh` sem uso | Confirmado; já era a D6 do Flow 004 | Aberto |
| 6 | `layerMask` só filtra raio e o README não diz | Confirmado por leitura (`newtoon_world_query.hpp:165`) | Aberto |
| 7 | 34 de 45 métodos públicos sem comentário | Não recontei | Aberto |
| 8, 10 | Modo mola das juntas e aderência de 55% sem teste | Não conferi | Aberto |
| 9 | README fala em "consultas de área" sem função pública | Confirmado na linha 8 | Aberto |
| 11 | Custo de procurar corpos acordados | Medido fora do motor: +0,3 ms com 100 mil dormindo. No motor, não | Aberto |

Prova das correções: três testes novos em `tests/test_newtoon_contract.cpp` falham com os cabeçalhos do commit `39955c9` e passam agora. Suíte: 168 de 168. Os hashes das quatro cenas são os mesmos de antes desta correção.

**Plano para fechar:** um lote só com os pontos 4b a 11, depois dos itens D e E do [plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md); novo julgamento em seguida.
