# Processo 107 — Arch: 2º quadro Vulkan (BUG-387) e RAM Vulkan (BUG-386)

- **Data:** 2026-12-30. **Status:** PLANO. Não liberado para código. Nenhuma linha de código foi alterada.
- **Pedido:** 2º quadro Vulkan de `Meu Jogo2` de 410–540 ms para `< 250 ms` (BUG-387). D3D12 = 504 ms. RAM Vulkan (BUG-386) está na seção 10.
- **Leis:** 13, 25, 34, 47, 56, 68, 69, 74, 136. Lei 74: medir antes e depois. Lei 69: compilação assíncrona.
- **Restrição de qualidade:** nada aqui baixa resolução, cascatas ou tier. Quando uma mudança só move custo de fase (do 2º quadro para a abertura do projeto), isso está escrito no item.

## 1. Medidas (2º quadro, Vulkan, ms, medianas aproximadas)

| Zona | ms | Filhos medidos | Natureza do custo |
|---|---|---|---|
| `cpu:lighting` | 165 | csm 106 + cluster 29 + rt+fx 30 (soma 165) | mistura de alocação e compilação |
| `lit:csm` (`ensureShadowTargets`) | 106 | `csm:targets new` 105,8 | alocação de 4×R32F + D32F em 4096² (~320 MiB) |
| `cpu:end` | 110–115 | probe_gi 62, accel 18–20, sss 9 | compilação de shaders/PSO na 1ª vez |
| `prep:entity manager` | 44–50 | em:material 41–48 | CPU: lookup de material e bake de grafo |
| `cpu:draw list` | 20–35 | — | não analisado nesta rodada |
| `ui:Scenes` | 31 | — | herdado (`editor_workspace_assets.cpp:8-30`) |
| `ui:Hierarchy` | 6–30 | — | não analisado nesta rodada |
| `rhi:pso` | ~60 espalhados | — | compilação de PSO |
| `cpu:targets` | 10 | — | não analisado nesta rodada |

D3D12: `csm:targets new` 62, `probe_gi` 106, `rhi:shader` 41, `em:material` 43.

**Conferido:** `makeQuality` (`engine/render/include/tool/render/lighting.hpp:207-218`) ignora `shadowMapResolution` da cena quando `custom` é falso. Tier 3 vira 4096 (`third_party/LightPrism/include/LightPrism/Quality.hpp:49`). 4096² em R32F = 64 MiB por cascata, 4 cascatas + D32F = 320 MiB.

## 2. Causa por item (o que é caro só na 1ª vez)

**a) `probe_gi` (62 ms CPU em `cpu:end`; D3D12 106).**
- `DdgiPass::run` (`engine/render/src/ddgi_pass.cpp:376`) chama `ensureInitialized` na 1ª vez (`:52`).
- Caro: compilação síncrona de shaders (`computeShader`, `:58-65`, mais os PS das linhas seguintes) e `createPipeline` (`:71-77`). `createAtlases` (`:177`, chamado em `:220`) cria as texturas RGBA16F/RG16F. Pelo tamanho, o custo dominante é compilação+PSO, não alocação de atlas (não medido).
- Ressalva: `engine/render/src/gpu_renderer_rt_accel.cpp:261` usa `GpuZoneScope("probe_gi")`, que é zona de GPU. Os 62 ms vêm de `cpu:end`. Não verificado se são a mesma medida.

**b) `em:material` (41–48 ms; D3D12 43).**
- `apps/editor/em_sync.cpp:455` mede `ed.materialFor` (`apps/editor/editor_render_helpers.cpp:298`) mais `applyLocalSssToMaterial`.
- Na 1ª vez, `materialFor` faz lookup de asset (`materials.find`) e `shaderBakeCache.get` (`editor_render_helpers.cpp:321`). O bake de grafo chama `lib.texture(rel)` (carga de textura, possivelmente com upload).
- Não há shader nem PSO neste caminho. Não medido o que pesa mais: bake ou textura.
- Correção: o plano antigo atribuía `em:material` à iluminação. Está errado. É do Entity Manager.

**c) `lit:cluster` (29 ms).** `uploadClusterLighting` (`engine/render/src/gpu_renderer_passes_aux.cpp:469`) chama `ClusterSystem::Execute`. Na 1ª vez compila 5 compute PSOs e cria buffers. Referências herdadas (`ClusterSystem.cpp:88-92`, `:105-140`) não reconferidas nesta rodada.

