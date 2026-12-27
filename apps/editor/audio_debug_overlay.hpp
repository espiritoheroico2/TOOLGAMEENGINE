#pragma once

// Overlay de depuracao de som na cena: alcances (minDistance/maxDistance), estado (tocando/parado/mudo) e ouvinte.
#include "editor_state.hpp"
#include "view_shapes.hpp"
#include "view_math.hpp"

#include <algorithm>
#include <cmath>

namespace editor::audio_debug_overlay {

namespace vm = editor::view_math;

inline void circleXZ(const vm::Projection& proj, tool::Vec3 c, float r, view::Color col, view::ShapeList& out) {
  if (r <= 0.f) return;
  constexpr int kSeg = 28;
  for (int i = 0; i < kSeg; ++i) {
    const float a0 = 6.2831853f * static_cast<float>(i) / kSeg;
    const float a1 = 6.2831853f * static_cast<float>(i + 1) / kSeg;
    const tool::Vec3 p0{c.x + std::cos(a0) * r, c.y, c.z + std::sin(a0) * r};
    const tool::Vec3 p1{c.x + std::cos(a1) * r, c.y, c.z + std::sin(a1) * r};
    vm::Point2 s0, s1;
    if (vm::project(proj, p0, s0) && vm::project(proj, p1, s1)) out.line({s0.x, s0.y}, {s1.x, s1.y}, 1.3f, col);
  }
}

inline view::Color sourceColor(const Editor& ed, const AudioSource& a) {
  if (a.volume <= 0.001f) return view::Rgba(140, 140, 150, 210);
  if (ed.audio.playing(a.voice)) return view::Rgba(90, 235, 130, 230);
  return view::Rgba(235, 200, 90, 210);
}

inline void drawListener(const Editor& ed, const vm::Projection& proj, view::ShapeList& out) {
  ed.scene.world().eachRead<CameraComp, Transform>([&](tool::Entity e, const CameraComp& c, const Transform&) {
    if (!c.soundEar) return;
    const tool::Camera cam = ed.cameraFor(e);
    const view::Color col = view::Rgba(90, 190, 255, 220);
    circleXZ(proj, cam.eye, 0.4f, col, out);
    const tool::Vec3 fwd = tool::normalize(cam.target - cam.eye);
    vm::Point2 a, b;
    if (vm::project(proj, cam.eye, a) && vm::project(proj, cam.eye + fwd * 1.2f, b)) {
      out.line({a.x, a.y}, {b.x, b.y}, 2.0f, col);
    }
  });
}

inline void draw(const Editor& ed, const vm::Projection& proj, view::ShapeList& out) {
  const auto& w = ed.scene.world();
  if (!ed.projSettings.audio.debugAudioSources) {
    w.eachRead<AudioSource, Transform>([&](tool::Entity e, const AudioSource& a, const Transform& t) {
      const tool::Vec3 p{t.pos[0], t.pos[1], t.pos[2]};
      const view::Color col = (e == ed.selected) ? view::Rgba(255, 230, 80) : view::Rgba(110, 210, 140);
      circleXZ(proj, p, 0.3f, col, out);
      if (e == ed.selected && a.spatial) {
        circleXZ(proj, p, a.minDistance, view::Rgba(110, 210, 140, 120), out);
        circleXZ(proj, p, a.maxDistance, view::Rgba(110, 210, 140, 60), out);
      }
    });
    return;
  }
  w.eachRead<AudioSource, Transform>([&](tool::Entity e, const AudioSource& a, const Transform& t) {
    const tool::Vec3 p{t.pos[0], t.pos[1], t.pos[2]};
    const view::Color col = sourceColor(ed, a);
    circleXZ(proj, p, 0.35f, col, out);
    if (a.spatial) {
      const std::uint8_t alphaMin = (e == ed.selected || ed.audio.playing(a.voice)) ? 190 : 120;
      const view::Color cMin{col.r, col.g, col.b, alphaMin};
      const view::Color cMax{col.r, col.g, col.b, 70};
      circleXZ(proj, p, a.minDistance, cMin, out);
      circleXZ(proj, p, a.maxDistance, cMax, out);
    }
  });
  drawListener(ed, proj, out);
}

} // namespace editor::audio_debug_overlay
