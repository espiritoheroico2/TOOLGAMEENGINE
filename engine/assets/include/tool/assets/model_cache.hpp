// ToolEngine - cache binario de modelos importados (Q-197: abrir o editor mais rapido).
//
// Importar um FBX grande (inflate + triangulacao) custa segundos a cada abertura. Depois de um import bem-sucedido o
// ModelData inteiro (malhas, materiais, hierarquia, caminhos de textura) e gravado num arquivo; a proxima abertura le o
// arquivo com uma leitura grande e copia os arrays (em paralelo).
//
//  * Chave: nome do arquivo de origem, tamanho, data de modificacao, kModelImporterVersion e as opcoes de import.
//    Qualquer diferenca = cache velho = import normal (e o cache e reescrito).
//  * Cache corrompido, curto ou de outra versao NUNCA derruba: load() devolve false e o chamador importa normalmente.
//  * Escrita atomica: grava em "<cache>.tmp" e renomeia, entao um crash no meio nao deixa um cache pela metade.
//  * Local: pasta ".cache" ao lado do arquivo de origem (o projeto nao tem pasta Library; o export ignora pastas com ponto).
//  * Formato local da maquina (little-endian, structs como estao na memoria): kModelImporterVersion e os tamanhos de
//    Material/Mat4/Mesh no cabecalho invalidam o cache se o layout mudar. Nao e formato de troca entre maquinas.
//  * Material guarda ponteiros de textura: sao gravados nulos (o editor liga as texturas depois do import).
#pragma once
#include "tool/assets/import.hpp"
#include "tool/core/parallel.hpp"

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <type_traits>
#include <unordered_map>
#include <thread>
#include <functional>

