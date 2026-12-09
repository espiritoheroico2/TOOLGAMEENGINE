# Vetores de movimento (motion vectors)

Status: passo 7 feito (ceu, objetos da lista da CPU, teleporte; ver abaixo). Passos 1 a 5 feitos (alvo RG16F de velocidade, camera + objetos do EM, historia por vista; desligado por padrao, sem custo). Passo 6b (FSR 4 no Vulkan) feito, desligado por padrao (ver abaixo). Passo 6a (acumulacao temporal do GI/AO do RT) feito, desligado por padrao (`rtTemporal`, ver abaixo).

## Passo 7: vetores completos para upscalers temporais (feito; sem custo quando desligado)

Fecha as lacunas da secao 4 de `docs/estudos/UPSCALERS_FSR4_DLSS_XESS.md`. Mesma convencao (uvAnterior - uvAtual, y para baixo, sem jitter).

- **Ceu:** `MotionCamMain` (motion.hlsl), sem geometria (`GBuf.w = 0`), reprojeta a direcao do pixel no infinito: `PrevViewProj * (dir, 0)`, so rotacao, sem translacao. Espelho em C++: `cameraMotionSky` (motion_vectors.hpp). Girar a camera nao deixa mais rastro no ceu com FSR 4.
- **Objetos da lista da CPU** (selecionado, translucido, emissivo, nos de modelo com partes, espelhos): `GpuRenderer::setMotionKey(key)` antes dos `draw()`/`drawMirror()` (o editor chama por entidade em `drawEntity`; pecas do mesmo objeto ganham a ordem de desenho como sufixo). Com consumidor de velocidade (`mvKeyOn_`), cada `Draw` leva `mkey`; `runMotionVectors` guarda o mundo por chave e por vista em `MotionPrevWorlds` (motion_vectors.hpp) e desenha so os que mudaram de matriz, com a malha propria, no mesmo pipeline/buffer `Objs` dos objetos do EM (`firstInstance` = indice). Sem consumidor: `mkey` = 0, nenhum mapa (e `end()` limpa o que sobrou), nenhum passe extra. Objeto que some por um quadro e esquecido (volta como novo, sem rastro).
- **Teto:** os movers do EM e da CPU dividem os mesmos 4096 por quadro (`kMvMaxObjects`); o excedente fica so com movimento de camera.
- **Teleporte:** `Editor::motionTeleport()` (undo/redo e Stop via `restoreState`, `startPlay`, `openScene`, `newScene`). No proximo quadro `emTeleport_` faz o `em_sync` passar `teleport=true` em todo `setWorld34` e `gpu.resetMotionObjects()` zera as matrizes anteriores da CPU; `resetMotionHistory()` (troca de dono do EM) tambem zera. Velocidade de objeto zero nesse quadro; o seguinte volta ao normal.
- **Limites que ficam:** particulas (quads e malhas) sem velocidade de objeto, so camera (a chave fica 0); script que escreve a posicao direto no Transform nao e detectado como teleporte (conta como movimento, e certo na maioria dos casos; um salto grande de proposito deixa um rastro de 1 quadro); objeto da CPU desenhado com cull de costas e sem dupla face; translucido entra no passe com teste de profundidade contra o opaco (o vetor do translucido vence o do opaco atras dele); sem modelo com esqueleto/animacao de vertice (so a matriz de mundo); `rtTemporalWanted()` vale do quadro anterior na hora de pedir a chave (o primeiro quadro apos ligar nao rastreia).
- **Custo:** com rastreio ligado, um `unordered_map` insert por draw com chave e por quadro (CPU) e um draw por objeto que moveu (GPU); desligado, zero. O ramo do ceu e uma conta por pixel sem geometria no passe de camera que ja existia. Nao medi a zona `motion` antes/depois (antes: 0,03 a 0,05 ms a 1080p no passo 6a).
- **Contagens:** tool_tests 297 -> 300; selftest 983 -> 1001 checks, 0 falhas em D3D12 e Vulkan; gpu_test d3d12 e vulkan OK.
- **Testes:** `tests/test_render_helpers.cpp` (3 novos: ceu analitico, matriz anterior da CPU, objeto que some) e bloco "Vetores de movimento" do selftest (ceu com giro puro = valor analitico, ceu so andando = zero, objeto da CPU parado/movendo/parando, teleporte, draw sem chave, rastreio desligado = nenhuma memoria e nenhum passe), em D3D12 e Vulkan. A ligacao do editor (`motionTeleport`, `setMotionKey`) nao tem teste automatizado.

