// render_layers.hpp - Sistema de RenderLayers por projeto e LOD Dissolve por distancia/camada (Entity Manager + Camera).
//
// Cada objeto da cena possui uma RenderLayer (padrao: Default, id 0). As camadas vivem no project.json para que todas as
// cenas do projeto compartilhem nomes, ids (0..63) e paradas de LOD Dissolve.
#pragma once
#include "tool/core/json.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace editor {

constexpr std::uint32_t kMaxRenderLayers = 64;
constexpr std::uint32_t kDefaultRenderLayerId = 0;

struct LodDissolveStop {
  float distance = 30.f;      // metros da camera (0..2000)
  float dissolvePct = 0.f;    // percentual de dissolve de faces (0..100%)
};

// Bits de reflexo de uma camada (SSR), na mesma ordem do GBuf e do texInfo.z do proxy: bit0 = recebe reflexo, bit1 = aparece em reflexos.
constexpr std::uint32_t kReflBitReceives = 1u;
constexpr std::uint32_t kReflBitVisible = 2u;
constexpr std::uint32_t kReflBitsAll = kReflBitReceives | kReflBitVisible;

struct RenderLayerDef {
  std::uint32_t id = 0;
  std::string name = "Default";
  std::vector<LodDissolveStop> lodStops;
  bool reflects = true;              // o SSR e o RT calculam reflexo nos pixels desta camada (bit 0: recebe reflexo)
  bool inFront = false;              // no jogo, desenha na frente do cenario (arma e maos): ver view_on_top.hpp
  bool visibleInReflections = true;  // vale so para o SSR: objetos desta camada aparecem no SSR (desligado: o raio SSR os atravessa)

  std::uint32_t reflectionBits() const {
    return (reflects ? kReflBitReceives : 0u) | (visibleInReflections ? kReflBitVisible : 0u);
  }

  static std::vector<LodDissolveStop> defaultStops() {
    return {{30.f, 0.f}, {50.f, 25.f}, {70.f, 50.f}, {90.f, 90.f}};
  }
};

// Resumo pronto para o shader da GPU (EmCullCB): distancias de transicao para LOD1, LOD2, cull total e dissolve alto.
struct LayerLodThresholds {
  float lod1Dist = 1e9f;         // distancia (m) onde dissolve >= 20% -> troca para LOD1 (ou dissolve 25% em malha 1-LOD)
  float lod2Dist = 1e9f;         // distancia (m) onde dissolve >= 50% -> troca para LOD2 (ou dissolve 50% em malha 1-LOD)
  float cullDist = 1e9f;         // distancia (m) onde dissolve >= 99% -> descarta 100%
  float dissolveHighDist = 1e9f; // distancia (m) onde dissolve >= 80% -> dissolve 90% em malha 1-LOD
};

struct RenderLayerRegistry {
  std::vector<RenderLayerDef> layers;

  RenderLayerRegistry() { ensureDefault(); }

  void ensureDefault() {
    for (std::size_t i = 0; i < layers.size(); ++i) {
      if (layers[i].id == kDefaultRenderLayerId) {
        if (i != 0) std::swap(layers[0], layers[i]);
        if (layers[0].name.empty()) layers[0].name = "Default";
        if (layers[0].lodStops.empty()) layers[0].lodStops = RenderLayerDef::defaultStops();
        return;
      }
    }
    RenderLayerDef def;
    def.id = kDefaultRenderLayerId;
    def.name = "Default";
    def.lodStops = RenderLayerDef::defaultStops();
    layers.insert(layers.begin(), std::move(def));
  }

