# 020: Sintaxe intuitiva — arquitetura

**Autor:** Architech. **Data:** 30/12/2026. **Situação:** proposta, versão 5 (lacunas da sentença do Juiz, seção 13; lacunas do Seeker, seção 12; conciliada com o [Flow 020](../flow/020_SINTAXE_INTUITIVA.md) versão 1 e com as decisões do João de 30/12, [processo 113](../processos/113_SINTAXE_INTUITIVA.md)). Nada aqui está implementado.
**Processo:** [113](../processos/113_SINTAXE_INTUITIVA.md). **Par:** Flow 020, dono dos nomes. **Base:** [plano 019](../flow/019_SINTAXE_FACIL_E_TROCA_DE_CENAS.md).

Nomes que não existem hoje vêm do catálogo do Flow e estão marcados como **novo** quando ajuda. Nada foi compilado, executado ou medido para este documento: as afirmações sobre o código vêm de leitura, com `arquivo:linha` (linhas de 30/12/2026, árvore com alterações não commitadas).

---

## 0. Resumo das decisões

1. Três camadas, sem reescrever nada: ABI em C (crua), `tool::Object`, sintaxe intuitiva em cabeçalhos.
2. Grande parte do que o pedido quer já existe **na engine** e não chega ao script. O exemplo mais claro são os dados do contato da colisão.
3. Entre scripts, só trafegam **dados** (recado com número e variáveis declaradas por objeto). O host não guarda ponteiro para código de script.
4. Timers (`after`, `every`) moram **dentro da DLL** do próprio script; o host só pergunta o que venceu.
5. Lista de comandos: um **catálogo com teste de cobertura**, sem gerador de código.
6. Segurança: a engine não consegue isolar um script nativo. O que dá para fazer é avisar, limitar, não engolir falha e pedir confiança antes de executar código que veio de fora.
7. Antes de qualquer função nova vem uma rede de segurança: medição de base e teste de que scripts antigos ainda compilam.
8. Cada salto de ABI é uma etapa: 14 colisão, 15 criação, 16 recados e timers, 17 a 20 interface (E9b a E9e), 21 efeitos (E7). A seção 7 é a **única fonte da verdade** sobre etapas.
9. Decisões do João: confiança por computador (5.1), Canvas em lista com teto de 200 (5.2), salvar e fechar no jogo exportado (5.3).

---

## 1. A corda de hoje

```mermaid
flowchart LR
  S["Script .tool.cpp (DLL)"] -->|"easy.hpp / script.hpp"| A["ABI C, ToolScriptCtx v13"]
  A -->|"leitura direta (lambdas)"| R["Editor: corpo, tag, var, cast, toque, cena"]
  A -->|"escrita: fila Cmd"| Q["ScriptHost::cmds"]
  Q -->|"applyScriptCmds, ate 8 passes"| E["ECS / Newtoon / Canvas / som / particulas"]
  Q -->|"Send"| SE["Editor::sendEvent"]
  SE -->|"mesmo quadro"| S
  SE -->|"narrPending: quadro seguinte"| N["Narrative runtime"]
  N -->|"emit: mesmo quadro"| S
  N <-->|"variaveis do jogo"| V[("ed.vars")]
  V <--> A
  UI["Canvas do jogo"] -->|"so clique: evento de texto"| S
  UI -->|"clique"| N
  P["Newtoon: CollisionEvent com ponto, normal, impacto, trigger"] -->|"BodyContact: so quem, com quem, entrou/saiu"| S
  M["MCP / Console"] -->|"arquivo .tool.cpp, comandos"| E
```

### 1.1 Ordem no quadro (conferida)

`Editor::tickPlay` (`apps/editor/editor_play_lifecycle.cpp:173`): entrada, IA (`wbAi`), eventos de UI, `tickNarrative`, `deliverUiEvents`, `tickScripts`, spawners/movers/animações, `stepPlay` (física, depois `deliverContacts`, `editor_play.cpp:494-498`), troca de cena por último.

**Eventos não chegam sempre no quadro seguinte:**

| Caminho | Quando chega | Onde |
|---|---|---|
| Script → script (`send`) | mesmo quadro, depois que quem enviou termina | `script_host.hpp:495-502`, `editor_scripts.cpp:477-488`, `scene_logic.cpp:274-286` |
| Script → Narrative | quadro seguinte | `scene_logic.cpp:284`, `scene_logic.cpp:173` |
| Narrative `emit` → script | mesmo quadro | `scene_logic.cpp:178-197` |
| Clique do Canvas → script e Narrative | mesmo quadro | `editor_play_lifecycle.cpp:180-186` |
| Contato → `ON_EVENT` | mesmo quadro, **depois** do `ON_UPDATE` | `editor_play.cpp:498` |
| Variável escrita pelo script → Narrative | quadro seguinte | `tickNarrative` roda antes de `tickScripts` |

Consequência para a ajuda: "o último objeto em que encostei", lido em `ON_UPDATE`, é o do passo de física do quadro anterior.

**Objeto desativado não recebe nada:** `scriptCall` sai cedo se o objeto tem `Inactive` (`editor_scripts.cpp:283`): nem `ON_UPDATE`, nem evento. Já `findByTag` **conta** o desativado, porque só pula os dormentes (`editor_scripts.cpp`, `readTagged`): o molde escondido entraria em `count`.

### 1.2 O que a engine tem e o script não recebe

| Assunto | O script tem hoje | A engine tem e não entrega | Falta de verdade |
|---|---|---|---|
| Física, corpos | velocidade, impulso, `grounded`, motor, carro, voo, ragdoll | — | força contínua, gravidade por corpo (não verifiquei o Newtoon) |
| Colisão e gatilho | texto `enter:Nome` / `exit:Nome` (`editor_scripts.cpp:147-161`) | ponto, normal, impacto e gatilho (`newtoon_types.hpp:63-70`, `newtoon_2d.hpp:43-50`); `bodyContacts` descarta (`physics2d_events.hpp:11-30`) | referência exata de quem bateu |
| Raycast e casts | completo, ABI 12 | — | acertar todos, filtro por tag |
| Criar e destruir | `spawnCopy` cru e `destroy` | — | forma fácil e a referência da cópia |
| Ler outro objeto | — na camada C++ | `lookupPos` e `getParam` na ABI, sem uso em `tool::Object` | — |
| Componentes | nada | `CmdKind::AddComp/RemoveComp` é aplicado (`editor_scripts.cpp:380`) mas **nenhum callback enfileira** | função na ABI |
| Partículas | ligar e desligar | `Burst` e `Stop` (`components.hpp:416-430`) | — |
| Canvas → script | só o clique (`editor_view_panels.cpp:37`) e variáveis | estado dos elementos (`canvas_model.hpp:31-60`) | leitura; controles com valor |
| Script → Canvas | visível, texto de um elemento (`scene_flow.cpp:294-307`) | cor, valor, posição, imagem | criar elemento; `kMaxUi = 16` (`canvas_model.hpp:62`) |
| SpriteUI | nada | — | o modelo do Canvas mora em `apps/editor` |
| Sprites | tocar, virar, velocidade, clipe atual | — | aviso de fim de clipe |
| Malhas | cor e 4 propriedades de material | edição de malha vive no editor | API de malha em biblioteca |
| IA | nada | agentes de trânsito (`engine/ai`, `wb_ai_runtime.hpp`) | caminho com desvio |
| Cenas | carregar, trocar, progresso (ABI 13) | — | — |
| Som | tocar e parar | — | volume, repetição de arquivo (não verifiquei o `PrincipiaSound`) |
| Entrada | ações, eixos, teclas, toques | — | — |
| MCP | arquivos, comandos de cena/objeto, `play`, `stop` | — | listar a sintaxe disponível |

---

## 2. Camadas

| Camada | Arquivo | Quem usa | Regra |
|---|---|---|---|
| 0. ABI em C | `engine/core/include/tool/core/native_script_api.hpp` | o host e as camadas de cima | só tipos C; campos só são acrescentados |
| 1. `tool::Object` | `script.hpp`, `script_physics.hpp`, `script_state.hpp` | código C++ completo | sem alocação; um método por capacidade |
| 2. Intuitiva | `easy.hpp` | criador de jogos | açúcar sobre a camada 1; pode exportar funções opcionais que o host procura |

