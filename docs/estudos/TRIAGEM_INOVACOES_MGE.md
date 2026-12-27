# Triagem Prioritaria — Inovacoes e Recursos para MGE

> **Fonte:** `docs/estudos/Inovações e Recursos para MGE.docx` (corpo completo: secoes 1–8 + 6 tabelas)
> **Data:** 27/12/2026
> **Responsavel:** Juiz (triagem somente leitura, sem build, sem alteracao de codigo)
> **Base de conferencia:** varredura direta no repositorio (`engine/`, `apps/`, `third_party/`, `tests/`, `tools/`), [`LISTA_DO_JUIZ.md`](../processos/LISTA_DO_JUIZ.md), [`BUGCOUT.md`](../referencia/BUGCOUT.md) e [`140_LEIS_DE_ENGENHARIA.md`](../140_LEIS_DE_ENGENHARIA.md).

---

## Resumo de Legenda

- **Prioridade:** `P0` (desbloqueia estabilidade/gargalo atual ou fecha pre-requisito), `P1` (alto retorno por esforco, pronto para producao apos P0), `P2` (valor real, mas escopo medio/alto ou depende de P1), `Adiar` (pesquisa experimental, toolchain imatura ou viola Lei 4/5 hoje).
- **Status na MGE:** **Completo** (ja presente em producao), **Parcial** (base/interface/arquivo ja existe, falta ligar ou evoluir), **Novo** (nao encontrado no codigo atual).
- **Impacto / Esforco:** `Alto/Medio/Baixo` × `Baixo/Medio/Alto/Epico`.

> **Ressalva da Lei 9 (Dependencias externas):** Qualquer biblioteca nova (`glaze`, `xatlas`, `elalish/manifold`, `Basis Universal`, `bc7enc_rdo`, `Google FuzzTest`, `OpenColorIO`) exige justificativa e plano de saida antes de entrar.
> **Ressalva da Lei 4 e Lei 5:** Recursos avancados de animacao, path tracing completo e pesquisa 3D experimental ficam atras de render multi-backend estavel, glTF com bones e fechamento de `017`/`018`.

---

## 1. Desempenho

