# Processo 073 — Blocos A–D: RAM Vulkan (`A3`/`SK-06`), Samplers TMU (`A1`/`SK-12`), Determinismo (`A12`) e Cópia de Shaders (`C4`)

> **Data:** 28/12/2026 · **Autor:** Seeker-2 · **Status:** **PLANO PRONTO PARA JULGAMENTO DO JUIZ** (somente leitura; nenhum arquivo C++/HLSL/CMake editado).
> **Objetivo:** Mapear no código real arquivos, linhas e passos exatos para fechar os 4 itens críticos restantes dos Blocos A–D.

---

## 1. `A3` / `SK-06` — Redução da RAM Ociosa no Vulkan (+108 MB vs D3D12)

### Diagnóstico no código real

| Local | Alocação atual | Onde pode virar *lazy* / reduzida |
|---|---|---|
| `engine/rhi_diligent/src/diligent_device_init.cpp:24-25` | `ci.DynamicHeapSize = info.dynamicHeapMB << 20;` (padrão `TOOL_DYNAMIC_HEAP_MB = 64` MiB em `engine/rhi/include/tool/rhi/rhi.hpp:424`), `DynamicHeapPageSize = 1 MiB` | `gpu_scene.hpp:448` já retirou uploads grandes de scatter do `DynamicHeap`. Reduzir default para **32 MiB** (com override `-DTOOL_DYNAMIC_HEAP_MB=64` se cena exigir) economiza até **32 MiB** imediatos sem custo de CPU. |
| `engine/rhi_diligent/src/diligent_device_init.cpp:81-82` | `GPUDescriptorHeapSize[0] = 32768`, `GPUDescriptorHeapDynamicSize[0] = 131072` (D3D12) | Manter (referência comparativa); Vulkan gerencia pools internamente no Diligent. |
| `engine/rhi_diligent/src/diligent_device_init.cpp:163-164` | `BufferCount = 4` (D3D12), `BufferCount = 3` (Vulkan) | Não reduzir abaixo de 3 no Vulkan (triple buffering para frame pacing). |
| `engine/render/src/gpu_renderer_init.cpp:191,211,283,300,313,339` | Buffers eager criados no `init()` mesmo com o recurso desligado: `sssProfilesBuf` (64×`SssProfileGPU`), `mvCb`, `skyCb`, `cullCb`, `motionCb`, `rtAccumCb` | Baixo impacto individual (CBs de dezenas/centenas de bytes), **exceto** pipelines `rtAccumPipe`, `mv*Pipe`, `defGbuf*Pipe` que geram memória de driver/pipeline Vulkan mesmo sem uso. Criar sob demanda (*lazy*) ao habilitar o recurso pela 1ª vez. |
| `engine/render/src/ddgi_pass.cpp:84-91` | Cria `sampleCb_`, `c.cb`, `c.probeListCb` (512×4B), `c.clearCb` e **compila 9 pipelines** (`clear`, `trace`, `trace_dxr`, `reloc`, `blend_irr`, `blend_dist`, `sample`, `blur_h`, `blur_v`, `up`) mesmo com `probeGi = false` | Adiar `DdgiPass::init(...)` para o primeiro quadro em que `probeGi` estiver ligado (ou `--bench` pedir DDGI). Economiza RAM de driver Vulkan e tempo de boot. |

### Passos cirúrgicos para o Juiz
1. Adicionar medição por zona/delta de memória privada (`GetProcessMemoryInfo` / `PrivateUsage`) antes/depois de `createDevice`, `gpu.init()` e `ddgi.init()` para separar **driver Vulkan + Diligent** vs **pipelines/buffers MGE**.
2. Tornar `DdgiPass::init()` *lazy* (invocado apenas quando `settings_.enabled == true` pela primeira vez).
3. Tornar criação de `rtReflPipe_`, `rtAccumPipe_` e `defGbuf*Pipe_` *lazy* quando o recurso correspondente for ligado.
4. Testar `TOOL_DYNAMIC_HEAP_MB=32` em cena Bistro + `--ecs 10000` verificando ausência de `"Space in dynamic heap is exhausted"`.

