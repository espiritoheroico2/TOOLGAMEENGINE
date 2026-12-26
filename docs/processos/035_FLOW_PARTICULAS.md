# PROCESSO 035 — FLOW: Auditoria dos Dois Sistemas de Partículas

**Autor:** Professor Flow  
**Juiz:** Juiz-2 (Carbon)  
**Parecer de referência:** `docs/flow/010_SISTEMA_DE_PARTICULAS_DUPLO.md`  
**Status:** REAPRESENTADO PARA JULGAMENTO (auditoria das provas e divisão de papéis; sem alteração de código até decisão do João)

---

## 1. Pedido Literal do João
> "investigar o sistema de particulas, que agora tem dois, e eu quero entender a diferença entre eles e definir melhor suas tarefas."

---

## 2. Réu (Arquivos Auditados)
- `engine/particles/include/tool/particles/*.hpp` (`effect.hpp`, `emitter.hpp`, `legacy.hpp`, `modules.hpp`, `pool.hpp`, `presets.hpp`, `quads.hpp`, `system.hpp`)
- `engine/particles_ecs/include/tool/particles_ecs/*.hpp` e `src/*.cpp` + `gpu/` (`descriptors.hpp`, `world.hpp`, `bridge.hpp`, `gpu_backend.hpp`, etc.)
- `apps/editor/components.hpp`: linhas 412-455 (`ParticleFxComp`, `useEcs`)
- `apps/editor/editor_state.hpp`: linhas 667-681, 1029-1059 (`fxEcsGpu`, `fxEcsWorld`, `kFxEcsWorldBudget`)
- `apps/editor/fx_particles.cpp`: linhas 89-205 (`updateFx`), 325-445 (`submitFx`)
- `apps/editor/inspector_panel_components.cpp`: linha 195 (`checkField(T("ECS Pool (SoA / GPU Compute)"), &p.useEcs)`)
- `apps/editor/scene_io_misc.hpp`: linhas 221, 242 (`"ecs"` JSON)
- `engine/render/include/tool/render/gpu_renderer.hpp`: linhas 1354 (`drawParticles`), 1406 (`drawParticleEcsMeshes`)
- `apps/editor/console_scene_cmds.cpp`: linhas 91, 237, 305
- `tests/test_particles.cpp`, `tests/test_particles_ecs.cpp`, `tests/test_particles_gpu.cpp`, `apps/editor/selftest_light.cpp:69-87`

---

## 3. Provas Coletadas
1. **Sobreposição parcial e descarte/degradação silenciosa na ponte (`bridge.hpp`):**
   - `engine/particles/include/tool/particles/modules.hpp:100`: `tool::particles` possui 11 `ModuleKind` (`Gravity`, `Drag`, `ColorOverLife`, `SizeOverLife`, `Turbulence`, `Buoyancy`, `AlphaOverLife`, `Floor`, `Route`, `Swirl`, `CurlTurbulence`), além de sub-emissores (`kMaxSubDepth`) e resíduos em superfície (`fx_particles.cpp:365-391`).
   - `engine/particles_ecs/include/tool/particles_ecs/descriptors.hpp:12-20`: `tool::particles_ecs` possui 7 `ModuleKind` (`Gravity`, `Drag`, `SizeOverLife`, `ColorOverLife`, `Noise`, `Stretch`, `Fluid`).
   - `engine/particles_ecs/include/tool/particles_ecs/bridge.hpp:16-115`: `emitterDescFromEffect()` degrada/descarta silenciosamente:
     - `bridge.hpp:22-32`: `EmitShape::Line` vira `Box`; `Cone` e `Disc` caem em `default:` e viram `Sphere`;
     - `bridge.hpp:16-44`: ignora `emitter.loop`, `emitter.duration` e `emitter.bursts`;
     - `bridge.hpp:68-71`: `Buoyancy` vira `Gravity` constante `{0, m.amp, 0}`, ignorando `temp0` e `cooling`;
     - `bridge.hpp:48-55, 84-94`: `ColorOverLife` ignora 4 paradas (`stops == 4`, `c2`, `c3`) e `AlphaOverLife` ignora `delay`;
     - `bridge.hpp:104-105`: `Floor`, `Route`, `Swirl` e `CurlTurbulence` caem em `default: break;`.
   - `apps/editor/fx_particles.cpp:355-363, 399-403, 424-433`: no caminho `useEcs`, sub-emissores e resíduos não são executados; `useShaderGraph` (`applyParticleGraph`) **é executado** para billboards 2D/3D (`MeshKind::Sprite` ou `mode2D`, linhas `399-403`), mas **não** é executado para malha 3D (`Cube`/`Sphere`, onde a linha `358` retorna cedo de `buildOne` e as linhas `424-433` enviam `DrawBatch` direto a `drawParticleEcsMeshes`).
