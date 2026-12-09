# 60 — Organização do repositório e limpeza de documentos

Data: 2026-12-03. Pedido: deixar a raiz do repositório limpa (projetos de teste não podem ficar nela), remover arquivos repetidos e reduzir peso. Este documento registra o que foi feito, o que ficou para aprovação e a regra de onde cada coisa vai morar.

## 1. Regra de pastas

| Pasta | O que vive nela | Versionada no git |
|---|---|---|
| raiz | só arquivos de entrada: `README.md`, `BOOK.md`, `LICENSE`, `CMakeLists.txt`, `CMakePresets.json`, `build_editor.bat`/`.sh`, `.clang-format`, `.gitignore` | sim |
| `apps/`, `engine/`, `assets/`, `cmake/`, `tools/` | código e recursos da engine e do editor | sim |
| `tests/` (e `tests/fuzz/`) | testes automatizados e fuzzers | sim |
| `samples/` | projetos de exemplo distribuídos com o código (hoje: `samples/Projeto`) | sim |
| `docs/` | planos, estudos, referência, imagens (`docs/imagens`) | sim |
| `third_party/` | dependências embutidas (SDL3, SpriteUi, LightPrism...) | sim |
| `Projeto Final/` | pasta de execução do editor (`ToolEditor.exe`, `assets/` copiado pelo CMake). Projetos de teste do usuário ficam em `Projeto Final/Project/` | não (ignorada) |
| `out/`, `build/` | saída de build | não (ignoradas) |

Projeto de teste nunca deve ser criado na raiz. A correção de código está na seção 2.

## 2. Feito nesta rodada

- **Pasta de trabalho do editor.** `enterProjectRoot()` em `apps/editor/main.cpp` passou a usar a pasta do executável (`Projeto Final/`) como pasta de trabalho. Antes, rodar o editor a partir da raiz gravava `Project/`, `editor_settings.json`, `editor_theme.json` e `editor_layout.ini` ali.
- **Arquivos soltos da raiz movidos** para `Projeto Final/_raiz_antiga/` (não apagados): `Project/` (projeto de teste) e os três `editor_*`. Revise e apague o que não quiser.
- **Projeto de exemplo** `Projeto/` movido para `samples/Projeto/` (`git mv`). Nenhum código referenciava o caminho antigo.
- **Fotos duplicadas removidas.** `fotos/` tinha 4 PNGs idênticos (md5) aos de `docs/imagens/`.
- **Guia de compilação unificado.** `COMO_COMPILAR.txt` foi incorporado a `docs/referencia/COMPILAR.md` (texto integral, na seção "Guia passo a passo"). O guia em inglês foi para `docs/referencia/HOW_TO_BUILD_EN.txt`. Referências atualizadas em `README.md`, `build_editor.sh` e `cmake/Dependencies.cmake`.
- **Fuzzers** `fuzz/` movidos para `tests/fuzz/` (`CMakeLists.txt` atualizado).
- **`LEIA-ME-THIRDPARTY.txt`** movido para `third_party/`.
- **Planos com número repetido:** `48_PEDIDOS_NOVOS_RECURSOS.md` virou `58_...` e `51_MELHORIAS_LIGHT_PRISM.md` virou `59_...`. Os links em `README.md`, `arquivo/47_BACKLOG_CONSOLIDADO.md` e `55_PARTICULAS_ECS.md` foram ajustados. `48_SSR_HIBRIDO_PLANO.md` e `51_DESIGN_FAIXA_LENTA_FISICA.md` mantiveram o nome.
- **README:** estrutura atualizada (`samples/`, `tests/fuzz/`, `docs/imagens`).

## 3. Pendente de aprovação (não executado)

| Item | Tamanho | Proposta |
|---|---|---|
| `out/` (build) | ~14 GB | Apagar e reconfigurar quando precisar. Não foi apagado: é a build atual. |
| `snapshots/` (PNG de ensaios da SpriteUI, rastreados) | 7,2 MB | Decidir: apagar, ou mover para `tests/visual_snapshots/` se servirem de referência. |
| `Projeto Final/_raiz_antiga/` | pequeno | Apagar depois de conferir se nada é necessário. |
| `docs/livro/Engine_Book.docx` (não rastreado) | 766 KB | Decidir se entra no git (hoje `.gitignore` tem `Engine Book.docx`, nome antigo). |
| `enginebook.docx` (deleção no git) | — | Confirmar a remoção no commit. |

## 4. Documentos .md: agrupamentos propostos (ainda não feitos)

A varredura encontrou 109 arquivos `.md` (fora de `third_party/`, `.claude/`, `out/`). Os grupos abaixo são candidatos a unir. A união exige ler e reescrever conteúdo, então foi deixada para uma próxima etapa com aprovação.

1. **Física** (5 arquivos sobre o mesmo tema): `planos/10_FISICA.md`, `planos/12_OTIMIZACAO_FISICA_ECS.md`, `planos/50_ESTUDO_OTIMIZACAO_FISICA.md`, `planos/51_DESIGN_FAIXA_LENTA_FISICA.md`, `estudos/FISICA_OTIMIZACAO.md`. Proposta: um estudo único e um plano curto que aponta para ele.
2. **Ray tracing** (4): `estudos/RAYTRACING.md`, `estudos/DIRECTX12_DXR.md`, `planos/54_REFLEXOS_E_RAYTRACING.md`, `planos/56_RAYTRACING_POS_EFEITOS_E_GIZMOS.md`. Cuidado: `assets/lang/*.json` cita `DIRECTX12_DXR.md` como chave de tradução; mudar o nome exige mudar a chave.
3. **FSR e upscaling** (3): `estudos/AMD_FSR.md`, `estudos/UPSCALING_FSR_XESS.md`, `planos/37_FSR_DX12_E_FRAMEGEN.md`. O `UPSCALING_FSR_XESS.md` já aponta que o `AMD_FSR.md` está desatualizado (FSR 4).
4. **Pendências e backlog** (4): `planos/00_PENDENCIAS_1_0.md`, `planos/04_PENDENCIAS_EDITOR.md`, `planos/00_CHECKLIST.md`, `planos/arquivo/47_BACKLOG_CONSOLIDADO.md`. O `47` já consolida os dois primeiros; o `00_CHECKLIST.md` é a fonte de estado. Proposta: deixar `00_CHECKLIST.md` e `47` como fontes; os outros dois viram seções ou são apagados.
5. **Partículas** (6): `planos/08`, `17`, `28`, `30`, `36`, `55` e `estudos/` relacionados. Proposta: um plano de partículas e um estudo de biblioteca.
6. **Arquitetura e revisões** (várias): `planos/21`, `23`, `24`, `25` (revisões Opus de ECS) → um único registro de revisões ECS.
7. **Compilação**: já unificado (seção 2).
8. **Numeração**: `planos/` tem `00` a `59`, mais `SHADERS_E_MATERIAIS.md`, `SPRITEUI_NA.md`, `novas_tecnicas.md` e a pasta `arquivo/`. Proposta: renomear os três sem número para o padrão numérico no próximo passo.
9. **Arquivos grandes de diagnóstico**: `Projeto Final/ProfilerExport_*.md` (2,5 mil linhas cada) e `docs/diag/exportacoes/*.md` são saídas do profiler, não documentação. Proposta: mover para `docs/diag/exportacoes/` ou ignorar no git.

## 5. Próximos passos

1. Aprovar as ações da seção 3.
2. Executar os grupos da seção 4, um por vez, com `grep` de links antes de cada remoção.
3. Decidir o commit (nenhum commit foi feito nesta rodada).
