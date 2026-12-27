# PROCESSO 036 — Caça aos Bugs: Persistência Atômica (`Theme::save`, `SaveProject`) e Guarda de Pilha (`TwoLevel.hpp`)

- **Data:** 2026-12-26
- **Autor / Relator:** Coordenação (a partir das denúncias registradas pelo Juiz-1 nos processos 007 e 008)
- **Juiz designado:** Juiz-1 (`Gemini Hydrogen Medium`)
- **Status:** SUBMETIDO PARA JULGAMENTO

## 1. Pedido do João
> "quero agora que cace os bugs e use os mesmos subagentes para corrigir. e atualize os documentos, os que foram finalizados, arquive."

## 2. Réu (arquivos e linhas exatas)
1. `apps/editor/theme.hpp:69-78` (`Theme::save`): grava `editor_theme.json` direto com `std::ios::trunc` (sem `.tmp + rename`) e retorna `static_cast<bool>(f)` sem `f.flush()`, podendo truncar o arquivo existente e reportar sucesso falso em falha de disco.
2. `apps/editor/editor_menu_controller.hpp:194-200` (`Command::SaveProject`): ignora o retorno de `ed.saveScene()` e sobrescreve `ed.statusLine = "Project saved."` + `tool::logInfo(...)` mesmo quando `ed.saveScene()` retorna `false`.
3. `third_party/LightPrism/include/LightPrism/Rt/TwoLevel.hpp:296,328` (`TraceBlas`, `TraceTlas`): usam `uint32_t stack[128]` sem guarda defensiva `if (sp < 128)` antes de empilhar, podendo escrever fora do limite se `TlView` contiver uma árvore degenerada externa.

## 3. Provas (leitura direta do código vivo)
- **P1 (`theme.hpp:75-78`):** `std::ofstream f(path, std::ios::binary | std::ios::trunc); f << j.dump(); return static_cast<bool>(f);` — sem arquivo temporário, sem `flush()`, sem `rename`.
- **P2 (`editor_menu_controller.hpp:194-200`):** `ed.saveScene(); ed.projSettings.save(ed.project); ed.settingsDirty = true; ed.statusLine = "Project saved.";` — se `saveScene()` falhar e preencher `ed.statusLine` com erro `TOOL-E007`, a linha 198 sobrescreve a mensagem com `"Project saved."`.
- **P3 (`TwoLevel.hpp:296,328`):** `stack[sp] = aFirst ? c1 : c0; stackT[sp] = aFirst ? tb : ta; ++sp;` — sem checagem `sp < 128`.

## 4. Leis aplicáveis
1, 13, 14, 34, 37, 38, 47, 56, 113, 129, 136.

## 5. Plano de correção (arquivos liberados após `APROVADO`)
1. `apps/editor/theme.hpp` (`Theme::save`): gravar em `<path>.tmp`, fazer `f.write(...)`, `f.flush()`, checar `f.good()`, fechar `f`, e usar `fs::rename(tmpPath, dstPath, ec)` (removendo `.tmp` em caso de erro), preservando o arquivo antigo se a gravação falhar.
2. `apps/editor/editor_menu_controller.hpp` (`Command::SaveProject`): checar `const bool sceneOk = ed.saveScene();`, salvar `projSettings` e setar `ed.settingsDirty = true;`, mas só definir `ed.statusLine = "Project saved."` e `tool::logInfo(...)` se `sceneOk` for `true` (quando `false`, preservar o erro em `ed.statusLine`).
3. `third_party/LightPrism/include/LightPrism/Rt/TwoLevel.hpp`: adicionar guarda defensiva `if (sp < 128)` antes de empilhar em `TraceBlas` (`:296`) e `TraceTlas` (`:328`).
4. **Testes de regressão:**
   - `apps/editor/selftest_scene_file.hpp`: adicionar função `<= 80L` testando (a) `Theme::save` preservando arquivo existente quando o destino está bloqueado/inválido (ou diretório) e salvando com sucesso em caminho livre; (b) `Command::SaveProject` via `applyMenuRequest` preservando o erro de `statusLine` (não `"Project saved."`) quando `saveScene()` falha (destino é diretório).
   - `third_party/LightPrism/tests/test_two_level.cpp`: adicionar teste `<= 80L` construindo um `TlView` degenerado com cadeia > 128 nós e verificando que `IntersectTwoLevel`/`OccludedTwoLevel` terminam sem crash/overflow.

## 6. Critérios de aceite
- Todos os 3 bugs corrigidos nos 5 arquivos liberados acima (`apps/editor/theme.hpp`, `apps/editor/editor_menu_controller.hpp`, `apps/editor/selftest_scene_file.hpp`, `third_party/LightPrism/include/LightPrism/Rt/TwoLevel.hpp`, `third_party/LightPrism/tests/test_two_level.cpp`).
- Toda função nova ou editada `<= 80` linhas (Lei 34); nenhum arquivo > 1.200 linhas tocado (Lei 13).
- `python tools/leis/check_laws.py` sai com 0 (`pioras: 0`).

## 7. NÃO VERIFICADO
- Compilação CMake/MSVC e execução de `ToolEditor --selftest` e `lp_two_level_tests` (sem build automático neste ciclo).

## 8. COMO REVERTER
- Reverter os 5 arquivos listados na Seção 6 ao estado anterior.
