// ToolEngine Editor - pastas do projeto, biblioteca de assets carregados e arquivos de cena.
//
// Estrutura em disco (criada automaticamente ao abrir o editor):
//   Project/Assets/   modelos (.glb .gltf .fbx), sons (.wav .mp3 .flac .ogg .mka .mkv .webm), texturas, textos... (pastas livres)
//   Project/Assets/Scripts/   scripts ToolObject (.tool.js), um por objeto (ver script.hpp)
//   Project/Scenes/   uma cena por arquivo: <nome>.scene.json
//   Project/project.json   configuracoes do projeto (ligacoes de tags, preset de exportacao; ver project_settings.hpp)
// Todo caminho guardado numa cena e RELATIVO a Project/ (ex.: "Assets/nave.glb"), entao o projeto pode ser movido.
// Entrada nao confiavel: nomes vindos do usuario passam por safeName()/resolve() (sem "..", sem caminho absoluto).
#pragma once
#include "components.hpp"
#include "image_io.hpp"
#include "texture_cache.hpp"
#include "project_paths.hpp"
#include "scene_limits.hpp"
#include "settings_model.hpp"
#include "skybox.hpp"
#include "tool/assets/import.hpp"
#include "tool/assets/model_cache.hpp"
#include "tool/audio/audio.hpp"
#include "tool/render/alpha_fill.hpp"
#include "tool/render/postfx.hpp"
#include "tool/render/lighting.hpp"

#include <chrono>
#include <algorithm>
#include <deque>
#include <future>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace editor {

namespace fs = std::filesystem;

// Extensao do arquivo em minusculas (".GLB" vira ".glb") para comparar tipos.
inline std::string lowerExt(const fs::path& p) {
  std::string e = p.extension().string();
  std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return e;
}

// Tipo de um item da aba Assets, decidido so pela extensao/nome.
enum class AssetKind { Folder, Model, Audio, Scene, Image, Sprite, Text, Other };
// Classifica um caminho em AssetKind; ".scene.json" e testado antes de ".json" para nao virar Text.
inline AssetKind kindOf(const fs::path& p, bool isDir) {
  if (isDir) return AssetKind::Folder;
  const std::string e = lowerExt(p);
  if (p.filename().string().size() > 11 && p.filename().string().rfind(".scene.json") == p.filename().string().size() - 11) return AssetKind::Scene;
  if (tool::assets::isModelExtension(p.filename().string())) return AssetKind::Model;
  if (tool::isAudioExtension(e)) return AssetKind::Audio;
  if (e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".bmp" || e == ".tga" || e == ".dds") return AssetKind::Image;
  if (e == ".toolsprite") return AssetKind::Sprite;
  if (e == ".txt" || e == ".json" || e == ".md" || e == ".hlsl" || e == ".glsl" || e == ".csv" || e == ".ini" || e == ".lua" || e == ".js") return AssetKind::Text;
  return AssetKind::Other;
}

// Tipo do arraste (drag_ref.hpp) que leva um arquivo desta especie; vazio = nenhum campo o recebe.
inline const char* assetDragType(AssetKind k) {
  switch (k) {
    case AssetKind::Image: return "asset-image";
    case AssetKind::Model: return "asset-mesh";
    case AssetKind::Audio: return "asset-audio";
    case AssetKind::Sprite: return "asset-sprite";
    default: return "";
  }
}

// Nome de arquivo/pasta valido: sem separadores, sem "..", sem caracteres proibidos no Windows, nao vazio.
inline bool safeName(const std::string& n) {
  if (n.empty() || n.size() > 100 || n == "." || n == "..") return false;
  for (char c : n) if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || static_cast<unsigned char>(c) < 32) return false;
  return n.back() != ' ' && n.back() != '.';
}

// Pastas do projeto aberto (Assets/ e Scenes/) e resolucao segura de caminhos relativos.
class Project {
public:
  fs::path root = "Project";
  fs::path assetsDir() const { return root / "Assets"; }
  fs::path scenesDir() const { return root / "Scenes"; }

  // Cria Assets/Scripts e Scenes se ainda nao existirem (erros ignorados: criar de novo e inofensivo).
  void ensure() const {
    std::error_code ec;
    fs::create_directories(assetsDir() / "Scripts", ec);
    fs::create_directories(root / "Scripts", ec);   // pasta do jogo: EntityManagerScript.js (M8)
    fs::create_directories(scenesDir(), ec);
  }
  // Caminho relativo ao projeto ("Assets/x.glb") -> caminho real. Retorna vazio se tentar escapar da pasta,
  // por ".." ou por link simbolico apontando para fora (F-12). Ver project_paths.hpp (inclui a limitacao TOCTOU).
  fs::path resolve(const std::string& rel) const { return projpath::resolveInside(root, rel); }
  // Caminho absoluto -> relativo ao projeto, com "/" (formato guardado nas cenas).
  std::string relative(const fs::path& p) const {
    std::error_code ec;
    return fs::relative(p, root, ec).generic_string();
  }
  // Nomes das cenas (arquivos *.scene.json em Scenes/, sem a extensao), em ordem alfabetica.
  std::vector<std::string> listScenes() const {
    std::vector<std::string> out; std::error_code ec;
    if (!fs::exists(scenesDir(), ec)) return out;
    for (auto& e : fs::directory_iterator(scenesDir(), ec)) {
      const std::string f = e.path().filename().string();
      if (f.size() > 11 && f.compare(f.size() - 11, 11, ".scene.json") == 0) out.push_back(f.substr(0, f.size() - 11));
    }
    std::sort(out.begin(), out.end());
    return out;
  }
  fs::path scenePath(const std::string& name) const { return scenesDir() / (name + ".scene.json"); }

  // Copia um arquivo externo para dentro de `dstDir` (sem sobrescrever: acrescenta " (2)", " (3)"...). Retorna o destino.
  fs::path importFile(const fs::path& src, const fs::path& dstDir, std::string* err = nullptr) const {
    std::error_code ec;
    if (!fs::is_regular_file(src, ec)) { if (err) *err = "not a file: " + src.string(); return {}; }
    fs::create_directories(dstDir, ec);
    fs::path dst = dstDir / src.filename();
    for (int i = 2; fs::exists(dst, ec) && i < 1000; ++i) dst = dstDir / (src.stem().string() + " (" + std::to_string(i) + ")" + src.extension().string());
    fs::copy_file(src, dst, fs::copy_options::none, ec);
    if (ec) { if (err) *err = "copy failed: " + ec.message(); return {}; }
    return dst;
  }
};

// Modelos e sons ja carregados (carrega sob demanda; falhas ficam em cache para nao repetir todo quadro).
class AssetLib {
public:
  explicit AssetLib(const Project* p) : proj_(p) {}
  std::function<void(const tool::Mesh*)> onMeshForget; // o renderizador de GPU precisa saber quando uma malha some
  std::function<void(tool::u64)> onTextureForget;      // idem para texturas: recebe Texture::id (senao a textura antiga fica orfa na GPU)

  // Modelo importado com hierarquia. As partes ficam no espaco local do no delas; `whole` junta tudo no mundo
  // (enquadramento e modelos antigos sem hierarquia); `nodeMeshes` junta as partes de um no no espaco do no.
  struct LoadedModel {
    tool::assets::ModelData data;
    std::vector<tool::Mat4> worlds;
    std::unique_ptr<tool::Mesh> whole;
    std::map<int, std::unique_ptr<tool::Mesh>> nodeMeshes;
    std::vector<char> nodeTextures;   // 1 = as texturas das partes do no ja estao nos materiais
  };

  // Carrega (ou pega do cache) o modelo; falha fica em cache.
  LoadedModel* model(const std::string& rel) {
    if (auto it = models_.find(rel); it != models_.end()) return it->second.get();
    if (failed_.count(rel)) return nullptr;
    const fs::path path = proj_->resolve(rel);
    if (path.empty()) { fail(rel, "invalid model path"); return nullptr; }
    // Q-197: cache binario ao lado do arquivo (.cache/<arquivo>.tmc); chave = nome, tamanho, data e versao do importador.
    tool::assets::ImportResult r = tool::assets::modelcache::importModelFileCached(path.string());
    return adoptModel(rel, std::move(r));
  }
  // Modelo ja importado (por model() ou por uma thread de carga): monta as partes e guarda no cache.
  LoadedModel* adoptModel(const std::string& rel, tool::assets::ImportResult r) {
    if (auto it = models_.find(rel); it != models_.end()) return it->second.get();
    if (!r.ok) { fail(rel, r.error); return nullptr; }
    auto lm = std::make_unique<LoadedModel>();
    lm->data = std::move(r.model);
    if (lm->data.parts.empty()) { fail(rel, "model has no triangles"); return nullptr; }
    lm->worlds = lm->data.worldMatrices();
    bool anyTri = false;
    for (const auto& p : lm->data.parts) {
      const tool::Mesh& pm = p.meshRef();
      if (!pm.pos.empty() && !pm.idx.empty()) { anyTri = true; break; }
    }
    if (!anyTri) { fail(rel, "model has no triangles"); return nullptr; }
    const fs::path modelDir = fs::path(rel).parent_path();
    // So os caminhos: a imagem sobe quando um no que a usa e pedido (modelForNode). Cada caminho distinto e resolvido uma vez,
    // porque centenas de partes repetem os mesmos.
    std::unordered_map<std::string, std::string> resolved;
    for (auto& p : lm->data.parts)
      for (std::string* tex : {&p.albedoTex, &p.normalTex}) {
        auto it = resolved.find(*tex);
        if (it == resolved.end()) it = resolved.emplace(*tex, resolveModelTexture(modelDir, *tex)).first;
        *tex = it->second;
      }
    lm->nodeTextures.assign(lm->data.nodes.size(), 0);
    tint_[rel] = lm->data.parts[0].material.albedo;
    for (auto& w : lm->data.warnings) tool::logWarn(rel + ": " + w);
    LoadedModel* raw = lm.get();
    models_[rel] = std::move(lm);
    return raw;
  }

