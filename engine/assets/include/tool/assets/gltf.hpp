// ToolEngine - importador glTF 2.0 (.gltf com .bin/base64 e .glb binario).
//
// COMO FUNCIONA
//  1. Container: .glb = cabecalho "glTF" + chunk JSON + chunk BIN; .gltf = JSON puro (buffers por URI).
//  2. O JSON descreve: buffers -> bufferViews -> accessors (tipo/contagem/stride) -> meshes/primitives ->
//     nodes (hierarquia + transformacao) -> scenes. Lemos so o necessario para desenhar.
//  3. Cada no do arquivo vira um ModelNode (pai + transformacao local). Cada primitive vira 1 ModelPart,
//     presa ao no dela, com a malha no espaco local do no. A hierarquia e preservada para o editor.
//  4. Material: pbrMetallicRoughness (baseColorFactor, metallicFactor, roughnessFactor). Texturas: so arquivos externos (cor, normal, emissiva);
//     embutidas (data:/bufferView) ainda nao.
//
// SEGURANCA: URIs externas so podem apontar para DENTRO da pasta do modelo (sem "..", sem caminho absoluto);
// todo acessor e conferido contra o tamanho real do buffer; limites de vertices/nos/profundidade.
#pragma once
#include "tool/assets/gltf_anim_adapter.hpp"
#include "tool/assets/model.hpp"
#include "tool/core/json.hpp"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>
#include <unordered_map>

