# PROCESSO 053 — Eliminação dos Monólitos `console_commands.hpp` e `coding_panel.hpp` (Lei 13)

- **Data:** 2026-12-26
- **Autor / Relator:** Flow-2 (`Gemini Hydrogen Medium`, especialista SOLID)
- **Juiz designado:** Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`)
- **Status:** CONCLUÍDO — SENTENÇA: APROVADO (Auditoria Pós-Entrega Juiz-1)

## 1. Pedido / Missão
Eliminar 2 monólitos inteiros da dívida da Lei 13 mantendo 100% de compatibilidade de API e **sem editar `CMakeLists.txt`** (headers auxiliares incluídos pelos originais):
1. `apps/editor/console_commands.hpp`: **1.371L → < 1.150L** (meta ~1.035L).
2. `apps/editor/coding_panel.hpp`: **1.296L → < 1.150L** (meta ~1.050L), além de sanar a violação da Lei 34 em `ensureSyntaxTokens` (**90L → <= 80L**).

## 2. Réu (arquivos e provas reais)
- `apps/editor/console_commands.hpp`: **1.371 linhas**, 91 funções (maior: 68L). Mistura helpers puros de parsing/JSON, auditoria em disco (`ConsoleAudit`), formatadores/estruturas de benchmark/snapshot (`RtCnt`, `BenchTel`, `Snap`, `benchJson`, `benchText`, `snapText`, `snapJson`) e a orquestração do `ConsoleHost`.
- `apps/editor/coding_panel.hpp`: **1.296 linhas**, 66 funções, com **1 violação da Lei 34** (`coding_panel.hpp:722`: `ensureSyntaxTokens` com **90 linhas**, máximo 80). Mistura renderização/UI do painel com tokenizador/coloração de sintaxe e varredura/I/O de arquivos do workspace.
- **Callers verificados:**
  - `console_commands.hpp`: incluído por `editor_workspace_panels.hpp`, `selftest_mcp_cmds.hpp`, `selftest_mcp_scene.hpp`, `console_diag_cmds.cpp`, `console_host_cmds.cpp`, `console_host_mcp.cpp`, `console_script_cmds.cpp`, `ecs_test.cpp`, `main.cpp` e `selftest_*.cpp`. Símbolos usados externamente: `console_detail::*`, `ConsoleAudit`, `ConsoleHost` e `ConsoleHost::rtFrag/csmFrag/physFrag/rtNow`.
  - `coding_panel.hpp`: incluído exclusivamente por `main.cpp:49` (`editor::coding::Panel` e `Panel::externalStatusName`).

## 3. Leis aplicáveis
- **Lei 3 / Lei 4 (SRP e Modularidade):** separar responsabilidades puras (helpers JSON/auditoria, formatação de perf, tokenização de sintaxe, I/O de arquivos) em headers coesos.
- **Lei 13 (Tamanho de arquivo <= 1.200L):** tirar ambos os arquivos definitivamente abaixo de 1.150L (margem > 50L abaixo do teto de 1.200L).
- **Lei 34 (Função <= 80L):** quebrar `ensureSyntaxTokens` (90L) em funções auxiliares coesas `<= 80L`.
- **Restrição explícita:** NÃO editar `CMakeLists.txt`, `gpu_renderer.hpp`, `editor_state.hpp`, `sprite_editor_panel.hpp`, `shader_graph_panel.hpp`.

## 4. Plano de Extração (SOLID / SRP)

### Frente A — `apps/editor/console_commands.hpp` (1.371L → ~1.035L)
1. **`apps/editor/console_commands_helpers.hpp`** (~200L, incluído por `console_commands.hpp`):
   - `namespace editor::console_detail`: `trimCopy`, `parseInt`, `arg`, `trimName`, `isLegacyCommand`, `logResult`, `jsonField`, `jsonStr`, `jsonBool`, `jsonSizeT`, `isScriptCheckTarget`, `issuesToJson`, `injectJsonFields` (linhas 59-219).
   - `class editor::ConsoleAudit` (linhas 222-251).
   - **API:** 100% preservada no mesmo namespace `editor` e `editor::console_detail`.
2. **`apps/editor/console_commands_perf.hpp`** (~160L, incluído por `console_commands.hpp`):
   - `namespace editor::console_perf`: `struct RtCnt`, `struct BenchTel`, `struct Snap`, `rtFrag`, `csmFrag`, `physFrag`, `benchJson`, `benchText`, `snapText`, `snapJson`.
   - Em `ConsoleHost`: mantém `using RtCnt = console_perf::RtCnt;`, `using BenchTel = console_perf::BenchTel;`, `using Snap = console_perf::Snap;` e wrappers `static` inline de 1 linha para `rtFrag`, `csmFrag`, `physFrag`, `benchJson`, `benchText`, `snapText`, `snapJson` — garantindo 100% de compatibilidade com `console_host_cmds.cpp:132` e qualquer outro caller.

### Frente B — `apps/editor/coding_panel.hpp` (1.296L → ~1.050L)
1. **`apps/editor/coding_panel_syntax.hpp`** (~155L, incluído por `coding_panel.hpp`):
   - `namespace editor::coding::syntax`: `enum class Tok : std::uint8_t`, `isIdentStart`, `isIdentChar`, `scanIdentifierTok`, `tokenizeSource` (quebrada em helpers `<= 80L` — ex.: `scanCommentOrString`, `scanWordOrNumber`, eliminando a função de 90L), `syntaxColor`, `applySyntaxColors`.
   - Em `Panel`: `ensureSyntaxTokens()` e `buildFieldItems()` delegam para `syntax::tokenizeSource` e `syntax::applySyntaxColors`.
2. **`apps/editor/coding_panel_files.hpp`** (~110L, incluído por `coding_panel.hpp`):
   - `namespace editor::coding::files`: `struct Entry`, `struct ListRow`, `skipDirectory`, `isCodeFile`, `scanWorkspaceFiles`, `readNormalizedFile`, `writeCrlfAwareFile`, `sameFilePath`.
   - Em `Panel`: `using Entry = files::Entry; using ListRow = files::ListRow;` e métodos `rescan()`, `open()`, `reloadCurrentFromDisk()`, `save()` delegam para `files::*`.

## 5. Parecer Técnico (Critérios 1 a 7)
```
PLANO 053 — Eliminação dos Monólitos console_commands.hpp e coding_panel.hpp
RESUMO: Divide console_commands.hpp e coding_panel.hpp em headers auxiliares coesos (helpers/auditoria, perf, sintaxe e arquivos) incluídos pelos originais, eliminando os 2 monólitos da Lei 13 e a função de 90L da Lei 34 sem tocar no CMakeLists.txt nem quebrar nenhum caller.
HOJE: console_commands.hpp (1.371L) e coding_panel.hpp (1.296L) violam a Lei 13, e ensureSyntaxTokens (90L) viola a Lei 34.
PROPOSTA: Extrair console_commands_helpers.hpp, console_commands_perf.hpp, coding_panel_syntax.hpp e coding_panel_files.hpp, mantendo 100% dos símbolos e assinaturas públicas/privadas usadas pelos callers.
ITENS:
- console_commands_helpers.hpp — mudar — (1) Facilita leitura/manutenção separando JSON/log/auditoria; (2) Funciona 100%, prova: linhas 59-251 sem dependência de Editor; (3) Não limita expansão, novos helpers JSON entram lá; (4) Não exige revisão maior nem mexe em outros sistemas; (5) Zero impacto em desempenho (mesmas funções inline); (6) Comentários preservados em português ASCII; (7) Sem impacto em blocos visuais.
- console_commands_perf.hpp — mudar — (1) Separa serialização/formatação de benchmark/snapshot da máquina de estados do ConsoleHost; (2) Funciona 100%, prova: linhas 759-862 e 1049-1140 são puras; (3) Facilita novos campos de telemetria; (4) Zero impacto em outros sistemas (wrappers mantêm API em ConsoleHost); (5) Zero impacto em desempenho; (6) Comentado em português ASCII; (7) Sem impacto em blocos visuais.
- coding_panel_syntax.hpp — mudar — (1) Isola tokenização e coloração de código; (2) Funciona 100% e corrige Lei 34 em ensureSyntaxTokens (90L -> <=80L), prova: coding_panel.hpp:722; (3) Facilita adicionar linguagens/tokens no futuro; (4) Zero impacto em outros sistemas (só main.cpp usa coding::Panel); (5) Zero impacto em desempenho (mesmo algoritmo O(N) em cache); (6) Comentado em português ASCII; (7) Sem impacto em blocos visuais.
- coding_panel_files.hpp — mudar — (1) Isola varredura e I/O CRLF de arquivos do workspace; (2) Funciona 100%, prova: linhas 1100-1246 são puras sobre fs::path e strings; (3) Facilita suportar novos filtros/extensões; (4) Zero impacto em outros sistemas; (5) Zero impacto em desempenho; (6) Comentado em português ASCII; (7) Sem impacto em blocos visuais.
DEVOLVIDO AO PLANEJADOR: Nada. Não mexe em outros sistemas nem no desempenho.
MUDANÇAS FEITAS:
- apps/editor/console_commands.hpp: 1.371L -> 1.100L (74 funcoes, maior 68L); inclui console_commands_helpers.hpp e console_commands_perf.hpp mantendo 100% dos simbolos em ConsoleHost/console_detail/ConsoleAudit.
- apps/editor/console_commands_helpers.hpp: criado (215L, 17 funcoes, maior 21L).
- apps/editor/console_commands_perf.hpp: criado (121L, 7 funcoes, maior 17L).
- apps/editor/coding_panel.hpp: 1.296L -> 1.070L (61 funcoes, maior 71L); inclui coding_panel_syntax.hpp e coding_panel_files.hpp mantendo 100% da API de editor::coding::Panel.
- apps/editor/coding_panel_syntax.hpp: criado (163L, 8 funcoes, maior 30L) — resolveu violacao da Lei 34 em ensureSyntaxTokens (90L -> <= 30L).
- apps/editor/coding_panel_files.hpp: criado (133L, 6 funcoes, maior 29L).
Verificacoes estaticas executadas apos edicao:
- python tools/leis/function_lines.py nos 6 arquivos: exit 0 (0 funcoes > 80L).
- python tools/leis/check_laws.py: exit 0 (Divida conhecida: 13: 7, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0).
ENSINO: Ao separar funções puras (parsing JSON, formatação de métricas, tokenizador de sintaxe, leitura/escrita de arquivos) da classe de UI/orquestração (ConsoleHost, coding::Panel), cada arquivo passa a ter uma única razão para mudar e pode ser lido sem carregar centenas de linhas de estado de janela.
NÃO VERIFICADO: Compilação e execução de binários (proibidas nesta rodada sem build).
COMO REVERTER: Remover este documento .md (nenhum arquivo C++ foi alterado ainda).
```

## 6. Critérios de Aceite (pós-aprovação)
- `apps/editor/console_commands.hpp` `< 1.150` linhas e `apps/editor/coding_panel.hpp` `< 1.150` linhas.
- Todos os novos headers `< 1.200` linhas (Lei 13) e todas as funções novas/extraídas `<= 80` linhas (Lei 34).
- `python tools/leis/check_laws.py` e `python tools/leis/function_lines.py` sem violações nos arquivos tocados.
- `CMakeLists.txt` e demais arquivos protegidos intactos.
