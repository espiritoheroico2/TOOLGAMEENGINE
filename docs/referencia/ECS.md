# ECS do ToolEngine

Arquivo principal: `engine/ecs/include/tool/ecs/world.hpp` (namespace `tool`). Handles: `engine/core/include/tool/core/handle.hpp`.
Usado pelo editor (`apps/editor`) e pela cena (`engine/scene`). Conferido no código em 22/12/2026; as seções 3 e 4, em 25/12. A interface foi escrita para poder trocar o backend por Flecs sem mudar o resto do código.

## 1. Conceitos

| Conceito | O que é | Onde |
|---|---|---|
| **Entity** | Um `Handle` = `{index, generation}`. O índice é reutilizado; a geração muda a cada reuso, então um handle antigo vira "obsoleto" (`alive()` retorna falso). | `tool::Entity` |
| **Component** | Um struct simples (POD) guardado por tipo. Cada tipo tem um "storage" próprio. | `components.hpp` do editor, `tool::Light` etc. |
| **Storage** | Conjunto esparso: `sparse[índice] → posição`, `data[]` denso com os componentes. Adicionar/remover é O(1) (remoção troca com o último). | `World::Storage<T>` |
| **Tag** | Marcador de até **128** tags por mundo (`TagId`), guardado como máscara de bits por entidade. | `tool/core/tags.hpp` |
| **Dormant** | Entidade "dormente": existe, mas some das iterações. Usada pelo `DeleteAndReuse` dos scripts. | `setDormant` |

Não há **arquétipos** (chunks de entidades com o mesmo conjunto de componentes). Cada tipo de componente é um array independente.

## 2. API

```cpp
#include "tool/ecs/world.hpp"
tool::World w;

tool::Entity e = w.create();            // nova entidade
w.add<Transform>(e, Transform{...});   // adiciona (ou substitui) um componente; devolve referência
bool ok = w.has<Transform>(e);
Transform* t = w.get<Transform>(e);     // nullptr se não tiver ou se a entidade estiver morta
w.remove<Transform>(e);
w.destroy(e);                           // apaga a entidade e TODOS os componentes/tags dela

w.addTag(e, tagId); w.hasTag(e, tagId); w.removeTag(e, tagId);
w.tagMask(e);                           // máscara completa

// Iteração (por componentes): visita entidades que têm TODOS os tipos listados
w.each<MeshRenderer, Transform>([&](tool::Entity e, MeshRenderer& m, Transform& t) { ... });

// Iteração por tags
w.eachTagged(mask, [&](tool::Entity e) { ... });

// Todas as entidades vivas e visíveis (painel Hierarquia)
w.eachEntity([&](tool::Entity e) { ... });
```

Regras práticas:
- `add` com o mesmo tipo **substitui** o valor. Guarde o ponteiro de `get`/`add` só até a próxima mudança do storage (o `std::vector` pode realocar).
- `eachRead`, `forEachDense`, `parallelEach` e `parallelEachDense` **não** copiam a lista: não crie nem apague dentro deles. E, mesmo no `each`, acrescentar um componente do mesmo tipo invalida a referência em uso. A correção é a etapa 3 do [plano 22](../planos/22_PLANO_ECS.md), ainda não feita.
- `each` **copia** a lista de índices antes de percorrer (num buffer reaproveitado), então a função pode criar ou apagar entidades sem quebrar o laço.
- Acesso mutável (`get` não const, `each`, `add`, `remove`) sobe a versão do componente. Quem só lê deve usar `eachRead` ou o `get` const. `epochOf<T>()` diz em O(1) se algum `T` pode ter mudado; para mudanças por entidade há o `ChangeTracker`.
- Ao destruir um objeto no editor, use `Editor::destroy` (apaga filhos e o script). `world.destroy` é a operação de baixo nível.

## 3. Como o editor usa o ECS

- Cada **ToolObject** é uma entidade. Componentes: `Name`, `Transform`, `MeshRenderer`, `LightComp`, `CameraComp`, `AudioSource`, `PhysicsComp`, `ToolsComp`, `ScriptComp` (caminho do script), `CanvasComp` (UI de jogo, com camera e elementos), `ParticleFxComp`, `Parent`, `Inactive` (objeto desativado). Há também, entre outros, `SpriteRenderer`, `AnimatorComp`, `RigComp`, `SolidBodyComp`, `RigidBody2DComp`, `CanvasComp` e `RenderLayerComp`; a lista completa está em `apps/editor/components.hpp`.
- `Parent{e}` faz a hierarquia. O `Transform` de um filho é **local**; o mundo é pai × local.
- A lista única dos componentes de cena é `kSceneComponents`, em `apps/editor/scene_components.hpp`. Duplicar um objeto e a assinatura do Inspector usam essa lista. O arquivo de cena é escrito por `scene_io_render.hpp`, `scene_io_physics.hpp` e `scene_io_misc.hpp`.
- Uma cena tem no máximo 100 mil objetos (`scene_limits.hpp`). Acima disso, abrir e salvar são recusados com `TOOL-E016`, e a cena aberta não se perde.
- Na cena (`.scene.json`) só entram componentes que o `saveEntity` conhece. Componentes de **execução** (como `SpawnerComp` do teste de ECS) não são salvos.
- No Play, a física (Newtoon) tem arrays próprios (`play.ents`, `play.tf`, `play.rb`, `play.col`) e um mapa `indexOf[entidade] → corpo`. Corpos criados no Play entram com `Editor::pushRuntimeBody`.
- O Play é protegido por **snapshot**: ao parar, a cena volta ao estado de antes (inclusive objetos criados durante o Play).

