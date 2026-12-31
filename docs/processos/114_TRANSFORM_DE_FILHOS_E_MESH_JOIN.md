# 114: Transform de filhos mais leve e Mesh Join (experimentais)

**Aberto:** 30/12/2026, a pedido do João. **Situação:** plano. Nada programado.

## Pedido do João

> Um relógio no braço do personagem, o transform do relógio ta calculando o tempo inteiro, não tem como deixar esse transform de lado? [...] mas o relógio mantem no braço e segue o braço.

> pode colocar a 1 e 2 de forma experimental e checar os resultados antes de implementar oficialmente, pra ver se não dá bug. O 3 pode virar um componente como mesh join, que faz um objeto filho juntar com a malha do pai , mas deforma junto e dá o join durante o pai e pode ser desfeito, é possível? Colocar como experimental e testar seria bom. Vc usa uma cena que vc ja fez, como a do ragdoll pra testar isso.

## Como é hoje (lido no código em 30/12)

- `Editor::wmUpdateIncremental` (`editor_hier.cpp:110-169`) recalcula só quem mudou e os descendentes. Objeto parado não custa nada.
- Ao recalcular um filho, a matriz local é remontada (três senos e cossenos, cinco produtos de matriz: `components.hpp:534`), mesmo que o filho nunca tenha mudado em relação ao pai.
- Filho direto de uma raiz usa a matriz pronta do pai. Neto em diante sobe a cadeia inteira (`worldMatWalk`, `editor_world_mat.hpp:13`), embora a varredura já ande do pai para o filho.
- `meshOf` (`editor_render_helpers.cpp:88`) já troca a malha de um objeto por outra durante o Play (rig). O Entity Manager já aceita partes extras com material próprio no mesmo objeto (`EmSubPartSpec`, `em_sync.cpp`).

## Parte A: transform de filhos (opções 1 e 2)

Chave `TOOL_HIER_FAST=1` em `dev_flags.hpp`, **desligada por padrão**. Sem a chave, o caminho de hoje fica igual.

1. **Matriz local guardada.** Só para quem tem pai, numa tabela à parte (4 bytes por objeto e 64 por filho). Quem teve o próprio `Transform` escrito refaz a local; quem chegou só porque o pai andou usa a guardada. A reconstrução completa descarta a tabela.
2. **Mundo = mundo do pai pronto × local.** Vale em qualquer nível quando o pai tem matriz válida neste carimbo. Pai dormente, sem `Transform` ou sem matriz: caminho de hoje.

Se um neto for visitado antes do avô, recebe um valor velho por um instante; ao visitar o avô a varredura desce de novo e corrige. O teste cobre essa ordem.

A ordem das multiplicações muda, então o último bit pode diferir. O aceite compara com tolerância, não bit a bit.

**Testes** (escritos antes): cadeia de 5 níveis; pai e neto mudando no mesmo quadro, nas duas ordens; trocar de pai; apagar e reusar índice; pai dormente; filho mudando sozinho; reconstrução completa no meio. Cada caso compara com `worldMatWalk`, tolerância de 1e-4.

**Medição:** 1.000 personagens de 20 peças em 4 níveis, todos andando; e a cena do ragdoll. Mediana de 3 execuções, com e sem a chave, medindo o tempo de `beginWorldMatFrame`. **Só vira padrão se** ganhar 20% ou mais nesse passo na cena dos personagens, não piorar mais de 2% com objetos sem pai, e a suíte inteira passar com a chave ligada.

## Parte B: componente Mesh Join

O componente fica no **filho**. Enquanto ligado, durante o Play, a geometria dele é desenhada como parte do pai.

1. **Juntar:** os vértices do filho são levados para o espaço do pai (relativa = local de cada nível até o pai). Mesmo material do pai: entram na malha do pai. Material diferente (o caso do relógio): viram parte extra do pai, com material próprio. A malha original nunca é alterada.
2. **Transform de fora:** o filho junto sai da atualização de matrizes. Se um script perguntar a posição, ela é calculada na hora.
3. **Desfazer:** desligar o componente, mudar o pai, o Stop, apagar um dos dois ou mexer no `Transform` do filho por script devolve o objeto separado no mesmo quadro.
4. **Deformar junto:** só quando o pai tem esqueleto (`RigComp`). Cada vértice do filho copia os pesos do vértice mais próximo do pai, calculados uma vez ao juntar. Pai sem esqueleto não deforma: o filho segue rígido.
5. **Física:** filho com corpo, junta, luz, som, partícula, script ou filhos próprios **não junta** na primeira versão, e o Inspector diz o motivo. No ragdoll, o relógio é filho de uma peça com corpo e não tem corpo: junta.
6. Marcado como **Experimental** no Inspector. Salvo na cena; cena antiga abre igual.

