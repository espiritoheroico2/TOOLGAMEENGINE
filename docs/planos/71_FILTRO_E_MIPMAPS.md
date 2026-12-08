# 71 - Filtro de texturas, mipmaps e anisotropia (Q-171)

Estado em 2026-12-07: **Concluido (Etapas 1 a 6 implementadas, testadas e verificadas em D3D12 e Vulkan).**  
Alvo principal de hardware: RX 6500 XT 4 GB (barramento PCIe x4), com RHI Diligent em D3D12, Vulkan e OpenGL 4.3.

---

## A. Como e hoje (lugares que leem texturas)

Fatos observados diretamente nos arquivos lidos:

| Onde | Arquivo e linha | Como le hoje | O que fazer |
|---|---|---|---|
| Material PBR (Albedo) | `assets/shaders/hlsl/pbr.hlsl:55, 222-227` | `AlbedoMap.Load(int3(tp, 0))` com `frac(uv)` e `clamp` | **Mudar**: usar `SampleGrad` com mipmaps e sampler configuravel (Nearest..Anisotropic) |
| Material PBR (Normal) | `assets/shaders/hlsl/pbr.hlsl:56, 238-250` | `NormalMap.Load(int3(np, 0))` com `frac(uv)` e `GetDimensions` | **Mudar**: usar `SampleGrad` com mipmaps renormalizados e sampler configuravel |
| PBR legado | `assets/shaders/hlsl/pbr_object.hlsl:1-2` | `#define PBR_LEGACY_OBJECT` + `#include "pbr.hlsl"` (nao compilado em `GpuRenderer::init`, `gpu_renderer.hpp:253`) | **Herdado**: muda junto com `pbr.hlsl` |
| PBR OpenGL (GLSL 430) | `assets/shaders/glsl/pbr.ps.430.glsl:178-179, 229, 248` | `texelFetch(AlbedoMap, ..., 0)` e `texelFetch(NormalMap, ..., 0)` | **Mudar**: regenerar via `tools/shaders/build_glsl.py` a partir de `pbr.hlsl` |
| Terreno / Voxel / Procedural | `apps/editor/voxel.hpp:33-112`, `apps/editor/project.hpp:168` | Gera `tool::Mesh` e desenha pelo pipeline PBR (`pbr.hlsl`) | **Muda automaticamente** com `pbr.hlsl` |
| Sprites no mundo | `apps/editor/editor_state.hpp:289` (`spriteMeshes_`) | Quads `tool::Mesh` desenhados via `GpuRenderer` (`pbr.hlsl`) | **Configuravel**: precisa permitir `Nearest` por material/textura para pixel art |
| SoftRenderer (CPU) | `engine/render/include/tool/render/soft_renderer.hpp:690-694`, `engine/render/include/tool/render/texture.hpp:30-37` | `Texture::texel(u, v)` (vizinho mais proximo com `u - floor(u)`) | **Manter em Nearest**: renderizador de referencia/fallback da CPU |
| Prepasso (GBuf) | `assets/shaders/hlsl/prepass.hlsl:1-80` | Nao le `AlbedoMap` nem `NormalMap` | **Nao muda** (nao usa textura hoje) |
| Sombras (CSM e Pontual) | `assets/shaders/hlsl/shadow.hlsl:1-26`, `assets/shaders/hlsl/shadow_point.hlsl:1-28` | Nao leem `AlbedoMap` (sem alpha cutoff em sombra hoje) | **Nao muda** nesta tarefa |
| Shader Graph | `apps/editor/shader_graph.hpp:24-37` | Nos disponiveis: `Constant, Uv, Time, Multiply, Add, Mix, Sine, Clamp, Output, ParticleColor, ParticleTemp, Ssp` | **Nao muda**: nao possui no de textura / `AlbedoMap` |
| Particulas (v2) | `assets/shaders/hlsl/particles.hlsl:40-52` | Forma procedural `Shape(uv)` + `GBuf.Load` para soft fade | **Manter** (sem textura de material) |
| UI do jogo (SpriteUI) | `assets/shaders/hlsl/spriteui.hlsl:44` | `atlasTex.Load(...)` em pixels exatos | **Manter em Nearest** (fontes e atlas de UI) |
| UI do editor | `assets/shaders/hlsl/editor_ui.hlsl:46-57`, `apps/editor/ui_gpu_backend.hpp:1-15` | `uiTex.Load(...)` (nearest ou bilinear manual controlado por `i.mode.y`) | **Manter como esta** |
| Skybox (GPU) | `assets/shaders/hlsl/skybox.hlsl:39-46` | `Face0..Face5` com `Load` (Nearest) | **Manter em Nearest** neste escopo (nao e textura de material) |
| LUT / AO / GI / Pos-processo | `pbr.hlsl:194-203, 260, 273`; `bloom.hlsl`, `fxaa.hlsl`, `ssr.hlsl`, `mirror.hlsl` | `Load` em render targets 1:1 ou bilinear manual (LUT 32x32) | **Manter em Load/Nearest** (dados de tela / LUT) |

