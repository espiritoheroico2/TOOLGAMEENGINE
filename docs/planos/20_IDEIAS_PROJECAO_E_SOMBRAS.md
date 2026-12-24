# 20 — Ideias para discutir: Efx Area e sombras de luz pontual

> Anotado em 24/12/2026, a pedido do João: "anote tudo, não execute, só escreva e me de sua opinião". **Não é plano, não está na fila e nada foi implementado.**

## Parte 1 — Efx Area

> **Nome decidido por João em 24/12: Efx Area** ("Efx Área" em português). Substitui `projection_box` e `projection_area`; a opção das configurações passa a ser "effects inside Efx Area". O texto abaixo guarda o pedido original.

### A ideia do João

- Objetos que criam uma área onde certos efeitos e configurações funcionam.
- Luz volumétrica combina com ambiente fechado; ao ar livre pode não ser útil o tempo todo.
- As partículas no ar (moles) não aparecem em todo lugar no mundo real; limitar por área economiza.
- Uma opção nas configurações, ligada por padrão: **"effects inside projection"** (efeitos só dentro do projection).
- Uma categoria nova nas configurações só para efeitos de iluminação e partículas na iluminação.
- O projection pode incluir efeitos locais, como nuvem de poeira e gás.
- Opção para ver o efeito mesmo fora do projection.
- Isso é diferente das partículas comuns, que são postas à mão durante a criação da fase e já trazem as próprias configurações.

### O que existe hoje

| Efeito | Onde vale | Prova |
|---|---|---|
| Luz volumétrica | A cena toda, ou por luz (global, própria ou desligada) | `volMode` em `components.hpp` |
| Poeira no feixe (`volMotes`) | A cena toda, onde houver feixe | `volapply` |
| Feixe de janela | Já é uma caixa local, ligada mesmo com o volumétrico global desligado | `LightWindowComp` |
| Luz indireta | Sonda com região | `LightProbeComp` |
| GI por região | Não existe; estava guardado como `GiVolumeComp` | [plano 08](08_PLANO_GI_LIGHTPRISM_V2.md) |

### Opinião

**A ideia é boa e resolve um problema real.** Outras engines usam áreas parecidas: a Unity tem neblina local com [distância de sumiço e limite de quantas aparecem na tela](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@14.0/manual/Local-Volumetric-Fog). E esta engine já tem três casos soltos que o projection poderia unir.

Mudanças que sugiro:

1. **Um objeto com forma, não dois.** `box` e `area` fariam o mesmo; a forma vira uma opção: caixa, esfera ou "sem limite" (a cena toda).
2. **Outro nome.** Em gráficos, "projection" é a câmera ou uma imagem projetada, como um decal. **Resolvido: Efx Area.**
3. **O objeto é uma área vazia; os efeitos são complementos** que se adicionam a ela: Volumétrico, Poeira, Gás, GI. Mesma regra da deformação de malha: modular, nunca embutido em tudo.
4. **Borda suave.** Sem ela, o efeito liga de repente ao cruzar a parede. Cada área precisa de uma faixa de transição.
5. **Prioridade** quando duas áreas se cruzam.

### Onde está o ganho, e onde não está

- **Ganha** quando a área está fora da visão ou longe: o efeito nem roda.
- **Ganha** dentro da visão se o cálculo for limitado aos pixels e à profundidade da caixa.
- **Não ganha** se o efeito rodar na tela inteira e só for apagado fora da caixa. É o erro mais fácil de cometer.
- Com a câmera dentro do bar, o custo é quase o de hoje. Por isso a área **não resolve sozinha** as travadas de lá.

### O cuidado com o padrão

"Só dentro do projection" ligado por padrão apagaria o volumétrico das cenas que já existem, porque elas não têm nenhuma área. Proposta: cena **nova** nasce com a opção ligada; cena antiga abre como era. E, se a opção estiver ligada sem nenhuma área na cena, a Settings avisa, para ninguém achar que o efeito quebrou.

"Ver fora do projection" deveria ser uma opção da janela Scene, só de edição, para não ir por engano ao jogo exportado.

### Categoria nova nas configurações

Concordo. "Efeitos de luz" reuniria luz volumétrica, poeira no ar, feixes, bloom e a regra das áreas. Hoje estão no meio da iluminação.

### Se for aprovado

1. Medir quanto custam hoje volumétrico e poeira no Bistro, dentro e fora do bar. Se for pouco, o motivo passa a ser controle artístico, e não desempenho.
2. Área com volumétrico e poeira, com borda suave.
3. Gás e nuvem de poeira.
4. GI por região, se ainda fizer falta.

