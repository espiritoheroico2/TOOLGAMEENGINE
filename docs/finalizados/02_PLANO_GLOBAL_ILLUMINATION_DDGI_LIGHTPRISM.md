# Plano 02 — Evolução Arquitetural de Global Illumination (DDGI / Light Prism)

> **Arquivado em 23/12/2026, com aceite do usuário.** Texto histórico, não é fila de trabalho. O que ainda vale está no [plano 08](../planos/08_PLANO_GI_LIGHTPRISM_V2.md).

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - O DDGI em compute está ligado ao renderer (`third_party/LightPrism/include/LightPrism/Rt/DdgiVolume.hpp`, `engine/render/include/tool/render/gpu_renderer.hpp`). As caixas da Fase 2 em §5.2 ainda desmarcadas estão feitas por esse caminho (`Ddgi2`), como diz o §7.
> - Falta: filtro temporal de GI (`GiTemporal` não existe).
> - A evolução do GI passou para o [plano 08](../planos/08_PLANO_GI_LIGHTPRISM_V2.md).

**Projeto:** TOOL ENGINE  
**Status:** Onda 1 (Fase 1 Núcleo e Fase 3 Controles/Debug), Onda 2B (Suavização/Blur e Fim do Busy-Spin CPU no fallback) e Onda 3 (Fase 2 — `LP-GI 2.0` DDGI 100% GPU + Dual-Cascade Toroidal Clipmaps) concluídas; pendente apenas o filtro temporal `GiTemporal` (`GiHistory` + `MotionVectors`) na Fase 1  
**Continuação direta de:** `docs/planos/76_PLANO_GRAFO_DE_PASSES_E_GI.md` (Fase F3 / Q-194)  
**Escopo:** `third_party/LightPrism`, `assets/shaders/lightprism/Rt`, `assets/shaders/hlsl`, `engine/render/include/tool/render`, `apps/editor` e `tests`  
**Meta:** Eliminar popping em movimento de câmera, eliminar vazamento de luz e sombras blocadas, remover o gargalo e truncamento de 400k triângulos na CPU via DDGI 100% GPU com Dual-Cascade Toroidal Clipmaps e expor controles completos de qualidade e debug em `Settings > Advanced Light`.

---

## 1. Diagnóstico Completo e Causas Raiz Verificadas no Código

A inspeção direta do pipeline atual de Light Prism Probe GI (`third_party/LightPrism/src/Rt/ProbeGrid.cpp`, `assets/shaders/lightprism/Rt/ProbeGrid.hlsli`, `assets/shaders/hlsl/gi_probes.hlsl`, `engine/render/include/tool/render/gi_probes.hpp`, `apps/editor/gi_sync.hpp`) explica exatamente todos os sintomas observados em cena.

### 1.1 Popping abrupto ao mover a câmera

1. **Fade de borda acoplado à origem discreta `Grid.xyz` (`assets/shaders/hlsl/gi_probes.hlsl:41-44`):**
   - Em `GiMain`, o peso de borda é calculado por:
     ```hlsl
     float3 q = (p - Grid.xyz) / Grid.w;
     float3 edge = min(q, float3(Dim.xyz - 1u) - q) * float3(0.5, 1.0, 0.5);
     float weight = saturate(min(edge.x, min(edge.y, edge.z)));
     ```
   - A margem de atenuação vertical é de apenas **1 célula** (`1.0`), e toda a caixa de fade está ancorada em `Grid.xyz`.
   - Quando `GiProbes::setView` (`engine/render/include/tool/render/gi_probes.hpp:204-219`) detecta deslocamento `> 0.75 * spacing` e `GiProbes::Job::run` (`gi_probes.hpp:303-310`) chama `ProbeGrid::Recenter` (`third_party/LightPrism/src/Rt/ProbeGrid.cpp:370-389`), `Grid.xyz` salta instantaneamente por `±1 * spacing` (1 célula inteira). Como consequência, toda a fronteira visível de fade (`weight`) salta no espaço do mundo no mesmo quadro.
2. **Sondas de borda recém-roladas nascem com visibilidade gigante (`third_party/LightPrism/src/Rt/ProbeGrid.cpp:379, 406, 414-425`):**
   - Em `ProbeGrid::Recenter` (`resetBorder` e salto completo), `ResetProbe(probes_[si], si)` zera `offset = {0, 0, 0}`, `wallMask = 0` e `count = 0`.
   - Ao semear `shown_[si]` a partir da vizinha sobrevivente mais próxima (`nb.irr`), o código grava `shown_[si].m1[o] = 2.0f * d_.spacing` e `shown_[si].m2[o] = vd * vd`. Com `m1 = 2 * spacing` e `wallMask = 0`, qualquer sonda recém-criada na borda considera todo o raio de 2 células desobstruído até que os primeiros raios convirjam — causando **vazamento instantâneo de luz através de paredes** seguido de escurecimento brusco quando os raios fecham a parede.
3. **Salto de 0% para 100% na primeira publicação (`third_party/LightPrism/src/Rt/ProbeGrid.cpp:668-692`):**
   - Em `ProbeGrid::PackGpuSmooth`, quando uma sonda entra com `!s.has` (nova na borda ou recém-reativada após `dead`), as linhas `675-678` copiam `s.irr = p.irr` e `s.m1/m2` diretamente (peso 100%) em um único passo, sem rampa temporal de nascimento (`birthWeight`).
4. **Acoplamento de índice de armazenamento e throttle de 60 ms na CPU (`ProbeGrid.cpp:668-691` + `gi_probes.hpp:328-344`):**
   - `PackGpuSmooth` percorre `0..Count()-1` diretamente no array de armazenamento toroidal `probes_[i]` / `shown_[i]` (enquanto `PackImpl` nas linhas `698-702` remapeia via `CellToStorage(lx, ly, lz)`), além de ser disparado com orçamento `32` sondas por iteração (`grid.Update(bvh, env, 32)`) e publicação limitada a cada `60 ms` (`~16.6 Hz`) com `SmoothAlpha(dt, 0.18f)`. Durante movimento rápido da câmera, o recenter + atualização fatiada + publicação a 60 ms produz degraus discretos visíveis.
5. **Encolhimento cúbico do volume ao reduzir `probeGiSpacing` (`lighting.hpp:89`, `gi_probes.hpp:103`):**
   - A grade atual tem dimensão fixa `16 x 8 x 16` (`GiProbesDesc`). Reduzir `probeGiSpacing` de `2.0 m` para `1.0 m` reduz o volume coberto de `32 x 16 x 32 m` para `16 x 8 x 16 m` (**8× menor**), dobra a frequência de `Recenter` em deslocamento constante e traz geometria próxima ao observador para dentro da borda instável de fade.

### 1.2 Sombras estranhas de GI & Vazamento de Luz (Light Leaking)

1. **`ProbeGrid.hlsli` ignora completamente `wallMask` (`ProbeGrid.cpp:705` vs `assets/shaders/lightprism/Rt/ProbeGrid.hlsli:119-175`):**
   - Na CPU, `ProbeGrid::UpdateOne` (`ProbeGrid.cpp:278-301`) calcula a máscara de oclusão axial de 6 bits (`-X, +X, -Y, +Y, -Z, +Z`) entre sondas vizinhas, `ProbeGrid::Irradiance` (`ProbeGrid.cpp:542-563` no caminho `2x2x2` e `596-644` no fallback `4x4x4` B-spline) propaga alcançabilidade por flood-fill a partir da melhor sonda `bestC`, e `ProbeGrid::PackImpl` (`ProbeGrid.cpp:705`) empacota `pr.wallMask << 2` nos bits `2..7` de `dst[0]` (`r0.x`).
   - **Na GPU (`ProbeGrid.hlsli`), esses 6 bits nunca são lidos.** Tanto o loop `2x2x2` (`ProbeGrid.hlsli:119-134`) quanto o fallback B-spline `4x4x4` (`ProbeGrid.hlsli:138-175`) testam apenas `(r0.x & 3u) != 1u`. Em quinas e paredes finas (onde `wsum < kLowConf = 0.025f` dispara o fallback de até 64 sondas), sondas do lado iluminado da parede contaminam o lado fechado.
