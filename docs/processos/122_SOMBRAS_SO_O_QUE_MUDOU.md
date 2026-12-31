# 122: Sombras, refazer só o que mudou

**Pedido do João (31/12/2026):** "faça o plano das sombras enquanto a build roda".
**Estado:** plano, sem código. **Commit-base:** `66a85f3`, mais os consertos do processo 121.

## 1. Problema medido

Cena Rua do FPS de teste, 10.214 objetos, Vulkan, RX 6500 XT, no Play:

| Medida | Valor |
|---|---:|
| Zona de GPU `shadow` | 8,6 a 10,5 ms |
| Tempo de GPU do quadro | 19,1 ms |
| Cascatas refeitas por quadro | 3 de 3 |
| Cascatas reaproveitadas | 0 |

As sombras são cerca de metade do tempo da placa de vídeo. A cena usa 3 cascatas de 2048 e até 2 luzes locais com sombra, com 6 faces cada no máximo: até 15 passes. **Não medido:** quanto é do sol e quanto é das luzes locais, porque as duas partes usam o mesmo nome de zona (`gpu_renderer_end.cpp:175` e `:230`).

## 2. Causas, no código

1. **Sol.** A chave é uma só para a cena toda e muda quando *qualquer* `Transform` muda (`editor_hier.cpp:350`, `casterSignatureEpoch`). O objeto da câmera, a arma e um objeto sem sombra também contam, porque também têm `Transform`. A chave diferente invalida todas as cascatas (`gpu_renderer_passes_aux.cpp`, `updateCsmCache`).
2. **Luzes locais.** Existe cache por face, mas com o Entity Manager a assinatura inclui `contentSerial()` da cena inteira (`gpu_renderer_end.cpp:138-142`). Um zumbi do outro lado do mapa refaz as faces de todos os postes.
3. **Consequência no sol.** A cadência 1/2/4, que adia cascatas distantes quando a câmera anda, só vale com a chave igual. No Play ela nunca entra.

## 3. Solução

### Etapa S0: medir separado

Zonas `shadow_sun` e `shadow_local`, e contadores de faces refeitas no `perf.snapshot`. Quem lê o nome `shadow` hoje (console, painel e testes) é levantado e ajustado no mesmo lote.

### Etapa S1: sujar só a sombra atingida (a imagem não muda)

> **O código saiu diferente (31/12/2026).** Quem anota as mudanças é o `EntityManager`, em `engine/render`, com a esfera antiga e a nova de cada objeto que faz sombra, e não os dois produtores do editor descritos abaixo. Motivo e julgamento no [processo 123](123_QUADRO_HDR_PARTICULAS_E_SOMBRA_POR_VOLUME.md). O texto a seguir é o plano original.

Há dois produtores, os dois com ou sem Entity Manager:

- **Movimento:** o cache de matrizes do editor (`wmMarkDirty`, `editor_hier.cpp:156`).
- **Todo o resto** (criar, apagar, ligar, desligar, malha, `castShadow`, camada, oculto, streaming): não passa pelo cache de matrizes. Quando muda a versão de `MeshRenderer`, `Inactive`, `RenderLayerComp`, `Parent`, a versão estrutural ou o conjunto oculto da vista, uma varredura compara cada objeto com o registro de sombras e marca só os que diferem. Um lugar só detecta tudo, sem espalhar avisos pelo código. Em quadro sem essas mudanças, a varredura não roda.

Consumidor: o renderizador, ao decidir cada cascata e cada face.