**Onde nasce cada recurso** (biblioteca dona):

- Contato, força, consulta: **Newtoon** produz o dado; o editor só o traduz para a ABI.
- Elementos e widgets reutilizáveis: **SpriteUI**. O Canvas do jogo hoje é do editor (`canvas_model.hpp`); mover o modelo para `engine/canvas` é um plano próprio.
- Partículas: `engine/particles`. Som: áudio da engine. Caminho com desvio e edição de malha: biblioteca na `engine/`, cada uma com plano próprio.
- LightPrism: nada nesta leva.

### 2.1 Divisão de `easy.hpp`

Hoje tem 145 linhas. Com o catálogo do Flow passa bastante de 300, então a divisão começa na etapa E3a, mantendo `easy.hpp` como único `#include`:

```
tool/core/easy.hpp              guarda-chuva + macros ON_*
tool/core/easy/base.hpp         Frame, Me, Event, obj, my, print
tool/core/easy/input.hpp
tool/core/easy/objects.hpp      pos, exists, tagged, spawn, make, var, recados
tool/core/easy/physics.hpp      body.move/jump, Hit, casts
tool/core/easy/ai.hpp           chase, flee, patrol, lookAt, sees
tool/core/easy/canvas.hpp       show, text, ui
tool/core/easy/time.hpp         Timer, after, every, cancel
tool/core/easy/scene.hpp
```

**Armadilha obrigatória:** a chave do cache de DLL lista os cabeçalhos **à mão** (`script_compiler.hpp:233-286`). Arquivo novo fora da lista = script rodando com DLL velha, sem aviso. A E0 passa a varrer a pasta `tool/core` (com subpastas).

### 2.2 Tempo de compilação de um script

Não medido. O que pesa hoje é `<memory>` e `<unordered_map>` (`script_state.hpp`). Regra: a camada 2 não inclui `<string>`, `<vector>`, `<functional>`, `<format>` nem `<windows.h>`. Medição: `cl /Bt+` num script de referência de 100 linhas, antes e depois de cada etapa; limite **+10% ou +150 ms**, o que for menor. Como o `print` recebe poucos tipos (texto, número, posição), são sobrecargas simples, sem `<format>`.

### 2.3 Versão da API e nomes

- Campos novos entram antes de `structSize`, um número de versão por etapa; a camada 1 testa `apiVersion` antes de chamar (`script.hpp:66-72`).
- O próprio `structSize` **muda de posição** a cada versão; nenhum código o lê hoje. **Novo:** teste com `offsetof` congelando a posição dos campos antigos.
- Exportações opcionais novas (`ToolScript_OnHit`, `ToolScript_OnLeave`, `ToolScript_DueTimer`) seguem o padrão do `ToolScript_Cleanup`: script antigo não as tem.
- **Nomes curtos globais** (`spawn`, `every`, `print`): script antigo não inclui `easy.hpp`, que é novo e opcional, então não é afetado. Detalhe em 11.9.
- **DLL exportada antiga não vale em engine com outra versão da ABI.** O nome da DLL vem de `scriptSourceHash`, que mistura a versão (`script_compiler.hpp:119-127`), e o host recusa versão exportada diferente (`script_host.hpp:221-231`). Cada versão nova da engine exige **exportar o jogo de novo**.

---

## 3. Uma lista única de comandos (script, Narrative e MCP)

Hoje há três vocabulários: a ABI (cerca de 40 ponteiros de função), os nós do Narrative (`narrative_codegen.hpp:287-377`) e o registro do Console/MCP (`console_cmd.hpp:306-409`, cerca de 107 registros em `apps/editor`).

| Opção | O que é | Custo | Problema |
|---|---|---|---|
| A. Definição única gerando código | um `.def` gera ABI, camada 2, nós, comandos e ajuda | alto | os comandos do console operam na **cena de edição**, com texto e permissão; os do script operam **no Play**, tipados e a cada quadro |
| B. Catálogo + teste de cobertura | tabela versionada: verbo, assinatura C++, nó do Narrative ou "sem nó", comando MCP ou "sem comando", ajuda EN/PT, versão da ABI | baixo | mantida à mão, mas o teste falha quando fica desatualizada |

**Recomendo B.** O teste percorre os campos de `ToolScriptCtx`, os tipos de nó e o registro de comandos. O MCP ganha `script.api` (**novo**), que devolve o catálogo em JSON. Os comandos que o Flow pede (`obj.spawn`, `play.load_scene`, `ui.add`, número no `script.send_event`) usam o mesmo verbo do script. O script **nunca** passa pelo parser de texto do console.

---

## 4. Desempenho

### 4.1 Custos escondidos

| Forma fácil | Custo | Solução |
|---|---|---|
| `obj("Nome")` a cada quadro | objeto na pilha; cada comando vira `Cmd` com duas `std::string` (`script_host.hpp:73-75`) e o nome vira `std::string` na busca por mapa (`script_targets.hpp:30-44`) | resolver o alvo ao enfileirar (índice + geração no `Cmd`) |
| Qualquer criar/destruir | o índice de nomes é **remontado inteiro** na próxima busca. K cópias num quadro tendem a O(K × N) | índice incremental ou resolver antes de aplicar o lote. Medir antes |
| `count`, `nearest`, `tagged(i)` | `findByTag` percorre **todas** as entidades a cada índice; `tagged(i)` em laço é O(N²) até o `findAll`, e `nearest` em cada inimigo é pior | **novo** `findAll(tag, refs, max)` (E5); `count` e `nearest` só existem depois; a ajuda da E3b avisa o custo do laço |
| `moveX()` sem ação `moveX` no mapa | monta texto e lista de ações a cada chamada antes de descartar o aviso repetido (`script_host.hpp:660-672`) | testar o "já avisei" antes de montar |
| `send("*", ...)`, `emit` | O(objetos) para a lista e O(scripts × destinos) para entregar (`scene_logic.cpp:274-286`) | mapa entidade → instância |
| Colisão com muitos objetos | `deliverContacts` monta um mapa de todos os scripts a cada quadro com contato | mapa persistente; `touching` usa lista pequena fixa por instância |
| `ui(...)` chamado em `ON_UPDATE` | busca por nome em até 16 itens, barato; mas repintar a cada quadro suja o cache do Canvas | só marcar sujo se o valor mudou |
| `print` em `ON_UPDATE` | uma linha de log por quadro por objeto | repetidas viram contador; teto por quadro. Para valor contínuo, `watch` |
| `me.sees`, `chase` em muitos inimigos | um raycast e uma leitura por nome por objeto por quadro | guardar o alvo; documentar `Timer` para olhar poucas vezes por segundo |
| `every` | uma chamada de exportação por instância por quadro (só em quem inclui `easy.hpp`) | medir; custo esperado desprezível |
| `tool::state<T>` / `my<T>` | busca em `unordered_map`; aloca só na primeira | guardar a referência numa local |

A frase "sem alocar memória" vale para o lado do script. O host aloca em comandos, eventos e avisos.

### 4.2 `spawn` de molde com filhos (item separado)

A cópia de um objeto com filhos paga o custo de cada filho. No caminho incremental das matrizes (`editor_hier.cpp:128-169`), só quem mudou e os descendentes de quem mudou são recalculados: um filho parado (relógio no braço) não custa nada enquanto a cadeia está parada, mas é recalculado quando o braço se move. Aí o filho direto de uma raiz aproveita a matriz do pai já pronta, o neto em diante refaz a cadeia inteira (`worldMatWalk`), e a matriz local é remontada a cada vez. É um **item de desempenho separado deste plano**, a medir antes; a solução não é desenhada aqui. Não verifiquei os outros caminhos de matriz nem se `duplicate` copia os filhos.

### 4.3 Como medir (lei 74)

