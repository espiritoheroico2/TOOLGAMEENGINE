# 40 - Entity Manager: dono da cena renderizável, rumo a 1 milhão de objetos (2026-11-28)

## Ponto de partida (medido)

Benchmark `--ecs 20000 --bench-render 1280x720` (Vulkan, Release, RX 6500 XT): **36 ms por quadro**.

| Parte | Tempo |
|---|---:|
| Física (`Physics simulation`) | 23 ms (solver 10,4; prepare 4,5) |
| Render na CPU (`GPU render/submit`) | 9 ms |
| Lista de desenho (`Render > culling + draw list`) | 4,6 ms |
| GPU: sombra | 1,9 ms |
| GPU: hiz + occ_depth | ~1 ms |
| GPU: ssao, opaque, skybox | ~0,6 ms cada |
| GPU: total | ~5 ms |

Contagem no último quadro:

- 2.164 draws para 1.305 objetos visíveis;
- a sombra desenha cada objeto em 3 cascatas.

O que mais pesa:

1. **CPU: a cena é refeita a cada quadro.** Cada objeto gera um `Draw` (~250 B), é ordenado, empacotado (160 B) e enviado de novo, mesmo parado.
2. **A sombra** repete o trabalho por cascata.
3. **A física** domina o teste ECS. É outro plano (12/27), mas o Entity Manager deve aceitar só as transformações que mudaram (corpos acordados).

O que já existe e será aproveitado:

- a cena persistente `--gpu-motion` (`setPersistentScene`, `motion_cull.hlsl`): instâncias gravadas uma vez, culling e desenho indireto;
- culling de frustum e oclusão HiZ na GPU (planos 32 e 34);
- cache de matrizes mundiais com versão por objeto;
- `mesh_simplify.hpp` (quádricas), que gera os LODs.

## Arquitetura

O Entity Manager deixa de ser só uma tag com script e passa a ser o **dono de tudo o que tem malha na cena**.

### Módulo da engine: `tool::scene::EntityManager`

Fica no módulo de cena, sem depender do editor. É orientado a dados:

- **Proxies de render**, em SoA denso com handles estáveis (slot map, remoção por swap):
  - mundo (3x4);
  - esfera envolvente no mundo;
  - `meshId`, `materialId`, `groupId`;
  - flags: sombra, estático, visível, selecionado.
- **Registro de malhas com cadeia de LOD:** LOD0 (original), LOD1 (~50%) e LOD2 (~20%), gerados uma vez por `mesh_simplify` e guardados juntos num buffer de vértices e índices por malha (faixas de índice por LOD).
- **Grupos de render:** um grupo por (malha, material/textura). Cada grupo tem um draw indireto por LOD.
- **Mudanças:**
  - quem altera um objeto marca o proxy como sujo;
  - por quadro, só os sujos sobem num pacote compacto (índice + matriz), espalhado na GPU por um compute de scatter;
  - objeto parado custa zero por quadro.
- **Estatísticas:** objetos, grupos, visíveis, distribuição de LOD, bytes enviados e tempo por etapa.

### Na GPU, por quadro (Vulkan e D3D12)

1. **Scatter** das mudanças no buffer persistente de instâncias.
2. **Culling da vista principal**, num compute:
   - frustum;
   - oclusão HiZ (profundidade do quadro anterior, já existente);
   - descarte de objetos menores que N pixels;
   - **escolha do LOD pelo raio projetado.**
   - Saída: índices visíveis compactados por (grupo, LOD) e argumentos indiretos.
3. **Sombras**, culling por cascata:
   - frustum da cascata;
   - LOD mais grosso;
   - descarte de objetos menores que um texel da cascata.
   - Desenho indireto por (grupo, LOD, cascata).
   - Cascatas distantes atualizam a cada 2 ou 4 quadros, e nenhuma é refeita sem objetos sujos dentro dela (cache de sombra estática).
4. **Desenho:** um `drawIndexedIndirect` por (grupo, LOD) no prepasso, no opaco e na sombra.

No OpenGL, que não tem GLSL para os computes, fica o caminho atual de CPU.

### No editor

- O objeto **Entity Manager** da cena (`EntityManagerTag`) guarda as configurações e mostra as estatísticas no Inspector:
  - distâncias e bias de LOD;
  - pixels mínimos;
  - ritmo das cascatas.
