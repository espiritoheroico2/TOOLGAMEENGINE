# Descobertas Arquiteturais e Lacunas de Inovação — Architech (Arch)

Documento **vivo** mantido pelo agente **Architech (`arch`)** para registrar imediatamente toda descoberta arquitetural nova sobre a **MGE — Malus Game Engine (ToolEngine)** e toda lacuna que pode ser trabalhada com recursos, otimizações ou inovações técnicas de alto impacto.

- **Regra de manutenção (`.claude/agents/arch.md`):** toda descoberta arquitetural nova ou lacuna identificada entra aqui imediatamente com data, evidência (`arquivo:linha`), impacto esperado e status.
- **Índices relacionados:** `docs/arch/LIVRO_DO_ARCH.md`, `docs/arch/DIAGRAMAS_UML_ARCHITECH.md`, `docs/processos/LISTA_DO_JUIZ.md`.

---

## 1. Status das Ondas Arquiteturais (`100`–`103`)

| Processo | Foco | Status (2026-12-30) | Ganho Alvo |
|---|---|---|---|
| [`100_ARCH_SPRITEUI_ZERO_TRABALHO_EM_DOBRO_E_RETENCAO_UBER.md`](../finalizados/100_ARCH_SPRITEUI_ZERO_TRABALHO_EM_DOBRO_E_RETENCAO_UBER.md) | Extração seletiva `FramePacket` (`SpriteUI`) + retenção por painel no `UiGpuBackend` (Uber-SDF) | **CONCLUÍDO (207/207 ctest, `Editor.UiRetainedUber` 0.03s)** | `-40%` a `-55%` escritas CPU na UI + redução de `Zone::Ui` (rumo a `<= 1 ms`) |
| [`101_ARCH_RENDERGRAPH_ALIASING_RTS_TRANSIENTES.md`](../finalizados/101_ARCH_RENDERGRAPH_ALIASING_RTS_TRANSIENTES.md) | Aliasing de Render Targets transientes via `RenderGraph::Plan::first/last` | **Concluído** | `-30%` a `-50%` de VRAM em RTs transientes de efeitos (Scene + Game) |
| [`102_ARCH_PLAY_STOP_SNAPSHOT_BINARIO_E_EMSYNC_FATIADO.md`](../finalizados/102_ARCH_PLAY_STOP_SNAPSHOT_BINARIO_E_EMSYNC_FATIADO.md) | Snapshot binário no Play/Stop + fatiamento de `Editor::emSyncScene()` (`644L → <= 80L`) | **CONCLUÍDO (207/207 ctest, `Editor.PlaySnapshot` 0.55s)** | `5×` a `20×` menos latência no Play/Stop (Doherty `< 400 ms`) + fim da maior violação Lei 34 |
| [`103_ARCH_PCH_ESTAVEL_CI_EDITOR_E_FRONTEIRA_RUNTIME.md`](../finalizados/103_ARCH_PCH_ESTAVEL_CI_EDITOR_E_FRONTEIRA_RUNTIME.md) | PCH estável no Editor + CI cobrindo `tool_editor` + guarda `isSleeping` em `stepPhysics2D()` | **Concluído** | `-40%` a `-70%` build incremental, CI protegendo `tool_editor` e `0` `epochOf<Transform>()` espúrios em 2D |

---

## 2. Descobertas Arquiteturais Registradas

### `[2026-12-30]` Fronteira Assimétrica `engine/` vs `apps/editor/` (~5.000 LOC de Runtime no Editor)
- **Evidência:** `engine/` tem `0` includes de `apps/editor/`, porém `apps/editor/` hospeda `components.hpp` (755L), `em_sync.cpp` (798L), `play_runtime.hpp` (338L), `editor_play.cpp` (489L), `physics_ragdoll.cpp` (513L), `physics_vehicle.cpp` (296L), `physics_links.cpp` (195L), `fx_particles.cpp` (499L), `script_host.hpp` (803L) e `rig_play.hpp` (64L).
- **Impacto:** Impede gerar executável **Standalone Runtime** leve para jogos exportados sem carregar o binário inteiro do editor (`playerMode`).
- **Status:** Aberta (próxima grande onda estrutural: extração gradual para `engine/runtime/`).