## 4. Como adicionar um sistema novo

1. Crie o componente (struct simples, sem ponteiros para o mundo).
2. Se ele faz parte da cena, declare-o em `kSceneComponents` (`scene_components.hpp`) e escreva o salvar e o abrir no `scene_io_*.hpp` do assunto.
3. Escreva o sistema como função que chama `w.each<...>` uma vez por quadro, dentro do `tick` do editor (ordem: Narrative → scripts → spawners → física → render).
4. Se o sistema cria entidades no meio do laço, junte os handles numa lista e aplique depois (como a fila de comandos dos scripts).

## 5. Desempenho: o que é verdade hoje

Medições deste documento são **estimativas de código**, não benchmarks. Os números reais saem do comando `test ECS: N` (Console) e do Profiler.

- **Bom:** cada tipo fica contíguo em memória (`data[]`). Um sistema que usa **um** componente percorre um array denso.
- **Custa:** `each<A, B>` percorre o storage **menor** e, para cada entidade, faz busca esparsa nos outros. Com muitos componentes, isso espalha os acessos pela memória.
- **Custa:** `each` copia o vetor de índices a cada chamada. O buffer é reaproveitado, mas a cópia continua.
- **Custa:** `eachTagged` percorre **todos** os índices até o maior já usado.

## 6. ToolObject e componentes

`ToolObject` e um handle de acesso a uma entidade ECS. Ele nao substitui nem duplica a entidade:
ele guarda `Scene*` e `Entity` com geracao. `Scene::object(entity)` cria uma view temporaria para codigo
que ja possui uma entidade do editor.

API de componentes:

- `object.get<T>()` / `object.component<T>()` / `object.module<T>()`: leitura do componente.
- `object.has<T>()`: presença do componente.
- `object.add<T>(args...)` / `tryAdd<T>(args...)`: adiciona ou substitui o componente.
- `object.remove<T>()`: remove o componente.

Os componentes continuam armazenados no ECS, nao sao copiados para o objeto. Ponteiros podem ficar
invalidos quando o storage ou a entidade muda; leia o componente quando usar, nao o guarde entre
frames. A validacao do handle impede acesso apos destruir ou reciclar o objeto.

O Blueprint define quais componentes existem antes do spawn e quais voltarao apos reciclagem.
Componentes extras adicionados depois podem ser removidos pelo reset de reciclagem. Para reutilizar
objetos com um modulo permanente, adicione esse tipo ao `Blueprint` usado pelo spawn.

No C++ a forma direta para um modulo conhecido e criar metodos tipados no wrapper da engine/editor,
por exemplo `object.transform()` ou `object.physics()`. Essas conveniencias podem ser ligadas diretamente
ao componente ECS e nao devem chamar `World::get` em outros sistemas. Modulos arbitrarios continuam
usando `component<T>()`, sem fila de "GetComponent" pelo nome.

## 7. Muitos objetos iguais

Cada objeto continua sendo uma entidade, com estado próprio (posição, corpo físico, script, pai). O ganho para objetos repetidos vem de:

1. **Instancing.** Objetos com a mesma malha e material são desenhados em lote (`engine/render/include/tool/render/instance_batch.hpp`), e o Entity Manager faz culling e LOD na GPU (`entity_manager.hpp`).
2. **Scripts.** São C++ nativo (`.tool.cpp`), compilados em DLL. O QuickJS foi removido.
3. **Arquétipos/chunks.** Ainda não existem no `World`.

## 8. Teste de eficiência

No Console (máximo de 1.000.000 de esferas):
- `test ecsf: N`: esferas com física Newtoon (colisor de esfera).
- `test ecs: N`: esferas sem física, oscilando em torno do ponto onde nascem.

O comando cria o objeto `ECScall` com as esferas como filhas, nascendo aos poucos durante o Play. Stop remove tudo (snapshot). O código está em `apps/editor/ecs_test.hpp`.

Para comparar: rode com N = 10 000, 50 000 e 100 000 e anote o FPS médio e o tempo da zona **Physics** e **Scene render** no Profiler.
