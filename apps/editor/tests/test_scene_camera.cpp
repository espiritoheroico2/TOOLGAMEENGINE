// Camera da Scene (scene_camera.hpp) sozinha: orbita, navegacao livre, foco, 2D e distancia de desenho.
// Os valores esperados seguem as formulas que estavam em editor_state.hpp antes da separacao.
// Sem janela e sem Editor. Roda no ctest como Editor.SceneCamera.
#include "scene_camera.hpp"

#include <cmath>
#include <cstdio>

namespace {

int run = 0;
int failed = 0;

void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }
bool NearV(tool::Vec3 a, tool::Vec3 b, float eps = 1e-4f) {
  return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps);
}

}  // namespace

// Orbita: o olho sai de target, yaw, pitch e dist. A distancia de desenho so vale quando > 0.
void TestOrbit() {
  editor::SceneCamera c;   // padrao: yaw 0.6, pitch 0.35, dist 9, target (0, 0.5, 0)
  const tool::Camera cam = c.sceneCamera(0.f);
  tool::Vec3 want{9.f * std::cos(0.35f) * std::sin(0.6f), 0.5f + 9.f * std::sin(0.35f), 9.f * std::cos(0.35f) * std::cos(0.6f)};
  tool::Vec3 tgt{0.f, 0.5f, 0.f};
  CHECK(!cam.ortho);
  CHECK(cam.farZ == 8000.f);
  CHECK(NearV(cam.target, tgt));
  CHECK(NearV(cam.eye, want));
  CHECK(c.sceneCamera(500.f).farZ == 500.f);
  CHECK(c.sceneCamera(-1.f).farZ == 8000.f);
}

// 2D: ortografica olhando de frente; a altura visivel e dist * 0.85, com minimo 1.
void Test2D() {
  editor::SceneCamera c;
  c.sceneView2D = true;
  c.dist = 10.f;
  c.target = tool::Vec3{4.f, 5.f, 6.f};
  const tool::Camera cam = c.sceneCamera(0.f);
  tool::Vec3 eye2{4.f, 5.f, 50.f}, tgt2{4.f, 5.f, 0.f}, up2{0.f, 1.f, 0.f};
  CHECK(cam.ortho);
  CHECK(Near(cam.orthoHeight, 8.5f));
  CHECK(NearV(cam.eye, eye2));
  CHECK(NearV(cam.target, tgt2));
  CHECK(NearV(cam.up, up2));
  c.dist = 0.5f;
  CHECK(Near(c.sceneCamera(0.f).orthoHeight, 1.f));
  CHECK(c.sceneCamera(300.f).farZ == 300.f);
}

// Voo: entrar copia a orbita; olhar e andar mudam so a posicao e a direcao; sair volta para a orbita.
void TestFreeFly() {
  editor::SceneCamera c;
  const tool::Camera orbit = c.sceneCamera(0.f);
  c.toggleFreeFly();
  CHECK(c.freeFly);
  CHECK(NearV(c.flyPos, orbit.eye));
  CHECK(NearV(c.flyForward(), tool::normalize(orbit.target - orbit.eye), 1e-3f));
  CHECK(NearV(c.sceneCamera(0.f).eye, c.flyPos));

  c.flyYaw = 0.f;
  c.flyPitch = 0.f;   // olhando para -Z
  c.flyLook(100.f, 0.f);
  CHECK(Near(c.flyYaw, -0.3f));
  c.flyLook(0.f, -1000.f);
  CHECK(Near(c.flyPitch, 1.5f));   // limitado
  c.flyLook(0.f, 1000.f);
  CHECK(Near(c.flyPitch, -1.5f));
  c.flyYaw = 0.f;
  c.flyPitch = 0.f;

  const tool::Vec3 p0 = c.flyPos;
  c.flyMove(1.f, 1.f, 0.f, 0.f, false);   // 6 m/s para frente
  CHECK(Near(c.flyPos.z, p0.z - 6.f) && Near(c.flyPos.x, p0.x));
  c.flyMove(1.f, 1.f, 0.f, 0.f, true);    // Shift: x3
  CHECK(Near(c.flyPos.z, p0.z - 24.f));
  const tool::Vec3 p1 = c.flyPos;
  c.flyMove(1.f, 0.f, 1.f, 0.f, false);   // direita: +X quando se olha para -Z
  CHECK(Near(c.flyPos.x, p1.x + 6.f) && Near(c.flyPos.z, p1.z));

  c.dist = 1.f;
  c.toggleFreeFly();   // sair: a orbita gira em torno de um ponto a frente, a dist minima e 3
  CHECK(!c.freeFly);
  CHECK(Near(c.dist, 3.f));
  CHECK(NearV(c.target, c.flyPos + c.flyForward() * 3.f));
  CHECK(NearV(c.sceneCamera(0.f).eye, c.flyPos, 1e-3f));   // nada pula
}

// Foco: a distancia vem do raio (x3, entre 2.5 e 80). Na orbita gira o alvo; no voo move o olho.
void TestFocus() {
  editor::SceneCamera c;
  tool::Vec3 p{1.f, 2.f, 3.f};
  c.focusOn(p, 2.f);
  CHECK(Near(c.dist, 6.f));
  CHECK(NearV(c.target, p));
  c.focusOn(p, 0.1f);
  CHECK(Near(c.dist, 2.5f));
  c.focusOn(p, 40.f);
  CHECK(Near(c.dist, 80.f));

  c.toggleFreeFly();
  const tool::Vec3 t0 = c.target;
  c.focusOn(p, 2.f);
  CHECK(Near(c.dist, 6.f));
  CHECK(NearV(c.flyPos, p - c.flyForward() * 6.f));
  CHECK(NearV(c.target, t0));
}

int main() {
  TestOrbit();
  Test2D();
  TestFreeFly();
  TestFocus();
  std::printf("scene camera: %d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
