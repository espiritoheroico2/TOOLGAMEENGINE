# 48. SSR híbrido (Light Prism) — plano técnico revisado

**Base revisada:** `especifica_o_t_cnica_arquitetura_de_reflexos_h_bridos_light_prism.md` (v1.0, fora do repositório).
**Escopo:** evoluir o SSR atual (`assets/shaders/hlsl/ssr.hlsl`) para um reflexo por tela com rugosidade, aceleração Hi-Z e fallback fora da tela, sem inventar infraestrutura que o motor não tem.

Legenda usada em todo o documento:
- **[V]** verificado no código (com caminho:linha).
- **[E]** estimativa minha; precisa de medição antes de virar decisão.
- **[P]** proposta de design; ainda não existe.
- **[NOVO]** item que o plano-base tratava como "já existente" e que na verdade precisa ser criado.

---

## 1. Resumo executivo

O plano-base parte de três premissas que o motor não satisfaz: (1) existe um "cache de radiância" da Light Prism; (2) o G-Buffer tem rugosidade e metálico; (3) a GPU filtra mips e texturas 3D "de graça". Nenhuma é verdadeira (seção 2). Isso muda a ordem do trabalho: o que o plano chamava de "Fase 1" depende de uma fase que ele nem listava (G-Buffer com material).

**O que fazer, em ordem de ganho/custo:**

1. **Medir antes de mexer** [P]: o prepasso não tem zona de GPU; só o SSR tem (`"ssr"`, `gpu_renderer.hpp:1433`). Criar a zona `prepass` e registrar o custo atual com `TOOL_GPU_TIMERS=1`. Custo: poucas linhas.
2. **Cortar trabalho inútil no SSR atual** [P]: hoje todo pixel com geometria traça, porque o Fresnel mínimo (0,04 × `Strength`) quase nunca fica abaixo do corte de 0,0001 (`ssr.hlsl:73-75`). Um corte de Fresnel/alcance e, depois da Fase 0, de rugosidade, evita a maior parte dos raios. Ganho: **provavelmente o maior por linha de código** [E].
3. **Fase 0 — material no G-Buffer** (rugosidade, metálico, flags de camada) empacotado no canal `z` do GBuf RGBA16F, com a normal em octaedro (xy). Sem MRT, sem alvo novo; custo de memória zero.
4. **Fase 1 — rastreio em meia resolução + upsample bilateral** sobre o marcador linear atual (sem Hi-Z ainda). Reduz os pixels rastreados a 1/4 [E].
5. **Fase 2 — pirâmide Hi-Z de mínimo** reaproveitando o padrão de `hiz_reduce.hlsl` (hoje de máximo e para oclusão). Troca a marcha de até 64 amostras + 6 bisseções por travessia hierárquica.
6. **Fase 3 — pirâmide de radiância (mips) para rugosidade**, com texturas separadas por nível (o RHI não expõe vista de mip nem sampler).
7. **Fase 4 — fallback fora da tela com a sonda que já existe** (atlas de cubemap do `pbr.hlsl`), com correção de paralaxe e mips. **O grid 3D do plano-base vira fase opcional condicionada a medição** (seção 5).
8. **Fase 5 — estabilização temporal**, só se o ruído justificar. Exige matriz do quadro anterior e não há vetores de movimento (seção 3.4).

**Ganho esperado:** não há número medido hoje. Os únicos números deste documento que não são estimativa são contas de memória. Tudo marcado [E] é hipótese a validar nos critérios de pronto de cada fase.

---

## 2. Estado atual verificado

### 2.1 Light Prism (`third_party/LightPrism`)

| Área | O que existe [V] | Usado pela engine? |
|---|---|---|
| Clusters de luz | `include/LightPrism/Cluster/*.hpp`, computes em `assets/shaders/lightprism/Cluster/*.compute.hlsl` (CullCount, CullFill, LightPrep, Scan), `Common/Cluster.hlsli`, `ClusterLighting.hlsli` | Sim (`pbr.hlsl` inclui `ClusterLighting.hlsli`) |
| IBL | `Ibl/Ibl.hpp`, `Common/Ibl.hlsli`: difuso SH9 + especular por cubemap pré-filtrado + LUT da BRDF (`docs/IBL.md`) | Sim (`pbr.hlsl` inclui `Ibl.hlsli`; `gpu_renderer.hpp:603`) |
| SSAO | `Post/Ssao.hpp`; a engine usa um port em pixel shader (`assets/shaders/hlsl/ssao.hlsl`) porque o RHI não tem compute de textura | Sim |
| Sombras | `Shadow/Csm.hpp`, `Vsm.hpp`, `CascadeCache.hpp`, `PlanarShadow.hpp`; `Common/Shadow.hlsli`, `PointShadow.hlsli` | CSM sim; VSM/planar não confirmados em uso |
| Ray tracing por software | `Rt/Bvh.hpp`, `RtEffects.hpp`, `Transfer.hpp` (PRT difuso), `Rt/ProbeGrid.hpp` (GI difusa SH9) (`docs/RAYTRACING.md`, `PHASE6.md`) | `Bvh` e `RtEffects` são incluídos por algum código da engine; **nada disso roda na GPU** (`supportsRayTracing()` é falso, `rhi.hpp:259-261`) |
| Neblina, SDF | `Volumetric/Fog.hpp`, `Sdf/Sdf.hpp` | Não usados pelo renderer |
| Honestidade da própria biblioteca | `PHASE6.md` e `OPTIMIZATIONS.md` declaram que o HLSL de RT/probes **nunca foi compilado nem rodou em GPU**; o passe de atualização dos probes de GI não tem HLSL | — |

**Flag `ssr` em `Quality.hpp`:** `third_party/LightPrism/include/LightPrism/Quality.hpp:17` declara `bool ssr = false;` e o tier High liga `ssr = true` (linha 49). **Não há implementação por trás**: a única outra ocorrência de "SSR" na biblioteca é `docs/RAYTRACING.md:75`, que lista "Hi-Z SSR" como **adiado** ("dependem de passes da engine"). O SSR que existe é da engine, controlado por `LightingSettings::ssr` (`engine/render/include/tool/render/lighting.hpp:78-83`), copiado para `FrameLightView` (linhas 181-183, 279-280) e **não** derivado de `QualitySettings.ssr`. Detalhe: `docs/planos/arquivo/47_BACKLOG_CONSOLIDADO.md:83` diz "sem símbolo de planar/SSR em gpu_renderer.hpp"; está desatualizado, o SSR já existe.

### 2.2 Renderer atual (`engine/render/include/tool/render/gpu_renderer.hpp`)

Ordem do quadro relevante [V]: sombras → prepasso (1115-1156) → SSAO + blur (1158-1180) → opaco (1254) → emissão → skybox (1371) → transparentes (1376) → partículas (1429) → **SSR** (1433) → bloom (1435) → FSR1 opcional (1440) → FXAA (1448).

