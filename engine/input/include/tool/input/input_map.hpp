#pragma once

// Mapa de botoes puro (sem projeto/JSON/SDL): mapeia acoes e eixos para tool::InputSystem.
#include "tool/input/input.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace tool::input {

inline constexpr std::array<const char*, 15> kPadButtonNames = {
    "A / Cross (South)", "B / Circle (East)", "X / Square (West)", "Y / Triangle (North)",
    "Left bumper (LB)", "Right bumper (RB)", "Back / Select", "Start", "Guide",
    "Left stick press (L3)", "Right stick press (R3)", "D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right"};
inline constexpr std::array<const char*, 6> kPadAxisNames = {
    "Left stick X", "Left stick Y", "Right stick X", "Right stick Y", "Left trigger (LT)", "Right trigger (RT)"};

struct MapRow {
  char action[32] = "action";
  int kind = 0;            // 0 = botao, 1 = eixo
  int key = 0, keyNeg = 0; // codigos SDL_Scancode (0 = nenhum)
  int padButton = -1;      // 0..14 (tool::PadButton) ou -1
  int padAxis = -1;        // 0..5 (tool::PadAxis) ou -1
  bool padInvert = false;
};

struct Scheme {
  char name[24] = "Player 1";
  int pad = 0;             // qual gamepad (0..3) este mapa usa; -1 = so teclado
  std::vector<MapRow> rows;
};

inline constexpr std::size_t kMaxSchemes = 16;
inline constexpr std::size_t kMaxRows = 64;

class InputMapCore {
 public:
  std::vector<Scheme> schemes;

  static InputMapCore defaults() {
    InputMapCore m;
    Scheme s;
    auto btn = [](const char* n, int key, int pad) {
      MapRow r;
      std::snprintf(r.action, sizeof r.action, "%s", n);
      r.kind = 0; r.key = key; r.padButton = pad;
      return r;
    };
    auto axis = [](const char* n, int neg, int pos, int padAxis, bool inv) {
      MapRow r;
      std::snprintf(r.action, sizeof r.action, "%s", n);
      r.kind = 1; r.keyNeg = neg; r.key = pos; r.padAxis = padAxis; r.padInvert = inv;
      return r;
    };
    s.rows.push_back(btn("jump", 44, 0));
    s.rows.push_back(btn("fire", 224, 2));
    s.rows.push_back(axis("moveX", 4, 7, 0, false));
    s.rows.push_back(axis("moveY", 22, 26, 1, true));
    m.schemes.push_back(s);
    return m;
  }

  static std::string key(const Scheme& s, const MapRow& r, char sign = 0) {
    return std::string(s.name) + "/" + r.action + (sign ? std::string(1, sign) : std::string());
  }

  void apply(tool::InputSystem& in) {
    for (const auto& k : bound_) in.clearBindings(k);
    bound_.clear();
    for (const Scheme& s : schemes) {
      const std::uint8_t pad = static_cast<std::uint8_t>(s.pad < 0 ? 0 : s.pad);
      for (const MapRow& r : s.rows) {
        auto bindKey = [&](const std::string& k, int sc, float scale = 1.f) {
          if (sc > 0 && sc < static_cast<int>(tool::kMaxKeys)) {
            in.bind(k, {tool::DeviceKind::Key, static_cast<std::uint16_t>(sc), 0, scale});
            bound_.insert(k);
          }
        };
        if (r.kind == 0) {
          const std::string k = key(s, r);
          bindKey(k, r.key);
          if (s.pad >= 0 && r.padButton >= 0 && r.padButton < static_cast<int>(tool::PadButton::Count)) {
            in.bind(k, {tool::DeviceKind::PadButton, static_cast<std::uint16_t>(r.padButton), pad, 1.f});
            bound_.insert(k);
          }
        } else {
          const std::string kp = key(s, r, '+'), kn = key(s, r, '-');
          bindKey(kp, r.key);
          bindKey(kn, r.keyNeg);
          if (s.pad >= 0 && r.padAxis >= 0 && r.padAxis < static_cast<int>(tool::PadAxis::Count)) {
            in.bind(kp, {r.padInvert ? tool::DeviceKind::PadAxisNegative : tool::DeviceKind::PadAxisPositive, static_cast<std::uint16_t>(r.padAxis), pad, 1.f});
            in.bind(kn, {r.padInvert ? tool::DeviceKind::PadAxisPositive : tool::DeviceKind::PadAxisNegative, static_cast<std::uint16_t>(r.padAxis), pad, 1.f});
            bound_.insert(kp);
            bound_.insert(kn);
          }
        }
      }
    }
  }

  float axis(const tool::InputSystem& in, std::size_t scheme, const std::string& action) const {
    if (scheme >= schemes.size()) return 0.f;
    return in.value(std::string(schemes[scheme].name) + "/" + action + "+") - in.value(std::string(schemes[scheme].name) + "/" + action + "-");
  }
  bool down(const tool::InputSystem& in, std::size_t scheme, const std::string& action) const {
    return scheme < schemes.size() && in.down(std::string(schemes[scheme].name) + "/" + action);
  }
  bool pressed(const tool::InputSystem& in, std::size_t scheme, const std::string& action) const {
    return scheme < schemes.size() && in.pressed(std::string(schemes[scheme].name) + "/" + action);
  }

  struct Found { const Scheme* scheme = nullptr; const MapRow* row = nullptr; explicit operator bool() const { return row != nullptr; } };
  Found find(const std::string& name) const {
    for (const Scheme& s : schemes) {
      const std::string prefix = std::string(s.name) + "/";
      const bool full = name.rfind(prefix, 0) == 0;
      if (!full && &s != &schemes.front()) continue;
      const std::string action = full ? name.substr(prefix.size()) : name;
      for (const MapRow& r : s.rows) if (action == r.action) return {&s, &r};
    }
    return {};
  }

  bool read(const tool::InputSystem& in, const std::string& name, tool::ActionState& out) const {
    const Found f = find(name);
    if (!f) return false;
    if (f.row->kind == 0) { out = in.action(key(*f.scheme, *f.row)); return true; }
    const tool::ActionState p = in.action(key(*f.scheme, *f.row, '+')), n = in.action(key(*f.scheme, *f.row, '-'));
    out = {p.value - n.value, p.down || n.down, p.pressed || n.pressed, p.released || n.released};
    return true;
  }

  std::string screenKey(const std::string& name) const {
    if (const Found f = find(name)) return f.row->kind == 0 ? key(*f.scheme, *f.row) : std::string();
    const char sign = name.empty() ? '\0' : name.back();
    if (sign != '+' && sign != '-') return {};
    const Found f = find(name.substr(0, name.size() - 1));
    return f && f.row->kind == 1 ? key(*f.scheme, *f.row, sign) : std::string();
  }

  std::string names() const {
    std::string all;
    for (const Scheme& s : schemes) for (const MapRow& r : s.rows)
      all += (all.empty() ? "" : ", ") + (&s == &schemes.front() ? std::string() : std::string(s.name) + "/") + r.action;
    return all;
  }

 private:
  std::set<std::string> bound_;
};

}  // namespace tool::input
