# 64 - Arquitetura do quadro: CPU x GPU e estabilidade de FPS

Atualizado em 2026-12-06. A parte 1 e o que foi **medido**; a parte 2 e a analise estatica feita antes das medicoes (as linhas de codigo citadas sao daquele momento).

# Parte 1. Medido

| Cenario (Play, camera girando, RX 6500 XT, monitor 120 Hz com VSync) | fps | media ms | p99 ms | CPU ms |
|---|---|---|---|---|
| So Game, D3D12: no inicio | 16,9 | 59,1 | 74,9 | 53,7 |
| So Game, D3D12: grade sem recriar buffers | 88,9 | 11,3 | 25,2 | 9,0 |
| So Game, D3D12: + zero-copy pela visibilidade real e janela Scenes | 116,0 | 8,6 | 14,4 | 3,4 |
| Scene + Game lado a lado, D3D12: com leitura pela CPU | 73,6 | 13,6 | 16,9 | 7,6 |
| Scene + Game lado a lado, D3D12: copia por vista na GPU | 116,3 | 8,6 | 13,8 | 4,4 |
| Scene + Game lado a lado, Vulkan: copia por vista na GPU | 117,7 | - | 11,5 | 4,2 |
| Game com objeto em movimento, D3D12: BVH refeita a cada quadro | 115,4 | 8,7 | 13,7 | 5,0 |
| Game com objeto em movimento, D3D12: BVH so reajustada (Refit) | 117,1 | 8,5 | 11,0 | 3,9 |

## O que a medicao mudou na analise

- **Suspeito n. 1 da analise (BVH) nao explicava a queda.** Era a grade da vista Game recriando 28 buffers por quadro. A BVH custava 1,4 ms nesta cena com um objeto em movimento; hoje 0,19 ms.
- **Duas vistas** perdiam ~5 ms lendo a imagem da GPU para a CPU e mandando de volta. Hoje a imagem nao sai da GPU.
- **Forcar 4 nucleos** continua sem utilidade: o trabalho de CPU do quadro e ~4 ms, quase todo na thread principal.

## Onde o tempo vai hoje (Scene + Game, D3D12, medias por quadro)

| CPU | ms | GPU | ms |
|---|---|---|---|
| Desenho da UI (total) | 2,6 | Light Prism (reflexo, GI, AO por raios) | 3,2 |
| - janela Scenes | 1,2 | Opaco | 1,2 |
| - janela Settings | 0,5 | Sombras | 1,0 |
| - janela Profiler (pico ~6) | 0,3 | SSAO | 0,8 |
| Vista Game | 0,9 | Acumulacao temporal do RT | 0,6 |
| Vista Scene | 0,75 | Bloom | 0,26 |
| Trabalho total da CPU | 4,4 | Soma dos passes | 7,4 |

As linhas por janela e por passe vem da medicao com leitura pela CPU, feita minutos antes na mesma cena. A soma da GPU (7,4 ms) esta perto do limite de 8,3 ms dos 120 Hz: o proximo ganho de folga esta no Light Prism e nas sombras, nao na CPU.

As quedas isoladas e o ritmo dos quadros foram tratados depois: resultados na secao A.2 do doc 62, frame pacing no doc 65. Nessas ultimas medicoes o editor estava com o limite de 120 FPS, e nao com VSync; as tabelas acima dizem "VSync", mas provavelmente usaram a mesma configuracao.

# Parte 2. Analise estatica (antes das medicoes)

Escopo: análise estática (nada foi compilado, medido nem editado). Tudo abaixo é leitura de código com `arquivo:linha`.
Onde digo "provável" é inferência; onde digo "confirmado" o código prova o comportamento (não o impacto em ms).
Caminhos relativos à raiz do repo. `ES` = `apps/editor/editor_state.hpp`, `GR` = `engine/render/include/tool/render/gpu_renderer.hpp`,
`DD` = `engine/rhi_diligent/src/diligent_device.cpp`.

---------------------------------------------------------------------------------------------------

## 0. Resumo executivo

Fato-chave que muda a leitura do sintoma: `Present()` em `DD:596-612` termina com `frameFence_->Wait(N-2)`. Ou seja, "55 ms esperando no Present" quer dizer
que a GPU ainda tinha ≥2 quadros de trabalho enfileirados (ou o vsync/DWM segurou). Um pico puramente de CPU deixaria a GPU ociosa e o quadro seguinte NÃO
esperaria no Present. Logo o padrão "quadro CPU 40-57 ms, depois quadro ~55 ms no Present" é o de **um pico de CPU que também gera trabalho caro de GPU**
(ou dois picos encadeados), não de um pico só de CPU. O candidato que produz os dois ao mesmo tempo é a reconstrução + reenvio da BVH da LightPrism.

Top 5 (detalhes na seção 3):
1. (b) `rtSignature()` muda quando QUALQUER MeshRenderer visível se move (jogador, corpo de física, Mover) -> BVH SAH single-thread + `ExportFlat` + 3 uploads + lista de emissores, tudo na thread principal, dentro de `Zone::GpuRender`. O bench headless só orbita a câmera, nunca mexe em malha, por isso não reproduz.
2. (c) Play usa `dt = lastFrameMs()` (variável) -> um quadro lento vira N passos de física no seguinte (até 5, sem orçamento) que mexem mais corpos -> mais rebuilds. `--bench` usa `benchDt` fixo e esconde isso.
3. (a, reformulada) Scene + Game abertos em Play = 2 renders RT completos por quadro + caminho de readback/upload (sem zero-copy) + `rtSig_` único compartilhado entre as vistas (pode oscilar se as vistas escondem objetos diferentes). Não é stall de sincronização (o readback é assíncrono), é custo dobrado de GPU e risco de rebuild duplo.
4. Câmera em movimento invalida o cache de sombras (`shadowSignature` inclui eye/target/up, `ES:~1750`) e quebra a história do RT-accum em giros >60 graus/quadro (`motion_vectors.hpp:62`): custo de GPU que só aparece com a câmera se movendo.
5. `ParallelPool` com `hardware_concurrency()-1` workers, sem prioridade/afinidade, barreira que espera o bloco mais lento: sensível a preempção do Windows (ganho/risco na seção 4).