- **Cena de referência (nova, em projeto temporário):** 100 e 1.000 objetos com o mesmo script (entrada, mover, ler outro por nome, 1 recado a cada 60 quadros); 500 corpos caindo; rajada de 200 cópias num quadro.
- **Métrica:** `tick:scripts` (`CpuPassScope`, `editor_play_lifecycle.cpp`), `cpu:physics` e p99 do quadro, via `perf.snapshot`, Release, mediana de 3 corridas.
- **Aceite:** sintaxe fácil até 5% (ou 0,1 ms) acima do mesmo script na ABI crua; nenhuma etapa piora a base em mais de 5%; rajada de 200 sem quadro acima de 16,6 ms (alvo, não medido).
- **Alocação por quadro:** não sei se há contador; se não houver, a E0 cria um só para teste.

---

## 5. Protocolo de segurança

**Limite que não dá para remover:** o script é C++ nativo, carregado no processo do editor. Pode chamar qualquer API do Windows, apagar arquivos, abrir rede, corromper a memória da engine. A camada intuitiva evita **erros honestos**; **não é** uma caixa de areia. A ajuda deve dizer isso.

| Risco | Hoje (conferido) | Deve fazer |
|---|---|---|
| Objeto apagado durante o uso | índice + geração; comando para alvo morto é ignorado; contatos conferem `alive` | manter; `exists()` falso e leitura distinguível de zero |
| Nome errado | `TOOL-S005` uma vez (`script_host.hpp:438-448`) | manter; sugerir o parecido; avisar quando o alvo não tem `ON_EVENT` |
| Nome repetido | vale o primeiro, **sem aviso** (`script_targets.hpp:36`) | avisar uma vez |
| Nome com 40+ caracteres | recusado, com erro a cada construção | avisar uma vez; `spawn` nunca gera nome acima do limite |
| Chamada fora do Play | `detail::now` nulo em inicialização global (`float a = random(0,1);`), durante o `LoadLibrary`, fora do SEH. Efeito não testado | guarda nula e mensagem clara |
| Exceção ou falha | SEH em Start, Update, Event e Cleanup; instância desligada com `TOOL-C005` | cobrir também `OnHit`, `OnLeave` e `DueTimer` |
| Estouro de pilha | capturado, mas sem `_resetstkoflw` no projeto: o segundo tende a derrubar o processo | restaurar a página de guarda ou parar o Play |
| Laço sem fim | vigia de 5 s no editor; só interrompe **dentro** da DLL. **Sem vigia no jogo exportado e no selftest** | vigiar as exportações novas; sinal de parada nos callbacks; no exportado, salvar e fechar (5.3) |
| Criação em massa | sem teto (`spawnCopy`, `cmds`, `scriptDelayed`) | proposta inicial **256 por quadro e 1.000 vivos** criados por script, valendo para `spawn` e `make`, com `TOOL-S036` e a contagem recusada. `spawn` de um objeto com o componente Projectile usa o caminho leve do [processo 115](../processos/115_COMPONENTE_PROJECTILE.md), fora deste teto, com teto próprio. Cada cópia custa `syncPlayBodies`, hash do fonte, instância e chamadas por quadro: o teto só sobe depois de medir a rajada |
| Timers e recados demais | não há timers | 32 timers por objeto, intervalo mínimo de um quadro, no máximo 8 vencidos por objeto por quadro |
| Timer chamando código | — | só **nome** (decisão do Flow); sem lambda |
| `var()`, `watch`, `draw` | — | 16 variáveis por objeto, 32 linhas de `watch`, teto de linhas de desenho |
| Recursão de eventos | 8 passes; resto descartado com aviso sem código (`editor_scripts.cpp:477-488`) | código `TOOL-S017` com os nomes |
| Falha engolida | evento com mais de 64 caracteres **já avisa** `TOOL-S015` (`scene_logic.cpp:276`) e o texto do Canvas **já não parte acento** (`scene_flow.cpp:294-307`); o corte em 63 bytes continua sem aviso. A fila `objectInbox` cheia não perde evento (só os selftests a leem) | avisar o corte do texto (lei 136) |
| Emit com alvo | BUG-422 (BUGCOUT) | corrigir na E1, antes de documentar |
| NaN/infinito | recusados em movimento, `game.set` e casts | estender a `setPosition`, `setRotation`, `setColor` e a todo comando novo |
| Texto do Narrative | escapado por `escapeCppString`, mas vários nós concatenam `lhs`/`rhs` direto (`narrative_codegen.hpp:302-314`); não verifiquei saneamento anterior | teste com aspas, barra e quebra de linha |
| Dados do Canvas | clique é texto livre; prefixos `add_`, `sub_`, `reset_` mudam variável | valor de controle é entrada de usuário: tamanho e faixa limitados; nunca vira caminho nem comando |
| MCP | pipe local com DACL por usuário, desligado por padrão (`editor_state.hpp:201`), somente leitura, confirmação para lixeira, sobrescrita e `Danger`. Mas criar arquivo, `script.attach` e `play` são `Edit`: um agente conectado escreve e executa código nativo sem confirmação | decidido: confirmar antes de **compilar**, com opção de sempre liberar (5.1) |
| Projeto de terceiros | abrir e apertar Play compila e executa | decidido: sem confiança não compila nem carrega (5.1) |
| Arquivos fora do projeto | MCP usa `projpath::resolveInside` (`mcp_files.hpp:255`); o som por caminho também: `AssetLibrary::sound` passa por `Project::resolve` (`project.hpp:101` e `:285`), então `..` é barrado | `music`, `ui().image` e todo caminho novo de script passam pela mesma função, com teste |
| Threads | `detail::now` é `thread_local`; fila sem trava; thread viva após `FreeLibrary` derruba | documentar "não crie threads"; aviso se o fonte incluir `<thread>` |
| `static` mutável | aviso `TOOL-W019` | manter |

### 5.1 Confiança no projeto e C++ escrito pelo MCP (decisões 1 e 2)

**Onde mora:** `%LOCALAPPDATA%\ToolEngine\trust.json` (**novo**), a pasta base que o console já usa (`console_server.hpp:66-68`). **Não** no projeto e **não** em `editor_settings.json`, gravado na pasta de trabalho do editor, que viaja numa cópia portátil.

```
{ "version": 1, "alwaysAllowMcpCode": false,
  "projects": [ { "path": "<canonico>", "acceptOutside": false,
                  "files": { "Assets/Scripts/A.tool.cpp": "<sha256>", "Assets/Scripts/util.inl": "<sha256>" },
                  "pendingMcp": [] } ] }
```

**Regra 1: sem confiança, não compila e não carrega.** Vale para Play, recarga, cópia criada, `script.check` e a compilação em segundo plano. Compilar código alheio já lê arquivos por `#include "C:/..."` e mostra trechos no erro. O bloqueio fica num ponto só, antes do compilador e do `ScriptHost`, porque há vários caminhos de recarga (`console_host_mcp.cpp:48-50`, `editor_main_frame.hpp:250`, Inspector). Editar a cena continua livre.

**Regra 2: a marca cobre tudo o que entra na compilação.** Depois de confiar e antes de compilar, um passo só de pré-processador lista as dependências (`cl /P` ou `/showIncludes`; a opção exata é a confirmar). Cada arquivo tem de estar no include da engine, no do compilador e SDK, ou **dentro do projeto**; fora disso a compilação é recusada com `TOOL-S025`, sem mostrar o conteúdo. Os arquivos do projeto na lista (qualquer extensão: `.h`, `.inl`, `.txt`) entram na marca por SHA-256 (`tool/core/sha256.hpp`) e também na chave do cache de DLL, o que corrige a DLL velha por `#include` mudado.

**Regra 3: quem mudou decide se pergunta.** A pessoa **não** é perguntada a cada edição dela.

