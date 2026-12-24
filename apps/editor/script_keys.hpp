// script_keys.hpp - Nomes das teclas que os scripts usam em keyDown/keyPressed. Lista unica: a leitura do teclado, o
// verificador de scripts e o teste da Ajuda saem daqui.
#pragma once

#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>

namespace editor {

// `scancode` e o numero da tecla no SDL (posicao fisica no teclado). Este arquivo nao inclui o SDL porque o verificador
// e testado sem ele; editor_scripts.cpp confere os numeros na compilacao.
struct ScriptKey { const char* name; int scancode; };

inline constexpr ScriptKey kScriptKeys[] = {
  {"A", 4}, {"B", 5}, {"C", 6}, {"D", 7}, {"E", 8}, {"F", 9}, {"G", 10}, {"H", 11}, {"I", 12}, {"J", 13}, {"K", 14}, {"L", 15}, {"M", 16},
  {"N", 17}, {"O", 18}, {"P", 19}, {"Q", 20}, {"R", 21}, {"S", 22}, {"T", 23}, {"U", 24}, {"V", 25}, {"W", 26}, {"X", 27}, {"Y", 28}, {"Z", 29},
  {"1", 30}, {"2", 31}, {"3", 32}, {"4", 33}, {"5", 34}, {"6", 35}, {"7", 36}, {"8", 37}, {"9", 38}, {"0", 39},
  {"Enter", 40}, {"Escape", 41}, {"Backspace", 42}, {"Tab", 43}, {"Space", 44},
  {"Minus", 45}, {"Equals", 46}, {"LeftBracket", 47}, {"RightBracket", 48}, {"Backslash", 49}, {"Semicolon", 51}, {"Apostrophe", 52},
  {"Grave", 53}, {"Comma", 54}, {"Period", 55}, {"Slash", 56}, {"CapsLock", 57},
  {"F1", 58}, {"F2", 59}, {"F3", 60}, {"F4", 61}, {"F5", 62}, {"F6", 63}, {"F7", 64}, {"F8", 65}, {"F9", 66}, {"F10", 67}, {"F11", 68}, {"F12", 69},
  {"Insert", 73}, {"Home", 74}, {"PageUp", 75}, {"Delete", 76}, {"End", 77}, {"PageDown", 78},
  {"Right", 79}, {"Left", 80}, {"Down", 81}, {"Up", 82},
  {"KpDivide", 84}, {"KpMultiply", 85}, {"KpMinus", 86}, {"KpPlus", 87}, {"KpEnter", 88},
  {"Kp1", 89}, {"Kp2", 90}, {"Kp3", 91}, {"Kp4", 92}, {"Kp5", 93}, {"Kp6", 94}, {"Kp7", 95}, {"Kp8", 96}, {"Kp9", 97}, {"Kp0", 98}, {"KpPeriod", 99},
  // Os dois lados do teclado respondem pelo mesmo nome.
  {"Ctrl", 224}, {"Shift", 225}, {"Alt", 226}, {"Ctrl", 228}, {"Shift", 229}, {"Alt", 230},
};
inline constexpr const char* kScriptMouseKeys[] = {"Mouse0", "Mouse1", "Mouse2"};   // esquerdo, meio, direito

// Compara nomes sem diferenciar maiusculas: "w" e "W" sao a mesma tecla.
inline bool sameKeyName(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
  for (std::size_t i = 0; i < a.size(); ++i) if (low(a[i]) != low(b[i])) return false;
  return true;
}

inline bool isScriptKey(std::string_view name) {
  for (const ScriptKey& k : kScriptKeys) if (sameKeyName(k.name, name)) return true;
  for (const char* m : kScriptMouseKeys) if (sameKeyName(m, name)) return true;
  return false;
}

// Todos os nomes, sem repetir, separados por `sep`.
inline std::string scriptKeyList(const char* sep, const char* quote = "") {
  std::string out;
  const auto add = [&](const char* n) { if (!out.empty()) out += sep; out += quote; out += n; out += quote; };
  for (std::size_t i = 0; i < std::size(kScriptKeys); ++i) {
    bool repeated = false;
    for (std::size_t j = 0; j < i; ++j) repeated = repeated || sameKeyName(kScriptKeys[j].name, kScriptKeys[i].name);
    if (!repeated) add(kScriptKeys[i].name);
  }
  for (const char* m : kScriptMouseKeys) add(m);
  return out;
}

}  // namespace editor
