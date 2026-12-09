#pragma once

// Mola para valores animados (escalar). Com dampingRatio 1 e criticamente amortecida: chega ao alvo sem
// overshoot; abaixo de 1 oscila; acima de 1 fica lenta. Estado POD, sem alocacao; uma instancia por valor.
// Nao e thread-safe por instancia (ver docs/THREAD_SAFETY.md).

namespace ToolEngine::SpriteUi::Animation {

struct SpringParams {
    float frequency = 8.0f;    // Frequencia natural em rad/s (maior = mais rapida). Clampada em [0, 200].
    float dampingRatio = 1.0f; // 1 = critica. Clampada em [0, 20].
};

struct SpringState {
    float value = 0.0f;
    float velocity = 0.0f;

    // Avanca dt segundos em direcao a target. dt maior que 1/30 s e limitado (um engasgo de 1 s nao
    // diverge) e integrado em subpassos fixos. dt <= 0 nao faz nada e devolve true.
    // Entrada nao finita devolve false e nao altera o estado; se o proprio estado estiver corrompido
    // ele e zerado.
    [[nodiscard]] bool Step(float target, float dt, const SpringParams& params = {}) noexcept;
};

} // namespace ToolEngine::SpriteUi::Animation
