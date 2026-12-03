# 52 - Refinamento de arquitetura (passos pequenos e seguros)

Data: 2026-12-03. Escopo: mapa de blocos, mudancas minimas de seguranca e legibilidade, e sugestoes maiores que ficaram de fora.

Restricoes seguidas: nenhum build/cmake executado (outro processo compila o editor); nenhum commit; nenhum arquivo removido; arquivos em uso por outro trabalho nao foram tocados (`selftest.hpp`, `dock_host.hpp`, `editor_state.hpp`, `components.hpp`, `inspector_panel.hpp`, `gpu_renderer.hpp`, `entity_manager.hpp`, `pbr.hlsl`, `assets/shaders/glsl/*`, `Projeto Final/Scenes/Main.scene.json`).

---

## 1. Mapa de blocos

| Bloco | Pasta | Responsabilidade |
|---|---|---|
| Engine (biblioteca) | `engine/` | Modulos reutilizaveis, um por pasta, cada um com `include/tool/<modulo>/`. Ver tabela abaixo. |
| Editor | `apps/editor/` | Aplicativo ToolEditor: `main.cpp` (laco SDL), paineis (`*_panel.hpp`), modelos sem UI (`*_model.hpp`), tipos de janela/dock, scripts, testes em `tests/` (75 arquivos) e utilitarios em `tools/`. |
| Outros apps | `apps/gpu_test/`, `apps/sandbox/` | Apps de teste/exemplo de GPU e sandbox. |
| Testes | `tests/`, `fuzz/`, `apps/editor/tests/` | Testes de unidade e fuzzing. |
| Shaders | `assets/shaders/` | `hlsl/` (editor, gpu_test, sandbox, lightprism), `glsl/` (32 arquivos, OpenGL 4.30). |
| Dependencias | `third_party/` | Somente referencia: SDL3, DiligentCore (ignorado pelo git), LightPrism, SpriteUi, fidelityfx (ignorado), miniaudio, stb. Nao editar aqui. |
| Projeto de exemplo | `Projeto Final/` | Projeto de jogo usado pelo editor (cenas, scripts, assets). Ignorado pelo git. |
| Documentacao | `docs/planos/`, `docs/` | Planos numerados (ate 51 antes deste) e referencias. |
| Ferramentas | `cmake/`, `tools/`, `*.bat`, `build_editor.sh` | Build e scripts auxiliares. |

### Modulos de `engine/` (contagem de .hpp/.cpp/.h/.hlsl/.glsl)

| Modulo | Arquivos | Responsabilidade |
|---|---|---|
| `core` | 8 | JSON, utilitarios base (`tool/core/json.hpp` usado por quase tudo). |
| `debug` | 1 | Diagnostico e relatorio de erros (`debug().report`). |
| `math` | 1 | Vetores, matrizes. |
| `ecs` | 1 | Entidades e componentes. |
| `events` | 1 | Barramento de eventos. |
| `input` | 1 | Mapeamento de entrada. |
| `platform` | 3 | Abstracao de plataforma. |
| `rhi` | 2 | Interface de hardware grafico (abstrata). |
| `rhi_diligent` | 3 | Implementacao RHI sobre DiligentCore. |
| `render` | 22 | Renderizador (`gpu_renderer.hpp`, `entity_manager.hpp` sao os maiores; em uso por outro trabalho). |
| `fidelityfx` | 3 | Wrapper do FSR (`fsr1.hpp`, etc.). |
| `canvas` | 1 | Desenho 2D / SpriteUI. |
| `assets` | 6 | Importacao de modelos e texturas (`assets/model.hpp`). |
| `audio` | 4 | Audio (miniaudio). |
| `physics` | 10 | Fisica. |
| `particles` | 8 | Efeitos de particulas e modulos. |
| `narrative` | 1 | Grafo de narrativa e save/load. |
| `scene` | 1 | Cena. |
| `mod` | 1 | Sistema de mods. |
| `pack` | 1 | Empacotamento de assets. |
| `net` | 1 | Rede. |

### Regras de dependencia observadas

- `apps/editor` depende de `engine/*`; o engine nao deve incluir nada de `apps/`.
- `core/json.hpp` e `debug/debug.hpp` sao a base; quase todo modulo os inclui.
- Modelos (`*_model.hpp`) nao devem depender de ImGui/SDL; paineis (`*_panel.hpp`) sim. Esta regra e a intencao do projeto, nao foi verificada por ferramenta.

---

## 2. Mudancas feitas

Todas as mudancas: somente leitura de arquivo com limite de tamanho (ou checagem de erro), sem mudar o fluxo de sucesso. Arquivos acima do limite passam a ser recusados pelo mesmo caminho que ja existia para "arquivo nao encontrado" ou "JSON invalido".