- Os objetos com `MeshRenderer` são registrados nele. O editor sincroniza pela versão do Transform e do MeshRenderer: só o que mudou vira sujo.
- O destaque de seleção e os gizmos continuam no caminho atual, só para os objetos selecionados.

## Fases

| Fase | Escopo | Validação |
|---|---|---|
| EM1 (feita) | Módulo `EntityManager`: SoA, handles, grupos, registro de malha com LODs, sujos; testes unitários | ctest sem GPU |
| EM2 (feita, com limites abaixo) | Caminho de GPU: buffers persistentes, scatter, culling + LOD em compute, indireto no opaco e no prepasso; integração no `renderView`; absorve o `--gpu-motion` | `--instances 100000/1000000` parado e `--ecs 20000`; imagem contra o caminho atual |
| EM3 | Sombras pelo Entity Manager: culling por cascata, LOD de sombra, ritmo por cascata, cache estático | tempo de `gpu shadow`; imagem |
| EM4 | Inspector do Entity Manager (estatísticas e ajustes) e API no script | uso no editor |
| EM5 | Impostores/HLOD para grupos distantes; física enviando só os corpos acordados | 1 milhão parado a 60 fps (meta) |

## Execução de EM1 e EM2 (2026-11-28)

### Onde fica e por quê

`tool::render::EntityManager` fica em `engine/render/include/tool/render/entity_manager.hpp`, e não em `engine/scene`. O módulo `scene` só depende de `ecs` e `events`; o Entity Manager precisa de `Mesh`, `mesh_simplify` e `InstanceGPU`, que moram em `tool/render`. Pôr no `scene` inverteria a dependência. O módulo não conhece o editor nem a GPU.

| Arquivo | Papel |
|---|---|
| `engine/render/include/tool/render/entity_manager.hpp` | EM1: proxies em SoA, handles estáveis, registro de malhas com LOD, grupos, sujos, estatísticas |
| `engine/render/include/tool/render/gpu_scene.hpp` | EM2: cópia persistente na GPU (instâncias, grupos, índices visíveis, args indiretos) e os computes de scatter, reset e culling |
| `assets/shaders/hlsl/entity_cull.hlsl` | `EmScatterFullCS`, `EmScatterXformCS`, `EmResetCS`, `EmCullCS` |
| `assets/shaders/hlsl/pbr.hlsl`, `prepass.hlsl` | entrada nova `VSMainEm`: a instância vem de `Instances[VisIdx[first + SV_InstanceID]]`; o pixel shader é o mesmo. `VSMain` não mudou, então o GLSL do OpenGL segue valendo |
| `engine/render/include/tool/render/gpu_renderer.hpp` | `setEntityManager`, passo 1d (scatter + culling antes do prepasso), draws indiretos no prepasso e no opaco, `drawShadowOnly` |
| `apps/editor/em_sync.hpp` | ponte do editor: registra, atualiza e remove proxies por versão |
| `tests/test_entity_manager.cpp` | 9 testes de EM1 (sem GPU); mais 11 checagens no autoteste do editor |

### EM1: o módulo

- **Proxies em SoA denso:** mundo 3x4 (48 B), parâmetros de material por instância (96 B), malha, material, grupo, flags e dono. Handle = (slot, geração); a remoção troca com o último, e o proxy que mudou de índice fica sujo.
- **Esfera no mundo:** calculada sob demanda (`sphereAt`), com a mesma conta do culling da GPU. Não é coluna guardada: custava ~100 ns por objeto movido.
- **Malhas com LOD:** LOD0, LOD1 (~50%) e LOD2 (~20%) por `SimplifyMesh`, uma vez por malha, numa malha combinada (faixa de índices + `baseVertex` por nível). Menos de 48 triângulos, mais de 150 mil ou malha que não simplifica (cubo): um nível só.
- **Grupos:** um por (malha, material); material = textura de albedo, normal map e dupla face. Cor e rugosidade são por instância.
- **Sujos:** `setWorld` marca só a matriz; o resto marca o proxy inteiro; sem mudança de bits, nada. Mais da metade suja (e mais de 4096): `rebuild`.

### EM2: o que roda onde

