# Processo 072 — Triagem para Zerar o `BUGCOUT.md` (P0 = 0!)

> **Data:** 27/12/2026 · **Responsável:** Juiz (auditoria somente leitura contra o código real + `BUGCOUT.md`; sem build, sem edição de C++/HLSL).
> **Marco:** **`BUG-011` e `BUG-040` marcados como `Corrigido`** no `BUGCOUT.md` (validados em build Release C++23 + `Editor.ShadowSignatures` + `editor_selftest` 1.647/1.647 no Processo `071` → **0 bugs P0 abertos!**).

---

## 1. Resumo da Auditoria (10 Abertos + 9 Parciais + 12 Reconferir = 31 itens)

| Classe | Qtd | Significado |
|---|---:|---|
| **(A) Já corrigido / obsoleto no código** | **0** provados sem execução *(ver notas abaixo)* | Nenhum item pôde ser baixado como `Corrigido` só por leitura estática sem build/teste de regressão |
| **(B) Bug real corrigível agora** | **19** | Divididos em 5 lotes disjuntos (sem colisão de arquivos) prontos para execução |
| **(C) Bloqueado / externo / não reproduzido** | **12** | Requerem reprodução específica, GPU/hardware externo, decisão arquitetural ou feature maior |

> **Nota de rigor do Juiz:** não rebaixei nenhum `Reconferir` para `Corrigido` sem teste/evidência executada — vários (`BUG-059`, `BUG-061`, `BUG-064`, `BUG-065`, `BUG-066`, `BUG-068`, `BUG-069`, `BUG-070`) só podem ser fechados com uma passada de build/checagem automática dedicada.

---

## 2. Classificação Completa dos 31 Itens

### 2.1 Os 10 Abertos restantes
| Bug | Prio | Classe | Prova no código atual | Escopo cirúrgico / próximo passo |
|---|---|---|---|---|
| `BUG-012` | P1 | **(B)** | `assets/shaders/pbr.hlsl`, `deferred_light.hlsl` (sombra RT pontual) | Corrigir combinação de sombra RT com cor do material e remover teto de 75% |
| `BUG-013` | P1 | **(B)** | `assets/shaders/hlsl/engine_cluster_lighting.hlsli:29` | Não multiplicar shadow map quando sombra por raio já cobriu a luz |
| `BUG-014` | P1 | **(B)** | `assets/shaders/pbr.hlsl` / `engine_point_shadow.hlsli` | Respeitar flag `castShadow` de cada luz na trilha RT |
| `BUG-015` | P1 | **(B)** | Limite fixo 32 luzes na trilha RT | Ordenar por contribuição/distância antes de cortar no top-32 |
| `BUG-035` | P2 | **(B)** | `apps/editor/gi_sync.cpp:75` (comentário literal: *"Os dois mostram so a posicao da grade proxima, com cor fixa"*) | Colorir esferas de debug com irradiância real / estado da sonda em `DdgiCommon.hlsli` |
| `BUG-051` | P1 | **(B)** | Teste `occlusion_gpu_vulkan` (intermitência citada no Plano 14) | Rodar 10× e adicionar barreira explícita / espera correta antes do readback |
| `BUG-057` | P1 | **(B)** | `third_party/LightPrism/tests/test_phase6.cpp:554` (`TestProbeGrid`) | Diagnosticar falha isolada da grade de sondas (vinculada à consulta `A3` do `007`) |
| `BUG-288` | P1 | **(B)** | `apps/editor/script_compiler.hpp:200,253,264,277` (chamada síncrona) | Disparar `compileMany`/`compileCppToDll` em worker assíncrono com status/progresso |
| `BUG-019` | P1 | **(C)** | `apps/editor/editor_scripts.cpp:171` (já avisa o usuário e aponta `tool::state<T>(ctx)`) | Limitação inerente a DLL C++ compartilhada; exigir reescrita/analyzer só se João decidir |
| `BUG-038` | P2 | **(C)** | Mesh Editor > 40k triângulos (requer profiling com malha densa + BVH/incremental drag) | Separar em lote de performance dedicado após zerar P1 |

