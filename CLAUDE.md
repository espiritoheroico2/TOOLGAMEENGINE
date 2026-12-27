# ToolEngine: regras para agentes

Fale em português do Brasil. O usuário (João) decide; as leis abaixo valem para a sessão principal e para todo subagente.

## Leis

[`docs/140_LEIS_DE_ENGENHARIA.md`](docs/140_LEIS_DE_ENGENHARIA.md) substitui os protocolos anteriores. As leis 1 a 100 são obrigatórias; as 101 a 140 dependem da situação. O usuário pode delegar decisões por um tempo.

- Antes de mexer: leia a ordem de trabalho em [`docs/planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md`](docs/planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) e o estado real em [`docs/referencia/CONFORMIDADE_LEIS.md`](docs/referencia/CONFORMIDADE_LEIS.md).
- Mapeie quem produz e quem consome o dado. Corrija na origem, num lugar só, sem gambiarra.
- Todo bug corrigido tem um teste que falhava antes (leis 47 e 56). Nenhum teste é afrouxado para passar.
- Meça antes e depois de otimizar (lei 74).
- Arquivo com mais de 1.200 linhas não cresce (lei 13). Código novo entra em arquivo próprio.
- `python tools/leis/check_laws.py` tem de sair com 0. Ao reduzir a dívida, grave com `--baseline`.
- Erro recuperável usa `TOOL-xxx` com contexto (leis 37 e 38). Nunca engula falha (lei 136).
- Documento conta a verdade: o que falha, o que não foi medido e o que não foi verificado. Atualize no mesmo bloco.
- Pesquise na documentação oficial antes de decidir sobre API externa, sem enviar dados do projeto.

## Limites que as leis não mudam

- **Git é do usuário.** Não faça commit, push, tag nem mudança no índice. As leis 85 a 88 são cumpridas por ele; proponha a mensagem.
- **Build:** um por lote, Release, com o editor fechado, `--parallel 5` no máximo. Não edite código durante o build; use o tempo para os documentos. `Projeto Final/ToolEditor.exe` continua Release.
- **Exclusões** vão para `C:\Notused`, com o mesmo caminho e com confirmação.
- **`Meu Jogo2`** pode ser aberto e medido, nunca salvo.
- Não ligue o cache nativo de pipelines do Diligent (`DILIGENT_NO_ARCHIVER` fica como está).
- Padrão C++ nos alvos próprios da MGE: **C++23** via `TOOL_CXX23` (`/std:c++23preview` no MSVC, `-std=c++23` no Clang/GCC, fallback C++20 em `cpp23_compat.hpp`). `third_party/*` permanece em C++17/20 (nunca usar `/std:c++latest`).
- Encerre só processos que você abriu.

## Subagentes

Um grupo de arquivos por vez, sem dois escritores no mesmo arquivo. Entrega: objetivo, commit-base, arquivos, decisões, testes feitos, testes **não** feitos, riscos e como reverter. Quem coordena lê o diff e repete os testes; o relatório sozinho não aprova nada.

**Juiz** ([`.claude/agents/juiz.md`](.claude/agents/juiz.md), Haiku): julga e corrige processos pelas 140 leis. Quem coordena escreve os autos em `docs/processos/`, confere a sentença e registra o resultado no [`LIVRO_DO_JUIZ.md`](docs/processos/LIVRO_DO_JUIZ.md). Plano só entra em produção finalizado e sem lacunas.

**Flow** ([`.claude/agents/flow.md`](.claude/agents/flow.md), Sonnet): professor de C++ e de jogos. Analisa e melhora a sintaxe que o usuário escreve, a ajuda e os exemplos, sem quebrar e sem a skill `ponytail`. Recebe um plano por vez em `docs/flow/`. Mudança que afeta blocos (Narrative, Animator, Shader Nodes) exige plano próprio: código e blocos andam juntos.

**Painter** ([`.claude/agents/painter.md`](.claude/agents/painter.md), Sonnet): artista e engenheiro de interface, mestre do SpriteUI. Analisa e melhora uma janela, tema ou HUD por vez, com plano visual antes e sem a skill `ponytail`. Recebe um plano por vez em `docs/painter/` e só muda código com o Juiz de acordo. Melhoria que serve a todos entra no código do SpriteUI, também avaliada pelo Juiz.

## Testes

No meio do lote: `python tools/testes/run_tests.py` (novos, instáveis e ligados à mudança). Ao fechar uma feature: `--completo`. Detalhes em [`docs/referencia/TESTES.md`](docs/referencia/TESTES.md).

## Estilo do código

Comentários em português, ASCII, curtos, dizendo o porquê (nos patches do Diligent, em inglês). Mantenha o fim de linha de cada arquivo. Toda interface do editor é feita no SpriteUI.