**d) `lit:rt+fx` (30 ms).** `updateRtAndFxState` (`gpu_renderer_passes_aux.cpp:398`):
- `:428`: se `lazyRt_` e `!rtPipesBuilt_` e algum flag RT está ligado, chama `ensureRtPipelines(false)`.
- `ensureRtPipelines` (`gpu_renderer_init.cpp:491-500`): se `rtWarmStarted_` é falso, chama `startRtWarm`. Com `block=false` e o future ainda não pronto, retorna sem construir. Se pronto, `get()` e `buildRtPipelines()`.
- `startRtWarm` (`:503-553`): lê os HLSL do disco na thread principal (`loadHlsl` em `addShader`/`addCompute`, `:511-535`). Só depois dispara o `std::async` (`:546`) que chama `precompileShader`/`precompileComputePipeline`. Essa parte já é assíncrona.
- Caro na principal na 1ª vez: leitura dos HLSL + `buildRtPipelines` (conteúdo não lido) + `ensureSsrPass`/`ensureVolumetricPass` (herdados, não reconferidos).

**e) `csm` (106 ms; D3D12 62).**
- `gpu_renderer_passes_aux.cpp:356` ("csm:targets new") chama `ensureShadowTargets` (`gpu_renderer_resources.cpp:484-492`). Destrói o alvo de 1024 e cria 5 texturas de 4096 com `CreateTexture` síncrono. O custo é a alocação de ~320 MiB pelo Diligent na thread principal.
- O alvo de 1024 criado no boot (`gpu_renderer_init.cpp:485`) é jogado fora. Desperdício de ~20 MiB e de criação.

**f) Diligent e threads.**
- `DiligentDevice::createTexture` (`engine/rhi_diligent/src/diligent_resources.cpp:44`) faz, na principal: validação, montagem do `dl::TextureDesc` (`:46-60`), `device->CreateTexture` (`:69-71`, `:131`), `ids_.create()` e `put()`. `ids_` e `objs_` não são protegidos por mutex.
- Padrão já usado no repositório: `precompileShader` e `precompileComputePipeline` (`engine/rhi_diligent/src/diligent_pipeline_cache.cpp:173`, `:199-227`) chamam `device->CreateShader`/`CreateComputePipelineState` numa thread de `std::async` e só guardam em `warmShaderMap_`/`warm_`/`warmPsos_` sob `warmMu_` (`:227`). `createShader` consome sob o mesmo mutex.
- Thread-safety da documentação oficial do Diligent: **não verificado** (não pesquisei nesta rodada). O único precedente é o próprio repositório.

**Partição proposta:** worker: montar `dl::TextureDesc` e chamar `device->CreateTexture`, guardando o `RefCntAutoPtr` num mapa com mutex. Principal: reservar o `Handle` (`ids_.create`) antes, consumir o mapa e fazer `put`. Worker nunca toca `ids_`/`objs_`.

## 3. Quando a qualidade do projeto é conhecida

- `GpuRenderer::init` (boot, `gpu_renderer_init.cpp:485`) roda antes de a cena do projeto ser aplicada. Logo, o 1024 do boot é um palpite.
- A qualidade vem de `ed.sceneInfo.render.lighting` (usada por `makeQuality` em `apps/editor/editor_workspace_panels.cpp:142`). Fica conhecida ao carregar a cena, antes do 1º quadro com CSM.
- Ponto exato de aplicação na cena: **não verificado** (candidato: `lighting.hpp:364`, `sys_->SetQuality(makeQuality(s))`).
- Consequência: os 4096 podem começar no carregamento da cena, em paralelo com a leitura de assets, em vez de no 2º quadro.

## 4. Mudanças mínimas (ordem ganho/risco)

**M1 — não criar 1024 no boot; criar com a resolução do projeto ao aplicar a cena.** Risco baixo.
- Arquivos: `engine/render/src/gpu_renderer_init.cpp:485` (remover `ensureShadowTargets(1024)`); ponto de aplicação da cena (localizar) chama `ensureShadowTargets(makeQuality(s).shadowMapResolution)`.
- Assinatura: sem mudança (`void ensureShadowTargets(u32 res)`, `gpu_renderer.hpp:776`).
- Ganho: ESTIMATIVA −20 MiB de RAM no boot (BUG-386) e uma criação a menos. Não toca nos 4096.
- Risco: cena sem CSM precisa de caminho sem alvo (não verificado se `shColor_` já tem checagem de nulo).