- **Prepasso:** `prepass.hlsl` grava `float4(normalize(nView), depthView)` em `gbuf_` (RGBA16F, `gpu_renderer.hpp:528`), limpo com 0 (`w = 0` = sem geometria). Dois caminhos: legado (`VSMain`, instâncias de 64 B = só `world`, `ShadowInstanceGPU` em `gpu_renderer.hpp:77`) e Entity Manager (`VSMainEm`, lê `EmInstances` t1 e `VisIdx` t2). O prepasso roda se `ssaoOn_ || softWanted || ssrOn_` (linha 1120): **ligar o SSR força o prepasso**, que redesenha todos os opacos.
- **Alvos por tamanho de vista** (`resize`, 519-547): `color` (`colorFmt_` = **RGBA8_SRGB**, linha 217), `depth` D32F, `gbuf` RGBA16F, `aoRaw`/`ao` R32F, `bloomA/B` RGBA16F meia res, `out` (colorFmt_), `glow` RGBA16F, `ssr` (colorFmt_). Cache por `(w,h)` com despejo por idade (≤3 tamanhos). As vistas Scene e Game têm tamanhos próprios, então **todo alvo novo se paga por vista**.
- **Cor da cena é LDR:** o fim de `PSMain` em `pbr.hlsl` devolve `ToneMapACESFilm(color)` direto para o alvo RGBA8_SRGB. Não existe buffer de radiância HDR; a "radiância" que o SSR lê é a imagem já tonemapada.
- **SSR atual (`runSsr`, 1898-1909; `ssr.hlsl`, 133 linhas):** pixel shader em tela cheia, lê `GBuf` e `Src = color_`, escreve `ssr_`. Marcha linear em tela com `Steps` ≤ 64 (padrão 32, `lighting.hpp:81`), jitter IGN, teste de espessura (`Thickness + 2% da profundidade`), bisseção de 6 passos no primeiro acerto, descarte de face de trás, fade de borda e de alcance. Intensidade = Fresnel(F0 = 0,04) × `Strength`; **não depende de rugosidade/metálico** (o próprio cabeçalho admite, `ssr.hlsl:17`). O resultado é `lerp(base, hitCol, peso)`: substitui a cor, não soma só o especular.
- **Fallback fora da tela já existe, por outro caminho:** `pbr.hlsl` soma `IblEvaluateIrradiance(R) + ProbeReflection(R, rugosidade)` ao ambiente (`pbr.hlsl:268-270`). A sonda é um atlas RGBA8 3×2 faces de 128 px (`probe_atlas.hpp:15-18`), baked pelo editor (`editor_state.hpp:1561-1582`), **sem mips** (a rugosidade só atenua: `* saturate(1 - roughness)`, `pbr.hlsl:75`) e **sem correção de paralaxe**. Ou seja: quando o SSR erra, o pixel já tem IBL + sonda no `base`.

### 2.3 Respostas objetivas às perguntas da Tarefa 1

| | Resposta |
|---|---|
| (a) Buffer de radiância separado? | **Não.** A iluminação (clusters, sol/CSM, IBL, sonda, emissão, névoa, tonemap) é feita por objeto, no PBR, em uma passada forward que escreve direto em `color_` (RGBA8_SRGB, LDR). O "cache de radiância da Light Prism" do plano-base é **[NOVO]**: o mais próximo que existe é `color_` após o tonemap. |
| (b) G-Buffer tem rugosidade/metálico? | **Não.** `gbuf_` = normal de view (xyz) + profundidade linear (w). Rugosidade e metálico existem só na instância (`InstanceGPU.metallic/roughness`, `instance_batch.hpp:30-38`) e no PBR. |
| (c) Hi-Z / pirâmide de profundidade? | **Existe um Hi-Z, mas não serve ao SSR como está.** `hiz_reduce.hlsl` reduz por **máximo**, parte da profundidade dos **oclusores** (`occ_depth`), não do GBuf, é R32F com uma textura por nível e é para oclusão (`gpu_renderer.hpp:2333-2420`, `HizSet`, até 12 níveis). O SSR precisa de mínimo (mais perto) sobre a profundidade da cena. O padrão (pass de reduce, textura por nível) é reaproveitável; os dados não. |
| (d) Vetores de movimento / TAA? | **Nenhum.** `FrameCB` só tem `viewProj`, `view`, câmera e névoa (`gpu_renderer.hpp:68-74`): sem matriz do quadro anterior, sem jitter. O FSR1 é espacial. `engine/fidelityfx/include/tool/fidelityfx/fidelityfx.hpp:10` diz que o FSR4/frame gen "NÃO está ligado" por falta de motion vectors e jitter. |
| (e) MRT ou stencil no RHI? | **Nenhum dos dois.** `ICommandList::begin(target, depth, ...)` aceita um único alvo de cor (`rhi.hpp:136`); `PipelineDesc` tem um único `Format color` (linha 91). O stencil só existe como formato `D24S8` (linha 54); não há estado de stencil no pipeline. |
| (f) Flag `ssr` do `Quality.hpp`? | Declarada e ligada no tier High, **sem implementação** na biblioteca (ver 2.1). |
| (g) Camada de render até o prepasso? | **Não chega.** `RenderLayerComp::layerId` (`apps/editor/components.hpp:200`) é lido em `em_sync.hpp:348` e empacotado em `flags` do proxy (bits 8-13, `lid << 8`). Na GPU, só `entity_cull.hlsl:120-122` o lê (máscara de visibilidade da câmera e limiares de LOD, `CameraComp::layerMask` em `components.hpp:195`), a partir do buffer `Meta` (grupo, flags), que o `prepass.hlsl` **não** vincula. `VSMainEm` lê só `EmInstances[VisIdx[...]].world`. O caminho legado (`Draw`, `gpu_renderer.hpp:1655`) nem carrega camada. |

### 2.4 Formatos que o RHI realmente tem [V]

`rhi.hpp:54`: `RGBA8, RGBA8_SRGB, BGRA8, RGBA16F, R32F, D32F, D24S8, BC1_UNORM, BC4_UNORM, None` (mapeados em `engine/rhi_diligent/src/diligent_device.cpp:49-62`).

**Não existem** `R11G11B10F`, `R16F`, `RG16F`, `R8`, `RG8` nem textura 3D (`TextureDesc` só tem largura, altura, mips, formato, flags, `isCube`; `rhi.hpp:72`). `R11G11B10F`/`RGB9E5` só existem como *empacotamento em CPU* do IBL (`Ibl/Ibl.hpp:86-94`), não como formato de textura do RHI.

