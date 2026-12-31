# 023: Quadro, render graph e recursos da Light Prism

**Autor:** Architech (Arch). **Data:** 2026-12-31. **Commit-base:** `ba3eedf` com a árvore de trabalho atual.
**Situação:** proposta de arquitetura, **sem código**. Só leitura: nenhum arquivo do projeto foi editado, nenhuma build, nenhum teste, nenhum editor e nenhum git de escrita.
**Escopo:** a corda do quadro, o render graph, a camada RHI (Vulkan, D3D12 e OpenGL), e onde encaixa cada recurso da Light Prism que falta (planos `docs/flow/024` a `043`, já julgados e auditados em `docs/processos/120`).
**Fora deste documento:** partículas e nuvens volumétricas. Só ocupam o lugar no quadro (seção 5.4). O planejamento delas fica com o Arch do `docs/arch/024`.

**Como ler as citações:** `arquivo:linha` foi lido por mim nesta rodada. Números de custo em ms e memória marcados "(estimativa)" são cálculos de formato ou palpites de ordem de grandeza, não medidas. Nada disso foi provado na tela.

---

## 0. Resumo para quem decide

- O quadro tem **duas metades**. A cabeça (sombras, prepasso, AO, GI, G-buffer, iluminação, opaco direto, espelho) é **imperativa**, fora de qualquer grafo. A cauda (emissão até PostFx) é a única parte que passa pelo `RenderGraph`, e só decide **quem roda e quando cada imagem vive** (aliasing). O grafo **não executa**, não cria e não destrói recursos.
- Hoje, adicionar um passe da cauda toca em **pelo menos cinco lugares** (enum, flags de entrada, `planFrame`, gating em `runPostOpaqueEffects`, tabela de tamanhos do aliasing, além do membro da classe em `gpu_renderer.hpp`, que está em 1169 de 1200 linhas). Com oito recursos novos, isso é o gargalo de manutenção que o João pediu para evitar.
- Há um defeito de capacidade real: **o RHI não tem dimensão de textura** (`TextureDesc` só tem `isCube`, `rhi.hpp:76`). Sem `Texture3D` e `Texture2DArray`, a LUT (032), o VXGI (042) e as camadas de material (038) não cabem como estão escritos. Esse é o bloqueio mais importante.
- **Mudanças prévias** que valem antes de qualquer recurso: M-01 (aliasing com 18 bits fixos), M-02 (registro de passes da cauda), M-03 (dono único da `PostFxCB`), M-04 (capacidades de textura no RHI), M-05 (decisão de céu para fora do editor). Detalhes na seção 4.
- **Primeiro lote:** confirmo a ordem 040, 032, 026, 041, com três correções: 040 e 032 dividem a `PostFxCB` e entram juntos; 026 entra depois do registro de passes; 041 não depende de 040 (sem dado em comum), mas precisa do bit 18, então depende de M-01. Seção 6.

---

## 1. Corda do quadro de hoje

### 1.1 Ordem real das passadas (`GpuRenderer::end()`, `engine/render/src/gpu_renderer_end.cpp:479-506`)

| Ordem | Passada | Função (arquivo:linha) | Lê | Escreve | Dentro do grafo? |
|---|---|---|---|---|---|
| 1 | Sombra em cascata (CSM) | `renderCsmShadowPass` (`gpu_renderer_end.cpp:172-222`) | cena, cascatas (`shColor_`) | mapas de sombra do sol | não |
| 2 | Sombra de ponto/spot | `renderPointShadowPass` (`:224-284`) | cena, `pointStrip_` | faixas de sombra | não |
| 3 | Preparação e culling | `prepareMainFrameAndCull` (`:286-315`) | instâncias, frustum | listas de desenho | não |
| 4 | Prepasso de profundidade | `renderPrepassAndAo` (`:317-381`, prepasso em `:340-367`) | malhas | `depth_`, `gbuf_` (parcial) | não |
| 5 | Vetores de movimento | `runMotionVectors` (`:368`) | `depth_`, matrizes | `motionTexture()` | não |
| 6 | Visibilidade do sol (compute) | `dispatchSunVis` (`:369`) | `depth_`, sol | `sunVisTex_` | não |
| 7 | GI por sondas DDGI | `runDdgi2` (`:370`, implementação em `gpu_renderer_rt_accel.cpp:256`, `ddgi_.run` em `:265`) | `gbuf_`, cena | `giTex_` | não |
| 8 | SSAO ou GTAO | `aoPass_.run` (`:371-376`) | `gbuf_` | `ao_` | não |
| 9 | G-buffer (diferido) | `recordDeferredGbufPass` (`gpu_renderer_end_passes.cpp:26-56`) | malhas | `defGbuf0_/1_/2_`, `defDepth_` | não |
| 10 | Iluminação diferida | `renderDeferredLightingAndFwd` (`gpu_renderer_end_passes.cpp:93-120`) | G-buffer, sombras, AO, GI, sunVis | `color_` | não |
| 11 | Opaco direto (forward) | `renderDeferredLightingAndFwd` (`:122-137`) e `renderOpaqueForwardPass` (`:140-186`) | cena | `color_` | não |
| 12 | Espelho | `renderMirrorComposite` (`gpu_renderer_end.cpp:499`) | espelho | `color_` | não |
| 13 | Emissão | `runPostOpaqueEffects` (`gpu_renderer_end_passes.cpp:292-296`) | emissores | `glow_` | **sim**, `Emission` |
| 14 | Céu | `renderSkybox` (`:297`) | `sky_` (faces CPU, enviadas) | `color_` | não |
| 15 | Transparente | `renderTransparentPass` (`:298`) | cena | `color_` | não |
| 16 | SSS | `runSssSeparable` (`:299-304`) | `gbuf_`, `depth_`, `color_` | `sssMask_`, `sssTmp_`, `color_` | **sim**, `Sss` |
| 17 | Reflexos e RT (SSR, LightPrism, DXR) | loop `:307-319` (`ssrPass_.run`, `dispatchRtPass`) | `gbuf_`, `lit` | `ssr_` ou `outFull_` | **sim**, `Screen` (declarado; execução **sem** consulta a `runs`) |
| 18 | Partículas | `particles_.run` (`:321-326`) | `lit`, `depth_`, `gbuf_`, `glow` | `lit` | **sim**, `Particles` e `ParticleGlow` |
| 19 | Volumétrico (raios de volume) | `volumetric_.run` (`:327-337`) | `gbuf_`, `lit`, sombras | `lit` (`beams`) | **sim**, `Volumetric` |
| 20 | Bloom | `bloom_.run` (`gpu_renderer_end_passes.cpp:344-349`) | `lit`, `glow_`, halos | `out_` | **sim**, `Bloom` |
| 21 | Upscale (FSR) | `runFsr4` ou `fsr_.run` (`:351-364`) | `out_` | `out_` | **sim**, `Upscale` |
| 22 | FXAA | `fxaa_.run` (`:366-371`) | `out_` | `out_` | **sim**, `Fxaa` |
| 23 | PostFx (cor, exposição, halo de tinta) | `postFxPass_.run` (`:373-378`) | `out_` | `out_` (grade) | **sim**, `PostFx` |
| 24 | Liberação de importações | `releaseImports()` (`gpu_renderer_end.cpp:503`) | — | — | não |

Contagem de submissões no `engine/render/src` (medida por `grep`): 23 chamadas de `submit` e 32 `beginCommands()`. Cada passe abre e fecha a própria lista de comandos. Não medi o custo de CPU disso.

