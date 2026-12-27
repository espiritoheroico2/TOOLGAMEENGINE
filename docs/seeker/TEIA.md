# Teia do Seeker

Indice das areas ja vistas (ou ainda cegas). O Seeker atualiza este arquivo ao fim de cada lote ou varredura.

**Ultima atualizacao global:** 2026-12-27 (Lote 004 — Gemini/Hydrogen Medium)

**Regra:** area sem ficha em `docs/seeker/areas/` = ponto cego. Status so muda com prova e data.

| Area | Ultima visita | Status | Ficha | Processos Juiz |
|------|---------------|--------|-------|----------------|
| core / handles | — | ponto cego | — | — |
| ecs | — | ponto cego | — | — |
| events | 2026-12-27 | limpo | [007_INPUT_TOQUE_E_SCRIPTS.md](areas/007_INPUT_TOQUE_E_SCRIPTS.md) | 032 |
| scene / ToolObject | — | ponto cego | — | — |
| rhi / rhi_diligent | — | ponto cego | — | — |
| gpu_renderer | — | ponto cego | — | — |
| soft_renderer | — | ponto cego | — | — |
| editor_state | — | ponto cego | — | — |
| editor / Hierarchy e Canvas | 2026-12-27 | divida | [005_HIERARCHY_E_CANVAS.md](areas/005_HIERARCHY_E_CANVAS.md) | 027, 044, 046 |
| editor / Inspector | — | ponto cego | — | — |
| editor / Mesh Editor | 2026-12-27 | limpo | [003_MESH_EDITOR.md](areas/003_MESH_EDITOR.md) | 062 |
| editor / Sprite Editor | 2026-12-27 | limpo | [002_SPRITE_EDITOR.md](areas/002_SPRITE_EDITOR.md) | 028, 062 |
| editor / Assets | 2026-12-27 | limpo | [004_ASSETS_EDITOR.md](areas/004_ASSETS_EDITOR.md) | 031, 048 |
| SpriteUI (biblioteca) | 2026-12-27 | limpo | [006_SPRITEUI_BIBLIOTECA.md](areas/006_SPRITEUI_BIBLIOTECA.md) | 028, 048 |
| Newtoon / fisica 3D | — | ponto cego | — | — |
| Newtoon / fisica 2D | — | ponto cego | — | — |
| scripts / ABI / hot-reload | 2026-12-27 | limpo | [007_INPUT_TOQUE_E_SCRIPTS.md](areas/007_INPUT_TOQUE_E_SCRIPTS.md) | 032, 062 |
| Narrative | — | ponto cego | — | — |
| particles | — | ponto cego | — | — |
| assets / glTF / FBX | — | ponto cego | — | — |
| testes / selftest / ctest | 2026-12-27 | divida | [001_TESTES_SELFTEST_CTEST.md](areas/001_TESTES_SELFTEST_CTEST.md) | 061, 032 |
| 2D / Plataforma2D | — | ponto cego | — | — |
| MCP / Console | — | ponto cego | — | — |
| audio / PrincipiaSound | 2026-12-27 | limpo | [008_AUDIO_PRINCIPIASOUND.md](areas/008_AUDIO_PRINCIPIASOUND.md) | 061 |

## Legenda de status

| Status | Significado |
|--------|-------------|
| ponto cego | Nunca auditado pelo Seeker |
| sob auditoria | Lote em andamento |
| divida | Auditado; irregularidades abertas ou leis parciais |
| limpo | Ultima auditoria APTO (ou APTO COM DIVIDA so com itens menores ja registrados) |

## Ordem sugerida de varredura (quando Joao pedir)

Seguir Lei 4 e plano 14 / plano 28: base e pilares antes de periferia.

1. testes / selftest / ctest (visitado parcialmente em 2026-12-27; falta ctest/selftest em runtime)
2. core / handles + ecs
3. rhi / rhi_diligent
4. gpu_renderer + soft_renderer
5. editor_state
6. Newtoon (2D e 3D)
7. scripts / ABI (visitado parcialmente em 2026-12-27)
8. 2D / Plataforma2D
9. restante