---------------------------------------------------------------------------------------------------

## 1. Walkthrough do quadro em Play com Scene + Game abertos (ordem real)

Loop: `apps/editor/main.cpp:5275` `while (!quit)`.

| # | Estágio | Onde | Observação |
|---|---|---|---|
| 1 | Espera/ritmo do quadro (`frame_pacing`) | main.cpp:5276-5319; `frame_pacing.hpp` `Pacer::decide` | Em Play `in.playing=true` -> sempre desenha, sem espera. `SDL_WaitEventTimeout` só em idle. |
| 2 | `applyPendingApi`, vsync do swapchain | main.cpp:5321-5322 | `fpsMode` padrão = 4 (sem limite) `ES:728`; `setPresentVsync(fpsMode==0)`. |
| 3 | `debug().beginFrame()`, `prof.beginFrame()` | main.cpp:5323-5324 | `lastFrameMs_` é o quadro ANTERIOR (usado como dt). |
| 4 | Roteador de painéis, tooltips | main.cpp:5326-5432 | CPU leve. |
| 5 | Laço de eventos SDL + UI dos painéis (`handleEvent`) | main.cpp:5435-5605 | Zona `Events`. |
| 6 | `ed.tick(dt)` com `dt = lastFrameMs()/1000` | main.cpp:5613 -> `ES:~2790-2845` `tick` | Narrative, **scripts** (`tickScripts`), spawners, movers, **`stepPlay`**. Zona `Update`. |
| 6a | `stepPlay`: input, Tools (Move/Follow/Spin), `stepPhysics2D`, **`play.world.Simulate`**, sync paralelo Newtoon->ECS (com interpolação), eventos de colisão | `editor_play.hpp:218-370`; `Simulate` em `newtoon_world.hpp:188-240` | dt clampado a 0.1 (`editor_play.hpp:220`); acumulador clampado a 0.25 e máx 5 passos (`newtoon_world.hpp:208,27`). Zona `Physics` (+ sub-zonas). |
| 7 | `updateFx` (partículas), `processImports`, `tickNtbc`, troca de projeto | main.cpp:5614-5625 | |
| 8 | `beginViewsFrame()`, layout do dock, Inspector/Settings `prepare` | main.cpp:5639-5690 | |
| 9 | `drawSceneWindow` -> `updateSceneTexture` -> `renderView(vi=0)` | main.cpp:5690, 2037-2076; `ES:1953` | Em Play `viewsIdle()` é falso (`ES:735`), então re-renderiza todo quadro. |
| 9a | `renderScene`: `beginWorldMatFrame` (cache de matrizes, incremental), luzes, `lightRig.build`, `shadowSignature`, `materials.poll` (1 Hz), oclusão CPU (se `occCpu`), `updateRegionStreaming`, EM sync | `ES:2069-2420`, `editor_hier.hpp:229` | Zonas `ScenePrepare` / `ScenePrepLights`. |
| 9b | **`gpu.begin` + (LP BVH): `rtSignature()`, rebuild BVH, `ExportFlat`, `setLightPrismBvh`** | `ES:2425-2481` | Dentro de `Zone::GpuRender` (começa em `ES:~2290`); NÃO tem zona própria. |
| 9c | `gpu.setLighting`, lista de desenho (EM / persistente / CPU), `gpu.end()` | `ES:2483-2570`, `GR:1321` | CPU grava comandos; GPU executa depois. |
| 9d | Entrega da imagem: zero-copy OU `readbackAsync` + resample + upload | `ES:2587-2640`, `canZeroCopyView` `ES:809-814` | Com Scene E Game abertos: `return false` -> caminho de readback. |
| 10 | `drawGameWindow` -> `updateGameTexture` -> `renderView(vi=1)` (até 2 câmeras Principal, todas com vi=1) | main.cpp:5691, 2098-2117, 2185-2196 | Mesmo pipeline do 9. |
| 11 | Desenha painéis restantes e a UI | main.cpp:5692-6160 | Zona `Ui`. |
| 12 | `uiGpu->flush` (UI inteira num submit) | main.cpp:6166 | |
| 13 | `endRenderStatsFrame()` -> `DiligentDevice::present()`: `EnqueueSignal` + `Flush` + `swapchain->Present` + `Flush` + **`frameFence_->Wait(N-2)`** + `FinishFrame` | main.cpp:6181-6183; `DD:429, 596-612` | Zona `Present`. É AQUI que "espera no Present" aparece. |
| 14 | Limitador manual de FPS (só `fpsMode` 1-3): `SDL_DelayNS` + spin | main.cpp:6212-6226 | Padrão 4 = desligado. |
| 15 | `++frame`, bench | main.cpp:6227+ | |

Ponto de atenção: `tool::debug().lastFrameMs()` (main.cpp:5613, 5616, 5638) é a duração completa do quadro anterior, incluindo Present/GPU wait (mede de `beginFrame` a `endFrame`, `debug.hpp:128-135`). Então todo pico de GPU vira um dt grande no quadro seguinte (física, partículas, movimento de câmera).

---------------------------------------------------------------------------------------------------

## 2. Tabelas

### 2.1 Tarefas da CPU

Thread: M = principal; P = ParallelPool (workers hw-1 + chamador); A = áudio (miniaudio callback); B = std::async/std::thread de fundo.
"Só Play/Game" = só ocorre em Play ou só na vista Game.

