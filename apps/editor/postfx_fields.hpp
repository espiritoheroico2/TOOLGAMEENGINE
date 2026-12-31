// Lista unica dos ajustes numericos do pos-processamento que vao para o arquivo, para Settings e para o Inspector da camera.
// Campo novo entra so aqui. Os antigos (exposicao, contraste, tint...) continuam nos seus lugares.
#pragma once
#include "tool/core/json.hpp"
#include "tool/render/postfx.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace editor {

struct PostFxField {
  const char* key;         // nome no JSON
  const char* label;       // texto em ingles (chave da traducao)
  const char* tip;
  float lo, hi, neutral;
  float& (*at)(tool::PostFx&);
};

inline constexpr std::array<PostFxField, 18> kPostFxFields{{
  {"temperature", "Temperature", "Cools the image toward blue or warms it toward orange.", -1.f, 1.f, 0.f, [](tool::PostFx& p) -> float& { return p.grade.temperature; }},
  {"greenMagenta", "Green / magenta", "Corrects a green or magenta cast.", -1.f, 1.f, 0.f, [](tool::PostFx& p) -> float& { return p.grade.greenMagenta; }},
  {"liftR", "Shadows R", "Adds red to the dark areas.", -0.5f, 0.5f, 0.f, [](tool::PostFx& p) -> float& { return p.grade.lift[0]; }},
  {"liftG", "Shadows G", "Adds green to the dark areas.", -0.5f, 0.5f, 0.f, [](tool::PostFx& p) -> float& { return p.grade.lift[1]; }},
  {"liftB", "Shadows B", "Adds blue to the dark areas.", -0.5f, 0.5f, 0.f, [](tool::PostFx& p) -> float& { return p.grade.lift[2]; }},
  {"gammaR", "Midtones R", "Brightens or darkens red in the middle tones.", 0.2f, 3.f, 1.f, [](tool::PostFx& p) -> float& { return p.grade.gamma[0]; }},
  {"gammaG", "Midtones G", "Brightens or darkens green in the middle tones.", 0.2f, 3.f, 1.f, [](tool::PostFx& p) -> float& { return p.grade.gamma[1]; }},
  {"gammaB", "Midtones B", "Brightens or darkens blue in the middle tones.", 0.2f, 3.f, 1.f, [](tool::PostFx& p) -> float& { return p.grade.gamma[2]; }},
  {"gainR", "Highlights R", "Multiplies red, mostly seen in the bright areas.", 0.f, 3.f, 1.f, [](tool::PostFx& p) -> float& { return p.grade.gain[0]; }},
  {"gainG", "Highlights G", "Multiplies green, mostly seen in the bright areas.", 0.f, 3.f, 1.f, [](tool::PostFx& p) -> float& { return p.grade.gain[1]; }},
  {"gainB", "Highlights B", "Multiplies blue, mostly seen in the bright areas.", 0.f, 3.f, 1.f, [](tool::PostFx& p) -> float& { return p.grade.gain[2]; }},
  {"blackWhite", "Black and white", "Mixes the image with its grey version.", 0.f, 1.f, 0.f, [](tool::PostFx& p) -> float& { return p.bw; }},
  {"filterStrength", "Color filter strength", "How strongly the filter color multiplies the image.", 0.f, 1.f, 0.f, [](tool::PostFx& p) -> float& { return p.filterStrength; }},
  {"filterR", "Color filter R", "Red of the filter color.", 0.f, 1.f, 1.f, [](tool::PostFx& p) -> float& { return p.filterColor[0]; }},
  {"filterG", "Color filter G", "Green of the filter color.", 0.f, 1.f, 1.f, [](tool::PostFx& p) -> float& { return p.filterColor[1]; }},
  {"filterB", "Color filter B", "Blue of the filter color.", 0.f, 1.f, 1.f, [](tool::PostFx& p) -> float& { return p.filterColor[2]; }},
  {"chromatic", "Chromatic aberration", "Separates red and blue near the edges, like a lens.", 0.f, 1.f, 0.f, [](tool::PostFx& p) -> float& { return p.chromatic; }},
  {"grain", "Film grain", "Adds film noise to the image.", 0.f, 1.f, 0.f, [](tool::PostFx& p) -> float& { return p.grain; }},
}};

inline float postFxValue(const PostFxField& f, const tool::PostFx& p) { return f.at(const_cast<tool::PostFx&>(p)); }   // so leitura

// So o que saiu do neutro vai para o arquivo: cena antiga continua igual, byte a byte.
inline void writePostFxFields(tool::Json& o, const tool::PostFx& p) {
  for (const PostFxField& f : kPostFxFields)
    if (const float v = postFxValue(f, p); v != f.neutral) o.set(f.key, static_cast<double>(v));
}
inline void readPostFxFields(const tool::Json& o, tool::PostFx& p) {
  for (const PostFxField& f : kPostFxFields) {
    if (!o.has(f.key)) continue;
    const float v = static_cast<float>(o[f.key].asNumber(f.neutral));
    f.at(p) = std::isfinite(v) ? std::clamp(v, f.lo, f.hi) : f.neutral;
  }
}

}  // namespace editor
