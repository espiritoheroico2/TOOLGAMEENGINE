# Processo 084 — Plano Cirúrgico `PN-13` (Effect Box / Efx Area) e `PN-17` (Animações Nativas SpriteUI)

- **Data:** 28/12/2026
- **Autor:** Seeker-1 · **Status:** **EXECUTADO E ENTREGUE (Juiz)** — aguarda build/ctest (`7/7` verificadores estáticos verdes).
- **Referência direta:** `docs/planos/20_IDEIAS_PROJECAO_E_SOMBRAS.md` (Efx Area) e `third_party/SpriteUi/include/SpriteUi/Animation/`.
- **Regras:** `third_party/SpriteUi/` 100% standalone (Leis 15/16), funções novas/alteradas `<= 80L` (Lei 34), `check_laws.py` = `pioras: 0`, `check_translations.py` = `0 sem traducao`.

---

## 1. `PN-13` — Caixa de Efeitos (`EffectBoxComp` / Efx Area)
- **Modelo de dados (`apps/editor/components.hpp` + `engine/scene/include/tool/scene/effect_box.hpp`):**
  - Struct pura `EffectBoxComp` (sem GPU/SDL):
    - `enum class Shape : u8 { Box, Sphere, Global };`
    - `Vec3 halfExtents{5.f, 3.f, 5.f};` / `float radius = 5.f;`
    - `float blendDistance = 1.5f;` (transição suave na borda, evitando pop visual)
    - `int priority = 0;` (maior prioridade vence em sobreposição)
    - Overrides opcionais com flags `bool`: `overridePostFx`, `overrideFog`, `overrideReverb`, `overrideParticles` (+ respectivos valores: exposição/saturação, densidade/cor de neblina, `reverbWet`/`reverbRoomSize`, multiplicador de partículas).
- **Cálculo espacial puro (`engine/scene/include/tool/scene/effect_box.hpp`, funções `<= 40L`):**
  - `float evaluateWeight(const EffectBoxComp& b, const Vec3& center, const Vec3& samplePos) noexcept`:
    - `Shape::Global` → `1.0f`.
    - `Shape::Sphere` → distância ao centro; `1.0f` dentro de `radius`, fade linear em `[radius, radius + blendDistance]`, `0.0f` fora (clamp `[0, 1]`, seguro para `blendDistance == 0` e `NaN`).
    - `Shape::Box` → distância assinada à AABB local (`max(0, |p - c| - halfExtents)`); mesma rampa de `blendDistance`.
- **Integração no editor:**
  - `apps/editor/inspector_panel_components.cpp`: bloco `Effect Box` com forma, dimensões, `blendDistance`, `priority` e toggles de override.
  - `apps/editor/editor_scene_file.cpp`: serialização JSON backward-compatible (Lei 17/134 — cenas antigas sem `EffectBoxComp` carregam idênticas).
  - `apps/editor/editor_render_scene.cpp` / `audio`: avalia peso das caixas ordenadas por `priority` na posição da câmera (efeitos visuais) e do listener (reverb de áudio).
  - Regra de compatibilidade do Plano 20: **"effects inside Efx Area"** nasce desligado em cenas antigas (nunca apaga efeitos existentes).
- **Teste unitário CPU-only (`tests/test_effect_box.cpp` ou em `tests/test_scene.cpp`):**
  - Dentro da AABB/esfera → peso `1.0f`.
  - No meio de `blendDistance` → peso `0.5f`.
  - Fora → peso `0.0f`.
  - `blendDistance == 0` e entradas `NaN` → resultado finito em `[0, 1]`.
  - Sobreposição de duas caixas com prioridades distintas → maior prioridade prevalece.

---

## 2. `PN-17` — Animações Nativas Extensíveis no `SpriteUI`
- **Fronteira (Leis 15/16):** todo o núcleo vive em `third_party/SpriteUi/` (já possui `include/SpriteUi/Animation/`), **zero** dependência de `engine/` ou `apps/editor/`.
- **Arquitetura extensível (`third_party/SpriteUi/include/SpriteUi/Animation/AnimRegistry.hpp`, funções `<= 50L`):**
  - Interface leve `IElementAnimator` (ou struct de callback + estado) com `apply(AnimState& out, float tNorm, float strength)`:
    - `tNorm` em `[0, 1]` após easing (`Linear`, `EaseInOut`, `EaseOutBack`).
    - Saída `AnimState`: `offsetX`, `offsetY`, `scaleX`, `scaleY`, `rotationRad`, `opacity`.
  - Registro `AnimRegistry` com **5 animadores nativos embutidos**:
    1. `Fade` (interpola `opacity` `0 → 1` ou `1 → 0`)
    2. `ScalePulse` (pulso senoidal suave de `scaleX`/`scaleY`)
    3. `Shake` (oscilação amortecida de `offsetX`/`offsetY`)
    4. `Rotate` (rotação contínua ou arco em radianos)
    5. `Slide` (deslocamento linear/eased até a posição final)
  - Suporte a `registerCustom(name, fn)` para novos animadores sem modificar o núcleo.
- **Integração no editor (somente leitura do `SpriteUi`):** expor seletor de animação opcional nos elementos do Canvas (`apps/editor/inspector_panel_components.cpp`).
- **Testes standalone (sem janela, sem GPU):**
  - `third_party/SpriteUi/tests/test_anim_registry.cpp` (registrado no CTest do `SpriteUi`): validar os 5 animadores nativos em `t = 0`, `0.5`, `1.0`, registro/chamada de animador customizado, `t` fora da faixa (`-1`, `2`, `NaN`) clampado de forma segura e zero crash em nome inexistente.

---

## Verificadores finais e critérios de aceite
1. `python tools/leis/check_laws.py` → `pioras: 0`.
2. `python tools/editor/check_include_cycles.py` → `0 ciclos`.
3. `python tools/editor/check_translations.py` → `0 sem traducao`.
4. `python tools/tests/check_engine_invariants.py` → `exit 0`.
5. Testes CPU-only de `EffectBox` e `SpriteUi::AnimRegistry` 100% verdes.
