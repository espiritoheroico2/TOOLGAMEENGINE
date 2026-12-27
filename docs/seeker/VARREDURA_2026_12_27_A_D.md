# Varredura Sistemática — Blocos A, B, C e D (`SK-01`..`SK-15`)

- **Data:** 27/12/2026 (HEAD `8b5d2bd`)
- **Agente:** Seeker-1 (modo auditoria read-only; nenhuma alteração em C++/HLSL, nenhum build/cmake, nenhum comando git de escrita)
- **Escopo:** `SK-01` a `SK-15`

---

## Bloco A — Delta 27/12, Governança e Higiene Git

### `SK-01` — Delta `990c90c..HEAD`
- **Commits após `990c90c` (5 commits, 457 arquivos alterados no `git diff --name-only 990c90c..HEAD`):**
  1. `c916b3e` — correções de bugs e novos recursos no SpriteUI
  2. `9d8ce89` — novas correções, somente. redução de bugs e quebra de monolitos em progresso
  3. `4a49738` — dissulver os monolitos, revisão profunda, correção continua dos problemas identificados
  4. `10009a9` — correções com base no selftest da engine
  5. `8b5d2bd` — Melhorias de arquitetura + integração Android (HEAD)
- **Working tree atual (uncommitted):** 15 arquivos modificados (`README.md`, `apps/editor/CMakeLists.txt`, `apps/editor/audio_debug_overlay.hpp`, `apps/editor/help/help_2d.hpp`, `apps/editor/selftest_light.cpp`, `apps/editor/settings_panel_input.cpp`, `apps/editor/tests/test_hierarchy_model.cpp`, `apps/editor/tests/test_narrative_model.cpp`, `apps/editor/tests/test_settings_panel.cpp`, `apps/editor/tests/test_toolbar_row.cpp`, `apps/editor/view_overlays.hpp`, `third_party/PrincipiaSound/include/pss/core/sound.hpp`, `third_party/PrincipiaSound/src/spatial/hrtf.cpp`, `third_party/PrincipiaSound/src/spatial/reverb.cpp`, `third_party/PrincipiaSound/tests/test_spatial.cpp`) e 4 não rastreados (`docs/estudos/Inovações e Recursos para MGE.docx`, 2 logos em `docs/imagens/`, `docs/planos/PRESENTE_DE_NATAL.md`).
- **`BOOK.md`:** recebeu nova seção "Escopo Ativo (2026-12-26 — Desmembramento de Monólitos, Evoluções de Editor/SpriteUI e Fechamento `BUGCOUT` — verificado estaticamente, aguarda build)" registrando redução de `main.cpp`, `diligent_device.cpp`, `gpu_renderer.hpp`, `editor_state.hpp`, saída da Lei 13 no Editor e Processos `031`, `044`, `046`, `048`, `056`, `057`, `060`.
- **`CHANGELOG.md`:** `git diff 990c90c..HEAD -- CHANGELOG.md` vazio (não recebeu entradas novas no delta — dívida de sincronia Lei 99).

### `SK-02` — Triagem de `docs/referencia/BUGCOUT.md`
- **Totais exatos no arquivo (seções 4, 5 e cabeçalho):**
  - **Identificados:** 355 | **Corrigidos:** 322 (90,7%)
  - **Abertos (seção 4):** **12**
  - **Parciais (seção 4):** **9**
  - **Antigos, a reconferir (seção 5):** **12**
  - **Suspeitas fora da conta:** 12
- **Abertos (12) por subsistema:**
  - *Render (5):* `BUG-011` (travadas no Bistro c/ luz pontual), `BUG-012` (sombra RT luz pontual clara/escura), `BUG-013` (dupla sombra maps+RT), `BUG-014` (sombra RT ignora no-shadow), `BUG-015` (sombra RT só 32 primeiras luzes).
  - *Light Prism e RT (2):* `BUG-035` (debug Irradiance/Probe State cor fixa), `BUG-040` (GI/reflexos HW RT com normal inventada).
  - *Scripts e Narrative (2):* `BUG-288` (janela script/Play trava compilando fora do MCP), `BUG-019` (variáveis `static` compartilhadas entre objetos).
  - *Testes e build (2):* `BUG-051` (oclusão Vulkan intermitente), `BUG-057` (teste isolado grade de sondas LP).
  - *Editor e UI (1):* `BUG-038` (arrasto Mesh Editor lento >40k triângulos).