### 1.2 Diagrama da corda

```mermaid
flowchart LR
  subgraph CABECA["Cabeca: imperativa, fora do grafo"]
    direction LR
    C1["CSM 172-222"] --> C2["Ponto 224-284"] --> C3["Prepasso 317-367"]
    C3 --> C4["Vetores de movimento 368"] --> C5["SunVis 369"]
    C5 --> C6["DDGI 370"] --> C7["AO 371-376"]
    C7 --> C8["G-buffer 26-56"] --> C9["Iluminacao diferida 93-120"]
    C9 --> C10["Forward opaco 122-137"] --> C11["Espelho 499"]
  end
  subgraph FORA["Fora do grafo, mas no pos-opaco"]
    direction LR
    F1["Emissao"] --> F2["Ceu 297"] --> F3["Transparente 298"]
  end
  subgraph CAUDA["Cauda: planFrame, frame_graph.cpp:23-47"]
    direction LR
    G1["Sss"] --> G2["Screen SSR/RT"] --> G3["Particulas"] --> G4["Volumetrico"]
    G4 --> G5["Bloom"] --> G6["Upscale"] --> G7["FXAA"] --> G8["PostFx"]
  end
  C11 --> F1
  F3 --> G1
  G8 --> OUT["out_ e apresentacao"]
```

Observações da corda, com evidência:

1. **Falha no transparente encerra o pós-processo inteiro.** `if (!renderTransparentPass(ctx)) return;` (`gpu_renderer_end_passes.cpp:298`). Se o passe falhar, SSS, reflexos, partículas, volumétrico, bloom, FSR, FXAA e PostFx são pulados sem `TOOL-xxx`. Isso vai contra a lei 136 (nada engolido).
2. **A cauda decide por grafo, mas a tela de reflexos não.** `Screen` entra no grafo (`frame_graph.cpp:33-37`), porém o loop de execução (`gpu_renderer_end_passes.cpp:307-319`) roda todos os passes de `screen.count` sem olhar `frame.runs(...)`. Hoje isso não muda o resultado, porque a saída sempre alimenta a cadeia. Mas o grafo deixa de ser a fonte única de verdade para essa parte.
3. **O dado de sombra do sol é gerado no prepasso** (`dispatchSunVis`, `:369`) e consumido na iluminação (`gpu_renderer_end_passes.cpp:114`, slot 10). Esse buffer já é uma visibilidade de tela. Isso importa para 031 e 041 (seção 5).
4. **O céu é enviado pela CPU a cada quadro como ponteiro de textura CPU.** O editor passa `ed.lib.texture(...)` para `drawSkybox` (`apps/editor/editor_render_scene.cpp:607-614`). O render cria as faces na GPU via `textureFor` (`gpu_renderer_passes_aux.cpp:124-150`). Não confirmei se há cache por ponteiro dentro de `textureFor`. Verificar antes de 033.

---

## 2. Render graph

### 2.1 O que ele faz de verdade

- `RenderGraph` (`engine/render/include/tool/render/render_graph.hpp:20-72`) é um **compilador de vida das imagens**. Cada passe declara `reads`, `writes` (limpa) e `keeps` (mistura por cima). `compile()` (`:42-67`) valida a ordem (`ReadsItsOutput`, `ReadsUnwritten`) e marca, de trás para frente, quem está vivo (`plan.alive`). Ele também guarda `first` e `last` de cada imagem.
- Limites: 32 passes (`kMaxPasses`) e 32 imagens (`kMaxImages`). O bit de imagem é `u32`, então há 32 bits possíveis.
- `planFrame` (`engine/render/src/frame_graph.cpp:23-47`) monta a cauda com 18 bits usados (bits 0 a 17, de `kGBuf` a `kFinal`, `:14-19`). Bits livres: 18 a 31.
- `applyTransientAliases` (`gpu_renderer_end_passes.cpp:234-272`) usa o `FramePlan` para **aliasar** imagens de tela cheia e meia resolução. Os tamanhos e formatos ficam numa tabela escrita à mão (`:238-241`).
- O grafo **não** sabe o tamanho das imagens, não chama passes e não cria recursos. Quem faz isso é `runPostOpaqueEffects`.

### 2.2 O que passa por fora dele

| Item | Onde | Por que importa |
|---|---|---|
| Toda a cabeça (seção 1, itens 1 a 11) | `gpu_renderer_end.cpp:172-381`, `gpu_renderer_end_passes.cpp:26-186` | Decal (036) e sombra de contato (031) precisam entrar **antes** da iluminação. Isso não cabe na cauda. |
| Céu e transparente | `gpu_renderer_end_passes.cpp:297-298` | Atmosfera (039) e HDRI (033) mexem no céu. Ficam fora do aliasing. |
| Espelho | `gpu_renderer_end.cpp:499` | Não aparece no quadro do grafo. |
| DDGI e AO (imagens `giTex_`, `ao_`) | `gpu_renderer_end.cpp:370-376` | GI e AO são membros fixos, sem vida calculada. VXGI e SSGI (042 e 043) herdariam isso. |
| Tamanhos do aliasing | `gpu_renderer_end_passes.cpp:238-241` | Cada imagem nova precisa de uma linha aqui, sem verificação. Se faltar, o aliasing a ignora em silêncio. |

### 2.3 Diagrama de classes (estado atual)

```mermaid
classDiagram
  class RenderGraph {
    +kMaxPasses 32
    +kMaxImages 32
    +add(GraphPass)
    +compile(imports, outputs) Plan
  }
  class Plan {
    +Error error
    +alive bits
    +first[] last[]
    +runs(pass) bool
  }
  class FramePlan {
    +RenderGraph::Plan plan
    +last[FramePass]
    +runs(FramePass) bool
  }
  class FrameInput {
    +ScreenPlan screen
    +bool flags x9
  }
  class AliasPlan {
    +slotOf[]
    +physicalCount
  }
  class GpuRenderer {
    +runPostOpaqueEffects()
    +runUpscaleAndFinalPost()
    +applyTransientAliases()
  }
  RenderGraph --> Plan
  FramePlan --> Plan
  FrameInput --> FramePlan : planFrame()
  GpuRenderer ..> FrameInput
  GpuRenderer ..> FramePlan
  GpuRenderer ..> AliasPlan : planTransientAliases()
```

### 2.4 Vale ampliar?

**Decisão:** ampliar a **cauda** agora, pelo registro de passes (M-02). Ampliar a **cabeça** só quando decal (036) ou contato (031) forem implementados, e então como um segundo grafo (`HeadGraph`), não como um grafo único.

| Opção | Ganho | Custo | Veredito |
|---|---|---|---|
| A. Manter como está e colar novos passes na cauda à mão | Nada a refatorar agora | Cinco pontos a cada passe; erro de ordem vira bug silencioso; `gpu_renderer.hpp` estoura o limite da lei 13 | Rejeitada |
| B. Registro de passes da cauda (uma tabela: nome, flag de entrada, `declare`, `run`, bits) | Um passe novo = uma linha de tabela + um arquivo; gating e nomes saem do `end_passes` | Refatoração de ~150 linhas em `gpu_renderer_end_passes.cpp` e `frame_graph.cpp`; teste de regressão obrigatório (pixels iguais com `TOOL_RT_ALIAS` 0 e 1) | **Escolhida** (M-02) |
| C. Grafo único que também cobre a cabeça | Aliasing e barreiras do quadro inteiro | Reescrita de `end()` (508 linhas) com risco de trocar ordem de dependência; custo de CPU e de memória de planejamento não medidos | Adiada até a cabeça ter novos passes |
| D. Segundo grafo para a cabeça (`HeadGraph`) | Decal e contato ganham aliasing e vida explícita | Um lugar novo para planejar; ordem entre os dois grafos precisa de teste | Para depois de 036 e 031 |

