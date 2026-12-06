// Testes sem janela: matematica de camera da engine (perspectiva, ortho, reversed-Z, lookAt,
// extracao de planos de frustum e comportamento da normal/winding com escala negativa).
// Nota: Editor::framePlanes (apps/editor/editor_state.hpp ~1580) depende de headers do editor e SDL3,
// nao sendo chamavel sem o editor; por isso testamos somente os tipos e funcoes da engine.
#include "tool/math/math.hpp"
#include "tool/render/frustum_cull.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/soft_renderer.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int gChecks = 0;
int gFailures = 0;

void Check(bool ok, const char* what) {
  ++gChecks;
  std::printf("%s: %s\n", ok ? "ok" : "FALHA", what);
  if (!ok) ++gFailures;
}

bool Near(float a, float b, float eps = 1e-4f) {
  return std::fabs(a - b) <= eps;
}

float Det3(const tool::Mat4& m) {
  const float a = m.m[0][0], b = m.m[1][0], c = m.m[2][0];
  const float d = m.m[0][1], e = m.m[1][1], f = m.m[2][1];
  const float g = m.m[0][2], h = m.m[1][2], i = m.m[2][2];
  return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
}

}  // namespace

int main() {
  using namespace tool;
  namespace tr = tool::render;

  // 1) Perspectiva padrao + lookAt + planos do frustum (engine/math e engine/render)
  {
    Camera cam;
    cam.eye = {0.f, 0.f, 0.f};
    cam.target = {0.f, 0.f, -1.f};
    cam.up = {0.f, 1.f, 0.f};
    cam.fovY = 1.5707963f;  // 90 graus
    cam.nearZ = 0.5f;
    cam.farZ = 100.f;
    cam.ortho = false;

    const Mat4 view = Mat4::lookAt(cam.eye, cam.target, cam.up);
    const Mat4 proj = cam.projection(800.f, 600.f, false);
    const Mat4 vp = proj * view;

    const Frustum mf = Frustum::fromViewProj(vp);
    const tr::Frustum rf = tr::frustumFromViewProj(vp.m, true);

    Check(mf.intersectsSphere({0.f, 0.f, -10.f}, 0.f), "perspectiva: centro da vista dentro (Frustum)");
    Check(!mf.intersectsSphere({0.f, 0.f, 5.f}, 0.f), "perspectiva: atras da camera fora (Frustum)");
    Check(!mf.intersectsSphere({0.f, 0.f, -150.f}, 0.f), "perspectiva: alem do far fora (Frustum)");

    Check(tr::sphereInFrustum(rf, 0.f, 0.f, -10.f, 0.f), "perspectiva: centro da vista dentro (frustum_cull)");
    Check(!tr::sphereInFrustum(rf, 0.f, 0.f, 5.f, 0.f), "perspectiva: atras da camera fora (frustum_cull)");
    Check(!tr::sphereInFrustum(rf, 0.f, 0.f, -150.f, 0.f), "perspectiva: alem do far fora (frustum_cull)");

    // Camera deslocada olhando em +X
    const Mat4 vpMoved = cam.projection(100.f, 100.f, false) * Mat4::lookAt({10.f, 2.f, 3.f}, {11.f, 2.f, 3.f}, {0.f, 1.f, 0.f});
    const Frustum mfMoved = Frustum::fromViewProj(vpMoved);
    Check(mfMoved.intersectsSphere({20.f, 2.f, 3.f}, 0.f), "lookAt deslocado: ponto a frente dentro");
    Check(!mfMoved.intersectsSphere({5.f, 2.f, 3.f}, 0.f), "lookAt deslocado: ponto atras fora");
  }

  // 2) Reversed-Z: perto = 1.0, longe = 0.0 (perspectiva e ortografica) e frustum consistente
  {
    const float nearZ = 0.25f;
    const float farZ = 200.f;

    const Mat4 pRev = Mat4::perspectiveReversedZ(1.0f, 16.f / 9.f, nearZ, farZ);
    const Vec3 pNear = pRev.transformPoint({0.f, 0.f, -nearZ});
    const Vec3 pFar = pRev.transformPoint({0.f, 0.f, -farZ});
    const Vec3 pMid = pRev.transformPoint({0.f, 0.f, -10.f});
    Check(Near(pNear.z, 1.f), "perspectiveReversedZ: plano near mapeia para z = 1");
    Check(Near(pFar.z, 0.f), "perspectiveReversedZ: plano far mapeia para z = 0");
    Check(pMid.z > 0.f && pMid.z < 1.f, "perspectiveReversedZ: ponto intermediario fica em (0, 1)");

    const Mat4 oRev = Mat4::orthoReversedZ(-10.f, 10.f, -5.f, 5.f, nearZ, farZ);
    const Vec3 oNear = oRev.transformPoint({0.f, 0.f, -nearZ});
    const Vec3 oFar = oRev.transformPoint({0.f, 0.f, -farZ});
    Check(Near(oNear.z, 1.f), "orthoReversedZ: plano near mapeia para z = 1");
    Check(Near(oFar.z, 0.f), "orthoReversedZ: plano far mapeia para z = 0");

    Camera cam;
    cam.eye = {0.f, 0.f, 0.f};
    cam.target = {0.f, 0.f, -1.f};
    cam.nearZ = nearZ;
    cam.farZ = farZ;
    const Mat4 vpRev = cam.projection(800.f, 600.f, true) * Mat4::lookAt(cam.eye, cam.target, cam.up);
    const Frustum fRev = Frustum::fromViewProj(vpRev);
    const tr::Frustum rfRev = tr::frustumFromViewProj(vpRev.m, true);
    Check(fRev.intersectsSphere({0.f, 0.f, -10.f}, 0.f) && tr::sphereInFrustum(rfRev, 0.f, 0.f, -10.f, 0.f),
          "reversed-Z frustum: centro dentro");
    Check(!fRev.intersectsSphere({0.f, 0.f, 5.f}, 0.f) && !tr::sphereInFrustum(rfRev, 0.f, 0.f, 5.f, 0.f),
          "reversed-Z frustum: atras da camera fora");
    Check(!fRev.intersectsSphere({0.f, 0.f, -250.f}, 0.f) && !tr::sphereInFrustum(rfRev, 0.f, 0.f, -250.f, 0.f),
          "reversed-Z frustum: alem do far fora");
  }

  // 3) Planos de camera ortografica (Camera::projection com ortho=true)
  {
    Camera cam;
    cam.eye = {0.f, 0.f, 0.f};
    cam.target = {0.f, 0.f, -1.f};
    cam.up = {0.f, 1.f, 0.f};
    cam.ortho = true;
    cam.orthoHeight = 10.f;  // halfH = 5, halfW = 5 * (800/600) = 6.6667
    cam.fovY = 1.2f;         // perspectiva com esse fov aceitaria x=7.5 em z=-40; ortho precisa rejeitar
    cam.nearZ = 0.5f;
    cam.farZ = 50.f;

    const Mat4 vpOrtho = cam.projection(800.f, 600.f, false) * Mat4::lookAt(cam.eye, cam.target, cam.up);
    const Frustum mf = Frustum::fromViewProj(vpOrtho);
    const tr::Frustum rf = tr::frustumFromViewProj(vpOrtho.m, true);

    Check(mf.intersectsSphere({0.f, 0.f, -10.f}, 0.f) && tr::sphereInFrustum(rf, 0.f, 0.f, -10.f, 0.f),
          "ortho: centro dentro");
    Check(mf.intersectsSphere({6.0f, 4.5f, -40.f}, 0.f) && tr::sphereInFrustum(rf, 6.0f, 4.5f, -40.f, 0.f),
          "ortho: canto interno da caixa visivel dentro");
    Check(!mf.intersectsSphere({7.5f, 0.f, -40.f}, 0.f) && !tr::sphereInFrustum(rf, 7.5f, 0.f, -40.f, 0.f),
          "ortho: fora da largura ortografica (x=7.5) rejeitado mesmo distante");
    Check(!mf.intersectsSphere({0.f, 5.5f, -40.f}, 0.f) && !tr::sphereInFrustum(rf, 0.f, 5.5f, -40.f, 0.f),
          "ortho: fora da altura ortografica (y=5.5) rejeitado");
    Check(!mf.intersectsSphere({0.f, 0.f, 2.f}, 0.f) && !tr::sphereInFrustum(rf, 0.f, 0.f, 2.f, 0.f),
          "ortho: atras da camera fora");
    Check(!mf.intersectsSphere({0.f, 0.f, -60.f}, 0.f) && !tr::sphereInFrustum(rf, 0.f, 0.f, -60.f, 0.f),
          "ortho: alem do far fora");

    // Normais e distancias dos planos laterais ortograficos (halfW = 20/3)
    const float halfW = 5.f * (800.f / 600.f);
    Check(Near(mf.p[0].n.x, 1.f) && Near(mf.p[0].d, halfW, 1e-3f), "ortho: plano esquerdo n=(1,0,0), d=halfW");
    Check(Near(mf.p[1].n.x, -1.f) && Near(mf.p[1].d, halfW, 1e-3f), "ortho: plano direito n=(-1,0,0), d=halfW");
    Check(Near(mf.p[2].n.y, 1.f) && Near(mf.p[2].d, 5.f, 1e-3f), "ortho: plano inferior n=(0,1,0), d=halfH");
    Check(Near(mf.p[3].n.y, -1.f) && Near(mf.p[3].d, 5.f, 1e-3f), "ortho: plano superior n=(0,-1,0), d=halfH");
  }

  // 4) Matriz normal / winding no SoftRenderer com escala negativa (sinal do determinante)
  {
    const Mat4 mPos = Mat4::identity();
    const Mat4 mDoubleNeg = Mat4::scale({-1.f, -1.f, 1.f});
    const Mat4 mMirrorX = Mat4::scale({-1.f, 1.f, 1.f});
    Check(Det3(mPos) > 0.f && Det3(mDoubleNeg) > 0.f, "escala identidade e dupla-negativa tem determinante positivo");
    Check(Det3(mMirrorX) < 0.f, "escala negativa em um eixo tem determinante negativo");

    // Triangulo frontal no plano XY (normal +Z, anti-horario visto de +Z)
    Mesh tri;
    tri.pos = {{-1.f, -1.f, 0.f}, {1.f, -1.f, 0.f}, {0.f, 1.f, 0.f}};
    tri.normal = {{0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}};
    tri.idx = {0, 1, 2};

    Camera cam;
    cam.eye = {0.f, 0.f, 4.f};
    cam.target = {0.f, 0.f, 0.f};

    SoftRenderer sr(64, 64);
    sr.begin(cam, {0.f, 0.f, 0.f});
    sr.draw(tri, mPos, Material{});
    Check(sr.trianglesDrawn() == 1, "triangulo frontal visivel com escala positiva");

    sr.begin(cam, {0.f, 0.f, 0.f});
    sr.draw(tri, mDoubleNeg, Material{});
    Check(sr.trianglesDrawn() == 1, "triangulo frontal visivel com det > 0 (escala dupla-negativa)");

    sr.begin(cam, {0.f, 0.f, 0.f});
    sr.draw(tri, mMirrorX, Material{});
    Check(sr.trianglesDrawn() == 1,
          "triangulo frontal espelhado (det < 0) deve continuar visivel sem ser descartado pelo culling");

    // Cubo iluminado na frente da camera: espelhamento (det < 0) deve manter face frontal iluminada
    Light l;
    l.type = LightType::Point;
    l.position = {0.f, 0.f, 4.f};
    l.range = 20.f;
    l.intensity = 40.f;
    LightRig rig;
    const Mat4 view = Mat4::lookAt(cam.eye, cam.target, cam.up);
    const Mat4 proj = cam.projection(64.f, 64.f);
    rig.build({l}, {0.01f, 0.01f, 0.01f}, cam.eye, view, proj.m[0][0], proj.m[1][1], cam.nearZ, cam.farZ);

    auto centerRed = [&](const Mat4& world) {
      sr.begin(cam, {0.f, 0.f, 0.f});
      sr.setLighting(rig.frame());
      sr.draw(Mesh::cube(0.5f), world, Material{{0.9f, 0.1f, 0.1f}, 0.6f, 0.f});
      const u8* px = sr.pixels();
      return px[(32u * 64u + 32u) * 4u];
    };

    const u8 rPos = centerRed(mPos);
    const u8 rMirror = centerRed(mMirrorX);
    Check(rPos > 100, "cubo com escala positiva fica iluminado no centro");
    Check(rMirror > 100, "cubo com escala negativa (det < 0) mantem normal corrigida e face iluminada");
  }

  std::printf("%d/%d check(s) falharam\n", gFailures, gChecks);
  return gFailures == 0 ? 0 : 1;
}