**Limites ditos de saída:** com material diferente continua havendo um desenho para o relógio; o que some é o transform. Seleção no Play escolhe o pai. O ragdoll de hoje move peças rígidas, não uma malha com esqueleto; por isso "deforma junto" precisa de um teste próprio, com `RigComp`.

**Testes** (escritos antes): posição dos vértices juntos igual à do filho separado (1e-4), com escala e rotação no pai; contagem de triângulos; desfazer por cada um dos cinco motivos; Stop devolve a cena; malha do pai recarregada; pesos copiados num pai com dois ossos; salvar e abrir.

**Na tela:** cena do ragdoll com um relógio no braço, com e sem Mesh Join, no Vulkan e no D3D12, com print.

**Medição:** a mesma cena dos 1.000 personagens, com as peças pequenas juntas.

## Arquivos

Novos: `hier_fast.hpp`, `mesh_join.hpp/.cpp`, `selftest_hier_fast.hpp`, `selftest_mesh_join.hpp`. Alterados com poucas linhas: `editor_hier.cpp`, `dev_flags.hpp`, `components.hpp`, `editor_render_helpers.cpp`, `em_sync.cpp`, Inspector, ajuda EN/PT. `editor_state.hpp` (1.196 linhas) não recebe lógica.

## Riscos e volta atrás

- Matriz velha aparecendo na tela: é o erro típico deste tipo de atalho. Por isso a comparação com `worldMatWalk` em cada teste.
- Sombra, ray tracing e oclusão usam caminhos próprios; o Mesh Join precisa ser visto nos três.
- Volta atrás: A, desligar a chave; B, remover o componente. Nenhum dado da cena é convertido.

## Fora deste processo

Juntar várias peças num personagem inteiro já no salvar, fazer o cálculo na placa de vídeo e juntar objetos com corpo físico.

## Sentença do Juiz

PROCESSO 114 — Transform de filhos e Mesh Join (plano, nada programado)
SENTENÇA: DEVOLVIDO (30/12, Juiz Haiku). Motivo: admissão falhou. Os autos não têm leis aplicáveis, nem o que não foi verificado, nem quem pode editar o quê (rito, item 1). O pedido de sentença APROVADO ou REPROVADO fica para a nova rodada.

LEIS (aplicáveis, a citar nos autos):
- Lei 13 — cumprida no estado atual; `editor_state.hpp` tem 1.196 linhas (`wc -l`), margem de 4. Pelo texto do plano, qualquer gancho nele estoura o limite. Prova: `apps/editor/editor_state.hpp`.
- Lei 47 e 46 — testes de regressão e selftest 100%: ausentes (ver condição 10).
- Lei 74 — violada no critério (condição 11).
- Lei 101 — violada: tabela nova de matriz local sem dono nem sincronização declarados (condição 8).
- Lei 140 — violada: o plano não diz o que não foi verificado (rito, item 1).

PERGUNTAS À DEFESA:
1. Como a tabela de matriz local se comporta quando `gpuMotionAll` pula a CPU (`editor_hier.cpp:192-230`, `wmCacheStale_`) e quando `TOOL_INC=0` (`editor_hier.cpp:192`)?
2. "4 bytes por objeto e 64 por filho" (plano, linha 22): de onde vem o número de 4 bytes?
3. Material diferente no Mesh Join: o caminho de "parte extra" existe só para `shape == 3` com `node` (`em_sync.cpp`, função `emResolveRenderableSpec`). Primitivas (`meshOf`, `editor_render_helpers.cpp:88-105`) não têm. Por que não usar `MeshSlotsComp` (`components.hpp:148`), que já faz multimaterial?
4. Quem é o dono da malha juntada, quem a libera e o que acontece quando a malha do pai muda (Rig, troca de malha)?
5. No ragdoll, `physics_ragdoll.cpp:317-319` escreve o Transform dos membros. O Mesh Join desfaz nesse caso? Como o plano trata a peça que vira corpo só no Play?