Limitações do RHI que mudam o desenho [V]:
- **Sem sampler:** "esta interface não expõe sampler (Load/texelFetch = Nearest)" (`rhi.hpp:97`). Não há filtragem bilinear/trilinear por hardware. O argumento da seção 2.1 do plano-base ("TMUs com filtragem nativa, O(1)") **não vale aqui**: bilinear = 4 `Load`s manuais; trilinear = 8.
- **Sem vista de mip nem UAV de textura no compute** (comentário de `hiz_reduce.hlsl:6`): cada nível da pirâmide é uma textura própria renderizada por pixel shader.
- Compute lê texturas só de cor/renderTarget e não lê D32F (`rhi.hpp:101-102`).
- **OpenGL (GLSL pré-gerado):** não há `ssr.ps.430.glsl` em `assets/shaders/glsl/` (só prepass, ssao, ssaoblur, fxaa etc.). O carregador de shader falha com `TOOL-E140` quando o `.430.glsl` não existe (`gpu_renderer.hpp:200-202`), então o SSR não funciona em OpenGL (a degradação exata para `ssrReady_ = false` é inferida, não testada). O EM/compute também é só `!gl` (linha 262).

---

## 3. Pré-requisitos (o que o plano-base assumia e não existe)

### 3.1 [NOVO] Buffer de radiância
Não há. Opções, em ordem de custo:
1. **Usar `color_` como está** (LDR pós-tonemap). Zero custo. Limite: highlights (sol, emissivos) saturam em 1,0, então reflexos de fontes fortes ficam fracos; mips borrados clareiam errado. Aceitável para o MVP; o bloom já usa `glow_` (RGBA16F) separado para o brilho.
2. **Fazer `color_` RGBA16F** e mover o tonemap para um passe final. Custo alto: toca todos os pipelines que escrevem `colorFmt_` (opaco, transparente, partículas, skybox, FSR1, FXAA, bloom), duplica a memória do alvo (4 B → 8 B por pixel) e mexe no caminho OpenGL. **Não recomendado nesta frente**; vira plano próprio se a qualidade LDR incomodar.
3. **Radiância de especular separada** (escrever só o especular num segundo alvo): exige MRT, que o RHI não tem. Descartado.

Decisão: **opção 1** para as fases 1-4. Custo [E]: nenhum código novo; a perda de qualidade é visual e deve ser avaliada na Fase 3.

### 3.2 [NOVO] Material no G-Buffer (Fase 0)
Pré-requisito do termo de rugosidade, da pirâmide de radiância (LOD por rugosidade) e do corte de trabalho. Proposta [P]:

- Manter `gbuf_` RGBA16F. Gravar a **normal de view em octaedro** em `xy` (2 canais; reconstrução em ~10 ALU), `w` continua sendo a profundidade linear, e **`z` passa a carregar o material empacotado**: `z = rhoQ + 16*metalQ + 64*flags`, com `rhoQ` = rugosidade em 4 bits (0-15), `metalQ` em 2 bits (0-3), `flags` em 2 bits (bit 0 "recebe reflexo", bit 1 "aparece em reflexos"). Máximo 255; inteiros até 2048 são exatos em half, e como o prepasso não usa blend, nada corrompe o valor.
- Por que não deixar `xyz` como está e alargar para RGBA32F: dobra a largura de banda do GBuf, que é lido pelo SSAO, blur e SSR em tela cheia. A normal em octaedro mantém o formato e o custo de memória.
- Origem dos dados: no caminho EM, `VSMainEm` já lê `EmInstances[...]` (160 B, mesma estrutura de `InstanceGPU`), onde `metallic` e `roughness` estão ao lado do `world`; basta passar como `nointerpolation` para o pixel shader. No caminho legado, a instância de prepasso tem só `world` (64 B); precisa crescer para incluir material (ou ir por cbuffer por lote). Custo de CPU/banda extra no legado: `prepassCpu_` passa de 64 B para 80 B por instância [E, a validar].
- **Impacto em quem lê o GBuf [V]:**
  - `ssao.hlsl` (`:39`, e o blur) e `ssr.hlsl` (duas leituras de normal) passam a decodificar octaedro.
  - **GLSL (OpenGL):** `assets/shaders/glsl/prepass.ps.430.glsl`, `prepass.vs.430.glsl`, `ssao.ps.430.glsl`, `ssaoblur.ps.430.glsl` são **gerados do HLSL** e precisam ser regenerados e testados em OpenGL, mesmo o SSR não existindo lá, porque o prepasso é compartilhado e o SSAO depende dele. Existe também uma cópia antiga `assets/shaders/prepass.hlsl` e `assets/shaders/ssao.hlsl` (fora de `hlsl/`); **não verifiquei qual a engine carrega em cada caminho** (ver seção 8).
  - Qualquer outro leitor de `gbuf_` (partículas com fade suave, `softWanted`, `gpu_renderer.hpp:1116-1118`): **não auditei todos**; fazer `grep` por `gbuf_` antes da Fase 0.
- Alternativa descartada: codificar em canais separados após ampliar o RHI para MRT. É a solução "limpa", mas é trabalho de backend Diligent em D3D12/Vulkan/GL para um ganho que o empacotamento já entrega.

### 3.3 Medição por passe
`GpuZoneScope` (`gpu_renderer.hpp:132`) já envolve SSR, SSAO, opaco, bloom, skybox, etc. **Faltam zonas** para o prepasso (só há `PassTimer` de CPU, linha 1135) e, nas fases novas, para cada sub-passe. Zonas de mesmo nome somam no quadro (`rhi.hpp:181-183`), então os sub-passes do SSR devem ter nomes próprios (`ssr_hiz`, `ssr_trace`, ...) e um total. Só funciona em Vulkan/D3D12 com `TOOL_GPU_TIMERS=1` (`BOOK.md`, "Referência herdada"; `rhi.hpp:276`); em OpenGL/D3D11 devolve 0.

### 3.4 [NOVO] Vetores de movimento (só para a Fase 5)
Não existem (2.3-d). Como obter, por custo:
1. **Reprojeção só de câmera, por pixel, a partir da profundidade** [P]: reconstrói a posição de view (já feito em `ViewPosAt`, `ssr.hlsl:39`), leva a mundo, projeta com a **matriz view-projection do quadro anterior**. Exige adicionar `prevViewProj` ao `FrameCB`/cbuffer do SSR (a CPU guarda a do quadro anterior; custo: 64 B e uma cópia). Não acerta objetos que se movem.
2. **Matriz anterior por objeto**: `InstanceGPU` só tem o `world` atual; guardar o anterior custa +64 B por instância (160 → 224 B) em cena persistente (plano 42 mira 1M objetos), mais banda no scatter do EM. Caro.
3. **Mitigação sem 2:** rejeitar histórico por diferença de profundidade/normal e *clamp* de vizinhança. Fantasmas em objetos móveis ficam limitados.

Decisão: opção 1 + 3. Opção 2 só se a Fase 5 provar necessária. Também **não há jitter de câmera**: o jitter do SSR (IGN por pixel, `ssr.hlsl:36`) é de raio, não de projeção, e não é afetado.

