# 73 - Revisão de arquitetura e próximas etapas (2026-12-09)

Revisão só de leitura, feita com quatro subagentes (Sonnet) e conferida por amostragem no código.
Referências usadas: fluxos determinísticos e metas adaptativas, modularidade desmontável e co-design de hardware, metodologia do quebra-cabeça, governança de segurança (OWASP ASVS 5.0, STRIDE e CVSS v4.0).
Relatórios completos dos subagentes (temporários) ficaram na pasta de rascunho da sessão: `review_docs.md`, `review_arquitetura.md`, `review_limpeza.md` e `review_spriteui.md`.

Grau de certeza de cada afirmação:
- **[V]** verificado no repositório por mim;
- **[S]** dito por subagente e não conferido;
- **[H]** hipótese a medir.

## 1. Tarefa extra: SpriteUI (feita)

O usuário enviou 7 headers de proposta (`SpriteUi.zip`, marcados "precisa de revisão antes de serem aplicadas").

| Proposta | Decisão | Motivo |
|---|---|---|
| DynamicTheme | Adotado em parte: mistura de cores em OKLab | O OKLab não existia. A versão adotada trabalha em cor linear e foi para um .cpp com teste |
| MicroInteractions | Adotado em parte: mola e 3 easings | A mola original diverge com quadro lento. Ripple, Magnetic e FocusRing ficam de fora: não há primitivo de render para eles |
| ExtendedPresets | Só o Minimal, no `StyleKind` real | O `ExtendedStyleKind` duplicava o `StyleKind`. Glass e Neumorph exigem blur e sombra dupla, que o renderer não tem |
| ResponsiveLayout | Adotado em parte: Breakpoint, GridColumnCount e ShouldUseRow | Os tokens e o DPI duplicavam `LayoutTokens`, `UIScale` e `StylePreset` |
| PixelEffects | Rejeitado | Duplica o `PanelSdf.hpp`, faz efeitos por pixel na CPU e divide por zero no blur 0 |
| PerformanceOptimizations | Rejeitado | Ordenava por material antes da ordem de pintura (contraria `DrawList.cpp:168`). O cache de layout ficava velho e era O(n²) |
| DesignSystem | Rejeitado | Fachada que acopla Widgets a Rendering e recalcula a paleta a cada chamada |

Risco comum a todas as propostas: as cores vinham como hex/255 (sRGB), mas a SpriteUI usa RGBA linear com alfa premultiplicado (`Style.hpp:7`) **[V]**.

O que entrou em `third_party/SpriteUi`:
- `Core/ColorMix` (`MixOklabPremultiplied`, `MixOklabStraight`) e `Widgets::MixPalettes`;
- `Animation/Spring`, com dt limitado a 1/30 s em 8 subpassos;
- `Easing::EaseInQuad`, `EaseOutCubic` e `EaseOutBack`, no fim do enum;
- `StyleKind::Minimal`;
- `Patterns::Breakpoint`, `BreakpointFromWidth`, `GridColumnCount` e `ShouldUseRow`.

Também foram atualizados testes, CHANGELOG, IMPLEMENTATION_STATUS e API_REFERENCE.

Validação **[V]**:
- ctest da SpriteUI standalone: 41/41 (antes 39/39);
- alvo `spriteui_check_headers` compila.

Ainda falta o build do editor com a SpriteUI nova (os .cpp novos entram no alvo da lib).

## 2. Estado do projeto: feito e pendente

- Fila 62: 23 feitos, 1 duplicado e 157 abertos. Checklist 00: 208 `[x]` e 71 `[ ]` (recontado na TASK-03).
- Últimos fechados (12-07): luz volumétrica (66), GI por sondas e GTAO (68), SSAO/DXR (70), filtro e mipmaps (71), Q-152 e Q-181.
- Marcados como abertos no checklist, mas já feitos no código. Corrigir o checklist:
  - `eachTagged`: `engine/ecs/include/tool/ecs/world.hpp:342` **[V]**;
  - Refit da BVH no editor: `editor_state.hpp:495-498`, contadores de refit **[V]**;
  - timestamps de GPU (`TOOL_GPU_TIMERS`), remoção do ImGui, Sprite Editor e SpriteRenderer, Rt/Bvh da Light Prism, CSM **[S]**;
  - Q-042 duplica o Q-171, que está feito **[S]**.
