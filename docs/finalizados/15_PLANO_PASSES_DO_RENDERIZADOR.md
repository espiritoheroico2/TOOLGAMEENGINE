# 15 — Passes fora do `gpu_renderer.hpp` (passos 4, 5 e parte do 6 do plano 03)

> **Arquivado em 23/12/2026, com aceite do usuário.** Texto histórico, não é fila de trabalho. O que ainda vale está no [plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md).

> Planejado em 23/12/2026 por Claude (Opus, esforço alto), só por leitura do código. **Estado:** integrado em 23/12. `gpu_renderer.hpp` foi de 6.132 para 5.574 linhas. `pass_snapshot_test` contra a referência tirada antes: diferença máxima 0 em Vulkan (20 imagens), D3D12 (20) e OpenGL (17; 3 não existem ali). **Tempo no Bistro (duas medições de 300 quadros):** Vulkan 4,55 a 4,70 ms antes e 4,47 a 4,54 ms depois; D3D12 4,01 a 4,05 ms e 4,02 a 4,05 ms. Sem diferença além da variação; o ganho deste passo é de organização, não de velocidade. **Falta:** o teste não cobre GI/DDGI, ray tracing, FSR 4, vetores de movimento, espelho, céu, modo diferido, recarga de shader nem mudança de tamanho. O bug 1 da seção 6 foi conferido no código pelo coordenador.

**Meta:** tirar FXAA, pós, volumétrico, SSR, SSS, SSAO/GTAO, partículas e emissão do `gpu_renderer.hpp`, um passe por classe, com a cauda do quadro declarada no `RenderGraph`.
**Arquitetura:** cada passe é dono de shaders, pipelines, cbuffers e alvos próprios; o renderer só decide ligar/desligar e passa imagens. Uma "onda 0" do coordenador cria os 3 arquivos compartilhados. Depois, 5 agentes trabalham em paralelo só com arquivos novos.
**Aceite:** `pass_snapshot_test` contra referência tirada ANTES, nas três APIs (tolerância 1/255).

GR = `engine/render/include/tool/render/gpu_renderer.hpp`. As linhas citadas são do arquivo com 6.132 linhas (23/12/2026).

**Na data do plano, só li código.** Não compilei, não rodei teste e não alterei arquivo. O código deste plano nunca foi compilado.

---
## 1. Mapa real

**Infra comum**
- `fsVs_` ("ssao.vs") é criado em 482-485. É usado por todos os passes de tela cheia, shadowclear (486), skybox, GI e deferred. **Fica no renderer.**
- Triângulo `fsVb_/fsIb_`: 1024-1027. `fullscreenPass`: 4511-4522 (clear 0,0,0,0, sem estatística).
- `cachedTarget`: 5420-5424. `releaseTargetCaches`: 5425-5431. `ensureBuffer`: 5626-5636. `recordDraw`: 3213.
- `acquireEffectTargets`: 3315-3327. Lista de release: 5149-5160.
- `mk` (375-382) carrega `/glsl/<name>.430.glsl` no OpenGL: **`ShaderDesc.name` não pode mudar.**

| Passe | init | parâmetros | execução | lê -> escreve | release / membros |
|---|---|---|---|---|---|
| Emissão | 403-408; recarga 2985, 2988, 3010-3013, 3021, 3029-3031 | - | 2770-2810 | depth_ (só teste), frameCb_ -> glow_ (limpa) | 5151, 5189, 5192 / 5321-5322, 5360, 5370-5371, 6073 |
| Partículas + brilho | 851-880 | luz 1204-1213 | 2898 -> 3993-4067 | gbuf_, depth_, frameCb_ -> partTarget_ e glow_ (**mantêm** o conteúdo) | 5152, 5170 / 5507-5516 |
| Volumétrico | 766-790 | 1253 -> 4902-4964 | 2900 -> 4967-5007 | gbuf_, src, shColor_, pointStrip_, csmCb_, pointCb_ -> volOut_ | 5157, 5171 / 5490-5505 |
| FXAA | 812-829 | - | 2922 -> 4069-4087 | out_ -> alvo próprio | 5153, 5183 / 5517-5522 |
| PostFx | 831-849 | - | 2923-2924 -> 4090-4124 | out_ -> alvo próprio | 5153, 5184 / 5523-5529 |
| SSR | 670-692 | 1239-1250 | 2892 -> 4480-4509 | gbuf_, partTarget_ -> meia -> ssr_ | 5149 / 5453-5464 |
| SSAO | 482-496, 1028, checagem fatal em 1046 | 1266-1270 | 2426-2449 | gbuf_ -> aoRaw_ -> ao_ | 5150 |
| GTAO | 499-515, aviso 531 | 1262-1264 | 2425 -> 4525-4538 | gbuf_ -> 2 alvos R8 de meia -> ao_ | 5154, 5173 / 5466-5470 |
| SSS separável | 694-728 | por malha 1753-1758, 3262-3313 | 2877-2881 -> 3338-3395 | depth_, gbuf_, color_ -> máscara -> tmp -> **color_** | 5149, 5189-5191 / 6087-6096 |
| FSR 1 | já é `render::Fsr1Pass` (fsr1.hpp) | 3042-3047 | 2914 | out_ -> alvo próprio | 5118 |
| FSR 4 | dentro do bloco motion 744-752 | jitter 1686-1700 | profundidade 4407-4421, 4445-4478 | mvTex_, mvCb_ | 3052-3065 |

