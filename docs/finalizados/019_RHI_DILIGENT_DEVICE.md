# Processo 019 — `diligent_device.cpp` e `soft_renderer.hpp`: Aplicação da Lei 13 e Plano SOLID

- **Autor:** Professor Flow-2 (`Gemini Hydrogen Medium`)
- **Juiz:** Juiz-2 (`f914a5ba-d4c3-47ff-99ef-870ee5b0720b`)
- **Data:** 26/12/2026
- **Situação:** Aguardando sentença do Juiz-2 (nenhum código `.hpp`/`.cpp`/`CMakeLists.txt` editado nesta rodada; nenhuma build executada).

---

## 1. Objeto do Processo

Atacar dois monólitos de render/RHI identificados na dívida da Lei 13 (`check_laws.py`: `13: 13`):
- **Parte A (Quick-Win imediato):** reduzir `engine/render/include/tool/render/soft_renderer.hpp` de **1.208 linhas** para **< 1.150 linhas**, extraindo um módulo coeso `<= 120L` (`soft_renderer_material.hpp`) com SRP puro e funções `<= 80L`, removendo **1 monólito inteiro** da dívida da Lei 13.
- **Parte B (Plano SOLID em etapas):** dividir `engine/rhi_diligent/src/diligent_device.cpp` (**2.336 linhas**) em módulos coesos `<= 800L` por responsabilidade única, eliminando também os 3 violadores da Lei 34 (`createPipeline`, `buildBlas`, `createDiligentDevice`), mantendo desempenho idêntico e compatibilidade binária/API com `IDevice`, `ICommandList`, `createDiligentDevice` e pontes nativas Vulkan/D3D12.

---

## 2. Provas de Código e Medições (Base)

### Contagem de linhas e Lei 34 (`python tools/leis/function_lines.py`)
- `engine/render/include/tool/render/soft_renderer.hpp`: **1.208 linhas** (limite Lei 13: 1.200; **+8 linhas**).
  - 58 funções, 3 acima de 80L: `draw` (L434, 95L), `shade` (L806, 132L), `rtDelta` (L1018, 101L).
- `engine/rhi_diligent/src/diligent_device.cpp`: **2.336 linhas** (limite Lei 13: 1.200; **+1.136 linhas**).
  - 158 funções, 3 acima de 80L: `createPipeline` (L638, 109L), `buildBlas` (L909, 83L), `createDiligentDevice` (L2048, 109L).

### Medidor de acoplamento (`python tools/leis/coupling.py`)
- `SoftRenderer` (`soft_renderer.hpp`): **64 campos tocados, 43 funções**. Maiores: `resize` (10L, 25 campos), `begin` (21L, 25 campos), `resolve` (37L, 20 campos), `setLighting` (33L, 17 campos), `draw` (95L, 17 campos).
- `DiligentDevice` (`diligent_device.cpp`): **63 campos tocados, 88 funções**. Maiores: `destroy` (29L, 11 campos), `present` (33L, 10 campos), `precompileComputePipeline` (40L, 8 campos), `beginFrame` (11L, 8 campos), `buildTlas` (76L, 7 campos).
- `DiligentCommands` (`diligent_device.cpp`): **13 campos tocados, 34 funções**. Maiores: `dispatch` (25L, 6 campos), `drawIndexedIndirect` (14L, 5 campos), `multiDrawIndexedIndirect` (24L, 5 campos).

### Baseline geral (`python tools/leis/check_laws.py`)
`Divida conhecida (lei: casos): 13: 13, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`

---

## 3. Parte A — Quick-Win Imediato: `soft_renderer.hpp` (1.208L -> ~1.119L)

### Diagnóstico e Corte
As linhas **197 a 286** de `engine/render/include/tool/render/soft_renderer.hpp` contêm `struct SssProfileGPU` (L197–204, `static_assert` 80 bytes) e `struct Material` com `LocalSss` (`applyPreset`, `toGpu`, `transparent`, L208–286).
Esse bloco:
- Tem **90 linhas** puras (com `#pragma once`, includes mínimos `tool/render/texture.hpp` + `<algorithm>` e `namespace tool`, o novo arquivo fica em **~105 linhas**, `<= 120L`).
- Não depende de `SoftRenderer`, `Mesh` ou `Camera` (SRP puro: definição de material e perfil SSS compartilhado entre CPU e `GpuRenderer`).
- Todas as funções internas têm `<= 25` linhas (`<= 80L`).

### Execução Proposta (Parte A)
1. Criar `engine/render/include/tool/render/soft_renderer_material.hpp` (`~105L`) com `SssProfileGPU` e `Material`.
2. Em `engine/render/include/tool/render/soft_renderer.hpp`, substituir as linhas 197–286 por `#include "tool/render/soft_renderer_material.hpp"`.
3. **Resultado esperado:** `soft_renderer.hpp` cai para **~1.119 linhas** (`< 1.150L` e `<= 1.200L`), removendo **1 monólito inteiro** da Lei 13 (`13: 13` -> `13: 12`). `engine/CMakeLists.txt` não precisa de alteração pois `tool_module(render ...)` é header-only para includes públicos.

