// Processo 100 (Etapa 2): cache retido Uber-SDF (UberEntry hit/miss, invalida em scaleX/scaleY, LRU e remap de clipOffset).
#include "test_summary.hpp"
#include "ui_retained_cache.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int gFailures = 0;
void Check(bool ok, const char* what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what); }
}

namespace SR = ToolEngine::SpriteUi::Rendering;
using Cache = editor::sui::RetainedUiCache<int, int>;

std::uint64_t ScaleSeed(float scaleX, float scaleY, int pxW, int pxH) {
  std::uint32_t sx = 0, sy = 0;
  std::memcpy(&sx, &scaleX, 4);
  std::memcpy(&sy, &scaleY, 4);
  std::uint64_t seed = editor::sui::hashMixU64(0, (static_cast<std::uint64_t>(sx) << 32) | sy);
  return editor::sui::hashMixU64(seed, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(pxW)) << 32) |
                                            static_cast<std::uint32_t>(pxH));
}

SR::FramePacket MakeUberPacket(float x, std::uint32_t clipSlot) {
  SR::FramePacket p;
  p.clipVolumes.push_back(SR::NeutralClipVolume());
  p.clipVolumes.push_back(SR::ClipVolumeGPU{{0.f, 0.f, 100.f, 100.f}, {4.f, 4.f, 4.f, 4.f}});
  p.clipRects.push_back(SR::ClipRectGPU{0.f, 0.f, 100.f, 100.f});
  SR::UIPrimitiveGPU prim{};
  prim.transformRow0[0] = 20.f;
  prim.transformRow0[2] = x;
  prim.transformRow1[1] = 20.f;
  prim.fillColor0[3] = 1.f;
  prim.meta[1] = clipSlot;
  p.uberPrimitives.assign(2, prim);
  p.batches.push_back(SR::DrawBatch{0, 2, 0, 0, 0, 0});
  return p;
}

editor::sui::UberEntry MakeUberEntry(std::uint32_t clipSlot, std::uint32_t count = 2) {
  editor::sui::UberEntry e;
  e.clips.push_back(SR::ClipVolumeGPU{{0.f, 0.f, 100.f, 100.f}, {4.f, 4.f, 4.f, 4.f}});
  SR::UIPrimitiveGPU prim{};
  prim.fillColor0[3] = 1.f;
  prim.meta[1] = clipSlot;
  e.prims.push_back(prim);
  SR::UIPrimitiveGPU neutral = prim;
  neutral.meta[1] = SR::NeutralSlot;
  e.prims.push_back(neutral);
  e.draws.push_back(editor::sui::UberDraw{0, count, 7ull, true});
  return e;
}

void ReplayWithClipOffset(const editor::sui::UberEntry& e, std::vector<SR::ClipVolumeGPU>& outClips,
                          std::vector<SR::UIPrimitiveGPU>& outPrims, std::vector<editor::sui::UberDraw>& outDraws) {
  const std::uint32_t clipShift = static_cast<std::uint32_t>(outClips.size()) - 1u;
  const std::uint32_t primBase = static_cast<std::uint32_t>(outPrims.size());
  outClips.insert(outClips.end(), e.clips.begin(), e.clips.end());
  for (SR::UIPrimitiveGPU prim : e.prims) {
    if (prim.meta[1] != SR::NeutralSlot) prim.meta[1] += clipShift;
    outPrims.push_back(prim);
  }
  for (editor::sui::UberDraw d : e.draws) {
    d.firstPrim += primBase;
    outDraws.push_back(d);
  }
}

}  // namespace

int main() {
  using editor::sui::hashUberPacket;
  {   // hash Uber: estavel sem mudanca, invalida quando scaleX_/scaleY_ ou primitiva mudam
    const SR::FramePacket a = MakeUberPacket(10.f, 1u);
    const SR::FramePacket b = MakeUberPacket(10.f, 1u);
    const std::uint64_t s1 = ScaleSeed(1.0f, 1.0f, 1280, 720);
    const std::uint64_t s2 = ScaleSeed(1.5f, 1.0f, 1280, 720);
    const std::uint64_t s3 = ScaleSeed(1.0f, 1.25f, 1280, 720);
    Check(hashUberPacket(a, s1) == hashUberPacket(b, s1), "hashUberPacket estavel para pacote e escala iguais");
    Check(hashUberPacket(a, s1) != hashUberPacket(a, s2), "hashUberPacket invalida em mudanca de scaleX_");
    Check(hashUberPacket(a, s1) != hashUberPacket(a, s3), "hashUberPacket invalida em mudanca de scaleY_");
    Check(hashUberPacket(a, s1) != hashUberPacket(MakeUberPacket(11.f, 1u), s1),
          "hashUberPacket muda quando uberPrimitives mudam");
  }
  {   // hit/miss de UberEntry e contadores compartilhados
    Cache c;
    const std::uint64_t k = hashUberPacket(MakeUberPacket(4.f, 1u), ScaleSeed(1.f, 1.f, 800, 600));
    c.beginFrame();
    Check(c.findUber(k) == nullptr && c.misses() == 1 && !c.shouldStore(k), "1o quadro: miss e nao guarda");
    c.beginFrame();
    Check(c.findUber(k) == nullptr && c.misses() == 2 && c.shouldStore(k), "2o quadro: miss e shouldStore");
    c.storeUber(k, MakeUberEntry(1u));
    c.beginFrame();
    const editor::sui::UberEntry* e = c.findUber(k);
    Check(e != nullptr && e->prims.size() == 2 && e->clips.size() == 1 && c.hits() == 1, "3o quadro: hit em UberEntry");
    c.setEnabled(false);
    Check(c.findUber(k) == nullptr && c.uberSize() == 0, "TOOL_UI_RETAIN=0 limpa e desliga cache Uber");
  }
  {   // limite LRU: entrada menos usada recentemente sai ao estourar kMaxEntries
    Cache c;
    for (std::uint64_t i = 1; i <= Cache::kMaxEntries; ++i) {
      c.beginFrame();
      c.storeUber(i, MakeUberEntry(1u));
    }
    c.beginFrame();
    Check(c.findUber(1) != nullptr, "entrada 1 reaquecida antes de estourar o limite");
    c.beginFrame();
    c.storeUber(Cache::kMaxEntries + 100, MakeUberEntry(1u));
    Check(c.uberSize() == Cache::kMaxEntries, "cache Uber respeita kMaxEntries");
    Check(c.findUber(2) == nullptr, "entrada 2 (LRU) foi removida");
    Check(c.findUber(1) != nullptr, "entrada 1 (mais recente) permaneceu");
  }
  {   // remapeamento de clipOffset e primBase no replay
    std::vector<SR::ClipVolumeGPU> clips(4, SR::NeutralClipVolume());   // clipShift = 3
    std::vector<SR::UIPrimitiveGPU> prims(5);                           // primBase = 5
    std::vector<editor::sui::UberDraw> draws;
    const editor::sui::UberEntry e = MakeUberEntry(1u, 2u);
    ReplayWithClipOffset(e, clips, prims, draws);
    Check(clips.size() == 5, "clipVolume anexado apos clips existentes");
    Check(prims[5].meta[1] == 4u, "clipSlot 1 remapeado com clipOffset (+3 -> 4)");
    Check(prims[6].meta[1] == SR::NeutralSlot, "NeutralSlot (0) nao e deslocado");
    Check(draws.size() == 1 && draws[0].firstPrim == 5u && draws[0].primCount == 2u,
          "UberDraw remapeado para primBase");
  }
  return editor::tests::finish(gFailures);
}
