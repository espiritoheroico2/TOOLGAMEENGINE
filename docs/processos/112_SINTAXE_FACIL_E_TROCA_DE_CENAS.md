# Processo 112: sintaxe fácil e troca de cenas

**Aberto em:** 30/12/2026. **Commit-base:** `ba3eedf`. **Situação:** aguardando sentença; nada implementado.
**Plano julgado:** [`docs/flow/019_SINTAXE_FACIL_E_TROCA_DE_CENAS.md`](../flow/019_SINTAXE_FACIL_E_TROCA_DE_CENAS.md).

## O que o João pediu
- Sintaxe mais curta para os scripts, sem perder desempenho, com a forma crua ainda disponível.
- Troca de cenas durante o jogo: por nome ou id, com carga em segundo plano.
- Fade nativo, sem Canvas, **opcional**: "não pode ser obrigatorio, mas sugestivo". Uma animação do usuário pode ficar no lugar.
- Imagem com música, ou uma cena pequena (minigame), durante a carga. O minigame pode ficar pronto antes.
- Teste no Pong 3D novo: câmera lateral, cenas de menu e jogo, botões do Canvas por script.

## Fatos conferidos no código por quem coordena
1. `Editor::openScene` encerra o Play e salva a cena (`editor_scene_file.cpp:39-44`). Não serve durante o jogo.
2. `stopPlay` devolve a cena com `restorePlaySnapshot`, que destrói todos os objetos e recria os do retrato. Logo, o Stop funciona mesmo depois de trocar de cena, desde que o `sceneInfo` inicial também volte.
3. `saveScene` durante o Play grava o retrato no arquivo de `sceneInfo.name`. **Risco:** se a troca mudar só o `sceneInfo`, salvar grava os objetos da cena A no arquivo da cena B.
4. `loadSceneFile` lê para qualquer `tool::Scene`, então a leitura pode ir para outra thread numa cena própria.
5. `AssetLib` não tem trava: só a thread principal pode mexer nela. A outra thread importa para dados próprios e a principal guarda o resultado.
6. `ScriptHost::open` compila os scripts em paralelo e espera. Compilar antes, em segundo plano, deixa a DLL pronta no cache.

## Decisões de quem coordena, além do plano
- A carga em segundo plano (fase 2 do plano) entra já nesta leva: sem ela o minigame engasga e o pedido não é atendido.
- Durante o Play, o salvamento usa o `sceneInfo` guardado no `startPlay` (fato 3), com teste próprio.
- O estado fica em arquivo novo, `apps/editor/scene_flow.{hpp,cpp}`.

## Perguntas ao Juiz
1. O plano tem lacuna que impeça programar?
2. A máquina de estados cobre Stop, cena inexistente, pedido repetido e pedido durante o fade?
3. Os testes propostos bastam para as leis 47 e 56?
4. Alguma lei é violada pelas decisões acima?

## Sentença

PROCESSO 112 — sintaxe fácil e troca de cenas (plano 019)
SENTENÇA: REPROVADO

O rito do Juiz não tem "aprovado com condições": lacuna conhecida é reprovação. As condições abaixo são o que resolve.

LEIS:
- 13: cumprida. `apps/editor/editor_state.hpp` tem 1.196 linhas (wc -l). O plano põe o estado em `play_runtime.hpp` (389 linhas). Condição: nada novo entra em `editor_state.hpp`.
- 47 e 56: lacuna. Os testes existem na lista, mas não cobrem os riscos da seção C (condição 6).
- 136: violada no texto. O plano não diz o que acontece se a carga em segundo plano ou a mini cena falhar em Pedido, Espera ou Cobrindo. Sem caminho escrito, a falha pode ser engolida (condição 7).
- 74: cumprida no texto (medir antes e depois). A medição ainda não existe; é de etapa, não lacuna.
- Regra do João (fade, imagem, música e minigame opcionais): cumprida. Sem opções a troca é direta; `Fade` é campo opcional.

PROVAS DOS 6 FATOS (conferidos agora):
1. Confirmado. `editor_scene_file.cpp:39-43`: `openScene` chama `stopPlay()` (linha 41) e `saveScene()` (linha 43).
2. Parcial. `editor_play_lifecycle.cpp:107` chama `restorePlaySnapshot`. Mas `stopPlay` (linhas 96-118) não toca em `sceneInfo`, config nem narrativa. A premissa "volta se o sceneInfo inicial também voltar" exige um passo que o plano não escreve. Corpo de `restorePlaySnapshot` não lido.
3. Confirmado. `editor_scene_file.cpp:16-25`: `saveScene` grava `play.snapshotJson()` no caminho de `sceneInfo.name`. O risco é real.
4. Confirmado, com linha corrigida. `loadSceneFile` está em `apps/editor/project.hpp:1108` (o plano diz 1114). Chama `tool::logError` em erro.
5. Confirmado. `project.hpp:134` `class AssetLib` sem mutex. Textura já usa `std::async` em `project.hpp:501`.
6. Parcial. Flags em `script_compiler.hpp:244-248` e lista da chave em `:250` conferidas. Não está no plano: `BuildSlot` (`script_compiler.hpp:213-228`) já impede dois builds da mesma chave ao mesmo tempo. `ScriptHost::open` não foi lido; `script_host.hpp:173` chama `compileMany`.

