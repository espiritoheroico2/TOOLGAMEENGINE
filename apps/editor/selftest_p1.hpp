// ToolEngine Editor - autoteste do pacote P1 (plano 56): efeitos de camera no PostFx.
// Cobre: padroes deixam a imagem igual; cada efeito muda a imagem; hash do granulado (CPU) e caminho de GPU concordam; faixas seguras.
// A funcao e chamada de runSelfTest (selftest.hpp). A parte de GPU percorre Vulkan, D3D12 e OpenGL (como o teste de transicao de APIs).
#pragma once
#include "editor_state.hpp"
#include "tool/render/postfx.hpp"

#include <cmath>
#include <cstdio>
#include <chrono>
#include <cstring>
#include <thread>
#include <vector>

namespace editor {

namespace p1test {

// Imagem sintetica colorida w x h (RGBA8): cada canal varia de um jeito, alfa 255.
inline std::vector<tool::u8> makeImage(int w, int h) {
  std::vector<tool::u8> img(static_cast<size_t>(w) * static_cast<size_t>(h) * 4);                       // buffer RGBA
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      tool::u8* p = &img[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4];   // pixel (x, y)
      p[0] = static_cast<tool::u8>((x * 255) / (w - 1));                                                 // vermelho cresce com x
      p[1] = static_cast<tool::u8>((y * 255) / (h - 1));                                                 // verde cresce com y
      p[2] = static_cast<tool::u8>(255 - ((x + y) * 255) / (w + h - 2));                                 // azul cai com x + y
      p[3] = 255;                                                                                        // alfa opaco
    }
  return img;                                                                                            // devolve a imagem
}

// Imagem cinza uniforme (v, v, v).
inline std::vector<tool::u8> makeFlat(int w, int h, int v) {
  std::vector<tool::u8> img(static_cast<size_t>(w) * static_cast<size_t>(h) * 4, static_cast<tool::u8>(v));   // tudo = v
  for (size_t i = 3; i < img.size(); i += 4) img[i] = 255;                                                   // alfa opaco
  return img;                                                                                                // devolve a imagem
}

// Diferenca maxima por canal RGB (ignora o alfa) entre duas imagens do mesmo tamanho.
inline int maxDiff(const std::vector<tool::u8>& a, const std::vector<tool::u8>& b) {
  int m = 0;                                                                                             // maior diferenca vista
  if (a.size() != b.size()) return 255;                                                                  // tamanhos diferentes: falha
  for (size_t i = 0; i < a.size(); ++i) { if ((i & 3) == 3) continue; m = std::max(m, std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i]))); }   // pula o alfa
  return m;                                                                                              // devolve o maior
}

// Aplica o efeito na CPU sobre uma copia e devolve o resultado.
inline std::vector<tool::u8> run(std::vector<tool::u8> img, int w, int h, const tool::PostFx& fx) {
  tool::applyPostFx(img.data(), w, h, fx);                                                               // roda o pos-processamento da CPU
  return img;                                                                                            // devolve a copia modificada
}

// Ponteiro para o pixel (x, y).
inline const tool::u8* px(const std::vector<tool::u8>& img, int w, int x, int y) { return &img[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4]; }

// PostFx ligado, sem nenhum efeito (so "enabled"): ponto de partida dos testes.
inline tool::PostFx base() { tool::PostFx fx; fx.enabled = true; return fx; }

} // namespace p1test