- **Parciais (9):** `BUG-039` (Cena), `BUG-047` (Exportação), `BUG-049` (Render), `BUG-050` (LP/RT), `BUG-052` (Física), `BUG-053` (Editor/UI), `BUG-054` (Render), `BUG-055` (Testes/build), `BUG-056` (LP/RT).
- **Inconsistência e Lei 2:** O `BUGCOUT.md` **não** classifica explicitamente severidade P0/P1/P2. Considerando impacto funcional/estabilidade, há pelo menos **5 abertos com severidade alta/crítica** em Render/RT (`BUG-011`, `BUG-012`, `BUG-013`, `BUG-040`) e Scripts (`BUG-288`) — acima do limite de 3 críticos da **Lei 2**. Além disso, a seção 4 contém dezenas de itens já marcados como `Corrigido` que ainda não foram movidos para a seção 6.

### `SK-03` — Auditoria `CONFORMIDADE_LEIS.md` e `tools/leis/check_laws.py`
- **Verificador automático (`python tools/leis/check_laws.py`):**
  - Saída: `Divida conhecida (lei: casos): 13: 5, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0` (exit 0).
  - **Progresso real vs `CONFORMIDADE_LEIS.md` (que está defasado em 26/12):**
    - Lei 13 (`> 1.200L`): caiu de `13` para **`5`** arquivos (`gpu_renderer.hpp`: 2.001, `editor_state.hpp`: 1.995, `third_party/SpriteUi/tests/test_main.cpp`: 1.637, `third_party/SpriteUi/tests/Visual/ElementCaptures.cpp`: 1.504, `tests/test_render.cpp`: 1.410).
    - Lei 36 (`new`/`delete` cru): caiu de `8` para **`0`** casos em `baseline.json`.
    - Leis 15, 32 e 136: **`0`** casos.
- **Placar registrado em `docs/referencia/CONFORMIDADE_LEIS.md` (medição manual de 23/12):**
  - Leis 1–100 (obrigatórias): Cumpre **13** | Parcial **34** | Não cumpre **17** | Não medido **32** | Do usuário **4**.
  - Leis 101–140: Cumpre **4** | Parcial **15** | Não cumpre **3** | Não medido **15** | Do usuário **3**.
  - **Achado:** `CONFORMIDADE_LEIS.md` precisa ser atualizado com o placar de 27/12 (`13: 5`, `36: 0`). Apenas 5 leis (13, 15, 32, 36, 136) têm verificação automática completa.

### `SK-04` — Higiene Git e Duplicação de Shaders Light Prism
- **`git ls-files out_lp/ build7b.log selftest_onda*.log`:** **0 arquivos rastreados** (limpeza já efetivada no histórico; no delta `990c90c..HEAD` esses logs e artefatos foram removidos do índice).
- **Duplicação de shaders Light Prism nos 3 diretórios:**
  - `third_party/LightPrism/shaders`: **33 arquivos**
  - `assets/shaders/lightprism`: **29 arquivos**
  - `Projeto Final/assets/shaders/lightprism`: **32 arquivos**
  - Total de caminhos relativos únicos: **39** | Idênticos nos 3: **24** | Divergentes ou ausentes: **15**
  - **Divergências de conteúdo reais (hash SHA-256 diferente):**
    - `Common/ClusterLighting.hlsli`: `third_party` (`4a110fca3b95`, 1.717 B) ≠ `Projeto Final` (`e100eb90b14e`, 2.795 B) | ausente em `assets/shaders/lightprism`.
    - `Common/Shadow.hlsli`: `third_party` (`cd58fa0219b4`, 3.224 B) ≠ `Projeto Final` (`26ab5a74daa8`, 5.081 B) | ausente em `assets/shaders/lightprism`.
    - `Common/PointShadow.hlsli`: existe só em `Projeto Final` (`d829905d1fe0`, 4.715 B).
    - `glsl/Cluster*.430.glsl` (5 arquivos): ausentes em `third_party`, idênticos entre `assets/` e `Projeto Final/`.
    - `Common/Vsm.hlsli`, `PostProcess/Ssao.compute.hlsl`, `Rt/Bvh.hlsli`, `Rt/RtAo.compute.hlsl`, `Rt/RtEffects.hlsli`, `Sdf/SdfShadow.hlsli`, `Volumetric/FogScatter.compute.hlsl`: existem apenas em `third_party/LightPrism/shaders`.