### 3.5 [NOVO] Seleção de camadas (quais objetos geram reflexo)
O prepasso não conhece a camada (2.3-g). Comparação para entregar um bit/máscara por pixel ao SSR:

| Opção | Mecanismo | Custo | Veredito |
|---|---|---|---|
| (i) Canal extra empacotado via dados de instância | Colocar o bit "reflete / aparece" no campo `pad` de `InstanceGPU`/`ProxyParams` (4º float da linha `metallic, roughness, receiveShadow, pad`, hoje sem uso [V]: `instance_batch.hpp:34`, `entity_manager.hpp` `ProxyParams`) e gravá-lo no `z` do GBuf junto do material (3.2) | **Zero memória, zero passe extra, zero leitura nova no EM** (o VS já lê a instância). Legado: precisa levar o material junto (já previsto em 3.2) | **Recomendada** |
| (ii) Segundo alvo (MRT) | Gravar material/camada em um alvo RGBA8 | Exige MRT no RHI (`begin` e `PipelineDesc` com um alvo só) nos backends Diligent; +memória e +banda | Descartada por custo de RHI; rever se o RHI ganhar MRT por outro motivo |
| (iii) Passe extra só dos objetos da camada | Redesenhar objetos da camada em outro alvo | Duplica vértices dos objetos escolhidos e um passe; precisa de depth test consistente | Descartada: paga geometria duas vezes para 1 bit |
| (iv) Camada dentro de `depth` (w) ou de `normal` | Roubar bits da mantissa de `w` ou do sinal de uma normal | Zero memória, mas corrompe profundidade (`w` é half: ~11 bits de mantissa, já grosseiro longe) ou a normal usada por SSAO/SSR | Descartada: acopla e degrada SSAO |

Detalhes da opção (i) — **implementada** (estado atual):
- A camada mora no `flags` do proxy (bits 8-13). O mapeamento camada → bits de reflexo é resolvido **na CPU** em `em_sync.hpp` e gravado em `texInfo.z` (bits 19-20) via `setProxyReflectionBits`.
- Correção ao plano original: `pad` **não** está livre. Ele guarda `uvTiling[0]` (usado pelo `pbr.hlsl`), então o bit não foi para `pad`. O `texInfo.z` (`packShaderInfo`) usa só os bits 0-18; o `pbr.hlsl` lê apenas esses bits, então os bits 19-20 são ignorados pelo sombreamento.
- `RenderLayerDef` ganhou `reflects` e `visibleInReflections` (padrão `true`), persistidos em `project.json` (`render_layers.hpp`). Interface: duas caixas na card da camada no Inspector.
- Mudar os bits de uma camada invalida os proxies: a assinatura da camada entra no `sigMr` e em `key[9]` do `emSyncScene`, que força sincronização completa.
- GBuf z: bit 6 = recebe reflexo (o SSR calcula o pixel), bit 7 = aparece em reflexos (acerto aceito; senão o raio atravessa o objeto). Caminho legado (sem camadas) grava 3.
- Verificação: selftest 454/0 em Vulkan, OpenGL e D3D12 (são 3 checks novos de camadas). Capturas: com todas as camadas ligadas, o diff contra a captura anterior é ruído de execução (~1.3k px); desligar "recebe" ou "aparece" na camada Default muda a saída de forma visível (12-14k px).
- Limite conhecido: a cena de teste tem reflexos fracos, então o efeito visual é pequeno ali. Validar em cena com reflexos fortes antes de aceitar a fase.

---

## 4. Arquitetura revisada por fase

Cada fase termina com o motor funcionando; nenhuma depende de uma posterior.

### Fase 0 — Material no G-Buffer + medição + corte barato
- Zonas de GPU (`prepass`, `ssr`) e baseline.
- Empacotamento da seção 3.2 e bit de camada da 3.5.
- No SSR atual: pular o raio quando `weight < limiar` (Fresnel × `Strength` × fator de rugosidade) e quando o pixel não recebe reflexo. Hoje o corte é 0,0001 e praticamente nada é cortado [V: `ssr.hlsl:74`].
- **Alternativa descartada:** manter normal em `xyz` e criar um segundo GBuf RGBA8 só de material. Exige MRT (não há) ou um segundo passe de geometria.

### Fase 1 — Meia resolução + upsample bilateral
- Rastrear em `w/2 × h/2` (1/4 dos pixels), saída RGBA8 (rgb = cor do acerto já borrada, a = confiança). O formato é `colorFmt_`/RGBA8: **não há R11G11B10F**.
- Upsample bilateral guiado por profundidade linear e normal (octaedro decodificado). Fica no passe de composição.
- Risco: bordas de objetos finos e o `edge`/`reach` por pixel; o upsample precisa de 4 vizinhos de GBuf (4 `Load`s RGBA16F por pixel de saída) [E: custo comparável ao ganho em cenas simples; medir].

### Fase 2 — Hi-Z de mínimo para o raio
- Pirâmide **de mínimo** da profundidade linear do GBuf (`w`); pixels com `w = 0` (céu) contam como "infinito" (o oposto da lógica de `hiz_reduce.hlsl`, que usa 1e30 para "sem oclusor").
- Fusão barata: o primeiro nível (1/2) lê direto `gbuf.w`, evitando copiar o nível 0 para uma textura R32F.
- Formato: R32F (já usado no Hi-Z de oclusão). Evita a imprecisão de half; o `w` do GBuf é half (RGBA16F): ~11 bits de mantissa, erro da ordem de 0,06 m a 100 m e 0,5 m a 1 km [E, aritmética de half; confirmar]. Isso limita o Hi-Z e o teste de espessura a longa distância, **independente de Hi-Z**, e já afeta o SSR atual.
- Travessia hierárquica estilo McGuire/Uludag: sobe de nível quando o raio não cruza o bloco, desce quando cruza. Mantém espessura, descarte de face de trás e bisseção final (3 passos em vez de 6 [E]).
- Reaproveitar: `hizPipe_`/`hiz_reduce.hlsl` como molde, `ensureHiz`-style com cache por tamanho e despejo por idade. Não reaproveitar os **dados** do Hi-Z de oclusão (máximo, oclusores).

### Fase 3 — Pirâmide de radiância e rugosidade
- Níveis 1/2, 1/4, 1/8, 1/16 de `color_` (o nível 0 é `color_`, sem cópia), texturas `colorFmt_` separadas, cada nível por um passe de filtro (tent 4×4 manual, 4-9 `Load`s [E]). Sem sampler, a amostragem trilinear entre níveis é manual.
- Seleção de LOD por rugosidade e distância percorrida (seção 5). Um acerto lê **um** nível (e opcionalmente interpola dois, 8 `Load`s).
- Alternativa descartada: reutilizar `bloomA_/bloomB_` como pirâmide: eles são alimentados por `glow_` (emissão) com *threshold* (`runBloom`, `bloomThrPipe_`), não pela cor da cena.