| # | Arquivo | Linhas (apos) | O que mudou | Por que |
|---|---|---|---|---|
| 1 | `engine/particles/include/tool/particles/effect.hpp` | 308-320 | `loadEffectFile` le com `tellg` e recusa arquivos acima de 4 MB; `std::string` pre-dimensionado em vez de `stringstream`. | Leitura sem limite de tamanho de um JSON vindo do projeto. |
| 2 | `engine/narrative/include/tool/narrative/narrative.hpp` | 379-389 | `loadFromFile` recusa saves acima de 16 MB antes de ler e checa erro de `read`. | Mesmo motivo; save corrompido/gigante nao deve esgotar memoria. |
| 3 | `apps/editor/theme.hpp` | 84-90 | `load` checa `file_size` com `error_code` e recusa arquivos acima de 1 MB. | Tema e JSON pequeno; limite evita carregar arquivo arbitrario. |
| 4 | `apps/editor/ui_presets.hpp` | 132-138 | `LoadPreset` idem, limite de 1 MB. | Preset e JSON pequeno. |
| 5 | `apps/editor/narrative_model.hpp` | 59-63 | `open` idem, limite de 8 MB (mesmo limite de `readTextFile` em `project.hpp`). | Grafo de narrativa lido do disco. |
| 6 | `apps/editor/fx_particles.hpp` | 41-46 | `loadFile` checa tamanho (4 MB) antes de abrir; `ec` tratado como "nao achei". | Efeito de particula vem do projeto; mesmo limite do engine. |
| 7 | `apps/editor/i18n.hpp` | 46-49 e 67-70 | Os dois pontos de leitura de pacotes de idioma (`scan` e `select`) recusam arquivos acima de 2 MB. | Pacotes de idioma sao JSON pequenos; leitura de pasta sem limite. |

Notas:
- Em todas as mudancas os trechos novos tem comentario em portugues e usam `const`/`auto` quando o tipo e evidente.
- Arquivos CRLF (`theme.hpp`, `ui_presets.hpp`, `narrative_model.hpp`, `i18n.hpp`, `narrative.hpp`) mantiveram CRLF (verificado byte a byte). `effect.hpp` e `fx_particles.hpp` estavam em LF no working copy e permaneceram LF.
- Nao foi feita compilacao. Verificacao feita por leitura do diff e contagem de finais de linha. Recomendo rodar o build normal antes de commitar. Pontos de atencao de compilacao: `std::streamoff` (ja usado no projeto via `<fstream>`), comparacoes `uintmax_t` com `unsigned` (sem perda de sinal relevante), e a variavel `ec` nova em `fx_particles.hpp::loadFile`.

---

## 3. Candidatos a remocao (somente listados, nada removido)

| Caminho | Situacao | Acao sugerida |
|---|---|---|
| `out/` (14 GB) | Saida de build do CMake, ignorada pelo git. | Pode ser apagada para liberar espaco, quando o build atual terminar. |
| `Project/` | Nao rastreado pelo git (ignorado em `.gitignore`), contem Assets/Scenes/Scripts. | Confirmar se e copia antiga de `Projeto Final/`. |
| `Projeto/` | 5 arquivos rastreados (so `Assets`). | Confirmar se e sobra; se for, remover com commit separado. |
| `enginebook.docx` (rastreado, 20 KB) e `Engine Book.docx` (ignorado, 757 KB) | Dois documentos com nomes parecidos. | Decidir qual fica e padronizar. |
| `Projeto Final/ProfilerExport_20261202_183204_284.md` | Export de profiler gerado, nao rastreado. | Pode ser apagado. |

---

## 4. Sugestoes maiores que ficaram de fora

| Sugestao | Motivo para nao fazer agora |
|---|---|
| Consolidar leitores de arquivo (`readTextFile` em `project.hpp`, `readAll` em `script_kit.hpp`, `readFileBytes` em `assets/model.hpp`, e os `ifstream`+`stringstream` repetidos) em um unico helper em `engine/core`. | Toca muitos arquivos, exige build para validar include e ordem. Passo futuro, com build. |
| Limite de tamanho em `script_kit.hpp::readAll` e `coding_panel.hpp:1032`. | Mudaria comportamento para arquivos legitimamente grandes (scripts/codigo). Precisa decidir o limite com o dono do produto. |
| Limite de tamanho em `apps/editor/main.cpp` (leitura de `editor_settings.json`, linha ~3799). | `main.cpp` e grande e esta em uso pelo fluxo de build; foi deixado para um passo separado. |
| Dividir `apps/editor/main.cpp` (~5000 linhas) em modulos de inicializacao, laco e salvamento. | Refatoracao grande; risco alto sem testes de regressao do editor. |
| Verificar includes nao usados com ferramenta (include-what-you-use / clang-tidy). | Exige build/compilador; nao foi rodado por restricao. |
| Verificar se `third_party/LightPrism` duplica shaders de `assets/shaders/hlsl/` (ex.: `lightprism`). | Investigacao necessaria antes de mexer. |
| Arquivos excluidos pela restricao (`selftest.hpp`, `dock_host.hpp`, `editor_state.hpp`, `components.hpp`, `inspector_panel.hpp`, `gpu_renderer.hpp`, `entity_manager.hpp`, `pbr.hlsl`, `glsl/*`, `Main.scene.json`). | Em alteracao por outro trabalho. Revisar depois que terminarem. |
| `engine/render/include/tool/render/fsr1.hpp` (linha 41) le o HLSL com `istreambuf_iterator` sem limite. | Arquivo de shader interno, de tamanho controlado; baixo risco. Pode ser padronizado junto com o helper acima. |
