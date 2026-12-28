# Auditoria Completa BUGCOUT: 082/083, Parciais, Antigos e Suspeitas

**Data:** 2026-12-28
**Runtime:** Gemini/Hydrogen (Medium)
**Modo:** 100% somente leitura de C++/HLSL/CMake (zero edicao em codigo de producao).

---

## Frente 1 — Auditoria Pos-Juiz dos Processos 082 e 083

| Item | Arquivos | Maior func | Status | Observacoes |
|---|---|---|---|---|
| `fluid_mechanics` (`082`) | `engine/particles/include/tool/particles/fluid_mechanics.hpp` + forwarding `apps/editor/fluid_mechanics.hpp` | 57L | **APTO** | Sem ciclo; testado em `tests/test_particles.cpp` |
| `input_map` (`082`) | `engine/input/include/tool/input/input_map.hpp` + forwarding `apps/editor/input_map.hpp` | 33L | **APTO** | Testado em `tests/test_input.cpp` |
| Protecao `Entity Manager` (`082`/`083`) | `editor_hier.cpp:483-490`, `hierarchy_item.hpp:54`, `hierarchy_panel.cpp:498,844`, `editor_workspace_hierarchy.cpp:150,382,387` | 132L* | **APTO COM DIVIDA** | `*editor_hier.cpp:178` (`beginWorldMatFrame`, pre-existente) |
| Config split `Configs/default.json` (`083`) | `apps/editor/project_settings.hpp:429-458` + `tests/test_config_split.cpp` (`Editor.ConfigSplit` em `apps/editor/CMakeLists.txt:258,261`) | 37L | **APTO** | Migracao Lei 17 automatica na carga de `project.json` legado |
| `ProjectilePool` (`083`) | `engine/scene/include/tool/scene/projectile_pool.hpp` + `editor_play.cpp:434,472` + `tests/test_projectile_pool.cpp` (`tests/CMakeLists.txt:2`) | 33L | **APTO** | Tudo `<= 33L`, registrado no CMake |

---

## Frente 2 — Parciais e Abertos Restantes da Secao 4 (`BUGCOUT.md`)

| Bug | Estado no codigo | Prova `arquivo:linha` | Receita cirurgica (`<= 40L`) |
|---|---|---|---|
| `BUG-038` (Aberto P2) | **AINDA VIVO** | `apps/editor/editor_view_mesh.cpp:111,332` (`ed.meshDrag.preview`) | Em malhas `> 40k` tris, evitar rebuild completo de BVH/buffers auxiliares por frame durante `gizmoPhase >= 1`; atualizar apenas vertices movidos / `revision` leve no preview. |
| `BUG-049` (Parcial) | **REQUER MEDICAO** | `apps/editor/editor_main_frame.hpp` (sem `WaitableObject` / `frame_pacer` dedicado) | Usar `CreateWaitableTimerExW` (`HIGH_RESOLUTION`) para o ultimo 1–2 ms antes do deadline do FPS cap. |
| `BUG-050` (Parcial) | **MITIGADO** | `engine/render/src/gpu_renderer_init.cpp:440,450,461`, `gpu_renderer_passes_aux.cpp:378` (`lazyRt_` + `startRtWarm()`) | RT PSOs compilam em background quando `lazyRt_` ativo; confirmar no editor se algum passe ainda chama `ensureRtPipelines(true)`. |
| `BUG-051` (Aberto P1) | **REQUER TESTE GPU** | `tests/test_render.cpp:560` (`rt_ambient_occlusion_darkens_plane_next_to_a_wall`) | Verificar fence/readback e barreira de depth/SRV antes do readback em Vulkan quando executado em paralelo. |
| `BUG-054` (Parcial) | **AINDA VIVO (D3D12)** | `engine/rhi_diligent/src/diligent_device.cpp:23,88,91,155` | Exige `ID3D12CommandAllocator`/`DescriptorHeap` pool offscreen no Diligent sem swapchain oculta (decisao de arquitetura RHI). |
| `BUG-055` (Parcial) | **JA MITIGADO / A RECONFERIR** | `engine/ecs/include/tool/ecs/world.hpp` + `tests/test_physics.cpp` | `BUG-373..378` (Ondas 1A/2A) corrigiram UAF/bounds em `world.hpp` e `em_sync.cpp`; rodar `ctest` com estresse de esferas para encerrar. |
| `BUG-385..387` (`968dc0f`) | **REQUER MEDICAO GPU** | `diligent_device.cpp:95` (`Flush()` pos-`Present` obrigatorio por `TOOL-E150`), `editor_main_boot.hpp` | Medir `gpuWait`/`flush`/`swap`/`finish` separados no Vulkan (`BUG-385`), diff de RAM Vulkan vs D3D12 (`BUG-386`) e profiler do 2o quadro (`BUG-387`). |

---

## Frente 3 — Todos os 10 "Antigos, a reconferir" (`BUG-059` a `BUG-070`)