| Como o arquivo mudou | O que acontece |
|---|---|
| Salvo pela interface do editor (editor de código, script novo) | marca atualizada, sem pergunta |
| Valores `//[visible]` no Inspector | não é arquivo; sem pergunta (os textos são escapados, `script_vars.hpp:263-283`) |
| Escrito pelo MCP (criar, editar, renomear, restaurar), **qualquer extensão** | entra em `pendingMcp` (novo: hoje o MCP não tem essa marca); antes de compilar algo que o inclua, pergunta com a lista. Vale também para o grafo do Narrative: o C++ gerado dele herda a pendência, senão o editor "lavaria" o texto do agente |
| Mudado por fora com o editor aberto (VS Code, outra ferramenta) | aceito e registrado, com linha no log |
| Diferente da marca **ao abrir o projeto** (zip por cima, `git pull`, pasta recriada, edição com o editor fechado) | pergunta **uma vez**, listando os arquivos; a caixa "aceitar mudanças de fora neste projeto" (`acceptOutside`) acaba com a pergunta para quem edita fora |

| Outra regra | Detalhe |
|---|---|
| Identidade | caminho canônico, sem diferença de maiúsculas no Windows. "Novo projeto" nesta máquina entra confiado; qualquer outro pergunta uma vez, inclusive os existentes no dia da atualização |
| "Sempre liberar" | `alwaysAllowMcpCode`, por computador, desligado por padrão, mudado só por clique. Sem comando de console nem chave em `settings.set` (`console_host_cmds.cpp:293`, só render). Teste: nenhum comando nem ferramenta MCP altera o arquivo. Pula a pergunta do MCP, **não** a confiança no projeto nem a regra 2 |
| Sem janela (console, testes, CI) | recusa com `TOOL-S027`; liberar só por argumento de linha de comando |
| Jogo exportado | não pergunta |
| Arquivo ausente ou corrompido | ninguém confiado; gravação por temporário e renomeação |

**Limites honestos:** protege antes da primeira execução. Script já liberado é código nativo e pode reescrever o `trust.json`. Mudança externa com o editor aberto é aceita, inclusive um `git pull` de terceiros ou um agente que escreva direto no disco, sem passar pelo MCP. Quem controla o mouse contorna a pergunta. `#pragma comment` não é filtrado: fica coberto só pela marca do arquivo que o contém.

### 5.2 Canvas com até 200 elementos (decisão 3)

**Forma:** `UiElem items[kMaxUi]` mais `count` (`canvas_model.hpp:62,107`) vira `std::vector<UiElem> items`; o tamanho é o `count`; `kMaxUi = 200` é teto em criar, duplicar, ler arquivo e na API do script. `CanvasComp` já tem vetores (`divisions`, `divisionLines`), então o ECS já lida com componente que aloca. Pela soma dos campos, cada `UiElem` passa de 1 KB (não medido): fixo em 200 seriam centenas de KB por Canvas vazio, inclusive em cópia na pilha (`FullCanvas()`).

| Quem lê ou escreve | O que muda |
|---|---|
| `canvas_model.hpp` | JSON de ida e volta; `readItems` hoje para em 16 **sem aviso** (`:199`): passa a avisar o excedente |
| `canvas_elems_model.hpp` | adicionar, duplicar, mover, apagar usam `insert`/`erase` |
| `view_overlays.hpp`, `editor_view_scene.cpp` | desenho, clique e layout |
| `inspector_panel*`, `editor_workspace_inspector.cpp`, `editor_workspace_hierarchy.cpp`, `editor_main_events.hpp` | edição; há `cv.items[cv.count++]` direto |
| `editor_scene_helpers.cpp`, `editor_scene_file.cpp`, `object_factory.cpp`, `config_canvas_runtime.hpp`, `console_*_cmds.cpp`, `scene_flow.cpp`, `ui_contract.hpp` | criação e leitura |
| `play_snapshot.hpp`, `apps/editor/tests/test_canvas_*`, `test_config_canvas.cpp` | cópia e testes |

**Armadilha principal:** hoje um `UiElem*` ou `UiElem&` continua válido depois de adicionar outro; com vetor, não. O Inspector guarda ponteiro dentro de lambdas (`inspector_panel_components.cpp:569,608`). Auditar um a um e rodar os testes com ASan.

- **Undo:** cada passo é a cena inteira em texto (`editor_play_lifecycle.cpp:13-19`, `undo.hpp:30`). Um Canvas de 200 aumenta cada passo e, com o limite de bytes da pilha, sobram menos passos. Medir o tamanho.
- **Retrato do Play:** copia o componente (`play_snapshot.hpp`, `CompVec<CanvasComp>`): uma cópia profunda no Play e outra no Stop.
- **Arquivo da cena:** continua um vetor JSON, sem mudança de formato. **Engine antiga abrindo cena com mais de 16 lê só 16 e, ao salvar, apaga o resto.** Não há como consertar a engine antiga; avisar nas notas da versão.
- **Custo por quadro:** `canvasDrawOrder` aloca um vetor de filhos por elemento a cada quadro (`view_overlays.hpp`, `canvasDrawOrder`); `ParentIndex` procura o pai por texto, O(n) por elemento com pai, O(n²) no pior caso; `setCanvasText` procura por nome em sequência. Fazer: ordem e índice do pai em cache, refeitos só quando a lista muda. Mover ícones de mapa a cada quadro depende da posição por script (ABI 18).
- **Aceite (proposta):** cena com 200 ícones parados e 200 se movendo, Release: até 1 ms a mais de CPU no quadro e zero alocação por quadro parado. Não verifiquei como o desenho agrupa imagens diferentes.

### 5.3 Script preso no jogo exportado: salvar e fechar (decisão 4)

Hoje não há vigia no jogo exportado (`editor_main_boot.hpp:86`: só fora de `playerMode`). Com a linha principal presa, a thread do vigia **não pode ler o estado vivo** (o laço pode estar escrevendo nele).

**Retrato estável (novo):** ao fim de cada quadro completo, a linha principal copia para um buffer com trava as variáveis do jogo (quando mudaram) e o nome da cena; o estado do Narrative (`save()`, o mesmo do SavePoint) no máximo uma vez por segundo, para não serializar a cada quadro.

| É salvo | Não é salvo |
|---|---|
| variáveis do jogo (`game()`), nome da cena, variáveis e fluxos do Narrative (até 1 s antigos), nome do script preso, data | posições, física, `my<T>`, `var()`, timers, sons, o que mudou no quadro que travou |

- **Onde:** `Saves/recovery.save.json`, ao lado dos saves de hoje (`scene_logic.cpp:149`). **Nunca** escreve em cima de um slot do jogador; o último SavePoint fica intacto.
- **Como:** grava `recovery.save.json.tmp`, confere, descarrega para o disco e renomeia; a recuperação anterior vira `.bak`. O `saveToFile` atual já usa temporário e renomeação (`narrative.hpp:439-445`), sem descarga para o disco.
- **Depois:** mostra uma mensagem curta e encerra o processo sem destrutores (a linha principal não volta). Limite de 5 s, como no editor.
- **Retomar:** salvar sem carregar não serve. **Novo:** na abertura seguinte o jogo oferece continuar (texto e tela são do Flow e do Painter); aceitar restaura cena, variáveis e Narrative; recusar mantém o arquivo como `.bak`.
- **Ordem ao retomar:** o `ON_START` comum zera variáveis. Por isso a restauração roda **depois** do `ON_START` de todos os objetos da cena (fim do primeiro quadro) e manda o evento `resumed` (nome decidido no Flow), para quem quiser reagir. Teste: `ON_START` zera `moedas`, retomar devolve o valor salvo.
- **Não verificado:** pasta do jogo sem permissão de escrita (instalação em área protegida) e Android. Falha ao salvar é registrada com `TOOL-S031` e o jogo fecha assim mesmo.

### 5.4 Códigos reservados (leis 37 e 38)

`TOOL-S014` e `TOOL-S015` já existem; busca no repositório não achou `S016` em diante. Um código por aviso novo, com objeto, script e valor no contexto, registrado em `docs/referencia/ERROS_SCRIPT.md` na própria etapa. Reaproveitados: nome inexistente `S005` (com sugestão), valor inválido `S006`, componente ausente `S011`, falha ou estouro de pilha `TOOL-C005`, `static` mutável `W019`.

