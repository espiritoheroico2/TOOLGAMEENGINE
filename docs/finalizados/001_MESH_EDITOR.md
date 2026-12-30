# Processo 001 — Mesh Editor

Aberto em 23/12/2026. Commit-base `e1eb14b`, com alterações locais em outras áreas.

## 1. Pedido do João

"Ainda tem alguns erros: quando faz algumas alterações no objeto, quebra a malha. Eu pedi recursos bem estabelecidos e fluxo de trabalho decente, parece que não foi entregue corretamente." O plano 05, seção 2.1, já prometia: Loop Cut orientado pela seleção, `Delete` no modo Edge e Link/More/Less em arestas e faces.

## 2. Réu

- `apps/editor/mesh_edit.hpp` (1.738 linhas; não pode crescer, lei 13): operações antigas, sobre triângulos soltos.
- `apps/editor/editor_view_mesh.cpp`: liga botão a operação (`applyMeshRequests`, `meshMutate`).
- `apps/editor/mesh_poly.hpp` (827 linhas): malha de polígonos, com vizinhança. Extrude, inset, dissolve, weld, flip e Tris to Quads já usam este caminho.
- `apps/editor/editor_state.hpp` (4.074 linhas; não pode crescer): sessão, histórico e seleção.

## 3. Causa raiz

Existem **dois modelos de malha**. O cubo tem 24 vértices, porque cada face repete os cantos. As operações antigas trabalham nos índices e não veem que os cantos repetidos são o mesmo ponto; por isso, a face vizinha não acompanha a mudança.

## 4. Provas

Medido com um programa à parte, soldando posições em 0,0001. "Abertas" são arestas sem par. A malha de partida tem 0 abertas e 0 não manifold.

| Operação no cubo | Abertas | Não manifold | UV |
|---|---|---|---|
| Bevel, 1 aresta | **9** | 0 | **perdida** |
| Subdivide, 1 face | **12** | 0 | **perdida** |
| Merge, 2 vértices | **5** | 0 | mantida |
| Fill Holes, sem buraco nenhum | 0 | **24** | **perdida** |
| Mirror aplicado | 0 | **24** | mantida |
| Loop Cut | 0 | 0 | **perdida** |

Esfera e cilindro repetem o quadro: Bevel deixa 4 e 7 abertas; Subdivide, 9 e 9; Fill Holes cria 22 e 66 não manifold.

Lidos no código, **sem reprodução ainda:**

- P1. `meshEditCommit` não limpa `meshSel`. Se a topologia mudou, a seleção antiga aponta para outros elementos e a operação seguinte age no lugar errado. O mesmo vale para `meshStep` no histórico em arquivo.
- P2. `meshMutate` chama `setFaceSlots` com os slots da malha **anterior**. Se a topologia mudou, os materiais trocam de face.
- P3. Loop Cut é um plano fixo no meio do eixo Y (`loopCutByPlane(m, 1, 0.f)`) e ignora a seleção.
- P4. `Delete` no modo Edge usa a seleção de **faces**.
- P5. Link/More/Less só mexem na seleção de vértices, em qualquer modo.
- P6. Bevel usa largura fixa de 0,1. Não há valor a digitar nem arrasto, como já existe em Extrude e Inset.
- P7. `detail::triangulate` pode escolher uma orelha cuja diagonal passa por um ponto alinhado (ordem `c, a, m, b`, com `m` no meio de `a-b`). Sobra um triângulo sem área, que `fromMesh` descarta ao reabrir, e aparece uma fresta.

## 5. Leis em jogo

1 e 7 (pronto de verdade), 13 e 14 (tamanho), 30, 33, 34 (documentação, números mágicos, funções longas), 39 (código morto), 46, 47 e 55 (testes), 59, 114 e 128 (salvar e reabrir), 112, 120, 133 e 136 (falha clara). O Juiz pode acrescentar outras.

## 6. Plano da correção

Um modelo só: toda operação que muda a topologia passa a usar `PolyMesh`. Quem só move ponto ou UV continua onde está.

**Parte A — do Juiz.** Arquivo novo `apps/editor/mesh_poly_ops.hpp`, teste novo `apps/editor/tests/test_mesh_poly_ops.cpp` e a correção P7 em `mesh_poly.hpp`. Namespace `editor::mesh_poly`; só cabeçalho; sem SDL e sem `Editor`.

