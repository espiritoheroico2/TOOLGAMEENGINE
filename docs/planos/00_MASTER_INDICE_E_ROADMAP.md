# 00 — Índice dos planos

> Reestruturado em 23/12/2026; **ordem de prioridades revisada em 27/12/2026** (ver seção 2.1 abaixo). Detalhe de fila em [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). Este arquivo diz o que cada plano cobre. Todo plano segue o [modelo](MODELO_DE_PLANO.md). A [versão antiga](../finalizados/planos_antes_2026-12-23/00_MASTER_INDICE_E_ROADMAP.md) foi guardada.

## 1. Os três pilares (lei 4)

Render estável em várias APIs, editor utilizável e escala comprovada. O que não serve a um deles espera uma decisão do usuário.

## 2. Planos

> Áreas ativas (31/12/2026): `docs/planos/ATIVOS_DESEMPENHO.md`, `ATIVOS_SPRITEUI.md`, `ATIVOS_LIGHTPRISM.md`, `ATIVOS_SINTAXE.md`, `ATIVOS_FISICA_IA.md`, `ATIVOS_FERRAMENTAS.md`, `ATIVOS_MOBILE.md`. Cada um lista só o que falta, com a origem.

| Plano | É dono de | Situação |
|---|---|---|
| [14 — Ordem de trabalho](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) | Fila, medições pendentes e base | Em execução |
| [01 — Editor](01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) | Divisão do código do editor | Em execução |
| [03 — Renderizador](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) | Passes, render graph, HDR e shaders | Em execução |
| [04 — ECS e física](04_PLANO_ECS_FISICA_E_ESCALA.md) | Escala, colisões e junções | Na fila |
| [05 — Ferramentas](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md) | Mesh Editor, prefabs, exportação | Na fila |
| [08 — GI](08_PLANO_GI_LIGHTPRISM_V2.md) | Iluminação global | GI antigo da CPU removido em 23/12, falta ver na tela; resto na fila |
| [09 — Sprite](09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md) | Pintura e vista do Sprite Editor | Recortes e animações passaram para o 21; a barra, as abas e o contraste foram refeitos em 25/12 pelo [Painter](../finalizados/painter/001_SPRITE_EDITOR.md), falta ver na tela |
| [10 — Animação](10_PLANO_ANIMACAO.md) | Linha do tempo, esqueleto e API de script | Pivô do sprite e leitura do glTF (14, H6) liberados; o resto parado pela lei 5 |
| [11 — MCP](11_PLANO_MCP_FERRAMENTAS.md) | Comandos para agentes externos | 39 dos 131 comandos do catálogo; resto na fila |
| [13 — Física na GPU](13_PLANO_NEWTOON_GPU.md) | Experimento, desligado por padrão | Depois do 14 |
| [16 — SDF](16_ESTUDO_SDF.md) | Estudo | Colisão de partículas com decisão de 24/12 (opção do sistema atual); o resto espera o usuário |
| [17 — Cabelos](17_PLANO_CABELOS.md) | Estudo | Espera o usuário |
| [18 — Deformação de malha](18_ESTUDO_DEFORMACAO_DE_MALHA.md) | Deformação de malha como componente opcional por objeto, nunca nativo de toda malha (decisão de 24/12) | Estudo pronto (24/12), com microteste fora da engine; nada implementado. Faltam seis decisões do usuário |
| [19 — Divisão e leis](../finalizados/19_PLANO_DIVISAO_E_LEIS.md) | Fatiar os arquivos gigantes e medir as leis | **CONCLUÍDO E ARQUIVADO (30/12):** 0 monólitos de produção `> 1.200L`, `check_laws.py` ativo (`0` pioras) |
| [20 — Ideias](20_IDEIAS_PROJECAO_E_SOMBRAS.md) | Efx Area (áreas de efeito) e sombra por SDF para lanternas e luzes pequenas | Só anotado, para discutir |
| [21 — Jogos 2D](21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) | Sprite, animações num arquivo só, Canvas alinhado, trava por eixo, tela cheia e camadas na Hierarchy | Lotes 1 a 3 no código e com testes (build 33, 25/12); falta conferir na tela e o lote 4 (jogar o exemplo até o fim) |
| [22 — ECS](22_PLANO_ECS.md) | Mapa de tudo o que se liga ao ECS; cópia completa, cena grande sem perda, laço seguro e avisos | Etapas 1, 2 e 5 no build 33 (25/12), falta medir o custo; 3 e 4 na fila ([processo 022](../processos/022_ECS.md)) |
| [23 — Celular](23_PLANO_MOBILE_E_TOUCH.md) | Toque, controle nos scripts e exportação para Android | Lista de recursos de 25/12. Escritos: formato de tela, toque no jogo e ações nos scripts. Falta o analógico na tela e tudo do Android |
| [24 — Partículas (Imagem, Shader, Mesh)](24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md) | Textura/flipbook, Shader Nodes e malhas customizadas em partículas | Plano **APROVADO** pelo Juiz ([processo 045](../processos/045_FLOW_PARTICULAS_IMAGEM_SHADER_MESH.md)); aguarda decisões do João |
| [25 — UI de Input (Botão e Joystick)](25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md) | `InputButton` (redondo/formatos/animações/hold) e `Joystick` virtual multi-instância ligado ao `InputMap` | Plano **APROVADO** pelo Juiz ([processo 047](../processos/047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md)); aguarda decisões D1/D2 do João |
| [26 — SpriteUI: Promoção de Recursos Nativos](../finalizados/26_PLANO_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md) | Promoção em 7 etapas (2 tempos) para `third_party/SpriteUi` | **CONCLUÍDO E ARQUIVADO em 27/12** ([048](../finalizados/048_FLOW_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md); Tempo A + B 100%, 53/53) |
| [27 — Teste de Peso de Recursos Gráficos](27_PLANO_TESTE_PESO_RECURSOS_GRAFICOS.md) | `perf.feature_weight`: baseline tudo OFF -> 1 recurso por vez no Mínimo e Máximo, comparando RT vs Light Prism, DDGI vs RT GI, modos de render, SSR, volumétrico, bloom, GTAO/SSAO, FSR | Plano **APROVADO** pelo Juiz ([processo 049](../processos/049_PLANO_TESTE_PESO_RECURSOS.md)) |
| [28 — Pilares da Lei 4 (Fechamento Estrutural)](28_PLANO_PILARES_LEI4_FECHAMENTO.md) | Consolida os 6 pontos da Lei 4: CI real (CPU-only), Golden Images por backend, OpenGL estável, glTF skinning/animação, animação esquelética e Mobile/toque real | Plano **APROVADO** pelo Juiz ([processo 050](../processos/050_PLANO_PILARES_LEI4.md)) |
| [29 — Emergencial: Monólitos `gpu_renderer` e `editor_state`](../finalizados/29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md) | Redução > 60% (Strangler Fig + Header-to-TU + Subsystems) levando `gpu_renderer.hpp` (5.020L -> 1.133L) e `editor_state.hpp` (3.540L -> 1.193L) para fora da Lei 13 | **CONCLUÍDO E ARQUIVADO em 29/12** (`0` monólitos de produção `> 1.200L`) |
| [30 — Exportação Android (v2)](30_PLANO_EXPORTACAO_ANDROID.md) | Exportação multiplataforma / Android com ambiente `C:\ANDROID` (JDK 21, SDK 36, NDK 30), APK/AAB e assinatura | Plano aprovado (`064`); produção pausada até fechar bugs e monólitos |
| [31 — Testes de Som e Novos Recursos](../finalizados/31_PLANO_TESTES_SOM_E_NOVOS_RECURSOS.md) | Testes automatizados e debug visual de áudio (`PrincipiaSound` + `engine/audio/`) | **CONCLUÍDO E ARQUIVADO em 27/12** ([065](../finalizados/065_FLOW_TESTES_SOM_E_NOVOS_RECURSOS.md) / [069](../finalizados/069_FLOW_SOM_DEBUG_VISUAL_E_CONFIGS.md); falta apenas validação auditiva manual) |
| [32 — Migração Segura para C++23](../finalizados/32_PLANO_MIGRACAO_CPP23.md) | Adoção opt-in (`TOOL_CXX23`) isolada de terceiros (`third_party/*` em C++17/20), MSVC `/std:c++23preview`, cache de scripts, `cpp23_compat.hpp` (fallback C++20) e NDK 30 | **CONCLUÍDO E ARQUIVADO em 29/12** (`-DTOOL_CXX23=ON` Release **205/205 `ctest`**) |
| [Presente de Natal](PRESENTE_DE_NATAL.md) | Backlog `PN-01`..`PN-21` ordenado por dificuldade (Fácil → Média → Alta → Épica) | `PN-01`, `PN-02`, `PN-03` (parcial: pasta), `PN-05` e `PN-06` concluídos em 27/12; `PN-12`→24 e `PN-21`→30 |
| [Triagem de Inovações MGE](../estudos/TRIAGEM_INOVACOES_MGE.md) | Triagem técnica (P0 / P1 / P2 / Adiar) de `Inovações e Recursos para MGE.docx` | Concluída pelo Juiz em 27/12 |

