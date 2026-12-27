# Caça Ativa a Bugs Reais — Narrative, Particles e Pack/Export

- **Data:** 27/12/2026
- **Agente:** Seeker-1 (modo 100% read-only em código; `BUGCOUT.md` intocado; sem build)
- **Critério:** apenas bugs reais provados com `arquivo:linha`, mecanismo de falha e severidade (`P0`/`P1`/`P2`).

---

## Resumo Quantitativo
| Subsistema | Bugs encontrados | P0 | P1 | P2 |
|---|---:|---:|---:|---:|
| Narrative (`apps/editor/narrative_codegen.hpp`) | 3 | 0 | 2 | 1 |
| Particles (`particles/pool.hpp`, `particles_ecs/gpu_backend.cpp`, `json_io.hpp`) | 4 | 0 | 3 | 1 |
| Pack / Export (`apps/editor/export.hpp`) | 3 | 0 | 1 | 2 |
| **Total** | **10** | **0** | **6** | **4** |

*(Nota: `engine/pack/include/tool/pack/pack.hpp` foi integralmente lido — validação `isSafePackPath`, limites de offset/tamanho e verificação SHA-256 estão bem implementados; nenhum bug real encontrado nele.)*

---

## 1. Narrative (`apps/editor/narrative_codegen.hpp`)

### `CB-NAR-01` [P1] — Injeção de C++ / quebra de compilação via `type` e `id` não escapados
- **Local:** `apps/editor/narrative_codegen.hpp:254-255` e `269`
- **Mecanismo:**
  - L269: `lines.push_back(indent + "// [node: " + id + " | type: " + t + "]");` — se `id` ou `t` contiver `\n` / `\r`, escapa do comentário `//` e injeta código C++ arbitrário no `.tool.cpp` gerado.
  - L254-255: `emit("if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, \"*\", \"Narrative:" + t + ":" + escapeCppString(arg) + "\");");` — `arg` é escapado, mas `t` é interpolado cru dentro da literal de string C++ (e do log L255). Um `.narrative.json` com `type` contendo `"` ou `\n` quebra o build ou injeta código.
- **Correção sugerida:** aplicar `escapeCppString` (e remover `\r`/`\n` em comentários) para `id`, `t` e `graphName`.

### `CB-NAR-02` [P1] — Colisão de identificadores de variáveis em `NarrativeState`
- **Local:** `apps/editor/narrative_codegen.hpp:318`
- **Mecanismo:** `for (const auto& [name, val] : idx.vars) lines.push_back("  float v_" + sanitizeIdent(name, "var") + " = " + fmtFloat(val) + ";");` — duas variáveis com nomes distintos que colidem após sanitização (ex.: `"hp!"` e `"hp?"` → ambas viram `v_hp`) geram membros duplicados na `struct NarrativeState`, impedindo compilação do script.
- **Correção sugerida:** desambiguar colisões pós-sanitização com sufixo numérico estável e avisar em `res.warnings`.

### `CB-NAR-03` [P2] — `graphName` sem sanitização de quebra de linha no comentário de cabeçalho
- **Local:** `apps/editor/narrative_codegen.hpp:310`
- **Mecanismo:** `// Gerado automaticamente pelo Narrative Code — Grafo: " + graphName` aceita `\n` / `\r`, podendo quebrar o comentário e a compilação se o nome do grafo tiver quebra de linha.
- **Correção sugerida:** remover `\r` e `\n` (ou sanitizar) antes de emitir o comentário.

---

## 2. Particles (`engine/particles/`, `engine/particles_ecs/`)

### `CB-PAR-01` [P1] — Partículas com `age` ou `life` = `NaN` nunca morrem (leak permanente de slots)
- **Local:** `engine/particles/include/tool/particles/pool.hpp:49,53` e `engine/particles_ecs/gpu/src/gpu_backend.cpp:94-99`
- **Mecanismo:** em IEEE 754, **`NaN >= x` e `x >= NaN` retornam `false`**.
  - Na CPU (`pool.hpp:49,53`): `dead += (age[i] >= life[i]) ? 1u : 0u;` e `if (age[i] >= life[i]) removeAt(i);` deixam partículas `NaN` vivas para sempre.
  - Na GPU (`gpu_backend.cpp:94,99`): o comentário diz erroneamente `"o NaN cai no mesmo lado"`, mas `Keep[i] = (age >= life) ? 0u : 1u;` **retém** partículas `NaN` (`Keep[i] = 1u`).
