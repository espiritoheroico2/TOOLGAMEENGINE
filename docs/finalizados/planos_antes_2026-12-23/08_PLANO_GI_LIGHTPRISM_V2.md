> **Versão antiga, guardada em 23/12/2026 antes da reestruturação. Não é fila de trabalho.** Os links relativos deste texto valem a partir de `docs/planos/`.

# Plano — Novo Sistema de Global Illumination (`LP-GI 3.0`) para Light Prism e Evolução do GI em Ray Tracing

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - Feito: reinício dos slots reciclados (`DdgiVolume.hpp:103`, `DdgiClear.compute.hlsl`); fim do multiplicador ×25 (`apps/editor/gi_sync.hpp:120`); espaçamento, cascata dupla e preset de grade configuráveis (`gi_sync.hpp:106-121`, `editor_settings_controller.hpp:799-809`); `birthWeight` (`DdgiSample.hlsli`).
> - Falta: `irradianceGamma` segue em 5,0 (`DdgiVolume.hpp:49`); grupos de 10 e 18 texels (`DdgiCommon.hlsli:9,11`); `GiTemporal` e `GiVolumeComp` não existem; ReSTIR GI não está ligado.
> - Novo depois do plano: `DdgiTraceDxr.compute.hlsl`.

> Plano gerado pelo Gemini 4 Neon em 20/12/2026 e revisado pelo Claude. Faz parte da rota [07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md](../07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md).
> Conferido no codigo pelo Claude: o `* 25.f` em `apps/editor/gi_sync.hpp:117`, a grade fixa `d.nx = 16u; d.ny = 8u; d.nz = 16u;` em `gpu_renderer.hpp:4200` e `irradianceGamma = 5.0f` em `DdgiVolume.hpp:48`.
> A mais: `gi_sync.hpp:138` prende o mesmo `probeGiVisSharpness` entre 1 e 6 em outro caminho. O Lote 1 deve unificar a escala nos dois pontos.
> Os numeros de ms deste plano sao estimativas do Neon. O Lote 2 so vale com medicao real na Bistro (`perf.bench`), nunca pela estimativa.


**Projeto:** ToolEngine (C++20 / D3D12, Vulkan, OpenGL, Software)  
**GPU de Referência:** AMD Radeon RX 6500 XT 8 GB (RDNA2, 16 CUs, barramento 64-bit, PCIe x4), 32 GB RAM  
**Base Lida:** [BOOK.md], [02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md], Engine Book (cap. 24 e 25, antigos docs 68, 87 e 88), [DdgiVolume.hpp], [DdgiVolume.cpp], [gpu_renderer.hpp], [gi_sync.hpp], [lighting.hpp], shaders `Ddgi2/*`, [ddgi_sample.hlsl], [rt_lightprism.hlsl], [rt_accum.hlsl] e [rt_restir.hlsl].

---

## 1. Diagnóstico (Arquivo:Linha) e Causa Raiz

### 1.1 Mudanças bruscas de tons de iluminação (Light Prism DDGI 2.0)

1. **Reciclagem toroidal sem zerar `probeStateBuf` nem o atlas** ([DdgiVolume.cpp:150-199], [gpu_renderer.hpp:4221-4259]):
   - `Recenter()` gira `scroll_[]` e enfileira as fatias novas em `dirtyQueue_`, mas **nunca limpa `probeStateBuf[ti]`** (`sampleCount`, `offset`, `flags`) para os slots reciclados (só zera no `Init` ou teleporte total).
   - Uma sonda recém-nascida na borda herda `sampleCount = 65535`, `DDGI_FLAG_DEAD` e irradiância/distância do **lado oposto do volume**. Com `DDGI_FLAG_DEAD` herdado, [DdgiTrace.compute.hlsl:378] pula o trace em 15/16 quadros; sem `DEAD`, [DdgiBlendIrradiance.compute.hlsl:86] aplica histerese `0.95` sobre a cor antiga errada.
2. **Bug de escala `25x` em `visSharpness`** ([gi_sync.hpp:109] vs [lighting.hpp:99]):
   - `L.probeGiVisSharpness` já usa faixa DDGI `1..64` (padrão `50.0`), mas `gi_sync.hpp:109` multiplica por `25.f` (`50 * 25 = 1250 -> clamp 150.f`).
   - Em [DdgiBlendDistance.compute.hlsl:70], `pow(c, 150.0)` colapsa a variância de Chebyshev quase a zero, fazendo o peso de cada sonda cair bruscamente de `1` para `0` em quinas e transições.
