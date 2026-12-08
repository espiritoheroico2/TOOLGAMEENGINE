// Compressao NTBC no editor (ntbc_import.hpp + image_io.cpp): configuracao do project.json, escolha BC1/BC4, imagem com
// alfa pulada, escolha do .ntbc irmao (mais novo usa; mais velho ou corrompido cai na imagem), ida e volta da
// compressao e o trabalho em segundo plano. Sem janela. Roda no ctest como Editor.NtbcImport.
#include "image_io.hpp"
#include "ntbc_import.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>

namespace fs = std::filesystem;
namespace ni = editor::ntbc_import;

static int g_run = 0, g_fail = 0;
static void check(bool ok, const char* what) {
  ++g_run;
  if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; }
}

// Textura sintetica: gradiente suave RGB (nao e cinza), opaca.
static std::vector<tool::u8> gradientRgba(tool::u32 w, tool::u32 h) {
  std::vector<tool::u8> px(static_cast<std::size_t>(w) * h * 4u);
  for (tool::u32 y = 0; y < h; ++y)
    for (tool::u32 x = 0; x < w; ++x) {
      const std::size_t k = (static_cast<std::size_t>(y) * w + x) * 4u;
      px[k] = static_cast<tool::u8>(40 + (x * 180) / w);
      px[k + 1] = static_cast<tool::u8>(50 + (y * 160) / h);
      px[k + 2] = static_cast<tool::u8>(90 + ((x + y) * 90) / (w + h));
      px[k + 3] = 255;
    }
  return px;
}

static double meanAbsErrRgb(const std::vector<tool::u8>& a, const std::vector<tool::u8>& b) {
  if (a.size() != b.size() || a.empty()) return 1e9;
  double sum = 0; std::size_t n = 0;
  for (std::size_t i = 0; i + 3 < a.size(); i += 4)
    for (int c = 0; c < 3; ++c) { sum += std::abs(int(a[i + c]) - int(b[i + c])); ++n; }
  return sum / static_cast<double>(n);
}

static void testSettingsDefaultsAndJson() {
  ni::Settings s;   // padroes: desligado, 60 passos, BC4 ligado
  check(!s.compressOnImport && s.trainSteps == 60 && s.bc4SingleChannel, "padroes: desligado, 60 passos, BC4 ligado");
  // Projeto antigo (sem a chave "ntbc"): le com os padroes.
  const ni::Settings old = ni::Settings::fromJson(tool::Json::object());
  check(!old.compressOnImport && old.trainSteps == 60 && old.bc4SingleChannel, "projeto antigo sem bloco ntbc le os padroes");
  // Ida e volta.
  ni::Settings a; a.compressOnImport = true; a.trainSteps = 120; a.bc4SingleChannel = false;
  const ni::Settings b = ni::Settings::fromJson(a.toJson());
  check(b.compressOnImport && b.trainSteps == 120 && !b.bc4SingleChannel, "ida e volta do JSON");
  // Arquivo editado a mao: passos fora da faixa 20..200 sao presos.
  tool::Json j = tool::Json::object(); j.set("trainSteps", 5);
  check(ni::Settings::fromJson(j).trainSteps == 20, "passos abaixo de 20 viram 20");
  j.set("trainSteps", 5000);
  check(ni::Settings::fromJson(j).trainSteps == 200, "passos acima de 200 viram 200");
}

static void testKindAndAlpha() {
  const auto rgb = gradientRgba(8, 8);
  ni::Settings s;
  check(!ni::isGrayscale(rgb.data(), 8, 8), "gradiente colorido nao e 1 canal");
  check(!ni::hasRelevantAlpha(rgb.data(), 8, 8), "imagem opaca nao tem alfa relevante");
  std::vector<tool::u8> gray(8 * 8 * 4);
  for (std::size_t i = 0; i < 64; ++i) { gray[i * 4] = gray[i * 4 + 1] = gray[i * 4 + 2] = static_cast<tool::u8>(i * 4); gray[i * 4 + 3] = 255; }
  check(ni::isGrayscale(gray.data(), 8, 8), "R==G==B em todos os pixels e 1 canal");
  gray[10 * 4 + 1] ^= 1;   // um unico pixel deixa de ser cinza
  check(!ni::isGrayscale(gray.data(), 8, 8), "um pixel colorido derruba a deteccao de 1 canal");
  gray[10 * 4 + 1] ^= 1;
  check(ni::chooseKind(gray.data(), 8, 8, s) == ni::Kind::Bc4, "cinza com BC4 ligado usa BC4");
  s.bc4SingleChannel = false;
  check(ni::chooseKind(gray.data(), 8, 8, s) == ni::Kind::Bc1, "cinza com BC4 desligado usa BC1");
  s.bc4SingleChannel = true;
  check(ni::chooseKind(rgb.data(), 8, 8, s) == ni::Kind::Bc1, "colorida usa BC1");
  std::vector<tool::u8> a = rgb; a[3] = 128;
  check(ni::hasRelevantAlpha(a.data(), 8, 8), "pixel com alfa < 255 e alfa relevante");
}