namespace tool::assets {

// ---- base64 (usado por buffers "data:application/octet-stream;base64,...") --------------------------------
// Decodifica base64 (padrao ou URL-safe) em "out". Valida padding estrito ('=' so no fim, max 2) e limite maxOut.
inline bool base64Decode(const std::string& in, std::vector<u8>& out, size_t maxOut) {
  auto val = [](char c) -> int {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
  };
  out.clear();
  u32 acc = 0;
  int bits = 0;
  int padCount = 0;
  size_t symCount = 0;
  for (char c : in) {
    if (c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
    if (c == '=') {
      if (++padCount > 2) return false;
      continue;
    }
    if (padCount > 0) return false;   // padding no meio da string: invalido
    const int v = val(c);
    if (v < 0) return false;
    ++symCount;
    acc = (acc << 6) | static_cast<u32>(v);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (out.size() >= maxOut) return false;
      out.push_back(static_cast<u8>((acc >> bits) & 0xFF));
    }
  }
  const size_t rem = symCount % 4;
  if (rem == 1) return false;                                     // 1 sexteto isolado nunca e base64 valido
  if (padCount > 0 && ((symCount + static_cast<size_t>(padCount)) % 4) != 0) return false;
  return true;
}

namespace gltf_detail {

// Estado da importacao glTF: JSON, buffers carregados, pasta base, opcoes e o modelo de saida.
struct Doc {
  tool::Json json;
  std::vector<std::vector<u8>> buffers;
  std::string baseDir;
  const ImportOptions* opt = nullptr;
  ModelData* model = nullptr;
  std::string error;
  bool limit = false;            // o erro foi um limite de seguranca (TOOL-E241)
  bool skippedTexture = false;   // ha textura que nao carregamos (embutida, metalico/rugosidade, oclusao)
  size_t nodesVisited = 0;
  size_t bytesUsed = 0;
  // Cache de primitivas ja parseadas por (meshIdx, primIdx) para compartilhar tool::Mesh entre nos.
  std::unordered_map<u64, ModelPart> primCache; // sem nome e sem no
  bool chargeBytes(size_t add) {
    size_t next = 0;
    if (!checkedAdd(bytesUsed, add, next) || next > opt->limits.maxTotalBytes) {
      error = "glTF excede o orcamento total de memoria da importacao";
      limit = true;
      return false;
    }
    bytesUsed = next;
    return true;
  }
};

// Tamanho em bytes de um componentType do glTF (5120 a 5126); 0 se invalido.
inline size_t compSize(int ctype) {
  switch (ctype) {
    case 5120: case 5121: return 1;
    case 5122: case 5123: return 2;
    case 5125: case 5126: return 4;
    default: return 0;
  }
}
// Numero de componentes de um tipo de accessor (SCALAR, VEC2 a MAT4); 0 se desconhecido.
inline int typeComps(const std::string& t) {
  if (t == "SCALAR") return 1;
  if (t == "VEC2") return 2;
  if (t == "VEC3") return 3;
  if (t == "VEC4") return 4;
  if (t == "MAT4") return 16;
  return 0;
}

// Converte um componente (com ou sem normalizacao) para double.
inline double readComp(const u8* p, int ctype, bool normalized) {
  switch (ctype) {
    case 5120: { i32 v = static_cast<int8_t>(*p); return normalized ? std::max(v / 127.0, -1.0) : v; }
    case 5121: return normalized ? *p / 255.0 : *p;
    case 5122: { int16_t v; std::memcpy(&v, p, 2); return normalized ? std::max(v / 32767.0, -1.0) : v; }
    case 5123: { u16 v; std::memcpy(&v, p, 2); return normalized ? v / 65535.0 : v; }
    case 5125: { u32 v; std::memcpy(&v, p, 4); return v; }
    default: { f32 v; std::memcpy(&v, p, 4); return v; }
  }
}

// Verdade se j for um inteiro em [0, count); grava o valor em "out".
inline bool indexOk(const tool::Json& j, size_t count, size_t& out) {
  if (!j.isNumber()) return false;
  const double d = j.asNumber(-1);
  if (d < 0 || d >= static_cast<double>(count) || d != std::floor(d)) return false;
  out = static_cast<size_t>(d);
  return true;
}

// Le um accessor inteiro como vetor de T (float ou u32), com todos os limites conferidos.
// `comps` = numero de componentes esperado (0 = qualquer); `count` recebe o numero de elementos.
template <class T>
bool readAccessor(Doc& d, size_t accIdx, int comps, std::vector<T>& out, size_t& count) {
  const tool::Json& acc = d.json["accessors"].items().at(accIdx);
  const int ctype = static_cast<int>(acc["componentType"].asNumber());
  const int nc = typeComps(acc["type"].asString());
  const size_t cs = compSize(ctype);
  if (!cs || !nc) { d.error = "accessor com tipo invalido"; return false; }
  if (comps && nc != comps) { d.error = "accessor com numero de componentes inesperado"; return false; }
  if (acc.has("sparse")) { d.error = "accessors esparsos (sparse) nao sao suportados"; return false; }
  auto exactNonNegInt = [](double v, size_t& outVal) -> bool {
    if (!std::isfinite(v) || v < 0.0 || v != std::floor(v) || v > static_cast<double>(std::numeric_limits<size_t>::max())) return false;
    outVal = static_cast<size_t>(v);
    return true;
  };
  const double cntD = acc["count"].asNumber(-1);
  if (!exactNonNegInt(cntD, count)) { d.error = "accessor com contagem invalida"; return false; }
  if (count > d.opt->limits.maxVertices) { d.error = "accessor acima do limite"; d.limit = true; return false; }
  const bool norm = acc["normalized"].asBool();
  size_t elem = 0, totalElems = 0, outBytes = 0;
  if (!checkedMul(cs, static_cast<size_t>(nc), elem) || !checkedMul(count, static_cast<size_t>(nc), totalElems) || !checkedMul(totalElems, sizeof(T), outBytes)) {
    d.error = "overflow de tamanho no accessor"; return false;
  }
  if (!acc.has("bufferView")) {
    if (!d.chargeBytes(outBytes)) return false;
    out.assign(totalElems, T{});
    return true; // sem bufferView = zeros, pela especificacao
  }
  size_t bvIdx;
  if (!indexOk(acc["bufferView"], d.json["bufferViews"].items().size(), bvIdx)) { d.error = "bufferView invalido"; return false; }
  const tool::Json& bv = d.json["bufferViews"].items()[bvIdx];
  size_t bufIdx;
  if (!indexOk(bv["buffer"], d.buffers.size(), bufIdx)) { d.error = "buffer invalido"; return false; }
  const std::vector<u8>& buf = d.buffers[bufIdx];
  size_t bvOff = 0, bvLen = 0, accOff = 0, stride = 0;
  if (!exactNonNegInt(bv["byteOffset"].asNumber(0), bvOff) ||
      !exactNonNegInt(bv["byteLength"].asNumber(-1), bvLen) ||
      !exactNonNegInt(acc["byteOffset"].asNumber(0), accOff) ||
      !exactNonNegInt(bv.has("byteStride") ? bv["byteStride"].asNumber(-1) : static_cast<double>(elem), stride)) {
    d.error = "bufferView/accessor com offset ou stride invalido"; return false;
  }
  size_t bvEnd = 0;
  if (stride < elem || !checkedAdd(bvOff, bvLen, bvEnd) || bvEnd > buf.size()) { d.error = "bufferView fora do buffer"; return false; }
  // O ultimo elemento termina em accOff + stride*(count-1) + elem; precisa caber na view.
  if (count > 0) {
    size_t span = 0, reqEnd = 0, tmp = 0;
    if (!checkedMul(stride, count - 1, span) || !checkedAdd(accOff, span, tmp) || !checkedAdd(tmp, elem, reqEnd) || reqEnd > bvLen) {
      d.error = "accessor ultrapassa o bufferView"; return false;
    }
  }
  if (!d.chargeBytes(outBytes)) return false;
  out.assign(totalElems, T{});
  const u8* base = buf.data() + bvOff + accOff;
  for (size_t i = 0; i < count; ++i) {
    const u8* e = base + stride * i;
    for (int c = 0; c < nc; ++c) out[i * static_cast<size_t>(nc) + static_cast<size_t>(c)] = static_cast<T>(readComp(e + cs * static_cast<size_t>(c), ctype, norm));
  }
  return true;
}

// Matriz local do no: "matrix" (16 floats, coluna-maior como a nossa Mat4) ou T * R(quaternion) * S.
inline Mat4 nodeMatrix(const tool::Json& n) {
  Mat4 r;
  const auto& mm = n["matrix"].items();
  if (mm.size() == 16) {
    for (int c = 0; c < 4; ++c)
      for (int row = 0; row < 4; ++row) r.m[c][row] = static_cast<f32>(mm[static_cast<size_t>(c * 4 + row)].asNumber());
    return r;
  }
  auto vec = [&](const char* k, size_t want, std::vector<f32>& o, std::vector<f32> def) {
    const auto& a = n[k].items();
    o = def;
    if (a.size() == want) for (size_t i = 0; i < want; ++i) o[i] = static_cast<f32>(a[i].asNumber());
  };
  std::vector<f32> t, q, s;
  vec("translation", 3, t, {0, 0, 0}); vec("rotation", 4, q, {0, 0, 0, 1}); vec("scale", 3, s, {1, 1, 1});
  f32 len = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  if (len < 1e-8f) { q = {0, 0, 0, 1}; len = 1; }
  const f32 x = q[0] / len, y = q[1] / len, z = q[2] / len, w = q[3] / len;
  Mat4 R; // quaternion (x,y,z,w) -> matriz de rotacao, m[coluna][linha]
  R.m[0][0] = 1 - 2 * (y * y + z * z); R.m[0][1] = 2 * (x * y + w * z);     R.m[0][2] = 2 * (x * z - w * y);
  R.m[1][0] = 2 * (x * y - w * z);     R.m[1][1] = 1 - 2 * (x * x + z * z); R.m[1][2] = 2 * (y * z + w * x);
  R.m[2][0] = 2 * (x * z + w * y);     R.m[2][1] = 2 * (y * z - w * x);     R.m[2][2] = 1 - 2 * (x * x + y * y);
  return Mat4::translation({t[0], t[1], t[2]}) * R * Mat4::scale({s[0], s[1], s[2]});
}

// Material PBR da primitive (cor, metalico, rugosidade). Sem material usa o padrao fosco neutro.
inline Material materialOf(const Doc& d, const tool::Json& prim) {
  Material m; // padrao da glTF: branco, metalico 1, rugosidade 1
  m.albedo = {1, 1, 1}; m.metallic = 1.f; m.roughness = 1.f;
  size_t mi;
  if (!indexOk(prim["material"], d.json["materials"].items().size(), mi)) { m.metallic = 0.f; return m; } // sem material: fosco neutro
  const tool::Json& pbr = d.json["materials"].items()[mi]["pbrMetallicRoughness"];
  const auto& bc = pbr["baseColorFactor"].items();
  if (bc.size() >= 3) m.albedo = {static_cast<f32>(bc[0].asNumber(1)), static_cast<f32>(bc[1].asNumber(1)), static_cast<f32>(bc[2].asNumber(1))};
  m.metallic = static_cast<f32>(std::clamp(pbr["metallicFactor"].asNumber(1), 0.0, 1.0));
  m.roughness = static_cast<f32>(std::clamp(pbr["roughnessFactor"].asNumber(1), 0.04, 1.0));
  return m;
}

// "%20" etc. nas URIs (a especificacao manda codificar); "%00" fica como esta.
inline std::string percentDecode(const std::string& s) {
  auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '%' && i + 2 < s.size() && hex(s[i + 1]) >= 0 && hex(s[i + 2]) >= 0 && (hex(s[i + 1]) | hex(s[i + 2]))) {
      out += static_cast<char>(hex(s[i + 1]) * 16 + hex(s[i + 2]));
      i += 2;
    } else out += s[i];
  }
  return out;
}