3. **Histerese adaptativa colapsável + `irradianceGamma = 5.0`** ([DdgiBlendIrradiance.compute.hlsl:80-97], [DdgiVolume.hpp:51], [DdgiSample.hlsli:158]):
   - `gamma = 5.0` amplifica ruído na decodificação linear (`d/dx x^5 = 5x^4`).
   - Quando 1 raio Monte Carlo acerta sol/emissor, `change` passa de `0.20..0.85` e `h *= (1 - 0.85 * smoothstep(...))` derruba a histerese de `0.95` para `0.14` em 1 quadro — a sonda inteira muda de tom subitamente.
4. **Quebra C0 de `crushThreshold` e entrada sem `birthWeight`** ([DdgiSample.hlsli:117,141-151]):
   - Sonda passa de `sampleCount == 0` (peso 0) para `1` (peso 100%) sem rampa temporal (`birthWeight`).
   - `chebyshev^3` + `if (w < 0.2) w *= w*w / 0.04` criam degraus visíveis de cor ao caminhar entre células.
5. **Fade de cascata e de borda ancorado em `origin` discreto** ([ddgi_sample.hlsl:50-53,127-134]):
   - `nearCascadeFactor` e `boxW` usam `NearOriginSpacing.xyz` e `FarOriginSpacing.xyz`, que saltam `±1 * spacing` a cada `Recenter`, movendo a costura Near→Far e Far→Ambient aos trancos.
6. **Sem filtro temporal (`GiTemporal`) nem blur bilateral no caminho `Ddgi2`** ([gpu_renderer.hpp:4362-4382], [ddgi_sample.hlsl:97,179-229]):
   - `DdgiSamplePS` lê `HalfToFull = hp * 2` fixo e vai direto para `DdgiUpsamplePS`. Sem `GiHistory` + `MotionVectors` (pendente no Plano 02), qualquer variação de sonda aparece crua na tela.
7. **Atualização em ondas sem invalidação por mudança de luz** ([gpu_renderer.hpp:4330-4333]):
   - Alterna 1 cascata/quadro com `128` sondas/passo (`2048 / 128 = 16` quadros/cascata = `32` quadros totais). Ao mover uma luz, regiões da cena trocam de cor em blocos/ondas.

### 1.2 Por que o custo não é mais leve que o RT na RX 6500 XT

1. **Tracing de software contínuo todo quadro mesmo com cena parada** ([gpu_renderer.hpp:4262-4323]):
   - Despacha `8.192–12.288` raios/quadro eternamente. Não há detecção de convergência/dormência.
2. **Loop linear de sombra sobre TODAS as luzes da cena por raio** ([DdgiTrace.compute.hlsl:413-449]):
   - Cada hit dispara `1` `DdgiBvhOccluded` para o sol + `1` por cada Point/Spot Light no alcance, sem clusterização e sem RIS. Em cenas com várias luzes (Bistro), vira `25k–60k` travessias BVH de software por quadro.
3. **Threadgroups ruins para RDNA2 + excesso de banda 64-bit**:
   - [DdgiBlendDistance.compute.hlsl:13] usa `[numthreads(18, 18, 1)]` (`324` threads = 11 wave32, com `68` threads de borda ociosas durante 256 iterações de `pow(c, 150)`).
   - [DdgiBlendIrradiance.compute.hlsl:14] usa `[numthreads(10, 10, 1)]` (`100` threads = 4 wave32, `36` ociosas) em atlas `RGBA16F` (64 bits/texel).
   - [ddgi_sample.hlsl:36-73] faz até `16` sondas (Near+Far) × `2` atlas = **32 texture fetches aleatórios/pixel** em half-res, saturando o barramento 64-bit da RX 6500 XT (`1.15–1.36 ms` na cena `Main` simples e `2.5–4.5+ ms` no Bistro — pior que RT GI Quarter/Half-res).

### 1.3 Por que o espaçamento/densidade não funciona como esperado

1. **Parâmetros hardcoded em [gi_sync.hpp:98-110]:** `s.dualCascade = true`, `s.multiBounce = true`, `s.spacingFar = max(spacingNear * 3, 4.5)`, `s.contactGi = L.ssao ? 0 : 0.25` — todos ignoram o que o usuário configura em `Settings > Advanced Light`.
2. **Resolução da grade hardcoded em [gpu_renderer.hpp:4203]:** `d.nx = 16; d.ny = 8; d.nz = 16;` ignora `L.probeGiGridPreset`.
3. **Sem volumes de GI por região no ECS/Inspector:** só existe `LightProbeComp` ([components.hpp:185-199]), que é um cubemap pontual único ([probe_atlas.hpp]), não uma grade de densidade configurável por sala/área.