**Ganho esperado (estimativa):** aliasing bem coberto economiza VRAM. Em 1920x1080, uma imagem RGBA16F de tela cheia tem 15,8 MiB, e a de meia resolução tem 4,0 MiB (cálculo de formato: 8 bytes por pixel). O doc 101 registra medição de VRAM, mas não li o número. Não tenho ganho de ms que eu possa afirmar.

---

## 3. Vulkan, D3D12 e OpenGL

### 3.1 Capacidades reais (leitura do código)

| Capacidade | Vulkan | D3D12 | OpenGL (Diligent, `Backend::GLES`) | Evidência |
|---|---|---|---|---|
| Compute | sim (feature do Diligent) | sim | depende de `Features.ComputeShaders`; o init exige GL 4.3 | `diligent_device.cpp:196-199`; `diligent_device_init.cpp:113` ("driver sem GL 4.3+") |
| Ray tracing | se `RayTracing` ativo | se ativo | não | `diligent_rt.cpp:38-40`; `diligent_device_init.cpp:82,130` |
| Reversed-Z | sim | sim | **não** | `diligent_device.cpp:212` |
| Bindless | sim | sim | não | `diligent_device.cpp:216` |
| Cache persistente de PSO | sim | sim | não | `diligent_device.cpp:208-210` |
| Cache de bytecode da Light Prism | sim | sim | **não** | `lightprism_bridge.cpp:23` |
| FSR 4 | sim | não | não | `apps/editor/editor_api_init.cpp:117`; `fsr_support.hpp:21,38,68` |
| FSR 1 | não (só D3D12 chama) | sim | — | `apps/editor/editor_api_init.cpp:84` |
| GTAO | sim | sim | **não** (desligado no editor) | `apps/editor/editor_settings_rows.cpp:332` |
| Textura 3D | **não expostas no RHI** | **não** | **não** | `rhi.hpp:76` (`TextureDesc` sem dimensão) |
| Textura em array | **não** | **não** | **não** | idem; `engine_sun_shadow.hlsli:4` cita a falta |
| Cópia de textura | só 2D, sem MSAA | idem | idem | `diligent_resources.cpp:307-309` |
| Leitura para CPU | espera do driver com `DO_NOT_WAIT` | idem | **espera bloqueante** (`MAP_FLAG_NONE`) | `diligent_resources.cpp:349, 376, 450` |
| Janela | direto | direto | cópia extra por quadro e estado GL fora do cache | `gl_window_target.hpp:56,59`; `diligent_device.cpp:85` |
| `maxIndirectDraws` | 1 | 65535 | 65535 | `diligent_device.cpp:215`. **Campo sem consumidor** (só aparece em `rhi.hpp:255` e aqui) |
| Heap dinâmico (CPU) | padrão 32 MiB (`TOOL_DYNAMIC_HEAP_MB`) | — | não se aplica | `rhi.hpp:427-430`; `CMakeLists.txt:43` (padrão vazio) |

Nota: o nome `GLES` é enganoso. O init chama `GetEngineFactoryOpenGL` (`diligent_device_init.cpp:104`) e exige GL 4.3 (`:113`). O espelho dos shaders é GLSL 430 (`tools/shaders/build_glsl.py`). Os planos chamam de "OpenGL (modo compatível)". Isso confere com o código, mas não é GLES de verdade. Um teste em GLES 3.x de fato ficaria sem compute.

### 3.2 Defeitos e riscos reais

| ID | Defeito ou risco | Evidência | Impacto | Tipo |
|---|---|---|---|---|
| D-01 | `TextureDesc` não tem dimensão de profundidade nem de array. Só `isCube` | `rhi.hpp:76`, comentário `:75` | Bloqueia LUT 3D (032), VXGI (042), camadas (038) e atlas de terreno (030) como texturas de array | Capacidade ausente |
| D-02 | Cópia `copyTexture` só 2D, sem MSAA | `diligent_resources.cpp:307-309` | Sem cópia de cubo, array ou 3D; a cópia da vista (`editor_api_init.cpp:170`) só serve para o caso 2D | Capacidade ausente |
| D-03 | Comentário velho: "GL sem compute" | `rhi.hpp:364` | Engana quem lê o RHI | Doc mentindo |
| D-04 | Comentário velho: "o RHI ainda nao expoe RT por GPU" | `rhi.hpp:367-368`; implementação em `diligent_rt.cpp:38` | Engana quem lê o RHI | Doc mentindo |
| D-05 | Comentário velho: "o RHI da engine nao tem compute" | `assets/shaders/hlsl/ssao.hlsl:2` (já registrado no processo 120) | Engana quem lê o shader | Doc mentindo |
| D-06 | Aliasing só olha 18 bits | `gpu_renderer_end_passes.cpp:249` (`b < 18`) contra `kMaxImages` = 32 | Imagem nova no bit 18 ou acima some do mapa de slots sem aviso | **Bug latente** |
| D-07 | Tabela de tamanhos do aliasing incompleta | `gpu_renderer_end_passes.cpp:239-241` define só bits 3, 4, 6, 7, 12, 13, 14 | Bits 5 (reflexo meia resolução), 9 a 11 (volumétrico) e 15 a 17 (upscale, FXAA, final) nunca aliasam | Memória desperdiçada (estimativa, não medida) |
| D-08 | `TOOL-E149` usado em dois erros diferentes | `gpu_renderer_end_passes.cpp:289` (plano inválido) e `bloom_pass.cpp:75` (bloom desligado). O CHANGELOG (`docs/referencia/CHANGELOG.md:320`) só cita a ordem | Quem lê o log não sabe qual falhou | Lei 37 (código único) |
| D-09 | Falha do transparente pula o pós-processo sem aviso | `gpu_renderer_end_passes.cpp:298` | Tela sem bloom, FXAA e PostFx sem explicação | Lei 136 |
| D-10 | Editor decide por backend, não por capacidade | `apps/editor/editor_api_init.cpp:84,117`; `editor_settings_rows.cpp:332`; `fsr_support.hpp:21,38,68`; `editor_settings_controller.cpp:90-92` | Cada backend novo obriga a caçar esses `if` | Acoplamento |
| D-11 | Leitura do quadro para CPU em GL espera a GPU | `diligent_resources.cpp:349, 376, 450` (`MAP_FLAG_NONE` quando GLES) e o uso por quadro em `editor_render_scene.cpp:701-702` | Em OpenGL a viewport pode travar a cada quadro que sai para a CPU. **Não medido** | Gargalo provável |
| D-12 | Presença em GL: cópia extra e estado GL fora do cache | `gl_window_target.hpp:56,59` (`glDisable`/`glEnable` de sRGB no meio do fluxo Diligent); `diligent_device.cpp:85` | Um passe de tela cheia a mais por quadro, e estado que o Diligent não sabe | Custo e risco (não medidos) |
| D-13 | Cache de bytecode da Light Prism só em D3D12 e Vulkan | `lightprism_bridge.cpp:23` | Em OpenGL, a Light Prism recompila todos os shaders a cada inicialização (estimativa de atraso, não medida) | Gargalo de arranque |
| D-14 | Céu decidido pelo editor, e o zero-copy depende disso | `editor_api_init.cpp:190` (bloqueio "skybox drawn by CPU"); `editor_render_scene.cpp:607-614` | Se o céu novo (033, 039) não for desenhado na GPU, a viewport cai no caminho lento | Dono errado |
| D-15 | Campo `maxIndirectDraws` sem consumidor | `rhi.hpp:255`, `diligent_device.cpp:215` | Valor enganoso (1 no Vulkan) sem efeito | Campo morto |
| D-16 | Tamanho de heap dinâmico (CPU) cobra no Vulkan | `rhi.hpp:427-430` (padrão 32), `CMakeLists.txt:43` | "Space in dynamic heap is exhausted" se a engine usar muitos CBV por desenho. **Não verifiquei a contagem** | Risco a medir |