## Passo 6b: FSR 4 no Vulkan (feito; desligado por padrao)

Quem escolhe FSR 4 em Vulkan com GPU compativel (`Editor::fsr4Native()`: Vulkan + contexto FFX criado) passa a usar o upscaler FFX temporal no lugar do FSR 1. Em D3D12 (sem backend FFX) ou GPU sem FSR 4 nada muda: o FSR 4 segue valendo como FSR 1, com o aviso unico TOOL-W145. Quem nao escolheu FSR 4 nao muda: jitter zero, sem alvo de velocidade, sem passe.

- **Jitter:** `Camera::jitterX/Y` (NDC, so perspectiva) soma `-j` em `m[2][0]/m[2][1]`; todas as passagens usam `cam_.projection`, entao todas levam o mesmo jitter. Halton(2,3) com a formula do FFX (`render::fsrJitterPixels`, `halton`, `fsrJitterPhaseCount` em `motion_vectors.hpp`); a contagem de fases vem de `ffxQuery` (`queryJitterPhaseCount`) pelo `Fsr4Backend::phaseCount`, com a mesma conta como reserva. Indice de fase por vista (Scene/Game).
- **Velocidade sem jitter:** a historia (`MotionHistory`) guarda o viewProj SEM jitter; `motion.hlsl` rasteriza os objetos com `ViewProj` (com jitter) mas calcula a velocidade com `UnjitViewProj`/`PrevViewProj`; o passe de camera desconta `Jitter` do NDC do pixel. Por isso o contexto FFX NAO usa `MOTION_VECTORS_JITTER_CANCELLATION`. Velocidade em UV, `motionScale = renderSize`.
- **Profundidade:** o D32F do prepasso nao e legivel por shader (so BIND_DEPTH_STENCIL), entao `DepthCamMain` (motion.hlsl) escreve uma R32F a partir de `GBuf.w` com a convencao do depth real (Reversed-Z: 1 no near, 0 no far; sem geometria = infinito). O contexto e criado com `FFX_UPSCALE_ENABLE_DEPTH_INVERTED` (`ensureVulkanContext(..., depthInverted)`; o renderer usa Reversed-Z em Vulkan). near/far/fov vem da camera.
- **Cor e saida:** cor = `out_` (RGBA8 sRGB, depois de bloom/particulas/Tyndall, antes de FXAA/PostFx); saida = RGBA16F com STORAGE na resolucao de tela, copiada por `CopyMain` para o formato de cor com alfa 1 (o FFX nao escreve alfa). Se a imagem do FFX sair no espaco errado o teste real de brilho (FSR 4 / FSR 1 = 0,999) falharia.
- **Reset:** primeiro quadro, corte de camera (salto > 25 m ou giro > ~60 graus), `resetMotionHistory`, troca de cena (uid do EM), mudanca de tamanho de render ou de saida, troca de vista (Scene <-> Game: o contexto FFX e um so) e recriacao do contexto.
- **Integracao:** `GpuRenderer::setFsr4Backend/setFsr4Wanted`; o renderer nao conhece o FFX (o despacho vive em `apps/editor/fsr_support.hpp`, `FsrSupport::upscale`: layouts Vulkan, `vulkanCommandBuffer`, `dispatchUpscale`, `vulkanAfterExternal`, `vulkanEndExternal`). `fsr4Use_` e decidido em `begin()` (FSR 4 pedido + backend + `setFsr1` pedindo upscale + render menor que a saida + perspectiva) e liga jitter, velocidade e despacho juntos. Despacho que falha: cai no FSR 1 no mesmo quadro, desliga o FSR 4 (TOOL-W146).
- **Benchmark:** `--bench-scene` chamava `renderView` com o tamanho final e nunca aplicava FSR nem a escala de render; agora (main.cpp, bloco do benchmark) renderiza na escala efetiva e amplia, como as vistas Scene/Game.
- **Limites:** (ceu e lista da CPU: resolvidos no passo 7; particulas continuam so com camera); Scene e Game no mesmo quadro resetam o contexto FFX a cada troca (um contexto so; o benchmark usa uma vista); D3D12 sem upscaler FFX (fase C do plano 37); cor sRGB passada ao FFX como `NON_LINEAR_COLORSPACE` (decodificada pela vista sRGB: nao comparei visualmente com a versao linear); frame generation nao existe.
- **Medicao (RX 6500 XT, Vulkan, 1080p, `--bench-scene`, cena de teste com RT ligado, 200 quadros, 2 rodadas):** FSR 4 custa ~14 ms de GPU (zona `fsr4`) nesta GPU (rede INT8 em RDNA 2 de entrada); o quadro vai de ~10 ms (nativo) para ~19-20 ms. O ganho de menor resolucao (RT, SSAO, prepasso) soma menos de 2 ms: nesta GPU o FSR 4 e mais lento que nativo. Tabela completa no relatorio da etapa. Mantido desligado por padrao.
- **Testes:** bloco "FSR 4" em `apps/editor/selftest.hpp` (Halton, fases, jitter na projecao, jitter zero sem FSR 4, velocidade sem jitter com camera parada e andando, reset em corte/`resetMotionHistory`/tamanho, queda para FSR 1, e o FFX real 64 -> 128 em Vulkan quando a GPU suporta; em D3D12 o teste real se declara pulado). Os testes foram escritos depois do codigo (o passo "ver falhar" nao foi feito; so um reset errado apareceu na primeira rodada e foi corrigido: o corte de camera detectado dentro de `step()` nao contava).

