// Q-219 / Q-221: hash de pacote da UI (muda com o conteudo, estavel sem mudanca), contabilidade de acerto/erro do cache
// retido e pre-aquecimento dos atlas de texto. Sem GPU e sem janela.
#include "test_summary.hpp"
#include "text_atlas_set.hpp"
#include "ui_retained_cache.hpp"

#include <cstdio>

namespace {

int gFailures = 0;
void Check(bool ok, const char* what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what); }
}

namespace SR = ToolEngine::SpriteUi::Rendering;

SR::FramePacket MakePacket(float x) {
  SR::FramePacket p;
  SR::SpriteInstanceGPU inst{};
  inst.transformRow0[0] = 10.f; inst.transformRow0[2] = x;
  inst.transformRow1[1] = 10.f;
  inst.tint[3] = 1.f;
  p.instances.assign(3, inst);
  SR::DrawBatch b;
  b.firstInstance = 0; b.instanceCount = 3;
  p.batches.push_back(b);
  p.clipRects.push_back(SR::ClipRectGPU{0.f, 0.f, 100.f, 100.f});
  return p;
}

struct V { float x; };
struct D { std::uint32_t first = 0, count = 0; };
using Cache = editor::sui::RetainedUiCache<V, D>;

Cache::Entry MakeEntry() {
  Cache::Entry e;
  e.verts = {{1.f}, {2.f}};
  e.idx = {0, 1, 0};
  e.draws = {D{0, 3}};
  return e;
}

}  // namespace

int main() {
  using editor::sui::hashFramePacket;
  {   // hash: estavel sem mudanca, muda com instancia, recorte, lote e semente
    SR::FramePacket a = MakePacket(5.f), b = MakePacket(5.f);
    Check(hashFramePacket(a, 1) == hashFramePacket(b, 1), "hash estavel para conteudo igual");
    Check(hashFramePacket(a, 1) != hashFramePacket(MakePacket(6.f), 1), "hash muda quando a instancia anda (scroll/animacao)");
    b.clipRects[0].maxY = 99.f;
    Check(hashFramePacket(a, 1) != hashFramePacket(b, 1), "hash muda com o recorte");
    b = MakePacket(5.f);
    b.batches[0].textureSlice = 2u;
    Check(hashFramePacket(a, 1) != hashFramePacket(b, 1), "hash muda com a textura do lote");
    b = MakePacket(5.f);
    b.instances[1].tint[0] = 0.5f;   // hover muda a cor
    Check(hashFramePacket(a, 1) != hashFramePacket(b, 1), "hash muda com a cor (hover)");
    Check(hashFramePacket(a, 1) != hashFramePacket(a, 2), "hash muda com a semente (escala/tamanho do alvo)");
  }
  {   // cache: erro, so guarda no 2o quadro estavel, acerto, kill switch, remocao por ociosidade
    Cache c;
    c.beginFrame();
    Check(c.find(42) == nullptr && c.misses() == 1, "1o quadro: erro");
    Check(!c.shouldStore(42), "1o quadro: nao guarda (pode ser animacao)");
    c.beginFrame();
    Check(c.find(42) == nullptr && c.misses() == 2, "2o quadro: erro");
    Check(c.shouldStore(42), "2o quadro: conteudo repetido, guarda");
    c.store(42, MakeEntry());
    c.beginFrame();
    const Cache::Entry* e = c.find(42);
    Check(e && e->verts.size() == 2 && e->idx.size() == 3 && c.hits() == 1, "3o quadro: acerto devolve a faixa");
    Check(c.find(43) == nullptr && c.misses() == 3, "outro hash continua erro");
    for (int i = 0; i < 300; ++i) c.beginFrame();   // ocioso: sai
    Check(c.size() == 0, "entrada ociosa e removida");
    c.setEnabled(false);
    Check(c.find(42) == nullptr && !c.shouldStore(42), "desligado: nunca acerta nem guarda");
    c.store(7, MakeEntry());
    Check(c.size() == 0, "desligado: store ignorado");
  }
  {   // limite de entradas
    Cache c;
    for (std::uint64_t i = 0; i < Cache::kMaxEntries + 5; ++i) c.store(i, MakeEntry());
    Check(c.size() <= Cache::kMaxEntries, "cache respeita o limite");
  }
  {   // pre-aquecimento: depois do prewarm, o atlas dos tamanhos de UI ja existe
    editor::sui::TextAtlasSet set;
    Check(set.load(EDITOR_FONT_PATH, 1.f), "fonte carrega");
    Check(!set.hasAtlas(14.f), "antes: atlas 14 frio");
    const std::size_t built = set.prewarm(10, 22);
    Check(built == 13 && set.hasAtlas(14.f) && set.hasAtlas(22.f), "prewarm monta 13 atlas");
    Check(set.prewarm(10, 22) == 0, "prewarm e idempotente");
  }
  {   // tamanho quebrado: o texto usa o atlas sem reduzir, entao nenhum glifo fica com menos de 1 px
    editor::sui::TextAtlasSet set;
    Check(set.load(EDITOR_FONT_PATH, 1.f), "fonte carrega");
    const auto hyphen = set.line("-", 9.5f);
    Check(hyphen->quads.size() == 1 && hyphen->quads[0].bounds.size.y >= 1.f, "hifen a 9,5 px cobre um pixel inteiro");
    Check(set.line("X", 96.f)->size.x > set.line("X", 64.f)->size.x * 1.4f && set.line("X", 4.f)->size.x < set.line("X", 8.f)->size.x * 0.6f, "fora da faixa do atlas o texto continua escalado");
  }
  return editor::tests::finish(gFailures);
}