### `[2026-12-30]` Fork Silencioso de 6+ Subsistemas entre `apps/editor/` e `third_party/SpriteUi/`
- **Evidência:** `third_party/SpriteUi/` é 100% isolada (`0` deps de `engine/`/`apps/editor/`), mas 9+ módulos prontos têm **`0` usos** no Editor (`ToolEngineRhi.hpp`, `RenderListCache.hpp`, `RetainedGpuBuffer.hpp`, `DirtyFlags.hpp`, `Modal.hpp`, `Tooltip.hpp`, `FontAtlasCache.hpp`, `MsdfAtlas.hpp`, `SpatialNavigation.hpp`), pois o editor manteve implementações paralelas (`ui_gpu_backend.hpp`, `ui_retained_cache.hpp`, `confirm_modal.hpp`, `tooltip.hpp`, `text_atlas_set.hpp`, `sui_palette.hpp`).
- **Impacto:** Trabalho em dobro de manutenção; evoluções da Trilogia UI/UX na `SpriteUI` não beneficiam automaticamente o Editor.
- **Status:** Parcialmente atacada na onda `100`; unificação de `Modal`/`Tooltip`/`ToolEngineRhi` aberta.

### `[2026-12-30]` `RenderGraph` Calculava Lifetimes Sem Aliasing de VRAM + 32 Splits de Command List
- **Evidência:** `engine/render/include/tool/render/render_graph.hpp:62-63` já produzia `first[i]`/`last[i]`, mas `gpu_renderer_resources.cpp:6-28` mantinha RTs dedicados permanentes por efeito × resolução. Além disso, `engine/render/src/` soma 32 chamadas `dev_->beginCommands()`/`submit()`.
- **Impacto:** Desperdício de VRAM em efeitos + fragmentação de barreiras de transição de estado.
- **Status:** Aliasing **concluído** no Processo `101`; consolidação de command lists/barreiras permanece como lacuna futura.

### `[2026-12-30]` Dois Sistemas de Partículas Coexistindo em Paralelo
- **Evidência:** `engine/particles/` (CPU chunked SOA, `system.hpp:177-306`, `effect.hpp:174-391`) vs `engine/particles_ecs/` (GPU compute 5-pass `integrate→flags→scan→blockScan→scatter` em `gpu_backend.cpp:361-492`) ligados por `bridge.hpp:15-119`.
- **Impacto:** Duplicação de modelo de dados, serialização JSON e manutenção.
- **Status:** Em decisão no Processo `035`.

### `[2026-12-30]` Bot Arquitetural `tools/bot/mge_bot.py` Equipado com `deps`, `corda` e `hotspots`
- **Evidência:** `tools/bot/mge_bot.py` evoluiu com subcomandos stdlib-puro para grafo de `#include` + Mermaid (`deps`), rastreio de chamadas + alerta Lei 34 (`corda`) e radar de dívida estrutural/headers órfãos (`hotspots`).
- **Impacto:** Reduz tempo de auditoria arquitetural e elimina inspeções manuais repetitivas.
- **Status:** Ativo.

### `[2026-12-30]` Dados do contato da física descartados antes de chegar ao script
- **Evidência:** `newtoon_types.hpp:63-70` e `newtoon_2d.hpp:43-50` produzem ponto, normal, impacto e gatilho; `apps/editor/physics2d_events.hpp:11-30` (`bodyContacts`) guarda só os dois objetos e entrou/saiu.
- **Impacto:** o script sabe apenas o nome de quem encostou; o dado já é calculado, falta levá-lo.
- **Status:** Proposto no processo `113`, etapa 4 (ABI 14).

### `[2026-12-30]` `AddComp`/`RemoveComp` de script sem produtor
- **Evidência:** `apps/editor/editor_scripts.cpp:380` aplica `ScriptHost::CmdKind::AddComp`, mas nenhum callback da ABI enfileira esse comando nem `RemoveComp`.
- **Impacto:** caminho morto; script não cria componente.
- **Status:** Proposto no processo `113`, etapa 7.

### `[2026-12-30]` Aviso repetido monta texto a cada quadro
- **Evidência:** `apps/editor/script_host.hpp:660-672` (`cbActionState`) concatena a mensagem e chama `actionNames()` antes de `warn` descartar a repetição; `moveX()` sem a ação no mapa passa por ali todo quadro.
- **Impacto:** alocação por quadro e por objeto, escondida. Não medido.
- **Status:** Proposto no processo `113`, etapa 1.

### `[2026-12-30]` MCP com permissão `Edit` chega a executar código nativo
- **Evidência:** `apps/editor/console_host_mcp.cpp:74-80` (criar arquivo é `Edit`), `console_script_cmds.cpp:212` (`script.attach`), `console_host_cmds.cpp:221` (`play`); confirmação só em `console_commands.hpp:318-350` para lixeira, sobrescrita e `Danger`. Conferido por leitura.
- **Impacto:** agente conectado ao pipe escreve e roda C++ sem confirmação. O pipe é local, por usuário e desligado por padrão.
- **Status:** Proposto no processo `113`, etapa 2; decisão do João.