- Contagens velhas ou contraditórias **[S]**:
  - o 62 diz "17 feitos, 163 pendentes";
  - o `00_PENDENCIAS_1_0` diz "135/23/73";
  - os docs 17, 56_RAYTRACING e 09 dizem "nada implementado";
  - há números duplicados (56_*, 66_*) e títulos internos errados (58 diz "48", 59 diz "51");
  - `docs/00_INDICE.md` é de 11-22 e não lista os docs 40 a 72.
- Candidatos a ir para `docs/planos/arquivo/` **[S]**:
  - 66_ANEXO_GEMINI e 63_RETOMADA;
  - 43, 47 e 56_DOCUMENTO_EXECUCAO (superados pelo 62);
  - 08, 17 e 36 (partículas antigas) e 09;
  - 06 e 11 (ainda citam ImGui);
  - 21 a 25 (revisões Opus antigas);
  - 12, 14 e 35.

## 3. Arquitetura

```mermaid
graph LR
  math --> render
  rhi --> render
  particles --> render
  particles_ecs --> render
  LightPrism --> render
  render --> assets
  render --> editor
  assets --> editor
  physics --> editor
  Newtoon -. "compilado dentro do consumidor" .-> physics
  rhi --> SpriteUi_ToolEngineRhi
  SpriteUi --> editor
  SpriteUi_ToolEngineRhi --> editor
  rhi_diligent --> editor
  fidelityfx --> render
  platform_sdl3 --> editor
  audio_miniaudio --> editor
```

Pontos fortes:
- não há ciclos;
- `engine/` não inclui nada de `apps/` **[S]**;
- LightPrism, Newtoon e SpriteUi têm CMake e testes próprios e compilam sozinhas. Os únicos includes de `tool/` são de nome (Newtoon) ou estão num adaptador opcional (SpriteUi) **[S]**.

Problemas, por classe (causa raiz antes do sintoma):

| # | Classe | Achado | Evidência |
|---|---|---|---|
| A1 | Elo oculto | Shaders da Light Prism em duas pastas (`assets/shaders/lightprism` e `third_party/LightPrism/shaders`). Alguns são idênticos, mas Cluster, ClusterLighting, Ibl (registradores diferentes) e Shadow divergem, sem mecanismo de sincronia | [S] |
| A2 | Elo oculto | 10 shaders soltos na raiz de `assets/shaders` (legado) ao lado de `hlsl/`. O `lighting.hlsli` da raiz difere do de `hlsl/` | [V] |
| A3 | Elo oculto | Structs copiados entre C++ e HLSL (`GpuLight`, `InstanceGPU`, `ClusterLight`, constantes do ProbeGrid). `InstanceData` aparece em 5 HLSL. O teste `Shaders.Bindings` só confere registradores, não o layout dos structs | [S] |
| A4 | Estado global | `static std::vector<Work>` em `em_sync.hpp:252` e `static unordered_map` em `:648`, no caminho quente do Entity Manager. Não é thread_local | [V] |
| A5 | Desmontagem | LightPrism RT/GI, volumétrico, FSR, Newtoon, partículas e Entity Manager só desligam em runtime. Em build saem de verdade: SDL3, miniaudio, Diligent, D3D11/12, FidelityFX e o editor | [S] |
| A6 | Desmontagem | `TOOL_WITH_SPRITEUI` existe no CMake do editor (`apps/editor/CMakeLists.txt:23,308`), mas o editor inclui a SpriteUi 178 vezes sem guarda, então desligar não compila | [V] / [S] |
| A7 | Duplicação | A lista de libs do editor está copiada em cerca de 20 alvos de teste em `apps/editor/CMakeLists.txt` | [S] |
| A8 | Módulo raso | `tool_physics` compila `newtoon_engine.cpp` dentro de cada consumidor, em vez de linkar uma lib do Newtoon | [S] |
| A9 | Tamanho | `main.cpp` tem 6565 linhas, `selftest.hpp` 4426, `editor_state.hpp` 3294 e `gpu_renderer.hpp` 4616 | [S] |

