# Flow 001 — Texto do Canvas e Narrative pelo código

Aberto em 24/12/2026. Commit-base `a0d1326` mais as mudanças sem commit.

## 1. Pedido do João

"como faço um codigo para acessar o canvas e alterar um campo de texto com a quantidade de munição do jogador na mochila... são fluxos importantes, como os fluxos criados com o narrative controler. Inclusive, quero que o codigo possa conversar com o narrative. receber eventos e disparar eventos para os blocos. quero um codigo inteligente, bem documentado, intuitivo..."

A munição é um exemplo fictício: outros cenários comuns de jogos valem igual. Este plano vem depois do [002](../../flow/002_OBJETOS_E_COMPONENTES.md).

## 2. O que analisar

1. **Canvas:** mostrar a munição num texto do Canvas a partir de um script. Também: barra de vida, esconder um elemento, clique de botão chegando ao script.
2. **Variáveis do jogo:** o texto do Canvas já troca `{nome}` pelo valor de `ed.vars` (`apps/editor/fx.hpp:13`). A ABI de script não tem função para ler nem escrever essas variáveis: confirmar.
3. **Narrative e código:** script dispara um evento que um bloco recebe; bloco dispara um evento que o script recebe. Mapear o caminho real: `Editor::sendEvent` (`scene_logic.cpp`), `ToolScript_OnEvent`, `engine/narrative`, `narrative_model.hpp`, `narrative_codegen.hpp`. As variáveis do Narrative são as mesmas de `ed.vars`?
4. **Camada `tool::Object`** (`engine/core/include/tool/core/script.hpp`), criada hoje: nomes, sobrecargas, o que falta para o caminho comum (ler posição, tempo, tecla, `self`), e se cresce bem.

## 3. Fase 1: só leitura (agora)

Há build em andamento: **não editar código, ajuda nem traduções**. Entregar o parecer completo na seção 6 deste arquivo, com:

- o fluxo da munição hoje e proposto, em C++ e em blocos;
- a sintaxe proposta para Canvas, variáveis e eventos, com a lista exata de funções novas da ABI (no fim da struct) e quem as atende no editor;
- uma tabela bloco do Narrative ↔ chamada em C++, marcando o que existe só de um lado;
- a lista de guias e exemplos que faltam na janela Help, em ordem de utilidade para quem começa;
- a fase 2 dividida em etapas pequenas, com teste e arquivos de cada uma.

## 4. Fase 2: mudanças

Só depois de quem coordena conferir a fase 1 e liberar os arquivos aqui.

## 5. Aceite

- Mostrar a munição custa no máximo duas linhas de script, sem nome escondido.
- Script e bloco trocam evento nos dois sentidos, com teste.
- Nenhum script ou grafo existente muda de comportamento.
- Nenhum trabalho por quadro novo quando o recurso não é usado.
- Todo exemplo publicado compila.

## 6. Parecer

**Parecer parcial (Flow, 24/12/2026). Interrompido por ordem do João para fazer o [002](../../flow/002_OBJETOS_E_COMPONENTES.md) antes.** Nada foi editado fora deste arquivo. Caminhos relativos à raiz.

### Confirmado: defeitos

1. **Nenhuma das 30 amostras de `assets/samples/narrative_flows` executa ação no Play.** Compilei cada uma com `tool::narr::Compiler` (o mesmo de `scene_logic.cpp`): 16 são recusadas com `TOOL-E200 tipo de no desconhecido` (`engine/narrative/include/tool/narrative/narrative.hpp:200`) e as outras 14 saem com **0 instruções**. Causa: gatilho só pode ser `trigger`, `onvar`, `start`, `update` ou `create` (`narrative.hpp:129`); o editor oferece 34 tipos (`apps/editor/narrative_model.hpp:25`).
2. **O C++ gerado ao salvar o grafo não compila em 12 das 30 amostras** (`cl /Zs`, C2198): `sendEvent` sem o alvo (`narrative_codegen.hpp:229`), `setPosition` sem o nome (`:240`), `destroyObject` sem o atraso (`:237`). Vários blocos só viram `logInfo` (`audio`, `ui`, `camera`, `spawn`...). O selftest só procura textos no código gerado, não compila (`selftest_light.cpp:228`).
3. **Clique de botão não chega a script.** `uiEvents` só vai para o Narrative e para `add_/sub_/reset_` (`editor_state.hpp:3734`, `scene_logic.cpp:84`).
4. **`emit` de bloco não chega a script**: volta para `uiEvents` (`scene_logic.cpp:64`). Só a ação `send` chega (`scene_logic.cpp:100`, `sendEvent`).

### Confirmado: o que existe

- Texto do Canvas troca `{nome}` por `ed.vars` (`apps/editor/fx.hpp:13`), em Text, rótulos e título; **não** nas entradas de Inventory, List e Menu (`view_overlays.hpp`, `drawCanvas`).
- A ABI 5 não tem ler nem escrever variável (`native_script_api.hpp:23-64`). **A munição hoje não dá para fazer por script.**
- Blocos e `ed.vars` se sincronizam só para variáveis declaradas no grafo (`scene_logic.cpp:74-86`). Uma escrita de script em `ed.vars` seria vista pelo grafo no quadro seguinte.
- Script para bloco já funciona: `sendEvent` entra em `narrPending` (`scene_logic.cpp:128`) e dispara `trigger` de mesmo nome no quadro seguinte.

### Não analisado

Sintaxe proposta, tabela bloco x C++, guias e etapas da fase 2. Nada foi visto rodando no editor.
