#pragma once

// Q-213: clipes de animacao de sprite (fila de quadros, tempo, loop/ping-pong/once), pontos nomeados e o JSON do
// asset do sprite (<imagem>.sprite.json). Modulo puro (sem SDL nem ECS): o Sprite Editor edita, o editor em Play
// anima o SpriteRenderer, e os testes (Editor.SpriteAnim) rodam sem janela.

#include "sprite_slicing.hpp"

#include "tool/core/json.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace editor::sprite_anim {

namespace ss = editor::sprite_slicing;

enum class LoopMode : std::uint8_t { Loop = 0, Once = 1, PingPong = 2 };

inline const char* loopName(LoopMode m) {
  return m == LoopMode::Once ? "once" : m == LoopMode::PingPong ? "pingpong" : "loop";
}
inline LoopMode loopFromName(const std::string& s) {
  return s == "once" ? LoopMode::Once : s == "pingpong" ? LoopMode::PingPong : LoopMode::Loop;
}

// Um quadro do clipe: o recorte da folha e uma duracao propria (s). duration <= 0 = usa 1/fps do clipe.
struct Frame {
  int slice = 0;
  float duration = 0.f;
  bool operator==(const Frame& o) const = default;
};

struct Clip {
  std::string name = "Clip";
  float fps = 12.f;     // quadros por segundo (1..120)
  float speed = 1.f;    // multiplica o tempo (0..8)
  LoopMode loop = LoopMode::Loop;
  std::vector<Frame> frames;
  bool operator==(const Clip& o) const = default;
};

// Duracao (s) do quadro `i` da fila.
inline float frameSeconds(const Clip& c, std::size_t i) {
  if (i >= c.frames.size()) return 0.f;
  const float d = c.frames[i].duration;
  return d > 0.f ? d : 1.f / std::clamp(c.fps, 1.f, 120.f);
}

// Ordem de reproducao dos indices da fila. Ping-pong: 0..n-1 e volta n-2..1 (as pontas nao repetem).
inline std::vector<int> playOrder(const Clip& c) {
  std::vector<int> o;
  const int n = static_cast<int>(c.frames.size());
  for (int i = 0; i < n; ++i) o.push_back(i);
  if (c.loop == LoopMode::PingPong)
    for (int i = n - 2; i >= 1; --i) o.push_back(i);
  return o;
}

// Duracao de um ciclo inteiro (ping-pong inclui a volta).
inline float cycleSeconds(const Clip& c) {
  float t = 0.f;
  for (int i : playOrder(c)) t += frameSeconds(c, static_cast<std::size_t>(i));
  return t;
}

struct Sample {
  int frame = 0;          // indice na fila do clipe (nao o numero do recorte)
  bool finished = false;  // so Once: passou do fim
};

// Quadro mostrado apos `t` segundos de clipe (t ja multiplicado pela velocidade).
inline Sample sampleClip(const Clip& c, float t) {
  if (c.frames.empty()) return {0, true};
  const std::vector<int> order = playOrder(c);
  const float cycle = cycleSeconds(c);
  if (cycle <= 0.f) return {order.back(), c.loop == LoopMode::Once};
  t = std::max(0.f, t);
  if (c.loop == LoopMode::Once) {
    if (t >= cycle) return {order.back(), true};
  } else {
    t = std::fmod(t, cycle);
  }
  float acc = 0.f;
  for (int i : order) {
    acc += frameSeconds(c, static_cast<std::size_t>(i));
    if (t < acc) return {i, false};
  }
  return {order.back(), false};
}

// Tempo (s) em que o quadro `frame` da fila comeca (primeira vez na ordem de reproducao). Usado para pular no preview.
inline float frameStartTime(const Clip& c, int frame) {
  float t = 0.f;
  for (int i : playOrder(c)) {
    if (i == frame) return t;
    t += frameSeconds(c, static_cast<std::size_t>(i));
  }
  return 0.f;
}