**Quem consome as saídas**
- `glow_`: brilho das partículas e bloom (2906). `ao_`: `aoMap` da cena (2453); o espelho usa branco.
- `particlesDrawn()`: bench_report e pass_snapshot_test. `volumetricActive()`: selftest_light. `gtaoAvailable()`: editor_settings_rows.cpp e selftest_light. `fxaaReady()`: selftest_render. `postFxReady()`: editor_state.hpp e selftest_p1. **Todos esses métodos públicos continuam no GpuRenderer.**

**Tipos privados**
- Emissão usa `Draw`, `GpuMesh` e `renderQueues_`. `InstanceGPU` já é público (instance_batch.hpp).
- SSS usa `GpuMesh` só para vértice, índice e contagem.
- Partículas, volumétrico, FXAA, pós, SSR e AO não usam nenhum tipo privado.

**Variáveis locais do init reutilizadas depois** (é onde a integração quebra se não olhar):
- `fsv` é copiado por SSR (676) e volumétrico (771).
- `ssP` é copiado por GI (517) e DDGI2 (623).
- `hp` (cópia de `sp`, 502) é usado por GI (522-526) e DDGI2 (629, 638).

---
## 2. Decisão

**Entram (9 efeitos, 5 agentes):** FXAA, PostFx, volumétrico, SSR, SSS, SSAO+GTAO, partículas+brilho, emissão.
- SSS entra porque `apps/gpu_test/pass_snapshot_test.cpp` já tem o caso `sss`. Os alvos `sssMask/sssTmp` e os perfis continuam no renderer, para não mudar memória nem a tabela lida pelo pbr.

**Ficam fora**
- **FSR 1:** já está separado; só vira um nó do grafo.
- **FSR 4:** divide shader, cbuffer e jitter com os vetores de movimento e não tem foto no snapshot. Vai com o motion, no passo 7.
- **RT, GI/DDGI, skybox, transparentes:** outro lote.

**Emissão e partículas precisam de um tipo compartilhado extraído antes?** Não.
- Partículas dependem só de `tool::ParticleDraw` e `tool::ParticleQuadGPU`, que já são públicos.
- Emissão precisa de 5 campos por lote (`vertex, index, indexCount, instances, first`). Fica como `EmissionPass::Batch`, sem mexer em `Draw`. Montar o lote (2775-2791) continua no renderer.

**AO e o grafo do quadro:** o AO é separado, declarado e testado agora. O nó dele só entra no grafo do quadro no passo 7, porque quem lê `ao_` (os opacos) ainda não está declarado.

---
## 3. Contratos

### 3.0 Onda 0: só o coordenador, antes de despachar

**a) `engine/render/include/tool/render/render_graph.hpp`**: escrita que mantém o conteúdo.
```cpp
struct GraphPass {
  const char* name = "";
  ImageBit reads = 0;
  ImageBit writes = 0;   // escrita que limpa: o conteudo anterior da imagem se perde
  ImageBit keeps = 0;    // escrita que mistura por cima: precisa do conteudo anterior
};
// compile(), 1o laco:
if ((p.reads & (p.writes | p.keeps)) || (p.writes & p.keeps)) return fail(Error::ReadsItsOutput, k);
if ((p.reads | p.keeps) & ~ready) return fail(Error::ReadsUnwritten, k);
ready |= p.writes;
// 2o laco:
if (!((p.writes | p.keeps) & needed)) continue;
needed = (needed & ~p.writes) | p.reads | p.keeps;     // first/last tambem contam keeps
```
O campo é o último: as inicializações existentes não mudam. Profundidade usada só para teste entra como `reads`.
Testes em `tests/test_render_graph.cpp`:
```cpp
TEST(render_graph_keeps_the_pass_that_wrote_what_is_blended_over) {
  RenderGraph g; g.add({"limpa", 1, 2}); g.add({"mistura", 1, 0, 2}); g.add({"final", 2, 4});
  const auto p = g.compile(1, 4);
  CHECK(p.ok() && p.runs(0) && p.runs(1) && p.runs(2) && p.first[1] == 0 && p.last[1] == 2);
  CHECK(g.compile(1, 0).alive == 0);
}
TEST(render_graph_rejects_blending_over_an_image_nobody_wrote) {
  RenderGraph g; g.add({"mistura", 1, 0, 2});
  CHECK(g.compile(1, 2).error == Error::ReadsUnwritten);
  RenderGraph both; both.add({"le e mistura", 2, 0, 2});
  CHECK(both.compile(2, 2).error == Error::ReadsItsOutput);
}
```

