# Documentos finalizados que ainda são consultados

Os demais concluídos foram arquivados em `C:\Notused\docs\` (lista em `C:\Notused\MANIFESTO.md`); o que importa deles está no [`BOOK.md`](../../BOOK.md) e no `docs/livro/Engine_Book.docx`.

| Documento | Escopo | Por que fica |
|---|---|---|
| [02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md](02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md) | GI por sondas e DDGI na GPU | medições antigas; falta só `GiTemporal`, no plano 08 |
| [07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md](07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md) | Rota do Gemini para GI, Sprite e animação | regras e pedido original; os lotes abertos estão nos planos 08, 09 e 10 |
| [15_PLANO_PASSES_DO_RENDERIZADOR.md](15_PLANO_PASSES_DO_RENDERIZADOR.md) | Efeitos do renderizador em arquivos próprios | contrato dos passes; o resto está no plano 03 |
| [35_PLANO_V09.md](35_PLANO_V09.md) | Plano histórico da versão 0.9 com tarefas F1–F5 conferidas e concluídas no código | abertos: F6–F9, M1–M10, D2–D8 (conferir antes) |
| [48_SSR_HIBRIDO_PLANO.md](48_SSR_HIBRIDO_PLANO.md) | Revisão técnica e execução inicial de SSR híbrido Light Prism (`assets/shaders/hlsl/ssr.hlsl`) | SSR híbrido e mundo espelhado não implementados |
| [80_WORLD_BUILDER_PLANO.md](80_WORLD_BUILDER_PLANO.md) | World Builder Lote 1 (`wb.build`/`wb.rebuild`/`wb.clear`/`wb.stats`/`wb.lock_statics`) com isolamento de Undo/Save/Play | referência da arquitetura do World Builder |
| [81_WORLD_BUILDER_FASE2_IA.md](81_WORLD_BUILDER_FASE2_IA.md) | World Builder Fase 2: núcleo reutilizável de IA em ECS (`engine/ai`, tráfego, pedestres e integração headless/editor) | referência do núcleo de IA; regras R01… citadas no código |
| [SPRITEUI_NA.md](SPRITEUI_NA.md) | Auditoria técnica estática e plano de evolução original do `third_party/SpriteUi` (referência histórica pré-Etapas 0–5) | recomendações abertas; o plano 09 manda ler |
| [12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md](12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) | Registro das 10 etapas arquiteturais de 22/12 (arquivado em 26/12) | histórico; trabalho aberto redistribuído em 01, 03, 08 e 14 |
| [REVISAO_PLANOS_2026-12-23.md](REVISAO_PLANOS_2026-12-23.md) | Auditoria de reestruturação dos planos de 23/12 (arquivado em 26/12) | revisão concluída |
| [001_MESH_EDITOR.md](001_MESH_EDITOR.md) | Processo 001 do Juiz: Mesh Editor — aprovado na 5ª rodada e compilado em 23/12 (arquivado em 26/12) | histórico de julgamento fechado |
| [29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md](29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md) | Plano 29: redução de `gpu_renderer.hpp` (5.020L → 1.133L) e `editor_state.hpp` (3.540L → 1.193L) (arquivado em 29/12) | 0 monólitos de produção `> 1.200L` |
| [32_PLANO_MIGRACAO_CPP23.md](32_PLANO_MIGRACAO_CPP23.md) | Plano 32: migração opt-in `TOOL_CXX23` (C++23 Release `205/205 ctest`, `third_party/*` em C++17/20) (arquivado em 29/12) | contrato de compatibilidade C++20/C++23 |
| Processos `051`, `072`, `074`–`085`, `090`, `091`, `099` | Lote de processos 100% validados em C++23 Release (`205/205 ctest`, `37/37 SpriteUI.Upstream099`, `10/10 occlusion_test vulkan`) (arquivados em 29/12) | histórico de execução e auditoria encerrado |
| [087](087_BUG_384_DETERMINISMO_SCENE.md) e [105](105_FLOW_NARRATIVE_CODIGO_IGUAL_AO_PLAY.md) | `BUG-384` (cena sempre igual) e `BUG-411` (código do Narrative igual ao Play), fechados em 30/12 | provas dos dois consertos |
| [`flow/`](flow/) | Onze pareceres do Flow já entregues: 001, 003, 006 a 009, 011 a 013 e 016, e o diário 017 (criação do Pong 3D, registro de decisões) | citados pelos processos; os números são do Flow, não do Juiz |
| [`painter/`](painter/) | Nove planos do Painter já entregues: 001 a 009 (o 004 é a varredura de UI do editor, entregue em 26/12) | citados pelos processos; os números são do Painter, não do Juiz |

**Versões dos planos anteriores à reestruturação de 23/12/2026:** pasta [`planos_antes_2026-12-23/`](planos_antes_2026-12-23/). Só para consulta; valem os de `docs/planos/`.
