// ToolEngine - importador .obj + .mtl (multi-material estilo Blender).
// Suporta v, vt, vn, f (triangulos, quads e n-gonos, indices negativos), o/g, mtllib e usemtl (Kd, Ke, d/Tr, Ns, Pr, Pm, Pc).
#pragma once
#include "tool/assets/model.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tool::assets {

namespace obj_detail {

inline std::string trim(std::string_view sv) {
  std::size_t a = 0, b = sv.size();
  while (a < b && std::isspace(static_cast<unsigned char>(sv[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(sv[b - 1]))) --b;
  return std::string(sv.substr(a, b - a));
}

inline void parseMtl(const std::string& text, std::unordered_map<std::string, Material>& mats) {
  std::istringstream ss(text);
  std::string line;
  Material* cur = nullptr;
  while (std::getline(ss, line)) {
    std::string t = trim(line);
    if (t.empty() || t[0] == '#') continue;
    std::istringstream ls(t);
    std::string cmd;
    ls >> cmd;
    if (cmd == "newmtl") {
      std::string name;
      std::getline(ls, name);
      name = trim(name);
      if (name.empty()) name = "default";
      cur = &mats[name];
      *cur = Material{};
    } else if (!cur) {
      continue;
    } else if (cmd == "Kd") {
      float r = 0.8f, g = 0.8f, b = 0.8f;
      if (ls >> r >> g >> b) cur->albedo = {std::clamp(r, 0.f, 1.f), std::clamp(g, 0.f, 1.f), std::clamp(b, 0.f, 1.f)};
    } else if (cmd == "Ke") {
      float r = 0.f, g = 0.f, b = 0.f;
      if (ls >> r >> g >> b) cur->emissive = {std::max(0.f, r), std::max(0.f, g), std::max(0.f, b)};
    } else if (cmd == "d") {
      float d = 1.f;
      if (ls >> d) cur->opacity = std::clamp(d, 0.f, 1.f);
    } else if (cmd == "Tr") {
      float tr = 0.f;
      if (ls >> tr) cur->opacity = std::clamp(1.f - tr, 0.f, 1.f);
    } else if (cmd == "Ns") {
      float ns = 32.f;
      if (ls >> ns && ns >= 0.f) cur->roughness = std::clamp(std::sqrt(2.f / (ns + 2.f)), 0.04f, 1.f);
    } else if (cmd == "Pr") {
      float pr = 0.5f;
      if (ls >> pr) cur->roughness = std::clamp(pr, 0.04f, 1.f);
    } else if (cmd == "Pm") {
      float pm = 0.f;
      if (ls >> pm) cur->metallic = std::clamp(pm, 0.f, 1.f);
    } else if (cmd == "Pc") {
      float pc = 0.f;
      if (ls >> pc) cur->clearcoat = std::clamp(pc, 0.f, 1.f);
    }
  }
}

struct ObjCorner { int vi = 0, ti = 0, ni = 0; };

inline bool parseCorner(std::string_view tok, ObjCorner& out) {
  out = {};
  if (tok.empty()) return false;
  auto parseInt = [](std::string_view s, int& v) {
    if (s.empty()) return false;
    std::string tmp(s);
    char* end = nullptr;
    long val = std::strtol(tmp.c_str(), &end, 10);
    if (end == tmp.c_str()) return false;
    v = static_cast<int>(val);
    return true;
  };
  const std::size_t s1 = tok.find('/');
  if (s1 == std::string_view::npos) return parseInt(tok, out.vi);
  if (!parseInt(tok.substr(0, s1), out.vi)) return false;
  const std::size_t s2 = tok.find('/', s1 + 1);
  if (s2 == std::string_view::npos) {
    parseInt(tok.substr(s1 + 1), out.ti);
    return true;
  }
  parseInt(tok.substr(s1 + 1, s2 - (s1 + 1)), out.ti);
  parseInt(tok.substr(s2 + 1), out.ni);
  return true;
}

inline int resolveObjIdx(int raw, std::size_t count) {
  if (raw > 0) return (static_cast<std::size_t>(raw) <= count) ? (raw - 1) : -1;
  if (raw < 0) {
    const long long idx = static_cast<long long>(count) + static_cast<long long>(raw);
    return (idx >= 0 && static_cast<std::size_t>(idx) < count) ? static_cast<int>(idx) : -1;
  }
  return -1;
}

}  // namespace obj_detail

inline bool looksLikeObj(const std::vector<u8>& bytes) {
  std::size_t checked = 0;
  std::size_t i = 0;
  while (i < bytes.size() && checked < 32) {
    while (i < bytes.size() && (bytes[i] == ' ' || bytes[i] == '\t' || bytes[i] == '\r' || bytes[i] == '\n')) ++i;
    if (i >= bytes.size()) break;
    std::size_t eol = i;
    while (eol < bytes.size() && bytes[eol] != '\n' && bytes[eol] != '\r') ++eol;
    const std::string_view line(reinterpret_cast<const char*>(bytes.data() + i), eol - i);
    if (!line.empty() && line[0] != '#') {
      if (line.rfind("v ", 0) == 0 || line.rfind("vt ", 0) == 0 || line.rfind("vn ", 0) == 0 ||
          line.rfind("f ", 0) == 0 || line.rfind("o ", 0) == 0 || line.rfind("g ", 0) == 0 ||
          line.rfind("mtllib ", 0) == 0 || line.rfind("usemtl ", 0) == 0)
        return true;
      return false;
    }
    i = eol;
    ++checked;
  }
  return false;
}

inline ImportResult importObj(const std::vector<u8>& bytes, const std::string& baseDir, const ImportOptions& opt = {}) {
  if (bytes.size() > opt.limits.maxFileBytes) return failure("arquivo OBJ excede o limite de tamanho", code::kImportLimit);
  std::string text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  std::istringstream ss(text);

  std::vector<Vec3> positions;
  std::vector<Vec3> normals;
  std::vector<std::pair<float, float>> uvs;
  std::unordered_map<std::string, Material> mtls;

  struct Bucket {
    std::string matName;
    Mesh mesh;
    bool hasNormals = true;
    std::unordered_map<std::uint64_t, u32> vertMap;
  };
  std::vector<Bucket> buckets;
  std::unordered_map<std::string, std::size_t> bucketByKey;
  std::string curObj = "OBJ";
  std::string curMat = "default";
  std::size_t curBucket = 0;
  bool hasBucket = false;
  std::size_t totalVerts = 0;

  auto selectBucket = [&](const std::string& objName, const std::string& matName) {
    const std::string key = objName + "\x1F" + matName;
    auto it = bucketByKey.find(key);
    if (it != bucketByKey.end()) { curBucket = it->second; hasBucket = true; return; }
    curBucket = buckets.size();
    bucketByKey.emplace(key, curBucket);
    Bucket b;
    b.matName = matName;
    buckets.push_back(std::move(b));
    hasBucket = true;
  };

  std::string line;
  std::vector<obj_detail::ObjCorner> face;
  while (std::getline(ss, line)) {
    std::string t = obj_detail::trim(line);
    if (t.empty() || t[0] == '#') continue;
    std::istringstream ls(t);
    std::string cmd;
    ls >> cmd;
    if (cmd == "v") {
      float x = 0.f, y = 0.f, z = 0.f;
      if (ls >> x >> y >> z) positions.push_back({x, y, z});
    } else if (cmd == "vn") {
      float x = 0.f, y = 1.f, z = 0.f;
      if (ls >> x >> y >> z) normals.push_back(normalize({x, y, z}));
    } else if (cmd == "vt") {
      float u = 0.f, v = 0.f;
      if (ls >> u >> v) uvs.push_back({u, 1.f - v});   // UV topo-esquerda
    } else if (cmd == "mtllib") {
      std::string rel;
      std::getline(ls, rel);
      rel = obj_detail::trim(rel);
      if (!rel.empty() && !baseDir.empty()) {
        std::vector<u8> mtlBytes;
        std::string err;
        const std::string mtlPath = (std::filesystem::path(baseDir) / rel).string();
        if (readFileBytes(mtlPath, opt.limits.maxFileBytes, mtlBytes, err)) {
          obj_detail::parseMtl(std::string(reinterpret_cast<const char*>(mtlBytes.data()), mtlBytes.size()), mtls);
        }
      }
    } else if (cmd == "o" || cmd == "g") {
      std::string nm;
      std::getline(ls, nm);
      nm = obj_detail::trim(nm);
      if (!nm.empty()) curObj = nm;
      hasBucket = false;
    } else if (cmd == "usemtl") {
      std::string nm;
      std::getline(ls, nm);
      nm = obj_detail::trim(nm);
      curMat = nm.empty() ? "default" : nm;
      hasBucket = false;
    } else if (cmd == "f") {
      face.clear();
      std::string tok;
      while (ls >> tok) {
        obj_detail::ObjCorner c{};
        if (obj_detail::parseCorner(tok, c)) face.push_back(c);
      }
      if (face.size() < 3) continue;
      if (!hasBucket) selectBucket(curObj, curMat);
      Bucket& b = buckets[curBucket];
      auto emitCorner = [&](const obj_detail::ObjCorner& c) -> int {
        const int pi = obj_detail::resolveObjIdx(c.vi, positions.size());
        if (pi < 0) return -1;
        const int ti = obj_detail::resolveObjIdx(c.ti, uvs.size());
        const int ni = obj_detail::resolveObjIdx(c.ni, normals.size());
        if (ni < 0) b.hasNormals = false;
        const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<u32>(pi)) << 42) ^
                                  (static_cast<std::uint64_t>(static_cast<u32>(ti + 1)) << 21) ^
                                  static_cast<std::uint64_t>(static_cast<u32>(ni + 1));
        auto it = b.vertMap.find(key);
        if (it != b.vertMap.end()) return static_cast<int>(it->second);
        if (++totalVerts > opt.limits.maxVertices) return -2;
        const u32 idx = static_cast<u32>(b.mesh.pos.size());
        b.vertMap.emplace(key, idx);
        b.mesh.pos.push_back(positions[static_cast<std::size_t>(pi)]);
        b.mesh.normal.push_back(ni >= 0 ? normals[static_cast<std::size_t>(ni)] : Vec3{0.f, 1.f, 0.f});
        const auto uv = ti >= 0 ? uvs[static_cast<std::size_t>(ti)] : std::pair<float, float>{0.f, 0.f};
        b.mesh.uv.push_back(uv.first);
        b.mesh.uv.push_back(uv.second);
        return static_cast<int>(idx);
      };
      const int i0 = emitCorner(face[0]);
      if (i0 == -2) return failure("modelo OBJ excede o limite de vertices", code::kImportLimit);
      if (i0 < 0) continue;
      for (std::size_t k = 1; k + 1 < face.size(); ++k) {
        const int i1 = emitCorner(face[k]);
        const int i2 = emitCorner(face[k + 1]);
        if (i1 == -2 || i2 == -2) return failure("modelo OBJ excede o limite de vertices", code::kImportLimit);
        if (i1 < 0 || i2 < 0) continue;
        b.mesh.idx.push_back(static_cast<u32>(i0));
        b.mesh.idx.push_back(static_cast<u32>(i1));
        b.mesh.idx.push_back(static_cast<u32>(i2));
      }
    }
  }

