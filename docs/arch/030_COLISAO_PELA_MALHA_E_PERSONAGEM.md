# 030: colisão que segue o modelo e componente de personagem

31/12/2026. PLANO. Nada implementado. Pedido do João (por voz):

> "tá lá marcado que o corpo de colisão dele vai ser o próprio mesh. Só que isso não está acontecendo [...] você dá um tiro e aí o tiro pega no poste, só que o colisor do poste está pegando uma área que não existe poste. [...] ou você coloca uma estrutura de criação de colisão no shape exato do mesh, ou [...] um colisor poligonal que tenta fazer uma camada por cima, mas com poucos triângulos"
>
> "ter um componente do character controller. Que já vem com uma cápsula de colisão, e aí coloca o personagem tudo ali."

## 1. Causa

`Editor::colliderFor` (`apps/editor/editor_play.cpp`): com o colisor em "Auto (from mesh)", todo modelo importado (`shape == 3`) vira **uma caixa** em volta da malha inteira. A opção "Simplified hull" troca a caixa por **um** casco convexo: melhor, mas ainda tampa o vão embaixo do braço do poste. O rótulo promete o que o código não faz. Na cena Rua do jogo FPS, 86 objetos usam essa opção.

A Newtoon só tem caixa, esfera, cilindro e casco convexo. "Capsule" no Inspector também é um cilindro.

## 2. Colisor de malha

**Decisão: várias peças convexas por objeto**, a "camada com poucos triângulos". A Newtoon já colide e lança raios contra cascos; um objeto com vários corpos parados já existe (`pushVoxelChunkPhysics`).

1. `newtoon_decompose.hpp` (na Newtoon, dona do recurso): solda vértices e separa a malha em partes ligadas. Poste, carro, banco e janela são feitos de peças soltas: cada uma vira um casco quase exato.
2. Parte que não é convexa (arco, L, tigela) é cortada ao meio pelo plano que mais reduz o vazio entre casco e malha, até ficar dentro da tolerância ou chegar ao limite.
3. Limites ajustáveis no componente: tolerância e máximo de peças (proposta: 32). Passou do limite: usa o que tem e avisa no log com o nome do objeto (sem falhar calado).
4. Resultado guardado por malha, como os cascos de hoje: cem postes calculam uma vez.
5. Objeto parado: um corpo por peça. Objeto que se move: um casco só nesta etapa; corpo composto (várias peças, uma massa) é a etapa 4.
6. "Auto (from mesh)" passa a fazer isso para modelos. Caixa, esfera e cilindro continuam como escolha manual, para quem quer o mais barato.

Malha com triângulos exatos (terreno, caverna) fica fora: exige outra fase de contato. Reavaliar se as peças não bastarem.

## 3. Componente Character Controller

Componente do ECS que funciona em objeto vazio ou com modelo; os filhos (corpo, câmera, arma) seguem o objeto.

- **Cápsula de verdade** na Newtoon (hoje não existe): altura, raio e centro no Inspector, desenhada na cena.
- Movimento próprio, sem ser empurrado pela física: anda, desliza na parede, sobe degrau (altura máxima), respeita inclinação máxima, gruda no chão ao descer, pula e cai.
- Parâmetros: velocidade, corrida, pulo, gravidade, degrau, inclinação, controle no ar, empurrar objetos (liga/desliga).
- Sintaxe fácil: `mover(direcao)`, `pular()`, `noChao()`; nomes finais com o Flow. Entra na Ajuda no mesmo lote.
- Serve ao jogador e aos zumbis: um raio e uma varredura por personagem por passo, sem resolver contatos entre corpos. Pode aliviar a horda; **a medir**.

## 4. Etapas e testes que falham antes

| # | Etapa | Teste |
|---|---|---|
| 1 | Decomposição em peças | poste em L: ponto e raio no vão **não** batem; no braço e na haste batem; malha convexa vira 1 peça |
| 2 | "Auto (from mesh)" usa as peças | cena com o `poste.glb`: tiro ao lado do poste passa; em cima do degrau do modelo, a altura do chão é a do degrau |
| 3 | Colisor desenhado na cena mostra as peças | print com "Show collider" |
| 4 | Corpo composto que se move | carro cai e apoia nas rodas, não numa caixa |
| 5 | Cápsula e Character Controller | sobe degrau de 0,3 m, não sobe de 0,6 m; desliza na parede; não treme parado; não atravessa em 60 e em 20 FPS |
| 6 | Jogador do FPS passa para o componente | jogar a Rua: andar, pular no carro e no banco |

Medir antes e depois (lei 74): cena Rua com 12 e 400 zumbis, tempo de física e tempo de abertura.

### Estado da etapa 1 (31/12/2026)

`newtoon_decompose.hpp` pronto na cópia de trabalho: nove testes passam (cubo, L, poste, anel, chapa, chapa em L, entradas ruins, mesmo resultado sempre). Programado pelo Gemini, conferido e corrigido aqui. A conferência achou o BUG-456 na própria Newtoon. **Nada usa a decomposição ainda**: a etapa 2 liga as peças aos objetos parados.

## 5. Riscos

- Mais corpos parados na árvore de busca: medir na Rua.
- Cenas antigas mudam de comportamento em "Auto". É a correção pedida; quem quiser a caixa escolhe "Box".
- Entrada nova no arquivo de cena: conferir gravação e leitura.