### 2.1 Ordem de prioridades revisada (29/12/2026)

> **Estado consolidado em 29/12:** Build C++23 Release verde, **205/205 `ctest`**, **37/37 `SpriteUI.Upstream099`**, **10/10 `occlusion_test vulkan`**, **384/393 `BUGCOUT` (97,7%, `0` parciais, `5` abertos)**, **`0` monólitos de produção `> 1.200L`**, `check_laws.py` = `13: 2, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`. Planos `26`, `29`, `31` e `32` + processos `051`, `072`, `074`–`085`, `090`, `091` e `099` arquivados em `docs/finalizados/`.

1. **Fechar base e estabilidade (P0 imediato):**
   - Fechar os **2 últimos monólitos de produção** (`017` `editor_state.hpp` 1.995L e `018` `gpu_renderer.hpp` 2.001L ≤ 1.200L) com imagens de referência (`NVIDIA FLIP`).
   - Resolver bugs **P0/P1 abertos** em `BUGCOUT.md` (Render/RT `BUG-011`..`015`, `BUG-035`, `BUG-040`, `BUG-288`, `BUG-049`/`054`, `BUG-051`/`057`).
   - Acompanhar achados da varredura `SK-01`..`SK-25` (`SK-13`, `SK-16`, `SK-17`, `SK-20`, `SK-23` revisados; 1º workflow de CI automático em `SK-25`).