---

## 2. Comparação de Arquiteturas (RX 6500 XT 8 GB) e Escolha

| Critério | **Opção A (ESCOLHIDA): `LP-GI 3.0` — DDGI Corrigido (Macro Multi-Bounce) + SSGI/Contact GI (Curto Alcance) + Reprojeção Temporal** | Opção B: World-Space Radiance Cascades 3D | Opção C: Voxel Cone Tracing (VCT) / Surfel GI |
|---|---|---|---|
| **Qualidade / Suavidade (estilo Lumen)** | **Alta:** transições C1 (fade ancorado na câmera + `birthWeight` + `GiTemporal` + Contact GI em detalhes `< spacing`), zero popping, multi-bounce real. | **Alta** em emissivos finos; fraca sem SDF/BVH rápido por cascata. | **Média-Alta**; VCT vaza em paredes finas; Surfel exige hash/eviction complexo. |
| **Custo RX 6500 XT @ 1280×720** | **0.45–0.75 ms** (movimento) / **0.20–0.35 ms** (parado) | 1.3–2.1 ms | 1.8–3.0 ms (VCT) / 1.4–2.4 ms (Surfel) |
| **Custo RX 6500 XT @ 1920×1080** | **0.80–1.25 ms** (movimento) / **0.35–0.55 ms** (parado) | 2.2–3.4 ms (estoura banda 64-bit) | 2.8–4.8 ms (voxelização 1.32M tris Bistro) |
| **VRAM adicional** | **~6–10 MB** (`R11G11B10F` Irr + `RG16F` Dist + `GiHistory` half-res) | 35–60 MB | 48–128 MB |
| **Reuso da Engine (D3D12/Vulkan/GL/CPU)** | **Máximo:** reutiliza TLAS/BLAS GPU, `GBuf`, `MotionVectors`, `LightGrid`, fallback `GiProbes` CPU/GL. | Baixo: exige SDF global ou raymarch novo. | Baixo: exige rasterizador de voxels ou hash table GPU. |
| **Risco de Estabilidade** | **Baixo** (evolução direta pela causa raiz). | Alto (tuning de cascatas 3D + VRAM). | Alto (stutter de revoxelização / bugs de alocação). |

### Arquitetura Escolhida: `LP-GI 3.0` (Híbrido Macro + Micro + Temporal)

```mermaid
flowchart LR
  subgraph UPDATE["1. Atualizacao Amortizada (0 ms quando convergido)"]
    RC["Recenter Toroidal + Reset explicito de slots reciclados"] --> SCHED["Scheduler por Importancia (sujas > camera > variancia)"]
    SCHED --> TR["DdgiTrace (RIS 1 luz/hit + BvhTriMat + Multi-Bounce)"]
    TR --> REL["DdgiRelocateClassify (estado + birthWeight + convergencia)"]
    REL --> BL["Blend Irr 8x8 R11G11B10F (gamma=2.0) + Dist 16x16 RG16F (2-pass borda)"]
  end

  subgraph SCREEN["2. Avaliacao + Contato + Temporal (Half-Res -> Full-Res)"]
    BL --> SAMP["DdgiSamplePS: Near/Far + GiVolume local (fade ancorado na camera)"]
    SAMP --> SSGI["Contact GI curto alcance (4 taps Hi-Z/GBuf no mesmo passe)"]
    SSGI --> TEMP["GiTemporal (MotionVectors + clamp 3x3 + rejeicao depth/normal)"]
    TEMP --> UP["GiUpsample bilateral -> GiMap (pbr.hlsl)"]
  end

  subgraph RT["3. Integracao RT GI (Modo Ray Tracing)"]
    BL -. "2o bounce + fallback desoclusao" .-> RTGI["rt_lightprism / rt_refl + ReSTIR GI + rt_accum (normal world-space)"]
  end
```

**Orçamento alvo na RX 6500 XT (`probeGiPreset = High`, Bistro 1.32M tris):**
- **1280×720:** Trace+Reloc+Blend `0.30–0.45 ms` (movimento) / `0.03 ms` (parado) + Sample/Contact/Temporal/Upsample `0.20–0.30 ms` = **`<= 0.75 ms` total** (parado `<= 0.35 ms`).
- **1920×1080:** Trace+Reloc+Blend `0.35–0.50 ms` (movimento) / `0.03 ms` (parado) + Sample/Contact/Temporal/Upsample `0.45–0.70 ms` = **`<= 1.20 ms` total** (parado `<= 0.55 ms`).