| Código | Quando | Etapa |
|---|---|---|
| `TOOL-S016` | texto do Canvas cortado em 63 bytes | E1 |
| `TOOL-S017` | recados em cadeia passam de 8 passes; resto descartado | E1 |
| `TOOL-S018` | dois objetos com o mesmo nome; vale o primeiro | E1 |
| `TOOL-S019` | nome com 40 caracteres ou mais, recusado | E1 |
| `TOOL-S020` | função da sintaxe chamada fora do Play | E1 |
| `TOOL-S021` | recado para alvo sem `ON_EVENT` | E1 |
| `TOOL-S022` | `game()` lido e nunca escrito (no fim do Play) | E1 |
| `TOOL-S023` | fonte inclui `<thread>` | E1 |
| `TOOL-S024` | projeto sem confiança: não compila | E2a |
| `TOOL-S025` | `#include` fora da engine, do compilador e do projeto: recusado | E2a |
| `TOOL-S026` | arquivo escrito pelo MCP ou mudado por fora aguarda confirmação | E2a |
| `TOOL-S027` | confirmação necessária e não há janela | E2a |
| `TOOL-S028` | `trust.json` ilegível: ninguém confiado | E2a |
| `TOOL-S029` | mudança de fora aceita com o editor aberto (informação) | E2a |
| `TOOL-S030` | script preso no jogo exportado; recuperação gravada | E2b |
| `TOOL-S031` | recuperação não pôde ser gravada | E2b |
| `TOOL-S032` | `print` demais no quadro; repetidas viram contador | E3b |
| `TOOL-S033` | `chase`, `flee` ou `patrol` fora do `ON_UPDATE` | E3c |
| `TOOL-S034` | `ON_HIT` ou `ON_LEAVE` em objeto sem corpo nem colisor | E4 |
| `TOOL-S035` | tag consultada que nenhum objeto tem | E4 |
| `TOOL-S036` | teto de criação (256 por quadro ou 1.000 vivos) | E5 |
| `TOOL-S037` | teto de timers (32 por objeto, 8 vencidos por quadro) | E6 |
| `TOOL-S038` | teto de 16 `var()` por objeto | E6 |
| `TOOL-S039` | `after`/`every` em engine sem suporte: não vai disparar | E6 |
| `TOOL-S040` | teto de linhas de `watch` ou de desenho | E7 |
| `TOOL-S041` | Canvas acima de 200 elementos (criar, duplicar ou ler) | E9a |
| `TOOL-S042` | botão com nome `add_`, `sub_` ou `reset_`, que muda variável sozinho | E9b |
| `TOOL-S043` | texto criado abaixo de 24 pontos | E9b |
| `TOOL-S044` | som, música ou efeito pedido pelo nome e não achado no projeto | E7 |
| `TOOL-S045` | `@other` usado fora de um fluxo que começou numa colisão: o comando não age | E4 |
| `TOOL-S046` | grafo com um bloco que esta versão da engine não conhece: o bloco é pulado e continua no arquivo | E6 |
| `TOOL-S047` | valor de slider ou chave fora da faixa, ou que não é número: vale o limite mais próximo; se não for número, fica o valor anterior | E9d |

### 5.5 Etapa de cada protocolo

| Protocolo | Etapa | Teste que falha antes |
|---|---|---|
| Saneamento do texto que vem do Narrative (aspas, barra, quebra de linha em `lhs`/`rhs`) | E1, junto do BUG-424 (mesmo arquivo de geração) | texto com aspas e quebra de linha gera C++ que compila e não injeta comando |
| Nome repetido (`S018`) | E1 | dois "Orc" na cena avisam uma vez |
| Nome longo (`S019`); nome gerado por `spawn` sempre abaixo de 40 | E1; E5 | 40 caracteres avisa; cópia de molde de 39 caracteres tem nome válido |
| SEH e vigia de `OnHit` e `OnLeave` | E4 | laço e falha dentro de `ON_HIT` são contidos como no `ON_EVENT` |
| SEH e vigia de `DueTimer` | E6 | laço dentro de `DueTimer` é contido |
| Caminho de arquivo por `resolveInside`: `music`; `ui().image` e `icon` | E7; E9b | `..` é recusado |
| Nota de versão: engine antiga apaga o que passar de 16 elementos | E9a | item da entrega, sem teste |

---

## 6. Outro objeto, recados, timers e colisão

### 6.1 Mecanismos

| Necessidade | Mecanismo | ABI |
|---|---|---|
| Disparar ação em outro | recado: `send("dano", 10)`, lido como `ev.number` | 16 |
| Ler e mudar valor de outro | `obj("Orc").var("hp") -= 10;`, guardado no host | 16 |
| Placar do jogo | `game()` (hoje) | — |
| Daqui a N segundos | `after` / `every` / `cancel`, dentro da DLL | 16 (exportação opcional) |
| Quem bateu e como | `ON_HIT` / `ON_LEAVE` / `lastHit()` / `touching()` | 14 |

**Por que não chamar a função C++ de outro:** as DLLs são separadas; chamada síncrona entraria em outro contexto no meio do primeiro. O vigia **não aguenta aninhamento** (`ScriptWatchdog::Call` zera `inside_` no destrutor, `script_watchdog.hpp:55-75`) e um ponteiro de função guardado fica solto na recarga. O Flow concorda: "um script não chama a função de outro, manda recado".

**Encapsulamento:** os outros só enxergam o que o script trata como recado e o que declara em `var()`. `static` e `my<T>` continuam privados.

### 6.2 Regras

- **Ordem:** recado segue o `send` de hoje (mesmo quadro, depois que o remetente termina, até 8 passes). `var()` é lido e escrito **na hora**, sem fila, para `-=` funcionar.
- **Tempo de vida:** recado é cópia; alvo apagado = descartado; `var()` morre com o objeto, no Stop e na recarga, e não entra no save.
- **Recarga durante o Play** (`startScripts`; `console_host_mcp.cpp:48-50`): fecha tudo, chama Cleanup, **descarta** comandos, atrasados, `state<T>`, `var()`, último contato e timers, e roda `ON_START` de novo; variáveis do jogo ficam.

### 6.3 Timers dentro da DLL: é seguro?

O cabeçalho guarda os timers no estado por objeto (`tool::state`) e exporta uma função opcional `ToolScript_DueTimer(ctx)`, que devolve o nome de um timer vencido ou nulo. O host a chama antes do `ON_UPDATE` e entrega o nome ao `ON_EVENT` **do próprio objeto**, sem passar pelo `send` (senão o Narrative receberia cada tique, `scene_logic.cpp:284`). Funciona sem o script ter `ON_UPDATE`, o que resolve a lacuna apontada pelo Flow. Nenhum campo novo em `ToolScriptCtx`, mas o host muda, então conta como versão 16; em engine antiga o cabeçalho avisa que o timer não vai disparar.

| Situação | Comportamento | Seguro? |
|---|---|---|
| Objeto apagado | a instância sai da lista e ninguém pergunta por ela; a memória fica até o índice ser reusado (a geração troca o estado) ou a DLL sair | sim |
| Várias instâncias do mesmo script | estado por índice + geração, cada uma com seus timers | sim |
| Recarga ou Stop | `close()` limpa o cache de módulos e a DLL é descarregada (`script_host.hpp`, `close` e `~DllModule`); os timers somem e o `ON_START` registra de novo, sem duplicar | sim |
| Troca de cena | `open` começa por `close`, que descarrega as DLLs (`script_host.hpp:155-159`; a troca reinicia os sistemas, `scene_flow.cpp`, `play_start.cpp`) | sim, por leitura; manter o teste |
| Objeto desativado | não é chamado; ao voltar, dispara no máximo uma vez e reagenda a partir de agora | sim |
| Pausa | usa o tempo de jogo, que não anda na pausa | sim |
| Mesmo nome registrado de novo | substitui (senão `every` em `ON_UPDATE` acumularia); com o mesmo tempo a contagem não reinicia, com tempo diferente reagenda (decisão do processo 113) | sim |

Ponto a confirmar compilando: que o MSVC emite uma função `inline dllexport` definida no cabeçalho mesmo sem uso local.

### 6.4 Dados da colisão

