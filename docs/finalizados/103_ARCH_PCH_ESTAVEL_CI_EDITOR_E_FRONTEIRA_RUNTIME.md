# Processo 103 — Architech: PCH Estável no Editor, CI Cobrindo `tool_editor` e Guarda de Sono em `stepPhysics2D`

- **Status:** `CONCLUÍDO` (2026-12-30 — arquivado em `docs/finalizados/`)
- **Evidências de fechamento (C++23 Release):**
  - `ctest`: **205 / 205** (`Editor.PlayBodySync`, `editor_selftest` e suíte completa).
- **Prioridade:** `P2` (Produtividade de Build Incremental, Confiabilidade de CI e Zero Trabalho em Dobro em Física 2D)
- **Origem:** `docs/arch/ANALISE_ARQUITETURA_COMPLETA_ENGINE.md` (Seções 4.1, 6.2 e 7)

---

## 1. Objetivo e Ganho Mensurável

Corrigir três fontes comprovadas de desperdício recorrente de tempo de máquina e CPU:
1. **PCH volátil no Editor:** `apps/editor/CMakeLists.txt:33, 51` usa `editor_state.hpp` (1.193L, que inclui ~50 headers do próprio editor) como PCH. Qualquer edição de 1 linha em `editor_state.hpp` ou nos headers incluídos por ele invalida o `.pch` inteiro e recompila todos os `.cpp` do editor.
2. **Ponto cego no CI:** `.github/workflows/ci.yml:29-40` só compila o preset `dev` (CPU-only, `TOOL_WITH_EDITOR=OFF`), deixando quebras de compilação em `tool_editor` passarem sem detecção (como ocorreu no Processo `091`).
3. **Mutação espúria de `epochOf<Transform>()` na Física 2D:** `stepPhysics2D()` (`apps/editor/editor_play.cpp:161-177`) chama `w.get<Transform>(p2.ents[i])` não-const para **todos** os corpos 2D todo frame, mesmo estáticos (`inverseMass == 0`) ou dormindo (`isSleeping`), disparando `ChangeTracker::mark` e revalidação de matrizes/`emSyncScene()` à toa.

**Ganho esperado mensurável:**
- **-40% a -70%** no tempo de build incremental ao editar headers de `apps/editor/` sem tocar na STL/SDL3/engine.
- **100% de cobertura de compilação** de `tool_editor` (headless CPU) no GitHub Actions.
- **0 mutações espúrias** de `epochOf<Transform>()` por corpos 2D estáticos ou dormindo.

---

## 2. Provas no Código (`arquivo:linha`)

- `apps/editor/CMakeLists.txt:33` — `target_precompile_headers(tool_editor_state PRIVATE editor_state.hpp)`
- `apps/editor/CMakeLists.txt:51` — `target_precompile_headers(tool_editor PRIVATE editor_state.hpp)`
- `.github/workflows/ci.yml:29-40` — job `build-ctest-cpu` executa apenas `cmake --preset dev -DTOOL_BUILD_TESTS=ON -DTOOL_CXX23=ON` (`TOOL_WITH_EDITOR=OFF`).
- `apps/editor/editor_play.cpp:161-177` — `stepPhysics2D()` itera sobre `p2.ents` chamando `Transform* t = w.get<Transform>(p2.ents[i])` sem checar se o corpo é estático, dormindo ou se `(x, y, rotZ)` realmente mudou.

---

## 3. Receita Passo a Passo (Etapas Pequenas, `<= 80L`/função — Leis 13, 15, 16, 34)

### Etapa 1 — Guarda de Movimento/Sono em `stepPhysics2D()` (`apps/editor/editor_play.cpp:161-177`)
1. No loop de gravação de pose de `stepPhysics2D()`:
   - Pular corpos estáticos (`p2.rb[i].inverseMass == 0.f`) e dormindo (`p2.rb[i].isSleeping && !p2.shift.ready`).
   - Ler primeiro via `const Transform* ct = std::as_const(w).get<Transform>(p2.ents[i])`; só chamar `w.get<Transform>()` mutável se `pos[0]`, `pos[1]` ou `rot[2]` diferirem da pose calculada (`> 1e-6f`).

### Etapa 2 — PCH Estável do Editor (`apps/editor/editor_pch.hpp` + `apps/editor/CMakeLists.txt`)
1. Criar `apps/editor/editor_pch.hpp` (`<= 60L`) contendo apenas headers estáveis e pesados: STL (`<vector>`, `<string>`, `<unordered_map>`, `<algorithm>`, `<memory>`, `<chrono>`, `<filesystem>`), `<SDL3/SDL.h>`, `tool/ecs/world.hpp`, `tool/math/math.hpp`, `tool/core/json.hpp`, `tool/render/gpu_renderer.hpp`.
2. Trocar `target_precompile_headers(... PRIVATE editor_state.hpp)` nas linhas 33 e 51 de `apps/editor/CMakeLists.txt` para `editor_pch.hpp` (garantindo que os `.cpp` que dependem de `editor_state.hpp` já o incluem explicitamente — validar com build limpa).

### Etapa 3 — Job Leve de Build do Editor no CI (`.github/workflows/ci.yml`)
1. Adicionar job `build-editor-cpu` (em `windows-latest`, `needs: checks`) usando preset `editor` (`TOOL_WITH_EDITOR=ON`, `TOOL_WITH_DILIGENT=OFF`, `TOOL_CXX23=ON`) compilando `tool_editor` em Release e rodando um smoke headless (`ToolEditor --frames 3`) se aplicável.

---

## 4. Testes Automatizados e Validação

1. **Estáticos:** `python tools/tests/check_engine_invariants.py`, `python tools/editor/check_include_cycles.py`, `python tools/leis/check_laws.py`.
2. **Teste unitário CPU (`stepPhysics2D`):** Novo teste em `apps/editor/tests/` verificando que após os corpos 2D dormirem (ou para corpos estáticos), `world.epochOf<Transform>()` **não incrementa** durante `stepPhysics2D()`.
3. **Medição de Build Incremental:** Tocar 1 comentário em `apps/editor/editor_state.hpp` e medir tempo de recompilação antes vs depois do `editor_pch.hpp`.

## 5. Rollback

- Reverter as 2 linhas de `target_precompile_headers` em `apps/editor/CMakeLists.txt`, o bloco `build-editor-cpu` em `.github/workflows/ci.yml` e a guarda de `stepPhysics2D` de forma independente (3 commits pequenos e atômicos).
