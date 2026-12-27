// Teste unitario CPU-only de ShadowSignatures (Processo 017, Passo 2).
#include "shadow_signatures.hpp"

#include <cstdio>

namespace {

int gRun = 0;
int gFailed = 0;

void check(bool ok, const char* expr, int line) {
  ++gRun;
  if (!ok) {
    ++gFailed;
    std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr);
  }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void testInitialState() {
  editor::ShadowSignatures s;
  CHECK(!s.gpuValid[0] && !s.gpuValid[1]);
  CHECK(!s.cpuValid[0] && !s.cpuValid[1]);
  CHECK(!s.pointCpuValid[0] && !s.pointCpuValid[1]);
  CHECK(!s.matchesGpu(0, 0) && !s.matchesGpu(1, 0));
  CHECK(!s.matchesCpu(0, 0) && !s.matchesCpu(1, 0));
  CHECK(!s.matchesPointCpu(0, 0) && !s.matchesPointCpu(1, 0));
}

void testGpuAndCpuIsolation() {
  editor::ShadowSignatures s;
  s.recordGpu(0, 0x1234ull);
  s.recordGpu(1, 0x5678ull);
  CHECK(s.matchesGpu(0, 0x1234ull) && s.matchesGpu(1, 0x5678ull));
  CHECK(!s.matchesGpu(0, 0x5678ull) && !s.matchesGpu(1, 0x1234ull));
  s.recordCpu(0, 0xAAAAull);
  CHECK(s.matchesCpu(0, 0xAAAAull));
  CHECK(!s.matchesCpu(0, 0xBBBBull));
  CHECK(!s.matchesCpu(1, 0xAAAAull));
  s.recordCpu(1, 0xCCCCull);
  CHECK(s.matchesCpu(1, 0xCCCCull));
  // Invalidar vista 0 (Scene) nao deve apagar a assinatura GPU/CPU da vista 1 (Game) (BUG-056/BUG-060).
  s.invalidateView(0);
  CHECK(!s.gpuValid[0] && s.gpuValid[1] && !s.cpuValid[0] && s.cpuValid[1]);
  s.recordGpu(0, 0x9999ull);
  s.invalidateGpu();
  CHECK(!s.gpuValid[0] && !s.gpuValid[1] && s.matchesCpu(1, 0xCCCCull));
}

void testPointAndBounds() {
  editor::ShadowSignatures s;
  s.recordPointCpu(0, 0x5555ull);
  CHECK(s.matchesPointCpu(0, 0x5555ull) && !s.matchesPointCpu(1, 0x5555ull));
  s.invalidatePoint(0);
  CHECK(!s.matchesPointCpu(0, 0x5555ull));
  // Indices fora de [0, 1] devem ser ignorados sem UB.
  s.recordCpu(-1, 1);
  s.recordCpu(2, 2);
  s.recordPointCpu(-1, 3);
  s.recordPointCpu(2, 4);
  s.invalidatePoint(-1);
  s.invalidatePoint(2);
  CHECK(!s.matchesCpu(-1, 1) && !s.matchesCpu(2, 2));
  CHECK(!s.matchesPointCpu(-1, 3) && !s.matchesPointCpu(2, 4));
}

void testPointShadowIgnoresFarCaster() {
  // Luz pontual em (0, 2, 0), range = 5: caster em (1, 1, 0) raio 0.5 entra; caster em (50, 1, 0) raio 0.5 fica fora.
  CHECK(editor::ShadowSignatures::sphereAffectsLight(0.f, 2.f, 0.f, 5.f, 1.f, 1.f, 0.f, 0.5f));
  CHECK(!editor::ShadowSignatures::sphereAffectsLight(0.f, 2.f, 0.f, 5.f, 50.f, 1.f, 0.f, 0.5f));
  // Fronteira exata (dist == range + radius): deve incluir por seguranca.
  CHECK(editor::ShadowSignatures::sphereAffectsLight(0.f, 0.f, 0.f, 4.f, 5.f, 0.f, 0.f, 1.f));
  CHECK(!editor::ShadowSignatures::sphereAffectsLight(0.f, 0.f, 0.f, 4.f, 5.1f, 0.f, 0.f, 1.f));
}

}  // namespace

int main() {
  testInitialState();
  testGpuAndCpuIsolation();
  testPointAndBounds();
  testPointShadowIgnoresFarCaster();
  std::printf("shadow signatures: %d checks, %d failed\n", gRun, gFailed);
  return gFailed == 0 ? 0 : 1;
}