Registro: o processo 088 (`docs/processos/088_VULKAN_P99_RAM_E_ABERTURA.md:7`) já tem o BUG-386 (RAM de Vulkan 359 MB contra 251 MB em D3D12). Não reli o fechamento dele.

### 3.3 O que falta no RHI para os recursos da Light Prism

| Falta | Quem precisa | Bloqueia | Solução proposta |
|---|---|---|---|
| Textura 3D (dimensão de profundidade) | LUT de cor (032); VXGI (042) | LUT 3D: 032 cai para curva 1D sem LUT (como decidido). VXGI: 042 fica desligado em todos os backends até existir | Acrescentar `depth` e `dimension` a `TextureDesc`, com `Texture3D` no Diligent (`diligent_resources.cpp`) |
| Textura em array | Camadas (038, t24, t25, t28); atlas de terreno (030) e de impostores (028) | Hoje usam atlas 2D, com limite de quantidade | Acrescentar `arraySize` a `TextureDesc`. Enquanto isso, atlas 2D com margem (como os planos já escrevem) |
| Cópia de textura com array, cubo e 3D | Sonda móvel (037) e cópias de vista | Cubo (037) precisa de cópia de face | Generalizar `copyTexture` (`diligent_resources.cpp:307`) para cubo e array |
| Compute com saída por imagem de armazenamento | Exposição (040), sombra de contato (031), SSGI (043), VXGI (042) | Com compute indisponível, usa-se pixel shader (plano 040 já prevê) | Nada a adicionar. Confirmar `supportsCompute` por backend antes de liberar |
| Capacidades por nome (não por enum de backend) | Editor (D-10) | Ramos espalhados | Ver M-04 |
| Limite de texturas por estágio em GL | Camadas (038) e terreno (030) | Não conferido | Consultar o limite do driver; desligar com aviso se passar |

### 3.4 O que cada recurso faz no OpenGL (modo de 4.3 do Diligent)

Legenda: **roda** (mesmo caminho); **degrada** (roda com qualidade ou passo menor, com aviso); **desliga** (não roda, com `TOOL-xxx`).

| Nº | Recurso | OpenGL | Motivo |
|---|---|---|---|
| 024 | Rugosidade | roda | Textura e leitura em PS; t7 |
| 025 | Penumbra do sol | roda | Só amostragem (PS) |
| 026 | Halo | roda | PS |
| 027 | Desfoque de movimento | roda, se `motionTexture()` existir em GL | Confirmar que o `runMotionVectors` roda em GL (não li o caminho) |
| 028 | Impostores | roda | Bake com alvo de render; `discard` no lugar de `SV_Depth` (plano 028 já prevê) |
| 029 | Animação de vértices (VAT) | roda | Textura em VS (GL 4.3 aceita) |
| 030 | Terreno triplanar | roda com atlas 2D | Sem array |
| 031 | Sombra de contato | roda | PS |
| 032 | Correção de cor sem LUT | roda | Curva 1D |
| 033 | Céu HDRI | roda | `.hdr` é lido na CPU |
| 034 | Pintura em RT | roda | Alvo de render |
| 035 | Cor de vértice | roda | Atributo de vértice |
| 036 | Decalques | roda | G-buffer com MRT |
| 037 | Sonda de reflexo | roda com cubo | `isCube` existe |
| 038 | Mistura de materiais | roda até o limite de texturas do driver, depois **desliga** com aviso | Limite não conferido |
| 039 | Céu e atmosfera | roda | LUT em PS |
| 040 | Exposição automática | roda (PS ou compute) | Compute existe em GL 4.3 |
| 041 | Raios de luz | roda | PS |
| 042 | VXGI | **desliga** com aviso | Sem `Texture3D` no RHI |
| 043 | SSGI | roda | PS com histórico |

---

## 4. O que está fora do lugar e deve mudar antes dos recursos

Cada item tem motivo concreto e diz o que quebra se não mudar. Lei 13: `gpu_renderer.hpp` está em **1169** linhas (folga 31), e `apps/editor/editor_state.hpp` está em **exatamente 1200** (folga 0). Código novo vai em arquivo próprio.

| ID | Mudança | Motivo concreto | O que quebra se não mudar | Ordem |
|---|---|---|---|---|
| **M-01** | Aliasing: trocar `b < 18` por `RenderGraph::kMaxImages`; completar a tabela de tamanhos (bits 5, 9 a 11, 15 a 17) ou marcá-los como "sem alias" de propósito | D-06 e D-07 | 041 (bit 18), 027 (bit 18) e os demais novos entram sem aliasing e sem aviso; a VRAM cresce | **Antes do primeiro lote** |
| **M-02** | Registro de passes da cauda: uma tabela com nome, flag de entrada, `declare`, `run`, bits de imagem e tamanho. `planFrame`, gating e nomes saem dela | D-14 do processo 120 e seção 2.4; cinco pontos por passe | Cada passe novo toca `frame_graph.hpp`, `frame_graph.cpp`, `gpu_renderer_end_passes.cpp` e `gpu_renderer.hpp` (que está quase cheio) | **Antes do lote 2** (026) |
| **M-03** | Dono único da `PostFxCB` (`postfx.hpp:35`): um struct com campos reservados, `static_assert` de tamanho e dono nomeado | 026, 032 e 040 acrescentam campos no fim; o Seeker já notou a colisão | Dois planos escrevendo no mesmo struct; cbuffer desalinhado | **Antes do lote 1** |
| **M-04** | Capacidades no RHI: `supportsTexture3D`, `supportsTextureArray`, `supportsCopyCube`, `supportsCopyArray`, `supportsGpuReadbackAsync`, e tirar as checagens de backend do editor (D-10) | D-01, D-02, D-10, D-11 | Editor continua caçando `if (backend == ...)`; 042 e 038 não sabem se podem ligar | Antes de 038 e 042 |
| **M-05** | Dono do céu no `engine/render`: `skySource` (`solid`, `hdri`, `atmosphere`) decidido pelo render, não pelo editor (`editor_render_scene.cpp:607-614`) | D-14. O zero-copy (`editor_api_init.cpp:190`) só funciona se o céu novo for desenhado na GPU | 033 e 039 deixam a viewport no caminho lento; o editor decide o céu, que é dado do jogo | Antes de 033 |
| **M-06** | Corrigir o falso "falha do transparente encerra o pós" (D-09): retornar erro com `TOOL-xxx` e seguir com o resto | Lei 136 | Falha silenciosa; tela sem pós | Com M-02 |
| **M-07** | Códigos de erro únicos: `TOOL-E149` no plano (`end_passes:289`) e um novo `TOOL-E1xx` no bloom (`bloom_pass.cpp:75`); atualizar o CHANGELOG | D-08 | Log ambíguo | Com M-02 |
| **M-08** | Limpar comentários velhos (D-03, D-04, D-05) e o campo `maxIndirectDraws` (D-15) | Documento que mente | Quem lê o RHI é enganado | Junto de M-04 |
| **M-09** | Medir antes de decidir o leitor de GL (D-11): `readbackAsync` em GL bloqueia? | Se bloqueia, a viewport trava em GL | Gargalo não medido em GL | Medição antes de 027 |

