// ToolEngine - importador FBX binario (versoes 7000-7700, as usadas por Blender/Maya/3ds Max/Unity).
//
// COMO FUNCIONA O FORMATO
//  Arquivo = cabecalho "Kaydara FBX Binary  \0\x1a\0" + versao (u32) + arvore de nos. Cada no tem:
//    EndOffset, NumProperties, PropertyListLen (u32 ate a v7400, u64 a partir da v7500), NameLen, Name,
//    Properties (tipo de 1 char + valor; arrays 'f','d','l','i','b' podem estar comprimidos com zlib),
//    nos filhos e um registro nulo de fim.
//  A cena fica em "Objects" (Geometry, Model, Material...) e as relacoes em "Connections" (C: OO filho->pai):
//    Geometry --> Model (a malha pertence ao objeto), Material --> Model, Model --> Model (hierarquia).
//
// O QUE ESTE IMPORTADOR FAZ
//  1. Le a arvore de nos (arrays inflados com tool::assets::zlibDecompress, com limite de saida).
//  2. Para cada Model com Geometry: monta a malha, triangula poligonos em leque, expande atributos
//     "por vertice-de-poligono" e solda na hora os cantos identicos (posicao, normal e uv iguais bit a bit).
//  3. Transformacao local do Model = T * Rpre * R * inv(Rpost) * S (angulos em graus, ordem de Euler do
//     arquivo); mundo = pai * local; a matriz de mundo e assada nos vertices.
//  4. GlobalSettings: UnitScaleFactor (cm -> m) e UpAxis (Z-up -> Y-up) sao aplicados (opcional).
//  5. UV: FBX tem origem embaixo; invertemos V para a convencao da engine (origem em cima).
//
// LIMITES CONHECIDOS: FBX ASCII (exporte como binario), pivos/offsets de rotacao, animacao, skin, texturas,
// um unico material por objeto, poligonos concavos (a triangulacao em leque assume poligonos convexos).
// SEGURANCA: arquivo nao confiavel. Todos os tamanhos sao conferidos contra o restante do arquivo antes
// de alocar; arrays inflados tem tamanho esperado exato; profundidade e numero de nos sao limitados.
#pragma once
#include "tool/assets/inflate.hpp"
#include "tool/assets/model.hpp"
#include "tool/core/parallel.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <atomic>
#include <limits>
#include <map>
#include <mutex>
#include <unordered_map>

namespace tool::assets {

namespace fbx_detail {

// Valor de uma propriedade de no FBX. "type" e o codigo de 1 caractere (I, D, S, f, i...); arrays vao em ad/ai.
struct Prop {
  char type = 0;
  i64 i = 0;
  f64 d = 0;
  std::string s;
  std::vector<f32> ad; // arrays 'f' e 'd'
  std::vector<i32> ai; // arrays 'i', 'l', 'b'
  // Array grande adiado (Q-197): so guarda onde ele esta no arquivo; zlib + conversao rodam em paralelo depois do parse.
  size_t zOff = 0, zLen = 0, cnt = 0;
  u32 enc = 0;
  bool deferred = false;
};

// No da arvore binaria do FBX: nome, propriedades e filhos.
struct Node {
  std::string name;
  std::vector<Prop> props;
  std::vector<Node> kids;
  // Primeiro filho com esse nome, ou nullptr.
  const Node* child(const char* n) const {
    for (auto& k : kids) if (k.name == n) return &k;
    return nullptr;
  }
};

// So guardamos arrays de nos que o importador usa (ou pequenos): curvas de animacao enormes sao puladas.
inline bool wantsArray(const std::string& n) {
  return n == "Vertices" || n == "PolygonVertexIndex" || n == "Normals" || n == "NormalsIndex" || n == "UV" || n == "UVIndex";
}

// Leitor da arvore de nos do FBX binario. Confere tamanhos e limites antes de cada leitura.
class Parser {
public:
  // Guarda referencias ao buffer e as opcoes: o buffer precisa ficar vivo durante o parse.
  Parser(const std::vector<u8>& d, const ImportOptions& o) : d_(d), opt_(o) {}
  std::string error;
  bool limitHit = false; // o erro foi um limite de seguranca (TOOL-E241)
  size_t nodeCount = 0;
  u32 version = 0;

  // Le os nos de topo e os coloca como filhos de "root". Retorna false e preenche "error" em falha.
  bool parse(Node& root) {
    static const char kMagic[] = "Kaydara FBX Binary  ";
    if (d_.size() < 27 || std::memcmp(d_.data(), kMagic, 20) != 0) { error = "cabecalho FBX binario invalido"; return false; }
    std::memcpy(&version, d_.data() + 23, 4);
    if (version < 7000 || version > 7700) { error = "versao de FBX nao suportada: " + std::to_string(version) + " (suportadas: 7000-7700)"; return false; }
    size_t pos = 27;
    // Os nos de topo (FBXHeaderExtension, GlobalSettings, Objects, Connections...) sao filhos de uma raiz virtual.
    while (pos < d_.size()) {
      Node n;
      const int st = parseNode(pos, n, 0);
      if (st < 0) return false;
      if (st == 1) break; // registro nulo = fim da lista de nos de topo
      root.kids.push_back(std::move(n));
    }
    return finishArrays(root);
  }