  // O modelo com as texturas do no prontas nos materiais das partes: e o que quem DESENHA pede. model() nao carrega imagem.
  LoadedModel* modelForNode(const std::string& rel, int node) {
    LoadedModel* lm = model(rel);
    if (lm && node >= 0 && static_cast<size_t>(node) < lm->nodeTextures.size() && !lm->nodeTextures[static_cast<size_t>(node)]) {
      std::vector<int> nodes{node};
      if (const auto it = inUse_.find(rel); it != inUse_.end()) nodes.insert(nodes.end(), it->second.begin(), it->second.end());
      loadNodeTextures(rel, nodes);
    }
    return lm;
  }
  // Varios nos de uma vez: os arquivos novos sao decodificados em paralelo (abrir cena, importar modelo).
  void loadNodeTextures(const std::string& rel, const std::vector<int>& nodes) {
    inUse_.erase(rel);
    LoadedModel* lm = model(rel);
    if (!lm) return;
    std::vector<tool::assets::ModelPart*> parts;
    std::vector<std::string> pending;
    std::unordered_set<std::string> seen;
    for (int n : nodes) {
      if (n < 0 || static_cast<size_t>(n) >= lm->nodeTextures.size() || lm->nodeTextures[static_cast<size_t>(n)]) continue;
      lm->nodeTextures[static_cast<size_t>(n)] = 1;
      for (int pi : lm->data.nodes[static_cast<size_t>(n)].parts) {
        if (pi < 0 || static_cast<size_t>(pi) >= lm->data.parts.size()) continue;
        auto& p = lm->data.parts[static_cast<size_t>(pi)];
        parts.push_back(&p);
        for (const std::string* t : {&p.albedoTex, &p.normalTex})
          if (!t->empty() && !textures_.count(*t) && !failedTex_.count(*t) && seen.insert(*t).second) pending.push_back(*t);
      }
    }
    preloadTextures(pending);
    for (auto* p : parts) { p->material.albedoMap = texture(p->albedoTex); p->material.normalMap = texture(p->normalTex); }
  }

  // Malha unica (todas as partes no mundo) + cor media do primeiro material (assada sob demanda).
  const tool::Mesh* mesh(const std::string& rel, tool::Vec3* tint = nullptr) {
    LoadedModel* lm = model(rel);
    if (!lm) return nullptr;
    if ((!lm->whole || lm->whole->pos.empty()) && !lm->data.parts.empty()) {
      auto whole = std::make_unique<tool::Mesh>();
      bool hasUv = true;
      for (auto& p : lm->data.parts) {
        const tool::Mesh& pm = p.meshRef();
        hasUv = hasUv && (pm.uv.size() == pm.pos.size() * 2);
      }
      for (auto& p : lm->data.parts) {
        tool::Mesh c = p.meshRef(); // copia: a malha do no fica intacta, a copia vai para o mundo
        if (!lm->worlds.empty()) tool::assets::bakeTransform(c, lm->worlds[static_cast<size_t>(p.node)]);
        const tool::u32 base = static_cast<tool::u32>(whole->pos.size());
        whole->pos.insert(whole->pos.end(), c.pos.begin(), c.pos.end());
        whole->normal.insert(whole->normal.end(), c.normal.begin(), c.normal.end());
        if (hasUv) whole->uv.insert(whole->uv.end(), c.uv.begin(), c.uv.end());
        for (auto i : c.idx) whole->idx.push_back(base + i);
      }
      if (whole->pos.empty() || whole->idx.empty()) return nullptr;
      lm->whole = std::move(whole);
    }
    if (tint) *tint = tint_[rel];
    return lm->whole.get();
  }
  // Registra uma malha procedural em memoria (ex.: tiles de terreno) para uso normal em MeshRenderer + EntityManager.
  const tool::Mesh* registerProceduralMesh(const std::string& key, tool::Mesh m, tool::Vec3 tint = {0.42f, 0.56f, 0.34f}) {
    ++serial_;
    if (auto it = models_.find(key); it != models_.end()) { forget(*it->second); models_.erase(it); }
    failed_.erase(key);
    auto lm = std::make_unique<LoadedModel>();
    lm->whole = std::make_unique<tool::Mesh>(std::move(m));
    const tool::Mesh* raw = lm->whole.get();
    tint_[key] = tint;
    models_[key] = std::move(lm);
    return raw;
  }
  // Malha de um no: as partes dele juntas, no espaco do no (caixa envolvente e selecao). Null se o no nao tem partes.
  const tool::Mesh* nodeMesh(const std::string& rel, int node) {
    LoadedModel* lm = model(rel);
    if (!lm || node < 0 || static_cast<size_t>(node) >= lm->data.nodes.size()) return nullptr;
    if (auto it = lm->nodeMeshes.find(node); it != lm->nodeMeshes.end()) return it->second.get(); // cache: criada uma vez
    auto m = std::make_unique<tool::Mesh>();
    for (int pi : lm->data.nodes[static_cast<size_t>(node)].parts) {
      const tool::Mesh& c = lm->data.parts[static_cast<size_t>(pi)].meshRef();
      const tool::u32 base = static_cast<tool::u32>(m->pos.size());
      m->pos.insert(m->pos.end(), c.pos.begin(), c.pos.end());
      m->normal.insert(m->normal.end(), c.normal.begin(), c.normal.end());
      for (auto i : c.idx) m->idx.push_back(base + i);
    }
    if (m->pos.empty() || m->idx.empty()) return nullptr;
    const tool::Mesh* raw = m.get();
    lm->nodeMeshes[node] = std::move(m);
    return raw;
  }
  // Som pronto para tocar, com cache; falha tambem fica em cache e e registrada no log.
  tool::AudioClipPtr sound(const std::string& rel) {
    if (auto it = sounds_.find(rel); it != sounds_.end()) return it->second;
    if (failed_.count(rel)) return nullptr;
    const fs::path path = proj_->resolve(rel);
    std::string err;
    tool::AudioClipPtr s = path.empty() ? nullptr : tool::loadAudioClip(path, &err);
    if (!s) { fail(rel, err.empty() ? "invalid audio path" : err); return nullptr; }
    sounds_[rel] = s;
    return s;
  }
  void adoptSound(const std::string& rel, tool::AudioClipPtr clip) { if (clip) sounds_.try_emplace(rel, std::move(clip)); }
  // Modelos e sons que nao precisam ser lidos de novo (os que falharam tambem contam).
  std::set<std::string> loadedFiles() const {
    std::set<std::string> out(failed_.begin(), failed_.end());
    for (const auto& [k, m] : models_) out.insert(k);
    for (const auto& [k, s] : sounds_) out.insert(k);
    return out;
  }
  // loadNodeTextures sem esperar: as imagens decodificam em outra thread. true = todas prontas e ja nos materiais.
  bool requestNodeTextures(const std::string& rel, const std::vector<int>& nodes) {
    LoadedModel* lm = model(rel);
    if (!lm) return true;
    bool ready = true;
    for (const int n : nodes) {
      if (n < 0 || static_cast<size_t>(n) >= lm->nodeTextures.size() || lm->nodeTextures[static_cast<size_t>(n)]) continue;
      for (const int pi : lm->data.nodes[static_cast<size_t>(n)].parts) {
        if (pi < 0 || static_cast<size_t>(pi) >= lm->data.parts.size()) continue;
        const auto& p = lm->data.parts[static_cast<size_t>(pi)];
        for (const std::string* t : {&p.albedoTex, &p.normalTex})
          if (!t->empty() && !textureAsync(*t) && !failedTex_.count(*t)) ready = false;
      }
    }
    if (ready) loadNodeTextures(rel, nodes);
    return ready;
  }
  // Descarta o cache (ex.: o arquivo foi renomeado/editado) para recarregar na proxima vez.
  void invalidate(const std::string& rel) {
    ++serial_;
    if (auto it = models_.find(rel); it != models_.end()) { forget(*it->second); models_.erase(it); }
    sounds_.erase(rel); failed_.erase(rel); tint_.erase(rel);
    if (auto it = textures_.find(rel); it != textures_.end()) { if (onTextureForget && it->second) onTextureForget(it->second->id); textures_.erase(it); }   // libera a textura da GPU
    forgetPartTexture(rel);
    failedTex_.erase(rel); dropTexJob(rel);
  }
  // Esvazia todos os caches, avisando o renderizador de GPU de cada malha e textura que some.
  void clear() {
    ++serial_;
    for (auto& [k, m] : models_) { rememberNodes(k, *m); forget(*m); }
    models_.clear(); sounds_.clear(); failed_.clear(); tint_.clear();
    if (onTextureForget) for (auto& [k, t] : textures_) if (t) onTextureForget(t->id);
    textures_.clear(); failedTex_.clear();
    compressor_.stop(); texJobs_.clear(); texQueue_.clear(); texRunning_ = 0;   // o destrutor do future espera a decodificacao em curso
  }

