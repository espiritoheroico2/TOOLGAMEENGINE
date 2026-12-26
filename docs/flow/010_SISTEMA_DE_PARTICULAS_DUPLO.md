# PLANO 010 — Dois Sistemas de Partículas (`engine/particles` vs `engine/particles_ecs`)

## RESUMO
A engine tem dois motores de partículas que vivem lado a lado atrás do mesmo componente (`ParticleFxComp`): o **clássico (`tool::particles`)**, rico em efeitos artísticos (fogueira com fumaça secundária, faíscas que quicam no chão, poeira seguindo rota), e o **ECS (`tool::particles_ecs`)**, feito para volume massivo (dezenas de milhares de partículas em arrays SoA e Compute Shader na GPU).
Hoje o usuário escolhe entre os dois por uma caixa técnica (`ECS Pool (SoA / GPU Compute)`) sem aviso de que ligar essa caixa **desliga silenciosamente** vários módulos, formas de emissão, sub-emissores e resíduos.

---

## Explicação Didática (Cenário de Jogo)
Imagine que você está criando uma cena de masmorra com quatro efeitos:
1. **Uma fogueira** que solta chamas e, quando as brasas sobem, geram **fumaça** (sub-emissor) e **cinzas no chão** (resíduos).
2. **Faíscas de uma forja** que batem no piso e **quicam** (`Floor` + `bounce`).
3. **Poeira de magia** que gira em torno de um portal (`Swirl` / `Route` / `CurlTurbulence`).
4. **Uma tempestade de areia ou enxame de 50.000 cinzas** cobrindo o mapa inteiro.

Na engine hoje, existem **dois motores** para tocar esses efeitos:

- **Motor 1 — `engine/particles` (`tool::particles`, o "Artista"):**
  É o sistema padrão (`useEcs = false`). Cada emissor tem seu próprio `ParticleSystem` na CPU. Ele entende **todos** os 11 módulos criativos do Inspector: fogueira com sub-emissor de fumaça, faíscas quicando no chão, poeira seguindo caminho (`Route`), redemoinho (`Swirl`), turbulência curl (`CurlTurbulence`), empuxo com resfriamento (`Buoyancy`), `ColorOverLife` com 4 paradas, `AlphaOverLife` com atraso (`delay`), e até recoloração por **Shader Graph** (`ParticleFxComp::useShaderGraph`).
  *Limite:* se você tentar colocar 50.000 partículas em vários emissores, a CPU começa a suar.

- **Motor 2 — `engine/particles_ecs` (`tool::particles_ecs`, o "Motor Pesado / Enxame"):**
  É ligado quando você marca `ECS Pool (SoA / GPU Compute)` (`useEcs = true`). Ele guarda todas as partículas em um grande pool contínuo (`ParticleWorld`, orçamento global de 4.000.000 de partículas em `editor_state.hpp:1029`) organizado em colunas separadas na memória (SoA: `px[]`, `py[]`, `pz[]`, ótimo para cache da CPU e Compute Shader via `GpuBackend`). Também suporta instâncias 3D diretas (`drawParticleEcsMeshes` em `gpu_renderer.hpp:1406`).
  *Limite:* ele só implementa **7 módulos básicos** (`Gravity`, `Drag`, `SizeOverLife`, `ColorOverLife`, `Noise`, `Stretch`, `Fluid`). Quando você marca `useEcs = true`, a ponte (`bridge.hpp:16-115`) traduz o que dá e **degrada ou ignora silenciosamente** vários recursos:
  - `EmitShape::Line` vira `Box`; `Cone` e `Disc` viram `Sphere` (`bridge.hpp:22-32`);
  - `Buoyancy` vira `Gravity` constante `{0, m.amp, 0}`, ignorando `temp0` e `cooling` (`bridge.hpp:68-71`);
  - `ColorOverLife` ignora 4 paradas (`stops == 4`, `c2`, `c3`) e `AlphaOverLife` ignora `delay` (`bridge.hpp:48-55, 84-94`);
  - `emitter.loop`, `emitter.duration` e `emitter.bursts` são ignorados (`bridge.hpp:16-44`);
  - `Floor`, `Route`, `Swirl`, `CurlTurbulence`, sub-emissores e resíduos são ignorados (`bridge.hpp:104-105`, `fx_particles.cpp:355-363`);
  - `useShaderGraph` (`applyParticleGraph`) **funciona** no modo ECS para billboards 2D/3D (`MeshKind::Sprite` ou `mode2D`, pois segue para `fx_particles.cpp:399-403`), mas **não** é executado quando o emissor ECS usa malha 3D (`Cube`/`Sphere`, onde `fx_particles.cpp:358` retorna cedo e `424-433` envia `DrawBatch` direto a `drawParticleEcsMeshes`).
  Além disso, no editor hoje, mesmo usando `GpuBackend`, o `fx_particles.cpp:328` traz os dados de volta para a CPU (`syncToCpu`) todo quadro para montar os quads/lotes de desenho.

