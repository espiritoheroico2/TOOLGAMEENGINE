# Processo 018 — `gpu_renderer.hpp`: aplicar a lei 13

Aberto em 24/12/2026. Commit-base `a06e68c` mais as mudanças locais, sem commit.

## 1. Pedido do João

"tem mais codigos gigantes com mais de 3mil linhas ? se houver, manda pro juiz aplicar a lei"

Antes, ele já tinha dito: "acredito que só diminuir linhas não seja a solução mas separar partes do codigo em outras classes, ou arquivos separados".

## 2. Réu

`engine/render/include/tool/render/gpu_renderer.hpp`, 5.020 linhas. Fora: `editor_state.hpp` (017) e o resto de `engine/render`.

## 3. Provas

- Contagem de 24/12: 5.020 linhas; o limite é 1.200.
- Dez funções passam de 80 linhas. As maiores: `end` (891), `init` (459), `buildSunAccel` (181), `setLighting` (171).
- Medidor de acoplamento: 510 campos e 220 funções. `end` toca 239 campos; `release`, 314.
- Ray tracing: 61 campos, tocados por 32 funções; 21 delas quase só usam isso. Sombras: 24 campos e 15 funções.
- Comando que reproduz os dois últimos itens: `python tools/leis/coupling.py engine/render/include/tool/render/gpu_renderer.hpp GpuRenderer "^rt|^blas|^tlas" "shadow|csm|casc"`. Ele lê o texto, sem compilar: serve para comparar antes e depois.

## 4. Acusações

| # | Acusação | Prova |
|---|---|---|
| A1 | Quatro vezes o limite de linhas | Contagem |
| A2 | `end` tem 11 vezes o limite de função e toca quase metade dos campos | Linha 1656 |
| A3 | Uma classe com 510 campos faz geometria, sombras, ray tracing, espelho e iluminação | Medidor |

## 5. Leis em jogo

13 (arquivo), 14, 23, 34 (função), 47, 48, 56, 74.

## 6. Defesa

A separação foi pedida pelo João e começou. Está parada porque ainda faltam as imagens de referência, que provam que a tela não mudou.

## 7. Plano (é isto que se julga)

**Dono:** quem coordena. Base: etapas 1 a 7 do [plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md).

| Passo | O que sai | Aceite |
|---|---|---|
| 1 | Nada: gravar as imagens de referência em Vulkan, D3D12 e OpenGL. Inclui as cenas `shadow_csm`, `shadow_point`, `mirror`, `sky`, `deferred`, `sunvis`, `rt_refl`, `motion` e `resize`, cada uma comparada com o efeito desligado | Ver "Aceite do passo 1" |
| 2 | Cache de geometria, em classe própria. Vem antes do ray tracing porque `buildSunAccel` já pede a ele o BLAS de cada malha | Imagens iguais; menos campos em `GpuRenderer` |
| 3a | Acelerador (TLAS, BLAS e BVH de luz): `RtAccelScene`, em `rt_accel_scene.hpp/.cpp`. Primeiro, porque o DDGI também o lê | O mesmo, e tempo do quadro (antes e depois, Bistro, D3D12 e Vulkan) dentro da variação de três medidas |
| 3b | Sol por raio: `SunVisPass`, em `sunvis_pass.hpp/.cpp` | O mesmo |
| 3c | Ray tracing de tela: `RtScreenPass`, em `rt_screen_pass.hpp/.cpp`. Recebe um `RtFrameParams` e o acelerador só para leitura | O mesmo; as funções públicas do renderizador mantêm o nome |
| 4a | Sombras, em classe própria | O mesmo |
| 4b | Espelho, em classe própria | O mesmo |
| 5a | Geometria (etapa 6 do plano 03). Cada classe extraída passa a criar os próprios recursos, e `init` encolhe junto | O mesmo |
| 5b | Corte automático no quadro inteiro (etapa 7 do plano 03) | Arquivo abaixo de 1.200 linhas e `end` até 80 |

**Aceite do passo 1:**