  // Decodifica um array (inflate se enc == 1 e conversao para f32/i32) para p.ad / p.ai. Thread-safe: so toca em p e na saida.
  static bool decodeArray(const std::vector<u8>& d, Prop& p, size_t pos, size_t stored, size_t count, u32 enc, std::string& error) {
    const size_t es = (p.type == 'd' || p.type == 'l') ? 8 : (p.type == 'b' ? 1 : 4);
    const u8* src = d.data() + pos;
    std::vector<u8> inflated;
    if (enc == 1) {
      std::string err;
      const size_t raw = count * es;
      inflated.reserve(raw);
      if (!zlibDecompress(src, stored, inflated, raw, &err) || inflated.size() != raw) { error = "FBX: array comprimido invalido (" + err + ")"; return false; }
      src = inflated.data();
    }
    if (p.type == 'f' || p.type == 'd') p.ad.reserve(count);
    else p.ai.reserve(count);
    for (size_t k = 0; k < count; ++k) {
      const u8* e = src + k * es;
      switch (p.type) {
        case 'f': { f32 v; std::memcpy(&v, e, 4); p.ad.push_back(v); break; }
        case 'd': { f64 v; std::memcpy(&v, e, 8); p.ad.push_back(static_cast<f32>(v)); break; }
        case 'i': { int32_t v; std::memcpy(&v, e, 4); p.ai.push_back(v); break; }
        case 'l': { int64_t v; std::memcpy(&v, e, 8); p.ai.push_back(static_cast<i32>(std::clamp<i64>(v, std::numeric_limits<i32>::min(), std::numeric_limits<i32>::max()))); break; }
        default: p.ai.push_back(static_cast<i32>(*e)); break;
      }
    }
    return true;
  }

  // Decodifica em paralelo os arrays adiados da arvore ja montada (os enderecos dos Node/Prop ficam estaveis depois do parse).
  bool finishArrays(Node& root) {
    std::vector<Prop*> jobs;
    auto walk = [&](auto&& self, Node& n) -> void {
      for (auto& p : n.props) if (p.deferred) jobs.push_back(&p);
      for (auto& k : n.kids) self(self, k);
    };
    walk(walk, root);
    if (jobs.empty()) return true;
    std::atomic<bool> bad{false};
    std::mutex em;
    std::string firstErr;
    // Teto de threads: cada worker segura um array inflado (alguns MB); 8 mantem a RAM baixa numa maquina de 16 GB.
    auto& pool = ParallelPool::get();
    const size_t prevCap = pool.activeThreads();
    pool.setMaxActiveThreads(std::min<size_t>(8, prevCap));
    parallelFor(jobs.size(), 1, [&](size_t b, size_t e) {
      for (size_t i = b; i < e && !bad.load(std::memory_order_relaxed); ++i) {
        Prop& p = *jobs[i];
        std::string err;
        if (!decodeArray(d_, p, p.zOff, p.zLen, p.cnt, p.enc, err)) { std::lock_guard<std::mutex> l(em); if (!bad.exchange(true)) firstErr = err; }
        p.deferred = false;
      }
    });
    pool.setMaxActiveThreads(prevCap == pool.threads() ? 0 : prevCap);
    if (bad.load()) { error = firstErr; return false; }
    return true;
  }

private:
  const std::vector<u8>& d_;
  const ImportOptions& opt_;
  size_t bytesUsed_ = 0;

  bool chargeBytes(size_t add) {
    size_t next = 0;
    if (!checkedAdd(bytesUsed_, add, next) || next > opt_.limits.maxTotalBytes) {
      error = "FBX: orcamento total de memoria excedido";
      limitHit = true;
      return false;
    }
    bytesUsed_ = next;
    return true;
  }

  // Verdade se ha n bytes disponiveis a partir de pos.
  bool have(size_t pos, u64 n) const { return pos <= d_.size() && n <= d_.size() - pos; }
  // Le "bytes" bytes (1 a 8) little-endian a partir de pos, sem checar limites (use have antes).
  u64 rdU(size_t pos, int bytes) const { u64 v = 0; std::memcpy(&v, d_.data() + pos, static_cast<size_t>(bytes)); return v; } // little-endian