Struct fixa em C: referência e nome do outro, ponto, normal **apontando do outro para mim** (no Newtoon aponta de A para B), impulso, gatilho, entrou/saiu. O host guarda o último por instância, sem alocar, e a lista curta dos encostados para `touching`. `ON_HIT` e `ON_LEAVE` são exportações próprias que recebem o ponteiro da struct só durante a chamada; `enter:Nome` e `exit:Nome` continuam chegando ao `ON_EVENT`.

**Quem só tem `ON_HIT` também recebe.** Hoje `deliverContacts` só monta a lista com quem tem `fnEvent` (`editor_scripts.cpp:150`); a E4 inclui `fnHit` e `fnLeave`, com teste de um script sem `ON_EVENT`.

**Outro apagado ou desativado.** Hoje o contato com objeto morto é pulado (`editor_scripts.cpp:155`), então não haveria `ON_LEAVE` e `touching` ficaria preso (porta que não fecha). Decisão: o host limpa a lista quando o outro morre, desativa ou perde o corpo, e **entrega `ON_LEAVE` uma vez**, com `hit.other.exists()` falso, nome e tags guardados no momento da entrada (`hit.is` usa essa cópia). Se o Newtoon manda `Exit` para corpo removido não foi verificado; a limpeza não depende disso, e o host descarta a saída repetida.

Limites: no 2D a **saída** vem com ponto e normal zerados (`newtoon_2d.hpp:741`); o impacto é impulso aproximado; `Stay` não é entregue; `ON_HIT` exige corpo ou colisor.

---

**ABI do `@other` (decisão de quem coordena):** o C++ gerado do bloco `collision` recebe o mesmo `Hit` da E4, que já traz o nome e a referência do outro objeto. `@other` vira a referência guardada no fluxo daquela colisão e vale até o fluxo terminar, inclusive depois de um `wait`. Se o objeto morrer antes, o comando não age e avisa como qualquer alvo inexistente. Nenhuma função nova na ABI.

**Estouro de pilha (E2b, junto com o vigia):** depois do estouro, a engine não chama mais aquele script e para o Play com aviso; não tenta seguir com a pilha sem a página de guarda. Teste: script que chama a si mesmo sem fim; o editor continua aberto e a cena volta como era. No jogo exportado, o caminho é salvar e fechar.

**Faixa dos controles (E9d):** testes com valor abaixo, acima, infinito e NaN, vindos do script e do arquivo da cena (`TOOL-S047`).

### 6.5 Dois casos que a forma fácil precisa resolver

**Falar com a cópia antes de ela nascer (K1).** `spawn` e `make` só enfileiram a criação; o host põe o nome novo em `born_` (`script_host.hpp:731`), e por isso os comandos seguintes o aceitam (`:439`). Ele guarda também uma **ficha de nascimento** (novo, E5) com a posição pedida, ou a do molde, para `pos()` e `exists()` e, na E6, os `var()`. A fila é aplicada **na ordem em que as linhas foram escritas** (`editor_scripts.cpp:475-482`); só `var()` é imediato e vai para a ficha. Exemplo de um quadro (forma **nova**, não compilada):

```cpp
ON_UPDATE(dt) {
  Object tiro = spawn("Tiro", me.pos());   // 1: enfileira criar
  tiro.var("dano") = 10;                   // 2: imediato, na ficha (E6)
  tiro.body.velocity(20, 0, 0);            // 3: enfileira velocidade (mesma forma do Flow 020)
  tiro.send("disparado", 1);               // 4: enfileira o recado (E6)
  tiro.destroy(2);                         // 5: enfileira destruir com atraso
}
```

| Momento | O que acontece |
|---|---|
| dentro do `ON_UPDATE` | linha 1: fila e ficha; `tiro.exists()` verdadeiro, `pos()` lê a ficha, velocidade e `grounded` leem zero. Linha 2: ficha. Linhas 3 a 5: fila |
| `applyScriptCmds`, criar | `spawnCopy` duplica, ativa, põe a posição, monta o corpo (`syncPlayBodies`), registra o script **sem** rodar `ON_START` (`editor_scripts.cpp:323-343`); a ficha passa para a entidade |
| velocidade | corpo já existe; o caminho atual ainda tenta `syncPlayBodies` de novo antes de avisar `S010` (`:423`) |
| recado | `scriptCall` roda o `ON_START` da cópia e depois o `ON_EVENT` (`:287-288`): a cópia já tem posição, `var` e velocidade |
| destruir | `destroy(2)` entra em `scriptDelayed` por nome (`:457`) e conta a partir do quadro seguinte (`:311-316`); `destroy()` sem atraso apaga no mesmo lote |
| física do mesmo quadro | a cópia já anda; o primeiro `ON_UPDATE` dela é no quadro seguinte |

Consequências, a ensinar na ajuda: um `send` escrito **antes** da velocidade roda o `ON_START` com a cópia ainda parada; e um `ON_START` da cópia que **atribui** `var("dano")` sobrescreve o valor de quem criou (a forma de declarar um padrão sem sobrescrever é do catálogo do Flow e precisa entrar lá antes da E6). Criação recusada pelo teto devolve objeto falso no `if`, sem ficha, e os comandos seguintes são ignorados. Testes: na E5, `spawn`, velocidade e `destroy(2)` no mesmo quadro; na E6, o `ON_START` da cópia lê o `var` e o recado chega.

**`dt` de `chase`, `flee` e `patrol` (K5).** É o **mesmo** `dt` que o `ON_UPDATE` recebe hoje, limitado a 0,05 (`easy.hpp:136`), guardado na `Frame` (`easy.hpp:14-18`). Com corpo dinâmico usam velocidade; sem corpo, andam `speed * dt`. Chamadas fora do `ON_UPDATE`, avisam `TOOL-S033` uma vez e **não andam**, com ou sem corpo.

---

## 7. Etapas

Cada etapa é um lote: um build, testes vermelhos antes, medição antes e depois. Voltar atrás = reverter os arquivos da etapa (a chave do cache inclui os cabeçalhos, então as DLLs são recompiladas). Toda etapa atualiza a ajuda EN/PT e o catálogo (cobrado pelo teste a partir da E8).

