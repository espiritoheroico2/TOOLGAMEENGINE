// Bloom no renderizador CPU (o mesmo algoritmo do assets/shaders/hlsl/bloom.hlsl, para a imagem sair igual nos dois caminhos):
//   1) limiar em linear: so o que passa do limiar entra, em meia resolucao (media 2x2)
//   2) blur gaussiano separavel de 9 taps (horizontal e vertical)
//   3) composicao: cor + halo * forca, com a cor de volta em sRGB de 8 bits
// A imagem de entrada e saida e RGBA8 em sRGB (como o SoftRenderer::pixels()). O alfa nao muda.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tool {

// rgba aponta para w*h pixels RGBA8 (alterado no lugar).
inline void applyBloomRgba8(std::uint8_t* rgba, unsigned w, unsigned h, float threshold, float strength) {
  if (!rgba || w == 0 || h == 0) return;
  static float toLinear[256];
  static const bool init = [] { for (int i = 0; i < 256; ++i) { const float c = i / 255.f; toLinear[i] = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); } return true; }();
  (void)init;
  const unsigned hw = std::max(1u, w / 2), hh = std::max(1u, h / 2);
  auto lum = [](float r, float g, float b) { return 0.2126f * r + 0.7152f * g + 0.0722f * b; };
  // 1) limiar em meia resolucao (media 2x2 da imagem de origem)
  // Buffers reaproveitados entre quadros (alocar ~1,5 MB por quadro custava tempo e tirava o frame time do lugar).
  static thread_local std::vector<float> a, b;
  const std::size_t need = static_cast<std::size_t>(hw) * hh * 3;
  a.assign(need, 0.f);
  for (unsigned y = 0; y < hh; ++y)
    for (unsigned x = 0; x < hw; ++x) {
      float sr = 0.f, sg = 0.f, sb = 0.f;
      for (unsigned dy = 0; dy < 2; ++dy)
        for (unsigned dx = 0; dx < 2; ++dx) {
          const unsigned sx = std::min(x * 2 + dx, w - 1), sy = std::min(y * 2 + dy, h - 1);
          const std::size_t p = (static_cast<std::size_t>(sy) * w + sx) * 4;
          const float r = toLinear[rgba[p]], g = toLinear[rgba[p + 1]], bl = toLinear[rgba[p + 2]];
          const float l = lum(r, g, bl);
          const float k = std::max(l - threshold, 0.f) / std::max(l, 1e-4f);
          sr += r * k; sg += g * k; sb += bl * k;
        }
      const std::size_t q = (static_cast<std::size_t>(y) * hw + x) * 3;
      a[q] = sr * 0.25f; a[q + 1] = sg * 0.25f; a[q + 2] = sb * 0.25f;
    }
  // 2) gaussiana 9 taps: horizontal (a -> b) e vertical (b -> a); mesmos pesos do bloom.hlsl
  static const float W[5] = {0.227027f, 0.194595f, 0.121622f, 0.054054f, 0.016216f};
  b.assign(need, 0.f);
  auto blur = [&](const std::vector<float>& src, std::vector<float>& dst, int dx, int dy) {
    for (int y = 0; y < static_cast<int>(hh); ++y)
      for (int x = 0; x < static_cast<int>(hw); ++x) {
        float acc[3] = {0.f, 0.f, 0.f};
        for (int k = -4; k <= 4; ++k) {
          const float wgt = W[std::abs(k)];
          const int sx = std::clamp(x + dx * k, 0, static_cast<int>(hw) - 1), sy = std::clamp(y + dy * k, 0, static_cast<int>(hh) - 1);
          const std::size_t s = (static_cast<std::size_t>(sy) * hw + sx) * 3;
          acc[0] += src[s] * wgt; acc[1] += src[s + 1] * wgt; acc[2] += src[s + 2] * wgt;
        }
        const std::size_t d = (static_cast<std::size_t>(y) * hw + x) * 3;
        dst[d] = acc[0]; dst[d + 1] = acc[1]; dst[d + 2] = acc[2];
      }
  };
  blur(a, b, 1, 0);
  blur(b, a, 0, 1);
  // 3) composicao em resolucao cheia: cor linear + halo (vizinho mais proximo) * forca, de volta para sRGB
  auto toSrgb = [](float v) {
    v = std::clamp(v, 0.f, 1.f);
    return v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.f / 2.4f) - 0.055f;
  };
  for (unsigned y = 0; y < h; ++y)
    for (unsigned x = 0; x < w; ++x) {
      const unsigned hx = std::min(x / 2, hw - 1), hy = std::min(y / 2, hh - 1);
      const std::size_t q = (static_cast<std::size_t>(hy) * hw + hx) * 3;
      const std::size_t p = (static_cast<std::size_t>(y) * w + x) * 4;
      for (int c = 0; c < 3; ++c) {
        const float v = toLinear[rgba[p + c]] + a[q + c] * strength;
        rgba[p + c] = static_cast<std::uint8_t>(std::lround(toSrgb(v) * 255.f));
      }
    }
}