- **Correção sugerida:** testar `!(age < life)` na CPU e `Keep[i] = (age < life) ? 1u : 0u;` na GPU (onde `NaN < x` é `false` e a partícula é corretamente morta).

### `CB-PAR-02` [P1] — `GpuBackend::spawn` pode enviar `count` maior que o efetivamente gerado
- **Local:** `engine/particles_ecs/gpu/src/gpu_backend.cpp:353-356`
- **Mecanismo:**
  ```cpp
  const u32 first = e.pool.alive();
  cpuBackend().spawn(e, count);
  upload(s, e, first, count);
  ```
  Quando o pool enche durante `cpuBackend().spawn(e, count)`, a quantidade efetivamente alocada é `e.pool.alive() - first < count`. Passar `count` cego para `upload()` lê/copia além de `alive()` (e pode estourar o bloco do atributo `s.cap` no buffer GPU `s.set[s.cur]` via `updateBufferRange`).
- **Correção sugerida:** calcular `const u32 spawned = e.pool.alive() - first;` e chamar `upload(s, e, first, spawned);`.

### `CB-PAR-03` [P1] — `spawnFromJson` aceita `max_particles` negativo ou extremo sem clamp
- **Local:** `engine/particles_ecs/include/tool/particles_ecs/json_io.hpp:187`
- **Mecanismo:** `s.maxParticles = static_cast<u32>(num(j, "max_particles", s.maxParticles));` — um JSON com `max_particles: -1` causa conversão negativa para `u32` (UB em C++ / wrap para ~`4e9`), e valores gigantes podem forçar alocação abusiva de buffers GPU/CPU em `stateFor()`.
- **Correção sugerida:** validar `std::isfinite`, `std::clamp` para faixa segura `[0.0, 10000000.0]` antes de converter para `u32`.

### `CB-PAR-04` [P2] — `materialFromJson` não filtra `NaN`/`Inf` no array `color`
- **Local:** `engine/particles_ecs/include/tool/particles_ecs/json_io.hpp:256-258`
- **Mecanismo:** `m.color[i] = static_cast<f32>(c.items()[i].asNumber(m.color[i]));` aceita valores não finitos se o JSON estiver corrompido, propagando `NaN`/`Inf` para shaders de partícula.
- **Correção sugerida:** aplicar `std::isfinite` com fallback para `m.color[i]`.

---

## 3. Pack / Export (`apps/editor/export.hpp`)

### `CB-EXP-01` [P1] — Falha ao copiar DLLs é silenciosamente ignorada e exportação reporta sucesso
- **Local:** `apps/editor/export.hpp:94-97`
- **Mecanismo:**
  ```cpp
  for (fs::directory_iterator it(editorDir, ec), end; !ec && it != end; it.increment(ec))
    if (it->is_regular_file(ec) && it->path().extension() == ".dll") {
      fs::copy_file(it->path(), folder / it->path().filename(), fs::copy_options::overwrite_existing, ec);
    }
  ```
  Se `copy_file` falhar (arquivo travado, disco cheio, permissão), `ec` é preenchido, o loop apenas termina e `exportGame()` continua normalmente até retornar `r.ok = true` com o jogo exportado **sem DLLs essenciais** (`SDL3.dll`, etc.).
- **Correção sugerida:** checar `ec` após `copy_file`, preencher `r.err` e retornar `r` imediatamente.

### `CB-EXP-02` [P2] — `writeTextFile` de `Play.bat` / `play.sh` ignora falha de escrita
- **Local:** `apps/editor/export.hpp:111-113`
- **Mecanismo:** o retorno booleano de `writeTextFile(folder / "Play.bat", ...)` e `writeTextFile(folder / "play.sh", ...)` não é verificado; falha de disco/permissão entrega exportação sem launcher e com `r.ok = true`.
- **Correção sugerida:** checar retorno e falhar com `r.err` explícito.

### `CB-EXP-03` [P2] — `baseName()` remove todos os caracteres não-ASCII (nomes com acentos mutilados)
- **Local:** `apps/editor/export.hpp:31-36`
- **Mecanismo:** `if ((c < 128 && std::isalnum(c)) || c == '-' || c == '_' || c == ' ')` descarta bytes UTF-8 >= 128. `"Ação"` vira `"Ao.exe"` / `"Ao-win64"`, e nomes totalmente não-latinos viram `"Game"`.
- **Correção sugerida:** normalizar acentos comuns para ASCII (ex.: `ç→c`, `ã/á/à/â→a`) ou suportar nomes UTF-8 seguros no sistema de arquivos.