| Bug | Veredito | Prova `arquivo:linha` |
|---|---|---|
| `BUG-059` | **JA CORRIGIDO NO CODIGO** | `CMakeLists.txt:62,78`, `CMakePresets.json:11` (`TOOL_WITH_DILIGENT=OFF` no preset `dev` usado pelo `ci.yml:34`) |
| `BUG-061` | **JA CORRIGIDO / REQUER CHECK GPU** | `gpu_renderer_init.cpp:51,114` (`pbrUniformNames()`); `BUG-234` ja fechou o estouro de 8 buffers dinamicos no Vulkan |
| `BUG-062` | **REQUER REPRODUCAO** | Sem ocorrencia reproduzida em `SpriteUI` / `InspectorPanel` (manter a reconferir ate teste de UI) |
| `BUG-063` | **JA CORRIGIDO / REQUER TESTE VISUAL** | `editor_main_frame.hpp:165-166` e `editor_view_scene.cpp:419` passam a mesma `cam` para `renderView` e `view_overlays` no mesmo quadro |
| `BUG-064` | **REQUER BUILD HLSL (fxc/dxc)** | `build_glsl.py --check` passou (43/43), mas `X4000` e aviso do `fxc`/`dxc` na compilacao Windows |
| `BUG-065` | **AINDA VIVO (LIMITACAO CONHECIDA)** | `gpu_renderer_init.cpp:17` (`TOOL-W142`: OpenGL e modo de compatibilidade GLSL 430 sem RT) |
| `BUG-066` | **COMPORTAMENTO INTENCIONAL** | `gpu_renderer_end_passes.cpp:252,255,297-299`: `emission_` escreve em `glow_`, `skybox` escreve em `color_`, `bloom_` consome `glow_` (igual ao `glowLinear()` da CPU) |
| `BUG-068` | **REQUER TESTE DE MUNDO GRANDE** | `lighting.hpp:84` (`shadowDistance = 100.f`, `casterExtension = 60.f`); chunks alem de 100 m saem do alcance do CSM por configuracao |
| `BUG-069` | **JA CORRIGIDO NO CODIGO** | `gpu_renderer_end_passes.cpp:277` passa `depth_` explicitamente para `particles_.run(...)` (corrigido em `BUG-265`) |
| `BUG-070` | **REQUER ASan/LSan** | Vazamento de 96 B em lib de terceiros (SDL3/driver) so verificavel com LeakSanitizer |

---

## Frente 4 — Todas as 12 Suspeitas (`SUS-001` a `SUS-012`)

| Suspeita | Veredito | Prova `arquivo:linha` |
|---|---|---|
| `SUS-001` | **FALSA / MITIGADA** | `editor_hier.cpp` / `inspector_panel.cpp` nao invalidam UI so por `lookup`; cache de `hierarchy_model` so muda com `serial`/`HierOrder` |
| `SUS-002` | **SUBSUMIDA POR `BUG-385`/`387`** | Latencia Vulkan e 2o quadro ja formalizados em `BUG-385`/`387` |
| `SUS-003` | **RISCO REAL (ABA DE PONTEIRO)** | `gpu_geometry_cache.hpp:51,124`: chave e `const Mesh*` + `revision`; se `Mesh` for realocado no mesmo endereco sem `forget()`, pode reutilizar slot antigo. **Receita:** usar `uint64_t meshId` monotonico em `tool::Mesh` no lugar de `const Mesh*`. |
| `SUS-004` | **REQUER TESTE VISUAL** | Espelho planar ja testado em `selftest_light.cpp` (1A-3), mas reflexo de particulas/chao exige inspecao visual |
| `SUS-005` | **PROMOVIDA PARA `BUG-386`** | +108 MB RAM no Vulkan ja formalizado como `BUG-386` |
| `SUS-006` | **REQUER TESTE VISUAL RT** | Acumulacao temporal de RT em giro rapido depende de reprojection/clamp |
| `SUS-007` | **PARCIAL / EM OBSERVACAO** | `editor_play.cpp:116,328,350` controla `wasSleeping` e `NotifyBodyAwake`; testar pilha de caixas no `selftest` |
| `SUS-008` | **BUG REAL PROVADO -> `BUG-391`** | `apps/editor/sprite_paint.hpp:81` usa `UndoStack<Snapshot> history{64}` sem limite de bytes (> 1 GB em 2048x2048). **Receita (`<= 25L`):** calcular `snapshotBytes(s)` e podar entradas antigas ate `totalBytes <= 128 MB` (mantendo ao menos 1 undo). |
| `SUS-009` | **FALSA / OBSOLETA** | `apps/editor/editor_settings_rows.cpp:45-47` expoe apenas R, G, B do ceu solido (nao existe slider de alfa na UI) |
| `SUS-010` | **MITIGADA** | `world.hpp` / `script_host.hpp` usam `(entity, gen)` geracional (`editor_state.hpp:334`) |
| `SUS-011` | **REQUER TESTE VULKAN** | `diligent_device.cpp:109` (`TOOL-W205`); testar `--gpu-timers` em Vulkan |
| `SUS-012` | **MITIGADA** | `view_overlays.hpp:353` (`pushClip`/`popClip`) e `canvasDrawOrder` (`044` + Lote 002) isolam scissor e Z |