| Estágio | Thr | Frequência | Custo (classe) | Pode travar? (sync) | Só Play/Game? |
|---|---|---|---|---|---|
| Eventos/UI dos painéis | M | todo quadro | baixo | não | não |
| `stepPlay` Tools (FollowTarget varre TODOS os `Name`: `editor_play.hpp:~262`) | M | todo quadro Play | baixo, O(N) por follower | não | Play |
| `Newtoon::Simulate` (até 5 passos, sem budget: `stepBudgetMs=0` `newtoon_world.hpp:36`) | M+P | todo quadro Play | médio-alto, escala com dt anterior | não, mas a barreira do pool espera o worker mais lento | Play |
| Sync Newtoon->ECS + interpolação (`GetInterpolatedTransforms`, `newtoon_world.hpp:119`) | M+P | todo quadro Play | médio, O(corpos) | não | Play |
| `tickScripts` (DLL C++ nativo) / `launchBackgroundBuild` (compila C++ em thread) | M / B | todo quadro / só ao (re)compilar | baixo / alto (processo do compilador disputa núcleos) | `std::future` não bloqueia | Play |
| `beginWorldMatFrame` (cache de matrizes) | M+P | quando muda Transform/Parent | incremental (`wmUpdateIncremental`) ou O(N) paralelo | não | não (mas em Play muda todo quadro se algo se move) |
| `collectLights`, `lightRig.build`, `shadowSignature`, `casterSignatureEpoch` | M | por vista, todo quadro | baixo-médio | não | não |
| `materials.poll` (2 `stat` por material carregado, 1x/s, por vista) | M | 1 Hz (`material_cache.hpp:26-37`) | baixo, mas I/O de disco/antivírus | I/O síncrono: pico periódico | não |
| `updateRegionStreaming(cam.eye)` | M | por vista | ? (não auditado a fundo) | possível carga síncrona de região | não |
| **`rtSignature()`** (hash O(N) de matrizes+cor+material de todo MeshRenderer visível) | M | por vista, todo quadro com RT-LP | médio, O(N) | não | RT ligado |
| **BVH build SAH single-thread** (`rtBvh_->Build`, `BvhBuild::BinnedSah`, `Bvh.cpp:237-256`) + loop de triângulos `transformPoint` + `rtTriInfo_` | M | **quando `rtSig_` muda** (qualquer MeshRenderer visível mexeu) | **alto, O(triângulos TOTAIS da cena)** | não, mas ocupa 100% da M | RT ligado |
| **`ExportFlat` + `leafMats` + `verts4` + lista de emissores** | M | quando `lpGpuSentSig_ != sig` | médio-alto | não | RT ligado |
| `drawChunks` (monta `std::map` grade por chunk a cada vista) | M | por vista | baixo-médio c/ voxels (alocação) | não | só cena com VoxelChunk |
| Lista de desenho (EM: só `emCpuList_`) | M | por vista | baixo com EM | não | não |
| `readbackAsync` (memcpy linhas, BGRA->RGBA) + resample + `updateDynamic` (`UpdateTexture`) | M | por vista, quando NÃO é zero-copy | baixo-médio (~3,7 MB x 2 vistas a 720p) | Map é DO_NOT_WAIT (`DD:795`); não bloqueia | quando Scene+Game abertos |
| `Present` (`Flush`+`Present`+`fence->Wait(N-2)`) | M | todo quadro | = espera da GPU | **SIM** (`DD:608`) | não |
| Áudio (mix) | A | contínuo | baixo | não | Play |
| `perfWarn.check` | M | a cada 30 quadros | baixo | não | não |

### 2.2 Tarefas da GPU

| Estágio (zona GPU) | Frequência | Custo | Observação | Só Play/Game? |
|---|---|---|---|---|
| Sombras CSM + pontuais (`shadow`, `GR:1476,1519`) | **re-renderiza quando `shadowSignature` muda** (câmera mexe -> muda) | médio-alto | cache "sleeper" por vista | câmera em movimento |
| Prepasso/opaco PBR/culling GPU/Hi-Z/EM compute | todo quadro/vista | médio | | não |
| Motion vectors (`motion.hlsl`) | todo quadro/vista, se há consumidor (RT temporal ligado) | baixo-médio | | RT-accum ligado |
| SSAO (`ssao`), skybox sólido, transparentes, partículas, Tyndall | todo quadro/vista | baixo-médio | | não |
| **RT LightPrism: `rt_lp_giao` (GI+AO) + `rt_lightprism` (reflexo)** (`GR:1950-1995`, `dispatchRtPass GR:2541`) | todo quadro/vista | **alto** (compute traversal da BVH, 3 raios GI, meia resolução com `rtScale=1`) | 2 dispatches por vista => 4 por quadro com Scene+Game | RT ligado |
| `rt_accum` (`GR:2640-2662`) | todo quadro/vista | baixo-médio | história perdida em corte de câmera | RT temporal |
| `UpdateBuffer` da BVH (nós, verts4, mats, emissores) | quando a assinatura muda | médio (10 MB por 100k tris, ~3 ms em PCIe 3 x4 só de cópia) + barreiras de estado | `GR:1010-1050` | RT ligado e cena mexendo |
| Bloom, FXAA, PostFx, FSR | todo quadro/vista | baixo-médio | | não |
| Cópia para staging (readback) + sinal de fence + `Flush` extra | por vista, não zero-copy (`DD:832-835`) | baixo (cópia) | 2 submits extras por quadro | Scene+Game |
| `UpdateTexture` da UI (vistas) | por vista | baixo (~2 ms PCIe 3 x4 a 720p x2) | | Scene+Game |
| UI SpriteUI | todo quadro | baixo | | não |
| Fim: fence do quadro N | todo quadro | - | CPU espera N-2 (`kMaxFramesInFlight=2` `DD:96`) | não |

---------------------------------------------------------------------------------------------------

## 3. Pontos de sincronização CPU↔GPU e rebuilds/alocações O(N): ranking de suspeitos

### 3.1 Todos os pontos de sync encontrados

| Ponto | Local | Bloqueia? | Ativo no caminho normal? |
|---|---|---|---|
| `frameFence_->Wait(N-2)` | `DD:608` | sim, até a GPU terminar o quadro N-2 | **sim, todo quadro** |
| `swapchain->Present(vsync?1:0)` | `DD:602` | só vsync / backbuffers cheios | sim |
| `readTextureAsync` (Map `DO_NOT_WAIT`, anel de 2, fence) | `DD:767-837` | não; se anel cheio retorna sem copiar (`DD:821`); `ctx->Flush()` extra (`DD:835`) | sim, Scene+Game |
| `readTexture` síncrono (`CopyTexture`+`WaitForIdle`) | `DD:680-731` | **sim** | só testes / screenshot (`captureOffscreen`) e fallback `slot>7` (`DD:768`) |
| `readBuffer` (`WaitForIdle`) | `DD:871-884`; `GR:2195, 2209, 2235` | **sim** | só `benchSync` (`TOOL_BENCH_SYNC=1`) e testes |
| `BuildBLAS`/`BuildTLAS` + `WaitForIdle` | `DD:508, 561` | **sim** | só DXR/RayQuery (backend 0/2/3). Com `rtBackend=1` (LP) não roda (`GR:1585`). Se o Auto cair em DXR, cada rebuild de TLAS para tudo. |
| `destroy()` de recurso (antes WaitForIdle, agora graveyard) | `DD:343-348, 422-425` | não | ok |
| `ensureBuffer` recria buffer ao crescer (dobra capacidade) | `GR:3690-3700` | não bloqueia (destroy diferido); aloca na GPU | só ao crescer |
| `ctx->UpdateBuffer` USAGE_DEFAULT da BVH | `DD:367-369` | pode alocar página de upload (D3D12) | ao mudar assinatura |
| `materials.poll` (stat de arquivo) | `material_cache.hpp:26` | I/O | 1 Hz |
| `lib.texture()` primeira vez: decodifica PNG/JPG síncrono | `project.hpp:226-238` | I/O + decode na M | primeira referência |

