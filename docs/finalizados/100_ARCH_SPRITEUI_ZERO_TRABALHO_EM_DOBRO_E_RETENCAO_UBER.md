# Processo 100 — Architech: Eliminar Trabalho em Dobro no `FramePacket` (`SpriteUI`) e Ativar Retenção no `UiGpuBackend` (Uber-SDF)

- **Status:** `CONCLUÍDO` (2026-12-30 — arquivado em `docs/finalizados/`)
- **Evidências de fechamento (C++23 Release):** `ctest` **207 / 207 (100%)** (`Editor.UiRetainedUber` `0.03s`, `editor_selftest` `1.651/1.651` em `67.54s`, `window_api_switch`, 18/18 GPU tests verdes).
- **Prioridade:** `P1` (Performance UI — Lei 1 e Lei 2 do Architech + Timing Budget `<= 1 ms` da Trilogia UI/UX)
- **Origem:** `docs/arch/ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md` (Seções 3.2, 5.2, 7, 8 — Etapas E1 e E2)

---

## 1. Objetivo e Ganho Mensurável

Eliminar dois trabalhos em dobro diretos na Corda A (UI/Frame):
1. `RenderExtractor::BuildInto()` preenche simultaneamente `packet.instances` (`SpriteInstanceGPU`, 64 B/item) **e** `packet.uberPrimitives` (`UIPrimitiveGPU`, 128 B/item) mesmo quando o consumidor só lê um dos formatos.
2. `UiGpuBackend::drawPacket()` desliga `retain_` quando `uberReady_ == true` e limpa/reconstrói `uberPrims_` do zero a cada frame para todos os 18+ painéis.

**Ganho esperado mensurável:**
- **-40% a -55%** de escritas de memória CPU durante a extração de `FramePacket` por frame.
- Queda mensurável de `Zone::Ui` (e `ui:packets (total)` no `spikes.log`) em quadros com painéis parados, aproximando a UI do editor do orçamento `<= 1 ms` (Trilogia UI/UX Livro 1 Cap. 6).

---

## 2. Provas no Código (`arquivo:linha`)

- `third_party/SpriteUi/src/Rendering/DrawList.cpp:150-290` — `RenderExtractor::BuildInto()` limpa e preenche **ambos** `packet.instances` e `packet.uberPrimitives` + `packet.clipVolumes` em toda chamada.
- `apps/editor/ui_gpu_backend.hpp:159-165` — `UiGpuBackend::beginFrame()` chama `uberPrims_.clear()` todo frame.
- `apps/editor/ui_gpu_backend.hpp:183` — `const bool retain = !uberReady_ && retain_.enabled() && packet.instances.size() >= kRetainMinInstances;` desliga explicitamente a retenção no caminho Uber-SDF (o caminho padrão GPU!).
- `apps/editor/spriteui_host.hpp:171-172` — `SpriteUiSdlRenderer::draw()` encaminha direto para `drawGpu(packet)` sem cache por painel.

---

## 3. Receita Passo a Passo (Etapas Pequenas, `<= 80L`/função — Leis 13, 15, 16, 34)

### Etapa 1 — Modo de Extração Seletivo na `SpriteUI` (`third_party/SpriteUi/`)
1. Em `third_party/SpriteUi/include/SpriteUi/Rendering/DrawList.hpp`, adicionar enum leve:
   ```cpp
   enum class ExtractionTarget : std::uint8_t { Both = 0, LegacyInstances = 1, UberPrimitives = 2 };
   ```
   e parâmetro opcional `ExtractionTarget target = ExtractionTarget::Both` em `RenderExtractor::BuildInto(...)` (100% retrocompatível com testes e consumidores atuais).
2. Em `third_party/SpriteUi/src/Rendering/DrawList.cpp`, pular a escrita em `packet.instances` quando `target == ExtractionTarget::UberPrimitives` e pular `packet.uberPrimitives`/`clipVolumes` quando `target == ExtractionTarget::LegacyInstances`, ajustando `IsFramePacketValid()` para aceitar pacotes `UberPrimitives`-only (`instances.empty() && !uberPrimitives.empty()`).
3. Respeitar limite `<= 80L` por função (extrair helper `emitItemLegacy` / `emitItemUber` se necessário).

### Etapa 2 — Retenção por Painel no Caminho Uber-SDF (`apps/editor/`)
1. Em `apps/editor/ui_retained_cache.hpp`, adicionar `UberEntry { std::vector<SR::UIPrimitiveGPU> prims; std::vector<SR::ClipVolumeGPU> clips; std::vector<UberDraw> draws; }` (ou template sobre o tipo de entrada) com mesmo limite LRU.
2. Em `apps/editor/ui_gpu_backend.hpp`, habilitar o cache retido também em `drawPacketUber(packet)` quando `retain_.enabled() && !devFlags().uiRetainOff`:
   - Chave = hash do `FramePacket` + `scaleX_/scaleY_` + `pxW_/pxH_` + geração das texturas resolvidas dos batches (mesma lógica já testada no caminho clássico em L184-208).
   - Em acerto de cache: copia `e->prims` e remapeia apenas o índice base de `clipVolumes` e `draws` em `O(n)` contíguo sem recomputar transformações/clips/tint.
3. Manter `TOOL_UI_RETAIN=0` desligando o cache para comparação A/B determinística.

---

## 4. Testes Automatizados e Validação

1. **Antes da build (Python):** `python tools/tests/check_engine_invariants.py` e `python tools/leis/check_laws.py`.
2. **Testes unitários CPU (SpriteUI + Editor):**
   - Novo teste em `third_party/SpriteUi/tests/` validando `ExtractionTarget::LegacyInstances`, `UberPrimitives` e `Both` (mesmos `DrawBatch`es, `IsFramePacketValid == true`, vetor não-escolhido vazio).
   - Teste CPU em `apps/editor/tests/` validando `UberEntry` hit/miss e invalidação em mudança de `scaleX_/scaleY_`.
3. **Medição A/B (GPU):** Comparar `tool_editor --frames 120` com `TOOL_UI_RETAIN=1` vs `TOOL_UI_RETAIN=0` verificando `Zone::Ui` (ms) e `retainHits() > 0` sem divergência visual (`--screenshot-tab`).

## 5. Rollback

- Reverter parâmetro default para `ExtractionTarget::Both` e desligar retenção Uber via `TOOL_UI_RETAIN=0` (flag já existente em `ui_gpu_backend.hpp:35`).
