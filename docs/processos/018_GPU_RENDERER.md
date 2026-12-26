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