Conclusão sobre (a): **não existe WaitForIdle/Map bloqueante no caminho do Game view com 2 vistas**; o readback é deliberadamente assíncrono
(`DD:762-767` comentário) e o anel é 2. O que há é custo (memcpy+upload ~2-4 ms de CPU, 2 `Flush` extras, imagem 1-2 quadros atrasada) e
trabalho de GPU dobrado. Hipótese (a) é **contribuinte, não causa de 40-55 ms** isoladamente.

### 3.2 Hipótese (b): rebuild da BVH. **Suspeito nº 1 (provável).**

Evidência:
- `ES:1673-1695` `rtSignature()`: mistura `worldMat(e)` (16 floats) de TODO MeshRenderer visível -> qualquer objeto em movimento muda `sig`.
- `ES:2439-2481`: se `!rtBvh_ || sig != rtSig_` reconstrói TUDO (`rtTris` de todos os triângulos da cena transformados, `Build` SAH), depois `ExportFlat` (`ES:2469`) e `setLightPrismBvh` (`GR:1010`: copia `verts4`, 3 `updateBuffer`, varre emissores + `weightEmitters`). Nada de refit nem BVH estática+dinâmica.
- `Bvh::Build` default `BinnedSah` (`Bvh.hpp:77`) é recursivo single-thread (`Bvh.cpp:38-90`, usa `std::nth_element`).
- Roda por vista (Scene e Game), todo quadro: o `rtSignature()` O(N) custa por vista mesmo sem rebuild.
- Cai na zona **`GpuRender`** ("GPU render/submit"), não em `ScenePrepare`: em `spikes.on`/profiler o pico aparece como "GPU render/submit", o que engana (parece GPU, é CPU).
- Por que o bench não reproduz: `--bench-scene`/`camera.orbit` orbita só a câmera (`benchCamera`, main.cpp:~5690), nenhuma malha se mexe -> `sig` estável -> custo 0 (comentário `GR:1009` "custo 0 em cena estática"). No jogo real, "mexer a câmera" em Play normalmente é um player/follow: o corpo do jogador (MeshRenderer) muda de matriz todo quadro -> rebuild todo quadro enquanto se move; parado, volta a 80 FPS. Isso casa com "só com a câmera/jogador se movendo" e "Scene view não mostra" (se a Scene só orbita).
- Intermitência: com física a 60 Hz e render ~80 FPS, sem interpolação a matriz só muda nos quadros com passo (`newtoon_world.hpp:212-224`); com `enableInterpolation` (`editor_play.hpp:162,319`) muda todo quadro enquanto há movimento. O custo por rebuild escala com os triângulos TOTAIS (cena inteira, não só o objeto móvel).
- Link com o Present lento: após o rebuild, a GPU recebe 3 `UpdateBuffer` grandes em buffers que o compute RT lê como SRV (barreiras de transição), e o RT roda 2x por vista; o quadro seguinte espera `fence(N-2)`.
- Ordem de grandeza (estimativa, NÃO medida): SAH binned ~0,5-1 µs/triângulo -> 50k tris ≈ 25-50 ms. Casa com 40-57 ms para ~50-100k triângulos RT.

Sub-risco dentro de (b), **oscilação entre vistas** (condicional): `rtSig_`/`rtBvh_` são UM cache compartilhado (`ES:477-479`) mas `rtSignature()` e a construção usam `hiddenInView(e)` (`ES:2016-2023`), que depende da vista: `renderIsolated_ = (vi==0)` (`ES:2071`, isolamento só na Scene) e `renderLayerMask_` (a câmera Game passa `c->layerMask`, main.cpp:2142; a Scene usa ~0 ou o da câmera em `sceneGameMode`). Se a máscara de layer da câmera Principal NÃO for "todas", ou houver objeto isolado, a assinatura difere entre Scene e Game -> **2 rebuilds completos + 2 reenvios à GPU por quadro, mesmo sem nada se mexer**. Verificar `CameraComp::layerMask` da câmera e `isolatedRoot`. A BVH de RT descreve o mundo, não a vista: deveria ignorar `hiddenInView` (usar só `rtLayerMask`). Também `material(e,mr)` com `highlight` (Scene, `vi==0`) pinta `albedo*1.25` do selecionado nos dados da BVH enquanto a assinatura não vê isso (inconsistência de dados entre vistas, não de desempenho).

### 3.3 Hipótese (c): física/Play. **Suspeito nº 2 (provável).**