---

## 3. Espaçamento Configurável, Volumes de GI por Região e SpriteUI

### 3.1 Settings > Advanced Light (Global)
Conectar 100% dos controles em `gi_sync.hpp` e `gpu_renderer.hpp` (removendo os valores hardcoded):
- **Probe spacing (Near):** `0.50 .. 6.00 m` (antes `1..4 m`; permite `0.5 m` em interiores).
- **Far cascade spacing:** `2.0 .. 16.0 m` (respeitando `L.probeGiFarSpacing`).
- **Grid resolution:** `12x6x12`, `16x8x16`, `24x12x24`, `32x12x32` (respeitando `L.probeGiGridPreset` no `makeDdgi2Desc`).
- **Dual cascade**, **Multi-bounce**, **Screen-space contact GI**, **Visibility sharpness** (`1..64` direto, **sem `* 25.f`**), **Temporal stability** (`probeGiTemporalBlend`), **Idle convergence sleep** (`probeGiIdleSleep`).

### 3.2 Volumes de GI por Região (`GiVolumeComp` no ECS + Inspector + Gizmo)
Novo componente `GiVolumeComp` em [components.hpp] (criável via `+ Create > GI Volume` na Hierarchy):
- `float boxHalf[3] = {8.f, 4.f, 8.f};` (extensão da região em metros)
- `float spacing = 0.75f;` (`0.25 .. 4.0 m`, densidade local da grade)
- `float blendDistance = 2.0f;` (faixa de transição C1 suave na borda da caixa)
- `float intensity = 1.0f;` (multiplicador local de GI)
- `int priority = 0;` (desempate quando volumes se sobrepõem)
- `bool enabled = true;`
- **Execução:** a engine seleciona o volume de maior prioridade contendo/próximo à câmera e instancia uma cascata local dedicada (ou ajusta o volume Near para encaixar no `GiVolumeComp` com transição suave `smoothstep` sobre `blendDistance` para a cascata Far global). Na Scene view, desenha wireframe da caixa + faixa interna de `blendDistance`.

### 3.3 Extensão na SpriteUI (`third_party/SpriteUi`)
Regra do projeto: toda feature de UI vai direto na biblioteca `third_party/SpriteUi` e o editor só consome.
- **Widget novo/estendido na SpriteUI:** adicionar suporte nativo a **unidade formatada e passo configurável** (`step`, `unit`, ex.: `"0.75 m"`, `"6.4 MB"`) no controle numérico/slider da `SpriteUI` + barra compacta **`BudgetMeter`** (barra horizontal com limiares verde/amarelo/vermelho) para o painel `Settings > Advanced Light` e `Inspector > GI Volume` exibirem em tempo real o **orçamento estimado de sondas, VRAM (MB) e raios/quadro** antes do usuário estourar o limite da RX 6500 XT.

---

## 4. Melhorias Inovadoras (Light Prism + Modo Ray Tracing)

### 4.1 Light Prism (`LP-GI 3.0`)
1. **Convergência por Sonda & Dormência Zero-Cost:** guardar `deltaE` (mudança média de luminância da sonda) no estado; quando todas as sondas da fila convergem (`deltaE < 0.005`) e luz/geometria não mudaram, o budget cai automaticamente para `0–4` sondas/quadro (**economia de ~80–90% do custo GPU em cena parada**). Quando uma luz muda, o `dirtyQueue` é re-priorizado por distância à luz alterada.
2. **RIS de 1 Luz Local por Hit (`DdgiTrace`):** em vez do loop linear com `N` shadow rays em `g_PointLights`/`g_SpotLights`, faz 1 passagem de peso `I * att * NoL` (só aritmética, sem raio) e escolhe **1 luz** por Reservoir Sampling para disparar **apenas 1 `DdgiBvhOccluded`**. Reduz travessias BVH em cenas multi-luz em **5×–10×** sem viés.
3. **Atlas `R11G11B10F` + `gamma = 2.0` + Threadgroups RDNA2-friendly (`8x8`):** metade da banda de memória na RX 6500 XT; `DdgiBlendIrradiance` roda `[numthreads(8,8,1)]` (64 threads = 2 wave32 cheios, 0 ociosas) e um micro-dispatch/loop final copia a borda de 1 px; `DdgiBlendDistance` roda `[numthreads(8,8,1)]` processando blocos `2x2` por thread (`16x16` interior em 64 threads = 0 threads ociosas!).
4. **Contact GI curto alcance fundido no `DdgiSamplePS`:** 4 taps em espiral no `GBuf` ao redor do pixel capturam micro-oclusão direcional e bounce de contato (`< 0.8 * spacing`), entregando definição estilo Lumen sem precisar de grade ultra-densa.

