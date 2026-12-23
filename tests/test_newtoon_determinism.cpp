// Lei 75: o mesmo estado inicial da o mesmo resultado, bit a bit, com qualquer numero de threads.
// 600 corpos bastam para passar pelos caminhos paralelos (BVH, contatos e solver por cores).
#include "test.hpp"
#include "tool/core/parallel.hpp"
#include "tool/physics/newtoon.hpp"
#include "tool/physics/newtoon_modules.hpp"

#include <cstring>
#include <vector>

using namespace Newtoon;

namespace {

std::vector<float> runPile(size_t threads, float nudge = 0.f) {
  tool::ParallelPool::get().setMaxActiveThreads(threads);
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;
  auto add = [&](Vec3 p, ShapeType s, Vec3 ext, float mass) {
    Transform tr; tr.position = p;
    Collider co; co.type = s; co.extents = ext; co.radius = 0.5f;
    Rigidbody rb; SetMassFromShape(rb, co, mass);
    t.push_back(tr); r.push_back(rb); c.push_back(co);
  };
  add({0, -0.5f, 0}, ShapeType::Box, {40, 0.5f, 40}, 0.f);
  for (int i = 0; i < 600; ++i) {
    // Deslocamento por indice: sem ele a pilha cai reta e quase nao ha contato lateral.
    const float dx = static_cast<float>((i * 37) % 11) * 0.02f, dz = static_cast<float>((i * 53) % 13) * 0.02f;
    add({static_cast<float>(i % 10) * 1.05f - 5.f + dx + (i == 300 ? nudge : 0.f), 1.f + static_cast<float>(i / 100) * 1.1f, static_cast<float>((i / 10) % 10) * 1.05f - 5.f + dz},
        i % 2 ? ShapeType::Sphere : ShapeType::Box, {0.5f, 0.5f, 0.5f}, 1.f);
  }
  for (int i = 0; i < 180; ++i) w.Simulate(t, r, c, 1.f / 60.f);
  tool::ParallelPool::get().setMaxActiveThreads(0);
  std::vector<float> out;
  for (const Transform& x : t) out.insert(out.end(), {x.position.x, x.position.y, x.position.z, x.rotation.x, x.rotation.y, x.rotation.z, x.rotation.w});
  return out;
}

bool sameBits(const std::vector<float>& a, const std::vector<float>& b) {
  return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

}  // namespace

TEST(newtoon_same_input_same_result) {
  const auto base = runPile(0);
  CHECK(sameBits(base, runPile(0)));
  CHECK(!sameBits(base, runPile(0, 0.01f)));   // o teste enxerga diferenca quando ela existe
}

TEST(newtoon_result_does_not_depend_on_thread_count) {
  const auto one = runPile(1);
  CHECK(sameBits(one, runPile(3)));
  CHECK(sameBits(one, runPile(0)));
}
