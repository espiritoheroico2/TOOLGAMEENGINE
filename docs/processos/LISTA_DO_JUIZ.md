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
| 017 | `renderScene` e a ponte com o renderizador | `editor_state.hpp`, `em_sync.cpp`, `gi_sync.cpp` | Junto com a onda 2 do [plano 19](../planos/19_PLANO_DIVISAO_DE_ARQUIVOS_E_REVISAO_DAS_LEIS.md) |

## Engine e bibliotecas: nunca julgadas

| Nº | Parte | Linhas |
|---|---|---:|
| 018 | Renderizador (`engine/render`): sombras, iluminação e passes, em dois ou três processos | 14.364 |
| 019 | Placa de vídeo (`engine/rhi`, `engine/rhi_diligent`, `engine/fidelityfx`) | 3.837 |
| 020 | Principia Sound System (`third_party/PrincipiaSound`) e `engine/audio` | 11.793 + 322 |
| 021 | Partículas (`engine/particles`, `engine/particles_ecs`) | 4.737 |
| 022 | Entidades e cena (`engine/ecs`, `engine/scene`, `engine/core`, `engine/events`) | 2.363 |
| 023 | Importação de modelos (`engine/assets`) | 2.377 |
| 024 | Animação, Narrative e IA (`engine/anim`, `engine/narrative`, `engine/ai`) | 2.452 |
| 025 | O que sobra: rede, mods, pacotes, entrada, plataforma, matemática, depuração | 1.697 |
| 026 | Ferramentas e testes (`tools/`, `apps/gpu_test`, `CMakeLists.txt`) | não contado por inteiro |

## Regras da fila

1. Um processo tem autos completos antes de ir ao Juiz. "Revise tudo" é recusado.
2. No máximo dois Juízes ao mesmo tempo, em arquivos diferentes, e só leitura enquanto houver código sendo escrito.
3. Quem coordena confere cada sentença no código antes de registrar.
4. Risco de perder trabalho do usuário vem antes de limpeza.
