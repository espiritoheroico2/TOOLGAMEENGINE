# Caça a Bugs — Lote B (27/12/2026)

> **Auditor:** Seeker-2 · **Modo:** somente leitura de código (zero C++/HLSL editado, `BUGCOUT.md` intacto, zero build).
> **Alvos:** Shader Graph / Shader Bake, Sprite Editor, Undo/Redo & Persistência.
> **Regra:** Apenas defeitos reais com **arquivo, linha exata, mecanismo de falha e severidade**.

---

## Resumo

| ID | Severidade | Área | Arquivo:Linha | Resumo |
|---|---|---|---|---|
| **CB-B01** | **P1** | Shader Graph | `apps/editor/shader_graph.hpp:619` | `std::clamp(a.v[c], n.param[0], n.param[1])` sem garantir `min <= max` (UB / assert em Debug). |
| **CB-B02** | **P1** | Shader Graph (HLSL/GLSL) | `apps/editor/shader_graph.hpp:897, 933` | `normalize(...)` gerado sem guarda contra vetor zero → `NaN` propagado no pixel/bloom. |
| **CB-B03** | **P1** | Sprite Editor | `apps/editor/editor_view_sprite.cpp:545-549` | Divisão por `px->w` / `px->h` sem checar `== 0` ao clicar em região do modo Alfa (`Inf`/`NaN` em `uvRect`). |
| **CB-B04** | **P1** | Sprite Editor | `apps/editor/editor_view_sprite.cpp:540` | `std::clamp(sp->sliceIndex, 0, sp->sliceCols * sp->sliceRows - 1)` é UB se `sliceCols <= 0` ou `sliceRows <= 0` (ex.: `changed` vindo de `pivotPreset` em L525). |
| **CB-B05** | **P1** | Undo/Redo & Persistência | `apps/editor/editor_scene_file.cpp:92-97` | `restoreState()` (Undo/Redo/Stop) não limpa `isolatedRoot` nem `boundsCache_` / `emReset()`, diferente de `openScene()` (L31, L59). |
| **CB-B06** | **P2** | Shader Bake | `apps/editor/shader_bake.hpp:172-189` | `BakeCache::get` só limpa `e.failed` quando `mt != e.mtime`; falha transitória no mesmo segundo trava o material como `nullptr`. |
| **CB-B07** | **P2** | Shader Graph | `apps/editor/shader_graph.hpp:644` | `Op::NormalMap` degenerado (`len <= 1e-8f`) retorna `(0, 0, 0)` em vez da normal da superfície `cx.tbn[2]`, gravando `(128, 128, 128)` no bake. |

---

## Detalhamento com Provas

### `CB-B01` [P1] — `std::clamp` com `min > max` em `Op::Clamp`
- **Local:** `apps/editor/shader_graph.hpp:619`
- **Código:** `case Op::Clamp: { const Val a = inV(n, 0, vt); for (std::size_t c = 0; c < 4; ++c) o.v[c] = std::clamp(a.v[c], n.param[0], n.param[1]); break; }`
- **Falha:** se o usuário definir `min > max` (ex.: `param[0] = 1.f, param[1] = 0.f`), viola a pré-condição de `std::clamp` (UB em Release e `_STL_ASSERT` / abort em Debug MSVC).
- **Correção sugerida:** `const float lo = std::min(n.param[0], n.param[1]), hi = std::max(n.param[0], n.param[1]);`.

### `CB-B02` [P1] — `normalize()` sem guarda no codegen HLSL/GLSL
- **Local:** `apps/editor/shader_graph.hpp:897` e `:933`
- **Código:**
  - L897: `e = hlsl ? "normalize(mul(" + t + ", tbn))" : "normalize(tbn * " + t + ")";`
  - L933: `body += "  normal = normalize(" + inE(on, kOutNormal, Ty::V3) + ");\n";`
- **Falha:** vetor nulo (`(0,0,0)`) gera `0/0 = NaN` na GPU, contaminando iluminação e bloom (o avaliador CPU nas linhas 644 e 701 já protege com `len > 1e-8f`).
- **Correção sugerida:** helper `sgSafeNormalize(v)` no código gerado que devolve `float3(0, 0, 1)` quando `dot(v, v) <= 1e-12`.