### 2.2 Os 9 Corrigidos em Parte (`Parcial`)
| Bug | Classe | Prova no código atual | Escopo cirúrgico / próximo passo |
|---|---|---|---|
| `BUG-039` | **(B)** | `apps/editor/project.hpp:213,294,302,309` (`failedTex_` só limpo manualmente em `editor_workspace_inspector.cpp:437`) | Limpar `failedTex_` automaticamente no vigia de arquivos quando o `mtime` mudar |
| `BUG-047` | **(B)** | `apps/editor/export_panel.hpp:87` (`std::async` já existe) | Adicionar barra de progresso e botão `Cancelar` no painel de exportação |
| `BUG-056` | **(B)** | `apps/editor/editor_render_scene.cpp:673` + `shadow_signatures.hpp:13,50` (`gpu` tem só 1 slot, enquanto `cpu[2]` já é por vista) | Transformar `gpu`/`gpuValid` em `std::array<..., 2>` por vista (resolve também `BUG-060`!) |
| `BUG-049` | **(C)** | Frame pacing sob carga GPU (D3D12 `Present(0)` / `WaitableObject`) | Depende de medição real com GPU + pacing D3D12 (Triagem P0) |
| `BUG-050` | **(C)** | Compilação de shaders RT (Plano 14, ficha G2) | Requer verificação de chave de aquecimento (`TOOL-W206`) com cache cheio/vazio |
| `BUG-052` | **(B)** | Colisores cilindro/cone/cápsula ainda caem em box | Adicionar suporte de forma nativa no `play_body_sync.cpp` / `Newtoon` (com teste unitário) |
| `BUG-053` | **(B)** | `apps/editor/components.hpp:377`, `editor_jobs.hpp:45` (`VoxelChunk` sem malha) | Permitir picking por AABB do `VoxelChunk` quando a malha estiver vazia |
| `BUG-054` | **(C)** | Workaround de janela oculta D3D12 (~1,2 ms) | Depende de upgrade/patch do `DiligentCore` v2.5.6 |
| `BUG-055` | **(C)** | Teste de ECS com muitas esferas não reproduzido | Só reabrir com reprodução em `asan-msvc` / estresse dedicado |

### 2.3 Os 12 Antigos (`Reconferir`)
| Bug | Classe | Situação / Prova | Ação recomendada |
|---|---|---|---|
| `BUG-060` | **(B)** | Mesmo ponto de `BUG-056` (`shadow_signatures.hpp:13`) | Fecha junto no **Lote 2** (`ShadowSignatures` GPU por vista) |
| `BUG-067` | **(B)** | `engine/render/include/tool/render/lighting.hpp:275,565,569` (`nearZ = 0.05f`) | Reduzir `nearZ` proporcionalmente ou usar bias adaptativo + teste de objeto perto da luz |
| `BUG-059` | **(B)** | Preset sem `DiligentCore` | Conferir com build headless (`preset dev/test` sem `TOOL_WITH_DILIGENT`) |
| `BUG-061` | **(B)** | Limite de 8 buffers dinâmicos Vulkan | Conferir em `check_bindings.py` + validação Vulkan (`gpu_test`) |
| `BUG-062` | **(C)** | Campos de texto apagando — nunca reproduzido | Manter em observação; só agir se reproduzido |
| `BUG-063` | **(C)** | Gizmos deslocados com câmera em movimento | Conferir visualmente em sessão real com mouse/câmera |
| `BUG-064` | **(B)** | Avisos `X4000` nos shaders | Varrer log de compilação HLSL e inicializar variáveis apontadas |
| `BUG-065` | **(C)** | Bloom/sombra pontual OpenGL vs Vulkan | Fechar junto com paridade OpenGL (**Plano 28 / `050`**) |
| `BUG-066` | **(B)** | `gpu_renderer_end_passes.cpp:255,297-299` (ordem skybox vs bloom) | Verificar e testar inclusão do céu no bloom na GPU igual à CPU |
| `BUG-068` | **(C)** | Corte de sombra de `VoxelChunk` em mundos grandes | Testar com cena grande / CSM extendido |
| `BUG-069` | **(C)** | Profundidade de partículas atrás de paredes | Conferir visualmente + adicionar teste de oclusão de partícula |
| `BUG-070` | **(C)** | Vazamento de 96 B em lib de terceiros | Rodar ASan/LSan e registrar supressão documentada se for de terceiro |

---

## 3. Lotes Disjuntos de Execução — Itens (B)

| Lote | Bugs | Arquivos principais (disjuntos) | Teste de aceite |
|---|---|---|---|
| **Lote 1 — Sombras RT pontuais** | `BUG-012`, `013`, `014`, `015` | `assets/shaders/pbr.hlsl`, `engine_cluster_lighting.hlsli`, `engine_point_shadow.hlsli` | `check_bindings.py` + `check_mirror.py` + teste visual/CPU de pesos e top-32 |
| **Lote 2 — Shadow map GPU por vista & `nearZ`** | `BUG-056`, `060`, `067` | `apps/editor/shadow_signatures.hpp`, `editor_render_scene.cpp`, `engine/render/include/tool/render/lighting.hpp` | `Editor.ShadowSignatures` (vista 0 vs 1) + teste `nearZ` |
| **Lote 3 — UX/Editor assíncrono** | `BUG-288`, `039`, `047`, `053` | `script_compiler.hpp`, `project.hpp`, `export_panel.hpp`, picking `VoxelChunk` | Testes unitários de `failedTex_` watch, cancelamento export e picking AABB |
| **Lote 4 — GI Debug & Testes** | `BUG-035`, `051`, `057` | `gi_sync.cpp`, `occlusion_gpu_vulkan`, `third_party/LightPrism/tests/test_phase6.cpp` | `TestProbeGrid` verde + 10× `occlusion_gpu_vulkan` |
| **Lote 5 — Verificações rápidas de shader/build** | `BUG-059`, `061`, `064`, `066`, `052` | Shaders HLSL + `gpu_renderer_end_passes.cpp` + `play_body_sync.cpp` | Build sem `DiligentCore`, log `X4000`, `check_bindings.py`, teste colisor |