**b) `engine/render/include/tool/render/pass_common.hpp`** (novo, o único auxiliar). Substitui `fullscreenPass`, `cachedTarget`, `ensureBuffer` e as cópias do mesmo desenho em FXAA, pós, volumétrico (3), SSR (2) e SSAO (2).
```cpp
// O que os passes repetem: pipeline e desenho de tela cheia, alvo por tamanho e buffer que cresce.
#pragma once
#include <array>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>
#include "tool/render/render_stats.hpp"
#include "tool/render/size_lru.hpp"
#include "tool/rhi/rhi.hpp"
namespace tool::render {
using MakeShader = std::function<rhi::ShaderId(rhi::ShaderDesc)>;   // o renderer troca HLSL por GLSL no OpenGL
struct FullscreenTriangle { rhi::BufferId vertex, index; };
using TargetLru = SizeLru<rhi::TextureId, 3>;
inline constexpr rhi::Format kGlowFormat = rhi::Format::R11G11B10F;   // glow_: emissao, brilho das particulas e bloom

// layout {{3,0}}, stride 12, depth None, cull None.
inline rhi::PipelineDesc fullscreenPipeline(const char* name, rhi::ShaderId vs, rhi::ShaderId ps, const char* uniform,
                                            std::vector<std::string> textures, rhi::Format color);
// begin(clear), pipeline, uniforms, storage 0, texturas, vb, ib, drawIndexed(3, 1), end, submit. `stat` nulo = nao conta.
inline void drawFullscreen(rhi::IDevice& dev, const FullscreenTriangle& tri, rhi::TextureId target, const std::array<f32, 4>& clear,
                           rhi::PipelineId pipe, std::initializer_list<rhi::BufferId> uniforms,
                           std::initializer_list<rhi::TextureId> textures, rhi::BufferId storage = kNullHandle, PassStats* stat = nullptr);
inline rhi::TextureId cachedTarget(rhi::IDevice& dev, TargetLru& lru, u32 w, u32 h, rhi::Format fmt, bool storage = false);
inline void dropTargets(rhi::IDevice& dev, TargetLru& lru);
// Mesmo crescimento de GpuRenderer::ensureBuffer (64, dobra, destroi o antigo). False = criacao falhou.
inline bool growBuffer(rhi::IDevice& dev, rhi::BufferId& buf, u32& cap, size_t required, size_t stride,
                       rhi::BufferUsage usage = rhi::BufferUsage::Storage, bool dynamic = false, bool vertexBuffer = false);
}
```
Corpos: mover de 4511-4522, 5420-5424 (tag `fmt*2+storage`) e 5626-5636. Em `bloom_pass.hpp`, só 2 linhas: `using MakeShader = render::MakeShader;` e `using Triangle = FullscreenTriangle;`.

**c) `tests/recording_device.hpp`** (novo). É necessário porque o `NullDevice` é `final` e não guarda formato, clear nem textura ligada.
```cpp
struct RecDraw   { std::string pipeline; rhi::Format color; u32 indexCount, instances, first;
                   std::array<rhi::TextureId, 9> tex{}; std::array<rhi::BufferId, 3> uniform{}; rhi::BufferId storage; };
struct RecPass   { rhi::TextureId target, depth; bool keep = false; std::array<f32, 4> clear{}; f32 clearDepth = 1.f; std::vector<RecDraw> draws; };
struct RecUpload { rhi::BufferId buffer; std::vector<u8> bytes; bool insidePass = false; bool storage = false; };
class RecordingDevice final : public rhi::IDevice {   // repassa tudo a um NullDevice interno
public:
  std::vector<RecPass> passes; std::vector<RecUpload> uploads;
  const rhi::TextureDesc& desc(rhi::TextureId) const;
  u32 formatMismatches() const;       // desenhos cujo pipeline.color difere do formato do alvo ligado
  u32 storageUploadsInPass() const;   // proibido no Vulkan
  size_t liveResources() const;
  bool failTextures = false;          // createTexture devolve nulo
};
struct PassRig { RecordingDevice dev; FullscreenTriangle tri; rhi::ShaderId vs; RenderViewStats stats;
                 rhi::TextureId tex(rhi::Format f, u32 w = 8, u32 h = 8); MakeShader make(); u64 draws() const; };
```
- `setPipeline` zera os slots gravados, como o backend real.
- `setTargets` troca alvo e profundidade do passe atual.
- Sobrescrever as duas formas de `drawIndexed`.

**d) `engine/render/include/tool/render/frame_graph.hpp`** (novo, função pura no modelo de screen_plan.hpp).
```cpp
enum class FramePass : u8 { Emission, Sss, Screen, Particles, ParticleGlow, Volumetric, Bloom, Upscale, Fxaa, PostFx, Count };
struct FrameInput { ScreenPlan screen; bool emission = false, sss = false, particles = false, particleGlow = false, volumetric = false,
                    bloom = false, upscale = false, fxaa = false, postFx = false; };
struct FramePlan {
  RenderGraph::Plan plan; std::array<u32, static_cast<size_t>(FramePass::Count)> last{};   // ultimo subpasse do grupo; kNoPass = nao pedido
  bool runs(FramePass p) const;
};
FramePlan planFrame(const FrameInput& in);
```
- Um bit por **versão** da imagem: GBuf, Depth, Color, SssMask, SssTmp, ReflHalf, Full, Screen, Glow, VolHalf, VolBlur, Vol, HaloA, HaloB, Lit, Up, Aa, Final (18, cabem em 32). Pior caso de passes, 20, também cabe.
- `cur` começa em Color e avança a cada passe pedido. Imports = GBuf|Depth|Color. Outputs = `cur` final.
- Usa o `declare` de cada passe. Depende deles, então escrever a assinatura agora e o corpo na integração.

Testes em `tests/test_frame_graph.cpp`:
```cpp
// todas as 512 combinacoes dos 9 bools x 3 planos de tela (vazio; SSR; RT+SSR com hasFull)
CHECK(p.plan.ok());
CHECK(p.runs(FramePass::Emission) == (in.emission && in.bloom));
CHECK(p.runs(FramePass::ParticleGlow) == (in.particleGlow && in.emission && in.bloom));
// todo outro passe pedido roda
```
`particleGlow` sem `emission` daria `ReadsUnwritten`: `planFrame` só declara o brilho se `emission`, porque é a emissão que limpa `glow_`.

### 3.1 Agente A: FXAA e PostFx
```cpp
class FxaaPass {   // fxaa_pass.hpp
public:
  void init(rhi::IDevice&, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader&);
  void release(rhi::IDevice&);
  bool ready() const;
  static void declare(RenderGraph&, ImageBit source, ImageBit out);
  // Nulo = o alvo nao pode ser criado; a entrada segue valendo.
  rhi::TextureId run(rhi::IDevice&, rhi::TextureId source, const FullscreenTriangle&, u32 width, u32 height);
private:
  rhi::ShaderId ps_; rhi::PipelineId pipe_; rhi::BufferId cb_; rhi::Format color_{}; TargetLru targets_;
};
class PostFxPass { /* igual, com */ rhi::TextureId run(rhi::IDevice&, rhi::TextureId source, const FullscreenTriangle&, u32 width, u32 height, const PostFx&); };
```
`struct PostFx;` declarado antes em `namespace tool`; o .cpp inclui postfx.hpp.

