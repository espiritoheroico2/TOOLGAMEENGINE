# Processo 127: executável só do jogo para PC (GamePlayer.exe)

Aberto em 31/12/2026. Réu: plano `docs/arch/028_EXPORTACAO_JOGO_PC_GAMEPLAYER.md` (Arch). Prioridade: **urgente**, pedido do João. Trabalho na cópia `bancada/obra`; nada implementado.

## Pedido

"quando a gente exporta o projeto no PC [...] a gente não está exportando o jogo ainda, a gente está exportando o editor com a cópia do projeto. E é uma gambiarra isso daí. Então a ideia era fazer um executável do jogo."

## Fatos conferidos por quem coordena

- `apps/editor/export.hpp`, `exportGame()`: copia o `ToolEditor.exe`, todas as DLLs, `assets/` e a pasta do projeto inteira. A pasta anterior é apagada (`remove_all`) **antes** de conferir se o executável existe.
- `apps/editor/CMakeLists.txt`, linhas 8 a 28: `tool_editor_state` já reúne cena, Play, física, som e desenho; `settings_panel*` e `inspector_panel*` estão nela.
- `playerMode` aparece em 19 linhas.
- `build_apk.py` põe a pasta do projeto inteira no APK, inclusive os `.tool.cpp`: o Android tem o mesmo vazamento de código-fonte.

## Consulta ao Gemini (notebook da MGE, 31/12)

- Godot e Unity usam um executável de jogo pronto que recebe os dados; é o modelo do plano 028.
- Vazamentos comuns que o plano deve testar: `.pdb`, `.cpp`, `.hpp`, `.log`, textos como `C:\Users\` e `ToolEditor` dentro dos binários. Caminho do PDB no executável: opção `/PDBALTPATH:%_PDB%`.
- Windows: ícone, `VERSIONINFO` e manifesto próprios do jogo. Sem assinatura, o SmartScreen pode avisar; assinar é decisão e custo do João.

## Perguntas ao Juiz

1. O plano cumpre o pedido sem gambiarra e sem cópia do laço principal?
2. Cada etapa tem teste que falha antes?
3. A ordem das etapas deixa o editor funcionando em todas elas?
4. A chave do manifesto de scripts (seção 3) é segura quando dois objetos usam o mesmo script com valores diferentes?
5. O teste de vazamento da consulta acima falta no plano. Onde entra?

## Sentença

PROCESSO 127 — 028 (plano) e 029 (complemento)
SENTENÇA: 028 **REPROVADO** no texto recebido; lacunas corrigidas no próprio plano nesta sentença. 029 **REPROVADO** como complemento, sem bloquear a etapa 1 do 028.

Respostas às perguntas:
1. Cumpre, com um esclarecimento feito no texto: `player_main.cpp` não tem laço próprio; o quadro vem de `game_loop.cpp`, usado pelos dois executáveis. Sem cópia do laço.
2. Etapas 1, 2, 3, 6, 7 e 8 têm teste vermelho descrito. Etapas 4 e 8 dependem de comparação de imagem sem método fixado. Etapa 5 é refatoração, com a suíte como prova: aceitável, não é Lei 47.
3. Sim, o editor segue funcionando: `--player` só sai na etapa 8, e a reversão está descrita.
4. Segura, com ressalva provada: a chave é (caminho, valores) e o DLL deriva do texto já com os valores. Dois objetos com valores diferentes geram chaves diferentes. Faltava o teste de dois objetos; incluído na etapa 3.
5. Faltava. Entrou na etapa 6 (`C:\Users\` e `ToolEditor` no binário, `/PDBALTPATH`) e na etapa 7 (pacote sem `.pdb`, `.cpp`, `.hpp`, `.log`, `.ilk`, `.obj`, `.bak`).

LEIS:
- 47 e 56 (teste que falha antes): cumprida nas etapas 1, 3, 6 e 7; a etapa 5 é refatoração. Prova: `028` seção 5.
- 13 (arquivo até 1.200 linhas): parcial. A etapa 2 o trata; `editor_state.hpp` continua no plano.
- 74 (medir antes e depois): cumprida no plano, sem número. Nada foi medido: "não verificado".
- 37, 38, 136 (erro com TOOL-xxx, nunca engolir): cumprida no plano (E300 a E303).
- Dados que faltam: nenhum na 028 após as correções.

CORREÇÕES FEITAS (`docs/arch/028_EXPORTACAO_JOGO_PC_GAMEPLAYER.md`, só texto):
- Etapa 3: teste de dois objetos com o mesmo script e valores diferentes. Antes: não havia; agora está listado como teste que falha antes.
- Etapas 6 e 7: teste de vazamento (`.pdb`, `.cpp`, `.hpp`, `.log`, `.ilk`, `.obj`, `.bak`, `C:\Users\`, `ToolEditor` no binário; `/PDBALTPATH`).
- Seção 1, item 4: a referência à linha 402 de `script_host.hpp` não existe no código; removida.
- Seção 1, item 4: o "parece agrupamento" virou verificação (nenhum arquivo do estado inclui os cabeçalhos dos painéis; lista em `CMakeLists.txt:25-28`).
- Seção 6: "script anexado em execução" conferido: `console_script_cmds.cpp:55,83` recusa com Play; cópias de Play herdam a chave do molde (`editor_scripts.cpp:345-358`).
- Nenhum teste foi escrito nem rodado: a sentença é de texto. Nenhuma linha de código foi tocada.

LACUNAS que impedem a etapa 1: nenhuma após as correções acima. Etapa 1 pode começar quando quem coordena confirmar a releitura.

LACUNAS do 029 (não bloqueiam a etapa 1 do 028):
- Seção 2 (certificado): nenhum teste. Falta: exportação sem `.pfx` sai marcada como não assinada; `.pfx` de teste assina e o `signtool verify` passa; senha não aparece em `project.json` nem no pacote.
- Seção 3 (Linux): nenhum teste. Falta: AppImage roda em máquina limpa; `GamePlayer` Linux compila; scripts Linux são `.so`, e a chave do 028 hoje só fala em DLL. Contradição com o 028: o 028 não prevê `.so`; o 029 precisa de uma linha no 028 antes da seção 3.
- Seção 1, item 4 (APIs de fallback): sem teste.
- Seção 1: a opção de PDB está no 029 como etapa posterior; o 028 agora a põe na etapa 6. Resolvido: o 028 é a fonte, o 029 deve apontar para ela.
- Ordem: o 029 manda seguir "etapas 1 a 7 do 028" antes da seção 1; isso está coerente.

NÃO VERIFICADO:
- Build e teste de qualquer etapa (nada compilado, por restrição).
- A linha `selftest_project.cpp ~842` citada na etapa 1 (não conferida).
- Que `/PDBALTPATH` e `/d1trimfile` (ou `/pathmap`) existem neste MSVC (029 pede confirmar na documentação).
- Que o `spv_dxcompiler.dll` do 029 pede as três DLLs do VC (tabela de importações não reproduzida nesta sentença).
- Os 124 caminhos `C:\Users\` e a contagem de 19 linhas com `playerMode`.
- O comportamento de `game_loop.cpp` (arquivo novo, ainda não existe).

DENÚNCIAS FORA DO PROCESSO:
- Plano 028 seção 4 cita `tools/android/build_apk.py` sem teste de chave: fora deste processo.
- `Projeto Final` com DLLs vazias na cópia: já anotado no 028 como não conferido.

COMO REVERTER: apagar as linhas acrescidas no 028 (etapas 3, 6 e 7; seção 1 item 4; seção 6) e restaurar a versão anterior do arquivo. Nada de código foi tocado.