PERGUNTAS À DEFESA:
1. Há lacuna que impede programar? Sim. Condições 1 a 5.
2. A máquina cobre Stop, cena inexistente, pedido repetido e pedido durante fade? Não por completo. Stop: cobre, mas não restaura `sceneInfo`, config nem narrativa (fato 2). Cena inexistente: só na troca direta; não há linha para alvo que falha em Pedido ou Espera. Pedido repetido: a regra "Durante Cobrindo/Entrando: entra na fila" contradiz "vale o último" e não diz o tamanho da fila. Pedido durante fade: sem linha para novo `loadScene` com `.miniScene` ou `.image` em Espera. `changeSceneOnLoad()` sem pedido, `sceneReady()` e `sceneProgress()` sem pedido, e pausa do editor no meio da troca não estão definidos.
3. Os testes bastam? Não. Faltam: corrida entre carga e Stop; alvo que falha; `.recovery` depois da troca (`editor_play_lifecycle.cpp:59` usa o nome de `sceneInfo`); Ctrl+S no Play depois da troca (qual arquivo recebe o quê); narrativa aberta com edição não salva; cache do `easy.hpp` (mudar o cabeçalho tem de recompilar, `script_compiler.hpp:250`); script com ABI 12 num host ABI 13.
4. Alguma lei é violada? Lei 136, no caso da falha sem caminho (pergunta 2). A decisão "salvar usa o sceneInfo do startPlay" conflita com a seção C: narrativa, config e scripts da cena nova saem de `sceneInfo`. Se ele não muda, a cena B roda com a narrativa de A. É lacuna de desenho, não lei numerada.

CONDIÇÕES (todas no plano v2 antes de programar):
1. Separar dois campos: `sceneInfo` da cena atual (narrativa, config, scripts) e o nome da cena do retrato, guardado no `startPlay`, usado só pelo salvamento. Dizer o que Ctrl+S faz no Play depois da troca: gravar em A ou recusar com aviso. Teste vermelho: troca A para B, Play lê a narrativa de B, Ctrl+S não grava A dentro de B.
2. Stop restaura, do `startPlay`, nome da cena, `sceneInfo`, config, narrativa e o arquivo `.recovery`. Teste vermelho em cada estado.
3. Completar a tabela de estados: Pedido para Parado quando o alvo falha; novo pedido de mini cena ou imagem em Espera; Cobrindo/Entrando com "vale o último" ou fila de tamanho 1 (escolher um); `changeSceneOnLoad()` sem pedido; `sceneReady()` e `sceneProgress()` sem pedido; editor pausado no meio da troca.
4. Escrever quem cria a `tool::Scene` em segundo plano, como o resultado volta à thread principal e o que o Stop faz com carga em andamento (resultado descartado; a thread não é cancelada). Regra: `AssetLib` só na thread principal (fato 5).
5. Antes da etapa 3: provar por leitura e teste que o log é seguro em thread (`tool::logError`, `tool::logWarn`, usados por `loadSceneFile` e `compileCppToDll`). Hoje está como "não verificado".
6. Acrescentar os testes da pergunta 3, cada um vermelho antes (leis 47 e 56).
7. Falha de carga e de mini cena: erro com código e contexto (`TOOL-S014` ou outro), cena atual continua jogável, nada engolido (lei 136).
8. Resolver a contradição: `setCanvasText` (`text`) está na etapa 1 e na ABI 13 (etapa 2). Dizer a ordem dos campos novos antes de `structSize` (`native_script_api.hpp:116`), o novo `apiVersion` (linha 41) e o teste de script ABI 12.
9. Regra da variável: na troca, variável que já existe vence sobre o valor inicial do grafo (`scene_logic.cpp:150` e `:158`). Teste vermelho.
10. Corrigir citações: `project.hpp:1108`; `engine/input/include/tool/input/input_map.hpp:62` (não `apps/editor`). Dizer o caminho do Pong 3D (não achei no repositório). Sem isso, a contagem 191 para 142 fica sem prova.

NÃO VERIFICADO: corpo de `restorePlaySnapshot`; corpo de `ScriptHost::open`; segurança do log em thread; se a exportação leva `sceneOrder`; Pong 3D e as contagens de linhas; `capa.png` e `espera.wav`; desenho do fade. Nenhum build ou teste foi rodado.

DENÚNCIAS FORA DO PROCESSO:
- `docs/processos/LIVRO_DO_JUIZ.md`, linha do processo 058, diz que `editor_state.hpp` ficou com 1.995L; hoje o arquivo tem 1.196 linhas. Quem coordena confere qual número está certo.

COMO REVERTER: nada foi alterado no código, no plano nem no git. Para reabrir, plano 019 v2 com as condições 1 a 10 e novos autos.

---

SEGUNDA SENTENÇA (plano 019, seção F, versão 2). Lida só a seção F e os trechos que ela cita.
SENTENÇA: REPROVADO