### 4.2 Modo Ray Tracing GI (`rt_lightprism.hlsl`, `rt_refl.hlsl`, `rt_accum.hlsl`, `rt_restir.hlsl`)
1. **Cache de Irradiância Compartilhado (Multi-Bounce Infinito no RT GI):** quando `rtGi` está ativo, manter uma cascata DDGI leve (`16x8x16`, `32` sondas/quadro, ~`0.12 ms`) ou reutilizar o atlas DDGI no ponto de acerto do raio primário de `rt_lightprism.hlsl:499` / `rt_refl.hlsl` (`E += DdgiSampleIrradianceOnly(hitP, hitN) * multiBounce`). Troca o `skyColor * 0.25` falso por **multi-bounce físico real**.
2. **Fallback de Desoclusão via DDGI em `rt_accum.hlsl`:** quando `wSum <= 0.05` (pixel recém-desocluso ao girar a câmera), em vez de mostrar 1 amostra ruidosa, inicializa o histórico com `GiMap` / DDGI com peso baixo (`count = 2`), eliminando o "chuvisco" nas bordas em movimento.
3. **Ativar ReSTIR GI (`rt_restir.hlsl` já pronto no repo):** ligar `RestirTemporalCS` + `RestirSpatialCS` como opção `rtRestirGi` no `GpuRenderer` entre o passe de raios e `rt_refl_comp`, multiplicando a estabilidade de `1 raio/px` em Half/Quarter-res.
4. **Normal em World-Space em `rt_accum.hlsl`:** hoje [rt_accum.hlsl:11] rejeita a história ao girar a câmera `> 36°/quadro` porque compara normais em *view-space*. Passar `invView` (ou `prevView * invView`) para comparar normais em *world-space* elimina 100% do reset de história em rotações rápidas.

---

## 5. Etapas Numeradas em Lotes (Paralelizáveis para até 3 Agentes Hydrogen)

Cada lote possui listas de arquivos **estritamente disjuntas** entre trilhas paralelas (`A`, `B`, `C`) e exige **1 único build Release** ao final do lote.

### Lote 1 — Estabilidade Matemática e Fim dos Saltos de Tom no `LP-GI 3.0` (Causa Raiz)
- **Objetivo:** eliminar 100% das mudanças bruscas de tom (reciclagem toroidal, bug `* 25.f`, `gamma = 5.0`, histerese colapsável, `crushThreshold`, `birthWeight` e fade ancorado em `origin`).
- **Arquivos exatos (3 agentes em paralelo):**
  - *Agente A (Core LightPrism):* `third_party/LightPrism/include/LightPrism/Rt/DdgiVolume.hpp`, `third_party/LightPrism/src/Rt/DdgiVolume.cpp`, `third_party/LightPrism/tests/test_ddgi2.cpp` — retornar lista de slots recém-reciclados (`outResetSlots`) em `Recenter()`, `irradianceGamma = 2.0f`, suporte a invalidação por mudança de luz (`InvalidateLight()`).
  - *Agente B (Shaders DDGI2):* `third_party/LightPrism/shaders/Rt/Ddgi2/DdgiCommon.hlsli`, `DdgiRelocateClassify.compute.hlsl`, `DdgiBlendIrradiance.compute.hlsl`, `DdgiBlendDistance.compute.hlsl`, `DdgiSample.hlsli` (+ espelho em `assets/shaders/lightprism/Rt/Ddgi2/` e `Projeto Final/assets/shaders/lightprism/Rt/Ddgi2/`) + `assets/shaders/hlsl/ddgi_sample.hlsl` — reset explícito de slots reciclados (flag `DDGI_FLAG_RESET`), `birthWeight` progressivo (`saturate(sampleCount / 8.0)`), histerese estável sem queda de 85% por ruído de 1 raio, `crushThreshold` C1 (`smoothstep`), fade Near/Far e Far/Ambient ancorado em `Cam.xyz`, `gamma = 2.0`.
  - *Agente C (Wiring Engine/Editor):* `engine/render/include/tool/render/gpu_renderer.hpp`, `apps/editor/gi_sync.hpp` — passar `outResetSlots` para resetar slots toroidais na GPU, remover `* 25.f` em `visSharpness`, conectar `L.probeGiGridPreset`, `L.probeGiDualCascade`, `L.probeGiFarSpacing`, `L.probeGiMultiBounce`, `L.probeGiContactGi` e detectar mudança de luz (`giLightChanged`) para priorizar atualização.