// Numero do recorte mostrado em `t` (ou -1 se o clipe nao tem quadros).
inline int sliceAt(const Clip& c, float t) {
  if (c.frames.empty()) return -1;
  return c.frames[static_cast<std::size_t>(sampleClip(c, t).frame)].slice;
}

// --- Edicao da fila (Animation strip) ---
inline void addFrame(Clip& c, int slice, int at = -1) {
  const int pos = (at < 0 || at > static_cast<int>(c.frames.size())) ? static_cast<int>(c.frames.size()) : at;
  c.frames.insert(c.frames.begin() + pos, Frame{std::max(0, slice), 0.f});
}
inline bool removeFrame(Clip& c, int i) {
  if (i < 0 || i >= static_cast<int>(c.frames.size())) return false;
  c.frames.erase(c.frames.begin() + i);
  return true;
}
// Copia o quadro `i` logo depois dele.
inline bool duplicateFrame(Clip& c, int i) {
  if (i < 0 || i >= static_cast<int>(c.frames.size())) return false;
  c.frames.insert(c.frames.begin() + i + 1, c.frames[static_cast<std::size_t>(i)]);
  return true;
}
// Arrastar o quadro `from` para a posicao `to` (indice final).
inline bool moveFrame(Clip& c, int from, int to) {
  const int n = static_cast<int>(c.frames.size());
  if (from < 0 || from >= n || to < 0 || to >= n || from == to) return false;
  Frame f = c.frames[static_cast<std::size_t>(from)];
  c.frames.erase(c.frames.begin() + from);
  c.frames.insert(c.frames.begin() + to, f);
  return true;
}

// --- Lista de clipes ---
inline std::string uniqueClipName(const std::vector<Clip>& clips, const std::string& base, int ignore = -1) {
  const std::string b = base.empty() ? "Clip" : base;
  auto taken = [&](const std::string& n) {
    for (std::size_t i = 0; i < clips.size(); ++i) if (static_cast<int>(i) != ignore && clips[i].name == n) return true;
    return false;
  };
  if (!taken(b)) return b;
  for (int i = 2; i < 10000; ++i) if (!taken(b + "_" + std::to_string(i))) return b + "_" + std::to_string(i);
  return b;
}
inline int addClip(std::vector<Clip>& clips, const std::string& name = "Clip") {
  Clip c;
  c.name = uniqueClipName(clips, name);
  clips.push_back(std::move(c));
  return static_cast<int>(clips.size()) - 1;
}
inline bool renameClip(std::vector<Clip>& clips, int i, const std::string& name) {
  if (i < 0 || i >= static_cast<int>(clips.size()) || name.empty()) return false;
  clips[static_cast<std::size_t>(i)].name = uniqueClipName(clips, name, i);
  return true;
}
inline bool removeClip(std::vector<Clip>& clips, int i) {
  if (i < 0 || i >= static_cast<int>(clips.size())) return false;
  clips.erase(clips.begin() + i);
  return true;
}
inline const Clip* findClip(const std::vector<Clip>& clips, const std::string& name) {
  for (const auto& c : clips) if (c.name == name) return &c;
  return nullptr;
}

// Reprodutor: acumula o tempo do clipe (ja com a velocidade do clipe e a do componente).
struct Player {
  float time = 0.f;
  bool playing = true;
};
inline Sample advance(Player& p, const Clip& c, float dt, float speedScale = 1.f) {
  if (p.playing) p.time += std::max(0.f, dt) * std::clamp(c.speed, 0.f, 8.f) * std::max(0.f, speedScale);
  const Sample s = sampleClip(c, p.time);
  if (s.finished && c.loop == LoopMode::Once) p.playing = false;
  return s;
}

// --- Asset do sprite (<imagem>.sprite.json): recortes com pontos nomeados e colisor, mais os clipes ---
struct Asset {
  std::string image;
  int width = 0, height = 0;
  std::vector<ss::SpriteSlice> slices;
  std::vector<Clip> clips;
};