2. **Mapa de visibilidade `8x8` de baixa resolução angular (`ProbeGrid.hlsli:18, 35-52`):**
   - Com `kProbeOcta = 8` (apenas 64 direções por esfera) empacotado em `StructuredBuffer<uint4>` e decodificado manualmente em 4 taps (`ProbeMoments` + `ProbeHalf2` + `ProbeOctaWrap`), quinas próximas a aberturas apresentam sombras quadriculadas/blocadas e alta sensibilidade à discretização dos texels octaédricos.
3. **SH9 L2 sem janelamento espectral (`ProbeGrid.hlsli:55-69`, `ProbeUpdateSH.compute.hlsl:207-216`):**
   - `ProbeEvalSh` soma L0+L1+L2 com pesos brutos de convolução por cosseno e aplica apenas `max(e, 0.0f)`. Em transições bruscas (sol direto ou luz pontual intensa próxima a parede escura), o truncamento em ordem L2 gera fenômeno de Gibbs (*ringing*), produzindo halos escuros negativos ou manchas cromáticas em cantos.
4. **Subamostragem pontual do GBuffer e upsampling espacial sem histórico temporal (`gi_probes.hlsl:30, 33, 57-83`, `pbr.hlsl:300`):**
   - `HalfToFull(hp) = min(hp * 2, FullSize() - 1)` sempre lê o pixel superior esquerdo de cada bloco `2x2`, gerando aliasing geométrico em bordas finas e grades. `GiUpsample` realiza apenas filtragem espacial de 1 quadro e entrega `GiMap` direto ao `pbr.hlsl:300` (`GiMap.Load`), sem acumulação temporal bilateral para estabilizar variações residuais.

### 1.3 Execução pesada e truncada na CPU

1. **Tracing em 1 thread CPU, cópia de malhas em RAM e limite de 400k triângulos (`gi_probes.hpp:267-370`, `gi_sync.hpp:37-49, 147-207`):**
   - `GiProbes::Job::run` executa todo o `ProbeGrid::Update` e `Bvh::Build(BinnedSah)` em uma única thread com prioridade baixa (`SetThreadPriority(-1)`).
   - Exige duplicação de geometria em RAM (`GiMesh` via `Editor::giMeshOf`) e descarta qualquer triângulo acima de `GiProbesDesc::maxTriangles = 400000` (emitindo `TOOL-W157` em `gi_sync.hpp:206`).
   - Na cena Bistro (`mj2_rt`, cena `teste`), que possui **1.320.323 triângulos**, aproximadamente **70% da geometria é truncada**; paredes e tetos distantes deixam de existir na BVH da CPU, causando vazamento de céu em interiores e convergência lenta durante exploração da cena.
2. **Compute shaders GPU DDGI existentes ainda desconectados:**
   - O repositório já contém os três shaders de compute em `assets/shaders/lightprism/Rt/` — `ProbeTrace.compute.hlsl`, `ProbeRelocateClassify.compute.hlsl` e `ProbeUpdateSH.compute.hlsl` — bem como os buffers two-level BLAS/TLAS em `GpuRenderer` (`lpTlasNodes_`, `lpBvhNodes_`, `lpBvhVerts_`, `lpInst_`, `lpBvhMats_` em `engine/render/include/tool/render/gpu_renderer.hpp:4188-4189`), mas nenhum pipeline/dispatch conecta esses shaders ao grafo de renderização.

---

## 2. Arquitetura Alvo em 3 Fases (RTXGI / Majercik et al. 2019–2021)

```mermaid
flowchart LR
  subgraph F1["Fase 1: Correções de Estabilidade & Anti-Leak (CPU/Shader)"]
    CAM["Fade contínuo em Cam.xyz"] --> HYST["birthWeight 0->1 (~0.35s) + vis inicial 0.5*spacing"]
    HYST --> WM["wallMask 6-bit parity em ProbeGrid.hlsli"]
    WM --> SHW["SH9 Hanning/Lanczos + Bias adaptativo (Majercik 2021)"]
    SHW --> TBF["Checkerboard/MinDepth + Filtro Temporal Bilateral (GiMap)"]
  end

  subgraph F2["Fase 2: DDGI 100% GPU + Dual-Cascade Clipmaps"]
    TLAS["TLAS/BLAS ao vivo na GPU (0 cópias RAM, 0 cap 400k)"] --> TRACE["ProbeTrace.compute (amortizado por budget)"]
    TRACE --> RELOC["ProbeRelocateClassify.compute (+ wallMask GPU)"]
    RELOC --> UPD["ProbeUpdateSH.compute -> Texture2DArray 16x16 RG16F + SH"]
    UPD --> CASC["Dual-Cascade Toroidal (Near 1.0-1.5m + Far 4.0-6.0m)"]
    CASC --> EVAL["GiMain / GiUpsample / GiTemporal -> pbr.hlsl"]
  end

  subgraph F3["Fase 3: UI, Presets, Console & Debug"]
    UI["Settings > Advanced Light + Console + project.json"] --> F2
    DBG["Debug Modes: Off / Irr / State / WallMask+Fade"] --> EVAL
  end
```

### Fase 1 — Zero-Popping, Anti-Leak e Fidelidade Visual (Shaders + `ProbeGrid`)

Objetivo: corrigir os defeitos visuais e de popping nos dois caminhos (incluindo o fallback de CPU quando não houver suporte GPU compute/RT), estabelecendo a base matemática correta antes da migração para GPU.

1. **Fade de borda contínuo ancorado na câmera (`gi_probes.hlsl` + `GpuRenderer::GiGPU`):**
   - Expandir ou reutilizar campos do cbuffer `GiCB` (`gi_probes.hlsl:8-16` / `GpuRenderer::GiGPU` em `gpu_renderer.hpp:4376`) mantendo alinhamento de 16 bytes e `static_assert` atualizado.
   - Substituir o fade baseado em `Grid.xyz` discreto (`gi_probes.hlsl:41-44`) por uma função contínua ancorada em `Cam.xyz`:
     - Calcular a distância normalizada ao centro contínuo da grade ao redor da câmera: `float3 d = abs(p - Cam.xyz)`.
     - Definir meia-extensão útil garantida dentro da grade já recentrada (descontando a margem de segurança de 1 célula do snap de `originFor` e `0.75 * spacing` do gatilho de `setView`, ou seja, `halfReach = (float3(Dim.xyz) * 0.5 - 1.5) * Grid.w`).
     - Aplicar transição suave `smoothstep` uniforme nos 3 eixos sobre `fadeWidth = 2.0 * Grid.w` (eliminando o degrau vertical de `1.0` célula), garantindo que `weight` caia suavemente a `0` antes de alcançar as sondas de borda e **não se mova aos saltos quando `Grid.xyz` der snap em `Recenter`**.
