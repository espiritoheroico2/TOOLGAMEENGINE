# Lista de partes para o Juiz

Pedida pelo João em 24/12/2026: "o que o juiz ainda não fez auditoria? [...] vai criando uma lista para o juiz trabalhar em partes do projeto". Cada linha vira **um** processo. O resultado fica no [Livro do Juiz](LIVRO_DO_JUIZ.md).

Linhas contadas em 24/12, só de C++ e shaders, sem testes nem autoteste no caso do editor.

## Já julgado

| Parte | Processos | Situação |
|---|---|---|
| Mesh Editor: código | [001](001_MESH_EDITOR.md) | Aprovado na quinta vez |
| Mesh Editor: tela e fluxo | [002](002_MESH_EDITOR_FLUXO.md) | Autos incompletos; nunca julgado |
| Newtoon | [003](003_NEWTOON.md), [005](005_NEWTOON_JUNTAS_E_DIVISAO.md) | Reprovado; parte corrigida |
| SpriteUI | [004](004_SPRITEUI.md), [006](006_SPRITEUI_SEGUNDO_JULGAMENTO.md) | Reprovado; parte corrigida |
| Light Prism | [007](007_LIGHT_PRISM.md) | Reprovado; nada corrigido |
| Editor: abrir, salvar, desfazer e sair | [008](008_EDITOR_ABRIR_SALVAR_DESFAZER.md) | Reprovado; o que perdia trabalho foi corrigido, faltam 3 itens |
| Editor: o Play | [009](009_EDITOR_PLAY.md) | Reprovado; plano novo a julgar, nada corrigido |
| `editor_state.hpp` (3.579 linhas) | [017](017_EDITOR_STATE.md) | Passo 1a aprovado e feito (câmera da Scene); faltam 1b, 2 e 3 |
| `gpu_renderer.hpp` (5.020 linhas) | [018](018_GPU_RENDERER.md) | Plano aprovado; passo 1 em andamento |
| Jogos 2D | [027](027_PLANO_JOGOS_2D.md) | Lotes 1, 2 e 3 aprovados para execução; falta julgar o fim |
| Painter e o plano do Sprite Editor | [028](028_PAINTER.md) | Ficha aprovada; plano 001 aprovado na quarta e executado em 25/12. **Falta julgar a entrega** |
| Toque e ações nos scripts | [032](032_TOQUE_E_ACOES.md) | Mérito fechado na segunda; falta julgar a entrega |
| Painter e a janela Assets | [031](031_PAINTER_ASSETS.md) | Plano aprovado na segunda; falta executar |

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