### 3.2 Agente B: volumétrico
```cpp
class VolumetricPass {   // volumetric_pass.hpp; struct tool::LightFrame declarada antes
public:
  struct Frame { const LightFrame& light; const Mat4& view; const Mat4& proj; Vec3 eye, sunToward; u32 width, height, csmCount, pointCount; };
  struct Images { rhi::TextureId gbuf, source; std::array<rhi::TextureId, 4> csm, point; };   // vaga sem mapa = textura branca
  struct Shadows { rhi::BufferId csm, point; };
  void init(rhi::IDevice&, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader&);
  void release(rhi::IDevice&);   // zera tambem fases e relogio
  bool ready() const;
  bool update(rhi::IDevice&, const Frame&);   // chamado no setLighting; false = nada para desenhar
  struct Bits { ImageBit gbuf, source, half, blur, out; };
  static void declare(RenderGraph&, const Bits&);
  rhi::TextureId run(rhi::IDevice&, const Images&, const Shadows&, const FullscreenTriangle&, u32 width, u32 height);
};
```

### 3.3 Agente C: SSR e SSS
```cpp
class SsrPass {   // ssr_pass.hpp
public:
  struct Settings { u32 steps; f32 maxDist, thickness, strength, roughCutoff, blur; };
  void init(...mesma forma do FXAA...); void release(rhi::IDevice&); bool ready() const;
  void update(rhi::IDevice&, const Settings&, const Mat4& proj, u32 width, u32 height);
  struct Bits { ImageBit gbuf, source, half, out; };
  static void declare(RenderGraph&, const Bits&);
  bool run(rhi::IDevice&, rhi::TextureId gbuf, rhi::TextureId source, rhi::TextureId out, const FullscreenTriangle&, u32 width, u32 height, RenderViewStats&);
};
class SssPass {   // sss_pass.hpp
public:
  struct Mask { rhi::BufferId vertex, index; u32 indexCount; Mat4 world; Vec3 scatter; f32 radius; bool doubleSided; };
  struct Images { rhi::TextureId gbuf, depth, color, mask, tmp; };
  struct View { Mat4 viewProj; f32 proj11, orthoHeight; bool ortho; u32 width, height; };
  void init(rhi::IDevice&, const std::string& hlsl, rhi::Format colorFormat, bool reversedZ, const MakeShader&);
  void release(rhi::IDevice&); bool ready() const;
  struct Bits { ImageBit gbuf, depth, color, mask, tmp; };
  static void declare(RenderGraph&, const Bits&);   // mascara: depth->mask; H: mask|gbuf|color->tmp; V: mask|gbuf|tmp->color
  bool run(rhi::IDevice&, std::span<const Mask>, const Images&, const View&, rhi::BufferId identity, const FullscreenTriangle&);
};
```

### 3.4 Agente D: AO
```cpp
class AoPass {   // ao_pass.hpp; inclui LightPrism/Post/Ssao.hpp e Gtao.hpp
public:
  enum class Method : u8 { Ssao, Gtao };
  struct Images { rhi::TextureId gbuf, raw /* so no SSAO */, out; };
  void initSsao(rhi::IDevice&, const std::string& hlsl, rhi::ShaderId fullscreenVs, const MakeShader&);
  void initGtao(rhi::IDevice&, const std::string& hlsl, rhi::ShaderId fullscreenVs, const MakeShader&);
  void release(rhi::IDevice&);
  bool ssaoReady() const; bool gtaoReady() const;
  void updateSsao(rhi::IDevice&, const LightPrism::Ssao::SsaoConfig&, const Mat4& proj, u32 width, u32 height);
  void updateGtao(rhi::IDevice&, const LightPrism::Gtao::GtaoConfig&, const Mat4& proj, u32 width, u32 height);
  struct Bits { ImageBit gbuf, raw, blur /* so no GTAO */, out; };
  static void declare(RenderGraph&, Method, const Bits&);
  bool run(rhi::IDevice&, Method, const Images&, const FullscreenTriangle&, u32 width, u32 height, RenderViewStats&);
};
```