  // Retorna 0 = no lido, 1 = registro nulo, -1 = erro.
  int parseNode(size_t& pos, Node& node, size_t depth) {
    if (depth > opt_.limits.maxDepth) { error = "arvore FBX profunda demais"; limitHit = true; return -1; }
    const bool wide = version >= 7500; // a partir da 7500 os campos de cabecalho sao de 64 bits
    const size_t fw = wide ? 8 : 4, hs = 3 * fw + 1;
    if (!have(pos, hs)) { error = "FBX truncado (cabecalho de no)"; return -1; }
    const u64 endOff = rdU(pos, static_cast<int>(fw)), numProps = rdU(pos + fw, static_cast<int>(fw)), propLen = rdU(pos + 2 * fw, static_cast<int>(fw));
    const size_t nameLen = d_[pos + 3 * fw];
    if (endOff == 0 && numProps == 0 && propLen == 0 && nameLen == 0) { pos += hs; return 1; }
    if (++nodeCount > opt_.limits.maxNodes * 10) { error = "FBX com nos demais"; limitHit = true; return -1; }
    if (endOff > d_.size() || endOff < pos + hs + nameLen || propLen > endOff - (pos + hs + nameLen)) { error = "FBX: tamanhos de no inconsistentes"; return -1; }
    node.name.assign(reinterpret_cast<const char*>(d_.data() + pos + hs), nameLen);
    pos += hs + nameLen;
    const size_t propsEnd = pos + static_cast<size_t>(propLen);
    if (numProps > propLen) { error = "FBX: numero de propriedades inconsistente"; return -1; } // cada propriedade ocupa >= 1 byte
    const bool keep = wantsArray(node.name);
    node.props.reserve(static_cast<size_t>(numProps));
    for (u64 k = 0; k < numProps; ++k) {
      Prop p;
      if (!parseProp(pos, propsEnd, p, keep)) return -1;
      node.props.push_back(std::move(p));
    }
    if (pos != propsEnd) { error = "FBX: lista de propriedades com tamanho errado"; return -1; }
    while (pos < endOff) { // filhos ate EndOffset
      Node c;
      const int st = parseNode(pos, c, depth + 1);
      if (st < 0) return -1;
      if (st == 0) node.kids.push_back(std::move(c));
      if (pos > endOff) { error = "FBX: no filho ultrapassa o no pai"; return -1; }
    }
    pos = static_cast<size_t>(endOff);
    return 0;
  }