- **Testes / Selftest que provam:**
  - `lp_ddgi2_tests.exe`: novo teste de reciclagem toroidal (`Recenter` marca exatamente as fatias novas em `outResetSlots`) e `gamma = 2.0` roundtrip.
  - `ToolEditor.exe --selftest --selftest-filter "Probe GI"`: novo check **`LP-GI smoothness on camera move`** (move câmera `3 * spacing` em 30 quadros na cena de teste D3D12/Vulkan e mede `maxFrameLumaDelta` em região estática visível).
- **Critério de aceite medido:** `maxFrameLumaDelta <= 0.035` (escala linear `0..1`) atravessando `>= 2` fronteiras de `Recenter`; `0` pops em `birthWeight`; `0` erros em `check_bindings.py` e `dxc/fxc`.
- **Risco:** reset de slots toroidais precisa de barreira UAV antes do `DdgiTrace`; se esquecer a barreira no Vulkan, gera leitura suja no primeiro frame. Mitigação: executar reset dentro do `DdgiRelocateClassify` ou pequeno compute `DdgiReset` na mesma command list com transição UAV→SRV.

### Lote 2 — Desempenho RX 6500 XT + Filtro Temporal `GiTemporal` + Contact GI
- **Objetivo:** tornar o `LP-GI 3.0` mais leve que o RT GI na RX 6500 XT (`<= 0.75 ms` @ 720p / `<= 1.20 ms` @ 1080p em movimento; `<= 0.35 / 0.55 ms` parado) e adicionar suavidade temporal estilo Lumen.
- **Arquivos exatos (3 agentes em paralelo):**
  - *Agente A (Shaders Trace + Blend RDNA2):* `third_party/LightPrism/shaders/Rt/Ddgi2/DdgiTrace.compute.hlsl`, `DdgiBlendIrradiance.compute.hlsl`, `DdgiBlendDistance.compute.hlsl` (+ espelhos) — RIS de 1 luz local por hit (elimina loop `N` shadow rays), suporte a `BvhTriMat` (`info.z & 4u`), threadgroups `[numthreads(8,8,1)]` (64 threads, 0 ociosas), cálculo de `deltaE` para convergência.
  - *Agente B (Temporal + Contact GI Shader):* `assets/shaders/hlsl/ddgi_sample.hlsl` — adicionar passe `DdgiTemporalPS` (reprojeção via `MotionVectors`, rejeição depth/normal, neighborhood clamp `3x3`, `GiHistory` half-res `RGBA16F`), checkerboard `HalfToFull` alternado por quadro e Contact GI curto alcance (4 taps GBuf) no `DdgiSamplePS`.
  - *Agente C (Renderer Runtime + Atlas `R11G11B10F` + Idle Sleep):* `engine/render/include/tool/render/gpu_renderer.hpp`, `engine/render/include/tool/render/lighting.hpp` — trocar `irrAtlas` para `R11G11B10F` (fallback `RGBA16F`), alocar `giHistoryLru_` ping-pong por vista, ativar `mvWanted` quando `ddgi2On_` + `probeGiTemporalBlend > 0`, e scheduler de convergência/dormência (reduz budget a `0–4` sondas quando parado).
- **Testes / Selftest que provam:**
  - Benchmark Bistro (`Meu Jogo2 / teste`, D3D12 e Vulkan, `TOOL_GPU_TIMERS=1`, `perf.bench 180 orbit=1` e `perf.snapshot 180` parado) em `1280×720` e `1920×1080`.
  - `ToolEditor.exe --selftest`: check de `GiTemporal` sem NaN e sem ghosting após corte de câmera (`mvHist_.reset()`).
- **Critério de aceite medido (Bistro, RX 6500 XT, Preset High):**
  - Zona GPU `probe_gi` em órbita: `<= 0.75 ms` @ 720p e `<= 1.20 ms` @ 1080p.
  - Zona GPU `probe_gi` parado (após 1 s de warmup): `<= 0.35 ms` @ 720p e `<= 0.55 ms` @ 1080p.
  - `maxFrameLumaDelta <= 0.020` em órbita contínua.
- **Risco:** formato `R11G11B10F` como `RWTexture2D` (UAV) pode não ser suportado em algum driver antigo. Mitigação: consultar capacidade do RHI ou usar `RGBA16F` como fallback transparente se `createTexture(..., uav=true)` falhar.

