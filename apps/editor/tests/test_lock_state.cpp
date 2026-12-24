// Cadeado herdado (lock_state.hpp): filho e neto de um objeto trancado estao trancados; destrancar o pai devolve cada
// um ao proprio estado. Sem janela. Roda no ctest como Editor.LockState.
#include "lock_state.hpp"

#include <chrono>
#include <cstdio>
#include <vector>

namespace {

int run = 0;
int failed = 0;

void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

using editor::isLocked;
using editor::Locked;
using editor::lockSource;
using editor::LockSource;
using editor::Parent;

tool::Entity Child(tool::World& w, tool::Entity parent) {
  const tool::Entity e = w.create();
  w.add<Parent>(e, Parent{parent});
  return e;
}

void TestChildrenInheritTheLock() {
  tool::World w;
  const tool::Entity car = w.create(), door = Child(w, car), handle = Child(w, door), other = w.create();
  CHECK(!isLocked(w, car) && !isLocked(w, door) && !isLocked(w, handle));
  w.add<Locked>(car, Locked{});
  CHECK(lockSource(w, car) == LockSource::Own);
  CHECK(lockSource(w, door) == LockSource::Parent && lockSource(w, handle) == LockSource::Parent);
  CHECK(!isLocked(w, other));
}

void TestUnlockingTheParentRestoresEachChild() {
  tool::World w;
  const tool::Entity car = w.create(), door = Child(w, car), handle = Child(w, door);
  w.add<Locked>(handle, Locked{});   // ja estava trancada antes do pai
  w.add<Locked>(car, Locked{});
  CHECK(lockSource(w, handle) == LockSource::Own);
  w.remove<Locked>(car);
  CHECK(!isLocked(w, car) && !isLocked(w, door));
  CHECK(isLocked(w, handle));
}

void TestDeadParentAndCycleDoNotHang() {
  tool::World w;
  const tool::Entity a = w.create(), b = Child(w, a), c = w.create();
  w.add<Locked>(c, Locked{});   // ha cadeado na cena: a pergunta sobe a arvore
  w.add<Parent>(a, Parent{b});
  CHECK(!isLocked(w, a) && !isLocked(w, b));   // ciclo a <-> b: para no limite
  const tool::Entity p = w.create(), kid = Child(w, p);
  w.destroy(p);
  CHECK(!isLocked(w, kid) && !isLocked(w, p));
}

void TestAskingDoesNotTouchTheVersions() {
  tool::World w;
  const tool::Entity car = w.create(), door = Child(w, car);
  w.add<Locked>(car, Locked{});
  const auto locks = w.epochOf<Locked>(), parents = w.epochOf<Parent>();
  CHECK(isLocked(w, door));
  CHECK(w.epochOf<Locked>() == locks && w.epochOf<Parent>() == parents);
}

// 10 mil objetos em grupos de 10 niveis, todos sob um pai trancado: o custo inteiro sai no log.
void TestTenThousandObjects() {
  tool::World w;
  const tool::Entity root = w.create();
  w.add<Locked>(root, Locked{});
  std::vector<tool::Entity> all;
  for (int g = 0; g < 1000; ++g) {
    tool::Entity up = root;
    for (int d = 0; d < 10; ++d) { up = Child(w, up); all.push_back(up); }
  }
  const auto t0 = std::chrono::steady_clock::now();
  int locked = 0;
  for (const tool::Entity e : all) locked += isLocked(w, e) ? 1 : 0;
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  CHECK(locked == 10000);
  std::printf("lock state: 10000 objects in %.3f ms\n", ms);
}

}  // namespace

int main() {
  TestChildrenInheritTheLock();
  TestUnlockingTheParentRestoresEachChild();
  TestDeadParentAndCycleDoNotHang();
  TestAskingDoesNotTouchTheVersions();
  TestTenThousandObjects();
  std::printf("lock state: %d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