| Etapa | Onde |
|---|---|
| Chave de versões (Transform, Parent, MeshRenderer, Inactive, estrutura, seleção, assets) | CPU, todo quadro, O(1) com a cena parada |
| Comparar matriz de mundo e hash do MeshRenderer | CPU, uma passada, só quando uma versão mudou |
| Registrar, atualizar, remover proxies | CPU, só quem mudou |
| Subir sujos | CPU monta pacotes (176 B inteiro, 80 B matriz), GPU espalha; acima de 131 mil sujos regrava tudo em fatias |
| Zerar args, frustum, tamanho mínimo, LOD pelo raio projetado | GPU (`EmResetCS`, `EmCullCS`), todo quadro |
| Prepasso (SSAO) e opaco | GPU, `drawIndexedIndirect` por (grupo, LOD) |
| Sombras, emissão, translúcidos, destaque da seleção | CPU, como antes |

- **LOD:** raio projetado em pixels; abaixo de 24 usa o LOD1, abaixo de 8 o LOD2, abaixo de 0,5 o objeto some. Ajustes no objeto Entity Manager (Inspector, seção "Entity Manager (GPU scene)"; salvos em `entityManagerCfg`).
- **Liga/desliga:** Vulkan e D3D12. Opção "GPU-driven rendering" (padrão ligada) e `TOOL_EM=0`. OpenGL, modo CPU, `--gpu-motion` e a vista Scene com isolamento ficam na lista da CPU.
- **Fica na lista da CPU:** translúcidos, emissivos, o objeto selecionado, nós de modelo (`shape 3` com `node >= 0`), malha que não carregou, matriz não afim. Quem projeta sombra entra só na lista de sombra da CPU (`drawShadowOnly`).
- **`--gpu-motion`:** continua como estava; com a flag o Entity Manager fica desligado. O movimento por seno na GPU não foi absorvido (EM5).
- **Custo por draw:** cada (grupo, LOD) custa 1 gravação de `BatchCB` e 1 draw indireto na CPU; milhares de grupos custam milissegundos.

### Medidas (RX 6500 XT, Release, 1280x720, câmera fixa, 300 quadros, 60 de aquecimento)

| Cena | API | Entity Manager desligado (`TOOL_EM=0`) | Entity Manager ligado |
|---|---|---:|---:|
| 100 mil, parada | Vulkan | 24,0 ms/quadro (lista de desenho 16,9 ms, 28.888 draws) | **1,76 ms** (lista de desenho 0 ms, 2 draws indiretos; GPU: culling 0,13, opaco 0,44) |
| 100 mil, parada | D3D12 | 24,6 ms | **2,61 ms** |
| 1 milhão, parada | Vulkan | 1035 ms (1 fps) | **5,16 ms (194 fps)**; GPU: culling 1,34, opaco 1,47; 128 mil visíveis |
| 1 milhão, parada | D3D12 | 284 ms | **5,80 ms (172 fps)** |
| `--ecs 20000`, física | Vulkan | 32,3 ms | 34,2 ms (empate no ruído) |
| `--ecs 20000`, física | D3D12 | 35,4 ms | 32,6 ms (empate no ruído) |

No `--ecs 20000` a física (~22 ms) e a sombra na CPU (EM3) dominam. Parados, o upload por quadro é 0 byte e a lista de desenho da CPU custa 0. Os 28.805 visíveis de 100 mil batem com os ~28.888 do caminho antigo (a diferença são objetos abaixo de 0,5 px).

Imagem (Vulkan, janela inteira, comparando a vista Scene sem a área do fogo, que anima): 2 instâncias, 0 pixel de diferença contra o caminho antigo; 1000 instâncias, 0 pixel (duas execuções do mesmo modo diferem 0 a 3 níveis). D3D12 com 1000 instâncias: 0 pixel. OpenGL (não usa o Entity Manager) segue renderizando. Só cubos foram comparados (sem LOD).

Testes: ctest 91/91, autoteste do editor 363/0, `_CrtDbgReport` 0 no executável Release.

### Limites conhecidos

