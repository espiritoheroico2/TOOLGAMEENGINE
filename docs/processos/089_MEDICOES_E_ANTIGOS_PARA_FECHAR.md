# Processo 089 — [P2] Fechamento Pós-Build, Mesh Editor (`BUG-038`), Estresse ECS (`BUG-055`) e Triagem no `BUGCOUT.md`

- **Prioridade:** **P2** (Validação pós-build, estresse ECS, Mesh Editor > 40k tris e triagem de antigos/suspeitas)
- **Data:** 28/12/2026 (consolidado 29/12/2026 pelo Flow; absorve antigos `093`, `094` e `BUG-055` de `096`) · **Autor:** Seeker / Flow
- **Status:** **PRONTO PARA O JUIZ** — roteiro pós-build de validação e fechamento (nenhuma edição de código nesta fase; correções confirmadas como `BUG-038` ou achados de triagem viram sub-processo `089-B` ao Juiz).
- **Dependência:** executa **depois** de `091` (build verde) e de `090`, `086-A`, `087-A`, `088-M`.
- **Regra absoluta (Lei 5):** nenhum bug vai para **Corrigidos** em `docs/referencia/BUGCOUT.md` sem **prova objetiva** (log/ctest/selftest/ASan/captura) colada nos autos; depois rodar `python tools/docs/bugcout.py`.
- **Áudio (`BUG-392`):** removido deste arquivo por duplicação; tratado exclusivamente em `docs/finalizados/090_INVESTIGACAO_AUDIO_E_BUGS.md` (seção 12).

---

## 1. Já codificados — confirmar teste verde para baixa no `BUGCOUT.md`
| Bug | Prova de código (`arquivo:linha`) | Critério para mover a Corrigidos |
|---|---|---|
| `BUG-388` | `apps/editor/view_overlays.hpp:325` (`out.line` na ordem certa) | `ctest` / selftest do overlay verde |
| `BUG-389` | `engine/core/include/tool/core/native_script_api.hpp:86` (`structSize` último) | Teste de ABI/offsets verde |
| `BUG-390` | `apps/editor/narrative_codegen.hpp:201,214` (sem escape duplo) | Teste codegen com `\"`/`\\` em `canvasShow`/`canvasHide` verde |
| `BUG-391` | `apps/editor/sprite_paint.hpp:135,147` (teto 128 MB) | Teste do histórico no teto verde |
| `BUG-052` | `apps/editor/editor_play.cpp:36-62` (`Auto from mesh`) | Teste cilindro/cone/cápsula/prisma não viram caixa verde |
| `BUG-019`, `035`, `039`, `053` | Linha de cada um no `BUGCOUT.md` | `ctest` / selftest correspondente verde |
| `BUG-047` | `apps/editor/export_panel.hpp:331-332` (Cancelar existe) | **Parcial:** só fecha após conferir barra de progresso + Cancelar no export real |

---

## 2. Itens específicos de validação/estresse (`BUG-038` e `BUG-055`)

### 2.1 `BUG-038` — Arrasto lento no Mesh Editor > 40k triângulos
- **Prova lida:** `apps/editor/editor_view_mesh.cpp:103,111,332` (`ed.meshDrag.preview` e caminho `fastDrag` durante `gizmoPhase >= 1`).
- **Verificação:** medir tempo de quadro durante arrasto em malha >= 40k triângulos. Se `> 16 ms/frame` por rebuild completo em frames intermediários, abrir `089-B` ao Juiz para atualizar só vértices movidos + `revision` leve durante `gizmoPhase >= 1` e adiar rebuild completo de BVH/buffers auxiliares para `gizmoPhase == 0`.
- **Teste CPU-only alvo (se `089-B`):** malha sintética 50k tris em `fastDrag` com zero rebuilds completos intermediários e rebuild final ao soltar.

