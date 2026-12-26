// Eixos travados na cena: ida e volta, cena antiga e nomes invalidos.
#include "physics_axes.hpp"

#include <cstdio>

namespace pa = editor::physics_axes;

int main() {
  int bad = 0;
  const auto check = [&](bool ok, const char* what) { std::printf("[%s] %s\n", ok ? " OK " : "FAIL", what); bad += !ok; };
  bool same = true;
  for (int v = 0; v < 64; ++v) {
    tool::Json o = tool::Json::object();
    o.set("lockedAxes", pa::toText(static_cast<std::uint8_t>(v)));
    same = same && pa::read(o, pa::kAll3D) == v && pa::read(o, pa::kAll2D) == (v & pa::kAll2D);
  }
  check(same, "axis_locks_round_trip");
  tool::Json old = tool::Json::object();
  check(pa::read(old, pa::kAll3D) == 0, "cena sem o campo nao trava nada");
  old.set("freezeRotation", true);
  check(pa::read(old, pa::kAll3D) == Newtoon::kLockRotation && pa::read(old, pa::kAll2D) == Newtoon::kLockRotationZ, "old_scene_freeze_reads_as_all_axes");
  old.set("lockedAxes", std::string());
  check(pa::read(old, pa::kAll3D) == 0, "o campo novo vale mais que o antigo");
  check(pa::fromText("rotationY,nada,,positionX", pa::kAll3D) == (Newtoon::kLockRotationY | Newtoon::kLockPositionX), "nome desconhecido e ignorado");
  std::printf("%d falha(s)\n", bad);
  return bad ? 1 : 0;
}