2. **`birthWeight` temporal progressivo + inicialização conservadora na borda (`ProbeGrid.hpp`, `ProbeGrid.cpp`, `ProbeGrid.hlsli`):**
   - **Inicialização conservadora em `ProbeGrid::Recenter` (`ProbeGrid.cpp:379, 406, 424`):**
     - Ao criar/rolar sondas na borda, inicializar `m1` com valor conservador `0.5f * d_.spacing` (`m2 = m1 * m1`) quando não houver histórico válido, ou copiar/clamp-limitar a partir da vizinha sobrevivente mais próxima (`min(nb.m1[o], 1.0f * d_.spacing)`), evitando que uma sonda recém-nascida enxergue `2.0 * spacing` através de paredes.
   - **Rampa de nascimento (`birthWeight` `0 -> 1` em `~0.35 s`):**
     - Adicionar `float birthWeight = 0.0f` por sonda em `Shown` (`ProbeGrid.hpp:163-168`), resetado para `0.0f` em `ResetProbe` / `resetBorder` e avançado continuamente até `1.0f` ao longo de `0.35 s` (`min(1.0f, s.birthWeight + dt / 0.35f)`) após a sonda receber sua primeira amostra válida (`valid_[si] != 0`).
     - Remover o salto instantâneo em `ProbeGrid.cpp:675-678` (`!s.has` passa a inicializar `s.birthWeight = 0.0f` ou pequeno blend inicial com a vizinha e acelerar suavemente via `birthWeight`).
     - Empacotar `birthWeight` no canal hoje desperdiçado `sh[27]` (`r3.w` em `ProbeGrid.cpp:713-719` e `ProbeUpdateSH.compute.hlsl:256`, atualmente `0.0f`) e multiplicá-lo ao peso `tri * ProbeSeen(...)` em `ProbeGrid.hlsli`, garantindo que sondas novas nunca causem pop na entrada do volume.
   - **Consistência de índice e suavização em `PackGpuSmooth` (`ProbeGrid.cpp:668-691` + `gi_probes.hpp:333-344`):**
     - Garantir que `PackGpuSmooth` atualize `shown_` de forma consistente com os estados `valid_`/`dead` em índice de armazenamento `si` (verificando explicitamente reset de `birthWeight` quando `p.dead` limpa `s.has = false`), reduzir a latência de publicação de `60 ms` para `16–33 ms` enquanto `!done || smoothing` estiver ativo, e preparar a transição da histerese para GPU na Fase 2.
3. **Paridade completa de `wallMask` na GPU (`assets/shaders/lightprism/Rt/ProbeGrid.hlsli`):**
   - Ler `uint wallMask = (r0.x >> 2u) & 0x3Fu;` em `ProbeIrradiance` (`ProbeGrid.hlsli:111-177`).
   - Portar exatamente o flood-fill de 3 passos em `2x2x2` (`ProbeGrid.cpp:542-563`) a partir da sonda semente `bestC` (maior peso `tri * ProbeSeen`) e o flood-fill em `4x4x4` (`ProbeGrid.cpp:596-644`) para o fallback B-spline cúbico.
   - Qualquer sonda não alcançável sem atravessar uma parede marcada em `wallMask` tem seu peso zerado, eliminando o vazamento pelo fallback B-spline `4x4x4` em cantos fechados.
4. **Janelamento espectral SH9 (Hanning / Lanczos L1/L2):**
   - Aplicar filtro de janela de Hanning/Lanczos nas bandas SH (conforme Sloan 2008 / Majercik 2019) no momento da convolução/empacotamento ou avaliação (`ProbeEvalSh` em `ProbeGrid.hlsli:55-69`, `ProbeUpdateSH.compute.hlsl:207-216` e `ProbeGrid.cpp:255`):
     - `w(l) = sinc(l / w_order)` ou janela de Hanning `0.5 * (1 + cos(pi * l / w_order))` parametrizada (ex. L0 = `1.0`, L1 ≈ `0.85–0.90`, L2 ≈ `0.50–0.65`), suprimindo lóbulos negativos de Gibbs antes do `max(e, 0.0f)` e eliminando halos escuros em quinas de alto contraste.
5. **Bias adaptativo (Majercik 2021) + GBuffer representativo + Filtro Temporal Bilateral em `GiMap`:**
   - **Bias adaptativo (`ProbeGridParams` / `GiCB`):** substituir offsets fixos por escala dependente de `spacing`, ângulo rasante e orientação da vista (Majercik et al. 2021):
     - `bias = (0.2 * normal + 0.8 * viewDir) * (0.75 * minProbeDist) * ...` ajustado pelo fator configurável `normalBiasScale` / `viewBiasScale` e atenuado por `saturate(1.0 - abs(dot(N, V)))` em superfícies rasantes para evitar tanto auto-sombreamento quanto deslocamento excessivo para trás de paredes finas.
   - **Amostragem de meia resolução (`gi_probes.hlsl:30, 33`):** substituir o `HalfToFull` fixo no canto `(0,0)` do bloco `2x2` por seleção alternada em padrão checkerboard temporal `(frameIndex & 1)` ou seleção pelo texel mais representativo de profundidade/normal do bloco `2x2`, preservando arestas finas no upsampling.
   - **Filtro temporal bilateral em `GiMap`:** introduzir histórico `GiHistory` reprojetado via vetores de movimento (`MotionVectors` já previstos no MRT do prepass em `docs/planos/76_PLANO_GRAFO_DE_PASSES_E_GI.md` F2/Q-191) com rejeição bilateral por profundidade (`|z - zPrev| / z`), normal (`dot(N, NPrev)^8`) e neighborhood clamping `3x3` em meia resolução antes do `GiUpsample`, estabilizando ruído residual e micro-oscilações durante movimento.

---

### Fase 2 — DDGI 100% GPU End-to-End & Dual-Cascade Toroidal Clipmaps

Objetivo: mover todo o ciclo de vida das sondas para a GPU sobre a geometria completa da cena (eliminando a thread CPU, cópia `GiMesh` em RAM e o teto `maxTriangles = 400000`) e adicionar cobertura em duas cascatas sem pop.

1. **Integração dos compute shaders DDGI no `GpuRenderer` / `RenderGraph`:**
   - Conectar os 3 compute shaders existentes em `assets/shaders/lightprism/Rt/` ao `GpuRenderer`:
     1. `ProbeTrace.compute.hlsl`: traça `ddgiRaysPerProbe` raios por sonda contra a hierarquia two-level já existente na GPU (`TlasNodes` = `lpTlasNodes_`, `BvhNodes` = `lpBvhNodes_`, `BvhVerts` = `lpBvhVerts_`, `BvhInst` = `lpInst_`, `BvhTriMat` = `lpBvhMats_`) + `g_PointLights` / `g_SpotLights`, com fallback/opção de `TraceRayInline` (DXR / Vulkan RayQuery) via interface comum de raio quando `rtBackend` usar hardware RT.
     2. `ProbeRelocateClassify.compute.hlsl`: classifica sondas internas/backface (`> 25%` backfaces -> `kProbeFlagDead`), reloca sondas coladas a superfícies frontais (`< 0.2 * spacing`, respeitando folga oposta e `<= 0.45 * spacing`), e executa o teste axial de 6 raios curtos para atualizar os 6 bits de `wallMask` diretamente na GPU em sondas recém-scrolladas/relocadas.
     3. `ProbeUpdateSH.compute.hlsl`: integra SH9 convoluído com janelamento L1/L2, atualiza `birthWeight` progressivo (`r3.w`) e calcula os momentos de visibilidade.
   - **Zero cópias RAM / Zero truncamento 400k:** como a GPU lê diretamente a TLAS/BLAS viva da cena (`lpTlasNodes_` / `lpBvhNodes_`), cenas como Bistro (1.320.323 triângulos) são traçadas integralmente sem `TOOL-W157` e sem bloqueio de CPU.
   - **Amortização por orçamento e rolagem toroidal na GPU:** utilizar `ddgiProbeOffset` e `ddgiProbeCount` (já presentes em `ProbeDdgiCB` de `ProbeTrace.compute.hlsl:15`) com fila prioritária:
     - Sondas recém-nascidas pelo wrap toroidal da câmera têm prioridade máxima (primeira amostra + `wallMask`), seguidas por atualização round-robin do restante do volume dentro do orçamento configurado (`probeGiBudget`, ex. `128–256` sondas/quadro para manter `<= 1.0 ms` a 1080p conforme Q-194 do `docs/planos/76_PLANO_GRAFO_DE_PASSES_E_GI.md`).
   - **Manutenção do fallback CPU:** `GiProbes` (`gi_probes.hpp`) permanece como fallback automático quando `probeGiBackend == CpuBackground` ou em dispositivos sem compute/BVH GPU (ex. OpenGL legado), usando as melhorias da Fase 1.
