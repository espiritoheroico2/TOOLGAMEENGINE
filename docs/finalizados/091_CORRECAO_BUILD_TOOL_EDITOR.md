# Processo 091 - Correcao do build de tool_editor (2 erros)

Pedido do Coordenador (28/12/2026), plano do Juiz. Sem build neste ciclo: tudo abaixo e por leitura. Veredito do Juiz: **APROVADO** para executar.

**Quem edita:** `apps/editor/viewport_tools.hpp`, `apps/editor/view_overlays.hpp`, `third_party/SpriteUi/include/SpriteUi/Animation/AnimRegistry.hpp`, `third_party/SpriteUi/tests/test_anim_registry.cpp`. Nada mais.

## (a) `viewport_tools.hpp:189`, `pickObject`
Defeito: usa `vc.dimX/dimY/dimZ/voxelSize`, que nao existem. `VoxelChunk` (`components.hpp:379-390`) tem `cell` e `kChunkSize = 16`; a malha comeca em local (0,0,0) (`editor_render_scene.cpp:178-182`: lado `vc.cell * kChunkSize`).
Receita (1 linha, `:189`):
`const float side = vc.cell * static_cast<float>(kChunkSize); const tool::Vec3 hi{side, side, side};`
`kChunkSize` esta em `namespace editor` (mesmo do arquivo). `lo` fica `{0,0,0}`. Leis 3/20 (reuso da constante), 34 ok.
Prova: tool_editor compila. Teste: selecionar um `VoxelChunk` com `cell=2`: raio no centro (16,16,16) acerta, raio em (40,16,16) erra (cabe no `test` de pick existente se houver; senao, teste puro novo de `rayBox` com a caixa `[0,32]^3`).

## (b) `AnimRegistry.hpp:12`, enum `Easing` duplicado
Defeito: `AnimRegistry.hpp:12-16` redefine `ToolEngine::SpriteUi::Animation::Easing` (`Linear, EaseInOut, EaseOutBack`), ja definido em `ToonMotion.hpp:14-22` (`Linear, EaseOutQuad, EaseInOutCubic, SmoothStep, EaseInQuad, EaseOutCubic, EaseOutBack`). Quem inclui os dois quebra (ODR); `view_overlays.hpp:24` e `ui_anim.hpp:22` incluem esses cabecalhos.
Receita:
1. `AnimRegistry.hpp`: `#include "SpriteUi/Animation/ToonMotion.hpp"`; apagar o `enum class Easing` (`:12-16`).
2. `applyEasing` (`:31-46`): trocar o corpo por `return EvaluateEasing(easing, clampUnit(t));` (`ToonMotion.cpp:10`, ja clampa e cobre `Linear/EaseInOutCubic/EaseOutBack`). Manter `clampUnit` (NaN -> 0: o teste exige `clampedNan.opacity == 0`; conferir que `EvaluateEasing` recebe valor finito).
3. `view_overlays.hpp:386`: `Easing::EaseInOut` -> `Easing::EaseInOutCubic` (mudanca visual leve, so no preview do editor; registrar).
4. `test_anim_registry.cpp:34`: `Easing::EaseInOut` -> `Easing::EaseInOutCubic`.
5. CMake: o alvo do teste `test_anim_registry` precisa linkar a lib com `ToonMotion.cpp` (usa `EvaluateEasing`, nao inline). Conferir o `CMakeLists.txt` de `third_party/SpriteUi`: se `test_anim_registry` nao linka a lib, ligar (unica mudanca de CMake permitida; liberar ao Juiz-executor).
Aceite: `SpriteUI.AnimRegistry` e `tool_editor` compilam; `Fade` t=0 -> 0, t=1 -> 1 (teste existente); `python tools/leis/check_laws.py` = 0.
Nao verificado: build, link do teste, resultado de `EvaluateEasing(NaN)` se alguem chamar sem `clampUnit`.
Reverter: restaurar os 4 arquivos por `git diff` inverso (sem git de escrita pelo Juiz).
