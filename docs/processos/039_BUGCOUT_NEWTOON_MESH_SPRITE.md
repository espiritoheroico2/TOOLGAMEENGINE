# Processo 039 — BUGCOUT: Newtoon (`BUG-279`), Mesh Editor (`BUG-329`) e Sprite Editor (`BUG-330`)

## 1. Pedido original do João / Coordenador
Atacar 3 bugs abertos em `docs/referencia/BUGCOUT.md`:
1. **`BUG-279` (Física):** um colisor com medida inválida (`NaN`, `Inf` ou negativa) faz o corpo atravessar o chão sem nenhum aviso. Sanitizar/validar na Newtoon e reportar via `simError_`/`LastError()` sem custo perceptível no caminho quente, com teste de regressão em `tests/test_newtoon_contract.cpp` provando que o corpo com `NaN` não atravessa o chão e gera aviso.
2. **`BUG-329` (Mesh Editor):** exportar OBJ ou glTF grava sempre no mesmo arquivo sobrescrevendo sem avisar. Garantir nome livre único (`_2`, `_3`, ...) em `editor::meshExport(...)`, informar o caminho salvo em `ed.statusLine` e adicionar teste de regressão.
3. **`BUG-330` (Sprite Editor):** sem um objeto Sprite selecionado, mudar Cols, Rows ou clicar nos 9 pivôs não faz nada e não avisa. Emitir aviso claro em `ed.statusLine` quando o usuário acionar Cols/Rows/pivôs sem Sprite selecionado e adicionar teste de regressão.

## 2. Réu (arquivos no escopo)
- `third_party/Newtoon/include/tool/physics/newtoon_types.hpp` (486L)
- `third_party/Newtoon/include/tool/physics/newtoon_world.hpp` (735L)
- `third_party/Newtoon/include/tool/physics/newtoon_world_prepare.hpp` (325L)
- `third_party/Newtoon/include/tool/physics/newtoon_world_step.hpp` (688L)
- `tests/test_newtoon_contract.cpp` (415L)
- `apps/editor/mesh_edit_session.hpp` (491L)
- `apps/editor/selftest_mesh.hpp` (216L)
- `apps/editor/editor_view_sprite.cpp` (572L)
- `apps/editor/selftest_sprite_document.hpp` (108L)

**Proibição explícita de escopo:** não tocar nos arquivos dos Processos `040` (`view_overlays.hpp`, `canvas_ui.hpp`, `scene_logic.cpp`, `editor_state.hpp`) nem `041` (`scenes_spriteui.*`, `assets_spriteui.*`, `assets_tips.hpp`, `assets/lang/*`).

## 3. Provas reproduzíveis (leitura direta do código)
- **`BUG-279`:**
  - `newtoon_world_prepare.hpp:83,96-97,108`: `MakeShape` usa `std::max(c.radius, 1e-4f)`, `std::max(CylHalfHeight(c), 1e-4f)` e `std::max(c.extents.x, 1e-4f)`. Em C++, `std::max(NaN, 1e-4f)` retorna `NaN` e `std::max(+Inf, 1e-4f)` retorna `+Inf`, contaminando `outBox` na BVH e fazendo o corpo atravessar o chão. `c.offset` e `c.hullScale` também não são sanitizados contra `NaN`/`Inf`.
  - `newtoon_types.hpp:385`: `HasFiniteSize` verifica apenas finitude, não detectando medidas negativas (`extents < 0`, `radius < 0`). Note-se que `Collider::halfHeight = -1.f` (`newtoon_types.hpp:281`) é sentinela padrão para "usar `extents.y`", não erro.
  - `newtoon_world_prepare.hpp:194,226-251`: `badColliders_` só é calculado em `RebuildAllBodies`; em `RefreshBody` (quando o colisor muda depois do primeiro passo sem mudar `n`), `badColliders_` nunca é atualizado.
  - `tests/test_newtoon_contract.cpp`: não há teste provando que um corpo com colisor `NaN` não atravessa o chão.
- **`BUG-329`:**
  - `apps/editor/mesh_edit_session.hpp:21-30`: `editor::meshExport` já implementa o sufixo `_2`, `_3`, ... via `std::filesystem::exists(ed.project.resolve(rel), ec)` e informa `ed.statusLine = "Mesh Editor: exported: " + rel;`.
  - `apps/editor/editor_view_mesh.cpp:460-469`: `kActExportObj` e `kActExportGltf` delegam diretamente para `editor::meshExport`.
  - **Lacuna:** não existe teste de regressão em `selftest_mesh.hpp` nem em `selftest_play.cpp` cobrindo `meshExport` (sucesso, não-sobrescrita `_2` para OBJ/glTF e `ed.statusLine`).
- **`BUG-330`:**
  - `apps/editor/editor_view_sprite.cpp:502`: `if (!sp) return;` retorna silenciosamente antes de `r.pivotPreset` (linhas 504-510) e `A::ColsMinus`/`ColsPlus`/`RowsMinus`/`RowsPlus` (linhas 512-520), sem atualizar `ed.statusLine`.
  - `apps/editor/selftest_sprite_document.hpp`: não há teste verificando o aviso em `ed.statusLine` quando `ed.selected` está vazio e o usuário aciona Cols, Rows ou os 9 pivôs.