static void testCompressBc1RoundTrip() {
  constexpr tool::u32 W = 64, H = 64;
  const auto rgba = gradientRgba(W, H);
  std::vector<tool::u8> out;
  ni::Result r;
  check(ni::compressRgba(rgba.data(), W, H, ni::Settings{}, out, r) == ni::Status::Compressed, "BC1: comprime");
  check(r.kind == ni::Kind::Bc1, "BC1: tipo escolhido");
  check(out.size() < rgba.size() / 4, "BC1: .ntbc bem menor que RGBA8 cru");
  std::size_t expRaw = 0, expBc1 = 0;
  for (tool::u32 mw = W, mh = H;; mw = std::max(1u, mw >> 1), mh = std::max(1u, mh >> 1)) {
    expRaw += static_cast<std::size_t>(mw) * mh * 4u;
    expBc1 += static_cast<std::size_t>((mw + 3u) / 4u) * ((mh + 3u) / 4u) * 8u;
    if (mw == 1 && mh == 1) break;
  }
  check(r.vramBefore == expRaw && r.vramAfter == expBc1, "BC1: VRAM antes/depois da cadeia de mipmaps");
  tool::Texture t;
  check(ni::decodeToTexture(out, t) && t.w == W && t.h == H && t.hasBc1() && t.hasBc1Mips() && t.bc1Mips.size() == 7u && t.rgba.size() == rgba.size(), "BC1: decodifica (bc1/bc1Mips para a GPU e rgba para a CPU)");
  const double err = meanAbsErrRgb(rgba, t.rgba);
  std::printf("  BC1 erro medio absoluto: %.2f / 255\n", err);
  check(err < 8.0, "BC1: erro medio baixo");
}

static void testCompressBc4RoundTrip() {
  constexpr tool::u32 W = 32, H = 32;
  std::vector<tool::u8> rgba(W * H * 4);
  for (tool::u32 i = 0; i < W * H; ++i) {
    const tool::u8 v = static_cast<tool::u8>((i * 255u) / (W * H));
    rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = v; rgba[i * 4 + 3] = 255;
  }
  std::vector<tool::u8> out;
  ni::Result r;
  check(ni::compressRgba(rgba.data(), W, H, ni::Settings{}, out, r) == ni::Status::Compressed && r.kind == ni::Kind::Bc4, "BC4: mapa cinza comprime como BC4");
  check(out.size() < rgba.size() / 4, "BC4: .ntbc menor que RGBA8");
  tool::Texture t;
  check(ni::decodeToTexture(out, t) && t.w == W && t.h == H && t.rgba.size() == rgba.size(), "BC4: decodifica para RGBA cinza");
  check(!t.hasBc1(), "BC4: sem bc1 (a GPU recebe RGBA8; ver ntbc_import.hpp)");
  const double err = meanAbsErrRgb(rgba, t.rgba);
  std::printf("  BC4 erro medio absoluto: %.2f / 255\n", err);
  check(err < 3.0, "BC4: erro medio baixo");
  check(t.rgba.size() >= 4 && t.rgba[0] == t.rgba[1] && t.rgba[1] == t.rgba[2] && t.rgba[3] == 255, "BC4: R==G==B e alfa 255");
}

static void testAlphaImageIsSkipped() {
  auto rgba = gradientRgba(16, 16);
  for (std::size_t i = 0; i < 16 * 16; ++i) rgba[i * 4 + 3] = 100;   // todo semitransparente
  std::vector<tool::u8> out;
  ni::Result r;
  check(ni::compressRgba(rgba.data(), 16, 16, ni::Settings{}, out, r) == ni::Status::SkippedAlpha, "imagem com alfa e pulada");
  check(out.empty(), "imagem pulada nao gera bytes");
}