namespace tool::assets::modelcache {

// Sobe quando o importador (fbx/gltf/obj/model.hpp) passa a produzir dados diferentes para o mesmo arquivo.
inline constexpr u32 kModelImporterVersion = 2; // 2: FBX soldado, texturas de glTF e MTL

static_assert(std::is_trivially_copyable_v<Material> && std::is_trivially_copyable_v<Mat4> && sizeof(Vec3) == 3 * sizeof(f32), "cache copia estes tipos como bytes");

struct Key {
  std::string name;   // nome do arquivo de origem (sem pasta: o projeto pode ser movido)
  u64 size = 0;
  i64 mtime = 0;      // last_write_time em ticks
  u32 options = 0;    // bits de ImportOptions
};

inline u32 optionBits(const ImportOptions& o) { return (o.applyUnitScale ? 1u : 0u) | (o.applyUpAxis ? 2u : 0u); }

// Chave do arquivo de origem; false se nao der para ler tamanho/data (sem cache nesse caso).
inline bool makeKey(const std::string& srcPath, const ImportOptions& opt, Key& k) {
  std::error_code ec;
  const std::filesystem::path p(srcPath);
  const auto sz = std::filesystem::file_size(p, ec);
  if (ec) return false;
  const auto mt = std::filesystem::last_write_time(p, ec);
  if (ec) return false;
  k.name = p.filename().generic_string();
  k.size = sz;
  k.mtime = static_cast<i64>(mt.time_since_epoch().count());
  k.options = optionBits(opt);
  return true;
}

// <pasta do arquivo>/.cache/<arquivo>.tmc
inline std::string cachePathFor(const std::string& srcPath) {
  const std::filesystem::path p(srcPath);
  return (p.parent_path() / ".cache" / (p.filename().string() + ".tmc")).string();
}

namespace detail {

inline constexpr char kMagic[8] = {'T', 'M', 'C', 'A', 'C', 'H', 'E', '1'};

// Hash de 64 bits por palavra (rapido: ~GB/s). So detecta corrupcao acidental, nao e criptografico.
inline u64 hashBytes(const u8* d, size_t n) {
  u64 h = 0x9E3779B97F4A7C15ull;
  size_t i = 0;
  for (; i + 8 <= n; i += 8) { u64 w; std::memcpy(&w, d + i, 8); h = (h ^ w) * 0x100000001B3ull; h ^= h >> 29; }
  for (; i < n; ++i) h = (h ^ d[i]) * 0x100000001B3ull;
  return h;
}

struct Writer {
  std::vector<u8> buf;
  void raw(const void* p, size_t n) { const auto* b = static_cast<const u8*>(p); buf.insert(buf.end(), b, b + n); }
  template <class T> void put(const T& v) { raw(&v, sizeof v); }
  void str(const std::string& s) { put<u32>(static_cast<u32>(s.size())); raw(s.data(), s.size()); }
  template <class T> void vec(const std::vector<T>& v) { if (!v.empty()) raw(v.data(), v.size() * sizeof(T)); }
};

struct Reader {
  const u8* d = nullptr;
  size_t n = 0, pos = 0;
  bool ok = true;
  bool have(u64 k) const { return ok && k <= n - pos; }
  template <class T> bool get(T& v) { if (!have(sizeof v)) { ok = false; return false; } std::memcpy(&v, d + pos, sizeof v); pos += sizeof v; return true; }
  bool str(std::string& s) {
    u32 len = 0;
    if (!get(len) || !have(len)) { ok = false; return false; }
    s.assign(reinterpret_cast<const char*>(d + pos), len);
    pos += len;
    return true;
  }
  // Reserva o trecho de k bytes e devolve o ponteiro (a copia fica para depois, em paralelo).
  const u8* span(u64 k) { if (!have(k)) { ok = false; return nullptr; } const u8* p = d + pos; pos += static_cast<size_t>(k); return p; }
};

// Uma malha pendente de copia: onde estao os bytes de cada array.
struct MeshJob { Mesh* dst; const u8 *pos, *normal, *idx, *uv; };

} // namespace detail

// Grava o cache (atomico). false = nao gravou (pasta sem permissao etc.; o editor segue sem cache).
inline bool save(const std::string& cachePath, const Key& key, const ModelData& md) {
  using namespace detail;
  Writer w;
  w.raw(kMagic, sizeof kMagic);
  w.put(kModelImporterVersion);
  w.put<u32>(static_cast<u32>(sizeof(Material)));
  w.put<u32>(static_cast<u32>(sizeof(Mat4)));
  w.put<u32>(static_cast<u32>(sizeof(Vec3)));
  w.put(key.size); w.put(key.mtime); w.put(key.options); w.str(key.name);
  w.str(md.format);
  // Malhas unicas: instancias (sharedMesh) apontam para o mesmo item; malha propria da parte vira item proprio.
  std::vector<const Mesh*> meshes;
  std::unordered_map<const Mesh*, u32> index;
  std::vector<u32> partMesh(md.parts.size());
  for (size_t i = 0; i < md.parts.size(); ++i) {
    const Mesh* m = &md.parts[i].meshRef();
    auto [it, fresh] = index.try_emplace(m, static_cast<u32>(meshes.size()));
    if (fresh) meshes.push_back(m);
    partMesh[i] = it->second;
  }
  w.put<u32>(static_cast<u32>(meshes.size()));
  for (const Mesh* m : meshes) {
    w.put<u64>(m->pos.size()); w.put<u64>(m->normal.size()); w.put<u64>(m->idx.size()); w.put<u64>(m->uv.size()); w.put(m->revision);
    w.vec(m->pos); w.vec(m->normal); w.vec(m->idx); w.vec(m->uv);
  }
  w.put<u32>(static_cast<u32>(md.parts.size()));
  for (size_t i = 0; i < md.parts.size(); ++i) {
    const ModelPart& p = md.parts[i];
    w.str(p.name); w.put(partMesh[i]); w.put<u8>(p.sharedMesh ? 1 : 0);
    Material mat = p.material; mat.albedoMap = nullptr; mat.normalMap = nullptr;
    w.put(mat); w.put<i32>(p.node);
    w.str(p.albedoTex); w.str(p.normalTex); w.str(p.specularTex); w.str(p.emissiveTex);
  }
  w.put<u32>(static_cast<u32>(md.nodes.size()));
  for (const ModelNode& n : md.nodes) {
    w.str(n.name); w.put<i32>(n.parent); w.put(n.local);
    w.put<u32>(static_cast<u32>(n.parts.size()));
    for (int pi : n.parts) w.put<i32>(pi);
  }
  w.put<u32>(static_cast<u32>(md.warnings.size()));
  for (const auto& s : md.warnings) w.str(s);
  w.put<u64>(hashBytes(w.buf.data(), w.buf.size()));   // hash de tudo que veio antes

  std::error_code ec;
  const std::filesystem::path cp(cachePath);
  std::filesystem::create_directories(cp.parent_path(), ec);
  // Um arquivo por thread: a carga em segundo plano pode gravar o mesmo modelo junto com a principal.
  const std::string tmp = cachePath + "." + std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id())) + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(w.buf.data()), static_cast<std::streamsize>(w.buf.size()));
    f.flush();
    if (!f) { f.close(); std::filesystem::remove(tmp, ec); return false; }
  }
  std::filesystem::rename(tmp, cp, ec);   // no Windows e no POSIX substitui o destino
  if (ec) { std::filesystem::remove(tmp, ec); return false; }
  return true;
}