- **Sombras na CPU:** quem projeta sombra continua passando pela lista da CPU a cada quadro. Muitos objetos com sombra não chegam a "CPU zero por objeto" (EM3).
- **Oclusão HiZ:** não vale para objetos do Entity Manager (só frustum, tamanho e LOD); com o EM na vista, a oclusão da CPU também fica desligada. Falta um vertex shader de oclusor com a mesma indireção e um segundo compute que recompacta `VisIdx`. (feito; verificado no codigo em 2026-12-06: engine/render/include/tool/render/gpu_renderer.hpp:3837 `EmOcclusionCullCS`, :3960)
- **Sincronização na CPU:** parado, zero. Com 20 mil esferas se movendo todo quadro: ~0,7 ms de passada + ~0,25 ms de aplicação. Registrar 1 milhão na primeira vez: ~0,7 s (serial). Editar um `MeshRenderer` numa cena de 1 milhão custa uma passada de hash no quadro da edição.
- **Memória:** ~190 B por proxy na CPU, 40 B por entidade na tabela do editor; na GPU 160 + 8 + 12 B por proxy (1 milhão: ~190 MB).
- **Esfera:** o LOD do EM substitui o `sphereFar`; `simplifyFar` não age em objetos do EM.
- **GLSL:** `build_glsl.py --check` acusa todos os arquivos (até os que não toquei) com a toolchain disponível, então não serve de prova; como `VSMain` não mudou, o GLSL commitado continua valendo.

### O que falta

- **EM3:** sombras pelo Entity Manager e HiZ para os objetos dele.
- **EM4:** estatísticas por quadro no Inspector (hoje há os ajustes e um resumo) e API no script.
- **EM5:** impostores/HLOD; física enviando só os corpos acordados.

## Mudanças por entidade: custo proporcional ao que mudou (2026-11-28)

### Problema medido

`--instances 50000`, D3D12, Release, UI desenhada: **25,5 ms por quadro**; "Scene preparation" 16,5 ms. A versão por tipo (`World::epochOf<Transform>()`) sobe todo quadro (câmera, partículas, Inspector fazendo `get` mutável de poucos objetos), então:

- a sincronização do EM (`em_sync.hpp`) caía na varredura completa (hash de `MeshRenderer` e comparação de matriz em N objetos): 16 ms com 50 mil, ~300 ms com 1 milhão;
- o cache de matrizes do editor (`beginWorldMatFrame`) reconstruía tudo todo quadro.

### Desenho

1. **Rastreio por entidade no ECS** (`engine/ecs/include/tool/ecs/world.hpp`, `detail::ChangeTracker`, um por componente mais um para eventos de entidade):
   - `modAt[i]`: carimbo da última escrita na entidade `i`; log de índices sem repetição, em **duas janelas** (atual e anterior). Girar a janela é O(1); o consumidor com cursor velho demais, ou depois de escrita em massa, recebe "não enumerável" e varre tudo como antes.
   - API: `changeMark()` (carimbo; chamar ANTES de olhar), `changedSince<T>(since, fn(index))` e `entitiesChangedSince(since, fn(index))` (criar, destruir, dormência, renew, resetTo), `changeEpoch()`. Cada consumidor guarda o próprio cursor, então vários convivem.
   - Conta como mudança: `get`/`getByIndex` não-const, `add`, `remove`, `destroy`. `each`/`parallelEach` sobre até 2048 entidades marcam só as visitadas (ex.: `each<Camera, Transform>` não marca a cena); acima disso, e `forEachDense`/`parallelEachDense`, valem como escrita em massa. `eachRead`, `denseView` e `get` const não contam. `epochOf` e `structuralEpoch` não mudaram.
   - Custo: uma escrita de 8 B por acesso mutável (só se o carimbo mudou) e um push no log na primeira mudança da entidade na janela (spinlock curto, seguro com várias threads). Memória: 12 B por índice de entidade e por componente.
   - A janela gira a cada 8 marcas (~4 quadros com 2 consumidores) ou com 4096 entidades distintas; por isso mais de ~8 mil entidades distintas mudando entre duas leituras viram "varrer tudo" (o caso da física com tudo se movendo).