Segurança (STRIDE, foco na engine local):
- não há rede nem servidor. A fronteira de confiança é **arquivo carregado do disco**: cena, `.ntbc`, modelos, fontes, scripts nativos (`EntityManagerScript.tool.cpp`);
- já existe `tests/fuzz` na SpriteUI;
- falta fuzz nos parsers de cena e `.ntbc` (categoria D, travamento por arquivo malformado);
- falta uma decisão documentada sobre scripts nativos: um script nativo é código do usuário com privilégio total (categoria E).

Proposta: um pedido de revisão de segurança SEC-REQ-0001 (CVSS-B a calcular), para quando houver distribuição de jogos ou projetos de terceiros.

## 4. Limpeza

Feita em 2026-12-09, com o sim do usuário. Foram liberados 13 GB no disco C: (de 193 para 206 GB livres).
- Apagados os 5 worktrees órfãos, `build/beta`, `build/editor`, `search.py`, `search_output.txt` e `Engine_Book.backup.docx`.
- Removidos com `git worktree remove` os 2 worktrees registrados. O branch `worktree-agent-a820d221d7f507a00`, que já estava em main, foi apagado.
- No `.gitignore`, a entrada velha "Engine Book.docx" saiu e entraram `.claude/worktrees/` e `.claude/settings.local.json`.
- Continuam no lugar: o worktree `optimistic-shamir-c11104` (WIP N01, aguarda decisão), `docs/livro/em_andamento/` e `build_log.txt`.

Tabela original:

| Item | Tamanho | Recomendação | Observação |
|---|---:|---|---|
| `.claude/worktrees/` órfãos sem `.git` (agent-a33499…, agent-abdc45…, epic-khorana, agent-ad184c…, clever-goldwasser) | ~8,3 GB | Apagar | Só sobras de build [S] |
| Worktrees registrados `agent-a820d221…` e `laughing-wozniak-995a67` | — | `git worktree remove` | Já contidos em main [S] |
| Worktree `optimistic-shamir-c11104` | 696 MB | Decidir | Tem o commit "WIP N01: fontes do projeto", que não está em main [V] |
| `build/beta`, `build/editor` | ~5,7 GB | Apagar | Saídas dos presets `beta` e `editor` (`CMakePresets.json:26,104`), regeneráveis. O build oficial usa `out/` e `build/editor-gpu` [V] |
| `search.py`, `search_output.txt` (raiz, rastreados) | 856 KB | Apagar | Q-108 [S] |
| `build_log.txt` | 285 KB | Manter | O `build_editor.bat` o recria a cada build |
| `docs/livro/Engine_Book.backup.docx` | — | Apagar | Nada o referencia [S] |
| `docs/livro/em_andamento/` | 66 arquivos | Só depois da republicação do livro | Ainda falta atualizar `checks.txt` e reconstruir com `mkbook.py`. Antes de apagar, mover `mkbook.py`, `chart.py`, `charts_data.py` e `ferramentas/` para `tools/livro/` |
| `.gitignore` | — | Ajustar | Adicionar `.claude/worktrees/` e `.claude/settings.local.json`. Corrigir a entrada "Engine Book.docx", que tem espaço e não bate com o arquivo |

Manter: `Projeto Final/` (incluindo `spikes.log`, `editor_settings.json`, `editor_theme.json`), `docs/imagens`, `apps/editor/tests/data/*`, `out/` e `build/editor-gpu`.

## 5. Próximas etapas (em ordem)

Cada etapa tem critério de aceite mensurável. Nenhuma começa sem o build e os testes da anterior.

