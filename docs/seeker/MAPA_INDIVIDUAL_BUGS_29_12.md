# Mapa Individual de Bugs — Seção 4 do `BUGCOUT.md` (29/12/2026)

- **Placar atual (`python tools/docs/bugcout.py`):** **393 bugs identificados | 355 corrigidos | 20 abertos | 8 parciais | 10 a reconferir**.
- **Novidade desta rodada:** `SUS-003` (ABA de ponteiro `const Mesh*` em `gpu_geometry_cache.hpp:51,124`) foi promovido para **`BUG-393`** na seção 4 de `docs/referencia/BUGCOUT.md`.

## 1. Já codificados — aguardando apenas build / `ctest` / validação para fechar

| ID | Estado | Onde está codificado / validação esperada |
|---|---|---|
| `BUG-012` | Aberto | Lote 1 (`076`) — sombra RT pontual (`rt_lightprism.hlsl`) |
| `BUG-013` | Aberto | Lote 1 (`076`) — dupla sombra RT/shadow map |
| `BUG-014` | Aberto | Lote 1 (`076`) — filtro `castShadow` (`gpu_renderer_rt_accel.cpp`) |
| `BUG-015` | Aberto | Lote 1 (`076`) — ordenação por importância > 32 luzes |
| `BUG-019` | Aberto | `detectMutableStaticInScript` + `test_splash_and_export_name.cpp:95-101` |
| `BUG-035` | Aberto | `apps/editor/gi_sync.cpp:132` (`probeGiDebugMode`) |
| `BUG-039` | Parcial | `074` — `ed.lib.clearFailedTextures()` no vigia de arquivos |
| `BUG-047` | Parcial | `export_panel.hpp:331-332` (`ExportProgress` + Cancelar; validar UX em export real) |
| `BUG-052` | Parcial | `editor_play.cpp:36-62` (`Auto from mesh` para cilindro/cone/cápsula/prisma) |
| `BUG-053` | Parcial | `074` + `091` (`viewport_tools.hpp:189` `VoxelChunk` pick) |
| `BUG-388` | Aberto | `view_overlays.hpp:325` (`out.line` com `(1.5f, col)`) |
| `BUG-389` | Aberto | `native_script_api.hpp:86` (`structSize` no fim da struct) |
| `BUG-390` | Aberto | `narrative_codegen.hpp:201,214` (escape único em `canvasShow`/`canvasHide`) |
| `BUG-391` | Aberto | `sprite_paint.hpp:135,147` (teto 128 MB) + `test_sprite_editor_10.cpp` |
| `BUG-393` | Aberto | `SUS-003` — `meshUid` contra ABA de ponteiro em `gpu_geometry_cache.hpp` |

## 2. Cobertos por planos já existentes (`087`..`092`)

| ID | Plano | Situação |
|---|---|---|
| `BUG-051` | `089` / `092` | Oclusão GPU Vulkan (3 execuções) |
| `BUG-384` | `087` | Determinismo de pixel `Scene` (`x=786, y=368`) |
| `BUG-392` | `090` | Fonte de som sem som no Play (receita final pronta na seção 12) |

## 3. Planos individuais novos (`094`..`098` — `099` reservado ao Seeker-2 / SpriteUI)

| Plano | Bugs cobertos | Status |
|---|---|---|
| [094_BUG_038_MESH_EDITOR_ARRASTO_40K.md](../processos/094_BUG_038_MESH_EDITOR_ARRASTO_40K.md) | `BUG-038` | `PRONTO PARA O JUIZ` |
| [095_BUG_049_050_FRAME_PACER_E_RT_WARM.md](../processos/095_BUG_049_050_FRAME_PACER_E_RT_WARM.md) | `BUG-049`, `BUG-050` | `PRONTO PARA O JUIZ` |
| [096_BUG_054_055_D3D12_DESC_E_ECS_ESFERAS.md](../processos/096_BUG_054_055_D3D12_DESC_E_ECS_ESFERAS.md) | `BUG-054`, `BUG-055` | `PRONTO PARA O JUIZ` |
| [097_BUG_057_PROBE_GRID_DECISAO.md](../processos/097_BUG_057_PROBE_GRID_DECISAO.md) | `BUG-057` | `PRONTO PARA O JUIZ` (aguarda decisão A3) |
| [098_BUG_288_385_386_387_EDITOR_E_VULKAN.md](../processos/098_BUG_288_385_386_387_EDITOR_E_VULKAN.md) | `BUG-288`, `BUG-385`, `BUG-386`, `BUG-387` | `PRONTO PARA O JUIZ` |
