# 42 - Plano rumo a 1 milhão de objetos: lista de trabalho (2026-11-28)

Ordem: primeiro o que é simples e dá mais ganho. Cada item tem dono e status.
Base das medidas: os planos 38 (pipeline) e 40 (Entity Manager), e os exports do Profiler do usuário e do irmão (RX 9000, D3D12, teste ECS).

## Em andamento

| # | Item | Status |
|---|---|---|
| 1 | Hierarchy só refaz a lista quando a cena muda (UI draw de 21,4 para 3,0 ms com 50 mil) | feito |
| 2 | Primeira execução escolhe a GPU sozinha (Vulkan → D3D12 → OpenGL → CPU) | feito, sem teste de primeira execução |
| 3 | Rastreamento de mudança por entidade no ECS; sync do Entity Manager e cache de matrizes processam só o que mudou (hoje ~16 ms de varredura com 50 mil) | parcial: rastreio por entidade feito (verificado no código em 2026-12-06: engine/ecs/include/tool/ecs/world.hpp:169); saturação acima de 4096 entidades pendente |

## Simples (próximos)

**Sombras** (dependem de o item 3 terminar, porque mexem em `em_sync`):

| # | Item |
|---|---|
| 4 | Não refazer a lista de casters na CPU quando nada muda (versão e cache) |
| 5 | Ritmo por cascata: cascata 0 todo quadro, 1 a cada 2, 2 a cada 4 (configurável no Entity Manager) |
| 6 | Cache de sombra estática: cascata sem caster sujo não redesenha |
| 7 | LOD de sombra: a sombra usa um LOD mais grosso que a vista (bias configurável) |
| 8 | Descartar casters menores que um texel da cascata |

**LOD:**

| # | Item |
|---|---|
| 9 | Opção **Qualidade do LOD** no Entity Manager (Baixa / Média / Alta / Ultra): escala das distâncias de troca e o tamanho mínimo em pixels |
| 10 | Conferir por que as esferas do teste ECS saem sempre em LOD0 (o export mostra ~326 triângulos por instância visível) |

## Médio

| # | Item |
|---|---|
| 11 | **EM3:** sombras pelo Entity Manager. Culling por cascata na GPU e desenho indireto por (grupo, LOD, cascata). Inclui os itens 5 a 8 na GPU |
| 12 | Oclusão HiZ para os objetos do Entity Manager: segundo estágio do culling, com a profundidade do quadro anterior |
| 13 | **Impostor LOD**, um último nível de LOD: um quad virado para a câmera com a imagem do objeto |
|  | - Modo **imagem única**: uma captura frontal |
|  | - Modo **multiângulo**: um atlas de N×M vistas (octaedro ou anel horizontal), escolhendo a vista pela direção da câmera, com mistura entre vizinhas |
|  | - Captura automática na GPU, quando a malha entra no registro, com tamanho do atlas configurável |
|  | - Opção por malha no Entity Manager: ligado/desligado, distância, modo e número de ângulos |

## Física (em paralelo, módulo `engine/physics`)

| # | Item |
|---|---|
| 14 | Estudo com números: fases do `--ecs 20000` (solver 10,4 ms, prepare 4,5, broadphase 2,2, narrowphase 1,7, finish 2,3) |
| 15 | Simples: dormência mais agressiva e estável; corpos dormindo fora do solver, do prepare e do finish; ilhas |
| 16 | Simples: interpolação para objetos lentos, passo da física desacoplado do render (o render interpola entre dois estados) |
| 17 | Médio: solver por ilhas em paralelo; broadphase incremental (só os corpos acordados movem no grid) |
| 18 | Integração: a física envia ao Entity Manager só os corpos acordados (depende do item 3) |

## FSR 4 no D3D12 (plano 37, fases B, C e F)

| # | Item |
|---|---|
| 19 | Expor os ponteiros nativos D3D12 no RHI (`d3d12Native`, recurso, command list) |
| 20 | Contexto do upscaler FFX em D3D12 (`ffxCreateBackendDX12Desc`, loader DX12), com consulta de suporte |
| 21 | Ligar o FSR 4 no Settings quando a API for D3D12 e a consulta aprovar |

## Ponto de parada (2026-11-28, 19h) — ler antes de continuar

### Subagentes que estavam rodando

| Trabalho | Arquivos | O que conferir ao retomar |
|---|---|---|
| Item 3, rastreamento de mudança por entidade | `engine/ecs/.../world.hpp`, `apps/editor/em_sync.hpp`, cache de matrizes em `editor_hier.hpp` / `editor_state.hpp`, `tests/test_ecs.cpp` | Se terminou: build Release, selftest (era 363/0), ctest. Medir `--ecs 20000`, 50 mil e 1M com UI, e 1M só render (não pode passar de 5,12 ms no Vulkan). Comparar imagem com `--frames 60 --screenshot` |
| Itens 14 a 16, física | só `engine/physics` e a doc 12 ou uma nova 43 | Se terminou: números por fase do `--ecs 20000` antes e depois, testes de física, e se a interpolação de render ficou ligada por opção |