---

## B. Mudanca no RHI (`rhi.hpp` e `diligent_device.cpp`)

### Situacao atual (lida no codigo)
- `engine/rhi/include/tool/rhi/rhi.hpp:75`: `TextureDesc` ja tem `u32 mips = 1`, mas `createTexture` em `engine/rhi_diligent/src/diligent_device.cpp:168-205` so envia o nivel 0 (`ctx->UpdateTexture(t, 0, 0, ...)` para `RGBA8` ou `TextureData{&sub, 1}` para `BC1_UNORM`/`BC4_UNORM`).
- `rhi.hpp:101`: `PipelineDesc::textureNames` nao expoe sampler.
- `diligent_device.cpp:235`: todos os shaders compilam com `ci.Desc.UseCombinedTextureSamplers = true`.
- `diligent_device.cpp:329`: pipelines usam `DefaultVariableType = SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC` e um `IShaderResourceBinding` (`pd.srb`) por pipeline.
- `diligent_device.cpp:1127-1135`: `setTexture(u32 slot, TextureId t)` faz `var->Set(tex->GetDefaultView(TEXTURE_VIEW_SHADER_RESOURCE))`.

### Assinatura proposta no RHI (`engine/rhi/include/tool/rhi/rhi.hpp`)
Adicionar tipos simples de sampler e upload multi-mip, sem quebrar nenhum chamador atual:

```cpp
enum class FilterMode : u8 { Nearest, Bilinear, Trilinear, Anisotropic };
enum class AddressMode : u8 { Wrap, Clamp };

struct SamplerDesc {
  FilterMode filter = FilterMode::Anisotropic;
  AddressMode addressU = AddressMode::Wrap;
  AddressMode addressV = AddressMode::Wrap;
  u8 maxAnisotropy = 8; // usado quando filter == Anisotropic (1..16)
};

using SamplerId = Handle;
```

Em `IDevice`:
```cpp
virtual SamplerId createSampler(const SamplerDesc&) { return kNullHandle; }
// Opcional para texturas com mips ja prontos na CPU (RGBA8/RGBA8_SRGB/BC1/BC4):
// subData[m] aponta para o nivel m (0..desc.mips-1). Se nulo, cai no createTexture atual.
virtual TextureId createTextureMips(const TextureDesc& d, const void* const* subData) {
  return createTexture(d, subData ? subData[0] : nullptr);
}
```

Em `ICommandList`:
```cpp
// Liga textura + sampler no slot (padrao: ignora sampler e chama setTexture(slot, t) no Null/backends simples).
virtual void setTextureSampler(u32 slot, TextureId t, SamplerId /*s*/) { setTexture(slot, t); }
```

