// Passes de particulas e de emissao (particle_pass.hpp, emission_pass.hpp). Sem GPU.
#include <cstring>

#include "recording_device.hpp"
#include "test.hpp"
#include "tool/render/emission_pass.hpp"
#include "tool/render/particle_pass.hpp"

using namespace tool;
using namespace tool::render;
using tool::testing::PassRig;

namespace {

u32 u32At(const std::vector<u8>& b, size_t at) { u32 v; std::memcpy(&v, b.data() + at, 4); return v; }
f32 f32At(const std::vector<u8>& b, size_t at) { f32 v; std::memcpy(&v, b.data() + at, 4); return v; }
bool clean(const PassRig& r) { return r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0; }

struct ParticleRig {
  PassRig r; ParticlePass pass; size_t before = 0; u32 drawn = 0;
  ParticlePass::Images img; rhi::BufferId frameCb;
  ParticleQuadGPU quads[8]{};
  ParticleRig() {
    img = {r.tex(rhi::Format::RGBA8_SRGB), r.tex(rhi::Format::D32F), r.tex(rhi::Format::RGBA16F), r.tex(kGlowFormat)};
    frameCb = r.dev.createBuffer({256, rhi::BufferUsage::Uniform, true}, nullptr);
    before = r.dev.liveResources();
    pass.init(r.dev, "hlsl", rhi::Format::RGBA8_SRGB, true, r.make());
  }
  ParticleDraw draw(u32 count, u32 shader, f32 emissive = 0.f) const { return {quads, count, shader, emissive, 0.f, false}; }
  bool run(const std::vector<ParticleDraw>& d, const ParticlePass::Light& light = {}) {
    return pass.run(r.dev, d, img, frameCb, light, true, r.stats, drawn);
  }
  // Uploads do PartCB (80 B), na ordem em que os lotes foram ligados.
  std::vector<std::vector<u8>> cbs() const {
    std::vector<std::vector<u8>> out;
    for (const auto& u : r.dev.uploads) if (u.bytes.size() == 80) out.push_back(u.bytes);
    return out;
  }
};

struct EmissionRig {
  PassRig r; EmissionPass pass; size_t before = 0;
  rhi::TextureId glow, depth; rhi::BufferId frameCb, identity;
  EmissionRig() {
    glow = r.tex(kGlowFormat); depth = r.tex(rhi::Format::D32F);
    frameCb = r.dev.createBuffer({256, rhi::BufferUsage::Uniform, true}, nullptr);
    identity = r.dev.createBuffer({64, rhi::BufferUsage::Vertex, false}, nullptr);
    before = r.dev.liveResources();
    adopt();
  }
  void adopt() {
    const rhi::ShaderId ps = r.make()(EmissionPass::shaderDesc("hlsl", true));
    pass.adopt(r.dev, ps, r.dev.createPipeline(EmissionPass::pipelineDesc(r.vs, ps, true)));
  }
};

}  // namespace

TEST(particle_pass_merges_neighbours_with_the_same_state) {
  ParticleRig t;
  CHECK(t.run({t.draw(3, 0), t.draw(2, 0), t.draw(4, 1)}));
  CHECK(t.r.dev.passes.size() == 1 && t.r.dev.passes[0].draws.size() == 2 && t.drawn == 9);
  if (t.r.dev.passes.size() == 1 && t.r.dev.passes[0].draws.size() == 2) {
    const auto& d = t.r.dev.passes[0].draws;
    CHECK(d[0].pipeline == "particles" && d[0].instances == 5 && d[0].indexCount == 6);
    CHECK(d[1].pipeline == "particles_add" && d[1].instances == 4);
    for (const auto& x : d) CHECK(x.uniform[0] == t.frameCb && !x.uniform[1].isNull() && !x.storage.isNull() && x.tex[0] == t.img.gbuf);
  }
  const auto cb = t.cbs();
  CHECK(cb.size() == 2);
  if (cb.size() == 2) CHECK(u32At(cb[0], 0) == 0 && u32At(cb[1], 0) == 5);
  CHECK(t.r.dev.uploads.size() == 3);
  if (!t.r.dev.uploads.empty()) CHECK(t.r.dev.uploads[0].bytes.size() == 9 * sizeof(ParticleQuadGPU));
  CHECK(t.r.draws() == 2 && t.r.stats.passes[static_cast<size_t>(RenderPassId::Particles)].drawCalls == 2);
  CHECK(clean(t.r));
}