  RenderLayerDef* findById(std::uint32_t id) {
    for (auto& l : layers) if (l.id == id) return &l;
    return nullptr;
  }
  const RenderLayerDef* findById(std::uint32_t id) const {
    for (const auto& l : layers) if (l.id == id) return &l;
    return nullptr;
  }
  const RenderLayerDef* findByName(const std::string& name) const {
    for (const auto& l : layers) if (l.name == name) return &l;
    return nullptr;
  }
  std::uint32_t idByName(const std::string& name) const {
    const RenderLayerDef* l = findByName(name);
    return l ? l->id : kDefaultRenderLayerId;
  }
  std::string nameOf(std::uint32_t id) const {
    const RenderLayerDef* l = findById(id);
    return l ? l->name : std::string("Default");
  }
  // Bits de reflexo da camada (id desconhecido = camada Default: reflete e aparece nos reflexos).
  std::uint32_t reflectionBitsOf(std::uint32_t id) const {
    const RenderLayerDef* l = findById(id);
    return l ? l->reflectionBits() : kReflBitsAll;
  }
  // Assinatura dos bits de reflexo de todas as camadas: muda quando qualquer um muda (invalida os proxies do EM).
  std::uint64_t reflectionSignature() const {
    std::uint64_t h = 1469598103934665603ull;
    for (const auto& l : layers) h = (h ^ ((static_cast<std::uint64_t>(l.id) << 2) | l.reflectionBits() | (l.inFront ? 1ull << 40 : 0ull))) * 1099511628211ull;
    return h;
  }
  // Bit N ligado = a camada N e desenhada na frente do cenario.
  std::uint64_t inFrontMask() const {
    std::uint64_t m = 0;
    for (const auto& l : layers) if (l.inFront && l.id < 64u) m |= 1ull << l.id;
    return m;
  }
  std::size_t indexOfId(std::uint32_t id) const {
    for (std::size_t i = 0; i < layers.size(); ++i) if (layers[i].id == id) return i;
    return 0;
  }

  // Cria uma nova RenderLayer com id livre (1..63). Se o nome for vazio, gera "Layer N".
  // Recusa nome duplicado ou limite de 64 camadas atingido. Retorna o id criado (0 = falha).
  std::uint32_t createLayer(const std::string& rawName) {
    ensureDefault();
    if (layers.size() >= kMaxRenderLayers) return 0;
    bool used[kMaxRenderLayers] = {};
    for (const auto& l : layers) if (l.id < kMaxRenderLayers) used[l.id] = true;
    std::uint32_t freeId = 0;
    for (std::uint32_t id = 1; id < kMaxRenderLayers; ++id) { if (!used[id]) { freeId = id; break; } }
    if (freeId == 0) return 0;
    std::string nm = rawName;
    while (!nm.empty() && nm.front() == ' ') nm.erase(nm.begin());
    while (!nm.empty() && nm.back() == ' ') nm.pop_back();
    if (nm.size() > 36) nm.resize(36);
    if (nm.empty()) nm = "Layer " + std::to_string(freeId);
    for (const auto& l : layers) if (l.name == nm) return 0;
    RenderLayerDef d;
    d.id = freeId;
    d.name = std::move(nm);
    d.lodStops = RenderLayerDef::defaultStops();
    layers.push_back(std::move(d));
    return freeId;
  }

  // Apaga uma camada pelo id (Default id 0 nunca e apagada).
  bool deleteLayer(std::uint32_t id) {
    if (id == kDefaultRenderLayerId) return false;
    for (std::size_t i = 0; i < layers.size(); ++i) {
      if (layers[i].id == id) { layers.erase(layers.begin() + static_cast<long>(i)); return true; }
    }
    return false;
  }

  // Apaga todas as camadas customizadas, mantendo apenas Default (id 0).
  void deleteAllLayers() {
    ensureDefault();
    if (layers.size() > 1) layers.erase(layers.begin() + 1, layers.end());
  }

  bool addLodStop(std::uint32_t layerId) {
    RenderLayerDef* l = findById(layerId);
    if (!l || l->lodStops.size() >= 16) return false;
    float nextDist = 30.f, nextPct = 0.f;
    if (!l->lodStops.empty()) {
      nextDist = std::min(10000.f, l->lodStops.back().distance + 20.f);
      nextPct = std::min(100.f, l->lodStops.back().dissolvePct + 20.f);
    }
    l->lodStops.push_back({nextDist, nextPct});
    return true;
  }

  bool removeLodStop(std::uint32_t layerId, std::size_t index) {
    RenderLayerDef* l = findById(layerId);
    if (!l || index >= l->lodStops.size()) return false;
    l->lodStops.erase(l->lodStops.begin() + static_cast<long>(index));
    return true;
  }