### Perguntas para o João

| # | Pergunta | Recomendação |
|---|---|---|
| P1 | Nome | **Decidido por João em 24/12: Efx Area** |
| P2 | A área muda outras configurações (cor, exposição, som abafado)? | Depois. É útil, mas dobra o tamanho |
| P3 | Jogador dentro da área dispara evento para script e Narrative? | Sim, numa segunda etapa: sai barato e serve a muitos jogos |

## Parte 2 — Sombra de luz pontual por SDF ou outra técnica

### A ideia do João

Sombra de luz pontual gerada por SDF em tempo real, ou outra tecnologia otimizada, porque a textura de sombra das luzes pontuais muitas vezes não fica bonita.

**Esclarecido por João em 24/12:** a sombra por SDF é **só para lanternas, luzes pequenas etc.**, e não precisa de muitos detalhes. Só anotar; não fazer nada ainda.

### Por que fica feia hoje

Cada luz pontual desenha seis imagens, uma por direção. Com 128 a 256 pixels por face, a borda serrilha. Com 1.024, melhora, mas são 24 imagens para 4 luzes. O filtro tem largura fixa: a sombra não fica mais suave longe do objeto, como na vida real. O limite é de 4 luzes.

### Comparação

| Caminho | Beleza | Custo | Problema |
|---|---|---|---|
| Mapas de hoje, melhorados: refazer só o que mudou, resolução pela distância, borda que abre com a distância | Boa | Baixo quando a cena está parada | Continua com limite de luzes |
| **Ray tracing** (plano 03, etapa 10) | A melhor, inclusive em detalhe fino | Depende da placa; a RX 6500 XT é de entrada | Precisa de filtro; não há no OpenGL |
| SDF | Muito suave | Baixo por luz, mas exige os volumes prontos na GPU | Perde detalhe fino (grade, corda, cadeira); personagem que se deforma não entra |

A documentação da Unreal confirma os dois lados do SDF: a borda suave sai [quase pelo preço de um raio](https://dev.epicgames.com/documentation/unreal-engine/distance-field-soft-shadows-in-unreal-engine), mas a qualidade depende da resolução do volume, e só vale para [malhas estáticas, com limite na escala não uniforme](https://dev.epicgames.com/documentation/unreal-engine/mesh-distance-fields-in-unreal-engine).

### Opinião

**Não começar por SDF.** O [plano 16](16_ESTUDO_SDF.md) já dizia não para sombra por SDF, e os volumes de que ela precisa ainda não existem. Um bar cheio de cadeiras, garrafas e grades é justamente o caso em que o SDF perde detalhe.

Ordem que recomendo:

1. Medir e corrigir o refazer dos mapas (G4 do [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md)). Ajuda todo mundo, inclusive sem ray tracing.
2. Sombra por ray tracing correta (etapa 10 do [plano 03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md)).
3. Borda que abre com a distância nos mapas, para quem não usa ray tracing.
4. Reavaliar o SDF quando os volumes existirem por causa das partículas. Aí o custo de testar será pequeno, e ele pode servir para luzes distantes ou para placas sem ray tracing.

### Com o esclarecimento do João, a opinião muda

Para luz **pequena e de alcance curto**, o SDF passa a fazer sentido, porque os pontos fracos dele pesam menos:

- A falta de detalhe quase não aparece numa sombra macia de lanterna ou vela.
- Alcance curto quer dizer poucos objetos por raio, e portanto menos custo.
- Não gasta um dos 4 lugares de luz com mapa de sombra, nem redesenha a cena 6 vezes por luz.

Proposta para quando chegar a hora: a opção "Sombra" de cada luz (etapa 10 do plano 03) ganha o valor **"suave (SDF)"**, sugerido para luz de alcance curto. Luz grande continua em mapa ou ray tracing.

Continua dependendo do volume por malha do [plano 16](16_ESTUDO_SDF.md), que ainda não existe na GPU. Personagem que se deforma precisa de outra solução, como cápsulas no lugar do volume. Uma lanterna na mão do jogador se move o tempo todo: é o caso a medir primeiro.

### O que mudaria esta opinião

Se a medição mostrar que o ray tracing passa de 2 ms com duas luzes na RX 6500 XT, o SDF sobe na lista.

## Não verificado

- O custo atual do volumétrico, da poeira e das sombras pontuais no Bistro.
- O defeito da opção atual de sombra local por raio foi lido no código, não visto na tela.
- Sem segunda opinião do Gemini: a conexão falhou nesta sessão.
