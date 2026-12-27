# Processo 008 — Editor: abrir, salvar, desfazer e sair

Aberto em 24/12/2026. Commit-base `39955c9` mais as mudanças locais, sem commit.

## 1. Pedido do João

"o que o juiz ainda não fez auditoria? manda ele analisar os codigos de funcionamento do editor"

## 2. Réu

- `apps/editor/undo.hpp`, `editor_persistence.hpp`, `project.hpp` (cena: linhas 940 a 1.108), `project_watch.hpp`, `scenes_ops.hpp`, `editor_menu_controller.hpp`.
- `apps/editor/editor_state.hpp`, só `saveScene`, `openScene`, `setScenePreset`, `newScene` (1.560 a 1.634) e `captureState` até `redo` (perto de 3.480 a 3.505).
- `apps/editor/main.cpp`, só a abertura da primeira cena (perto de 450) e a saída (perto de 2.184).

Fora: o que acontece dentro do Play ([009](009_EDITOR_PLAY.md)), Mesh Editor, Sprite Editor, janela Assets e MCP. Defeito visto ali é denúncia.

## 3. Provas

- **P1.** Cópia do projeto de física fora do repositório, cena "3 Carro", editor atual (build 27): Play, 3 segundos, salvar. No arquivo, 10 de 51 objetos mudaram; as quatro rodas perderam o pai (`1` → nenhum) e as caixas ficaram onde caíram.
- **P2.** Programa fora do repositório com o `undo.hpp` real: cena de 1 MB, 40 vezes "editar e desfazer", depois 4 edições. `undoCount()` dá **0** depois de cada uma das 4.
- As demais são por leitura.

## 4. Acusações

| # | Acusação | Prova |
|---|---|---|
| A1 | Salvar com o Play ligado grava o estado do jogo por cima da cena | P1. `saveScene` não olha `playing` |
| A2 | Fechar o editor com o Play ligado faz o mesmo, sem o usuário pedir para salvar | `main.cpp:2184` salva e só na linha seguinte chama `stopPlay`; `requestQuit` não para o Play. Por leitura; mesmo `saveScene` de P1 |
| A3 | O desfazer se esvazia sozinho e não volta até reabrir a cena | P2. `commit` limpa o refazer sem descontar o tamanho dele de `bytes_`; passando de 16 MB, `trim` apaga tudo a cada edição |
| A4 | Se salvar falha (disco cheio, arquivo protegido), trocar de cena, criar cena ou trocar de projeto descarta o trabalho assim mesmo | `openScene`, `newScene` e `switchProject` ignoram o retorno de `saveScene` |
| A5 | Projeto cuja cena está ilegível abre com uma cena padrão chamada "Main" e a grava. Se a ilegível era a "Main", ela é apagada | `main.cpp`, abertura: o último `else` roda também quando `openScene` falha, e não só quando não há cenas |
| A6 | Falha ao gravar `editor_settings.json` é engolida | `saveSettings` devolve `void`, apaga o temporário e não avisa |
| A7 | Uma função de `main.cpp` tem 2.057 linhas, e `openScene` misturam regra de salvar com o laço | lei 13; plano 19 |

## 5. Leis em jogo

1, 13, 14, 23, 37, 38, 39, 47, 56, 136, 140. O Juiz pode acrescentar outras.

## 6. Defesa

- A gravação da cena é atômica: temporário e troca (`writeTextFile`).
- A versão do arquivo é conferida antes de limpar a cena aberta.
- ~~Ao ligar o Play, a cena de antes já é gravada em `<cena>.recovery.scene.json`.~~ **Falso**, apontado pelo Juiz e confirmado: o vigia guarda o texto na memória e só grava se um script travar.
- A7 tem dono e ordem no [plano 19](../planos/19_PLANO_DIVISAO_DE_ARQUIVOS_E_REVISAO_DAS_LEIS.md). Não se repete aqui.

## 7. Plano (é isto que se julga)

**Dono:** quem coordena. Entra no próximo build. Cada passo se desfaz sozinho.