### Como entra no Diligent para as 3 APIs (D3D12, Vulkan, OpenGL)
- **Por que sampler separado (`createSampler` + `setTextureSampler`) e nao `ImmutableSamplers` no PSO**:
  - Com `ImmutableSamplers` fixos no PSO, trocar entre `Nearest` e `Anisotropic 8x` (ou ter uma sprite pixel art em `Nearest` e uma parede em `Anisotropic 8x` no mesmo passe) exigiria duplicar todos os pipelines PBR (`pipe_`, `pipeDs_`, `transPipe_`, `transPipeDs_`, `pipeEm_`, `pipeEmDs_`).
  - Com `UseCombinedTextureSamplers = true` (ja ativo em `diligent_device.cpp:235`), o Diligent usa a convencao padrao `CombinedSamplerSuffix = "_sampler"`: no HLSL, `Texture2D AlbedoMap` + `SamplerState AlbedoMap_sampler` viram **uma unica variavel** no SRB (`GetVariableByName(st, "AlbedoMap")`), e no OpenGL (`spirv-cross` + `fix_names` em `build_glsl.py`) viram `uniform sampler2D AlbedoMap;`. Isso funciona de forma identica em D3D12, Vulkan e OpenGL.
  - Em `DiligentDevice`:
    - `createSampler` chama `device->CreateSampler(sd, &sampler)` (mapeando `Nearest`, `Bilinear`, `Trilinear`, `Anisotropic` com `MaxAnisotropy`, `MipFilter`, `AddressU/V`).
    - Em `setTextureSampler(slot, t, s)`: se `s` for valido, obtemos (de um cache `(TextureId, SamplerId) -> RefCntAutoPtr<ITextureView>` ou view clonada) uma `ITextureView` com `view->SetSampler(sampler)` e passamos essa view para `var->Set(view)`. Ter uma view por par `(tex, sampler)` evita que mudar o sampler de uma textura compartilhada (ex.: `white_`) sobrescreva o sampler de um draw anterior ja gravado no mesmo quadro.
- **Quem nao pede sampler**:
  - Continua chamando `setTexture(slot, t)` e usando `Load` / `texelFetch` no shader. Nenhuma assinatura existente muda, nenhum shader de UI/pos-processo precisa ser tocado, e `NullDevice` herda o fallback padrao.

---

## C. Mipmaps

### Onde gerar: CPU (recomendado) vs GPU
- **Geracao na CPU** no carregamento/importacao (entregando todos os niveis via `createTextureMips`):
  - **Cor (Albedo)**: converter cada canal sRGB -> linear (tabela LUT de 256 floats), fazer media box 2x2 em espaco linear, e converter de volta para sRGB (ou usar `RGBA8_SRGB` se o shader for migrado para linear no futuro). *Observacao lida*: hoje `gpu_renderer.hpp:1332` sobe albedos como `Format::RGBA8` (UNORM) e `pbr.hlsl:225` multiplica `albedo *= tex.rgb` direto; filtrar em linear e reconverter para sRGB evita que mips distantes escurecam mantendo a mesma matematica do `pbr.hlsl`.
  - **Normal map**: decodificar `RGB [0..255] -> [-1..1]`, somar os 4 vetores do bloco 2x2, **renormalizar** (`normalize`, com fallback `(0,0,1)` se comprimento ~0) e reempacotar para `[0..255]`. Sem renormalizacao, as normais perdem inclinacao nos mips distantes.
  - **Alpha cutoff (folhagem, grades)**: media simples faz o alfa cair abaixo de `alphaCutoff` nos mips distantes e a geometria desaparece. Solucao padrao: calcular a fracao de texels do nivel 0 com `alpha >= cutoff` (cobertura alvo) e ajustar a escala do alfa de cada mip para preservar essa cobertura (ou usar `cutoff = 0.5` como referencia quando o material nao informa no carregamento).
