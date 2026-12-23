# Física do Newtoon na GPU: estudo de viabilidade

> **Estado (22/12/2026):** vale: nada implementado; o plano de implementação é `../planos/13_PLANO_NEWTOON_GPU.md`.

> Criado em 2026-12-22 por Claude (Opus) e Gemini Neon. Estudo para uso futuro: **nada foi implementado**.
> Recurso proposto como experimental e desligado por padrão. Plano de implementação: `docs/planos/13_PLANO_NEWTOON_GPU.md`.

## 1. Conclusão

**É possível e vale a pena em parte.** A recomendação é um módulo separado de física **visual** na GPU, para detritos, partículas rígidas e tecido, sem devolver resultado para o jogo. A física de jogo continua no Newtoon, na CPU.

| Caminho | Recomendação | Motivo |
|---|---|---|
| Física visual separada, 100% na GPU | **Fazer**, em fases | Grande ganho com muitos corpos e nenhuma leitura de volta |
| Newtoon inteiro na GPU | **Não fazer agora** | Equivale a escrever um segundo motor, e o jogo receberia o resultado com atraso |
| Dividir o passo entre GPU e CPU | **Não fazer** | Já testado no projeto: ganho pequeno e picos piores |
| Melhorar o Newtoon na CPU | **Fazer antes** | Melhora todas as cenas e não disputa a GPU com o render |

## 2. O que o projeto já mediu

Dois protótipos existem em `tests/` e foram medidos na RX 6500 XT com Vulkan.

| Teste (ms por passo, mediana) | 10 mil esferas | 100 mil esferas | Fonte |
|---|---|---|---|
| GPU pura, esperando o resultado | 0,42 | 2,74 | Engine Book, cap. 7 |
| GPU pura, sem esperar | 0,23 | 2,28 | idem |
| Newtoon na CPU | cerca de 9,3 | cerca de 56,9 | idem |
| Dividido entre GPU e CPU | 6,96 | 91,52 | Engine Book, cap. 7 |
| Mesmo algoritmo na CPU, uma thread | 9,41 | 109,18 | idem |

**Como ler:** a GPU aparece mais de 20 vezes mais rápida que o Newtoon, mas a comparação não é de qualidade igual. O protótipo só tem esferas do mesmo raio, sem rotação, sem atrito entre corpos, sem repouso, sem raycast e sem eventos. Com 100 mil esferas, a maior sobreposição chegou a 23,7% do diâmetro.

Na versão dividida, com 10 mil esferas, o p95 subiu de 11 para 38 ms por picos no envio de dados para a GPU.

### Medição de 2026-12-22

Rodada de novo na mesma placa, agora também em D3D12. Antes o teste em D3D12 parava por falta de descritores: o programa não marcava o fim de cada quadro. Isso foi corrigido em `tests/gpu_sphere_physics_bench.cpp`.

| GPU pura (ms por passo) | Vulkan, esperando | Vulkan, sem esperar | D3D12, esperando | D3D12, sem esperar |
|---|---|---|---|---|
| 10 mil esferas | 0,63 | 0,23 | 0,63 | 0,21 |
| 100 mil esferas | 2,95 | 2,22 | 2,98 | 2,19 |

O estado final foi idêntico, bit a bit, em todas as execuções e entre Vulkan e D3D12 nesta placa. A maior sobreposição foi 6,4% do diâmetro com 10 mil esferas e 23,7% com 100 mil.

| Newtoon na CPU, caixas empilhadas | Total por passo | Solver | Caixas acordadas no fim |
|---|---|---|---|
| 1.000 caixas | cerca de 3,5 ms | 2,21 ms | 771 |
| 3.000 caixas | cerca de 5,9 ms | 3,42 ms | 2.683 |

As duas tabelas não medem a mesma coisa: a primeira tem esferas simples e a segunda tem caixas com rotação, atrito e pilhas.

## 3. Como o Newtoon funciona hoje

| Etapa | Implementação atual |
|---|---|
| Busca de pares | Três árvores BVH4 (estáticos, dinâmicos e cinemáticos), com SSE2 |
| Colisão | Esfera, caixa, cilindro e casco convexo; até 8 pontos por contato |
| Solver | Impulsos sequenciais com restrições suaves e warm start. Ilhas pequenas rodam em série; ilhas grandes usam coloração de grafo |
| Repouso | Por ilha inteira |
| Objetos rápidos (CCD) | Raio lançado depois do solver |
| Juntas | Só a estrutura de dados. **Não há solver de juntas** |
| Resultado | Eventos, `grounded` e raycast são usados no mesmo quadro por scripts e ferramentas |

O código está em `third_party/Newtoon/include/tool/physics/`, principalmente em `newtoon_world.hpp`.

## 4. O que porta bem para a GPU

| Etapa | Adequação | Observação |
|---|---|---|
| Integração de posição e velocidade | Excelente | Cada corpo é independente |
| Busca de pares por grade | Muito boa | Perde eficiência quando os tamanhos variam muito |
| Contatos simples com esferas | Excelente | Pouca memória e poucos desvios |
| Caixas e cascos convexos | Fraca a moderada | Muitos desvios e muita memória temporária por par |
| Solver atual | Fraca | Um contato depende do resultado do anterior |
| Solver Jacobi ou XPBD | Boa | Paralelo, mas precisa de mais iterações para firmar pilhas |
| Solver por cores | Moderada | Muitos passes e barreiras; só compensa com muitos contatos |
| Ilhas e repouso | Fraca | Acesso irregular à memória |
| Raycast, gatilhos e eventos | Fraca para o jogo | O resultado chegaria atrasado |

## 5. Prós e contras

### Prós