  // Textura de albedo (PNG, JPG, BMP, TGA) do projeto. Falha fica em cache para nao repetir a cada quadro.
  const tool::Texture* texture(const std::string& rel) {
    if (auto it = textures_.find(rel); it != textures_.end()) return it->second.get();
    if (failedTex_.count(rel) || rel.empty()) return nullptr;
    const fs::path path = proj_->resolve(rel);
    auto t = std::make_unique<tool::Texture>();
    std::string err;
    const auto tt0 = std::chrono::steady_clock::now();
    const bool loadedOk = !path.empty() && readTexture(rel, path, *t, &err);
    texMs_ += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tt0).count(); ++texN_;
    if (!loadedOk) { failedTex_.insert(rel); tool::logError("could not load texture '" + rel + "': " + (path.empty() ? "invalid path" : err)); return nullptr; }
    const tool::Texture* out = t.get();
    textures_[rel] = std::move(t);
    return out;
  }
  // Abertura sem travar: a textura e decodificada em segundo plano e, ate ficar pronta, volta nullptr (o objeto aparece sem
  // ela por alguns quadros). pollTextures() integra as prontas. Desligado (sincrono) no selftest e nos benchmarks headless.
  void setAsyncTextures(bool on) { asyncTex_ = on; }
  // Compressao em segundo plano (texture_cache.hpp). Fica desligada no modo sincrono, para o resultado nao depender do tempo.
  void setTextureCompression(texture_cache::Mode m) {
    if (!asyncTex_) m = texture_cache::Mode::Off;
    if (m == texMode_) return;
    texMode_ = m; compressor_.stop();
    std::vector<std::string> loaded;
    for (const auto& [rel, t] : textures_) loaded.push_back(rel);
    for (const std::string& rel : loaded) reloadTexture(rel);
  }
  // Botao "Recompress": apaga os caches do projeto e refaz os das texturas em uso; as outras, quando forem usadas.
  void recompressTextures() {
    compressor_.stop();
    texture_cache::forEachImage(proj_->root, [](const fs::path& p) {
      std::error_code ec;
      for (auto m : {texture_cache::Mode::Quality, texture_cache::Mode::Memory}) fs::remove(texture_cache::cachePath(p, m), ec);
    });
    std::vector<std::string> loaded;
    for (const auto& [rel, t] : textures_) loaded.push_back(rel);
    for (const std::string& rel : loaded) reloadTexture(rel);
  }
  bool compressingTextures() const { return texMode_ != texture_cache::Mode::Off; }
  std::size_t texturesCompressing() const { return compressor_.pending(); }
  const tool::Texture* textureAsync(const std::string& rel) {
    if (!asyncTex_) return texture(rel);
    if (auto it = textures_.find(rel); it != textures_.end()) return it->second.get();
    if (rel.empty() || failedTex_.count(rel) || texJobs_.count(rel)) return nullptr;
    texJobs_[rel];   // na fila; comeca quando houver vaga (startTexJobs)
    texQueue_.push_back(rel);
    startTexJobs();
    return nullptr;
  }
  // Uma vez por quadro: integra as texturas decodificadas. true se alguma chegou (quem a usa refaz o material).
  bool pollTextures() {
    bool arrived = false;
    for (auto& d : compressor_.take()) {   // troca no mesmo ponteiro: nenhum material perde a textura
      const auto it = textures_.find(d.rel);
      if (it == textures_.end() || !it->second || it->second->id != d.sourceId) continue;   // recarregada nesse meio tempo
      if (onTextureForget) onTextureForget(d.sourceId);
      *it->second = std::move(d.tex); ++serial_; arrived = true;
    }
    for (auto it = texJobs_.begin(); it != texJobs_.end();) {
      TexJob& j = it->second;
      if (!j.fut.valid() || j.fut.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++it; continue; }
      TexDecoded d = j.fut.get(); --texRunning_;
      if (textures_.count(it->first)) {}   // texture() sincrono ja carregou: o ponteiro dele fica, este resultado sai
      else if (d.tex) { textures_[it->first] = std::move(d.tex); arrived = true; }
      else { failedTex_.insert(it->first); tool::logError("could not load texture '" + it->first + "': " + d.err); }
      it = texJobs_.erase(it);
    }
    startTexJobs();
    if (arrived) ++texArrivals_;
    return arrived;
  }
  // Sobe quando uma textura assincrona chega (nenhum ponteiro antigo fica velho, diferente de serial()).
  std::uint64_t textureArrivals() const { return texArrivals_; }
  std::size_t pendingTextures() const { return texJobs_.size(); }
  // Tenta de novo um arquivo que falhou: o serial sobe porque o Entity Manager guardou o material sem a textura.
  void clearFailedTexture(const std::string& rel) { if (failedTex_.count(rel)) reloadTexture(rel); }
  void clearFailedTextures() {
    const auto copy = failedTex_;
    for (const std::string& rel : copy) reloadTexture(rel);
  }
  // Espera todas as pendentes (testes).
  void finishTextures() { while (!texJobs_.empty()) { for (auto& [k, j] : texJobs_) if (j.fut.valid()) j.fut.wait(); pollTextures(); } }
  // Esquece a textura de um caminho (depois de gravar a imagem): a proxima consulta recarrega do disco. O serial sobe
  // para o Entity Manager refazer os ponteiros, e o aviso de GPU sai pelo mesmo caminho do cache.
  void reloadTexture(const std::string& rel) {
    bool known = failedTex_.erase(rel) > 0 || texJobs_.count(rel) > 0;   // falha ou fila: alguem ja montou o material sem ela
    if (auto it = textures_.find(rel); it != textures_.end()) {
      if (onTextureForget && it->second) onTextureForget(it->second->id);
      textures_.erase(it);
      known = true;
    }
    dropTexJob(rel);
    if (known) { forgetPartTexture(rel); ++serial_; }
  }
  size_t meshCount() const { return models_.size(); }
  // Sobe quando um asset sai do cache (malha/textura recarregada ou descartada): ponteiros guardados antes ficam velhos.
  // O Entity Manager (em_sync.hpp) refaz tudo quando isto muda.
  std::uint64_t serial() const { return serial_; }
  size_t soundCount() const { return sounds_.size(); }

private:
  // Decodifica em paralelo os arquivos de textura ainda nao carregados e os coloca no cache (falhas viram falha em cache).
  // Mesma saida de texture(): a unica diferenca e o tempo.
  void preloadTextures(const std::vector<std::string>& rels) {
    if (rels.empty()) return;
    struct Slot { std::unique_ptr<tool::Texture> tex; std::string err; fs::path path; };
    std::vector<Slot> slots(rels.size());
    for (size_t i = 0; i < rels.size(); ++i) slots[i].path = proj_->resolve(rels[i]);
    auto& pool = tool::ParallelPool::get();
    const size_t prevCap = pool.activeThreads();
    pool.setMaxActiveThreads(std::min<size_t>(6, prevCap));   // RAM limitada (16 GB): poucas texturas grandes ao mesmo tempo
    const auto t0 = std::chrono::steady_clock::now();
    tool::parallelFor(slots.size(), 1, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) {
        Slot& s = slots[i];
        if (s.path.empty()) { s.err = "invalid path"; continue; }
        auto t = std::make_unique<tool::Texture>();
        if (readTexture(rels[i], s.path, *t, &s.err)) s.tex = std::move(t);
      }
    });
    pool.setMaxActiveThreads(prevCap == pool.threads() ? 0 : prevCap);
    texMs_ += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); texN_ += static_cast<int>(slots.size());
    for (size_t i = 0; i < rels.size(); ++i) {
      if (slots[i].tex) textures_[rels[i]] = std::move(slots[i].tex);
      else { failedTex_.insert(rels[i]); tool::logError("could not load texture '" + rels[i] + "': " + slots[i].err); }
    }
  }
  // Resolve um caminho de textura de modelo para caminho relativo ao projeto (sondando antes de texture() para evitar spam).
  std::string resolveModelTexture(const fs::path& modelDir, const std::string& rawTex) const {
    if (rawTex.empty()) return {};
    std::string norm = rawTex;
    for (char& c : norm) if (c == '\\') c = '/';
    const fs::path texP(norm);
    const std::string base = texP.filename().generic_string();
    std::vector<std::string> cands;
    if (!texP.is_absolute() && !texP.has_root_name()) {
      cands.push_back((modelDir.empty() ? texP : (modelDir / texP)).lexically_normal().generic_string());
    }
    if (!base.empty()) {
      if (!modelDir.empty()) {
        cands.push_back((modelDir / "Textures" / base).lexically_normal().generic_string());
        cands.push_back((modelDir / base).lexically_normal().generic_string());
      } else {
        cands.push_back("Textures/" + base);
        cands.push_back(base);
      }
      cands.push_back("Assets/Textures/" + base);
    }
    std::error_code ec;
    for (const std::string& cand : cands) {
      const fs::path full = proj_->resolve(cand);
      if (!full.empty() && fs::is_regular_file(full, ec)) return cand;
    }
    return {};
  }
  // A textura saiu do cache: solta o ponteiro das partes que a usavam, e o proximo pedido do no a carrega de novo.
  void forgetPartTexture(const std::string& rel) {
    for (auto& [k, m] : models_)
      for (auto& p : m->data.parts) {
        if (p.albedoTex != rel && p.normalTex != rel) continue;
        p.material.albedoMap = p.material.normalMap = nullptr;
        for (size_t n = 0; n < m->nodeTextures.size(); ++n)
          for (int pi : m->data.nodes[n].parts) if (pi >= 0 && static_cast<size_t>(pi) < m->data.parts.size() && &m->data.parts[static_cast<size_t>(pi)] == &p) m->nodeTextures[n] = 0;
      }
  }
  // Guarda os nos com textura carregada: depois de clear() o primeiro pedido traz todos em paralelo, e nao um por quadro.
  void rememberNodes(const std::string& rel, const LoadedModel& m) {
    std::vector<int> nodes;
    for (size_t n = 0; n < m.nodeTextures.size(); ++n) if (m.nodeTextures[n]) nodes.push_back(static_cast<int>(n));
    if (!nodes.empty()) inUse_[rel] = std::move(nodes);
  }
  // Avisa o renderizador de GPU de cada malha do modelo que vai sumir.
  void forget(LoadedModel& m) {
    if (!onMeshForget) return;
    onMeshForget(m.whole.get());
    for (auto& [k, v] : m.nodeMeshes) onMeshForget(v.get());
    for (auto& p : m.data.parts) onMeshForget(&p.meshRef());
  }
  // Le o cache comprimido ou a imagem; sem cache, pede a compressao. Roda em varias threads.
  bool readTexture(const std::string& rel, const fs::path& path, tool::Texture& t, std::string* err) {
    if (texture_cache::load(path, texMode_, t)) return true;
    if (!loadImageFile(path.string(), t, err)) return false;
    tool::render::fillHiddenColor(t.rgba, t.w, t.h);   // a pintura do Sprite Editor le o arquivo direto, sem isto
    if (texMode_ != texture_cache::Mode::Off && texture_cache::eligible(t)) compressor_.enqueue(rel, path, texMode_, t.id);
    return true;
  }
  struct TexDecoded { std::unique_ptr<tool::Texture> tex; std::string err; };
  struct TexJob { std::future<TexDecoded> fut; };   // fut invalido = ainda na fila
  static constexpr int kMaxTexJobs = 4;   // texturas grandes ocupam dezenas de MB cada: poucas ao mesmo tempo
  void startTexJobs() {
    while (texRunning_ < kMaxTexJobs && !texQueue_.empty()) {
      const std::string rel = std::move(texQueue_.front()); texQueue_.pop_front();
      const auto it = texJobs_.find(rel);
      if (it == texJobs_.end()) continue;   // descartada (invalidate) enquanto esperava
      const fs::path path = proj_->resolve(rel);
      it->second.fut = std::async(std::launch::async, [this, rel, path] {
        TexDecoded d; d.tex = std::make_unique<tool::Texture>();
        if (path.empty() || !readTexture(rel, path, *d.tex, &d.err)) { d.tex.reset(); if (d.err.empty()) d.err = "invalid path"; }
        return d;
      });
      ++texRunning_;
    }
  }
  void dropTexJob(const std::string& rel) {
    const auto it = texJobs_.find(rel);
    if (it == texJobs_.end()) return;
    if (it->second.fut.valid()) --texRunning_;
    texJobs_.erase(it);   // espera a decodificacao em curso (rara: so ao regravar a imagem)
    std::erase(texQueue_, rel);
  }
  // Guarda a falha no cache (nao tenta de novo a cada quadro) e escreve no log.
  void fail(const std::string& rel, const std::string& why) { failed_.insert(rel); tool::logError("could not load '" + rel + "': " + why); }
  const Project* proj_;
  std::uint64_t serial_ = 1;
  std::map<std::string, std::unique_ptr<LoadedModel>> models_;
  std::map<std::string, std::vector<int>> inUse_;   // nos com textura no momento do clear() (rememberNodes)
  std::map<std::string, tool::Vec3> tint_;
  std::map<std::string, tool::AudioClipPtr> sounds_;
  std::set<std::string> failed_;
  std::map<std::string, std::unique_ptr<tool::Texture>> textures_;
  std::set<std::string> failedTex_;
  bool asyncTex_ = false;
  std::atomic<texture_cache::Mode> texMode_{texture_cache::Mode::Off};
  texture_cache::Compressor compressor_;   // antes de texJobs_: as leituras em curso ainda a usam ao destruir
  std::map<std::string, TexJob> texJobs_;
  std::deque<std::string> texQueue_;
  int texRunning_ = 0;
  std::uint64_t texArrivals_ = 0;
  double texMs_ = 0; int texN_ = 0;   // medida de abertura (Q-197): tempo e contagem de texturas decodificadas
};