  // Le uma propriedade (escalar, string ou array) avancando pos. keepArrays = guarda o array inteiro; senao so os pequenos.
  bool parseProp(size_t& pos, size_t limit, Prop& p, bool keepArrays) {
    if (pos >= limit) { error = "FBX: propriedade fora da lista"; return false; }
    p.type = static_cast<char>(d_[pos++]);
    auto need = [&](u64 n) { return pos <= limit && n <= limit - pos; };
    switch (p.type) {
      case 'Y': if (!need(2)) break; { int16_t v; std::memcpy(&v, &d_[pos], 2); p.i = v; p.d = v; } pos += 2; return true;
      case 'C': if (!need(1)) break; p.i = d_[pos]; p.d = static_cast<f64>(p.i); pos += 1; return true;
      case 'I': if (!need(4)) break; { int32_t v; std::memcpy(&v, &d_[pos], 4); p.i = v; p.d = v; } pos += 4; return true;
      case 'F': if (!need(4)) break; { f32 v; std::memcpy(&v, &d_[pos], 4); p.d = v; p.i = static_cast<i64>(v); } pos += 4; return true;
      case 'D': if (!need(8)) break; std::memcpy(&p.d, &d_[pos], 8); p.i = static_cast<i64>(p.d); pos += 8; return true;
      case 'L': if (!need(8)) break; { int64_t v; std::memcpy(&v, &d_[pos], 8); p.i = v; p.d = static_cast<f64>(v); } pos += 8; return true;
      case 'S': case 'R': {
        if (!need(4)) break;
        const u32 len = static_cast<u32>(rdU(pos, 4));
        pos += 4;
        if (!need(len)) break;
        if (p.type == 'S' || len <= 4096u) { // pula blobs brutos grandes (ex.: Video embutido)
          if (!chargeBytes(len)) return false;
          p.s.assign(reinterpret_cast<const char*>(&d_[pos]), len);
        }
        pos += len;
        return true;
      }
      case 'f': case 'd': case 'l': case 'i': case 'b': {
        if (!need(12)) break;
        const u64 count = rdU(pos, 4), enc = rdU(pos + 4, 4), clen = rdU(pos + 8, 4);
        pos += 12;
        const size_t es = (p.type == 'd' || p.type == 'l') ? 8 : (p.type == 'b' ? 1 : 4);
        const u64 raw = count * es; // count < 2^32 e es <= 8: nao estoura u64
        if (count > opt_.limits.maxVertices * 8ull) { error = "FBX: array grande demais"; limitHit = true; return false; }
        const u64 stored = enc == 0 ? raw : clen;
        if ((enc != 0 && enc != 1) || !need(stored)) break;
        if (keepArrays || count <= 16) {
          size_t arrBytes = 0;
          if (!checkedMul(static_cast<size_t>(count), 4u, arrBytes) || !chargeBytes(arrBytes)) return false;
          if (keepArrays && count > 1024) { // grande: decodifica em paralelo em finishArrays()
            p.deferred = true; p.zOff = pos; p.zLen = static_cast<size_t>(stored); p.cnt = static_cast<size_t>(count); p.enc = static_cast<u32>(enc);
          } else if (!decodeArray(d_, p, pos, static_cast<size_t>(stored), static_cast<size_t>(count), static_cast<u32>(enc), error)) {
            return false;
          }
        }
        pos += static_cast<size_t>(stored);
        return true;
      }
      default: error = std::string("FBX: tipo de propriedade desconhecido '") + p.type + "'"; return false;
    }
    if (error.empty()) error = "FBX truncado (propriedade)";
    return false;
  }
};

// "Cubo\0\x01Model" -> "Cubo"
inline std::string cleanName(const std::string& s) { return s.substr(0, s.find('\0')); }

// Valor numerico de uma propriedade "P" de Properties70: P: "Nome", "Tipo", "Label", "Flags", v1, v2, ...
inline const Node* findP(const Node* props70, const char* name) {
  if (!props70) return nullptr;
  for (auto& k : props70->kids)
    if (k.name == "P" && !k.props.empty() && k.props[0].s == name) return &k;
  return nullptr;
}
// No "Properties70" de um no, ou nullptr.
inline const Node* props70Of(const Node& n) { return n.child("Properties70"); }
// Le uma propriedade P de Properties70 como Vec3 (valores nas colunas 4 a 6); devolve "def" se ausente.
inline Vec3 vec3P(const Node* props70, const char* name, Vec3 def) {
  const Node* p = findP(props70, name);
  if (!p || p->props.size() < 7) return def;
  return {static_cast<f32>(p->props[4].d), static_cast<f32>(p->props[5].d), static_cast<f32>(p->props[6].d)};
}
// Le uma propriedade P de Properties70 como numero (coluna 4); devolve "def" se ausente.
inline f64 numP(const Node* props70, const char* name, f64 def) {
  const Node* p = findP(props70, name);
  return (p && p->props.size() > 4) ? p->props[4].d : def;
}

constexpr f32 kDeg2Rad = 3.14159265f / 180.f;

// Rotacao de Euler do FBX. Para a ordem listada [a,b,c] o FBX aplica a, depois b, depois c: R = Rc * Rb * Ra.
inline Mat4 eulerMatrix(Vec3 deg, int order) {
  static const int perm[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 2, 0}, {1, 0, 2}, {2, 0, 1}, {2, 1, 0}}; // XYZ,XZY,YZX,YXZ,ZXY,ZYX
  const f32 ang[3] = {deg.x * kDeg2Rad, deg.y * kDeg2Rad, deg.z * kDeg2Rad};
  auto axis = [&](int a) { return a == 0 ? Mat4::rotationX(ang[0]) : a == 1 ? Mat4::rotationY(ang[1]) : Mat4::rotationZ(ang[2]); };
  const int* p = perm[order >= 0 && order < 6 ? order : 0];
  return axis(p[2]) * axis(p[1]) * axis(p[0]);
}
inline Mat4 transposeRot(const Mat4& r) { Mat4 t; for (int c = 0; c < 3; ++c) for (int row = 0; row < 3; ++row) t.m[c][row] = r.m[row][c]; return t; } // inversa de uma rotacao

// Modelo intermediario lido do FBX: id, pai, transformacao local, geometrias e materiais ligados.
struct Model {
  i64 id = 0, parent = 0;
  std::string name;
  Mat4 local;
  std::vector<i64> geoms;
  std::vector<i64> materials; // materiais ligados ao modelo, na ordem do arquivo (a LayerElementMaterial aponta para eles)
};

// Malha em construcao que solda cantos identicos na chegada: a malha expandida (1 vertice por canto) nunca
// existe inteira na memoria. Tabela aberta so com indices: 8 bytes por vertice, comparados contra a propria malha.
struct Welder {
  Mesh mesh;
  std::vector<u32> table; // indice + 1; 0 = livre
  static u64 hash(const Vec3& p, const Vec3& n, const f32* uv) {
    u32 w[8] = {};
    std::memcpy(w, &p, 12); std::memcpy(w + 3, &n, 12);
    if (uv) std::memcpy(w + 6, uv, 8);
    u64 h = 0x9E3779B97F4A7C15ull;
    for (u32 v : w) { h = (h ^ v) * 0x100000001B3ull; h ^= h >> 29; }
    return h;
  }
  // Acrescenta o indice do canto; true se ele criou um vertice novo. uv == nullptr: malha sem uv.
  bool add(const Vec3& p, const Vec3& n, const f32* uv) {
    if (mesh.pos.size() * 2 >= table.size()) grow(uv != nullptr);
    const size_t mask = table.size() - 1;
    for (size_t s = hash(p, n, uv) & mask;; s = (s + 1) & mask) {
      if (!table[s]) {
        table[s] = static_cast<u32>(mesh.pos.size()) + 1;
        mesh.idx.push_back(static_cast<u32>(mesh.pos.size()));
        mesh.pos.push_back(p); mesh.normal.push_back(n);
        if (uv) mesh.uv.insert(mesh.uv.end(), uv, uv + 2);
        return true;
      }
      const u32 i = table[s] - 1;
      if (std::memcmp(&mesh.pos[i], &p, 12) == 0 && std::memcmp(&mesh.normal[i], &n, 12) == 0 && (!uv || std::memcmp(&mesh.uv[2 * i], uv, 8) == 0)) {
        mesh.idx.push_back(i);
        return false;
      }
    }
  }
  void grow(bool hasUv) {
    table.assign(table.empty() ? 64 : table.size() * 2, 0);
    const size_t mask = table.size() - 1;
    for (size_t i = 0; i < mesh.pos.size(); ++i) {
      size_t s = hash(mesh.pos[i], mesh.normal[i], hasUv ? &mesh.uv[2 * i] : nullptr) & mask;
      while (table[s]) s = (s + 1) & mask;
      table[s] = static_cast<u32>(i) + 1;
    }
  }
};

} // namespace fbx_detail

