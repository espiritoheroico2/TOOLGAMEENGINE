// Testes unitarios de ObjectFactory (Passo 1b do Processo 017): criacao de objetos e duplicate.
// Sem janela e sem GPU. Roda no ctest como Editor.ObjectFactory.
#include "editor_state.hpp"
#include "object_factory.hpp"
#include "physics_link_comps.hpp"
#include "script_children.hpp"

#include <set>
#include <string>
#include <cstdio>
#include <cstring>

namespace {

int run = 0;
int failed = 0;

void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) {
    ++failed;
    std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr);
  }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

void TestMakePrimitives() {
  tool::Scene sc;
  const tool::Entity e = editor::ObjectFactory::make(sc, "Box", true);
  CHECK(sc.world().alive(e));
  CHECK(sc.world().has<editor::Transform>(e));
  CHECK(std::strcmp(sc.world().get<editor::Name>(e)->text, "Box") == 0);

  const tool::Entity m = editor::ObjectFactory::makeMesh(sc, "Cube", 0, 1.f, 2.f, 3.f);
  CHECK(sc.world().has<editor::MeshRenderer>(m));
  CHECK(sc.world().get<editor::Transform>(m)->pos[1] == 2.f);

  const tool::Entity sp = editor::ObjectFactory::makeSprite(sc, "Hero", 4.f, 5.f, 0.f);
  CHECK(sc.world().has<editor::SpriteRenderer>(sp));
  CHECK(sc.world().has<editor::MeshRenderer>(sp));
}

void TestMakeSceneItems() {
  tool::Scene sc;
  const tool::Entity cam = editor::ObjectFactory::makeCamera(sc, true);
  CHECK(sc.world().has<editor::CameraComp>(cam));
  CHECK(sc.world().get<editor::CameraComp>(cam)->soundEar);

  int ears = 0;
  sc.world().eachRead<editor::Parent>([&](tool::Entity e, const editor::Parent& p) {
    if (p.e == cam && std::strcmp(sc.world().get<editor::Name>(e)->text, "Audio Listener") == 0) ++ears;
  });
  CHECK(ears == 1);

  const tool::Entity cam2d = editor::ObjectFactory::makeCamera2D(sc);
  CHECK(sc.world().get<editor::CameraComp>(cam2d)->ortho2D);
  CHECK(sc.world().has<editor::CanvasComp>(editor::ObjectFactory::makeCanvas(sc)));
  CHECK(sc.world().has<editor::GlobalLight>(editor::ObjectFactory::makeGlobalLight(sc)));
  CHECK(sc.world().has<editor::LightComp>(editor::ObjectFactory::makePointLight(sc)));

  const tool::Entity aud = editor::ObjectFactory::makeAudio(sc, "Sounds/boom.wav");
  CHECK(sc.world().has<editor::AudioSource>(aud));
  CHECK(std::strcmp(sc.world().get<editor::Name>(aud)->text, "boom") == 0);
}

void TestDuplicateSubtree() {
  editor::Editor ed;
  const tool::Entity parent = ed.makeMesh("Parent", 0, 1.f, 0.f, 0.f);
  const tool::Entity child = ed.make("Child");
  ed.setParent(child, parent, false);

  const tool::Entity copy = editor::ObjectFactory::duplicate(ed, parent, true);
  CHECK(ed.scene.world().alive(copy) && copy != parent);
  CHECK(ed.scene.world().get<editor::Transform>(copy)->pos[0] == 1.5f);
  int copiedChildren = 0;
  ed.scene.world().eachRead<editor::Parent>([&](tool::Entity, const editor::Parent& p) {
    if (p.e == copy) ++copiedChildren;
  });
  CHECK(copiedChildren == 1);

  const tool::Entity em = ed.make("EM");
  ed.scene.world().add<editor::EntityManagerTag>(em, editor::EntityManagerTag{});
  CHECK(editor::ObjectFactory::duplicate(ed, em, true) == em);
}