2. **Upgrade de armazenamento: de `8x8` buffer empacotado para `Texture2DArray` `16x16` `RG16F` com borda espelhada:**
   - **Problema atual:** `ProbeMoments` (`ProbeGrid.hlsli:35-52`) faz 4 leituras manuais em `StructuredBuffer<uint4>` (`8x8` texels), unpack `f16tof32` e `ProbeOctaWrap` em software.
   - **Solução RTXGI padrão:** armazenar os momentos de visibilidade `(m1, m2)` em uma `Texture2DArray` formato `RG16F` com **`16x16` texels úteis + borda octaédrica espelhada de 1 texel (`18x18` por camada/sonda ou atlas paginado 2D por cascata)**:
     - Borda espelhada preenchida ao final do `ProbeUpdateSH.compute.hlsl` garante continuidade exata nas costuras do octaedro.
     - `ProbeIrradiance` passa a ler momentos filtrados via **1 único `SampleLevel(LinearClamp, uvw, 0)` por hardware**, ganhando **4× mais resolução angular** (256 direções vs 64) com menos instruções de ALU e sombras muito mais limpas em quinas e batentes.
     - A irradiância continua em SH9 compacta (`f16` / `RGBA16F` ou `R11G11B10F`) ou opcionalmente em `Texture2DArray` `8x8` (`10x10` com borda) `R11G11B10F` (alinhado à restrição de largura de banda de 64 bits citada no `docs/planos/76_PLANO_GRAFO_DE_PASSES_E_GI.md`).
3. **Dual-Cascade Toroidal Clipmaps (Cascata Perto + Cascata Longe):**
   - **Cascata 0 (Near — Alta Definição):** `spacing` configurável de `0.75 m` a `2.0 m` (padrão `1.25 m`, resolução `16x8x16` ou `24x12x24` -> cobre `20–36 m` ao redor da câmera para interiores, móveis e contato fino).
   - **Cascata 1 (Far — Cobertura Ampla):** `spacing = NearSpacing * 3.5` (ou `4.0–6.0 m`, mesma contagem de sondas -> cobre `~80–150 m` para ruas, fachadas e iluminação de pátio).
   - **Endereçamento toroidal 3D na GPU:** a posição de armazenamento `(sx, sy, sz)` é `(coord + scroll) mod dim`, evitando cópia de memória quando a câmera anda — apenas as fatias novas na borda são invalidadas e priorizadas no budget.
   - **Inter-cascade blending contínuo:** `GiMain` amostra a Cascata 0 usando o fade contínuo ancorado em `Cam.xyz` da Fase 1; onde `wNear < 1.0`, mistura suavemente com a Cascata 1 (`lerp(irrFar, irrNear, wNear)`), e somente na borda externa da Cascata 1 faz blend para o IBL ambiente / `probeGiMinAmbient`. Isso elimina definitivamente o trade-off "spacing pequeno = alcance curto e muito popping".

---

### Fase 3 — Controles Expandidos de Qualidade, Debug, Console & Persistência

Todos os controles ficam agrupados na seção **`Global illumination (light probes)`** de **`Settings > Advanced Light`** (`apps/editor/editor_settings_controller.hpp:776-783`), serializados no bloco `render.lighting` do `project.json` (`apps/editor/project.hpp:618, 663-666`) e espelhados no console (`apps/editor/console_settings.hpp:86-90`, `apps/editor/console_features.hpp:143`).

#### 3.1 Tabela de Parâmetros (`tool::LightingSettings`, UI, `project.json` e Console)

Os campos atuais (`lighting.hpp:86-90`) são mantidos com seus nomes e padrões para retrocompatibilidade de projetos existentes (`probeGi = false` em projetos legados), expandidos com os novos controles abaixo:

| Controle na UI (`Settings > Advanced Light`) | Campo em `tool::LightingSettings` | `FormId` (`editor_settings_controller.hpp`) | Tipo / Faixa / Opções | Padrão | Chave `project.json` & Console (`console_settings.hpp`) |
|---|---|---|---|---|---|
| `Global illumination without ray tracing` (ou `Global illumination (Probe DDGI)`) | `probeGi` | `kGi` (`3910`) | `bool` | `false` | `probeGi` / `feature.* gi.probes` |
| `GI Quality Preset` | `probeGiPreset` | `kGiPreset` (`3915`) | `Low (0)`, `Medium (1)`, `High (2)`, `Ultra (3)`, `Custom (4)` | `2` (`High`) | `probeGiPreset` |
| `Execution Backend` | `probeGiBackend` | `kGiBackend` (`3916`) | `Auto (GPU if supported) (0)`, `GPU DDGI (1)`, `CPU Background (2)` | `0` (`Auto`) | `probeGiBackend` |
| `Grid Resolution` | `probeGiGridPreset` | `kGiGridRes` (`3917`) | `16x8x16 (0)`, `24x12x24 (1)`, `32x12x32 (2)` (GPU DDGI; fallback `16x8x16` na CPU) | `1` (`24x12x24` GPU) / `0` (CPU) | `probeGiGridPreset` |
| `Probe Spacing (m)` | `probeGiSpacing` | `kGiSpacing` (`3912`) | `float` `0.75 .. 6.0` m (pareado a `1` ou `2` cascatas) | `1.5` (ou `2.0` legado) | `probeGiSpacing` |
| `Dual Cascades (Near + Far)` | `probeGiCascades` | `kGiCascades` (`3918`) | `int` `1` (Single) ou `2` (Near + Far) | `2` (GPU) / `1` (CPU) | `probeGiCascades` |
| `Rays per Probe` | `probeGiRaysPerProbe` | `kGiRays` (`3919`) | Dropdown `32`, `64`, `128`, `256` | `128` (High) | `probeGiRaysPerProbe` |
| `Probes / Frame Budget` | `probeGiBudget` | `kGiBudget` (`3920`) | `u32` `32 .. 1024` sondas/quadro | `192` | `probeGiBudget` |
| `Temporal Hysteresis` | `probeGiHysteresis` | `kGiHysteresis` (`3921`) | `float` `0.80 .. 0.98` (velocidade vs estabilidade) | `0.94` | `probeGiHysteresis` |
| `Indirect Light Intensity` | `probeGiIntensity` | `kGiIntensity` (`3911`) | `float` `0.0 .. 4.0` | `1.0` | `probeGiIntensity` |
| `Minimum Ambient Light` | `probeGiMinAmbient` | `kGiMinAmbient` (`3913`) | `float` `0.0 .. 1.0` | `0.2` | `probeGiMinAmbient` |
| `Normal Bias Scale` | `probeGiNormalBiasScale` | `kGiNormalBias` (`3922`) | `float` `0.25 .. 2.5` (multiplicador adaptativo) | `1.0` | `probeGiNormalBiasScale` |
| `View Bias Scale` | `probeGiViewBiasScale` | `kGiViewBias` (`3923`) | `float` `0.25 .. 2.5` (multiplicador contra vazamento em quinas) | `1.0` | `probeGiViewBiasScale` |
| `Wall-Mask Strictness` | `probeGiWallMaskStrict` | `kGiWallMask` (`3924`) | `float` `0.0 .. 1.0` (0 = desliga cutoff, 1 = estrito) | `1.0` | `probeGiWallMaskStrict` |
| `Visibility Sharpness` | `probeGiVisSharpness` | `kGiVisSharp` (`3925`) | `float` `1.0 .. 6.0` (expoente Chebyshev e rigor de `maxVisSigma`) | `3.0` | `probeGiVisSharpness` |
| `Debug Visualization Mode` | `probeGiDebugMode` (+ `probeGiDebug` espelho legado) | `kGiDebugMode` (`3926`) | `Off (0)`, `Irradiance Spheres (1)`, `Probe State (2)`, `WallMask & BorderFade (3)` | `0` (`Off`) | `probeGiDebugMode` (não persistido em cena, como `probeGiDebug`) |

#### 3.2 Definição dos Presets de GI (`probeGiPreset`)

Alterar qualquer parâmetro individual muda automaticamente `probeGiPreset` para `Custom (4)`. Presets prontos:

| Preset | Grid Resolution | Cascades | Spacing (Near) | Rays / Probe | Budget / Frame | Hysteresis | Atlas Visibilidade |
|---|---|---|---|---|---|---|---|
| `Low` | `16x8x16` | `1` | `2.5 m` | `32` | `64` | `0.90` | `8x8` (ou `16x16` RG16F se GPU) |
| `Medium` | `16x8x16` | `2` | `1.75 m` | `64` | `128` | `0.92` | `16x16` RG16F |
| `High` | `24x12x24` | `2` | `1.25 m` | `128` | `192` | `0.94` | `16x16` RG16F |
| `Ultra` | `32x12x32` | `2` | `1.00 m` | `256` | `320` | `0.96` | `16x16` RG16F |

Integração com `applyGraphicsPreset` (`apps/editor/project.hpp:495-530`):
- `Ultra Low` / `Low` / `Standard`: `probeGi = false` (inalterado).
- `High`: `probeGi = true`, `probeGiPreset = Medium` (ou `High`).
- `Ultra`: `probeGi = true`, `probeGiPreset = High`.
- `Ultimate`: `probeGi = true`, `probeGiPreset = Ultra`.

#### 3.3 Modos de Visualização de Debug (`Editor::drawGiDebugProbes` em `apps/editor/gi_sync.hpp:240-304`)

Evoluir `drawGiDebugProbes` para suportar os 4 modos em `probeGiDebugMode` (mantendo `probeGiDebug = (probeGiDebugMode != 0)` para compatibilidade com testes/console):
1. **`Off (0)`:** nenhuma esfera desenhada.
2. **`Irradiance Spheres (1)`:** comportamento evoluído das esferas coloridas avaliando SH9 completa na direção da normal da esfera (não apenas `c0` constante) para inspecionar direcionalidade e color bleeding.
3. **`Probe State (2)`:** codificação por estado operacional:
   - Verde/Azul: **Active** (verde = Cascata 0 Near, azul = Cascata 1 Far).
   - Amarelo/Ciano: **Relocated** (`offset` > 0; desenha segmento/seta da posição da grade até a posição relocada).
   - Vermelho escuro: **Dead** (`kProbeFlagDead`, dentro de geometria).
   - Laranja piscante/claro: **Unborn / Converging** (`birthWeight < 1.0` ou `!valid`).
4. **`WallMask & BorderFade (3)`:** desenha arestas vermelhas nos eixos bloqueados pelos 6 bits de `wallMask` entre sondas adjacentes e colore a casca externa conforme o fator contínuo de `BorderFade` ancorado na câmera, permitindo auditar vazamentos e bordas de cascata em tempo real.

---

## 3. Matriz de Arquivos Impactados (Guia de Execução)

| Fase | Arquivo | Responsabilidade da Mudança |
|---|---|---|
| F1 | `third_party/LightPrism/include/LightPrism/Rt/ProbeGrid.hpp` | `birthWeight` em `Shown`, parâmetros SH windowing + bias adaptativo em `ProbeGridDesc`, `ProbeGrid::SmoothAlpha`. |
| F1 | `third_party/LightPrism/src/Rt/ProbeGrid.cpp` | `Recenter` conservador (`0.5 * spacing`), `birthWeight` progressivo em `PackGpuSmooth` (empacotado em `r3.w`), janelamento SH9, correção de índice em `PackGpuSmooth`. |
| F1 | `assets/shaders/lightprism/Rt/ProbeGrid.hlsli` | Port do flood-fill 6-bit `wallMask` (`2x2x2` e `4x4x4`), leitura de `birthWeight` (`r3.w`), janelamento SH9, bias adaptativo Majercik (2021). |
| F1 | `assets/shaders/hlsl/gi_probes.hlsl` | Fade contínuo ancorado em `Cam.xyz` via `GiCB`, `HalfToFull` representativo/checkerboard, passe de acumulação temporal bilateral (`GiTemporal`) usando `MotionVectors`. |
| F1 | `engine/render/include/tool/render/gpu_renderer.hpp` | Campos extras de `GiGPU` (`static_assert`), recurso `GiHistory` e dispatch temporal antes de `GiUpsample`. |
| F1 | `engine/render/include/tool/render/gi_probes.hpp` | Redução do throttle de publicação de `60 ms` para `16–33 ms` durante transições e suporte a `dt` contínuo de `birthWeight`. |
| F2 | `assets/shaders/lightprism/Rt/ProbeTrace.compute.hlsl` | Conexão ao TLAS/BLAS vivo + interface de raio comum + suporte a cascata (Near/Far) e offset toroidal. |
| F2 | `assets/shaders/lightprism/Rt/ProbeRelocateClassify.compute.hlsl` | Classificação, relocação, geração de `wallMask` 6-bit na GPU e atualização de flags/estado para debug. |
| F2 | `assets/shaders/lightprism/Rt/ProbeUpdateSH.compute.hlsl` | Escrita em `Texture2DArray` `16x16` `RG16F` + borda espelhada `18x18`, janelamento SH9 e `birthWeight`. |
| F2 | `assets/shaders/lightprism/Rt/ProbeGrid.hlsli` + `gi_probes.hlsl` | Leitura `SampleLevel` em `Texture2DArray` `16x16` `RG16F` (1 tap hardware) + Dual-Cascade sampling + inter-cascade blending. |
| F2 | `engine/render/include/tool/render/gpu_renderer.hpp` | Criação dos PSOs/buffers GPU DDGI, agendamento amortizado (`ddgiProbeOffset`, `ddgiProbeCount`), zero `GiMesh` RAM quando GPU ativo, fallback CPU preservado. |
| F2 | `apps/editor/gi_sync.hpp` | Bypass de cópia `GiMesh` / BVH CPU quando backend ativo for GPU DDGI; passagem de parâmetros das 2 cascatas e leitura de diagnóstico para debug. |
| F3 | `engine/render/include/tool/render/lighting.hpp` | Novos campos de qualidade, bias, strictness, backend, budget e debug mode em `LightingSettings` (e `LightFrame`). |
| F3 | `apps/editor/editor_settings_controller.hpp` | Novos `FormId` (`3915..3926`) e linhas na seção `Global illumination (light probes)` de `addAdvancedLightRows` + `applyLightingFormRequest`. |
| F3 | `apps/editor/project.hpp` | Serialização/desserialização retrocompatível em `saveLightingSettings` / `loadLightingSettings` e atualização de `applyGraphicsPreset`. |
| F3 | `apps/editor/console_settings.hpp` / `console_features.hpp` | Registro das novas variáveis de console e comandos de preset/backend/debug. |
| F3 | `apps/editor/gi_sync.hpp` | Implementação dos 4 modos em `Editor::drawGiDebugProbes`. |
| Verif | `tests/test_gi_probes.cpp` + `apps/editor/selftest.hpp` | Testes unitários e de renderização (D3D12 e Vulkan) cobrindo F1, F2 e F3. |

---

## 4. Critérios Objetivos de Aceite e Protocolo de Verificação

Nenhuma fase é considerada concluída sem validação executada após o último build Release (`_CrtDbgReport` ausente), conforme o protocolo de `docs/planos/76_PLANO_GRAFO_DE_PASSES_E_GI.md`.

### 4.1 Testes Unitários (`tool_tests.exe`)

Executar `tool_tests.exe` cobrindo `tests/test_gi_probes.cpp` e novos casos de regressão:
1. **Inicialização conservadora e `birthWeight`:** após `ProbeGrid::Recenter`, sondas recém-criadas na borda iniciam com `m1 <= spacing` (nunca `2.0 * spacing`) e `birthWeight` sobe monotonicamente de `0.0` até `1.0` em `~0.35 s` sem salto no quadro 1.
2. **Paridade CPU vs GPU de `wallMask`:** em cena com parede fina separando sala clara e sala escura, `ProbeGrid::Irradiance` e o shader com `wallMask` ativo produzem diferença de vazamento `< 1%` mesmo quando o fallback B-spline `4x4x4` é acionado.
3. **Janelamento SH9:** projeção de fonte pontual/direcional forte + convolução com janela Hanning/Lanczos não gera valores negativos severos nem overshoot em direções opostas.
4. **Dual-Cascade Blend & Round-Trip JSON:** continuidade C0/C1 na fronteira da Cascata 0 para a Cascata 1; projetos antigos sem as novas chaves de `LightingSettings` carregam mantendo `probeGi == false` e valores padrão seguros, enquanto novas configurações sobrevivem ao round-trip completo.