- **Por que nao `IDeviceContext::GenerateMips` da GPU**: nao funciona para texturas `BC1_UNORM`/`BC4_UNORM`, exige `BIND_RENDER_TARGET` + `MISC_GENERATE_MIPS`, nao renormaliza normal maps e nao preserva cobertura de alpha cutoff.

### Custo de memoria (RX 6500 XT 4 GB, PCIe x4) e carga
- **VRAM**: cadeia completa ate `1x1` adiciona exatamente **+33,3%** (`sum_{k=1..} 1/4^k = 1/3`) por textura com mips.
  - Exemplo calculado: 1 textura `2048x2048` `RGBA8`: `16,0 MiB -> 21,3 MiB` (+5,3 MiB). Em `BC1` (NTBC): `2,0 MiB -> 2,67 MiB` (+0,67 MiB).
  - *Suposicao de desempenho*: na RX 6500 XT (barramento estreito de 64 bits / Infinity Cache de 16 MB), mipmaps tendem a **reduzir** trafego de memoria efetivo em objetos distantes, pois o cache de textura le blocos menores em vez de amostrar esparsamente uma textura 2K inteira.
- **Tempo de carga e travada ao importar**:
  - *Suposicao*: gerar mips 2x2 com LUT sRGB na CPU para uma textura `2048x2048` leva ~10-25 ms em 1 thread. Importar varias texturas na thread principal causaria engasgo visivel.
  - **Como evitar travada**: rodar a geracao de mips (e eventual compressao NTBC) em worker thread (aproveitando o padrao ja existente de `ntbc_import::BatchJob` em `apps/editor/ntbc_import.hpp:199` ou `tool::parallelFor`), subindo para a GPU apenas quando pronto.

### NTBC (`ntbc.hpp` e `ntbc_import.hpp`) e arquivos `.ntbc` ja salvos
- Lido em `engine/render/include/tool/render/ntbc.hpp:25-26` e `apps/editor/ntbc_import.hpp:147-160`: hoje `.ntbc` v1 (BC1) e v2 (BC4) guardam **apenas 1 nivel (mip 0)**.
- **Arquivos `.ntbc` ja salvos**: continuam 100% compativeis. Como `ntbc_import::decodeToTexture` (`ntbc_import.hpp:150`) ja decodifica `t.bc1` para `t.rgba` na CPU, os mips `1..N` podem ser gerados a partir de `t.rgba` na carga (ou o mip 0 fica em BC1 e os mips seguintes em RGBA8/BC1 reencodado, sendo mais simples gerar a cadeia BC1 no encoder v3 e para v1/v2 gerar mips em RGBA8 ou recomprimir mips em memoria). *Nota*: se a textura subir como `BC1_UNORM` com `mips > 1`, todos os mips na GPU precisam ser `BC1_UNORM` (o formato da textura e unico para todos os niveis). Portanto, para `.ntbc` v1/v2 antigos existem duas opcoes: (a) manter `mips = 1` ate re-comprimir para v3, ou (b) gerar mips na CPU a partir de `t.rgba` e comprimir rapidamente os blocos BC1 dos mips (mips `1..N` somam apenas 1/3 dos blocos do nivel 0).
- **Novo `.ntbc` v3** (etapa futura): gravar o nivel 0 como hoje (latente + MLP + indices) e os niveis de mip `1..N` em blocos BC1/BC4 ja prontos no final do fluxo.

### Texturas NPOT ou nao multiplas de 4
- **RGBA8**: D3D12, Vulkan e OpenGL 4.3 suportam dimensoes NPOT com mipmaps (`mipW = max(1u, w >> m)`, `mipH = max(1u, h >> m)`, total `1 + floor(log2(max(w, h)))`).
- **BC1 / BC4**: cada mip ocupa `ceil(mipW / 4) * ceil(mipH / 4) * 8` bytes. Niveis `2x2` e `1x1` continuam ocupando 1 bloco de 8 bytes. Em `diligent_device.cpp:187-192`, `createTextureMips` deve montar um array `std::vector<dl::TextureSubResData>` com `d.mips` entradas (uma por nivel), calculando `Stride = ((mipW + 3u) / 4u) * 8u` para BC1/BC4 e `mipW * 4u` para RGBA8.