### 2.2 `BUG-055` — Estresse ECS com muitas esferas
- **Prova lida:** bugs de UAF/bounds em `engine/ecs/include/tool/ecs/world.hpp` e `em_sync.cpp` foram corrigidos em `BUG-373..378`.
- **Verificação (CPU-only):** rodar teste de estresse em `tests/test_physics.cpp` com centenas de esferas no ECS + física em 3 execuções seguidas (`ctest -R test_physics`), sem crash nem leitura fora dos limites.

---

## 3. Antigos a reconferir e Suspeitas (`BUGCOUT.md` seções 5 e 7)
| Item | Área | Onde verificar (`arquivo:linha`) | Prova obrigatória para fechar (ou abrir `089-B`) |
|---|---|---|---|
| `BUG-059` | Testes e build | `CMakeLists.txt` (preset sem Diligent) | Compilar preset sem Diligent ou registrar oficialmente como descontinuado |
| `BUG-061` | Render | `tools/shaders/check_bindings.py` | Confirmar `<= 8` buffers dinâmicos no shader principal Vulkan |
| `BUG-062` | Editor e UI | `coding_panel.hpp:952`, `color_popup.hpp:99-113` (`editing_`) | Sessão real com o João sem perda de texto (ou caso reproduzível + teste UI) |
| `BUG-063` | Render | `apps/editor/view_overlays.hpp` | Movimento contínuo de câmera (Scene) sem atraso de 1 quadro nos gizmos |
| `BUG-065` | Render | OpenGL vs Vulkan (bloom e sombra de luz pontual) | Comparação visual/teste OpenGL vs Vulkan |
| `BUG-066` | Render | GPU vs CPU (céu no bloom) | Captura com céu claro e bloom ligado na GPU |
| `BUG-069` | Partículas | `assets/shaders/hlsl/particles.hlsl:146-151` (`SoftFade`) | Partículas atrás de parede não atravessam a geometria |
| `BUG-070` | Testes e build | Build ASan + `ctest` completo | 0 vazamentos próprios; se restar 96 B em `third_party`, registrar supressão documentada |
| `SUS-004` | Render | `editor_render_scene.cpp:247,466`, `gpu_renderer_end.cpp:18,114,499` | Captura de espelho planar com chão e partículas sem escurecimento/artefato |
| `SUS-006` | Light Prism | `gpu_renderer_end.cpp:27` (RT giro rápido) | Giro rápido de câmera com RT sem rastro/fantasma persistente |
| `SUS-007` | Física | `editor_play.cpp:116,328,350`, `tests/test_physics.cpp` | Teste CPU de pilha de caixas entrando em `sleeping` estável (20x) |
| `SUS-011` | Testes e build | `diligent_device.cpp:109`, `diligent_device_init.cpp:177-178` | `editor_selftest --gpu-timers` no Vulkan: timers `> 0`, 0 `TOOL-W205`, sem travar |

---

## 4. Roteiro único pós-build
1. `ctest` completo + `python tools/leis/check_laws.py` + `python tools/tests/check_engine_invariants.py`.
2. `editor_selftest` (incluindo `--gpu-timers` no Vulkan).
3. Build ASan + `ctest` completo (`BUG-070`).
4. Sessão visual com o João (`SUS-004`/`006`, `BUG-038`/`062`/`063`/`065`/`066`/`069`).
5. Atualizar `docs/referencia/BUGCOUT.md` apenas com itens provados e rodar `python tools/docs/bugcout.py`.

## 5. Critérios de aceite, Riscos e Rollback
- **Aceite:** 0 baixas sem prova no `BUGCOUT.md`; `check_laws.py` = 0; `check_engine_invariants.py` = 0; todo defeito reproduzido vira sub-processo `089-B` com `arquivo:linha`, funções `<= 80L` e teste que falha antes.
- **Riscos:** mover bug para Corrigidos sem prova (proibido); falsos positivos do ASan em `third_party`.
- **Rollback:** roteiro não altera código; no `BUGCOUT.md`, remover a linha movida indevidamente e rodar `python tools/docs/bugcout.py`.
