// (De)serializacao do .toolrig (JSON versionado). Entrada nao confiavel: pais, indices e pesos sao validados.
#pragma once
#include "tool/anim/rig.hpp"
#include "tool/core/json.hpp"

#include <optional>
#include <string_view>

namespace tool::anim {

inline constexpr int kToolRigVersion = 1;

namespace detail {
inline Json vec3Json(const float (&a)[3]) { Json j = Json::array(); for (float x : a) j.push(x); return j; }
inline bool vec3From(const Json& j, float (&a)[3]) {
  if (!j.isArray() || j.items().size() != 3) return false;
  for (int i = 0; i < 3; ++i) a[i] = static_cast<float>(j.items()[static_cast<size_t>(i)].asNumber());
  return true;
}
}  // namespace detail

inline Json toJson(const Rig& r) {
  using namespace detail;
  Json o = Json::object();
  o.set("version", kToolRigVersion);
  Json bs = Json::array();
  for (auto& b : r.skeleton.bones) {
    Json bo = Json::object();
    bo.set("name", b.name); bo.set("parent", b.parent);
    bo.set("pos", vec3Json(b.bind.pos)); bo.set("rot", vec3Json(b.bind.rot)); bo.set("scale", vec3Json(b.bind.scale));
    bs.push(bo);
  }
  o.set("bones", bs);
  Json sk = Json::array();
  for (auto& v : r.skin) {
    Json vo = Json::array();   // [b0,w0,b1,w1,...] compacto: malhas tem muitos vertices
    for (int k = 0; k < 4; ++k) { vo.push(v.bone[k]); vo.push(v.w[k]); }
    sk.push(vo);
  }
  o.set("skin", sk);
  return o;
}

inline std::string toText(const Rig& r) { return toJson(r).dump(); }

// nullopt em qualquer inconsistencia (versao futura, pai invalido, indice/peso invalido).
inline std::optional<Rig> rigFromJson(const Json& j) {
  using namespace detail;
  if (!j.isObject() || j["version"].asNumber(0) < 1 || j["version"].asNumber(0) > kToolRigVersion) return std::nullopt;
  Rig r;
  for (auto& bo : j["bones"].items()) {
    Bone b;
    b.name = bo["name"].asString(); b.parent = static_cast<int>(bo["parent"].asNumber(-1));
    if (!vec3From(bo["pos"], b.bind.pos) || !vec3From(bo["rot"], b.bind.rot) || !vec3From(bo["scale"], b.bind.scale))
      return std::nullopt;
    r.skeleton.bones.push_back(std::move(b));
  }
  if (!r.skeleton.bake()) return std::nullopt;
  for (auto& vo : j["skin"].items()) {
    if (!vo.isArray() || vo.items().size() != 8) return std::nullopt;
    VertexSkin v;
    for (size_t k = 0; k < 4; ++k) {
      v.bone[k] = static_cast<int>(vo.items()[2 * k].asNumber());
      v.w[k] = static_cast<float>(vo.items()[2 * k + 1].asNumber());
    }
    r.skin.push_back(v);
  }
  if (!validSkin(r.skin, r.skeleton.bones.size())) return std::nullopt;
  return r;
}

inline std::optional<Rig> rigFromText(std::string_view text) {
  auto j = Json::parse(text);
  return j ? rigFromJson(*j) : std::nullopt;
}

}  // namespace tool::anim
