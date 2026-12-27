# Teia do Seeker

Indice das areas ja vistas (ou ainda cegas). O Seeker atualiza este arquivo ao fim de cada lote ou varredura.

**Ultima atualizacao global:** 2026-12-27 (Ondas 1 e 2 — **0 pontos cegos restantes**)

**Regra:** area sem ficha ou varredura em `docs/seeker/` = ponto cego. Status so muda com prova e data.

| Area | Ultima visita | Status | Ficha / Relatorio | Processos Juiz |
|------|---------------|--------|-------------------|----------------|
| core / handles | 2026-12-27 | divida | [VARREDURA A-D](VARREDURA_2026_12_27_A_D.md) (`SK-03`, `SK-10`) | 061 |
| ecs | 2026-12-27 | divida | [VARREDURA E-G](VARREDURA_2026_12_27_E_G.md) (`SK-16`, `SK-18`) | 022 |
| events | 2026-12-27 | limpo | [007_INPUT_TOQUE_E_SCRIPTS.md](areas/007_INPUT_TOQUE_E_SCRIPTS.md) | 032 |
| scene / ToolObject | 2026-12-27 | divida | [VARREDURA E-G](VARREDURA_2026_12_27_E_G.md) (`SK-16`) | 022 |
| rhi / rhi_diligent | 2026-12-27 | divida | [VARREDURA A-D](VARREDURA_2026_12_27_A_D.md) (`SK-05`..`SK-07`) | 019 |
| gpu_renderer | 2026-12-27 | limpo | [VARREDURA A-D](VARREDURA_2026_12_27_A_D.md) (`SK-04`, `SK-09`) — **1.133L** (saiu da Lei 13!) | 018, 051 |
| soft_renderer | 2026-12-27 | limpo | [VARREDURA A-D](VARREDURA_2026_12_27_A_D.md) (`SK-09`) — 1.119L | 019 |
| editor_state | 2026-12-27 | divida | [VARREDURA A-D](VARREDURA_2026_12_27_A_D.md) (`SK-09`) — 1.995L | 017, 051 |
| editor / Hierarchy e Canvas | 2026-12-27 | divida | [005_HIERARCHY_E_CANVAS.md](areas/005_HIERARCHY_E_CANVAS.md) + `PN-01`/`PN-02` | 027, 044, 046 |
| editor / Inspector e Export | 2026-12-27 | limpo | `PN-03` (`export_panel.hpp`) + `settings_panel_input.cpp` | 068 |
| editor / Mesh Editor | 2026-12-27 | limpo | [003_MESH_EDITOR.md](areas/003_MESH_EDITOR.md) | 062 |
| editor / Sprite Editor | 2026-12-27 | limpo | [002_SPRITE_EDITOR.md](areas/002_SPRITE_EDITOR.md) | 028, 062 |
| editor / Assets | 2026-12-27 | limpo | [004_ASSETS_EDITOR.md](areas/004_ASSETS_EDITOR.md) | 031, 048 |
| SpriteUI (biblioteca) | 2026-12-27 | limpo | [006_SPRITEUI_BIBLIOTECA.md](areas/006_SPRITEUI_BIBLIOTECA.md) | 028, 048 |
| Newtoon / fisica 3D | 2026-12-27 | divida | [VARREDURA E-G](VARREDURA_2026_12_27_E_G.md) (`SK-17`) | 005, 039 |
| Newtoon / fisica 2D | 2026-12-27 | divida | [VARREDURA E-G](VARREDURA_2026_12_27_E_G.md) (`SK-17`, `SK-20`) | 005 |
| scripts / ABI / hot-reload | 2026-12-27 | divida | [007_INPUT_TOQUE_E_SCRIPTS.md](areas/007_INPUT_TOQUE_E_SCRIPTS.md) + `SK-23` + [EXEMPLOS C++](../../referencia/EXEMPLOS_CPP_API_ATUAL_E_SUGESTOES.md) | 032, 062 |
| Mobile / Touch | 2026-12-27 | divida | [VARREDURA E-G](VARREDURA_2026_12_27_E_G.md) (`SK-21`) | 032, 064 |
| Narrative | 2026-12-27 | divida | [CACA_BUGS_2026_12_27_A.md](CACA_BUGS_2026_12_27_A.md) (`CB-NAR-01`..`03` corrigidos na Onda 1A) | 057 |
| particles | 2026-12-27 | divida | [CACA_BUGS_2026_12_27_A.md](CACA_BUGS_2026_12_27_A.md) (`CB-PAR-01`..`04` corrigidos na Onda 1A) | 035, 045 |
| assets / glTF / FBX / anim | 2026-12-27 | divida | [VARREDURA E-G](VARREDURA_2026_12_27_E_G.md) (`SK-22`) | 050 |
| testes / selftest / ctest / CI | 2026-12-27 | divida | [001_TESTES_SELFTEST_CTEST.md](areas/001_TESTES_SELFTEST_CTEST.md) + `SK-25` + `tools/tests/check_engine_invariants.py` (7 invariantes) | 061, 032 |
| 2D / Plataforma2D | 2026-12-27 | divida | [VARREDURA E-G](VARREDURA_2026_12_27_E_G.md) (`SK-20`) | 032 |
| MCP / Console | 2026-12-27 | limpo | [VARREDURA E-G](VARREDURA_2026_12_27_E_G.md) (`SK-24`) | — |
| audio / PrincipiaSound | 2026-12-27 | limpo | [008_AUDIO_PRINCIPIASOUND.md](areas/008_AUDIO_PRINCIPIASOUND.md) + `SK-19` | 061, 065, 069 |

## Legenda de status

| Status | Significado |
|--------|-------------|
| ponto cego | Nunca auditado pelo Seeker |
| sob auditoria | Lote em andamento |
| divida | Auditado; irregularidades abertas ou leis parciais |
| limpo | Ultima auditoria APTO (ou APTO COM DIVIDA so com itens menores ja registrados) |

## Pontos cegos restantes

**Nenhum (0 pontos cegos).** `Narrative` e `particles` foram auditados e corrigidos na Onda 1A (`CACA_BUGS_2026_12_27_A.md`); `ecs` e `Entity Manager` foram auditados e corrigidos na Onda 2A (`CACA_BUGS_ECS_EM_2026_12_27.md`). Nova suíte automática ativa: `tools/tests/check_engine_invariants.py` (7 invariantes).
