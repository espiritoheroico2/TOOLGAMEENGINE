# Livro do Architech (Arch)

Registro oficial das análises arquiteturais, cordas traçadas, diagramas UML e descobertas vivas da **MGE — Malus Game Engine (ToolEngine)**.

- **Agente:** `.claude/agents/arch.md`
- **Documento vivo de descobertas e lacunas:** `docs/arch/DESCOBERTAS.md`
- **Consolidado de diagramas UML (Mermaid):** `docs/arch/DIAGRAMAS_UML_ARCHITECH.md`
- **Método:** Estratégia da Corda (Fonte → Fim) + 12 Leis Próprias + 140 Leis de Engenharia (`docs/140_LEIS_DE_ENGENHARIA.md`)
- **Referência UI/UX (quando aplicável):** `docs/LIVROS UI E UX com imagens/`

## Resumo Consolidado das Auditorias (2026-12-30)

| Subsistema | Nota | Principais Achados e Ondas Geradas |
|---|---:|---|
| **Editor (`apps/editor/`)** | **6.5 / 10** | God Object (`editor_state.hpp` 1.193L), ~5k LOC de runtime presos no editor, JSON snapshot em Play/Stop (`102`), `emSyncScene()` 644L (`102`), PCH volátil (`103`). |
| **`SpriteUI` (`third_party/SpriteUi/`)** | **8.4 / 10** | Isolamento perfeito (`0` deps engine/editor), apenas 4 funções > 80L; dupla emissão no `FramePacket` + retenção Uber-SDF (`100`) e 9+ módulos ignorados pelo Editor. |
| **Núcleo, ECS, Assets, Áudio e Partículas** | **8.1 / 10** | `World`/`ChangeTracker` e `PrincipiaSound` sólidos; 2 sistemas de partículas paralelos (`035`). |
| **Física (`Newtoon` + Ponte)** | **8.8 / 10** | `Newtoon` 9.1/10 (só 1 função > 80L); guarda de sono em `stepPhysics2D()` concluída em `103`. |
| **Render, LightPrism, RenderGraph e RHI** | **8.0 / 10** | GPU-driven + DDGI 2.0 + PSO/bytecode cache maduros; aliasing de RTs transientes via `RenderGraph` concluído em `101`. |
| **CI, Build e Automação** | **7.4 / 10** | 9 checks estáticos Python; PCH estável + CI cobrindo `tool_editor` concluídos em `103`; faltam ASan/multi-backend no CI (`L-07`). |

## Análises, Diagramas e Registros

| Data | Área / Processo | Documento | Status |
|---|---|---|---|
| 2026-12-29 | Criação do agente Architech (`arch`) | `.claude/agents/arch.md` | Ativo |
| 2026-12-30 | Arquitetura do Editor (`apps/editor/`) e `SpriteUI` (`third_party/SpriteUi/`) | `docs/arch/ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md` | Concluída |
| 2026-12-30 | Arquitetura Completa da Engine (Núcleo, Física, Render/LightPrism/RHI, CI/Build) + Processos `100`–`103` | `docs/arch/ANALISE_ARQUITETURA_COMPLETA_ENGINE.md` | Concluída |
| 2026-12-30 | Consolidado de Diagramas UML da Engine, Editor e `SpriteUI` (Mermaid) | `docs/arch/DIAGRAMAS_UML_ARCHITECH.md` | Ativo |
| 2026-12-30 | Descobertas Arquiteturais e Lacunas de Recursos/Inovações (documento vivo) | `docs/arch/DESCOBERTAS.md` | Vivo |
| 2026-12-30 | Sintaxe intuitiva (processo `113`): camadas, ABI 14–18, segurança, catálogo script/Narrative/MCP e etapas | `docs/arch/020_SINTAXE_INTUITIVA_ARQUITETURA.md` | Proposta v2, sem código; aguarda Painter, Seeker, Juiz e João |
| 2026-12-31 | Novo cargo: guardião dos documentos (índice, README, BOOK, Engine Book e arquivamento) | `.claude/agents/arch.md` | Ativo; primeira tarefa: revisar a atualização de 31/12 |
| 2026-12-31 | Multidão a partir de um molde (1 objeto, N cópias; nome único, script, LOD de agente) | `docs/arch/025_MULTIDAO_A_PARTIR_DE_UM_MOLDE.md` | Proposta, sem código; etapas E0–E7 |
| 2026-12-31 | Horda modular e nível de detalhe (nível de importância por entidade, componentes que decidem por nível, junção de malha de longe, ordem de uma build) | `docs/arch/027_HORDA_MODULAR_E_NIVEL_DE_DETALHE.md` | Proposta, sem código; 3 correções ao DESCOBERTAS; medição pendente (lote L0) |
| 2026-12-31 | Rastro em fita (ribbon) para fumaça de cano, luz e rastros: modo do efeito, pass próprio, presets, etapas R0–R7 | `docs/arch/026_RASTRO_EM_FITA.md` | Proposta, sem código; não medido |
| 2026-12-31 | Enxugamento dos documentos: classificação de 120 docs, sete `ATIVOS_<AREA>.md` e `ARQUIVAR.txt` (lista, não executada) | `docs/planos/ATIVOS_*.md`, `docs/planos/ARQUIVAR.txt` | Feito na bancada; falta o João conferir a lista antes de arquivar |