LACUNAS:
1. Autos sem a seção de leis aplicáveis, sem "o que não foi verificado" e sem "quem pode editar o quê" (rito, item 1).
2. Parte A, gpu-motion e `TOOL_INC=0` não têm regra de invalidação (condição da pergunta 1).
3. Consumidores da matriz incompletos. O plano cita só sombra, ray tracing e oclusão (linha 59). Faltam: `gi_sync.cpp:85`, `fx_particles.cpp:57-362` (emissor preso ao filho), `editor_rt_sync.cpp:129-396` (`rtMoved_`), `view_selection.hpp:27` (seleção por `drawMat`), `em_sync.cpp` (`wmDirty_`), física que lê o filho e exportação.
4. Parte A: a medição (linha 31) cobre só `beginWorldMatFrame`. Não cobre o quadro inteiro nem GPU.
5. Parte B, Entity Manager: o filho juntado precisa sair do EM para não desenhar duas vezes. Não há teste para isso.
6. Parte B, material diferente em primitivas: sem caminho definido (pergunta 3).
7. Parte B: o ciclo de vida da malha nova (memória, liberação, rejoin ao trocar malha) não está descrito.
8. Lei 101: a tabela de matriz local e o `Parent`/`Transform` são lidos em threads (`editor_world_mat.hpp:26-27` diz que a leitura roda em várias threads). O plano não documenta quem escreve, quem lê e a sincronização.
9. A cena do ragdoll (`samples/Fisica/Scenes/2 Ragdoll.scene.json`) não tem relógio. O plano parte de um objeto que não existe. Os filhos "Malha ..." (ex.: "Malha Quadril Boneco escada") são candidatos reais. O plano precisa dizer qual cena é usada e como o relógio entra.
10. Testes: nenhum arquivo de teste existe (`git grep` por `hier_fast`, `mesh_join` e `MeshJoin` não acha nada). O plano diz "escritos antes" mas não dá nome, arquivo nem registro em `tests/CMakeLists.txt` (Lei 47 e 46). Faltam testes de gpu-motion, `TOOL_INC=0`, sombra, GI, seleção e desfazer por Ctrl+Z.
11. Critério de medição fraco (Lei 74): mediana de 3 execuções, sem variância, sem timestamp de GPU. O projeto já tem `bench_report.hpp` (linha 141, "world-matrix incremental gave up"). O plano não o usa.
12. Parte B: não há medição de triângulos nem de draw calls para provar que juntar ganha algo. A medição da linha 50 só fala de peças pequenas juntas, sem métrica.

CONFERIDO NO CÓDIGO (afirmações corretas):
- `editor_hier.cpp:110` começa `wmUpdateIncremental` e termina em 170 (o plano diz 169; erro de 1 linha, aceito).
- `components.hpp:534`: `worldMatrix` (5 produtos e seno/cosseno). Correto.
- `editor_render_helpers.cpp:88`: `meshOf`. Correto.
- `editor_world_mat.hpp:13`: `worldMatWalk`. Correto.
- `editor_hier.cpp:49-56`: filho direto de raiz usa o cache do pai; neto sobe a cadeia. Correto.
- `em_sync.cpp:386`: `EmSubPartSpec`. Correto.
- `rig_play.hpp`: skinning na CPU por `RigComp`. Correto.

NÃO VERIFICADO:
- Nenhum teste rodado, nenhum build, nenhuma cena aberta. Conforme pedido.
- Desempenho real da Parte A e da Parte B (sem medição).
- Comportamento visual em Vulkan e D3D12.
- Se o relógio existe em alguma cena do projeto (não existe na do ragdoll; não varri as outras).

CORREÇÕES FEITAS: nenhuma. Processo devolvido; plano não programado.

DENÚNCIAS FORA DO PROCESSO:
- `editor_hier.cpp:3-5` diz "mesmo resultado bit a bit" da reconstrução completa. O próprio plano diz que o último bit pode diferir. Comentário a corrigir por quem for dono do código. Não corrigido aqui.

COMO REVERTER: não se aplica (sentença sem alteração de código). Para nova rodada: refazer os autos com as 12 lacunas e reenviar ao Juiz.

---

## Versão 2 (30/12/2026): respostas ao Juiz

Onde a versão 2 diverge da 1, vale a 2.

