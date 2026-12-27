# Quadro do detetive (Seeker)

Resumo executivo do que a teia mostra **hoje**. Maximo cerca de uma pagina. O Seeker reescreve o corpo a cada lote relevante; quem coordena confere.

**Atualizado em:** 2026-12-27
**Runtime da ultima passagem:** Gemini/Hydrogen (Medium)

## Estado em uma frase

Teia com 8 areas visitadas (6 limpas, 2 com divida menor); `check_laws.py` zerado em Leis 15/32/36/136 (`pioras: 0`).

## Fios principais (hipoteses e provas)

- **[prova]** `check_laws.py` passou com 0 pioras (`13: 5, 15: 0, 32: 0, 36: 0, 136: 0`) e `--self-test` 21/21 — `tools/leis/baseline.json` — 2026-12-27.
- **[prova]** `IR-062-01` (`editor_view_sprite.cpp`, 26 funcoes, maior 62L) e `IR-061-01` (`selftest_light.cpp`, 948L, 22 funcoes, maior 79L) fechadas no Lote 003; `check_laws.py` com `pioras: 0` — 2026-12-27.
- **[prova]** `IR-061-03` (`hrtf.cpp` maior 44L, `test_mixer.cpp` maior 68L) e `help_2d.hpp` (maior 74L) / `help_scripts.hpp` (maior 11L) zerados no Lote 004 — 2026-12-27.
- **[prova]** `IR-044-02` corrigida via `canvasDrawOrder` (`apps/editor/view_overlays.hpp:271-308`) com teste `testWindowChildZOrder` (`apps/editor/tests/test_canvas_widgets.cpp:27-59`) e `check_laws.py` com `pioras: 0` — 2026-12-27.
- **[hipotese]** Execucao real em runtime (`ctest`, `ToolEditor.exe --selftest`, `spriteui_tests.py`) nao foi rodada neste lote; validade binaria depende do ultimo build do Coordenador.

## Dividas em aberto (da teia)

| Area | Irregularidade / lei | Desde | Gravidade |
|------|----------------------|-------|-----------|
| editor / Sprite Editor | `strip_` oculta em janela pequena (`sprite_editor_panel.hpp:308`) | 2026-12-27 | cheira mal |
| testes / selftest / ctest | 2 arquivos de teste no baseline Lei 13 (`test_render.cpp`, `test_main.cpp`) | 2026-12-27 | cheira mal |
| editor / Hierarchy e Canvas | `hierarchy_panel.cpp:331` (`onDown` 121L — aguarda `hierarchy_panel.hpp`) e `view_overlays.hpp` (3 funcoes > 80L) | 2026-12-27 | atrapalha |
| audio / PrincipiaSound | `hrtf.cpp:80` (95L) e `test_mixer.cpp:69` (118L) > 80L (Lei 34) | 2026-12-27 | atrapalha |

## Pontos cegos prioritarios

Ver `TEIA.md`. Prioridade alinhada ao plano 28 e Lei 4: `core / handles`, `ecs`, `rhi / rhi_diligent`, `gpu_renderer` (2001L), `editor_state` (1995L), `Newtoon` (2D e 3D), `2D / Plataforma2D`.

## Ultimo veredito de lote

Lote 004 (2026-12-27): **APTO COM DIVIDA** (8.8/10 — `IR-061-03`, `help_2d.hpp` e `help_scripts.hpp` fechados; `audio / PrincipiaSound` promovida a `limpo`; `hierarchy_panel.cpp:331` bloqueado porque `hierarchy_panel.hpp` nao foi liberado na lista fechada).

## Proximos passos sugeridos (nao sao ordem)

1. Lote de limpeza de Lei 34 para as 3 funcoes restantes em `editor_view_sprite.cpp` e fatiamento de `selftest_light.cpp`.
2. Lote de auditoria em `core / handles` + `ecs` + `rhi / rhi_diligent` + `Newtoon` (pontos cegos de base).
