#pragma once
// ToolEngine Editor - MAPA DE BOTOES (Project/input_map.json): nucleo puro em tool/input/input_map.hpp + serializacao JSON/disco.
#include "project.hpp"
#include "tool/input/input_map.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace editor {

using tool::input::kPadButtonNames;
using tool::input::kPadAxisNames;
using tool::input::MapRow;
using tool::input::Scheme;
using tool::input::kMaxSchemes;
using tool::input::kMaxRows;

class InputMap : public tool::input::InputMapCore {
 public:
  static InputMap defaults() {
    InputMap m;
    m.schemes = tool::input::InputMapCore::defaults().schemes;
    return m;
  }

  tool::Json toJson() const {
    tool::Json root = tool::Json::object(), arr = tool::Json::array();
    for (const Scheme& s : schemes) {
      tool::Json o = tool::Json::object(), rows = tool::Json::array();
      o.set("name", std::string(s.name)); o.set("pad", s.pad);
      for (const MapRow& r : s.rows) {
        tool::Json q = tool::Json::object();
        q.set("action", std::string(r.action)); q.set("kind", r.kind); q.set("key", r.key); q.set("keyNeg", r.keyNeg);
        q.set("padButton", r.padButton); q.set("padAxis", r.padAxis); q.set("padInvert", r.padInvert); rows.push(q);
      }
      o.set("actions", rows); arr.push(o);
    }
    root.set("version", 1); root.set("schemes", arr); return root;
  }

  bool fromJson(const tool::Json& j) {
    if (!j.isObject()) return false;
    std::vector<Scheme> out;
    for (auto& o : j["schemes"].items()) {
      if (out.size() >= kMaxSchemes || !o.isObject()) break;
      Scheme s; ser::copyStr(s.name, sizeof s.name, o["name"].asString().empty() ? "Player" : o["name"].asString());
      s.pad = std::clamp(static_cast<int>(o["pad"].asNumber(0)), -1, 3);
      for (auto& q : o["actions"].items()) {
        if (s.rows.size() >= kMaxRows || !q.isObject()) break;
        MapRow r; ser::copyStr(r.action, sizeof r.action, q["action"].asString().empty() ? "action" : q["action"].asString());
        r.kind = std::clamp(static_cast<int>(q["kind"].asNumber(0)), 0, 1);
        r.key = std::clamp(static_cast<int>(q["key"].asNumber(0)), 0, static_cast<int>(tool::kMaxKeys) - 1);
        r.keyNeg = std::clamp(static_cast<int>(q["keyNeg"].asNumber(0)), 0, static_cast<int>(tool::kMaxKeys) - 1);
        r.padButton = std::clamp(static_cast<int>(q["padButton"].asNumber(-1)), -1, static_cast<int>(tool::PadButton::Count) - 1);
        r.padAxis = std::clamp(static_cast<int>(q["padAxis"].asNumber(-1)), -1, static_cast<int>(tool::PadAxis::Count) - 1);
        r.padInvert = ser::flag(q, "padInvert", false);
        s.rows.push_back(r);
      }
      out.push_back(s);
    }
    if (out.empty()) return false;
    schemes = std::move(out);
    return true;
  }

  bool save(const Project& p) const { return writeTextFile(p.root / "input_map.json", toJson().dump()); }
  bool load(const Project& p) {
    std::string text;
    if (!readTextFile(p.root / "input_map.json", text, 1u << 20)) return false;
    auto j = tool::Json::parse(text);
    return j && fromJson(*j);
  }
};

}  // namespace editor