// --- Arquivo de cena -------------------------------------------------------------------------------------------
// { "version":2, "name":"Main", "splitVertical":true, "assets":["Assets/a.glb",...], "render":{"lighting":{...},"post":{...}}, "entities":[ ... ] }
// Configuracao de iluminacao/render DA CENA (Settings > Light, Shadows e Advanced Light): Light Prism (luzes, clusters, CSM) e pos-processamento GLOBAL.
struct RenderSettings {
  tool::LightingSettings lighting; // Light Prism: qualidade, orcamento de luzes, sombras em cascata, ambiente
  bool frustumCull = true;         // pula objetos fora da visao da camera (sombras continuam corretas)
  bool occlusionCull = true;       // pula objetos inteiramente escondidos atras de objetos grandes (perspectiva; sombras continuam corretas)
  // Como a oclusao roda: "gpu" (HiZ na GPU; padrao, cai em "cpu" se o backend nao tem compute), "cpu" (software, para teste e
  // medicao) ou "off". Vale so com occlusionCull ligado. Chave ausente = "gpu". Ver docs/planos/34_OCLUSAO_GPU.md.
  std::string occlusionMode = "gpu";
  float drawDistance = 0.f;        // distancia de desenho (0 = usa o Far de cada camera); vale para Scene e Game
  tool::AerialFogSettings aerialFog; // Height Fog + Aerial Perspective global (espalhamento atmosferico)
  tool::PostFx post;               // vale para todas as cameras; cada camera pode somar/substituir com o seu (postfx.hpp)
  // FSR 1 (AMD, upscale na GPU: EASU + RCAS). So age com "Render scale" abaixo de 1 e API GPU (Vulkan/D3D). Chaves
  // ausentes na cena = estes padroes, entao cenas antigas abrem iguais (FSR desligado).
  bool fsr1 = false;               // liga o upscale FSR 1 no lugar do upscale de software
  // Novos controles de FSR (Settings > Graphics and API). Chave ausente = padrao: cenas antigas abrem iguais.
  bool fsr4 = false;               // escolha do FSR 4 (so guarda a escolha enquanto o renderer nao tem motion vectors)
  bool frameGen = false;           // escolha do Frame generation (FSR 3.1); ainda sem efeito (nao integrado)
  int fsrQuality = 1;              // modo de qualidade do FSR: 0 Ultra Quality .. 4 Ultra Performance, 5 Personalizado (padrao 1 = Quality)
  float fsrSharpness = 0.2f;       // nitidez do RCAS (FSR 1), 0 (sem) a 1 (maxima). Le tambem a chave antiga "fsr1Sharpness"
  float fsrCustomScale = 0.67f;    // fator de render do modo Personalizado (render / saida), 0.5 a 1.0
  // Filtro global de texturas 3D (0 Nearest .. 2 Trilinear, 3..6 Anisotropic 2x..16x; padrao 5 = 8x).
  int textureFilter = 5;
};

inline constexpr int kTextureFilterCount = 7;
[[nodiscard]] inline int clampTextureFilter(int f) { return std::clamp(f, 0, kTextureFilterCount - 1); }

// ---- Modos de qualidade do FSR e escala de render efetiva --------------------------------------------------------
// Fator de ampliacao de cada modo (saida / render): Ultra Quality 1.3x, Quality 1.5x, Balanced 1.7x, Performance 2.0x,
// Ultra Performance 3.0x. O indice 5 (Personalizado) usa fsrCustomScale no lugar.
inline constexpr int kFsrQualityCount = 6;
inline constexpr int kFsrQualityCustom = 5;
inline constexpr float kFsrQualityFactor[5] = {1.3f, 1.5f, 1.7f, 2.0f, 3.0f};
// Modo de qualidade preso em 0..5 (valor lido de arquivo pode estar fora da faixa).
[[nodiscard]] inline int clampFsrQuality(int q) { return std::clamp(q, 0, kFsrQualityCount - 1); }
// Escala de render (render / saida) do modo de qualidade: 1 / fator. Personalizado: o slider proprio (0.5 a 1.0).
[[nodiscard]] inline float fsrRenderScale(const RenderSettings& r) {
  const int q = clampFsrQuality(r.fsrQuality);
  if (q == kFsrQualityCustom) return std::clamp(r.fsrCustomScale, 0.5f, 1.f);
  return 1.f / kFsrQualityFactor[q];
}
// Escala de render EFETIVA, calculada num unico lugar (o renderer usa so esta): com o FSR 1 ou o FSR 4 ligado vale a
// escala derivada do modo de qualidade; sem FSR vale o slider de Render scale.
[[nodiscard]] inline float effectiveRenderScale(const RenderSettings& r, float sliderScale) {
  return (r.fsr1 || r.fsr4) ? fsrRenderScale(r) : sliderScale;
}

// Presets de ray tracing (Settings > Raytracing). Cada preset liga um conjunto de recursos e um numero de amostras; so
// mexe nos campos de RT (nao toca em luzes, sombras de mapa, FSR nem no backend: a escolha DXR / Light Prism fica na linha
// "RT backend"). Ultra Low desliga o RT. Custom nao muda nada: e o nome mostrado quando os valores nao batem com um preset.
// GI (iluminacao global por raio) fica desligada em todos os presets: e o recurso mais caro, entao e ligado a mao.
inline constexpr int kRtPresetCount = 6;    // Ultra Low, Low, Standard, High, Ultra e Custom
inline constexpr int kRtPresetCustom = 5;
inline void applyRaytracingPreset(int preset, tool::LightingSettings& L) {
  const int p = std::clamp(preset, 0, kRtPresetCount - 1);
  if (p == kRtPresetCustom) return;
  static constexpr int kScale[5] = {2, 1, 1, 1, 1};                        // 0 Full, 1 Half, 2 Quarter (Ultra tambem em Half: com acumulacao o ganho de 4x compensa)
  static constexpr float kShadowDist[5] = {40.f, 60.f, 80.f, 120.f, 200.f};
  static constexpr float kShadowSoft[5] = {0.f, 0.02f, 0.03f, 0.04f, 0.06f};
  static constexpr tool::u32 kShadowSamples[5] = {1, 1, 2, 4, 8};
  static constexpr tool::u32 kAoRays[5] = {2, 2, 3, 4, 4};                 // com rtTemporal poucos raios bastam
  L.rayTracing = p != 0;
  L.rtScale = kScale[p];
  L.rtDenoise = true;
  L.rtDenoiseStrength = 0.85f;
  L.rtTemporal = true;
  L.rtShadows = p != 0;
  L.rtShadowDistance = kShadowDist[p];
  L.rtShadowSoftness = kShadowSoft[p];
  L.rtShadowSamples = kShadowSamples[p];
  L.rtLocalShadows = p >= 3;
  L.rtAo = p >= 2;
  L.rtAoRays = kAoRays[p];
  L.rtAoRadius = 0.6f;
  L.rtReflections = p == 4;
  L.rtReflectionDistance = 50.f;
  L.rtGi = false;
  L.rtGiRays = 1;
}
// Indice do preset que bate com os campos de RT atuais, ou Custom quando nenhum bate (o usuario mexeu em algo).
[[nodiscard]] inline int matchRaytracingPreset(const tool::LightingSettings& L) {
  for (int p = 0; p < kRtPresetCustom; ++p) {
    tool::LightingSettings want = L;
    applyRaytracingPreset(p, want);
    if (want.rayTracing == L.rayTracing && want.rtScale == L.rtScale && want.rtDenoise == L.rtDenoise &&
        want.rtDenoiseStrength == L.rtDenoiseStrength && want.rtTemporal == L.rtTemporal && want.rtGiRays == L.rtGiRays && want.rtShadows == L.rtShadows &&
        want.rtShadowDistance == L.rtShadowDistance && want.rtShadowSoftness == L.rtShadowSoftness &&
        want.rtShadowSamples == L.rtShadowSamples && want.rtLocalShadows == L.rtLocalShadows && want.rtAo == L.rtAo &&
        want.rtAoRays == L.rtAoRays && want.rtAoRadius == L.rtAoRadius && want.rtReflections == L.rtReflections &&
        want.rtReflectionDistance == L.rtReflectionDistance && want.rtGi == L.rtGi)
      return p;
  }
  return kRtPresetCustom;
}

