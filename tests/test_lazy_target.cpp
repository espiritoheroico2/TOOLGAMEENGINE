// Alvo de desenho sob demanda (lazy_target.hpp): nasce no primeiro uso e sai da memoria quando fica parado.
#include "test.hpp"
#include "tool/render/lazy_target.hpp"
#include "tool/rhi/null_device.hpp"

using namespace tool;
using namespace tool::rhi;

TEST(lazy_target_is_created_on_use_and_released_when_idle) {
  auto dev = createNullDevice();
  render::LazyTarget t; const rhi::TextureDesc d{64, 32, 1, rhi::Format::RGBA8, true};
  CHECK(t.acquire(*dev, false, d, 1).isNull() && t.id.isNull());   // efeito desligado: nada nasce
  const rhi::TextureId id = t.acquire(*dev, true, d, 2);
  CHECK(!id.isNull() && t.acquire(*dev, true, d, 3) == id);
  const u64 keep = render::LazyTarget::kKeepFrames;
  CHECK(t.acquire(*dev, false, d, 3 + keep).isNull() && t.id == id);   // a outra vista ainda pode usar
  CHECK(t.acquire(*dev, false, d, 4 + keep).isNull() && t.id.isNull());
  CHECK(!t.acquire(*dev, true, d, 5 + keep).isNull());   // religar cria de novo
}