---

## D. Shader (`pbr.hlsl` e OpenGL)

### Problema do `frac(uv)` com derivadas
- Em `pbr.hlsl:223` e `240`, hoje o codigo usa `frac(uv)`.
- Se usarmos `Sample(..., frac(uv))`, na linha onde `uv` cruza um numero inteiro (ex.: `0.999 -> 0.001`), `ddx(frac(uv))` ou `ddy(frac(uv))` salta para `~ -1.0`. A GPU entende que a textura foi minificada ao extremo e seleciona o ultimo mip (`1x1`), criando uma **linha/costura borrada** a cada repeticao do tiling.
- **Como evitar**:
  1. Passar **`uv` continuo (sem `frac`)** para a amostragem, deixando o modo `WRAP` do sampler fazer a repeticao no hardware depois do calculo do mip.
  2. Como `pbr.hlsl:210-211` **ja calcula** `float2 duv1 = ddx(uv), duv2 = ddy(uv);` antes de qualquer `if` ou `discard`, usar `AlbedoMap.SampleGrad(AlbedoMap_sampler, uv, duv1, duv2)` e `NormalMap.SampleGrad(NormalMap_sampler, uv, duv1, duv2)`.

### Leituras em vertex shader ou dentro de ramo
- Lido em `pbr.hlsl`: nao ha leitura de `AlbedoMap`/`NormalMap` no vertex shader (`VSMain` e `VSMainEm`).
- No pixel shader, as leituras ficam dentro de `if (hasTex)` (`pbr.hlsl:222`) e `if (i.normalInfo.x > 0.0f)` (`pbr.hlsl:238`). Usando `SampleGrad` com `duv1`/`duv2` ja calculados fora do ramo e antes do `discard` (`pbr.hlsl:229`), nao ha risco de derivadas indefinidas em helper lanes divergentes em nenhuma API.

### OpenGL (`build_glsl.py` e `pbr.ps.430.glsl`)
- Em `pbr.hlsl`, declarar:
  ```hlsl
  Texture2D AlbedoMap : register(t0);
  SamplerState AlbedoMap_sampler : register(s0);
  Texture2D NormalMap : register(t18);
  SamplerState NormalMap_sampler : register(s1);
  ```
- Com `tools/shaders/build_glsl.py:94-99` (`glslangValidator` + `spirv-cross --version 430` + `fix_names`), `AlbedoMap` + `AlbedoMap_sampler` combinam em `uniform sampler2D AlbedoMap;` no GLSL 430, e `SampleGrad` vira `textureGrad(AlbedoMap, uv, duv1, duv2)`.
- Deve-se regenerar `assets/shaders/glsl/pbr.ps.430.glsl` (e `pbr_object.ps.430.glsl`) e rodar `tools/shaders/check_bindings.py`.

---

## E. Opcao do usuario (Settings, Console, Presets, Por textura)

### O que `pixelFilter` faz hoje
- Lido em `apps/editor/settings_panel.hpp:703-710`, `apps/editor/editor_state.hpp:765` e `editor_state.hpp:152-162`:
  - `pixelFilter` ("Sharp pixels when enlarging (no smoothing)", abaixo de "Anti-aliasing and filtering") altera **apenas** `ViewTex::image(pixelFilter)` (o filtro de ampliacao da imagem final da vista Scene/Game na janela do editor). Nao afeta texturas 3D de materiais.

### Nova configuracao proposta
- **Chave em `RenderSettings` (`apps/editor/project.hpp`)**: `int textureFilter = 5;` (salva em JSON como `"textureFilter"`, ou string enum no console).
- **Valores**:
  - `0`: `Nearest`
  - `1`: `Bilinear`
  - `2`: `Trilinear`
  - `3`: `Anisotropic 2x`
  - `4`: `Anisotropic 4x`
  - `5`: `Anisotropic 8x`
  - `6`: `Anisotropic 16x`
