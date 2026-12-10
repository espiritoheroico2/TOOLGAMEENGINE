// ToolEngine Editor - rt.dump (Q-199): grava um par de treino para o denoiser neural do RT (docs/planos/77, sec. 1).
// Aqui ficam so a escrita dos arquivos e o espelho em CPU do bilateral; a captura em si esta em GpuRenderer::rtDumpCapture.
// Formato: arrays float32 little-endian, layout HWC (linha a linha), na resolucao do RT; meta.json descreve tudo.
#pragma once

#include "tool/render/gpu_renderer.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace rt_dump {

inline bool writeF32(const std::filesystem::path& p, const std::vector<float>& v) {
  std::ofstream f(p, std::ios::binary);
  if (!f) return false;
  f.write(reinterpret_cast<const char*>(v.data()), static_cast<std::streamsize>(v.size() * sizeof(float)));
  return static_cast<bool>(f);
}

// Espelho em CPU do bilateral 3x3 de rt_refl_comp.hlsl, so no GI/AO e no pixel do RT (no shader ele roda por pixel cheio).
// shortcut: compara com o shader na resolucao do RT, nao na de tela; com rtScale > 0 o upsampling do composite fica de fora.
inline std::vector<float> bilateral(const tool::GpuRenderer::RtDumpCap& d, const std::vector<float>& in) {
  std::vector<float> out = in;
  const float str = d.denoiseOn ? std::min(1.f, std::max(0.f, d.denoiseStrength)) : 0.f;
  const bool up = d.w < d.fullW;
  if (!(str > 0.01f || up)) return out;
  const float blend = up ? std::max(str, 0.75f) : str;
  const int W = static_cast<int>(d.w), H = static_cast<int>(d.h);
  for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
    const size_t i = static_cast<size_t>(y) * W + x;
    const float d0 = d.depth[i];
    if (d0 <= 0.f) continue;   // ceu: o shader sai antes
    const float* n0 = &d.normal[i * 3];
    const float sigmaD = std::max(0.04f, 0.08f * d0);
    float sum[4] = {0, 0, 0, 0}, wsum = 0.f;
    for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
      const int qx = std::min(std::max(x + dx, 0), W - 1), qy = std::min(std::max(y + dy, 0), H - 1);
      const size_t q = static_cast<size_t>(qy) * W + qx;
      const float dq = d.depth[q];
      if (dq <= 0.f) continue;
      const float* nq = &d.normal[q * 3];
      const float wS = std::exp(-static_cast<float>(dx * dx + dy * dy) * 0.5f);
      const float wD = std::exp(-std::fabs(d0 - dq) / sigmaD);
      const float wN = std::pow(std::max(0.f, n0[0] * nq[0] + n0[1] * nq[1] + n0[2] * nq[2]), 16.f);
      const float w = wS * wD * wN;
      if (w <= 1e-4f) continue;
      const float* c = &in[q * 4];
      if (!(c[0] == c[0] && c[1] == c[1] && c[2] == c[2] && c[3] == c[3])) continue;
      for (int k = 0; k < 4; ++k) sum[k] += c[k] * w;
      wsum += w;
    }
    if (wsum > 1e-4f) for (int k = 0; k < 4; ++k) out[i * 4 + k] = in[i * 4 + k] + (sum[k] / wsum - in[i * 4 + k]) * blend;
  }
  return out;
}

// Grava os arquivos de uma amostra em dir. Devolve "" se deu certo, senao a mensagem de erro.
inline std::string write(const std::filesystem::path& dir, const tool::GpuRenderer::RtDumpCap& d, const std::vector<float>& noisy,
                         const std::vector<float>& ref, unsigned refFrames, const std::string& scene) {
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  const std::vector<float> bil = bilateral(d, noisy);
  struct F { const char* name; const std::vector<float>* v; int ch; const char* what; };
  const F files[] = {
      {"noisy_giao.f32", &noisy, 4, "GI rgb + AO (a) de 1 quadro, sem acumulacao temporal"},
      {"ref_giao.f32", &ref, 4, "mesmo sinal, media de N quadros com sementes diferentes e camera parada"},
      {"bilateral_giao.f32", &bil, 4, "saida do bilateral atual (espelho em CPU do rt_refl_comp.hlsl) sobre noisy_giao"},
      {"depth.f32", &d.depth, 1, "profundidade linear de view (0 = ceu)"},
      {"normal.f32", &d.normal, 3, "normal em view space"},
      {"base.f32", &d.base, 3, "cor lit antes do RT (nao ha albedo no GBuf; serve de proxy)"},
      {"material.f32", &d.mat, 2, "rugosidade, metal (0..1)"},
  };
  std::string files_json;
  for (const F& f : files) {
    if (f.v->size() != static_cast<size_t>(d.w) * d.h * f.ch) return std::string("tamanho inesperado em ") + f.name;
    if (!writeF32(dir / f.name, *f.v)) return std::string("falha ao gravar ") + (dir / f.name).string();
    char b[320];
    std::snprintf(b, sizeof b, "%s{\"file\":\"%s\",\"channels\":%d,\"desc\":\"%s\"}", files_json.empty() ? "" : ",", f.name, f.ch, f.what);
    files_json += b;
  }
  auto esc = [](const std::string& s) { std::string o; for (char c : s) { if (c == '\\' || c == '"') o += '\\'; o += c; } return o; };
  char b[1200];
  std::snprintf(b, sizeof b,
                "{\"width\":%u,\"height\":%u,\"fullWidth\":%u,\"fullHeight\":%u,\"dtype\":\"float32\",\"endian\":\"little\",\"layout\":\"HWC\",\"refFrames\":%u,"
                "\"backend\":\"%s\",\"scene\":\"%s\",\"camera\":{\"eye\":[%.5f,%.5f,%.5f],\"right\":[%.5f,%.5f,%.5f],\"up\":[%.5f,%.5f,%.5f],\"forward\":[%.5f,%.5f,%.5f],\"proj00\":%.5f,\"proj11\":%.5f},"
                "\"denoiseOn\":%s,\"denoiseStrength\":%.3f,\"settings\":",
                d.w, d.h, d.fullW, d.fullH, refFrames, d.lp ? "lightprism" : "dxr", esc(scene).c_str(), d.eye[0], d.eye[1], d.eye[2], d.right[0], d.right[1], d.right[2], d.up[0], d.up[1], d.up[2],
                d.fwd[0], d.fwd[1], d.fwd[2], d.proj[0], d.proj[1], d.denoiseOn ? "true" : "false", d.denoiseStrength);
  std::ofstream m(dir / "meta.json");
  if (!m) return "falha ao gravar meta.json";
  m << b << d.settings << ",\"files\":[" << files_json << "]}\n";
  return {};
}

}  // namespace rt_dump
