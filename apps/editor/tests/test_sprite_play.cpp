// Animacao de sprites no Play: varias animacoes no mesmo objeto, folhas diferentes, fim de clipe, pivo e colisor do quadro.
#include "../components.hpp"
#include "../sprite_library.hpp"
#include "../sprite_play.hpp"

#include <chrono>
#include <cstdio>

using namespace editor;
namespace ts = tool::sprite;
using Kind = sprite_play::Notice::Kind;

static int g_fail = 0;
static void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok    " : "FALHOU", what);
  if (!ok) ++g_fail;
}

static ts::SpriteFile Hero() {
  ts::SpriteFile f;
  f.sheets = {{"corre.png", 64, 32, {}}, {"pula.png", 32, 64, {}}};
  for (int i = 0; i < 4; ++i) {
    ts::SpriteSlice s;
    s.sheet = i / 2;
    s.rect = i < 2 ? ts::Rect{i * 32, 0, 32, 32} : ts::Rect{0, (i - 2) * 32, 32, 32};
    s.pivotY = 1.f;
    f.slices.push_back(s);
  }
  f.slices[2].collider = {ts::ColliderKind::Box, 0.f, 8.f, 16.f, 16.f, 0.f};
  f.clips = {{"correndo", 10.f, 1.f, ts::LoopMode::Loop, {{0, 0.f}, {1, 0.f}}, {}}, {"pulo", 10.f, 1.f, ts::LoopMode::Once, {{2, 0.f}, {3, 0.f}}, {}}};
  return f;
}

