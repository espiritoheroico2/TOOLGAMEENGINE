#pragma once
// Conversao entre frequencia e nota. MIDI 69 = La4 = 440 Hz; a parte fracionaria sao os centesimos.
#include <cmath>

namespace pss {

inline float midiToHz(float midi, float a4 = 440.0f) noexcept { return a4 * std::exp2((midi - 69.0f) / 12.0f); }
inline float hzToMidi(float hz, float a4 = 440.0f) noexcept { return 69.0f + 12.0f * std::log2(hz / a4); }
inline float centsBetween(float hz, float refHz) noexcept { return 1200.0f * std::log2(hz / refHz); }

struct NoteName {
    const char* name; // "La#"
    int octave;       // convencao em que o La de 440 Hz e o La4
};
inline NoteName noteName(int midi) noexcept {
    constexpr const char* names[12] = {"Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"};
    const int pc = ((midi % 12) + 12) % 12;
    return {names[pc], (midi - pc) / 12 - 1};
}

} // namespace pss
