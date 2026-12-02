# 41 - Tarefas pequenas

Lista de pendências pequenas (P = 1 a 2 passos) levantada nos documentos de `docs/planos/` e `docs/referencia/`, com o que foi feito nesta rodada.
Escopo respeitado: não foram tocados `editor_state.hpp`, `main.cpp`, `components.hpp`, `editor_hier.hpp`, `inspector_panel.hpp`, `engine/render|scene|rhi|rhi_diligent`, shaders, `tests/CMakeLists.txt`, plano 38 e plano 40.

Legenda de estado: feito, pulado (motivo), grande demais (fica para depois).

## Feitas

| # | Item | Origem | Tam. | Estado |
|---|------|--------|------|--------|
| 1 | Remover fontes Xmind sem uso (18 TTF), mantendo `static/Xmind-Regular.ttf`, `OFL.txt`, `README.txt` e a fonte variável (usada pelo teste do SpriteUi, `CMakeLists.txt:326`) | 39 item 1 | P | feito; os 2 caminhos de `apps/editor/CMakeLists.txt` (505, 512) apontam para o arquivo mantido, sem edição |
| 2 | Mover docs antigos do SpriteUI para `third_party/SpriteUi/docs/arquivo/` (V3, V4.2, mapa V4.2 e os 2 grandes da raiz) | 39 item 5 | P | feito; `IMPLEMENTATION_STATUS.md` ficou (o README o cita como atual) |
| 3 | Apagar `git add.txt` (saída de comando colada) | 14 | P | feito |
| 4 | Apagar `build_log.txt` (log gerado pelos scripts de build, já no `.gitignore`) | 14 | P | feito |
| 5 | Tirar `exportacoes/ProfilerExport_20261124_*` da raiz (movido para `docs/diag/`) | 14 | P | feito |
| 6 | Traduzir ao pt-BR e ao es os textos dos painéis SpriteUI (98 chaves em cada arquivo) | 04 (Settings/idioma), 18 | P | feito; JSON validado |
| 7 | Texto "Not available in this version yet" traduzido (Settings) | 04 §1 | P | feito (dentro do item 6) |
| 8 | Atualizar `docs/planos/14_LIMPEZA_DO_REPOSITORIO.md` com o estado real | 14 | P | feito |
| 9 | Atualizar `docs/planos/39_...md` itens 1 e 5 como feitos | 39 | P | feito |
| 10 | Nota sobre `Xmind-Bold.ttf` removido em `arquivo/05_REMOVER_IMGUI.md` | 05 | P | feito |
| 11 | `docs/00_INDICE.md`: listar os planos 12 a 41 (estava parado no 11) | 00_INDICE | P | feito |
| 12 | `third_party/SpriteUi/README.md` e `docs/THIRD_PARTY.md` refletem os arquivos movidos/removidos | 39 | P | feito |
| 13 | Entrada "Pequenas correções" no `CHANGELOG.md` | pedido | P | feito |

## Puladas

| Item | Origem | Motivo |
|------|--------|--------|
| Remover `third_party/SDL3/src/hidapi/windows/test/data/` (~650 KB) | 14 | `third_party/SDL3` é compilado a partir dessa cópia e o plano pede aprovação antes; não é só texto. |
| Excluir `build-vs/` do pacote | 39 item 7 | Depende do script de empacotamento, que não está no repositório. |
| Cores fixas de Console, Profiler, Assets, Scenes, Settings, Coding trocadas por `palette::active()` | 04 §2 | Exige conferência visual de cada painel; sem janela real aqui. |
| Chaves de i18n sem tradução em `inspector_panel.hpp` e em `main.cpp` (cerca de 160, em maior parte frases longas de Settings/Lighting) | 04, 18 | Revisão de texto maior; ficou só o que pertence aos painéis SpriteUI. |
| `docs/00_INDICE.md`: "referências quebradas" (RENDER_PERF.md etc.) | 00_INDICE | Decisão do usuário: voltar o documento ou tirar a citação. |

## Grandes demais (ficam para depois)

Portar Lighting/Game/Optimizing/Language para SpriteUI (04 §1); remover o ImGui (04 §3, plano 05); desagrupar abas (04 §4); animação e skins; Sprite Editor; M1 a M10 e D1 a D8 do plano 35; macro `add_sui_test()` no `CMakeLists.txt` do SpriteUI e os 3 MenuBars (39 itens 4 e 8; tocam CMake ou testes); base `PanelInput` (39 item 3); uso de timestamps de GPU em mais passes; Entity Manager e pipeline gráfica (outro agente).
