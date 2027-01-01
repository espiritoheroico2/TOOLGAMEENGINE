#pragma once

// Estilo e reticulas de um elemento do Canvas <-> JSON. So grava o que o elemento usa: cena antiga nao muda.

#include "scene_json.hpp"
#include "SpriteUi/Elements/Reticle.hpp"
#include "SpriteUi/Widgets/ControlSkin.hpp"

#include <algorithm>
#include <string>

namespace editor::canvas_hud_json {

using Set = ToolEngine::SpriteUi::Elements::ReticleSet;
using Spec = ToolEngine::SpriteUi::Elements::ReticleSpec;
inline constexpr int kSkins = static_cast<int>(ToolEngine::SpriteUi::Widgets::ControlSkin::Count);
inline constexpr int kPatterns = static_cast<int>(ToolEngine::SpriteUi::Elements::ReticlePattern::Count);

// Campos numericos da reticula, com os limites do arquivo. Uma lista so para gravar e ler.
struct Field { const char* key; float Spec::*value; float low, high; };
inline constexpr Field kFields[] = {
    {"size", &Spec::size, 0.f, 2000.f},      {"gap", &Spec::gap, 0.f, 1000.f},         {"thickness", &Spec::thickness, 0.5f, 100.f},
    {"dot", &Spec::dot, 0.f, 200.f},         {"outline", &Spec::outline, 0.f, 50.f},   {"openMove", &Spec::openMove, 0.f, 500.f},
    {"openAir", &Spec::openAir, 0.f, 500.f}, {"openFire", &Spec::openFire, 0.f, 500.f}, {"openMax", &Spec::openMax, 0.f, 1000.f},
    {"closeSpeed", &Spec::closeSpeed, 0.1f, 100.f}, {"aimScale", &Spec::aimScale, 0.f, 4.f}};

inline tool::Json write(const Set& set) {
  tool::Json out = tool::Json::object(), list = tool::Json::array();
  for (const Spec& s : set.items) {
    tool::Json q = tool::Json::object();
    q.set("name", s.name); q.set("pattern", static_cast<double>(s.pattern));
    for (const Field& f : kFields) q.set(f.key, static_cast<double>(s.*f.value));
    q.set("color", ser::vec(s.color, 4)); q.set("outlineColor", ser::vec(s.outlineColor, 4)); q.set("hideOnAim", s.hideOnAim);
    list.push(q);
  }
  out.set("active", static_cast<double>(set.active));
  out.set("items", list);
  return out;
}

inline void read(const tool::Json& in, Set& set) {
  set = {};
  for (const auto& q : in["items"].items()) {
    Spec s;
    if (const std::string name = q["name"].asString(); !name.empty()) s.name = name;
    s.pattern = static_cast<ToolEngine::SpriteUi::Elements::ReticlePattern>(std::clamp(static_cast<int>(ser::num(q, "pattern", 0.f)), 0, kPatterns - 1));
    for (const Field& f : kFields) s.*f.value = ser::clampNum(q, f.key, s.*f.value, f.low, f.high);
    ser::readVec(q["color"], s.color, 4); ser::readVec(q["outlineColor"], s.outlineColor, 4);
    s.hideOnAim = ser::flag(q, "hideOnAim", false);
    if (set.Add(std::move(s)) < 0) break;
  }
  set.active = std::clamp(static_cast<int>(ser::num(in, "active", 0.f)), -1, static_cast<int>(set.items.size()) - 1);
}

}  // namespace editor::canvas_hud_json