| # | Nome | ABI | Entrega | Teste que falha antes | Medição |
|---|---|---|---|---|---|
| E0 | Rede de segurança | 13 | cena de referência, corpus de scripts antigos, `offsetof`, chave do cache varrendo `tool/core` (`tests/test_script_easy.cpp`, `script_compiler.hpp`) | cabeçalho novo não invalida o cache | grava a base |
| E1 | Falhas e avisos | 13 | BUG-422; BUG-424 (o C++ gerado do Narrative lê a variável atual); BUG-427 (o C++ gerado respeita o modo do bloco `trigger`; teste `codegen_trigger_once_and_many`); aviso do texto cortado; código no teto de 8 passes; aviso repetido sem alocar; guarda nula; NaN; sugerir nome parecido; alvo sem `ON_EVENT`; sem Particles; `game()` lido e nunca escrito, avisado **no fim do Play**; `//[visible]` sem `TOOL-W019` (hoje qualquer `static` sem `const` avisa, `script_compiler.hpp:90-117`; confirmar rodando e registrar no BUGCOUT) | Emit com alvo chega só ao alvo; texto de 80 bytes avisa; `//[visible]` compila sem aviso | igual à base |
| E2a | Confiança no projeto | 13 | 5.1 inteiro (`script_trust.hpp` novo) | desconhecido não compila; `.inl` escrito pelo MCP pede confirmação; `#include` fora do projeto é recusado; salvar no editor não pergunta; `alwaysAllowMcpCode` escrito em arquivo do projeto é ignorado e nenhum comando nem ferramenta MCP o liga ou altera o `trust.json`; sem janela (console e CI) recusa com `S027` sem compilar | tempo do pré-processador |
| E2b | Travado no jogo exportado | 13 | 5.3 (`script_recovery.hpp` novo); estouro de pilha (fim da 6.4) | laço gera o arquivo, slots intactos, retomar vence o `ON_START`; estouro para o Play com aviso | custo do retrato |
| E3a | Divisão e atalhos | 13 | divisão do `easy.hpp`; `body.move/jump`, `emit`, `hit.other/is` no raycast, `lookAhead`, `released`, `tapped`, `me.material` | exemplos não compilam hoje | compilação e `tick:scripts` da cena E0 (até 5% acima) |
| E3b | Ver e achar | 13 | `print`, `pos`, `exists`, `tagged` (ignora desativado, filtrando no cabeçalho por `getParam` "active") | `tagged` devolve o molde desativado | laço com 200 |
| E3c | IA em linha reta | 13 | `chase`, `flee`, `patrol`, `lookAt`, `sees`; `dt` na `Frame` | perseguidor sem corpo anda `speed * dt` (com quadro de 0,2 s, anda `speed * 0,05`); fora do `ON_UPDATE` avisa uma vez e não anda | 100 perseguidores |
| E4 | Colisão | 14 | `Hit`, `ON_HIT`, `ON_LEAVE`, `lastHit`, `touching`, saída por morte ou desativação, avisos "nunca vai disparar" e "tag que ninguém tem"; separar `script_host.hpp`; campos do bloco `collision` no Narrative (Flow 021, E4) | script só com `ON_HIT` recebe; apagar quem encosta dispara `ON_LEAVE`; 2D e 3D | 500 corpos |
| E5 | Criar e procurar | 15 | `spawn` com referência e ficha de nascimento, `make`, `findAll`, `count`, `nearest`, tetos (1.000 vivos; `spawn` de Projectile pelo caminho leve do processo 115, fora desse teto); `count` e `nearest` ignoram desativado | `pos()` logo após `spawn`; 100.000 cópias contidas | rajada de 200, antes de subir o teto |
| E6 | Recados e timers | 16 | `send` com número, `ev.number`, `var()` (inclusive em não nascido) e `var(...).start(valor)` (decisão 4 do 113), `after`, `every`, `cancel`; bloco "Chamar script" e bloco Trigger que lê `ev.number` (**código e bloco juntos**) | `tiro.var` após `spawn` chega; `every` sem `ON_UPDATE`; recarga limpa; troca de cena não herda | 1.000 recados por quadro |
| E7 | Efeitos | 21 | `burst`, `music`, volume, `sprite.finished`, `watch`, `draw`, `drawLine`; ligar `AddComp/RemoveComp` | duas rajadas aparecem | partículas |
| E8 | Catálogo e MCP | — | catálogo com teste de cobertura, `script.api`, `obj.spawn`, número no `script.send_event`, `play.load_scene`, tabela no `help` | campo de ABI sem linha falha | 7.1 |
| E9a | Canvas até 200 | — | 5.2 | 17º elemento salvo e relido; 201º avisa | 200 ícones; passo de undo |
| E9b | Criar interface | 17 | `ui`, `text`, `bar`, `button`, `icon`, `element().at/hide/show`, `clear`, `numbered`, sombra e tamanho do tema, aviso abaixo de 24 pontos e de nome com `add_`, `sub_`, `reset_`; `ui.add` no MCP | chamar duas vezes não duplica; some no Stop | HUD a cada quadro |
| E9c | Layout e aparência | 18 | `row`, `column`, `gap`, margem segura, `size`, `color`, `disable/enable`, `anim(Appear/Pulse)`, `stopAnim`, reduzir movimento | linha reposiciona ao esconder item | 200 elementos |
| E9d | Controles com valor | 19 | `slider`, `toggle`, valor em `ev.number` (**depende da E6**); faixa e NaN (`TOOL-S047`) | mexer muda `game()` e manda o evento; valor fora da faixa vai ao limite | 7.1 |
| E9e | Foco e menu | 20 | teclado e controle, contorno, `focus()`, evento `cancel`, `modal()` que **consome a entrada** do jogo | com menu modal, seta não move o jogador; HUD comum não captura nada | 7.1 |
| E10 | Linha do erro | — | PDB em falha e aviso | falha mostra a linha | compilação (limite 2.2) e `tick:scripts` da E0 com `/Zi` (até 5% acima) |

**Ordem de execução:** E0, E1, E2a, E2b, E3a, E3b, **E4 (colisão), E5 (criar), E6 (recados)**, E3c, E8, E9a, E9b, E9c, E9d, E9e, E7, E10. E2a vem antes da E8. E9a não depende de nada e pode ser antecipada. Números de ABI da tabela, pela ordem de execução: E4 14, E5 15, E6 16, E9b 17, E9c 18, E9d 19, E9e 20, E7 21. Onde outro trecho citar número diferente, vale este. (Corrigido em 30/12 pelo processo 113: a tabela dizia 17 a 21 em ordem errada.)

**Pré-requisito da E4, E6 e E8:** o plano de blocos do Narrative, [Flow 021](../flow/021_BLOCOS_DA_SINTAXE_INTUITIVA.md) (o arquivo apareceu enquanto esta versão era escrita; não o revisei). Onde essas etapas mexem em bloco, código e bloco entram juntos, pelo que esse plano definir.

**`count` e `tagged`:** `count` nasce na E5, junto com `nearest`, já ignorando desativado; `tagged` ignora desativado desde a E3b. A frase do Registro do processo 113 que cita a etapa 3 para os dois está superada.

### 7.1 Medição da E8, E9d e E9e (lei 74)

Release, mediana de 3 corridas, com o contador de alocação da E0. Limites são **propostas**; nada foi medido.

| Etapa | Cena | Número medido | Comparação | Reprova se |
|---|---|---|---|---|
| E8 | cena da E0 (1.000 objetos com script), pedindo `script.api` durante o Play | tempo do `script.api` na linha principal; `tick:scripts` | mesma cena antes da E8 | `script.api` passa de 16,6 ms, ou `tick:scripts` piora mais de 5% |
| E9d | Canvas com 100 `slider` e 100 `toggle`, parados e um sendo arrastado | CPU por quadro (p99); alocações por quadro parado | 200 elementos comuns medidos na E9a | mais de 1 ms acima, ou qualquer alocação por quadro parado |
| E9e | menu modal com 50 botões e seta segurada; e HUD comum com o jogador andando | CPU por quadro (p99); alocações; posição do jogador | mesmas cenas antes da E9e | mais de 0,5 ms acima, alocação por quadro, jogador anda com menu modal ou p99 do HUD comum piora mais de 5% |

**Fora destas etapas, e por quê** (cada um pede plano próprio):

| Item | Motivo |
|---|---|
| Vários scripts por objeto | o ECS tem um componente por tipo; `deliverContacts` assume um por objeto (`editor_scripts.cpp:150`); muda cena, Inspector, `ScriptVars` e MCP |
| Vértice, extrusão, corte | custo de GPU, colisor e salvamento |
| Caminho com desvio | `engine/ai` hoje é de trânsito; precisa de mapa de navegação |
| Salvar progresso por script (fora a recuperação da E2b) | fora dos assuntos obrigatórios |
| Câmera, luz, Animator 3D, terreno e ambiente, áudio 3D por script | não estão nos assuntos obrigatórios; "todas as partes em C++" **não** fica atendido para eles nesta leva, e o João precisa saber |
| Campo de texto e diálogo no Canvas | adiado pelo Flow |

Lei 13: `script_host.hpp` tem 879 linhas e passaria de 1.200; dividir na E4.

---

## 8. Riscos e o que não verifiquei

**Riscos principais**

1. Código nativo sem isolamento; MCP e projetos de terceiros são a porta mais provável.
2. DLL velha por cabeçalho fora da chave do cache.
3. Criação em massa: índice de nomes e `syncPlayBodies` por cópia (`editor_scripts.cpp:323-343`); custo não medido, teto inicial baixo.
4. `chase`/`patrol` escrevendo posição num corpo dinâmico é teletransporte: o cabeçalho precisa usar velocidade quando houver corpo.
5. Depois que os primeiros scripts usarem `easy.hpp`, cada nome novo pode quebrá-los; o corpus da E0 tem de incluir scripts fáceis.
6. `ToolScriptCtx` crescendo campo a campo: aceitável até a 21; depois, avaliar tabelas por assunto.

**Não verificado**