inline tool::Json pivotsToJson(const std::vector<ss::NamedPivot>& v) {
  tool::Json a = tool::Json::array();
  for (const auto& p : v) {
    tool::Json o = tool::Json::object();
    o.set("name", p.name);
    tool::Json pos = tool::Json::array();
    pos.push(static_cast<double>(p.x));
    pos.push(static_cast<double>(p.y));
    o.set("pos", pos);
    o.set("main", p.main);
    a.push(o);
  }
  return a;
}
inline std::vector<ss::NamedPivot> pivotsFromJson(const tool::Json& a) {
  std::vector<ss::NamedPivot> v;
  for (const auto& o : a.items()) {
    ss::NamedPivot p;
    p.name = o["name"].asString();
    p.x = std::clamp(static_cast<float>(o["pos"].items().size() > 0 ? o["pos"].items()[0].asNumber(0.5) : 0.5), 0.f, 1.f);
    p.y = std::clamp(static_cast<float>(o["pos"].items().size() > 1 ? o["pos"].items()[1].asNumber(0.5) : 0.5), 0.f, 1.f);
    p.main = o["main"].asBool(false);
    if (!p.name.empty()) v.push_back(std::move(p));
  }
  return v;
}

inline tool::Json clipToJson(const Clip& c) {
  tool::Json o = tool::Json::object();
  o.set("name", c.name);
  o.set("fps", static_cast<double>(c.fps));
  o.set("speed", static_cast<double>(c.speed));
  o.set("loop", std::string(loopName(c.loop)));
  tool::Json fr = tool::Json::array();
  for (const auto& f : c.frames) {
    tool::Json fo = tool::Json::object();
    fo.set("slice", f.slice);
    if (f.duration > 0.f) fo.set("duration", static_cast<double>(f.duration));
    fr.push(fo);
  }
  o.set("frames", fr);
  return o;
}
inline Clip clipFromJson(const tool::Json& o) {
  Clip c;
  c.name = o["name"].asString();
  if (c.name.empty()) c.name = "Clip";
  c.fps = std::clamp(static_cast<float>(o["fps"].asNumber(12)), 1.f, 120.f);
  c.speed = std::clamp(static_cast<float>(o["speed"].asNumber(1)), 0.f, 8.f);
  c.loop = loopFromName(o["loop"].asString());
  for (const auto& f : o["frames"].items()) {
    Frame fr;
    fr.slice = std::max(0, static_cast<int>(f["slice"].asNumber(0)));
    fr.duration = std::max(0.f, static_cast<float>(f["duration"].asNumber(0)));
    c.frames.push_back(fr);
  }
  return c;
}

inline std::string exportAsset(const Asset& a) {
  tool::Json root = tool::Json::object();
  root.set("image", a.image);
  root.set("width", a.width);
  root.set("height", a.height);
  tool::Json sl = tool::Json::array();
  for (ss::SpriteSlice s : a.slices) {
    ss::normalizePivots(s);
    tool::Json o = tool::Json::object();
    o.set("name", s.name);
    tool::Json rc = tool::Json::array();
    for (int v : {s.rect.x, s.rect.y, s.rect.w, s.rect.h}) rc.push(v);
    o.set("rect", rc);
    tool::Json pv = tool::Json::array();
    pv.push(static_cast<double>(s.pivotX));
    pv.push(static_cast<double>(s.pivotY));
    o.set("pivot", pv);
    if (!s.pivots.empty()) o.set("pivots", pivotsToJson(s.pivots));
    if (s.collider.kind != ss::ColliderKind::None) {
      tool::Json c = tool::Json::object();
      c.set("type", std::string(s.collider.kind == ss::ColliderKind::Box ? "box" : "circle"));
      tool::Json off = tool::Json::array();
      off.push(static_cast<double>(s.collider.offsetX));
      off.push(static_cast<double>(s.collider.offsetY));
      c.set("offset", off);
      tool::Json sz = tool::Json::array();
      sz.push(static_cast<double>(s.collider.width));
      sz.push(static_cast<double>(s.collider.height));
      c.set("size", sz);
      c.set("radius", static_cast<double>(s.collider.radius));
      o.set("collider", c);
    }
    sl.push(o);
  }
  root.set("sprites", sl);
  tool::Json cl = tool::Json::array();
  for (const auto& c : a.clips) cl.push(clipToJson(c));
  root.set("animations", cl);
  return root.dump();
}