---

## 2. `A1` / `SK-12` — Samplers de Hardware (TMU) em vez de `Load()` Manual

### Estado real dos pipelines (`engine/render/src/gpu_renderer_init.cpp`)
Hoje **apenas 4 pipelines** declaram `immutableSamplers`:
- L52: `pipe` / `pipeDs` (`pbrImmutableSamplers()`)
- L116: `pipeEm` / `pipeEmDs` (`pbrImmutableSamplers()`)
- L364: `defGbufPipe` / `defGbufDsPipe` (`pbrImmutableSamplers()`)
- L384: `defLightPipe` (`TexBilinear`)
*(E `ddgi_pass.cpp:53,77` já declara `g_LinearClamp` / `LinearClamp`.)*

### Shaders que ainda fazem `Load()` / bilinear manual (candidatos a `ImmutableSampler`)

| Shader | Linhas com `Load()` manual | Sampler recomendado | Ganho esperado |
|---|---|---|---|
| `assets/shaders/hlsl/bloom.hlsl` | L32 (`Src.Load`), L55–57 (`Halo.Load` blur), L67–70 (`Halo.Load` bilinear manual 4 taps!), L76 (`Src.Load`) | `LinearClamp` (`s0`) | Troca os 4 `Load()` manuais do upsample (L67–70) por **1 `SampleLevel`** e reduz instruções no blur. |
| `assets/shaders/hlsl/fxaa.hlsl` | L1 (comentário explícito: *"sem SamplerState: usa Src.Load + bilinear manual"*), L22, L40 | `LinearClamp` (`s0`) | Elimina bilinear manual em software na TMU (maior ganho por pixel em tela cheia / 4K). |
| `assets/shaders/hlsl/sunvis_copy.hlsl` | L42 (`GBuf.Load`), L58 (`GBuf.Load`) | `PointClamp` (`s0`) | Mantém exatidão de depth enquanto usa hardware de clamp nativo (sem `clamp(px, 0, gMax)` manual). |
| `assets/shaders/hlsl/ddgi_sample.hlsl` | L130, L178, L205, L214, L220, L223, L232, L250, L253 (`GBuf.Load` / `GiHalf.Load`) | Reusar `LinearClamp` / adicionar `PointClamp` para `GBuf` | Reduz lógica de bounds manual; `LinearClamp` já está declarado na L32 e em `ddgi_pass.cpp:77`. |
| `assets/shaders/hlsl/engine_point_shadow.hlsli` | L32–35 (`PointShadowMap0..3.Load`) + PCF 3×3 manual | `ShadowCmpLinear` (`ComparisonFilter`) ou `PointClamp` | Permite hardware PCF 2×2/3×3 na TMU, reduzindo 9 `Load()` por pixel com luz pontual. *(Atenção: exige `SampleCmpLevelZero` e alinhar layout de profundidade `R32F`/DSV — fazer em etapa própria após os 3 acima.)* |

### Passos cirúrgicos para o Juiz
1. Começar por **`fxaa.hlsl`** e **`bloom.hlsl`** (baixo risco, zero impacto em formato de depth): adicionar `SamplerState LinearClamp : register(s0);` nos HLSL, registrar `immutableSamplers = {{"LinearClamp", {Bilinear, Clamp, Clamp, 1}}}` nos pipelines em `gpu_renderer_init.cpp`, rodar `python tools/shaders/build_glsl.py` e validar `check_bindings.py` + `pass_snapshot_test`.
2. Em seguida **`sunvis_copy.hlsl`** e **`ddgi_sample.hlsl`** com `PointClamp`.
3. Por último avaliar `ShadowCmpLinear` em `engine_point_shadow.hlsli` (comparando imagem com `SoftRenderer::faceVisibility` para manter paridade CPU/GPU).