// Caminho do arquivo externo de uma referencia de textura ({"index": n}); "" se ausente ou embutida.
// O editor resolve o caminho dentro do projeto (ver project.hpp).
inline std::string texturePath(Doc& d, const tool::Json& info) {
  if (!info.isObject()) return {};
  size_t ti = 0, ii = 0;
  if (indexOk(info["index"], d.json["textures"].items().size(), ti) && indexOk(d.json["textures"].items()[ti]["source"], d.json["images"].items().size(), ii)) {
    const std::string uri = d.json["images"].items()[ii]["uri"].asString();
    if (!uri.empty() && uri.rfind("data:", 0) != 0) return percentDecode(uri);
  }
  d.skippedTexture = true;
  return {};
}

inline void texturesOf(Doc& d, const tool::Json& prim, ModelPart& part) {
  size_t mi;
  if (!indexOk(prim["material"], d.json["materials"].items().size(), mi)) return;
  const tool::Json& mat = d.json["materials"].items()[mi];
  part.albedoTex = texturePath(d, mat["pbrMetallicRoughness"]["baseColorTexture"]);
  part.normalTex = texturePath(d, mat["normalTexture"]);
  part.emissiveTex = texturePath(d, mat["emissiveTexture"]);
  part.metallicRoughnessTex = texturePath(d, mat["pbrMetallicRoughness"]["metallicRoughnessTexture"]);
  part.occlusionTex = texturePath(d, mat["occlusionTexture"]);
}

