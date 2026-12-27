# Quadro do detetive (Seeker)

Resumo executivo do que a teia mostra **hoje**. Maximo cerca de uma pagina. O Seeker reescreve o corpo a cada lote relevante; quem coordena confere.

**Atualizado em:** 2026-12-27 (Ondas 1 e 2 + Processos `017`/`018`/`070` C++23 + `check_engine_invariants.py`)
**Runtime da ultima passagem:** Gemini/Seeker-1 e Seeker-2

## Estado em uma frase

**0 pontos cegos** na Teia e **0 monólitos de produção** na Lei 13 (`check_laws.py`: `13: 2, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`); `gpu_renderer.hpp` caiu para `1.133L`, `TOOL_CXX23` Etapas 0–3 concluídas (`cpp23_compat.hpp`), Ondas 1 e 2 corrigiram 31 bugs (`BUG-356`..`BUG-383`) e a nova suíte `tools/tests/check_engine_invariants.py` (7 invariantes) está ativa.

## Fios principais (hipoteses e provas)

- **[prova]** `SK-16` corrigido em `apps/editor/editor_scene_file.cpp:96`: `undoStack.rebase(st)` reaproveita o snapshot ja capturado, eliminando a 2a serializacao JSON completa no Stop.
- **[prova]** `PN-01` (`object_factory.hpp/.cpp` + `TestUniqueEntityName`), `PN-02` (`out.textMiddle(hc, "?", ..., true)` em 5 janelas + fix de texto solto em `scene_view_panel.cpp:216`) e `PN-03` (`export_panel.hpp` + traducao `en/pt-BR/es`) aplicados em 27/12; `editor_hierarchy_model_tests` sem risco de `LNK2019` (`inline` no header).
- **[prova]** `SK-04` (shaders Light Prism): os 24 espelhados em `assets/shaders/lightprism/` estao em paridade com `third_party/LightPrism/shaders/`. Os 3 extras em `Projeto Final/assets/shaders/lightprism/Common/` (`ClusterLighting.hlsli`, `PointShadow.hlsli`, `Shadow.hlsli`) tem adaptacoes da engine e foram preservados fora do espelho.
- **[prova]** `SK-24` (Console/Pipe e MCP): **APTO** — Named Pipe local, CSPRNG 32 B (`BCryptGenRandom`), limites `console_proto.hpp:23-26`, confinamento e bloqueio de symlinks/reparse points em `mcp_files.hpp:136-145,270`.
- **[prova]** `SK-19` (PrincipiaSound): mixer `render()` lock-free e allocation-free (`SpscRing`, `FlushDenormals`). Opus/AAC/AC-3/DTS/TrueHD/ALAC retornam `false` em `canDecode()` (`decoder.cpp:45-50`).
- **[hipotese]** Build Release e `ctest` 199/199 em execucao pelo coordenador; resultados de runtime (`SK-06` RAM Vulkan, custo por veiculo `SK-17`, duracao exata de `tool_tests` `SK-25`) aguardam medicao.

## Dividas criticas abertas (da varredura `SK-01`..`SK-25`)

| Area | Irregularidade / prova | Desde | Gravidade |
|------|------------------------|-------|-----------|
| scripts / watchdog | `SK-23`: `.recovery` gravado com `std::ios::trunc` direto (nao atomico) em `script_watchdog.hpp:96-99` | 2026-12-27 | critica |
| testes / CI | `SK-25`: zero workflows em `.github/`; `asan-msvc` herda `base` (`TOOL_WITH_EDITOR=OFF`); `test_script_objects.cpp` compila DLL real dentro de `tool_tests` | 2026-12-27 | alta |
| RHI / Vulkan | `SK-05`: double-flush pre e pos-`Present` no Vulkan (`diligent_device.cpp:88,92`) trava piso do p99 (~8,9 ms); `DynamicHeapSize` padrao 64 MiB (`rhi.hpp:424`) | 2026-12-27 | alta |
| Newtoon / fisica 3D | `SK-17`: `std::vector<Pt> localPts` alocado em loop paralelo (`newtoon_world_contacts.hpp:217-218`, Lei 25); determinismo cobre so caixas/esferas | 2026-12-27 | media |
| assets / glTF / anim | `SK-22`: `gltf.hpp:10,268,458-459` ignora `animations`, `skins`, GLB embutido e `metallicRoughness`/`occlusion`; skinning 100% CPU (`rig.hpp:133`) | 2026-12-27 | media |
| 2D / Plataforma2D | `SK-20`: typo `Heroi.tool.cpp:78` (`tecla(ctx,"Right","Right")` somado a `axis("moveX")`); 1o Play bloqueia ~50 s | 2026-12-27 | media |
| Narrative / particles | Fechados nas Ondas 1 e 2 (`CACA_BUGS_2026_12_27_A.md` e `CACA_BUGS_ECS_EM_2026_12_27.md`) — **0 pontos cegos** | 2026-12-27 | validando |
| testes / invariantes | Nova suíte `tools/tests/check_engine_invariants.py` (7 invariantes automáticas) ativa | 2026-12-27 | limpo |
| monolitos (Lei 13) | `gpu_renderer.hpp` (`1.133L`) e `editor_state.hpp` saíram da Lei 13 (`13: 2`, apenas testes!) | 2026-12-27 | limpo |

## Ultimo veredito

Varredura `SK-01`..`SK-25` (2026-12-27): **concluida (somente leitura)** + correcoes pontuais (`SK-16`, `PN-01`..`PN-03`, `scene_view_panel.cpp:216`).

## Proximos passos sugeridos (nao sao ordem)

1. Confirmar build Release e `ctest` 199/199.
2. Seguir ordem de prioridades revisada em `docs/planos/00_MASTER_INDICE_E_ROADMAP.md` (secao 2.1): fechar `017`/`018` + bugs P0/P1 + `SK-23`/`SK-25` -> `RenderGraph`/C++23 Etapa 1 -> Presente de Natal N1/N2 -> N3/N4 + Android APK.