int main() {
  const ts::SpriteFile hero = Hero();
  tool::World w;
  const tool::Entity e = w.create();
  SpriteRenderer sr;
  sr.setTexturePath("corre.png");
  sr.setSpriteFile("Assets/heroi.toolsprite");
  std::snprintf(sr.animClip, sizeof sr.animClip, "correndo");
  w.add<SpriteRenderer>(e, sr);
  const auto fileOf = [&](const SpriteRenderer& s) { return s.hasSpriteFile() ? &hero : nullptr; };
  const auto sprite = [&]() -> SpriteRenderer& { return *w.get<SpriteRenderer>(e); };
  const auto tick = [&](float dt) { sprite_play::Out o; sprite_play::tick(w, dt, fileOf, o); return o; };

  sprite_play::start(w);
  tick(0.15f);
  Check(sprite().uvRect[0] == 0.5f && std::string(sprite().texturePath()) == "corre.png", "toca o clipe do objeto");

  // Pedir o clipe que ja toca, todo quadro, nao volta ao comeco.
  const float before = sprite().animTime;
  Check(sprite_play::play(sprite(), &hero, "correndo") && sprite().animTime == before, "playing_same_clip_does_not_restart");
  Check(sprite_play::play(sprite(), &hero, "correndo", true) && sprite().animTime == 0.f, "restart volta ao comeco");

  // Outro clipe, de outra folha, no mesmo objeto.
  Check(sprite_play::play(sprite(), &hero, "pulo"), "script_play_switches_clip: aceita");
  sprite().frameCollider = true;
  sprite_play::Out o = tick(0.f);
  Check(std::string(sprite().texturePath()) == "pula.png" && sprite().uvRect[3] == 0.5f, "script_play_switches_clip: troca a folha");
  const auto* m = w.get<MeshRenderer>(e);
  Check(m && std::string(m->texturePath()) == "pula.png", "o desenho usa a folha nova");
  Check(o.shapes.size() == 1 && o.shapes[0].half[0] == 0.25f && o.shapes[0].offset[1] == -0.25f, "colisor do quadro na escala do objeto");
  Check(sprite().pivot[1] == 0.5f, "pivo do quadro fica desligado por padrao");
  sprite().framePivot = true;
  o = tick(0.11f);
  Check(sprite().pivot[1] == 0.f, "pivo do quadro: o pe do recorte (embaixo na folha) e o pe na cena");

  // Fim do clipe sem repeticao: um aviso, uma vez, no ultimo quadro.
  o = tick(0.2f);
  Check(o.notices.size() == 1 && o.notices[0].kind == Kind::Ended && o.notices[0].clip == "pulo" && !sprite().animPlaying, "clip_end_sends_event");
  Check(tick(0.2f).notices.empty(), "o aviso sai uma vez so");
  Check(sprite_play::play(sprite(), &hero, "pulo") && sprite().animPlaying && sprite().animTime == 0.f, "clipe que terminou pode tocar de novo");

  // Clipe que nao existe: recusa e a animacao atual continua.
  Check(!sprite_play::play(sprite(), &hero, "voando") && std::string(sprite().animClip) == "pulo" && sprite().animPlaying, "unknown_clip: continua a atual");
  Check(sprite_play::clipNames(&hero) == "correndo, pulo", "lista os que existem");
  std::snprintf(sprite().animClip, sizeof sprite().animClip, "errado");
  o = tick(0.1f);
  Check(o.notices.size() == 1 && o.notices[0].kind == Kind::Missing && tick(0.1f).notices.empty(), "clipe errado no Inspector avisa uma vez");

  // Cena: os campos novos vao e voltam; cena antiga nao ganha campo.
  tool::Json j = tool::Json::object();
  saveSpriteJson(w, e, j);
  const tool::Entity e2 = w.create();
  loadSpriteJson(w, e2, j);
  Check(std::string(w.get<SpriteRenderer>(e2)->spriteFile()) == "Assets/heroi.toolsprite" && w.get<SpriteRenderer>(e2)->framePivot, "cena guarda o arquivo do sprite");
  const tool::Entity e3 = w.create();
  w.add<SpriteRenderer>(e3, SpriteRenderer{});
  tool::Json k = tool::Json::object();
  saveSpriteJson(w, e3, k);
  Check(!k["sprite"].has("spriteFile") && !k["sprite"].has("framePivot"), "cena antiga fica igual");

  // Biblioteca: um leitor so, com o arquivo novo ou o antigo; arquivo estragado e recusado.
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "toolsprite_lib_test";
  fs::create_directories(dir);
  const auto put = [&](const char* n, const std::string& t) { std::ofstream(dir / n, std::ios::binary) << t; return dir / n; };
  SpriteLibrary files;
  const auto get = [&](const fs::path& f, bool recheck = true) { return files.get(f.filename().string(), [&] { return f; }, recheck); };
  const auto* a = get(put("h.toolsprite", ts::spriteFileText(hero)));
  Check(a && a->clips.size() == 2 && get(dir / "h.toolsprite") == a, "le uma vez e guarda");
  ts::Asset old{"m.png", 32, 32, {ts::SpriteSlice{}}, {}};
  old.slices[0].rect = {0, 0, 32, 32};
  Check(get(put("m.png.sprite.json", ts::exportAsset(old))) != nullptr, "le o .sprite.json antigo");
  Check(!get(put("ruim.toolsprite", "{\"format\":\"toolsprite\"}")) && !get(dir / "nao_existe.toolsprite"), "recusa o estragado");
  put("h.toolsprite", "{");
  fs::last_write_time(dir / "h.toolsprite", fs::last_write_time(dir / "h.toolsprite") + std::chrono::seconds(2));
  Check(get(dir / "h.toolsprite", false) != nullptr, "durante o Play vale o que foi lido");
  Check(get(dir / "h.toolsprite") == nullptr, "fora do Play, arquivo mudado e lido de novo");
  std::error_code ec;
  fs::remove_all(dir, ec);

  // Medicao: mil sprites animados.
  tool::World many;
  for (int i = 0; i < 1000; ++i) many.add<SpriteRenderer>(many.create(), sr);
  sprite_play::start(many);
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < 100; ++i) { sprite_play::Out x; sprite_play::tick(many, 0.1f, fileOf, x); }
  std::printf("  1000 sprites, troca em todo quadro: %.3f ms por quadro\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 100.0);

  std::printf(g_fail ? "%d FALHA(S)\n" : "TODOS OS TESTES PASSARAM (%d falha(s))\n", g_fail);
  return g_fail != 0;
}