// Importa um FBX binario em memoria. Aplica escala e eixo "up" se pedido em opt. Devolve erro para ASCII.
inline ImportResult importFbx(const std::vector<u8>& bytes, const ImportOptions& opt = {}) {
  using namespace fbx_detail;
  if (bytes.size() >= 5 && std::memcmp(bytes.data(), "; FBX", 5) == 0)
    return failure("FBX em formato ASCII nao e suportado; exporte como FBX binario");
  const auto tA = std::chrono::steady_clock::now();
  auto msSince = [](std::chrono::steady_clock::time_point t) { return static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count()); };
  Node root;
  Parser parser(bytes, opt);
  if (!parser.parse(root)) return failure(parser.error, parser.limitHit ? code::kImportLimit : code::kImportFail);
  const long long msParse = msSince(tA);
  const auto tB = std::chrono::steady_clock::now();
  ImportResult res;
  res.model.format = "FBX";
  ModelData& md = res.model;

  // ---- GlobalSettings: escala da unidade e eixo "up" ----
  Mat4 sceneRoot;
  if (const Node* gs = root.child("GlobalSettings")) {
    const Node* p70 = props70Of(*gs);
    if (opt.applyUnitScale && findP(p70, "UnitScaleFactor")) {
      const f32 f = static_cast<f32>(numP(p70, "UnitScaleFactor", 1.0)) / 100.f; // 1.0 = centimetro; queremos metros
      if (f > 0.f) sceneRoot = Mat4::scale({f, f, f}) * sceneRoot;
    }
    if (opt.applyUpAxis) {
      const int up = static_cast<int>(numP(p70, "UpAxis", 1)), sign = static_cast<int>(numP(p70, "UpAxisSign", 1));
      Mat4 r;
      if (up == 2) r = Mat4::rotationX((sign >= 0 ? -90.f : 90.f) * kDeg2Rad);      // Z-up -> Y-up: (x,y,z) -> (x,z,-y)
      else if (up == 0) r = Mat4::rotationZ((sign >= 0 ? 90.f : -90.f) * kDeg2Rad); // X-up -> Y-up
      else if (sign < 0) r = Mat4::rotationX(180.f * kDeg2Rad);
      sceneRoot = sceneRoot * r;
    }
  }

  // ---- Objects ----
  const Node* objects = root.child("Objects");
  const Node* conns = root.child("Connections");
  if (!objects) return failure("FBX sem no 'Objects'");
  std::map<i64, const Node*> geoNodes, matNodes;
  std::map<i64, std::string> texPaths, videoPaths;
  std::map<i64, Model> models;
  auto readTexPath = [](const Node& n) {
    for (const char* k : {"RelativeFilename", "FileName"}) {
      if (const Node* sub = n.child(k); sub && !sub->props.empty() && !sub->props[0].s.empty()) {
        std::string s = sub->props[0].s;
        for (char& c : s) if (c == '\\') c = '/';
        return s;
      }
    }
    return std::string{};
  };
  for (const Node& o : objects->kids) {
    if (o.props.empty()) continue;
    const i64 id = o.props[0].i;
    if (o.name == "Geometry" && o.props.size() >= 3 && o.props[2].s == "Mesh") geoNodes[id] = &o;
    else if (o.name == "Material") matNodes[id] = &o;
    else if (o.name == "Texture") texPaths[id] = readTexPath(o);
    else if (o.name == "Video") videoPaths[id] = readTexPath(o);
    else if (o.name == "Model") {
      if (models.size() >= opt.limits.maxNodes) return failure("FBX com modelos demais", code::kImportLimit);
      Model m;
      m.id = id;
      m.name = o.props.size() > 1 ? cleanName(o.props[1].s) : "model";
      const Node* p70 = props70Of(o);
      const int order = static_cast<int>(numP(p70, "RotationOrder", 0));
      // Transformacao local completa do FBX (sem pivos/offsets): T * Rpre * R * inv(Rpost) * S
      const Mat4 T = Mat4::translation(vec3P(p70, "Lcl Translation", {0, 0, 0}));
      const Mat4 S = Mat4::scale(vec3P(p70, "Lcl Scaling", {1, 1, 1}));
      const Mat4 R = eulerMatrix(vec3P(p70, "Lcl Rotation", {0, 0, 0}), order);
      const Mat4 Rpre = eulerMatrix(vec3P(p70, "PreRotation", {0, 0, 0}), 0);
      const Mat4 RpostInv = transposeRot(eulerMatrix(vec3P(p70, "PostRotation", {0, 0, 0}), 0));
      m.local = T * Rpre * R * RpostInv * S;
      models[id] = std::move(m);
    }
  }
  // ---- Connections: filho -> pai (OO = objeto-objeto, OP = objeto-propriedade) ----
  struct MatTextures { std::string albedo, normal, specular, emissive; };
  struct OpTexLink { i64 tex, mat; std::string prop; };
  std::map<i64, MatTextures> matTexs;
  std::vector<OpTexLink> opTexLinks;
  if (conns)
    for (const Node& c : conns->kids) {
      if (c.name != "C" || c.props.size() < 3) continue;
      const std::string& kind = c.props[0].s;
      const i64 child = c.props[1].i, parent = c.props[2].i;
      if (kind == "OO") {
        auto pm = models.find(parent);
        if (geoNodes.count(child) && pm != models.end()) pm->second.geoms.push_back(child);
        else if (matNodes.count(child) && pm != models.end()) pm->second.materials.push_back(child);
        else if (models.count(child)) models[child].parent = parent; // pai 0 = raiz da cena
        else if (auto vit = videoPaths.find(child); vit != videoPaths.end()) {
          if (auto tit = texPaths.find(parent); tit != texPaths.end() && tit->second.empty()) tit->second = vit->second;
        }
      } else if (kind == "OP" && c.props.size() >= 4 && texPaths.count(child) && matNodes.count(parent)) {
        opTexLinks.push_back({child, parent, c.props[3].s});
      }
    }
  auto assignMatTex = [](std::string& dst, const std::string& path) {
    if (dst.empty() && !path.empty()) dst = path;
  };
  for (const auto& l : opTexLinks) {
    const std::string& path = texPaths[l.tex];
    if (path.empty()) continue;
    MatTextures& mt = matTexs[l.mat];
    if (l.prop == "DiffuseColor" || l.prop == "Diffuse" || l.prop == "BaseColor") assignMatTex(mt.albedo, path);
    else if (l.prop == "NormalMap" || l.prop == "Bump" || l.prop == "Normal") assignMatTex(mt.normal, path);
    else if (l.prop == "SpecularColor") assignMatTex(mt.specular, path);
    else if (l.prop == "EmissiveColor") assignMatTex(mt.emissive, path);
  }

  // Hierarquia: cada Model vira um no (ordem de visita: pai antes do filho). Raizes = modelos sem pai.
  // A transformacao de uma raiz inclui sceneRoot (escala da unidade e eixo "up" do arquivo).
  std::map<i64, std::vector<i64>> kids;
  std::vector<i64> rootIds;
  for (const auto& [id, m] : models) {
    if (m.parent != 0 && models.count(m.parent)) kids[m.parent].push_back(id);
    else rootIds.push_back(id);
  }
  std::map<i64, int> nodeOf;
  auto addNode = [&](auto&& self, i64 id, int parentNode, size_t depth) -> bool {
    if (depth > opt.limits.maxDepth) return false;
    if (md.nodes.size() >= opt.limits.maxNodes) return false;
    const Model& m = models[id];
    ModelNode n;
    n.name = m.name;
    n.parent = parentNode;
    n.local = parentNode < 0 ? sceneRoot * m.local : m.local;
    const int me = static_cast<int>(md.nodes.size());
    md.nodes.push_back(std::move(n));
    nodeOf[id] = me;
    for (i64 k : kids[id]) if (!self(self, k, me, depth + 1)) return false;
    return true;
  };
  for (i64 r : rootIds) if (!addNode(addNode, r, -1, 0)) return failure("FBX: hierarquia de modelos profunda demais ou com ciclo", code::kImportLimit);
  if (nodeOf.size() != models.size()) md.warnings.push_back("modelos em ciclo de hierarquia ignorados");

  const long long msGraph = msSince(tB);
  const auto tC = std::chrono::steady_clock::now();
  // Cache de geometrias ja parseadas por id FBX para compartilhar tool::Mesh entre nos instanciados.
  struct CachedFbxPart { int slotKey = 0; std::shared_ptr<const Mesh> mesh; };
  std::unordered_map<i64, std::vector<CachedFbxPart>> geomCache;
  size_t warnNoVerts = 0, warnDroppedPolys = 0, warnNoNormals = 0, warnEmptyMeshes = 0, warnBadTris = 0;
  size_t totalVerts = 0; // vertices unicos ja criados (instancias nao contam de novo)

  for (auto& [id, m] : models) {
    if (m.geoms.empty()) continue;
    const auto nit = nodeOf.find(id);
    if (nit == nodeOf.end()) continue;
    const int node = nit->second;
    // Material e texturas do slot k do modelo; slot invalido cai no material padrao.
    auto applySlotMaterial = [&](int k, ModelPart& part) {
      Material& mat = part.material;
      mat = Material{};
      mat.albedo = {0.8f, 0.8f, 0.8f}; mat.metallic = 0.f; mat.roughness = 0.6f;
      if (k >= 0 && static_cast<size_t>(k) < m.materials.size()) {
        const i64 matId = m.materials[static_cast<size_t>(k)];
        const auto mit = matNodes.find(matId);
        if (mit != matNodes.end()) {
          const Node* p70 = props70Of(*mit->second);
          const Vec3 dc = vec3P(p70, "DiffuseColor", vec3P(p70, "Diffuse", {0.8f, 0.8f, 0.8f}));
          const f32 df = static_cast<f32>(numP(p70, "DiffuseFactor", 1.0));
          mat.albedo = dc * df;
          const Node* sn = findP(p70, "ShininessExponent");
          if (!sn) sn = findP(p70, "Shininess");
          if (sn && sn->props.size() > 4 && sn->props[4].d >= 0.0)
            mat.roughness = std::clamp(std::sqrt(2.f / (static_cast<f32>(sn->props[4].d) + 2.f)), 0.04f, 1.f);
          const Vec3 ec = vec3P(p70, "EmissiveColor", vec3P(p70, "Emissive", {0.f, 0.f, 0.f}));
          const f32 ef = static_cast<f32>(numP(p70, "EmissiveFactor", 1.0));
          if ((ec.x > 0.f || ec.y > 0.f || ec.z > 0.f) && ef > 0.f)
            mat.emissive = {std::max(0.f, ec.x) * ef, std::max(0.f, ec.y) * ef, std::max(0.f, ec.z) * ef};
        }
        if (auto tit = matTexs.find(matId); tit != matTexs.end()) {
          part.albedoTex = tit->second.albedo;
          part.normalTex = tit->second.normal;
          part.specularTex = tit->second.specular;
          part.emissiveTex = tit->second.emissive;
        }
      }
    };
    for (i64 gid : m.geoms) {
      if (auto git = geomCache.find(gid); git != geomCache.end()) {
        for (const auto& cp : git->second) {
          ModelPart part;
          part.name = git->second.size() > 1 ? m.name + "." + std::to_string(cp.slotKey) : m.name;
          part.sharedMesh = cp.mesh;
          applySlotMaterial(cp.slotKey, part);
          part.node = node;
          md.nodes[static_cast<size_t>(node)].parts.push_back(static_cast<int>(md.parts.size()));
          md.parts.push_back(std::move(part));
        }
        continue;
      }
      const Node& g = *geoNodes[gid];
      const Node *vn = g.child("Vertices"), *pn = g.child("PolygonVertexIndex");
      if (!vn || !pn || vn->props.empty() || pn->props.empty()) { ++warnNoVerts; continue; }
      const std::vector<f32>& V = vn->props[0].ad;
      const std::vector<i32>& P = pn->props[0].ai;
      const size_t nCtrl = V.size() / 3;

      // Camada de atributo (normais/UV): como mapear "canto do poligono" -> valor.
      struct Layer { std::string map, ref; const std::vector<f32>* data = nullptr; const std::vector<i32>* index = nullptr; };
      auto layer = [&](const char* nodeName, const char* dataName, const char* idxName) {
        Layer L;
        const Node* ln = g.child(nodeName);
        if (!ln) return L;
        if (auto* mp = ln->child("MappingInformationType"); mp && !mp->props.empty()) L.map = mp->props[0].s;
        if (auto* rf = ln->child("ReferenceInformationType"); rf && !rf->props.empty()) L.ref = rf->props[0].s;
        if (auto* dn = ln->child(dataName); dn && !dn->props.empty()) L.data = &dn->props[0].ad;
        if (auto* in = ln->child(idxName); in && !in->props.empty()) L.index = &in->props[0].ai;
        return L;
      };
      const Layer ln = layer("LayerElementNormal", "Normals", "NormalsIndex"), lu = layer("LayerElementUV", "UV", "UVIndex");
      // Indice de dado para (canto p, ponto de controle c, poligono q), conforme o mapeamento declarado.
      auto slot = [&](const Layer& L, size_t p, size_t c, size_t q, size_t& out) {
        if (!L.data) return false;
        size_t s = L.map == "ByPolygonVertex" ? p : (L.map == "ByVertice" || L.map == "ByVertex" || L.map == "ByControlPoint") ? c : L.map == "ByPolygon" ? q : L.map == "AllSame" ? 0 : static_cast<size_t>(-1);
        if (s == static_cast<size_t>(-1)) return false;
        if (L.ref == "IndexToDirect" || L.ref == "Index") {
          if (!L.index || s >= L.index->size() || (*L.index)[s] < 0) return false;
          s = static_cast<size_t>((*L.index)[s]);
        }
        out = s;
        return true;
      };

      // Material de cada poligono (LayerElementMaterial): o valor e o slot na lista de materiais do modelo.
      std::vector<i32> matIdx;
      std::string matMap;
      if (const Node* mln = g.child("LayerElementMaterial")) {
        if (auto* mp = mln->child("MappingInformationType"); mp && !mp->props.empty()) matMap = mp->props[0].s;
        if (auto* ma = mln->child("Materials"); ma && !ma->props.empty()) matIdx = ma->props[0].ai;
      }
      auto slotOf = [&](size_t q) -> int {
        if (matIdx.empty()) return 0;
        const size_t s = matMap == "AllSame" ? 0 : q;
        return (s < matIdx.size() && matIdx[s] >= 0) ? static_cast<int>(matIdx[s]) : 0;
      };

      const bool hasN = ln.data != nullptr, hasUv = lu.data != nullptr;
      // Sem normais no arquivo a normal e plana. Com um so material o canto repetido no leque fica com a normal
      // do ultimo triangulo que o usa; com varios, cada triangulo tem a sua. Precisa saber antes de soldar.
      bool oneSlot = true;
      if (!hasN && !matIdx.empty()) {
        size_t n = 0, poly = 0;
        int first = -1;
        bool ok = true;
        for (i32 v : P) {
          const i64 c = v < 0 ? ~v : v;
          ok = ok && static_cast<size_t>(c) < nCtrl;
          ++n;
          if (v >= 0) continue;
          if (ok && n >= 3) { const int k = slotOf(poly); if (first < 0) first = k; oneSlot = oneSlot && k == first; }
          n = 0; ok = true; ++poly;
        }
      }
      struct Corner { Vec3 pos, normal; f32 uv[2]; };
      std::map<int, Welder> bySlot; // uma sub-malha por material
      std::vector<Corner> poly;     // cantos do poligono corrente
      bool polyOk = true;
      size_t q = 0, droppedPolys = 0;
      for (size_t p = 0; p < P.size(); ++p) {
        // Fim de poligono = indice negativo (o valor real e ~v = -v-1).
        const bool endOfPoly = P[p] < 0;
        const i64 ctrl64 = endOfPoly ? ~P[p] : P[p];
        const bool valid = ctrl64 >= 0 && static_cast<size_t>(ctrl64) < nCtrl;
        const size_t c = valid ? static_cast<size_t>(ctrl64) : 0;
        if (!valid) polyOk = false;
        Corner k{};
        if (valid) k.pos = {V[3 * c], V[3 * c + 1], V[3 * c + 2]};
        size_t s = 0;
        if (hasN) {
          Vec3 n{0, 1, 0};
          if (slot(ln, p, c, q, s) && 3 * s + 2 < ln.data->size()) n = {(*ln.data)[3 * s], (*ln.data)[3 * s + 1], (*ln.data)[3 * s + 2]};
          k.normal = normalize(n);
        }
        if (hasUv && slot(lu, p, c, q, s) && 2 * s + 1 < lu.data->size()) { k.uv[0] = (*lu.data)[2 * s]; k.uv[1] = 1.f - (*lu.data)[2 * s + 1]; } // V invertido
        poly.push_back(k);
        if (!endOfPoly) continue;
        if (polyOk && poly.size() >= 3) {
          Welder& w = bySlot[slotOf(q)];
          const size_t last = poly.size() - 2;
          for (size_t t = 1; t <= last; ++t) // leque
            for (size_t i : {size_t(0), t, t + 1}) {
              Vec3 n = poly[i].normal;
              if (!hasN) {
                const size_t f = !oneSlot ? t : (i == 0 || i > last) ? last : i;
                n = normalize(cross(poly[f].pos - poly[0].pos, poly[f + 1].pos - poly[0].pos));
              }
              if (w.add(poly[i].pos, n, hasUv ? poly[i].uv : nullptr) && ++totalVerts > opt.limits.maxVertices)
                return failure("modelo excede o limite de vertices", code::kImportLimit);
            }
        } else ++droppedPolys;
        poly.clear();
        polyOk = true;
        ++q;
      }
      if (droppedPolys) warnDroppedPolys += droppedPolys;
      if (!hasN) ++warnNoNormals;
      if (bySlot.empty()) ++warnEmptyMeshes;
      auto& cached = geomCache[gid];
      for (auto& [slotKey, w] : bySlot) {
        Mesh sub = std::move(w.mesh);
        w.table = {};
        sub.pos.shrink_to_fit(); sub.normal.shrink_to_fit(); sub.uv.shrink_to_fit(); sub.idx.shrink_to_fit();
        const std::string partName = bySlot.size() > 1 ? m.name + "." + std::to_string(slotKey) : m.name;
        std::vector<std::string> partWarns;
        const bool okMesh = finalizeMesh(sub, partWarns, partName, /*smooth=*/false); // normais ja preenchidas
        if (!partWarns.empty()) ++warnBadTris;
        if (!okMesh) { ++warnEmptyMeshes; continue; }
        std::shared_ptr<const Mesh> shared = std::make_shared<Mesh>(std::move(sub));
        cached.push_back({slotKey, shared});
        // A malha fica no espaco local do no (a hierarquia aplica a transformacao).
        ModelPart part;
        part.name = partName;
        part.sharedMesh = std::move(shared);
        applySlotMaterial(slotKey, part);
        part.node = node;
        md.nodes[static_cast<size_t>(node)].parts.push_back(static_cast<int>(md.parts.size()));
        md.parts.push_back(std::move(part));
      }
    }
  }
  logInfo("FBX fases: parse " + std::to_string(msParse) + " ms (inclui zlib+conversao em paralelo), objetos/hierarquia " + std::to_string(msGraph) + " ms, conversao de malhas " + std::to_string(msSince(tC)) + " ms");
  const bool hasAnim = root.child("Takes") || objects->child("AnimationStack");
  root = Node{};
  if (md.parts.empty()) return failure("o arquivo FBX nao tem malhas");
  normalizeNodes(md);
  if (warnNoVerts) md.warnings.push_back(std::to_string(warnNoVerts) + " geometria(s) sem vertices/poligonos ignorada(s)");
  if (warnDroppedPolys) md.warnings.push_back(std::to_string(warnDroppedPolys) + " poligono(s) invalido(s) ignorado(s)");
  if (warnNoNormals) md.warnings.push_back(std::to_string(warnNoNormals) + " malha(s) sem normais no arquivo; calculadas por face");
  if (warnEmptyMeshes) md.warnings.push_back(std::to_string(warnEmptyMeshes) + " malha(s) vazia(s) ignorada(s)");
  if (warnBadTris) md.warnings.push_back(std::to_string(warnBadTris) + " parte(s) com triangulos invalidos removidos");
  if (hasAnim) md.warnings.push_back("animacoes ignoradas (ainda nao suportadas)");
  for (auto& w : md.warnings) debug().report(code::kImportWarn, Severity::Warning, "FBX: " + w);
  res.ok = true;
  return res;
}

} // namespace tool::assets