// C1 Etapa 1: parse de skins (indices de no e inverseBindMatrices column-major -> Mat4).
inline void parseSkins(Doc& d) {
  const auto& skins = d.json["skins"].items();
  const size_t nodeCount = d.model->nodes.size();
  const size_t accCount = d.json["accessors"].items().size();
  for (const auto& s : skins) {
    ImportedSkin sk;
    sk.name = s["name"].asString();
    size_t root = 0;
    if (indexOk(s["skeleton"], nodeCount, root)) sk.skeletonRoot = static_cast<int>(root);
    for (const auto& jn : s["joints"].items()) {
      size_t ji = 0;
      if (indexOk(jn, nodeCount, ji)) sk.joints.push_back(static_cast<int>(ji));
    }
    if (sk.joints.empty()) continue;
    sk.inverseBindMatrices.assign(sk.joints.size(), Mat4::identity());
    size_t ibmAcc = 0;
    if (indexOk(s["inverseBindMatrices"], accCount, ibmAcc)) {
      std::vector<f32> vals; size_t cnt = 0;
      if (readAccessor<f32>(d, ibmAcc, 16, vals, cnt) && cnt == sk.joints.size()) {
        for (size_t i = 0; i < cnt; ++i) sk.inverseBindMatrices[i] = gltfMat4ToTool(&vals[i * 16]);
      } else {
        d.model->warnings.push_back("skin '" + sk.name + "': inverseBindMatrices invalida, usando identidade");
      }
    }
    d.model->skins.push_back(std::move(sk));
  }
}

