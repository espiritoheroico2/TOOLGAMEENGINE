# Ativos: FERRAMENTAS (editor, Mesh Editor, assets, animação, MCP, base e backlog)

> Gerado pelo Arch em 2026-12-31 a partir de `docs/processos`, `docs/flow`, `docs/arch` e `docs/planos`. Só pendências reais. Toque, Android e exportação mobile ficam em MOBILE. Interface do editor fica em SPRITEUI.

## 1. Pendências reais

| # | Pendência | Origem | Arquivos | Critério de pronto |
|---|---|---|---|---|
| T1 | **Mesh Editor, fluxo e ações sem efeito**: autos incompletos, nunca julgado. Pedido direto do usuário (ações sem efeito e fluxo) | processos/002, planos/05 (etapa 3 da fila) | `apps/editor/` (Mesh Editor, a localizar por símbolo) | Juiz julga os autos completos; ações visíveis na tela |
| T2 | **Divisão do editor (`renderScene` em passos e grupos de campos)**: "quase tudo" do item E no plano 14. Monólitos de produção já estão abaixo do limite (ver seção 3) | planos/01, planos/14 (item 7 da fila) | `apps/editor/editor_state.hpp`, `apps/editor/` | `renderScene` em passos sem mudar o resultado; `check_laws.py` = 0 |
| T3 | **Transform de filhos e mesh join**: plano devolvido pelo Juiz (admissão falhou: faltam leis aplicáveis e quem pode editar) | processos/114 | — | Autos refeitos com leis citadas; Juiz admite |
| T4 | **Assets e criação de objetos**: parecer do Flow aberto desde 24/12; status não lido em detalhe | flow/005, item 014 de `processos/LISTA_DO_JUIZ.md` | `apps/editor/` (assets) | Parecer do Flow fechado; Juiz |
| T5 | **Exportação sem travar e jogo sem compilador** (etapas 7 e 8 do plano 05): exportar sem travar o editor | planos/05, planos/14 (item 11 da fila) | exportação | Exporta sem travar; jogo roda sem compilador |
| T6 | **Ossos e animação do glTF** (plano 10, item I do plano 14): o plano diz que o importador ignora os dois. **Divergência:** `engine/assets/include/tool/assets/gltf.hpp:273` já lê skins, e o processo 079 está arquivado como concluído. Conferir antes de qualquer trabalho | planos/10, planos/14 (H6), processos/079 (finalizado) | `engine/assets/include/tool/assets/gltf.hpp` | Confirmar o estado real; só então abrir etapa |
| T7 | **MCP**: 39 dos 131 comandos do catálogo. Faltam importar de fora do projeto e teclas (plano 11, seção 3) | planos/11, planos/14 (A4 e A5 prontos) | `tools/` e console MCP | Comandos novos com teste e na Ajuda (regra do João) |
| T8 | **Pilares da Lei 4** (6 pontos: CI real CPU-only, golden images por backend, OpenGL estável, glTF skinning e animação, animação): plano aprovado, sem fechamento | planos/28, processos/050 | CI, `tests/` | Cada ponto com critério objetivo do plano 28 |
| T9 | **Backlog Presente de Natal**: PN-12 (ponteiro para 045), PN-14, PN-16, PN-19, PN-20 (Etapa 2 do 085), PN-18 (reaberto em 115, ver FISICA_IA), PN-21 (ver MOBILE) | planos/PRESENTE_DE_NATAL, processos/085 (finalizado) | — | Cada PN com a sua prova |

## 2. Origens classificadas

| Documento | Classe | Nota |
|---|---|---|
| processos/002 | QUASE | T1 |
| processos/050 | ATIVO | Aprovado no plano. T8 |
| processos/114 | ATIVO | Devolvido. T3 |
| flow/005 | ATIVO | T4 |
| planos/00 | ATIVO (índice) | Só links e pointer para os ATIVOS. Divergência na seção 3 |
| planos/01 | ATIVO | T2 |
| planos/05 | ATIVO | T5 |
| planos/10 | ATIVO | T6 (ossos e animação) |
| planos/11 | ATIVO | T7 |
| planos/14 | ATIVO (ordem) | Fila geral. Não editado além dos links |
| planos/28 | ATIVO | T8 |
| planos/PRESENTE_DE_NATAL | ATIVO (backlog) | T9 |
| planos/MODELO_DE_PLANO | ATIVO (referência) | Modelo; não move |
| arch/ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI | ATIVO (referência) | Análise arquitetural do editor e SpriteUI; não move |
| arch/DESCOBERTAS | ATIVO (vivo) | Registro de descobertas do Arch |
| arch/LIVRO_DO_ARCH | ATIVO (índice) | Registro do Arch |

## 3. Divergências encontradas (documentos desatualizados)

- Plano 00, §2.1 (29/12) diz que `editor_state.hpp` tem 1.995 linhas e `gpu_renderer.hpp` tem 2.001. Hoje `wc -l` dá 1.200 e 1.157. O processo 051 e a lista do Juiz registram 1.193 e 1.133 como concluído. Os números de 1.200 e 1.157 foram lidos agora; a diferença com 1.193 e 1.133 não foi explicada. Nenhum dos dois passa de 1.200, mas o número exato precisa ser confirmado pela regra da Lei 13.
- Plano 14, ficha H6 e item I: diz que o glTF ignora ossos e animações. Ver T6.

## 4. Não verificado

- Os arquivos do Mesh Editor (T1), de assets (T4) e de exportação (T5) não foram localizados por símbolo nesta varredura.
