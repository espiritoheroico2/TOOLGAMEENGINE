#pragma once

// Arquivo .toolsprite: um personagem inteiro num arquivo so (folhas, recortes, pivos, colisores e animacoes).
// {"format":"toolsprite","version":1,"sheets":[{image,width,height}],"sprites":[{sheet,name,rect,...}],"animations":[...]}
// O arquivo e entrada nao confiavel: indice fora da lista, limite passado ou numero invalido recusa o arquivo inteiro.
// Chave desconhecida e guardada e regravada. Versao maior que a daqui abre so para leitura.

#include "tool/sprite/clips.hpp"

#include <initializer_list>
#include <limits>

namespace tool::sprite {

inline constexpr int kFileVersion = 1;
inline constexpr std::size_t kMaxFileBytes = 8u << 20, kMaxSheets = 64, kMaxSprites = 4096, kMaxAnimations = 256, kMaxFrames = 1024;
inline constexpr int kMaxSheetSide = 16384;

struct Sheet {
  std::string image;   // caminho no projeto
  int width = 0, height = 0;
  std::string extra;
  bool operator==(const Sheet& o) const = default;
};

struct SpriteFile {
  int version = kFileVersion;
  std::vector<Sheet> sheets;
  std::vector<SpriteSlice> slices;
  std::vector<Clip> clips;
  std::string extra;
  [[nodiscard]] bool readOnly() const { return version > kFileVersion; }
};

namespace file_detail {

inline std::string unknownKeys(const Json& o, std::initializer_list<const char*> known) {
  Json rest = Json::object();
  for (const auto& [k, v] : o.members())
    if (std::find(known.begin(), known.end(), std::string_view(k)) == known.end()) rest.set(k, v);
  return rest.members().empty() ? std::string{} : rest.dump();
}
// As chaves conhecidas valem mais que as guardadas.
inline Json withExtra(Json o, const std::string& extra) {
  if (extra.empty()) return o;
  if (const auto more = Json::parse(extra); more && more->isObject())
    for (const auto& [k, v] : more->members()) if (!o.has(k)) o.set(k, v);
  return o;
}
// Inteiro no intervalo [lo, hi]; ausente = lo. Texto, fracao, NaN e infinito nao passam.
inline bool readInt(const Json& o, const char* key, int lo, int hi, int& out) {
  if (!o.has(key)) { out = lo; return true; }
  const double v = o[key].asNumber(std::numeric_limits<double>::quiet_NaN());
  if (!(v >= lo && v <= hi) || v != std::floor(v)) return false;
  out = static_cast<int>(v);
  return true;
}
inline bool finite(const Json& v) {
  if (v.isNumber()) return std::isfinite(v.asNumber());
  for (const Json& i : v.items()) if (!finite(i)) return false;
  for (const auto& [k, i] : v.members()) if (!finite(i)) return false;
  return true;
}
// O recorte que sai da folha e aparado: o Sprite Editor deixa arrastar para fora, e recusar perderia o arquivo.
inline void clampRect(Rect& r, const Sheet& s) {
  r.w = std::clamp(r.w, 1, std::max(1, s.width));
  r.h = std::clamp(r.h, 1, std::max(1, s.height));
  r.x = std::clamp(r.x, 0, std::max(0, s.width - r.w));
  r.y = std::clamp(r.y, 0, std::max(0, s.height - r.h));
}

}  // namespace file_detail

// nullopt = recusado; `error` diz o que e onde.
inline std::optional<SpriteFile> parseSpriteFile(std::string_view text, std::string& error) {
  namespace fd = file_detail;
  const auto refuse = [&](std::string why) { error = std::move(why); return std::nullopt; };
  const auto at = [](const char* list, std::size_t i) { return std::string(list) + "[" + std::to_string(i) + "]"; };
  if (text.size() > kMaxFileBytes) return refuse("arquivo maior que 8 MB");
  const auto j = Json::parse(text);
  if (!j || !j->isObject()) return refuse("nao e um JSON valido");
  if ((*j)["format"].asString() != "toolsprite") return refuse("falta \"format\": \"toolsprite\"");
  if (!fd::finite(*j)) return refuse("numero infinito ou invalido");
  SpriteFile f;
  if (!fd::readInt(*j, "version", 1, 1000000, f.version)) return refuse("version invalida");
  const auto &sheets = (*j)["sheets"].items(), &sprites = (*j)["sprites"].items(), &anims = (*j)["animations"].items();
  if (sheets.empty()) return refuse("nenhuma folha em sheets");
  if (sheets.size() > kMaxSheets) return refuse("mais de 64 folhas");
  if (sprites.size() > kMaxSprites) return refuse("mais de 4096 recortes");
  if (anims.size() > kMaxAnimations) return refuse("mais de 256 animacoes");
  f.extra = fd::unknownKeys(*j, {"format", "version", "sheets", "sprites", "animations"});
  for (std::size_t i = 0; i < sheets.size(); ++i) {
    Sheet s;
    s.image = sheets[i]["image"].asString();
    if (s.image.empty()) return refuse(at("sheets", i) + " sem image");
    if (!fd::readInt(sheets[i], "width", 1, kMaxSheetSide, s.width) || !fd::readInt(sheets[i], "height", 1, kMaxSheetSide, s.height))
      return refuse(at("sheets", i) + " com tamanho invalido");
    s.extra = fd::unknownKeys(sheets[i], {"image", "width", "height"});
    f.sheets.push_back(std::move(s));
  }
  for (std::size_t i = 0; i < sprites.size(); ++i) {
    SpriteSlice s = sliceFromJson(sprites[i]);
    if (!fd::readInt(sprites[i], "sheet", 0, static_cast<int>(f.sheets.size()) - 1, s.sheet)) return refuse(at("sprites", i) + " aponta uma folha que nao existe");
    fd::clampRect(s.rect, f.sheets[static_cast<std::size_t>(s.sheet)]);
    s.extra = fd::unknownKeys(sprites[i], {"sheet", "name", "rect", "pivot", "pivots", "collider"});
    f.slices.push_back(std::move(s));
  }
  for (std::size_t i = 0; i < anims.size(); ++i) {
    const auto& frames = anims[i]["frames"].items();
    if (frames.size() > kMaxFrames) return refuse(at("animations", i) + " com mais de 1024 quadros");
    for (std::size_t k = 0; k < frames.size(); ++k) {
      int slice = 0;
      if (!frames[k].has("slice") || !fd::readInt(frames[k], "slice", 0, static_cast<int>(f.slices.size()) - 1, slice))
        return refuse(at("animations", i) + "." + at("frames", k) + " aponta um recorte que nao existe");
    }
    f.clips.push_back(clipFromJson(anims[i]));
    f.clips.back().extra = fd::unknownKeys(anims[i], {"name", "fps", "speed", "loop", "frames"});
  }
  return f;
}

inline std::string spriteFileText(const SpriteFile& f) {
  namespace fd = file_detail;
  Json root = Json::object(), sheets = Json::array(), sprites = Json::array(), anims = Json::array();
  for (const Sheet& s : f.sheets) {
    Json o = Json::object();
    o.set("image", s.image);
    o.set("width", s.width);
    o.set("height", s.height);
    sheets.push(fd::withExtra(std::move(o), s.extra));
  }
  for (const SpriteSlice& s : f.slices) {
    Json o = sliceToJson(s);
    o.set("sheet", s.sheet);
    sprites.push(fd::withExtra(std::move(o), s.extra));
  }
  for (const Clip& c : f.clips) anims.push(fd::withExtra(clipToJson(c), c.extra));
  root.set("format", std::string("toolsprite"));
  root.set("version", f.version);
  root.set("sheets", sheets);
  root.set("sprites", sprites);
  root.set("animations", anims);
  return fd::withExtra(std::move(root), f.extra).dump();
}

// Converte o arquivo antigo (uma folha), sem mexer nos retangulos: toca igual. Quadro de recorte inexistente sai.
inline SpriteFile fromAsset(const Asset& a) {
  SpriteFile f;
  f.sheets.push_back({a.image, a.width, a.height, {}});
  f.slices = a.slices;
  for (SpriteSlice& s : f.slices) { s.sheet = 0; }
  f.clips = a.clips;
  const int n = static_cast<int>(f.slices.size());
  for (Clip& c : f.clips) std::erase_if(c.frames, [n](const Frame& fr) { return fr.slice < 0 || fr.slice >= n; });
  return f;
}

// Retangulo normalizado do recorte na folha dele (como o do arquivo antigo). false se nao existe.
inline bool sliceUv(const SpriteFile& f, int slice, float uv[4]) {
  if (slice < 0 || slice >= static_cast<int>(f.slices.size())) return false;
  const SpriteSlice& s = f.slices[static_cast<std::size_t>(slice)];
  const Sheet& sh = f.sheets[static_cast<std::size_t>(s.sheet)];
  if (sh.width <= 0 || sh.height <= 0) return false;   // so o arquivo antigo pode ter
  const float w = static_cast<float>(sh.width), h = static_cast<float>(sh.height);
  uv[0] = static_cast<float>(s.rect.x) / w;
  uv[1] = static_cast<float>(s.rect.y) / h;
  uv[2] = static_cast<float>(s.rect.x + s.rect.w) / w;
  uv[3] = static_cast<float>(s.rect.y + s.rect.h) / h;
  return true;
}

}  // namespace tool::sprite