// Presets graficos globais (Settings > Graphics and API): ajusta sombras, luzes, SSAO, bloom, oclusao, AA e escala.
// Nunca altera Ray Tracing nem FSR.
inline constexpr int kGraphicsPresetCount = 6;
inline void applyGraphicsPreset(int preset, RenderSettings& r, float& renderScale, bool& renderScaleSet, int& aaMode) {
  const int p = std::clamp(preset, 0, kGraphicsPresetCount - 1);
  auto& L = r.lighting;
  L.custom = true;
  r.frustumCull = true;
  r.occlusionCull = true;
  r.occlusionMode = "gpu";
  float targetScale = 1.f;
  switch (p) {
    case 0: // Ultra Low
      L.tier = 0; L.shadows = false; L.csmCascades = 1; L.shadowMapResolution = 512; L.pcfTaps = 1;
      L.pointShadowLights = 0; L.pointShadowResolution = 128;
      L.maxPointLights = 4; L.maxSpotLights = 2; L.shadowDistance = 40.f;
      L.ssao = false; L.ssaoKernel = 8; L.probeGi = false; L.bloom = false; aaMode = 0; r.textureFilter = 1; targetScale = 0.65f;
      break;
    case 1: // Low
      L.tier = 0; L.shadows = true; L.csmCascades = 1; L.shadowMapResolution = 512; L.pcfTaps = 1;
      L.pointShadowLights = 0; L.pointShadowResolution = 256;
      L.maxPointLights = 8; L.maxSpotLights = 4; L.shadowDistance = 60.f;
      L.ssao = false; L.ssaoKernel = 8; L.probeGi = false; L.bloom = false; aaMode = 0; r.textureFilter = 2; targetScale = 0.80f;
      break;
    case 2: // Standard
      L.tier = 1; L.shadows = true; L.csmCascades = 2; L.shadowMapResolution = 1024; L.pcfTaps = 4;
      L.pointShadowLights = 1; L.pointShadowResolution = 256;
      L.maxPointLights = 16; L.maxSpotLights = 8; L.shadowDistance = 90.f;
      L.ssao = true; L.ssaoKernel = 8; L.probeGi = false; L.bloom = true; aaMode = 1; r.textureFilter = 4; targetScale = 1.f;
      break;
    case 3: // High
      L.tier = 2; L.shadows = true; L.csmCascades = 3; L.shadowMapResolution = 2048; L.pcfTaps = 4;
      L.pointShadowLights = 2; L.pointShadowResolution = 512;
      L.maxPointLights = 32; L.maxSpotLights = 16; L.shadowDistance = 140.f;
      L.ssao = true; L.ssaoKernel = 16; L.probeGi = true; tool::applyProbeGiPreset(1, L); L.bloom = true; aaMode = 1; r.textureFilter = 5; targetScale = 1.f;
      break;
    case 4: // Ultra
      L.tier = 3; L.shadows = true; L.csmCascades = 4; L.shadowMapResolution = 2048; L.pcfTaps = 9;
      L.pointShadowLights = 4; L.pointShadowResolution = 512;
      L.maxPointLights = 64; L.maxSpotLights = 32; L.shadowDistance = 200.f;
      L.ssao = true; L.ssaoKernel = 16; L.probeGi = true; tool::applyProbeGiPreset(2, L); L.bloom = true; aaMode = 1; r.textureFilter = 5; targetScale = 1.f;
      break;
    default: // 5: Ultimate
      L.tier = 3; L.shadows = true; L.csmCascades = 4; L.shadowMapResolution = 4096; L.pcfTaps = 9;
      L.pointShadowLights = 8; L.pointShadowResolution = 1024;
      L.maxPointLights = 128; L.maxSpotLights = 64; L.shadowDistance = 300.f;
      L.ssao = true; L.ssaoKernel = 32; L.probeGi = true; tool::applyProbeGiPreset(3, L); L.bloom = true; aaMode = 1; r.textureFilter = 6; targetScale = 1.f;
      break;
  }
  if (!r.fsr1 && !r.fsr4) { renderScale = targetScale; renderScaleSet = true; }
}

// Fisica do MUNDO desta cena (Settings > Physics). `gravity` vale para todos os corpos, em QUALQUER eixo (x, y ou z);
// um objeto com "vector physics" (PhysicsComp::overrideGravity) ignora este valor.
struct PhysicsSettings {
  bool enabled = true;
  float gravity[3] = {0.f, -9.81f, 0.f};
  int solverIterations = 10;   // mais = empilha melhor, custa mais
  int stepHz = 60;             // passo fixo da simulacao
  bool drawColliders = true;   // desenha as caixas/esferas de colisao na janela Scene
  float simRadius = 0.f;       // raio em volta da camera: corpos dinamicos fora dele nao sao simulados (0 = todos)
  // Recursos do Newtoon Physics (chave ausente na cena = este padrao, entao cenas antigas abrem iguais).
  bool softStep = true;        // contatos "soft" (Soft Step): estavel com razoes de massa altas
  bool warmStarting = true;    // reaproveita os impulsos do passo anterior (pilhas mais estaveis)
  bool islands = true;         // ilhas de simulacao: grupos de corpos dormem juntos
  bool interpolation = true;   // interpola a pose entre passos fixos ao desenhar (movimento suave com 144 Hz+)
  float contactHertz = 30.f;   // rigidez do contato soft (5..120)
  float contactDampingRatio = 1.f; // amortecimento do contato soft (0..5)
};

// Prende os campos da fisica em faixas seguras (arquivo editado a mao ou slider fora do limite nao quebra a simulacao).
// NaN/infinito caem no padrao. Funcao pura: testavel sem janela.
inline void clampPhysicsSettings(PhysicsSettings& p) {
  auto fin = [](float v, float d) { return std::isfinite(v) ? v : d; };
  p.contactHertz = std::clamp(fin(p.contactHertz, 30.f), 5.f, 120.f);
  p.contactDampingRatio = std::clamp(fin(p.contactDampingRatio, 1.f), 0.f, 5.f);
}

// Dados da cena fora das entidades: nome, divisao de tela, skybox, assets, render, fisica, narrativa e script.
struct SceneFile {
  std::string name = "Main";
  bool splitVertical = true;
  int splitThree = 0, splitFour = 0;   // divisao com tres e quatro cameras (game_view_model::SplitPlan)
  bool splitFill = false;          // split screen: a camera preenche cada metade (corta a vista) em vez de encaixar com barras
  SkyboxSettings sky;              // skybox de 6 imagens (skybox.hpp)
  std::vector<std::string> assets; // assets "alocados" nesta cena (carregados ao abrir)
  RenderSettings render;
  PhysicsSettings physics;
  std::string narrative; // grafo do Narrative Controller desta cena (relativo ao projeto), ex.: Assets/Narrative/Main.narr.json
  std::string script;    // codigo da cena (.js) que chama o Narrative Controller
  std::string presetPath; // arquivo de configuracao (JSON, render + fisica) desta cena; vazio = padrao do jogo
  // Cor de fundo (RGB 0..1) usada como limpeza da vista em cenas 2D. Cena 2D nova ou sem a chave "background" = branco;
  // cena 3D mantem a cor escura fixa do editor (nao lida daqui).
  float background[3] = {0.08f, 0.09f, 0.11f};
  // Tipo da cena: false = 3D (completa); true = 2D (plano XY, camera ortografica, sem sombras/luzes/skybox 3D e sem malhas 3D ao abrir).
  // Gravado no JSON como "sceneType": "2d" ou "3d". Cena antiga (sem a chave) abre como 3D.
  bool twoD = false;
};

// Fisica da cena -> JSON (par de loadPhysicsSettings).
inline tool::Json savePhysicsSettings(const PhysicsSettings& p) {
  tool::Json o = tool::Json::object();
  o.set("enabled", p.enabled); o.set("gravity", ser::vec(p.gravity, 3)); o.set("solverIterations", p.solverIterations); o.set("stepHz", p.stepHz); o.set("drawColliders", p.drawColliders); o.set("simRadius", p.simRadius);
  o.set("softStep", p.softStep); o.set("warmStarting", p.warmStarting); o.set("islands", p.islands); o.set("interpolation", p.interpolation);
  o.set("contactHertz", p.contactHertz); o.set("contactDampingRatio", p.contactDampingRatio);
  return o;
}
// JSON -> fisica da cena; valores presos em faixas seguras (arquivo editado a mao nao quebra a simulacao).
inline PhysicsSettings loadPhysicsSettings(const tool::Json& o) {
  PhysicsSettings p; p.enabled = ser::flag(o, "enabled", true); ser::readVec(o["gravity"], p.gravity, 3);
  for (float& g : p.gravity) g = std::clamp(g, -1000.f, 1000.f);
  p.solverIterations = std::clamp(static_cast<int>(ser::num(o, "solverIterations", 10.f)), 1, 50); p.stepHz = std::clamp(static_cast<int>(ser::num(o, "stepHz", 60.f)), 15, 240);
  p.drawColliders = ser::flag(o, "drawColliders", true);
  p.simRadius = std::max(0.f, ser::num(o, "simRadius", 0.f));
  p.softStep = ser::flag(o, "softStep", true); p.warmStarting = ser::flag(o, "warmStarting", true);
  p.islands = ser::flag(o, "islands", true); p.interpolation = ser::flag(o, "interpolation", true);
  p.contactHertz = ser::num(o, "contactHertz", 30.f); p.contactDampingRatio = ser::num(o, "contactDampingRatio", 1.f);
  clampPhysicsSettings(p);
  return p;
}

