# 08 — Iluminação global (sondas DDGI e GI por ray tracing)

> Reestruturado em 23/12/2026, só por leitura do código (commit-base `a0d1326` mais mudanças sem commit). A etapa 2 foi feita e testada no mesmo dia; o resto não foi compilado nem testado. Nada foi visto na tela. Texto anterior: [versão antiga](../finalizados/planos_antes_2026-12-23/08_PLANO_GI_LIGHTPRISM_V2.md). Recebeu o que falta do [plano 02](../finalizados/02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md). Ordem entre planos: [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). Formato: [modelo](MODELO_DE_PLANO.md).

# Capa

## 1. Objetivo

Um só caminho de GI, na GPU, com luz rebatida correta nos dois modos de raio (hardware e software). Custo e estabilidade medidos por número, para decidir o que ainda vale otimizar.

## 2. É necessário?

| Prova no código de hoje | Se nada for feito |
|---|---|
| `DdgiTraceDxr.compute.hlsl` inventa a normal do ponto atingido: `lerp(-dir, cima, 0.35)`. O traçado por software usa a normal do triângulo | Luz rebatida errada com ray tracing por hardware, e diferente do modo por software |
| Não há número de estabilidade (variação de brilho entre quadros) nem custo por zona no código atual | Filtro temporal e otimizações seriam decididos no palpite (lei 74) |

## 3. Estado real

| Item | Situação | Onde |
|---|---|---|
| DDGI na GPU, duas cascatas, em arquivo próprio | Feito | `engine/render/src/ddgi_pass.cpp`, `DdgiPass::run` |
| Raios por hardware sem BVH de software | Feito | `DdgiPass::Scene`, `GpuRenderer::ddgi2NeedsBvh` |
| Reinício das sondas recicladas | Feito | `DdgiPass::prepare` e `update`; `DdgiClear.compute.hlsl` |
| Fim do multiplicador ×25 na nitidez de visibilidade | Feito | `apps/editor/gi_sync.cpp`, `giSync` (faixa 1 a 64) |
| Grade, espaçamentos, cascata dupla, rebote e contato configuráveis | Feito | `giSync`; `DdgiPass::makeDesc`; `ddgiGridDim` |
| Limite de raios por quadro, com custo mostrado em Settings | Feito | `ddgi_budget.hpp`, `ddgiProbesPerFrame` |
| Alcance dos raios (luz do céu em sala fechada) | Feito | `DdgiCommon.hlsli`, `DDGI_RAY_LENGTH` |
| Peso de sonda recém-nascida e fade ancorado na câmera | Feito | `DdgiSample.hlsli`; `ddgi_sample.hlsl`, `DdgiCamVolumeFade` |
| Luzes locais: só as 8 mais fortes disparam raio de sombra | Feito (a pontuação ainda percorre todas) | `DdgiTrace.compute.hlsl`, `DdgiTraceDxr.compute.hlsl` |
| Contato curto em tela | Feito | `ddgi_sample.hlsl`, `DdgiSamplePS` |
| Normal real no traçado por hardware | Não feito | `DdgiTraceDxr.compute.hlsl` |
| Remoção do GI antigo na CPU | Feito em 23/12 | etapa 2 |
| Borrão da luz indireta | Feito: era do shader antigo e passou para o DDGI | `DdgiPass::resolve`; `ddgi_sample.hlsl`, `DdgiBlurAxis` |
| Depuração das sondas | Só mostra a posição da grade próxima, com cor fixa. Os modos "Irradiance" e "Probe State" **não** leem a sonda | `gi_sync.cpp`, `drawGiDebugProbes` |
| `GiTemporal` | Não existe | ver "A medir" |
| Atlas: gamma 5,0, formato `RGBA16F`, grupos 10×10 e 18×18 | Como no plano antigo | `DdgiPass::makeDesc`, `createAtlases`, `DdgiBlend*.compute.hlsl` |
| `GiVolumeComp`, ReSTIR GI | Não existem no editor | ver "A medir" |