### 3.5 Agente E: partículas e emissão
```cpp
// particle_pass.hpp: recebe SEM mudar nome nem namespace tool::ParticleQuadGPU e tool::ParticleDraw (GR 166-170) + static_assert de 32 B
class ParticlePass {
public:
  struct Light { bool valid = false, hasSun = false; Vec3 sunDir{0.f, 1.f, 0.f}, sunColor{1.f, 1.f, 1.f}, ambient{0.28f, 0.33f, 0.42f}; f32 sunIntensity = 0.f; };
  struct Images { rhi::TextureId target, depth, gbuf, glow; };   // glow nulo = sem passe de brilho
  void init(rhi::IDevice&, const std::string& hlsl, rhi::Format colorFormat, bool reversedZ, const MakeShader&);
  void release(rhi::IDevice&); bool ready() const;
  struct Bits { ImageBit gbuf, depth, target, glow; };
  static void declare(RenderGraph&, const Bits&);        // {gbuf|depth, keeps target}
  static void declareGlow(RenderGraph&, const Bits&);    // {gbuf|depth, keeps glow}
  static bool wantsGlow(std::span<const ParticleDraw>);  // algum shader 2 com emissive > 0
  // False = sem buffer. `drawn` conta so o passe principal.
  bool run(rhi::IDevice&, std::span<const ParticleDraw>, const Images&, rhi::BufferId frameCb, const Light&, bool softReady, RenderViewStats&, u32& drawn);
};
class EmissionPass {   // emission_pass.hpp
public:
  struct Batch { rhi::BufferId vertex, index; u32 indexCount, instances, first; };
  struct Frame { rhi::TextureId glow, depth; rhi::BufferId frameCb, identity; std::span<const InstanceGPU> instances; std::span<const Batch> batches; };
  static rhi::ShaderDesc shaderDesc(const std::string& pbrHlsl, bool separateSamplers);              // "pbr.emi", EmissionPS
  static rhi::PipelineDesc pipelineDesc(rhi::ShaderId vs, rhi::ShaderId ps, bool reversedZ);         // "emission", color = kGlowFormat
  void adopt(rhi::IDevice&, rhi::ShaderId ps, rhi::PipelineId pipe);   // init e recarga: destroi os antigos e fica com os novos
  void release(rhi::IDevice&); bool ready() const;
  static void declare(RenderGraph&, ImageBit depth, ImageBit glow);
  bool run(rhi::IDevice&, const Frame&, RenderViewStats&);   // sempre limpa glow; false = sem buffer de instancias
};
```

---
## 4. Especificação por agente

**Texto comum para colar em todos**
> Crie só os arquivos listados. NÃO toque em gpu_renderer.hpp, CMakeLists, render_graph.hpp, pass_common.hpp, tests/recording_device.hpp, docs ou assets. Não compile, não faça git. Modelo de estilo: bloom_pass.hpp, engine/render/src/bloom_pass.cpp e tests/test_render_graph.cpp. Os .hpp vão em engine/render/include/tool/render, os .cpp em engine/render/src e os testes em tests.
> É MOVER código: mesmos `ShaderDesc.name` e `entry`, mesmos `PipelineDesc.name`, `uniformNames` e `textureNames` na mesma ordem, mesmos formatos, clears, ordem de `updateBuffer` e estatísticas. `init` e `release` podem ser repetidos (release zera handles e capacidades). O passe NÃO abre `GpuZoneScope`, NÃO lê arquivo e NÃO emite os avisos TOOL-W1xx: isso fica no renderer.
> cbuffer e `static_assert` do tamanho vão no .cpp, em namespace anônimo. Comentários em português, ASCII, curtos, dizendo o porquê. Sem `new`/`delete`, sem Diligent, sem SDL. Compila com /W4.
> Todo teste termina com `CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0)`. Todo passe tem um teste de release: `liveResources()` volta ao valor de antes do `init`.
> Devolva: arquivos, linhas de origem movidas, qualquer diferença do original e o que não verificou.

### Agente A
- **Cria:** `fxaa_pass.hpp/.cpp`, `postfx_pass.hpp/.cpp`, `tests/test_post_passes.cpp`.
- **Origem:** 821-827 e 4069-4087; 840-847 e 4090-4124.
- **Invariantes:** clear `0,0,0,1`; cbuffer de 16 B e de 160 B; as 40 posições de `cb` idênticas e `fx.clamped()` antes; **não contam estatística**; largura ou altura 0 devolve nulo.
- **Testes:**
```cpp
TEST(fxaa_pass_draws_once_into_its_own_target)   // passes.size()==1, pipeline=="fxaa", clear=={0,0,0,1}, tex[0]==source, retorno!=source, r.draws()==0
TEST(fxaa_pass_reuses_the_target_of_each_size)   // 8x8, 16x16, 8x8: 1o == 3o e liveResources estavel
TEST(fxaa_pass_returns_null_without_a_target)    // failTextures=true: nulo, nenhum passe gravado
TEST(postfx_pass_uploads_the_40_values)          // bytes.size()==160; exposure 1 -> v[4]==2.f; tintStrength 0 -> v[7]==0.f
TEST(postfx_pass_clamps_out_of_range_settings)   // contrast fora da faixa -> v[5] == fx.clamped().contrast
```
- **Armadilha:** no OpenGL a fonte HLSL chega vazia; quem troca é o `makeShader`. Não recusar string vazia.

### Agente B
- **Cria:** `volumetric_pass.hpp/.cpp`, `tests/test_volumetric_pass.cpp`.
- **Origem:** 771-787, 4904-4963, 4968-5006, 5491-5497, 5503-5505.
- **Invariantes:** meia resolução é `(w+1)/2`, **diferente** dos outros passes; clears `0000`, `0000`, `0001`; `volmarch` usa 3 uniforms (VolCB, CsmCB, PointShadowCB) e 9 texturas; sem estatística; `kLocalGain = 0.25f`; `dt` limitado a 0..0,25 s; `update` devolve false **antes** de tocar no relógio quando não há sol, local nem janela (como em 4903-4904); VolGPU 800 B.
- **Testes:**
```cpp
TEST(volumetric_pass_update_is_off_without_any_beam)       // LightFrame vazio: false, uploads.empty()
TEST(volumetric_pass_runs_march_blur_apply)                // 9x7: alvos 5x4, 5x4, 9x7; nomes volmarch, volblur, volapply; clears; r.draws()==0
TEST(volumetric_pass_binds_shadow_maps_in_order)           // tex[1..4]==csm, tex[5..8]==point, uniform[1]==csmCb, uniform[2]==pointCb
TEST(volumetric_pass_stops_the_sun_at_the_last_cascade)    // csmCount 1 e splitFar 10 com distance 60: sunTo.w (byte 96+12) == 10
TEST(volumetric_pass_ignores_a_local_shadow_slot_without_map) // shadowSlot 2 e pointCount 1: shadow[1]==0
```
- **Armadilha:** a câmera ortográfica e o `gbuf_` nulo são filtrados pelo renderer.

