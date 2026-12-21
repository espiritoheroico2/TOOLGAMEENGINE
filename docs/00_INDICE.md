# Índice da documentação

Atualizado em 2026-12-14. A fonte única de verdade para o planejamento ativo é [`planos/00_MASTER_INDICE_E_ROADMAP.md`](planos/00_MASTER_INDICE_E_ROADMAP.md), que consolida todo o trabalho em aberto em **6 Planos Mestres (`00`..`05`)**. Os planos e registros já executados foram arquivados em [`finalizados/README.md`](finalizados/README.md) (**34 documentos concluídos**).

## Estrutura e nomes

| Pasta | Conteúdo | Padrão / Índice |
|-------|----------|------------------|
| `planos/` | Trabalho ativo consolidado em 6 Planos Mestres (`00`..`05`) | [`00_MASTER_INDICE_E_ROADMAP.md`](planos/00_MASTER_INDICE_E_ROADMAP.md) |
| `finalizados/` | 34 documentos concluídos (inclui Planos `84`–`88` e 20 planos executados consolidados) | [`finalizados/README.md`](finalizados/README.md) |
| `estudos/` | Análises técnicas e decisões ainda abertas, sem número | `NOME_EM_MAIUSCULAS.md` |
| `referencia/` | Guias e histórico que não mudam com frequência | `NOME_EM_MAIUSCULAS.md` |
| `diag/` | Diagnósticos e baselines de desempenho (`perf_roteiro/baseline_20261210_042135.md`) | `baseline_<timestamp>` |
| `livro/` | `Engine_Book.docx` e fontes em `em_andamento/` (`bk*_out.md`, `bk_facts.md`, `mkbook.py`) | `bkNN_out.md` |
| `imagens/` | Capturas de tela | `minusculas_com_underscore.png` |

## Planos Mestres Ativos (`planos/`)

| Ordem | Documento | Prioridade | Escopo |
|---|---|---|---|
| `00` | [`00_MASTER_INDICE_E_ROADMAP.md`](planos/00_MASTER_INDICE_E_ROADMAP.md) | Governança | Índice mestre, dependências entre frentes, portões de avanço e mapeamento dos planos históricos consolidados |
| `01` | [`01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md`](planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) | **#1 — Fundação** | Auditoria de engenharia, modularidade e split de headers/TUs `.cpp`, Command Undo/Redo delta, resource handles e migração de schema, contratos de erro/`Result`, logging estruturado e telemetria |
| `02` | [`02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md`](planos/02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md) | **#2 — Iluminação & GI** | Probe GI / DDGI em 3 fases: correção de popping em câmera, `wallMask` e vazamentos, DDGI compute 100% GPU + dual-cascade toroidal e controles expandidos em Settings |
| `03` | [`03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md`](planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) | **#3 — GPU & Shaders** | Reparo de shaders (incl. OpenGL `SPIRV_Cross_Combined*` + avisos FXC), `RenderGraph` declarativo + split de `gpu_renderer.hpp`, ativação ponta a ponta de GPU DDGI / Froxel Fog / ReSTIR / ShadowAtlas e backlog GPU/Bistro/FSR |
| `04` | [`04_PLANO_ECS_FISICA_E_ESCALA.md`](planos/04_PLANO_ECS_FISICA_E_ESCALA.md) | **#4 — ECS & Física** | Escala para 100k–1M entidades (`World`, `em_sync`, streaming), solver/broadphase/sleep por ilha no Newtoon, partículas ECS GPU no editor e runtime de IA |
| `05` | [`05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md`](planos/05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md) | **#5 — Ferramentas & Futuro** | Mesh Editor (PolyMesh/UV), Sprite Editor/2D/Pong, Shader Nodes + `.tmat`, Level Maker, animação esqueletal, áudio/scripting/navegação e backlog de IA local |

## Documentos Finalizados (`finalizados/`)

- [`finalizados/README.md`](finalizados/README.md): índice completo dos **34 documentos concluídos**, reunindo os 14 registros anteriores (incl. `20`, `30`, `33`, `36`, `51`, `66`, `68`–`71`, `85`, `86`, `88`, `settings_reorganizacao`) e os 20 documentos executados movidos de `planos/` (`06`, `07`, `09`, `10`, `22`, `26`–`29`, `34`, `35`, `48`, `54`, `55`, `61`, `80`, `81`, `84`, `87`, `SPRITEUI_NA`).

## Estudos (decisões abertas)

Estes documentos não são etapas. Servem para decidir se e quando algo entra no projeto.