2. **Cache de matrizes incremental** (`editor_hier.hpp`): o cache persiste entre quadros. Com o cursor, recalcula só as entidades com Transform/Parent/estado mudado e os **descendentes** delas, achados por um índice de filhos (lista encadeada por `e.index`, mantida pelas mudanças de `Parent`). Se a matriz recalculada é bit a bit igual, não desce. Mesma regra de produto da reconstrução completa (resultado idêntico). Desiste e reconstrói tudo (como antes, em paralelo) se: escrita em massa, cursor velho, mais de `max(2048, N/8)` mudadas, ou orçamento de trabalho estourado (ciclos). Entidade dormente/sem Transform sempre propaga aos filhos (eles calculam pela cadeia e dependem do Transform dela).
3. **Sincronização do EM incremental** (`em_sync.hpp`): candidatos = `MeshRenderer` mudados + `Inactive` + eventos de entidade (rastreio do World) + matrizes que mudaram no cache (`wmDirty_`, consumida aqui; já inclui descendentes). Cada candidato passa pela mesma classificação da passada completa (`classify`): hash do `MeshRenderer`, seleção, inativo, matriz. Quem não existe mais é removido. Passada completa (como antes) só na primeira vez, com assets novos, matrizes reconstruídas por inteiro, escrita em massa ou mais de `max(65536, N/4)` candidatos. Bônus: virar inativo agora reclassifica o proxy.
4. **Outros O(N)**: com cena parada ou quase, "Scene preparation" caiu para ~0,02 ms (assinatura de sombra já era por versão; a lista de sombra só é refeita quando alguém entra ou sai). `buildCulled` (overlay) usava `each<MeshRenderer>` mutável e passou a `eachRead`.
5. **Chave de desligamento**: `TOOL_INC=0` volta ao cache e à sincronização completos (comparação A/B).

### Medidas

Release, RX 6500 XT, 1280x720, 200 quadros (50 de aquecimento); "antes" = `TOOL_INC=0` (equivale ao comportamento anterior: cache e sincronização completos a cada quadro):

| Cena | Antes | Depois |
|---|---:|---:|
| `--instances 50000`, D3D12, UI desenhada | 25,5 a 25,9 ms (preparação 16,6 a 17,0) | **6,1 a 8,9 ms** (preparação 0,02 a 0,06) |
| `--instances 50000`, Vulkan, UI desenhada | 25,6 ms (preparação 16,8) | **7,0 a 7,8 ms** (preparação 0,03) |
| `--instances 100000`, D3D12, UI desenhada | 19,2 ms (preparação 7,5) | **11,6 ms** (preparação 0,07) |
| `--instances 1000000`, Vulkan, só render | 5,20 ms | 5,20 a 5,42 ms (sem regressão) |
| `--ecs 20000`, Vulkan, física | 32,4 a 33,3 ms (sem rastreio, experimento) | 34 a 36 ms (dentro do ruído; sem a saturação eram 72 a 88 ms) |

- Sincronização do EM com 50 mil parados: 16,5 ms por quadro caiu para ~0 (250 sincronizações incrementais, 2 candidatos por quadro: os objetos que a câmera/Inspector tocam).
- Imagem (`--frames 60`, `TOOL_UI_GPU=1`): 0 pixel acima de 8 níveis entre `TOOL_INC=0` e o modo incremental.
- Testes: ctest 91/91 (os 5 testes novos de `test_ecs.cpp` entram no executável `tool_tests`: 258 casos, 0 falhas); autoteste do editor 375/0 (363 anteriores + 12: operações aleatórias de mover/reparentar/dormência/inativo/destruir em 3 sementes comparando o cache incremental e os proxies do EM com o cálculo completo).
- 1 milhão com a UI desenhada não foi medido: a partida do editor com UI e 200 mil ou mais instâncias leva minutos (custo de partida, igual com `TOOL_INC=0`, fora deste trabalho). Com 1 milhão e só render a sincronização é uma passada completa de ~1 s na primeira vez e depois ~0.

Saturação do rastreio: quando mais de 4096 entidades distintas de um componente mudam entre dois carimbos (física movendo tudo), o rastreio para de registrar até o próximo `changeMark` e vale como escrita em massa. Sem isso cada escrita de 20 mil corpos pagava o log e o spinlock e o solver ficava ~2x mais lento.

### Limites

- Escrita por ponteiro mutável guardado e gravada depois do carimbo não é vista (mesma regra das versões; o verificador por valor segue valendo).
- Física movendo milhares de corpos por quadro cai na reconstrução/varredura completa: o custo é o de antes mais as marcas por entidade.
- Memória extra: 12 B por entidade por componente (Transform, MeshRenderer: ~24 MB em 1 milhão) e 16 B por entidade no índice de filhos.
- A lista da CPU para sombras (`emShadowList_`) ainda é percorrida inteira todo quadro com sombras ligadas (EM3).