  // Converte as paradas de dissolve de uma camada em limiares de distancia para a GPU (LOD1, LOD2, cull).
  LayerLodThresholds thresholdsFor(std::uint32_t layerId) const {
    LayerLodThresholds out;
    const RenderLayerDef* l = findById(layerId);
    if (!l || l->lodStops.empty()) return out;
    // Ordena copia por distancia crescente para encontrar a primeira distancia de cada faixa.
    std::vector<LodDissolveStop> s = l->lodStops;
    std::sort(s.begin(), s.end(), [](const LodDissolveStop& a, const LodDissolveStop& b) { return a.distance < b.distance; });
    for (const auto& st : s) {
      if (st.dissolvePct >= 99.f && out.cullDist > 1e8f) out.cullDist = st.distance;
      if (st.dissolvePct >= 80.f && out.dissolveHighDist > 1e8f) out.dissolveHighDist = st.distance;
      if (st.dissolvePct >= 50.f && out.lod2Dist > 1e8f) out.lod2Dist = st.distance;
      if (st.dissolvePct >= 20.f && out.lod1Dist > 1e8f) out.lod1Dist = st.distance;
    }
    return out;
  }

  void fillGpuThresholds(std::array<LayerLodThresholds, kMaxRenderLayers>& out) const {
    const LayerLodThresholds defT = thresholdsFor(kDefaultRenderLayerId);
    out.fill(defT);
    for (const auto& l : layers) {
      if (l.id < kMaxRenderLayers) out[l.id] = thresholdsFor(l.id);
    }
  }

  tool::Json toJson() const {
    using tool::Json;
    Json arr = Json::array();
    for (const auto& l : layers) {
      Json o = Json::object();
      o.set("id", static_cast<double>(l.id));
      o.set("name", l.name);
      o.set("reflects", l.reflects);
      o.set("visibleInReflections", l.visibleInReflections);
      if (l.inFront) o.set("inFront", true);
      Json stops = Json::array();
      for (const auto& s : l.lodStops) {
        Json so = Json::object();
        so.set("distance", static_cast<double>(s.distance));
        so.set("dissolve", static_cast<double>(s.dissolvePct));
        stops.push(so);
      }
      o.set("lodStops", stops);
      arr.push(o);
    }
    return arr;
  }

  void fromJson(const tool::Json& arr) {
    layers.clear();
    if (arr.isArray()) {
      bool used[kMaxRenderLayers] = {};
      for (const auto& o : arr.items()) {
        if (!o.isObject() || layers.size() >= kMaxRenderLayers) continue;
        const int rawId = o["id"].isNumber() ? static_cast<int>(o["id"].asNumber()) : -1;
        if (rawId < 0 || rawId >= static_cast<int>(kMaxRenderLayers) || used[rawId]) continue;
        std::string nm = o["name"].asString().substr(0, 36);
        if (nm.empty()) nm = rawId == 0 ? "Default" : ("Layer " + std::to_string(rawId));
        used[rawId] = true;
        RenderLayerDef d;
        d.id = static_cast<std::uint32_t>(rawId);
        d.name = std::move(nm);
        d.reflects = o["reflects"].asBool(true);                          // ausente (projeto antigo) = reflete
        d.visibleInReflections = o["visibleInReflections"].asBool(true);  // ausente = aparece nos reflexos
        d.inFront = o["inFront"].asBool(false);
        if (o["lodStops"].isArray()) {
          for (const auto& so : o["lodStops"].items()) {
            if (!so.isObject() || d.lodStops.size() >= 16) continue;
            const float dist = std::clamp(so["distance"].isNumber() ? static_cast<float>(so["distance"].asNumber()) : 30.f, 0.f, 10000.f);
            const float pct = std::clamp(so["dissolve"].isNumber() ? static_cast<float>(so["dissolve"].asNumber()) : 0.f, 0.f, 100.f);
            d.lodStops.push_back({dist, pct});
          }
        } else {
          d.lodStops = RenderLayerDef::defaultStops();
        }
        layers.push_back(std::move(d));
      }
    }
    ensureDefault();
  }
};

}  // namespace editor