static void testSiblingSelection() {
  const fs::path dir = fs::temp_directory_path() / "tool_ntbc_test_sibling";
  std::error_code ec;
  fs::remove_all(dir, ec); fs::create_directories(dir, ec);
  const fs::path img = dir / "a.png";
  fs::copy_file(fs::path(TEST_DATA_DIR) / "tiny.png", img, fs::copy_options::overwrite_existing, ec);
  check(!ec, "prepara a.png de teste");
  check(ni::siblingPath(img.string()) == img.string() + ".ntbc", "nome do irmao: arquivo completo + .ntbc");

  tool::Texture orig; std::string err;
  check(editor::loadImageFile(img.string(), orig, &err), "imagem de teste carrega");
  const std::string sib = ni::siblingPath(img.string());

  // Sem irmao: carrega a imagem original (sem bc1).
  tool::Texture t0;
  check(editor::loadTextureFile(img.string(), t0, &err) && !t0.hasBc1() && !t0.rgba.empty(), "sem .ntbc: usa a imagem");

  // Irmao valido e mais novo: usa o .ntbc (tem bc1).
  const ni::Result res = ni::compressImageFile(img, ni::Settings{});
  check(res.status == ni::Status::Compressed && fs::exists(sib, ec), "compressImageFile grava o .ntbc irmao");
  fs::last_write_time(sib, fs::last_write_time(img) + std::chrono::hours(1), ec);
  tool::Texture t1;
  check(editor::loadTextureFile(img.string(), t1, &err) && t1.hasBc1() && t1.w == orig.w && t1.h == orig.h, "irmao mais novo: usa o .ntbc");
  check(ni::siblingIsNewer(img.string()), "siblingIsNewer: verdadeiro quando o irmao e mais novo");

  // Irmao mais velho que a imagem: ignora e usa a imagem.
  fs::last_write_time(sib, fs::last_write_time(img) - std::chrono::hours(1), ec);
  tool::Texture t2;
  check(editor::loadTextureFile(img.string(), t2, &err) && !t2.hasBc1(), "irmao mais velho: usa a imagem");
  check(!ni::siblingIsNewer(img.string()), "siblingIsNewer: falso quando o irmao e mais velho");

  // Irmao corrompido (mesmo mais novo): cai na imagem original.
  { std::ofstream f(sib, std::ios::binary | std::ios::trunc); f << "NTBC este arquivo esta corrompido"; }
  fs::last_write_time(sib, fs::last_write_time(img) + std::chrono::hours(1), ec);
  tool::Texture t3;
  check(editor::loadTextureFile(img.string(), t3, &err) && !t3.hasBc1() && t3.w == orig.w, "irmao corrompido: cai na imagem original");
  fs::remove_all(dir, ec);
}

static void testBatchJobInBackground() {
  const fs::path dir = fs::temp_directory_path() / "tool_ntbc_test_batch";
  std::error_code ec;
  fs::remove_all(dir, ec); fs::create_directories(dir, ec);
  fs::copy_file(fs::path(TEST_DATA_DIR) / "tiny.png", dir / "ok.png", fs::copy_options::overwrite_existing, ec);
  std::string err;
  check(editor::writeTransparentPng((dir / "alpha.png").string(), 8, 8, &err), "prepara PNG transparente");
  { std::ofstream f(dir / "quebrada.png", std::ios::binary); f << "isto nao e uma imagem"; }

  ni::BatchJob job;
  check(job.start({dir / "ok.png", dir / "alpha.png", dir / "quebrada.png"}, ni::Settings{}), "inicia o trabalho");
  check(!job.start({dir / "ok.png"}, ni::Settings{}), "nao inicia outro enquanto roda");
  ni::BatchSummary sum;
  bool done = false;
  for (int i = 0; i < 500 && !done; ++i) { done = job.poll(sum); if (!done) std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
  check(done, "o trabalho termina e poll entrega o resultado");
  check(sum.total == 3 && sum.compressed == 1 && sum.skippedAlpha == 1 && sum.errors == 1, "resumo: 1 comprimida, 1 pulada por alfa, 1 erro");
  check(sum.bytesBefore > 0 && sum.bytesAfter > 0 && !sum.firstError.empty(), "resumo: tamanhos em disco e primeiro erro");
  check(!job.running() && !job.poll(sum), "depois de entregue, poll nao entrega de novo");
  check(fs::exists(dir / "ok.png.ntbc") && !fs::exists(dir / "alpha.png.ntbc"), "so a textura valida ganhou .ntbc");
  fs::remove_all(dir, ec);
}

int main() {
  testSettingsDefaultsAndJson();
  testKindAndAlpha();
  testCompressBc1RoundTrip();
  testCompressBc4RoundTrip();
  testAlphaImageIsSkipped();
  testSiblingSelection();
  testBatchJobInBackground();
  std::printf("ntbc import: %d checks, %d failed\n", g_run, g_fail);
  return g_fail == 0 ? 0 : 1;
}