## Passo 6a: acumulacao temporal do GI/AO do RT (feito; desligado por padrao)

- **Codigo:** `assets/shaders/hlsl/rt_accum.hlsl` (compute na resolucao do RT, entre o passe de raios e o composite), espelho em `engine/render/include/tool/render/rt_accum.hpp`, `GpuRenderer::recordRtAccum` e `dispatchRtPass` em `gpu_renderer.hpp`. Config `LightingSettings::rtTemporal` (padrao false), salvo em `project.hpp`, caixa na janela de configuracoes ao lado do denoiser.
- **Semente por quadro:** `RtReflCB.budgetParams.w` (livre; 176 bytes mantidos) = 0 sem acumulacao, `1 + frame % 64` com ela; `rt_refl.hlsl` e `rt_lightprism.hlsl` somam `5,588 * w` nas sementes de GI/AO/emissor (o cone de reflexo rugoso fica fixo).
- **Acumula so giAo.** O reflexo passa sem acumular (a velocidade e da superficie, nao da imagem refletida).
- **Consumidor de velocidade:** com `rtTemporal` e algum efeito de GI/AO/sombra local/sol ligado, o renderer pede os vetores sozinho (`rtTemporalWanted()`).
- **Historia por vista** (mesmo indice de `setMotionView`), ping-pong, descartada em: `MotionHistory::hadPrev` falso (primeiro quadro, reset, troca de cena, corte de camera), mudanca de tamanho do RT, de backend/escala/efeitos, ou vista parada por mais de 4 quadros.
- **Teste:** selftest, 844 checks, 0 falhas em D3D12 e Vulkan. Variacao temporal (LP meia, 1 raio): desligada 0,0000, semente sem blend 0,6138, acumulada 0,0618; media da imagem 148,73 contra 148,88. Os testes foram escritos antes do codigo: a primeira rodada falhou nos checks de GPU novos (a semente nao variava, a acumulacao nao reduzia, a historia nunca era usada); depois da implementacao e de um ajuste do proprio teste (cada rodada precisa resetar a historia), tudo passou.
- **Medicao (1080p, RX 6500 XT, D3D12, 2 raios de GI, 2 rodadas):** LP cheia sem acumulacao `rt_lightprism` 0,52/0,55 ms; LP meia com acumulacao 0,50/0,45 ms (dentro dela `rt_accum` 0,26/0,21); DXR cheia sem 0,51/1,64 (2a rodada inflada); DXR meia com 0,42/0,40 (`rt_accum` 0,22/0,21); `gpu motion` 0,03 a 0,05. ECS avg: 7,99/7,61, 7,60/7,72, 9,11/13,34, 8,98/8,74 ms. Leitura: a acumulacao custa 0,2 a 0,26 ms (limitada por banda) e come quase todo o ganho da meia resolucao no LP; no DXR sobra ganho. Antes de tornar o padrao: empacotar historia em fp16 e nao copiar o reflexo (metade do trafego).
- **Nao verificado:** qualidade visual em captura, objetos e luzes em movimento (atraso ~10 quadros, sem grampo de vizinhanca), giro rapido de camera (normal do GBuf em view space), aproximacao rapida (tolerancia de profundidade relativa de 8%), `rtScale` 2, jitter do FSR 4 junto, OpenGL (sem passe).