### `CB-B03` [P1] — Divisão por `px->w` / `px->h` sem checar zero no clique de região Alfa
- **Local:** `apps/editor/editor_view_sprite.cpp:545-549`
- **Código:**
  ```cpp
  const float fw = static_cast<float>(px->w), fh = static_cast<float>(px->h);
  sp->useUvRect = true;
  sp->uvRect[0] = reg.x / fw; sp->uvRect[1] = reg.y / fh;
  sp->uvRect[2] = (reg.x + reg.w) / fw; sp->uvRect[3] = (reg.y + reg.h) / fh;
  ```
- **Falha:** diferente de `frameRegionOf` (L26: `if (!sp.useUvRect || t.w == 0 || t.h == 0) return -1;`), não há guarda para `px->w == 0 || px->h == 0`, podendo gravar `Inf`/`NaN` em `uvRect`.
- **Correção sugerida:** adicionar `if (px->w == 0 || px->h == 0) return;` antes das divisões.

### `CB-B04` [P1] — `std::clamp` com limite superior negativo se `sliceCols`/`sliceRows <= 0`
- **Local:** `apps/editor/editor_view_sprite.cpp:540`
- **Código:** `if (changed) sp->sliceIndex = std::clamp(sp->sliceIndex, 0, sp->sliceCols * sp->sliceRows - 1);`
- **Falha:** quando `changed` é ativado por `pivotPreset` (L525) sem passar pelo clamp `[1, 64]` (L534), uma cena/JSON com `sliceCols == 0` ou `sliceRows == 0` passa `hi = -1 < lo = 0` para `std::clamp` (UB / assert em Debug).
- **Correção sugerida:** `const int maxIdx = std::max(0, std::max(1, sp->sliceCols) * std::max(1, sp->sliceRows) - 1);`.

### `CB-B05` [P1] — `restoreState()` não invalida `isolatedRoot` nem `boundsCache_`
- **Local:** `apps/editor/editor_scene_file.cpp:92-97` (contraste com `openScene()` nas linhas `31` e `59`)
- **Falha:** após Undo/Redo/Stop, `clearScene(scene, true)` + `loadAllEntities` recriam entidades com novas gerações, mas `restoreState()` não zera `isolatedRoot`, não limpa `boundsCache_` e não chama `emReset()`.
- **Correção sugerida:** limpar `boundsCache_.clear()`, resetar `isolatedRoot` se `!scene.world().alive(isolatedRoot)` (ou zerar) e notificar `emReset()`.

### `CB-B06` [P2] — `e.failed` preso no `BakeCache` em falha transitória no mesmo segundo
- **Local:** `apps/editor/shader_bake.hpp:172-189`
- **Falha:** se o `.shadernodes.json` for salvo corrompido/incompleto e regravado válido dentro do mesmo segundo (granularidade `mtime` de 1 s), `mt != e.mtime` continua `false` e `e.failed` permanece `true`, retornando `nullptr` indefinidamente até nova mudança de `mtime` ou `invalidate()` explícito.
- **Correção sugerida:** incluir `file_size` na assinatura de cache junto de `mtime` (ou re-tentar `failed` com backoff curto).

### `CB-B07` [P2] — Normal nula `(0,0,0)` em `Op::NormalMap` degenerado
- **Local:** `apps/editor/shader_graph.hpp:644`
- **Código:** `const float inv = len > 1e-8f ? 1.f / len : 0.f; o = mkVal(Ty::V3, w[0] * inv, w[1] * inv, w[2] * inv);`
- **Falha:** quando a amostra de normal tem comprimento ~0 (ex.: textura zerada ou `strength = 0` com `z = 0`), retorna `(0, 0, 0)` em vez da normal da superfície (`cx.tbn[2]`), fazendo `bakeGraph` gravar `(128, 128, 128)` no normal map.
- **Correção sugerida:** `if (len > 1e-8f) o = mkVal(Ty::V3, w[0]/len, w[1]/len, w[2]/len); else o = mkVal(Ty::V3, cx.tbn[2][0], cx.tbn[2][1], cx.tbn[2][2]);`.

---

## Não verificado
- Nenhum código foi editado nem compilado (modo auditoria read-only).