### `[2026-12-30]` Chave do cache de DLL lista cabeçalhos à mão
- **Evidência:** `apps/editor/script_compiler.hpp:233-286`.
- **Impacto:** cabeçalho novo de script fora da lista deixa DLL velha em uso, sem aviso.
- **Status:** Proposto no processo `113`, etapa 0.

### `[2026-12-30]` Matriz de mundo de neto refaz a cadeia inteira
- **Evidência:** `apps/editor/editor_hier.cpp:128-169`: no caminho incremental, filho direto de raiz usa a matriz do pai; dali para baixo, `worldMatWalk`. A matriz local é remontada a cada recálculo. Só recalcula quem mudou e os descendentes.
- **Impacto:** custo em hierarquias profundas que se movem (acessórios em personagem). Não medido.
- **Status:** Item separado de desempenho, sem solução desenhada.

### `[2026-12-31]` Nome único de cópia é O(N x k) por peça
- **Evidência:** `apps/editor/object_factory.hpp:29-50` (`uniqueEntityName` percorre `w.eachAlive` para cada candidato `Nome(k)`); chamado em `apps/editor/object_factory.cpp:156-159` por peça do molde.
- **Impacto:** 400 zumbis x 25 peças pode custar ~2x10^10 comparações (estimativa, não medida). Cresce com o quadrado do número de cópias.
- **Status:** Corrigido no código: o clone usa `NameIndex` (`object_factory.hpp:29`, `object_factory.cpp:156-159`, nomes lidos uma vez). Falta medir o tempo de criação de 400 cópias (plano `025` E0). Registro corrigido em 31/12 (`027`, seção 4 item 12).

### `[2026-12-31]` Script da cópia é relido do disco
- **Evidência:** `apps/editor/editor_scripts.cpp:27-41` (`scriptEntryFor` chama `readScript`); `apps/editor/editor_scripts.cpp:341-344` registra uma instância por cópia.
- **Impacto:** uma leitura de arquivo por zumbi criado; uma chamada de script por instância por quadro (`editor_scripts.cpp:318`).
- **Status:** Aberto, plano `025` etapa E2.

### `[2026-12-31]` Entity Manager já tem proxy sem entidade ECS (Tier CrowdMass)
- **Evidência:** `apps/editor/ecs_test.cpp:444-470` (`startCrowdTest`); `apps/editor/editor_state.hpp:651` (`emCrowd_`); `engine/render/include/tool/render/entity_manager.hpp:330-333` (`ProxyDesc` com `owner`).
- **Impacto:** base pronta para a faixa "longe" de multidão, mas hoje vive em código de teste do editor, fora da biblioteca dona. Não cobre esqueleto, ragdoll nem script.
- **Status:** Aberto, plano `025` etapas E3 e E4.

### `[2026-12-31]` Cópia completa não tem limite de criação por quadro
- **Evidência:** `apps/editor/editor_scripts.cpp:323-346` (`spawnCopy` sem teto); compare com `engine/scene/include/tool/scene/projectile_pool.hpp:20` (`maxCapacity`).
- **Impacto:** onda grande de criação no mesmo quadro sem aviso nem teto.
- **Status:** Aberto, plano `025` etapa E5 (teto `maxComplete` e aviso `TOOL-xxx`).

### `[2026-12-31]` `SimulationLodConfig` do Newtoon nunca é ligado
- **Evidência:** `third_party/Newtoon/include/tool/physics/newtoon_types.hpp:436-445` (padrão `enabled = false`); `git grep simLod` em `apps/` e `engine/` sem resultado; uso só em `newtoon_world_step.hpp:181,444-482`.
- **Impacto:** a taxa de simulação por distância existe e está testada só na biblioteca. O editor usa só `simRadius` (`editor_play.cpp:428-429`).
- **Status:** Aberto, decisão no plano `027` (lote L7) e no plano `14` (linha 322).

### `[2026-12-31]` TLAS do sol é refeito quando zumbis se movem
- **Evidência:** `engine/render/src/gpu_renderer_rt_accel.cpp:472-478` (cache por `scene_.contentSerial()`); `engine/render/include/tool/render/gpu_scene.hpp:144-148` (`contentSerial` sobe a cada escrita de transformação).
- **Impacto:** causa provável dos 13% de `buildSunAccel` medidos no Vulkan (não provada nesta sessão).
- **Status:** Aberto, plano `027` (lote L0 para medir e L2 para corrigir).

### Relacionados, já no BUGCOUT
- BUG-422 (`Emit` ignora `target`) e BUG-423 (evento descartado sem aviso): ver `docs/referencia/BUGCOUT.md`.