Mudanças que **não** são necessárias agora: trocar o `RenderGraph` por um grafo único (opção C), mudar o caminho do Vulkan (não há defeito confirmado de Vulkan no quadro além de D-16 a medir), e mover a Light Prism para dentro do render (ela já tem ponte em `lightprism_bridge.cpp`).

---

## 5. Onde encaixa cada recurso que falta

### 5.1 Tabela por recurso

Custos: "est." = estimativa de ordem de grandeza, em 1920x1080 e na RX 6500 XT, não medida. Memória: cálculo de formato (RGBA16F = 8 B/pixel; RGBA8 = 4 B/pixel). Fase: **cauda** (dentro do grafo) ou **cabeça** (fora do grafo).

| Nº | Recurso | Fase e passe | Dados de entrada | Arquivo novo proposto | Custo est. (ms) | Memória est. | Depende de | Conflito |
|---|---|---|---|---|---|---|---|---|
| 040 | Exposição automática | Cauda: passe de redução antes do PostFx | `out_` (tela cheia), cadeia de mips | `engine/render/src/exposure_pass.cpp` | 0,05 a 0,15 | 1x1 R16F + cadeia de 1/4 (≈ 0,3 MiB) | nada | PostFxCB (M-03) |
| 032 | Correção de cor sem LUT | Cauda: dentro do PostFx | `out_` | nenhum (campos em `postfx.hpp`) | ≈ 0 extra | 0 | M-03 | PostFxCB com 026 e 040 |
| 026 | Halo (dispersão) | Cauda: modo novo do Bloom | `lit`, `glow_`, `kHaloA/B` (meia resolução) | `engine/render/src/halo_pass.cpp` | 0,1 a 0,3 | reusa kHaloA/B (4,0 MiB cada) | M-02 | PostFxCB (campos) |
| 041 | Raios de luz em pós | Cauda: depois de `Volumetric` | `lit`, sombra do sol, `sunVisTex_` | `engine/render/src/light_shafts_pass.cpp` | 0,2 a 0,5 (meia resolução) | 2 imagens meia (8,0 MiB) | M-01 (bit 18), M-02 | Volumétrico (mesmo tipo de dado) |
| 027 | Desfoque de movimento | Cauda: depois de `Screen`, antes de Bloom | `lit`, `motionTexture()` | `engine/render/src/motion_blur_pass.cpp` | 0,3 a 0,6 | 1 imagem cheia (15,8 MiB), aliasável | M-01, M-02, medição de GL (M-09) | Ordem da cauda |
| 031 | Sombra de contato (tela) | **Cabeça**: escreve no buffer de visibilidade do sol | `depth_`, `gbuf_` normais | `engine/render/src/contact_shadow.cpp` | 0,2 a 0,4 | **0 extra**: reusa `sunVisTex_` | prepasso (já pronto) | `dispatchSunVis` (`:369`); ver 5.3 |
| 036 | Decalques em malha | **Cabeça**: entre o prepasso e o G-buffer | malhas de decalque, `depth_` | `engine/render/src/decal_pass.cpp` | 0,2 a 0,6 | G-buffer existente | M-02 (para a cabeça: ver 2.4) | G-buffer; normal em `rt1.xy` |
| 035 | Pintura de vértices | **Cabeça**: atributo `ATTRIB4` | malha com cor | `engine/render/src/vertex_color.cpp` | ≈ 0 | +4 B por vértice | nada | `ATTRIB4` (cor ou peso, decisão do 038) |
| 034 | Pintura em render target | Primeiro passe (antes do prepasso), `PaintPass` | textura de pintura | `engine/render/src/paint_pass.cpp` | 0,05 a 0,2 por pintura | 1 textura por material pintado (ex. 1024² RGBA8 = 4,0 MiB) | M-04 (textura) | t2 e bit 10 |
| 024 | Rugosidade | Material: textura do grafo resolvido (Etapa A) | textura, mapa do projeto | `engine/render/src/material_maps.cpp` | ≈ 0 na tela | 1 canal por material | M-03 não se aplica; bit 8 de `packShadowAndSss` | t7; leitor de cluster (`engine_cluster_lighting.hlsli:36`) |
| 025 | Penumbra do sol (etapa 1) | Iluminação: PCSS no sol | mapas de cascata | nenhum (`engine_sun_shadow.hlsli`) | 0,3 a 0,8 | 0 | nada | `Csm.hpp` (biblioteca Light Prism) |
| 025 | Penumbra de ponto e spot (etapa 2) | Iluminação | `Light.sourceRadius` até `PointShadowLightGPU.params[3]` | nenhum | 0,2 a 0,5 | 0 | etapa 1 | nenhum |
| 028 | Impostores octaédricos | Cabeça: entidades, por LOD 3 | atlas de impostores | `engine/render/src/impostor_pass.cpp` | 0,2 (uso); bake offline | **160 MiB** (plano 028) | `entity_cull.hlsl` e `EmCullCB` (params 0 a 3 em uso) | atlas 2D (sem array) |
| 029 | Animação de vértices (VAT) | Cabeça: VS de todos os estágios | textura de animação | nenhum | 0,1 a 0,4 | textura por malha | lista de VS (pbr, deferred, prepass, shadow, shadow_point, occluder) | t23; bits 9 e 13 a 22 |
| 030 | Mistura de terreno | Cabeça: material de terreno | atlas de texturas, `VoxelChunk` | `engine/render/src/terrain_blend.cpp` | 0,2 a 0,5 | 24 MiB (plano 030) | atlas | t29 a t31 |
| 033 | Céu HDRI | Pós-opaco: passe de céu (M-05) | `.hdr` (`stbi_loadf`) | `engine/render/src/sky_source.cpp` | ≈ 0,1 | cubo fp16: 512² = 12 MiB; 1024² = **48 MiB** | M-05 | Plano 120 diz 16 MiB; o cálculo dá 12 a 48 MiB |
| 037 | Sonda de reflexo móvel | Cabeça: bake de cubo por objeto | cubo 128² fp16 por sonda | `engine/render/src/probe_bake.cpp` | 0,2 a 0,5 por bake | ≈ 0,8 MiB por sonda | M-04 (cópia de cubo) | t26; função nova sai de `gpu_renderer.hpp` |
| 038 | Mistura de materiais | Cabeça: material com camadas | 3 albedos, máscara (4 conjuntos) | `engine/render/src/material_layers.cpp` | 0,1 a 0,3 | 112 MiB com 4 conjuntos (limite do Juiz) | M-04 (array); 035 | `ATTRIB4`; t24, t25, t28 |
| 039 | Céu e atmosfera | Pós-opaco: passe de céu (M-05) | direção do sol (`GlobalLight`) | `engine/render/src/atmosphere.cpp` | 0,3 a 0,8 | LUT pequena | M-05 | Céu do 033 |
| 042 | VXGI | Cabeça: GI, `giMode = vxgi` | voxels 256³ | `engine/render/src/vxgi_pass.cpp` | 2 a 4 (ordem de grandeza; não medido) | 256³ RGBA16F = **128 MiB** (plano diz 22 MiB; conferir) | M-04 (3D) e compute | `giMode` (decisão 3); desligado em GL |
| 043 | SSGI | Cabeça: GI em tela, `giMode = ssgi` | `gbuf_`, cor do quadro anterior | `engine/render/src/ssgi_pass.cpp` | 0,5 a 1,0 (meia resolução) | histórico cheio 15,8 MiB | `giMode` | `giMode` único com 042 |