### Agente C
- **Cria:** `ssr_pass.hpp/.cpp`, `sss_pass.hpp/.cpp`, `tests/test_ssr_sss_pass.cpp`.
- **Origem:** SSR 676-689, 1241-1249, 4482-4508, 5453-5461. SSS 704-726, 3339-3394, 142-144.
- **Invariantes do SSR:** meia `max(1, w/2)`; 2 clears `0000`; um `PassTimer` cobrindo os dois; 2 `recordDraw(3,1)` em `RenderPassId::Ssr`; steps limitado a 1..64.
- **Invariantes do SSS:** máscara com `begin(mask, depth, 0,0,0,0, rhi::kDepthLoad)`; um desenho por malha com `firstInstance = i`; ao trocar entre `sss_mask` e `sss_mask_ds`, religar uniform e storage; storage sobe antes da lista; `sssCb` sobe 3 vezes, sempre fora da lista; sem estatística; `ready()` não exige o pipeline `_ds` (igual a 726: sem ele, usa o normal); `max(…, 0)` em scatter e radius.
- **Testes:**
```cpp
TEST(ssr_pass_traces_at_half_and_composites_into_out)  // 9x7: alvo 4x3 RGBA16F "ssr", depois out "ssr_comp"; tex[2]==alvo do 1o; stats Ssr.drawCalls==2
TEST(ssr_pass_clamps_steps)                            // steps 0 -> 1; steps 999 -> 64 (u32 no byte 24)
TEST(ssr_pass_returns_false_without_half_target)
TEST(sss_pass_masks_then_blurs_back_into_color)        // 3 passes: mask, tmp, color; clearDepth do 1o == rhi::kDepthLoad; r.draws()==0
TEST(sss_pass_switches_pipeline_for_double_sided)      // {1 face, 2 faces}: nomes sss_mask, sss_mask_ds; first 0 e 1; storage ligado nos dois
TEST(sss_pass_declaration_compiles)                    // imports gbuf|depth|color, output color: ok() e 3 vivos
```

### Agente D
- **Cria:** `ao_pass.hpp/.cpp`, `tests/test_ao_pass.cpp`.
- **Origem:** 483-485 (só os PS), 491-496, 504-514, 1028, 1263-1269, 2427-2448, 4526-4537.
- **Invariantes:** SSAO em resolução cheia, clears `1111`, conta `Ssao` e `SsaoBlur` (1 desenho cada). GTAO: dois alvos R8 `max(1, w/2)`, clears `0000`, **`PassTimer` sim, `recordDraw` não**. O SSAO transpõe a projeção (`proj4[r][c] = proj.m[c][r]`). Falha do GTAO não apaga o SSAO.
- **Testes:**
```cpp
TEST(ao_pass_ssao_runs_full_resolution)        // alvos raw, out; clear {1,1,1,1}; nomes ssao, ssaoblur; tex[1] do 2o == raw; Ssao==1, SsaoBlur==1
TEST(ao_pass_gtao_runs_half_then_upsamples)    // 9x7: 4x3, 4x3, 9x7; clear {0,0,0,0}; nomes gtao, gtaoblur, gtaoup; r.draws()==0
TEST(ao_pass_gtao_reports_missing_target)      // failTextures: false, nenhum passe
TEST(ao_pass_ssao_works_without_gtao)          // so initSsao: ssaoReady() && !gtaoReady()
TEST(ao_pass_declarations_compile)             // os dois metodos: ok() e todos vivos
```

### Agente E
- **Cria:** `particle_pass.hpp/.cpp`, `emission_pass.hpp/.cpp`, `tests/test_particle_emission_pass.cpp`.
- **Origem:** partículas 859-877, 3993-4067, 166-177 e a metade de partículas do `static_assert` 222. Emissão 403-408, 2792-2809.
- **Invariantes das partículas:** ordem de criação alpha, add, glow, vs; um upload só (direto se há 1 lote); tudo religado a cada `setPipeline`; `partCb` atualizado **dentro** da lista por lote (uniform dinâmico, permitido); junção de vizinhos com tolerância 1e-5; `soft[1]` = emissive só no brilho; `recordDraw(6, count)` também no brilho; `drawn` só do principal. `q.name`: "particles", "particles_add", "particles_glow".
- **Invariantes da emissão:** `begin(glow, nulo, 0,0,0,0)` **sempre**; só com instâncias chama `setTargets(glow, depth)`; storage sobe antes da lista; instance buffer só se `identity` não for nulo.
- **Testes:**
```cpp
TEST(particle_pass_merges_neighbours_with_the_same_state)  // alfa(3), alfa(2), aditivo(4): 2 desenhos 5 e 4; 2o com first==5 no cbuffer; drawn==9
TEST(particle_pass_glow_only_draws_emissive_bloom_quads)   // shader 2 emissive 4: 2o passe em glow, keep==true, soft[1]==4; drawn nao dobra
TEST(particle_pass_without_glow_image_skips_the_glow_pass)
TEST(particle_pass_keeps_the_scene)                        // keep==true no alvo principal
TEST(emission_pass_clears_glow_with_no_emitters)           // 1 passe, clear 0000, 0 desenhos, retorno true
TEST(emission_pass_draws_each_batch)                       // 2 lotes: first e instances certos; stats Emission.drawCalls==2
TEST(emission_pipeline_matches_the_glow_format)            // pipelineDesc(...).color == rhi::Format::R11G11B10F  (falha com o codigo de hoje)
TEST(emission_pass_adopt_frees_the_previous_program)       // liveResources nao cresce ao adotar duas vezes
```