| Passo | O que muda | Aceite |
|---|---|---|
| 1 (A1, A2) | Com o Play ligado, `saveScene` grava as entidades de `play.snapshot`, a cena de antes do Play, pela função que já existe (`sceneFileText`). Um lugar só: Ctrl+S, menu, MCP, renomear asset e saída passam por ele | Teste no Play: salvar e comparar com o arquivo de antes, mesmos objetos, pais e posições. Falha hoje |
| 2 (A3) | `UndoStack` desconta o que sai do refazer. `rebase` e `reset` seguem com a conta certa | Teste de P2: depois das 4 edições, `undoCount()` é 4 ou mais. Falha hoje |
| 3 (A4) | `openScene`, `newScene` e `switchProject` param e avisam quando salvar falha; a cena aberta continua aberta. `switchProject` confere a pasta antes de salvar | Teste com o arquivo da cena protegido contra escrita: `openScene` devolve falso, a cena e os objetos continuam. Falha hoje |
| 4 (A5) | Cena ilegível nunca é regravada: tenta as outras cenas; se nenhuma abre, cria uma com nome livre e avisa com código `TOOL` | Teste com um projeto cuja única cena é um JSON quebrado: o arquivo quebrado fica igual, byte a byte. Falha hoje |
| 5 (A6) | `saveSettings` devolve se gravou; quem chama avisa uma vez | Teste com destino protegido |

## 8. Não verificado

- A2 e A4 a A6 na tela.
- Se a cena `.recovery` aparece para o usuário e se alguém a apaga.
- Linux e macOS.

## 9. Quem pode editar

**Ninguém.** O Juiz lê, julga e devolve a sentença no texto da resposta. Sem compilar, sem git que mude algo, sem abrir o editor e sem criar arquivo em lugar nenhum: outro trabalho está sendo escrito na mesma pasta.

## 10. Perguntas ao Juiz

1. A1 a A6 procedem? Confira no código, não nos autos.
2. Há outro caminho que perde ou estraga trabalho e que os autos não citam? Só com arquivo, linha e a entrada que provoca. Comece por `loadSceneFile`, `renameTagInSceneFiles`, `setScenePreset` e `UndoStack::redo`.
3. O passo 1 é seguro? O que mais `saveScene` grava além das entidades (malha, Narrative, código da cena) e muda durante o Play?
4. O plano tem lacuna? Se tiver, escreva a frase que a fecha.

## 11. Sentença (24/12/2026)

**REPROVADO**, código e plano. A1 a A6 procedem. Leis violadas: 13 (pelo plano, que editava `editor_state.hpp`), 37, 38 e 136.

O Juiz achou quatro coisas que os autos não citavam:

| Achado | Conferência | Destino |
|---|---|---|
| Trocar de projeto gravava a cena do projeto antigo dentro do novo | Confirmado por leitura | BUG-295, corrigido |
| A "Main" boa era trocada pela cena padrão quando a cena pedida falhava | Reproduzido no editor antigo: `Intro` quebrada e `Main` boa; a soma de `Main` mudou | BUG-296, corrigido |
| A defesa sobre `.recovery` é falsa | Confirmado | Defesa riscada na seção 6 |
| Caminho de Narrative com mais de 160 letras é apagado ao abrir | Confirmado por leitura | BUG-311, aberto |

## 12. O que foi feito

| Passo | Situação |
|---|---|
| 1 (A1, A2) | Feito. No Play, `saveScene` grava a cena de antes. As configurações da cena (luz, física) vão como estão na hora, porque o Stop também não as desfaz |
| 2 (A3) | Feito. O desfazer também passou a guardar pelo menos um passo em cena maior que o limite de 16 MB |
| 3 (A4) | Feito para trocar, criar e renomear cena e para trocar de projeto. **Falta a saída do editor:** BUG-298 |
| 4 (A5) | Feito em `openFirstScene`, usada na abertura e na troca de projeto. Sem cena que abra, cria `Main_2` |
| 5 (A6) | **Não feito:** BUG-299 |

Salvar, abrir e criar cenas saíram de `editor_state.hpp` para `editor_scene_file.cpp`. O erro de gravação tem código `TOOL-E007` e o caminho. Testes: `selftest_scene_file.hpp`.

**Não resolvido:** cena acima de 8 MB não abre, mas é gravada (BUG-312, por leitura); malha editada no Mesh Editor durante o Play grava o arquivo da malha, mas a cena salva não aponta para ele se o nome mudou.