// Le o cache. false = ausente, velho, corrompido ou de outro layout: o chamador importa normalmente. `md` so e
// preenchido (e so entao) quando devolve true.
inline bool load(const std::string& cachePath, const Key& key, ModelData& md) {
  using namespace detail;
  std::vector<u8> file;
  {
    std::ifstream f(cachePath, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const std::streamoff sz = f.tellg();
    if (sz < 64 || static_cast<u64>(sz) > (u64{1} << 33)) return false;   // < cabecalho ou > 8 GB: nao e nosso
    file.resize(static_cast<size_t>(sz));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(file.data()), sz);
    if (!f) return false;
  }
  if (file.size() < sizeof(u64)) return false;
  const size_t body = file.size() - sizeof(u64);
  u64 want = 0;
  std::memcpy(&want, file.data() + body, sizeof want);
  Reader r{file.data(), body};
  if (!r.have(sizeof kMagic) || std::memcmp(r.d, kMagic, sizeof kMagic) != 0) return false;
  r.pos = sizeof kMagic;
  u32 ver = 0, szMat = 0, szMat4 = 0, szVec3 = 0, opts = 0;
  u64 srcSize = 0;
  i64 mtime = 0;
  std::string name;
  if (!r.get(ver) || !r.get(szMat) || !r.get(szMat4) || !r.get(szVec3) || !r.get(srcSize) || !r.get(mtime) || !r.get(opts) || !r.str(name)) return false;
  if (ver != kModelImporterVersion || szMat != sizeof(Material) || szMat4 != sizeof(Mat4) || szVec3 != sizeof(Vec3)) return false;
  if (srcSize != key.size || mtime != key.mtime || opts != key.options || name != key.name) return false;   // origem mudou
  if (hashBytes(file.data(), body) != want) return false;                                                    // corrompido

  ModelData out;
  if (!r.str(out.format)) return false;
  u32 nMesh = 0;
  if (!r.get(nMesh) || !r.have(static_cast<u64>(nMesh) * 40)) return false;   // cada malha ocupa >= 40 bytes de cabecalho
  std::vector<std::shared_ptr<Mesh>> meshes(nMesh);
  std::vector<MeshJob> jobs;
  jobs.reserve(nMesh);
  for (u32 i = 0; i < nMesh; ++i) {
    u64 np = 0, nn = 0, ni = 0, nu = 0;
    u32 rev = 0;
    if (!r.get(np) || !r.get(nn) || !r.get(ni) || !r.get(nu) || !r.get(rev)) return false;
    const u64 lim = (u64{1} << 32);
    if (np > lim || nn > lim || ni > lim || nu > lim) return false;
    MeshJob j{};
    meshes[i] = std::make_shared<Mesh>();
    Mesh& m = *meshes[i];
    m.revision = rev;
    j.pos = r.span(np * sizeof(Vec3)); j.normal = r.span(nn * sizeof(Vec3)); j.idx = r.span(ni * sizeof(u32)); j.uv = r.span(nu * sizeof(f32));
    if (!r.ok) return false;
    m.pos.resize(static_cast<size_t>(np)); m.normal.resize(static_cast<size_t>(nn)); m.idx.resize(static_cast<size_t>(ni)); m.uv.resize(static_cast<size_t>(nu));
    j.dst = &m;
    jobs.push_back(j);
  }
  // Copia dos arrays em paralelo (so memcpy; os destinos sao disjuntos).
  parallelFor(jobs.size(), 8, [&](size_t b, size_t e) {
    for (size_t i = b; i < e; ++i) {
      const MeshJob& j = jobs[i];
      if (!j.dst->pos.empty()) std::memcpy(j.dst->pos.data(), j.pos, j.dst->pos.size() * sizeof(Vec3));
      if (!j.dst->normal.empty()) std::memcpy(j.dst->normal.data(), j.normal, j.dst->normal.size() * sizeof(Vec3));
      if (!j.dst->idx.empty()) std::memcpy(j.dst->idx.data(), j.idx, j.dst->idx.size() * sizeof(u32));
      if (!j.dst->uv.empty()) std::memcpy(j.dst->uv.data(), j.uv, j.dst->uv.size() * sizeof(f32));
    }
  });
  u32 nPart = 0;
  if (!r.get(nPart) || !r.have(static_cast<u64>(nPart) * 8)) return false;
  out.parts.resize(nPart);
  std::vector<u8> taken(nMesh, 0);   // malha propria (nao compartilhada) so pode servir a uma parte
  for (u32 i = 0; i < nPart; ++i) {
    ModelPart& p = out.parts[i];
    u32 mi = 0;
    u8 shared = 0;
    i32 node = 0;
    if (!r.str(p.name) || !r.get(mi) || !r.get(shared) || !r.get(p.material) || !r.get(node)) return false;
    if (mi >= nMesh) return false;
    p.material.albedoMap = nullptr; p.material.normalMap = nullptr;
    p.node = node;
    if (!r.str(p.albedoTex) || !r.str(p.normalTex) || !r.str(p.specularTex) || !r.str(p.emissiveTex)) return false;
    if (shared) p.sharedMesh = meshes[mi];
    else { if (taken[mi]) return false; taken[mi] = 1; p.mesh = std::move(*meshes[mi]); }
  }
  u32 nNode = 0;
  if (!r.get(nNode) || !r.have(static_cast<u64>(nNode) * 8)) return false;
  out.nodes.resize(nNode);
  for (u32 i = 0; i < nNode; ++i) {
    ModelNode& n = out.nodes[i];
    u32 np = 0;
    i32 parent = -1;
    if (!r.str(n.name) || !r.get(parent) || !r.get(n.local) || !r.get(np) || !r.have(static_cast<u64>(np) * 4)) return false;
    if (parent >= static_cast<i32>(i) || parent < -1) return false;   // o pai vem antes do filho
    n.parent = parent;
    n.parts.resize(np);
    for (u32 k = 0; k < np; ++k) { i32 v = 0; r.get(v); if (v < 0 || static_cast<u32>(v) >= nPart) return false; n.parts[k] = v; }
  }
  for (const ModelPart& p : out.parts) if (!out.nodes.empty() && (p.node < 0 || static_cast<size_t>(p.node) >= out.nodes.size())) return false;
  u32 nWarn = 0;
  if (!r.get(nWarn) || !r.have(static_cast<u64>(nWarn) * 4)) return false;
  out.warnings.resize(nWarn);
  for (auto& s : out.warnings) if (!r.str(s)) return false;
  if (!r.ok || r.pos != body) return false;   // sobrou ou faltou byte: nao e o arquivo que gravamos
  md = std::move(out);
  return true;
}