Total de memória de tela (cálculo, 1920x1080): cada imagem cheia RGBA16F tem 15,8 MiB; meia, 4,0 MiB. Com aliasing bem feito, a cauda inteira cabe em poucas imagens cheias.

### 5.2 Passes e ordem final da cauda (com os recursos)

```mermaid
flowchart LR
  subgraph CAB["Cabeca (fora do grafo, ordem fixa)"]
    direction LR
    P1["Paint 034 (antes do prepasso)"] --> P2["Prepasso"] --> P3["Vetores de movimento"]
    P3 --> P4["Decalques 036"] --> P5["SunVis + contato 031"]
    P5 --> P6["DDGI / SSGI 043 / VXGI 042"] --> P7["AO"]
    P7 --> P8["G-buffer"] --> P9["Iluminacao"] --> P10["Forward"]
  end
  subgraph POS["Pos-opaco"]
    direction LR
    Q1["Emissao"] --> Q2["Ceu 033/039"] --> Q3["Transparente"]
  end
  subgraph CAU["Cauda (RenderGraph)"]
    direction LR
    R1["Sss"] --> R2["Screen"] --> R3["Particulas"] --> R4["Volumetrico"]
    R4 --> R5["Raios 041"] --> R6["Movimento 027"] --> R7["Bloom + halo 026"]
    R7 --> R8["Upscale"] --> R9["FXAA"] --> R10["Exposicao 040 e PostFx 032"]
  end
  P10 --> Q1
  Q3 --> R1
```

Nota: a ordem da cauda entre `Sss` e `Screen` é a da declaração (`frame_graph.cpp:30-37`). A ordem final só vale com aval do Arch do plano 03, como o processo 120 já exige.

### 5.3 Conflitos entre recursos

1. **Visibilidade do sol serve a dois recursos.** 031 (contato) e 041 (raios) querem uma visibilidade de tela. `sunVisTex_` (`gpu_renderer_end.cpp:369`, lido em `gpu_renderer_end_passes.cpp:114`) já existe. O plano 031 propõe uma imagem nova. **Minha proposta:** 031 grava em `sunVisTex_` (canal extra ou multiplica no mesmo canal), e 041 lê a mesma imagem. Ganho: zero imagem nova e um passe a menos. Custo: 031 passa a depender de `sunVisWanted`, que hoje é condicional (`:369`). Precisa de decisão do coordenador.
2. **Dois passes escrevendo no fim do `PostFx`.** 026, 032 e 040 acrescentam campos a `PostFxCB` (M-03). Um dono, um struct, um teste de tamanho.
3. **Chave de GI única.** `giMode` (042 e 043) convive com `probeGi` (`lighting.hpp:105`). A migração já está escrita nos planos. Não se liga mais de um.
4. **Bits de `packShadowAndSss`** (`entity_manager.hpp:118-128`): 0 recebe sombra, 1 a 6 perfil SSS, 7 recorte. Reservados: 8 (024), 9 (029), 10 (034), 11 (035), 12 (038), 13 a 22 (029, quadro de VAT), 23 livre. **Risco:** `engine_cluster_lighting.hlsli:36` compara `receiveShadow > 0.5`, que o bit 8 quebra. O plano 024 já tem o teste, e isso precisa passar antes de qualquer outro bit.
5. **`ATTRIB4`:** cor (035) ou peso (038), nunca os dois. Regra escrita no 038.
6. **Registradores de `pbr.hlsl`.** Tabela do processo 120 (dxc sobre o pré-processado): ocupados t0 a t6 e t8 a t22; livres t7 e t23 em diante. Reservado: t7 (024), t23 (029), t24, t25, t28 (038), t26 (037), t27 (034), t29 a t31 (030). Confirmar com `tools/shaders/check_bindings.py` antes de cada lote. Não rodei o script.
7. **Limite de imagens do grafo.** Com 18 bits em uso (0 a 17) e 32 possíveis, há 14 bits livres. Os recursos novos da cauda (041, 027, e talvez halo como imagem própria) pedem 2 a 3 bits. Cabe, desde que M-01 esteja pronto.
8. **Memória somada:** o plano 038 com 8 conjuntos daria 224 MiB, por isso o limite de 4 (112 MiB). VXGI com 256³ fica fora da meta.

### 5.4 Lugares reservados (partículas e nuvens, sem planejamento)

Só para o quadro ter lugar. O planejamento é do Arch do `docs/arch/024`.

- **Partículas (malha como corpo, volumétricas que não atravessam parede):** o passe já existe na cauda (`FramePass::Particles`, `frame_graph.cpp:39`). Reserva: um bit de imagem a partir do 18 para "partícula volumétrica", e a regra de que partícula lê `depth_` para não atravessar parede (já é o caso em `gpu_renderer_end_passes.cpp:324`).
- **Nuvens volumétricas no céu:** reserva de passe na cauda, entre `Volumetric` e `Bloom`, com bit próprio (19). Precisa de dado de céu (`skySource`, M-05) e de profundidade (`depth_`).
- **Instancing de malha para partículas:** `instance_batch.hpp` e `gpu_scene.hpp` já existem. Reserva: o lote de partículas usa o caminho de instancing, não um desenho por partícula.

---

## 6. Ordem em lotes (cada um cabe em uma build)

Regra: um lote por build, Release, editor fechado, `--parallel 5` no máximo. Cada lote tem pré-requisitos (mudanças da seção 4) e testes (seção 7).

### 6.1 Confirmação do primeiro lote

> **Substituído pela seção 4.1:** a ordem que vale é 032 agora e 040, 026 e 041 depois da M-10. O texto abaixo fica como registro.

**Confirmo a ordem 040, 032, 026, 041, com três correções:**

1. **040 e 032 entram juntos, no lote 1**, porque ambos mexem na `PostFxCB` e precisam de M-03 antes. Separar em dois lotes obrigaria a mudar o struct duas vezes.
2. **026 espera M-02.** Halo é modo novo do Bloom (usa `kHaloA/B`, `bloom_pass.cpp`), então entra como passo do registro, não como passe solto.
3. **041 espera M-01 (bit 18), e não depende de 040.** O Seeker disse que 041 depende de 040. Não encontrei dado em comum: a exposição entra no final (PostFx), e os raios entram antes do Bloom. A dependência real é de teste: a imagem de referência precisa de exposição fixa.

### 6.2 Lotes