// Espelha runBloom (gpu_renderer.hpp) + bloom.hlsl: `glow` e o brilho linear por pixel (w x h x RGB, ver
// SoftRenderer::glowLinear), sem limiar (Threshold = 0). Downsample com peso Karis (BloomThreshold, joelho 0.25),
// blur 13 taps em passo 1 e depois de novo em passo 2 (H+V cada), composicao com rolloff h / (1 + h * 0.25) somada
// em linear e volta para sRGB. Buffers reaproveitados.
inline void applyGlowRgba8(std::uint8_t* rgba, unsigned w, unsigned h, const float* glow, float strength) {
  if (!rgba || !glow || w == 0 || h == 0 || strength <= 0.f) return;
  static float toLinear[256];
  static const bool init = [] { for (int i = 0; i < 256; ++i) { const float c = i / 255.f; toLinear[i] = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); } return true; }();
  (void)init;
  const unsigned hw = std::max(1u, w / 2), hh = std::max(1u, h / 2);
  static thread_local std::vector<float> a, b;
  const std::size_t need = static_cast<std::size_t>(hw) * hh * 3;
  a.assign(need, 0.f);
  // 1) meia resolucao: media ponderada 2x2 do brilho (BloomThreshold com Threshold = 0)
  auto lum = [](float r, float g, float bl) { return 0.2126f * r + 0.7152f * g + 0.0722f * bl; };
  const float knee = 0.25f;
  for (unsigned y = 0; y < hh; ++y)
    for (unsigned x = 0; x < hw; ++x) {
      float sum[3] = {0.f, 0.f, 0.f}, wSum = 0.f;
      for (unsigned dy = 0; dy < 2; ++dy)
        for (unsigned dx = 0; dx < 2; ++dx) {
          const unsigned sx = std::min(x * 2 + dx, w - 1), sy = std::min(y * 2 + dy, h - 1);
          const std::size_t p = (static_cast<std::size_t>(sy) * w + sx) * 3;
          const float l = lum(glow[p], glow[p + 1], glow[p + 2]);
          float rq = std::clamp(l + knee, 0.f, 2.f * knee);
          rq = rq * rq / (4.f * knee);
          const float contrib = std::max(rq, l) / std::max(l, 1e-4f);
          float bc[3] = {glow[p] * contrib, glow[p + 1] * contrib, glow[p + 2] * contrib};
          // compressao de picos extremos e Karis average (1 / (1 + maxRGB)), como no hlsl
          const float roll = 1.f / (1.f + lum(bc[0], bc[1], bc[2]) * 0.12f);
          bc[0] *= roll; bc[1] *= roll; bc[2] *= roll;
          const float wk = 1.f / (1.f + std::max(bc[0], std::max(bc[1], bc[2])));
          sum[0] += bc[0] * wk; sum[1] += bc[1] * wk; sum[2] += bc[2] * wk;
          wSum += wk;
        }
      const float inv = 1.f / std::max(wSum, 1e-4f);
      const std::size_t q = (static_cast<std::size_t>(y) * hw + x) * 3;
      a[q] = sum[0] * inv; a[q + 1] = sum[1] * inv; a[q + 2] = sum[2] * inv;
    }
  // 2) gaussiana 13 taps (horizontal e vertical), mesmos pesos do bloom.hlsl (sigma ~ 2.6).
  // Passo 1 e depois passo 2 (offsets d*k*step), como as duas passadas de runBloom.
  static const float W[7] = {0.155341f, 0.144247f, 0.115727f, 0.080115f, 0.047855f, 0.024667f, 0.009718f};
  b.assign(need, 0.f);
  auto blur = [&](const std::vector<float>& src, std::vector<float>& dst, int dx, int dy, int step) {
    for (int y = 0; y < static_cast<int>(hh); ++y)
      for (int x = 0; x < static_cast<int>(hw); ++x) {
        float acc[3] = {0.f, 0.f, 0.f};
        for (int k = -6; k <= 6; ++k) {
          const float wgt = W[std::abs(k)];
          const int sx = std::clamp(x + dx * k * step, 0, static_cast<int>(hw) - 1), sy = std::clamp(y + dy * k * step, 0, static_cast<int>(hh) - 1);
          const std::size_t s = (static_cast<std::size_t>(sy) * hw + sx) * 3;
          acc[0] += src[s] * wgt; acc[1] += src[s + 1] * wgt; acc[2] += src[s + 2] * wgt;
        }
        const std::size_t d = (static_cast<std::size_t>(y) * hw + x) * 3;
        dst[d] = acc[0]; dst[d + 1] = acc[1]; dst[d + 2] = acc[2];
      }
  };
  blur(a, b, 1, 0, 1);
  blur(b, a, 0, 1, 1);
  blur(a, b, 1, 0, 2);
  blur(b, a, 0, 1, 2);
  // 3) composicao em resolucao cheia: linear + halo * forca (com rolloff, como o hlsl), de volta para sRGB
  auto toSrgb = [](float v) {
    v = std::clamp(v, 0.f, 1.f);
    return v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.f / 2.4f) - 0.055f;
  };
  for (unsigned y = 0; y < h; ++y)
    for (unsigned x = 0; x < w; ++x) {
      const unsigned hx = std::min(x / 2, hw - 1), hy = std::min(y / 2, hh - 1);
      const std::size_t q = (static_cast<std::size_t>(hy) * hw + hx) * 3;
      const std::size_t p = (static_cast<std::size_t>(y) * w + x) * 4;
      for (int c = 0; c < 3; ++c) {
        float hl = a[q + c] * strength;
        hl = hl / (1.f + hl * 0.25f);
        const float v = toLinear[rgba[p + c]] + hl;
        rgba[p + c] = static_cast<std::uint8_t>(std::lround(toSrgb(v) * 255.f));
      }
    }
}

} // namespace tool