---
## 5. Roteiro de integração (coordenador)

1. **Antes de qualquer edição do GR:** gerar a referência com o binário atual: `pass_snapshot_test <api> <pasta>\antes`, com api = vulkan, d3d12, opengl. Rodar duas vezes e comparar a segunda com a primeira, para saber que o próprio teste é estável.
2. **Onda 0** (3.0). Conferir que as saídas do `check_laws.py` seguem limpas e despachar os 5 agentes.
3. **CMake** (`engine/CMakeLists.txt` 101-105): somar os 8 `.cpp` novos e ligar `tool_math` e `LightPrism::LightPrism` como PUBLIC. **Não** ligar `tool_render` (seria um ciclo). Em `tests/CMakeLists.txt`, somar os 5 testes novos e `test_frame_graph.cpp`.
4. **init, com cuidado na ordem:**
   - 483-485: manter `fsv` e `fsVs_ = mk(fsv)`; manter `rhi::ShaderDesc ssP = fsv; ssP.stage = rhi::ShaderStage::Pixel;` (base de GI e DDGI2); apagar `blP`.
   - 491-496 vira `ao_.initSsao(dev, ssaoSrc, fsVs_, mk);`
   - 502 vira `rhi::PipelineDesc hp = render::fullscreenPipeline("", fsVs_, {}, "GiCB", {}, rhi::Format::RGBA16F);`. GI e DDGI2 sobrescrevem todos os outros campos que usam.
   - 503-515 vira `if (loadHlsl(...)) ao_.initGtao(...)`. O aviso W155 passa a testar `!ao_.gtaoReady()`.
   - Cada bloco opcional (670-692, 704-727, 766-790, 812-849, 851-880) vira "carrega o arquivo, chama `init`, avisa com o MESMO texto se `!ready()`". A leitura do arquivo e o `have*` do OpenGL ficam aqui.
   - 403-408: `const auto emiPs = mk(EmissionPass::shaderDesc(src, !gl)); emission_.adopt(dev, emiPs, dev.createPipeline(EmissionPass::pipelineDesc(vs_, emiPs, reversedZ_)));`
   - 1028 sai. Em 1046, trocar `ssaoPipe_`, `blurPipe_` e `ssaoCb_` por `!ao_.ssaoReady()`: **continua fatal**.
5. **setLighting:** nas mesmas posições. 1204-1213 preenche `partLight_`; 1239-1250 chama `ssr_pass.update`; 1253 vira `volOn_ = volumetric_.ready() && !cam_.ortho && !gbuf_.isNull() && volumetric_.update(...)`; 1262-1270 chama `ao_.updateGtao/updateSsao`. Já existem membros `ssr_` e `ao_` (imagens): nomear os passes `ssrPass_`, `aoPass_`, `sssPass_` etc.
6. **Recarga de shader** (2973-3038): 2985 e 3010-3013 usam `shaderDesc`/`pipelineDesc`. Em 3029-3031, `emission_.adopt(*dev_, nEmi, nEmiPipe)` no lugar das trocas de `emiPs_/emiPipe_`. O caminho de erro (`drop`) fica igual.
7. **`end()`:**
   - 2425-2449: `const bool gtao = gtaoActive(); if (ssaoOn_) { GpuZoneScope z(dev_, gtao ? "gtao" : "ssao"); aoReady = aoPass_.run(...); }`.
   - Antes de 2770: mover para cá o cálculo de `plan` (2888, só depende de valores prontos após o prepasso) e montar `FramePlan fp = planFrame({...})`:
     - `emission = bloomOn_ && !glow_.isNull()`; `bloom = bloomOn_ && bloom_.ready() && !glow_.isNull()`
     - `sss = sssWanted && softReady_`; `particles = !pdraws_.empty() && partEnabled_ && particles_.ready()`
     - `particleGlow = particles && ParticlePass::wantsGlow(pdraws_)`; `volumetric = volOn_`; `upscale = fsrWant_ && tamanho diferente`
     - `fxaa = fxaaOn_ && fxaa_.ready()`; `postFx = postFxOn_ && postFx_.ready()`
   - Se `!fp.plan.ok()`: um TOOL-E149 só na primeira vez, com o nome do passe, e seguir pelas flags de antes. Nunca pular um passe por erro de declaração.
   - 2771-2810: planejamento e preenchimento ficam; montar `emiBatches_` e chamar `emission_.run` se `fp.runs(Emission)`. Se devolver false: `lastError_ = "storage buffer de emissao indisponivel"`.
   - 2878-2881: `ensureSssTargets()`, converter `sssMaskDraws_` em `SssPass::Mask` **neste ponto** (não antes: a malha pode ser reenviada durante o quadro) e chamar `sssPass_.run`.
   - 2892 -> `ssrPass_.run(...)`. 2898 -> `particles_.run(...)`, com `glow` nulo se `!fp.runs(ParticleGlow)`. 2900 -> preencher as 8 vagas de sombra com `white_` como em 4980-4983 e chamar `volumetric_.run`.
   - 2922-2924: `if (auto t = fxaa_.run(...); !t.isNull()) out_ = t;` e o mesmo no pós, com `postFxApplied_ = true`. Tamanho = saída do FSR se `fsrActive_`.