### Fase 4 — Fallback fora da tela: sonda com paralaxe (e só depois, grid)
- O pixel que errou o SSR já recebe IBL + sonda no `base`. A melhoria barata é na **sonda existente**: correção de paralaxe por caixa (AABB do ambiente do `LightProbeComp`) e níveis de mip no atlas para a rugosidade, em vez do atenuador `1 - roughness`. Mexe em `pbr.hlsl` (`ProbeReflection`) e no baker (`editor_state.hpp:1561-1582`). Custo [E]: baixo; atlas continua RGBA8.
- Transição SSR → fallback: hoje é `lerp(base, hitCol, peso)`, que já deixa o `base` (com sonda) no miss. Conferir se o fade de `edge`/`reach` (`ssr.hlsl:129-130`) basta antes de criar qualquer cache novo.
- **Estágio 3 do plano-base (grid 3D / proxy AABB): fase opcional condicionada a medição.** Motivos:
  - Não existe textura 3D no RHI [V]. Seria um atlas 2D de fatias com interpolação trilinear manual (8 `Load`s por consulta).
  - **Memória real:** 64³ = 262 144 voxels. A conta do plano-base (**1 MiB**) está certa **só para um formato de 4 B por voxel**, que o RHI não oferece. Com `RGBA8_SRGB` (4 B) são 1 MiB mas LDR/8 bits, com banding; com `RGBA16F` (8 B) são **2 MiB**, em atlas 512×512 (8×8 fatias de 64×64).
  - **Resolução efetiva:** 64 voxels cobrindo, p. ex., 64 m dão 1 m por voxel. Reflexo nítido (espelho) é impossível; serve só para reflexos muito foscos. Num mundo aberto o volume seguindo a câmera precisa ser re-injetado quando a câmera anda.
  - **Custo de escrita por quadro:** para "injetar" cor iluminada o grid precisa ser escrito por geometria (cada objeto rasterizado/projetado para fatias) ou por um passe sobre pixels do `color_` que fazem *scatter* para voxels; sem UAV de textura no compute (`hiz_reduce.hlsl:6`), isso é um pixel shader por fatia (64 passes de escrita sem *time-slicing*) ou um `StorageRW` buffer com atômicos que **não** foi validado neste RHI. Mesmo amortizado em fatias, é manutenção contínua. **Não há dado de quanto custa; medir antes.**
  - Fonte "cor iluminada" de objetos fora da tela: não existe (3.1); só há `color_` do que está na tela. O grid só conheceria o que já foi visto, com envelhecimento. É um problema de design aberto, não de implementação.
- **Proxy por AABB:** exige que a engine entregue AABB + cor média iluminada por objeto; a cor média por objeto não existe (a iluminação é por pixel no PBR). Descartado nesta frente.
- Critério para abrir o grid: medir, com as fases 0-4 prontas, quanto da tela cai em miss de SSR **e** é visivelmente errado com a sonda parametrizada.

### Fase 5 — Temporal (opcional)
- Só depois de medir o ruído da Fase 3 com IGN. Reprojeção de câmera por pixel (3.4), `85/15` do plano-base como ponto de partida, *neighborhood clamp*, rejeição por profundidade.
- Custo de memória: histórico + resolvido ≈ 2 × RGBA8 em resolução cheia [E].
- Alternativa que evita temporal: filtro espacial (já temos upsample bilateral) + mais passos.

---

## 5. Modelo matemático corrigido

Notação (corrige o conflito da seção 5.1 do plano-base, que usava $R$ para vetor de reflexo **e** para rugosidade):

- $N$ normal de view; $V = \text{normalize}(-P)$ vetor até a câmera; $P$ posição de view do pixel (camera na origem, olhando para $-z$, como em `ssr.hlsl`).
- $R_v = \text{reflect}(-V, N)$ vetor de reflexo.
- $\rho \in [0,1]$ rugosidade perceptual; $\alpha = \rho^2$ (convenção da Light Prism, `docs/CONVENTIONS.md`; mínimo 0,045).
- $m \in [0,1]$ metálico; $F_0 = \text{lerp}(0{,}04,\ c_{\text{alb}},\ m)$.

**1. Reflexo (corrigido):** $R_v = \text{reflect}(-V, N)$ (o plano-base escrevia $L_{\text{ref}}$, mesma coisa, mas colidia com a rugosidade $R$).

**2. Peso de confiança:** $W_{\text{ssr}} = W_{\text{borda}} \cdot W_{\text{alcance}} \cdot W_{\text{face}} \cdot W_{\text{espessura}}$, cada um em $[0,1]$. Hoje existem `edge` (borda) e `reach` (alcance) em `ssr.hlsl:129-130` e o descarte binário de face ($N_h \cdot R_v < 0$); `W_espessura` seria contínuo (hoje é binário).

**3. Mistura híbrida:**
$$C_{\text{refl}} = W_{\text{ssr}}\,C_{\text{ssr}} + (1 - W_{\text{ssr}})\,C_{\text{fb}}$$
onde $C_{\text{fb}}$ é, **na prática, o que o PBR já aplicou no `base`** (IBL + sonda). Por isso a composição final deve ser uma correção sobre o `base`, não uma soma:
$$C_{\text{out}} = C_{\text{base}} + W_{\text{ssr}}\;\mathcal{F}\;(C_{\text{ssr}} - C_{\text{fb,já presente}})$$
Como `base` não separa o especular, a implementação segue o `lerp` atual com peso $\mathcal{F}\,W_{\text{ssr}}$ [P: aproximação aceita; separar o especular exigiria MRT].

**4. Modulação física (corrigida):** o plano-base usava $F_{\text{schlick}}\cdot(1 - R\,k)$ com $k$ arbitrário. O PBR já usa *split-sum* com a LUT (`BrdfLutBilinear`, `pbr.hlsl:197`): $\mathcal{F} = F_0 A(N\!\cdot\!V,\rho) + B(N\!\cdot\!V,\rho)$. Usar a mesma LUT no SSR mantém consistência de energia com o IBL. Para metais, $F_0$ depende do albedo, que **não** está no GBuf [V]; aproximação [P]: usar a croma do `Src` do próprio pixel como tinta do metal, e $F_0 = 0{,}04$ para $m < 0{,}5$.

**5. LOD de radiância pela rugosidade e pela distância:** com $t$ a distância percorrida no mundo até o acerto e $d_h$ a profundidade linear do acerto, o ângulo do cone do lóbulo é $\theta \approx \alpha$ (aproximação; ajustar visualmente). O raio do cone no acerto é $w_h = 2\,t\,\tan(\theta/2)$ (metros). Em pixels: $w_{\text{px}} = w_h \cdot P_{11}\,H / (2\,d_h)$, e
$$\text{LOD} = \text{clamp}\!\left(\log_2(\max(1, w_{\text{px}})),\ 0,\ L_{\max}\right)$$
Espelho ($\rho \to 0$): LOD 0. Em RGBA8 LDR, mips altos clareiam pouco; ver 3.1.