// C1 Etapa 1: parse de animacoes TRS (translation, rotation, scale) com validacao de monotonicidade.
inline void parseAnimations(Doc& d) {
  const auto& anims = d.json["animations"].items();
  const size_t nodeCount = d.model->nodes.size();
  const size_t accCount = d.json["accessors"].items().size();
  for (const auto& a : anims) {
    ImportedAnimClip clip;
    clip.name = a["name"].asString();
    const auto& samplers = a["samplers"].items();
    for (const auto& chJ : a["channels"].items()) {
      size_t si = 0, ni = 0;
      if (!indexOk(chJ["sampler"], samplers.size(), si) || !indexOk(chJ["target"]["node"], nodeCount, ni)) continue;
      const std::string pStr = chJ["target"]["path"].asString();
      ImportedAnimChannel ch;
      if (pStr == "translation") ch.path = ImportedAnimChannel::Path::Translation;
      else if (pStr == "rotation") ch.path = ImportedAnimChannel::Path::Rotation;
      else if (pStr == "scale") ch.path = ImportedAnimChannel::Path::Scale;
      else continue;
      const tool::Json& samp = samplers[si];
      const std::string itStr = samp["interpolation"].asString();
      ch.interpolation = (itStr == "STEP") ? ImportedAnimChannel::Interp::Step
                       : (itStr == "CUBICSPLINE") ? ImportedAnimChannel::Interp::CubicSpline
                       : ImportedAnimChannel::Interp::Linear;
      size_t inAcc = 0, outAcc = 0, nt = 0, nv = 0;
      const int nc = ch.path == ImportedAnimChannel::Path::Rotation ? 4 : 3;
      if (!indexOk(samp["input"], accCount, inAcc) || !indexOk(samp["output"], accCount, outAcc)) continue;
      if (!readAccessor<f32>(d, inAcc, 1, ch.times, nt) || !readAccessor<f32>(d, outAcc, nc, ch.values, nv)) continue;
      ch.targetNode = static_cast<int>(ni);
      if (validateAnimChannel(ch)) clip.channels.push_back(std::move(ch));
    }
    if (!clip.channels.empty()) {
      clip.duration = computeClipDuration(clip);
      d.model->animations.push_back(std::move(clip));
    }
  }
}