- Nenhuma medição nem teste (havia build em andamento).
- Falha na inicialização global da DLL; exceção C++ e destrutores sob `/EHsc` com SEH; exportação `inline` do cabeçalho.
- O pré-processador como lista de dependências confiável (E2a) e se o Newtoon manda `Exit` para corpo removido.
- Newtoon: força contínua e gravidade por corpo. Áudio: volume e repetição. Capacidade do ECS. Linha por PDB com `/O2`.
- Se `spawn` e `duplicate` copiam filhos; outros caminhos de matriz além do incremental.
- Li só os trechos citados dos arquivos grandes.

---

## 9. Decisões do João (30/12/2026)

| Pergunta | Decisão | Onde está desenhado |
|---|---|---|
| Confiar no projeto? | sim | 5.1, E2a |
| C++ do MCP pede confirmação? | sim, com opção de sempre liberar | 5.1, E2a |
| Elementos por Canvas | cerca de 200 | 5.2, E9a |
| Script preso no jogo exportado | salvar e fechar | 5.3, E2b |

As perguntas sobre nomes, `ON_HIT` único, IA em linha reta, malha da primeira leva e vários componentes estão no plano do Flow.

---

## 10. O que o Flow precisa ajustar no texto dele

1. Copiar os números e a ABI da tabela da seção 7 (mudaram: E5 é criar, E6 é recados; E3 e E9 foram partidas).
2. `.anim(Fade)` não compila, `Fade` já é um `struct` de `easy.hpp`: usar `Appear` e `Pulse` (ou o nome que escolher).
3. Teto: 256 por quadro e **1.000** vivos, inicial.
4. `tagged` ignora desativado desde a E3b; o laço é caro até a E5.
5. Nomear o evento `resumed` (5.3) e explicar `ON_LEAVE` com objeto apagado (6.4).
6. Gatilho: `point` e `normal` podem vir zerados na saída 2D.
7. Dizer "fica fora" para câmera, luz, Animator 3D, terreno, áudio 3D.

Os itens do minijogo (dono do botão), foco só em menu modal, mapa que move ícones em vez de recriar, exemplo do Narrative e tags no `hit.is` são dele (K6, K8, K22).

---

## 11. Respostas ao Flow

**11.1 `Hit` por chamada ou argumento?** Argumento de uma exportação nova (`ToolScript_OnHit` / `OnLeave`), mais uma consulta na ABI 14 para `lastHit()`. Motivo: `ON_HIT` e `ON_EVENT` não podem ambos definir `ToolScript_OnEvent`, e assim não há texto para interpretar. Quem usar `ON_HIT` e `entered()` juntos recebe os dois.

**11.2 `lastHit` sobrevive à recarga?** Não. Mora no host, por instância, e zera com o resto do estado. Motivo: a recarga já refaz tudo; um contato antigo sobre estado novo confunde.

**11.3 `spawn` devolve a referência no mesmo quadro? Teto?** Sim, por um nome único gerado pela engine, abaixo de 40 caracteres, para comandos, `pos()`, `exists()` e (E6) `var()`, pela ficha de nascimento (6.5). Não dá para criar na hora dentro da chamada: a criação acrescenta uma instância na lista que `tickScripts` percorre. Teto inicial: 256 por quadro, 1.000 vivos; Projectile segue o processo 115, com teto próprio.

**11.4 `var()`: onde mora?** No host (`Editor`), por índice e geração, número `float`, 16 por objeto. Morre com o objeto, no Stop e na recarga; não entra no save (o que deve persistir vai em `game()`). Substitui o "valor publicado" da minha versão 1: aceito leitura e escrita por outros, porque só o que está em `var()` fica exposto.

**11.5 Mesma ABI ou canal único de comando com nome?** Campos tipados, por etapa. Motivo: um canal por texto perde tipo, custa leitura de string por quadro e só acusa erro em execução. A unificação com MCP e Narrative é o catálogo (seção 3). Timers não usam campo.

**11.6 Aviso com número de linha?** Viável, não provado. Precisa compilar com `/Zi` e `/DEBUG` e usar `SymGetLineFromAddr64` no endereço da falha (filtro SEH) ou no endereço de retorno do primeiro aviso. Custo em execução só no erro; custo de compilação e de disco não medido; com `/O2` e funções no cabeçalho a linha pode ser aproximada. E10.

**11.7 Vários scripts por objeto?** Cabe, mas não nesta leva (tabela da seção 7). Recomendo plano próprio depois, como o Flow.

**11.8 Limites de 64, 63, 40 e 16?** Os de 64, 63 e 40 ficam e passam a **avisar**, sem cortar acento: são vetores fixos em cena salva, ABI e `UiElem`. O de 16 elementos sobe para 200 por decisão do João (5.2).

**11.9 Nomes soltos (pergunta da coordenação).** A objeção para script antigo **está resolvida**: quem não inclui `easy.hpp` não vê os nomes. Aceito os nomes curtos. Sobra um risco menor para quem inclui: função sua com **a mesma assinatura**, ou tipo seu chamado `Hit` ou `Screen`, fica ambíguo; assinaturas diferentes (como `std::count` com três argumentos) convivem por sobrecarga. Compilar um arquivo de prova com `using namespace std` antes de fechar, e congelar os nomes a partir da primeira entrega.

**11.10 `after/every` com lambda.** Fechado: só nome, como o Flow decidiu.

---

## 12. Lacunas do Seeker (K)

Conferidas por leitura; nada compilado. K4, K8, K18, K21 e K22 são do texto do Flow (registro o lado da engine onde há).

| K | Veredito | Onde |
|---|---|---|
| K1 cópia não nascida | aceito | 6.5, E5, E6 |
| K2 só `ON_HIT` não recebe | aceito | 6.4, E4 |
| K3 `ON_LEAVE` e `touching` presos | aceito; entrega a saída | 6.4, E4 |
| K4 `Fade` colide | aceito | 10, E9c |
| K5 IA sem `dt` | aceito | 6.5, E3c |
| K6 foco rouba o movimento | aceito: só menu modal consome | E9e |
| K7 nome de botão global | aceito o aviso; recusado canal próprio, porque o evento global é como o Canvas já funciona | E9b |
| K8 recriar ícones | aceito: `element().at` existe na E9b | E9b; texto do Flow |
| K9 retomar desfeito pelo `ON_START` | aceito | 5.3, E2b |
| K10 `//[visible]` avisa | aceito por leitura; confirmar rodando | E1 |
| K11 `.inl`/`.txt` pelo MCP | aceito | 5.1, regras 2 e 3 |
| K12 compilar sem confiança | aceito | 5.1, regra 1 |
| K13 confiança só por caminho | aceito, com limite declarado para mudança externa com o editor aberto | 5.1, regra 3 |
| K14 DLL antiga | aceito: meu texto estava errado | 2.3 |
| K15 evento longo e acento | aceito: já feitos; sobra o aviso do corte | 5, E1 |
| K16 `tagged` e desativado | aceito | E3b |
| K17 alinhamentos | aceito: tudo do Flow 3.12 em etapa; E9d depende da E6; lambda removido | 7, 11.10 |
| K18 câmera, luz etc. | aceito como "fica fora" | 7 |
| K19 ordem e partição | aceito; não achei dependência que impeça | 7 |
| K20 teto e laço | aceito | 4.1, 5, E5 |
| K21 `game()` nunca escrito | aceito: avisar no fim do Play | E1 |
| K22 tag e nome | aceito o aviso de tag inexistente; texto é do Flow | E4 |
| K23 DLLs na troca de cena | aceito | 6.3 |

---

## 13. Lacunas da sentença do Juiz

| Lacuna | Seção |
|---|---|
| 1. Ordem dos comandos para cópia não nascida (K1) | 6.5 |
| 2. Qual `dt` (K5) | 6.5, E3c |
| 3. `count` e `tagged` | 7 (texto após a tabela) |
| 4. Códigos `TOOL-S0xx` | 5.4 |
| 5. Medição de E8, E9d, E9e | 7.1 |
| 6. Protocolos sem etapa | 5.5 |
| 7. Testes de "sempre liberar" e sem janela | E2a (7) |
| 8. Blocos: pré-requisito flow/021 | 7 |
| 9. Projectile, processo 115 | 5, E5, 11.3 |
| BUG-424 com teste (Lei 56) | E1 (7) |
