# Presente de Natal — Backlog de Evolução da MGE (Malus Game Engine)

> **Data:** 27/12/2026  
> **Status:** Para triagem e priorização do João antes de entrar em produção.  
> **Regra:** Itens ordenados por **dificuldade técnica** (Fácil → Média → Alta → Épica), cruzados com os processos atuais da [`LISTA_DO_JUIZ.md`](../processos/LISTA_DO_JUIZ.md).

---

## 1. Situação atual da fila de processos (30/12/2026)

Antes de puxar itens do Presente de Natal, este é o retrato exato da fila ativa na [`LISTA_DO_JUIZ.md`](../processos/LISTA_DO_JUIZ.md):

### Processos entregues, validados e arquivados (`207/207 ctest`, `389/393 BUGCOUT = 99,0%`, `0` parciais, `4` abertos, `0` a reconferir)
- **Monólitos eliminados da Lei 13 (100% em produção):** `013` (`main.cpp` 189L), `017`/`054`/`058` (`editor_state.hpp` 1.195L), `018`/`052`/`059` (`gpu_renderer.hpp` 1.148L), `019` (`diligent_device.cpp` 257L / `soft_renderer.hpp` 1.127L), `051` (Plano 29), `053` (`console_commands.hpp` 1.101L / `coding_panel.hpp` 1.124L), `055` (`sprite_editor_panel.hpp` 756L / `shader_graph_panel.hpp` 975L), `scenes_spriteui.hpp` (1.183L).
- **Entregas funcionais, ondas arquiteturais e bugs validados e arquivados em `docs/finalizados/` (30/12, C++23 Release):** `031`, `033`, `034`, `036`–`044`, `046`, `048`, `056`–`062`, `065`, `066`, `067`–`069`, `071`–`086` (`BUG-057` fechado por A3 do João), `090`, `091`, `099` (`37/37` `SpriteUI.Upstream099`), ondas **`100`–`103`** (SpriteUI retained/uber, RenderGraph aliasing `-66,7%` Bloom VRAM, Play/Stop snapshot binário, PCH estável/fronteira) e Planos `19` e `32` (`C++23`), incluindo `PN-03`, `PN-04`, `PN-07`–`PN-11`, `PN-13`, `PN-15`, `PN-16`–`PN-20` Etapa 1, além de `BUG-012..015`, `019`, `035`, `038`, `039`, `047`, `052`, `053`, `057`, `062`, `065`, `066`, `070`, `388..393`.
- **Build Release 30/12:** **VERDE** (`Projeto Final\ToolEditor.exe` C++23 Release + **207/207 `ctest`** + **18/18 GPU tests** + **`editor_selftest` 1.651/1.651** + **10/10 `occlusion_test vulkan`**).

### Processos abertos / em espera de decisão ou base
| Processo | Tema | Estado atual |
|---|---|---|
| `035` | Dois sistemas de partículas,se não for necessario, unifique | Em **CONSULTA AO JOÃO** |
| `045` | Plano 24 — Partículas com Imagem, Shader e Meshes | Plano aprovado; aguarda decisões do João (coincide com item **PN-12** abaixo) |
| `047` / `063` | Plano 25 — `InputButton`, `Joystick` virtual e UX do Inspector Touch | Planos aprovados; aguarda decisões D1/D2 + 2 decisões UX do João |
| `049` | Plano 27 — Teste de Peso de Recursos Gráficos | Plano aprovado |
| `050` | Plano 28 — Fechamento dos 6 Pontos da Lei 4 | Plano aprovado |
| `064` | Plano 30 v2 — Exportação Multiplataforma / Android + Play Store | Plano aprovado; produção pausada até fechar bugs (coincide com **PN-21** abaixo) |
| `002`, `003`/`005`, `004`/`006`, `010`–`016`, `020`–`026`, `029`–`030` | Auditorias de partes nunca julgadas (core, ECS, RHI, Newtoon, Plataforma2D, scripts, console/MCP) | Em varredura pelo Seeker (`SK-01`..`SK-25`) |

---

## 2. Lista do Presente de Natal — Ordenada por Dificuldade

### Nível 1 — Fácil (escopo localizado, baixo risco, entrega rápida)

- **[x] Concluído em 27/12 — PN-01 · Incremento automático de nomes na Hierarchy**
  - Ao criar objetos com o mesmo nome na Hierarchy, numerar automaticamente: `cube`, `cube(1)`, `cube(2)`...
- **[x] Concluído em 27/12 — PN-02 · Alinhamento visual da barra de janela e botão `?` (Help)**
  - Revisar encaixes visuais quebrados da interface do editor e corrigir o alinhamento do botão `?` (Help) na barra superior das janelas.
- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `080`) — PN-03 · Caminho de destino obrigatório na Exportação + nome e ícone do executável**
  - Pasta de destino obrigatória entregue em 27/12; nome personalizado (`exeName`) e ícone (`iconPath` + `embedWindowsIco`) entregues no Processo `080`.
- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `077`) — PN-04 · Margem do Canvas afastada das bordas da tela + slider configurável**
  - `CanvasComp::safeMargin` com slider no Inspector/Canvas (`0..128 px`) e integração em `drawCanvas` entregues no Processo `077`.
- **[x] Concluído em 27/12 — PN-05 · Triagem de `docs/estudos/Inovações e Recursos para MGE.docx`**
  - Concluída pelo Juiz em [`docs/estudos/TRIAGEM_INOVACOES_MGE.md`](../estudos/TRIAGEM_INOVACOES_MGE.md).
- **[x] Concluído em 27/12 — PN-06 · Documento de exemplos C++20 atuais + ≥ 30 sugestões de API intuitiva**
  - Entregue pelo Seeker-2 para revisão e anotações do João antes do plano de refatoração.

---

