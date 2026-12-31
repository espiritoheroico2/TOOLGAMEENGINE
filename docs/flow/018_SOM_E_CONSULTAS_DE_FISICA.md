# Plano do Flow 018: som e consultas de física nos scripts e no Narrative

**Data:** 30/12/2026. **Processo:** [111](../processos/111_PROXIMA_LEVA_SOM_CONSULTAS_E_BIBLIOTECAS.md), itens A2, A5 e A6.
**Situação:** código escrito por quem coordena antes do parecer do Flow, para caber no lote que o João pediu. O parecer e o do Juiz ainda faltam.

## O que a pessoa escreve

```cpp
tool::Object self(ctx);
self.sound.play();                       // toca o Audio Source deste objeto, do começo
self.sound.stop();
self.sound.playFile("Assets/tiro.wav");  // sem lugar na cena

if (auto hit = self.physics.raycast(ctx->pos, {0, -1, 0}, 1.1f)) { }             // hit.name, hit.point, hit.normal, hit.distance
self.physics.sphereCast(ctx->pos, 0.5f, {1, 0, 0}, 10);
self.physics.boxCast(ctx->pos, {0.5f, 1, 0.5f}, {0, 45, 0}, {1, 0, 0}, 10);
self.physics2D.raycast(ctx->pos, {1, 0}, 10);                                    // mundo 2D, separado
self.physics2D.circleCast(ctx->pos, 0.5f, {1, 0}, 10);
self.physics2D.boxCast(ctx->pos, {0.5f, 1}, 30, {1, 0}, 10);
self.physics.debug().raycast(ctx->pos, {0, 0, -1}, 20);                          // o mesmo, desenhado na janela Scene
```

## Decisões

| Decisão | Porquê |
|---|---|
| 3D e 2D em nomes separados | Pedido do João; são dois mundos que não se enxergam |
| `debug()` devolve a mesma API | Liga e desliga o desenho sem reescrever a linha |
| O próprio objeto e os gatilhos não são acertados | É o erro mais comum de quem faz o primeiro raycast |
| `hit.ref` além de `hit.name` | Nome repetido não confunde o objeto acertado |
| `play` por nome avisa quando o objeto não tem Audio Source | Silêncio sem explicação foi a queixa do João |

## Blocos que andam juntos

| Bloco | Antes | Agora |
|---|---|---|
| `audio` (campo `clip`) | Só escrevia no Console | Toca o arquivo, ou a fonte de som com esse nome |
| Ação `sound_play` | Não existia | Toca a fonte de som do objeto |
| Ação `sound_stop` | Não existia | Para a fonte de som do objeto |

O código C++ gerado pelo Narrative faz o mesmo que o Play. Consultas de física não têm bloco: ficou de fora de propósito, porque dependem de um bloco com saída "acertou / não acertou".

## Perguntas para o Flow

1. `self.sound.playFile` ou `self.sound.play("Assets/...")`?
2. Um bloco de consulta no Narrative vale o próximo plano?
3. `material`, `camera`, `dialogue`, `quest` e `damage` continuam só escrevendo no Console.