**6. Hi-Z:** o nível $k$ guarda $\min$ da profundidade linear do bloco $2^k \times 2^k$ (pixels sem geometria = $+\infty$). A profundidade do raio interpola linear em $1/z$ na tela (como `ssr.hlsl:9`). Acerto no nível $k$ se $\text{zRaio}(\text{pixel}) > \text{zMin}_k$; então desce.

---

## 6. Orçamento de desempenho e método de medição

### 6.1 Memória (1080p, por vista; conta aritmética [V], escolhas [P])

Alvos que **já existem** por vista (1920×1080 = 2 073 600 px; bytes = px × bytes/px): `color` 8,3 MB, `depth` 8,3, `gbuf` 16,6, `aoRaw` 8,3, `ao` 8,3, `bloomA+B` 8,3 (meia res), `out` 8,3, `glow` 16,6, `ssr` 8,3 ≈ **91 MB (≈ 87 MiB)**, fora sombras e buffers de cena.

Acréscimos propostos (todos com formatos do RHI):

| Recurso | Formato | Conta | Tamanho |
|---|---|---|---|
| Material no GBuf (Fase 0) | (reaproveita `gbuf_`) | — | **0** |
| Saída do trace, meia res | RGBA8_SRGB (4 B) | 960×540 × 4 | 2,07 MB |
| Hi-Z mín. níveis 1/2…1/32 | R32F (4 B) | ≈ 1/3 × 1080p × 4 | ≈ 2,8 MB |
| Mips de radiância 1/2…1/16 | RGBA8_SRGB | ≈ 1/3 × 8,3 MB | ≈ 2,8 MB |
| Temporal (Fase 5): histórico + resolvido | RGBA8_SRGB | 2 × 8,3 | 16,6 MB |
| Grid 3D (opcional) 64³ | RGBA16F em atlas 2D | 262 144 × 8 | 2,1 MB (1,0 MB se RGBA8) |

Sem temporal: ≈ +7,7 MB (≈ +8%). Com temporal: ≈ +24 MB (≈ +26%). **Correção do plano-base:** "1 MB de VRAM para o grid" só vale em 4 B/voxel (R11G11B10F), que o RHI não tem; o resto do orçamento ficou por conta do formato LDR/RGBA16F.

Multiplicar por vistas abertas (Scene + Game no editor).

### 6.2 Tempo (metas a medir, **não medições**)

Metas propostas para 1080p em GPU de classe média, mirando um SSR completo ≤ ~1,6 ms de 16,6 ms [E, totalmente a validar; o custo atual é desconhecido]:

| Passe (zona de GPU) | Meta [E] | Observação |
|---|---|---|
| `prepass` (já existe, sem zona) | só medir | Hoje pago por SSAO/SSR; não deve crescer com o material no GBuf |
| `ssr_hiz` (pirâmide) | ≤ 0,15 ms | ~5 passes pequenos em R32F |
| `ssr_mips` (radiância) | ≤ 0,15 ms | Só se Fase 3 |
| `ssr_trace` (meia res) | ≤ 0,8 ms | Maior risco: divergência de laço por pixel |
| `ssr_upsample` (bilateral) | ≤ 0,2 ms | 4 leituras RGBA16F + 4 de cor por pixel |
| `ssr_temporal` | ≤ 0,2 ms | Só Fase 5 |
| `ssr_composite` | ≤ 0,15 ms | Pode fundir com upsample |

Decisão por regra: uma fase só é aceita se o total medido ficar dentro da meta **ou** se o ganho visual justificar o excesso com a aprovação do dono do projeto.

### 6.3 Método de medição
1. Backend Vulkan ou D3D12, **build Release** (um Debug do editor sobrescreve `Projeto Final/ToolEditor.exe` e derruba o FPS; ver memória do projeto sobre Release), `TOOL_GPU_TIMERS=1`, VSync desligado (`setPresentVsync(false)`).
2. Cena fixa e câmera fixa/órbita determinística: `--bench-frames N --bench-warmup N --bench-camera orbit` (`apps/editor/main.cpp:5`); o benchmark já acumula as zonas de GPU por quadro (`main.cpp:4202`, `5135-5158`).
3. Registrar média e p95 por zona após aquecimento. Atraso de ~2 quadros na resolução dos timestamps é esperado (`rhi.hpp:287-288`).
4. Ligado × desligado: `ssrOn_` e o prepasso separadamente, para separar o custo do prepasso (pago também pelo SSAO) do custo do SSR.
5. Repetir em 2 resoluções e com Scene+Game abertos; registrar a tabela no fim desta seção a cada fase.
6. Comparar imagem: capturas fixas (`--screenshot-tab`) antes/depois, para o critério visual.

---

## 7. Onde está o ganho: recomendações por relação ganho/custo

O SSR atual custa [V, por leitura do código]: por pixel com geometria, de 1 a 64 passos, cada um com um `Load` RGBA16F do GBuf (`Probe`, `ssr.hlsl:54-61`); no primeiro acerto, **6 bisseções** (cada uma com mais um `Load`) + 1 `Load` de normal + 1 de cor; laço dinâmico (`[loop]`) com saída por acerto, o que gera **divergência** entre vizinhos que acertam ou não. Mais: 1 `Load` de `Src` e 1-2 do GBuf por pixel antes de traçar.

| # | Ação | Ganho | Custo | Observação |
|---|---|---|---|---|
| 1 | Zonas de GPU (`prepass`, sub-passes) e baseline | habilita todo o resto | muito baixo | Sem isso, as metas da seção 6 não são verificáveis |
| 2 | Corte de raio por Fresnel/rugosidade/flag | alto [E] | baixo | O mínimo de peso é ~0,04 × `Strength`; um limiar entre 0,01-0,03 corta quase tudo em superfície voltada para a câmera. Verificar o visual em rasante |
| 3 | Menos bisseções e passos (padrão 32 → 16-24 com bisseção de 3-4) | médio [E] | muito baixo | Mudança de constante em `lighting.hpp` e `ssr.hlsl`; medir |
| 4 | Meia resolução + upsample (Fase 1) | alto [E] | médio | Reduz pixels rastreados a 1/4 |
| 5 | Material no GBuf (Fase 0) | habilita 2, 6, 7 | médio | Toca prepasso, SSAO, SSR e GLSL; memória 0 |
| 6 | Hi-Z de mínimo (Fase 2) | alto em longa distância [E] | médio-alto | Sem ele, o alcance fica limitado a 64 passos de tela |
| 7 | Mips de radiância (Fase 3) | qualidade (rugosidade barata) | médio | Sem sampler: filtros manuais |
| 8 | Fundir composição do SSR em outro passe (ver abaixo) | médio [E] | médio | Remove escrita+leitura de um alvo cheio |
| 9 | Sonda com paralaxe e mips (Fase 4) | qualidade fora da tela | baixo-médio | Aproveita a sonda que já existe |
| 10 | Temporal (Fase 5) | qualidade, reduz custo de amostras | alto | Sem vetores de movimento (3.4) |
| 11 | Grid 3D (opcional) | incerto | alto | Só com medição; ver Fase 4 |