---

## 4. Parte B — Plano SOLID: Divisão de `diligent_device.cpp` (2.336L -> módulos `<= 800L`)

### Mapa de Responsabilidades em `diligent_device.cpp`
1. **Header interno privado** (`engine/rhi_diligent/src/diligent_device_internal.hpp`, ~260L):
   - Declaração de `DiligentDevice` (interface `IDevice` + membros internos), structs auxiliares (`AsyncBuf`, `AsyncSlot`, `CompileScope`, `TlasMeta`, `PipelineData`, `GpuSample`, `GpuSlot`, `SamplerView`, `Grave`, `Slot`) e helpers inline pequenos (`bcBlockBytes`, `toFormat`, `messageCallback`).
   - Fica em `rhi_diligent/src/` (não altera a API pública em `rhi_diligent/include/`).
2. **Etapa B1 — Comandos (`diligent_commands.cpp`, ~380L):**
   - Extrair `DiligentCommands` (hoje L1661–2011) + `DiligentDevice::beginCommands()` (L2012).
   - Acoplamento já é isolado (13 campos próprios, 34 funções, todas `<= 25L`).
3. **Etapa B2 — Ray Tracing GPU (`diligent_rt.cpp`, ~270L):**
   - Extrair `buildBlas`, `buildTlas`, `destroyAccel`, `supportsRayTracing` e helpers (hoje L858–1095, L1473–1496).
   - Quebrar `buildBlas` (83L) em 2 helpers `<= 50L` para cumprir a Lei 34.
4. **Etapa B3 — Cache de Shaders e Pipelines (`diligent_pipeline_cache.cpp`, ~420L):**
   - Extrair `initShaderCache`, `saveShaderCache`, `initByteCache`, `recordCompileTime`, `precompileShader`, `precompileComputePipeline`, `createPipeline`, `makeShader`, `makeGraphicsPso`, `makeComputePso` (hoje L401–749).
   - Quebrar `createPipeline` (109L) em helpers `buildGraphicsPsoDesc` / `buildComputePsoDesc` (`<= 60L`) para cumprir a Lei 34.
5. **Etapa B4 — Recursos e Readback (`diligent_resources.cpp`, ~480L):**
   - Extrair criação, atualização, transição e leitura de buffers/texturas/samplers (`createBuffer`, `createTexture`, `createSampler`, `updateTexture`, `updateTextureFace`, `updateBuffer`, `updateBufferRange`, `transitionAfterCopy`, `transitionToShaderResource`, `destroy`, `readTexture`, `readTextureRg16f`, `readBuffer`, `mapReadback`, `deferRelease`, `put`).
6. **Etapa B5 — Inicialização, Ciclo de Vida e Pontes Nativas (`diligent_device_init.cpp`, ~320L + `diligent_device.cpp`, ~280L):**
   - `diligent_device_init.cpp`: `fillWindow`, `createDiligentDevice` (quebrada em helpers `<= 60L` para cumprir a Lei 34 — hoje tem 109L) e pontes nativas `vulkanNative`/`vulkanTransition`/`d3d12Transition` (L2015–2336).
   - `diligent_device.cpp`: `beginFrame`, `endFrame`, `present`, `resizeSwapchain`, `backbufferSize`, `setPresentVsync`, `flushCommands`, GPU timers (`gpuTimers*`, `gpuZone*`, `gpuResolveSlot`, `gpuEndFrame`), `isLost`, `submit`.

### Critérios de Aceite (Parte A e Parte B)
- **Lei 13:** `soft_renderer.hpp < 1.150L`; `soft_renderer_material.hpp <= 120L`; todos os arquivos `.cpp`/`.hpp` de `rhi_diligent` `<= 800L`.
- **Lei 34:** nenhuma função nova ou movida `> 80L` (Parte B zera os 3 violadores de `diligent_device.cpp`).
- **Desempenho:** zero alocação adicional no hot path; mesmas chamadas Diligent inline/virtuais; `check_laws.py` sem pioras e com redução real na Lei 13.
- **Não-regressão:** API pública intacta (`soft_renderer.hpp` reexporta `soft_renderer_material.hpp`; `engine/CMakeLists.txt` atualiza `tool_rhi_diligent` com os novos `.cpp`).

---

## 5. Critérios Obrigatórios do Flow (1 a 7)

