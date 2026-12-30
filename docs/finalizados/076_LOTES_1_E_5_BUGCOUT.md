# Processo 076 — Planos Cirúrgicos `BUGCOUT` Lote 1 (RT Pontual) e Lote 5 (Higiene / Reconferência)

- **Data:** 28/12/2026
- **Autor:** Seeker-1 (somente leitura de código + plano `.md`; zero C++/HLSL/CMake alterado)
- **Destino:** Fila do **Juiz** (após o verde da build atual).
- **Regras:** todas as funções novas/alteradas `<= 80L` (Lei 34), `check_laws.py` = `pioras: 0`, `check_bindings.py` exit 0, `build_glsl.py --check` exit 0.

---

## 1. Lote 1 — Sombra RT de Luzes Pontuais (`BUG-012`, `BUG-013`, `BUG-014`, `BUG-015`)

### Confirmação no código atual (28/12/2026)
Todos os 4 bugs permanecem **CONFIRMADOS ABERTOS**:

| Bug | Estado real | Prova exata |
|---|---|---|
| `BUG-012` | Aberto | `assets/shaders/hlsl/rt_lightprism.hlsl:600`: `shadowSub += min(base * 0.88, contrib * 0.75);` (teto fixo de 75% e `base * 0.88` ignora energia real/cor do material). |
| `BUG-013` | Aberto | `assets/shaders/hlsl/rt_lightprism.hlsl:573-602`: subtrai sombra RT direto de `base` mesmo quando a luz já tem mapa de sombra ativo (dupla oclusão). |
| `BUG-014` | Aberto | `engine/render/src/gpu_renderer_rt_accel.cpp:477`: envia `rtLocalLightCount_` sem filtrar/flaggar `castShadow == false` por luz. |
| `BUG-015` | Aberto | `assets/shaders/hlsl/rt_lightprism.hlsl:573`: `const uint nLights = min((uint)(lightParams.x + 0.5), 32u);` (pega só as 32 primeiras, sem priorizar distância/intensidade). |

### Passos cirúrgicos (cada função `<= 80L`)
1. **`BUG-014` e `BUG-015` (origem CPU em `engine/render/src/gpu_renderer_rt_accel.cpp`):**
   - Extrair helper estático `selectTopRtLocalLights(...)` (`<= 50L`):
     - Filtra apenas luzes com `castShadow == true` (`BUG-014`).
     - Ordena por importância `intensity / max(distSq, 1.0f)` e seleciona até as 32 mais relevantes (`BUG-015`).
2. **`BUG-013` (dupla sombra):**
   - Codificar bit/flag `"hasShadowMap"` na estrutura enviada em `rtLightsBuf_` (ou pular luzes já cobertas por `pointStrip_[0..3]`) para que o passe RT só sombreie luzes **sem** mapa de sombra ativo.
3. **`BUG-012` (subtração física):**
   - Substituir o clamp arbitrário `min(base * 0.88, contrib * 0.75)` em `rt_lightprism.hlsl:600` pela contribuição direta ponderada pelo albedo/BRDF da superfície (clamp `0..1` somente para evitar negativar `base`).

### Testes de regressão
- **Sem GPU / Python (`tools/tests/`):** asserção de contrato em `rt_lightprism.hlsl` garantindo ausência de `contrib * 0.75` hardcoded e presença do filtro de importância.
- **Unitário C++ (`tests/test_render_lighting.cpp`):** testar `selectTopRtLocalLights` com 40 luzes (garantindo exclusão de `castShadow == false` e seleção das 32 mais importantes).
- **Verificadores finais:** `python tools/shaders/check_bindings.py`, `python tools/shaders/build_glsl.py --check`, `python tools/tests/check_engine_invariants.py`, `python tools/leis/check_laws.py`.

---

## 2. Lote 5 — Reconferência e Higiene (`BUG-059`, `BUG-061`, `BUG-064`, `BUG-066`, `BUG-052`)

| Bug | Estado verificado | Plano cirúrgico / Baixa |
|---|---|---|
| `BUG-059` | Reconferir (preset sem Diligent) | Rodar `cmake --preset dev` / build `TOOL_WITH_DILIGENT=OFF` (ou checar guards `#if TOOL_EDITOR_GPU` em `apps/editor/`). Corrigir qualquer `#include` sem guard. |
| `BUG-061` | **Guarda ativa em código** | `diligent_pipeline_cache.cpp:5-14` emite `TOOL-W175` se `storageNames + storageRWNames > 8` no Vulkan. Confirmar ausência de `TOOL-W175` no log de `gpu_window_smoke_vulkan` e dar **baixa**. |
| `BUG-064` | Reconferir (`X4000` HLSL) | Varrer logs de compilação FXC/DXC por `warning X4000`; inicializar variáveis de saída/locais nos `.hlsl` afetados (0 avisos X4000). |
| `BUG-066` | Aberto (`gpu_renderer_end_passes.cpp:255,299`) | Céu é desenhado em `color_` (`lit`), fora de `glow_`, e passa por `Karis Average` (`bloom.hlsl:37`). Confirmar paridade CPU↔GPU definindo contrato único: ou o sol/céu HDR acima do limiar entra no `BloomThreshold` em ambos, ou documentar limiar HDR em `bloom.hlsl`. |
| `BUG-052` | Parcial (formas de colisão) | Conferir mapeamento de `Cylinder`, `Cone`, `Capsule` e prismas no editor para os shapes nativos da Newtoon (`newtoon_shape_hull` / `capsule` / `cylinder`) em vez de cair em `Box`. |

### Critérios de aceite
- Zero `warning X4000` nos shaders ativos (`BUG-064`).
- Zero `TOOL-W175` nos logs Vulkan (`BUG-061`).
- `check_laws.py` = `pioras: 0`, `check_bindings.py` exit 0, `build_glsl.py --check` exit 0, `check_engine_invariants.py` exit 0.
- `tool_tests` (incl. `test_render_lighting.cpp`) e `gpu_test` verdes.