**Passes que podem ser fundidos [P]:**
- A composição do SSR escreve um alvo cheio `ssr_` (8,3 MB) que o bloom/FXAA relê. Alternativa: o SSR escrever só o termo de reflexo (meia res, Fase 1) e **a composição somar na entrada do `bloomComp`** (`runBloom`, que já lê `postIn_`) ou do FXAA. Com o bloom desligado, o FXAA recebe a cor (`gpu_renderer.hpp:1432-1448`); o ponto de fusão deve ser o primeiro passe de tela cheia que sempre roda. Requer cuidado: FSR1 entra entre bloom e FXAA.
- SSR e SSAO leem o mesmo GBuf em tela cheia. Ambos podem ler o mesmo nível de meia resolução se o SSAO adotar meia res (a Light Prism já tem `ssaoHalfRes`, `Quality.hpp:27`; a engine usa SSAO em resolução cheia, R32F, `gpu_renderer.hpp:529-530`).
- Possível ganho fora do escopo, **a verificar antes de afirmar**: o passe opaco reabre `depth_` com clear (`gpu_renderer.hpp:1256`), então a profundidade do prepasso não é reaproveitada como Z-prepass do PBR; se fosse, o overdraw do shader pesado cairia. Não investiguei se isso é intencional.

**O que da Light Prism NÃO vale reimplementar para reflexos:**
- Clusters de luz e sombras: reflexo por tela lê **cor já iluminada**, não precisa reavaliar luz. Nada a reaproveitar além do que o PBR já usa.
- `Rt::ProbeGrid` é **GI difusa** (SH9) em CPU, sem HLSL de atualização: inútil para reflexo especular.
- `Rt::Bvh`/`RtEffects` rodam em CPU; um reflexo por BVH em GPU exigiria porte para compute + `supportsRayTracing`, fora do escopo.
- O que **vale** reaproveitar: IBL/LUT da BRDF (já em uso), `QualitySettings` como alavanca de preset (ligar SSR por tier de qualidade — hoje a flag `ssr` da biblioteca é ignorada), e o padrão de pirâmide do Hi-Z de oclusão.

---

## 8. Riscos e perguntas em aberto

1. **Precisão de `w` em half:** o GBuf guarda profundidade em float16. A longa distância, espessura e Hi-Z ficam imprecisos. Opção: gravar a profundidade também em R32F (outro alvo = MRT, não há) ou aceitar o limite. Pergunta: qual o alcance máximo útil do SSR (`ssrMaxDist` padrão 40 m)?
2. **Cor LDR:** reflexos de sol e emissivos ficam fracos. Aceitável? Se não, plano separado para HDR (3.1, opção 2).
3. **Dois SSAO/prepasso no repositório:** `assets/shaders/prepass.hlsl`, `ssao.hlsl` (cópia de 1218 B e 3343 B) e `assets/shaders/hlsl/prepass.hlsl`, `hlsl/ssao.hlsl`. Não confirmei qual cópia cada backend carrega nem se a duplicata é só legado. Necessário antes da Fase 0.
4. **Consumidores do `gbuf_`:** não auditados (SSAO, blur, SSR, partículas suaves). Precisam de checagem exaustiva antes de trocar a codificação.
5. **Caminho legado (sem EM):** precisa de material na instância do prepasso; o custo de CPU/banda no legado não foi medido.
6. **OpenGL:** SSR inexistente em GLSL; decidir se OpenGL fica sem SSR (documentado) ou se ganha porte. O prepasso compartilhado precisa ser regenerado de qualquer forma (3.2).
7. **Vistas múltiplas:** cada vista tem alvos próprios; o cache por tamanho (`targets_`, despejo ≤3) precisa abrigar os novos alvos (Hi-Z, mips, saída de meia res) sem vazar. Seguir `HizSet` e `destroyTarget`.
8. **Cena persistente/1M objetos (plano 42):** qualquer dado por instância novo (matriz anterior, flags) onera o scatter do EM. O plano evita isso (usa o `pad` existente).
9. **Qualidade do jitter por pixel:** o IGN troca faixas por grão, que sem temporal precisa de filtro espacial. Verificar antes de decidir pela Fase 5.
10. **Validação em GPU:** a Light Prism avisa que seu HLSL não foi compilado em GPU; não confiar nos `.hlsli` dela sem testar. Os shaders de reflexo novos devem compilar via o mesmo caminho do `ssr.hlsl` (HLSL → Diligent), com teste visual.
11. **FSR1/FXAA depois do SSR:** o upscale espacial pode borrar bordas que o SSR precisa; conferir a ordem na Fase 1.

---

## 9. Fases de implementação e critério de pronto

| Fase | Entrega | Critério de pronto |
|---|---|---|
| **0** | Zonas de GPU `prepass`/`ssr`; auditoria dos leitores de `gbuf_`; material + flags empacotados no `z` com normal em octaedro; bit de camada em `pad`; campo de camada em `RenderLayerDef`/`project.json`; corte de raio por Fresnel/rugosidade/flag | (a) Imagem do SSAO idêntica à anterior em capturas fixas (tolerância de decodificação); (b) o SSR com `flags` desligados pula os pixels; (c) GLSL regenerado e prepasso+SSAO funcionando em OpenGL; (d) baseline de ms registrado (6.3); (e) sem regressão nos testes existentes |
| **1** | Trace em meia resolução + upsample bilateral | (a) Sem halos visíveis em bordas de objetos finos em cena de teste; (b) `ssr_trace + ssr_upsample` menor que o `ssr` da Fase 0 em ms, com a mesma qualidade visual aceitável; (c) memória medida confere com 6.1 |
| **2** | Hi-Z de mínimo + travessia hierárquica | (a) Alcance maior que 64 passos sem custo proporcional; (b) mesma imagem que a Fase 1 em distâncias curtas; (c) `ssr_hiz + ssr_trace` dentro da meta de 6.2 ou justificado |
| **3** | Mips de radiância + LOD por rugosidade | (a) Rugosidade 0 → nítido; rugosidade alta → borrado crescente e monotônico; (b) uma leitura de cor por acerto (ou duas com interpolação), sem aumento de passos |
| **4** | Sonda com paralaxe e mips; ajuste da transição SSR→fallback | (a) Sem salto visível na borda entre SSR e sonda; (b) reflexo fora da tela posicionado corretamente em sala de teste; (c) decisão registrada: grid 3D abrir ou não, com os números medidos |
| **5 (opc.)** | Reprojeção de câmera + histórico | (a) Ruído reduzido sem fantasma notável em câmera em movimento; (b) rejeição de histórico em disoclusão; (c) custo dentro da meta de 6.2 |
| **6 (opc.)** | Grid 3D / fallback espacial | Só se a decisão da Fase 4 mandar; critério: ganho visual medido > custo medido de escrita por quadro |