| Lote | Conteúdo | Pré-requisito | Por que nesta ordem |
|---|---|---|---|
| **L0** | M-01 (aliasing com `kMaxImages`, tabela completa); M-07 (códigos); M-08 (comentários); teste novo de cobertura de tamanhos | nada | Protege a memória antes de qualquer bit novo |
| **L1** | M-03 (dono da `PostFxCB`); 040 exposição (GPU-only); 032 curvas de cor | L0 | Custo zero desligado; base do resto |
| **L2** | M-02 (registro de passes da cauda); M-06 (falha do transparente com erro); 026 halo como modo do Bloom | L1 | Registro muda a forma de adicionar passe; halo é o primeiro a usá-lo |
| **L3** | 041 raios de luz (bit 18; depois do Volumétrico; lê `sunVisTex_`) | L0 e L2 | Primeiro passe novo da cauda; testa o registro |
| **L4** | M-05 (dono do céu); 033 céu HDRI; M-09 medição de leitura em GL | L2 | Céu deixa de depender do editor; zero-copy fica livre |
| **L5** | 027 desfoque de movimento (bit 19); 031 contato (grava em `sunVisTex_`, na cabeça) | L3 e M-09 | Dois recursos de tela; 031 é a primeira mudança na cabeça |
| **L6** | 024 rugosidade (bit 8, e corrigir o leitor de cluster); 035 cor de vértice (bit 11); 034 pintura (bit 10, `PaintPass`) | L5; teste de leitor de cluster | Atributos de material; bits em ordem |
| **L7** | M-04 (capacidades de textura: 3D e array); 038 mistura de materiais (4 conjuntos); 030 terreno | L6 | Só depois de o RHI saber de array e de 3D |
| **L8** | 029 animação de vértices (bit 9; vários VS); 036 decalques (cabeça; comando de teste) | L6 | VAT muda todos os VS; decalque é a primeira cabeça nova |
| **L9** | 025 penumbra etapa 1 (sol) e etapa 2 (pontual e spot) | L5 | Mexe no sombreamento de sombra; medir antes |
| **L10** | 037 sonda de reflexo (`t26`, função em arquivo próprio) | L7 (cópia de cubo) | Precisa de cópia de cubo |
| **L11** | 039 atmosfera (sol pelo `GlobalLight`) | L4 | Mesmo passe de céu do 033 |
| **L12** | 028 impostores (LOD 3, atlas de 160 MiB) | L7 e medição do `em_sync` | O mais pesado de memória |
| **L13** | 043 SSGI (`giMode`) | L5 e aval do Arch do plano 08 | Um GI por quadro |
| **L14** | 042 VXGI | M-04 (3D) e compute | Só em Vulkan e D3D12; em GL fica desligado com aviso |

Os planos 025 (etapa 2), 042 e 028 têm gate de tempo. O de 028 e o de 042 só começam depois de medição real. Nenhum recurso entra sem número medido no lote dele (lei 74).

---

## 7. Testes que provam cada lote

Todos os lotes seguem: `python tools/leis/check_laws.py` com saída 0; `python tools/testes/run_tests.py` no meio do lote; `--completo` ao fechar. Testes de render exigem os três backends (Vulkan, D3D12 e OpenGL) quando o recurso existir neles.

| Lote | Teste que **falha antes** (lei 47 e 56) | Prova de imagem | Prova de tempo de GPU | Prova de backend |
|---|---|---|---|---|
| L0 | Imagem no bit 18 sem spec de tamanho some do mapa de slots (hoje passaria) | `pass_snapshot_test` (doc 101) com `TOOL_RT_ALIAS=0` e `=1`: diferença 0 | `stats_.passes` do aliasing | Vulkan, D3D12, OpenGL |
| L1 | `PostFxCB` com tamanho diferente do esperado (`static_assert` e teste) | exposição fixa: imagem igual à de referência com o passe desligado; teste com cena clara e escura | tempo do passe de exposição (`GpuZoneScope`) | os 3 |
| L2 | `planFrame` com passe não registrado (hoje não é possível) | halo desligado: imagem igual; ligado: diferença só nas bordas de luz | tempo do passe de halo | os 3 |
| L3 | Raios com bit 18 sem aliasing (falha por M-01) | cena com sol atrás de objeto: raios visíveis; sem sol: imagem igual | tempo de raios | os 3 |
| L4 | Céu com `skySource=hdri` sem caminho na GPU (falha: zero-copy desligado) | viewport sem CPU de céu (`skyOnGpu_` verdadeiro) | medição de leitura em GL (M-09) | os 3 |
| L5 | Movimento com `motionTexture()` vazia | objeto em movimento borrado; câmera parada, sem borrão | tempo do passe; leitura em GL | os 3 |
| L6 | **Leitor de cluster com bit 8 ligado** (já exigido pelo 024): sombra recebida com bit 8 | rugosidade: mapa aplicado; sem mapa, igual | nenhum (só tela) | os 3 |
| L7 | Textura com array no RHI (falha antes de M-04) | camadas: 4 conjuntos renderizados; terreno com triplanar | cópia de array | os 3; GL com aviso se passar o limite |
| L8 | VAT: VS sem a textura de animação | vértice se mexe em todos os VS (pbr, deferred, prepass, shadow) | custo do VS por malha | os 3 |
| L9 | Penumbra com `sourceRadius` zero (deve igualar a sombra dura) | sombra com penumbra; sombra sem penumbra igual ao antigo | tempo do PCSS | os 3 |
| L10 | Cópia de cubo (falha antes de M-04) | sonda: reflexo acompanha o objeto | tempo do bake | os 3 |
| L11 | Atmosfera com `elevation` 2, 55 e 90 (já no plano 039) | céu nos três ângulos | tempo do passe | os 3 |
| L12 | `SV_Depth` (não existe em shader; teste antes do shader) | impostor igual à malha de referência | 0,2 ms de uso e 160 MiB de atlas medidos | os 3 |
| L13 | `giMode` com `probeGi` antigo (migração) | cena antiga abre com DDGI | tempo do SSGI | os 3 |
| L14 | VXGI com 3D ausente: deve desligar com aviso | cena com vazamento de luz; sem vazamento | 2 a 4 ms reais | Vulkan e D3D12 |

Testes de arquitetura que entram no L0 (novos):

- Cobertura: todo bit de `ImageBit` usado tem spec de tamanho ou marca "sem alias" explícita (teste novo em `tests/`).
- Código de erro único: `TOOL-E149` aparece em um só lugar (grep de teste).
- Dono único: cada campo de `PostFxCB` tem um comentário com o dono; `static_assert` de tamanho.

---

## 8. O que eu NÃO verifiquei

- **Nada foi compilado, testado nem rodado na tela.** Não rodei `check_bindings.py`, `build_glsl.py --check`, `shader-parity` nem o `pass_snapshot_test`.
- **Nenhuma medição.** Todos os números de ms e MiB são estimativas de ordem de grandeza. Os de VXGI (2 a 4 ms, 128 MiB) são os que mais precisam de conferência.
- **Caminho de OpenGL em execução.** Não confirmei que `Features.ComputeShaders` vale na máquina do João. D-11 (leitura bloqueante em GL) e D-13 (cache de LP) são hipóteses de código, não medidas.
- **Contagem de CBV por desenho** (D-16). Não contei. Não sei se o heap de 32 MiB basta.
- **`textureFor` (cache de textura de céu)**, `runMotionVectors` em GL, e `renderTransparentPass` (retorno em caso de falha) não li por inteiro.
- **Limite de texturas por estágio em GL** (038 e 030): não consultei.
- **Web:** não pesquisei técnicas nesta rodada. As referências dos planos 024 a 043 (Kawase, Lagarde, Hillaire, McGuire, Preetham, Crassin) continuam não abertas.
- **Dois números do processo 120 não batem com o cálculo:** cubo HDRI (16 MiB no plano contra 12 a 48 MiB por formato) e VXGI (22 MiB contra 128 MiB para 256³ RGBA16F). Não sei qual é a configuração do plano.
- **`docs/arch/DESCOBERTAS.md` não foi atualizado.** A regra do Arch manda registrar cada descoberta ali, mas o pedido do coordenador foi "não edite nenhum outro arquivo". Os achados D-01 a D-16 ficam para o coordenador autorizar o registro.
- **Partículas e nuvens** não foram planejadas: só o lugar no quadro (seção 5.4).