## Estado atual (passos 2 a 5)

- **Passo 2:** `GpuRenderer` guarda um `MotionHistory` por vista (`setMotionView(vi)`, 0 = Scene, 1 = Game; o editor chama antes de `gpu.begin`). Reset em: troca de dono do EM (uid), mudanca de tamanho, vista parada por mais de 4 quadros do renderer, salto de camera maior que 25 m ou giro maior que ~60 graus em um quadro, e `resetMotionHistory()`.
- **Passo 3:** o Entity Manager guarda a matriz anterior num vetor paralelo, **so com `setMotionTracking(true)`** (o renderer liga quando ha consumidor; desligado = zero memoria). `advanceMotion()` marca o "quadro" (o editor chama uma vez por rodada de vistas, antes do sync). Objeto que mudou de matriz no quadro tem `prevWorldAt` = a de antes; parado = atual (equivale a "moveu neste ou no anterior": o quadro seguinte sem mover da velocidade de objeto zero). Objeto novo e `setWorld34(..., teleport=true)` ficam com anterior = atual; o editor ainda nao usa o teleporte. O caminho legado (lista `draws_` da CPU) fica so com movimento de camera.
- **Passo 4:** alvo RG16F (`rhi::Format::RG16F`, novo) em resolucao de render, no cache de alvos por tamanho; criado so com `setMotionVectorsWanted(true)` (padrao false). `motionTexture()` devolve nulo se o ultimo `end()` nao gerou velocidade. Ligar no editor para teste/medicao: variavel de ambiente `TOOL_MOTION_VECTORS=1`.
- **Passo 5:** `assets/shaders/hlsl/motion.hlsl`. (a) tela cheia: posicao de mundo do pixel por `GBuf.w` e `InvView`, reprojetada com o viewProj anterior; (b) objetos do EM que moveram, um draw indireto cada (LOD 0 do mega-buffer, `GpuScene::meshLod0`), teste de profundidade menor-igual contra o depth do prepasso, sem escrita de depth. Zona de GPU: `motion`.
- **Convencao:** velocidade = uvAnterior - uvAtual, UV com y para baixo. Em NDC: `(anteriorNdc - atualNdc) * (0.5, -0.5)`. Pixel que andou para a direita na tela tem x negativo. Somar a velocidade ao UV atual da o UV anterior.
- **Limites conhecidos:** sem geometria (ceu) = zero (a rotacao da camera no ceu nao entra); camera ortografica = sem passe; objeto em movimento desenhado no LOD 0 (se o culling usou LOD mais grosso, a borda pode ficar so com movimento de camera); ate 4096 objetos em movimento por quadro; objetos invisiveis/translucidos/espelhos fora do EM nao tem velocidade de objeto; sem jitter de TAA/FSR (o jitter precisa ser descontado no passo 6); `readTextureRg16f` no RHI (so teste).
- **Testes:** ver "Vetores de movimento" em `apps/editor/selftest.hpp` (EM CPU, camera, vistas, reset, salto, tamanho, cubo do EM, em D3D12 e Vulkan). Os testes foram escritos depois do codigo (o passo "ver falhar" nao foi feito).

