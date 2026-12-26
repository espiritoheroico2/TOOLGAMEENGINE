# 008 — Ajuda: jogos 2D, Canvas, Sprite Editor e Mesh Editor

> Aberto em 24/12/2026, a pedido do João: "tutoriais e explicações bem definidas". Fase única: escrever.

## O que falta

A ajuda cobre física, scripts e a maioria das janelas, mas nenhum tópico para: criar um jogo 2D, sprite e animação, Canvas, Sprite Editor e Mesh Editor. O "?" dessas duas janelas não abre nada (BUG-326).

## Entrega

| Id do tópico | Categoria | Conteúdo |
|---|---|---|
| `sprite_editor` | Windows | Abrir a folha, cortar, pivô, colisor, animação, salvar |
| `mesh_editor` | Windows | Selecionar, extrudar, as ferramentas que existem, salvar |
| `canvas` | Windows | Criar, elementos, âncora, tamanho, `{variavel}`, botão com ação |
| `game_2d` | Basics | Cena 2D, câmera, corpo 2D, colisor, sprite: qual usar e por quê |
| `tutorial_platform_2d` | Scripts | Do projeto vazio ao herói que anda, pula, pega moeda e mostra o placar, com base em `samples/Plataforma2D` |

Tudo num arquivo novo, `apps/editor/help/help_2d.hpp`, ligado em `help_content.hpp`.

## Regras

1. Cada tópico em inglês e português, no formato dos que existem: "O básico" primeiro, "Avançado" depois.
2. Só descrever o que o código faz **hoje**. Limite conhecido é dito em uma linha, com o jeito de contornar. Nada do plano 21 aparece como pronto.
3. Botão, menu e campo com o nome exato que está na tela, conferido no código.
4. Todo código do guia é código que compila; preferir trechos dos scripts do exemplo.
5. O arquivo não passa de 1.200 linhas.

## Fica para depois

Ligar o "?" das duas janelas (plano 21, passo 1.9, com os ids `sprite_editor` e `mesh_editor`) e revisar os tópicos quando os lotes 2 e 3 mudarem o fluxo (etapa E12).

## Entrega (24/12/2026)

- Cinco tópicos em inglês e português em `help_2d.hpp`, ligados no fim de cada grupo. Teste da ajuda: 1.184 verificações, sem falha.
- Os dois scripts do tutorial compilam. **Não conferido:** o tutorial jogado do zero, na tela. Não há versão em espanhol.
- A coordenação atualizou o texto ao fechar o lote 1 do plano 21: alinhamento no Canvas, gravação automática dos recortes, arquivo estragado, "Apply" do Alfa e Ctrl+Z.
- Defeitos achados: a dica do botão do Canvas (BUG-331, corrigido), o menu de contexto da Hierarchy em inglês (corrigido), exportar malha por cima da anterior (BUG-329, aberto) e Cols/Rows sem Sprite selecionado (BUG-330, aberto).