// Converte uma primitive em malha. Modos: 4 triangulos, 5 tira, 6 leque (0..3 pontos/linhas sao ignorados).
inline bool primitiveToPart(Doc& d, const tool::Json& prim, size_t meshIdx, size_t primIdx, int node, const std::string& name) {
  const u64 cacheKey = (static_cast<u64>(meshIdx) << 32) | static_cast<u64>(primIdx);
  if (auto it = d.primCache.find(cacheKey); it != d.primCache.end()) {
    ModelPart part = it->second;
    part.name = name;
    part.node = node;
    d.model->nodes[static_cast<size_t>(node)].parts.push_back(static_cast<int>(d.model->parts.size()));
    d.model->parts.push_back(std::move(part));
    return true;
  }
  const int mode = static_cast<int>(prim["mode"].asNumber(4));
  if (mode < 4 || mode > 6) { d.model->warnings.push_back("'" + name + "': primitive com modo " + std::to_string(mode) + " (nao e triangulo) ignorada"); return true; }
  const tool::Json& attrs = prim["attributes"];
  size_t acc;
  if (!indexOk(attrs["POSITION"], d.json["accessors"].items().size(), acc)) { d.error = "primitive sem POSITION valido"; return false; }
  Mesh m;
  std::vector<f32> v;
  size_t n = 0;
  if (!readAccessor<f32>(d, acc, 3, v, n)) return false;
  if (d.model->vertexCount() + n > d.opt->limits.maxVertices) { d.error = "modelo excede o limite de vertices"; d.limit = true; return false; }
  m.pos.resize(n);
  for (size_t i = 0; i < n; ++i) m.pos[i] = {v[3 * i], v[3 * i + 1], v[3 * i + 2]};
  if (indexOk(attrs["NORMAL"], d.json["accessors"].items().size(), acc)) {
    std::vector<f32> nv; size_t nn = 0;
    if (!readAccessor<f32>(d, acc, 3, nv, nn)) return false;
    if (nn == n) { m.normal.resize(n); for (size_t i = 0; i < n; ++i) m.normal[i] = normalize({nv[3 * i], nv[3 * i + 1], nv[3 * i + 2]}); }
  }
  if (indexOk(attrs["TEXCOORD_0"], d.json["accessors"].items().size(), acc)) {
    std::vector<f32> uv; size_t nn = 0;
    if (!readAccessor<f32>(d, acc, 2, uv, nn)) return false;
    if (nn == n) m.uv = std::move(uv);
  }
  // Indices: sem "indices" a malha e "nao indexada" (0,1,2,3,...).
  std::vector<u32> raw;
  if (indexOk(prim["indices"], d.json["accessors"].items().size(), acc)) {
    size_t c = 0;
    if (!readAccessor<u32>(d, acc, 1, raw, c)) return false;
  } else {
    raw.resize(n);
    for (size_t i = 0; i < n; ++i) raw[i] = static_cast<u32>(i);
  }
  if (mode == 4) m.idx = std::move(raw);
  else if (mode == 5) { // tira: cada vertice novo forma um triangulo; a paridade alterna o sentido
    for (size_t i = 2; i < raw.size(); ++i) {
      if (i % 2 == 0) m.idx.insert(m.idx.end(), {raw[i - 2], raw[i - 1], raw[i]});
      else m.idx.insert(m.idx.end(), {raw[i - 1], raw[i - 2], raw[i]});
    }
  } else { // leque: todos os triangulos partem do primeiro vertice
    for (size_t i = 2; i < raw.size(); ++i) m.idx.insert(m.idx.end(), {raw[0], raw[i - 1], raw[i]});
  }
  const bool hadNormals = m.normal.size() == m.pos.size();
  if (!finalizeMesh(m, d.model->warnings, name, /*smooth=*/true)) { d.model->warnings.push_back("'" + name + "': malha vazia ignorada"); return true; }
  if (!hadNormals) d.model->warnings.push_back("'" + name + "': sem normais no arquivo; calculadas automaticamente");
  // A malha fica no espaco local do no (a matriz do no e aplicada pela hierarquia, nao aqui).
  std::shared_ptr<const Mesh> shared = std::make_shared<Mesh>(std::move(m));
  ModelPart part;
  part.sharedMesh = std::move(shared);
  part.material = materialOf(d, prim);
  texturesOf(d, prim, part);
  d.primCache[cacheKey] = part;
  part.name = name;
  part.node = node;
  d.model->nodes[static_cast<size_t>(node)].parts.push_back(static_cast<int>(d.model->parts.size()));
  d.model->parts.push_back(std::move(part));
  return true;
}