**M3 — DDGI e cluster entram no padrão rtWarm.** Risco baixo.
- Arquivos: `engine/render/src/gpu_renderer_init.cpp` (`startRtWarm`, `:503-553`: mover a leitura HLSL para dentro do `std::async` de `:546`); `engine/render/src/ddgi_pass.cpp` + `ddgi_pass.hpp` (`ensureInitialized` `:52` consome `pendingSrc_` com `std::move` em `:53-54`).
- Assinatura proposta: `void DdgiPass::warmUpShaders(rhi::IDevice& dev, const Sources& src) const;`. Fonte dos `Sources`: `initGiAndAoPipelines` (`gpu_renderer_init.cpp:166`).
- Ganho: ESTIMATIVA probe_gi 62 → 15–25 ms; cluster 29 → 5–10 ms; leitura HLSL de alguns ms.
- Risco: `pendingSrc_` é movido e não pode ser consumido duas vezes. A chave de `warmShaderMap_` (`shaderWarmKey`) tem de bater com a de `createShader`.

**M2 — alvos de sombra em thread de fundo com staging.** Risco médio (thread-safety do Diligent não verificada).
- Arquivos: `engine/rhi/include/tool/rhi/rhi.hpp` (nova virtual `precompileTexture(const TextureDesc&)`, default `false`, como `precompileShader` em `:282`); `engine/rhi_diligent/src/diligent_resources.cpp` (`createTexture` consome o staging); `engine/rhi_diligent/src/diligent_device_internal.hpp` (mapa + mutex); `engine/render/src/gpu_renderer_resources.cpp:484` (dispara o precompile).
- Ganho: ESTIMATIVA até ~100 ms saem do 2º quadro (csm 106). **É troca de fase:** o custo vai para a abertura do projeto. Sem isso, a meta de 250 ms não é atingível por este item.
- Risco: thread-safety; pico de memória durante o carregamento; ordem entre o worker e `ensureShadowTargets`.

**Estimativa somada:** 410–540 − ~100 (M2) − ~40 (M3) ≈ 270–400 ms. **A meta de 250 ms não é garantida** com M1–M3. Faltam `em:material` (41–48) e `rhi:pso` espalhado (~60), ainda sem causa medida.

**M4 — `em:material`:** nenhuma mudança antes de separar bake (`shaderBakeCache.get`) de carga de textura (`lib.texture`). Ganho desconhecido.

## 5. O que NÃO mudar

- Resolução 4096, 4 cascatas, tier e `makeQuality` (`lighting.hpp:207`). Qualidade visual.
- Contrato `custom=false`: o motor ignora `shadowMapResolution` da cena e a UI pode mostrar outro valor. Isso é **decisão do usuário**, não corrigida aqui.
- Consumidores de cascatas (`gpu_renderer_end.cpp:397`, `gpu_renderer_end_passes.cpp:110` e `:331`): já aceitam menos de 4 cascatas.
- `DILIGENT_NO_ARCHIVER` fica como está.
- Nenhum item move custo sem dizer: M2 e M3 movem custo para a abertura do projeto.

## 6. Testes que falham antes

- **T1 (M1)** `tests/test_render_lighting.cpp` — `gpu_renderer_no_1024_targets_at_boot`: com `NullDevice`, após o init, zero `createTexture` de largura 1024. Falha antes (cria 5). Viabilidade do `GpuRenderer` com `NullDevice` não verificada.
- **T2 (M1, guarda)** `tests/test_render.cpp:79-85`: manter e acrescentar "tier 3 → `shadowMapResolution` 4096", para não afrouxar.
- **T3 (M2)** `tests/test_rhi_buffer_range.cpp` — `precompileTexture` seguido de `createTexture` com o mesmo desc cria um único recurso. Falha antes (o método não existe).
- **T4 (M3)** `tests/test_ddgi_pass.cpp` — `ddgi_warm_consumes_staging_once`. Falha antes. O comportamento SW/HW de `DdgiRig` é herdado e não verificado.
- `python tools/leis/check_laws.py` = 0.

## 7. Como medir (Lei 74)

- Antes: 3 execuções Vulkan de `Meu Jogo2`, Release, 1 build por lote, editor fechado. Medir mediana do 2º quadro e de `cpu:lighting`, `cpu:end`, `prep:entity manager`, `em:material`, `rhi:pso`, `csm:targets new`. Console visível via `console_client.py`, conforme a memória do projeto.
- Depois: mesma sequência. Medir também o tempo de abertura até o 1º quadro, para ver quanto custo foi movido.
- D3D12: mesma sequência, para não regredir (504 ms).
- Telemetria local e desligável (Lei 9).

