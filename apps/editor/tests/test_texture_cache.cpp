// Compressao nativa das texturas do projeto (texture_cache.hpp): escolha do formato, cache em disco, troca em segundo
// plano, botao de recomprimir e pacote exportado. Sem janela.
#include "../project.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { ++fails; std::printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

namespace fs = std::filesystem;
namespace tc = editor::texture_cache;

template <class F> static tool::Texture make(tool::u32 w, tool::u32 h, F&& px) {
  tool::Texture t; t.w = w; t.h = h; t.id = 1; t.rgba.resize(static_cast<std::size_t>(w) * h * 4u);
  for (tool::u32 y = 0; y < h; ++y) for (tool::u32 x = 0; x < w; ++x) px(x, y, &t.rgba[(static_cast<std::size_t>(y) * w + x) * 4u]);
  return t;
}
static void writeTga(const fs::path& p, const tool::Texture& t) {   // 32 bits, linha 0 em cima
  unsigned char h[18] = {0, 0, 2}; h[12] = t.w & 255; h[13] = t.w >> 8; h[14] = t.h & 255; h[15] = t.h >> 8; h[16] = 32; h[17] = 0x28;
  std::ofstream o(p, std::ios::binary); o.write(reinterpret_cast<const char*>(h), 18);
  for (std::size_t i = 0; i < t.rgba.size(); i += 4) { const char b[4] = {char(t.rgba[i + 2]), char(t.rgba[i + 1]), char(t.rgba[i]), char(t.rgba[i + 3])}; o.write(b, 4); }
}
static int worst(const tool::Texture& a, const tool::Texture& b) {   // maior diferenca de canal, em 32 x 32 amostras
  int m = 0;
  for (int y = 0; y < 32; ++y) for (int x = 0; x < 32; ++x) {
    unsigned char p[4], q[4]; const float u = (x + 0.5f) / 32.f, v = (y + 0.5f) / 32.f;
    a.texel(u, v, p); b.texel(u, v, q);
    for (int c = 0; c < 4; ++c) m = std::max(m, std::abs(int(p[c]) - int(q[c])));
  }
  return m;
}
static void waitCompression(editor::AssetLib& lib) {
  for (int i = 0; i < 3000 && lib.texturesCompressing(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  lib.pollTextures();
}

int main() {
  const std::atomic<bool> go{false}, halt{true};
  auto color = [](tool::u32 x, tool::u32 y, tool::u8* p) { p[0] = tool::u8(40 + x); p[1] = tool::u8(200 - y); p[2] = tool::u8(60 + (x + y) / 2); p[3] = 255; };
  const auto rgb = make(128, 64, color);
  const auto gray = make(64, 64, [](tool::u32 x, tool::u32, tool::u8* p) { p[0] = p[1] = p[2] = tool::u8(x * 3); p[3] = 255; });
  const auto cut = make(64, 64, [](tool::u32 x, tool::u32, tool::u8* p) { p[0] = 30; p[1] = 160; p[2] = 40; p[3] = x % 8 < 4 ? 255 : 0; });
  const auto bump = make(64, 64, [](tool::u32 x, tool::u32, tool::u8* p) {
    const float a = 0.5f * std::sin(x * 0.4f); p[0] = tool::u8(127.5f + 127.5f * std::sin(a)); p[1] = 128; p[2] = tool::u8(127.5f + 127.5f * std::cos(a)); p[3] = 255; });
  const auto sky = make(64, 64, [](tool::u32, tool::u32, tool::u8* p) { p[0] = 90; p[1] = 150; p[2] = 250; p[3] = 255; });

  // Formato por conteudo.
  tool::Texture t;
  CHECK(tc::compress(rgb, tc::Mode::Quality, t, go) && t.hasBc7Mips() && t.levels() == 8 && t.rgba.empty() && worst(rgb, t) <= 6);
  CHECK(tc::compress(rgb, tc::Mode::Memory, t, go) && t.hasBc1Mips());
  CHECK(tc::compress(gray, tc::Mode::Quality, t, go) && t.hasBc4Mips() && worst(gray, t) <= 6);
  CHECK(tc::compress(cut, tc::Mode::Memory, t, go) && t.hasBc7Mips() && worst(cut, t) <= 6);   // BC1 perderia o alfa
  CHECK(tc::classify(cut).cutout && !tc::classify(rgb).cutout);
  CHECK(tc::classify(bump).normal && !tc::classify(sky).normal && !tc::classify(rgb).normal);
  CHECK(tc::compress(bump, tc::Mode::Memory, t, go) && t.hasBc7Mips());
  // O que fica como esta: modo desligado, pequena, lado que nao e multiplo de 4, e interrompida.
  CHECK(!tc::compress(rgb, tc::Mode::Off, t, go) && !tc::compress(rgb, tc::Mode::Quality, t, halt));
  CHECK(!tc::compress(make(32, 32, color), tc::Mode::Quality, t, go) && !tc::compress(make(66, 64, color), tc::Mode::Quality, t, go));

  const fs::path root = fs::temp_directory_path() / "toolengine_texture_cache", out = fs::temp_directory_path() / "toolengine_texture_pack";
  std::error_code ec; fs::remove_all(root, ec); fs::remove_all(out, ec); fs::create_directories(root / "Assets");
  const fs::path img = root / "Assets/a.tga", file = tc::cachePath(img, tc::Mode::Quality);
  writeTga(img, rgb); writeTga(root / "Assets/g.tga", gray); writeTga(root / "Assets/s.tga", make(16, 16, color));

  // Troca em segundo plano, no mesmo ponteiro.
  editor::Project proj; proj.root = root;
  {
    editor::AssetLib lib(&proj); lib.setAsyncTextures(true); lib.setTextureCompression(tc::Mode::Quality);
    const tool::Texture* a = lib.texture("Assets/a.tga"); const tool::Texture* s = lib.texture("Assets/s.tga");
    CHECK(a && a->hasRgba() && s && s->hasRgba());
    const tool::u64 id = a ? a->id : 0;
    waitCompression(lib);
    CHECK(a && a == lib.texture("Assets/a.tga") && a->hasBc7Mips() && a->rgba.empty() && a->id != id && worst(rgb, *a) <= 6);
    CHECK(s && s->hasRgba() && fs::exists(file));
    // Recomprimir refaz um cache estragado que ainda parece valido.
    { std::fstream f(file, std::ios::binary | std::ios::in | std::ios::out); f.seekp(148); const std::string junk(512, '\x40'); f.write(junk.data(), 512); }
    lib.recompressTextures(); CHECK(!fs::exists(file));
    a = lib.texture("Assets/a.tga"); waitCompression(lib);
    CHECK(a && a->hasBc7Mips() && worst(rgb, *a) <= 6 && fs::exists(file));
    // Desligar volta para a imagem original.
    lib.setTextureCompression(tc::Mode::Off); a = lib.texture("Assets/a.tga"); CHECK(a && a->hasRgba());
  }
  { editor::AssetLib lib(&proj); lib.setTextureCompression(tc::Mode::Quality); const auto* a = lib.texture("Assets/a.tga"); CHECK(a && a->hasRgba() && !lib.texturesCompressing()); }   // modo sincrono: sem compressao

  // Cache: vale para esta imagem; cortado ou de outra versao da imagem nao vale.
  CHECK(tc::load(img, tc::Mode::Quality, t) && t.levels() == 8 && worst(rgb, t) <= 6);
  CHECK(!tc::load(img, tc::Mode::Memory, t) && !tc::load(img, tc::Mode::Off, t));

  // Pacote: leva o cache, que continua valendo quando a data da copia muda.
  fs::create_directories(out / "Assets"); for (const char* n : {"a.tga", "g.tga", "s.tga"}) fs::copy_file(root / "Assets" / n, out / "Assets" / n);
  bool ok = false;
  CHECK(tc::package(root, out, tc::Mode::Quality, ok) == 2 && ok);
  fs::last_write_time(out / "Assets/a.tga", fs::file_time_type::clock::now() + std::chrono::hours(5));
  CHECK(tc::load(out / "Assets/a.tga", tc::Mode::Quality, t) && t.hasBc7Mips());
  CHECK(tc::load(out / "Assets/g.tga", tc::Mode::Quality, t) && t.hasBc4Mips());

  fs::resize_file(file, fs::file_size(file) - 40); CHECK(!tc::load(img, tc::Mode::Quality, t));
  CHECK(tc::compress(rgb, tc::Mode::Quality, t, go) && tc::save(file, t, tc::stampOf(img)) && tc::load(img, tc::Mode::Quality, t));
  fs::last_write_time(img, fs::file_time_type::clock::now() + std::chrono::hours(1)); CHECK(!tc::load(img, tc::Mode::Quality, t));

  fs::remove_all(root, ec); fs::remove_all(out, ec);
  std::printf("%s (%d falha(s))\n", fails ? "FALHOU" : "TODOS OS TESTES PASSARAM", fails);
  return fails ? 1 : 0;
}