---

## Bloco B — Latência p99 Vulkan, Memória e SwapChain

### `SK-05` — Causa Raiz do p99 Travado (~8,3–8,9 ms) no Vulkan
- **Evidências diretas em `engine/rhi_diligent/src/diligent_device.cpp`:**
  - `beginFrame()` (`diligent_device.cpp:68`): `if (!isLost() && frameFence_ && frameFenceValue_ > kMaxFramesInFlight) frameFence_->Wait(frameFenceValue_ - kMaxFramesInFlight);` — bloqueio CPU esperando fence de frame anterior.
  - `present()` (`diligent_device.cpp:87-92`):
    - L87: `ctx->EnqueueSignal(frameFence_, ++frameFenceValue_);`
    - L88: `if (!(swapchain && kind == Backend::D3D12)) { ctx->Flush(); ++stats_.flushCount; }` — Vulkan faz **flush antes do Present**.
    - L91: `swapchain->Present(vsync_ ? 1u : 0u);`
    - L92: `if (kind == Backend::Vulkan) ctx->Flush();` — Vulkan faz **segundo flush pós-Present** (exclusivo do Vulkan, ausente em D3D12).
  - Baseline medido em `docs/diag/perf_roteiro/baseline_20261210_042135/vulkan/bistro_dxr.out.txt:93`: `gpuMs=8.894`, `gpuFrameMs=8.982`, `p99Ms=10.860` vs `d3d12/bistro_dxr.out.txt:91`: `gpuMs=8.903`, `gpuFrameMs=9.053`, `p99Ms=10.331`.
- **Diagnóstico:** o `double-flush` (pré e pós-`Present`) no Vulkan + espera em `frameFence_->Wait` serializa o pipeline de submissão e trava o piso de latência próximo ao tempo de quadro da GPU (~8,9 ms).

### `SK-06` — Raio-X dos +108 MB Extras de RAM no Vulkan (359 MB vs 251 MB D3D12)
- **Status:** **NÃO VERIFICADO em runtime** (não há permissão de build/execução nesta varredura).
- **Evidência estática:** nenhuma referência a `"359 MB"` ou `"251 MB"` encontrada nos docs/logs do repositório atual. Os suspeitos arquiteturais estáticos são a camada de driver Vulkan (VkDeviceMemory/pools internos do Diligent), `diligent_device_init.cpp:164` (`BufferCount = 3` vs `4` no D3D12) e caches de shaders/bytecode em `diligent_pipeline_cache.cpp`.

### `SK-07` — Estado Real do D3D12 `presentSwapMs` / `Composed: Flip` / PSO Cache
- **`BufferCount`:** `engine/rhi_diligent/src/diligent_device_init.cpp:163-164` → D3D12 usa `scd.BufferCount = 4`, Vulkan usa `3`.
- **`ALLOW_TEARING`:** patch ativo em `cmake/patches/diligentcore-v2.5.6-present.patch:21-33` habilita `DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING` e passa `DXGI_PRESENT_ALLOW_TEARING` quando `SyncInterval == 0` (ganho documentado no próprio patch: 75 FPS → 109 FPS numa RX 6500 XT com carga GPU de 8,9 ms).
- **`FRAME_LATENCY_WAITABLE_OBJECT`:** não aparece nos patches/init inspecionados (usa `WaitForFrame()` padrão do Diligent 2.5.6).
- **`DILIGENT_NO_ARCHIVER`:** forçado `ON` em `cmake/Dependencies.cmake:90` (`set(DILIGENT_NO_ARCHIVER ON CACHE BOOL "" FORCE)`). Decisão arquitetural confirmada nos planos (`03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md:57`): não religar no Diligent 2.5.6 porque quebra ao recarregar.
- **Cache próprio de bytecode:** implementado em `engine/rhi_diligent/src/diligent_pipeline_cache.cpp:54-99` (`bc_d3d12_v*` / `bc_vulkan_v*` em `%LOCALAPPDATA%\ToolEngine\shadercache`).
- **`presentSwapMs` / `Composed: Flip`:** salto residual de `presentSwapMs` em D3D12 no modo `Deferred`/`Prism+` permanece documentado como pendência de medição (com Anti-Lag desligado).