## 8. Como reverter

- Cada mudança é um lote isolado (M1: `gpu_renderer_init`/`resources`; M2: `rhi` + `rhi_diligent`; M3: `render`). Reverter = remover o diff do lote. Sem migração de dados.
- Git é do usuário. Proponho a mensagem; não faço commit.

## 9. Não verificado

- Thread-safety de `IRenderDevice::CreateTexture` na documentação oficial do Diligent (não pesquisado).
- Conteúdo de `buildRtPipelines`, `ensureSsrPass`, `ensureVolumetricPass` e `ClusterSystem.cpp:88-140`.
- Se o 62 ms de `probe_gi` é a mesma zona que `gpu_renderer_rt_accel.cpp:261`.
- Quanto de `em:material` é bake versus `lib.texture`.
- Ponto exato de aplicação da cena e se `Meu Jogo2` tem luz local (o plano antigo citava uma Point Light; herdado).
- `ShrinkMemory()` e o tamanho do heap (`diligent_device_init.cpp:64-73`; o comentário em `:70` fala em 16→4 MiB e 256→8 MiB; não relidos).

## 10. BUG-386 (RAM Vulkan 315 MB → < 280 MB): o que continua verdadeiro

- Pré-alocação de 1024 no boot: `gpu_renderer_init.cpp:485`. ~20 MiB (4×R32F 1024² = 16 MiB + D32F 4 MiB). Destruídos ao trocar a resolução (`gpu_renderer_resources.cpp:487-489`). Pico de RAM, não custo permanente.
- Retenção de warm: `diligent_device.cpp:8` (destrutor) é o único ponto que limpa `warm_`, `warmShaderMap_` e `warmPsos_`. Até lá, os shaders pré-compilados ficam na RAM. Liberar depois do consumo é a alavanca (ligada a M2/M3).
- Fallback de sombra 1×1 quando a sombra está desligada: pode reduzir os 20 MiB restantes. Depende do header de `Pipes`, não verificado.
- Removido: a afirmação de que `em:material` era de iluminação, e o número de 32 MiB de heap sem releitura.

## 11. Parecer

- **Não liberado.** Próximo passo: uma captura com `passCpuLog` separando `cpu:lighting` (cluster, rt+fx, csm) e `cpu:end` (probe_gi, accel, sss), e o bake de `em:material`. Depois escolher M2 ou M3 primeiro.

## 12. Conferência de quem coordena (30/12)

- **Threads no Diligent:** as páginas oficiais lidas não respondem. O código da v2.5.6 em `third_party/DiligentCore` responde para este uso: sem dados iniciais, `TextureVkImpl` só aloca e vincula memória, sem gravar comando, e `VulkanMemoryManager.cpp` (linhas 101, 122, 173, 215) usa trava própria; no D3D12 a criação é um `CreateCommittedResource`. Textura **com** dados iniciais usa um pool de comandos e fica fora deste plano. OpenGL fica fora: o contexto pertence à thread principal.
- **Ordem na abertura:** o renderizador inicia, depois o projeto abre (`editor_main_boot.hpp`), depois vem o primeiro quadro. O ponto do aviso é o fim da leitura da cena.
- **Liberado o lote A:** M1 e M2, mais a leitura dos HLSL dentro do `async` (parte do M3). O custo não some: sai da thread principal e corre junto com a carga. Se a tela precisar do mapa antes, ela espera o que faltar.
- **Não liberado:** aquecer DDGI e cluster, e o M4. Dependem da medição depois do lote A.

## 13. Resultado do lote A (30/12, build das 16:33)

- **Segundo quadro no Vulkan, `Meu Jogo2`:** 333,8, 291,1 e 305,1 ms. Antes: 410 a 540. A criação dos mapas de sombra saiu da lista de custos. A meta de 250 ms **não** foi atingida; `BUG-387` continua aberto.
- **O que sobra:** `probe_gi` 60 a 64 ms, `em:material` 41 a 49, `lit:rt+fx` 31 a 34, `ui:Scenes` 29 a 31, `lit:cluster` 27 a 30.
- Selftest: 1.686 checagens, 0 falhas. GPU: 19 testes passaram e `window_api_switch` foi pulado por ele mesmo.