Cada fase deve atualizar a tabela de tempos da seção 6 com as medições reais, e este documento com o que mudou.

---

## 10. Revisão após testes do dono (correções e nova técnica)

### 10.1 Diagnóstico dos sintomas relatados
| Sintoma | Causa | Estado |
|---|---|---|
| Ângulo de reflexo "falso" em caixas esticadas | Normais transformadas pela própria matriz de mundo. Com escala não uniforme (paredes finas e altas) a normal inclina e o Fresnel e a direção do raio saem errados. Também afetava a iluminação PBR | **Corrigido** (`WorldNormal`, transposta da inversa, em `pbr.hlsl` e `prepass.hlsl`). Fórmula conferida contra a inversa transposta em 1000 matrizes aleatórias (erro máximo 2e-15) |
| O chão "repete" a cena inteira | Reflexo espelhado nítido em qualquer rugosidade (o GBuf tinha a rugosidade mas o SSR não a usava) | **Corrigido em parte**: fator de brilho por rugosidade e raio estocástico em cone de abertura rough² |
| Reflexo some dependendo do ângulo | 32 passos cobriam o raio com ~25 px por passo; paredes finas eram puladas em ângulos rasos | **Corrigido em parte**: padrão subiu para 64 passos. Custo a medir |
| Partículas cortadas e "deitadas" | Partículas são sprites de câmera que não gravam profundidade. No reflexo, a cor vem do pixel de acerto, que pode já conter a partícula | **Limite conhecido**. Solução real exige reflexo planar (10.3) ou máscara de partículas |
| Metal e dielétrico iguais | Fresnel fixo em 0.04 | **Corrigido**: F0 = 1.0 quando o metálico do GBuf é alto (sem albedo, metal reflete tudo) |

Nota: a seleção de camadas de SSR (recebe / aparece em reflexos) já estava pronta na entrega anterior.

### 10.2 Light probe
Decisão pendente do dono: remover ou reaproveitar. Recomendação: **reaproveitar a sonda como fonte de reflexo fora da tela** (fallback do SSR, fase 4), porque a estrutura de atlas já existe. Se o dono preferir remover, os arquivos envolvidos são `probe_atlas.hpp`, o bloco de bake em `editor_state.hpp` e `ProbeReflection` em `pbr.hlsl`.

### 10.3 Espelho com dimensão espelhada ("mirror world") — proposta do dono
Não é reflexo planar: não há câmera extra. Os objetos próximos do espelho são **copiados** para uma dimensão espelhada (uma render layer própria, "Mirror dimension") com a transformação refletida pelo plano da face. Essa cópia é desenhada uma vez, pela câmera real, e só aparece através da janela do espelho.

Por que funciona (checado geometricamente): para um espelho plano, a imagem virtual de um ponto X é M(X), onde M é a reflexão pelo plano. A linha da câmera C até M(X) cruza o plano exatamente no ponto onde a luz refletida chegaria. Logo, renderizar M(S) com a câmera real dá a mesma imagem que renderizar S com a câmera refletida. Consequências:
- Cópias precisam de winding invertido (a reflexão troca a orientação), senão são renderizadas do lado de dentro.
- Mover ou destruir o objeto real = atualizar a cópia (uma matriz refletida; custo baixo).
- Culling: a cópia é culled pela janela do espelho, não pela câmera. Objetos reais fora da tela ainda têm cópia visível se a janela estiver na tela.
- Objetos distantes não são copiados. Uma **imagem baked** tirada no centro do espelho (cubemap, como a sonda) é colocada no fundo da dimensão. Sem paralaxe, o que é suficiente para o longe. Aqui a sonda de luz tem uso natural.
- Transição: copiado perto, baked longe, e fade entre os dois por distância.

Ponto técnico que o RHI atual exige (sem stencil e com um único depth): a janela não pode ser só "desenhar a cópia com depth test", porque a parede está na frente da cópia no depth. Caminho proposto (sem stencil):
1. Passe de espelho em alvo próprio (cor + profundidade, resolução da janela): desenha só as cópias da dimensão espelhada, com a câmera real.
2. Composição: onde o pixel principal é a própria face do espelho (depth da face), troca a cor pela cor do espelho; objetos reais na frente da face continuam por cima, porque a profundidade principal os coloca à frente.
3. Máscara do espelho (R8) gerada pela face, para recortar a janela e o fade de borda.

Modelo de dados proposto:
- Componente **Mirror** no objeto refletivo: lista de faces (todas ou selecionadas), raio de cópia, distância de corte (além dela entra o baked), intensidade e fade.
- Ao marcar um objeto como espelho, o sistema cria, por lado da face, um conjunto de cópias espelhadas (apenas objetos da render layer "copiável" dentro do raio). Mudou o objeto real, muda a cópia.

Custo estimado: uma passada extra de geometria para as cópias próximas (dobro das draw calls das cópias) mais uma composição em tela cheia por espelho. Número real só depois de medir.

Decisões do dono (registradas):
- **Divisão por distância:** SSR cobre o que está longe (sem custo de cópia); a dimensão espelhada cobre só o que está perto da parede.
- **Light probe fica** como fundo do espelho (parte "longe"), se for útil. Se não ficar bom, sai sem afetar o resto.
- **Modularidade:** espelho, cópias e probe são recursos separados, cada um com liga/desliga e fácil de remover (sem código espalhado pelo renderer).
- **Probe e "zoom" estranho:** a imagem baked é uma única amostra de um ponto. Sem correção de paralaxe, ao mover a câmera o conteúdo refletido não acompanha a geometria real e parece zoom ou deslizamento. A correção (projeção em caixa, com a posição e os limites da sala) é a pendência de "light probe" da seção 7 e é pré-requisito para o fundo do espelho.

Estado: **não implementado**. Fases sugeridas: M1 componente Mirror + cópias por transformação refletida (sem render, só dados e testes de posição); M2 passe de espelho em alvo próprio + composição; M3 baked distante com a sonda; M4 fade e troca com SSR. Critério de cada fase: medição de GPU zone e captura comparada.

### 10.4 Pesquisa usada
Nesta rodada não houve pesquisa web nova; as bases são: McGuire & Mara 2014 (tracejado por tela), Stachowiak 2015 "Stochastic Screen-Space Reflections" (raio em cone por rugosidade, usado em Frostbite e Unreal) e a matemática de normais por transposta da inversa. A biblioteca Newtoon citada antes é de física, não tem reflexo.