1. **Lista própria, `ShadowChanges`.** Não reaproveita `wmDirty_`, que `emSyncScene` limpa na primeira vista (`em_sync.cpp:988-989`) e que ninguém limpa quando o Entity Manager está desligado. Cada mudança recebe um número de ordem que só cresce.
2. **Esfera antiga e esfera nova.** A lista guarda a última esfera com que cada objeto fez sombra. No momento da mudança, antes de o cache ser reescrito, a antiga sai desse registro. As duas são necessárias: sem a antiga, a sombra de quem saiu ficaria gravada no chão.
3. Uma cascata ou face fica suja se alguma dessas esferas toca o volume dela.
4. **O que conta como mudança:** mover, criar, apagar, ligar, desligar, trocar malha, trocar `castShadow`, trocar de camada, entrar ou sair pelo streaming de região (`editor_render_scene.cpp:290`) e ficar oculto numa vista. Mudar só a cor não conta.
5. **Luz e resolução** continuam nas chaves que já existem (`shadowContentKey` e `pointShadowFaceSignature`). Só a parte dos objetos sai da chave.
6. **Duas vistas.** Os mapas são um conjunto só para as vistas Scene e Game. Cada mapa guarda qual vista o desenhou e até que número de ordem. Vista diferente refaz tudo. Hoje `shadowView_` é gravado e nunca lido (`gpu_renderer_passes_aux.cpp:377`); passa a ser conferido.
7. **LOD.** A malha usada na sombra depende da distância da câmera. Hoje isso já é um limite conhecido (`editor_hier.cpp:349`). Sem o Entity Manager, a malha escolhida já entra na assinatura da face, e trocar de LOD a refaz. Com ele, quem escolhe é a placa de vídeo e a CPU não sabe: cada face local guarda a posição da câmera com que foi desenhada e é refeita se a câmera andou mais de 2 m. Entre 0 e 2 m a face pode ter o LOD anterior. É um limite aceito, menor que o de hoje, em que a face não se refaz por causa da câmera. As cascatas já se refazem quando a câmera muda a matriz delas.
8. **Sem certeza, refaz tudo:** mais de 4.096 mudanças, troca de cena, troca de API, malha animada por deformação, grama, terreno em blocos, objeto sem esfera conhecida, troca de `lib.meshCount()` (modelo carregado ou descarregado) ou malha interna editada. Cada vez que isso acontece, um contador do `perf.snapshot` diz o motivo.

Código novo em arquivo próprio, `engine/render/include/tool/render/shadow_changes.hpp`, testável sem GPU. `gpu_renderer.hpp` tem 1.169 linhas e `editor_state.hpp` está no limite de 1.200: o estado entra como um único membro.

**Ganho esperado:** grande quando os zumbis estão longe das luzes e pequeno quando estão perto. As cascatas do sol cobrem até 45 m à frente da câmera, onde os zumbis costumam estar, então nelas o ganho pode ser baixo. Só a medida responde.

### Etapa S2: separar parado de móvel (só se a S1 não bastar)

Um mapa guardado com quem está parado; por quadro, copia-se esse mapa e desenha-se por cima só quem se move. É a técnica usada pela Insomniac, pelo HDRP da Unity e em Cyberpunk 2077. "Parado" é o objeto sem mudança há 60 quadros, decidido pela engine, sem marcação do usuário.

- **Custo:** com 3 cascatas de 2048 em R32F, mais 48 MB de VRAM, sem contar a profundidade, e uma cópia de 16 MB por cascata refeita.
- **Risco:** a câmera do FPS anda quase sempre. Quando a matriz da cascata muda, o mapa guardado perde a validade. Nas luzes locais, que não andam, a técnica rende mais. **Começar por elas.**

### Etapa S3: cadência opcional (muda a imagem)

Cascatas distantes a cada 2 ou 4 quadros mesmo com objetos em movimento. A sombra de longe anda aos saltos. Entra como opção nas configurações, **desligada por padrão**, com ajuda e traduções.

## 4. Testes

Escritos antes do código, e têm de falhar na versão atual:

1. Mover um objeto sem sombra, com a câmera parada, não refaz cascata nem face.
2. Mover um objeto fora do alcance do poste não refaz as faces dele.
3. Mover um objeto dentro do alcance refaz só as faces tocadas.
4. Objeto que **sai** do alcance: a sombra some no quadro seguinte.
5. Apagar, desligar e tirar `castShadow`: a sombra some no quadro seguinte.
6. Duas vistas alternadas enxergam a mesma mudança, e uma nunca usa o mapa desenhado pela outra.
7. Lista cheia refaz tudo.
8. **Imagem idêntica:** 60 quadros com objetos andando, com o cache e com tudo refeito à força. Diferença máxima 0, em Vulkan e D3D12, com a câmera parada. Com a câmera andando, o teste fixa o LOD, para comparar só o cache. Outro caso, com LOD livre: depois de a câmera andar mais de 2 m, a diferença também é 0.
9. Os testes 2 a 5 rodam com o Entity Manager ligado e desligado.
10. Objeto que entra ou sai pelo streaming de região, ou fica oculto na vista, atualiza a sombra.

Os testes atuais de `CSM cache` em `selftest_light.cpp` continuam sem afrouxar, inclusive o que exige refazer tudo quando a chave muda.

