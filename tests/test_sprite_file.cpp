// Arquivo .toolsprite: ida e volta, recusa do que esta errado, chaves desconhecidas e versao futura.
#include "test.hpp"
#include "tool/sprite/sprite_file.hpp"

#include <chrono>
#include <cstdio>
#include <string>

using namespace tool::sprite;

namespace {

SpriteFile hero() {
  SpriteFile f;
  f.sheets = {{"Assets/heroi.png", 128, 64, {}}, {"Assets/heroi_pulo.png", 64, 64, {}}};
  for (int i = 0; i < 6; ++i) {
    SpriteSlice s;
    s.name = "q" + std::to_string(i);
    s.sheet = i < 4 ? 0 : 1;
    s.rect = {(i % 4) * 32, 0, 32, 64};
    s.pivotY = 1.f;
    f.slices.push_back(s);
  }
  f.slices[1].collider = {ColliderKind::Box, 1.f, 2.f, 20.f, 60.f, 0.f};
  addPivot(f.slices[2], "mao", 0.25f, 0.5f);
  f.clips = {{"correndo", 10.f, 1.f, LoopMode::Loop, {{0, 0.f}, {1, 0.2f}, {2, 0.f}}, {}}, {"pulo", 8.f, 1.f, LoopMode::Once, {{4, 0.f}, {5, 0.f}}, {}}};
  return f;
}
bool refused(const std::string& text, const char* has) {
  std::string why;
  const bool no = !parseSpriteFile(text, why);
  if (!no || why.find(has) == std::string::npos) std::printf("  recusa: '%s'\n", why.c_str());
  return no && why.find(has) != std::string::npos;
}
std::string swap(std::string t, const std::string& a, const std::string& b) {
  const std::size_t i = t.find(a);
  return i == std::string::npos ? std::string() : t.replace(i, a.size(), b);
}

}  // namespace

TEST(toolsprite_round_trip) {
  const SpriteFile f = hero();
  std::string why;
  const auto g = parseSpriteFile(spriteFileText(f), why);
  CHECK(g && g->sheets == f.sheets && g->slices == f.slices && g->clips == f.clips);
  float uv[4]{};
  CHECK(g && sliceUv(*g, 4, uv) && uv[0] == 0.f && uv[2] == 0.5f);
  CHECK(g && !sliceUv(*g, 6, uv));
}

TEST(toolsprite_rejects_bad_index) {
  const std::string t = spriteFileText(hero());
  CHECK(refused(swap(t, "\"slice\":5", "\"slice\":6"), "animations[1].frames[1]"));
  CHECK(refused(swap(t, "\"slice\":5", "\"slice\":-1"), "animations[1].frames[1]"));
  CHECK(refused(swap(t, "\"slice\":5", "\"slice\":1.5"), "animations[1].frames[1]"));
  CHECK(refused(swap(t, "\"sheet\":1", "\"sheet\":2"), "sprites[4]"));
  CHECK(refused(swap(t, "\"width\":128", "\"width\":0"), "sheets[0]"));
  CHECK(refused(t.substr(0, t.size() / 2), "JSON"));
  CHECK(refused("{\"image\":\"a.png\",\"sprites\":[]}", "format"));
  CHECK(refused("[]", "JSON"));
}

TEST(toolsprite_limits) {
  SpriteFile f = hero();
  f.clips[0].frames.assign(kMaxFrames + 1, Frame{0, 0.f});
  CHECK(refused(spriteFileText(f), "1024"));
  f = hero();
  f.sheets.assign(kMaxSheets + 1, f.sheets[0]);
  CHECK(refused(spriteFileText(f), "64 folhas"));
  CHECK(refused(std::string(kMaxFileBytes + 1, ' '), "8 MB"));
  f = hero();
  f.slices[0].rect = {120, -5, 32, 640};   // arrastado para fora da folha: apara, nao recusa
  std::string why;
  const auto g = parseSpriteFile(spriteFileText(f), why);
  CHECK(g && g->slices[0].rect == (Rect{96, 0, 32, 64}));
}

TEST(toolsprite_keeps_unknown_keys) {
  std::string t = spriteFileText(hero());
  t = swap(t, "\"format\"", "\"autor\":{\"nome\":\"x\"},\"format\"");
  t = swap(t, "\"image\"", "\"filtro\":\"pixel\",\"image\"");
  t = swap(t, "\"name\":\"pulo\"", "\"som\":\"pulo.wav\",\"name\":\"pulo\"");
  std::string why;
  auto f = parseSpriteFile(t, why);
  CHECK(f.has_value());
  if (!f) return;
  f->clips.erase(f->clips.begin());   // a chave anda com o dono, nao com a posicao
  const std::string out = spriteFileText(*f);
  CHECK(out.find("\"autor\":{\"nome\":\"x\"}") != std::string::npos);
  CHECK(out.find("\"filtro\":\"pixel\"") != std::string::npos);
  CHECK(out.find("\"som\":\"pulo.wav\"") != std::string::npos);
}

TEST(toolsprite_future_version_is_read_only) {
  std::string why;
  const auto f = parseSpriteFile(swap(spriteFileText(hero()), "\"version\":1", "\"version\":2"), why);
  CHECK(f && f->readOnly() && f->clips.size() == 2);
  CHECK(!hero().readOnly());
}

TEST(toolsprite_from_old_json_plays_the_same) {
  Asset a;
  a.image = "Assets/moeda.png"; a.width = 64; a.height = 16;
  for (int i = 0; i < 4; ++i) { SpriteSlice s; s.name = "m"; s.rect = {i * 16, 0, 16, 16}; a.slices.push_back(s); }
  a.clips = {{"gira", 12.f, 1.f, LoopMode::Loop, {{0, 0.f}, {3, 0.f}, {9, 0.f}}, {}}};
  std::string why;
  const auto f = parseSpriteFile(spriteFileText(fromAsset(a)), why);
  CHECK(f && f->clips[0].frames.size() == 2);
  for (int i = 0; f && i < 4; ++i) {
    float u[4]{}, v[4]{};
    CHECK(sliceUv(a, i, u) && sliceUv(*f, i, v) && std::equal(u, u + 4, v));
  }
}

TEST(toolsprite_opens_200_frames_fast) {
  SpriteFile f = hero();
  while (f.slices.size() < 200) f.slices.push_back(f.slices[f.slices.size() % 6]);
  for (int i = 0; i < 200; ++i) f.clips[0].frames.push_back({i, 0.f});
  const std::string t = spriteFileText(f);
  std::string why;
  const auto a = std::chrono::steady_clock::now();
  const auto g = parseSpriteFile(t, why);
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
  std::printf("  200 recortes e 200 quadros: %.2f ms\n", ms);
  CHECK(g && ms < 50.0);   // meta 5 ms; a folga e para maquina ocupada
}
