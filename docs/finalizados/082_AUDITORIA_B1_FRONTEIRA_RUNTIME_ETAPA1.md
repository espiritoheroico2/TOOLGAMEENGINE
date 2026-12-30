# Processo 082 — Fronteira Runtime `apps/editor/` → `engine/` — Etapa 1 (`B1` / Base `PN-14`)

> **Data:** 28/12/2026 · **Autor:** Seeker-2 · **Status:** **EXECUTADO E ENTREGUE (Juiz)** — aguarda build/ctest (`7/7` verificadores estáticos verdes).
> **Objetivo:** Iniciar a migração do runtime hoje preso em `apps/editor/` para `engine/` **sem quebra**, começando pelos módulos folha sem dependência de UI/SDL, abrindo caminho para o runtime standalone sem Editor (`PN-14`).

---

## 1. Mapa Real de Acoplamento (lido no HEAD em 28/12/2026)

| Arquivo atual (`apps/editor/`) | Dependências diretas | Onda |
|---|---|---|
| **`fluid_mechanics.hpp`** | **100% STL puro** (`<algorithm>`, `<cmath>`, `<cstddef>`, `<cstdint>`, `<unordered_map>`, `<vector>`) | **Etapa 1 (agora)** |
| **`input_map.hpp`** | `tool/input/input.hpp` + `project.hpp` (apenas para JSON de leitura/escrita) | **Etapa 1 (agora)** |
| `shader_bake.hpp` | `shader_graph.hpp`, `tool/core/parallel.hpp`, `tool/render/texture.hpp` | Etapa 2 |
| `play_runtime.hpp` | `components.hpp`, `physics_links.hpp`, `tool/core/parallel.hpp`, `tool/ecs/world.hpp`, `tool/physics/newtoon*.hpp` | Etapa 2 |
| `components.hpp` | Central de componentes de cena | Etapa 3 |
| `em_sync.cpp`, `physics_links.cpp`, `physics_ragdoll.cpp`, `physics_vehicle.cpp`, `fx_particles.cpp` | Dependem de `editor_state.hpp` / `components.hpp` | Etapa 3 |

---

## 2. Etapa 1 Cirúrgica (zero quebra, zero dependência reversa)

### 2.1 `fluid_mechanics.hpp` → `engine/particles/include/tool/particles/fluid_mechanics.hpp`
1. Mover a implementação pura para `engine/particles/include/tool/particles/fluid_mechanics.hpp` sob `namespace tool::fluid` (com alias `namespace editor::fluid = tool::fluid;` no forwarding header).
2. Manter `apps/editor/fluid_mechanics.hpp` como **header forwarding de 4 linhas**:
   ```cpp
   #pragma once
   #include "tool/particles/fluid_mechanics.hpp"
   namespace editor::fluid_mechanics = tool::fluid_mechanics; // preserva 100% dos callers
   ```
   *(Ajustar exatamente ao namespace real declarado em `apps/editor/fluid_mechanics.hpp` ao executar.)*
3. Prova de reutilização fora do editor: incluir `tool/particles/fluid_mechanics.hpp` em um check leve de `apps/sandbox/` ou `tests/test_particles.cpp` (sem puxar nada de `apps/editor/`).

### 2.2 `input_map.hpp` → `engine/input/include/tool/input/input_map.hpp`
1. Separar as structs/funções puras (`ActionBinding`, mapeamento tecla/controle/toque → `InputSystem`, sem depender de `project.hpp`) para `engine/input/include/tool/input/input_map.hpp`.
2. Manter em `apps/editor/input_map.hpp` o `#include "tool/input/input_map.hpp"` + apenas a cola de serialização/disco que usa `project.hpp` (garantindo que `engine/input/` continue livre de JSON/editor).
3. Prova de uso fora do editor: teste unitário CPU-only em `tests/test_input.cpp` exercitando `InputMap` sem SDL e sem `apps/editor/`.

### 2.3 Invariante automática em `tools/tests/check_engine_invariants.py`
Adicionar regra **#8**: nenhum arquivo em `engine/` ou `apps/sandbox/` pode conter `#include` apontando para `apps/editor/` (reforço contínuo das Leis 15 e 16).

---

## 3. Verificadores e Critérios de Aceite
- `python tools/leis/check_laws.py` (`13: 2`, `15: 0`, `pioras: 0`).
- `python tools/editor/check_include_cycles.py` (`0 ciclos`).
- `python tools/tests/check_engine_invariants.py` (`8/8 OK`).
- Funções novas/alteradas `<= 80L` (Lei 34).
- **Rollback:** reverter os 2 forwarding headers e apagar os 2 arquivos movidos em `engine/` (1 único commit/revert).
