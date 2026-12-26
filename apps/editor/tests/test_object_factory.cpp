// Testes unitarios de ObjectFactory (Passo 1b do Processo 017): criacao de objetos e duplicate.
// Sem janela e sem GPU. Roda no ctest como Editor.ObjectFactory.
#include "editor_state.hpp"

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

}  // namespace

int main() {
  TestMakePrimitives();
  TestMakeSceneItems();
  TestDuplicateSubtree();
  std::printf("object factory: %d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