- dt do Play = `lastFrameMs` (main.cpp:5613), variável. Newtoon: `acc_ += clamp(dt,0,0.25)` (`newtoon_world.hpp:208`), laço até `maxStepsPerFrame=5` (`:27`), `stepBudgetMs=0` (sem orçamento, `:36`), adaptive off (`:37`). Sem espiral infinita (acc_ zera ao bater o limite, `:228-233`, e `stepPlay` clampa dt a 0,1), mas **há realimentação**: quadro de 55 ms -> 3 passos (a 60 Hz) no seguinte -> mais corpos acordados/movendo -> mais rebuilds de BVH e mais custo -> dt maior. O teto é 5 passos/quadro. Se um passo custa ~8-10 ms, 5 passos = 40-50 ms: bate com o pico de 40-57 ms.
- `--bench` passa `benchDt` fixo (main.cpp:5613) -> um passo por quadro, sem catch-up: a variante headless não pode reproduzir isso.
- Quando bate o limite, `acc_=0` e `Alpha()` fica 0 (`newtoon_world.hpp:114-117`): a interpolação desenha a pose do passo ANTERIOR por um quadro (recuo visual de ~1 passo). Não é de desempenho, mas parece engasgo.
- Scripts: `tickScripts` roda DLL nativa por quadro (`editor_scripts.hpp:135-149`); `spawnCopy`/`destroy` por script causam mudança estrutural -> rebuild de BVH e EM. `launchBackgroundBuild` (`script_host.hpp:609`) roda um compilador em thread/processo e disputa núcleos com o pool: só quando (re)compila.
- Alocações por quadro (menores): `principalCameras()` devolve `std::vector` (chamado em `stepPlay` e `drawGameSui`), `std::vector<tool::Light> lights` por vista, `std::map grid` em `drawChunks`, `rtTris`/`rtTriInfo_` a cada rebuild (`ES:2442-2443`). Não explicam 40 ms, mas alimentam jitter de heap.

### 3.4 Suspeitos novos

N1. **Dois renders RT completos por quadro em Play** (Scene + Game, `viewsIdle()` falso em Play `ES:735`). RT LP = 2 dispatches x 2 vistas, mais rt_accum x2, motion vectors x2, sombras x2. Se a GPU (6500 XT) já está perto do limite a 80 FPS, qualquer evento (rebuild, sombra) a joga para >50 ms e o `fence(N-2)` expõe isso no Present. Mitigação: renderizar a Scene a taxa reduzida/sem RT enquanto Play + Game aberto.

N2. **Câmera em movimento invalida cache de sombras**: `shadowSignature` mistura `cam.eye/target/up` cruos (`ES:~1738-1755`); parada reaproveita os mapas (`shadowPassSkipped`), em movimento re-renderiza CSM todo quadro (CPU monta lista de casters `emShadowList_`/`drawShadowOnly`, `ES:2494-2515`, mais GPU). Com `snapToTexels` ligado dá para assinar as matrizes de cascata arredondadas em vez da câmera crua. Esse custo existe na Scene também; some em quem não vê sombras.

N3. **RT-accum perde história em giro rápido**: `MotionHistory::step` zera a história se `dot(fwd,prevFwd) < 0.5` (giro >60 graus em um quadro) ou salto >25 m (`motion_vectors.hpp:60-64`). Em quadros de 55 ms, um giro de mouse comum passa de 60 graus -> corte -> GI/AO voltam a 1 amostra (ruído visível, não custo). Considerar limite por tempo ou por velocidade angular.

N4. **`materials.poll`** 1 Hz, por vista (`ES:2118`, `material_cache.hpp:26-37`): 2 syscalls por material carregado, em disco com antivírus pode dar dezenas de ms: pico PERIÓDICO a cada ~1 s, independente da câmera. Confirmar olhando a periodicidade dos picos com `spikes.on`.

N5. **Pool de threads com barreira** (seção 4): quadro espera o bloco mais lento de cada `parallelFor` (`parallel.hpp:100-110`).

N6. **Condicionais (só se houver no cenário)**: grade do Game (`showGridGame`, `GameGrid::Sync` por quadro: `ES:2102-2104`, padrão false); 2 câmeras Principal (as duas usam `vi=1` e dividem história de movimento, RT-accum e `sigGpu`: thrash `main.cpp:2186-2196`); Light Probes `autoBake` (captura de faces por software, UMA face por quadro: `ES:1966, 1806-1830`; `probeLineBlocked` a cada quadro); VoxelChunks.

### 3.5 Ranking final

| # | Suspeito | Hipótese | Por que | Confiança |
|---|---|---|---|---|
| 1 | Rebuild+reenvio da BVH por mudança de matriz | (b) | `ES:1673, 2439-2481`; bench não mexe malhas; zona GpuRender engana | alta que existe; média que é a causa dominante |
| 2 | dt variável -> catch-up de física -> mais rebuilds | (c) | `main.cpp:5613`, `newtoon_world.hpp:208-233` | média |
| 3 | 2 vistas RT + readback sem zero-copy (+ possível rebuild duplo por `hiddenInView`) | (a)+novo | `ES:809-814, 2071, 2016` | média |
| 4 | Câmera mexe -> sombras re-renderizadas / história RT perdida | novo | `ES:1738`, `motion_vectors.hpp:62` | média-baixa |
| 5 | Pool sem prioridade + barreira / `materials.poll` 1 Hz | novo | `parallel.hpp`, `material_cache.hpp:26` | baixa-média |

Como separar rapidamente (sem editar lógica): olhar no profiler qual zona estoura no quadro de 40-57 ms.
- `GpuRender` alto -> BVH (b) (ou submissão). `Physics` alto -> (c). `GameRender`/`SceneRender` alto com `GpuRender` baixo e `ScenePrepare` alto -> sombras/assinaturas. `Present` alto no quadro seguinte -> GPU. `GpuReadback` alto -> (a) (esperado baixo).
- `TOOL_GPU_TIMERS=1` (`DD:gpuTimersEnabled`, usado no bench main.cpp:~6240) dá `rt_lp_giao`, `rt_lightprism`, `rt_accum`, `shadow`: confirma se a GPU tem pico próprio.

---------------------------------------------------------------------------------------------------

## 4. Threading e a ideia "forçar ao menos 4 núcleos em alta atividade"

### 4.1 Fatos