// Light Prism (Settings > Light e Shadows). Cada campo e um parametro direto da biblioteca; os limites evitam valores absurdos
// num .scene.json editado a mao.
inline tool::Json saveLightingSettings(const tool::LightingSettings& s) {
  tool::Json o = tool::Json::object();
  o.set("renderPath", std::clamp(static_cast<int>(s.renderPath), 0, 3));
  o.set("tier", s.tier); o.set("custom", s.custom); o.set("shadows", s.shadows);
  o.set("maxPointLights", static_cast<double>(s.maxPointLights)); o.set("maxSpotLights", static_cast<double>(s.maxSpotLights));
  o.set("autoRadiusCutoff", static_cast<double>(s.autoRadiusCutoff));
  o.set("maxLightsPerCluster", static_cast<double>(s.maxLightsPerCluster)); o.set("indicesPerCluster", static_cast<double>(s.indicesPerCluster));
  o.set("csmCascades", static_cast<double>(s.csmCascades)); o.set("shadowMapResolution", static_cast<double>(s.shadowMapResolution));
  o.set("pcfTaps", static_cast<double>(s.pcfTaps)); o.set("splitLambda", static_cast<double>(s.splitLambda));
  o.set("shadowDistance", static_cast<double>(s.shadowDistance)); o.set("blendFraction", static_cast<double>(s.blendFraction));
  o.set("casterExtension", static_cast<double>(s.casterExtension)); o.set("depthBias", static_cast<double>(s.depthBias));
  o.set("normalBias", static_cast<double>(s.normalBias)); o.set("snapToTexels", s.snapToTexels);
  o.set("pointShadowLights", static_cast<double>(s.pointShadowLights)); o.set("pointShadowResolution", static_cast<double>(s.pointShadowResolution));
  o.set("ssao", s.ssao); o.set("aoMethod", s.aoMethod); o.set("ssaoKernel", static_cast<double>(s.ssaoKernel)); o.set("ssaoRadius", static_cast<double>(s.ssaoRadius));
  o.set("ssaoBias", static_cast<double>(s.ssaoBias)); o.set("ssaoPower", static_cast<double>(s.ssaoPower)); o.set("aoDenoise", static_cast<double>(s.aoDenoise)); o.set("giDenoise", static_cast<double>(s.giDenoise));
  o.set("probeGi", s.probeGi); o.set("probeGiIntensity", static_cast<double>(s.probeGiIntensity)); o.set("probeGiMinAmbient", static_cast<double>(s.probeGiMinAmbient)); o.set("probeGiSpacing", static_cast<double>(s.probeGiSpacing));
  o.set("probeGiFarSpacing", static_cast<double>(s.probeGiFarSpacing));
  o.set("probeGiDualCascade", s.probeGiDualCascade);
  o.set("probeGiMultiBounce", s.probeGiMultiBounce);
  o.set("probeGiContactGi", static_cast<double>(s.probeGiContactGi));
  o.set("probeGiPreset", s.probeGiPreset); o.set("probeGiGridPreset", s.probeGiGridPreset);
  o.set("probeGiRaysPerProbe", static_cast<double>(s.probeGiRaysPerProbe)); o.set("probeGiBudget", static_cast<double>(s.probeGiBudget)); o.set("probeGiFrameRays", static_cast<double>(s.probeGiFrameRays));
  o.set("probeGiHysteresis", static_cast<double>(s.probeGiHysteresis));
  o.set("probeGiNormalBiasScale", static_cast<double>(s.probeGiNormalBiasScale));
  o.set("probeGiViewBiasScale", static_cast<double>(s.probeGiViewBiasScale));
  o.set("probeGiVisSharpness", static_cast<double>(s.probeGiVisSharpness));
  o.set("ssr", s.ssr); o.set("ssrStrength", static_cast<double>(s.ssrStrength));   // reflexo por tela (SSR)
  o.set("ssrSteps", static_cast<double>(s.ssrSteps)); o.set("ssrMaxDist", static_cast<double>(s.ssrMaxDist));
  o.set("ssrThickness", static_cast<double>(s.ssrThickness)); o.set("ssrRoughCutoff", static_cast<double>(s.ssrRoughCutoff));
  o.set("ssrBlur", static_cast<double>(s.ssrBlur));
  o.set("ssrIgnoreCullDist", static_cast<double>(s.ssrIgnoreCullDist));
  o.set("volumetric", s.volumetric); o.set("vol", ser::volumetric(s.vol));
  o.set("volDust", static_cast<double>(s.volDust)); o.set("volDustScale", static_cast<double>(s.volDustScale));
  o.set("volDustSpeed", static_cast<double>(s.volDustSpeed)); o.set("volViewDist", static_cast<double>(s.volViewDist));
  o.set("volSteps", static_cast<double>(s.volSteps));
  o.set("volMotes", s.volMotes);
  o.set("volMotesDensity", static_cast<double>(s.volMotesDensity));
  o.set("volMotesSize", static_cast<double>(s.volMotesSize));
  o.set("volMotesSpeed", static_cast<double>(s.volMotesSpeed));
  o.set("volMotesBrightness", static_cast<double>(s.volMotesBrightness));
  o.set("rayTracing", s.rayTracing); o.set("rtBackend", s.rtBackend); o.set("rtScale", s.rtScale);
  o.set("rtDenoise", s.rtDenoise); o.set("rtDenoiseStrength", static_cast<double>(s.rtDenoiseStrength)); o.set("rtTemporal", s.rtTemporal);
  o.set("rtAo", s.rtAo); o.set("rtAoRays", static_cast<double>(s.rtAoRays)); o.set("rtAoRadius", static_cast<double>(s.rtAoRadius));
  o.set("rtShadows", s.rtShadows); o.set("rtLocalShadows", s.rtLocalShadows); o.set("rtShadowDistance", static_cast<double>(s.rtShadowDistance));
  o.set("rtShadowSoftness", static_cast<double>(s.rtShadowSoftness)); o.set("rtShadowSamples", static_cast<double>(s.rtShadowSamples));
  if (s.rtLayerMask != ~0ull) o.set("rtLayerMask", std::to_string(s.rtLayerMask));
  o.set("rtReflections", s.rtReflections); o.set("rtReflectionDistance", static_cast<double>(s.rtReflectionDistance));
  o.set("rtGi", s.rtGi); o.set("rtGiRays", static_cast<double>(s.rtGiRays)); o.set("rtGiDistance", static_cast<double>(s.rtGiDistance));
  o.set("bloom", s.bloom); o.set("bloomStrength", static_cast<double>(s.bloomStrength));
  o.set("ambientIntensity", static_cast<double>(s.ambientIntensity)); o.set("preExposure", static_cast<double>(s.preExposure));
  o.set("tonemapMode", settings_model::ClampTonemapMode(s.tonemapMode));
  return o;
}
// JSON -> Light Prism; cada valor preso a uma faixa segura e com padrao quando a chave falta.
inline tool::LightingSettings loadLightingSettings(const tool::Json& o) {
  tool::LightingSettings s;
  s.renderPath = static_cast<tool::RenderPath>(std::clamp(static_cast<int>(ser::num(o, "renderPath", 1.f)), 0, 3));
  s.tier = std::clamp(static_cast<int>(ser::num(o, "tier", 2.f)), 0, 3);
  s.custom = ser::flag(o, "custom", false); s.shadows = ser::flag(o, "shadows", true);
  s.maxPointLights = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "maxPointLights", 4096.f)), 1, 65536));
  s.maxSpotLights = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "maxSpotLights", 1024.f)), 1, 65536));
  s.autoRadiusCutoff = ser::clampNum(o, "autoRadiusCutoff", 0.02f, 0.f, 1.f);
  s.maxLightsPerCluster = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "maxLightsPerCluster", 64.f)), 1, 1024));
  s.indicesPerCluster = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "indicesPerCluster", 8.f)), 1, 64));
  s.csmCascades = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "csmCascades", 3.f)), 1, 4));
  s.shadowMapResolution = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "shadowMapResolution", 2048.f)), 256, 4096));
  const int pcf = static_cast<int>(ser::num(o, "pcfTaps", 4.f));
  s.pcfTaps = (pcf <= 1) ? 1u : (pcf <= 4 ? 4u : 9u);
  s.pointShadowLights = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "pointShadowLights", 2.f)), 0, 4));
  s.pointShadowResolution = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "pointShadowResolution", 512.f)), 64, 1024));
  s.ssao = ser::flag(o, "ssao", true);
  s.aoMethod = std::clamp(static_cast<int>(ser::num(o, "aoMethod", 0.f)), 0, 1);
  s.ssaoKernel = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "ssaoKernel", 16.f)), 1, 32));
  s.ssaoRadius = ser::clampNum(o, "ssaoRadius", 0.5f, 0.01f, 5.f);
  s.ssaoBias = ser::clampNum(o, "ssaoBias", 0.025f, 0.f, 0.5f);
  s.ssaoPower = ser::clampNum(o, "ssaoPower", 1.f, 0.1f, 4.f); s.aoDenoise = ser::clampNum(o, "aoDenoise", 0.f, 0.f, 20.f); s.giDenoise = ser::clampNum(o, "giDenoise", 0.f, 0.f, 20.f);
  s.probeGi = ser::flag(o, "probeGi", false);   // projeto antigo abre com a mesma imagem de antes
  s.probeGiIntensity = ser::clampNum(o, "probeGiIntensity", 1.f, 0.f, 4.f);
  s.probeGiMinAmbient = ser::clampNum(o, "probeGiMinAmbient", 0.2f, 0.f, 1.f);
  s.probeGiSpacing = ser::clampNum(o, "probeGiSpacing", 2.f, 1.f, 4.f);
  s.probeGiFarSpacing = ser::clampNum(o, "probeGiFarSpacing", 4.5f, 2.5f, 24.0f);
  s.probeGiDualCascade = ser::flag(o, "probeGiDualCascade", true);
  s.probeGiMultiBounce = ser::flag(o, "probeGiMultiBounce", true);
  s.probeGiContactGi = ser::clampNum(o, "probeGiContactGi", 0.0f, 0.0f, 1.0f);
  s.probeGiPreset = std::clamp(static_cast<int>(ser::num(o, "probeGiPreset", 4.f)), 0, 4);
  s.probeGiGridPreset = std::clamp(static_cast<int>(ser::num(o, "probeGiGridPreset", 0.f)), 0, 2);
  s.probeGiRaysPerProbe = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "probeGiRaysPerProbe", 64.f)), 32, 256));
  s.probeGiBudget = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "probeGiBudget", 32.f)), 16, 512));
  s.probeGiFrameRays = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "probeGiFrameRays", 8192.f)), 1024, 32768));
  s.probeGiHysteresis = ser::clampNum(o, "probeGiHysteresis", 0.90f, 0.80f, 0.98f);
  s.probeGiNormalBiasScale = ser::clampNum(o, "probeGiNormalBiasScale", 1.0f, 0.25f, 2.5f);
  s.probeGiViewBiasScale = ser::clampNum(o, "probeGiViewBiasScale", 1.0f, 0.25f, 2.5f);
  s.probeGiVisSharpness = ser::clampNum(o, "probeGiVisSharpness", 50.0f, 1.0f, 64.0f);
  s.ssr = ser::flag(o, "ssr", false);   // projeto antigo sem o campo: SSR desligado (padrao do usuario)
  s.ssrStrength = ser::clampNum(o, "ssrStrength", 1.f, 0.f, 1.f);
  s.ssrSteps = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "ssrSteps", 64.f)), 1, 64));
  s.ssrMaxDist = ser::clampNum(o, "ssrMaxDist", 40.f, 1.f, 200.f);
  s.ssrThickness = ser::clampNum(o, "ssrThickness", 0.14f, 0.01f, 1.5f);
  s.ssrRoughCutoff = ser::clampNum(o, "ssrRoughCutoff", 0.55f, 0.15f, 1.f);
  s.ssrBlur = ser::clampNum(o, "ssrBlur", 1.f, 0.f, 1.f);
  s.ssrIgnoreCullDist = ser::clampNum(o, "ssrIgnoreCullDist", 0.f, 0.f, 200.f);
  // Projeto com o Tyndall antigo ligado abre com a luz volumetrica ligada e valores padrao (as unidades antigas eram de tela).
  s.volumetric = ser::flag(o, "volumetric", ser::flag(o, "tyndall", false));
  s.vol = ser::readVolumetric(o["vol"], s.vol);
  s.volDust = ser::clampNum(o, "volDust", 0.f, 0.f, 1.f); s.volViewDist = ser::clampNum(o, "volViewDist", 80.f, 0.f, 500.f);
  s.volDustScale = ser::clampNum(o, "volDustScale", 0.25f, 0.05f, 2.f);
  s.volDustSpeed = ser::clampNum(o, "volDustSpeed", 1.f, 0.f, 10.f);
  s.volSteps = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "volSteps", 8.f)), 8, 32));
  s.volMotes = ser::flag(o, "volMotes", false);
  s.volMotesDensity = ser::clampNum(o, "volMotesDensity", 0.55f, 0.f, 2.f);
  s.volMotesSize = ser::clampNum(o, "volMotesSize", 0.035f, 0.005f, 0.15f);
  s.volMotesSpeed = ser::clampNum(o, "volMotesSpeed", 0.35f, 0.f, 3.f);
  s.volMotesBrightness = ser::clampNum(o, "volMotesBrightness", 1.6f, 0.f, 5.f);
  s.rayTracing = ser::flag(o, "rayTracing", true);
  s.rtBackend = std::clamp(static_cast<int>(ser::num(o, "rtBackend", 0.f)), 0, 3);
  s.rtScale = std::clamp(static_cast<int>(ser::num(o, "rtScale", 1.f)), 0, 2);
  s.rtDenoise = ser::flag(o, "rtDenoise", true);
  s.rtTemporal = ser::flag(o, "rtTemporal", true);
  s.rtDenoiseStrength = ser::clampNum(o, "rtDenoiseStrength", 0.85f, 0.f, 20.f);
  s.rtAo = ser::flag(o, "rtAo", false);
  s.rtAoRays = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "rtAoRays", 3.f)), 1, static_cast<int>(tool::kMaxRtAoRays)));
  s.rtAoRadius = ser::clampNum(o, "rtAoRadius", 0.6f, 0.05f, 5.f);
  s.rtShadows = ser::flag(o, "rtShadows", false);
  s.rtLocalShadows = ser::flag(o, "rtLocalShadows", false);
  s.rtShadowDistance = ser::clampNum(o, "rtShadowDistance", 60.f, 1.f, 1000.f);
  s.rtShadowSoftness = ser::clampNum(o, "rtShadowSoftness", 0.02f, 0.f, 0.15f);
  s.rtShadowSamples = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "rtShadowSamples", 1.f)), 1, 8));
  if (o.has("rtLayerMask") && o["rtLayerMask"].isString()) {
    s.rtLayerMask = std::strtoull(o["rtLayerMask"].asString().c_str(), nullptr, 10);
  }
  s.rtReflections = ser::flag(o, "rtReflections", false);
  s.rtReflectionDistance = ser::clampNum(o, "rtReflectionDistance", 50.f, 1.f, 1000.f);
  s.rtGi = ser::flag(o, "rtGi", false);
  s.rtGiRays = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(o, "rtGiRays", 1.f)), 1, 16));
  s.rtGiDistance = ser::clampNum(o, "rtGiDistance", 8.f, 0.5f, 200.f);
  s.bloom = ser::flag(o, "bloom", false);
  s.bloomStrength = ser::clampNum(o, "bloomStrength", 0.8f, 0.f, 4.f);
  s.splitLambda = ser::clampNum(o, "splitLambda", 0.7f, 0.f, 1.f);
  s.shadowDistance = ser::clampNum(o, "shadowDistance", 100.f, 0.f, 5000.f);   // projeto sem o campo: 100 m (padrao novo)
  s.blendFraction = ser::clampNum(o, "blendFraction", 0.1f, 0.f, 0.5f);
  s.casterExtension = ser::clampNum(o, "casterExtension", 60.f, 0.f, 1000.f);
  s.depthBias = ser::clampNum(o, "depthBias", 0.05f, 0.f, 5.f);
  s.normalBias = ser::clampNum(o, "normalBias", 1.5f, 0.f, 8.f);
  s.snapToTexels = ser::flag(o, "snapToTexels", true);
  s.ambientIntensity = ser::clampNum(o, "ambientIntensity", 1.f, 0.f, 10.f);
  s.preExposure = ser::clampNum(o, "preExposure", 1.f, 0.01f, 16.f);
  s.tonemapMode = settings_model::ClampTonemapMode(static_cast<int>(ser::num(o, "tonemapMode", 0.f)));
  return s;
}