// No Play, centenas de copias seguidas: nomes sempre diferentes e o indice lido uma vez so.
void TestPlayCopyNames() {
  editor::Editor ed;
  const tool::Entity mold = ed.makeMesh("Zombie", 0, 0.f, 0.f, 0.f);
  ed.setParent(ed.make("Arm"), mold, false);
  ed.playing = true;
  for (int i = 0; i < 300; ++i) {
    const tool::Entity c = editor::ObjectFactory::duplicate(ed, mold, true);
    if (i % 3 == 0) ed.destroy(c);
  }
  std::set<std::string> seen;
  int total = 0;
  ed.scene.world().eachRead<editor::Name>([&](tool::Entity, const editor::Name& n) { ++total; seen.insert(n.text); });
  CHECK(total == 402 && seen.size() == 202 && seen.count("Arm") == 1);   // um nome por copia; as partes guardam o delas
  ed.playing = false;

  tool::World w;
  editor::NameIndex names;
  names.keep(w);
  CHECK(names.take("Cube") == "Cube" && names.take("Cube") == "Cube(1)" && names.take("Cube(1)") == "Cube(2)");
  names.keep(w);
  CHECK(names.take("Cube") == "Cube(3)");
  tool::World other;
  names.keep(other);
  CHECK(names.take("Cube") == "Cube");
}

// Boneco com junta e ragdoll: a copia aponta para as partes dela, no jogo (nomes iguais) e no editor (nomes novos).
void TestCopyPointsToItsOwnParts() {
  for (const bool playing : {true, false}) {
    editor::Editor ed;
    tool::World& w = ed.scene.world();
    const tool::Entity mold = ed.makeMesh("Zombie", 0, 0.f, 0.f, 0.f), chest = ed.make("Chest"), arm = ed.make("Arm");
    ed.setParent(chest, mold, false);
    ed.setParent(arm, chest, false);
    std::snprintf(w.add<editor::JointComp>(arm).target, 40, "Chest");
    auto& doll = w.add<editor::RagdollComp>(mold);
    doll.members.resize(2);
    std::snprintf(doll.members[0].name, 40, "Chest");
    std::snprintf(doll.members[1].name, 40, "Arm");
    ed.playing = playing;
    editor::ScriptChildren parts;
    const auto pick = [&](tool::Entity owner, const char* name) {
      return ed.findByName(parts.find(ed, editor::scriptRefOf(owner.index, owner.generation), name));
    };
    std::vector<tool::Entity> copies;
    for (int i = 0; i < 3; ++i) copies.push_back(editor::ObjectFactory::duplicate(ed, mold, true));
    for (const tool::Entity c : copies) {
      const auto* d = std::as_const(w).get<editor::RagdollComp>(c);
      const tool::Entity myChest = pick(c, d->members[0].name), myArm = pick(c, d->members[1].name);
      CHECK(w.alive(myChest) && w.alive(myArm) && myChest != chest && myArm != arm);
      CHECK(w.alive(myArm) && ed.parentOf(myArm) == myChest && ed.parentOf(myChest) == c);
      CHECK(w.alive(myArm) && ed.findByName(std::as_const(w).get<editor::JointComp>(myArm)->target) == myChest);
    }
    CHECK(std::string(std::as_const(w).get<editor::JointComp>(arm)->target) == "Chest");   // o molde nao muda
    if (playing) {
      const auto before = parts.walks();
      for (int i = 0; i < 100; ++i) (void)pick(copies[1], "Arm");
      CHECK(parts.walks() == before);                  // achado uma vez, os outros quadros so conferem
      CHECK(!w.alive(pick(copies[1], "Leg")));
      ed.setParent(pick(copies[1], "Arm"), {}, false);
      CHECK(!w.alive(pick(copies[1], "Arm")));          // saiu do dono: nao e mais parte dele
    }
    ed.playing = false;
  }
}

}  // namespace

int main() {
  TestMakePrimitives();
  TestMakeSceneItems();
  TestDuplicateSubtree();
  TestPlayCopyNames();
  TestCopyPointsToItsOwnParts();
  std::printf("object factory: %d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
