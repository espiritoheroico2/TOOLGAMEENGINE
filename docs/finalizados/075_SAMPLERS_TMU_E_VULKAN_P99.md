# Processo 075 — Samplers TMU (`A1` restante) e Instrumentação Vulkan p99 (`A2` / `BUG-385`)

> **Data:** 28/12/2026 · **Autor:** Seeker-2 · **Status:** **PLANO PRONTO PARA JULGAMENTO DO JUIZ** (somente leitura; nenhum arquivo C++/HLSL/CMake editado durante a build Release C++23).

---

## 1. `A1` restante — Migração de `fxaa.hlsl`, `sunvis_copy.hlsl` e `ddgi_sample.hlsl` para `ImmutableSampler` + `SampleLevel`

### 1.1 `assets/shaders/hlsl/fxaa.hlsl` (prioridade #1 — maior ganho em 4K)
- **Estado atual:**
  - `L1–2`: sem `SamplerState`; usa `Src.Load(...)` + `SampleBilinear()` manual (4 `Load()` por tap × 4 taps = **16 loads manuais** por pixel em borda!).
  - `L22`: `LoadPx(p, maxP)` faz `Src.Load(int3(ClampPx(p, maxP), 0)).rgb`.
  - `L26–35`: `SampleBilinear(float2 px, int2 maxP)`.
  - `L40`: `Src.Load(int3(p, 0))`.
- **Mudança no HLSL (respeitando `TOOL_COMBINED_SAMPLERS` OpenGL 430):**
  ```hlsl
  #ifdef TOOL_COMBINED_SAMPLERS
  SamplerState Src_sampler : register(s0);
  #define SampleSrc(uv) Src.SampleLevel(Src_sampler, (uv), 0.0)
  #else
  SamplerState LinearClamp : register(s0);
  #define SampleSrc(uv) Src.SampleLevel(LinearClamp, (uv), 0.0)
  #endif
  ```
  - Substituir `SampleBilinear(center + off, maxP)` por `SampleSrc((center + off + 0.5) * SizeInfo.zw).rgb` (centro de texel em UV normalizada `[0, 1]`, com clamp nativo da TMU).
  - Manter `cM = Src.Load(int3(p, 0))` (ou `SampleSrc`) e os 4 vizinhos `NW/NE/SW/SE` com `Load` para exatidão de `lumaMin`/`lumaMax`.
- **Mudança no C++ (`fxaa_pass.cpp`, chamado em `gpu_renderer_init.cpp:258`):**
  - Configurar `s.separateSamplers = true;` no `ShaderDesc` do pixel shader (igual `bloom_pass.cpp:32`).
  - Adicionar `p.immutableSamplers = {{"LinearClamp", {rhi::FilterMode::Bilinear, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}}};` no `PipelineDesc`.
- **Verificação:** `python tools/shaders/build_glsl.py`, `check_bindings.py`, `pass_snapshot_test` (tolerância máxima: 1 LSB por arredondamento de bilinear hardware).

### 1.2 `assets/shaders/hlsl/sunvis_copy.hlsl` (prioridade #2)
- **Estado atual:**
  - `L19`: `Texture2D<float4> GBuf : register(t1);` sem `SamplerState`.
  - `L42` e `L58`: `GBuf.Load(int3(clamp(px, 0, gMax), 0)).w` e `GBuf.Load(int3(tapFullP, 0)).w`.
- **Mudança no HLSL:**
  - Adicionar `SamplerState PointClamp : register(s0);` (com `#ifdef TOOL_COMBINED_SAMPLERS` se compilado para GL 430; hoje `sunvis_copy` é só DX12/Vulkan RT).
  - Trocar os `Load` com `clamp` manual por `GBuf.SampleLevel(PointClamp, (float2(px) + 0.5) / gSize, 0.0).w` (preserva exatidão de depth `w` sem interpolação).
- **Mudança no C++ (`gpu_renderer_init.cpp:488, 531-536`):**
  - Setar `separateSamplers = true` no `ShaderDesc` de `sunvis.copy.ps`.
  - Adicionar `cpd.immutableSamplers = {{"PointClamp", {rhi::FilterMode::Nearest, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}}};` no `PipelineDesc`.

### 1.3 `assets/shaders/hlsl/ddgi_sample.hlsl` (prioridade #3)
- **Estado atual:**
  - `L32`: já declara `SamplerState LinearClamp : register(s0);` e `ddgi_pass.cpp:77` já registra `LinearClamp` como immutable sampler em `samplePipe_`.
  - `L130, 178, 205, 214, 232, 250`: `GBuf.Load(...)`; `L220, 223, 253`: `GiHalf.Load(...)`.