*(Nota: há ainda um 3º modo no mesmo componente, `p.fluid = true`, que roda simulação SPH de fluido em `fluid_mechanics.hpp` — `fx_particles.cpp:56-85`.)*

---

## Tabela: Quem Usa Qual Hoje (Provas no Código)

| Sistema / Arquivo | Papel hoje | Prova (arquivo:linha) |
|---|---|---|
| `ParticleFxComp` | Componente único na cena; `useEcs = false` por padrão | `apps/editor/components.hpp:412-421` |
| `Editor::updateFx` (CPU padrão) | Simula `rt.sys` (`tool::particles::ParticleSystem`) quando `!useEcs && !fluid` | `apps/editor/fx_particles.cpp:146-199` |
| `Editor::updateFx` (ECS) | Simula `fxEcsWorld` (`tool::particles_ecs::ParticleWorld`) quando `useEcs` | `apps/editor/fx_particles.cpp:89-139, 201-204` |
| `Editor::fxEcsSyncBackend` | Liga `GpuBackend` no `ParticleWorld` se GPU disponível; senão `cpuBackend()` | `apps/editor/editor_state.hpp:1031-1054` |
| `bridge.hpp` (`emitterDescFromEffect`) | Converte `Effect` -> `EmitterDesc` (6 módulos + Stretch; degrada formas/Buoyancy/4-stops/delay/loop/bursts) | `engine/particles_ecs/include/tool/particles_ecs/bridge.hpp:14-121` |
| `Editor::submitFx` (Clássico) | `rt.sys` desenha raiz + sub-emissores (depth 1-2) + resíduos + `useShaderGraph` | `apps/editor/fx_particles.cpp:364-404` |
| `Editor::submitFx` (ECS) | Faz `syncToCpu(*ec)` todo quadro; billboards passam por `applyParticleGraph` (`399-403`), malhas 3D vão direto para `drawParticleEcsMeshes` (`358, 424-433`) | `apps/editor/fx_particles.cpp:328, 355-363, 399-403, 424-433` |
| `GpuRenderer` | Recebe `ParticleDraw` (ambos) e `particles_ecs::DrawBatch` (`drawParticleEcsMeshes`) | `engine/render/include/tool/render/gpu_renderer.hpp:1354, 1406` |
| `InspectorPanel::particleFx` | Mostra checkbox `"ECS Pool (SoA / GPU Compute)"` sem aviso de módulos/formas ignorados | `apps/editor/inspector_panel_components.cpp:195` |
| Serialização da cena | Salva chave `"ecs": true` quando `useEcs = true` | `apps/editor/scene_io_misc.hpp:221, 242` |
| Console (`obj.create` / `Particles`) | Cria `ParticleFxComp` padrão (`useEcs = false`) | `apps/editor/console_scene_cmds.cpp:91, 305` |
| Testes | `test_particles.cpp` (clássico), `test_particles_ecs.cpp` e `test_particles_gpu.cpp` (ECS/GPU), `selftest_light.cpp:69-87` (integração `useEcs`) | `tests/test_particles*.cpp`, `apps/editor/selftest_light.cpp:69-87` |

---

## Prós, Contras e Sobreposições

| Aspecto | `engine/particles` (Clássico) | `engine/particles_ecs` (ECS / GPU) |
|---|---|---|
| **Módulos** | 11 módulos (inclui `Floor`, `Route`, `Swirl`, `CurlTurbulence`, `Buoyancy` completo, `AlphaOverLife` com `delay`, `ColorOverLife` 4 paradas) | 7 módulos (`Gravity`, `Drag`, `SizeOverLife`, `ColorOverLife` 2 paradas, `Noise`, `Stretch`, `Fluid`) |
| **Formas e ciclo do emissor** | 6 formas (`Point`, `Sphere`, `Box`, `Cone`, `Disc`, `Line`), `loop`, `duration`, `bursts` | `Point`, `Sphere`, `Box` (`Line`->`Box`; `Cone`/`Disc`->`Sphere`); ignora `loop`/`duration`/`bursts` na ponte |
| **Sub-emissores e resíduos** | Sim (até 2 níveis + marcas persistentes no chão) | Não |
| **Shader Graph por partícula** | Sim (billboards e sub-emissores) | Sim para billboards 2D/3D (`Sprite`/`mode2D`); **não** para malha 3D (`Cube`/`Sphere`) |
| **Desenho em Malha 3D (Cube/Sphere)** | Até `kMeshParticleMax = 4096` montado em `worlds[]` na CPU (`fx_particles.cpp:436`) | Direto via `drawParticleEcsMeshes(DrawBatch)` até 65.536 instâncias |
| **Orçamento e Cache** | Pool por objeto (`ParticleSystem`), layout AoS | Pool global SoA (`ParticleWorld`, 4M budget) + `GpuBackend` Compute (com `syncToCpu` no editor) |
| **Sobreposição** | Ambos simulam `Gravity`, `Drag`, `SizeOverLife`, `ColorOverLife`, turbulência/ruído e geram `QuadBatch` para `GpuRenderer` |