---

## 3. `A12` — Pixel Não-Determinístico `(x=786, y=368)` na Vista Scene

### Análise estática
- Nenhuma constante ou hardcode aponta para `(786, 368)` no código.
- Pistas mais prováveis para investigação em runtime (com 10 capturas consecutivas da Scene em Vulkan/D3D12):
  1. **Semente / jitter temporal ou ordem de escrita:** `budgetParams.w` em `rt_refl.hlsl` (se `rtAccum` ou `Ign` variar entre frames), ou `parallelFor` em alguma operação não-comutativa de pós/preparo CPU.
  2. **Precisão de fronteira (1 px):** aresta geométrica exata em `(786, 368)` (ex.: borda de `gameGrid`, gizmo/overlay ou sombra com `round()`/`frac()` na fronteira de 0.5).
  3. **Buffer não zerado ou `readbackAsync`:** comparar o RGB do pixel `(786, 368)` entre 2 processos distintos com `TOOL_THREADS=1` vs padrão e com `bloom`/`ssao`/`fxaa`/`rt` desligados um a um.

---

## 4. `C4` — Cópia Automática de Shaders Light Prism no CMake

### Estado atual (`CMakeLists.txt:847`)
Hoje o `CMakeLists.txt:847` copia apenas `"${CMAKE_SOURCE_DIR}/assets"` → `"${TOOL_FINAL_DIR}/assets"` (não sincroniza automaticamente `third_party/LightPrism/shaders/` → `assets/shaders/lightprism/`). Qualquer edição em `third_party/LightPrism/shaders/` exige cópia manual para não quebrar `check_mirror.py`.

### Regra CMake proposta (limpa, idempotente e sem sobrescrever adaptações da engine)
Adicionar um alvo `CUSTOM_TARGET` ou `PRE_BUILD` no target do editor/render copiando **apenas a lista explícita** de shaders espelhados (os 24 arquivos verificados por `tools/shaders/check_mirror.py`):
```cmake
# Sincroniza o espelho assets/shaders/lightprism/ a partir da fonte third_party/LightPrism/shaders/ (C4)
file(GLOB_RECURSE LP_MIRROR_FILES RELATIVE "${CMAKE_SOURCE_DIR}/assets/shaders/lightprism"
     "${CMAKE_SOURCE_DIR}/assets/shaders/lightprism/*.hlsl"
     "${CMAKE_SOURCE_DIR}/assets/shaders/lightprism/*.hlsli")
foreach(_rel IN LISTS LP_MIRROR_FILES)
  if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/LightPrism/shaders/${_rel}")
    add_custom_command(TARGET tool_editor PRE_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/third_party/LightPrism/shaders/${_rel}"
        "${CMAKE_SOURCE_DIR}/assets/shaders/lightprism/${_rel}"
      COMMENT "Sincronizando shader espelhado LightPrism: ${_rel}")
  endif()
endforeach()
```
- **Por que é seguro:** usa `copy_if_different` (timestamp intacto quando não mudou — zero recompilação extra), **não** copia shaders extras/experimentais de `third_party/LightPrism/shaders/` que a engine não usa, e **não** toca em `assets/shaders/hlsl/` (adaptações próprias da engine).

---

## Critérios de Aceite
- [ ] `A3`: RAM privada medida antes/depois de `DdgiPass` *lazy* e `DynamicHeapSize = 32 MiB` (sem regressão nem warning).
- [ ] `A1`: `fxaa.hlsl` e `bloom.hlsl` com `LinearClamp` + `SampleLevel`, `check_bindings.py` e `build_glsl.py --check` exit 0, `pass_snapshot_test` verde.
- [ ] `A12`: causa de `(786, 368)` isolada com toggle de pass e `TOOL_THREADS=1`.
- [ ] `C4`: `check_mirror.py` exit 0 automaticamente após editar qualquer um dos 24 shaders em `third_party/LightPrism/shaders/`.