Com as sondas ligadas, o GI por ray tracing é desligado (`rtGi_ = false` em `setLighting`), para não contar a luz duas vezes. No OpenGL não há DDGI: fica o ambiente uniforme.

## 4. Fora do escopo

- Divisão do renderizador, render graph, HDR, TAA e avisos de shader: [plano 03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md).
- AO (GTAO, cor rebatida): [plano 03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md), "A medir".
- Path tracing completo: proibido por enquanto (lei 5).

## 5. Depende de

- Olhar na tela o GI em sala fechada do build de 23/12. O CHANGELOG diz que não foi olhado.
- Commit do usuário ao fim de cada etapa.

## 6. Etapas

| Ordem | Etapa | Situação | Tamanho | Libera |
|---|---|---|---|---|
| 1 | Medidor de estabilidade e custo do GI | Não começou | M | Decisão de tudo em "A medir" |
| 2 | Remover o GI antigo da CPU | Feito em 23/12; falta olhar na tela | M | Um caminho só |
| 3 | Normal real no `DdgiTraceDxr` | Não começou | M | Rebote igual nos dois modos de raio |

## 7. Decisões do usuário

| Decisão | Recomendação | Consequência |
|---|---|---|
| Remover o GI antigo da CPU | **Aceita em 23/12** | Se o DDGI falhar ao compilar, a cena fica com ambiente uniforme e aviso `TOOL-W156`. Saíram o ajuste "Wall-mask strictness" e o modo de depuração de parede, que só valiam para as sondas antigas |
| Volumes de GI por região (`GiVolumeComp`) | Esperar um caso real em que a grade global não baste | Componente, gizmo, serialização e mais memória de atlas |
| ReSTIR GI | Só depois da divisão do renderizador (plano 14) | `rt_restir.hlsl` existe e só os testes o usam |

# Etapas

## Etapa 1 — Medidor de estabilidade e custo do GI (M)

| Campo | Conteúdo |
|---|---|
| Objetivo | Três números repetíveis: custo da zona `probe_gi`, custo por número de raios e maior salto de brilho entre quadros com a câmera andando. |
| Por que agora | Os números que existem são antigos ou do quadro inteiro. O `maxFrameLumaDelta` do plano antigo nunca foi implementado. Em 23/12, 2.048 e 8.192 raios deram o mesmo tempo de quadro, sem explicação medida. |
| Arquivos | Muda `apps/editor/selftest_gi_measure.hpp` (já mede luminância numa região fixa; passa a medir o caminho DDGI quadro a quadro). Consome `DdgiPass` e os tempos de GPU. Nada no motor muda. |
| Passos | 1. Checagem com câmera parada, 120 quadros: registrar o maior salto.<br>2. Câmera andando 3 espaçamentos em 30 quadros, cruzando 2 recentralizações.<br>3. Luz movida de uma vez: contar quadros até o brilho assentar.<br>4. Bistro a 1080p, D3D12 e Vulkan: `perf.bench` e `perf.snapshot` com `TOOL_GPU_TIMERS=1`, parado e em órbita, com 1.024, 8.192 e 32.768 raios.<br>5. Anotar os números neste plano. |
| Testes | `GI measure: static luma delta` e `GI measure: moving luma delta` no selftest. Falham antes porque não existem; o limite é gravado a partir da primeira medição, sem folga inventada. Onde o DDGI não roda, a checagem diz "skip". |
| Medição | Antes registrado: `probe_gi` 1,36 ms na cena Main, D3D12 (14/12, código anterior). Quadro no Bistro, Vulkan (23/12): sem GI 4,59 ms; 8.192 raios 5,01 ms (p99 8,9); 2.048 raios 4,94 ms. Meta desta etapa: ter os números, não melhorá-los. |
| Aceite | Duas rodadas com diferença pequena e registrada; tabela preenchida para as duas APIs; na tela, o usuário diz se vê salto de tom ao andar (sim ou não). |
| Riscos | Ruído de Monte Carlo confundido com salto. Percebe-se comparando parado com andando. |
| Como reverter | Commit único, só de teste. |
| Leis | 74, 92, 99 |