// Importa com cache: usa o cache valido; senao importa e grava. `fromCache` (opcional) diz qual caminho valeu.
inline ImportResult importModelFileCached(const std::string& path, const ImportOptions& opt = {}, bool* fromCache = nullptr) {
  if (fromCache) *fromCache = false;
  const auto t0 = std::chrono::steady_clock::now();
  auto ms = [&] { return std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count())); };
  Key key;
  const bool keyed = makeKey(path, opt, key);
  const std::string cp = cachePathFor(path);
  if (keyed) {
    ModelData md;
    if (load(cp, key, md)) {
      ImportResult r;
      r.ok = true;
      r.model = std::move(md);
      if (fromCache) *fromCache = true;
      logInfo("modelo do cache: " + path + " [" + r.model.format + "] " + std::to_string(r.model.parts.size()) + " parte(s), " + std::to_string(r.model.triangleCount()) + " triangulos (cache lido em " + ms() + " ms)");
      return r;
    }
  }
  ImportResult r = importModelFile(path, opt);
  if (r.ok && keyed) {
    const auto ts = std::chrono::steady_clock::now();
    if (!save(cp, key, r.model)) logWarn("cache de modelo nao gravado: " + cp);
    else logInfo("cache de modelo gravado em " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - ts).count())) + " ms: " + cp);
  }
  return r;
}

} // namespace tool::assets::modelcache