- Cada cena roda duas vezes por API. Mede-se a maior diferença por canal (0 a 255) e a fração de pixels acima de 1/255. A tolerância da cena é a maior diferença entre as duas rodadas, gravada no teste.
- Efeito ligado e desligado precisam dar imagens diferentes; se saírem iguais, a cena não prova nada e reprova.
- Onde a API não tem ray tracing, o teste escreve "não suportado" com o nome da cena. No OpenGL é o esperado para `rt_refl`; confirmar ao rodar.
- As imagens foram abertas e olhadas.
- Ficam em `out/ref_passes/<api>`, que o Git ignora, com um `manifesto.txt` (executável, data, cena, tolerância e soma de verificação).
- Tempo "antes": ms por quadro no Bistro, 1080p, em Vulkan e D3D12, três medidas cada.

O sucesso de cada passo é o número de campos de `GpuRenderer` cair, não só o de linhas.

## 8. Não verificado

- O número de campos que cada passo tira.
- O cache de geometria está escrito fora do projeto e nunca foi aplicado. O Vulkan aceita só 8 buffers dinâmicos por conjunto, e isso limita o desenho.

## 9. Quem pode editar

**Ninguém nesta rodada.** O Juiz lê, julga e devolve a sentença no texto. A correção é liberada depois da sentença e do passo 1.

## 10. Sentença e resposta

**Primeiro julgamento (24/12/2026): DEVOLVIDO.** O medidor não estava no projeto, faltava a lei 34 e o passo 3 não separava o acelerador, que o DDGI também usa. Tudo procede. O medidor entrou em `tools/leis/coupling.py`; ao levá-lo, a coordenação achou e corrigiu um erro que inflava `release` (era 348 campos, são 314).

O número "antes" do tempo de quadro será medido no passo 1, junto com as imagens, porque depende do mesmo executável.

**Segundo julgamento: REPROVADO**, por seis lacunas no aceite do passo 1 (método da tolerância, lista de cenas, OpenGL sem ray tracing, pasta das imagens, tempo "antes" e conferência com os olhos). Todas procedem e foram fechadas na seção 7. O Juiz rodou o medidor e confirmou os números.

**Passo 1, primeira rodada (24/12, executável do build 31, 320x180):** 41 imagens em Vulkan, 41 em D3D12 e 24 em OpenGL (18 casos não existem lá: ray tracing, velocidade, GTAO, SSS e FSR 1). Três casos **não provavam nada** e foram consertados no teste, à espera do build 32: o céu ficava escondido pelo chão, o modo diferido tem de sair igual (não diferente) e as sondas nunca eram ligadas. As imagens valem como referência só depois dessa correção, e a segunda rodada (tolerância) ainda não foi feita.

**Terceiro julgamento: APROVADO** para começar pelo passo 1. Não verificado pelo Juiz: a execução dos testes, os valores da tolerância e o ray tracing no OpenGL.

## 11. Plano detalhado do Passo 2 (`GpuGeometryCache`)

**Responsável:** Professor Flow-1. **Alvo:** extrair o cache de geometria (upload, regravação in-place, slots dinâmicos, eviction, BLAS sob demanda e empacotamento de vértices/bounds) de `GpuRenderer` para classe própria seguindo SRP.

### 11.1 Novo arquivo e classe

