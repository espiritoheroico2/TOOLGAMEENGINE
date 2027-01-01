# 049: criar e trocar animações pela interface

31/12/2026. Plano. Nada programado. Pedido do João:

> "ainda não temos uma janela de timeline para ver e criar animações e não temos uma janela para criar os nodes de animação para configurar e programar as trocas de animação."

## O que já existe (lido no código)
- **Nós de animação: a janela existe** (`animator_graph_panel.hpp`, "Animator Graph"): estados, transições, condições, parâmetros. Mas a Ajuda não tem uma linha sobre ela, não edita Blend Tree, não mostra o estado ativo no Play, e a lista de parâmetros não rola.
- **Timeline: não existe.** Há runtime de chaves (`clip.hpp`, 9 campos do Transform), e criar um clipe é editar JSON à mão. O desenho antigo está no lote 2 do [plano 10 antigo](../finalizados/planos_antes_2026-12-23/10_PLANO_ANIMACAO.md).
- **Trocar animação pelo jogo:** ação nova `play_animation` (047/048), ainda não compilada.

## A lei 5
Ela proíbe "animação avançada" antes de o OpenGL estar estável e o glTF ter ossos. O plano 10 pôs a Timeline atrás desse portão. Animar posição, giro e escala de objetos com chaves usa o runtime que já existe. Só o João abre a exceção.

**Decisão do João (31/12/2026): esperar o OpenGL.** As etapas 2 a 6 ficam paradas até o OpenGL estar estável e o glTF ter ossos. A etapa 1 não depende disso e segue.

## Etapas
| # | Etapa | Precisa da exceção? | Prova |
|---|---|---|---|
| 1 | Animator Graph: abrir pelo Inspector com um botão claro, rolagem, estado ativo aceso no Play, tópico na Ajuda | Não | print com dois estados trocando por gatilho |
| 2 | Widget `Timeline` na SpriteUI: régua, trilhas, chaves que se arrastam, zoom | Sim: parada | testes próprios da biblioteca |
| 3 | Janela Timeline: gravar chave do objeto selecionado, tocar, parar, repetir, arrastar o tempo | Sim: parada | criar uma porta que abre, sem tocar em arquivo |
| 4 | Prévia na Scene sem sujar a cena nem o desfazer | Sim: parada | fechar a janela devolve o objeto |
| 5 | Trilhas de evento, que chamam `ACTION` no instante marcado | Sim: parada | som no quadro certo |
| 6 | Cor, material, Canvas e ossos | Sim: parada, e ossos dependem do glTF (plano 10, A1 a A4) | por item |

Antes da etapa 2: o Painter desenha a janela e o Juiz aprova.