2. **Alavancas P0 da Triagem de Inovações + C++23 Etapa 1:**
   - Ativar **`RenderGraph`** completo, pacing D3D12 (`WaitableObject`/tearing), migrar `PlanarMirrorComp` para o Mega-Buffer, deduplicar `SssProfileGPU[64]` e fechar paridade OpenGL.
   - Executar **Plano 32 — C++23 Etapa 1** (`TOOL_CXX23=ON`, validar `/std:c++23preview`, incluir padrão no `keyText` de `script_compiler.hpp` e rodar `ctest`).
3. **Itens Nível 1 e Nível 2 do Presente de Natal (+ P1 rápidos da Triagem):**
   - Concluir `PN-03` (nome/ícone do exe), `PN-04` (margem do Canvas), `PN-07` (Splash Screen + `.ico` oficial), `PN-08` (ordem na janela `Scenes`), `PN-09` (scrollbar Canvas/`Window`), `PN-10` (9 âncoras), `PN-11` (triggers Canvas), `PN-12` (→ Plano 24/`045`), `PN-13` (Effect Box).
   - P1 de alto retorno da Triagem: `ZDICT` no `.tpak`, `QOI`, `CommandPalette` (`Ctrl+K`), `Hypothesis` via `--console-server`, `WBOIT`, `SSILVB`+`STBN`, `Active Edges`+`HeightFieldShape` na Newtoon.
