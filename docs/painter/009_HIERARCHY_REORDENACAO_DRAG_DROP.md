PLANO 009 — Reordenacao de Objetos na Hierarchy por Drag-and-Drop (Linha Brilhante)
Base: commit 990c90c | Data: 2026-12-26 | Autor: Painter (Leon)

RESUMO:
1. Hoje a Hierarchy ordena objetos pela ordem fixa de criacao no ECS (`w.eachEntity`) e so aceita soltar um objeto *dentro* de outro (reparenting) ou no fundo da lista (desanexar para a raiz).
2. Vamos adicionar um componente leve de ordem (`HierOrder`) salvo na cena e dividir cada linha visivel em 3 faixas durante o arraste: topo (25% -> linha brilhante acima), meio (50% -> reparentar dentro do alvo) e base (25% -> linha brilhante abaixo), funcionando tanto na raiz quanto dentro de qualquer no pai.

USO:
- Usuario arrasta um objeto na Hierarchy e move o mouse entre dois itens (na raiz ou dentro de um pai) esperando ver uma linha brilhante indicando onde o objeto vai entrar ao soltar.
- Hoje, ao soltar sobre qualquer linha, o objeto vira *filho* dela (`Act::Reparent`); nunca muda a ordem entre irmaos.

O QUE JA ESTA BOM:
- `third_party/SpriteUi/src/Widgets/DragDrop.cpp:59-67`: `FindTarget` varre de tras para frente (ultimo alvo vence), suportando sub-retangulos por linha sem alterar a biblioteca.
- `apps/editor/hierarchy_model.hpp:221`: `CanReparent(child, parent)` ja bloqueia ciclos (proprio objeto e descendentes).
- `apps/editor/components.hpp:708-735`: `saveAllEntities` / `loadAllEntities` ja serializa e restaura todos os componentes do `World` para cena JSON, `Undo`/`Redo` e `Stop Play`.

ACHADOS:
1. Sem campo de ordem — gravidade: impede — `apps/editor/editor_workspace_hierarchy.cpp:118` coleta com `w.eachEntity` (ordem do slot ECS) e `apps/editor/hierarchy_model.hpp:291` (`childrenOf`) preserva a ordem de entrada em `items_`.
2. Alvo unico por linha — gravidade: impede — `apps/editor/hierarchy_panel.cpp:589` registra 1 `DropTarget` por linha (`row + 1`), mapeando toda soltura para `Act::Reparent` (`:582`).
3. Sem feedback de insercao entre irmaos — gravidade: atrapalha — `apps/editor/hierarchy_panel.cpp:874-876` so desenha preenchimento na linha inteira (`colors_.dropOn`), sem linha brilhante acima/abaixo.

PROPOSTA:
Durante o arraste sobre uma linha de altura H (ex: 24 px):
+--------------------------------------------------+
| ============== (linha brilhante 2 px + ponto)    | <- 0%..25%   InsertBefore (mesmo pai)
|   [Icone] Nome do Objeto   (contorno dropOn)     | <- 25%..75%  ReparentInto (vira filho)
| ============== (linha brilhante 2 px + ponto)    | <- 75%..100% InsertAfter (mesmo pai, ou 1o filho se expandido)
+--------------------------------------------------+

PLANO PEQUENO:
1. Persistencia da ordem (`apps/editor/components.hpp` — 738L <= 1.200L):
   - Adicionar `struct HierOrder { int order = 0; };`, serializado em `saveEntity`/`loadEntity` como `"hierOrder"` (ausente em cenas antigas = usa ordem natural do slot ECS `e.index`).
   - Como faz parte do `World`, `saveScene`/`loadScene`, `Undo`/`Redo` e `Stop Play` preservam a ordem automaticamente.
2. Ordenacao na arvore (`apps/editor/hierarchy_model.hpp` — 377L, `apps/editor/editor_workspace_hierarchy.cpp` — 350L):
   - Adicionar `int order = 0;` em `hm::Item` (`hierarchy_model.hpp`); em `buildHierarchySource` (`editor_workspace_hierarchy.cpp:118`), preencher `order` com `HierOrder::order` (ou `static_cast<int>(e.index)` se ausente) e incluir `HierOrder` no `key` do cache.
   - Em `Model::SetItems` (`hierarchy_model.hpp`), ordenar estavelmente as entidades por `order` mantendo `hm::Kind::Element` agrupados sob seu `Canvas` na ordem original.
3. 3 zonas de drop e acao `Reorder` (`apps/editor/hierarchy_panel.hpp` — 645L, `hierarchy_panel.cpp` — 993L):
   - Em `buildTargets()` (`hierarchy_panel.cpp:585`, <= 25L): para cada linha visivel `row` (nao-`Element`), emitir 3 `DropTarget`:
     - `kZoneBase + row * 3 + 0` (25% topo -> `InsertBefore`),
     - `kZoneBase + row * 3 + 1` (50% meio -> `ReparentInto`),
     - `kZoneBase + row * 3 + 2` (25% base -> `InsertAfter`).
   - Em `dropOn()` (`hierarchy_panel.cpp:568`, <= 35L): decodificar zona, checar `CanReparent(child, newParent)` (anti-ciclo) e emitir `Action{Act::Reorder, child, targetId, zone}`.
   - Em `editor_workspace_hierarchy.cpp`: `applyReorder(Editor&, tool::Entity child, tool::Entity target, int zone)` (`<= 55L`) dentro de `undoTick(true/false)` valida `!isLocked(child)` e `!isLocked(newParent)`, ajusta `Parent` se mudou de pai (com `setParent`), e renumera `HierOrder` dos irmaos daquele pai (`0, 10, 20, ...`).
4. Linha brilhante (`apps/editor/hierarchy_panel.cpp:874`, `drawRow` <= 55L):
   - Se `drag_.Phase() == DragPhase::Dragging` e `HoveredTarget()` aponta para `InsertBefore`/`InsertAfter` de `row`, desenhar linha de `2 px` em `colors_.accent` (alinhada a indentacao do nivel destino) + marcador `6 x 6 px` na ponta esquerda. Fora de drag: custo zero.
5. Testes (`apps/editor/tests/test_hierarchy_model.cpp`):
   - Reordenacao na raiz, dentro de pai, `InsertAfter` em no expandido, bloqueio anti-ciclo, `Undo`/`Redo` (snapshot de `HierOrder`) e `saveAllEntities`/`loadAllEntities`.

ACESSIBILIDADE (WCAG 2.2 AA — linha brilhante `accent` sobre `panel`):
- Dark blue: 5,55:1 | Graphite: 5,62:1 | Light: 3,89:1 | Night: 6,39:1 — todos >= 3,0:1 (WCAG 2.2 AA para componentes graficos).
- Nao depende apenas de cor: marcador `6 x 6 px` na ponta + indentacao alinhada ao nivel destino.

CUSTO:
- Estatico: +4 bytes por entidade reordenada (`HierOrder`); +0 alocacoes fora de drag.
- Medicao em runtime: NAO VERIFICADO (build Release em andamento).

PERGUNTAS AO JOAO:
- Nenhuma (especificacao fechada conforme pedido literal).

NAO VERIFICADO:
- Compilacao e execucao de testes/binario (`cmake --build`, `ctest`, `ToolEditor.exe`) por restricao de build em andamento.

ENTREGA:
- Aguardando `SENTENCA: APROVADO` do Juiz-2 e liberacao do Coordenador apos o fim do build/ctest.