### Lote 3 — Espaçamento Configurável, Volumes de GI por Região (`GiVolumeComp`) e SpriteUI
- **Objetivo:** entregar controle total de espaçamento/densidade global e por região (`GiVolumeComp`) no Inspector e Settings, com feedback visual de orçamento na `SpriteUI`.
- **Arquivos exatos (3 agentes em paralelo):**
  - *Agente A (SpriteUI — biblioteca do usuário):* `third_party/SpriteUi/include/SpriteUI/Widgets/...` (adicionar `BudgetMeter` e suporte a `step`/`unit` em slider/campo numérico) + `third_party/SpriteUi/tests/test_evolution_stages.cpp` (teste unitário do widget).
  - *Agente B (ECS + Serialização + Gizmo):* `apps/editor/components.hpp` (`struct GiVolumeComp`), `apps/editor/project.hpp` (save/load JSON de `GiVolumeComp` + novas chaves de `LightingSettings`), `apps/editor/editor_menu_controller.hpp` (`+ Create > GI Volume`), `apps/editor/view_overlays.hpp` (gizmo wireframe + caixa de `blendDistance`), `apps/editor/gi_sync.hpp` (seleção de volume ativo por prioridade + blend para `GpuRenderer`).
  - *Agente C (Inspector + Settings + Console):* `apps/editor/inspector_panel.hpp` (seção `GI Volume` usando `BudgetMeter` da SpriteUI), `apps/editor/editor_settings_controller.hpp` (faixa `0.5..6.0 m`, `BudgetMeter` de VRAM/sondas/raios, toggles `Temporal` e `Idle Sleep`), `apps/editor/console_settings.hpp` (novas CVars).
- **Testes / Selftest que provam:**
  - Suíte standalone `SpriteUI` (`ctest` nativo): teste do `BudgetMeter` e `step/unit`.
  - `ToolEditor.exe --selftest`: round-trip JSON de `GiVolumeComp` + `LightingSettings`, criação via menu e verificação de que entrar em um `GiVolumeComp` (`spacing = 0.5 m`) altera o espaçamento efetivo e faz transição suave na borda `blendDistance`.
- **Critério de aceite medido:** round-trip 100% exato; `0` regressões em `1134+` checks do selftest; slider altera espaçamento ao vivo sem stutter (`frameMs < 16.7 ms` durante arraste com debounce de `150 ms` antes de realocar atlas).
- **Risco:** realocar `irrAtlas`/`distAtlas` a cada pixel de arraste do slider travaria a GPU. Mitigação: aplicar realocação apenas no commit/soltura do slider ou debounce de `150 ms`.

### Lote 4 — Evolução do GI em Ray Tracing (Multi-Bounce Compartilhado, Normal World-Space, ReSTIR GI)
- **Objetivo:** elevar ainda mais o GI do modo Ray Tracing (já elogiado pelo usuário) com multi-bounce infinito via cache DDGI compartilhado, rotação de câmera sem perda de histórico e ReSTIR GI opcional.
- **Arquivos exatos (3 agentes em paralelo):**
  - *Agente A (Estabilidade Temporal RT + Desoclusão):* `assets/shaders/hlsl/rt_accum.hlsl`, `engine/render/include/tool/render/rt_accum.hpp`, `tests/test_render.cpp` — normal em world-space (`InvView` no `RtAccumCB`) eliminando rejeição em giros `> 36°/quadro`, + fallback opcional de desoclusão lendo `GiMap` quando `wSum <= 0.05`.
  - *Agente B (Multi-Bounce RT via DDGI):* `assets/shaders/hlsl/rt_lightprism.hlsl`, `assets/shaders/hlsl/rt_refl.hlsl` — incluir `DdgiSample.hlsli` e somar irradiância do atlas DDGI no ponto de acerto do raio de GI (`multi-bounce`), removendo o termo fixo `skyColor * 0.25` quando DDGI estiver disponível.
  - *Agente C (Wiring ReSTIR GI + Settings RT):* `engine/render/include/tool/render/gpu_renderer.hpp` (conectar `rt_restir.hlsl` `RestirTemporalCS`/`RestirSpatialCS` sob flag `rtRestirGi`, mais binding do `GiMap`/DDGI no RT), `engine/render/include/tool/render/lighting.hpp`, `apps/editor/editor_settings_controller.hpp`, `apps/editor/console_settings.hpp` (`rtRestirGi`, `rtMultiBounce`).
