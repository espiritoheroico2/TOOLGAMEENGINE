# Varredura Pré-Build: Revisão de Compilação + Consolidação `BUGCOUT.md` (29/12/2026)

- **Autor:** Seeker (modo 100% somente-leitura em C++/HLSL/CMake; nenhuma build executada).
- **Escopo:** (1) checagem pré-build de `apps/editor/` e `tests/` após `074`..`085`, pacote final e `091`; (2) consolidação completa de todos os itens abertos, parciais, a reconferir e suspeitas de `docs/referencia/BUGCOUT.md`.

---

## Parte 1 — Revisão Pré-Build (`apps/editor/`, `tests/`, `third_party/SpriteUi/`)

### Estado do Processo `091` (já aplicado nos arquivos lidos)
- `apps/editor/viewport_tools.hpp:189`: `pickObject` corrigido para `const float side = vc.cell * static_cast<float>(kChunkSize); const tool::Vec3 hi{side, side, side};` (zero ocorrências restantes de `dimX`/`dimY`/`dimZ`/`voxelSize` em `apps/editor/`).
- `third_party/SpriteUi/include/SpriteUi/Animation/AnimRegistry.hpp:3,25`: inclui `ToonMotion.hpp`, removeu `enum class Easing` duplicado e delega `applyEasing` para `EvaluateEasing`.
- `apps/editor/view_overlays.hpp:386` e `third_party/SpriteUi/tests/test_anim_registry.cpp:34`: migrados para `Easing::EaseInOutCubic` (zero ocorrências restantes de `Easing::EaseInOut\b` em `apps/editor/` e `third_party/SpriteUi/`).
- `third_party/SpriteUi/CMakeLists.txt:19,541-543`: `SpriteUi::SpriteUI` já compila `src/Animation/ToonMotion.cpp` e `spriteui_anim_registry_tests` linka `SpriteUi::SpriteUI`.

### Checagem dos alvos novos e críticos
- `apps/editor/tests/test_config_split.cpp`: registrado em `apps/editor/CMakeLists.txt:258-261` (`Editor.ConfigSplit`), linka `tool_editor_state` (cobre `ProjectSettings`, `Editor::ensureEntityManager`, `Editor::destroy`). Sem erro aparente.
- `apps/editor/tests/test_splash_and_export_name.cpp`: registrado em `apps/editor/CMakeLists.txt:253-256` (`Editor.SplashAndExportName`), linka `tool_editor_engine`. `readTextFile`/`writeTextFile` são `inline` em `apps/editor/project.hpp:968,982`.
  - **Risco baixo de linkagem observado:** `apps/editor/splash_state.hpp:99-100` chama `loadImageFile(...)` dentro de `splash_ui::Overlay::ensureLogo(...)`, e `loadImageFile` está definido em `apps/editor/image_io.cpp` (linkado apenas em `tool_editor_state`, não em `tool_editor_engine`). Como `Overlay` não é instanciado em `test_splash_and_export_name.cpp` e `ensureLogo` é método inline não-virtual, em MSVC padrão não gera símbolo não-resolvido; se algum perfil/flag emitir funções inline não chamadas, bastará linkar `image_io.cpp` ou `tool_editor_state` nesse alvo.
- `tests/test_effect_box.cpp` e `tests/test_projectile_pool.cpp`: registrados em `tests/CMakeLists.txt:10` dentro de `tool_tests` (linka `tool::scene`). `evaluateWeight` é `inline` em `engine/scene/include/tool/scene/effect_box.hpp:40` e `ProjectilePool` é header-only em `engine/scene/include/tool/scene/projectile_pool.hpp:24`. Sem erro aparente.
- `apps/editor/main.cpp`, `apps/editor/editor_main_boot.hpp` e `apps/editor/selftest_*.cpp`: sem referências remanescentes aos símbolos antigos de `VoxelChunk` ou `Easing::EaseInOut`.

---

## Parte 2 — Consolidação de `docs/referencia/BUGCOUT.md`

