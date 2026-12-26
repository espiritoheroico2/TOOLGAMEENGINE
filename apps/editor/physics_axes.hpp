#pragma once

// Eixos travados dos corpos (PhysicsComp e RigidBody2DComp): nomes e leitura da cena. Os bits sao os da Newtoon.
// Na cena: "lockedAxes": "positionZ,rotationX". A caixa antiga "freezeRotation" vale pelos tres de rotacao.

#include "tool/core/json.hpp"
#include "tool/physics/newtoon_types.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace editor::physics_axes {

inline constexpr std::array<const char*, 6> kNames{"positionX", "positionY", "positionZ", "rotationX", "rotationY", "rotationZ"};
// No 2D so existem andar em X e Y e girar em torno do Z.
inline constexpr std::uint8_t kAll3D = Newtoon::kLockPosition | Newtoon::kLockRotation;
inline constexpr std::uint8_t kAll2D = Newtoon::kLockPositionX | Newtoon::kLockPositionY | Newtoon::kLockRotationZ;

inline std::string toText(std::uint8_t locks) {
  std::string out;
  for (std::size_t i = 0; i < kNames.size(); ++i)
    if (locks & (1u << i)) out += (out.empty() ? "" : ",") + std::string(kNames[i]);
  return out;
}

// Nome desconhecido e ignorado; `allowed` tira o que nao existe naquele tipo de corpo.
inline std::uint8_t fromText(std::string_view text, std::uint8_t allowed) {
  std::uint8_t locks = 0;
  while (!text.empty()) {
    const std::size_t cut = text.find(',');
    const std::string_view name = text.substr(0, cut);
    for (std::size_t i = 0; i < kNames.size(); ++i)
      if (name == kNames[i]) locks = static_cast<std::uint8_t>(locks | (1u << i));
    text = cut == std::string_view::npos ? std::string_view{} : text.substr(cut + 1);
  }
  return locks & allowed;
}

inline std::uint8_t read(const tool::Json& o, std::uint8_t allowed) {
  if (o.has("lockedAxes")) return fromText(o["lockedAxes"].asString(), allowed);
  const bool old = o.has("freezeRotation") && o["freezeRotation"].asBool(false);
  return old ? static_cast<std::uint8_t>(Newtoon::kLockRotation & allowed) : std::uint8_t{0};
}

}  // namespace editor::physics_axes