### Nível 2 — Média (integração entre 2–3 subsistemas, requer testes dedicados)

- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `080`) — PN-07 · Splash Screen oficial da MGE (Fade in/out) + Ícone oficial do software**
  - `SplashState` (`splash_state.hpp`), `assets/icons/malus_icon.ico`, `tool_editor.rc` e `assets/branding/malus_logo_dark.png` entregues no Processo `080`.
- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `081`) — PN-08 · Ordem das cenas na janela `Scenes` com drag-and-drop**
  - `sceneOrder` em `project_settings.hpp`, `scenes_model.hpp`, `scenes_drag_helper.hpp` e guarda de boot em `editor_main_boot.hpp` entregues no Processo `081`.
- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `077`) — PN-09 · Scrollbar em elementos do Canvas (Lista) e no componente Janela (`Window`)**
  - `drawScrollBar` em `canvas_widgets.hpp` entregue no Processo `077`.
- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `081`) — PN-10 · Pontos de âncora automáticos no Canvas (9 âncoras + debug visual)**
  - `Anchor9`, `resolveAnchoredRect` (`canvas_layout.hpp`), grade 3×3 e `drawCanvasAnchorMarkers` entregues no Processo `081` (`BUG-388` corrigido).
- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `077`) — PN-11 · Triggers de ativar/desativar Canvas via C++ e Narrative Code**
  - `canvasShow` / `canvasHide` no `narrative_codegen.hpp` e `ctx->setActive` entregues no Processo `077`.
- **PN-12 · Partículas com Mesh e Sprite/Imagem (→ vinculado ao [Plano 24](24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md) / Processo `045`)**
  - **Não duplicar plano:** execução pertence ao Plano 24 (`045`), aguardando decisões do João (inclui consulta `035` sobre os dois sistemas de partículas).
- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `084`) — PN-13 · Caixa de Efeitos (Effect Box) e recursos pendentes anteriores**
  - `EffectBoxComp` (`effect_box.hpp`), serialização, Inspector e `applyEffectBoxesToPostFx` entregues no Processo `084`.

---

### Nível 3 — Alta (mudança arquitetural relevante em editor, runtime ou formato de dados)

- **PN-14 · Exportação limpa sem o Editor (runtime standalone)**
  - Garantir que o pacote exportado contenha **somente o jogo** (runtime enxuto sem código/UI do editor), integrado com nome personalizado e ícone do **PN-03**.
- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `083`) — PN-15 · Entity Manager evoluído + Separação de Settings em 2 arquivos (Projeto vs. Perfis Gráficos/Som)**
  - `Entity Manager` protegido contra exclusão/duplicação e separação `project.json` vs `Configs/default.json` (com migração Lei 17) entregues no Processo `083`.
- **[x] Parcial (Etapa 1 entregue em 28/12, Processo `085`) — PN-16 · Configuration Canvas automático em toda cena**
  - Etapa 1 entregue (`isConfigCanvas`, `createDefaultConfigCanvas` em `newScene()`, `drawConfigCanvasOverlay`). **Etapa 2 restante:** interatividade completa das abas/botões (`Save`/`Reset`/`Close`) em Play.
- **[x] Concluído (validado 29/12, C++23 Release, 205/205 ctest, Processo `084`) — PN-17 · Animações nativas extensíveis no SpriteUI**
  - `AnimRegistry.hpp` extensível no núcleo do `SpriteUi` + `test_anim_registry.cpp` entregues no Processo `084`.
- **[ ] Reaberto em 30/12 ([processo 115](../processos/115_COMPONENTE_PROJECTILE.md)): só o depósito de tiros existe e tem teste; no Play ele não dispara, não acerta e não é desenhado — PN-18 · Componente `Projectile` com Object Pooling/Cache + caminho GPU-driven**
  - `ProjectilePool` (`projectile_pool.hpp`), serialização e `stepPlayProjectiles` entregues no Processo `083`.

---

### Nível 4 — Épica (grande reestruturação de pipeline ou ponta a ponta multiplataforma)

- **[x] Parcial (Etapa 1 entregue em 28/12, Processo `085`) — PN-19 · Shader Nodes reais na GPU + Preview de qualidade + destravar parâmetros do material**
  - Etapa 1 entregue: desbloqueio de parâmetros em `inspector_panel_object.cpp` e `gTime = time` em `shader_graph.hpp` (HLSL/GLSL). **Etapa 2 restante:** compilação completa de grafo customizado na GPU e preview dedicado.
- **[x] Parcial (Etapa 1 entregue em 28/12, Processo `085`) — PN-20 · Grande refatoração do Narrative Controller (`Narrative Manager` + 4 blocos + variáveis globais)**
  - Etapa 1 entregue: `NarrativeManagerComp` (sem `Transform`), `newManagedGraph()` (`Create`+`Start`), `NarrativeGlobals` e `clearGlobals()` em `stopPlay()`. **Etapa 2 restante:** blocos `Update`/`Save` automáticos e acesso completo a todos os objetos da cena nos nós.
- **PN-21 · Exportação Android ponta a ponta (→ vinculado ao [Plano 30 v2](30_PLANO_EXPORTACAO_ANDROID.md) / Processo `064`)**
  - **Não duplicar plano:** execução pertence ao Plano 30 v2 (`064`) usando o ambiente já instalado em `C:\ANDROID` (JDK 21, SDK 36, NDK 30, `apksigner`, `zipalign`). Pontos 1–3 (`067`/`068`) já entregues; falta compilar/empacotar/assinar e validar 1 APK de teste real.

---

## 3. Como usar este documento

Marque com `[x]` ou indique os códigos (`PN-01`..`PN-21`) que deseja promover para a fila de execução após revisarmos os resultados da varredura `SK-01`..`SK-25` do Seeker.