- **Testes / Selftest que provam:**
  - `tool_tests.exe`: teste CPU de `rtAccumClampHistory` + normal world-space sob rotação de 90°.
  - `ToolEditor.exe --selftest`: check `RT GI multi-bounce` (sala com 2 rebotes fica iluminada vs 0 sem multi-bounce) e `RT GI camera spin smoothness` (`maxFrameLumaDelta` ao girar 60°/quadro).
  - Bistro (`1280×720` e `1920×1080`, D3D12/Vulkan): medir `rt_lightprism` + `rt_restir` + `rt_accum` em ms com `rtGiRays = 1` + `rtRestirGi = on` vs `rtGiRays = 4` sem ReSTIR.
- **Critério de aceite medido:** giro rápido de câmera (`60°/quadro`) mantém `> 85%` de reaproveitamento temporal em pixels não-desoclusos; `rtRestirGi` com `1 raio/px` reduz variância espacial em `>= 40%` com overhead `<= 0.45 ms` @ 1080p na RX 6500 XT; `0` erros RHI/shader.
- **Risco:** limite de `maxDescriptorSetStorageBuffersDynamic = 8` no Vulkan AMD em `rt_lightprism.hlsl`. Mitigação: validar com `python tools/shaders/check_bindings.py` e manter constantes em `cbuffer` (não SSBO) como já feito em `DdgiProbeListCB`.

### Lote 5 — Suíte de Validação Final Bistro (Suavidade + Custo + Paridade de Backends)
- **Objetivo:** consolidar testes automatizados reproduzíveis de suavidade e performance na cena Bistro e garantir paridade D3D12, Vulkan, OpenGL (fallback) e Software.
- **Arquivos exatos (2 agentes em paralelo):**
  - *Agente A (Automação de Benchmark & Suavidade):* `tools/bench_gi_smoothness.py` (script stdlib Python usando `--console-server` que executa trajetória fixa de câmera + rotação do sol na cena Bistro e coleta `gpuZone["probe_gi"]`, `gpuZone["rt_lightprism"]`, `maxFrameLumaDelta` e `p99` em 720p e 1080p).
  - *Agente B (Selftest + Documentação):* `apps/editor/selftest.hpp` (comandos/checks finais de regressão de `LP-GI 3.0`, `GiVolumeComp` e `rtRestirGi`), atualização de `BOOK.md` e `docs/planos/02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md`.
- **Critério de aceite medido:** todos os testes verdes (`tool_tests.exe`, `lp_ddgi2_tests.exe`, `ToolEditor.exe --selftest`, `ctest`), e tabela final gravada para Bistro D3D12 e Vulkan em 720p e 1080p cumprindo os orçamentos das seções 2 e 4.

---

## 6. O que fica para depois (Fora do Escopo Imediato)

- **GI dinâmico em materiais transparentes / volumétricos** (ler `DdgiSampleVolume` no `volumetric.hlsl` e `transparent` pass).
- **Múltiplos `GiVolumeComp` simultâneos na GPU** (`> 1` volume local ativo ao mesmo tempo com blend N-way): no Lote 3 entra 1 volume local prioritário + cascata Far global (cobre 95% dos cenários de interior/exterior sem multiplicar fetches de textura na RX 6500 XT).
- **RayQuery / DXR 1.1 dentro do `DdgiTrace.compute.hlsl`**: hoje usa BVH software compartilhada (`lpTlasNodes_`) para funcionar em qualquer GPU com compute; adicionar variante `TraceRayInline` fica como otimização posterior para GPUs com RT cores rápidos.
- **OpenGL `LP-GI 3.0` GPU**: OpenGL segue no fallback CPU `GiProbes` (com as correções da Onda 1/2B) até o backlog de paridade GLSL 430 do Plano 03.

---
*O que não foi checado:* não abri `third_party/SpriteUi` nem rodei build/benchmarks (restrição somente leitura); os nomes exatos dos headers de widgets em `third_party/SpriteUi/include/SpriteUI/Widgets/` devem ser confirmados pelo Agente A no início do Lote 3. Risco principal a acompanhar: o limite de 8 storage buffers dinâmicos no Vulkan AMD e o suporte a UAV em `R11G11B10F` na RX 6500 XT.

## Recebido do plano 02 (arquivado em 23/12/2026)

- [ ] **Filtro temporal `GiTemporal`:** histórico do GI com vetores de movimento, para reduzir ruído e atraso. Só entra com medição de que o ruído atual incomoda (lei 74). Antes, conferir se o histórico das próprias sondas já basta.
- [ ] **Normal real no `DdgiTraceDxr`:** hoje a normal do ponto atingido é aproximada, porque o shader não lê os vértices.