## Estado do passo 1

- **Feito (passo 1):** `engine/render/include/tool/render/motion_vectors.hpp` com `cameraMotionNdc` (deslocamento NDC de um ponto parado do mundo, so por causa da camera) e `MotionHistory` (guarda o viewProj do quadro anterior; primeiro quadro e reset dao velocidade zero).
- **Testes:** 12 checks em `apps/editor/selftest.hpp` (bloco "Vetores de movimento"): camera parada, 1 m de camera a 10 m (sentido e valor), historico quadro a quadro, reset. Selftest D3D12 e Vulkan: 740 checks, 0 falhas.
- **Ordem:** o cabecalho foi escrito antes dos testes, e os testes foram rodados so depois (o passo "ver falhar" nao foi feito).
- **Nao feito:** passo 2 (memoria por vista Scene/Game no `GpuRenderer`), passo 3 (matriz anterior por proxy do Entity Manager), passo 4 (alvo RG16F no prepasso), passo 5 (escrita no `prepass.hlsl`) e passo 6 (consumidores: FSR 4 e TAA). Sem consumidor, o alvo so custaria largura de banda.
- **Porque para aqui:** o passo 2 em diante mexe no `GpuRenderer`, no Entity Manager e no prepasso, e precisa de medida no Profiler antes de ligar por padrao.

## Objetivo

Gravar, por pixel, o deslocamento em tela de cada superficie entre o quadro anterior e o atual. Isso destrava:

- FSR 4 / FSR 3.1 com temporal (`docs/planos/37_FSR_DX12_E_FRAMEGEN.md`): hoje o FSR 4 usa so EASU + RCAS (`gpu_renderer.hpp`, mensagem TOOL-W145 e aviso "temporal motion vectors arrive in a future update").
- TAA e MSAA leve (`docs/planos/35_PLANO_V09.md`, item M2).
- Denoiser temporal e meia resolucao com reprojecao do RT (`docs/planos/00_CHECKLIST.md`, linhas 311-312).

## O que ja existe no pipeline (evidencia)

| Peca | Onde | Situacao |
|---|---|---|
| GBuf do prepasso | `assets/shaders/hlsl/prepass.hlsl:5-8`, `:57-60` | RGBA16F: rgb = normal, g = material, w = distancia de view (0 = sem geometria). Nao tem canal de velocidade. |
| Matriz de mundo | `engine/render/include/tool/render/entity_manager.hpp:306-307`, `:362` | `setWorld34` sobrescreve a matriz. So a matriz do quadro atual e guardada; a anterior se perde. |
| Instancia do EM | `apps/editor/em_sync.hpp:326-402` (registro) | Sincroniza so a matriz nova (`kind 2`). Nao ha campo "matriz anterior". |
| Camera | `assets/shaders/hlsl/prepass.hlsl:9` (`viewProj`, `view`), `pbr.hlsl:15-16` | So o `viewProj` atual vai para a GPU. Nao existe o do quadro anterior. |
| Buffer "Motion" | `gpu_renderer.hpp:1110`, `assets/shaders/hlsl/motion_cull.hlsl` | Nao e velocidade: amplitude, frequencia, fase e t0 da animacao procedural do experimento `--gpu-motion`. |
| Quadro de luz | `engine/render/include/tool/render/lighting.hpp:346`, `:380` (`lastView_`) | Guarda a vista de luz do quadro (nao o anterior de camera). |