2. **Readback GPU->CPU no editor (hot path):**
   - `apps/editor/fx_particles.cpp:328`: `if (fxEcsGpu) fxEcsGpu->syncToCpu(*ec);` sincroniza os buffers da GPU de volta para a CPU todo quadro antes de montar os quads/lotes de desenho.
3. **Inconsistência de UI/Ajuda:**
   - `apps/editor/inspector_panel_components.cpp:195`: o checkbox exibe `"ECS Pool (SoA / GPU Compute)"` sem indicar ao usuário quais módulos, formas e recursos do efeito são descartados ou simplificados ao ligá-lo.

---

## 4. Leis Aplicáveis
- **Lei 10:** Dois sistemas de partículas simultâneos atrás do mesmo componente (`ParticleFxComp` com `useEcs = false` vs `true`) exigem papel claro e sem ambiguidade.
- **Lei 11:** Decisão arquitetural entre divisão de papéis ou unificação gradual deve ser documentada e aprovada pelo João antes de codificar.
- **Lei 65:** Sync CPU-GPU em hot path (`fxEcsGpu->syncToCpu(*ec)` todo quadro em `apps/editor/fx_particles.cpp:328`) deve ser documentado como limite conhecido do caminho atual do editor.
- **Lei 80:** Documentar explicitamente na UI e na documentação as limitações de cada modo do sistema de partículas.
- **Lei 120:** Mensagens/avisos acionáveis no Inspector quando o usuário ativa `useEcs` em um efeito que usa módulos/formas não suportados.

---

## 5. Quem Pode Editar o Quê / Arquivos Liberados
- **Nenhum arquivo C++/HLSL/JSON está liberado nesta etapa.**
- Apenas os documentos `docs/processos/035_FLOW_PARTICULAS.md` e `docs/flow/010_SISTEMA_DE_PARTICULAS_DUPLO.md` estão liberados até decisão do João entre a Opção 1 e a Opção 2.

---

## 6. Divisão de Papéis Proposta (Sujeita à Decisão do João)
- **NÃO apagar nenhum dos dois sistemas** sem decisão explícita do João.
- **Opção 1 (Recomendada):**
  - `engine/particles` = **Efeitos Artísticos** (fogueira, explosões com sub-emissor, faíscas com rebote no chão, magia com rota/redemoinho, Shader Graph por partícula).
  - `engine/particles_ecs` = **Alta Escala / Enxames / GPU** (dezenas de milhares de partículas, chuva/neve/cinzas globais, instâncias 3D via `drawParticleEcsMeshes`).
  - Ação mínima futura (só após decisão do João e processo próprio aprovado pelo Juiz): melhorar o rótulo do checkbox no Inspector e exibir aviso acionável quando o efeito ativo usa módulos/formas não suportados em `useEcs`.
- **Opção 2:** Unificação gradual migrando os módulos, formas e sub-emissores restantes de `engine/particles` para `engine/particles_ecs`.

---

## 7. Critérios de Aceite desta Auditoria
1. Todas as provas citadas correspondem exatamente a arquivos e linhas verificados.
2. Nenhuma alteração de código C++/HLSL/JSON foi feita; nenhum arquivo de runtime está liberado.
3. Ambos os sistemas permanecem preservados até decisão do João.

---

## 8. NÃO VERIFICADO
- Medição de FPS/tempo de quadro comparando `useEcs=false` vs `useEcs=true` em cena real (sem build/execução nesta rodada).

---

## 9. COMO REVERTER
- Nenhum arquivo de código foi modificado.