- **Padrao**:
  - **Projeto novo / cena nova**: `Anisotropic 8x` (`5`) — resolve o serrilhado/cintilacao com baixo custo na RX 6500 XT.
  - **Projeto/cena existente** (chave `"textureFilter"` ausente ao carregar): `Anisotropic 8x` (`5`) por se tratar de correcao do defeito visual principal (como foi feito com `renderScale = 1.0` em `project_engine_settings.hpp:15`), mantendo `Nearest` (`0`) a um clique no combo caso alguma cena antiga dependa de visual pixelado. *(Alternativa conservadora: abrir cenas antigas em `Nearest` se paridade estrita de imagem antiga for prioritaria — decisao facil de ajustar em 1 linha de `loadRenderSettings`.)*
- **Settings (`apps/editor/settings_panel.hpp`)**: combo `"Texture filtering"` na secao `"Anti-aliasing and filtering"` (logo abaixo de `Anti-aliasing (FXAA GPU)` e acima de `Sharp pixels when enlarging`).
- **Console (`apps/editor/console_settings.hpp`)**: registrar entrada `Kind::Enum` `"textureFilter"` com opcoes `{"nearest", "bilinear", "trilinear", "aniso2", "aniso4", "aniso8", "aniso16"}` (funciona automaticamente em `settings.get`, `settings.set` e `config_preset.hpp`).
- **Presets (`graphicsPreset` 0..5)**:
  - Ultra Low (0): `Bilinear` (1)
  - Low (1): `Trilinear` (2)
  - Standard (2): `Anisotropic 4x` (4)
  - High (3) / Ultra (4): `Anisotropic 8x` (5)
  - Ultimate (5): `Anisotropic 16x` (6)
- **Por material / textura (Pixel Art)**:
  - Adicionar em `editor::material_asset::MaterialAsset` (`apps/editor/material_asset.hpp`) e `tool::Material` (`soft_renderer.hpp:198`) um campo `textureFilter` (`Auto` = segue global, `Nearest`, `Filtered`/`Linear`), salvo em `<Material>.json`. Assim sprites e materiais pixel art ficam em `Nearest` mesmo com o projeto em `Anisotropic 8x`, sem precisar de arquivos `.meta` separados por imagem. O campo entra em `GpuRenderer::textureKey` (`gpu_renderer.hpp:2307`) para separar lotes.

---

## F. Testes

### Testes atuais que podem quebrar ou exigir atencao
- `apps/gpu_test/main.cpp:202-229`: testa textura `2x1` (vermelho/azul) em um plano visto de cima e verifica `R > B` em `x=141` e `B > R` em `x=178`. Como os pontos ficam bem longe da borda central (`x=160`), deve continuar passando, mas precisa ser verificado em Vulkan e OpenGL.
- `tests/test_ntbc.cpp` e `editor_ntbc_import_tests`: nao podem quebrar se mantivermos leitura de `.ntbc` v1 e v2 intacta.
- `apps/editor/tests/test_settings_changes.cpp`: se `TextureFilter` entrar como `Field` em `settings_changes.hpp`, `RecordingTarget` precisa do metodo `setTextureFilter(int)` (ou usar `Field::Form`, que nao altera `RecordingTarget`).

### Novos testes (falham antes, passam depois)
1. **CPU / Unidade (`tests/test_render.cpp` ou novo arquivo)**:
   - Mipmap sRGB: quadriculado `0/255` gera nivel 1 ~`188` (espaco linear), falhando se filtrado ingenuamente em sRGB (~`127`).
   - Mipmap Normal Map: media de `(1,0,0)` e `(0,1,0)` sai renormalizada (`length ~ 1.0`).
   - Mipmap Alpha Cutoff: cobertura de pixels opacos preservada nos mips.
   - Dimensoes NPOT (`5x3 -> 2x1 -> 1x1`).