**Leis aplicáveis:** 13, 34 e 35 (tamanho), 46, 47 e 56 (teste antes), 74 (medir), 101 (dono do dado), 136 (falha não some), 140 (honestidade). **Quem edita:** só quem coordena, um escritor. **Commit-base:** `ba3eedf` mais o lote 111 e 112 não gravados.

### Parte A

- **Dono da tabela local (lei 101, lacunas 1 e 3):** `Editor`, num tipo novo `LocalMatCache` em `hier_fast.hpp`. Para cada objeto, 4 bytes com a posição na tabela; a tabela tem uma matriz de 64 bytes só para quem tem pai. Escrita apenas em `beginWorldMatFrame`, na linha principal, antes de qualquer leitura em paralelo; ninguém mais lê.
- **Validade:** cada entrada guarda a geração do objeto. Toda reconstrução completa (`fillRemaining`), `TOOL_INC=0` e a passagem pelo modo gpu-motion (`wmCacheStale_`) esvaziam a tabela. Com `TOOL_INC=0` ou gpu-motion a chave nova não faz nada.
- **Quem escreve `Transform` sem subir a versão** já quebraria o cache de hoje; o verificador por valor (`verifyVersionsByValue`) continua valendo e roda no teste com a chave ligada.
- **Precisão:** o comentário "bit a bit" de `editor_hier.cpp:3-5` será corrigido para dizer que vale só sem a chave.
- **Testes:** `apps/editor/selftest_hier_fast.hpp`, suíte `world`. Além dos sete casos da versão 1: `TOOL_INC=0`, ida e volta do gpu-motion, e desfazer e refazer (Ctrl+Z).

### Parte B

- **Como a malha chega ao desenho (lacuna 4):** a malha juntada entra por `Editor::meshOf`, como o rig faz. O caminho rápido registra o que `meshOf` devolve (`em_sync.cpp`, fim de `emResolveRenderableSpec`), então vale para formas simples. Não usa `EmSubPartSpec`.
- **Materiais:** os filhos ligados ao mesmo pai são agrupados por aparência igual (todos os campos do `MeshRenderer` menos forma, modelo e nó). O grupo igual ao pai entra na malha do pai. Em cada grupo restante, o primeiro filho vira o **líder** e recebe a malha dos outros. Um relógio de peça única e cor própria vira líder de si mesmo: **não ganha nada**, e o Inspector diz isso. Um relógio de seis peças e duas cores vira dois objetos.
- **Fora da primeira versão:** pai ou filho com vários materiais (`MeshSlotsComp`), modelo de várias partes, `PartOverrides`, `MeshImportFix`, espelho plano, sprite, objeto transparente. O Inspector diz o motivo.
- **Filho juntado (lacunas 2 e 6):** recebe `Inactive` durante o Play. Quem desenha, sombreia, ilumina ou emite já respeita `Inactive`; o teste confere cada consumidor da lista do Juiz (Entity Manager, GI, ray tracing, partículas, seleção). Além disso, a atualização de matrizes pula o filho juntado.
- **Dono e vida (lacuna 5):** `MeshJoinRuntime` em `PlayRuntime`. Nasce no começo do Play, morre no Stop, e a cena volta do retrato. Durante o Play, um pedido de desfazer devolve o `Inactive` anterior e refaz a malha do grupo no mesmo quadro. Troca de cena passa por `stopSceneSystems` e `startSceneSystems`, que já existem.
- **Ragdoll (lacuna 8):** `physics_ragdoll.cpp` escreve o `Transform` dos **membros**, que não têm malha. O pai do relógio é a peça "Malha Antebraco", que não se move em relação ao membro. Só mudança no `Transform` do próprio filho desfaz.
- **Cena (lacuna 7):** `samples/Fisica/Scenes/2 Ragdoll.scene.json`, copiada para o rascunho, com um relógio de seis peças e duas cores no antebraço de cada boneco. O arquivo do projeto não muda.
- **Ordem:** B1 sem deformação, com teste e print. B2, deformar junto com `RigComp`, só depois do B1 aprovado, com teste de dois ossos.
- **Testes:** `apps/editor/selftest_mesh_join.hpp`, suíte `play`, e a junção de vértices em `tests/test_mesh_join.cpp`, registrado em `tests/CMakeLists.txt`.

### Medição (lacuna 10)