### 4.2 Testes Integrados do Editor (`ToolEditor.exe --selftest`)

Executar `ToolEditor.exe --selftest` em **D3D12 e Vulkan** (`apps/editor/selftest.hpp:3573-3675`):
1. Manter verdes todos os checks existentes de Probe GI (compilação de pipelines, sala fechada bloqueando céu, `probeGiMinAmbient`, exclusividade com `rtGi`, campo aberto, color bleeding da parede vermelha).
2. **Novo check — Estabilidade em movimento de câmera:** mover `cam.eye` continuamente através de pelo menos 2 fronteiras de `Recenter` (`> 2 * spacing`) e comparar histograma/variância entre quadros consecutivos em região estática visível dentro da borda de fade: ausência de salto abrupto de luminância (`delta max` controlado dentro da tolerância definida).
3. **Novo check — Cena > 400k triângulos no backend GPU DDGI:** validar que o backend GPU DDGI não emite `TOOL-W157`, não trunca geometria distante e mantém sala fechada escura mesmo quando a parede oclusora está além do antigo índice de 400.000 triângulos.

### 4.3 Verificação Visual e de Performance no Bistro (`teste`, `--ui-gpu`)

Usar a cópia de teste `%LOCALAPPDATA%\Temp\mj2_rt` (cena `teste`, ~1.320.323 triângulos) com `--ui-gpu` nos dois backends (**D3D12** e **Vulkan**), antes e depois de cada fase:
1. **Estabilidade em movimento de câmera (`--ui-gpu` + console client):**
   - Executar sequência reproduzível de deslocamento/órbita (`camera.orbit` / movimento longitudinal atravessando múltiplos metros no salão e na rua do Bistro) com `probeGi = true` e `probeGiSpacing = 1.25`.
   - Verificar visualmente ausência de popping na borda da grade, ausência de vazamento de céu azul no interior fechado do Bistro (antes causado pelo truncamento de 70% dos triângulos + falta de `wallMask` na GPU) e ausência de sombras blocadas em cantos de mesas/paredes.
2. **Orçamento de GPU (`perf.snapshot 300` + `perf.bench 300 1` a 1920×1080):**
   - Registrar quadro médio, `p99`, `cpu work`, `GPU total` e zona `probe_gi` (trace + classify/relocate + updateSH + eval/temporal/upsample).
   - **Meta de aceite (alinhada ao Q-194 de `docs/planos/76_PLANO_GRAFO_DE_PASSES_E_GI.md`):** custo total do GI por sondas GPU amortizado `<= 1.0 ms` a 1080p no Bistro com `probeGiPreset = High`, e `0` alocações/cópias de `GiMesh` por quadro na CPU.

---

## 5. Progresso — Onda 1 (2026-12-14)

### 5.1 Entregas da Onda 1

- [x] **Fase 1 (Núcleo) — `ProbeGrid.hpp` / `ProbeGrid.cpp`:** inicialização conservadora de visibilidade em `Recenter` (`<= 0.75 * spacing` ou `0.5 * spacing`, nunca `2.0 * spacing`), rampa progressiva `birthWeight` (`0 -> 1` em `0.35s`) removendo o salto de 100% em `!s.has`, empacotamento em `r3.w` (`sh[27]`) e janelamento SH9 (`L1 *= 0.90`, `L2 *= 0.62`).
- [x] **Fase 1 (Núcleo) — `ProbeGrid.hlsli` (`third_party/LightPrism/shaders/Rt/` e `assets/shaders/lightprism/Rt/` idênticos byte a byte):** `wallMaskStrict`, `visSharpness`, atenuação por `birthWeight` e paridade completa de flood-fill de 3 passos em 6 bits (`wallMask`) tanto no caminho `2x2x2` quanto no fallback B-spline `4x4x4`.
- [x] **Fase 1 (Núcleo) — `assets/shaders/hlsl/gi_probes.hlsl`:** `GiCB` expandido para 128 bytes (`float4 Extra`), smoothstep da caixa física combinado com alcance suavizado ancorado na câmera (`camDrift` blend), `HalfToFull` em padrão checkerboard alternado por paridade de quadro e multiplicadores de bias por normal/vista.
- [x] **Fase 1 (Núcleo) — `engine/render/include/tool/render/gi_probes.hpp`, `gpu_renderer.hpp`:** `GiGPU` (128 B) e intervalo de publicação em transição reduzido para `20 ms`.
- [x] **Fase 3 (Controles & Debug) — `lighting.hpp`, `gi_sync.hpp`, `editor_settings_controller.hpp`, `settings_form.hpp`, `console_settings.hpp`, `project.hpp`:** `ProbeGiQualityParams`, `FormId`s `3915..3924` em **Settings > Advanced Light**, `applyProbeGiPreset`, persistência em JSON e console, e 4 modos visualizadores em `probeGiDebugMode` (`Off`, `Irradiance`, `Probe State`, `WallMask & BorderFade`).

### 5.2 Restante no Plano 02

- [ ] **Fase 1 (restante):** filtro temporal bilateral `GiTemporal` (`GiHistory` + `MotionVectors`) em `gi_probes.hlsl` e `gpu_renderer.hpp`.
- [x] **Fase 2 (feita por outro caminho, ver a Fase 2 concluída abaixo; não usa `Texture2DArray`):** conexão dos compute shaders GPU DDGI (`ProbeTrace`, `ProbeRelocateClassify`, `ProbeUpdateSH`) ao `RenderGraph` / `GpuRenderer`, atlas de visibilidade `Texture2DArray` `16x16` `RG16F` e Dual-Cascade Toroidal Clipmaps.

### 5.3 Verificação Pós-Build Release (Onda 1)

- **Shaders:** `build_glsl.py` + `build_glsl.py --check` (`43` arquivos GLSL sincronizados, `0` divergências); `check_bindings.py` (`0` conflitos); `gi_probes.hlsl` passa em FXC (`ps_5_0`) e DXC (`ps_6_0`, SPIR-V `-WX`) com saída `0`.
- **`tool_tests.exe dummy`:** **314 testes, 0 falhas** (inclui 3 novos testes: `lighting_apply_probe_gi_preset_and_defaults`, `probe_grid_recenter_conservative_border_and_birth_weight_ramp` e `probe_grid_sh9_windowing_suppresses_ringing`).
- **CTest direcionado (`Editor.CommandHistory`, `Editor.ConsoleSettings`, `Editor.ProfilerModel`, `Editor.SettingsModel`, `Shaders.Bindings`, `gpu_test_vulkan`, `Render.CameraMath`):** **7/7 passaram (100%)**.
- **`gpu_test.exe d3d12`:** **OK** (`erros=0`, `IoU=1.000`, `GPUTEST_D3D12_EXIT=0`).
- **`ToolEditor.exe --selftest`:** **1110 checks, 0 failed** (`SELFTEST_EXIT=0`; `--selftest-filter "Probe GI"` -> `28 checks, 0 failed`).
- **Bistro `teste` `--ui-gpu` (`1280x720`, 60 quadros, 15 warm-up, RX 6500 XT):** **D3D12** `avg 6.09 ms` (`164.2 fps`), `p99 7.34 ms`, `0` spikes, `0/60 > 16.67ms`, `0` errors; **Vulkan** `avg 6.03 ms` (`165.9 fps`), `p99 6.75 ms`, `0` spikes, `0/60 > 16.67ms`, `0` errors.

---

## 6. Progresso — Onda 2B (2026-12-14): Suavização, Blur Bilateral e Fim do Busy-Spin CPU

### 6.1 Entregas da Onda 2B