- **Arquivo:** `engine/render/include/tool/render/gpu_geometry_cache.hpp` (header-only, namespace `tool::render`, seguindo o padrão de `lazy_target.hpp` e `gpu_scene.hpp`).
- **Tipos extraídos:** `struct GpuMesh` (movida de `GpuRenderer` para `tool::render::GpuMesh`; `GpuRenderer` mantém apenas `using GpuMesh = render::GpuMesh;` privado).
- **Classe `GpuGeometryCache`:**
  - Não-copiável; possui apenas os três campos extraídos:
    - `std::unordered_map<const Mesh*, GpuMesh> meshes_;`
    - `std::unordered_map<u32, GpuMesh> dyn_;`
    - `std::vector<f32> packBuf_;` (reutilizado entre chamadas, zero alocações extras por quadro após aquecimento).
  - Constantes nomeadas: `kSmallMeshVerts = 2048`, `kEvictAfterFrames = 1800`, `kEvictStrideMask = 63`.
  - Métodos públicos (todos `<= 80` linhas):
    - `GpuMesh& upload(rhi::IDevice& dev, const Mesh& m, u64 frame)` — hit de cache por `(posKey, nVert, nIdx, rev)`, caminho `updateInPlace` para malhas pequenas/já enviadas e criação imutável (com `BIND_RAY_TRACING` se `dev.supportsRayTracing()`) para malhas grandes.
    - `GpuMesh& dynamicSlot(rhi::IDevice& dev, u32 slot, const Mesh& m, u64 frame)` — buffers dinâmicos com crescimento geométrico (`1.5x`).
    - `rhi::AccelId ensureBlas(rhi::IDevice& dev, const GpuMesh& g) const` — constrói e armazena `g.blas` sob demanda para malhas estáticas válidas quando `dev.supportsRayTracing()` for verdadeiro.
    - `bool forget(rhi::IDevice& dev, const Mesh& m)` — remove a malha do cache e libera `vertex`, `index` e `blas` via `freeMesh` (corrige vazamento de `blas` que havia no `forget` original; retorna `true` se existia).
    - `void evictUnused(rhi::IDevice& dev, u64 frame)` — quando `(frame & kEvictStrideMask) == 0`, libera entradas com `frame - lastUse > kEvictAfterFrames`.
    - `void release(rhi::IDevice& dev)` — libera todos os recursos de `meshes_` e `dyn_` e limpa `packBuf_`.
    - `size_t cachedMeshes() const`, `size_t dynamicSlots() const`.
    - Helpers estáticos: `packVertices(const Mesh& m, std::vector<f32>& out)` e `meshSphere(const Mesh& m, Vec3* outHalfExtents = nullptr)`.
  - Métodos privados: `updateInPlace(...)` e `freeMesh(...)`, ambos `<= 80` linhas.

### 11.2 Alterações em `GpuRenderer` (`gpu_renderer.hpp`)

- **Campos removidos:** `meshes_`, `dyn_`, `packBuf_` (3 campos saem).
- **Campo adicionado:** `render::GpuGeometryCache geomCache_;` (1 campo entra; saldo líquido `-2` campos, além de isolar toda a lógica de VB/IB/BLAS de malhas).
- **Funções removidas de `GpuRenderer`:** `meshSphere`, `packVertices`, `freeMesh`, `ensureBlas`, `updateInPlace`, `dynamicSlot`.
- **Pontos de delegação (assinaturas públicas intactas):**
  - `cachedMeshes()` -> `geomCache_.cachedMeshes()`
  - `forget(const Mesh& m)` -> `if (dev_ && geomCache_.forget(*dev_, m)) emAccelValid_ = false;`
  - `begin()` -> `if (dev_) geomCache_.evictUnused(*dev_, frame_);`
  - `drawDynamic(...)` -> `geomCache_.dynamicSlot(*dev_, slot, m, frame_)`
  - `upload(const Mesh& m)` (privado, 1 linha) -> `return geomCache_.upload(*dev_, m, frame_);`
  - `buildSunAccel()` -> `geomCache_.ensureBlas(*dev_, *d.mesh)`
  - `release()` -> `geomCache_.release(*dev_);`
- **Fora do escopo deste passo:** `emBlasCache_` (Entity Manager, pertence ao Passo 3a `RtAccelScene`).

### 11.3 Teste unitário sem GPU

- **Arquivo:** `tests/test_gpu_geometry_cache.cpp` (registrado em `tests/CMakeLists.txt` no alvo `tool_tests`).
- **Estratégia:** mock mínimo de `rhi::IDevice` em memória contabilizando `createBuffer`, `updateBuffer`, `destroy`, `buildBlas`, `destroyAccel` e `supportsRayTracing`.
- **Casos cobertos:** cache hit sem recriar buffer; `updateInPlace` em malha pequena ao subir `revision`; malha grande criando buffer estático; `dynamicSlot` com crescimento `1.5x`; `evictUnused` respeitando janela de 1800 quadros e passo 64; `forget` destruindo VB/IB/BLAS; `ensureBlas` apenas para estáticas com RT ativo; `packVertices` e `meshSphere` (incluindo posição não-finita).

### 11.4 Critérios de aceite

1. Nenhuma assinatura pública de `GpuRenderer` alterada.
2. `gpu_geometry_cache.hpp` com todas as funções `<= 80` linhas (Lei 34) e comentários em português ASCII.
3. Redução de campos e linhas em `gpu_renderer.hpp`, confirmada por `python tools/leis/coupling.py` e `python tools/leis/check_laws.py`.
4. Zero alocações extras por quadro em cache hit (reuso de `packBuf_` apenas no miss/update).
5. `emBlasCache_` e arquivos proibidos (`editor_state.hpp`, `scenes_spriteui.hpp`, `diligent_device.cpp`, `soft_renderer.hpp`) intocados.

