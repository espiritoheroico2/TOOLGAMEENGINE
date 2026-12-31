// Passe de GI por sondas: recursos, ordem dos envios e falhas, num dispositivo que grava os comandos.
#include "test.hpp"
#include "recording_device.hpp"
#include "tool/render/ddgi_pass.hpp"

using namespace tool;
using tool::testing::PassRig;

namespace {

struct DdgiRig : PassRig {
  render::DdgiPass pass;
  render::DdgiPass::Scene scene;
  rhi::TextureId gbuf, half, full;
  Mat4 view, proj;
  explicit DdgiRig(bool rays = false) {
    render::DdgiPass::Sources src;
    src.clear = src.trace = src.relocate = src.blendIrradiance = src.blendDistance = src.sample = "x";
    if (rays) src.traceRays = "x";
    pass.init(dev, src, vs, make());
    auto buf = [&] { return dev.createBuffer({64, rhi::BufferUsage::Storage, true, 16}, nullptr); };
    scene.points = buf(); scene.spots = buf(); scene.tlasNodes = buf(); scene.bvhNodes = buf(); scene.bvhVerts = buf(); scene.instances = buf();
    gbuf = tex(rhi::Format::RGBA16F, 16, 8); half = tex(rhi::Format::RGBA16F, 8, 4); full = tex(rhi::Format::RGBA16F, 16, 8);
    configure();
  }
  void configure(bool dual = true) { render::DdgiPass::Settings s; s.enabled = true; s.dualCascade = dual; pass.configure(s); }
  bool run(u64 frame = 0) { return pass.run(dev, scene, {view, proj, {0.f, 1.f, 0.f}, 16, 8, 1.f, frame, gbuf}, half, tri); }
};

}  // namespace

TEST(ddgi_pass_is_ready_without_hardware_rays) {
  DdgiRig r;
  CHECK(r.pass.ready() && r.pass.wanted());
  CHECK(!r.pass.hardwareReady());
  CHECK(r.pass.warmingUp());
}

TEST(ddgi_pass_writes_half_then_upsamples) {
  DdgiRig r;
  CHECK(r.run());
  CHECK(!r.dev.passes.empty() && r.dev.passes.back().target == r.half);
  CHECK(r.dev.passes.back().draws.size() == 1 && r.dev.passes.back().draws[0].pipeline == "ddgi_sample");
  render::PassStats stat;
  r.pass.resolve(r.dev, r.gbuf, r.half, kNullHandle, r.full, r.tri, &stat);
  CHECK(stat.drawCalls == 1);
  CHECK(r.dev.passes.back().target == r.full && r.dev.passes.back().draws[0].pipeline == "ddgi_upsample");
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

// O borrao vai e volta pelo rascunho antes de ampliar: a luz final sai sempre de `half`.
TEST(ddgi_pass_blurs_half_before_upsampling) {
  DdgiRig r;
  CHECK(r.run());
  const rhi::TextureId blur = r.tex(rhi::Format::RGBA16F, 8, 4);
  const size_t first = r.dev.passes.size();
  r.pass.resolve(r.dev, r.gbuf, r.half, blur, r.full, r.tri);
  CHECK(r.dev.passes.size() == first + 3);
  if (r.dev.passes.size() != first + 3) return;
  const char* pipes[3] = {"ddgi_blur_h", "ddgi_blur_v", "ddgi_upsample"};
  const rhi::TextureId targets[3] = {blur, r.half, r.full};
  for (size_t i = 0; i < 3; ++i) CHECK(r.dev.passes[first + i].target == targets[i] && r.dev.passes[first + i].draws[0].pipeline == pipes[i]);
  CHECK(r.dev.formatMismatches() == 0);
}

// Compute roda fora do passe de desenho: o dispositivo nulo tem de aceitar, e continuar recusando desenho solto.
TEST(ddgi_pass_records_no_rhi_errors) {
  DdgiRig r;
  const size_t before = debug().count(Severity::Error);
  CHECK(r.run());
  CHECK(debug().count(Severity::Error) == before);
  auto c = r.dev.beginCommands();
  c->drawIndexed(3, 1);
  CHECK(debug().count(Severity::Error) == before + 1);
}

TEST(ddgi_pass_reuses_its_resources) {
  DdgiRig r;
  CHECK(r.run(0));
  for (u64 f = 1; f < 8; ++f) CHECK(r.run(f));
  const size_t live = r.dev.liveResources();
  for (u64 f = 8; f < 16; ++f) CHECK(r.run(f));
  CHECK(r.dev.liveResources() == live);
}

TEST(ddgi_pass_refuses_without_scene_or_memory) {
  DdgiRig r;
  const render::DdgiPass::Scene full = r.scene;
  r.scene.bvhNodes = kNullHandle;
  CHECK(!r.run());
  CHECK(r.dev.passes.empty());
  r.scene = full;
  r.dev.failTextures = true;
  CHECK(!r.run());
  r.dev.failTextures = false;
  CHECK(r.run());
}

// Com raios por hardware a BVH de software nao e exigida: monta-la travava o editor (cpu:rt bvh).
TEST(ddgi_pass_hardware_rays_need_no_software_bvh) {
  DdgiRig r(true);
  CHECK(r.pass.hardwareReady());
  r.scene.tlasNodes = r.scene.bvhNodes = r.scene.bvhVerts = r.scene.instances = kNullHandle;
  CHECK(!r.run());
  r.scene.rayNormals = r.dev.createBuffer({64, rhi::BufferUsage::Storage, true, 4}, nullptr);
  r.scene.rayInstances = r.dev.createBuffer({64, rhi::BufferUsage::Storage, true, 16}, nullptr);
  r.scene.tlas = r.scene.rayInstances;   // o passe so confere se ha handle
  CHECK(r.run());
  DdgiRig soft;
  soft.scene.tlasNodes = kNullHandle; soft.scene.rayInstances = soft.scene.tlas = soft.scene.points;
  CHECK(!soft.run());   // TLAS sem o shader de raios nao serve
}

TEST(ddgi_pass_suspend_lasts_until_configure) {
  DdgiRig r;
  r.pass.suspend();
  CHECK(!r.pass.wanted() && !r.pass.warmingUp());
  r.configure();
  CHECK(r.pass.wanted());
}

TEST(ddgi_pass_release_frees_everything) {
  PassRig base;
  const size_t before = base.dev.liveResources();
  DdgiRig r;
  CHECK(r.run());
  r.pass.release(r.dev);
  // Ficam so os recursos do proprio teste: triangulo, vertex shader, 6 buffers da cena e 3 imagens.
  CHECK(r.dev.liveResources() == before + 9);
  CHECK(!r.pass.ready());
}
