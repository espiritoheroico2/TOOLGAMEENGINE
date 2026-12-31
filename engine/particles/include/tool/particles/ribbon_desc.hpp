// Rastro em fita: o corpo do efeito e uma faixa continua que segue o objeto (JSON "mesh": "ribbon", bloco "ribbon").
#pragma once
#include <algorithm>

#include "tool/core/json.hpp"
#include "tool/core/types.hpp"

namespace tool::particles {

struct RibbonDesc {
  f32 life = 1.2f;       // segundos ate cada trecho sumir
  f32 width = 0.05f;     // metros, no trecho novo
  f32 widthEnd = 0.2f;   // metros, no trecho velho
  f32 rise = 0.0f;       // m/s para cima (fumaca sobe)
  f32 wave = 0.0f;       // m/s para os lados, crescendo com a idade
  i32 points = 48;       // dobras da fita: mais = curva mais lisa
};
inline constexpr i32 kMinRibbonPoints = 4, kMaxRibbonPoints = 256;

namespace detail {
inline void readRibbon(const Json& j, RibbonDesc& r) {
  const auto get = [&j](const char* key, f32& v, f32 lo, f32 hi) {
    if (j[key].isNumber()) v = std::clamp(static_cast<f32>(j[key].asNumber()), lo, hi);
  };
  get("life", r.life, 0.05f, 60.0f);
  get("width", r.width, 0.0f, 50.0f);
  get("widthEnd", r.widthEnd, 0.0f, 50.0f);
  get("rise", r.rise, -50.0f, 50.0f);
  get("wave", r.wave, 0.0f, 50.0f);
  f32 points = static_cast<f32>(r.points);
  get("points", points, static_cast<f32>(kMinRibbonPoints), static_cast<f32>(kMaxRibbonPoints));
  r.points = static_cast<i32>(points);
}
inline Json writeRibbon(const RibbonDesc& r) {
  Json j = Json::object();
  j.set("life", static_cast<double>(r.life));
  j.set("width", static_cast<double>(r.width));
  j.set("widthEnd", static_cast<double>(r.widthEnd));
  j.set("rise", static_cast<double>(r.rise));
  j.set("wave", static_cast<double>(r.wave));
  j.set("points", static_cast<double>(r.points));
  return j;
}
}  // namespace detail

}  // namespace tool::particles