- Dezenas de milhares de corpos visuais com pouco uso de CPU.
- O render lê as posições direto na GPU, sem cópia de volta.
- A engine já tem a base: compute, buffers de escrita e o padrão das partículas em `engine/particles_ecs/gpu`.
- Módulo isolado: desligado, não muda nada no jogo.

### Contras

- **Disputa com o render.** Nas cenas pesadas, a GPU já é o gargalo. A RHI informa que não há compute assíncrono, então a física entra na mesma fila dos gráficos.
- **Atraso para o jogo.** `readBuffer` para a CPU até a GPU terminar. Uma leitura assíncrona evitaria a parada, mas o resultado chegaria de 1 a 3 quadros depois. Isso afetaria pulo, colisão, scripts e raycast.
- **Limite do Vulkan na AMD.** São 8 storage buffers dinâmicos por pipeline. Os dados precisam ser agrupados.
- **Determinismo parcial.** O protótipo repete o resultado na mesma placa, inclusive entre Vulkan e D3D12. Entre placas ou drivers diferentes não há garantia.
- **Backends.** O alvo realista é D3D12 e Vulkan. OpenGL usaria a CPU.
- **Depuração mais difícil** do que em C++.

## 6. A partir de quantos corpos compensa

Os valores abaixo são **estimativas**, para corpos visuais simples e ativos ao mesmo tempo.

| Corpos ativos | Expectativa |
|---|---|
| Menos de 1.000 | Não compensa |
| De 1.000 a 5.000 | Só se a cena estiver limitada pela CPU |
| Acima de 5.000 a 10.000 | Tende a compensar |

Para física de jogo, com leitura de volta, não esperamos ponto favorável nesta placa. Falta medir o custo com o render ligado, que é o que decide.

## 7. Arquitetura proposta

Novo módulo `engine/physics_gpu` (`tool::physics_gpu`). O Newtoon continua sem depender de GPU.

- **Liga e desliga:** `experimentalGpuVisualPhysics`, falso por padrão, em Settings > Physics.
- **Uso no projeto:** componente próprio para emissores de detritos e tecido. `PhysicsComp` continua no Newtoon.
- **Cenário:** planos, esferas e caixas estáticas enviados quando mudam.
- **Saída:** posição e rotação gravadas direto no buffer de instâncias do render.
- **Sem suporte, ou acima do orçamento de tempo:** o efeito é reduzido ou desligado, com um aviso.
- **Memória estimada:** 172 bytes por corpo, cerca de 19 MB para 100 mil.

Passes, todos com até 5 storage buffers:

1. `PhysGpu_Predict`: aplica gravidade e prevê a posição.
2. `PhysGpu_GridClear`, `GridCount`, `GridScan` e `GridScatter`: montam a grade de vizinhos.
3. `PhysGpu_SolveJacobi`: resolve contatos, repetido por iteração.
4. `PhysGpu_DeriveVel`: recalcula a velocidade e aplica repouso.
5. `PhysGpu_WriteInstances`: grava o resultado para o render.

## 8. Fases e critérios de parada

| Fase | O que entrega | Parar se |
|---|---|---|
| 0. Medir (metade feita) | Sozinho em D3D12 e Vulkan: feito. Falta junto com o render | Não houver folga de 1 a 2 ms de GPU nas cenas-alvo |
| 1. Protótipo de qualidade | Rotação, atrito, grade por hash e colisão com o cenário, só em `tests/` | 10 mil corpos passarem de 4 ms com sobreposição máxima abaixo de 5% |
| 2. Módulo na engine | 20 mil detritos visíveis, sem leitura de volta, abaixo de 2 ms | Quebrar culling ou sombras do renderer |
| 3. Tecido e cabelo | Versão em GPU do XPBD já existente em `newtoon_modules.hpp` | Não houver uso real |
| 4. Formas compostas | Detritos feitos de 2 a 4 esferas | Exigir colisão convexa completa na GPU |

O que falta da Fase 0 é o ponto que decide: medir com o render ligado na mesma GPU.

## 9. Testes necessários

- Nenhum NaN e nenhum corpo atravessando o chão.
- Mesmo resultado em três execuções na mesma GPU.
- Sobreposição e velocidade residual de uma pilha comparadas com o Newtoon.
- Sem erros nas camadas de validação de D3D12 e Vulkan.
- Comparação ligado e desligado em cena real: média, p99, tempo de GPU e memória.

## 10. Antes disso: ganhos na CPU

1. **Fazer pilhas dormirem.** Das 1.000 caixas do teste, 771 ainda estavam acordadas no fim. Corpo dormindo quase não custa.
2. **Evitar o empacotamento SIMD.** `BuildSimdBatches` custa cerca de 0,59 ms de um passo de cerca de 3,5 ms com 1.000 caixas. Um cache já foi avaliado e descartado; a ideia aqui é escrever os dados direto no formato final.
3. **Remover alocação na colisão.** Há um vetor temporário por bloco de pares em `newtoon_world.hpp`.
4. **Avaliar AVX2** para o solver, com 8 contatos por vez em vez de 4.
5. **Implementar juntas.** Hoje não existem e fazem mais falta em jogos do que física na GPU.

## 11. Referências

- **Box2D v3** e **Jolt:** motores de CPU com paralelismo e SIMD, próximos do caminho atual do Newtoon.
- **PhysX** e **Bullet 3:** exemplos de corpos rígidos na GPU. Consultar o código antes de copiar qualquer abordagem.
- **XPBD** (Macklin e outros): base do tecido já presente no Newtoon.
- **Vertex Block Descent** e a variante aumentada: linha de pesquisa para solver na GPU. **Conferir os artigos originais** antes de decidir.

As referências foram citadas de memória, sem consulta às fontes neste estudo.