| Função | Comportamento |
|---|---|
| `bool subdivideFaces(PolyMesh&, const std::vector<uint8_t>& sel, std::vector<uint8_t>* outSel)` | Triângulo vira 4 triângulos. Face de n ≥ 4 lados vira n quads em torno do centro. Um ponto médio por aresta, compartilhado. Vizinha **não selecionada** recebe o ponto na própria borda. UV interpolada por canto. As faces novas ficam selecionadas |
| `std::size_t fillHoles(PolyMesh&)` | Segue as meias-arestas sem par (`halfEdges()`, `twin == -1`) no sentido inverso e cria uma face por laço. Devolve quantos fechou; malha fechada devolve 0 e não muda. Laço ambíguo (vértice com duas saídas) é ignorado |
| `std::size_t mergeVerts(PolyMesh&, const std::vector<uint8_t>& vmask)` | Junta os marcados no centro deles. Remove cantos repetidos em sequência, separa em duas a face que tocar o mesmo vértice em pontos não seguidos e remove as de menos de 3 cantos. Menos de 2 marcados devolve 0 |
| `std::size_t deleteVerts`, `deleteEdges`, `deleteFaces` | Apagam as faces que tocam o vértice, as que têm a aresta (pares de vértices) e as marcadas. Terminam com `compact()` |
| `bool mirror(PolyMesh&, int axis)` | Corta cada face no plano 0 do eixo, fica com o lado positivo, espelha invertendo o sentido e solda no plano. Face contida no plano some. Nada do lado positivo devolve `false` sem alterar a malha |

**Parte B — da coordenação.** `apps/editor/mesh_poly_cut.hpp`: Bevel e Loop Cut pela aresta selecionada.
**Parte C — da coordenação.** Ligar tudo no editor: P1 a P6, operação modal para Bevel e Loop Cut, sessão da malha fora de `editor_state.hpp` e remoção das funções antigas e dos testes que só cobriam elas (lei 39), depois que os novos cobrirem o mesmo comportamento.
**Parte D — novo processo.** Conferência na tela e revisão do fluxo de trabalho.

## 7. Critérios de aceite da Parte A

1. Para cubo, esfera (12×6) e cilindro (12), em cada operação: `isClosedManifold()` verdadeiro depois de subdividir uma face, subdividir todas, juntar os 2 vértices de uma aresta e espelhar nos 3 eixos.
2. Apagar uma face e chamar `fillHoles` volta a fechar. Em malha fechada, `fillHoles` devolve 0 e o `hash()` não muda.
3. **Salvar e reabrir:** depois de cada operação, `toMesh` → `mesh_edit::toObj` (com `faceTris()`) → `fromObj` → `fromMesh` continua fechado. É aqui que P7 aparece.
4. UV: `hasUv` se mantém e nenhum canto novo sai do retângulo de UV da face de origem.
5. O `slot` de material da face de origem passa às faces criadas.
6. Seleção vazia, máscara curta e malha vazia: devolvem falso ou 0, sem alterar nada nem acessar fora do limite.
7. O teste de P7 falha com o `triangulate` atual e passa com o corrigido.
8. `test_mesh_poly.cpp` continua passando e `check_laws.py` sai com 0.

## 8. Permissões e ferramentas

O Juiz pode criar os dois arquivos da Parte A e editar `detail::triangulate` em `mesh_poly.hpp`. Não edita os demais: a coordenação trabalha neles ao mesmo tempo. O registro do teste no CMake também é da coordenação.

## 9. Não verificado

Nada foi conferido na tela. P1 a P6 vêm de leitura. Decimate, Shade Smooth e Shade Flat não abriram a malha no teste, mas a qualidade visual não foi vista. Malhas importadas que já chegam abertas não foram testadas.

## 10. Sentença do Juiz (23/12): REPROVADO

Parte A entregue e provada. P1 a P7 confirmados na leitura do código original. P7 era maior que a acusação: 64.945 de 286.624 polígonos simples aleatórios saíam com triângulo invertido; depois da correção, nenhum (números do Juiz; a coordenação não repetiu essa varredura).

O que reprovou, e a resposta da coordenação:

