# Processo 101 — Architech: Aliasing de Render Targets Transientes via `RenderGraph::Plan::first/last`

- **Status:** `CONCLUÍDO` (2026-12-30 — arquivado em `docs/finalizados/`)
- **Evidências de fechamento (C++23 Release):**
  - `ctest`: **205 / 205** (`test_frame_graph`, `gpu_test_vulkan`, `gpu_test_d3d12`, `gpu_test_opengl`, `gpu_window_smoke_*`, `device_loss_vulkan`).
  - `pass_snapshot_test`: **106 / 106** passes bit-a-bit idênticos (`max 0, 0 px acima`) entre `TOOL_RT_ALIAS=0` e `TOOL_RT_ALIAS=1` em Vulkan, D3D12 e OpenGL.
  - VRAM no `gpu_test`: alvos do Bloom de `691.200 B` para `230.400 B` (`-66,7%`), com `0 B` residuais ao desligar.
- **Prioridade:** `P1` (VRAM & Arquitetura de Render — Lei 1 e Lei 2 do Architech)
- **Origem:** `docs/arch/ANALISE_ARQUITETURA_COMPLETA_ENGINE.md` (Seção 5.2)

---

## 1. Objetivo e Ganho Mensurável

Conectar o cálculo de tempo de vida `[first[i], last[i]]` **já existente e testado** em `RenderGraph::compile()` a um pool de Render Targets transientes aliasados (`TransientTargetPool`) no `GpuRenderer`, substituindo as alocações dedicadas permanentes de efeitos cujos lifetimes são estritamente disjuntos (ex.: `sssTmp_`, `ssr_`, `vol_`, `lit_`, `outFull_`, `aa_`, `bloomA_`/`bloomB_`, `volHalf_`/`volBlur_`).

**Ganho esperado mensurável:**
- **-30% a -50% de VRAM** gasta em Render Targets transientes de efeitos (impacto dobrado quando as janelas `Scene` e `Game` estão abertas simultaneamente, pois `targets_` mantém até 2–3 resoluções).
- **0 regressão visual** (`pass_snapshot_test` `max 0` nas 3 APIs) e **0 draw calls adicionais**.

---

## 2. Provas no Código (`arquivo:linha`)

- `engine/render/include/tool/render/render_graph.hpp:29, 62-63` — `RenderGraph::Plan` já calcula `std::array<u32, kMaxImages> first{}, last{};` com zero alocações.
- `engine/render/src/frame_graph.cpp:17-50` — `planFrame()` declara 18 imagens (`kGBuf..kFinal`) onde vários RTs full-res (`kSssTmp`, `kVol`, `kLit`, `kAa`, `kFinal`) e half-res (`kReflHalf`, `kVolHalf`, `kVolBlur`, `kHaloA`, `kHaloB`) possuem lifetimes disjuntos.
- `engine/render/src/gpu_renderer_resources.cpp:6-28` — `GpuRenderer::resize()` mantém um `Target` por resolução com handles dedicados separados (`aoRaw_`, `ao_`, `bloomA_`, `bloomB_`, `outFull_`, `glow_`, `ssr_`, `sssMask_`, `sssTmp_`).
- `engine/render/src/gpu_renderer_end_passes.cpp:244` — `planFrame(want)` é chamado, mas `frame.plan.first` e `frame.plan.last` nunca são lidos para alocar/reusar RTs.

---

## 3. Receita Passo a Passo (Etapas Pequenas, `<= 80L`/função — Leis 13, 15, 16, 34)

### Etapa 1 — Alocador Puro de Intervalos (`engine/render/include/tool/render/transient_alias.hpp`, `<= 120L`, sem GPU)
1. Criar módulo puro (testável em CPU sem RHI): dado `RenderGraph::Plan`, um array de descritores `(width, height, format)` por `ImageBit` e uma máscara de imagens importadas/persistentes (não-aliasáveis: `kGBuf`, `kDepth`, `kColor`), aplicar coloração gulosa de intervalos `[first[i], last[i]]`:
   - Duas imagens com mesmo `(w, h, format)` e intervalos disjuntos (`last[a] < first[b]` ou `last[b] < first[a]`) compartilham o mesmo slot físico `slotId`.
   - Produz `AliasPlan { std::array<u8, kMaxImages> slotOf; u32 physicalCount; }` em `O(kMaxImages^2)` com `kMaxImages <= 32` (custo `< 1 us`, zero alocação).

### Etapa 2 — Pool Físico no `GpuRenderer` (`engine/render/src/gpu_renderer_resources.cpp` e `gpu_renderer_end_passes.cpp`)
1. Adicionar um `std::vector<rhi::TextureId>` por chave `(w, h, format)` dentro de `Target` (com flag de kill-switch `TOOL_RT_ALIAS=0` para A/B).
2. Começar pelo grupo de menor risco e maior ganho de VRAM:
   - **Grupo Full-Res RGBA16F/RGBA8:** `kSssTmp`, `kFull`, `kScreen`, `kVol`, `kLit`, `kAa`, `kFinal`.
   - **Grupo Half-Res RGBA16F:** `kReflHalf`, `kVolHalf`, `kVolBlur`, `kHaloA`, `kHaloB`.
3. Manter intocados os RTs com histórico temporal entre quadros (motion vectors, RT accum, shadow cache, DDGI) — marcados explicitamente fora da máscara de aliasing!

---

## 4. Testes Automatizados e Validação

1. **Testes unitários CPU (obrigatórios antes da integração GPU):**
   - `tests/test_transient_alias.cpp`:
     - Verifica que nenhuma dupla de imagens com intervalos sobrepostos recebe o mesmo `slotId`.
     - Verifica que `planFrame()` com todos os efeitos ligados reduz `physicalCount` em pelo menos `>= 35%` frente ao número de imagens transientes.
     - Verifica que imagens persistentes/importadas nunca são aliasadas com transientes.
2. **Validação estática:** `python tools/tests/check_engine_invariants.py` e `python tools/leis/check_laws.py`.
3. **Validação GPU:** `pass_snapshot_test` (`max 0` em Vulkan/D3D12/OpenGL) + medição de VRAM (`vramUsedMB`) com `TOOL_RT_ALIAS=1` vs `TOOL_RT_ALIAS=0` com Scene + Game abertas e Bloom + Volumétrico + SSR + FXAA + PostFX ativos.

## 5. Rollback

- Kill-switch `TOOL_RT_ALIAS=0` volta instantaneamente para alocação 1:1 por efeito sem tocar na ordem dos passes.