1. **Ajuda o usuário?** Sim. Quem edita materiais ou cria jogos em CPU/GPU encontra `Material`/`SssProfileGPU` em arquivo curto e claro; quem mantém o backend Diligent não precisa navegar em 2.336 linhas.
2. **Funciona e prova:** Sim. `SssProfileGPU`/`Material` (L197–286) não referenciam nada abaixo da L286 em `soft_renderer.hpp`. Em `diligent_device.cpp`, `DiligentCommands` (L1661–2011) só depende de `DiligentDevice& d_`.
3. **Limita a expansão?** Não; facilita adicionar novos presets de material ou novos backends/passes sem inflar os monólitos.
4. **Mexe em outros sistemas?** Parte A: zero impacto externo (`#include` preservado em `soft_renderer.hpp`). Parte B: restrito a `engine/rhi_diligent/src/` e `engine/CMakeLists.txt` (linha 124). Não toca em `gpu_renderer.hpp`, `editor_state.hpp` nem `scenes_spriteui.hpp`.
5. **Desempenho:** Zero impacto (mesmos structs POD/métodos inline na Parte A; mesma vtable e sem cópias extras na Parte B).
6. **Documentação e comentários:** Comentários em português, ASCII, curtos, explicando o porquê; fim de linha preservado.
7. **Blocos e código alinhados:** Sim, nenhum bloco visual (Narrative, Animator, Shader Nodes) é alterado.

---

## 6. Arquivos Liberados (somente após `SENTENÇA: APROVADO`)

- **Parte A (Quick-Win):**
  - `engine/render/include/tool/render/soft_renderer_material.hpp` (novo, `<= 120L`)
  - `engine/render/include/tool/render/soft_renderer.hpp` (redução de 1.208L para `< 1.150L`)
- **Parte B (quando autorizada pelo Juiz-2 / Coordenador):**
  - `engine/rhi_diligent/src/diligent_device_internal.hpp` (novo, `<= 350L`)
  - `engine/rhi_diligent/src/diligent_commands.cpp` (novo, `<= 450L`)
  - `engine/rhi_diligent/src/diligent_rt.cpp` (novo, `<= 350L`)
  - `engine/rhi_diligent/src/diligent_pipeline_cache.cpp` (novo, `<= 500L`)
  - `engine/rhi_diligent/src/diligent_resources.cpp` (novo, `<= 550L`)
  - `engine/rhi_diligent/src/diligent_device_init.cpp` (novo, `<= 400L`)
  - `engine/rhi_diligent/src/diligent_device.cpp` (reduzido para `<= 400L`)
  - `engine/CMakeLists.txt` (atualização da lista de fontes de `tool_rhi_diligent` na linha 124)

---

## 7. NÃO VERIFICADO e COMO REVERTER

- **NÃO VERIFICADO:** Compilação (`cmake --build`) e execução de testes binários ou `ToolEditor.exe` (proibido nesta rodada; apenas análise estática e `check_laws.py`/`function_lines.py`/`coupling.py`).
- **COMO REVERTER:** Parte A: reincorporar `soft_renderer_material.hpp` em `soft_renderer.hpp` e remover o arquivo novo. Parte B: restaurar `diligent_device.cpp` e `engine/CMakeLists.txt` ao estado anterior.

---

## 8. Sentença do Juiz-2 e Auditoria Pós-Entrega
- **Sentença (26/12/2026):** `APROVADO (PLANO E EXECUÇÃO AUTORIZADA NO ESCOPO LIBERADO)`.
- **Execução concluída (Parte A + Parte B):**
  - `engine/render/include/tool/render/soft_renderer.hpp`: 1.208L -> **1.119L** (`< 1.150L`)
  - `engine/render/include/tool/render/soft_renderer_material.hpp`: **99L** (3 funções, maior 23L)
  - `engine/rhi_diligent/src/diligent_device_internal.hpp`: **338L** (33 funções, maior 21L)
  - `engine/rhi_diligent/src/diligent_commands.cpp`: **367L** (35 funções, maior 25L)
  - `engine/rhi_diligent/src/diligent_rt.cpp`: **228L** (8 funções, maior 70L)
  - `engine/rhi_diligent/src/diligent_pipeline_cache.cpp`: **375L** (16 funções, maior 56L)
  - `engine/rhi_diligent/src/diligent_resources.cpp`: **468L** (22 funções, maior 64L)
  - `engine/rhi_diligent/src/diligent_device_init.cpp`: **338L** (33 funções, maior 33L)
  - `engine/rhi_diligent/src/diligent_device.cpp`: 2.336L -> **257L** (18 funções, maior 34L)
  - `engine/CMakeLists.txt`: atualizada lista de fontes de `tool_rhi_diligent` (L124).
- **`python tools/leis/check_laws.py`:** `Divida conhecida (lei: casos): 13: 10, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`.
- **Auditoria Pós-Entrega (26/12/2026):** `SENTENÇA: APROVADO` pelo Juiz-2 (Leis 13, 14, 34, 47 e 74 cumpridas no escopo estático; compilação/testes binários pendentes de janela de build do Coordenador).
