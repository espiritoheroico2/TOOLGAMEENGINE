// Render graph (render_graph.hpp) e o bloom, o primeiro passe declarado nele (bloom_pass.hpp). Sem GPU.
#include "test.hpp"
#include "tool/render/bloom_pass.hpp"
#include "tool/rhi/null_device.hpp"

using namespace tool;
using namespace tool::render;
using Error = RenderGraph::Error;

TEST(render_graph_drops_passes_nobody_reads) {
  const ImageBit scene = 1, ao = 2, unused = 4, out = 8;
  RenderGraph g;
  g.add({"ao", scene, ao}); g.add({"sem consumidor", ao, unused}); g.add({"final", scene | ao, out});
  const auto p = g.compile(scene, out);
  CHECK(p.ok() && p.runs(0) && !p.runs(1) && p.runs(2));
  CHECK(p.first[1] == 0 && p.last[1] == 2);                       // ao: do passe 0 ao 2
  CHECK(p.first[2] == RenderGraph::kNoPass);                      // ninguem usa: nem precisa existir
  CHECK(g.compile(scene, 0).alive == 0);                          // nada sai do quadro: nada roda
}

TEST(render_graph_drops_a_write_that_is_cleared_before_being_read) {
  RenderGraph g;
  g.add({"perdido", 1, 2}); g.add({"vale", 1, 2}); g.add({"final", 2, 4});
  const auto p = g.compile(1, 4);
  CHECK(p.ok() && !p.runs(0) && p.runs(1) && p.runs(2));
}

TEST(render_graph_rejects_bad_declarations) {
  RenderGraph same; same.add({"ok", 1, 2}); same.add({"le e escreve", 2 | 4, 4});
  const auto p = same.compile(1 | 4, 4);
  CHECK(p.error == Error::ReadsItsOutput && p.errorPass == 1);
  RenderGraph early; early.add({"cedo demais", 2, 4}); early.add({"tarde", 1, 2});
  CHECK(early.compile(1, 4).error == Error::ReadsUnwritten);
  RenderGraph many; for (u32 i = 0; i <= RenderGraph::kMaxPasses; ++i) many.add({"p", 1, 2});
  CHECK(many.compile(1, 2).error == Error::TooManyPasses);
}

TEST(render_graph_keeps_the_pass_that_wrote_what_is_blended_over) {
  RenderGraph g; g.add({"limpa", 1, 2}); g.add({"mistura", 1, 0, 2}); g.add({"final", 2, 4});
  const auto p = g.compile(1, 4);
  CHECK(p.ok() && p.runs(0) && p.runs(1) && p.runs(2) && p.first[1] == 0 && p.last[1] == 2);
  CHECK(g.compile(1, 0).alive == 0);
}

TEST(render_graph_rejects_blending_over_an_image_nobody_wrote) {
  RenderGraph g; g.add({"mistura", 1, 0, 2});
  CHECK(g.compile(1, 2).error == Error::ReadsUnwritten);
  RenderGraph both; both.add({"le e mistura", 2, 0, 2});
  CHECK(both.compile(2, 2).error == Error::ReadsItsOutput);
}

namespace {
struct BloomRig {
  std::unique_ptr<rhi::IDevice> dev = rhi::createNullDevice();
  BloomPass bloom; BloomPass::Triangle tri; BloomPass::Images img; RenderViewStats stats;
  rhi::TextureId tex() { return dev->createTexture({8, 8, 1, rhi::Format::RGBA8, true}, nullptr); }
  BloomRig() {
    rhi::ShaderDesc vs; vs.source = "vs";
    bloom.init(*dev, "ps", dev->createShader(vs), rhi::Format::RGBA8, [&](rhi::ShaderDesc d) { return dev->createShader(d); });
    tri = {dev->createBuffer({36, rhi::BufferUsage::Vertex, false}, nullptr), dev->createBuffer({12, rhi::BufferUsage::Index, false}, nullptr)};
    img = {tex(), tex(), tex(), tex(), tex(), tex()};
  }
  rhi::TextureId run() { return bloom.run(*dev, img, tri, {8, 8, 1.f}, stats); }
  u64 draws() const { u64 n = 0; for (const PassStats& p : stats.passes) n += p.drawCalls; return n; }
};
}  // namespace

TEST(bloom_pass_runs_its_six_steps_into_the_output) {
  BloomRig r;
  CHECK(r.bloom.ready() && r.run() == r.img.out && r.draws() == 6);
  r.bloom.release(*r.dev);
  CHECK(!r.bloom.ready() && r.run().isNull() && r.draws() == 6);
}

TEST(bloom_pass_never_reads_the_image_it_writes) {
  BloomRig r;
  r.img.source = r.img.out;                     // o SSR falhou: a entrada ficou na imagem intermediaria
  CHECK(r.run() == r.img.spare && r.draws() == 6);
  r.img.spare = kNullHandle;
  CHECK(r.run().isNull() && r.draws() == 6);    // sem reserva: nao desenha
}
