# Documentos Finalizados (`docs/finalizados/`)

Índice consolidado dos 34 documentos concluídos (14 anteriores + 20 planos executados movidos de `docs/planos/` na consolidação de `2026-12-14`):

| Documento | Escopo fechado | Data / Referência |
|---|---|---|
| [06_SPRITEUI.md](06_SPRITEUI.md) | Plano inicial de adoção da biblioteca SpriteUI por fases no editor (superado pela conclusão integral e remoção do ImGui) | Histórico (v0.6) |
| [07_UI_DE_JOGO.md](07_UI_DE_JOGO.md) | Sistema descritivo de UI de jogo (`UiCanvas`, Texto, Painel, Botão, Barra e integração com variáveis do Narrative) | v0.6 |
| [09_TEXTURAS_E_MATERIAIS.md](09_TEXTURAS_E_MATERIAIS.md) | Especificação base de texturas e materiais `.tmat` (albedo, normal, ORM, emissivo, mipmaps e filtragem anisotrópica) | v0.6 |
| [10_FISICA.md](10_FISICA.md) | Integração descritiva da física Newtoon (`engine/physics`: `newtoon_math.hpp`, `newtoon_types.hpp`, `newtoon_bvh.hpp`, `newtoon_jobs.hpp`) | Descritivo |
| [20_COLISAO_CASCO_LOD.md](20_COLISAO_CASCO_LOD.md) | Colisão SAT convexa real (`ShapeType::CustomConvex`) com topologia em cache (`newtoon_hull.hpp`/`newtoon_convex.hpp`) e LOD por distância (`chooseColliderLod`, 24/12/8 pontos) | Sem data no cabeçalho |
| [22_RAYCAST_CILINDRO.md](22_RAYCAST_CILINDRO.md) | Cilindro (`ShapeType::Cylinder` via prisma convexo 16 lados) e raycast único no Newtoon (`Physics.Raycast` / `RaycastAll`) | Fase 1 |
| [26_FISICA_GPU_PROTOTIPO.md](26_FISICA_GPU_PROTOTIPO.md) | Protótipo e benchmark isolado de física de esferas na GPU via compute shader (`tests/gpu_sphere_physics_bench.cpp`, Vulkan) | Experimento / Bench |
| [27_FISICA_HIBRIDA.md](27_FISICA_HIBRIDA.md) | Experimento de física híbrida GPU/CPU (integração e pares na GPU; narrowphase e solver na CPU em `tests/hybrid_physics_bench.cpp`) | Experimento / Bench |
| [28_PARTICULAS_BIBLIOTECA_V2.md](28_PARTICULAS_BIBLIOTECA_V2.md) | Biblioteca CPU de partículas v2 (`engine/particles`: formas de emissão, velocidade, `temp`/`alpha`/`rot`, turbulência e empuxo) | P-A |
| [29_ITEM3_VERSAO_API.md](29_ITEM3_VERSAO_API.md) | Versão (epoch) por componente em `tool::World`, cache de matrizes `beginWorldMatFrame` e assinatura de sombra O(1) (`casterSignatureEpoch`) | Item 3 |
| [30_PARTICULAS_EDITOR.md](30_PARTICULAS_EDITOR.md) | Integração de `engine/particles` (`ParticleFxComp`, presets `smoke`/`fire`/`fluid`, passe GPU com soft particles e bloom) ao editor SpriteUI | P-B (sem data no cabeçalho) |
| [33_TEMPO_GPU.md](33_TEMPO_GPU.md) | Consultas assíncronas de timestamp por passe no RHI (`beginGpuZone`/`endGpuZone`, `gpuZoneMs`/`gpuZones`) via `TOOL_GPU_TIMERS=1` | Cap. 3 RHI (sem data no cabeçalho) |
| [34_OCLUSAO_GPU.md](34_OCLUSAO_GPU.md) | Culling de oclusão por GPU (HiZ) configurável (`RenderSettings::occlusionMode`: `"gpu"`, `"cpu"`, `"off"` e `--occlusion-mode`) | Código entregue |
| [35_PLANO_V09.md](35_PLANO_V09.md) | Plano histórico da versão 0.9 com tarefas F1–F5 conferidas e concluídas no código | v0.9 / conferido 2026-12-09 |
| [36_MIGRACAO_PARTICULAS.md](36_MIGRACAO_PARTICULAS.md) | Remoção do sistema legado `ParticleComp` (`fx.hpp`) e migração integral para `ParticleFxComp` + presets `Particle` no menu `+ Create` | F4/F5 (sem data no cabeçalho) |
| [48_SSR_HIBRIDO_PLANO.md](48_SSR_HIBRIDO_PLANO.md) | Revisão técnica e execução inicial de SSR híbrido Light Prism (`assets/shaders/hlsl/ssr.hlsl`) | Histórico Light Prism |
| [51_DESIGN_FAIXA_LENTA_FISICA.md](51_DESIGN_FAIXA_LENTA_FISICA.md) | Remoção da faixa lenta (G3) na física Newtoon e adição do observador `Stats::restingBodies` (hash `0c1b562672bf6897`, 65 testes) | 2026-12-03 (Escopos A e B) |
| [54_REFLEXOS_E_RAYTRACING.md](54_REFLEXOS_E_RAYTRACING.md) | Diagnóstico de reflexos (SSR após partículas), decisão por reflexo planar para espelhos e passo inicial de Ray Tracing GPU | 2026-12-03 |
| [55_PARTICULAS_ECS.md](55_PARTICULAS_ECS.md) | Biblioteca nativa `engine/particles_ecs` (`tool::particles_ecs`): Fases 1 e 2 (SoA, fluido SPH, nuvens, faíscas e backend compute GPU) | Fases 1 e 2 |
| [61_CONSOLE_INTERATIVO.md](61_CONSOLE_INTERATIVO.md) | Console interativo do editor Etapas A–D (parser, fila, leitura/controle, `perf.bench`/`perf.sweep`/`perf.soak`, pipe nomeado `--console-server` e `tools/console_client.py`) | 2026-12-04 (Etapas A–D) |
| [66_LUZ_VOLUMETRICA.md](66_LUZ_VOLUMETRICA.md) | Marcha volumétrica 3D recortada por mapas de sombra substituindo o Tyndall 2D, `Light Window` e `volDustSpeed` (`0,90 ms` D3D12) | 2026-12-06 / medições 2026-12-07 |
| [68_GI_SONDAS_E_GTAO.md](68_GI_SONDAS_E_GTAO.md) | Grade de sondas GI em CPU (`16x8x16`) com leitura GPU (`0,30 ms` D3D12), GTAO em meia resolução e `Debug: show GI probes` (`probeGiDebug`) | 2026-12-07 (`Q-174`, `Q-177`, `Q-167`) |
| [69_RETOMADA_2026-12-07.md](69_RETOMADA_2026-12-07.md) | Encerramento do marco de 2026-12-07 (`--selftest` 979/0, `tool_tests` 293/0, `Render.CameraMath` 33/33, `Engine_Book.docx` cap. 24) | 2026-12-07 (`258a50c`) |
| [70_SSAO_REFLEXOS_LUZ_SOMBRA.md](70_SSAO_REFLEXOS_LUZ_SOMBRA.md) | Reflexos DXR por camada, seleção GTAO/SSAO (`aoMethod`), divisão de `Settings > Light` e `Shadows`, e `volDustSpeed` | 2026-12-07 |
| [71_FILTRO_E_MIPMAPS.md](71_FILTRO_E_MIPMAPS.md) | Filtragem de texturas em 7 níveis (padrão `Anisotropic 8x`), mipmaps automáticos em CPU e `.ntbc` v3/v4 com mipmaps | 2026-12-07 (`Q-171`) |
| [80_WORLD_BUILDER_PLANO.md](80_WORLD_BUILDER_PLANO.md) | World Builder Lote 1 (`wb.build`/`wb.rebuild`/`wb.clear`/`wb.stats`/`wb.lock_statics`) com isolamento de Undo/Save/Play | 2026-12-10 |
| [81_WORLD_BUILDER_FASE2_IA.md](81_WORLD_BUILDER_FASE2_IA.md) | World Builder Fase 2: núcleo reutilizável de IA em ECS (`engine/ai`, tráfego, pedestres e integração headless/editor) | 2026-12-11 |
| [84_OTIMIZACOES_RHI_RT_OCLUSAO_2026-12-13.md](84_OTIMIZACOES_RHI_RT_OCLUSAO_2026-12-13.md) | Pré-aquecimento em memória `warmShaderMap_`, `frameFence_->Wait` em `beginFrame()`, barreiras Hi-Z/post-dispatch e SpriteUI Etapa 0 | 2026-12-13 (Doc 84) |
| [85_SPRITEUI_EVOLUCAO_ETAPAS_1_A_5_2026-12-13.md](85_SPRITEUI_EVOLUCAO_ETAPAS_1_A_5_2026-12-13.md) | Conclusão das Etapas 1–5 da SpriteUI: Uber-SDF instanciado, `MenuBar` unificado, OKLCH/`ThemeTokens`/`GridLayout`/`Portal`, MTSDF/motion e `UxPrimitives` | 2026-12-13 (Doc 85) |
| [86_MODULARIZACAO_MAIN_SOLID_E_UI_CULL_2026-12-13.md](86_MODULARIZACAO_MAIN_SOLID_E_UI_CULL_2026-12-13.md) | Runtime compute culling da UI (`ui_cull.hlsl` + `UiGpuBackend`), validação Dual Kawase 4K e modularização SOLID de `apps/editor/main.cpp` (7.137 → 2.063 linhas) | 2026-12-13 (Doc 86) |
| [87_LIGHTPRISM_UI_AUDITORIA_E_PROTOCOLO_5MIN_2026-12-13.md](87_LIGHTPRISM_UI_AUDITORIA_E_PROTOCOLO_5MIN_2026-12-13.md) | Light Prism Etapas 0–1 (BVH watertight pilha única, anti-bleeding, `PointShadowForLightIndex` O(1), Fdez-Agüera, Blelloch), causas raiz de UI/frametime e protocolo de 5 min | 2026-12-13 (Doc 87) |
| [88_LIGHTPRISM_ETAPAS_2_A_4_2026-12-13.md](88_LIGHTPRISM_ETAPAS_2_A_4_2026-12-13.md) | Light Prism Etapas 2–4: RT Shadows/MIS Power Heuristic/SVGF À-Trous + variance clamping, `ProbeGrid` toroidal O(1), Tonemap (`AgX`/`KhronosPBRNeutral`) + UI, `CascadeCache` e fundações modulares (GPU DDGI, Froxel Fog, ReSTIR, Shadow Atlas) | 2026-12-13 (Doc 88) |
| [settings_reorganizacao.md](settings_reorganizacao.md) | Reorganização das abas de `Settings` (`Quality`, `Light and Shadows`, `Optimization And Tools`) e compressão `.ntbc` BC1/BC4 no editor | 2026-12-06 |
| [SPRITEUI_NA.md](SPRITEUI_NA.md) | Auditoria técnica estática e plano de evolução original do `third_party/SpriteUi` (referência histórica pré-Etapas 0–5) | 2026-11-23 |