---

- **[2026-12-30] IA grava `Transform` de todos os agentes a cada tick.** Evidencia: `apps/editor/wb_ai_runtime.hpp:18-23`; janela do ECS satura em 4.096 (`engine/ecs/include/tool/ecs/world.hpp:54`). Impacto: com multidao, matrizes e Entity Manager voltam a varredura total. Status: aberto, plano 021 (IA1), nao medido.
- **[2026-12-30] `engine/ai` nao tem fuga, desvio de obstaculo, altura nem percepcao.** Evidencia: `engine/ai/include/tool/ai/systems.hpp:165-290`. Impacto: base dos processos 116. Status: aberto, plano 021.
- **[2026-12-30] Teto duro de RAM so pode valer para processo filho.** Evidencia: Job Object faz o commit falhar (documentacao da Microsoft), e a associacao nao se desfaz; VRAM nao tem teto do sistema (nao achado). Status: aberto, plano 022.

## 3. Lacunas de Recursos e Inovações Técnicas (Radar de Alto Impacto)

| ID | Lacuna / Inovação | Situação Atual (`arquivo:linha`) | Ganho / Inovação Proposta | Prioridade Sugerida |
|---|---|---|---|---|
| **L-01** | **GPU Skinning (Vertex/Compute)** | `apps/editor/rig_play.hpp` + `editor_state.hpp:15` fazem skinning de malhas na **CPU** por quadro durante o Play. | Mover skinning para `StructuredBuffer<float4x4>` de matrizes de ossos no vertex/compute shader, integrando com `EntityManager` e instancing de multidões animadas. | `P1` |
| **L-02** | **Pipeline `glTF` Animação + Skins End-to-End** | `engine/assets/include/tool/assets/gltf.hpp` e `gltf_anim_adapter.hpp` já parseiam skins/animações (Processo `079`), mas texturas embutidas (`data:`/`bufferView`) ainda são puladas (`gltf.hpp:10, 80`) e falta playback direto GPU-skinned no runtime. | Suportar texturas embutidas `.glb` (`bufferView` → `AssetLib`), blend trees leves e vinculação automática `glTF → AnimatorComp + GPU Skinning`. | `P1` |
| **L-03** | **Shadow Atlas Virtual / Dinâmico (Spot + Point)** | `LightPrism/include/LightPrism/Shadow/ShadowAtlas.hpp` existe (229L) e `GpuRenderer` usa `pointStrip_[4]` fixo (`gpu_renderer_end_passes.cpp:104`), limitando luzes com sombra simultâneas e desperdiçando resolução em luzes distantes. | Adotar **Shadow Atlas Virtual** com alocação por tamanho em tela (LOD de sombra por distância) + cache de páginas estáticas (re-render apenas quando caster/luz move). | `P1` |
| **L-04** | **Extração de `engine/runtime/` (Executável Standalone Puro)** | ~5.000 LOC de runtime (`components.hpp`, `em_sync.cpp`, `play_runtime.hpp`, `physics_*.cpp`) ainda residem em `apps/editor/`. | Criar módulo `engine/runtime/` desacoplado de SDL/UI/Editor, permitindo exportar jogos 3D/2D leves (Desktop + Android) sem embarcar o editor. | `P1` |
| **L-05** | **Evolução Trilogia UI/UX na `SpriteUI` + Unificação com Editor** | `SpriteUI` ainda sem `TonalRamp 50–950` (3 camadas formais), Squircle G2 + sombra dupla analítica em `PanelSdf`, `forceTabularDigits` em `TextLayout` e `FocusManager` integrado ao `UIEventRouter`. | Implementar essas 4 primitivas na `SpriteUI` e aposentar os forks do Editor (`confirm_modal.hpp`, `tooltip.hpp`, `ToolEngineRhi` vs `UiGpuBackend`). | `P2` |
| **L-06** | **RenderGraph v2: Barreiras Automáticas + Consolidação de Command Lists** | Processo `101` adicionou aliasing de RTs, mas `engine/render/src/` ainda dispara 32 `beginCommands()`/`submit()` separados com transições implícitas do Diligent. | Evoluir `RenderGraph` para emitir grupos de `StateTransitionDesc` explícitos entre passes e reduzir submits por quadro, melhorando p99 em Vulkan/D3D12. | `P2` |
| **L-07** | **CI Multi-Backend + ASan + Regressão Visual (Golden Images)** | `.github/workflows/ci.yml` roda 9 checks Python + build CPU (`dev` + `tool_editor` após `103`), mas ainda não executa `asan`/`asan-msvc` nem captura regressão visual (`VisualHarness` / `pass_snapshot_test` em software/Warp/Lavapipe). | Adicionar job noturno/PR de `asan-msvc` + `SpriteUI` visual diff (`tests/Visual/`) + `pass_snapshot_test` em software rasterizer para blindar regressões gráficas e de memória. | `P2` |
| **L-08** | **Fatiamento dos 3 Arquivos no Limite da Lei 13 (`> 1.180L`)** | `inspector_panel_components.cpp` (1.195L), `editor_state.hpp` (1.193L), `scenes_spriteui.hpp` (1.182L) estão a menos de 20 linhas do teto de 1.200L. | Fatiar preventivamente antes de novas features para eliminar risco de bloqueio na Lei 13. | `P2` |
| **L-09** | **[2026-12-31] Rastro em fita (ribbon) e camada `inFront`** | Rastros são só partículas em sequência (`engine/particles/include/tool/particles/system.hpp:364-378`, presets `presets.hpp:240-266`). Nenhuma ocorrência de `inFront`/`viewmodel` em `engine/`. Bits de `material` estão todos usados (`quads.hpp:67-80`, bit 31 livre). | Pass de fita próprio (`ribbon_pass`, `ribbon.hlsl`) com bloco `ribbon` no `Effect` e `inFront` sem depth test. Detalhes em `docs/arch/026_RASTRO_EM_FITA.md`. Nada medido. | `P1` |
| **L-10** | **[2026-12-31] `TOOL_DYNAMIC_HEAP_MB`: documento e código divergem** | O processo `088` (Etapa 2.1) diz "64 -> 24 em `rhi.hpp:424`". No código, o padrão é 32 em `engine/rhi/include/tool/rhi/rhi.hpp:427` e `CMakeLists.txt:34-36` migra o 64 antigo. A medição de RAM (BUG-386) depende deste valor. | Conferir o valor efetivo no build antes de medir; corrigir o `088` | Aberto (ATIVOS_DESEMPENHO D2) |
| **L-11** | **[2026-12-31] Planos com números e fatos vencidos** | `planos/00` §2.1 cita `editor_state.hpp` 1.995L e `gpu_renderer.hpp` 2.001L; hoje `wc -l` dá 1.200 e 1.157. `planos/00` §5 diz que `SphereCast`/`BoxCast` não existem; `git grep` acha ambos (7 e 6 arquivos). `planos/14` ficha H6 diz que o glTF ignora ossos; `engine/assets/include/tool/assets/gltf.hpp:273` já lê skins, e o processo `079` está arquivado como concluído. | Corrigir os três planos no próximo lote de docs (guardião) | Aberto (ATIVOS_FERRAMENTAS T6, ATIVOS_FISICA_IA seção 3) |
| **L-12** | **[2026-12-31] Recursos de render sem símbolo no código** | Símbolos de 0 arquivos em `engine/` e `apps/`: `motionBlur`, `contactShadow`, `colorGrad`, `autoExposure`, `godRay`, `penumbra`, `dispersion`, `VXGI`, `vertexPaint`, `terrainBlend`, `roughnessMap`, `skyHdri`, `skyAtmos`. Os planos `flow/024` a `044` os citam como aprovados ou liberados. Pode ser só nome diferente. | Confirmar por plano antes de contar como feito | Aberto (ATIVOS_LIGHTPRISM L1) |
| **L-13** | **[2026-12-31] Medição de peso de recursos inexistente** | `perf.feature_weight` tem 0 arquivos no código. O plano `27` e o processo `049` estão aprovados e não começaram. Sem isso, não há base para cortar ou manter recurso por custo. | Abrir a etapa de teste determinístico antes de novas otimizações de recurso | Aberto (ATIVOS_DESEMPENHO D10) |
| **L-14** | **[2026-12-31] Exportacao apaga a anterior antes de validar** | `apps/editor/export.hpp` `exportGame`: `remove_all` antes de conferir o executavel. | Perde a exportacao boa numa falha | Aberto (plano arch/028, etapa 1) |
| **L-15** | **[2026-12-31] Icone do jogo exportado provavelmente nao aparece** | `tool_editor.rc:5` usa `IDI_ICON1` (nomeado); `export.hpp` `embedWindowsIco` grava ID 1. Nao testado. | Jogo com icone do editor | Aberto (arch/028 secao 4) |
| **L-16** | **[2026-12-31] DLL de script depende da fonte em execucao** | `script_compiler.hpp:146` `shippedName` faz hash do texto lido por `editor_scripts.cpp` `scriptEntryFor`. | Impede entregar o jogo sem `.tool.cpp` | Aberto (arch/028 secao 3) |
