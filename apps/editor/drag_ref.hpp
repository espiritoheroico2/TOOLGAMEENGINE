// Arraste de referencia entre paineis (modelo Unity): a origem (Assets, Hierarchy) publica um payload ao apertar o
// botao; o ponteiro passando do limiar torna o arraste ativo; ao soltar, o Inspector procura o campo sob o ponteiro.
// Global de proposito: cada painel so ve o proprio evento (roteador de ponteiro), mas o arraste cruza paineis.
// Tipos de payload: "asset-material", "asset-image", "asset-mesh", "asset-audio", "asset-sprite", "asset-anim" (.toolanim), "asset-rig" (.toolrig) (data = caminho relativo) e "hier-entity" (data = nome).
#pragma once
#include <cmath>
#include <string>
#include <utility>

namespace editor::dragref {

struct State {
  bool pending = false, active = false;
  std::string type, data;
  float px = 0.f, py = 0.f;   // onde apertou
  float x = 0.f, y = 0.f;     // ponteiro atual
};
inline State& st() { static State s; return s; }

inline void clear() { st() = State{}; }
// Origem: botao apertado sobre um item arrastavel.
inline void press(std::string type, std::string data, float x, float y) {
  State& s = st();
  s = State{};
  s.pending = true; s.type = std::move(type); s.data = std::move(data); s.px = s.x = x; s.py = s.y = y;
}
// Movimento: passando de 4 px vira arraste (menor que isso e clique).
inline void motion(float x, float y) {
  State& s = st();
  s.x = x; s.y = y;
  if (s.pending && !s.active && std::hypot(x - s.px, y - s.py) > 4.f) s.active = true;
}
[[nodiscard]] inline bool active() { return st().active; }
// true se o payload serve a uma lista de tipos aceitos separados por espaco (ex.: "asset-image hier-entity").
[[nodiscard]] inline bool accepts(const std::string& types) {
  const std::string& t = st().type;
  for (size_t p = 0; (p = types.find(t, p)) != std::string::npos; p += t.size()) {
    const bool lo = p == 0 || types[p - 1] == ' ', hi = p + t.size() == types.size() || types[p + t.size()] == ' ';
    if (lo && hi) return true;
  }
  return false;
}
// Nome sem pasta nem extensao (".mat.json"/".json"): o material de <projeto>/Materials e guardado so pelo nome.
[[nodiscard]] inline std::string materialNameOf(const std::string& rel) {
  if (rel.rfind("Materials/", 0) != 0 || rel.size() < 16 || rel.compare(rel.size() - 5, 5, ".json") != 0) return {};
  // Grafos Shader Nodes em Materials/ nao sao MaterialAsset; devem gerar payload "asset-shadergraph".
  auto endsWith = [&](const char* suf, std::size_t n) {
    return rel.size() >= n && rel.compare(rel.size() - n, n, suf) == 0;
  };
  if (endsWith(".shadernodes.json", 17) || endsWith(".shadergraph.json", 17)) return {};
  std::string n = rel.substr(10, rel.size() - 15);
  if (n.size() > 4 && n.compare(n.size() - 4, 4, ".mat") == 0) n.resize(n.size() - 4);
  return n.find('/') == std::string::npos ? n : std::string();
}

}  // namespace editor::dragref