## Etapa 2 — Remover o GI antigo da CPU (M) — Feito em 23/12; falta olhar na tela

| Campo | Conteúdo |
|---|---|
| Objetivo | O DDGI é o único GI por sondas. |
| O que saiu | `gi_probes.hpp`, `gi_probes.hlsl` e `test_gi_probes.cpp`, movidos para `C:\Notused` com o mesmo caminho. No renderizador: `setProbeGi`, `updateProbeGi`, `runProbeGi`. No editor: a cópia da cena para a thread das sondas e os campos dela. O ajuste "Wall-mask strictness" (janela, console e projeto) e o modo de depuração de parede. |
| O que ficou | O slot `GiMap` de `pbr.hlsl` (o DDGI escreve nele), `giTextureMean` (usado pelo ray tracing) e a `ProbeGrid` de `third_party/LightPrism`, que é da biblioteca. |
| Surpresa | O DDGI usava o borrão que vivia no shader antigo. Ele passou para `ddgi_sample.hlsl`, e quem o chama agora é o `DdgiPass`. |
| Testes novos | No DDGI, em D3D12 e Vulkan: campo aberto mantém a claridade; luz mínima deixa a sala fechada visível; o GI por raio não soma com as sondas; shader ausente cai no ambiente uniforme com aviso (**falhava antes**). Mais: ordem do borrão (`ddgi_pass_blurs_half_before_upsampling`) e projeto com o ajuste removido ainda abre. |
| Checagens que saíram | Por API: a grade da CPU converge (5 vezes) e as repetições, na grade antiga, de sala fechada, luz mínima, raio não somado, campo aberto e parede vermelha. Em `ctest`: os 7 testes da grade da CPU. Nenhum limite foi afrouxado. |
| Medição | Bistro, cena parada, janela, GI ligado, 200 quadros por rodada. **Vulkan:** antes 5,04 ms (uma rodada); depois 4,96, 4,98 e 5,09 ms. **D3D12:** antes 4,50 e 4,47 ms; depois 4,47 e 4,50 ms. Zona `probe_gi`: Vulkan 0,59 ms antes e depois; D3D12 0,50 a 0,51 antes, 0,45 a 0,47 depois. É igual, dentro da variação: o ganho é ter um caminho só, não FPS. **Não medido:** tempo de abertura. Duas rodadas de "antes" em Vulkan falharam (o editor antigo recusou o token do script de medição). |
| Aceite | Imagens com GI **idênticas** antes e depois (10 cenas de teste, 128×128, diferença 0) em D3D12 e Vulkan. OpenGL abre o Bistro com GI ligado e desenha com ambiente uniforme. Autoteste 1.221 e 0 falhas; `ctest` 175 de 175; `check_laws.py` sai com 0. **Falta:** olhar na tela a sala fechada e o campo aberto. |
| Como reverter | Os três arquivos voltam de `C:\Notused`; o resto, pelo commit anterior. |
| Leis | 39, 46, 56, 136 |

## Etapa 3 — Normal real no `DdgiTraceDxr` (M)