| Lacuna | Resposta |
|---|---|
| UV e material só provados para Subdivide | Teste novo para Mirror e Merge |
| P1, P2, P4 e P6 sem prova no código novo | `selftest_mesh.hpp` envia os mesmos pedidos do painel: Bevel, Loop Cut, Subdivide, Delete, Fill Holes, Merge, mover, Mirror, desfazer, salvar e reabrir, com material por face |
| Provas da seção 4 sem programa no repositório | O programa media as funções antigas, que foram apagadas. Os testes novos fazem a mesma conta em cada operação nova |
| Testes fora do CMake | `Editor.MeshPoly.ops`, `.cut` e `.select` registrados |
| Lei 13 | `mesh_edit.hpp` foi de 1.738 para 1.010 linhas e saiu da dívida; `editor_state.hpp`, de 4.074 para 3.767 |

Outras respostas: o `setFaceSlots` de Tris to Quads usa a mesma ordem de triângulos da tela, então não troca material. P7 foi observada em dois casos: diagonal cruzada (achado do Juiz) e ponto quase alinhado (esfera com Loop Cut, achado pelo teste da Parte B).

## 11. Achados da coordenação ao fechar

- **Perda de edição (defeito antigo):** se a gravação do OBJ falhasse, o editor apagava a edição da memória. Agora a mantém, mostra o aviso e registra `TOOL-E163`; salvar a cena também acusa a falha.
- **Cinco defeitos que só o autoteste pelo painel mostrou** (os testes puros passavam):
  1. Face de 5 ou mais lados era gravada como triângulos soltos: um cubo subdividido voltava do arquivo com 17 faces, não 9.
  2. Objeto com mais de um material, ainda sem edição, perdia todos os quads.
  3. Logo após uma operação, a seleção ficava com tamanho zero e o clique seguinte, antes do próximo quadro, era ignorado.
  4. O quad era gravado a partir de outro canto; a ordem dos vértices mudava na releitura e a seleção podia se perder no primeiro arrasto.
  5. Com edição pendente no objeto A, a primeira operação no objeto B gravava A e apagava a seleção de B.
- **Erro da coordenação:** `mesh_edit_session.hpp` criou um ciclo de include, pego por `Editor.IncludeCycles` e removido.
- **Custo do arrasto modal:** a topologia da tela custa 6,8 ms por quadro com 9 mil triângulos (18,2 ms na primeira versão), além dos 6,4 ms que já existiam. Com 40 mil, cerca de 26 ms mais 30 ms: arrasto lento em malha densa, ainda aberto.

## 12. Para o [processo 002](../processos/002_MESH_EDITOR_FLUXO.md) (Parte D)

Hide, Unhide e Isolate não existem, embora o plano 05 os prometa. Select None não tem botão nem atalho. Modificadores só agem em Apply, sem prévia. Desfazer Apply Transform não restaura o Transform. O arrasto em malha densa é lento. Falta conferir tudo na tela.

## 13. Resultado do lote (23/12, build Release)

| Verificação | Resultado |
|---|---|
| `ToolEditor.exe --selftest` | 1.207 checagens, 0 falhas |
| `ctest` de CPU | 156 de 156 |
| `ctest` de GPU, um por vez | 18 de 18 |
| Imagens dos passes contra a referência | diferença 0 em Vulkan, D3D12 e OpenGL (3 cenas não suportadas no OpenGL) |
| Bistro, Vulkan, antes e depois | 4,55 a 4,70 ms e 4,47 a 4,54 ms por quadro |
| Bistro, D3D12, antes e depois | 4,01 a 4,05 ms e 4,02 a 4,05 ms por quadro |

Duas medições de 300 quadros por caso; a diferença está dentro da variação. **Não verificado:** o Mesh Editor na tela, com o mouse, e malhas importadas reais.

## 14. Segunda sentença do Juiz (23/12): REPROVADO

Itens 1, 2, 3 e 5 cumpridos. O Juiz retirou a marca `# face N` numa cópia e viu o teste falhar, o que prova que ele pega o defeito. As lacunas foram conferidas no código e **procedem**:

| Lacuna | Resposta |
|---|---|
| `fromMesh` recebia o material (`triSlot`) e não o gravava na face; dois chamadores completavam depois com `setFaceSlots` | `fromMesh` grava `Face::slot`, com e sem grupos, e esses remendos saíram. Teste em `testObjKeepsNgons`, visto falhar antes (2 falhas) |
| Lei 34: `fromMesh` tinha 140 linhas | Dividida em seis funções curtas. Função antiga e nova deram o mesmo resultado em 1.086 comparações (cubo, esfera, cilindro, malha aberta, degenerada e com índice inválido) |
| Lei 30: quatro funções sem comentário | Comentadas |
| Lei 59: sem teste de salvar a cena quando a malha não grava | Teste novo no autoteste (`MeCube9`) |
| Lei 128: sem teste de continuar depois de reabrir | Teste novo no autoteste: operar, desfazer e refazer sobre o arquivo relido |

A conferência com o mouse fica no processo 002, por decisão do Juiz.

**O teste da lei 128 achou um defeito real.** No build seguinte, ele falhou em 2 verificações: depois de salvar a cena, a seleção ficava com tamanho zero, e o primeiro clique num ponto era ignorado. Corrigido em `meshSelNone` (`mesh_edit_session.hpp`): a seleção é esvaziada já no tamanho da malha. O mesmo teste confere.

## 15. Terceira sentença do Juiz (23/12): REPROVADO

Itens 1 a 6 cumpridos no código. Dois pontos abertos:

| Ponto | Conferência e resposta |
|---|---|
| `meshTrisToQuads` lia a malha sem material e o gravava depois com `setFaceSlots`, fora do `fromMesh` | **Procede.** A resposta da seção 14, de que esses remendos tinham saído, estava incompleta: faltou este. Agora o material vai direto para `fromMesh`. Dois testes novos conferem o material com a malha em memória e relida do arquivo. Não havia erro visível, só a regra em dois lugares, por isso esses testes não falhavam antes. O segundo teste falhou na primeira versão por um erro do próprio teste: um OBJ só de triângulos reabre com os quads planos já juntos, então contar faces não servia. Passou a comparar com os triângulos da malha |
| O autoteste que ele leu tinha 2 falhas | Era a primeira rodada do lote (`self.log`), com falhas do GI, fora deste processo. A rodada final deu 1.223 verificações e 0 falhas, com 156 de 156 na CPU e 18 de 18 na GPU |
| Faltava a prova de que o teste de `meshSelNone` falha sem a correção | O registro original foi sobrescrito. Refeito em 23/12: com o defeito recolocado, os dois testes de "salvar e reabrir" falham; com a correção, passam. **Atenção:** o commit `a0d1326` foi feito durante essa prova e levou o defeito; a correção entrou no commit `8fe18fb` (24/12) |

**Ainda sem prova do Juiz:** a igualdade entre o `fromMesh` antigo e o dividido (as 1.086 comparações são de quem coordena).

## 16. Quarta sentença do Juiz (23/12): REPROVADO por um ponto

Autoteste, `ctest`, prova de `meshSelNone` e código do `meshTrisToQuads`: aprovados.

| Ponto | Conferência e resposta |
|---|---|
| O teste "tris to quads" da malha salva passaria mesmo se a operação não fizesse nada | **Procede.** Ao mudar a contagem, quem coordena abriu essa brecha. O teste agora apaga a mensagem da barra e exige que a operação diga que juntou triângulos. A correção proposta pelo Juiz (exigir menos faces que antes) não serve: relida, a malha já mostra os quads, e o número de faces não diminui |
| O commit `a0d1326` já teria a correção | **Não procede.** Ele tem a função `meshSelNone`, mas `meshPolyFlush` não a chama (linha 192) |

**Prova, numa cópia fora do repositório, com a operação desligada:** na primeira tentativa o caso da malha salva **ainda passou**. O teste procurava "joined", palavra que também aparece na mensagem de falha. Agora exige a frase de sucesso, e os dois casos falham com a operação desligada.

## 17. Quinta sentença do Juiz (23/12): APROVADO

O teste da malha salva foi aceito com a prova de falha, e o Juiz retirou o que disse sobre o commit `a0d1326`. **Limite da sentença:** ele leu código e registros; não rodou nada, e o Mesh Editor não foi olhado na tela. Isso fica para o [processo 002](../processos/002_MESH_EDITOR_FLUXO.md).
