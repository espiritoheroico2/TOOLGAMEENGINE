# Lista de partes para o Juiz

Pedida pelo João em 24/12/2026: "o que o juiz ainda não fez auditoria? [...] vai criando uma lista para o juiz trabalhar em partes do projeto". Cada linha vira **um** processo. O resultado fica no [Livro do Juiz](LIVRO_DO_JUIZ.md).

Linhas contadas em 24/12, só de C++ e shaders, sem testes nem autoteste no caso do editor.

## Já julgado

| Parte | Processos | Situação |
|---|---|---|
| Mesh Editor: código | [001](../finalizados/001_MESH_EDITOR.md) | Aprovado na quinta vez (arquivado em `docs/finalizados/`) |
| Mesh Editor: tela e fluxo | [002](002_MESH_EDITOR_FLUXO.md) | Autos incompletos; nunca julgado |
| Newtoon | [003](003_NEWTOON.md), [005](005_NEWTOON_JUNTAS_E_DIVISAO.md) | Reprovado; parte corrigida |
| SpriteUI | [004](004_SPRITEUI.md), [006](006_SPRITEUI_SEGUNDO_JULGAMENTO.md) | Reprovado; parte corrigida |
| Light Prism | [007](007_LIGHT_PRISM.md) | Lote D1+A1+D2 **APROVADO** e implementado (26/12, aguarda build); A3 (`ProbeGrid`) em **CONSULTA AO JOÃO**; A5 movido para Plano 08 Etapa 3 |
| Editor: abrir, salvar, desfazer e sair | [008](008_EDITOR_ABRIR_SALVAR_DESFAZER.md) | **APROVADO** na seção 13 (26/12; aguarda build/selftest) |
| Editor: o Play | [009](009_EDITOR_PLAY.md) | **APROVADO** na seção 13 (26/12; aguarda build/selftest e medição na cena "3 Carro") |
| `editor_state.hpp` (1.995 linhas) | [017](017_EDITOR_STATE.md), [054](054_EDITOR_STATE_EE1_EE3.md), [058](058_EDITOR_STATE_EE4_OUTLINE.md) | Passos 1a/1b + Ondas `E-E1`/`E-E3`/`E-E4` + outline (`3.540L → 1.995L`, `renderScene()` intacta) **APROVADOS** e feitos; aguarda build + Passo 1 para `E-E2` (`renderScene()` → `~1.200L`) |
| `gpu_renderer.hpp` (2.001 linhas) | [018](018_GPU_RENDERER.md), [052](052_GPU_RENDERER_GE1_GE2.md), [059](059_GPU_RENDERER_OUTLINE_NEUTRO.md) | Passo 2 (`GpuGeometryCache`) + Ondas `G-E1`/`G-E2` + outline neutro (`5.020L → 2.001L`, `510 → 262` campos, `end()` intacta) **APROVADOS** e feitos; aguarda build + Passo 1 para `G-E3`..`G-E5` (`end()` → `< 1.150L`) |
| `diligent_device.cpp` e `soft_renderer.hpp` | [019](019_RHI_DILIGENT_DEVICE.md) | **APROVADO** e feito (26/12): ambos saíram da Lei 13 (`diligent_device` em 6 `.cpp` `<= 800L`, 0 funções > 80L); aguarda build |
| Jogos 2D | [027](027_PLANO_JOGOS_2D.md) | Lotes 1, 2 e 3 aprovados para execução; falta julgar o fim |
| Painter e o plano do Sprite Editor | [028](028_PAINTER.md) | Ficha aprovada; plano 001 aprovado na quarta e executado em 25/12. **Falta julgar a entrega** |
| Toque e ações nos scripts | [032](032_TOQUE_E_ACOES.md) | Mérito fechado na segunda; falta julgar a entrega |
| Painter e a janela Assets | [031](031_PAINTER_ASSETS.md) | **APROVADO** pré e pós-entrega (26/12, Juiz-2): Mudanças 0–5 concluídas (`assets_spriteui_menu.cpp` 86L, 4 funções > 80L quebradas, max 72L, i18n sincronizado, `pioras: 0`); aguarda build |
| Painter: Dropdown longo e Fullscreen armado | [033](033_PAINTER_DROPDOWN_E_FULLSCREEN.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Flow: Shader Graph -> Material -> Objeto | [034](034_FLOW_SHADER_GRAPH_E_MATERIAIS.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Flow: Dois Sistemas de Partículas | [035](035_FLOW_PARTICULAS.md) | **CONSULTA AO JOÃO** (mérito fechado em 26/12; nenhum código alterado) |
| Caça aos bugs: `Theme::save`, `SaveProject`, `TwoLevel.hpp` | [036](036_CACA_BUGS_PERSISTENCIA_E_RT.md) | **APROVADO** e implementado (26/12); aguarda build |
| Painter: popups `Hierarchy`, `Assets` e `routeFramed` | [037](037_PAINTER_HIERARCHY_E_ASSETS_POPUPS.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Flow: slots multimaterial e `Animator`/`Rig::enabled` | [038](038_FLOW_SLOTS_SHADERGRAPH_E_ANIM_ENABLED.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| BUGCOUT: `BUG-279` (Newtoon), `BUG-329` (Mesh), `BUG-330` (Sprite) | [039](039_BUGCOUT_NEWTOON_MESH_SPRITE.md) | **APROVADO** e implementado (26/12); aguarda build |
| Flow: `BUG-017` (`{nome}` Canvas) e `BUG-032`/`033` (eventos -> scripts) | [040](040_FLOW_CANVAS_E_NARRATIVE_SCRIPTS.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Painter: `BUG-034` (Scenes) e `BUG-302` (Assets Assign) | [041](041_PAINTER_SCENES_E_ASSETS_ASSIGN.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; em re-teste |
| Flow: `BUG-020`, `021`, `023`, `024`, `026`, `304` | [042](042_FLOW_OBJETOS_SCRIPTS_E_COPIAS.md) | **APROVADO** e implementado (26/12); em teste no `editor_selftest` |
| Painter: `BUG-305`, `036`, `037`, `044` | [043](043_PAINTER_INSPECTOR_DROP_E_MESH_EDITOR.md) | **APROVADO** e implementado (26/12); auditoria pós-entrega aprovada; aguarda build |
| Painter: Auto-Canvas, abas coloridas, Window e Help C++ | [044](044_PAINTER_CANVAS_LAYERS_JANELA_E_HELP.md) | **APROVADO** pré e pós-entrega (26/12, Juiz-1): 20 arquivos `< 1.200L`, `help2dTopics` 361L → 315L, `pioras: 0`; aguarda build |
| Flow: Plano 24 — Partículas com Imagem, Shader e Meshes | [045](045_FLOW_PARTICULAS_IMAGEM_SHADER_MESH.md) | **APROVADO no plano** (26/12); aguarda decisões do João |
| Painter: Reordenação na Hierarchy por drag-and-drop | [046](046_PAINTER_HIERARCHY_REORDENACAO_DRAG_DROP.md) | **APROVADO** pré e pós-entrega (26/12, Juiz-1): 3 zonas + linha brilhante 2px + `HierOrder` + compatibilidade pós-`044` (`Element -> Window`), `pioras: 0`; aguarda build |
| Flow: Plano 25 — `InputButton` e `Joystick` virtual | [047](047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md) | **APROVADO no plano** (26/12); aguarda decisões D1/D2 do João |
| Flow: Plano 26 — Promoção de Recursos para o SpriteUI Nativo | [048](048_FLOW_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md) | **Tempo A (Etapas 1–7) APROVADO** pré e pós-entrega (26/12, Juiz-3): 100% em `third_party/SpriteUi/`, max `65L`, `pioras: 0`; Tempo B (`apps/editor/`) após build |
| Flow: Plano 27 — Teste de Peso de Recursos Gráficos | [049](049_PLANO_TESTE_PESO_RECURSOS.md) | **APROVADO no plano** (26/12) |
| Flow: Plano 28 — Fechamento dos 6 Pontos da Lei 4 | [050](050_PLANO_PILARES_LEI4.md) | **APROVADO no plano** (26/12) |
| Plano 29 — Emergencial `gpu_renderer.hpp` e `editor_state.hpp` | [051](051_PLANO_EMERGENCIAL_MONOLITOS.md) | **APROVADO no plano** na 2ª rodada (26/12); ondas neutras (`G-E1`, `G-E2` em `052`; `E-E1`, `E-E3` em `054`) executadas |
| Flow-1: `gpu_renderer.hpp` Ondas `G-E1` + `G-E2` | [052](052_GPU_RENDERER_GE1_GE2.md) | **APROVADO** pré e pós-entrega (26/12): `4.884L → 3.869L`, `508 → 401` campos, `gpu_renderer_init.cpp` max 67L; aguarda build |
| Flow-2: `console_commands.hpp` e `coding_panel.hpp` | [053](053_CONSOLE_E_CODING_MONOLITOS.md) | **APROVADO** pré e pós-entrega (26/12): ambos saíram da Lei 13 (`1.100L` e `1.070L`, 0 violações Lei 34); aguarda build |
| Painter: `sprite_editor_panel.hpp` e `shader_graph_panel.hpp` | [055](055_PAINTER_SPRITE_E_SHADERGRAPH_MONOLITOS.md) | **APROVADO** pré e pós-entrega (26/12): ambos saíram da Lei 13 (`756L` e `975L`, 0 violações Lei 34); aguarda build |
| Flow-3: `editor_state.hpp` Ondas `E-E1` + `E-E3` | [054](054_EDITOR_STATE_EE1_EE3.md) | **APROVADO** pré e pós-entrega (26/12): `3.450L → 2.811L`, `renderScene()` intacta; aguarda build |
| Flow-4: BUGCOUT `BUG-300`, `301`, `303` (Assets rename/duplicate) | [056](056_BUGCOUT_ASSETS_RENAME_DUPLICATE.md) | **APROVADO** pré e pós-entrega (26/12): `kDouble[]`, `applyToDisk`, cache de materiais + testes; aguarda build |
| Flow-5: BUGCOUT `BUG-028`, `029`, `030`, `031` (Narrative) | [057](057_BUGCOUT_NARRATIVE_BLOCOS.md) | **APROVADO** pré e pós-entrega (26/12): 33 blocos + ABI v9 + 30 amostras em `test_narrative.cpp` (`transpile` 347L → max 46L); aguarda build |
| Flow-1: `gpu_renderer.hpp` outline neutro fora de `end()` | [059](059_GPU_RENDERER_OUTLINE_NEUTRO.md) | **APROVADO** pré e pós-entrega (26/12): `3.869L → 2.001L`, `401 → 262` campos, 3 novos `.cpp` (max 78L); aguarda build |
| Flow-3: `editor_state.hpp` Onda `E-E4` + outline fora de `renderScene()` | [058](058_EDITOR_STATE_EE4_OUTLINE.md) | **APROVADO** pré e pós-entrega (26/12): `2.811L → 1.995L`, 3 novos `.cpp` + `editor_play_lifecycle.cpp` (max 47L); aguarda build |
| Flow-4: BUGCOUT `BUG-041`, `042`, `043` (Física no Play) | [060](060_BUGCOUT_FISICA_PLAY.md) | **APROVADO** pré e pós-entrega (26/12): escala/clone/voxel no Play + regressão em `selftest_physics_bodies.hpp`; aguarda build |
| Painter-2: `apps/editor/main.cpp` (monólito) | [013](013_MAIN_CPP_MONOLITO.md) | **APROVADO** pré e pós-entrega (26/12): `2.207L → 189L` (`runEditorMain` `2.047L → 23L`, 5 headers `editor_main_*.hpp`, max 75L); saiu da Lei 13; aguarda build |

## Editor (97.796 linhas): o que falta julgar

| Nº | Parte | Arquivos principais | Por que nesta ordem |
|---|---|---|---|
| 010 | Scripts: compilar, recarregar, isolar falha | `script_host.hpp`, `script_check*.hpp`, `editor_scripts.cpp`, `editor_script_api.cpp`, `script_watchdog.hpp` | Código do usuário roda dentro do editor |
| 011 | Console e MCP | `console_*.hpp/.cpp`, `mcp_*.hpp` | Porta de entrada de outros programas |
| 012 | Inspector e componentes | `components.hpp`, `inspector_panel*.cpp`, `editor_workspace_inspector.cpp` | Todo campo salvo passa por aqui |
| 013 | Laço principal e janelas | `main.cpp`, `window_manager.*`, `dock_*.hpp`, `panel_router.hpp` | Uma função de mais de 2.000 linhas |
| 014 | Assets, texturas e exportação | `assets_*.hpp`, `material_*.hpp`, `texture_cache.hpp`, `export*.hpp` | Depois do parecer do Flow ([005](../flow/005_ASSETS_E_CRIACAO_DE_OBJETOS.md)) |
| 015 | Sprite Editor e animação | `sprite_*.hpp`, `anim*`, `editor_view_sprite.cpp` | Guarda pintura não salva |
| 016 | Narrative e Shader Nodes | `narrative_*.hpp`, `shader_graph*.hpp`, `node_*.hpp` | Depois do Flow 003 |

## Engine e bibliotecas: nunca julgadas

| Nº | Parte | Linhas |
|---|---|---:|
| 029 | Resto do renderizador (`engine/render` fora de `gpu_renderer.hpp`), em dois processos | 14.364 no total |
| 019 | Placa de vídeo (`engine/rhi`, `engine/rhi_diligent`, `engine/fidelityfx`) | 3.837 |
| 020 | Principia Sound System (`third_party/PrincipiaSound`) e `engine/audio` | 11.793 + 322 |
| 021 | Partículas (`engine/particles`, `engine/particles_ecs`) | 4.737 |
| 022 | Entidades e cena: [julgado](022_ECS.md), código reprovado e plano aprovado, com o [plano 22](../planos/22_PLANO_ECS.md) | 1.063 |
| 030 | Base da engine (`engine/core`, `engine/events`), que estava dentro do 022 | 1.500, aproximado |
| 023 | Importação de modelos (`engine/assets`) | 2.377 |
| 024 | Animação, Narrative e IA (`engine/anim`, `engine/narrative`, `engine/ai`) | 2.452 |
| 025 | O que sobra: rede, mods, pacotes, entrada, plataforma, matemática, depuração | 1.697 |
| 026 | Ferramentas e testes (`tools/`, `apps/gpu_test`, `CMakeLists.txt`) | não contado por inteiro |

## Regras da fila

1. Um processo tem autos completos antes de ir ao Juiz. "Revise tudo" é recusado.
2. No máximo dois Juízes ao mesmo tempo, em arquivos diferentes, e só leitura enquanto houver código sendo escrito.
3. Quem coordena confere cada sentença no código antes de registrar.
4. Risco de perder trabalho do usuário vem antes de limpeza.