- [x] **Fim de losangos/creases a 45° em `ProbeGrid.hlsli` (`third_party/LightPrism/shaders/Rt/ProbeGrid.hlsli` e `assets/shaders/lightprism/Rt/ProbeGrid.hlsli` — idênticos byte a byte, SHA-256 `55FB40FB36920F07275346CAD296D204F6F5F95F7873BA30942966B792263140`):**
  - Em `ProbeSeen()`: `split` suavizado via `smoothstep(0.0, 1.0, (m1Max - m1Min) / (0.75 * spacing) - 0.5)` com fator `0.55 * split`, e descontinuidade cúbica `seen < 0.2` substituída por rampa C1 (`crush = smoothstep(0.0, 0.25, seen); seen *= lerp(0.10, 1.0, crush);`).
  - Em `ProbeIrradiance()`: pesos trilineares suavizados via `fs = lerp(f, smoothstep, 0.75)`, e `reach` do flood-fill semeado por todo canto `cs` com `wC[cs] >= 0.45 * bestW` além de `bestC` (eliminando transições diagonais abruptas).
- [x] **Blur bilateral separável e amostragem determinística (`assets/shaders/hlsl/gi_probes.hlsl`, `engine/render/include/tool/render/gpu_renderer.hpp`):**
  - `HalfToFull()` determinístico `min(hp * 2, FullSize() - 1)` (removido o jitter de paridade `Dim.w` enquanto não houver filtro temporal `GiTemporal`).
  - Adicionados passes separáveis *edge-aware* em meia resolução `GiBlurH` e `GiBlurV` (`giBlurHPipe_`, `giBlurVPipe_`, `giBlurLru_`, kernel gaussiano 7-taps ponderado por profundidade `exp(-dz * 28.0)` e normal `pow(saturate(dot(n, nt)), 12.0)`) antes de `GiUpsample`.
- [x] **Calibração de padrões (`engine/render/include/tool/render/lighting.hpp`):**
  - `probeGiVisSharpness = 1.8f` (antes `3.0f`; presets Low..Ultra `{1.4f, 1.6f, 1.8f, 2.0f}`) e `probeGiViewBiasScale = 0.65f` (antes `1.0f`).
- [x] **Fim do busy-spin de 100% em CPU (`engine/render/include/tool/render/gi_probes.hpp`):**
  - Em `Job::run()`, `grid.Update(...)` agora só executa quando `!grid.IsConverged()` e aplica `sleep_for(1ms)` quando `!first && !done` antes do intervalo de publicação de `20 ms`, eliminando o uso de `100%` de um núcleo lógico (`core 17: 100%` observado no `ProfilerExport_20261214_095725_698.md`).

### 6.2 Verificação Pós-Build Release (Onda 2B)

- **Shaders:** `ProbeGrid.hlsli` 100% idêntico (`SHA-256 55FB40FB36920F07275346CAD296D204F6F5F95F7873BA30942966B792263140`); `gi_probes.hlsl` (`GiMain`, `GiBlurH`, `GiBlurV`, `GiUpsample`) compilado sem erros em FXC (`ps_5_0`) e DXC (`ps_6_0` DXIL `-WX` e SPIR-V `vulkan1.1` `-WX`); `check_bindings.py` (`0` conflitos); `build_glsl.py --check` (`43` GLSL em dia); shaders sincronizados em `Projeto Final/assets/shaders/`.
- **`tool_tests.exe dummy`:** **315 testes, 0 falhas** (inclui novo teste `soft_renderer_local_sss_isolates_single_object`).
- **CTest focado (`Shaders.Bindings`, `Editor.ConsoleFeatures`, `Editor.ProfilerModel`, `Editor.SettingsChanges`, `Editor.CommandHistory`, `gpu_test_vulkan`):** **6/6 passaram (`6.62 sec`)**.
- **`gpu_test.exe d3d12`:** **OK** (`erros=0`, `IoU=1.000`).
- **`ToolEditor.exe --selftest`:** **1110 checks, 0 failed** (`SELFTEST_FULL_EXIT=0`; filtros `--selftest-filter`: `Probe GI` `28/0`, `SSP` `10/0`, `SssLocal` `1/0`).
- **Captura ao vivo 15 s (`Meu Jogo2` / `Main`, `--api d3d12 --ui-gpu`, `TOOL_SPIKE_LOG=5`):** `0` erros de shader/Probe GI (`0 TOOL-W156`), `ui:Profiler 0,2–0,4 ms`, e `wait 0,0 ms` nos quadros pós-overrun do `fpsLimiter`.

---

## 7. Progresso — Onda 3 (`LP-GI 2.0` GPU DDGI, Burley SSS, DXGI SwapChain, FPS Sync & Stutter) (2026-12-14)

### 7.1 Entregas da Onda 3

- [x] **Fase 2 (Concluída) — `LP-GI 2.0` (DDGI 100% GPU + Dual-Cascade Toroidal Clipmaps):**
  - **Biblioteca `LightPrism`:** `third_party/LightPrism/include/LightPrism/Rt/DdgiVolume.hpp` + `third_party/LightPrism/src/Rt/DdgiVolume.cpp` + `third_party/LightPrism/tests/test_ddgi2.cpp` (`lp_ddgi2_tests` passou: `octahedral roundtrip: 818 dirs, maxErr=0.0000003`, `sizeof(DdgiConstants) == 192`).
  - **Compute Shaders em `third_party/LightPrism/shaders/Rt/Ddgi2/`** (espelhados em `assets/shaders/lightprism/Rt/Ddgi2/` e `Projeto Final/assets/shaders/lightprism/Rt/Ddgi2/`): `DdgiCommon.hlsli`, `DdgiTrace.compute.hlsl` (`DdgiProbeListCB : register(b1)` até 512 sondas por lote para respeitar o limite `maxDescriptorSetStorageBuffersDynamic = 8` no Vulkan AMD), `DdgiRelocateClassify.compute.hlsl`, `DdgiBlendIrradiance.compute.hlsl` (`RGBA16F` atlas `10x10`), `DdgiBlendDistance.compute.hlsl` (`RG16F` atlas `18x18` com Chebyshev), `DdgiSample.hlsli` + `assets/shaders/hlsl/ddgi_sample.hlsl`.
  - **Engine & Editor:** `GpuRenderer::Ddgi2Runtime` (Near + Far toroidal, máx. 1 cascata/quadro, teto `8192` raios estáveis / `12288` warmup, `512u` iter cap BVH, sem `GiBlurH`/`GiBlurV`), `apps/editor/gi_sync.hpp` + `apps/editor/editor_state.hpp` sincronizam `syncRtTwoLevel` sem ligar thread CPU `gi_.probes` (**0% CPU ray tracing**), e `lighting.hpp` / `project.hpp` / `console_settings.hpp` / `editor_settings_controller.hpp` expõem `probeGiFarSpacing`, `probeGiDualCascade`, `probeGiMultiBounce` e `probeGiContactGi`.
- [x] **Wave 3A — Telemetria UI GPU, Cache `FollowTarget`, Benchmark Editor Aberto & Instrumentação RHI:**
  - `apps/editor/ui_gpu_backend.hpp`: `GpuZoneGuard("ui")` em `UiGpuBackend::recordPass` (cobertura GPU para **96,6%–97,1%**, `ui` medido em `0,36–0,59 ms` GPU em janela aberta).
  - `apps/editor/follow_target_cache.hpp` + `apps/editor/editor_play.hpp` + `apps/editor/tests/test_follow_target_cache.cpp`: lookup `O(1)` por geração/época substituindo varredura `O(A×N)` `eachRead<Name>` (`Editor.FollowTargetCache` aprovado).
  - `tools/bench_open_editor.py`: runner stdlib Python para benchmark em editor completo aberto (`--ui-gpu --console-server`, `TOOL_GPU_TIMERS=1`, backup/restauração automática de `editor_settings.json`).
  - `engine/rhi_diligent/src/diligent_device.cpp`: instrumentação `rhi:shader` / `rhi:pso` (`TOOL-W206` acima de `8 ms`) e `BufferCount = 4` + envio único sem `ctx->Flush()` redundante pré-`Present` no D3D12 com swapchain.
  - `third_party/DiligentCore/Graphics/GraphicsEngineD3DBase/include/SwapChainD3DBase.hpp`: troca para `DXGI_SWAP_EFFECT_FLIP_DISCARD` (fallback `FLIP_SEQUENTIAL`) e remoção de `DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT` em D3D12 janela com tearing (`kMaxFramesInFlight = 2` já garantido via `frameFence_->Wait` em `beginFrame()`).
