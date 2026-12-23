# 00 — Master Índice e Roadmap do ToolEngine

> **Fonte Única de Verdade (Single Source of Truth)** para o planejamento ativo em `docs/planos/`.
> Criado em `2026-12-14` após consolidação dos documentos `00`–`83` e exclusão do que já foi executado (o que ainda se consulta está em [`docs/finalizados/`](../finalizados/README.md); foram arquivados, entre outros,  os Planos **84–88**).

---

## 1. Planos ativos (`00`..`05` e `07`..`14`)

Os planos `00` a `05` são a consolidação de 14/12; os planos `07` a `14` vieram depois. Os estados foram conferidos no código em 22/12/2026; o detalhe está no topo de cada plano.

| Ordem | Documento | Prioridade | Escopo Consolidado | Estado |
|---|---|---|---|---|
| **00** | [`00_MASTER_INDICE_E_ROADMAP.md`](00_MASTER_INDICE_E_ROADMAP.md) | **Governança** | Índice mestre, dependências entre frentes, critérios globais de aceite e ponte para documentos finalizados/legados. | **Ativo** |
| **01** | [`01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md`](01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) | **#1 — Fundação** | Auditoria de engenharia de software do Editor/Core, quebra de *God Files* em TUs `.cpp`, sub-contextos explícitos, Undo/Redo delta com *merge*, `ActionRegistry`, contratos de erro (`Result`), observabilidade unificada, versionamento de schema e higiene de build/UI. | **Ativo**: split em `.cpp` pendente (22/12) |
| **02** | [`02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md`](02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md) | **#2 — Iluminação & GI** | Correções de vazamento/estabilidade de GI, evolução de DDGI em compute GPU, controles de qualidade/orçamento da Light Prism, paridade DXR/LightPrism e fechamento das etapas pendentes de iluminação. | **Ativo**: DDGI em GPU feito; o restante segue no 08 (22/12) |
| **03** | [`03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md`](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) | **#3 — GPU & Shaders** | Decomposição de `gpu_renderer.hpp` (6.241 linhas em 22/12; 4.812 no baseline), RenderGraph declarativo com aliasing transiente, pipeline *GPU-driven* (`ExecuteIndirect` / `BatchCB` / Hi-Z em sombras), fonte única HLSL/GLSL, paridade OpenGL/D3D12 e upscalers. | *Parcial; RenderGraph e OpenGL abertos (22/12)* |
| **04** | [`04_PLANO_ECS_FISICA_E_ESCALA.md`](04_PLANO_ECS_FISICA_E_ESCALA.md) | **#4 — ECS & Física** | Escala para 100k–1M entidades (`World`/arquétipos, `em_sync`, streaming de regiões), solver/broadphase/sleep por ilha no Newtoon, partículas ECS GPU no editor e runtime de IA do World Builder (`engine/ai`). | *Parcial (22/12)* |
| **05** | [`05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md`](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md) | **#5 — Ferramentas & Backlog** | PolyMesh/UV no Mesh Editor, Sprite Editor/2D completo, Shader Nodes conectado a materiais `.tmat`, animação esqueletal/Importador glTF-FBX, scripting por arquivo, multitouch, IA local e plataformas futuras. | *Parcial (22/12)* |
| **07** | [`07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md`](07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md) | **Rota Gemini** | Ordem e regras para executar os planos 08, 09 e 10 com Neon e Hydrogen. | *Lotes 0, 1, 2a e 2b feitos; 3 parcial (22/12)* |
| **08** | [`08_PLANO_GI_LIGHTPRISM_V2.md`](08_PLANO_GI_LIGHTPRISM_V2.md) | **GI Light Prism v2** | LP-GI 3.0 e melhorias no GI do RT. | *Parcial: espaçamento e reinício de sondas feitos; filtro temporal e gamma pendentes (22/12)* |
| **09** | [`09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md`](09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md) | **Sprite e Sprite Editor** | Sprite branco e editor novo sobre o SpriteUI. | *Parcial: lote 1 feito; editor novo pendente (22/12)* |
| **10** | [`10_PLANO_ANIMACAO.md`](10_PLANO_ANIMACAO.md) | **Animacao** | Timeline, glTF com ossos, skinning GPU, API de script. | *Planejado; nada dos lotes novos (22/12)* |
| **11** | [`11_PLANO_MCP_FERRAMENTAS.md`](11_PLANO_MCP_FERRAMENTAS.md) | **MCP e ferramentas** | Expansão da ponte MCP: mais comandos e acesso aos scripts. | *Lote 1 feito; lotes 2 a 4 pendentes (22/12)* |
| **12** | [`12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md`](12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) | **Arquitetura** | Ordem e critérios das 10 etapas, a partir das duas auditorias externas. | *Etapas 1 e 2 escritas; Etapa 3 parcial (22/12)* |
| **13** | [`13_PLANO_NEWTOON_GPU.md`](13_PLANO_NEWTOON_GPU.md) | **Física** | Física simples na GPU, com botão "Newtoon on GPU" em Settings e escolha por objeto. | *Planejado, sem código (22/12)* |
| **14** | [`14_PLANO_PENDENCIAS_E_ESTABILIDADE.md`](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) | **Ordem atual** | Pendências, estabilidade e travadas. | *Em execução; inclui as duas auditorias de 22/12, conferidas no código* |