| ID | Etapa | Depende de | Aceite |
|---|---|---|---|
| TASK-01 | Build Release do editor com a SpriteUI nova. Selftest D3D12 e Vulkan, `tool_tests`, ctest | — | Selftest sem falhas nas duas APIs; ctest só com as falhas já conhecidas |
| TASK-02 | Limpeza da seção 4 (após o sim do usuário) e ajuste do `.gitignore` | — | **Feita em 2026-12-09**: 13 GB liberados (ver seção 4) |
| TASK-03 | Docs: corrigir o checklist (itens já feitos), contagens do 62, `00_INDICE.md`, renumerar 56_* e 66_*, mover os superados para `arquivo/` | — | **Feita em 2026-12-09**: contagens batem com o 62 (ver resumo abaixo da tabela) |
| TASK-04 | A1 e A2: uma fonte só para os shaders da Light Prism (copiar no build ou incluir de `third_party`); apagar o legado da raiz de `assets/shaders` | TASK-01 | Selftest e imagem iguais; grep sem cópias |
| TASK-05 | A3: teste de layout C++/HLSL (tamanho e offsets de `GpuLight`, `InstanceGPU` e ProbeGrid) | TASK-04 | O teste falha ao mudar um campo de um lado só |
| TASK-06 | A4: `work` e `grid` do `em_sync` viram membros do Editor | — | Selftest; sem estado `static` mutável no em_sync |
| TASK-07 | 1M de objetos: regiões automáticas do Entity Manager (grupos por área, culling hierárquico, streaming de objetos comuns) | TASK-06 | Medir com o bench do EM em cópia no `%TEMP%`: 1M parado ≤ 5,2 ms em Vulkan (doc 40) e sincronização incremental sem varredura completa |
| TASK-08 | Q-172 (cena em HDR linear e escolha do tonemapper; o ACES já existe) e Q-173 (cubemap do céu) | TASK-01 | Imagem nas duas APIs; FPS do bench_mj2 sem perda acima de 3% |
| TASK-09 | A5 e A6: flags de build reais para LightPrism RT/GI, volumétrico, Newtoon e SpriteUi | TASK-04 | Matriz de build: núcleo mínimo, núcleo + 1 módulo e completo, todos compilando |
| TASK-10 | Fuzz dos parsers de cena e `.ntbc`; decisão documentada sobre scripts nativos (SEC-REQ-0001) | — | Fuzz por 10 min sem crash |
| TASK-11 | Levar para a SpriteUI, como funções nativas, as melhorias de UI que hoje só existem no editor (`apps/editor`: tema, docking e abas, scrollbars, color picker, listas, campos com slider e valor, etc.). Primeiro um inventário do que é genérico e do que é do editor; depois portar um item por vez, deixando o editor como consumidor | TASK-01 | Cada item portado tem teste na SpriteUI; o editor usa a versão da lib sem perder nada (selftest sem falhas); nenhum include de `apps/` dentro da SpriteUI |

TASK-03 (feita em 2026-12-09): 11 itens do checklist marcados `[x]` com arquivo:linha; 62 com contagem real (23 feitos, Q-042 duplicata do Q-171, 157 abertas, Q-108 parcial) e as outras contagens apontam para ele; 11 planos superados movidos com `git mv` para `planos/arquivo/` (o que resolveu as duas duplicatas 56 e 66, sem renomear); títulos do 58 e do 59 corrigidos; `00_INDICE.md` reescrito. Ficaram fora: 06, 09, 11, 12, 14, 35 e 36 (ainda abertos ou citados por código).

Pendências herdadas da sessão anterior, que entram junto:
- vazamento de luz nas quinas da GI (o Standard continua sem sondas);
- validação final da Q-171 (D3D12 com samplers fixos);
- republicação do livro.

## 6. Placar do ciclo

| KPI | Nota | Base |
|---|---:|---|
| ICD (clareza determinística) | 70% | As etapas têm aceite mensurável, mas faltam algoritmos passo a passo para TASK-07 e TASK-09 |
| TECR (causa raiz) | 85% | As propostas da SpriteUI foram cortadas na causa (cor linear, ordem de pintura); a duplicação de shaders segue aberta |
| CIM (isolamento modular) | 55% | 3 libs saem limpas; 6 recursos só desligam em runtime |
| CDSA (segurança) | 40% | Fronteira mapeada; sem fuzz de parser nem ADR de scripts |
| TRA (ambiguidades) | 80% | O Q-172 ficou definido; os limiares de breakpoint (600/1024/1440) são escolha minha, a confirmar |

S(1) = 66%, abaixo da meta inicial de 85%. Gargalo: isolamento modular e segurança. Próximo ciclo: TASK-04, TASK-06 e TASK-09 sobem o CIM; TASK-10 sobe o CDSA. Meta ajustada M(2) = 82%.

## 7. Andamento em 2026-12-09 (tarde)