- [x] **Wave 3D — Subsurface Scattering Físico (Burley + Jimenez Separable + Thin Transmission) & SSP Isolado GPU-Driven:**
  - `third_party/LightPrism/shaders/Common/SssBurley.hlsli` (espelhado em `assets/shaders/lightprism/Common/` e `Projeto Final/assets/shaders/lightprism/Common/`), `third_party/LightPrism/tests/test_sss.cpp` (`lp_sss_tests`: `ALL lp_sss_tests PASSED`): difusão normalizada Christensen & Burley (2015), transmissão fina Barré-Brisebois & Bouchard (2011), rampa estilizada 3 tons e `struct SssProfileGPU` (80 bytes, 5 × `float4`).
  - `assets/shaders/hlsl/pbr.hlsl` (`StructuredBuffer<SssProfileGPU> SssProfiles : register(t22)`, desempacotamento via `packShadowAndSss` em `i.material.z` sem trocar `frameCb_` por objeto) e `assets/shaders/hlsl/sss_separable.hlsl` (`MaskVS`/`MaskPS` + `BlurH_PS`/`BlurV_PS` bilateral depth/normal em `RGBA16F`, executado **apenas** quando `anyPhysicalSss_` está ativo: **0,00 ms em cenas sem SSS físico**).
  - `soft_renderer.hpp`, `entity_manager.hpp`, `sss_prismatic.hpp`, `components.hpp`, `editor_state.hpp`, `em_sync.hpp`, `inspector_panel.hpp`, `editor_workspace_panels.hpp`: `Material::LocalSss` e `SssLocalComp` estendidos com `mode` (`0=Off, 1=Physical Burley SSS, 2=Stylized SSP`), presets (`Skin`, `Wax`, `Marble`, `Foliage`, `Custom`) e retrocompatibilidade JSON; **removido o fallback `|| hasLocalSss` para CPU (`state = 2`) em `em_sync.hpp`**, mantendo objetos isolados com SSP ou SSS físico 100% GPU-driven dentro do `EntityManager` (`SssProfileGPU[64]`).
- [x] **Sincronização de Contadores de FPS & Correção de Stutter ao Mover Objetos:**
  - **FPS único em todo o editor:** `FrameProfiler::displayAvgMs()` (`apps/editor/profiler.hpp`, com anel ao vivo de 60 quadros quando `paused == true`) agora alimenta `statusBarInfo()` (`apps/editor/editor_workspace_panels.hpp`), unificando barra de status, painel Profiler, Diagnostics e Console na mesma métrica `frameMs`.
  - **Fim dos picos ao arrastar objetos:** `cachedMaterialNames()` (cache por revisão + TTL 2 s removendo `directory_iterator` síncrono por frame do arrasto), throttle de 10 Hz em `inspPanel->prepare()` durante `mouseHeld` (com snap imediato ao soltar), `emDeferStaticBatch` adiando reconstrução completa de `emStaticBatches_` durante o arrasto e executando na soltura em `em_sync.hpp`, e guarda no GC de malhas a cada 64 quadros em `gpu_renderer.hpp` para não invalidar `emAccelValid_` com malhas não pertencentes ao EM.

### 7.2 Verificação e Benchmarks Medidos (Onda 3 — RX 6500 XT, D3D12 & Vulkan)

- **Shaders & Testes Unitários / Integrados:**
  - `python tools/shaders/check_bindings.py`: exit `0` (`0` conflitos).
  - `lp_sss_tests.exe`: `ALL lp_sss_tests PASSED`; `lp_ddgi2_tests.exe`: `DDGI 2.0 tests: all passed.` (`octahedral roundtrip: 818 dirs, maxErr=0.0000003`, `sizeof(DdgiConstants) == 192`).
  - `gpu_test.exe d3d12`: `OK` (`erros=0`, `IoU=1.000`); `gpu_test.exe vulkan`: `OK` (`erros=0`, `IoU=1.000`).
  - `ctest --test-dir out -C Release`: `127/129` na corrida completa + `occlusion_gpu_vulkan` aprovado `1/1` (`72/72` atrás da parede, `0` falsos ocultos) no re-teste = **`128/129`** (`gpu_test_opengl` segue com falha pré-existente `SPIRV_Cross_CombinedAlbedoMap*` do commit `a7c53d5`).
  - `ToolEditor.exe --selftest`: **`1110 checks, 0 failed`** (`exit 0`).
- **Benchmarks em Editor Aberto (`Meu Jogo2` / `Main`, D3D12, `--ui-gpu`, `vsync off`, `fpsLimit unlimited`):**
  - `gi_off` (`perf.bench`, `gpuMs 2.93 ms`): **`301.3 FPS`** (`avg 3.32 ms`, `p99 5.32 ms`; em `snapshot`: `231.6 FPS` / `presentSwapMs 1.87 ms` antes de `BufferCount=4`).
  - `gi_on` (`LP-GI 2.0` GPU + GTAO `aoMethod=0`): **`60.6 FPS`** (`gpuFrameMs 5.07 ms`, `probe_gi 1.36 ms`, `presentSwapMs 13.88 ms`); com `ssao` salvo na `Main`: **`52.6 FPS` (`perf.snapshot`) / `57.5 FPS` (`perf.bench`)**, `probe_gi 1.14–1.15 ms`, `0%` CPU ray tracing (nota: `FLIP_DISCARD` + `WaitableObject` atingiu `117.2 FPS` com `gpuFrameMs 3.71 ms`, mas acima de `~5 ms` o modo janela `Composed: Flip` do DWM na RX 6500 XT continua limitando o ritmo de `Present(0)`).
  - Pesado sem GI (`aoMethod=0`, `ssaoKernel 32`, `volumetric on`, `ssr on`, `gpuFrameMs 4.90 ms`): **`79.2 FPS`** (`presentSwapMs 10.15 ms`).
  - `vsync on` (`aoMethod=0`, `ssaoKernel 32`, `volumetric on`, `ssr on`): **`60.2 FPS`** (`avg 16.61 ms`, `p99 27.65 ms`).
- **Protocolo 5 min (`tools/perf_protocol_5min.txt`, `Meu Jogo2` / `Main` com `rayTracing=true` ativo na cena, D3D12 `--ui-gpu`, `12.291` quadros, `320,1 s`, `0` erros RHI):**
  - **Fase 1 (`wb.build medium`):** `perf.snapshot` **`253.6 fps` (`avg 3.94 ms`, `gpuFrameMs 2.66 ms`, `presentSwapMs 1.59 ms`)**; `perf.soak 90` `5908` quadros, `avg 15.24 ms` (`65.6 fps`), RAM `469 -> 396 MB`, `wb.ai.stats` `2.223 ms` (`0` gridlock/nan/splineGuard).
  - **Fase 2 (`ecs.spawn count=5000 physics=1`):** `perf.bench 180 orbit=1`: `56.3 fps` (`avg 17.78 ms`, `p99 20.47 ms`, `desvio 0.63 ms`, `>25ms: 0`, `>33ms: 0`), `errors 0`.
  - **Fase 3 (`ecs.spawn count=20000 physics=0`):** `cull.stats`: `20.014` proxies EM, `14.178` visíveis (`5.836` culled GPU), `44` draw calls, RAM `424 -> 431 MB`, VRAM `308 -> 308 MB`; `rt_lightprism` custou `18.75 ms` GPU por `Main` ter `rayTracing=true` salvo.
  - `SpriteUI: 0 SDL_RenderGeometry no total`.