### `SK-08` — Lacuna Residual do 2º Quadro de Abertura (655 ms)
- **Evidência:** `docs/finalizados/planos_antes_2026-12-23/05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md:206-213` registra a medição após redução de 1.240 → 655 ms:
  - `ui:Scenes`: **134 ms** (zona ativa confirmada em `apps/editor/editor_main_frame.hpp:280`).
  - `cpu:lighting`: **129 ms**.
  - `cpu:lighting to end`: **173 ms**.
  - **~276 ms sem zona de profiler** — lacuna de instrumentação ainda aberta.

---

## Bloco C — Arquitetura, Monólitos e Fronteira Engine vs Editor

### `SK-09` — Linhas Atuais dos Monólitos e `.cpp` Extraídos
- **Arquivos-alvo:**
  - `engine/render/include/tool/render/gpu_renderer.hpp`: **2.001 linhas** (reduzido de 5.020L, `-60,1%`)
  - `apps/editor/editor_state.hpp`: **1.995 linhas** (reduzido de 3.540L, `-43,6%`)
  - `apps/editor/selftest.hpp`: **22 linhas** (fatiado em múltiplos `selftest_*.cpp`)
  - `apps/editor/main.cpp`: **189 linhas** (reduzido de 2.207L)
  - `engine/rhi_diligent/src/diligent_device.cpp`: **257 linhas** (fatiado em 6 TUs `.cpp` + `lightprism_bridge.cpp`, todos ≤ 468L)
  - `engine/render/include/tool/render/soft_renderer.hpp`: **1.119 linhas** (fora da Lei 13)
- **Contagem de arquivos extraídos:**
  - `apps/editor/`: **77 `.cpp` (produção)** | **143 `.cpp` (testes)** | **369 `.hpp`**
  - `engine/render/`: **15 `.cpp` (produção)** | **0 `.cpp` (testes)** | **54 `.hpp`**
- **Nota de risco:** há **22 arquivos** entre 800L e 1.159L em `apps/editor/` e `engine/` (ex.: `scenes_spriteui.hpp` 1.159L, `project.hpp` 1.154L, `console_commands.hpp` 1.100L, `inspector_panel_components.cpp` 1.097L, `coding_panel.hpp` 1.070L, `shader_graph.hpp` 1.065L, `mesh_edit.hpp` 1.056L, `hierarchy_panel.cpp` 1.033L, `narrative_panel.hpp` 1.018L, `selftest_play.cpp` 1.006L). Próximos da fronteira da Lei 13.

### `SK-10` — Localização de Headers-Chave e Vazamentos (Leis 15 e 16)
- `components.hpp`: `apps/editor/components.hpp` (também existe `engine/ai/include/tool/ai/components.hpp`, escopo distinto de IA).
- `em_sync.hpp`: `apps/editor/em_sync.hpp`.
- `shader_bake.hpp`: `apps/editor/shader_bake.hpp`.
- `editor_hier.hpp`: `apps/editor/editor_hier.hpp`.
- **Vazamento `#include` de `apps/editor/` em `engine/` ou `apps/sandbox/`:** **0 vazamentos** detectados pela varredura estática (Leis 15 e 16 limpas nesse eixo).