Conclusao: nada guarda o estado do quadro anterior. E preciso criar essa memoria.

## Avaliacao de desempenho (medido antes dos passos 2 a 6)

Medicao: `--bench-scene`, D3D12, RX 6500 XT, `TOOL_GPU_TIMERS=1` e `TOOL_BENCH_SYNC=1`, 200 quadros, copia da cena de teste (10 entidades, reflexo e GI ligados, 2 raios de GI).

| Config | Quadro | Passe RT na GPU |
|---|---|---|
| LP, 720p, resolucao cheia | 5,43 ms | `rt_lightprism` 0,456 ms |
| LP, 720p, meia resolucao | 4,46 ms | 0,184 ms |
| LP, 720p, 1 raio de GI | 5,26 ms | 0,399 ms |
| DXR, 720p, resolucao cheia | 5,88 ms | `rt_screen` 0,345 ms |
| LP, 1080p, resolucao cheia | 7,50 ms | 0,952 ms |
| LP, 1080p, meia resolucao | 6,76 ms | 0,294 ms |
| DXR, 1080p, resolucao cheia | 12,81 ms | 2,319 ms (rodada com todos os passes inflados; repetir) |
| DXR, 1080p, meia resolucao | 8,28 ms | 0,370 ms |

Conclusoes:
- Os vetores de movimento sozinhos so custam (um passe a mais, perto do custo do prepasso: ~0,1-0,2 ms a 1080p). O ganho vem dos consumidores.
- O maior ganho mensuravel e o RT em meia resolucao: -0,66 ms (LP) a -2 ms (DXR) a 1080p. Hoje a meia resolucao fica ruidosa; com acumulacao temporal (passo 6) ela pode virar o padrao.
- Reduzir de 2 para 1 raio de GI economiza pouco (0,06 ms a 720p): o custo do passe nao e dominado pelos raios de GI.
- O ruido do RT hoje e fixo por pixel (`Ign(id.xy)` sem indice de quadro em `rt_lightprism.hlsl`). Sem variar a semente por quadro, acumular quadros nao reduz ruido nenhum. O passo 6 precisa disso.
- Fora do escopo, mas maior que tudo acima: "GPU readback" de 1,4 a 2,3 ms por quadro no benchmark. Investigar depois.

## Passos (revisados pelo planejamento)

O RHI so tem um alvo de cor por passe (`IDevice::begin(target, depth, ...)`), entao o passo 4 nao usa MRT: a velocidade sai de um passe proprio.

- **Passo 2 - memoria por vista:** `GpuRenderer` guarda um `MotionHistory` por vista (Scene e Game). O editor informa a vista antes de `begin`. Troca de cena, mudanca de tamanho e salto de camera chamam `reset()`.
- **Passo 3 - matriz anterior por objeto:** o Entity Manager guarda a matriz anterior de cada proxy (vetor paralelo a `world_`). So objetos que moveram neste quadro ou no anterior entram no passe de objetos. O caminho legado (lista da CPU) fica so com movimento de camera.
- **Passo 4 - alvo de velocidade:** RG16F em resolucao de render, criado so quando algum consumidor pede (sem consumidor, nenhum custo).
- **Passo 5 - escrita:** (a) passe de tela cheia calcula o movimento de camera a partir de `GBuf.w` (distancia de view) e do viewProj anterior; (b) depois, so os objetos em movimento sao desenhados com teste de profundidade igual, gravando o movimento do objeto.
- **Passo 6 - consumidores:** (a) acumulacao temporal do GI/AO no `rt_refl_comp.hlsl` (historico RGBA16F, reprojecao pela velocidade, rejeicao por profundidade e normal, semente por quadro nos shaders RT), para tornar a meia resolucao o padrao com qualidade; (b) FSR 4 no Vulkan: **feito** (secao "Passo 6b"), desligado por padrao.
- **Fora:** frame generation (sem `supportsFrameGen`, sem backend DX12 do FFX) e TAA.