- Pool único: `ParallelPool` (`engine/core/include/tool/core/parallel.hpp:55-190`). Workers = `min(hardware_concurrency, 64) - 1` (`:140-141`), ou seja TODOS os processadores lógicos (com SMT, 12/16/…); chamador + workers. O Newtoon usa o mesmo pool via `SetParallelBackend` (`engine/physics/src/newtoon_engine.cpp:17`); não há segundo pool.
- Sem prioridade, sem afinidade, sem MMCSS, sem EcoQoS/PowerThrottling: grep por `SetThreadAffinityMask|SetPriorityClass|SetThreadPriority|timeBeginPeriod|ProcessPowerThrottling|AvSetMmThreadCharacteristics` em `apps/` e `engine/` não retorna nada (só `std::thread::hardware_concurrency` em `parallel.hpp:140`, `soft_renderer.hpp:455,618`, `perf_warnings.hpp:59`).
- Workers dormem em `condition_variable`; só giram (`kSpin=100 us`) dentro de rajadas de ≥8 chamadas coladas (`parallel.hpp:55-67, 118-120`). Acordar um worker dormindo custa dezenas de µs (e mais ainda em núcleo "E"/estacionado).
- Barreira: o chamador termina os próprios blocos e espera `done_ == total_` (`parallel.hpp:100-107`). Se um worker pegou um bloco e foi preemptado pelo Windows (há ~hw threads do pool + thread principal + threads do driver D3D12/AMD + áudio + SDL), o quadro inteiro espera. `kOversub=4` (`:53`) ameniza.
- Limitador de FPS: padrão sem limite (`fpsMode=4`, `ES:728`). `fpsMode` 1-3 usa `SDL_DelayNS` até 2 ms antes do prazo e gira (`main.cpp:6212-6226`), correto. Em idle usa `SDL_WaitEventTimeout` (`main.cpp:5307`). Em Play nunca dorme.
- Resolução do timer: o código não chama `timeBeginPeriod`. O SDL3 costuma aplicar 1 ms por padrão (`SDL_HINT_TIMER_RESOLUTION`), mas NÃO confirmei no binário usado; verificar (ver 4.3).
- Threads de fundo: `ntbc_import.hpp:213` (importação), `script_host.hpp:613` (compilação C++), `gpu_renderer.hpp:2044` (hot-reload de shader), `debug.hpp:177` (watchdog), miniaudio.

### 4.2 Avaliação das ideias

| Ideia | Ajuda? | Efeito esperado | Risco |
|---|---|---|---|
| Aumentar nº de workers | **Não** | O pool já usa todos os lógicos. Mais threads só aumenta oversubscrição e a chance de bloco preemptado. | piora |
| **Reduzir** workers para núcleos físicos (ou `hw-2`, deixando 1-2 livres para M, driver e áudio) | Provável sim | Menos preempção; barreira mais estável. Ganho em p99 maior que em média. | pouco ganho em CPUs com poucos núcleos |
| Afinidade para "4 núcleos" | Não recomendo | Fixar a thread principal e os workers em núcleos reservados reduz migração, mas em CPU híbrida/SMT pode cair em E-cores ou no par SMT do núcleo ocupado; o Windows já escalona melhor. | alto (pior desempenho em picos, conflito com a thread do driver) |
| `SetPriorityClass(ABOVE_NORMAL)` + `SetThreadPriority(ABOVE_NORMAL)` na thread principal (e workers) | Sim, barato | Reduz preempção por processos de fundo (Defender, Chrome). | baixo; evitar HIGH/REALTIME (pode matar o sistema/entrada) |
| Desligar EcoQoS: `SetProcessInformation(ProcessPowerThrottling, EXECUTION_SPEED off)` | Sim, barato | Windows 11 pode jogar threads para E-cores/baixa frequência quando considera o processo "eficiência". Foreground normalmente não é afetado, mas é seguro ligar para o processo inteiro. | baixo (mais consumo) |
| `timeBeginPeriod(1)` | Só se o SDL não fizer | Garante `SDL_DelayNS`/`WaitEventTimeout`/condvar com precisão de 1 ms. | baixo (consumo em idle; no Win11 é por processo) |
| MMCSS `AvSetMmThreadCharacteristics("Games")` na thread principal | Sim, barato | Prioridade de agendamento multimídia e menos jitter. | baixo |
| Limitador "busy-wait" | Não resolve picos | Só estabiliza ritmo quando há folga (fpsMode 1-3, que já gira os últimos 2 ms). Gira um núcleo a 100%, rouba CPU dos workers. | aquecimento, pior com poucos núcleos |
| Core parking | Raramente | Em desktop Win11 costuma estar desligado; em notebook/plano "Equilibrado" pode estacionar. Recomendar plano "Alto desempenho"/"Desempenho máximo" para testar. | nenhum no código |

### 4.3 Recomendação concreta

1. Medir primeiro (nenhuma mudança de código): em Play com o travamento, abrir o Gerenciador de Tarefas/Process Explorer (threads) e ver se o pool tem threads em "Wait: preempted" ou o quadro inteiro fica numa única thread (BVH, física = single). Se o pico for BVH, **threads extras não resolvem**: a BVH SAH é single-thread. A solução é de arquitetura (seção 7, F1-F3), não de afinidade.
2. Só depois, aplicar na inicialização do editor (main.cpp antes do laço): `SetPriorityClass(ABOVE_NORMAL_PRIORITY_CLASS)`, `SetProcessInformation(ProcessPowerThrottling, ControlMask=EXECUTION_SPEED, StateMask=0)`, `AvSetMmThreadCharacteristics(L"Games", ...)` na thread principal, e `timeBeginPeriod(1)` se `NtQueryTimerResolution`/`powercfg /energy` mostrar 15,6 ms. Expectativa: reduz o p99 em alguns ms (2-10 ms em máquina carregada), **não** elimina um pico de 40-55 ms de origem lógica.
3. Fazer `ParallelPool` usar `max(1, hw_logico/2 ... hw-2)` configurável (Settings/variável `TOOL_THREADS`) e comparar p99 com `perf.bench`. Manter o pool de worker atual como padrão até medir.
4. NÃO fixar afinidade e NÃO adicionar busy-wait por padrão.

---------------------------------------------------------------------------------------------------

## 5. Carga de dados síncrona na thread principal (primeiros quadros de Play / uso)

