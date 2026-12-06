# 61 — Console interativo (CLI, controle pela IA e Git)

Data: 2026-12-04. Pedido: um console de verdade na ToolEngine, que rode comandos de CLI, permita que uma IA controle a engine e dê comandos ao Git. Este documento responde se é possível e como fazer, em fases.

## 1. Resposta curta

**É possível.** A engine já tem quase todas as peças. O que falta é um registro de comandos, um executor e uma ponte de entrada externa (pipe ou socket local). Nada disso exige reescrever a engine. O risco principal é deixar uma IA executar ações destrutivas sem controle, então a permissão por comando faz parte do desenho desde a primeira fase.

## 2. Estado atual (o que já existe)

| Peça | Onde está | O que faz hoje |
|---|---|---|
| Painel Console | `apps/editor/console_panel.hpp`, `console_model.hpp` | Mostra log (avisos, erros, status), com filtros e contagem. |
| Linha de comando | `console_model.hpp` (`LineEdit command_`, `submit()`) | Guarda histórico (`kMaxHistory`), mas o texto **não é interpretado**: `submit()` só devolve a string. |
| Pedidos do painel | `console_panel.hpp` (`Requests`) | Limpar log, rodar, selecionar objeto. Já é o ponto onde um comando viraria ação do editor. |
| Flags de linha de comando | `apps/editor/main.cpp` (`argValue`, `hasFlag`) | `--project`, `--scene`, `--play`, `--selftest`, `--narrative`... Já é uma CLI, mas só na inicialização. |
| Script | `script_window.hpp`, `script_host.hpp` | Scripts nativos C++ (QuickJS foi removido). Já há API de cena e `setMaterialValue`. |
| Rede | `engine/net/include/tool/net/net.hpp` | Camada de rede com transporte abstrato (UDP/WebRTC planejados). Não é usada para controle local. |

Conclusão: falta a **camada de comando** entre a linha de comando e as ações do editor.

## 3. Arquitetura proposta

```
  Terminal interno / IA externa / Git
            │  (texto ou JSON)
            ▼
  ┌──────────────────────────┐
  │ Parser (tokens, aspas,   │   engine/console (novo, sem SDL, testável)
  │ argumentos nomeados)     │
  └────────────┬─────────────┘
               ▼
  ┌──────────────────────────┐
  │ Registro de comandos     │   nome, ajuda, argumentos, permissão, handler
  └────────────┬─────────────┘
               ▼
  ┌──────────────────────────┐
  │ Executor                 │   thread de trabalho para comandos lentos;
  │                          │   comandos de editor voltam ao loop principal
  └──────┬───────────┬───────┘
         ▼           ▼
   Comandos       Processo externo (git, cmake, ctest)
   do editor      com lista de permitidos e sem shell
         ▼
  Editor (cena, objetos, janelas, build) e log / resposta
```

### 3.1 Registro de comandos
- Cada comando é um registro: `nome`, `grupo` (engine, cena, objeto, projeto, editor, git, build), `ajuda`, `argumentos` (nome, tipo, obrigatório), `permissão`, `handler`.
- Permissões: **leitura** (listar, ver estado), **edição** (criar/alterar objetos, cena), **perigoso** (apagar, sobrescrever, `git push`, `git reset`). Comando perigoso exige confirmação do usuário ou modo explicitamente liberado.
- O comando `help` gera a lista a partir do próprio registro, então nunca fica desatualizado.

### 3.2 Parser
- Linha no formato `grupo.comando arg1 nome=valor "texto com espaços"`.
- Saída estruturada: cada comando responde com texto para humano **e** um objeto JSON (`{"ok": true, "data": ...}` ou `{"ok": false, "erro": "..."}`), para a IA ler sem interpretar texto livre.

### 3.3 Executor
- Comandos do editor rodam no loop principal (SDL e a UI não são thread-safe). A fila de comandos é consumida uma vez por quadro, com limite de tempo por quadro para não travar a UI.
- Comandos longos (build, testes, `git`) rodam em thread de trabalho e publicam progresso no log.

### 3.4 Processo externo (CLI do sistema)
- Nunca passar a linha por shell. Usar `CreateProcess` (Windows) ou `posix_spawn` com argumentos separados.
- **Lista de permitidos:** `git`, `cmake`, `ctest`, `python` (só script do projeto). Qualquer outro executável é recusado.
- Diretório de trabalho fixo na raiz do projeto. Saída capturada e limitada em tamanho.

### 3.5 Controle pela IA
- Canal local: **pipe nomeado** no Windows (`\\.\pipe\toolengine-<pid>`) ou socket Unix. Alternativa mais simples: TCP em `127.0.0.1` com token gerado a cada execução.
- Protocolo: uma linha JSON por pedido, uma linha JSON por resposta (`{"id": 1, "cmd": "obj.mover", "args": {...}}`).
- Modo headless: `ToolEditor --console --project <pasta>` sem janela, para a IA rodar testes e comandos sem abrir o editor.
- A IA usa o mesmo canal que o usuário. Nada de API interna separada, para não divergir.