### 11.5 Não verificado (pendente de build/GPU)

- Compilação C++ e execução do `tool_tests` / `test_gpu_geometry_cache.cpp` (regra absoluta: sem builds automáticas nesta etapa).
- Comparação visual com as imagens de referência do Passo 1 em Vulkan, D3D12 e OpenGL.

---

## 12. Plano Final — Extração de `end()` e Fechamento da Lei 13 (`< 1.200L`)

> **Estado:** somente planejamento (submetido ao Juiz antes de qualquer edição C++/HLSL). Base medida em `HEAD` de 27/12/2026: `engine/render/include/tool/render/gpu_renderer.hpp` com **2.001 linhas**, `GpuRenderer::end()` em **L387–L1277 (891 linhas)**.

### 12.1 Contexto dos `.cpp` já extraídos (padrão `059`)

| Arquivo | Linhas | Papel |
|---|---:|---|
| `engine/render/src/gpu_renderer_init.cpp` | 735 | Inicialização, shaders e pipelines |
| `engine/render/src/gpu_renderer_passes_aux.cpp` | 762 | Passes auxiliares (mirror, sky, sunvis, mv, hi-z) |
| `engine/render/src/gpu_renderer_resources.cpp` | 632 | Upload/buffers, `setSssProfiles`, hot-reload |
| `engine/render/src/gpu_renderer_rt_accel.cpp` | 528 | BLAS/TLAS e aceleração RT |

### 12.2 Estrutura de extração (`end()` → 2 TUs, todas funções `<= 80L`)

Para evitar novo arquivo acima de 800L e manter zero violação da **Lei 34 (`<= 80L`)**, o corpo de `GpuRenderer::end()` é dividido em **2 arquivos `.cpp` novos**, com um struct local `EndFrameState` (ou `FrameEndCtx`) trafegando `view`, `proj`, `vp`, `cameraFrustum`, `fc`, `useDeferred`, `opaqueCount`, `outW`, `outH`, `want` e flags de passe entre etapas:

#### A. `engine/render/src/gpu_renderer_end.cpp` (~410L estimadas)
| Função / método privado | Linhas est. | Origem em `gpu_renderer.hpp` | Responsabilidade |
|---|---:|---|---|
| `GpuRenderer::end()` | ~32 | L387–L1277 | Orquestrador puro: valida `open_`/`dev_`, chama etapas em ordem fixa e atualiza `drawCount_` |
| `sortDrawsByMesh()` | ~25 | L393–L408 | Ordena `sortKeys_`/`sortOrder_`, atualiza `MirrorDraw::drawIndex` e aplica permutação in-place |
| `setupEndCameraAndMotion()` | ~40 | L409–L430 | Calcula `view`/`proj`/`vp`/`cameraFrustum`, decide `mvOn_`, notifica `em_->setMotionTracking` |
| `buildFrustumQueues()` | ~65 | L431–L520 | Culling paralelo de frustum e classificação em filas opaca/transparente/mirror |
| `renderShadowStages()` | ~70 | L521–L697 | Cascatas direcionais e sombras Point/Spot (`gpuZone("shadow")`) |
| `prepareMainFrameAndCull()` | ~55 | L698–L731 | Upload `frameCb`, culling EM (frustum + tamanho + LOD + Hi-Z) |
| `renderPrepassAndAo()` | ~65 | L732–L810 | Prepass de profundidade, `sunvis`, SSAO/GTAO e vetores de movimento |
| `planDeferredAndOpaqueQueues()` | ~55 | L811–L908 | Split `deferOk`/`defFwdQueue_`, `planQueuedBatches` e empacotamento paralelo do SSBO |