- **TASK-01 feita.** Build Release do editor com a SpriteUI nova. Selftest 983/0 em D3D12 e em Vulkan, `tool_tests` 297/0.
- **`gpu_test` voltou a passar** (D3D12 e Vulkan OK). Eram dois defeitos:
  - **Mipmap/aniso:** o cache de malhas da GPU usa o endereço do `Mesh` como chave (`gpu_renderer.hpp`, `meshes_[&m]`). O teste reaproveitava o slot de pilha e recebia a malha velha. Corrigido no teste com `gpu.forget` após cada `Mesh` local.
  - **Bloom:** o bloom da GPU mudou em 12-04 (gaussiana de 13 taps, joelho, média de Karis, segunda passada com passo 2), mas o espelho da CPU `applyGlowRgba8` não. A CPU agora espelha `runBloom` + `bloom.hlsl`. Halo: GPU 10254 px, CPU 10022 px.
- **Motion vectors finalizados (passo 7 do `motion_vectors.md`):**
  - céu reprojetado no infinito;
  - objetos da lista da CPU com movimento próprio (`setMotionKey`);
  - teleporte em desfazer/refazer, Play/Stop, abrir cena e nova cena.
  - Selftest 1001/0 nas duas APIs e `tool_tests` 300/0, conferidos por mim. O custo da zona `motion` não foi medido.
- **Upscalers:** estudo em `docs/estudos/UPSCALERS_FSR4_DLSS_XESS.md`.
  - O FSR 4 já é a versão 4.1.2 (DLLs 4.1.2.4555); não há atualização a fazer.
  - O pacote do Streamline baixado é ARM64: é preciso o x64.
  - O XeSS 3.0.2 roda em AMD (DP4a), então pode ser testado aqui.

Novos itens para a fila:

| ID | Item | Aceite |
|---|---|---|
| TASK-12 | Interface única de upscaler (FSR 4, XeSS, DLSS como módulos de build), XeSS primeiro, depois `initDx12` do FSR 4 (declarado e sem implementação), depois DLSS D3D12 (pacote x64) | XeSS e FSR 4 em D3D12 e Vulkan com o teste de brilho; DLSS só detecção e fallback nesta GPU |
| TASK-13 | Cache de malhas da GPU por identificador único em vez de endereço (risco real: `Mesh` recriado no mesmo endereço mostra a malha antiga) | Teste que recria um `Mesh` no mesmo slot e espera a malha nova |
| TASK-14 | OpenGL: gerar `volmarch`/`volblur`/`volapply` em GLSL (a luz volumétrica não tem GLSL e o `gpu_test opengl` acusa 9 erros); textura, mip e 3000 draws também falham no GL | `gpu_test opengl` sem erros novos |
| TASK-15 | `applyBloomRgba8` (bloom com limiar, só na CPU) ainda tem os pesos antigos | Mesmo espelho da GPU do `applyGlowRgba8` |
| TASK-16 | `occlusion_gpu_vulkan` falha quando roda em paralelo com outros testes de GPU | Marcar os testes de GPU como `RUN_SERIAL` no CTest |
| **TASK-17 (extra urgente)** | Revisão externa de gargalos e Rendering Paths configuráveis (`docs/estudos/REVISAO_GARGALOS_RENDERING_PATHS.md`). O documento cobre: render graph com aliasing de alvos transientes, pipeline GPU-driven fechado (indireto por PSO), shaders em fonte única (Slang), UI retida por painel na SpriteUI, divisão do `editor_state`, 7 Rendering Paths (Vertex Lit, Forward, Forward+, Deferred, Clustered, Prism e Prism+ com Visibility Buffer), modos nativos na Light Prism (tile 2.5D e cluster 3D) e o estudo Diligent contra RHI direto. Plano e fases no doc 74. Vem antes da TASK-12 | Cada afirmação conferida no código antes de virar trabalho; cada fase com medida antes e depois na RX 6500 XT |

**TASK-17, andamento (2026-12-09):** rodada da cena Bistro concluida, plano seguinte no doc 75.

- Revisao externa conferida no codigo (doc 74, secoes 1 a 3): uber-shader GLSL FALSO (gerado); GPU-driven PARCIAL; render graph CONFIRMADO; UI PARCIAL; monolitos CONFIRMADO; os trechos de codigo nao encaixam na API real.
- P0 medido: o quadro de referencia e limitado pela GPU (RT da Light Prism ~3,6 ms); P1 (UI) e P2 (sombras) nao passaram no gate.
- P2b FEITO: BVH do RT com 100 mil instancias, de 20,1 para 4,9 ms com a cena parada e de 80,4 para 7,7 ms com um objeto andando.
- Proximo: TASK-12 (upscalers); P2c e o RT da Light Prism ficam na fila 62.