## 4. Leis aplicáveis
- **Lei 13:** nenhum arquivo fonte > 1.200 linhas (todos os réus estão entre 108L e 735L).
- **Lei 34:** funções <= 80 linhas. Atenção especial a `applySpriteSheetRequests` (`editor_view_sprite.cpp:446`, 107L), `runMeshEditorChecks` (`selftest_mesh.hpp:19`, 196L) e `runSpriteDocumentChecks` (`selftest_sprite_document.hpp:14`, 93L): extrair helpers dedicados para não aumentar funções acima do limite.
- **Lei 47:** todo bug corrigido deve gerar um teste de regressão.
- **Lei 129 / robustez numérica:** entradas inválidas (`NaN`, `Inf`, negativas) não podem corromper a simulação nem falhar em silêncio.

## 5. Plano da correção
1. **`BUG-279`:**
   - Em `newtoon_types.hpp`: manter `HasFiniteSize` (usado por `test_newtoon_toggle.cpp`) e adicionar `HasValidSize(const Collider& c)` verificando `HasFiniteSize(c) && c.extents.x >= 0.f && c.extents.y >= 0.f && c.extents.z >= 0.f && c.radius >= 0.f`.
   - Em `newtoon_world.hpp`: adicionar `kBodyBadCol = 1u << 5` em `BodyStateFlags` e `std::atomic<int> badColDelta{0}` em `MobilityFlags`.
   - Em `newtoon_world_prepare.hpp`: extrair `ClampShapeDim(float)` e `FiniteOrZero(const Vec3&)` para sanitizar `extents`, `radius`, `CylHalfHeight`, `offset` e `hullScale` em `MakeShape` (mantendo `MakeShape` <= 80L). Marcar `kBodyBadCol` em `ComputeBodyFlags`, contar em `RebuildAllBodies` e atualizar incrementalmente via `badColDelta` em `RefreshBody`/`RefreshBodies` (custo zero no caminho quente quando nenhum hash muda).
   - Em `newtoon_world_step.hpp`: ajustar mensagem de `badColliders_ > 0` para indicar medida inválida (`NaN`, infinito ou negativa) com medida mínima aplicada.
   - Em `tests/test_newtoon_contract.cpp`: adicionar `TEST(contract_invalid_collider_does_not_tunnel_and_reports_error)`.
2. **`BUG-329`:**
   - Manter `editor::meshExport` em `apps/editor/mesh_edit_session.hpp` (já gera `_2`, `_3` e preenche `ed.statusLine`).
   - Em `apps/editor/selftest_mesh.hpp`: criar helper `runMeshExportChecks(Editor& ed, Check&& check)` (<= 80L) chamado por `runMeshEditorChecks`, testando 1ª e 2ª exportação OBJ e glTF, preservação do 1º arquivo, criação de `_2` e conteúdo de `ed.statusLine`.
3. **`BUG-330`:**
   - Em `apps/editor/editor_view_sprite.cpp`: criar helper `warnSpriteNoSelection(Editor& ed, const editor::sprite_editor_panel::Requests& r)` (<= 25L) e chamá-lo antes de `if (!sp) return;` em `applySpriteSheetRequests`.
   - Em `apps/editor/selftest_sprite_document.hpp`: criar helper `runSpriteNoSelectionChecks(Editor& ed, Check&& check)` (<= 80L) chamado por `runSpriteDocumentChecks`, testando `ColsPlus`, `RowsMinus` e `pivotPreset = 4` sem Sprite selecionado.

## 6. Critérios de aceite
- `python tools/leis/check_laws.py` sem pioras (`pioras: 0`).
- `python tools/leis/function_lines.py` sem novas violações acima de 80 linhas nas funções adicionadas/editadas.
- Todos os arquivos dentro de `<= 1.200` linhas.
- 3 testes de regressão escritos e completos (compilação e execução pendentes de build pelo Coordenador).

## 7. Quem pode editar o quê / O que não foi verificado / Como reverter
- **Quem edita:** Juiz-1 (após sentença `APROVADO`), exclusivamente nos arquivos listados na seção 2.
- **Não verificado:** compilação C++ e execução de `ctest`/`ToolEditor` (regra absoluta: sem builds automáticas).
- **Como reverter:** `git checkout -- third_party/Newtoon/include/tool/physics/newtoon_types.hpp third_party/Newtoon/include/tool/physics/newtoon_world.hpp third_party/Newtoon/include/tool/physics/newtoon_world_prepare.hpp third_party/Newtoon/include/tool/physics/newtoon_world_step.hpp tests/test_newtoon_contract.cpp apps/editor/selftest_mesh.hpp apps/editor/editor_view_sprite.cpp apps/editor/selftest_sprite_document.hpp`.

---

## 8. Julgamento (Juiz-1, Nível 3)
- **SENTENÇA: APROVADO**
- **LEIS:**
  - Lei 13 — cumprida — todos os arquivos do réu têm entre 108L e 735L (`<= 1.200L`).
  - Lei 34 — cumprida — plano extrai `ClampShapeDim`, `FiniteOrZero`, `warnSpriteNoSelection`, `runMeshExportChecks` e `runSpriteNoSelectionChecks` (todos `<= 80L`).
  - Lei 47 — cumprida — cada um dos 3 bugs recebe teste de regressão dedicado.
  - Lei 129 — cumprida — entradas inválidas (`NaN`/`Inf`/negativas) na física e ações sem seleção no Sprite Editor deixam de falhar em silêncio ou corromper a simulação.
- **LACUNAS:** nenhuma nos autos.
- **NÃO VERIFICADO:** compilação e execução dos binários de teste (aguarda build do Coordenador).