TEST(particle_pass_writes_light_and_soft_into_the_cbuffer) {
  ParticleRig t;
  ParticlePass::Light l; l.valid = true; l.hasSun = true; l.sunDir = {0.f, 0.f, 1.f}; l.sunIntensity = 3.f; l.ambient = {0.5f, 0.25f, 0.125f};
  ParticleDraw d = t.draw(1, 0); d.soft = 2.f; d.is2D = true;
  CHECK(t.run({d}, l));
  CHECK(t.cbs().size() == 1);
  if (t.cbs().size() == 1) {
    const auto b = t.cbs()[0];
    CHECK(u32At(b, 4) == 1 && u32At(b, 8) == 1);
    CHECK(f32At(b, 16) == 2.f && f32At(b, 20) == 1.f && f32At(b, 24) == 1.f);
    CHECK(f32At(b, 40) == 1.f && f32At(b, 44) == 3.f && f32At(b, 68) == 0.25f);
  }
  CHECK(clean(t.r));
}

TEST(particle_pass_glow_only_draws_emissive_bloom_quads) {
  ParticleRig t;
  CHECK(t.run({t.draw(3, 0), t.draw(2, 2, 4.f), t.draw(1, 2, 4.f)}));
  CHECK(t.r.dev.passes.size() == 2 && t.drawn == 6);
  if (t.r.dev.passes.size() == 2) {
    const auto& p = t.r.dev.passes[1];
    CHECK(p.target == t.img.glow && p.depth == t.img.depth && p.keep && p.draws.size() == 1);
    CHECK(p.draws.size() == 1 && p.draws[0].pipeline == "particles_glow" && p.draws[0].instances == 3);
  }
  const auto cb = t.cbs();
  CHECK(cb.size() == 3);
  if (cb.size() == 3) CHECK(u32At(cb[2], 0) == 3 && f32At(cb[2], 20) == 4.f);
  CHECK(t.r.draws() == 3);   // o brilho tambem conta na estatistica
  CHECK(clean(t.r));
}

TEST(particle_pass_without_glow_image_skips_the_glow_pass) {
  ParticleRig t;
  t.img.glow = {};
  CHECK(t.run({t.draw(2, 2, 4.f)}));
  CHECK(t.r.dev.passes.size() == 1 && t.drawn == 2);
  CHECK(clean(t.r));
}

TEST(particle_pass_keeps_the_scene) {
  ParticleRig t;
  CHECK(t.run({t.draw(2, 0)}));
  CHECK(t.r.dev.passes.size() == 1);
  if (!t.r.dev.passes.empty()) CHECK(t.r.dev.passes[0].keep && t.r.dev.passes[0].target == t.img.target && t.r.dev.passes[0].depth == t.img.depth);
  CHECK(clean(t.r));
}

TEST(particle_pass_returns_false_without_a_buffer) {
  ParticleRig t;
  CHECK(!ParticlePass{}.run(t.r.dev, std::vector<ParticleDraw>{t.draw(2, 0)}, t.img, t.frameCb, {}, false, t.r.stats, t.drawn));
  CHECK(t.r.dev.passes.empty() && t.drawn == 0);
  CHECK(clean(t.r));
}

TEST(particle_pass_wants_glow_only_from_emissive_bloom_quads) {
  const ParticleDraw plain[] = {{nullptr, 1, 0, 5.f}, {nullptr, 1, 2, 0.f}};
  const ParticleDraw glow[] = {{nullptr, 1, 2, 1.f}};
  CHECK(!ParticlePass::wantsGlow(plain) && ParticlePass::wantsGlow(glow));
}

TEST(particle_pass_declarations_blend_over_the_scene) {
  RenderGraph g;
  const ParticlePass::Bits b{1, 2, 4, 8};
  ParticlePass::declare(g, b); ParticlePass::declareGlow(g, b);
  const auto p = g.compile(1 | 2 | 4 | 8, 4 | 8);
  CHECK(g.size() == 2 && p.ok() && p.runs(0) && p.runs(1));
  CHECK(g.compile(1 | 2 | 8, 4).error == RenderGraph::Error::ReadsUnwritten);   // mistura por cima: precisa da cena
}