**Planos acrescentados depois:** [07](07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md), [08](08_PLANO_GI_LIGHTPRISM_V2.md), [09](09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md), [10](10_PLANO_ANIMACAO.md), [11](11_PLANO_MCP_FERRAMENTAS.md), [12](12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md), [13](13_PLANO_NEWTOON_GPU.md) e [14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). **A ordem de trabalho atual está no plano 14**; o 12 detalha as etapas de arquitetura.

> **Nota sobre dependência estrutural:** O **Plano 01 (Prioridade #1)** é pré-requisito de produtividade e segurança para os Planos 02–05. Isolar `editor_state.hpp`, `selftest.hpp` e os painéis em `.cpp` dedicados elimina cascatas de recompilação (`/LTCG` / `CMAKE_INTERPROCEDURAL_OPTIMIZATION`) e cria as fronteiras limpas necessárias para evoluir renderização, ECS e ferramentas sem regressões cruzadas.

### Pendências herdadas de documentos arquivados (22/12/2026)

Sem dono em outro plano; detalhes na seção "Referência herdada" do [`BOOK.md`](../../BOOK.md).

- Física: malha triangular estática, `SphereCast`/`BoxCast`/`CapsuleCast` e colisor cápsula (nenhum existe no código).
- Texturas: compressão offline BC7/BC5 ou KTX2 na exportação.
- Oclusão por GPU: medir CPU × GPU (`--ecs-mover` e `--instances`, `TOOL_GPU_TIMERS=1`); cobrir sombra, prepasso, emissão e `--gpu-motion`; testar em D3D12.
- ECS: medir de novo o quadro de movers 100k/50k com a máquina ociosa.
- Partículas: `compactDead()` serial, reserva de memória por emissor, medições de escala, fluido e passo na GPU.
- Shader Nodes e Fluid: itens (a), (b), (c) e (e) do Escopo 17 do BOOK (escolha do grafo no editor de partículas, Fluid ligado às partículas, curva SSS por material, verificação visual).

---

## 2. Roadmap Estratégico e Portões de Avanço

```mermaid
flowchart LR
    P1["01 Fundação: Editor, Core,<br/>TUs .cpp, Undo Delta, Erros & Telemetria"] --> P2["02 GI / DDGI &<br/>Controles Light Prism"]
    P1 --> P3["03 RenderGraph Declarativo,<br/>Split gpu_renderer & Shaders"]
    P2 --> P3
    P1 --> P4["04 Escala ECS, Física<br/>Newtoon & IA / Partículas"]
    P3 --> P4
    P1 --> P5["05 Ferramentas de Editor,<br/>2D/Mesh/ShaderGraph & Futuro"]
    P3 --> P5
    P4 --> P5
```

| Fase do Roadmap | Plano | Meta Objetiva | Portão de Saída (Critério Mensurável) |
|---|---|---|---|
| **Marco 1 — Base Sólida** | **01** | Eliminar *God Files* do editor em headers, introduzir `ICommand` delta + `ActionRegistry`, `Result<T, Error>`, telemetria hierárquica e fechar dívidas abertas de Settings/Frame Pacing/Higiene. | Build incremental de UI/editor em segundos (sem rebuild total); `--selftest` modular verde; 0 avisos `LNK C4743` / `C4456` / `C4457`; fuzz de `.scene.json`/`.ntbc` sem crashes. |
| **Marco 2 — Iluminação Sólida** | **02** | Estabilizar DDGI/Sondas, controle de orçamento e qualidade RT/GI sem *light leaking* ou stalls de BVH/TLAS. | `perf.bench` e `perf.soak` estáveis em D3D12 e Vulkan dentro do orçamento de quadro; paridade visual validada entre modos. |
| **Marco 3 — GPU End-to-End** | **03** | Dividir `gpu_renderer.hpp`, adotar RenderGraph declarativo com aliasing, unificar pipeline de shaders e fechar lacunas OpenGL/D3D12/FSR/XeSS. | `gpu_test` 100% verde em D3D12, Vulkan e OpenGL; `occlusion_gpu_vulkan` sem intermitência; `BatchCB`/Hi-Z/culling unificados. |
| **Marco 4 — Escala de Simulação** | **04** | Escalar `World` + `EntityManager` + `Newtoon` + `particles_ecs` + `engine/ai` para dezenas/centenas de milhares de objetos sem picos > 16,67 ms. | `--ecs 100000` e `wb.build` medidos com perfil estável e 0 alocações por tick em estado estacionário. |
| **Marco 5 — Produção & Ferramentas** | **05** | Completar fluxos autorais (PolyMesh/UV, Sprite/2D, `.tmat` + Shader Nodes, animação esqueletal, scripts por arquivo, multitouch). | Fluxos ponta a ponta testados no editor real + suíte automatizada por domínio. |

---

## 3. Histórico Concluído e Arquivado (`docs/finalizados/`)

O que foi executado está no [`BOOK.md`](../../BOOK.md) e no `docs/livro/Engine_Book.docx`; os poucos documentos que ainda servem estão em [`docs/finalizados/README.md`](../finalizados/README.md). Os marcos abaixo **já estão entregues no código** e **não devem ser reabertos** como pendências neste roadmap:

- **Planos 84–88 (2026-12-13):**
  - **Plano 84** (Engine Book cap. 25, Doc 84): Pré-aquecimento em memória `warmShaderMap_`, desacoplamento de `frameFence_->Wait` para `DiligentDevice::beginFrame()`, barreiras explícitas de transição pós-dispatch/Hi-Z (`transitionToShaderResource`) e SpriteUI Etapa 0 (SDF hit-test, `clipIndex`, `LightenColor` premultiplicado, `fwidth`). *(Nota em aberto herdada: intermitência do `occlusion_gpu_vulkan` na RX 6500 XT segue para o Plano 03).*
  - **Plano 85** (Engine Book cap. 25, Doc 85): SpriteUI Etapas 1–5 (Uber-SDF instanciado, `MenuBar` unificado, OKLCH/`ThemeTokens`/`GridLayout`/`Portal`, MTSDF/motion e `UxPrimitives`).
  - **Plano 86** (Engine Book cap. 25, Doc 86): Primeira extração SOLID de `apps/editor/main.cpp` (7.137 → ~2.069 linhas via 5 headers controladores), validação Dual Kawase 4K e infraestrutura de culling compute UI (`ui_cull.hlsl`).
  - **Plano 87** (Engine Book cap. 25, Doc 87): Light Prism Etapas 0–1 (travessia BVH watertight com pilha única, anti-bleeding de sondas, `PointShadowForLightIndex` O(1), Fdez-Agüera multi-scattering, Blelloch `ClusterScan`), eliminação de causas raiz de UI piscando/escura (restauração de *Painter's Order* determinística em `ui_gpu_backend.hpp`), `DynamicTimer1ms`, worker `sysmon`, correções de Play ECS/Física e protocolo de 5 min (`tools/perf_protocol_5min.txt`).
  - **Plano 88** (Engine Book cap. 25, Doc 88): RT Shadows/MIS Power Heuristic/SVGF À-Trous + variance clamping, `ProbeGrid` toroidal O(1), Tonemap (`AgX`/`KhronosPBRNeutral`), `CascadeCache` e fundações modulares (GPU DDGI, Froxel Fog, ReSTIR, Shadow Atlas).
- **Marcos anteriores consolidados em `docs/finalizados/`:** Remoção integral do ImGui, `TOOL_GPU_TIMERS=1`, readback assíncrono / cópia por vista na GPU, luz volumétrica 3D (Engine Book cap. 24), GI por sondas + GTAO (`68`), SSAO/DXR (`70`), filtragem anisotrópica + mipmaps + `.ntbc` v3/v4 (`71`), partículas v2 (`30`, `36`), Newtoon colisão convexa LOD + remoção da faixa lenta (`20`, `51`), `Q-203`..`Q-214` (UI/2D/Shader Nodes/Sprite Editor base).

---

## 4. Mapeamento dos Documentos Legados (`docs/planos/`)

Os documentos anteriores (`00_CHECKLIST.md`, `00_PENDENCIAS_1_0.md`, `00_ROADMAP.md`, `01`–`83`) passam a atuar apenas como **histórico de referência / origem de requisitos**. Nenhuma nova tarefa deve ser adicionada a eles; itens ainda abertos foram destilados para os Planos `01`–`05`:

| Documentos de Origem | Destino no Novo Planejamento |
|---|---|
| `01_FALHAS_E_AVISOS_ENGINE.md`, `03_DESEMPENHO_EDITOR.md`, `04_PENDENCIAS_EDITOR.md`, `11_USABILIDADE_SPRITEUI.md`, `14_LIMPEZA_DO_REPOSITORIO.md`, `16_ANALISE_USABILIDADE.md`, `18_REVISAO_SETTINGS.md`, `39_SPRITEUI_E_SPRITE_RENDERER.md`, `41_TAREFAS_PEQUENAS.md`, `44_LISTA_PROBLEMAS_REFATORACAO.md`, `46_OTIMIZACAO_SPRITEUI.md`, `52_REFINAMENTO_ARQUITETURA.md`, `57_VISTORIA_ARQUITETURA.md`, `60_ORGANIZACAO_E_LIMPEZA.md`, `64_ARQUITETURA_FPS.md`, `65_FRAME_PACING.md`, `73_REVISAO_ARQUITETURA_2026-12-09.md`, `78_PLANO_UI_CAUSA_RAIZ.md`, `79_ESTUDO_JITTER_UI_GPU_E_EDITORES.md`, `83_AUDITORIA_PLANO_EXECUCAO.md` (itens de engenharia/editor/UI/observabilidade/build) | **Plano 01** (`01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md`) |
| `59_MELHORIAS_LIGHT_PRISM.md`, `67_ESTUDO_SOLIS.md`, `76_*`, `82_*`, itens GI/DDGI/BVH/TLAS de `62_FILA_DE_TRABALHO.md` | **Plano 02** (GI / DDGI & Light Prism) |
| `02_RENDER_DRAW_CALLS.md`, `32_*`, `34_*`, `37_*`, `38_*`, `48_*`, `54_*`, `56_*`, `72_*`, `74_*`, `75_*`, itens de GPU/RenderGraph/Shaders de `62_FILA_DE_TRABALHO.md` e `83` | **Plano 03** (GPU End-to-End, RenderGraph & Shaders) |
| `12_*`, `19_*`, `26_*`, `27_*`, `40_*`, `42_*`, `50_*`, `51_*`, `55_*`, `80_*`, `81_*`, itens ECS/Física/IA/Partículas de `62` e `83` | **Plano 04** (ECS, Física & Escala) |
| `13_*`, `15_*`, `45_*`, `49_*`, `53_*`, `58_*`, `61_*` (Etapa D), `77_*`, `SHADERS_E_MATERIAIS.md`, `novas_tecnicas.md`, backlog H de `62` | **Plano 05** (Ferramentas Editor, IA & Backlog) |
| `00_CHECKLIST.md`, `00_PENDENCIAS_1_0.md`, `00_ROADMAP.md`, `62_FILA_DE_TRABALHO.md` | Painéis históricos de contagem/auditoria; substituídos progressivamente por `00`–`05` (arquivamento em lote após consolidação dos planos `02`–`05`). |

---

## 5. Regras de Execução e Verificação (Padrão do Projeto)

1. **Verificação antes de declarar concluído:** Nenhum item muda para concluído sem evidência objetiva após a edição final:
   - Compilação limpa do alvo alterado (`Release` / `Debug` relevante).
   - Execução de `tool_tests.exe`, `ToolEditor.exe --selftest` e `ctest` filtrado/completo pertinente.
   - Para mudanças visuais/GPU: validação em janela real nos backends suportados (D3D12, Vulkan, OpenGL quando aplicável) e registro de captura/métrica.
   - Para otimizações: medição **antes e depois** no mesmo cenário e hardware (ex.: `perf.snapshot` / `perf.soak` / `tools/perf_protocol_5min.txt`).
2. **Sem duplicação nem atalhos:** Toda correção deve atacar a causa raiz arquitetural; código novo compartilhado não deve ser copiado entre painéis, scripts ou shaders.
3. **Integridade de dados e contratos:** Interfaces públicas e formatos persistidos (`.scene.json`, `.ntbc`, `editor_settings.json`, `project.json`) exigem validação explícita de versão/limites e testes de regressão.