Totais atuais em `BUGCOUT.md`: **392 identificados | 355 corrigidos | 8 parciais | 19 abertos | 10 a reconferir | 12 suspeitas** (sendo `SUS-008` já promovida para `BUG-391`).

### (a) Já codificados — aguardando build / `ctest` / validação para fechar
*(Não mover para `Corrigidos` sem prova de execução pós-build, conforme regra do Processo `089`.)*

| ID | Estado atual em `BUGCOUT.md` | Onde foi codificado / prova esperada |
|---|---|---|
| `BUG-012` | Aberto | Lote 1 (`076`) — sombra RT pontual (`rt_lightprism.hlsl`); validar pós-build |
| `BUG-013` | Aberto | Lote 1 (`076`) — dupla sombra RT/shadow map; validar pós-build |
| `BUG-014` | Aberto | Lote 1 (`076`) — filtro `castShadow` (`gpu_renderer_rt_accel.cpp`); validar pós-build |
| `BUG-015` | Aberto | Lote 1 (`076`) — ordenação por importância > 32 luzes; validar pós-build |
| `BUG-019` | Aberto | `detectMutableStaticInScript` + teste em `apps/editor/tests/test_splash_and_export_name.cpp:95-101` |
| `BUG-035` | Aberto | `apps/editor/gi_sync.cpp:132` (`probeGiDebugMode`, pacote final) |
| `BUG-038` | Aberto | `apps/editor/editor_view_mesh.cpp:103` (`fastDrag` > 40k triângulos, pacote final) |
| `BUG-039` | Parcial | `074` — recarga automática de textura falha no vigia de arquivos; validar pós-build |
| `BUG-047` | Parcial | `apps/editor/export_panel.hpp:331-332` (`Cancelar` + `ExportProgress` testado em `test_splash_and_export_name.cpp:104-110`); **segue Parcial** até validar barra/UX em export real (`089`) |
| `BUG-049` | Parcial | `apps/editor/editor_main_frame.hpp:6,661` (`HighResWaitTimer`, pacote final); confirmar em medição real (`089`) |
| `BUG-052` | Parcial | `apps/editor/editor_play.cpp:36-62` (`Auto from mesh` para cilindro/cone/cápsula/prisma); validar pós-build (`089`) |
| `BUG-053` | Parcial | `074` + `091` (`apps/editor/viewport_tools.hpp:189` `VoxelChunk` pick); validar pós-build |
| `BUG-288` | Aberto | `apps/editor/editor_main_events.hpp:441` (`requestBackgroundBuild`, pacote final) |
| `BUG-388` | Aberto | `apps/editor/view_overlays.hpp:325` (`out.line` corrigido, `077`/`090`) |
| `BUG-389` | Aberto | `engine/core/include/tool/core/native_script_api.hpp:86` (`structSize` no fim, `090`) |
| `BUG-390` | Aberto | `apps/editor/narrative_codegen.hpp:201,214` (escape único em `canvasShow/Hide`, `077`/`090`) |
| `BUG-391` | Aberto | `apps/editor/sprite_paint.hpp:135,147` + `tool_editor_shell.hpp:254` (teto 128 MB, `tests/test_sprite_editor_10.cpp`) |
| `SUS-003` | Suspeita | `soft_renderer.hpp:34,46` + `gpu_geometry_cache.hpp` + `tests/test_gpu_geometry_cache.cpp` (`meshUid` contra ABA de ponteiro) |

### (b) Já cobertos em `086`..`091` (planos/roteiros recentes para execução pós-build)

