// Plano dos passes de tela entre a cena iluminada e as particulas: ray tracing (DXR e Light Prism) e SSR.
// Funcao pura: recebe o que esta ligado e devolve a lista de passes com a entrada e a saida de cada um. Assim a ordem e os
// alvos usados podem ser testados sem GPU, e o renderer so executa a lista (render graph, passo 2).
#pragma once
#include <array>

#include "tool/core/types.hpp"

namespace tool::render {

enum class ScreenImage : u8 { Color, Full, Ssr };   // cor da cena; intermediario em resolucao cheia; saida do SSR/RT
enum class ScreenPassKind : u8 { LightPrism, Dxr, Ssr };

enum RtEffect : u32 { kRtRefl = 1u, kRtGi = 2u, kRtAo = 4u, kRtLocalShadows = 8u, kRtSun = 16u };

struct ScreenPass {
  ScreenPassKind kind = ScreenPassKind::Ssr;
  ScreenImage in = ScreenImage::Color, out = ScreenImage::Ssr;
  u32 effects = 0;            // RtEffect; 0 no SSR
  const char* zone = "ssr";   // nome no medidor de GPU
};

struct ScreenPlanInput {
  bool rt = false;           // ha ray tracing de tela neste quadro
  bool hybrid = false;       // DXR faz o reflexo; Light Prism faz GI, AO e sombras locais
  bool lightPrism = false;   // fora do hibrido: qual dos dois roda
  u32 effects = 0;           // RtEffect pedidos
  bool ssr = false;
  bool hasFull = false;      // sem o intermediario so cabe um passe
};

struct ScreenPlan {
  std::array<ScreenPass, 2> pass{};
  u32 count = 0;
  bool uses(ScreenImage i) const {
    for (u32 k = 0; k < count; ++k) if (pass[k].in == i || pass[k].out == i) return true;
    return false;
  }
};

inline ScreenPlan planScreenPasses(const ScreenPlanInput& in) {
  constexpr u32 kDiffuse = kRtGi | kRtAo | kRtLocalShadows;
  ScreenPlan p;
  auto add = [&](ScreenPassKind kind, ScreenImage out, u32 effects, const char* zone) {
    const ScreenImage from = p.count ? p.pass[p.count - 1].out : ScreenImage::Color;
    p.pass[p.count++] = {kind, from, out, effects, zone};
  };
  if (in.rt && in.hybrid) {
    const u32 dxr = in.effects & kRtRefl, lp = in.effects & kDiffuse;
    // Light Prism antes: AO e GI depois do reflexo escureceriam o especular.
    if (lp && (dxr == 0u || in.hasFull)) {
      const bool more = in.hasFull && (dxr != 0u || in.ssr);
      add(ScreenPassKind::LightPrism, more ? ScreenImage::Full : ScreenImage::Ssr, lp, "rt_lp_giao");
      if (!more) return p;
    }
    if (dxr) { add(ScreenPassKind::Dxr, ScreenImage::Ssr, dxr, "rt_dxr_refl"); return p; }
  } else if (in.rt) {
    const bool more = in.ssr && in.hasFull;
    add(in.lightPrism ? ScreenPassKind::LightPrism : ScreenPassKind::Dxr, more ? ScreenImage::Full : ScreenImage::Ssr,
        in.effects & (in.lightPrism ? ~0u : ~u32{kRtSun}), in.lightPrism ? "rt_lightprism" : "rt_screen");
    if (!more) return p;
  }
  if (in.ssr) add(ScreenPassKind::Ssr, ScreenImage::Ssr, 0u, "ssr");
  return p;
}

}  // namespace tool::render