## 5. Critério para aceitar

| Etapa | Entra se |
|---|---|
| S0 | As duas zonas somadas dão o valor antigo, com 5% de tolerância |
| S1 | Teste 8 com diferença 0; a zona de sombra cai na cena Rua com 12 zumbis e não piora com 400 |
| S2 | Medida da S1 ainda acima de 4 ms; VRAM extra dentro do orçamento da placa de 8 GB |
| S3 | Decisão do João, depois de ver a comparação |

Medir na Rua com 12 e com 400 zumbis, no Vulkan e no D3D12, três rodadas cada. No `Meu Jogo2`, só leitura.

## 6. Riscos e como reverter

- **Sombra fantasma** (o cache não percebe uma mudança): é o risco principal, coberto pelos testes 4, 5 e 8. A variável `TOOL_SHADOW_FULL=1` refaz tudo e serve para comparar.
- **Custo de CPU da lista:** objetos que mudaram vezes volumes, no máximo 15. Medir com 400 zumbis.
- **Reverter:** tirar o arquivo novo e voltar à chave única. S1, S2 e S3 são independentes.

## 7. Ordem

S0 e S1 entram na próxima leva, na mesma build dos bugs. S2 e S3 só depois das medidas.

## 8. Fontes

- [CSM Scrolling, Insomniac, SIGGRAPH 2012](https://advances.realtimerendering.com/s2012/insomniac/Acton-CSM_Scrolling(Siggraph2012).pdf)
- [Shadows Optimizations in Cyberpunk 2077, SIGGRAPH 2021](https://history.siggraph.org/wp-content/uploads/2022/06/2021-Talks-Dybisz_Shadows-Optimizations-in-Cyberpunk-2077.pdf)
- [Sombras em cache no HDRP, Unity](https://github.com/Unity-Technologies/Graphics/pull/1559)
- [Cached Shadows, CryEngine](https://cryengine.com/docs/static/engines/cryengine-3/categories/1114113/pages/21267738)

Lidas pelo resumo da busca, não por inteiro.

## 9. Sentença do Juiz

**1ª sentença (31/12, Haiku): REPROVADO**, com oito lacunas. Conferidas no código por quem coordena:

| Lacuna | Conferência | Resposta |
|---|---|---|
| `wmDirty_` é limpo pela primeira vista | Procede | Item 1: lista própria |
| A esfera antiga não existe | Procede | Item 2 |
| Caminho sem Entity Manager | Procede | Item 1 e teste 9 |
| LOD depende da câmera | Procede; os testes 1 e 8 se contradiziam | Item 7 e testes 1 e 8 |
| Estado de cascata único para as duas vistas | Procede quanto a `shadowView_` nunca ser lido. Imagem errada hoje: não provada | Item 6 e teste 6 |
| Luz e resolução fora da lista | Procede em parte: direção, intensidade e resolução já estão na chave. Cor e intensidade não mudam o mapa | Item 5 |
| Oculto por vista | Procede | Item 4 e teste 10 |
| Streaming de região | Procede | Item 4 e teste 10 |

**2ª sentença (31/12, Haiku): REPROVADO**, com duas lacunas:

| Lacuna | Conferência | Resposta |
|---|---|---|
| Criar, apagar e trocar `castShadow` ou malha não passam pelo cache de matrizes | Procede | Segundo produtor, na seção 3 |
| A regra dos 2 m não acompanha a troca de LOD | Procede só com o Entity Manager | Item 7 e segundo caso do teste 8. Diferença 0 a qualquer passo da câmera foi recusada: nem a versão atual cumpre |

**3ª sentença (31/12, Haiku): REPROVADO**, com uma lacuna: carregar ou descarregar um modelo muda a sombra e não estava na lista. Procede (`editor_hier.cpp`, `casterSignatureEpoch`). O texto pedido pelo Juiz entrou no item 8, junto com a malha interna editada, que está na mesma chave. Não houve 4ª sentença: a única lacuna foi fechada com o texto do próprio Juiz.

Uma afirmação do Juiz nas duas primeiras sentenças não se confirmou, e ele a retirou na 3ª: no caminho normal a posição da câmera não entra em `casterHash`, que usa só as versões dos componentes. `hashCasters`, com a câmera, só roda quando `renderWorldMatCacheActive_` está desligado (`editor_render_helpers.cpp:147`).