### `SK-11` — Inventário de Código Pronto mas Inativo (Lei 39 / Lei 5)
| Feature | Arquivos de produção encontrados | Estado |
|---|---:|---|
| Froxel / FogScatter | 2 (`FogScatter.compute.hlsl`, `Fog.hpp`) | Só em `third_party/LightPrism`, sem consumo no renderer ativo |
| ReSTIR | 1 (`Restir.hpp`) | Sem `rt_restir.hlsl` no repo; inativo |
| Shadow Atlas Virtual / VSM | 3 (`Vsm.hlsli`, `ShadowAtlas.hpp`, `Vsm.hpp`) | Só em `third_party/LightPrism`, inativo |
| `GiTemporal` | 0 | Ausente no código de produção |
| `SimLod` | 1 (`engine/scene/include/tool/scene/sim_lod.hpp`) | Sem consumidor no editor |
| `AnimState` | 1 (`engine/scene/include/tool/scene/anim_state.hpp`) | Sem consumidor no editor |
| Frame Generation | 12 (`engine/fidelityfx/...`, `apps/editor/console_settings.hpp`, `editor_api_init.cpp`, `editor_settings_internal.hpp`) | Ligado à UI/settings como opção desabilitada (atrito com **Lei 5**) |

---

## Bloco D — Renderização, Light Prism, Samplers e Texturas

### `SK-12` — Mapeamento de `SamplerState` na RHI vs `Load()` Manual
- **`engine/rhi/include/tool/rhi/rhi.hpp`:**
  - `SamplerDesc`, `FilterMode`, `AddressMode` e `ImmutableSampler` já existem (`rhi.hpp:84-95, 121`).
  - `ShaderDesc::separateSamplers` (`rhi.hpp:81-82`) existe para desligar combined samplers.
  - `IDevice::createSampler` tem fallback `return kNullHandle` (`rhi.hpp:271`) e `setTextureSampler` faz fallback para `setTexture(slot, t)` (`rhi.hpp:201`).
- **Uso em HLSL (contagem real):**
  - `assets/shaders/hlsl/pbr.hlsl`: `Load=5`, `Sample*=9`, 9 samplers declarados (`AlbedoMap_sampler`, `NormalMap_sampler`, `TexNearest`, `TexBilinear`, `TexTrilinear`, `TexAniso2/4/8/16`).
  - `assets/shaders/pbr.hlsl`: `Load=6`, `Sample*=0`, `Samplers=[]`.
  - `assets/shaders/hlsl/bloom.hlsl`: `Load=9`, `Sample*=0`, `Samplers=[]`.
  - `assets/shaders/hlsl/fxaa.hlsl`: `Load=2`, `Sample*=0`, `Samplers=[]`.
  - `assets/shaders/hlsl/sunvis_copy.hlsl`: `Load=2`, `Sample*=0`, `Samplers=[]`.
  - `Projeto Final/assets/shaders/lightprism/Common/PointShadow.hlsli`: `Load=4`, `Sample*=0`, `Samplers=[]`.
  - `assets/shaders/hlsl/ddgi_sample.hlsl`: `Load=9`, `Sample*=0`, `Samplers=['LinearClamp']` (declara sampler mas só usa `Load`).

### `SK-13` — Light Prism / Deferred EM / Exceções GPU-Driven
- **Deferred vs `sspEnabled`:** `engine/render/include/tool/render/gpu_renderer.hpp:838` → `const bool deferOk = (d.mat.shaderMode == 0) && (d.mat.transmission <= 0.004f) && (d.mat.fogAmount <= 0.f) && !d.mat.sspEnabled;` — materiais com `sspEnabled` saem da fila deferred e caem em `defFwdQueue_` (Forward+).
- **`PlanarMirrorComp` (Lei 72):** 24 ocorrências em `apps/editor/` (`components.hpp:216`). Nenhuma evidência de que desligue permanentemente o Entity Manager (Lei 72 cumprida).
- **`SssProfileGPU[64]`:** alocado como buffer storage fixo (`gpu_renderer_init.cpp:191`: `64u * sizeof(SssProfileGPU)`).
- **`maxDescriptorSetStorageBuffersDynamic = 8` (Vulkan AMD):** **0 ocorrências no código** — aparece apenas em docs históricos (`CHANGELOG.md:330`, `02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md:325`, `08_PLANO_GI_LIGHTPRISM_V2.md:200`, `10_PLANO_ANIMACAO.md:183`). Permanece risco de regressão silenciosa em AMD Vulkan.
- **`rt_lightprism.hlsl` (Lei 66):** carregado em `gpu_renderer_init.cpp:495-583`, com fallback warning `TOOL-W154` se indisponível, mas sem modo "minimal" automático sob pressão de frame time (Lei 66 não cumprida).