## 13. Atualização para julgamento de fechamento (25/12/2026)

Conferência do código vivo antes de reenviar ao Juiz:

| Item | Estado real encontrado no código (25/12/2026) | Prova |
|---|---|---|
| BUG-298 (falha ao salvar na saída) | **Implementado e com teste escrito** | `apps/editor/editor_quit.hpp:17-41` (`closeSaving`, `stepQuit`, `finishQuit`); `apps/editor/main.cpp:1247,1287,2177`; teste `runQuitChecks` em `apps/editor/selftest_scene_file.hpp:97-125` |
| BUG-299 (`saveSettings` retorna `bool` e avisa) | **Implementado; falta teste de falha** | `apps/editor/editor_persistence.hpp:41-104` retorna `bool`, escreve `ed.statusLine` e reporta `TOOL-W174` uma vez por sequência de falhas. Os chamadores (`editor_quit.hpp:23`, `main.cpp:388,1513`) não checam o retorno, confiando no aviso interno |
| BUG-311 (caminho longo de `narrative`) | **Implementado e com teste escrito** | `apps/editor/project.hpp:717,1065,1143` usa `std::string`; teste `runSceneRoundTripChecks` em `apps/editor/selftest_scene_file.hpp:43-48` grava e reabre caminho de 170+ chars |
| BUG-312 (cena > 8 MB) | **Implementado e com teste escrito** | `apps/editor/selftest_scene_file.hpp:33-41,72-74` testa cena de 17 MB |

### Plano de fechamento proposto ao Juiz (v2 — lacunas da sentença de 25/12 fechadas)

1. **BUG-298 (`apps/editor/editor_quit.hpp:18-24`, `closeSaving`):** guardar `ed.statusLine` quando `!ok` antes de chamar `saveSettings(ed)` e restaurá-la depois, garantindo que o modal de `stepQuit` (`:35`) nunca perca o erro/caminho da cena ou do arquivo de sprite quando `saveSettings` também falha.
   - Nota aceita pelo Juiz: ignorar o retorno de `saveSettings` quando a cena/sprite salvaram é o comportamento desejado (`editor_settings.json` é preferência local, já reporta `TOOL-W174`).
2. **BUG-299 (`apps/editor/selftest_scene_file.hpp`):** adicionar teste obrigatório `runSaveSettingsChecks(ed, tmp, check)` em pasta temporária (salvando e restaurando `fs::current_path` com guarda RAII, bloqueando escrita com um diretório chamado `editor_settings.json`), provando:
   - (a) 1ª falha retorna `false`, preenche `ed.statusLine` e emite `TOOL-W174`;
   - (b) 2ª falha seguida retorna `false` sem repetir `TOOL-W174`;
   - (c) após remover o bloqueio, `saveSettings(ed)` retorna `true` (reativando o aviso para falhas futuras).
3. **BUG-311 e BUG-312:** já implementados e com testes em `selftest_scene_file.hpp:33-49,72-75`.
4. **Arquivos liberados após `APROVADO`:** `apps/editor/editor_quit.hpp`, `apps/editor/selftest_scene_file.hpp` (`apps/editor/editor_persistence.hpp` somente se o teste revelar bug real; `apps/editor/main.cpp` NÃO será tocado — Lei 13).
5. **Leis aplicáveis:** 1, 13, 14, 34, 37, 38, 47, 56, 59, 136.
6. **Critérios de aceite:** zero lacuna nos 4 bugs; todas as funções <= 80 linhas; `python tools/leis/check_laws.py` sai com 0.
7. **Não verificado:** compilação e execução do `ToolEditor --selftest` (proibição explícita de build automático neste ciclo; fica para o build manual pós-relatório).
8. **Denúncias fora deste lote (registradas para processo futuro):** `apps/editor/theme.hpp:69-78` (`Theme::save` sem `.tmp + rename + flush`) e `apps/editor/editor_menu_controller.hpp:175-180` (`Command::SaveProject` ignora retorno de `ed.saveScene()`).
9. **Como reverter:** desfazer somente as linhas alteradas em `apps/editor/editor_quit.hpp` e `apps/editor/selftest_scene_file.hpp`.