// Percorre a hierarquia preservando-a: cada no do glTF vira um ModelNode (pai, transformacao local, partes).
// `depth` evita ciclos (um no que e filho de si mesmo).
inline bool visitNode(Doc& d, size_t idx, int parent, size_t depth) {
  if (depth > d.opt->limits.maxDepth) { d.error = "hierarquia de nos profunda demais (ciclo?)"; d.limit = true; return false; }
  if (++d.nodesVisited > d.opt->limits.maxNodes) { d.error = "nos demais"; d.limit = true; return false; }
  const tool::Json& node = d.json["nodes"].items().at(idx);
  size_t mi;
  const bool hasMesh = indexOk(node["mesh"], d.json["meshes"].items().size(), mi);
  ModelNode mn;
  mn.name = !node["name"].asString().empty() ? node["name"].asString() : "no" + std::to_string(idx);
  mn.parent = parent;
  mn.local = nodeMatrix(node);
  const int self = static_cast<int>(d.model->nodes.size());
  d.model->nodes.push_back(std::move(mn));
  if (hasMesh) {
    const tool::Json& mesh = d.json["meshes"].items()[mi];
    const std::string base = !node["name"].asString().empty() ? node["name"].asString() : !mesh["name"].asString().empty() ? mesh["name"].asString() : "mesh" + std::to_string(mi);
    const auto& prims = mesh["primitives"].items();
    for (size_t p = 0; p < prims.size(); ++p)
      if (!primitiveToPart(d, prims[p], mi, p, self, prims.size() > 1 ? base + "." + std::to_string(p) : base)) return false;
  }
  for (const tool::Json& c : node["children"].items()) {
    size_t ci;
    if (!indexOk(c, d.json["nodes"].items().size(), ci)) { d.error = "filho de no invalido"; return false; }
    if (!visitNode(d, ci, self, depth + 1)) return false;
  }
  return true;
}

// Carrega os buffers: data URI (base64), arquivo externo dentro da pasta do modelo, ou o chunk BIN do GLB.
inline bool loadBuffers(Doc& d) {
  const auto& bufs = d.json["buffers"].items();
  for (size_t i = 0; i < bufs.size(); ++i) {
    const std::string uri = bufs[i]["uri"].asString();
    if (uri.empty()) { if (i >= d.buffers.size() || d.buffers[i].empty()) { d.error = "buffer sem uri e sem chunk BIN"; return false; } continue; } // GLB: ja carregado
    if (d.buffers.size() <= i) d.buffers.resize(i + 1);
    if (uri.rfind("data:", 0) == 0) { // dados embutidos em base64
      const size_t comma = uri.find(',');
      const size_t remBudget = d.opt->limits.maxTotalBytes > d.bytesUsed ? d.opt->limits.maxTotalBytes - d.bytesUsed : 0;
      const size_t cap = std::min(d.opt->limits.maxFileBytes, remBudget);
      if (comma == std::string::npos || !base64Decode(uri.substr(comma + 1), d.buffers[i], cap)) {
        d.limit = comma != std::string::npos && (uri.size() - comma - 1) / 4 * 3 > cap + 2;
        d.error = "buffer base64 invalido ou acima do orcamento"; return false;
      }
      if (!d.chargeBytes(d.buffers[i].size())) return false;
    } else { // arquivo externo: so dentro da pasta do modelo (bloqueia symlink/junction escape)
      std::filesystem::path target; // decodifica antes de validar: "%2e%2e" nao pode escapar
      if (!resolveInsideDir(d.baseDir, percentDecode(uri), target)) { d.error = "uri de buffer fora da pasta do modelo recusada: " + uri; return false; }
      const size_t remBudget = d.opt->limits.maxTotalBytes > d.bytesUsed ? d.opt->limits.maxTotalBytes - d.bytesUsed : 0;
      const size_t cap = std::min(d.opt->limits.maxFileBytes, remBudget);
      std::string err;
      if (!readFileBytes(target.string(), cap, d.buffers[i], err, &d.limit)) { d.error = err; return false; }
      if (!d.chargeBytes(d.buffers[i].size())) return false;
    }
    const double want = bufs[i]["byteLength"].asNumber(-1);
    if (want < 0 || static_cast<double>(d.buffers[i].size()) < want) { d.error = "buffer menor que o byteLength declarado"; return false; }
  }
  if (d.buffers.size() < bufs.size()) d.buffers.resize(bufs.size());
  return true;
}

} // namespace gltf_detail