---

## CONSULTA AO JOÃO — 2 Opções + Recomendação

**NÃO estamos apagando nenhum dos dois sistemas.** Precisamos da sua decisão sobre qual direção seguir:

### Opção 1 — Divisão Clara de Papéis ("Artista" vs "Enxame") — **RECOMENDADA**
- **`engine/particles` (Padrão: "Efeitos Artísticos"):** Fica responsável por efeitos ricos com poucos/médios milhares de partículas (fogueira, explosão com sub-emissores, faíscas com colisão no chão, magia em rota/redemoinho, Shader Graph por partícula).
- **`engine/particles_ecs` (Modo "Alta Escala / GPU"):** Fica dedicado a enxames massivos, chuva/neve/cinzas em larga escala, nuvens volumétricas e partículas em malha 3D (`drawParticleEcsMeshes`).
- **O que muda no Editor (pequeno e seguro, após aprovação):**
  1. Renomear/explicar melhor no Inspector (`"High-Scale / GPU Mode"` em vez de jargão `"ECS Pool (SoA / GPU Compute)"`).
  2. Quando `useEcs = true`, mostrar um aviso claro no Inspector listando quais recursos do efeito atual são ignorados/simplificados no modo Alta Escala (ex.: *Floor, Route, Swirl, Curl, Sub-emitters, Loop/Bursts, Cone/Disc*) em vez de descartá-los em silêncio.
  3. Desabilitar/cinzar na UI apenas as seções que o modo ECS não usa, mantendo 100% de compatibilidade com cenas existentes.

### Opção 2 — Unificação Gradual no `engine/particles_ecs`
- Migrar aos poucos `Floor`, `Swirl`, `CurlTurbulence`, `Route`, 4-stop `ColorOverLife`, `loop`/`duration`/`bursts` e sub-emissores para `particles_ecs`, até aposentar `engine/particles` no futuro.
- *Custo:* exige reescrever vários módulos em SoA + Compute Shader HLSL/GLSL e manter paridade de testes por meses, sem ganho imediato para efeitos pequenos (fogueira, porta, faíscas).

**Recomendação do Flow:** **Opção 1**. Cada sistema já resolve muito bem um problema diferente; o que atrapalha hoje é a falta de rótulo claro e o silêncio quando `useEcs` descarta/degrada recursos.

---

## Critérios Obrigatórios do Flow (1 a 7)
1. **Ajuda o usuário?** A Opção 1 sim: explica quando usar cada modo e evita surpresas ao ligar `useEcs`.
2. **Funciona hoje? Prova:** Ambos funcionam separadamente (`selftest_light.cpp:69-87`, `test_particles.cpp`, `test_particles_ecs.cpp`), mas `bridge.hpp:16-115` descarta/degrada silenciosamente vários módulos, formas e ciclo do emissor.
3. **Limita expansão?** Não; a Opção 1 mantém `ParticleFxComp` como fachada única e permite evoluir `particles_ecs` (ex.: remover `syncToCpu` no futuro) sem quebrar efeitos artísticos.
4. **Mexe em outros sistemas?** Na Opção 1, apenas UI/texto do Inspector (`inspector_panel_components.cpp`) e tradução/dicas. Não altera runtime nem formato de cena.
5. **Desempenho:** Sem custo extra; evita que o usuário ligue `useEcs` achando que vai acelerar uma fogueira com `Floor`/`Sub-emitter` e acabe perdendo o visual ou pagando `syncToCpu` (`fx_particles.cpp:328`) à toa.
6. **Documentado/comentado?** Hoje `inspector_panel_components.cpp:195` não tem aviso ao usuário; `bridge.hpp:14` documenta apenas o que preserva, não o que descarta.
7. **Blocos x Código:** Alinhado; ambos leem o mesmo `ParticleFxComp::fx`.

---

## DEVOLVIDO AO PLANEJADOR
- Aguarda decisão do **João** entre **Opção 1 (Divisão Clara)** e **Opção 2 (Unificação Gradual)**.
- Nenhuma edição de código será feita nesta rodada.

## MUDANÇAS FEITAS
Nenhuma nesta rodada (investigação e consulta).

## NÃO VERIFICADO
- Benchmarks em runtime comparando `useEcs=false` vs `useEcs=true` com `syncToCpu` ativo em cena real (proibido executar binários nesta rodada).

## COMO REVERTER
- Nenhuma alteração de código foi realizada.