| Documento | Decisão a tomar |
|-----------|-----------------|
| [`estudos/AUDITORIA_SHADERS.md`](estudos/AUDITORIA_SHADERS.md) | Divergências GLSL/HLSL e limite de buffers do Vulkan (referência para o Plano 03) |
| [`estudos/MATRIZ_APIS_SHADER.md`](estudos/MATRIZ_APIS_SHADER.md) | Quais APIs gráficas validar e matriz de shaders (referência para o Plano 03) |
| [`estudos/AUDITORIA_DESEMPENHO.md`](estudos/AUDITORIA_DESEMPENHO.md) | Achados de desempenho do núcleo (base histórica para os Planos 01 e 03) |
| [`estudos/ESCALONAMENTO_RENDER.md`](estudos/ESCALONAMENTO_RENDER.md) | Escala e antisserrilhado por software (base para `AMD_FSR.md`) |
| [`estudos/AMD_FSR.md`](estudos/AMD_FSR.md) | Integração e custo/benefício de FSR (`UPSCALERS_FSR4_DLSS_XESS.md`, `UPSCALING_FSR_XESS.md`) |
| [`estudos/NVIDIA_NTC.md`](estudos/NVIDIA_NTC.md) | Viabilidade de compressão neural de textura (`ntbc` e evolução de materiais) |
| [`estudos/DIRECTX12_DXR.md`](estudos/DIRECTX12_DXR.md) | Ray tracing em DirectX 12 (`RAYTRACING.md`) |
| [`estudos/SEGURANCA_ARQUIVOS.md`](estudos/SEGURANCA_ARQUIVOS.md) | Revisão de segurança de arquivos (v0.4), revisar antes de liberar mods |
| [`estudos/JS_VS_CPP.md`](estudos/JS_VS_CPP.md) e [`estudos/RUNTIME_CODIGO.md`](estudos/RUNTIME_CODIGO.md) | Histórico e decisões do runtime de script (C++ nativo adotado) |
| [`estudos/BIBLIOTECAS_TERCEIROS.md`](estudos/BIBLIOTECAS_TERCEIROS.md) | Bibliotecas candidatas |
| [`estudos/PESO_REPOSITORIO.md`](estudos/PESO_REPOSITORIO.md) | Peso do repositório e limpeza |
| [`estudos/REVISAO_ILUMINACAO.md`](estudos/REVISAO_ILUMINACAO.md) e [`estudos/LIGHT_PRISM.md`](estudos/LIGHT_PRISM.md) | Estado e arquitetura da iluminação (referência para o Plano 02) |
| [`estudos/DESIGN_JANELAS.md`](estudos/DESIGN_JANELAS.md) | Referência visual das janelas do editor |

## Referência e Diagnósticos

- [`referencia/COMPILAR.md`](referencia/COMPILAR.md): como compilar ([`HOW_TO_BUILD_EN.txt`](referencia/HOW_TO_BUILD_EN.txt) em inglês).
- [`referencia/CHANGELOG.md`](referencia/CHANGELOG.md): histórico de versões e entregas.
- [`referencia/ECS.md`](referencia/ECS.md): API do ECS.
- [`referencia/ERROS_SCRIPT.md`](referencia/ERROS_SCRIPT.md): códigos de erro de script.
- [`referencia/IDIOMAS_E_TEMAS.md`](referencia/IDIOMAS_E_TEMAS.md): idiomas e temas do editor.
- [`referencia/CANVAS_EVENTOS.md`](referencia/CANVAS_EVENTOS.md): eventos de UI de jogo (`UiCanvas`).
- [`referencia/LEIA_ME_PROJETO_FINAL.txt`](referencia/LEIA_ME_PROJETO_FINAL.txt): copiado para a pasta final pelo CMake.
- [`NARRATIVE_30_FLUXOS.md`](NARRATIVE_30_FLUXOS.md) e [`SETTINGS_INVENTARIO.md`](SETTINGS_INVENTARIO.md): fluxos de narrativa e inventário de configurações.
- [`diag/perf_roteiro/baseline_20261210_042135.md`](diag/perf_roteiro/baseline_20261210_042135.md): baseline preservado do roteiro de desempenho.

| `07` | [`07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md`](planos/07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md) | **Rota Gemini (20/12/2026)** | Ordem dos lotes, regras e comandos `agy` para os planos 08, 09 e 10 |
| `08` | [`08_PLANO_GI_LIGHTPRISM_V2.md`](planos/08_PLANO_GI_LIGHTPRISM_V2.md) | **GI do Light Prism v2 (LP-GI 3.0)** | Fim dos saltos de tom, espacamento configuravel, volumes de GI, custo menor que o do RT; melhorias no GI do RT |
| `09` | [`09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md`](planos/09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md) | **Sprite e Sprite Editor** | Bug do Sprite branco (causa no Inspector) e Sprite Editor novo com controles na raiz do SpriteUI |
| `10` | [`10_PLANO_ANIMACAO.md`](planos/10_PLANO_ANIMACAO.md) | **Animacao** | Auditoria do que existe e lotes para timeline, glTF com ossos, skinning na GPU e API de script |
| `11` | [`11_PLANO_MCP_FERRAMENTAS.md`](planos/11_PLANO_MCP_FERRAMENTAS.md) | **MCP e ferramentas do editor** | Ponte MCP (`ToolEditor.exe --mcp`) com mais comandos e acesso aos scripts; 124 comandos planejados em 20 grupos |