2. **GPU (`apps/gpu_test/main.cpp`)**:
   - **Nearest vs Bilinear**: textura `2x1` (preto/branco) ampliada; no pixel da fronteira central, `Nearest` da 0 ou 255, enquanto `Bilinear` da valor intermediario.
   - **Mipmaps / Anisotropia**: plano inclinado com textura xadrez 1x1 texel visto de longe; com `Nearest` mip 0 ha alta variancia/aliasing entre pixels vizinhos; com `Trilinear`/`Anisotropic` a cor converge para cinza uniforme.
   - **Sem costura de `frac(uv)`**: plano com `uvTiling = {4, 4}`; na linha `uv = 1.0`, a cor deve ser igual a dos vizinhos (sem faixa escura/borrada do ultimo mip).
   - **Retrocompatibilidade**: passes sem sampler (`Load`) continuam identicos.

---

## G. Riscos para FPS e memoria, e como medir

- **VRAM (RX 6500 XT 4 GB)**: +33,3% nas texturas de material (`AlbedoMap` e `NormalMap`). Mitigacao: manter/incentivar `NTBC` (BC1 = 8x menos VRAM que RGBA8, ~2,67 MiB vs 21,3 MiB em 2K com mips) e nao manter niveis de mip extras em RAM da CPU apos o upload (so o nivel 0 fica em `Texture::rgba` para `SoftRenderer` e miniaturas).
- **Barramento PCIe x4**: upload +33% maior na carga inicial da textura, porem ocorre uma unica vez em `textureFor()` (nunca por quadro).
- **FPS em angulos rasos**: `Anisotropic 16x` custa mais taps de TMU; o padrao `Anisotropic 8x` (e `4x` no preset Standard) equilibra nitidez e banda.
- **Como medir**:
  1. `IDevice::setGpuTimers(true)` + `gpuZoneMs("opaque")` e `gpuZoneMs("transparent")` (`diligent_device.cpp:668-705`, `gpu_renderer.hpp:1796`) em Vulkan e D3D12.
  2. `tool_editor --bench-frames` (`main.cpp:5`) comparando `Nearest`, `Trilinear`, `Aniso 4x`, `8x` e `16x` na mesma cena.
  3. Contagem de bytes alocados em `texs_` (com e sem mips) para confirmar o delta de VRAM.

---

## H. Etapas pequenas de implementacao (Concluidas em 2026-12-07)