#### B. `engine/render/src/gpu_renderer_end_passes.cpp` (~480L estimadas)
| Função / método privado | Linhas est. | Origem em `gpu_renderer.hpp` | Responsabilidade |
|---|---:|---|---|
| `runEndCullAndMirror()` | ~35 | L909–L920 | Compute culling + `renderMirrorPass` |
| `renderOpaqueDeferredPass()` | ~75 | L921–L1020 | Passe opaco deferred/G-buffer + lighting pass |
| `renderOpaqueForwardPass()` | ~75 | L1021–L1110 | Passe opaco Forward+ / `defFwdQueue_` e fechamento de `opaqueZone` |
| `renderSkyAndTransparent()` | ~65 | L1111–L1200 | Skybox + fila transparente ordenada |
| `renderSssAndPostEffects()` | ~65 | L1201–L1230 | SSS, passes auxiliares (`p.zone`), partículas |
| `renderVolumetricAndBloom()` | ~50 | L1231–L1250 | Volumétrico + bloom |
| `renderUpscaleAndFinalPost()` | ~60 | L1251–L1277 | FSR 1 / FSR 4, FXAA, PostFX, `releaseImports()` |

*(Nota: se algum sub-bloco passar de 75L na implementação real, fatiar em helper estático interno no mesmo `.cpp` com `<= 55L`.)*

### 12.3 Arquivos alterados e projeção de linhas

| Arquivo | Mudança | Linhas antes → depois |
|---|---|---:|
| `engine/render/include/tool/render/gpu_renderer.hpp` | Corpo de `end()` substituído por `void end();` + declarações dos helpers privados | **2.001L → ~1.125L** (`-876L`, **`-43,8%`**) |
| `engine/render/src/gpu_renderer_end.cpp` | Novo (orquestração, câmera, culling, sombras, prepass/AO) | 0 → ~410L |
| `engine/render/src/gpu_renderer_end_passes.cpp` | Novo (mirror, opaco, sky, transparent, SSS, volumétrico, bloom, FSR, FXAA, PostFX) | 0 → ~480L |
| `engine/CMakeLists.txt` | Adicionar os 2 `.cpp` em `tool_render_passes` | +2 linhas |
| `tests/test_gpu_renderer_end_order.cpp` | Novo teste unitário sem GPU (contrato de ordem/estado) | 0 → ~110L |
| `tests/CMakeLists.txt` | Registrar `test_gpu_renderer_end_order.cpp` no `tool_tests` | +1 linha |

- **Lei 13 (`<= 1.200L`):** `gpu_renderer.hpp` cai para **~1.125L** (folga de ~75L abaixo do teto de 1.200L e dentro da meta `<= 1.150L`).
- **Lei 34 (`<= 80L`):** todas as funções novas e `end()` ficam `<= 75L`.
- **Assinaturas públicas:** **ZERO** alteração (mantém `void end();` e todo o restante da API intacto).
- **Membros de dados:** zero campos adicionados/removidos em `GpuRenderer` (contexto transitório vive na stack em `FrameEndCtx`).

### 12.4 Novo teste unitário sem GPU (contrato de orquestração)

- **Arquivo:** `tests/test_gpu_renderer_end_order.cpp` (registrado em `tool_tests`, sem janela e sem GPU).
- **Escopo:** mock mínimo de `rhi::IDevice` registrando eventos de pipeline/zone/update/release e testando:
  1. `end()` sem `begin()` (`!open_`) é no-op seguro (zero chamadas ao `IDevice`).
  2. Ordenação `sortDrawsByMesh` preserva ordem estável para mesma chave e atualiza `MirrorDraw::drawIndex` corretamente após permutação.
  3. Ordem determinística das etapas/zonas de frame (`shadow` → `upload` → `cull` → `prepass` → `opaque` → `transparent` → `bloom` → `fxaa` → `Post-processing`) e `releaseImports()` sempre executado ao final.
  4. `drawCount_` igual à soma exata de `opaquePlan_.batches.size() + emDraws_ + (useDeferred ? defFwdPlan_.batches.size() : 0)`.

### 12.5 Dependência obrigatória (Passo 1) e critérios de aceite

1. **Gate pré/pós-execução:** rodar `pass_snapshot_test.exe` **antes e depois** da extração nas **3 APIs (D3D12, Vulkan e OpenGL)** — saída visual e hashes de passes devem ser idênticos (zero regressão).
2. **`python tools/leis/check_laws.py`:** `pioras: 0` e **`gpu_renderer.hpp` removido da lista da Lei 13** (cai de `13: 5` para `13: 4` no projeto).
3. **`python tools/leis/function_lines.py engine/render`:** nenhuma função nova `> 80L`.
4. **Testes:** `tool_tests` (incluindo `test_gpu_renderer_end_order.cpp`), `gpu_test` e `gpu_window_smoke` verdes nas 3 APIs.