4. **Itens Nível 3 e Nível 4 + Android APK ponta a ponta:**
   - `PN-14` (exportação limpa standalone), `PN-15` (`Entity Manager` + Settings em 2 arquivos), `PN-16` (Configuration Canvas), `PN-17` (animações nativas SpriteUI), `PN-18` (`Projectile` pool/GPU-driven).
   - `PN-19` (Shader Nodes reais na GPU), `PN-20` (grande refatoração `Narrative Manager`), **`PN-21` → Plano 30 v2 (`064`)** (Android APK de teste compilado, assinado e validado em aparelho real) e `SK-22` (glTF skins/animations + skinning GPU).

### 2.2 Redundâncias mapeadas entre planos (27/12/2026)

| Par sobreposto | Decisão (plano dono) |
|---|---|
| `PN-12` ↔ Plano `24` (`045`) ↔ Consulta `035` | **Plano `24` (`045`)** é o dono; `PN-12` virou ponteiro |
| `PN-21` ↔ Plano `30 v2` (`064`) ↔ `23` (etapas 8–11) | **Plano `30 v2` (`064`)** é o dono de Android/export; `23` fica como referência histórica de toque/mobile |
| `23` (etapa 3: botões/analógico) ↔ Plano `25` (`047`/`063`) | **Plano `25` (`047`/`063`)** é o dono de `InputButton` e `Joystick` |
| `14` (ordens H, 5–7, 13) ↔ `01`/`03`/`19`/`29` (`017`/`018`) | **Plano `29` + `017`/`018`** concentram os 2 últimos monólitos (`gpu_renderer.hpp` e `editor_state.hpp`); os outros 8 já foram eliminados |
| `14` (H1, H6, OpenGL, CI) ↔ Plano `28` (`050`) | **Plano `28` (`050`)** consolida os 6 pilares da Lei 4 sem duplicar fichas |

Arquivados em 23/12, com aceite do usuário: [02](../finalizados/02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md), [07](../finalizados/07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md) e [15](../finalizados/15_PLANO_PASSES_DO_RENDERIZADOR.md). Arquivados em 26/12 (concluídos/substituídos): [12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md), [REVISAO_PLANOS_2026-12-23](../finalizados/REVISAO_PLANOS_2026-12-23.md) e [001_MESH_EDITOR](../finalizados/001_MESH_EDITOR.md). **Arquivados em 27/12 (100% entregues):** [26](../finalizados/26_PLANO_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md) e [31](../finalizados/31_PLANO_TESTES_SOM_E_NOVOS_RECURSOS.md). **Arquivados em 29/12 (100% validados em C++23 Release 205/205):** [29](../finalizados/29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md) e [32](../finalizados/32_PLANO_MIGRACAO_CPP23.md).

## 3. Quem depende de quem

```mermaid
flowchart LR
    T["14: olhar na tela"] --> M["05: Mesh Editor"]
    T --> R["03: geometria, sombras, reflexos"]
    R --> E["01: renderScene em passos"]
    R --> Q["14: medições e base"]
    Q --> S["04: escala"]
    Q --> O["14 H6: ossos do glTF"]
    O --> A["10: animação"]
    R --> X["16 e 17, se aprovados"]
```

## 4. Pronto quer dizer

1. Autoteste e `ctest` sem nenhuma falha, no binário final.
2. Conferido na tela, nas APIs que o recurso usa.
3. Medido antes e depois, quando mexe em desempenho.
4. Documentos atualizados no mesmo bloco, com o que não foi verificado.

## 5. Pendências herdadas de documentos antigos

Não foram conferidas de novo em 23/12. Cada uma só entra na fila quando o plano dono provar que é necessária.