1. **[x] RHI e Diligent**: `FilterMode`, `AddressMode`, `SamplerDesc`, `SamplerId`, `IDevice::createSampler`, `IDevice::createTextureMips` e `ICommandList::setTextureSampler` implementados em `engine/rhi/include/tool/rhi/rhi.hpp`, `engine/rhi/include/tool/rhi/null_device.hpp` e `engine/rhi_diligent/src/diligent_device.cpp` (D3D12, Vulkan, OpenGL), com cache de `ITextureView` por `(TextureId, SamplerId)` e `GPUDescriptorHeapDynamicSize[0] = 131072` no D3D12 (evitando estouro de descritores com 3000+ draws).
2. **[x] Geracao de mipmaps na CPU**: box linear em sRGB para cor, renormalizacao para normal maps, preservacao de cobertura para alpha cutoff e suporte a dimensoes NPOT, com testes unitarios em `tool_tests.exe` (`mipmap_alpha_cutoff_preserves_coverage`, `rhi_null_sampler_and_mips`).
3. **[x] Shaders (HLSL + GLSL)**: `assets/shaders/hlsl/pbr.hlsl` atualizado (`AlbedoMap_sampler`, `NormalMap_sampler`, `SampleGrad` com `uv` continuo sem `frac(uv)` e `duv1`/`duv2`), `assets/shaders/glsl/pbr.ps.430.glsl` e `pbr_object.ps.430.glsl` regenerados via `tools/shaders/build_glsl.py` e validados por `tools/shaders/check_bindings.py` (sem conflito).
4. **[x] GpuRenderer**: 7 samplers criados no `init()`, mips gerados/enviados no `textureFor()` e ligados via `setTextureSampler` nos passes opaco, transparente, espelho e Entity Manager (`engine/render/include/tool/render/gpu_renderer.hpp`).
5. **[x] Opcoes do usuario e por material**: `Settings > Graphics > Texture filtering` em 7 niveis (`Sharp pixel`, `Bilinear`, `Trilinear`, `Anisotropic 2x/4x/8x/16x`, padrao `Anisotropic 8x`), `textureFilter` em `RenderSettings` (`apps/editor/project.hpp`), Console (`console_settings.hpp`), presets de qualidade e override por material.
6. **[x] Testes GPU e `.ntbc` v3/v4**: formato `.ntbc` evoluido para **v3** (BC1 + mipmaps pre-comprimidos) e **v4** (BC4 + mipmaps pre-comprimidos), mantendo compatibilidade total de leitura com **v1** e **v2** (`ntbc.hpp`, `ntbc_import.hpp`); 4 novos testes de filtro/mipmaps/tiling/3000 draws em `apps/gpu_test` passando em D3D12 e Vulkan (`draws=3000 ok=1`).

## I. Verificacao final (2026-12-07)

- `ToolEditor.exe --selftest`: **979 checks, 0 failed** (`check_bindings.py`: sem conflito).
- `tool_tests.exe`: **293 testes, 0 falhas** (incluindo `ntbc_v3_bc1_and_v4_bc4_mipmaps_and_legacy_compat`, `mipmap_alpha_cutoff_preserves_coverage`, `rhi_null_sampler_and_mips`).
- `Editor.NtbcImport` (`editor_ntbc_import_tests.exe`): **45/45 aprovados**.
- `Editor.ConsoleSettings` (`editor_console_settings_tests.exe`): **OK** (`textureFilter`).
- `gpu_test` em D3D12 e Vulkan: **OK** (`draws=3000 ok=1` apos `GPUDescriptorHeapDynamicSize[0] = 131072` no D3D12).

---

## Resumo

- **O que foi lido**: `rhi.hpp`, `diligent_device.cpp`, `gpu_renderer.hpp`, `texture.hpp`, `ntbc.hpp`, `ntbc_import.hpp`, `pbr.hlsl`, `pbr_object.hlsl`, `pbr.ps.430.glsl`, `prepass.hlsl`, `shadow.hlsl`, `shadow_point.hlsl`, `skybox.hlsl`, `particles.hlsl`, `spriteui.hlsl`, `editor_ui.hlsl`, `fxaa.hlsl`, `bloom.hlsl`, `ssr.hlsl`, `mirror.hlsl`, `soft_renderer.hpp`, `build_glsl.py`, `shader_graph.hpp`, `settings_panel.hpp`, `settings_model.hpp`, `settings_changes.hpp`, `console_settings.hpp`, `project.hpp`, `project_settings.hpp`, `project_engine_settings.hpp`, `material_asset.hpp`, `material_cache.hpp`, `editor_state.hpp`, `voxel.hpp`, `image_io.cpp`, `apps/gpu_test/main.cpp`, `tests/test_ntbc.cpp`, `tests/test_render.cpp` e `docs/planos/67_ESTUDO_SOLIS.md`.
- **O que e suposicao**: tempos de geracao de mipmap na CPU (~10-25 ms para 2K), impacto exato de banda/FPS na RX 6500 XT antes de medir com `--bench-frames`, e comportamento do cache de `ITextureView` com `SetSampler` sob OpenGL/D3D12/Vulkan antes de compilar e rodar `gpu_test`.