| Item | Onde | Quando | Efeito |
|---|---|---|---|
| Textura de albedo/normal: `lib.texture(rel)` decodifica PNG/JPG do disco na primeira consulta (`loadImageFile`) | `project.hpp:226-238`; chamado por `materialFor` `ES:2060-2064` | primeira vez que um objeto visível a referencia | hitch de dezenas de ms por textura grande; falhas ficam em cache |
| Upload de textura/malha para GPU na primeira vez que `gpu.draw` vê o objeto (cache por `Mesh*`/`Texture*`) | `GR` (cache `meshes_`) | primeiros quadros após Play/Load | picos nos 1-3 primeiros quadros |
| `lib.model(path)` (glTF/OBJ) | `ES:2035` (`pieces`) | primeira vez | parse síncrono |
| NTBC decode (textura comprimida própria) | `ntbc.hpp` (535 linhas), import em `ntbc_import.hpp:213` roda em thread; a LEITURA no render é síncrona | ao carregar | conferir se `lib.texture` usa NTBC síncrono |
| Início do Play: `captureState()` (snapshot inteiro da cena), `bakeWorld`, `startPhysics` (`play.world.Rebuild`), `startScripts` (carrega/compila DLL), `startNarrative` | `ES:~2800-2812`, `editor_play.hpp:150-210` | 1 vez ao apertar Play | pico de 100+ ms, esperado |
| PSOs/shaders: compilados em `GpuRenderer::init` (75 `createPipeline/createShader`), não por objeto; hot-reload é `std::async` (`GR:2044`) | `GR:~430-740, 3816+` | init/troca de API | OK no estado estável; ao trocar de API refaz tudo |
| Sondas `autoBake`: 1 face/quadro, desenhada por software (CPU) | `ES:1806-1830, 1966` | enquanto houver sonda sem bake | custo CPU alto por quadro durante ~6 quadros por sonda |
| `updateRegionStreaming(cam.eye)` | `ES:2237`, `em_sync.hpp:48` | por vista, todo quadro | não auditado a fundo: confirmar se carrega região de forma síncrona quando a câmera anda |

Recomendação: aquecer (pré-carregar) texturas/malhas/regiões usadas pela cena ao entrar em Play antes do primeiro quadro (ou em quadro "carregando"), e contar quantos `lib.texture`/`lib.model` ocorrem após o quadro 30 (se > 0 em estado estável, é bug de cache).

---------------------------------------------------------------------------------------------------

## 6. Checagem de matemática

Verificado como CORRETO:
- Projeção RH, profundidade [0,1], normal e reversed-Z: `math.hpp:72-88`. Conferi near=0/far=1 (normal) e near=1/far=0 (reversed) algebricamente.
- Jitter da projeção: `soft_renderer.hpp:226` `m[2][0] -= jitterX` => `clip.x += jitter*w`: confere com o comentário. Vetores de movimento e história usam `camU` SEM jitter (`GR:3060-3065`), como o FFX pede.
- Extração de planos do frustum (Gribb-Hartmann), D3D near = linha 2 (`frustum_cull.hpp:26-35`). Para reversed-Z o código passa a projeção NÃO-reversa (`GR:1351`): correto.
- Normal de mundo: inversa-transposta via cofator e correção de sinal por `det<0` (`pbr.hlsl:98-102`, `prepass.hlsl:33-37`): correto com escala não uniforme e espelhamento.
- Convenção de movimento (uvAnterior - uvAtual, sinal de y invertido NDC->UV): `motion_vectors.hpp:1-9, 24-25` consistente.
- Interpolação de passo fixo: `Alpha = acc/fixedDt` clampado, posição Lerp, rotação `Nlerp`, escala do passo atual (`newtoon_world.hpp:114-141`): Nlerp é aceitável para passos curtos (perde velocidade angular constante em giros grandes por passo); sem bug.

Possíveis bugs / pontos de atenção:
1. **Normal de triângulo do RT inverte em objetos espelhados** (`ES:2455-2458` e `ES:2694-2697`): a normal vem do produto vetorial dos vértices já em mundo; com `det(world) < 0` (escala negativa) a ordem dos vértices inverte e a normal aponta para dentro. A rasterização corrige (`pbr.hlsl:101`), o RT não. Efeito: GI/reflexo sombreando o lado errado em objetos com escala negativa. Correção: multiplicar a normal por `sign(det(upper3x3(wm)))`. Impacto: visual, baixo.
2. **`framePlanes` ignora câmera ortográfica** (`ES:1579-1586`): sempre usa `Mat4::perspective(cam.fovY...)`. Com `cam.ortho` (cena 2D) e `frustumCull` ligado, `skipCulled` (`ES:2224-2232`, `objFrustumOnCpu`) pode descartar MeshRenderers visíveis. Na prática 2D usa sprites (outro caminho), então provável sem efeito; confirmar. Baixo.
3. **`Alpha()` = 0 após estourar o limite de passos** (`newtoon_world.hpp:228-233` zera `acc_`): o quadro seguinte renderiza a pose do passo anterior (um recuo de 1 passo visível). Sugestão: manter o resto fracionário (`acc_ = fmod(acc_, fixedDt)`) em vez de zerar. Baixo.
4. **`rtSignature` e a BVH não observam as mesmas coisas** (cor do material vs `highlight`): dados da BVH variam por vista sem a assinatura mudar (`material(e,mr)` em `ES:2124-2140`), já mencionado em 3.2. Baixo.
5. `MotionHistory::step` com limiar de giro 60 graus por quadro (`motion_vectors.hpp:62`) é função do FPS, não da velocidade angular: a 15 FPS dispara em giros normais. Médio (visual/ruído, ver N3).
6. Frustum culling com `dist < -radius - max(1e-5, radius*1e-5)` (`frustum_cull.hpp:85`) é conservador; ok.

---------------------------------------------------------------------------------------------------

## 7. Lista priorizada de correções (passos pequenos e testáveis)

Todos os testes assumem os comandos novos do console: `perf.bench`, `camera.orbit`, `spikes.on`, `profiler.stats`.

F0. **Instrumentar antes de mudar** (30 min). Adicionar contadores/zonas: `rtSigChanges`, `rtBvhBuilds`, `rtBvhBuildMs`, `rtExportFlatMs`, `rtUploadMs` (zona própria `RtBvh` dentro de `GpuRender`), `physics.steps` por quadro e `hitStepLimit`, `fenceWaitMs` separado de `Present` (medir em `DD:608`). Teste: `spikes.on` + andar com o jogador 30 s; correlacionar cada pico (>30 ms) com qual contador subiu no mesmo quadro. Critério: confirma/descarta (b) e (c) em uma sessão. Tempo de GPU: iniciar o editor com `TOOL_GPU_TIMERS=1` e ler `rt_lp_giao`, `rt_lightprism`, `shadow`.