## Passos (versao original do rascunho)

1. Ler o pipeline inteiro antes de codar: `prepass.hlsl`, a criacao do GBuf em `gpu_renderer.hpp`, o upload de instancias do Entity Manager (`entity_manager.hpp`, `em_sync.hpp`), `pbr.hlsl`, o culling GPU (`entity_cull.hlsl`, `frustum_cull.hlsl`, `occlusion_cull.hlsl`) e os passes de RT (`rt_*.hlsl`). Este documento nao fez essa leitura completa.
2. Guardar o `viewProj` anterior por vista (Scene e Game sao vistas separadas, cada uma com o seu) no `GpuRenderer`.
3. Guardar a matriz de mundo anterior por proxy do Entity Manager: um vetor paralelo a `world_`, copiado em `setWorld34` antes da escrita. Objeto novo ou teleportado recebe a matriz atual (velocidade zero no primeiro quadro).
4. Criar um segundo alvo no prepasso (MRT), RG16F, so com a velocidade em UV. Nao reaproveitar `w` (distancia usada pelo SSR, SSAO e Tyndall).
5. No `prepass.hlsl`, calcular a posicao de clip com o `viewProj` atual e com o anterior e gravar a diferenca em UV. Objetos sem matriz anterior (EM por CPU, shape 1/2) gravam o `viewProj` anterior, entao so o movimento de camera conta.
6. Expor o alvo de velocidade ao FSR 4 (passo de `dispatchDx12`/Vulkan) e ao futuro TAA. Ate la, o alvo nao e lido por nenhum passe: custo de largura de banda sem ganho visual.

## Testes (antes de cada passo)

- Teste unitario (sem GPU) da matematica: com camera e objeto parados, a velocidade e zero; com a camera andando 1 m para a direita, o deslocamento de um ponto a 10 m e o esperado em UV. Fica em `apps/editor/tests/` ou na selftest.
- Teste de ciclo: a matriz anterior do proxy e a atual do quadro anterior (copia correta, sem atraso de um quadro extra).
- Teste de reset: troca de cena ou corte de camera zera a velocidade no quadro seguinte.
- Selftest d3d12 e vulkan: o alvo de velocidade e criado e nao gera erro de RHI.
- Verificacao visual: captura com objeto em movimento mostra o vetor coerente (cor proporcional a velocidade).

## Riscos

- Custo: um segundo alvo RG16F em tela cheia e leitura extra por pixel. Medir no Profiler antes de ligar por padrao.
- Objetos do Entity Manager sao desenhados pelo culling GPU; a velocidade precisa seguir o mesmo caminho (instancias com matriz anterior no buffer de instancias).
- Objetos na lista da CPU (selecionado, translucido, espelho) nao passam pelo mesmo caminho: podem ficar com velocidade errada no quadro de troca de lista.
- Jitter de TAA/FSR 4 muda o `viewProj` sem movimento real: o jitter precisa ser descontado.
- OpenGL nao tem FSR 1 nem o caminho HLSL: o alvo de velocidade so existe em Vulkan e D3D12 (a mesma restricao do FSR 4 hoje).
- Shaders de RT e reflexo nao usam velocidade ainda: nao mudar o comportamento deles sem teste proprio.

## Fora de escopo deste documento

Frame generation (FSR 3.1), TAA completo, reprojecao do RT e denoiser temporal. Cada um tem seu proprio plano.