  ImportResult res;
  res.model.format = "OBJ";
  ModelNode root;
  root.name = curObj.empty() ? "OBJ" : curObj;
  root.parent = -1;
  root.local = Mat4::identity();

  for (Bucket& b : buckets) {
    if (b.mesh.idx.size() < 3) continue;
    if (!b.hasNormals) {
      std::vector<Vec3> acc(b.mesh.pos.size(), Vec3{0.f, 0.f, 0.f});
      for (std::size_t t = 0; t + 2 < b.mesh.idx.size(); t += 3) {
        const u32 a = b.mesh.idx[t], bb = b.mesh.idx[t + 1], c = b.mesh.idx[t + 2];
        const Vec3 n = cross(b.mesh.pos[bb] - b.mesh.pos[a], b.mesh.pos[c] - b.mesh.pos[a]);
        acc[a] = acc[a] + n; acc[bb] = acc[bb] + n; acc[c] = acc[c] + n;
      }
      for (std::size_t v = 0; v < acc.size(); ++v) {
        const float len2 = dot(acc[v], acc[v]);
        b.mesh.normal[v] = len2 > 1e-12f ? acc[v] * (1.f / std::sqrt(len2)) : Vec3{0.f, 1.f, 0.f};
      }
    }
    ModelPart part;
    part.name = b.matName;
    part.mesh = std::move(b.mesh);
    auto mit = mtls.find(b.matName);
    if (mit != mtls.end()) part.material = mit->second;
    part.node = 0;
    root.parts.push_back(static_cast<int>(res.model.parts.size()));
    res.model.parts.push_back(std::move(part));
  }
  if (res.model.parts.empty()) return failure("arquivo OBJ nao contem geometria valida");
  res.model.nodes.push_back(std::move(root));
  res.ok = true;
  return res;
}

}  // namespace tool::assets
