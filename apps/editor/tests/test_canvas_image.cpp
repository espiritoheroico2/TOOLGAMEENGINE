// Teste do carregador de imagens do Canvas (image_io): PNG e JPEG pequenos, arquivo ausente e arquivo que nao e imagem.
#include "image_io.hpp"

#include <cstdio>
#include <string>
#include <filesystem>

static int g_fail = 0;

// Confere uma condicao e conta a falha.
static void check(bool ok, const char* what) {
  if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; }
}

int main() {
  const std::string dir = TEST_DATA_DIR;
  tool::Texture t;
  std::string err;
  check(editor::loadImageFile(dir + "/tiny.png", t, &err) && t.w == 4 && t.h == 2, "PNG 4x2 carrega com o tamanho certo");
  check(t.valid() && t.rgba[3] == 255, "PNG: pixels RGBA validos");

  tool::Texture j;
  err.clear();
  const bool okJpg = editor::loadImageFile(dir + "/tiny.jpg", j, &err);
  if (!okJpg) std::printf("jpeg: %s\n", err.c_str());
  check(okJpg && j.w == 16 && j.h == 8, "JPEG 16x8 carrega com o tamanho certo");

  // PNG transparente gerado: 3 x 17 (passa do limite de um bloco de 65535 bytes? nao: 3*4+1=13 por linha, 17 linhas = 221 bytes).
  // Depois, um tamanho grande (300 x 300) que usa varios blocos armazenados. Os dois lidos de volta: tamanho certo e alfa 0.
  {
    std::string werr;
    const std::string small = "transparent_small_test.png", big = "transparent_big_test.png";
    check(editor::writeTransparentPng(small, 3, 17, &werr), "PNG transparente 3x17 e gravado");
    tool::Texture ts;
    check(editor::loadImageFile(small, ts, &werr) && ts.w == 3 && ts.h == 17 && ts.rgba.size() == 3u * 17u * 4u, "PNG transparente 3x17 volta com o tamanho certo");
    bool allClear = ts.valid();
    for (std::size_t i = 3; allClear && i < ts.rgba.size(); i += 4) allClear = ts.rgba[i] == 0;
    check(allClear, "PNG transparente: todos os pixels com alfa 0");
    check(editor::writeTransparentPng(big, 300, 300, &werr), "PNG transparente 300x300 (varios blocos) e gravado");
    tool::Texture tb;
    check(editor::loadImageFile(big, tb, &werr) && tb.w == 300 && tb.h == 300, "PNG 300x300 volta com o tamanho certo");
    check(!editor::writeTransparentPng(small, 0, 4, &werr), "tamanho zero e recusado");
    std::error_code ec;
    std::filesystem::remove(small, ec);
    std::filesystem::remove(big, ec);
  }

  tool::Texture m;
  err.clear();
  check(!editor::loadImageFile(dir + "/nao_existe.png", m, &err), "arquivo ausente: falha sem travar");
  check(!err.empty(), "arquivo ausente: devolve o motivo");
  check(!editor::loadImageFile(dir + "/nao_existe.png", m, nullptr), "arquivo ausente: aceita err nulo");

  tool::Texture bad;
  err.clear();
  check(!editor::loadImageFile(dir + "/../test_canvas_image.cpp", bad, &err), "arquivo de texto nao e imagem");

  std::printf(g_fail ? "%d falha(s)\n" : "ok\n", g_fail);
  return g_fail ? 1 : 0;
}