// Render da cena (iluminacao, pos-processamento, culling, distancia) -> JSON.
inline tool::Json saveRenderSettings(const RenderSettings& r) {
  tool::Json o = tool::Json::object();
  o.set("lighting", saveLightingSettings(r.lighting)); o.set("post", ser::postFx(r.post));
  o.set("frustumCull", r.frustumCull); o.set("occlusionCull", r.occlusionCull); o.set("occlusionMode", r.occlusionMode); o.set("drawDistance", static_cast<double>(r.drawDistance));
  o.set("fsr1", r.fsr1); o.set("fsrSharpness", static_cast<double>(r.fsrSharpness));
  o.set("fsr4", r.fsr4); o.set("frameGen", r.frameGen); o.set("fsrQuality", r.fsrQuality);
  o.set("fsrCustomScale", static_cast<double>(r.fsrCustomScale));
  o.set("textureFilter", r.textureFilter);
  {
    tool::Json af = tool::Json::object();
    af.set("enabled", r.aerialFog.enabled);
    af.set("color", ser::vec(&r.aerialFog.color.x, 3));
    af.set("density", static_cast<double>(r.aerialFog.density));
    af.set("startDist", static_cast<double>(r.aerialFog.startDist));
    af.set("heightBase", static_cast<double>(r.aerialFog.heightBase));
    af.set("heightFalloff", static_cast<double>(r.aerialFog.heightFalloff));
    af.set("maxOpacity", static_cast<double>(r.aerialFog.maxOpacity));
    o.set("aerialFog", std::move(af));
  }
  return o;
}
// Todo valor lido do arquivo e limitado a uma faixa segura (um .scene.json editado a mao nao pode travar o render).
// Cenas antigas (versao 0.7.14 e anteriores) tinham "shadow": essas chaves viram as correspondentes da Light Prism.
inline RenderSettings loadRenderSettings(const tool::Json& o) {
  RenderSettings r;
  if (o.has("lighting")) r.lighting = loadLightingSettings(o["lighting"]);
  else if (o.has("shadow")) {
    const auto& s = o["shadow"];
    r.lighting.shadows = ser::flag(s, "enabled", true);
    r.lighting.shadowMapResolution = static_cast<tool::u32>(std::clamp(static_cast<int>(ser::num(s, "resolution", 2048.f)), 256, 4096));
    const int pcf = static_cast<int>(ser::num(s, "pcf", 1.f));
    r.lighting.pcfTaps = pcf <= 0 ? 1u : (pcf == 1 ? 4u : 9u);
  }
  if (o.has("post")) r.post = ser::readPostFx(o["post"]);
  r.frustumCull = ser::flag(o, "frustumCull", true); r.occlusionCull = ser::flag(o, "occlusionCull", true);
  if (o.has("occlusionMode")) { const std::string& m = o["occlusionMode"].asString(); r.occlusionMode = (m == "cpu" || m == "off") ? m : "gpu"; }   // valor desconhecido = padrao
  r.drawDistance = ser::clampNum(o, "drawDistance", 0.f, 0.f, 20000.f);
  r.fsr1 = ser::flag(o, "fsr1", false);
  // Nitidez: chave nova "fsrSharpness"; cenas antigas tinham "fsr1Sharpness" (migrada aqui, sem perder o valor).
  r.fsrSharpness = ser::clampNum(o, o.has("fsrSharpness") ? "fsrSharpness" : "fsr1Sharpness", 0.2f, 0.f, 1.f);
  r.fsr4 = ser::flag(o, "fsr4", false); r.frameGen = ser::flag(o, "frameGen", false);
  r.fsrQuality = clampFsrQuality(static_cast<int>(ser::num(o, "fsrQuality", 1.f)));
  r.fsrCustomScale = ser::clampNum(o, "fsrCustomScale", 0.67f, 0.5f, 1.f);
  r.textureFilter = clampTextureFilter(static_cast<int>(ser::num(o, "textureFilter", 5.f)));
  if (o.has("aerialFog") && o["aerialFog"].isObject()) {
    const auto& af = o["aerialFog"];
    r.aerialFog.enabled = ser::flag(af, "enabled", false);
    float col[3] = {r.aerialFog.color.x, r.aerialFog.color.y, r.aerialFog.color.z};
    ser::readVec(af["color"], col, 3);
    r.aerialFog.color = {std::clamp(col[0], 0.f, 1.f), std::clamp(col[1], 0.f, 1.f), std::clamp(col[2], 0.f, 1.f)};
    r.aerialFog.density = ser::clampNum(af, "density", 0.0008f, 0.f, 0.05f);
    r.aerialFog.startDist = ser::clampNum(af, "startDist", 30.f, 0.f, 5000.f);
    r.aerialFog.heightBase = ser::clampNum(af, "heightBase", 0.f, -1000.f, 2000.f);
    r.aerialFog.heightFalloff = ser::clampNum(af, "heightFalloff", 0.015f, 0.f, 0.5f);
    r.aerialFog.maxOpacity = ser::clampNum(af, "maxOpacity", 0.85f, 0.f, 1.f);
  }
  return r;
}

// Grava texto (cria as pastas se faltar); true se escreveu sem erro.
// Grava em <arquivo>.tmp e troca pelo destino (rename). Uma falha no meio nao deixa o arquivo real pela metade.
inline bool writeTextFile(const fs::path& p, const std::string& text) {
  std::error_code ec; fs::create_directories(p.parent_path(), ec);
  fs::path tmp = p; tmp += ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    f << text;
    f.flush();
    if (!f) { fs::remove(tmp, ec); return false; }
  }
  fs::rename(tmp, p, ec);   // no Windows, std::filesystem::rename substitui o destino existente
  if (ec) { fs::remove(tmp, ec); return false; }
  return true;
}
// Le um arquivo de texto inteiro; recusa arquivos acima de maxBytes (padrao 8 MB). true se leu.
inline bool readTextFile(const fs::path& p, std::string& out, size_t maxBytes = 8u << 20) {
  std::error_code ec; const auto sz = fs::file_size(p, ec);
  if (ec || sz > maxBytes) return false;
  std::ifstream f(p, std::ios::binary); if (!f) return false;
  std::stringstream ss; ss << f.rdbuf(); out = ss.str(); return true;
}