F1. **Reproduzir no bench**: acrescentar ao `perf.bench` uma opção `--bench-mover` que mexe 1 MeshRenderer por quadro (ou um corpo de física) enquanto `camera.orbit` roda. Teste: `perf.bench` com e sem mover: se p99 sobe de ~13 ms para 40+ ms, (b) está provado e passa a ter regressão automática.

F2. **Assinatura da BVH em duas partes e sem `hiddenInView`**: (i) `rtSig` = estrutura (entidades, malhas, nº de triângulos, máscara de layer) separada de `rtXformSig` (matrizes); (ii) não usar `hiddenInView` para a BVH (só `rtLayerMask`), calcular a assinatura UMA vez por quadro (não por vista) e usar as versões `epochOf<Transform/MeshRenderer>` como atalho O(1) antes do hash O(N). Teste: com Scene+Game abertos e câmera de layerMask restrito, `rtBvhBuilds` por quadro deve cair de 2 para 0 em cena parada. Medida: `profiler.stats` (zona `RtBvh`), contador de builds.

F3. **Refit em vez de rebuild** quando só mudaram matrizes (mesma estrutura e contagem de triângulos): atualizar vértices e recalcular AABBs dos nós bottom-up (O(N), ~1-3 ms para 100k tris) e reenviar só nós+verts (`updateBufferRange`). Qualidade da BVH degrada com movimento grande: refazer SAH completo a cada K quadros ou quando a área da raiz crescer >X%. Teste: bench do F1 deve voltar a p99 ≈ p50. Verificar com o selftest existente (`test_bvh_flat`, `selftest.hpp:3503-3520`) que a imagem RT não muda.

F4. **BVH (re)construída fora da thread principal** (alternativa/complemento ao F3): `std::async` com `rtTris` copiado, dupla-buffer; o quadro usa a BVH anterior até a nova ficar pronta (GI com 1-3 quadros de atraso, aceitável). Teste: com `rtBvhBuildMs` alto simulado (cena grande), `GameRender` p99 não deve crescer. Cuidado: o `rtTriInfo_` e o `leafMats` precisam acompanhar a BVH que está na GPU.

F5. **Estabilizar o dt do Play**: `dt = min(lastFrameMs, 33,3 ms)` (ou filtro exponencial), `maxStepsPerFrame = 2-3` no editor (`startPhysics`, `editor_play.hpp:158`) e `stepBudgetMs` ~ 4 ms (`newtoon_world.hpp:36`); manter `acc_` fracionário (item 3 da seção 6). Teste: `physics.steps` por quadro nunca >3; durante um pico de 55 ms o quadro seguinte não passa de ~16-20 ms; comparar `Physics` em `profiler.stats`.

F6. **Reduzir o custo das duas vistas em Play**: quando Play + Game visível, renderizar a Scene a 30 Hz (ou sem RT/sombras caras) e reusar a textura nos outros quadros; ou oferecer zero-copy também com 2 vistas (dar a cada vista seu `out_`). Teste: `GpuRender`+`GpuReadback` médios caem ~40-50% com Scene+Game; GPU zones de RT caem pela metade.

F7. **Sombras com câmera em movimento**: assinar as matrizes de cascata (arredondadas ao texel quando `snapToTexels`) em vez de eye/target/up crus (`ES:1738-1755`). Teste: contador `shadowReused` (`prof.counters.shadowReused`) deve ficar alto mesmo com a câmera andando devagar.

F8. **RT-accum robusto a FPS baixo**: limiar de corte por velocidade angular (graus/s) e não por quadro, ou mínimo de dt (`motion_vectors.hpp:62`). Teste: giro de câmera a 15 FPS não zera a história (`rtAccumHistoryUsed()` permanece verdadeiro).

F9. **Threading barato** (seção 4.3, item 2): prioridade ABOVE_NORMAL, EcoQoS off, MMCSS, `timeBeginPeriod(1)` condicional; `TOOL_THREADS` para o pool. Teste: `perf.bench` 3 corridas antes/depois; comparar p99 e `spikes` por minuto. Reverter se não melhorar p99.

F10. **`materials.poll` fora do quadro**: usar `ReadDirectoryChangesW`/`SDL` ou uma thread de 1 Hz com resultado por flag; pelo menos chamar uma vez por quadro (não por vista) e espalhar os `stat` (N por quadro). Teste: picos periódicos de 1 Hz somem no `spikes.on`.

F11. **Correções de matemática** (seção 6, itens 1-3): sinal do determinante na normal do RT, planos para `cam.ortho`, `acc_` fracionário. Testes: `selftest` do RT com objeto de escala negativa; comparar imagem; `framePlanes` com `cam.ortho` num teste novo.

F12. **Aquecimento de assets** (seção 5): pré-carregar texturas/malhas ao entrar em Play; contar `lib.texture`/`lib.model` pós quadro 30. Teste: hitch dos 3 primeiros quadros de Play cai; contador pós-30 = 0.

Ordem sugerida: F0 -> F1 -> (decidir por dados) F2 -> F3/F4 -> F5 -> F6 -> F7 -> F9 -> demais.

---------------------------------------------------------------------------------------------------

## 8. Perguntas que a medição responde (e que eu não consegui fechar sem rodar)

- Quantos triângulos/objetos RT tem a cena do usuário? (define o custo do SAH.)
- A câmera Principal tem `layerMask` restrito, há isolamento ou 2 câmeras Principal? (define rebuild duplo por quadro.)
- O jogador/câmera se move por Tools (Move/Follow), física ou script? (confirma que um MeshRenderer muda de matriz.)
- Qual zona estoura no quadro de 40-57 ms? (`GpuRender` = BVH; `Physics` = catch-up; `ScenePrepare` = sombras/assinaturas.)
- GPU: tempo de `rt_lp_giao`/`rt_lightprism` por vista (`TOOL_GPU_TIMERS=1`). Se a soma passar de ~10 ms por vista, o gargalo cronico é GPU e o `fence(N-2)` no Present é o sintoma.
- PCIe: a 6500 XT é x4; só importa se a resolução for alta (cada vista a 4K = ~33 MB por quadro no caminho de readback/upload).
