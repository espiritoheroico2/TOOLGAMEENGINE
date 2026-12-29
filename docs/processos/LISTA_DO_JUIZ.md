# Lista de partes para o Juiz

Pedida pelo João em 24/12/2026: "o que o juiz ainda não fez auditoria? [...] vai criando uma lista para o juiz trabalhar em partes do projeto". Cada linha vira **um** processo. O resultado fica no [Livro do Juiz](LIVRO_DO_JUIZ.md).

Linhas contadas em 24/12, só de C++ e shaders, sem testes nem autoteste no caso do editor.

## Já julgado

| Parte | Processos | Situação |
|---|---|---|
| Mesh Editor: código | [001](../finalizados/001_MESH_EDITOR.md) | Aprovado na quinta vez (arquivado em `docs/finalizados/`) |
| Mesh Editor: tela e fluxo | [002](002_MESH_EDITOR_FLUXO.md) | Autos incompletos; nunca julgado |
| Newtoon | [003](003_NEWTOON.md), [005](005_NEWTOON_JUNTAS_E_DIVISAO.md) | Reprovado; parte corrigida |
| SpriteUI | [004](004_SPRITEUI.md), [006](006_SPRITEUI_SEGUNDO_JULGAMENTO.md) | Reprovado; parte corrigida |
| Light Prism | [007](007_LIGHT_PRISM.md) | Lote D1+A1+D2 **APROVADO** e implementado (26/12, aguarda build); A3 (`ProbeGrid`) em **CONSULTA AO JOÃO**; A5 movido para Plano 08 Etapa 3 |
| Editor: abrir, salvar, desfazer e sair | [008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) | **APROVADO** na seção 13 (26/12; aguarda build/selftest) |
| Editor: o Play | [009](../finalizados/009_EDITOR_PLAY.md) | **APROVADO** na seção 13 (26/12; aguarda build/selftest e medição na cena "3 Carro") |
| `editor_state.hpp` (1.193 linhas) | [017](../finalizados/017_EDITOR_STATE.md), [054](../finalizados/054_EDITOR_STATE_EE1_EE3.md), [058](../finalizados/058_EDITOR_STATE_EE4_OUTLINE.md) | **APROVADO, VALIDADO EM BUILD RELEASE E ARQUIVADO (27/12):** `3.540L → 1.193L` (fora da Lei 13; `renderScene()` extraída em `editor_render_scene.cpp`, `ShadowSignatures` + `Editor.ShadowSignatures`, `test_render.cpp` `745L` + `test_render_lighting.cpp` `685L`, `0 ciclos de include`) |
| `gpu_renderer.hpp` (1.133 linhas) | [018](../finalizados/018_GPU_RENDERER.md), [052](../finalizados/052_GPU_RENDERER_GE1_GE2.md), [059](../finalizados/059_GPU_RENDERER_OUTLINE_NEUTRO.md) | **APROVADO, VALIDADO EM BUILD RELEASE E ARQUIVADO (27/12):** `5.020L → 1.133L` (fora da Lei 13; `end()` extraída em `gpu_renderer_end.cpp` + `gpu_renderer_end_passes.cpp`, `test_gpu_renderer_end_order.cpp`, `pass_snapshot_test` `max 0` nas 3 APIs) |
| `diligent_device.cpp` e `soft_renderer.hpp` | [019](../finalizados/019_RHI_DILIGENT_DEVICE.md) | **APROVADO** e feito (26/12): ambos saíram da Lei 13 (`diligent_device` em 6 `.cpp` `<= 800L`, 0 funções > 80L); aguarda build |
| Jogos 2D | [027](../finalizados/027_PLANO_JOGOS_2D.md) | **APROVADO** pós-entrega (27/12, Juiz-3; arquivado em `docs/finalizados/`) |
| Painter e o plano do Sprite Editor | [028](../finalizados/028_PAINTER.md) | **APROVADO** pós-entrega (27/12, Juiz-3; arquivado em `docs/finalizados/`) |
| Toque e ações nos scripts | [032](../finalizados/032_TOQUE_E_ACOES.md) | **APROVADO** pós-entrega (27/12, Juiz-3; `selftest_input_actions.hpp` 96L → max 42L; arquivado em `docs/finalizados/`) |
| Painter e a janela Assets | [031](../finalizados/031_PAINTER_ASSETS.md) | **APROVADO** pré e pós-entrega (26/12, Juiz-2): Mudanças 0–5 concluídas (`assets_spriteui_menu.cpp` 86L, 4 funções > 80L quebradas, max 72L, i18n sincronizado, `pioras: 0`); aguarda build |
| Painter: Dropdown longo e Fullscreen armado | [033](../finalizados/033_PAINTER_DROPDOWN_E_FULLSCREEN.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Flow: Shader Graph -> Material -> Objeto | [034](../finalizados/034_FLOW_SHADER_GRAPH_E_MATERIAIS.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Flow: Dois Sistemas de Partículas | [035](035_FLOW_PARTICULAS.md) | **CONSULTA AO JOÃO** (mérito fechado em 26/12; nenhum código alterado) |
| Caça aos bugs: `Theme::save`, `SaveProject`, `TwoLevel.hpp` | [036](../finalizados/036_CACA_BUGS_PERSISTENCIA_E_RT.md) | **APROVADO** e implementado (26/12); aguarda build |
| Painter: popups `Hierarchy`, `Assets` e `routeFramed` | [037](../finalizados/037_PAINTER_HIERARCHY_E_ASSETS_POPUPS.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Flow: slots multimaterial e `Animator`/`Rig::enabled` | [038](../finalizados/038_FLOW_SLOTS_SHADERGRAPH_E_ANIM_ENABLED.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| BUGCOUT: `BUG-279` (Newtoon), `BUG-329` (Mesh), `BUG-330` (Sprite) | [039](../finalizados/039_BUGCOUT_NEWTOON_MESH_SPRITE.md) | **APROVADO** e implementado (26/12); aguarda build |
| Flow: `BUG-017` (`{nome}` Canvas) e `BUG-032`/`033` (eventos -> scripts) | [040](../finalizados/040_FLOW_CANVAS_E_NARRATIVE_SCRIPTS.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Painter: `BUG-034` (Scenes) e `BUG-302` (Assets Assign) | [041](../finalizados/041_PAINTER_SCENES_E_ASSETS_ASSIGN.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; em re-teste |
| Flow: `BUG-020`, `021`, `023`, `024`, `026`, `304` | [042](../finalizados/042_FLOW_OBJETOS_SCRIPTS_E_COPIAS.md) | **APROVADO** e implementado (26/12); em teste no `editor_selftest` |
| Painter: `BUG-305`, `036`, `037`, `044` | [043](../finalizados/043_PAINTER_INSPECTOR_DROP_E_MESH_EDITOR.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Painter: Auto-Canvas, abas coloridas, Window e Help C++ | [044](../finalizados/044_PAINTER_CANVAS_LAYERS_JANELA_E_HELP.md) | **APROVADO** pré e pós-entrega (26/12, Juiz-1): 20 arquivos `< 1.200L`, `help2dTopics` 361L → 315L, `pioras: 0`; aguarda build |
| Flow: Plano 24 — Partículas com Imagem, Shader e Meshes | [045](045_FLOW_PARTICULAS_IMAGEM_SHADER_MESH.md) | **APROVADO no plano** (26/12); aguarda decisões do João |
| Painter: Reordenação na Hierarchy por drag-and-drop | [046](../finalizados/046_PAINTER_HIERARCHY_REORDENACAO_DRAG_DROP.md) | **APROVADO** pré e pós-entrega (26/12, Juiz-1): 3 zonas + linha brilhante 2px + `HierOrder` + compatibilidade pós-`044` (`Element -> Window`), `pioras: 0`; aguarda build |
| Flow: Plano 25 — `InputButton` e `Joystick` virtual | [047](047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md) | **APROVADO no plano** (26/12); aguarda decisões D1/D2 do João |
| Flow: Plano 26 — Promoção de Recursos para o SpriteUI Nativo | [048](../finalizados/048_FLOW_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md) | **100% CONCLUÍDO (Tempo A + Tempo B, Etapas 1–7) e APROVADO** (27/12, Juiz-3 + Juiz-1): `third_party/SpriteUi/` validado 53/53 + `apps/editor/` migrado, max `60L`, `pioras: 0`; aguarda build |
| Flow: Plano 27 — Teste de Peso de Recursos Gráficos | [049](049_PLANO_TESTE_PESO_RECURSOS.md) | **APROVADO no plano** (26/12) |
| Flow: Plano 28 — Fechamento dos 6 Pontos da Lei 4 | [050](050_PLANO_PILARES_LEI4.md) | **APROVADO no plano** (26/12) |
| Plano 29 — Emergencial `gpu_renderer.hpp` e `editor_state.hpp` | [051](051_PLANO_EMERGENCIAL_MONOLITOS.md) | **APROVADO no plano** na 2ª rodada (26/12); ondas neutras (`G-E1`, `G-E2` em `052`; `E-E1`, `E-E3` em `054`) executadas |
| Flow-1: `gpu_renderer.hpp` Ondas `G-E1` + `G-E2` | [052](../finalizados/052_GPU_RENDERER_GE1_GE2.md) | **APROVADO** pré e pós-entrega (26/12): `4.884L → 3.869L`, `508 → 401` campos, `gpu_renderer_init.cpp` max 67L; aguarda build |
| Flow-2: `console_commands.hpp` e `coding_panel.hpp` | [053](../finalizados/053_CONSOLE_E_CODING_MONOLITOS.md) | **APROVADO** pré e pós-entrega (26/12): ambos saíram da Lei 13 (`1.100L` e `1.070L`, 0 violações Lei 34); aguarda build |
| Painter: `sprite_editor_panel.hpp` e `shader_graph_panel.hpp` | [055](../finalizados/055_PAINTER_SPRITE_E_SHADERGRAPH_MONOLITOS.md) | **APROVADO** pré e pós-entrega (26/12): ambos saíram da Lei 13 (`756L` e `975L`, 0 violações Lei 34); aguarda build |
| Flow-3: `editor_state.hpp` Ondas `E-E1` + `E-E3` | [054](../finalizados/054_EDITOR_STATE_EE1_EE3.md) | **APROVADO** pré e pós-entrega (26/12): `3.450L → 2.811L`, `renderScene()` intacta; aguarda build |
| Flow-4: BUGCOUT `BUG-300`, `301`, `303` (Assets rename/duplicate) | [056](../finalizados/056_BUGCOUT_ASSETS_RENAME_DUPLICATE.md) | **APROVADO** pré e pós-entrega (26/12): `kDouble[]`, `applyToDisk`, cache de materiais + testes; aguarda build |
| Flow-5: BUGCOUT `BUG-028`, `029`, `030`, `031` (Narrative) | [057](../finalizados/057_BUGCOUT_NARRATIVE_BLOCOS.md) | **APROVADO** pré e pós-entrega (26/12): 33 blocos + ABI v9 + 30 amostras em `test_narrative.cpp` (`transpile` 347L → max 46L); aguarda build |
| Flow-1: `gpu_renderer.hpp` outline neutro fora de `end()` | [059](../finalizados/059_GPU_RENDERER_OUTLINE_NEUTRO.md) | **APROVADO** pré e pós-entrega (26/12): `3.869L → 2.001L`, `401 → 262` campos, 3 novos `.cpp` (max 78L); aguarda build |
| Flow-3: `editor_state.hpp` Onda `E-E4` + outline fora de `renderScene()` | [058](../finalizados/058_EDITOR_STATE_EE4_OUTLINE.md) | **APROVADO** pré e pós-entrega (26/12): `2.811L → 1.995L`, 3 novos `.cpp` + `editor_play_lifecycle.cpp` (max 47L); aguarda build |
| Flow-4: BUGCOUT `BUG-041`, `042`, `043` (Física no Play) | [060](../finalizados/060_BUGCOUT_FISICA_PLAY.md) | **APROVADO** pré e pós-entrega (26/12): escala/clone/voxel no Play + regressão em `selftest_physics_bodies.hpp`; aguarda build |
| Painter-2: `apps/editor/main.cpp` (monólito) | [013](../finalizados/013_MAIN_CPP_MONOLITO.md) | **APROVADO** pré e pós-entrega (26/12): `2.207L → 189L` (`runEditorMain` `2.047L → 23L`, 5 headers `editor_main_*.hpp`, max 75L); saiu da Lei 13; validado em build/ctest |
| Flow-4: Zerar Lei 36, `BUG-010` e testes órfãos Lei 47 | [061](../finalizados/061_LEI36_BUG010_TESTES_ORFAOS.md) | **APROVADO** pré e pós-entrega (27/12, Juiz-2): **Lei 36 zerada (`36: 0`)**, `BUG-010` corrigido, 3 testes órfãos registrados (`Editor.Dropdown`, `Editor.SettingsPanel`, `test_rhi_buffer_range.cpp`); aguarda build |
| Painter-A: Fechar 4 funções `> 80L` residuais (Lei 34) | [062](../finalizados/062_LEI34_FUNCOES_RESIDUAIS.md) | **APROVADO** pré e pós-entrega (27/12, Juiz-3): `mesh_editor_panel.hpp` `947L`, `applySpriteSheetRequests` `<= 15L`, `applyScriptCmds` `11L`; aguarda build |
| Painter: Análise do Inspector + UX Controles Touch | [063](063_PAINTER_INSPECTOR_E_CONTROLES_TOUCH.md) | **APROVADO no plano** (27/12, Juiz-1): aguarda Etapa 1 do `047` e 2 decisões UX do João |
| Flow + Neon: Plano 30 v2 — Exportação Multiplataforma / Android + Play Store | [064](064_FLOW_EXPORTACAO_ANDROID.md) | **APROVADO no plano v2** (27/12, Juiz-1): produção pausada até fechar bugs; ambiente em instalação em `C:\ANDROID` |
| Flow: Plano 31 — Testes de Som (`PrincipiaSound`) e Novos Recursos | [065](../finalizados/065_FLOW_TESTES_SOM_E_NOVOS_RECURSOS.md) | **APROVADO** pré e pós-entrega (27/12, Juiz-1): 4 etapas entregues (`PrincipiaSound` + `AudioSystem` + novos recursos, max `76L`, `pioras: 0`); aguarda build |
| Flow: `SpriteUI` no Android + Suficiência do `SDL3` para Touch (MGE) | [066](066_FLOW_SPRITEUI_ANDROID_E_TOUCH_SDL3.md) | **APROVADO no plano** (27/12, Juiz-1): núcleo `SpriteUI` portátil + `SDL3` suficiente + 2–3 ajustes cirúrgicos na ponte; produção pós-bugs |
| Flow: Ponto 1 (`SpriteUI`/Touch Android) + Auditoria `PrincipiaSound`/`LightPrism` | [067](../finalizados/067_FLOW_SPRITEUI_ANDROID_E_AUDITORIA_AUDIO_LP.md) | **APROVADO** pré e pós-entrega (27/12, Juiz-1): `FINGER_*` + `SafeArea` (guard Android) + testes + auditoria áudio/LP; aguarda build |
| Painter: Pontos 2 e 3 — Export Android + Settings `Android` / `Graphics Android` | [068](../finalizados/068_PAINTER_EXPORT_E_SETTINGS_ANDROID.md) | **APROVADO** pré e pós-entrega (27/12, Juiz-1): sessão Android no Export + sessões condicionais `platform == 3` + guards + i18n `0 sem traducao`; aguarda build |
| Flow: Ponto 4 — Debug Visual de Som + Configurações `PrincipiaSound` | [069](../finalizados/069_FLOW_SOM_DEBUG_VISUAL_E_CONFIGS.md) | **APROVADO** pré e pós-entrega (27/12, Juiz-1): `audio_debug_overlay.hpp` + buses/HRTF/Doppler/Reverb/Limiter + i18n `0 sem traducao`; aguarda build |
| C++23 escopado (`TOOL_CXX23`, Etapas 0–3 + `cpp23_compat.hpp`) | [32](../planos/32_PLANO_MIGRACAO_CPP23.md) | **APROVADO e VALIDADO** (27–28/12): **202/202 `ctest` em Release C++23** (`third_party/*` em C++17/20, fallback C++20) |
| P0 Bugs `011`/`040` + `DdgiPass` lazy + `BvhVerts` `t6` | [071](../finalizados/071_P0_BUGS_011_040.md) | **APROVADO e VALIDADO** (28/12; arquivado em `docs/finalizados/`): 202/202 `ctest` verdes |
| Triagem zerar `BUGCOUT` (Lotes 1–5) | [072](072_TRIAGEM_ZERAR_BUGCOUT.md) | Lote 2 (`BUG-056`, `060`, `067`) **validado e baixado**; Lotes 1/3/4/5 em execução |
| Blocos A–D (Vulkan, RAM, Samplers) | [073](../finalizados/073_BLOCOS_AD_VULKAN_RAM_SAMPLERS.md) | **VALIDADO** (28/12; arquivado em `docs/finalizados/`) |
| Onda 3 (`BUGCOUT` Lotes 3/4 + Quick Wins `A13`/`C3`/`E1`) | [074](074_ONDA3_BUGCOUT_E_AUDITORIA.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |
| Quick Wins Vulkan (`fxaa`, `sunvis_copy`, `PresentTimes::postFlush`) | [075](075_SAMPLERS_TMU_E_VULKAN_P99.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |
| Lotes 1 (RT pontual) e 5 (higiene/reconferência) | [076](076_LOTES_1_E_5_BUGCOUT.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |
| `PN-04`, `PN-09`, `PN-11` (Canvas / UI pequenos) | [077](077_PN_UI_CANVAS_PEQUENOS.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** — `BUG-388`/`390` corrigidos |
| `ShadowAtlasAdapter`, `emCanBatchDeferred`, `World::saturationCount` | [078](078_CODE_ROT_E_DIRTY_TRACKING.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |
| `glTF` Skins, Animações e `metallicRoughnessTex`/`occlusionTex` | [079](079_GLTF_SKINS_ANIMS_ETAPA1.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |
| `PN-03` (nome/ícone `.exe`) + `PN-07` (Splash MALUS) | [080](080_PN_SPLASH_ICONE_E_EXPORT_NOME.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |
| `PN-08` (ordem Scenes DnD) + `PN-10` (9 âncoras Canvas) | [081](081_PN_SCENES_ORDEM_E_ANCORAS_CANVAS.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** — guarda `sceneOrder.front()` aplicada |
| `fluid_mechanics`, `input_map` e proteção inicial `Entity Manager` | [082](082_AUDITORIA_B1_FRONTEIRA_RUNTIME_ETAPA1.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |
| `ConfigSplit`, `Entity Manager` completo e `ProjectilePool` (`PN-15`, `PN-18`) | [083](083_PN_ENTITY_MANAGER_PERFIS_E_PROJECTILE.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |
| `PN-13` (Effect Box) + `PN-17` (animações SpriteUI) | [084](084_PN_EFFECT_BOX_E_SPRITEUI_ANIM.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |
| Etapa 1: `PN-16`, `PN-19`, `PN-20` (Config Canvas / Shader GPU / Narrative Mgr) | [085](085_PN_CONFIG_CANVAS_SHADER_GPU_NARRATIVE_MGR.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)** |

## Editor (97.796 linhas): o que falta julgar

| Nº | Parte | Arquivos principais | Por que nesta ordem |
|---|---|---|---|
| 010 | Scripts: compilar, recarregar, isolar falha | `script_host.hpp`, `script_check*.hpp`, `editor_scripts.cpp`, `editor_script_api.cpp`, `script_watchdog.hpp` | Código do usuário roda dentro do editor |
| 011 | Console e MCP | `console_*.hpp/.cpp`, `mcp_*.hpp` | Porta de entrada de outros programas |
| 012 | Inspector e componentes | `components.hpp`, `inspector_panel*.cpp`, `editor_workspace_inspector.cpp` | Todo campo salvo passa por aqui |
| 013 | Laço principal e janelas | `main.cpp`, `window_manager.*`, `dock_*.hpp`, `panel_router.hpp` | Uma função de mais de 2.000 linhas |
| 014 | Assets, texturas e exportação | `assets_*.hpp`, `material_*.hpp`, `texture_cache.hpp`, `export*.hpp` | Depois do parecer do Flow ([005](../flow/005_ASSETS_E_CRIACAO_DE_OBJETOS.md)) |
| 015 | Sprite Editor e animação | `sprite_*.hpp`, `anim*`, `editor_view_sprite.cpp` | Guarda pintura não salva |
| 016 | Narrative e Shader Nodes | `narrative_*.hpp`, `shader_graph*.hpp`, `node_*.hpp` | Depois do Flow 003 |

## Engine e bibliotecas: nunca julgadas

| Nº | Parte | Linhas |
|---|---|---:|
| 029 | Resto do renderizador (`engine/render` fora de `gpu_renderer.hpp`), em dois processos | 14.364 no total |
| 019 | Placa de vídeo (`engine/rhi`, `engine/rhi_diligent`, `engine/fidelityfx`) | 3.837 |
| 020 | Principia Sound System (`third_party/PrincipiaSound`) e `engine/audio` | 11.793 + 322 |
| 021 | Partículas (`engine/particles`, `engine/particles_ecs`) | 4.737 |
| 022 | Entidades e cena: [julgado](022_ECS.md), código reprovado e plano aprovado, com o [plano 22](../planos/22_PLANO_ECS.md) | 1.063 |
| 030 | Base da engine (`engine/core`, `engine/events`), que estava dentro do 022 | 1.500, aproximado |
| 023 | Importação de modelos (`engine/assets`) | 2.377 |
| 024 | Animação, Narrative e IA (`engine/anim`, `engine/narrative`, `engine/ai`) | 2.452 |
| 025 | O que sobra: rede, mods, pacotes, entrada, plataforma, matemática, depuração | 1.697 |
| 026 | Ferramentas e testes (`tools/`, `apps/gpu_test`, `CMakeLists.txt`) | não contado por inteiro |


## Ordem final de execucao (29/12/2026, fila consolidada por prioridade `P0 -> P1 -> P2 -> P3`)

### P0 — Build, Audio (`BUG-392`), Determinismo e Validacao GPU

| # | Processo | Situacao |
|---|---|---|
| 1 | [091](091_CORRECAO_BUILD_TOOL_EDITOR.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)**: build de `tool_editor` verde |
| 2 | [090](090_INVESTIGACAO_AUDIO_E_BUGS.md) | **Concluído e validado (29/12, C++23 Release, 205/205 ctest)**: `BUG-392` (áudio MP3 + `TOOL-W111/W112` + `audio_hint.hpp`) |
| 3 | [087](087_BUG_384_DETERMINISMO_SCENE.md) | **`087-A` APROVADO / `087-C` PRONTO PARA O JUIZ**: dossie consolidado de Determinismo (`BUG-384` P0) & Validacao GPU/Oclusao (`BUG-051` P1, absorve antigo `092`) |

### P1 — Render, Shaders, Sombras CSM, Light Prism e Performance Vulkan/D3D12

| # | Processo | Situacao |
|---|---|---|
| 4 | [086](086_BUGS_PEQUENOS_SHADER_E_CHUNK.md) | **`086-A` APROVADO / `086-B` AGUARDANDO JOAO**: dossie consolidado de Shaders (`BUG-064`), Sombras CSM (`BUG-068`) e `ProbeGrid` (`BUG-057` — decisao A3 do Joao, absorve antigo `097`) |
| 5 | [088](088_VULKAN_P99_RAM_E_ABERTURA.md) | **`088-M` + `rows_` LIBERADOS**: dossie consolidado de Performance Vulkan/D3D12, RAM (`BUG-386`), p99 (`BUG-385`), Abertura (`BUG-387`), Frame Pacer (`BUG-049`), RT Warm-up (`BUG-050`), D3D12 legado (`BUG-054`) e Build Background (`BUG-288`) — absorve antigos `095`, `098` e `BUG-054` de `096` |

### P2 — Fechamento Pos-Build, Mesh Editor, Estresse ECS e Triagem no `BUGCOUT.md`

| # | Processo | Situacao |
|---|---|---|
| 6 | [089](089_MEDICOES_E_ANTIGOS_PARA_FECHAR.md) | **PRONTO PARA O JUIZ**: roteiro unico pos-build de validacao, Mesh Editor > 40k (`BUG-038`), Estresse ECS (`BUG-055`) e triagem de antigos/suspeitas no `BUGCOUT.md` (absorve antigos `093`, `094` e `BUG-055` de `096`) |

### P3 — Arquitetura UI & Somente Features (Estritamente Por Ultimo)

| # | Processo / Plano | Tipo | Situacao |
|---|---|---|---|
| 7 | [099](099_SPRITEUI_UPSTREAM_CORRECOES_EDITOR.md) | Arquitetura UI | **PRONTO PARA O JUIZ**: subir 7 correcoes do editor para `third_party/SpriteUi/` (pos-bugs) |
| 8 | [045](045_FLOW_PARTICULAS_IMAGEM_SHADER_MESH.md) (`PN-12`) | Somente Feature | Aprovado no plano; aguarda decisoes do Joao (particulas com imagem/shader/mesh) |
| 9 | [047](047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md) + [063](063_PAINTER_INSPECTOR_E_CONTROLES_TOUCH.md) | Somente Feature | Aprovados no plano; aguardam decisoes D1/D2/UX do Joao (`InputButton` e `Joystick` touch) |
| 10 | [049](049_PLANO_TESTE_PESO_RECURSOS.md) + [050](050_PLANO_PILARES_LEI4.md) | Somente Feature / Meta | Aprovados no plano (teste de peso de recursos graficos e fechamento dos 6 pilares da Lei 4) |
| 11 | [064](064_FLOW_EXPORTACAO_ANDROID.md) (`PN-21`) | Somente Feature | Aprovado no plano v2 (exportacao Android / Play Store; producao pausada ate fechar bugs) |
| 12 | [085](085_PN_CONFIG_CANVAS_SHADER_GPU_NARRATIVE_MGR.md) (`PN-14`/`16`/`19`/`20` Etapa 2) | Somente Feature | Etapa 1 executada; Etapa 2 (expansoes de Canvas, Shader GPU, Narrative Mgr e `PN-14`) fica por ultimo |

## Regras da fila

1. Um processo tem autos completos antes de ir ao Juiz. "Revise tudo" é recusado.
2. No máximo dois Juízes ao mesmo tempo, em arquivos diferentes, e só leitura enquanto houver código sendo escrito.
3. Quem coordena confere cada sentença no código antes de registrar.
4. Risco de perder trabalho do usuário vem antes de limpeza.