// Checks do P1. Sem GPU: efeitos na CPU. Com GPU (TOOL_EDITOR_GPU): CPU x GPU nas APIs disponiveis.
template <class Check>
inline void runP1Checks(Editor& ed, Check&& check) {
  using namespace p1test;
  const int W = 64, H = 48;                                    // tamanho da imagem sintetica
  const std::vector<tool::u8> src = makeImage(W, H);           // imagem colorida
  const std::vector<tool::u8> flat = makeFlat(W, H, 128);      // imagem cinza uniforme

  // ---- Padroes: tudo desligado deixa a imagem igual
  {
    tool::PostFx fx = base();                                  // so enabled
    check(!fx.active() && !fx.newFxActive() && !tool::PostFx{}.newFxActive(), "P1 defaults: new effects are all off, PostFx stays inactive");
    check(maxDiff(run(src, W, H, fx), src) == 0, "P1 defaults: applyPostFx with every effect off leaves the image untouched");
    tool::PostFx e = base(); e.exposure = 1.f;                 // so a exposicao antiga
    const auto o = run(src, W, H, e);                          // resultado com exposicao +1
    bool legacyOk = true;                                      // confere a conta antiga: byte*2 limitado, por canal
    for (size_t i = 0; i < o.size(); ++i) { if ((i & 3) == 3) continue; const int ex = std::min(255, static_cast<int>(std::lround(std::min(1.f, static_cast<float>(src[i]) / 255.f * 2.f) * 255.f))); if (std::abs(ex - o[i]) > 1) legacyOk = false; }
    check(legacyOk, "P1 defaults: the original exposure path still gives the same pixels (new fields do not interfere)");
    tool::PostFx e2 = e; e2.chromatic = 0.f; e2.grain = 0.f; e2.filterStrength = 0.f; e2.bw = 0.f; e2.crossStyle = 0; e2.crossAlpha = 1.f;   // novos campos em "desligado" explicito
    check(maxDiff(run(src, W, H, e2), o) == 0, "P1 defaults: explicitly-off new fields give exactly the same image as the defaults");
  }

  // ---- Aberracao cromatica
  {
    tool::PostFx fx = base(); fx.chromatic = 1.f; fx.chromaticOffset = 8.f;
    check(fx.active(), "P1 chromatic: turning it on makes PostFx active");
    const auto o = run(src, W, H, fx);
    check(maxDiff(o, src) > 0, "P1 chromatic: the image changes when it is on");
    const tool::u8* c0 = px(src, W, W / 2, H / 2); const tool::u8* c1 = px(o, W, W / 2, H / 2);
    check(c0[0] == c1[0] && c0[1] == c1[1] && c0[2] == c1[2], "P1 chromatic: the centre pixel is unchanged");
    const tool::u8* e0 = px(src, W, W - 8, H / 2); const tool::u8* e1 = px(o, W, W - 8, H / 2);
    check(e0[0] != e1[0] && e0[2] != e1[2] && e0[1] == e1[1], "P1 chromatic: near the edge red and blue move, green stays");
    tool::PostFx z = fx; z.chromaticOffset = 0.f;
    check(!z.active() && maxDiff(run(src, W, H, z), src) == 0, "P1 chromatic: zero offset turns it off");
  }

  // ---- Granulado
  {
    tool::PostFx fx = base(); fx.grain = 0.5f; fx.grainSize = 1; fx.grainSeed = 7;
    const auto o = run(flat, W, H, fx);
    check(maxDiff(o, flat) > 0, "P1 grain: the image changes when it is on");
    double sum = 0, var = 0; const size_t n = static_cast<size_t>(W) * H;
    for (size_t i = 0; i < n; ++i) sum += o[i * 4];
    const double mean = sum / static_cast<double>(n);
    for (size_t i = 0; i < n; ++i) var += (o[i * 4] - mean) * (o[i * 4] - mean);
    var /= static_cast<double>(n);
    check(std::abs(mean - 128.0) / 128.0 < 0.02 && var > 1.0, "P1 grain: the mean stays within 2% while the variance rises");
    check(maxDiff(run(flat, W, H, fx), o) == 0, "P1 grain: same seed gives the exact same image (deterministic)");
    tool::PostFx f2 = fx; f2.grainSeed = 8;
    check(maxDiff(run(flat, W, H, f2), o) > 0, "P1 grain: a different seed gives a different pattern (animation)");
    bool mono = true;                                          // o ruido e igual nos tres canais (monocromatico)
    for (size_t i = 0; i < n; ++i) if (o[i * 4] != o[i * 4 + 1] || o[i * 4] != o[i * 4 + 2]) mono = false;
    check(mono, "P1 grain: the noise is monochrome (same on R, G and B)");
    tool::PostFx f4 = fx; f4.grainSize = 4;
    const auto o4 = run(flat, W, H, f4);
    check(px(o4, W, 0, 0)[0] == px(o4, W, 3, 3)[0] && px(o4, W, 0, 0)[0] == px(o4, W, 3, 0)[0], "P1 grain: grain size 4 shares one value per 4x4 cell");
    bool varies = false;                                       // celulas vizinhas diferem em algum lugar
    for (int x = 0; x + 4 < W; x += 4) if (px(o4, W, x, 0)[0] != px(o4, W, x + 4, 0)[0]) varies = true;
    check(varies, "P1 grain: different 4x4 cells get different values");
    // hash puro: faixa [-0.5, 0.5), media ~0 e sempre o mesmo valor para a mesma entrada
    double hs = 0; bool inRange = true;
    for (unsigned i = 0; i < 20000; ++i) { const float v = tool::postFxGrainNoise(i % 200u, i / 200u, 42u); hs += v; if (!(v >= -0.5f && v < 0.5f)) inRange = false; }
    check(inRange && std::abs(hs / 20000.0) < 0.01 && tool::postFxGrainNoise(5u, 9u, 42u) == tool::postFxGrainNoise(5u, 9u, 42u), "P1 grain: the integer hash is in [-0.5, 0.5), centred and deterministic");
  }

  // ---- Filtro de cor
  {
    tool::PostFx fx = base(); fx.filterColor[0] = 1.f; fx.filterColor[1] = 0.f; fx.filterColor[2] = 0.f; fx.filterStrength = 1.f;
    const auto o = run(flat, W, H, fx);
    check(maxDiff(o, flat) > 0 && px(o, W, 5, 5)[0] == 128 && px(o, W, 5, 5)[1] == 0 && px(o, W, 5, 5)[2] == 0, "P1 colour filter: a red filter at full strength keeps only the red channel");
    tool::PostFx half = fx; half.filterStrength = 0.5f;
    const int g = px(run(flat, W, H, half), W, 5, 5)[1];
    check(g > 55 && g < 73, "P1 colour filter: half strength lands halfway");
    tool::PostFx off = fx; off.filterStrength = 0.f;
    check(maxDiff(run(src, W, H, off), src) == 0, "P1 colour filter: strength 0 leaves the image untouched");
  }

  // ---- Preto e branco
  {
    tool::PostFx fx = base(); fx.bw = 1.f;
    const auto o = run(src, W, H, fx);
    bool gray = true;
    for (size_t i = 0; i < o.size(); i += 4) if (std::abs(o[i] - o[i + 1]) > 1 || std::abs(o[i + 1] - o[i + 2]) > 1) gray = false;
    check(gray && maxDiff(o, src) > 0, "P1 black and white: at 1.0 every pixel has R == G == B (tolerance 1)");
    tool::PostFx half = fx; half.bw = 0.5f;
    const auto oh = run(src, W, H, half);
    check(maxDiff(oh, src) > 0 && maxDiff(oh, o) > 0, "P1 black and white: 0.5 sits between colour and grey");
  }

  // ---- Mira
  {
    tool::PostFx fx = base(); fx.crossStyle = 1; fx.crossSize = 8.f; fx.crossThickness = 2.f; fx.crossGap = 3.f;
    fx.crossColor[0] = 1.f; fx.crossColor[1] = 0.f; fx.crossColor[2] = 0.f; fx.crossAlpha = 1.f;
    const auto o = run(flat, W, H, fx);
    const int cx = W / 2, cy = H / 2;
    check(px(o, W, cx + 4, cy)[0] == 255 && px(o, W, cx + 4, cy)[1] == 0 && px(o, W, cx, cy + 4)[1] == 0, "P1 crosshair: cross arms are painted in the crosshair colour");
    check(px(o, W, cx, cy)[1] == 128, "P1 crosshair: the gap leaves the centre untouched");
    check(px(o, W, cx + 3 + 8 + 2, cy)[1] == 128 && px(o, W, cx + 4, cy + 4)[1] == 128, "P1 crosshair: pixels past the arm length and off the arms are untouched");
    tool::PostFx dot = fx; dot.crossStyle = 2;
    const auto od = run(flat, W, H, dot);
    check(px(od, W, cx, cy)[1] == 0 && px(od, W, cx + 4, cy)[1] == 128, "P1 crosshair: dot style paints only the centre");
    tool::PostFx ring = fx; ring.crossStyle = 3;
    const auto orr = run(flat, W, H, ring);
    check(px(orr, W, cx + 8, cy)[1] == 0 && px(orr, W, cx, cy)[1] == 128 && px(orr, W, cx + 4, cy)[1] == 128, "P1 crosshair: circle style paints a ring of the given radius");
    tool::PostFx both = fx; both.crossStyle = 4;
    const auto ob = run(flat, W, H, both);
    check(px(ob, W, cx, cy)[1] == 0 && px(ob, W, cx + 4, cy)[1] == 0, "P1 crosshair: cross + dot paints both");
    tool::PostFx half = fx; half.crossAlpha = 0.5f;
    const int hv = px(run(flat, W, H, half), W, cx + 4, cy)[1];
    check(hv > 56 && hv < 72, "P1 crosshair: alpha 0.5 blends with the image");
    tool::PostFx thick = fx; thick.crossThickness = 6.f;
    check(px(run(flat, W, H, thick), W, cx + 4, cy + 2)[1] == 0 && px(o, W, cx + 4, cy + 2)[1] == 128, "P1 crosshair: thickness widens the arms");
    tool::PostFx gap = fx; gap.crossGap = 0.f;
    check(px(run(flat, W, H, gap), W, cx, cy)[1] == 0, "P1 crosshair: gap 0 paints the centre");
    tool::PostFx offs = fx; offs.crossStyle = 0;
    tool::PostFx zero = fx; zero.crossAlpha = 0.f;
    check(maxDiff(run(src, W, H, offs), src) == 0 && maxDiff(run(src, W, H, zero), src) == 0 && !offs.active() && !zero.active(), "P1 crosshair: style 0 or alpha 0 means no crosshair");
  }

  // ---- Faixas seguras (clamp) e combinePostFx
  {
    tool::PostFx wild = base();
    wild.chromatic = -3.f; wild.chromaticOffset = 1e9f; wild.grain = 99.f; wild.grainSize = 1000; wild.grainSeed = -5;
    wild.filterStrength = NAN; wild.bw = 7.f; wild.crossStyle = 99; wild.crossSize = 1e9f; wild.crossThickness = -4.f; wild.crossGap = 1e12f; wild.crossAlpha = 9.f;
    wild.crossColor[0] = 5.f; wild.crossColor[1] = -5.f; wild.filterColor[2] = INFINITY;
    const tool::PostFx c = wild.clamped();
    check(c.chromatic == 0.f && c.chromaticOffset == 32.f && c.grain == 1.f && c.grainSize == 8 && c.grainSeed == 0 && c.filterStrength == 0.f && c.bw == 1.f, "P1 clamp: chromatic, grain, filter and black-and-white are limited to safe ranges (NaN turns off)");
    check(c.crossStyle == 4 && c.crossSize == 256.f && c.crossThickness == 1.f && c.crossGap == 256.f && c.crossAlpha == 1.f && c.crossColor[0] == 1.f && c.crossColor[1] == 0.f && c.filterColor[2] == 1.f, "P1 clamp: crosshair fields and colours are limited to safe ranges");
    check(maxDiff(run(src, W, H, wild), run(src, W, H, c)) == 0, "P1 clamp: applyPostFx on absurd values equals applyPostFx on the clamped values (no crash)");
    tool::PostFx ok = base(); ok.grain = 0.4f; ok.bw = 0.3f; ok.crossStyle = 3;
    const tool::PostFx kept = ok.clamped();
    check(kept.grain == 0.4f && kept.bw == 0.3f && kept.crossStyle == 3 && kept.crossSize == 8.f && kept.chromaticOffset == 4.f, "P1 clamp: in-range values are kept exactly");
    tool::PostFx g = base(); g.chromatic = 0.2f; g.grain = 0.3f; g.crossStyle = 1; g.bw = 0.1f; g.filterStrength = 0.5f;
    tool::PostFx l = base(); l.chromatic = 0.6f; l.grain = 0.1f; l.bw = 0.9f; l.crossStyle = 2; l.crossSize = 20.f; l.filterStrength = 0.8f; l.filterColor[0] = 0.f;
    const tool::PostFx r = tool::combinePostFx(g, l);
    check(r.chromatic == 0.6f && r.grain == 0.3f && r.bw == 0.9f, "P1 combine: chromatic, grain and black-and-white take the maximum");
    check(r.crossStyle == 2 && r.crossSize == 20.f && r.filterStrength == 0.8f && r.filterColor[0] == 0.f, "P1 combine: the local crosshair and colour filter win when on");
    tool::PostFx l2 = base();
    const tool::PostFx r2 = tool::combinePostFx(g, l2);
    check(r2.crossStyle == 1 && r2.filterStrength == 0.5f, "P1 combine: the global crosshair and filter stay when the local ones are off");
  }

#ifdef TOOL_EDITOR_GPU
  // ---- CPU x GPU (cada API disponivel): mesma cena, pos na GPU contra applyPostFx na CPU sobre a imagem sem pos
  {
    const int savedApi = ed.apiActive;
    const char* vd = SDL_GetCurrentVideoDriver();
    const bool hasNativeWin = vd && std::strcmp(vd, "dummy") != 0;
    const std::vector<int> apis = hasNativeWin ? std::vector<int>{1, 3, 2} : std::vector<int>{1, 3};   // OpenGL precisa de janela real
    const char* names[] = {"CPU", "Vulkan", "OpenGL", "D3D12"};
    tool::Entity cubeE = ed.makeMesh("P1PostCube", 0, 0.f, 0.5f, 0.f);
    tool::Camera cam; cam.eye = {3.f, 2.5f, 4.5f}; cam.target = {0.f, 0.5f, 0.f};
    auto grab = [&](const tool::PostFx* fx, int& ow, int& oh) {   // renderiza e copia a imagem (o ponteiro e reaproveitado no proximo quadro)
      const tool::u8* r = nullptr;                                // a leitura da GPU chega com atraso de quadros: repete ate estabilizar
      for (int f = 0; f < 10; ++f) { r = ed.renderView(cam, 160, 90, Zone::GameRender, fx); std::this_thread::sleep_for(std::chrono::milliseconds(8)); }   // 10 quadros com pausa: a leitura assincrona precisa de tempo
      ow = ed.viewOutW; oh = ed.viewOutH;
      return r ? std::vector<tool::u8>(r, r + static_cast<size_t>(ow) * static_cast<size_t>(oh) * 4) : std::vector<tool::u8>();
    };
    if (!hasNativeWin) check(true, "P1 gpu (OpenGL): skipped, no native window in this session (the video driver is 'dummy'); same limit as the API transition test");   // avisa o que nao foi testado
    for (int api : apis) {
      ed.applyApi(api);
      char msg[200];
      if (ed.apiActive != api || !ed.gpu.postFxReady()) { std::snprintf(msg, sizeof msg, "P1 gpu (%s): API not available here, GPU post could not be tested", names[api]); check(true, msg); continue; }
      int w = 0, h = 0, w2 = 0, h2 = 0;
      for (int warm = 0; warm < 2; ++warm) (void)grab(nullptr, w, h);          // aquece (pipelines, sondas) antes de comparar
      const std::vector<tool::u8> baseImg = grab(nullptr, w, h);              // cena sem pos-processamento
      const std::vector<tool::u8> baseImg2 = grab(nullptr, w2, h2);
      std::snprintf(msg, sizeof msg, "P1 gpu (%s): the scene renders the same twice (needed to compare CPU and GPU)", names[api]);
      check(!baseImg.empty() && w == w2 && h == h2 && maxDiff(baseImg, baseImg2) <= 1, msg);
      struct Case { const char* name; tool::PostFx fx; int tol; };
      std::vector<Case> cases;
      { tool::PostFx f = base(); f.grain = 0.6f; f.grainSize = 2; f.grainSeed = 1234; cases.push_back({"grain hash", f, 3}); }
      { tool::PostFx f = base(); f.chromatic = 1.f; f.chromaticOffset = 6.f; cases.push_back({"chromatic", f, 3}); }
      { tool::PostFx f = base(); f.filterColor[0] = 1.f; f.filterColor[1] = 0.6f; f.filterColor[2] = 0.3f; f.filterStrength = 0.7f; cases.push_back({"colour filter", f, 3}); }
      { tool::PostFx f = base(); f.grade.temperature = 0.6f; f.grade.greenMagenta = -0.4f; f.grade.lift[2] = 0.1f; f.grade.gamma[1] = 1.4f; f.grade.gain[0] = 1.2f; cases.push_back({"colour grading", f, 3}); } { tool::PostFx f = base(); f.bw = 0.8f; cases.push_back({"black and white", f, 3}); }
      { tool::PostFx f = base(); f.crossStyle = 4; f.crossSize = 12.f; f.crossThickness = 3.f; f.crossGap = 4.f; f.crossColor[0] = 0.f; f.crossColor[1] = 1.f; f.crossColor[2] = 0.f; f.crossAlpha = 0.8f; cases.push_back({"crosshair", f, 3}); }
      { tool::PostFx f = base(); f.exposure = 0.5f; f.vignette = 0.5f; f.sharpen = 0.5f; f.chromatic = 0.7f; f.chromaticOffset = 5.f; f.grain = 0.4f; f.grainSize = 3; f.grainSeed = 99;
        f.filterColor[0] = 0.9f; f.filterColor[1] = 0.8f; f.filterColor[2] = 1.f; f.filterStrength = 0.5f; f.bw = 0.3f; f.crossStyle = 3; f.crossSize = 10.f; f.crossAlpha = 1.f; cases.push_back({"all effects together", f, 6}); }   // sharpen + aberracao + vinheta somam arredondamentos de byte
      for (const Case& cs : cases) {
        int gw = 0, gh = 0;
        const std::vector<tool::u8> gpuImg = grab(&cs.fx, gw, gh);            // pos na GPU
        const bool onGpu = ed.gpu.postFxApplied();                            // confirma que o passe de GPU rodou (e nao a CPU)
        const std::vector<tool::u8> cpuImg = run(baseImg, w, h, cs.fx);       // pos na CPU sobre a mesma imagem sem efeito
        const int d = (gw == w && gh == h) ? maxDiff(gpuImg, cpuImg) : 255;
        const int vsBase = maxDiff(gpuImg, baseImg);                          // a GPU mudou mesmo a imagem?
        std::printf("    [P1 %s] %-22s max diff GPU vs CPU = %d/255 (changed vs no-effect: %d, gpu post applied: %d)\n", names[api], cs.name, d, vsBase, onGpu ? 1 : 0);
        std::snprintf(msg, sizeof msg, "P1 gpu (%s): %s runs on the GPU path and changes the image", names[api], cs.name);
        check(onGpu && vsBase > 0, msg);
        std::snprintf(msg, sizeof msg, "P1 gpu (%s): %s - CPU applyPostFx and GPU agree (max diff <= %d/255)", names[api], cs.name, cs.tol);
        check(d <= cs.tol, msg);
      }
      { // padroes: efeitos novos desligados dao exatamente a mesma imagem de GPU
        tool::PostFx a = base(); a.exposure = 1.f;
        tool::PostFx b = a; b.chromatic = 0.f; b.grain = 0.f; b.filterStrength = 0.f; b.bw = 0.f; b.crossStyle = 0;
        int aw = 0, ah = 0, bw2 = 0, bh = 0;
        const std::vector<tool::u8> ia = grab(&a, aw, ah), ib = grab(&b, bw2, bh);
        std::snprintf(msg, sizeof msg, "P1 gpu (%s): new effects off give the same GPU image as before", names[api]);
        check(maxDiff(ia, ib) == 0 && maxDiff(ia, baseImg) > 0, msg);
      }
    }
    ed.destroy(cubeE);
    if (ed.apiActive != savedApi) ed.applyApi(savedApi);
  }
#else
  (void)ed;   // sem GPU compilada: so os checks de CPU acima
#endif
}

} // namespace editor