---

## Como reverter

Este documento é o único arquivo criado. Para reverter, apague `docs/arch/023_QUADRO_RENDER_GRAPH_E_RECURSOS_LP.md`. Nenhum código, shader, CMake, teste ou documento foi alterado.

## 4.1 M-10: cena em HDR

**Fato conferido:** a cena é LDR antes da cauda. A curva roda dentro da iluminação (`pbr.hlsl:490`, `deferred_light.hlsl:238`), sem opção de desligar, com padrão ACES (`lighting.hpp:175`, `:457-460`). O alvo `color_` é `RGBA8_SRGB` (`gpu_renderer_init.cpp:47`), então valor acima de 1 é cortado na escrita.

**1. Quem lê ou escreve a cor e supõe cor já com curva**

| Passe | Arquivo:linha | Efeito hoje |
|---|---|---|
| Iluminação diferida e PBR | `deferred_light.hlsl:238`; `pbr.hlsl:490` (Unlit `:486-487` sem curva) | aplicam a curva; alfa do PBR vira máscara de céu (comentário em `:490`) |
| Céu | `skybox.hlsl:76` | linear, sem curva |
| Emissão | `pbr.hlsl` `EmissionPS` → `glow_` (R11G11B10F, `gpu_renderer_resources.cpp:439`) | HDR, fora de `color_` |
| Partículas | `particles.hlsl:316-341` (`SoftClampHdr`, `:53`) | comprime o HDR ao escrever no LDR |
| Volumétrico | `volumetric.hlsl:206`, `:363` | soma luz linear numa cor LDR |
| SSR, reflexo por raio, LP | `ssr.hlsl:220`; `rt_lightprism.hlsl:612-616` lêem `Src` | misturam sobre cor cortada |
| SSS | `sss_separable.hlsl:106` lê `Src` (t3) | borra cor cortada |
| Bloom | `bloom.hlsl:14` (limiar lê `Src`); `:90` soma o halo sem limitar | limiar sobre cor cortada |
| FXAA | `fxaa.hlsl:7,79` | LDR, correto |
| PostFx | `postfx.hlsl:61-62` (`SampleSrgb`, depois `Grade.x`, depois `saturate`) | exposição aplicada depois da curva e cortada |
| FSR 1, espelho, sonda | `fsr1.hlsl`, `mirror.hlsl:57`, `editor_render_helpers.cpp:215-250` | **não li** o alvo ou a curva |
| Leitura CPU e zero-copy | `diligent_resources.cpp:380` (bytes sRGB); `editor_render_scene.cpp:701`; `editor_api_init.cpp:170` | entregam LDR; testes comparam bytes |
| Formato | `colorFmt_` (`gpu_renderer_init.cpp:47`) alimenta o aliasing em `gpu_renderer_end_passes.cpp:240` (`kFull`, `kScreen`, `kLit`) | uma variável muda os três |

Alfa de `color_` é lido em `pbr.hlsl:452-466`, `fxaa.hlsl:79`, `sss_separable.hlsl:106`, `postfx.hlsl:127`, `volumetric.hlsl:363`. Qualquer opção que perca o alfa quebra essas cinco.

**2. Comparação** (1920x1080; memória por formato; banda com 144 GB/s de pico público da RX 6500 XT, 64 bits, e 50 a 70% efetivo; **tudo estimativa, não medido**)

| Opção | Memória por alvo cheio | Banda extra | Serve a 026, 040, 041? | Problema |
|---|---|---|---|---|
| A. RGBA16F, curva num passe único no fim da cadeia HDR | 15,8 MiB (hoje 7,9) | +16,6 MB por passe de tela cheia; 8 passes: +133 MB; **0,6 a 1,9 ms** (pior caso) | sim, os três | banda e memória (~+24 MiB com 3 alvos) |
| B. R11G11B10F + alfa em R8 separado | 7,9 + 2,0 = 9,9 MiB | +2 B/px por passe; **0,3 a 0,5 ms** | sim | plano de alfa separado; precisão menor |
| C. RGBA8 com ganho antes da curva | 7,9 MiB | 0 | não | valor acima de 1 não existe; halo e raios seguem cortados |

**3. Recomendação: A.** É a única que deixa 026, 040 e 041 corretos. Se a medição mostrar que o custo de banda não cabe, a alternativa é B com alfa separado. C fica descartada porque não guarda valor acima de 1.

Passos (imagem igual à de hoje com tudo desligado):
- P0: flag `hdrScene` no `Globals.qualityFlags`, padrão desligado. Nada muda.
- P1: `TonemapPass` novo, sem ser chamado com a flag desligada. A curva segue em `pbr.hlsl:490` e `deferred_light.hlsl:238`.
- P2: flag ligada: `color_`, `outFull_`, `ssr_` em RGBA16F; iluminação sem curva; `TonemapPass` aplica curva, ganho (040) e máscara de céu, e escreve RGBA8_SRGB. A máscara é `w == 0` do G-buffer (convenção de `volumetric.hlsl:39` e `particles.hlsl:35`); **não confirmei** que o G-buffer grava `w = 0` no céu.
- P3: bloom soma o halo no HDR antes da curva (muda a imagem onde há emissivo; é o efeito pedido).
- P4: ganho de exposição sai de `postfx.hlsl:62` e vai para o `TonemapPass`.
- P5: 040 lê o HDR. P6: `SoftClampHdr` de partículas sai só com a flag ligada.

**4. Testes:** `pass_snapshot_test` (doc 101). P0 e P1 bit a bit iguais ao baseline com `TOOL_RT_ALIAS` 0 e 1. P2 com tolerância (máximo 2/255 fora de emissivo; média até 0,5/255). Cena só com céu: bit a bit igual. Cena com emissivo acima de 1: hoje satura, com HDR não satura (teste que falha antes, lei 47). Leitura CPU em bytes sRGB igual com a flag desligada. Os 3 backends. Tempo do `TonemapPass` por `GpuZoneScope`.

**5. Quem espera M-10**
- **040 espera.** A exposição de hoje corta cor já cortada (`postfx.hlsl:62`); medir média em LDR dá valor errado.
- **026 espera.** O limiar do bloom lê LDR (`bloom.hlsl:14`); sem HDR o halo não tem realce de verdade.
- **041 espera.** Raios são luz linear somada; depois da curva ficam errados e cortam em 1.
- **027 não espera.** Desfoque é média; em LDR só perde energia de realces cortados. Pode seguir no lote 5.

**6. M-05 (dono do céu) contra M-10.** O céu de hoje é LDR sem curva (`skybox.hlsl:76`). Se o céu novo (033, 039) passar pela curva, a cor muda e a imagem deixa de ser igual. M-05 precisa definir `skySource` no render e uma marca de "sem curva" lida pelo `TonemapPass` pela convenção `w == 0`. A máscara de céu não deve voltar a ser alfa (hoje é alfa, `pbr.hlsl:490`, e alfa também é do material). HDRI (033) tem valor acima de 1 de verdade: se entra na curva ou não é escolha de arte do coordenador.
