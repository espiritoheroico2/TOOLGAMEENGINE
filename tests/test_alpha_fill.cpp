// Cor dos pontos invisiveis (alpha_fill.hpp) e leitura presa ao recorte no desenho por CPU (soft_sampling.hpp).
#include "test.hpp"
#include "tool/render/alpha_fill.hpp"
#include "tool/render/entity_manager.hpp"
#include "tool/render/mipmap.hpp"
#include "tool/render/soft_renderer.hpp"

using namespace tool;

namespace {
// 8x8 com um quadrado vermelho 2x2 no meio; o resto e invisivel, na cor pedida.
std::vector<u8> redDot(u8 hidden) {
  std::vector<u8> px(8u * 8u * 4u, hidden);
  for (u32 i = 0; i < 64; ++i) px[i * 4 + 3] = 0;
  for (u32 y = 3; y < 5; ++y) for (u32 x = 3; x < 5; ++x) { u8* p = &px[(y * 8 + x) * 4]; p[0] = 200; p[1] = p[2] = 0; p[3] = 255; }
  return px;
}
}

TEST(sprite_hidden_white_does_not_reach_the_edge) {
  auto px = redDot(255);
  CHECK(render::generateMips(px.data(), 8, 8, render::MipMode::Color)[0].rgba[(1 * 4 + 1) * 4 + 1] > 100);   // sem a correcao, o mip clareia
  CHECK(render::fillHiddenColor(px, 8, 8));
  bool red = true, alphaKept = true;
  for (u32 i = 0; i < 64; ++i) {
    const u32 x = i % 8, y = i / 8;
    red = red && px[i * 4] == 200 && px[i * 4 + 1] == 0 && px[i * 4 + 2] == 0;
    alphaKept = alphaKept && px[i * 4 + 3] == ((x == 3 || x == 4) && (y == 3 || y == 4) ? 255 : 0);
  }
  CHECK(red); CHECK(alphaKept);
}

TEST(alpha_fill_keeps_hidden_detail) {
  auto px = redDot(255);
  px[0] = 10;   // uma cor diferente: pode ser desenho guardado por baixo do alfa
  const auto before = px;
  CHECK(!render::fillHiddenColor(px, 8, 8) && px == before);
  std::vector<u8> solid(16, 255);
  CHECK(!render::fillHiddenColor(solid, 2, 2));
  std::vector<u8> empty(16, 0);
  CHECK(!render::fillHiddenColor(empty, 2, 2));
  CHECK(!render::fillHiddenColor(empty, 3, 3));   // tamanho que nao bate com os dados
}

TEST(soft_sampling_stays_inside_the_frame) {
  Texture t; t.w = 4; t.h = 1; t.id = 1; t.rgba = {255, 0, 0, 255, 255, 0, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255};
  Material m; m.albedoMap = &t; m.uvTiling[0] = 0.5f;   // celula vermelha
  u8 out[4];
  render::sampleAlbedo(m, 1.f, 0.f, out);
  CHECK(out[1] == 255);   // solto, a borda le a celula verde
  m.clampToRect = true;
  for (const f32 u : {0.f, 0.5f, 1.f}) { render::sampleAlbedo(m, u, 0.f, out); CHECK(out[0] == 255 && out[1] == 0); }
  m.uvTiling[0] = -0.5f; m.uvOffset[0] = 0.5f;   // espelhado
  for (const f32 u : {0.f, 1.f}) { render::sampleAlbedo(m, u, 0.f, out); CHECK(out[0] == 255 && out[1] == 0); }
}

TEST(clamp_to_rect_bit_leaves_the_others_alone) {
  const f32 on = render::packShadowAndSss(true, 63, true), off = render::packShadowAndSss(false, 63);
  CHECK(render::unpackClampToRect(on) && render::unpackReceiveShadow(on) && render::unpackSssProfile(on) == 63);
  CHECK(!render::unpackClampToRect(off));
}