// Limite de uma cena, igual para ler e gravar: o que o editor grava ele tem de conseguir abrir.
inline constexpr size_t kMaxSceneBytes = 128u << 20;
inline std::optional<tool::Json> readSceneJson(const fs::path& p, std::string* err = nullptr) {
  std::string text;
  if (!readTextFile(p, text, kMaxSceneBytes)) { if (err) *err = "cannot read scene '" + p.filename().string() + "'"; return std::nullopt; }
  auto j = tool::Json::parse(text, tool::Json::Limits{64, kMaxSceneBytes});
  if (j && j->isObject()) return j;
  if (err) *err = "scene file is not valid JSON";
  return std::nullopt;
}
// Grande demais nao grava: o arquivo anterior fica como esta.
inline bool writeSceneText(const fs::path& p, const std::string& text, size_t maxBytes = kMaxSceneBytes) {
  if (text.size() <= maxBytes) return writeTextFile(p, text);
  tool::debug().report("TOOL-E008", tool::Severity::Error, "scene too large to save: " + p.string() + " (" + std::to_string(text.size() >> 20) + " MB, limit " + std::to_string(maxBytes >> 20) + " MB)");
  return false;
}

// Skybox -> JSON (image0..5 e solid0..3, onde solid3 e o alfa).
inline tool::Json saveSkybox(const SkyboxSettings& s) {
  tool::Json o = tool::Json::object();
  o.set("enabled", s.enabled);
  for (int i = 0; i < 6; ++i) o.set("image" + std::to_string(i), std::string(s.face[i]));
  for (int i = 0; i < 4; ++i) o.set("solid" + std::to_string(i), static_cast<double>(s.solid[i]));   // solid3 = alfa
  return o;
}
// JSON -> skybox; chaves ausentes (cenas antigas) mantem os valores padrao.
inline SkyboxSettings loadSkybox(const tool::Json& o) {
  SkyboxSettings s;
  s.enabled = ser::flag(o, "enabled", false);
  for (int i = 0; i < 6; ++i) { const std::string k = "image" + std::to_string(i); ser::copyStr(s.face[i], sizeof s.face[i], o[k.c_str()].asString()); } // cenas antigas (faces procedurais) ficam sem imagem
  for (int i = 0; i < 4; ++i) { const std::string k = "solid" + std::to_string(i); s.solid[i] = std::clamp(ser::num(o, k.c_str(), s.solid[i]), 0.f, 1.f); }
  return s;
}

inline constexpr int kSceneSchemaVersion = 2;

// Migra cenas legadas (sem versao ou version == 1) para o schema v2, isolando normalizacoes de campos antigos.
inline void upgradeSceneSchemaV1ToV2(tool::Json& j) {
  if (!j.isObject()) return;
  const bool is2d = j.has("sceneType") && j["sceneType"].isString() && j["sceneType"].asString() == "2d";
  if (!j.has("sceneType") || !j["sceneType"].isString()) {
    j.set("sceneType", "3d");
  }
  if (!j.has("background") || !j["background"].isArray()) {
    const float bg[3] = {is2d ? 1.f : 0.08f, is2d ? 1.f : 0.09f, is2d ? 1.f : 0.11f};
    j.set("background", ser::vec(bg, 3));
  }
  if (j.has("render") && j["render"].isObject()) {
    tool::Json r = j["render"];
    if (!r.has("lighting") && r.has("shadow") && r["shadow"].isObject()) {
      const auto& s = r["shadow"];
      tool::Json lit = tool::Json::object();
      lit.set("shadows", ser::flag(s, "enabled", true));
      lit.set("shadowMapResolution", static_cast<double>(std::clamp(static_cast<int>(ser::num(s, "resolution", 2048.f)), 256, 4096)));
      const int pcf = static_cast<int>(ser::num(s, "pcf", 1.f));
      lit.set("pcfTaps", static_cast<double>(pcf <= 0 ? 1 : (pcf == 1 ? 4 : 9)));
      r.set("lighting", std::move(lit));
    }
    if (!r.has("fsrSharpness") && r.has("fsr1Sharpness")) {
      r.set("fsrSharpness", r["fsr1Sharpness"]);
    }
    if (r.has("lighting") && r["lighting"].isObject()) {
      tool::Json lit = r["lighting"];
      if (!lit.has("volumetric") && lit.has("tyndall")) {
        lit.set("volumetric", lit["tyndall"]);
      }
      r.set("lighting", std::move(lit));
    }
    j.set("render", std::move(r));
  }
  j.set("version", kSceneSchemaVersion);
}

// Grava a cena em Scenes/<nome>.scene.json (versao kSceneSchemaVersion): configuracoes + todas as entidades.
inline tool::Json sceneFileHeader(const SceneFile& info) {
  tool::Json j = tool::Json::object(), as = tool::Json::array();
  j.set("version", kSceneSchemaVersion); j.set("name", info.name); j.set("splitVertical", info.splitVertical); j.set("splitFill", info.splitFill);
  j.set("splitThree", info.splitThree); j.set("splitFour", info.splitFour);
  j.set("skybox", saveSkybox(info.sky));
  for (auto& a : info.assets) as.push(a);
  j.set("assets", as); j.set("render", saveRenderSettings(info.render)); j.set("physics", savePhysicsSettings(info.physics));
  j.set("narrative", info.narrative); j.set("script", info.script);
  j.set("presetPath", info.presetPath);   // config personalizada da cena (vazio = padrao do jogo)
  j.set("sceneType", info.twoD ? "2d" : "3d");   // tipo da cena: 2D ou 3D (ver SceneFile::twoD)
  j.set("background", ser::vec(info.background, 3));   // cor de fundo da cena 2D (ver SceneFile::background)
  return j;
}

// Texto completo da cena, com as entidades ja serializadas (as de agora ou as do instantaneo do Play). O mesmo para todos.
inline std::string sceneFileText(const SceneFile& info, const std::string& entities) {
  tool::Json j = sceneFileHeader(info);
  j.set("entities", tool::Json());
  static constexpr std::string_view kSlot = "\"entities\":null";   // aspas dentro de um texto saem com barra: so casa com o campo
  std::string t = j.dump();
  return t.replace(t.find(kSlot) + kSlot.size() - 4, 4, entities);
}

// `entities` ja em texto, com `objects` objetos: os de agora ou os do instantaneo do Play. Recusa sem tocar no arquivo.
inline bool writeSceneEntities(const Project& proj, const SceneFile& info, const std::string& entities, size_t objects, size_t limit = kMaxSceneObjects) {
  const std::string problem = sceneCountProblem(objects, limit);
  if (problem.empty()) return writeSceneText(proj.scenePath(info.name), sceneFileText(info, entities));
  tool::debug().report("TOOL-E016", tool::Severity::Error, "scene not saved: " + info.name + ": " + problem);
  return false;
}
inline bool saveSceneFile(const Project& proj, tool::Scene& sc, const SceneFile& info, size_t limit = kMaxSceneObjects) {
  const tool::Json entities = saveAllEntities(sc);
  return writeSceneEntities(proj, info, entities.dump(), entities.items().size(), limit);
}

// Apaga TODOS os objetos da cena atual (usado ao trocar de cena).
// keepTransient: undo/redo/Stop preservam a cidade do World Builder (WbTransient).
inline void clearScene(tool::Scene& sc, bool keepTransient = false) {
  sc.flushPool();   // antes: destruir uma entidade que ainda esta no pool deixaria o handle velho la dentro
  std::vector<tool::Entity> all;
  sc.world().eachAlive([&](tool::Entity e) { if (!(keepTransient && sc.world().has<WbTransient>(e))) all.push_back(e); });   // inclui dormentes
  for (auto e : all) sc.world().destroy(e);
  sc.world().reuseInOrder();   // sem isto, desfazer e Stop recriavam a lista de tras para a frente
}

// Carrega uma cena: valida a versao do schema antes de limpar a atual, migra v1->v2 se necessario e recria as entidades.
inline bool loadSceneFile(const Project& proj, tool::Scene& sc, const std::string& name, SceneFile& info, std::string* err = nullptr,
                          size_t limit = kMaxSceneObjects) {
  auto j = readSceneJson(proj.scenePath(name), err);
  if (!j) return false;
  int version = 1;
  if (j->has("version")) {
    const tool::Json& vj = (*j)["version"];
    if (!vj.isNumber() || !std::isfinite(vj.asNumber()) || vj.asNumber() < 0.0 || std::floor(vj.asNumber()) != vj.asNumber()) {
      const std::string msg = "invalid scene schema version in '" + name + "'";
      if (err) *err = msg;
      tool::logError(msg);
      return false;
    }
    const double vd = vj.asNumber();
    if (vd > static_cast<double>(kSceneSchemaVersion)) {
      const std::string msg = "unsupported scene schema version " + std::to_string(static_cast<long long>(vd)) +
                              " (max supported: " + std::to_string(kSceneSchemaVersion) + ") in '" + name + "'";
      if (err) *err = msg;
      tool::logError(msg);
      return false;
    }
    version = static_cast<int>(vd);
  }
  if (const std::string problem = sceneEntitiesProblem((*j)["entities"], limit); !problem.empty()) {   // antes do clearScene: a cena aberta fica
    const std::string msg = "scene not opened: " + name + ": " + problem;
    if (err) *err = msg;
    tool::debug().report("TOOL-E016", tool::Severity::Error, msg);
    return false;
  }
  if (version < kSceneSchemaVersion) upgradeSceneSchemaV1ToV2(*j);
  clearScene(sc);
  info = SceneFile{};
  info.name = name;
  info.splitVertical = ser::flag(*j, "splitVertical", true);
  info.splitFill = ser::flag(*j, "splitFill", false);
  info.splitThree = std::clamp(static_cast<int>(ser::num(*j, "splitThree", 0.f)), 0, 4);
  info.splitFour = std::clamp(static_cast<int>(ser::num(*j, "splitFour", 0.f)), 0, 2);
  if (j->has("skybox")) info.sky = loadSkybox((*j)["skybox"]);   // cena antiga (sem a chave) fica sem skybox
  for (auto& a : (*j)["assets"].items()) if (a.isString()) info.assets.push_back(a.asString());
  if (j->has("render")) info.render = loadRenderSettings((*j)["render"]);
  if (j->has("physics")) info.physics = loadPhysicsSettings((*j)["physics"]);
  info.narrative = (*j)["narrative"].asString(); info.script = (*j)["script"].asString();
  info.presetPath = (*j)["presetPath"].asString();   // chave ausente (cena antiga) = vazio = padrao do jogo
  info.twoD = (*j)["sceneType"].asString() == "2d";   // chave ausente (cena antiga) = 3D
  // Cor de fundo: se a chave existe, le; senao, cena 2D antiga recebe branco (o padrao novo) e 3D mantem a cor escura.
  if (j->has("background")) ser::readVec((*j)["background"], info.background, 3);
  else if (info.twoD) info.background[0] = info.background[1] = info.background[2] = 1.f;
  loadAllEntities(sc, (*j)["entities"]);
  scene_layers::sanitize(sc.world());   // camada que nao existe no arquivo vira Default, com aviso
  return true;
}

} // namespace editor