- **Mudança cirúrgica:**
  - Adicionar `SamplerState PointClamp : register(s1);` em `ddgi_sample.hlsl` (apenas `s0` está ocupado) e registrar `PointClamp` em `ddgi_pass.cpp:77` (no `samplePipe_`, `blurHPipe_`, `blurVPipe_` e `upPipe_`) para substituir `GBuf.Load` / `GiHalf.Load` com clamp manual por `SampleLevel(PointClamp, uv, 0.0)`.
  - Manter `LinearClamp` (`s0`) exclusivo para os atlas de irradiância/distância octaedral.

---

## 2. `A2` (`BUG-385`) — Instrumentação do p99 Vulkan (8,3–8,9 ms)

### Pontos exatos em `engine/rhi_diligent/src/diligent_device.cpp`

Hoje `rhi.hpp:336` já define:
```cpp
struct PresentTimes { double flush = 0, swap = 0, gpuWait = 0, finish = 0; };
```
**Problema de visibilidade atual (`diligent_device.cpp:80-99`):**
- `presentTimes_.gpuWait` (`L68–69`): mede `frameFence_->Wait(...)` em `beginFrame()`.
- `presentTimes_.flush` (`L88–89`): mede `EnqueueSignal` + primeiro `ctx->Flush()` (pré-`Present`).
- `presentTimes_.swap` (`L90–94`): **mistura `swapchain->Present(...)` COM o segundo `ctx->Flush()` pós-`Present` (exclusivo do Vulkan, `L92`)!** Impossível saber se os ~8,5 ms estão em `swapchain->Present` (driver/WM/swapchain) ou no `postFlush` (submissão Vulkan exigida pelo DiligentCore para evitar `TOOL-E150`).
- `presentTimes_.finish` (`L95–99`): mede `ctx->FinishFrame()` + `gpuEndFrame()`.

### Mudança mínima para isolar o gargalo (sem remover o `Flush()`!)
1. **`engine/rhi/include/tool/rhi/rhi.hpp:336`:**
   ```cpp
   struct PresentTimes {
     double flush = 0, swap = 0, gpuWait = 0, finish = 0, postFlush = 0;
   };
   ```
   *(Adição ao fim/meio com default `0`, zero quebra de callers existentes — apenas quem lê por nome.)*
2. **`engine/rhi_diligent/src/diligent_device.cpp:89-99`:**
   ```cpp
   if (!(swapchain && kind == Backend::D3D12)) { ctx->Flush(); ++stats_.flushCount; }
   presentTimes_.flush = msSince(t); t = Clock::now();
   presentTimes_.postFlush = 0.0;
   if (swapchain && (kind != Backend::GLES || presentToWindow_)) {
     swapchain->Present(vsync_ ? 1u : 0u);
     presentTimes_.swap = msSince(t); t = Clock::now();
     if (kind == Backend::Vulkan) {
       ctx->Flush(); // exigido pelo Diligent Vulkan antes de FinishFrame (TOOL-E150)
       presentTimes_.postFlush = msSince(t); t = Clock::now();
     }
   } else {
     presentTimes_.swap = 0.0;
   }
   ctx->FinishFrame();
   if (!swapchain) device->ReleaseStaleResources();
   last_ = stats_; stats_ = {};
   gpuEndFrame();
   presentTimes_.finish = msSince(t);
   ```
3. **Expor `postFlush` no log do profiler / `bench_report.hpp`:** imprimir `gpuWait`, `preFlush`, `present`, `postFlush` e `finish` por quadro em Vulkan para identificar exatamente qual sub-etapa gera o pico de 8,3–8,9 ms (sem nunca violar `TOOL-E150`).

---

## Critérios de Aceite
- [ ] `fxaa.hlsl`, `sunvis_copy.hlsl` e `ddgi_sample.hlsl` usando `ImmutableSampler` + `SampleLevel`.
- [ ] `build_glsl.py --check`, `check_bindings.py`, `check_mirror.py`, `check_engine_invariants.py` e `check_laws.py` todos `exit 0`.
- [ ] `pass_snapshot_test` verde nas 3 APIs (Vulkan, D3D12, OpenGL).
- [ ] `PresentTimes::postFlush` medido no Bistro em Vulkan (p50/p95/p99) isolando `gpuWait` vs `preFlush` vs `present` vs `postFlush` vs `finish`.