// `bytes` = conteudo do .gltf/.glb; `baseDir` = pasta do arquivo (para .bin externos).
inline ImportResult importGltf(const std::vector<u8>& bytes, const std::string& baseDir, const ImportOptions& opt = {}) {
  using namespace gltf_detail;
  Doc d;
  d.opt = &opt;
  d.baseDir = baseDir;
  ImportResult res;
  d.model = &res.model;
  std::string jsonText;
  if (bytes.size() >= 12 && std::memcmp(bytes.data(), "glTF", 4) == 0) { // ---- GLB ----
    res.model.format = "GLB";
    auto rd32 = [&](size_t o) { u32 v; std::memcpy(&v, bytes.data() + o, 4); return v; }; // little-endian (x86/ARM)
    if (rd32(4) != 2) return failure("versao de GLB nao suportada (so 2)");
    if (rd32(8) > bytes.size()) return failure("GLB truncado");
    size_t pos = 12;
    const size_t end = std::min<size_t>(rd32(8), bytes.size());
    bool haveJson = false;
    while (pos + 8 <= end) { // chunks: [tamanho][tipo][dados] (tamanho multiplo de 4)
      const u32 len = rd32(pos), type = rd32(pos + 4);
      pos += 8;
      if (len > end - pos) return failure("chunk de GLB maior que o arquivo");
      if (type == 0x4E4F534A && !haveJson) { jsonText.assign(reinterpret_cast<const char*>(bytes.data() + pos), len); haveJson = true; }
      else if (type == 0x004E4942 && d.buffers.empty()) d.buffers.emplace_back(bytes.begin() + static_cast<std::ptrdiff_t>(pos), bytes.begin() + static_cast<std::ptrdiff_t>(pos + len));
      pos += len;
    }
    if (!haveJson) return failure("GLB sem chunk JSON");
  } else { // ---- .gltf (JSON) ----
    res.model.format = "glTF";
    jsonText.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  }
  auto j = tool::Json::parse(jsonText);
  if (!j || !j->isObject()) return failure("JSON do glTF invalido");
  d.json = std::move(*j);
  if (d.json["asset"]["version"].asString().rfind("2", 0) != 0) return failure("glTF: so a versao 2.x e suportada");
  const auto& exts = d.json["extensionsRequired"].items();
  for (const auto& e : exts)
    if (e.asString() == "KHR_draco_mesh_compression" || e.asString() == "EXT_meshopt_compression") return failure("glTF exige a extensao " + e.asString() + " (compressao de malha), ainda nao suportada");
  auto fail = [&] { return failure(d.error, d.limit ? code::kImportLimit : code::kImportFail); };
  if (!loadBuffers(d)) return fail();

  // Cena: a "scene" padrao; senao, os nos que ninguem referencia como filho.
  std::vector<size_t> roots;
  const auto& scenes = d.json["scenes"].items();
  size_t si = 0;
  if (!scenes.empty() && (indexOk(d.json["scene"], scenes.size(), si) || (si = 0, true)))
    for (const auto& n : scenes[si]["nodes"].items()) { size_t ni; if (indexOk(n, d.json["nodes"].items().size(), ni)) roots.push_back(ni); }
  if (roots.empty()) {
    const size_t total = d.json["nodes"].items().size();
    std::vector<bool> isChild(total, false);
    for (const auto& n : d.json["nodes"].items()) for (const auto& c : n["children"].items()) { size_t ci; if (indexOk(c, total, ci)) isChild[ci] = true; }
    for (size_t i = 0; i < total; ++i) if (!isChild[i]) roots.push_back(i);
  }
  for (size_t r : roots) if (!visitNode(d, r, -1, 0)) return fail();
  if (res.model.parts.empty()) return failure("o arquivo nao tem malhas de triangulos");
  normalizeNodes(res.model);

  parseSkins(d);
  parseAnimations(d);
  if (!d.json["animations"].items().empty() && res.model.animations.empty()) res.model.warnings.push_back("animacoes ignoradas (nenhum canal TRS valido)");
  if (!d.json["skins"].items().empty() && res.model.skins.empty()) res.model.warnings.push_back("skins/ossos ignorados (nenhum skin valido)");
  if (d.skippedTexture) res.model.warnings.push_back("algumas texturas embutidas ainda sao ignoradas");
  for (auto& w : res.model.warnings) debug().report(code::kImportWarn, Severity::Warning, "glTF: " + w);
  res.ok = true;
  return res;
}

} // namespace tool::assets