Nenhum dos dois foi verificado por mim. O relatório de um subagente não é prova: conferir o diff e rodar os testes.

### FSR 4 no D3D12 (itens 19 e 20), feito pela metade, **sem compilar**

Achado: o FSR 4 hoje só tem consulta de suporte e um teste de GPU (`apps/gpu_test/fsr4_test.cpp`), os dois em Vulkan. Ele **não é aplicado no renderer em nenhuma API**, porque faltam motion vectors e jitter (plano 37, fase D). Então "FSR 4 no DX12" nesta etapa significa: consulta de suporte, contexto e dispatch em D3D12, com o mesmo teste do Vulkan.

Já escrito:
- `engine/rhi_diligent/include/tool/rhi/diligent_device.hpp`: declarações `d3d12Device`, `d3d12Resource`, `d3d12Transition`, `d3d12CommandList`, `d3d12EndExternal`.
- `engine/rhi_diligent/src/diligent_device.cpp`: includes D3D12 do Diligent, o membro `externalNudge` e a implementação das cinco funções (com o ramo vazio quando `TOOL_HAS_D3D12=0`).
- `engine/fidelityfx/include/tool/fidelityfx/fidelityfx.hpp`: declaração de `initDx12` e comentários.

Falta:
1. `engine/fidelityfx/src/fidelityfx.cpp`: implementar `initDx12` (e o stub no ramo sem SDK). Passos:
   - incluir `<dx12/ffx_api_dx12.h>` depois do bloco do `windows.h`;
   - guardar no estado qual API está ativa;
   - separar de `initVulkan` três funções comuns: carregar o loader (`amd_fidelityfx_loader_dx12.dll`), escolher a versão FSR 4 (`GET_VERSIONS` com `qv.device` = `ID3D12Device*`) e criar o contexto (cadeia upscale → versão → `ffxCreateBackendDX12Desc` → override);
   - em `dispatchUpscale`, no D3D12, montar os recursos com `ffxApiGetResourceDX12` e usar `FFX_API_RESOURCE_STATE_PIXEL_COMPUTE_READ` nas entradas e `UNORDERED_ACCESS` na saída.
2. `apps/gpu_test/fsr4_test.cpp`: aceitar `d3d12` no primeiro argumento. Em D3D12 usar `d3d12Transition`, `d3d12CommandList`, `d3d12Resource` e `d3d12EndExternal` no lugar das funções Vulkan. Registrar `fsr4_d3d12` em `apps/gpu_test/CMakeLists.txt`.
3. Compilar na pasta `out` (preset `editor-gpu-dx12`, a única com `TOOL_WITH_D3D12=ON`) e rodar `fsr4_test d3d12`.
4. Item 21, editor: `probeFsr4()` em `editor_state.hpp` (linha ~480) chama `initDx12` quando o backend for D3D12; trocar o texto "FSR 4 needs the Vulkan graphics API." em `main.cpp` (linha ~2004) e as traduções.

Pontos de atenção do D3D12, vistos no código do Diligent:
- `Flush()` só executa a lista se o Diligent contou um comando próprio. O que o FFX grava não conta, e uma transição de estado também não. Por isso o `d3d12EndExternal` faz um `UpdateBuffer` de 4 bytes antes do `Flush`. **Não testado.**
- Depois do FFX é preciso `InvalidateState()`, porque ele troca descriptor heaps e root signature.
- Suposição ainda não confirmada: o FFX devolve cada recurso ao estado informado. Se a validação do D3D12 reclamar, anotar o estado com `ITextureD3D12::SetD3D12ResourceState`.

### Ainda não começado

Itens 4 a 10 (sombras simples e Qualidade do LOD), 11 a 13 (EM3, HiZ, Impostor LOD), 17 e 18. Os itens 4 a 10 só começam depois que o item 3 estiver verificado, porque mexem em `em_sync.hpp`.

### Regras que continuam valendo

- `Projeto Final/ToolEditor.exe` tem de ficar em Release (`grep -c -a _CrtDbgReport` = 0).
- Nada foi commitado; o git é do usuário.
- Não medir tempo com `TOOL_BENCH_IMGDUMP` ligado.

## Ordem de execução

1. Item 3 (rodando).
2. Itens 14 a 16 (física), em paralelo, porque são outro módulo.
3. Itens 4 a 10 (sombras simples e LOD).
4. Itens 19 a 21 (FSR 4 no DX12), quando o editor estiver estável.
5. Itens 11 a 13 (EM3, HiZ e impostores).
6. Itens 17 e 18.