| Ideia / Recurso | Prioridade | Status na MGE | Impacto / Esforco | Notas e Prova no Codigo |
|---|---|---|---|---|
| **Dicionarios treinados Zstandard (`ZDICT`) no `.tpak`** | **P1** | **Parcial** (`zstd` previsto em `engine/pack/include/tool/pack/pack.hpp`; `ZDICT` ausente) | Alto / Baixo | Ganhos altos em JSON/materiais/shaders pequenos (< 100 KB). Exige versionar `dictId` e monitorar *schema drift* no CI Python. |
| **Ativar `RenderGraph` (ligando DDGI GPU, Froxel Fog, ReSTIR, Shadow Atlas)** | **P0** | **Parcial** (`ao_pass.hpp`, `bloom_pass.hpp`, `emission_pass.hpp`, `ddgi_pass.hpp`, `Fog.hpp`, `Restir.hpp` existem) | Alto / Alto | Depende de fechar `017`/`018` (`editor_state.hpp` 1.995L e `gpu_renderer.hpp` 2.001L). Elimina o gargalo de 18,75 ms do `rt_lightprism` citado no `.docx`. |
| **Pacing D3D12 (`WaitableObject` / tearing) contra `Present(0)` 13,88 ms** | **P0** | **Novo** (`WaitableObject` nao encontrado) | Alto / Baixo | Gargalo de frame pacing sob DWM em D3D12. Entra junto da consolidacao do `RenderGraph` / fechamento de `BUG-049`/`BUG-054`. |
| **I/O Assincrono em lotes (`io_uring` / Windows `IoRing` + fallback `IOCP`)** | **P2** | **Novo** (`io_uring`/`IoRing` ausentes) | Medio / Alto | So compensa para streaming continuo com lotes e buffers registrados (`+RegBufs`). Para `.tpak` imutavel, `mmap` somente leitura ja basta. Nunca expor `io_uring` a scripts/mods. |
| **`meshoptimizer v1.0` (`clusterlod.h` + `SimplifySparse`/`Regularize`)** | **P2** | **Parcial** (`meshopt` ja usado em `engine/assets/include/tool/assets/gltf.hpp`) | Alto / Medio | Atualizar/aproveitar v1.0 para LOD continuo de meshlets (DAGs) e regularizacao de triangulos para RT e malhas deformaveis. |
| **Cache intermediario `QOI` (thumbnails, sprites 2D, snapshots)** | **P1** | **Novo** (`qoi` so aparece como bytes de `embedded_font.hpp`) | Medio / Baixo | Decodificacao/codificacao muito mais rapida que `stbi`/`libpng`, sem perdas e spec de 1 pagina (MIT). Aproveita threads ja existentes em `textureAsync`. |
| **Serializacao `Glaze` (JSON/BEVE) em TU isolada** | **P2** | **Novo** (`glaze` ausente) | Alto / Medio | Exige avaliacao pela Lei 9 e cuidado com tempo de compilacao. Boa alternativa para acelerar carga de cena/materiais sem esperar P2996. |
| **Coroutines C++20 sem heap (padrao Pigweed em arenas)** | **Adiar** | **Novo** | Baixo / Medio | Util para streaming/Narrative futuro, mas adiciona complexidade antes do necessario. Avaliar quando streaming de terreno virar gargalo real. |
| **Auditoria de compile-time (`vcperf`, `-ftime-trace`, PCH/Unity)** | **P1** | **Parcial** (protocolo de compile-time citado em `051`) | Medio / Baixo | Reforca diretamente a **Lei 8** (velocidade de iteracao solo). |
| **Compressao de texturas `BC7-RDO` / `GACL` Shuffle+BLER / `Basis Universal v2.5` (KTX2)** | **P1** | **Parcial** (`NTBC` completo em `engine/render/include/tool/render/ntbc.hpp`; `ktx2` so em `tests/test_pack.cpp`; `bc7enc`/`basis_universal` ausentes) | Alto / Medio | `NTBC` cobre BC1/BC4 opacos; falta cobrir alfa (BC7-RDO) e exportacao mobile ASTC/ETC2 (KTX2), relevante para **PN-21** (Android). |
| **Malhas poligonais *tight* + Polygon Packing em `.toolsprite`** | **P2** | **Novo** | Medio / Medio | Reduz *overdraw* em pixels transparentes (critico em mobile TBDR e jogos 2D com paralaxe). |
| **Light Prism em 5 tiers escalaveis (< 0,4 ms a ~4,5 ms)** | **P1** | **Parcial** (`ddgi_budget.hpp` e `ProbeGrid.hpp` ja existem) | Alto / Alto | Organiza passes atuais sem sacrificar GPUs de entrada; complementa o **Plano 27 (`049`)**. |
| **Visibility Buffer (64-bit) + Deferred Material Shading** | **P2** | **Novo** (`VisibilityBuffer` ausente) | Alto / Epico | Aproveita Mega-Buffer unico, corta quad overdraw e destrava Shader Nodes animados na GPU (**PN-19**). Exige `RenderGraph` (`018`) fechado antes. |
| **Dual Quaternion Skinning (DQS — 32 B/osso vs 64 B)** | **P2** | **Novo** (`DualQuat` ausente) | Medio / Medio | Metade da banda de esqueleto e sem *candy-wrapper*. Depende do pipeline de glTF com bones estavel (**Lei 5**). |
| **Destruicao com 3 camadas de detritos (micro vai para `CrowdMass`)** | **Adiar** | **Parcial** (`CrowdMass` ja existe) | Medio / Alto | Boa arquitetura, mas depende de destruicao e `ActiveEdges`/fratura antes. |
| **CBT (Concurrent Binary Trees) < 0,2 ms para terreno desktop** | **Adiar** | **Novo** | Alto / Epico | Exige primeiro um Terrain Creator e pipeline compute estabilizado. |

---

## 2. Melhorias Importantes

