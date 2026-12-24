// view_physics_links.hpp - desenho na Scene das juntas (ancora, eixo e linha ate o alvo) e das rodas (circulo e curso da mola).
#pragma once
#include "view_overlays.hpp"

namespace editor::view_overlays {

inline void buildPhysicsLinks(Editor& ed, const vm::Projection& proj, view::ShapeList& out) {
  tool::World& w = ed.scene.world();
  const bool all = ed.sceneInfo.physics.drawColliders;
  const auto point = [](const tool::Mat4& m, tool::Vec3 p) {
    const tool::Vec4 v = m.mul({p.x, p.y, p.z, 1.f});
    return tool::Vec3{v.x, v.y, v.z};
  };
  const auto axisOf = [](const tool::Mat4& m, tool::Vec3 d) {
    const tool::Vec4 v = m.mul({d.x, d.y, d.z, 0.f});
    return tool::normalize(tool::Vec3{v.x, v.y, v.z});
  };
  const auto circle = [&](tool::Vec3 c, tool::Vec3 u, tool::Vec3 v, float r, view::Color col) {
    constexpr int kSides = 24;
    tool::Vec3 prev = c + u * r;
    for (int i = 1; i <= kSides; ++i) {
      const float a = 6.2831853f * static_cast<float>(i) / kSides;
      const tool::Vec3 cur = c + u * (r * std::cos(a)) + v * (r * std::sin(a));
      axisSeg(proj, prev, cur, col, 1.5f, out);
      prev = cur;
    }
  };
  // No Play a ancora escrita no componente anda com o objeto: continua sendo o ponto preso.
  w.eachRead<JointComp>([&](tool::Entity e, const JointComp& j) {
    const bool chosen = e == ed.selected;
    if (w.has<Inactive>(e) || (!all && !chosen)) return;
    const view::Color col = chosen ? view::Rgba(255, 200, 60, 255) : view::Rgba(255, 150, 60, 190);
    const tool::Mat4 m = ed.worldMat(e);
    const tool::Vec3 a = point(m, {j.anchor[0], j.anchor[1], j.anchor[2]});
    axisSeg(proj, ed.worldPos(e), a, col, 1.5f, out);
    const tool::Entity t = chosen && j.target[0] ? ed.findByName(j.target) : tool::Entity{};
    if (w.alive(t)) axisSeg(proj, a, ed.worldPos(t), col, 1.5f, out);
    if (j.type != 0) {
      const tool::Vec3 d = axisOf(m, {j.axis[0], j.axis[1], j.axis[2]}) * 0.35f;
      axisSeg(proj, a - d, a + d, view::Rgba(90, 220, 255, 230), 2.f, out);
    }
    vm::Pixel s{};
    if (proj.point(a, s)) out.circleFilled(s, 4.f, col);
  });
  w.eachRead<WheelComp, Transform>([&](tool::Entity e, const WheelComp& wheel, const Transform&) {
    const bool chosen = e == ed.selected;
    if (w.has<Inactive>(e) || (!all && !chosen)) return;
    tool::Entity car = ed.parentOf(e);
    for (int depth = 0; depth < 32 && w.alive(car) && !w.has<VehicleEngineComp>(car); ++depth) car = ed.parentOf(car);
    if (!w.alive(car)) return;   // no Play a roda ja esta solta do carro
    float pos[3], rot[3], size[3];
    decomposeTRS(ed.worldMat(e), pos, rot, size);
    const tool::Mat4 m = ed.worldMat(car);
    const tool::Vec3 c{pos[0], pos[1], pos[2]}, up = axisOf(m, {0.f, 1.f, 0.f});
    const float r = wheel.radius > 0.f ? wheel.radius : 0.5f * std::max({size[0], size[1], size[2]});
    const view::Color col = chosen ? view::Rgba(255, 200, 60, 255) : view::Rgba(110, 230, 120, 210);
    circle(c, up, axisOf(m, {0.f, 0.f, -1.f}), r, col);
    axisSeg(proj, c, c + up * wheel.suspension, col, 2.f, out);
  });
}

}  // namespace editor::view_overlays