Cena gerada: 1.000 personagens de 20 peças em 4 níveis, todos andando. Release, editor sozinho, 300 quadros depois de 120 de aquecimento, 5 execuções alternadas com e sem a chave. Registrar mediana, p95, quadro inteiro, tempo de `beginWorldMatFrame`, tempo de GPU, objetos desenhados, chamadas de desenho, triângulos e memória. Triângulos têm de ser iguais com e sem Mesh Join.

Critério: ganho de 20% no passo de matrizes **e** quadro inteiro igual ou melhor. Se o passo de matrizes for menos de 5% do quadro, isso é dito ao João e a chave fica desligada.

### Não verificado

Nada foi compilado, medido nem visto na tela. Não conferi se todo consumidor respeita `Inactive`; os testes vão dizer. Não sei quanto o passo de matrizes pesa hoje nessa cena.

## Sentença do Juiz — 2ª leitura (versão 2)

PROCESSO 114 — Transform de filhos e Mesh Join (plano)
SENTENÇA: APROVADO NO PLANO (30/12, Juiz Haiku). Vale só para o plano; a prova por teste vem na implementação, como pede o coordenador.
LEIS: 13, 34, 35, 46, 47, 56, 74, 101, 136, 140 declaradas na v2 (secao "Leis aplicaveis") e cumpridas no texto. Lei 13: a v2 cria `hier_fast.hpp` e `selftest_mesh_join.hpp` e não diz que `editor_state.hpp` (1.196 linhas) recebe linhas; manter zero linhas nele.
LACUNAS 1 a 11 (sentença 1): todas resolvidas no plano (v2): 1 gpu-motion e TOOL_INC=0 esvaziam a tabela; 2 consumidores listados com teste; 3 "4 bytes" explicado; 4 material e caminho de `meshOf` definidos; 5 dono e vida (`MeshJoinRuntime`); 6 `Inactive` tira do Entity Manager; 7 cena do relógio em rascunho; 8 ragdoll escreve só membros; 9 arquivos de teste nomeados e registro em `tests/CMakeLists.txt`; 10 medição com mediana, p95, quadro inteiro e GPU; 11 leis e "não verificado" declarados. Lacuna 12 (linha 170 em vez de 169) aceita.
CONFERIDO NO CÓDIGO (pedido do coordenador):
(a) `apps/editor/em_sync.cpp:455-472`: o fim de `emResolveRenderableSpec` registra `emr.registerMesh(*mesh)`, com `mesh = ed.meshOf(mr)` (linha 442-443). Correto. Retorna 2 (volta ao caminho lento) se a malha não for batível ou se o material tiver alfa; a v2 diz "formas simples", o que está certo.
(b) Respeito a `Inactive`: gi_sync.cpp:81,113,117; fx_particles.cpp:205,357; editor_rt_sync.cpp:153,376; view_selection.hpp:53,88; em_sync.cpp:411,808,820; sombra (caster) em editor_render_scene.cpp:166,174,247. Todos respeitam. A BVH de RT (`editor_rt_sync.cpp:129-131` e `342-344`, laço de `rtMoved_`) não confere `Inactive` nesse laço, mas a assinatura de RT inclui `epochOf<Inactive>()` (`editor_state_rt.cpp:10`), então toggle de `Inactive` reconstrói ou refaz a BVH. Respeita por via indireta; o teste deve cobrir a latência de um quadro.
NÃO VERIFICADO: nenhum teste, build ou tela. Não medi o passo de matrizes nesta cena.
CONDIÇÕES PARA A IMPLEMENTAÇÃO (não são lacunas do plano): (1) teste de Ctrl+Z e de sombra com `Inactive` ligado e desligado no mesmo quadro; (2) `editor_rt_sync.cpp` só muda se o teste mostrar triângulo fantasma.
COMO REVERTER: sem código alterado nesta sentença.

---

## Registro da implementação

- **30/12, achado ao ler o código (parte A):** a atualização incremental desiste e refaz a cena toda quando visita mais de um quarto dos objetos (mínimo de 8.192, `editor_hier.cpp`, `budget`). Na cena de medição (1.000 personagens de 20 peças, todos andando) são cerca de 20.000 visitas, então a tabela local **nunca seria usada**. Com a chave ligada o limite passa a duas vezes o total de objetos. A medição decide se isso compensa, porque a reconstrução completa usa vários núcleos e a incremental usa um.
- **30/12:** parte A escrita fora do repositório, com 13 verificações. Não compilada nem testada. Entra no próximo lote de build.