### `SK-14` — Compressão BC7/BC4/BC1 Nativa e Resíduos `.ntbc`
- **Resíduos `.ntbc`:** **163 ocorrências** ativas em `engine/`, `apps/editor/` e `tools/` (`ntbc.hpp`, `mipmap.hpp`, `ntbc_import.hpp`, `image_io.cpp`, `editor_settings_rows.cpp`).
- **Estado arquitetural (`apps/editor/ntbc_import.hpp:1-60`):**
  - BC1 (`.ntbc` v3): mip 0 NTBC + mips 1..N BC1 pré-comprimidos; GPU recebe BC1 (8× menos VRAM), CPU mantém cópia RGBA8.
  - BC4 (`.ntbc` v4): mapas de 1 canal (`R==G==B` em todos os pixels); **limite conhecido**: RHI sem swizzle faz o BC4 ser decodificado de volta para RGBA8 na subida para GPU (economia **só em disco**, não em VRAM).
  - Trabalho assíncrono em `BatchJob` via `std::thread` com progresso atômico (`poll()` na main thread).
  - Imagens com alfa não-opaco são puladas (`SkippedAlpha`).
- **Arquivos com suporte BC7/BC4/BC1:** 12 arquivos em `engine/` e `apps/editor/` (inclui `bc7.hpp`, `bc_encode.hpp`, `mipmap.hpp`, `ntbc.hpp`, `ntbc_import.hpp`, `resource_desc.hpp`).

### `SK-15` — Paridade OpenGL, Shaders e `SoftRenderer`
- **Validação automática de shaders (executada hoje, 27/12/2026):**
  - `python tools/shaders/build_glsl.py --check`: **EXIT 0** — `GLSL em dia com os HLSL (43 arquivos)`.
  - `python tools/shaders/check_bindings.py`: **EXIT 0** — `Bindings sem conflito (HLSL por variante e GLSL por arquivo).`
- **`SoftRenderer` (Lei 26):** `engine/render/include/tool/render/soft_renderer.hpp` (1.119L) tem **0 ocorrências** de `normalMap`, `normalTex`, `tangent`, `bump` e `sampleNormal`. Logo, como oráculo visual (golden image), não reproduz normal mapping presente no `pbr.hlsl` da GPU.
- **FPS OpenGL (123 FPS) / `SoftRenderer` (~2 FPS):** **NÃO VERIFICADO em runtime** nesta varredura (sem build/execução).

---

## Quadro-Resumo de Riscos Prioritários
| Prioridade | Item | Evidência | Ação recomendada |
|---|---|---|---|
| Alta | `SK-02` (Lei 2) | 12 abertos no `BUGCOUT.md` (≥5 críticos em Render/RT/Scripts) | Classificar P0/P1/P2 formalmente e mover itens `Corrigido` da seção 4 para 6 |
| Alta | `SK-05` (Vulkan p99) | `diligent_device.cpp:88,92` (double flush no Vulkan) + `frameFence_->Wait` | Medir impacto de remover o flush pós-`Present` no Vulkan |
| Alta | `SK-04` (LightPrism shaders) | 15/39 divergentes ou ausentes entre os 3 diretórios | Unificar fonte de verdade dos shaders Light Prism (especialmente `ClusterLighting.hlsli` e `Shadow.hlsli`) |
| Média | `SK-03` / `SK-01` (Governança) | `CONFORMIDADE_LEIS.md` e `CHANGELOG.md` defasados | Atualizar placar (`13: 5`, `36: 0`) e registrar delta `990c90c..HEAD` no `CHANGELOG.md` |
| Média | `SK-15` (SoftRenderer) | `soft_renderer.hpp`: 0 suporte a normal map/tangente | Documentar limite no oráculo Lei 26 ou implementar normal map na CPU |
| Média | `SK-14` (BC4 VRAM) | `ntbc_import.hpp`: BC4 sobe como RGBA8 por falta de swizzle na RHI | Adicionar swizzle/caminho 1-canal no shader se quiser economia de VRAM em BC4 |