8. **Apagar:** corpos movidos, membros, entradas na lista de release (5149-5157), LRUs em 5417 e 5427-5430. `fullscreenPass`, `cachedTarget` e `ensureBuffer` viram repasse de 1 linha para `pass_common.hpp`, porque GI, DDGI, sunvis e RT ainda os usam. `postTargetCreates()` (3069) não tem chamador no repositório: apagar.
   - Em `release()`, chamar `release` de cada passe **antes** de `dev_ = nullptr`.
   - `releaseTargetCaches()` tem outros chamadores possíveis: conferir com grep. Se for chamado fora do `release()`, os LRUs dos passes precisam de tratamento igual.
9. **Um build** Release, editor fechado, `--parallel 5`. Rodar `tool_tests`, `check_laws.py`, `check_bindings.py`; depois `pass_snapshot_test <api> <pasta>\depois <pasta>\antes` nas três APIs. Como a feature termina aqui, `run_tests.py --completo`.
10. **Docs no mesmo bloco:** plano 03 (tabela 69-83), 12, 14, CHANGELOG, CONFORMIDADE_LEIS e `check_laws.py --baseline` com a redução.

**Não muda:** ordem dos passes, zonas de GPU, avisos, métodos públicos, alvos de `acquireEffectTargets`, estatísticas.
**Muda de propósito:** (a) o formato do pipeline de emissão (bug 1); (b) emissão e brilho não rodam se o bloom não estiver pronto, porque ninguém os lê; (c) a falha do buffer de emissão passa a aparecer em `lastError_`; (d) a zona "gtao" abre mesmo se o alvo falhar.

---
## 6. Bugs encontrados (só por leitura, nenhum reproduzido)

1. **Pipeline de emissão com formato diferente do alvo.** GR:406 e GR:3011 declaram `RGBA16F`; `glow_` é `R11G11B10F` (GR:3324). O brilho das partículas está certo (GR:871). O Diligent avisa disso em `DvpVerifyRenderTargets` (DeviceContextBase.hpp:2438) e comenta que o Vulkan exige formato igual, mas a checagem só existe em build de desenvolvimento (CMakeLists do DiligentCore, 358-363). Por isso o Release fica calado. A correção já está no contrato (`kGlowFormat`) e tem teste que falha com o código de hoje.
2. **AO some em silêncio:** se `runGtao()` falhar (4528), `aoReady` fica false e o SSAO também não roda (2425-2426). Manter agora e registrar no plano 14.
3. **Falhas sem aviso** quando um alvo não é criado: FXAA 4073, pós 4094, volumétrico 4973, SSR 4485, SSS 3341. O init do SSS (726) é o único sem aviso TOOL-W. Proposta: lote próprio com aviso único; misturar aqui atrapalharia o aceite.
4. **Desenhos que não entram nas estatísticas:** GTAO, FXAA, pós, volumétrico e SSS. Mantido; anotar.
5. **Memória presa:** `sssMask/sssTmp` (3333-3334, dois RGBA16F de tela cheia) ficam até o tamanho ser descartado, mesmo com o SSS desligado. Candidatos a `LazyTarget`.
6. **Menores:** `bloomThr_` (6076) é guardado e nunca usado; comentário de partículas em cima do skybox (3950-3952); TOOL-W146 serve para partículas (857, 878) e para falha do FSR 4 (4466).

**Atualização de 23/12, noite:** 2 a 6 corrigidos: aviso único `TOOL-W167`, estatísticas completas, SSS em `LazyTarget`, `bloomThr_` removido e `TOOL-W166` para o FSR 4. No item 2, se o GTAO falhar em um quadro, o quadro sai sem oclusão e com aviso; não troca sozinho para SSAO.

Leitura e escrita da mesma imagem: não achei caso novo. O que existia (SSR falho antes do bloom) já é tratado por `spare` no BloomPass.

---
## 7. Riscos e como reverter

| Risco | Como aparece | Resposta |
|---|---|---|
| Correção do formato muda o halo | casos `bloom`, `bloom_particulas`, `tudo` diferentes; os outros iguais | voltar a linha `color` de `EmissionPass::pipelineDesc` e tratar em separado |
| `hp`/`ssP` mal recriados | GI/DDGI2 sem luz indireta. **O snapshot não cobre GI** | rodar o selftest `light` e conferir se W156 não aparece |
| Nome de shader trocado | TOOL-E140 só no OpenGL | rodar OpenGL antes das outras APIs |
| Passe esquecido no release | vazamento ao reabrir a vista | testes de `liveResources` por passe |
| Erro de declaração no grafo | TOOL-E149 | o quadro segue pelas flags; `test_frame_graph` cobre todas as combinações |

**Fora da cobertura do snapshot:** luz volumétrica por janela, faixa de cascata no limite, RT de tela, FSR 4, GI, recarga de shader. Testar a recarga à mão no editor. GTAO e SSS não existem no OpenGL ("nao suportado" é o esperado ali).

**Reverter:** cada passe é independente. Integrar um por vez no GR, na ordem A, B, C, D, E (do menor para o maior risco), e guardar o diff de cada etapa. Desfazer um passe é restaurar o trecho dele no GR; os arquivos novos sem uso não afetam a imagem.

**Não verifiquei:** se o Vulkan/D3D12 reclama do bug 1 na prática; o que `runFsr4` lê além de velocidade e profundidade (o nó `Upscale` declara só `cur`); os chamadores de `releaseTargetCaches()`; se existe mais de um chamador de `runSsr`; se a declaração antecipada de `PostFx` e `LightFrame` compila sem aviso; quantas linhas o GR perde de fato (estimo perto de 500).
**Pulei de propósito:** corte automático do quadro inteiro (passo 8), reuso de memória (passo 9), avisos novos do bug 3 e qualquer interface base comum entre passes.
