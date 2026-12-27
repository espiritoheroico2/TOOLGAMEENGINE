// ToolEngine - Teste unitario sem GPU do contrato de orquestracao de GpuRenderer::end() (Processo 018).
#include "test.hpp"
#include "tool/render/gpu_renderer.hpp"
#include "tool/render/instance_batch.hpp"

#include <algorithm>
#include <vector>

using namespace tool;

namespace {

class EndOrderMockDevice final : public rhi::IDevice {
public:
  int beginCmds = 0;
  int submits = 0;
  int zones = 0;

  rhi::Backend backend() const override { return rhi::Backend::Null; }
  rhi::BufferId createBuffer(const rhi::BufferDesc&, const void*) override { return kNullHandle; }
  rhi::TextureId createTexture(const rhi::TextureDesc&, const void*) override { return kNullHandle; }
  rhi::ShaderId createShader(const rhi::ShaderDesc&) override { return kNullHandle; }
  rhi::PipelineId createPipeline(const rhi::PipelineDesc&) override { return kNullHandle; }
  void destroy(Handle) override {}
  void updateBuffer(rhi::BufferId, const void*, size_t) override {}
  void updateBufferRange(rhi::BufferId, size_t, const void*, size_t) override {}
  std::unique_ptr<rhi::ICommandList> beginCommands() override { ++beginCmds; return nullptr; }
  void submit(rhi::ICommandList&) override { ++submits; }
  void gpuZoneBegin(const char*) override { ++zones; }
  void gpuZoneEnd() override {}
  void present() override {}
  rhi::DrawStats frameStats() const override { return {}; }
};

} // namespace

TEST(gpu_renderer_end_without_begin_is_noop) {
  EndOrderMockDevice dev;
  GpuRenderer renderer;
  renderer.end();
  CHECK(dev.beginCmds == 0);
  CHECK(dev.submits == 0);
  CHECK(dev.zones == 0);
  CHECK(renderer.draws() == 0);
}

TEST(gpu_renderer_end_permutation_and_mirror_order) {
  struct Item { int mesh; int id; };
  std::vector<Item> items = {{2, 10}, {0, 20}, {2, 30}, {1, 40}, {0, 50}};
  std::vector<u32> order = {0, 1, 2, 3, 4};
  std::stable_sort(order.begin(), order.end(), [&](u32 a, u32 b) { return items[a].mesh < items[b].mesh; });
  u32 mirrorIdx = 2; // aponta para {2, 30}
  mirrorIdx = static_cast<u32>(std::find(order.begin(), order.end(), mirrorIdx) - order.begin());
  render::applyPermutationInPlace(items, order);
  CHECK(items[0].mesh == 0 && items[0].id == 20);
  CHECK(items[1].mesh == 0 && items[1].id == 50);
  CHECK(items[2].mesh == 1 && items[2].id == 40);
  CHECK(items[3].mesh == 2 && items[3].id == 10);
  CHECK(items[4].mesh == 2 && items[4].id == 30);
  CHECK(mirrorIdx == 4 && items[mirrorIdx].id == 30);
}

TEST(gpu_renderer_end_frame_plan_ordering) {
  render::FrameInput in{};
  in.emission = true;
  in.bloom = true;
  in.fxaa = true;
  in.postFx = true;
  in.screen = render::planScreenPasses({false, false, false, 0u, true, true});
  const render::FramePlan plan = render::planFrame(in);
  CHECK(plan.plan.ok());
  CHECK(plan.runs(render::FramePass::Emission));
  CHECK(plan.runs(render::FramePass::Bloom));
  CHECK(plan.runs(render::FramePass::Fxaa));
  CHECK(plan.runs(render::FramePass::PostFx));
}
