# 047: botão do Canvas com ações próprias

31/12/2026. Programado na cópia de trabalho, com testes, Ajuda e traduções. Falta compilar o editor, rodar os testes e ver na tela. Pedido do João (por voz):

> "Os botões eles têm que ter a função ali de disparar trigger, de poder disparar uma animação, um evento, trocar de tela."

## Hoje
O botão só tem "Event name (on click)": um texto que vai ao Narrative e aos scripts. Sem código ou grafo ouvindo, nada acontece.

## Decisão
Lista **On click** no Inspector do botão e do botão de toque, com até 8 ações em ordem. Cada uma tem tipo e alvo:

| Tipo | O que faz | Executor que já existe |
|---|---|---|
| Change scene | troca de cena, com fade opcional | `scene_change` |
| Send event | evento para um objeto, uma tag ou todos | `send` |
| Fire trigger | dispara um gatilho do Narrative | fila de eventos do Narrative |
| Play animation | toca a animação do objeto (sprite ou Animator) | `playSprite`; Animator a ligar |
| Show / hide Canvas | troca de tela sem trocar de cena | `ui_show`, `ui_hide` |
| Play / stop sound | som do objeto | `sound_play`, `sound_stop` |
| Create / destroy / enable object | objeto da cena | `spawn`, `destroy`, `setActive` |

- Um executor só, `Editor::narrativeAction`: botão e Narrative nunca divergem. Nenhum bloco muda.
- O clique leva o **id do elemento**, não só o texto: dois botões com o mesmo evento não se confundem, e um botão sem evento também funciona.
- Troca de cena é a última ação a rodar, porque ela refaz a lista de scripts.
- Cena inexistente ou objeto não encontrado: aviso com o nome do botão, e cena escolhida em lista, não digitada.
- Cena antiga abre igual: a lista só é gravada quando tem algo.

## Testes que falham antes
Clique num botão sem evento e com "Change scene" troca a cena; dois botões com o mesmo evento rodam só as próprias ações; ordem das ações; gravação e leitura; alvo inexistente avisa e o jogo segue. Na tela: menu da Rua Noturna sem nenhum script.

## Por que os botões da Rua Noturna não trocavam de cena (reproduzido em 31/12/2026)

1. **Script do jogo errado.** Os três scripts usavam `loadScene`, que só prepara a cena; quem troca é `changeSceneOnLoad`. Corrigido no Desktop e provado com clique no menu: a Rua abriu. "Treino de mira", "De novo" e "Menu" receberam a mesma correção e ainda não foram clicados.
2. **Aba Scene (BUG-455).** Com o Play ligado, o Canvas aparece na aba Scene igual ao do jogo, mas é só um desenho: o clique selecionou "Barreira 2". O João escolheu: ao dar Play, a aba Game vem para a frente, com opção em Settings para desligar. O Play do console e dos testes não mexe nas abas.
3. **Nome que engana.** `loadScene` parece trocar de cena, e quem escreveu a engine errou. Proposta: `changeScene(...)` como nome principal da troca, `loadScene` avisando quando recebe fade e nada pede a troca, e a Ajuda dizendo isso logo no primeiro exemplo.