CONDIÇÕES:
1. NÃO RESOLVIDA. F1 diz que Ctrl+S grava só o `home`. O código não faz isso: `saveScene` chama `openSceneNarrative()` antes de gravar (`editor_scene_file.cpp:18`), e essa função troca a narrativa aberta pela de `sceneInfo`, que é a cena que roda (`scene_logic.cpp:112-117`). Se a narrativa de A estiver aberta com edição não salva, ela some. Perda de dados: lacuna nova, aceita por esse motivo.
2. RESOLVIDA. F1 devolve `home` ao `sceneInfo` no Stop; F6.1 cobre Stop em momentos diferentes.
3. RESOLVIDA. F3 cobre alvo que falha, mini cena que falha, pedido novo, `changeSceneOnLoad()` vazio, `sceneReady`/`sceneProgress` e pausa.
4. RESOLVIDA. F2 separa o que cada thread faz; o Stop descarta o resultado sem tocar em nada vivo.
5. NÃO RESOLVIDA. A leitura confirma as travas: `log.hpp:164-178` (`qmu_`) e `debug.hpp:75-78` (`mu_`). Mas F2 diz que "o teste F6.1 exercita" o log, e F6.1 é de cargas com Stop. Não existe teste de log. Exigido antes da etapa 3; não bloqueia as etapas 1 e 2.
6. RESOLVIDA. F6 cobre cache, ABI 12/13, variável `game`, `.recovery`, narrativa de B, troca com Ctrl+S e falhas.
7. RESOLVIDA. F4: `TOOL-S014` com nome, motivo e lista; script que não compila segue a regra de hoje.
8. RESOLVIDA. Ordem conferida: `castPhysics` em `native_script_api.hpp:115`, `structSize` em `:116`, `apiVersion` em `:41`. `text` entrou na etapa 1 junto com a ABI 13.
9. RESOLVIDA. F6.8 é o teste. A regra da variável está na seção C do plano, que o teste exige.
10. NÃO RESOLVIDA. O caminho do Pong 3D foi dado (`Desktop/Pong 3D/Assets/Scripts/Pong.tool.cpp`, 191 linhas, conferido agora). A contagem de 142 linhas segue sem prova, e F7 admite isso. A citação de `input_map` foi corrigida no corpo (linha 18).

LACUNA NOVA (condição 1): Ctrl+S durante a troca. Correção mínima: a gravação com o Play rodando não chama `openSceneNarrative` para a cena que roda; a narrativa só é gravada se for a de `home` e estiver aberta. Teste vermelho: A com narrativa aberta e edição não salva, troca para B, Ctrl+S; o grafo de A continua igual.

PRÉ-REQUISITOS (condições 5 e 10): fecham antes da etapa 3 e da medição. Não bloqueiam as etapas 1 e 2.

VEREDITO: REPROVADO por causa da condição 1. Antes de programar qualquer etapa, fechar a 1 e a sua prova.

NÃO VERIFICADO: corpo de `restorePlaySnapshot`; corpo de `ScriptHost::open`; exportação com `sceneOrder` (o jogo exportado ainda precisa rodar); contagem de 142 linhas.

COMO REVERTER: nada alterado no código, no plano nem no git.

---

TERCEIRA SENTENÇA (plano 019, F1, F2, F6.9, F6.10 e F7). Julgamento só das condições 1, 5 e 10. A prova por teste vem na implementação.
SENTENÇA: APROVADO (plano)

CONDIÇÕES:
1. RESOLVIDA. F1 pula `ensureSceneCode()` e `openSceneNarrative()` em `saveScene` (`editor_scene_file.cpp:18`) quando há `play.home`, e compara com `home.narrative`. O teste F6.10 cobre o caso: A com edição não salva, troca para B, Ctrl+S, o grafo de A e o arquivo de B não mudam.
   AJUSTE DE TEXTO, sem nova rodada: F1 diz que o Narrative em execução "não é tocado", mas `editor_scene_file.cpp:20` dispara o evento "Save" de `narrRun` e chama `syncNarrativeVars` (`scene_logic.cpp:155`). Com `home`, essas duas chamadas também saem. Não verifiquei se um bloco "Save" grava arquivo; por isso o ajuste fica obrigatório no texto de F1 e o F6.10 deve checar que o bloco "Save" da cena que roda não dispara.
5. RESOLVIDA. F2 cita as travas (`log.hpp:164-178`, `debug.hpp:75-78`) e F6.9 é o teste com quatro threads, nos modos direto e assíncrono.
10. RESOLVIDA. Caminho do Pong dado. Contagem medida agora: `Menu.tool.cpp` 11, `Minigame.tool.cpp` 18, `Jogo.tool.cpp` 113 (scratchpad `flow019/`), total 142. A contagem final será a do projeto.

LEIS: nenhuma violada no plano. Lei 136 (falha não some) coberta por F3 e F4.

NÃO VERIFICADO: as travas e o evento "Save" só foram lidos, não executados; corpos de `restorePlaySnapshot` e `ScriptHost::open`; jogo exportado com `sceneOrder`.

COMO REVERTER: nada alterado no código, no plano nem no git.