| ID | Estado em `BUGCOUT.md` | Processo / Situação |
|---|---|---|
| `BUG-064` | Reconferir | `086-A` **APROVADO**: `ssr.hlsl:70` (`out` init) + checagem Python + ler `GetLighting`/`EvalBillboard` |
| `BUG-068` | Reconferir | `086-A` **APROVADO**: `editor_render_scene.cpp:181` (`chunkCullRadius`) + teste CPU |
| `BUG-384` | Aberto (P0) | `087-A` **APROVADO**: comparador CPU + teste GPU + dump por passe (correção só em `087-B`) |
| `BUG-385` | Aberto | `088` **REPROVADO** (parcial): aguarda medição de `presentTimes()` antes de alterar `kMaxFramesInFlight` |
| `BUG-386` | Aberto | `088-M` **liberado**: medir RSS Vulkan `TOOL_DYNAMIC_HEAP_MB=24` vs `64` antes de mudar macro/lazy |
| `BUG-387` | Aberto | `088`: cache de `rows_` (`scenes_spriteui.hpp:112`) + teste CPU liberado; resto aguarda profiler |
| `BUG-054` | Parcial | `088`: confirmar custo zero no caminho padrão `uiOnDevice` e fechar como legado `--ui-sdl` |
| `BUG-392` | Aberto | `090` **DEVOLVIDO** com receita final aceita (seção 12: `TOOL-W111`/`W112`, `audio_hint.hpp`, i18n, testes em `test_audio.cpp` e `selftest_project.cpp`) |
| `BUG-050` | Parcial | `089` (seção 1 **APROVADA**): tentar reproduzir em editor real pós-build |
| `BUG-051` | Aberto | `089` (seção 1 **APROVADA**): tentar reproduzir intermitência de oclusão Vulkan em 3 execuções |
| `BUG-055` | Parcial | `089` (seção 1 **APROVADA**): tentar reproduzir crash ECS muitas esferas |
| `BUG-062` | Reconferir | `089` (seção 1 **APROVADA**): confirmar em sessão real com João (`editing_` já protege) |
| `BUG-065` | Reconferir | `089` (seção 1 **APROVADA**): reproduzir bloom/sombra OpenGL vs Vulkan |
| `BUG-066` | Reconferir | `089` (seção 1 **APROVADA**): reproduzir céu no bloom GPU vs CPU |
| `BUG-070` | Reconferir | `089` (seção 1 **APROVADA**): rodar `ctest` completo com build **ASan** |
| `SUS-004` | Suspeita | `089` (seção 1 **APROVADA**): captura visual do espelho planar |
| `SUS-006` | Suspeita | `089` (seção 1 **APROVADA**): captura visual de giro rápido com RT |
| `SUS-007` | Suspeita | `089` (seção 1 **APROVADA**): teste de física pilha de caixas dormindo (20x) |
| `SUS-011` | Suspeita | `089` (seção 1 **APROVADA**): `editor_selftest --gpu-timers` no Vulkan sem `TOOL-W205` |

### (c) Ainda descobertos, sem plano completo ou bloqueados por decisão

| ID | Estado em `BUGCOUT.md` | Lacuna |
|---|---|---|
| `BUG-057` | Aberto | Retirado de `086`: aguarda **decisão A3 do João** (Processo `007`: aposentar `ProbeGrid` vs investigar `{4,0,-5}`) |
| `BUG-059` | Reconferir | Citado em `076` (preset sem Diligent), mas **fora** de `089` e sem execução/plano ativo |
| `BUG-061` | Reconferir | `076` aponta guarda ativa (`TOOL-W175`), mas **fora** da tabela de fechamento de `089` |
| `BUG-063` | Reconferir | Gizmos/sobreposições deslocados com câmera movendo — sem plano nem entrada em `089` |
| `BUG-069` | Reconferir | Partículas na frente de paredes — sem plano nem entrada em `089` |
| `SUS-001` | Suspeita | Busca por nome refazendo Hierarchy/Inspector — sem investigação/plano |
| `SUS-002` | Suspeita | Esperas de 10–41 ms ao abrir Game / modo diferido — sem investigação/plano |
| `SUS-005` | Suspeita | RAM/picos Vulkan (coberta em parte por `BUG-385`/`386` em `088`, mas sem fechamento próprio) |
| `SUS-009` | Suspeita | Cor A da luz / alfa do céu sólido em Settings — sem investigação/plano |
| `SUS-010` | Suspeita | Ponteiros antigos em Narrative / mods / mundo — sem investigação/plano |
| `SUS-012` | Suspeita | Texto de Canvas sobreposto a painel de outro Canvas no Vulkan — sem investigação/plano |