| Campo | Conteúdo |
|---|---|
| Objetivo | Com raios por hardware, o rebote usa a normal do triângulo atingido. |
| Por que agora | Prova na capa. Item recebido do plano 02 e listado como aberto no plano 14. |
| Arquivos | Produz: o cache de malhas do renderizador e o caminho do Entity Manager, que passam a gravar uma normal de face por triângulo (octaédrica, 4 bytes) num buffer só, e o início de cada instância em `RtInstInfo.layer.y` (montado em `buildSunAccel`). Consome: `DdgiTraceDxr.compute.hlsl` (nas duas cópias), `ddgi_pass.cpp` (ligação). Novo: `rt_normals.hpp`. |
| Passos | 1. Teste que falha.<br>2. Função pura: posições e índices para normais codificadas.<br>3. Buffer global e início por instância; malha que muda refaz só o seu trecho.<br>4. No shader: ler por [`CommittedPrimitiveIndex`](https://microsoft.github.io/DirectX-Specs/d3d/Raytracing.html) mais o início; levar ao mundo pela transposta da matriz mundo→objeto (nome do método **não verificado**), para valer com escala não uniforme.<br>5. Face de trás continua decidida como hoje; em superfície de dois lados, virar a normal contra o raio.<br>6. Conferir `check_bindings.py`. |
| Testes | `rt_normals_encode_face_normals` (inclui triângulo degenerado). Selftest `DDGI: a face parallel to the sun gets no direct bounce`: sala com parede paralela ao sol, comparando com o traçado por software. Falha antes porque a normal inventada recebe sol. |
| Medição | Bistro (interior: cerca de 1,05 milhão de vértices), D3D12 e Vulkan: `probe_gi` da etapa 1, MB do buffer novo e tempo de abertura. Meta: `probe_gi` dentro do ruído; o buffer é registrado. |
| Aceite | Teste verde nas duas APIs; hardware e software dão brilho próximo na mesma cena (tolerância gravada da medição); na tela, sala fechada continua escura e a parede vermelha tinge o chão. |
| Riscos | Início errado numa instância: manchas de luz em um só objeto. Memória a mais na placa de 8 GB. |
| Como reverter | Opção interna que volta à normal antiga, por um commit; depois do aceite, a opção sai. |
| Leis | 47, 74, 136 |

`rt_refl.hlsl` usa a mesma normal inventada. Depois desta etapa, o mesmo buffer serve a ele; só entra com captura do defeito.

# A medir

Sem prova de que o problema existe hoje. Nenhum vira etapa sem a medição indicada.

| Item | Medição que decide |
|---|---|
| Filtro temporal `GiTemporal` (histórico com vetores de movimento) | Etapa 1: o usuário vê ruído ou salto, e o salto em movimento é bem maior que parado. Antes, ver se a histerese das sondas já basta |
| Atualizar menos com a cena parada | `probe_gi` parado na etapa 1. Hoje as sondas traçam todo quadro |
| Invalidar sondas quando uma luz muda | Quadros até assentar (etapa 1, passo 3) |
| Gamma 2,0, histerese sem queda brusca e limiar de peso suave | Salto de brilho da etapa 1 com cada um ligado sozinho |
| Grupos 8×8 e atlas `R11G11B10F` | Tempo das zonas de mistura e da amostragem. `R11G11B10F` como destino de compute na placa não foi verificado |
| Sortear 1 luz local por acerto, no lugar das 8 mais fortes | `probe_gi` numa cena com mais de 8 luzes no alcance |
| Explicar por que 2.048 e 8.192 raios custam igual | Etapa 1, passo 4, com tempo separado de traçado e de amostragem |
| Normal em espaço de mundo no `rt_accum` | O próprio shader avisa que giro acima de cerca de 36 graus por quadro perde o histórico. Medir o ruído ao girar rápido no editor |
| Histórico inicial do RT vindo das sondas; rebote do RT pelas sondas | Captura do defeito; hoje os dois GIs não rodam juntos |
| ReSTIR GI | Ruído com 1 raio por pixel, depois do plano 03 |
| `GiVolumeComp` | Cena do usuário em que 0,5 m de espaçamento global não resolve ou custa demais |
| GI em transparentes e no volumétrico | Pedido do usuário com captura |

A meta antiga de custo (até 1,2 ms a 1080p em movimento e 0,55 ms parado) é uma estimativa nunca confirmada. Ela volta a ser meta só se a etapa 1 mostrar que é alcançável.