- Física: malha triangular estática, `SphereCast`/`BoxCast`/`CapsuleCast` e colisor cápsula (nenhum existe no código).
- Texturas: BC1, BC4 e BC7 já existem no editor e na exportação (23/12). KTX2 só se o usuário quiser.
- Oclusão por GPU: medir CPU × GPU (`--ecs-mover` e `--instances`, `TOOL_GPU_TIMERS=1`); cobrir sombra, prepasso, emissão e `--gpu-motion`; testar em D3D12.
- ECS: medir de novo o quadro de movers 100k/50k com a máquina ociosa.
- Partículas: `compactDead()` serial, reserva de memória por emissor, medições de escala, fluido e passo na GPU.
- Shader Nodes e Fluid: itens (a), (b), (c) e (e) do Escopo 17 do BOOK (escolha do grafo no editor de partículas, Fluid ligado às partículas, curva SSS por material, verificação visual).

---

## 6. Histórico Concluído e Arquivado (`docs/finalizados/`)

O que foi executado está no [`BOOK.md`](../../BOOK.md) e no `docs/livro/Engine_Book.docx`; os poucos documentos que ainda servem estão em [`docs/finalizados/README.md`](../finalizados/README.md). Os marcos abaixo **já estão entregues no código** e **não devem ser reabertos** como pendências neste roadmap:

- **Planos 84–88 (2026-12-13):**
  - **Plano 84** (Engine Book cap. 25, Doc 84): Pré-aquecimento em memória `warmShaderMap_`, desacoplamento de `frameFence_->Wait` para `DiligentDevice::beginFrame()`, barreiras explícitas de transição pós-dispatch/Hi-Z (`transitionToShaderResource`) e SpriteUI Etapa 0 (SDF hit-test, `clipIndex`, `LightenColor` premultiplicado, `fwidth`). *(Nota em aberto herdada: intermitência do `occlusion_gpu_vulkan` na RX 6500 XT segue para o Plano 03).*
  - **Plano 85** (Engine Book cap. 25, Doc 85): SpriteUI Etapas 1–5 (Uber-SDF instanciado, `MenuBar` unificado, OKLCH/`ThemeTokens`/`GridLayout`/`Portal`, MTSDF/motion e `UxPrimitives`).
  - **Plano 86** (Engine Book cap. 25, Doc 86): Primeira extração SOLID de `apps/editor/main.cpp` (7.137 → ~2.069 linhas via 5 headers controladores), validação Dual Kawase 4K e infraestrutura de culling compute UI (`ui_cull.hlsl`).
  - **Plano 87** (Engine Book cap. 25, Doc 87): Light Prism Etapas 0–1 (travessia BVH watertight com pilha única, anti-bleeding de sondas, `PointShadowForLightIndex` O(1), Fdez-Agüera multi-scattering, Blelloch `ClusterScan`), eliminação de causas raiz de UI piscando/escura (restauração de *Painter's Order* determinística em `ui_gpu_backend.hpp`), `DynamicTimer1ms`, worker `sysmon`, correções de Play ECS/Física e protocolo de 5 min (`tools/perf_protocol_5min.txt`).
  - **Plano 88** (Engine Book cap. 25, Doc 88): RT Shadows/MIS Power Heuristic/SVGF À-Trous + variance clamping, `ProbeGrid` toroidal O(1), Tonemap (`AgX`/`KhronosPBRNeutral`), `CascadeCache` e fundações modulares (GPU DDGI, Froxel Fog, ReSTIR, Shadow Atlas).
- **Marcos anteriores consolidados em `docs/finalizados/`:** Remoção integral do ImGui, `TOOL_GPU_TIMERS=1`, readback assíncrono / cópia por vista na GPU, luz volumétrica 3D (Engine Book cap. 24), GI por sondas + GTAO (`68`), SSAO/DXR (`70`), filtragem anisotrópica + mipmaps + `.ntbc` v3/v4 (`71`), partículas v2 (`30`, `36`), Newtoon colisão convexa LOD + remoção da faixa lenta (`20`, `51`), `Q-203`..`Q-214` (UI/2D/Shader Nodes/Sprite Editor base).

---

## 7. Mapeamento dos Documentos Legados (`docs/planos/`)

Os documentos anteriores (`00_CHECKLIST.md`, `00_PENDENCIAS_1_0.md`, `00_ROADMAP.md`, `01`–`83`) passam a atuar apenas como **histórico de referência / origem de requisitos**. Nenhuma nova tarefa deve ser adicionada a eles; itens ainda abertos foram destilados para os Planos `01`–`05` (o 02 foi arquivado; ver o 08):

| Documentos de Origem | Destino no Novo Planejamento |
|---|---|
| `01_FALHAS_E_AVISOS_ENGINE.md`, `03_DESEMPENHO_EDITOR.md`, `04_PENDENCIAS_EDITOR.md`, `11_USABILIDADE_SPRITEUI.md`, `14_LIMPEZA_DO_REPOSITORIO.md`, `16_ANALISE_USABILIDADE.md`, `18_REVISAO_SETTINGS.md`, `39_SPRITEUI_E_SPRITE_RENDERER.md`, `41_TAREFAS_PEQUENAS.md`, `44_LISTA_PROBLEMAS_REFATORACAO.md`, `46_OTIMIZACAO_SPRITEUI.md`, `52_REFINAMENTO_ARQUITETURA.md`, `57_VISTORIA_ARQUITETURA.md`, `60_ORGANIZACAO_E_LIMPEZA.md`, `64_ARQUITETURA_FPS.md`, `65_FRAME_PACING.md`, `73_REVISAO_ARQUITETURA_2026-12-09.md`, `78_PLANO_UI_CAUSA_RAIZ.md`, `79_ESTUDO_JITTER_UI_GPU_E_EDITORES.md`, `83_AUDITORIA_PLANO_EXECUCAO.md` (itens de engenharia/editor/UI/observabilidade/build) | **Plano 01** (`01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md`) |
| `59_MELHORIAS_LIGHT_PRISM.md`, `67_ESTUDO_SOLIS.md`, `76_*`, `82_*`, itens GI/DDGI/BVH/TLAS de `62_FILA_DE_TRABALHO.md` | **Plano 08** (antes no 02, arquivado) |
| `02_RENDER_DRAW_CALLS.md`, `32_*`, `34_*`, `37_*`, `38_*`, `48_*`, `54_*`, `56_*`, `72_*`, `74_*`, `75_*`, itens de GPU/RenderGraph/Shaders de `62_FILA_DE_TRABALHO.md` e `83` | **Plano 03** (GPU End-to-End, RenderGraph & Shaders) |
| `12_*`, `19_*`, `26_*`, `27_*`, `40_*`, `42_*`, `50_*`, `51_*`, `55_*`, `80_*`, `81_*`, itens ECS/Física/IA/Partículas de `62` e `83` | **Plano 04** (ECS, Física & Escala) |
| `13_*`, `15_*`, `45_*`, `49_*`, `53_*`, `58_*`, `61_*` (Etapa D), `77_*`, `SHADERS_E_MATERIAIS.md`, `novas_tecnicas.md`, backlog H de `62` | **Plano 05** (Ferramentas Editor, IA & Backlog) |
| `00_CHECKLIST.md`, `00_PENDENCIAS_1_0.md`, `00_ROADMAP.md`, `62_FILA_DE_TRABALHO.md` | Painéis históricos de contagem/auditoria; substituídos progressivamente por `00`–`05` (arquivamento em lote após consolidação dos planos `02`–`05`). |

---

## 8. Regras

Valem as [140 leis de engenharia](../140_LEIS_DE_ENGENHARIA.md), que substituíram as regras desta seção em 23/12/2026. O que ainda não é cumprido está em [CONFORMIDADE_LEIS](../referencia/CONFORMIDADE_LEIS.md).