| Ideia / Recurso | Prioridade | Status na MGE | Impacto / Esforco | Notas e Prova no Codigo |
|---|---|---|---|---|
| **Orquestrador Python + `NVIDIA FLIP` (regressao visual perceptual)** | **P0** | **Novo** (`flip_evaluator` ausente) | Alto / Baixo | Fecha o ponto cego do `--selftest` headless e serve de portao de imagem de referencia para quebrar `renderScene()`/`end()` em **`017`/`018`**. |
| **Google `FuzzTest` em parsers, `.tpak`, SpriteUI e geometria** | **P1** | **Novo** (`FuzzTest` ausente) | Alto / Medio | Vai alem de crashes simples (invariantes matematicos). Exige justificativa da Lei 9. |
| **`Hypothesis` + `HypoFuzz` via `--console-server` / `--mcp`** | **P1** | **Novo** (`Hypothesis` ausente) | Alto / Baixo | Nao adiciona dependencia C++. Testa sequencias aleatorias de Undo/Redo, Play/Stop e troca Vulkan/D3D12. |
| **Mutation Testing `Mull` no CI Linux sobre `git diff`** | **P2** | **Novo** | Medio / Medio | Otimo para auditar forca real dos testes, mas depende de CI Linux/LLVM ativo (**Plano 28 / `050`**). |
| **Praticas C++23 (`std::expected`, `std::mdspan`, `std::flat_map`)** | **P2** | **Novo** (nenhum encontrado) | Medio / Medio | Adotar de forma incremental em codigo novo; nao reescrever modulos estaveis so por estilo. |
| **Checagem automatica de fronteiras de camadas no CI (estilo `xtask layers` do SoundCraft)** | **P1** | **Parcial** (ja temos `tools/leis/check_laws.py` e `coupling.py`) | Alto / Baixo | Reforca **Lei 15** e **Lei 16** com custo minimo. |
| **MCP Transacional (`--headless` + raizes read/write + rollback)** | **P1** | **Parcial** (`CommandHistory` existe em `apps/editor/command_history.hpp`) | Alto / Medio | Padrao ArtCraft: confina agentes a diretorios explicitos e permite rollback automatico em regressao de teste/perf. |
| **ACES 2.0 (LUT 3D) + OpenDRT ao lado de AgX / KhronosPBRNeutral** | **P1** | **Parcial** (`ACESFilm`, `AgX`, `KhronosPBRNeutral` ja existem em `Tonemap.hlsli`) | Medio / Baixo | Mantem pipeline de cor aberto e corrige distorcoes de luzes saturadas sem depender de OpenColorIO em runtime. |
| **Disciplina linear vs perceptual (OKLab/OKLCH em SDR, ICtCp em HDR)** | **P1** | **Parcial** (`OKLCH` ja existe em `third_party/SpriteUi/src/Core/ColorMix.cpp`) | Medio / Baixo | Reutiliza infraestrutura ja entregue na SpriteUI; garante que blur/bloom/AA rodem sempre em linear. |
| **A/B Split-Screen Wipe no viewport (Scene/Game)** | **P2** | **Novo** | Medio / Baixo | Excelente para depuracao visual (ex.: DDGI vs SSILVB+DDGI, ACES 2.0 vs AgX). |
| **Command Palette global (`Ctrl+K`) conectado a 100% das acoes** | **P1** | **Parcial** (`CommandPalette` ja existe em `third_party/SpriteUi/include/SpriteUi/Behavior/UxPrimitives.hpp`) | Alto / Baixo | Ganho imediato de produtividade no editor aproveitando componente ja pronto. |
| **Pastas virtuais coloridas no painel `Assets` + thumbnail livre** | **P2** | **Novo** | Baixo / Baixo | Inspirado no FigCraft; nao move arquivos no disco, risco quase zero. |
| **MGE Hub nativo em SpriteUI (multi-versao + rollback + SHA-256)** | **Adiar** | **Novo** | Medio / Alto | Fora dos pilares imediatos da Lei 4; so apos estabilizacao da engine e exportacao standalone (**PN-14**). |
| **Camera/Game Feel nativo (Input Buffering, Coyote Time, Molas, Shake, Hitstop)** | **P2** | **Novo** | Medio / Baixo | Otimo retorno para jogos 2D/3D sem mexer em shader nem arquitetura pesada. |
| **Canvas reativo estilo Rive (Data Binding declarativo + maquinas de estado)** | **P2** | **Novo** | Alto / Alto | Conecta-se naturalmente a evolucao de UI/HUD e **PN-16**/**PN-20**, mas apos fechar Canvas base (`PN-04`/`09`/`10`/`11`). |
| **Contraste adaptativo perceptual em OKLCH para reticulos e legendas HDR** | **P2** | **Parcial** (`OKLCH` existe) | Baixo / Baixo | Bom detalhe de acessibilidade e legibilidade em HDR. |

---

## 3. Correcoes (Dividas Diagnosticadas Citadas no `.docx`)

| Ideia / Divida | Prioridade | Status na MGE | Impacto / Esforco | Notas e Prova no Codigo / Bugcout |
|---|---|---|---|---|
| **Fatiar `gpu_renderer.hpp` (e `editor_state.hpp`)** | **P0** | **Parcial** (`gpu_renderer.hpp` 2.001L; `editor_state.hpp` 1.995L) | Alto / Medio | Processos **`017`** e **`018`**. Aguarda Passo 1 (imagens de referencia) para fatiar `renderScene()` e `end()`. |
| **`PlanarMirrorComp` desativando `EntityManager` -> rotear pelo Mega-Buffer** | **P0** | **Parcial** (`PlanarMirror` existe em `apps/editor/components.hpp`) | Alto / Medio | Divida de correcao e escala citada diretamente no `.docx`. |
| **Deduplicar tabela `SssProfileGPU[64]` por hash + guarda contra estouro** | **P0** | **Parcial** (`SssProfileGPU` em `gpu_renderer.hpp`, `soft_renderer_material.hpp`, `gpu_renderer_init.cpp`) | Medio / Baixo | Evita corrupcao/colisao de perfis de pele (relacionado ao historico `BUG-110`). |
| **Paridade restante do OpenGL (`gpu_test_opengl`, `TOOL-W142`, particulas v2)** | **P0** | **Parcial** | Alto / Medio | Pre-requisito explicito da **Lei 5** e do **Plano 28 (`050`)**. |
| **Gargalos abertos de sombra RT / GI (`BUG-012`..`015`, `BUG-035`, `BUG-040`, `BUG-056`, `BUG-057`)** | **P0** | **Aberto** (em `BUGCOUT.md`) | Alto / Alto | Nao entram no `.docx` por nome, mas bloqueiam Light Prism 3.0 e a **Lei 2** (se agravados). |
| **Estabilidade de `Present(0)` sob DWM em D3D12** | **P0** | **Parcial** (`BUG-049` / `BUG-054` em `BUGCOUT.md`) | Alto / Baixo | Listado tambem em Desempenho; remove teto artificial de 60 FPS no editor. |
| **Reuso seguro / *schema drift* no `ZDICT` com CI** | **P1** | **Novo** | Medio / Baixo | Correcao preventiva: dicionario desatualizado pode piorar compressao abaixo do Zstd puro. |

---

## 4. Recursos Tecnicos (Novas Capacidades de Engine e Editor)

| Ideia / Recurso | Prioridade | Status na MGE | Impacto / Esforco | Notas e Prova no Codigo |
|---|---|---|---|---|
| **SSILVB (AO + 1 bounce SSGI + Bent Normal em `uint32_t`) + STBN** | **P1** | **Novo** (`SSILVB`/`STBN` ausentes) | Alto / Medio | Resolve detalhe de contato 0–1,5 m e halos de objetos finos sem esperar ray tracing pesado. |
| **Atmosfera LUT de Hillaire + Nuvens Nubis** | **P2** | **Novo** (`Hillaire` ausente) | Alto / Medio | ~0,31 ms desktop e escala para mobile ES 3.1. Substitui skybox estatico em `PassVolumetrics`. |
| **OIT: WBOIT (Tier 0–2 / Mobile / OpenGL)** | **P1** | **Novo** (`WBOIT` ausente) | Alto / Baixo | 1 passe, 20 B/px, compativel com MSAA e mobile. Resolve artefatos de vidros/folhagens/fumaca. |
| **AVBOIT (Tier 3–4 SM6, SIGGRAPH 2025)** | **Adiar** | **Novo** (`AVBOIT` ausente) | Medio / Alto | Sem suporte a MSAA nem refracao. So faz sentido apos WBOIT e `RenderGraph`. |
| **Decals PBR em massa (Clustered / Bindless)** | **P2** | **Novo** (apenas mencao em `fx_particles.cpp`) | Medio / Medio | Reutiliza clusters do Light Prism ou estagio do Visibility Buffer. |
| **Agua realista (Gerstner mobile -> FFT desktop + Beer-Lambert)** | **P2** | **Novo** | Medio / Alto | Acoplar ao Terrain Creator e flutuabilidade na Newtoon. |
| **Grama/vegetacao Bezier na GPU (`CrowdMass`)** | **P2** | **Parcial** (`CrowdMass` ja existe em `ecs_test.cpp`) | Medio / Medio | Evolucao natural do prototipo atual com interacao por vento/personagens. |
| **Holographic Radiance Cascades (HRC) para GI 2D** | **P2** | **Novo** | Alto / Medio | Diferencial visual forte para jogos 2D/2.5D; custo bem menor que 3D. |
| **Split Radiance Cascades (3D) / RCPG / Mobile NRC / GSCache** | **Adiar** | **Novo** | Baixo hoje / Epico | Documentado no proprio `.docx` como prototipo de pesquisa (11,5 ms sem G-Buffer) ou sem metricas publicas. |
| **Slug GPU Text (dominio publico 2026 / MIT) + HarfBuzz** | **P1** | **Parcial** (`TextShaper.hpp`/`DebugShaper.hpp` citam HarfBuzz na SpriteUI; `Slug` ausente) | Alto / Medio | Destrava tipografia vetorial perfeita em qualquer escala/rotacao 2D/3D (HUDs diegeticos) sem risco de patente. |
| **Sparse Strips (arquitetura Vello producao) na SpriteUI** | **P2** | **Novo** | Medio / Alto | Muito mais portatil para mobile/GLES/WebGL2 que compute puro. |
| **Cache content-addressed no Shader Nodes (estilo MaterialCraft)** | **P2** | **Novo** | Medio / Medio | Conecta-se ao **PN-19** (evita recomputar o grafo inteiro a cada ajuste de slider). |
| **Tiles CoW (Copy-on-Write) no Sprite Editor / futura pintura 3D** | **P2** | **Novo** | Medio / Medio | Reduz custo de Undo/Redo para texturas grandes sem copiar o buffer inteiro. |
| **CSG watertight (`elalish/manifold`) + UV unwrap (`jpcy/xatlas`)** | **P2** | **Novo** (`manifold` em `mesh_simplify.hpp` e so checagem topologica; `xatlas` ausente) | Alto / Medio | Habilita grayboxing booleano e pre-fratura limpa. Exige justificativa da Lei 9. |
| **Sound Prism (`wallMask` 6-bit + BVH4) + VFDN + Sintese Modal** | **P2** | **Parcial** (`wallMask` ja existe em `ProbeGrid.hpp`; `VFDN`/`ModalSynth` ausentes; `biquad` so em teste) | Alto / Medio | Excelente reaproveitamento de estruturas ja residentes na MGE. |
| **Newtoon: Active Edges (`cos(5°)`) + `HeightFieldShape` O(1) + Capsula/GJK sweeps** | **P1** | **Parcial** (`Capsule` existe em `soft_renderer.hpp`/editor; `ActiveEdge`/`HeightField`/`ShapeCast` ausentes) | Alto / Medio | Elimina *ghost collisions* e completa primitivas essenciais antes de terreno e destruicao. |
| **Newtoon: AVBD (SIGGRAPH 2025)** | **Adiar** | **Novo** | Alto / Epico | Promissor para altas razoes de massa e reutiliza a coloracao de 16 cores; manter como experimento paralelo apos Active Edges e `HeightFieldShape`. |
| **Active Ragdoll (Dual-Rig + SPD + IK hibrido FABRIK/DLS)** | **P2** | **Novo** (`ActiveRagdoll`/`FABRIK` ausentes) | Alto / Epico | Depende de glTF com bones estavel (**Lei 5**) e **SimLod**. |
| **Destruicao Hibrida (Voronoi/Support Graph + Voxel BFS)** | **P2** | **Novo** | Alto / Epico | Acopla com `wallMask` (luz/som) e VoxelChunk; exige Active Edges e fratura antes. |
| **Terrain Creator hibrido (CDLOD/Clipmaps + cavernas SDF + Hex-Tiling + RVT)** | **P2** | **Novo** (`CDLOD`/`HexTiling`/`VirtualTextur` ausentes) | Alto / Epico | Desenho correto para mobile TBDR + desktop; iniciar por CDLOD + heightmap + Hex-Tiling antes de RVT/SDF/erosao. |
| **Motion Matching (KD-tree) + compilacao nativa de AnimState/AI** | **Adiar** | **Novo** | Alto / Epico | Bloqueado pela **Lei 5** (glTF com bones funcionando) e refatoracao de Narrative (**PN-20**). |
| **Time-Travel Debugging & Live Re-Simulation no Play** | **P2** | **Parcial** (`CommandHistory` + determinismo Newtoon ja existem) | Alto / Alto | Diferencial raro em engines indie; ideal apos estabilizar snapshots de Play (`009`). |
| **Linha de comando 3D (CADCraft) + Timeline funcional unificada** | **P2** | **Novo** | Medio / Medio | Boa evolucao de ergonomia; nao bloqueia nenhum pilar atual. |
| **Reflexao estatica C++26 (`P2996` / `<meta>`)** | **Adiar** | **Novo** | Baixo hoje / Alto | MSVC ainda sem suporte publico em 2026 e custo de compilacao alto (~82 ms/TU no GCC 16). |
| **MaskedMimic (RL em ragdolls)** | **Adiar** | **Novo** | Baixo hoje / Epico | Fora do escopo de engine leve; exige semanas de treino em multi-GPU A100. |

---

## 5. Ordem Recomendada de Ataque (Alinhada a Fila da MGE)

1. **P0 — Destravar a base:** `NVIDIA FLIP` (imagens de referencia) -> fechar **`017`/`018`** (`editor_state.hpp` e `gpu_renderer.hpp` <= 1.200L) -> ativar **`RenderGraph`** -> corrigir `Present(0)` D3D12, `PlanarMirrorComp`, `SssProfileGPU[64]` e paridade OpenGL.
2. **P1 — Ganhos rapidos sem inflar arquitetura:** `ZDICT` no `.tpak`, `QOI` no cache, `Hypothesis` via `--console-server`, `CommandPalette` global (`Ctrl+K`), checagem de camadas no CI, `ACES 2.0` + `OpenDRT`, `WBOIT`, `SSILVB`+`STBN`, `Slug` GPU Text (MIT), `BC7-RDO`/`KTX2`, `Active Edges` + `HeightFieldShape` + Capsula na Newtoon e MCP transacional.
3. **P2 — Evolucoes de medio/longo prazo:** `Visibility Buffer`, `Atmosfera Hillaire`, `Sound Prism`+VFDN, `CSG manifold`/`xatlas`, `Terrain Creator` (CDLOD + Hex-Tiling primeiro), `Destruicao Hibrida`, `Active Ragdoll`, `Time-Travel Debugging`, `Canvas` reativo.
4. **Adiar:** `Split RC`/`NRC`/`GSCache`, `AVBOIT`, `AVBD`, `CBT`, `Motion Matching`, `Coroutines sem heap`, `MGE Hub`, `P2996` e `MaskedMimic`.