### 3.6 Git
- Comandos prontos com permissão por subcomando:
  - leitura: `git.status`, `git.diff`, `git.log`;
  - escrita local: `git.add`, `git.commit` (commit exige confirmação);
  - remoto: `git.push`, `git.pull` (sempre exige confirmação, nunca liberado em modo autônomo).
- `git.reset --hard`, `git push --force` e `git branch -D` **não entram** no registro.

## 4. Segurança (obrigatório antes de liberar para IA)

1. **Sem exposição de rede:** o canal escuta só em `127.0.0.1` ou em pipe local.
2. **Token:** cada sessão gera um segredo; pedidos sem ele são recusados.
3. **Permissão por comando** (seção 3.1), com confirmação visual no editor para perigosos.
4. **Auditoria:** cada comando executado (e recusado) vai para um arquivo de log com data, origem e argumentos. O log não pode ser desligado pela IA.
5. **Sem shell:** nenhum comando passa por `cmd.exe` ou `sh -c`.
6. **Limites:** tamanho da linha, tamanho da saída e tempo máximo por comando.

## 5. Fases de implementação

| Fase | Entrega | Dificuldade | Critério de aceite |
|---|---|---|---|
| 1 | Parser + registro + `help`, `echo`, `clear` no painel Console | Fácil | Testes de parser (aspas, argumentos nomeados, erros) em `tests/`. |
| 2 | Comandos de leitura do editor (`scene.list`, `obj.info`, `project.info`) | Fácil | Resposta JSON validada por teste; nada muda na cena. |
| 3 | Comandos de edição (`obj.criar`, `obj.mover`, `cena.salvar`) com permissão | Média | Cada comando desfaz (`undo`) e tem teste no selftest do editor. |
| 4 | Git via lista de permitidos (leitura e `commit` com confirmação) | Média | `git.status` retorna o mesmo que `git status` no repositório de teste. |
| 5 | Canal externo (pipe ou TCP com token) e modo `--console` headless | Difícil | Cliente de teste envia 100 pedidos e recebe 100 respostas; token errado é recusado. |
| 6 | Auditoria, limites e painel de permissões no Settings | Média | Log com origem; comando perigoso recusado sem confirmação. |
| 7 | Execução de processos externos (`cmake`, `ctest`) com saída no log | Média | Build do projeto de teste disparado pelo console e concluído. |

Recomendação: fases 1 e 2 primeiro. São seguras, testáveis e já dão valor ao console atual.

## 5.1 Ordem aprovada em 2026-12-06 (foco em testes)

O usuário aprovou uma ordem enxuta, para que a IA consiga dar Play, mover a câmera e medir sozinha. Substitui a ordem da tabela acima; Git, edição de objetos e processos externos ficam para depois.

| Etapa | Entrega | Critério de aceite |
|---|---|---|
| A | Parser + registro + `help`, `echo`, `clear` no painel Console | Testes de parser (aspas, `nome=valor`, erros) em `tests/`; `help` gerado do registro. |
| B | Leitura: `scene.list`, `obj.info <nome>`, `settings.get <chave>`, `profiler.stats` | Resposta texto + JSON `{"ok":..}`; nada muda na cena. |
| C | Controle para testes: `play`, `stop`, `camera.move`, `camera.orbit`, `settings.set` (render da cena), `profiler.export`, `wait <quadros>` | Comandos rodam no loop principal; `wait` não bloqueia a UI; selftest cobre cada um. |
| D | Canal externo local (pipe nomeado ou TCP 127.0.0.1) com token por sessão e log de auditoria | Cliente de teste manda pedidos e recebe respostas; token errado é recusado; cada pedido fica no log. |

Primeiro uso planejado: reproduzir as travadas de 40–57 ms da janela Game durante o Play (com `TOOL_SPIKE_LOG`).

## 6. Riscos e pontos em aberto

- **Thread e SDL:** comandos de editor precisam do loop principal. Medir o custo por quadro antes de liberar muitos comandos por vez.
- **Ações sem volta:** apagar objetos e sobrescrever cenas precisam passar pelo mesmo sistema de desfazer do editor, ou ficam fora da IA.
- **Versão do protocolo:** a IA quebra se os nomes mudarem. Cada comando precisa de versão e a ajuda deve ser lida pela IA antes de chamar.
- **Scripts:** a linguagem de script atual é nativa C++. Um comando `script.rodar` precisaria de um ambiente de avaliação seguro, que ainda não existe. Fica fora da fase 1–7.
- **Windows:** pipes nomeados têm regras de segurança próprias; testar com usuário padrão e com antivírus ativo.

## 7. Onde isso encaixa com o que já está planejado

- O plano `00_ROADMAP.md` não tem este item; este documento o acrescenta como novo recurso.
- Liga-se ao sistema de desfazer do editor e à janela Settings (permissões).
- Relacionado aos scripts (`script_host.hpp`) e ao modo headless já usado pelos testes (`--selftest`).

## 8. Próximo passo sugerido

Aprovar a fase 1 (parser e registro no painel atual). Ela não muda comportamento existente e serve de base para as demais.