TEST(particle_pass_release_frees_everything) {
  ParticleRig t;
  CHECK(t.pass.ready());
  CHECK(t.run({t.draw(2, 0)}));
  t.pass.release(t.r.dev);
  CHECK(!t.pass.ready() && t.r.dev.liveResources() == t.before);
  t.pass.release(t.r.dev);
  t.pass.init(t.r.dev, "hlsl", rhi::Format::RGBA8_SRGB, true, t.r.make());
  CHECK(t.pass.ready() && t.run({t.draw(2, 0)}));
  CHECK(clean(t.r));
}

TEST(emission_pass_clears_glow_with_no_emitters) {
  EmissionRig t;
  CHECK(t.pass.run(t.r.dev, {t.glow, t.depth, t.frameCb, t.identity, {}, {}}, t.r.stats));
  CHECK(t.r.dev.passes.size() == 1 && t.r.dev.uploads.empty() && t.r.draws() == 0);
  if (!t.r.dev.passes.empty()) {
    const auto& p = t.r.dev.passes[0];
    CHECK(p.target == t.glow && p.depth.isNull() && !p.keep && p.draws.empty() && p.clear == (std::array<f32, 4>{0.f, 0.f, 0.f, 0.f}));
  }
  CHECK(clean(t.r));
}

TEST(emission_pass_draws_each_batch) {
  EmissionRig t;
  const std::vector<InstanceGPU> inst(3);
  const std::vector<EmissionPass::Batch> batches{{t.r.tri.vertex, t.r.tri.index, 3, 2, 0}, {t.r.tri.vertex, t.r.tri.index, 3, 1, 2}};
  CHECK(t.pass.run(t.r.dev, {t.glow, t.depth, t.frameCb, t.identity, inst, batches}, t.r.stats));
  CHECK(t.r.dev.uploads.size() == 1);
  if (t.r.dev.uploads.size() == 1) CHECK(t.r.dev.uploads[0].bytes.size() == 3 * sizeof(InstanceGPU) && !t.r.dev.uploads[0].insidePass);
  CHECK(t.r.dev.passes.size() == 1);
  if (!t.r.dev.passes.empty()) {
    const auto& p = t.r.dev.passes[0];
    CHECK(p.depth == t.depth && p.draws.size() == 2);
    if (p.draws.size() == 2) {
      CHECK(p.draws[0].first == 0 && p.draws[0].instances == 2 && p.draws[1].first == 2 && p.draws[1].instances == 1);
      CHECK(p.draws[0].pipeline == "emission" && p.draws[0].uniform[0] == t.frameCb && !p.draws[0].storage.isNull());
    }
  }
  CHECK(t.r.stats.passes[static_cast<size_t>(RenderPassId::Emission)].drawCalls == 2);
  CHECK(clean(t.r));
}

TEST(emission_pipeline_matches_the_glow_format) {
  CHECK(EmissionPass::pipelineDesc({}, {}, true).color == rhi::Format::R11G11B10F);
}

TEST(emission_descs_keep_the_original_layout) {
  const auto s = EmissionPass::shaderDesc("hlsl", true);
  CHECK(s.stage == rhi::ShaderStage::Pixel && s.name == "pbr.emi" && s.entry == "EmissionPS" && s.source == "hlsl" && s.separateSamplers);
  const auto p = EmissionPass::pipelineDesc({}, {}, true);
  CHECK(p.name == "emission" && !p.depthWrite && p.depthTest && p.depthReverse && p.instanceIndexSlot);
  CHECK(p.vertexStride == 32 && p.layout.size() == 3);
  if (p.layout.size() == 3) CHECK(p.layout[0].components == 3 && p.layout[0].offset == 0 && p.layout[1].offset == 12 && p.layout[2].components == 2 && p.layout[2].offset == 24);
  CHECK(p.uniformNames == std::vector<std::string>{"FrameBuffer"} && p.textureNames.empty() && p.storageNames == std::vector<std::string>{"Instances"});
}

TEST(emission_pass_declaration_clears_glow) {
  RenderGraph g;
  EmissionPass::declare(g, 1, 2);
  const auto p = g.compile(1, 2);
  CHECK(g.size() == 1 && p.ok() && p.runs(0));
}

TEST(emission_pass_adopt_frees_the_previous_program) {
  EmissionRig t;
  const size_t once = t.r.dev.liveResources();
  t.adopt();
  CHECK(t.pass.ready() && t.r.dev.liveResources() == once);
  t.pass.release(t.r.dev);
  CHECK(!t.pass.ready() && t.r.dev.liveResources() == t.before);
}