inline std::optional<Asset> parseAsset(std::string_view text) {
  const auto j = tool::Json::parse(text);
  if (!j || !j->isObject()) return std::nullopt;
  Asset a;
  a.image = (*j)["image"].asString();
  a.width = static_cast<int>((*j)["width"].asNumber(0));
  a.height = static_cast<int>((*j)["height"].asNumber(0));
  for (const auto& o : (*j)["sprites"].items()) {
    ss::SpriteSlice s;
    s.name = o["name"].asString();
    const auto& rc = o["rect"].items();
    if (rc.size() >= 4) s.rect = {static_cast<int>(rc[0].asNumber()), static_cast<int>(rc[1].asNumber()),
                                  static_cast<int>(rc[2].asNumber()), static_cast<int>(rc[3].asNumber())};
    const auto& pv = o["pivot"].items();
    if (pv.size() >= 2) {
      s.pivotX = std::clamp(static_cast<float>(pv[0].asNumber(0.5)), 0.f, 1.f);
      s.pivotY = std::clamp(static_cast<float>(pv[1].asNumber(0.5)), 0.f, 1.f);
    }
    s.pivots = pivotsFromJson(o["pivots"]);
    ss::normalizePivots(s);
    const std::string ck = o["collider"]["type"].asString();
    if (ck == "box" || ck == "circle") {
      s.collider.kind = ck == "box" ? ss::ColliderKind::Box : ss::ColliderKind::Circle;
      const auto& off = o["collider"]["offset"].items();
      const auto& sz = o["collider"]["size"].items();
      if (off.size() >= 2) { s.collider.offsetX = static_cast<float>(off[0].asNumber()); s.collider.offsetY = static_cast<float>(off[1].asNumber()); }
      if (sz.size() >= 2) { s.collider.width = static_cast<float>(sz[0].asNumber()); s.collider.height = static_cast<float>(sz[1].asNumber()); }
      s.collider.radius = static_cast<float>(o["collider"]["radius"].asNumber());
    }
    a.slices.push_back(std::move(s));
  }
  for (const auto& c : (*j)["animations"].items()) a.clips.push_back(clipFromJson(c));
  return a;
}

// Retangulo normalizado (u0, v0, u1, v1; origem no canto superior esquerdo) do recorte `slice`. false se nao existe.
inline bool sliceUv(const Asset& a, int slice, float uv[4]) {
  if (slice < 0 || slice >= static_cast<int>(a.slices.size()) || a.width <= 0 || a.height <= 0) return false;
  const ss::Rect& r = a.slices[static_cast<std::size_t>(slice)].rect;
  uv[0] = static_cast<float>(r.x) / static_cast<float>(a.width);
  uv[1] = static_cast<float>(r.y) / static_cast<float>(a.height);
  uv[2] = static_cast<float>(r.x + r.w) / static_cast<float>(a.width);
  uv[3] = static_cast<float>(r.y + r.h) / static_cast<float>(a.height);
  return true;
}

// Ponto nomeado de um recorte, para scripts ("hand", "feet"). Sem lista, "Pivot"/"main" devolvem o pivo principal.
inline bool pivotByName(const Asset& a, int slice, const std::string& name, float& x, float& y) {
  if (slice < 0 || slice >= static_cast<int>(a.slices.size())) return false;
  const ss::SpriteSlice& s = a.slices[static_cast<std::size_t>(slice)];
  if (const ss::NamedPivot* p = ss::findPivot(s, name)) { x = p->x; y = p->y; return true; }
  if (s.pivots.empty() && (name == "Pivot" || name == "main")) { x = s.pivotX; y = s.pivotY; return true; }
  return false;
}

}  // namespace editor::sprite_anim
