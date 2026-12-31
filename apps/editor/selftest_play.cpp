// Autoteste do editor (selftest.hpp), parte: fisica, Tools, Play e Stop, hierarquia, Shader Nodes e particulas.
#include "script_check.hpp"
#include "selftest_context.hpp"
#include "hierarchy_text_scale.hpp"
#include "mesh_edit.hpp"
#include "inspector_panel.hpp"
#include "console_commands.hpp"
#include "shader_graph.hpp"
#include "shader_bake.hpp"
#include "fluid_mechanics.hpp"
#include "sss_prismatic.hpp"
#include "fx.hpp"
#include "fx_particles.hpp"
#include "viewport_tools.hpp"
#include "view_overlays.hpp"
#include "canvas_elems_model.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "ntbc_import.hpp"
#include "help_content.hpp"
#include "script_complete.hpp"
#include "narrative_model.hpp"
#include "export.hpp"
#include "selftest_gi_measure.hpp"
#include "selftest_physics_links.hpp"
#include "selftest_scripts.hpp"
#include "selftest_script_targets.hpp"
#include "selftest_editor_usability.hpp"
#include "selftest_fullscreen.hpp"
#include "selftest_sprite_play.hpp"
#include "selftest_play_queries.hpp"
#include "selftest_scene_flow.hpp"
#include "selftest_game_2d.hpp"
#include "selftest_input_actions.hpp"
#include "selftest_layer_spotlight.hpp"
#include "selftest_scene_organize.hpp"
#include "selftest_scene_layers.hpp"
#include "selftest_mcp_scene.hpp"
#include "selftest_mcp_assets.hpp"
#include <algorithm>

namespace editor {

void selfTestPlay(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;

  // ---- fisica Newtoon + Tools + Input Map no Play
  { float r[3] = {25.f, -40.f, 70.f}, back[3]; const Newtoon::Quat q = eulerToQuat(r); quatToEuler(q, back);
    check(std::fabs(back[0] - r[0]) < 0.01f && std::fabs(back[1] - r[1]) < 0.01f && std::fabs(back[2] - r[2]) < 0.01f, "euler <-> quaternion round trip");
    Transform tt; tt.rot[0] = r[0]; tt.rot[1] = r[1]; tt.rot[2] = r[2]; const tool::Vec3 f = forwardOf(tt); const Newtoon::Vec3 gq = q.Rotate({0, 0, -1});
    check(std::fabs(f.x - gq.x) < 1e-3f && std::fabs(f.y - gq.y) < 1e-3f && std::fabs(f.z - gq.z) < 1e-3f, "physics rotation matches the editor's rotation convention"); }
  { auto& w = ed.scene.world();
    tool::Entity ground = ed.makeMesh("PGround", 2, 0, 0, 0); w.get<Transform>(ground)->scale[0] = w.get<Transform>(ground)->scale[2] = 20.f; { PhysicsComp pc; pc.body = 0; w.add<PhysicsComp>(ground, pc); }
    tool::Entity cube = ed.makeMesh("PCube", 0, 6.f, 3.f, 0); { PhysicsComp pc; w.add<PhysicsComp>(cube, pc); ToolsComp tl; tl.count = 1; tl.items[0].kind = static_cast<int>(ToolKind::Jump); std::snprintf(tl.items[0].action, sizeof tl.items[0].action, "jump"); tl.items[0].a = 2.f; w.add<ToolsComp>(cube, tl); }
    tool::Entity side = ed.makeMesh("PSide", 0, 5.f, 8.f, 0); { PhysicsComp pc; pc.overrideGravity = true; pc.gravity[0] = 4.f; pc.gravity[1] = 0.f; w.add<PhysicsComp>(side, pc); }
    tool::Entity bomb = ed.makeMesh("PBomb", 1, -5.f, 2.f, 0); { PhysicsComp pc; w.add<PhysicsComp>(bomb, pc); ToolsComp tl; tl.count = 1; tl.items[0].kind = static_cast<int>(ToolKind::OnCollision); tl.items[0].mode = 2; w.add<ToolsComp>(bomb, tl); }
    ed.sceneInfo.physics.gravity[1] = -9.81f; ed.injectInput = true;
    ed.startPlay();
    auto yOf = [&](const char* nm) { float y = -99; ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == nm) y = ed.scene.world().get<Transform>(e)->pos[1]; }); return y; };
    auto xOf = [&](const char* nm) { float x = -99; ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == nm) x = ed.scene.world().get<Transform>(e)->pos[0]; }); return x; };
    for (int i = 0; i < 150; ++i) ed.stepPlay(1.f / 60.f);
    check(std::fabs(yOf("PCube") - 0.5f) < 0.05f, "dynamic cube falls and rests on the static ground (Play)");
    check(xOf("PSide") > 8.f && std::fabs(yOf("PSide") - 8.f) < 0.01f, "vector physics: object falls sideways, ignoring world gravity");
    bool bombGone = true; ed.scene.world().each<Name>([&](tool::Entity, Name& n) { if (std::string(n.text) == "PBomb") bombGone = false; });
    check(bombGone, "OnCollision tool (destroy self) removed the object");
    float maxY = 0; ed.rawInput.keys[44] = true; ed.stepPlay(1.f / 60.f); ed.rawInput.keys[44] = false;       // Space = jump (Input Map padrao)
    for (int i = 0; i < 40; ++i) { ed.stepPlay(1.f / 60.f); maxY = std::max(maxY, yOf("PCube")); }
    check(maxY > 1.9f && maxY < 3.0f, "Jump tool: Space makes the cube jump ~2 m using the Input Map");
        ed.stopPlay();
    check(std::fabs(yOf("PCube") - 3.f) < 1e-4f && yOf("PBomb") > 0.f, "stopping Play restores the scene (positions and deleted objects)");
    ed.injectInput = false; }
  // --- Corpo rigido 2D (RigidBody2DComp, Escopo A): uma caixa solta cai sobre um chao 2D estatico (massa 0) e para
  // em cima dele; o Stop devolve a posicao original (o Play mexe nos Transforms, o snapshot desfaz).
  { auto& w = ed.scene.world();
    tool::Entity chao = ed.makeMesh("Chao2D", 0, 0.f, 0.f, 0.f);
    { RigidBody2DComp rc; rc.mass = 0.f; rc.halfExtents[0] = 5.f; rc.halfExtents[1] = 0.5f; w.add<RigidBody2DComp>(chao, rc); }
    tool::Entity caixa = ed.makeMesh("Caixa2D", 0, 0.f, 3.f, 0.f);
    { RigidBody2DComp rc; rc.mass = 1.f; rc.halfExtents[0] = 0.5f; rc.halfExtents[1] = 0.5f; w.add<RigidBody2DComp>(caixa, rc); }
    ed.injectInput = true;
    ed.startPlay();
    auto yOfE = [&](tool::Entity e) { return w.get<Transform>(e)->pos[1]; };
    for (int i = 0; i < 180; ++i) ed.stepPlay(1.f / 60.f);
    check(yOfE(caixa) < 2.f && std::fabs(yOfE(caixa) - 1.f) < 0.1f, "2D rigidbody: box falls and rests on the static 2D ground (Play)");
    check(std::fabs(yOfE(chao)) < 1e-4f, "2D rigidbody: static ground (mass 0) does not move");
    ed.stopPlay();   // o Stop recria as entidades a partir do snapshot: a caixa e procurada pelo nome
    float yDepois = -99.f;
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "Caixa2D") yDepois = ed.scene.world().get<Transform>(e)->pos[1]; });
    check(std::fabs(yDepois - 3.f) < 1e-4f, "2D rigidbody: stopping Play restores the box position");
    ed.injectInput = false; }
  { // Escopo B: duplicar um objeto com corpo 2D copia os valores do componente (cloneEntity).
    auto& w = ed.scene.world();
    const tool::Entity orig = ed.makeMesh("Dup2D", 0, 0.f, 0.f, 0.f);
    { RigidBody2DComp rc; rc.mass = 2.f; rc.halfExtents[0] = 1.f; rc.halfExtents[1] = 2.f; rc.shape = 1; rc.radius = 0.75f; w.add<RigidBody2DComp>(orig, rc); }
    const tool::Entity cp = ed.duplicate(orig);
    const RigidBody2DComp* c2 = ed.scene.world().alive(cp) ? ed.scene.world().get<RigidBody2DComp>(cp) : nullptr;
    check(c2 && c2->mass == 2.f && c2->halfExtents[1] == 2.f && c2->shape == 1 && c2->radius == 0.75f, "2D rigidbody: duplicate keeps the component values");
  }
  { // Animator (Onda 6b): .toolanim -> parametros no componente -> JSON da cena -> Play move o Transform -> Stop restaura.
    namespace A = tool::anim;
    auto& w = ed.scene.world();
    A::Graph g; g.params.push_back({"go", A::ParamType::Float, 0.f});
    A::Clip c; c.name = "mv"; A::Track tr; tr.prop = g.propIndex("pos.x"); tr.keys = {{0.f, 0.f, A::Interp::Linear}, {1.f, 10.f, A::Interp::Linear}};
    c.tracks.push_back(tr); c.updateLength(); g.clips.push_back(c); g.states.push_back({"S", 0, -1, 1.f});
    const std::string rel = "Assets/anim_selftest.toolanim";
    ed.project.ensure(); writeTextFile(ed.project.resolve(rel), A::toText(g));
    const tool::Entity an = ed.makeMesh("AnimSelf", 0, 0.f, 0.f, 0.f);
    { AnimatorComp ac; ser::copyStr(ac.graph, sizeof ac.graph, rel); w.add<AnimatorComp>(an, ac); }
    const auto gp = ed.animGraph(rel);
    AnimatorComp* ap = w.get<AnimatorComp>(an);
    check(gp && animplay::syncParams(*ap, *gp) && ap->params.size() == 1 && std::string(ap->params[0].name) == "go", "animator: parameters of the .toolanim appear in the component");
    check(!animplay::syncParams(*ap, *gp), "animator: syncing again changes nothing");
    ap->params[0].value = 0.5f;
    const UndoState st = ed.captureState(); ed.restoreState(st);   // JSON da cena: salva e recarrega o componente
    tool::Entity an2{};
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "AnimSelf") an2 = e; });
    const AnimatorComp* a2 = ed.scene.world().alive(an2) ? ed.scene.world().get<AnimatorComp>(an2) : nullptr;
    check(a2 && rel == a2->graph && a2->params.size() == 1 && a2->params[0].value == 0.5f, "animator: component survives the scene JSON round trip");
    ed.injectInput = true; ed.startPlay();
    for (int i = 0; i < 30; ++i) ed.tick(1.0 / 60.0);
    const float x = ed.scene.world().get<Transform>(an2)->pos[0];
    check(std::fabs(x - 5.f) < 0.3f, "animator: Play moves pos.x along the clip (0.5 s of a 0..10 in 1 s track)");
    ed.stopPlay(); ed.injectInput = false;
    tool::Entity an3{};
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "AnimSelf") an3 = e; });
    check(ed.scene.world().alive(an3) && std::fabs(ed.scene.world().get<Transform>(an3)->pos[0]) < 1e-4f, "animator: Stop restores the original position");
    // pose -> Transform: NaN = nao animado (mantem), nomes desconhecidos ficam de fora
    std::vector<signed char> map{animplay::slotOf("rot.y"), animplay::slotOf("scale.z"), animplay::slotOf("hp")};
    Transform t; t.rot[1] = 1.f; t.scale[2] = 1.f;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(animplay::applyPose(map, {90.f, nan, 7.f}, t) && t.rot[1] == 90.f && t.scale[2] == 1.f && animplay::slotOf("hp") == -1, "animator: pose writes only animated Transform fields");
    check(!animplay::applyPose(map, {90.f, nan, 7.f}, t), "animator: unchanged pose reports no change");
  }
  { // Rig (Onda 7b): .toolrig -> RigComp -> JSON da cena -> Play deforma a malha na CPU -> Stop devolve a original.
    namespace A = tool::anim;
    auto& w = ed.scene.world();
    A::Rig rg;   // 2 ossos: base em y=-0.5 e topo (filho) em y=0; a metade de cima do cubo segue o topo
    rg.skeleton.bones = {{"base", -1, {}}, {"top", 0, {}}};
    rg.skeleton.bones[0].bind.pos[1] = -0.5f; rg.skeleton.bones[1].bind.pos[1] = 0.5f;
    rg.skeleton.bake();
    for (const auto& p : ed.cube.pos) { A::VertexSkin v; v.bone[0] = p.y > 0 ? 1 : 0; v.w[0] = 1; rg.skin.push_back(v); }
    const std::string rel = "Assets/rig_selftest.toolrig";
    ed.project.ensure(); writeTextFile(ed.project.resolve(rel), A::toText(rg));
    const tool::Entity re = ed.makeMesh("RigSelf", 0, 0.f, 0.f, 0.f);
    { RigComp rc; ser::copyStr(rc.rig, sizeof rc.rig, rel); w.add<RigComp>(re, rc);
      AnimatorComp ac; AnimParam p; ser::copyStr(p.name, sizeof p.name, "bone:1.rz"); ac.params.push_back(p); w.add<AnimatorComp>(re, ac); }
    check(ed.rigFile(rel) && !ed.rigFile("Assets/nao_existe.toolrig"), "rig: valid .toolrig loads and a missing one is rejected");
    int b = 0, ax = 0;
    check(rigplay::parseBoneParam("bone:12.ry", b, ax) && b == 12 && ax == 1 && !rigplay::parseBoneParam("bone:1.rw", b, ax) && !rigplay::parseBoneParam("bone:1.rxx", b, ax) && !rigplay::parseBoneParam("speed", b, ax), "rig: bone:<i>.r? parameter names parse strictly");
    const UndoState st = ed.captureState(); ed.restoreState(st);   // JSON da cena: salva e recarrega o componente
    tool::Entity r2{};
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "RigSelf") r2 = e; });
    const RigComp* rc2 = ed.scene.world().alive(r2) ? ed.scene.world().get<RigComp>(r2) : nullptr;
    check(rc2 && rel == rc2->rig && rc2->enabled, "rig: component survives the scene JSON round trip");
    const tool::Entity dup = ed.duplicate(r2);
    check(ed.scene.world().alive(dup) && ed.scene.world().has<RigComp>(dup), "rig: duplicate keeps the component");
    ed.scene.world().destroy(dup);   // so o original segue (o nome repetido confundiria a busca depois do Stop)
    ed.injectInput = true; ed.startPlay();
    ed.scene.world().get<AnimatorComp>(r2)->params[0].value = 90.f;   // depois do snapshot: o Stop tem que desfazer
    for (int i = 0; i < 3; ++i) ed.tick(1.0 / 60.0);
    const MeshRenderer* rmr = ed.scene.world().get<MeshRenderer>(r2);
    const tool::Mesh* sk = rmr ? ed.meshOf(*rmr) : nullptr;
    float topMoved = 0.f, botMoved = 0.f;
    if (sk && sk->pos.size() == ed.cube.pos.size()) for (size_t i = 0; i < sk->pos.size(); ++i) {
      const float d = std::fabs(sk->pos[i].x - ed.cube.pos[i].x) + std::fabs(sk->pos[i].y - ed.cube.pos[i].y);
      (ed.cube.pos[i].y > 0 ? topMoved : botMoved) = std::max(ed.cube.pos[i].y > 0 ? topMoved : botMoved, d);
    }
    check(sk && sk != &ed.cube && topMoved > 0.1f && botMoved < 1e-4f, "rig: Play deforms only the vertices bound to the rotated bone");
    ed.stopPlay(); ed.injectInput = false;
    tool::Entity r3{};
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "RigSelf") r3 = e; });
    const MeshRenderer* mr3 = ed.scene.world().alive(r3) ? ed.scene.world().get<MeshRenderer>(r3) : nullptr;
    check(mr3 && ed.meshOf(*mr3) == &ed.cube && ed.scene.world().get<AnimatorComp>(r3)->params[0].value == 0.f, "rig: Stop restores the original mesh and parameters");
  }
  { // Slider da Hierarchy: escala do texto da lista limitada a [0.8, 2.0]; o slider mapeia posicao 0..1 para essa faixa.
    namespace hts = editor::hierarchy_text_scale;
    check(hts::clampScale(5.f) == 2.f && hts::clampScale(0.1f) == 0.8f && hts::clampScale(1.f) == 1.f, "hierarchy slider: text scale is limited to 0.8..2.0");
    check(hts::scaleFromSlider(-3.f) == 0.8f && hts::scaleFromSlider(9.f) == 2.f, "hierarchy slider: positions outside the track are clamped");
    check(std::fabs(hts::scaleFromSlider(hts::sliderPos(1.5f)) - 1.5f) < 1e-5f && hts::sliderPos(0.8f) == 0.f && hts::sliderPos(2.f) == 1.f,
          "hierarchy slider: position and scale convert both ways");
  }
  { InputMap im = InputMap::defaults(); tool::InputSystem in; im.apply(in); tool::RawInput raw; raw.keys[7] = true; in.update(raw);
    check(im.axis(in, 0, "moveX") > 0.9f && !im.down(in, 0, "jump"), "input map: key axis (D = +X) works");
    raw = tool::RawInput{}; raw.pads[0].connected = true; raw.pads[0].buttons[0] = true; raw.pads[0].axes[1] = -1.f; in.update(raw);
    check(im.down(in, 0, "jump") && im.axis(in, 0, "moveY") > 0.9f, "input map: gamepad South = jump and stick up = +moveY");
    InputMap m2; check(m2.fromJson(im.toJson()) && m2.schemes.size() == 1 && m2.schemes[0].rows.size() == im.schemes[0].rows.size(), "input map JSON round trip");
    im.schemes.push_back(im.schemes[0]); std::snprintf(im.schemes[1].name, sizeof im.schemes[1].name, "Player 2"); im.schemes[1].pad = 1; im.apply(in);
    raw = tool::RawInput{}; raw.pads[1].connected = true; raw.pads[1].buttons[0] = true; in.update(raw);
    check(im.down(in, 1, "jump") && !im.down(in, 0, "jump"), "input map: each controller map reads its own gamepad"); }
  { const auto straight = ed.sceneInfo.physics;   // devolvida no fim: gravidade de lado empurrava os corpos dos testes seguintes (BUG-345)
    ed.sceneInfo.physics.gravity[0] = 1.5f; ed.sceneInfo.physics.gravity[2] = -3.f; ed.saveScene(); ed.openScene("Main", false);
    check(ed.sceneInfo.physics.gravity[0] == 1.5f && ed.sceneInfo.physics.gravity[2] == -3.f, "world gravity on any axis persists in the scene");
    ed.sceneInfo.physics = straight; ed.saveScene(); }

  { tool::Entity ca = ed.makeCamera(false); ed.setPrincipal(ca, true); ed.scene.world().removeTag(ca, ed.scene.tag("Principal")); ed.scene.world().addTag(ca, ed.scene.tag("camPrincipal"));
    ed.projSettings.link("camPrincipal", "Principal");
    check(ed.principalCameras().size() >= 1 && ed.isPrincipal(ca), "a camera tagged with a Principal alias counts as Principal"); }
  { editor::FrameProfiler pf; for (int i = 0; i < 50; ++i) { pf.beginFrame(); pf.add(Zone::Ui, 2.f); pf.add(Zone::Physics, 1.f); } const auto st = pf.stats();
    check(st.avg >= 0.f && pf.zoneAvg(Zone::Ui) > 1.f && pf.zoneAvg(Zone::Physics) > 0.5f, "profiler records zones");
    pf.frameStart = editor::FrameProfiler::Clock::now() - std::chrono::milliseconds(20);
    pf.add(Zone::Present, 5.f); pf.addWait(7.f); pf.beginFrame();
    check(pf.workMs[static_cast<size_t>(pf.head - 1)] >= 6.f && pf.workMs[static_cast<size_t>(pf.head - 1)] <= 12.f,
          "profiler excludes frame limiter, idle wait and present from CPU work"); }
  ed.view.toggleFreeFly(); const tool::Vec3 p0 = ed.view.flyPos; ed.view.flyMove(1.f, 1.f, 0.f, 0.f, false);
  check(tool::length(ed.view.flyPos - p0) > 1.f, "free navigation moves the camera"); ed.view.toggleFreeFly(); check(!ed.view.freeFly, "free navigation toggles off");

  { // hierarquia
    tool::World& w = ed.scene.world();
    const tool::Entity par = ed.make("HPar"), kid = ed.make("HKid"), grand = ed.make("HGrand");
    w.get<Transform>(par)->pos[0] = 10.f; w.get<Transform>(par)->scale[0] = 2.f; w.get<Transform>(kid)->pos[0] = 3.f; w.get<Transform>(kid)->pos[1] = 1.f; w.get<Transform>(grand)->pos[2] = 5.f;
    ed.setParent(kid, par, false); ed.setParent(grand, kid, false);
    check(std::fabs(ed.worldPos(kid).x - 16.f) < 1e-3f && std::fabs(ed.worldPos(grand).x - 16.f) < 1e-3f, "hierarchy: child world position = parent * local (scale included)");
    const tool::Vec3 hBefore = ed.worldPos(kid); ed.setParent(kid, tool::Entity{}, true);
    check(tool::length(ed.worldPos(kid) - hBefore) < 1e-3f, "hierarchy: unparenting keeps the world position");
    ed.setParent(kid, par, true);
    check(tool::length(ed.worldPos(kid) - hBefore) < 1e-3f, "hierarchy: reparenting keeps the world position");
    check(!ed.setParent(par, grand, true), "hierarchy: cycles are refused");
    const UndoState st = ed.captureState(); ed.restoreState(st);
    int hk = 0; tool::Entity rk{}, rp{}; w.each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "HKid") { rk = e; ++hk; } if (std::string(n.text) == "HPar") rp = e; });
    check(hk == 1 && ed.parentOf(rk) == rp, "hierarchy: parent survives save/load (undo snapshot)");
    ed.destroy(rp); int left = 0; w.each<Name>([&](tool::Entity, Name& n) { const std::string t = n.text; if (t == "HPar" || t == "HKid" || t == "HGrand") ++left; });
    check(left == 0, "hierarchy: deleting the parent deletes the whole subtree");
    { // duplicar um filho mantem o pai; o cadeado (Locked) sobrevive ao save/load
      const tool::Entity p2 = ed.make("DPar"), k2 = ed.make("DKid");
      ed.setParent(k2, p2, false);
      const tool::Entity copy = ed.duplicate(k2);
      check(ed.parentOf(copy) == p2, "duplicate: a copy of a child stays under the same parent");
      w.add<Locked>(k2, Locked{});
      const UndoState st2 = ed.captureState(); ed.restoreState(st2);
      bool lockedBack = false; w.each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "DKid" && w.has<Locked>(e)) lockedBack = true; });
      check(lockedBack, "lock: the locked flag survives save/load");
      std::vector<tool::Entity> del; w.each<Name>([&](tool::Entity e, Name& n) { const std::string t = n.text; if (t == "DPar" || t == "DKid") del.push_back(e); });
      for (auto d : del) ed.destroy(d);
    }
    { // convencoes de direcao: frente = -Z girado por rot (graus); rot X positivo olha para cima
      Transform t; t.rot[1] = 90.f; const tool::Vec3 f = forwardOf(t);
      check(std::fabs(f.x + 1.f) < 1e-3f && std::fabs(f.z) < 1e-3f, "convention: yaw 90 turns forward to -X (script formula)");
      Transform p; p.rot[0] = 30.f; const tool::Vec3 fp = forwardOf(p);
      check(fp.y > 0.4f, "convention: positive pitch looks up (scripts use it that way)");
    }
    if (ScriptHost::compiledIn()) { // Template C++ nativo compila em DLL e roda start/update sem erro
      ScriptHost host; ScriptHost::Entry en; en.name = "Cubo"; en.source = std::string(scriptTemplate("Cubo")); en.enabled = true; host.open({en});
      check(!host.instances().empty() && (host.callStart(*host.instances()[0]), host.callUpdate(*host.instances()[0], 0.016f), !host.instances()[0]->failed), "template: native C++ script compiles to DLL and runs (ToolScript_Start/Update)");
    }
    if (ScriptHost::compiledIn()) { // exemplos do topico "Scripts: examples (C++)" da ajuda: cada bloco de codigo compila
      std::vector<std::string> blocks; bool inCode = false; std::string cur;
      for (const HelpTopic& ht : helpTopics()) {
        if (!helpPageHasScripts(ht.id)) continue;
        const std::string body = ht.bodyEn;
        size_t pos = 0;
        while (pos < body.size()) {
          size_t nl = body.find('\n', pos); if (nl == std::string::npos) nl = body.size();
          const std::string line = body.substr(pos, nl - pos);
          if (line.rfind("```", 0) == 0) { if (inCode) { blocks.push_back(cur); cur.clear(); } inCode = !inCode; }
          else if (inCode) cur += line + "\n";
          pos = nl + 1;
        }
      }
      int total = 0, bad = 0; std::string firstErr;
      for (const std::string& b : blocks) {
        if (!isFullScript(b)) continue;
        ++total; int ln = 0, col = 0; std::string msg;
        if (!ScriptHost::compileCheck(b, "exemplo", ln, col, msg)) { ++bad; if (firstErr.empty()) firstErr = "linha " + std::to_string(ln) + ": " + msg; }
      }
      check(total >= 74 && bad == 0, ("help: " + std::to_string(total) + " C++ script examples compile" + (bad ? " (first error: " + firstErr + ")" : std::string())).c_str());
    }
    { // autocomplete do VS Code: o toolengine.d.ts declara TODA global que o runtime registra, e os snippets vem dos exemplos
      const std::string dts = editor::scriptkit_detail::kDts;
      const char* globals[] = {"send", "setActive", "instantiate", "destroy", "addComponent", "removeComponent",
                               "setPosition", "setRotation", "setColor", "position"};
      bool allDeclared = true; std::string missing;
      for (const char* g : globals) {
        const std::string decl = std::string("declare function ") + g + "(";
        if (dts.find(decl) == std::string::npos) { allDeclared = false; missing += std::string(" ") + g; }
      }
      check(allDeclared, ("typings: every script function is declared in toolengine.d.ts" + (missing.empty() ? std::string() : " (missing:" + missing + ")")).c_str());
      check(dts.find("declare const input") != std::string::npos && dts.find("declare const time") != std::string::npos &&
            dts.find("declare const debug") != std::string::npos, "typings: input, time and debug are declared");
      const std::string snip = editor::snippetsJson();
      size_t snipCount = 0;
      for (size_t p = snip.find("\"prefix\""); p != std::string::npos; p = snip.find("\"prefix\"", p + 1)) ++snipCount;
      check(snipCount >= 12 && snip.find("ToolScript_Update") != std::string::npos && snip.find("keyDown(") != std::string::npos,
            ("snippets: " + std::to_string(snipCount) + " snippets from the tested examples").c_str());
      { // editor de script: autocomplete (palavra, sugestoes, troca) e snippets vindos dos exemplos do Help
        using namespace editor;
        check(completionWord("let a = input.do", 16) == "input.do" && completionWord("x = 1", 3).empty() && completionWord("abc", 1) == "a",
              "autocomplete: the word before the cursor (dots included)");
        const auto sg = completionsFor("input.do");
        bool hasDown = false; for (const ApiItem& it : sg) if (it.name == "input.down") hasDown = true;
        check(hasDown && completionsFor("").empty() && completionsFor("", true).size() > 10, "autocomplete: suggestions by prefix; empty word shows nothing unless asked");
        const auto sp = completionsFor("setPo");
        bool setPos = false; for (const ApiItem& it : sp) if (it.name == "setPosition" && it.ins == "setPosition(" && it.kind == "function") setPos = true;
        check(setPos, "autocomplete: a function is inserted with its '(' and kind function");
        const TextEdit ed1 = applyCompletion("  setPo", 7, "setPosition(");
        check(ed1.text == "  setPosition(" && ed1.cursor == 14, "autocomplete: accepting replaces the typed word and moves the cursor");
        const TextEdit ed2 = applyCompletion("if (input.do", 12, "input.down(");
        check(ed2.text == "if (input.down(" && ed2.cursor == 15, "autocomplete: a method replaces 'input.do' (dots kept in the word)");
        const TextEdit ins = insertAt("ab", 1, "X");
        check(ins.text == "aXb" && ins.cursor == 2, "snippets: inserted at the cursor");
        const auto snips = scriptSnippets();
        check(snips.size() >= 50 && snips.front().n == 1 && !snips.front().title.empty(), ("snippets: " + std::to_string(snips.size()) + " from the Help examples (numbered, titled)").c_str());
        bool allHaveFn = true; for (const Snippet& sn : snips) if (sn.code.find("ToolScript_") == std::string::npos) allHaveFn = false;
        check(allHaveFn, "snippets: every one contains a C++ script entry point");
        const std::string js = snippetsJson();
        check(js.front() == '{' && js.find("\"prefix\": \"tool53\"") != std::string::npos && js.find("\\n") == std::string::npos,
              "snippets: the VS Code JSON has every example with its prefix (no raw newlines inside strings)");
      }
    }
    { // verificador de scripts: regras de uso, sintaxe com linha, e erros de execucao com linha / try-catch / avisos
      using editor::checkScriptSource;
      using editor::ScriptIssue;
      auto has = [](const std::vector<ScriptIssue>& v, const char* code) { for (const auto& i : v) if (i.code == code) return true; return false; };
      auto firstLine = [](const std::vector<ScriptIssue>& v, const char* code) { for (const auto& i : v) if (i.code == code) return i.line; return -1; };
      auto msgOf = [](const std::vector<ScriptIssue>& v, const char* code) { for (const auto& i : v) if (i.code == code) return i.msg; return std::string(); };
      auto errors = [](const std::vector<ScriptIssue>& v) { int n = 0; for (const auto& i : v) if (i.sev == tool::Severity::Error) ++n; return n; };
      const auto good = checkScriptSource("export function update(obj, dt) {\n  obj.transform.rot[1] += 45 * dt;\n}\n", "Cubo");
      check(good.empty(), "check: a valid cube script has no problems");
      check(checkScriptSource("int soma(int a, int b) { return a + b; }\n", "Assets/Scripts/Soma.tool.cpp").empty(), "check: a .cpp file without includes is checked as C++");
      const auto pos = checkScriptSource("export function update(obj, dt) {\n  obj.position[0] += 1;\n}\n", "Cubo");
      check(has(pos, "TOOL-S007") && firstLine(pos, "TOOL-S007") == 2, "check: obj.position is an error on the right line (S007)");
      check(has(checkScriptSource("class Cubo {}\n", "Cubo"), "TOOL-S008"), "check: class is an error (S008)");
      check(has(checkScriptSource("export function update(obj, dt) {\n  this.x = 1;\n}\n", "Cubo"), "TOOL-S008"), "check: this is reported (S008)");
      const auto syn = checkScriptSource("export function update(obj, dt) {\n  let a = ;\n}\n", "Cubo");
      check(has(syn, "TOOL-S001") && firstLine(syn, "TOOL-S001") == 2, "check: a syntax error is reported on its line (S001)");
      const auto typo = checkScriptSource("export function update(obj, dt) {\n  setpos('Cubo', 1, 2, 3);\n}\n", "Cubo");
      check(has(typo, "TOOL-S004") && msgOf(typo, "TOOL-S004").find("setPosition") != std::string::npos, "check: a misspelled API name suggests the right one");
      const auto arity = checkScriptSource("export function update(obj, dt) {\n  setPosition('Cubo', 1, 2);\n}\n", "Cubo");
      check(has(arity, "TOOL-S004") && msgOf(arity, "TOOL-S004").find("found 3") != std::string::npos, "check: wrong number of arguments is reported");
      check(has(checkScriptSource("export function update(obj, dt) {\n  if (input.down('w')) {}\n}\n", "Cubo"), "TOOL-S004"), "check: a key name in the wrong case is reported");
      check(has(checkScriptSource("export function update(obj, dt) {\n  console.log('oi');\n}\n", "Cubo"), "TOOL-S004"), "check: console.log is reported (use debug.console)");
      check(has(checkScriptSource("let x = 1;\n", "Cubo"), "TOOL-S003"), "check: a script without start/update/OnEventTrigger is warned (S003)");
      check(has(checkScriptSource("export function update(obj, dt) {\n  naoExiste(obj);\n}\n", "Cubo"), "TOOL-S004"), "check: a call to an undeclared function is reported");
      check(!has(checkScriptSource("export function update(obj, dt) {\n  const f = (a) => a + 1;\n  debug.console(f(2));\n}\n", "Cubo"), "TOOL-S004"), "check: declared functions and parameters are not reported");
      if (ScriptHost::compiledIn()) { // C++ nativo: aviso de alvo ausente, NaN ignorado, comando setPosition enfileirado
        auto runOne = [&](const char* code, ScriptHost& host, ScriptHost::Inst*& out) {
          ScriptHost::Entry en; en.name = "Cubo"; en.source = code; en.enabled = true;
          host.open({en});
          out = host.instances().empty() ? nullptr : host.instances()[0].get();
          if (!out) return;
          { const float z[3] = {0.f, 0.f, 0.f}; const float o[3] = {1.f, 1.f, 1.f}; host.pushTransform(*out, z, z, o); }
          host.callStart(*out);
          host.callUpdate(*out, 0.016f);
        };
        const size_t h0 = tool::debug().history().size();
        auto newCode = [&](const char* code) { const auto hist = tool::debug().history(); for (size_t i = h0; i < hist.size(); ++i) if (hist[i].code == code) return true; return false; };
        { ScriptHost host; host.exists = [](const std::string& n) { return n == "Cubo"; };
          ScriptHost::Inst* in = nullptr;
          runOne("#include \"tool/core/native_script_api.hpp\"\nextern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->setPosition(ctx->host, \"Nada\", 1, 2, 3); }\n", host, in);
          check(in && !in->failed && newCode("TOOL-S005"), "run (C++): command to missing object warns (S005) and keeps running"); }
        { ScriptHost host; host.exists = [](const std::string&) { return true; };
          ScriptHost::Inst* in = nullptr;
          runOne("#include \"tool/core/native_script_api.hpp\"\n#include <cmath>\nextern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[1] = NAN; }\n", host, in);
          float p[3] = {0, 0, 0}, r[3] = {0, 0, 0}, sc[3] = {1, 1, 1};
          const bool okPull = in && host.pullTransform(*in, p, r, sc);
          check(in && !okPull && newCode("TOOL-C004"), "run (C++): NaN in ctx->pos is ignored with warning (C004)"); }
        { ScriptHost host; host.exists = [](const std::string&) { return true; };
          ScriptHost::Inst* in = nullptr;
          runOne("#include \"tool/core/native_script_api.hpp\"\nextern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->setPosition(ctx->host, \"Cubo\", 1, 2, 3); }\n", host, in);
          check(in && !in->failed && host.cmds.size() == 1, "run (C++): valid setPosition queues one native command"); }
        { ScriptHost host; host.exists = [](const std::string&) { return false; };
          ScriptHost::Inst* in = nullptr;
          runOne("#include \"tool/core/native_script_api.hpp\"\nextern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->sendEvent(ctx->host, \"*\", \"go\"); ctx->sendEvent(ctx->host, \"tag:Enemy\", \"go\"); ctx->sendEvent(ctx->host, \"Nada\", \"go\"); }\n", host, in);
          check(in && !in->failed && host.cmds.size() == 2, "run (C++): sendEvent accepts '*' and 'tag:' and still refuses a missing object"); }
      }
    }
    { // Profiler: medidas do sistema. Um laco ocupado de 0,7 s tem que aparecer como uso de CPU do editor.
      editor::SysMonitor mon;
      const auto t0 = std::chrono::steady_clock::now();
      auto secs = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
      mon.update(secs());
      mon.wait();
      volatile double sink = 0;
      const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(700);
      while (std::chrono::steady_clock::now() < until) sink = sink + 1.0;
      mon.update(secs());
      mon.wait();   // a amostra roda em outra thread
      const editor::SysSnapshot& s2 = mon.get();
      check(s2.cpuOk, "system: CPU use is measured");
      check(s2.coresOnline >= 1 && s2.core.size() == static_cast<size_t>(s2.coresOnline), "system: one CPU value per core");
      check(s2.cpuTotal >= 0.f && s2.cpuTotal <= 100.f && s2.editorCpu > 0.f && s2.editorCpu <= 100.f,
            "system: percentages are in range and the busy loop shows as editor CPU");
      check(s2.ramOk && s2.ramTotalMB > 0.0 && s2.ramUsedMB <= s2.ramTotalMB, "system: RAM total and used");
      check(!s2.caches.empty() || !s2.cacheNote.empty(), "system: cache sizes, or the reason they are missing");
      check(s2.vramOk || !s2.vramNote.empty(), "system: VRAM is measured or says why it is not");
    }
    { // colar (ima de contato): o cubo anda ate encostar no vizinho, sem vao e sem sobrepor
      const tool::Entity b = ed.make("SnapB"), a = ed.make("SnapA");
      MeshRenderer mb; mb.shape = 0; w.add<MeshRenderer>(b, mb);
      MeshRenderer ma; ma.shape = 0; w.add<MeshRenderer>(a, ma);
      w.get<Transform>(b)->pos[0] = 0.f; w.get<Transform>(a)->pos[0] = 3.f; w.get<Transform>(a)->pos[1] = 0.25f;
      // isola o cenario: esconde os outros objetos (Inactive) so durante o teste
      std::vector<tool::Entity> others; w.each<MeshRenderer>([&](tool::Entity o, MeshRenderer&) { if (o != a && o != b && !w.has<Inactive>(o)) others.push_back(o); });
      for (auto o : others) w.add<Inactive>(o, Inactive{});
      const bool ok = snapToContact(ed, a);
      for (auto o : others) if (w.alive(o)) w.remove<Inactive>(o);
      tool::Vec3 blo{}, bhi{}, alo{}, ahi{};
      worldBox(ed, b, blo, bhi); worldBox(ed, a, alo, ahi);
      check(ok, "snap: finds the neighbour's face to touch");
      check(std::fabs(alo.x - bhi.x) < 1e-3f && alo.y < bhi.y && ahi.y > blo.y, "snap: face touches the neighbour, no gap and no overlap");
      std::vector<tool::Entity> del; w.each<Name>([&](tool::Entity e, Name& n) { const std::string t = n.text; if (t == "SnapA" || t == "SnapB") del.push_back(e); });
      for (auto d : del) ed.destroy(d);
    }
  }
  { // particulas e UI
    tool::World& w = ed.scene.world(); const tool::Entity pe = ed.make("FxP"); ParticleFxComp pc; pc.fx.emitter.rate = 100.f; pc.maxParticles = 50; w.add<ParticleFxComp>(pe, pc);
    CanvasComp u = FullCanvas(); UiElem& el = u.items[u.count++]; el.kind = 3; ser::copyStr(el.action, sizeof el.action, "health"); ser::copyStr(el.text, sizeof el.text, "HP {health}"); w.add<CanvasComp>(pe, u);
    for (int i = 0; i < 30; ++i) ed.updateFx(1.f / 30.f);
    const tool::u32 n = ed.fxRt[pe.index].sys ? ed.fxRt[pe.index].sys->alive() : 0u; check(n > 0 && n <= 50, "particles: emitter spawns and respects the max count");
    ed.vars["health"] = 42.f; check(uiFormat(ed, "HP {health}") == "HP 42", "ui: {variable} text substitution");
    const UndoState st2 = ed.captureState(); ed.restoreState(st2); bool okUi = false, okFx = false;
    w.each<CanvasComp>([&](tool::Entity, CanvasComp& uc) { if (uc.count == 1 && std::string(uc.items[0].action) == "health") okUi = true; }); w.each<ParticleFxComp>([&](tool::Entity, ParticleFxComp& pq) { if (pq.maxParticles == 50) okFx = true; });
    check(okUi && okFx, "ui + particles survive save/load");
    ed.fxRt.clear();
  }
  { // JSON ida e volta de meshSlots (nomes e faces) e meshFix (pivo, rotacao e espelho) na cena
    tool::Entity se = ed.make("SlotsFixRoundTrip", true);
    MeshRenderer smr; ed.scene.world().add<MeshRenderer>(se, smr);
    MeshSlotsComp sms; sms.materials = {std::string(), std::string("Materials/red.mat")}; sms.faceSlot = {0, 1, 1};
    ed.scene.world().add<MeshSlotsComp>(se, sms);
    MeshImportFix sfx; sfx.pivot[0] = 1.f; sfx.pivot[1] = 2.f; sfx.pivot[2] = 3.f; sfx.flip[1] = -1.f;
    ed.scene.world().add<MeshImportFix>(se, sfx);
    tool::Entity sb = loadEntity(ed.scene, saveEntity(ed.scene, se));
    const auto* rms = ed.scene.world().get<MeshSlotsComp>(sb);
    check(rms && rms->materials.size() == 2 && rms->materials[1] == "Materials/red.mat" && rms->materials[0].empty() &&
              rms->faceSlot.size() == 3 && rms->faceSlot[1] == 1 && rms->faceSlot[0] == 0, "multi-material: slot names and face slots survive save and load");
    const auto* rfx = ed.scene.world().get<MeshImportFix>(sb);
    check(rfx && std::abs(rfx->pivot[2] - 3.f) < 1e-6f && rfx->flip[1] == -1.f && rfx->flip[0] == 1.f, "import fix: pivot and mirror survive save and load");
    tool::Entity plain = ed.make("NoSlotsScene", true);
    ed.scene.world().add<MeshRenderer>(plain, MeshRenderer{});
    tool::Entity pb = loadEntity(ed.scene, saveEntity(ed.scene, plain));
    check(!ed.scene.world().get<MeshSlotsComp>(pb) && !ed.scene.world().get<MeshImportFix>(pb), "old objects without slots or fix load with nothing added");
  }
  { // Fluid mechanics (SPH): emissao pela taxa, gravidade, colisao com a caixa, vida, teto da pool e determinismo
    namespace fm = editor::fluid;
    fm::Sim s;
    s.cfg.boxMin = {-2.f, 0.f, -2.f}; s.cfg.boxMax = {2.f, 4.f, 2.f};
    fm::Emitter e0; e0.pos = {0.f, 3.f, 0.f}; e0.rate = 100.f; e0.life = 5.f; e0.speed = 0.f; e0.spread = 0.f;
    s.emitters.push_back(e0);
    for (int i = 0; i < 10; ++i) s.step(0.1f);
    check(s.alive() >= 99 && s.alive() <= 101, "fluid: an emitter at 100/s makes about 100 particles in 1 s");
    // Gravidade e chao: com o emissor ligado por muito tempo, nenhuma particula atravessa o chao e todas ficam finitas
    for (int i = 0; i < 300; ++i) s.step(0.01f);
    bool finite = true, aboveFloor = true;
    for (const fm::Particle& q : s.ps) {
      if (q.life <= 0.f) continue;
      if (!std::isfinite(q.p.x) || !std::isfinite(q.p.y) || !std::isfinite(q.p.z)) finite = false;
      if (q.p.y < s.cfg.boxMin.y - 1e-4f) aboveFloor = false;
    }
    check(finite && aboveFloor, "fluid: particles stay finite and never fall through the floor");
    // Gravidade: sem velocidade inicial, a particula cai (y diminui)
    fm::Sim g; fm::Emitter ge; ge.pos = {0.f, 3.f, 0.f}; ge.rate = 10.f; ge.life = 10.f; ge.speed = 0.f; ge.spread = 0.f;
    g.emitters.push_back(ge);
    g.step(0.1f); g.step(0.1f); g.step(0.1f);
    float lowest = 1e9f; for (const fm::Particle& q : g.ps) if (q.life > 0.f) lowest = std::min(lowest, q.p.y);
    check(g.alive() > 0 && lowest < 3.f, "fluid: gravity pulls particles down from the emitter");
    // Vida: sem emissao, as particulas morrem quando a vida acaba (0.5 s de vida, 1 s de simulacao)
    fm::Sim l; fm::Emitter le; le.pos = {0.f, 1.f, 0.f}; le.rate = 20.f; le.life = 0.5f; le.speed = 0.f;
    l.emitters.push_back(le); l.step(0.1f); l.emitters[0].on = false;
    for (int i = 0; i < 10; ++i) l.step(0.1f);
    check(l.alive() == 0, "fluid: particles die when their life ends and the emitter is off");
    // Teto da pool: capacidade 50 com taxa alta nunca passa do teto
    fm::Sim c; c.cfg.capacity = 50; fm::Emitter ce; ce.rate = 1000.f; ce.life = 10.f; c.emitters.push_back(ce);
    for (int i = 0; i < 5; ++i) c.step(0.1f);
    check(c.ps.size() <= 50, "fluid: the pool never grows past its capacity");
    // Varios emissores: somam as taxas; cada um cria as suas particulas
    fm::Sim m; fm::Emitter a1, a2; a1.rate = 30.f; a2.rate = 70.f; a1.life = a2.life = 10.f; m.emitters = {a1, a2};
    m.step(1.f);
    check(m.alive() >= 99 && m.alive() <= 101, "fluid: two emitters at 30/s and 70/s make about 100 particles in 1 s");
    // Determinismo: duas simulacoes iguais dao o mesmo resultado (sem sorteio)
    fm::Sim d1, d2; fm::Emitter de; de.pos = {0.f, 2.f, 0.f}; de.rate = 60.f; de.life = 4.f; de.spread = 25.f; de.speed = 1.f;
    d1.emitters = {de}; d2.emitters = {de};
    for (int i = 0; i < 40; ++i) { d1.step(0.02f); d2.step(0.02f); }
    bool same = d1.ps.size() == d2.ps.size();
    for (std::size_t i = 0; same && i < d1.ps.size(); ++i) same = d1.ps[i].p.y == d2.ps[i].p.y && d1.ps[i].p.x == d2.ps[i].p.x;
    check(same, "fluid: the same emitters and settings give the same particles (deterministic)");
    // Densidade: com um monte de particulas, a densidade e positiva onde ha vizinhos (o SPH esta ligado)
    bool dens = false; for (const fm::Particle& q : s.ps) if (q.life > 0.f && q.density > 0.f) { dens = true; break; }
    check(dens, "fluid: SPH density is computed for the particles (neighbour search works)");
  }
  { // Subsurface prismatic: curva de tres tons (sombra, neutro, highlight) e embrulho da luz difusa
    namespace ss = editor::sss;
    const ss::V3 alb{1.f, 0.5f, 0.25f};
    ss::Curve off;   // desligado: difuso comum
    const ss::V3 dOff = ss::shade(off, alb, 0.5f);
    check(std::abs(dOff.x - 0.5f) < 1e-6f && std::abs(dOff.y - 0.25f) < 1e-6f && std::abs(dOff.z - 0.125f) < 1e-6f &&
              ss::shade(off, alb, -1.f).x == 0.f, "subsurface prismatic: off = plain diffuse (albedo x max(N.L,0))");
    ss::Curve on; on.enabled = true; on.wrap = 0.f; on.strength = 1.f;
    const ss::V3 hi = ss::shade(on, ss::V3{1.f, 1.f, 1.f}, 1.f), sh = ss::shade(on, ss::V3{1.f, 1.f, 1.f}, -1.f), mid = ss::shade(on, ss::V3{1.f, 1.f, 1.f}, 0.5f);
    check(std::abs(hi.x - on.highlight.x) < 1e-6f && std::abs(hi.z - on.highlight.z) < 1e-6f, "subsurface prismatic: full light gives the highlight tone");
    check(std::abs(sh.x - on.shadow.x) < 1e-6f && std::abs(sh.y - on.shadow.y) < 1e-6f, "subsurface prismatic: no light gives the shadow tone");
    check(std::abs(mid.x - on.neutral.x) < 1e-6f && std::abs(mid.y - on.neutral.y) < 1e-6f, "subsurface prismatic: half light gives the neutral tone");
    ss::Curve wrap1 = on; wrap1.wrap = 1.f;
    check(ss::shade(wrap1, ss::V3{1.f, 1.f, 1.f}, -0.5f).x > ss::shade(on, ss::V3{1.f, 1.f, 1.f}, -0.5f).x,
          "subsurface prismatic: wrap lets light pass beyond the terminator");
    ss::Curve half = on; half.strength = 0.f;
    check(std::abs(ss::shade(half, alb, 0.5f).x - 0.5f) < 1e-6f, "subsurface prismatic: strength 0 falls back to plain diffuse");
  }
  { // Shader Graph: avaliacao (preview), validacao (saida unica, ciclo, entradas), codigo HLSL e GLSL
    namespace sg = editor::shader_graph;
    sg::Graph g;
    const int uvN = g.add(sg::Op::Uv, "UV");
    const int colN = g.add(sg::Op::Constant, "Color");
    g.nodes[static_cast<std::size_t>(colN)].value = {0.5f, 1.f, 0.f};
    const int mulN = g.add(sg::Op::Multiply, "Multiply");
    g.nodes[static_cast<std::size_t>(mulN)].in[0] = uvN;
    g.nodes[static_cast<std::size_t>(mulN)].in[1] = colN;
    const int outN = g.add(sg::Op::Output, "Material Output");
    g.nodes[static_cast<std::size_t>(outN)].in[sg::kOutAlbedo] = mulN;
    std::vector<std::string> errs;
    check(sg::validate(g, errs) && errs.empty(), "shader graph: a UV x color graph with one output is valid");
    const sg::Result r = sg::evaluate(g, sg::Context{0.4f, 0.6f, 0.f, {0.f, 0.f, 0.f}, 0.f});
    check(std::abs(r.albedo[0] - 0.2f) < 1e-6f && std::abs(r.albedo[1] - 0.6f) < 1e-6f && std::abs(r.albedo[2]) < 1e-6f,
          "shader graph: preview evaluates UV x color at the point (0.4, 0.6)");
    const std::string hlsl = sg::generate(g, true), glsl = sg::generate(g, false);
    check(hlsl.find("float3 n2 = float3(n0, 0.0) * n1;") != std::string::npos && hlsl.find("albedo = n2;") != std::string::npos &&
              hlsl.find("void ShaderGraphMain(") != std::string::npos, "shader graph: HLSL output multiplies the inputs in dependency order");
    check(glsl.find("vec3 n2 = vec3(n0, 0.0) * n1;") != std::string::npos && glsl.find("void shaderGraphMain(") != std::string::npos,
          "shader graph: GLSL output uses vec3 and shaderGraphMain");
    // Ciclo: o Add depende de si mesmo -> invalido, e a geracao devolve vazio (nao gera codigo quebrado)
    sg::Graph loop = g;
    const int addN = loop.add(sg::Op::Add, "Add");
    loop.nodes[static_cast<std::size_t>(addN)].in[0] = addN;
    loop.nodes[static_cast<std::size_t>(addN)].in[1] = uvN;
    loop.nodes[static_cast<std::size_t>(outN)].in[sg::kOutRoughness] = addN;
    check(!sg::validate(loop, errs) && sg::generate(loop, true).empty(), "shader graph: a loop is rejected and no code is generated");
    // Entrada solta nao e erro (vale o valor inline); ligacao para no inexistente e grafo sem saida sao invalidos
    sg::Graph open = g;
    open.nodes[static_cast<std::size_t>(mulN)].in[1] = -1;
    check(sg::validate(open, errs) && !sg::generate(open, true).empty(), "shader graph: an unlinked math input uses its inline value");
    open.nodes[static_cast<std::size_t>(mulN)].in[1] = 99;
    check(!sg::validate(open, errs) && !errs.empty(), "shader graph: a link to a missing node is reported");
    sg::Graph noOut; noOut.add(sg::Op::Constant, "Color");
    check(!sg::validate(noOut, errs), "shader graph: a graph without a Material Output is invalid");
    // Saida sem ligacao usa o padrao do material (cinza 0.8, rugosidade 0.5, opacidade 1)
    sg::Graph empty; const int o2 = empty.add(sg::Op::Output, "Material Output"); (void)o2;
    const sg::Result d = sg::evaluate(empty, sg::Context{});
    check(std::abs(d.albedo[0] - 0.8f) < 1e-6f && std::abs(d.roughness - 0.5f) < 1e-6f && std::abs(d.opacity - 1.f) < 1e-6f,
          "shader graph: unconnected outputs use the material defaults");
    // Mix e Time: mistura com t = seno(tempo)=0 devolve a primeira cor; Clamp limita a faixa
    sg::Graph mix; const int ta = mix.add(sg::Op::Time, "Time"); const int sn = mix.add(sg::Op::Sine, "Sine");
    mix.nodes[static_cast<std::size_t>(sn)].in[0] = ta;
    const int ca = mix.add(sg::Op::Constant, "A"), cb = mix.add(sg::Op::Constant, "B");
    mix.nodes[static_cast<std::size_t>(ca)].value = {0.f, 0.f, 0.f};
    mix.nodes[static_cast<std::size_t>(cb)].value = {1.f, 1.f, 1.f};
    const int mx = mix.add(sg::Op::Mix, "Mix");
    mix.nodes[static_cast<std::size_t>(mx)].in[0] = ca; mix.nodes[static_cast<std::size_t>(mx)].in[1] = cb; mix.nodes[static_cast<std::size_t>(mx)].in[2] = sn;
    const int cl = mix.add(sg::Op::Clamp, "Clamp");
    mix.nodes[static_cast<std::size_t>(cl)].in[0] = mx; mix.nodes[static_cast<std::size_t>(cl)].param[0] = 0.2f; mix.nodes[static_cast<std::size_t>(cl)].param[1] = 0.7f;
    const int mo = mix.add(sg::Op::Output, "Material Output");
    mix.nodes[static_cast<std::size_t>(mo)].in[sg::kOutAlbedo] = cl;
    const sg::Result mr = sg::evaluate(mix, sg::Context{});
    check(std::abs(mr.albedo[0] - 0.2f) < 1e-6f, "shader graph: Mix at sin(0)=0 gives the first colour, then Clamp limits it to 0.2");
    check(sg::generate(mix, false).find("mix(") != std::string::npos && sg::generate(mix, true).find("lerp(") != std::string::npos,
          "shader graph: Mix becomes lerp in HLSL and mix in GLSL");
    // Janela: apagar um no solta as ligacoes que apontavam para ele e desce os ids depois dele; a posicao vai no JSON.
    {
      sg::Graph del = mix;   // no 'cl' (Clamp) recebe 'mx' (Mix); apagar 'mx' deve soltar a entrada do Clamp
      del.removeNode(mx);
      check(del.nodes[static_cast<std::size_t>(cl - 1)].in[0] == -1, "shader graph window: deleting a node unplugs the inputs that pointed to it");
      check(del.nodes.size() == mix.nodes.size() - 1 && del.outputId() == static_cast<int>(mix.nodes.size()) - 2, "shader graph window: ids after the deleted node move down by one");
      sg::Graph moved = mix;
      moved.nodes[static_cast<std::size_t>(ta)].x = 123.f;
      moved.nodes[static_cast<std::size_t>(ta)].y = 45.f;
      const sg::Graph back = sg::fromJson(*tool::Json::parse(sg::toJson(moved).dump()));
      check(back.nodes[static_cast<std::size_t>(ta)].x == 123.f && back.nodes[static_cast<std::size_t>(ta)].y == 45.f, "shader graph window: node position survives the JSON round trip");
    }
    // Particula: a cor da particula entra no grafo (cor x 0.5 = albedo); o temp tambem e uma entrada
    sg::Graph pg; const int pc = pg.add(sg::Op::ParticleColor, "Particle Color"); const int half = pg.add(sg::Op::Constant, "Half");
    pg.nodes[static_cast<std::size_t>(half)].value = {0.5f, 0.5f, 0.5f};
    const int pm = pg.add(sg::Op::Multiply, "Multiply"); pg.nodes[static_cast<std::size_t>(pm)].in[0] = pc; pg.nodes[static_cast<std::size_t>(pm)].in[1] = half;
    const int po = pg.add(sg::Op::Output, "Material Output"); pg.nodes[static_cast<std::size_t>(po)].in[sg::kOutAlbedo] = pm;
    const sg::Result pr = sg::evaluate(pg, sg::Context{0.f, 0.f, 0.f, {1.f, 0.5f, 0.25f}, 0.f});
    check(std::abs(pr.albedo[0] - 0.5f) < 1e-6f && std::abs(pr.albedo[1] - 0.25f) < 1e-6f && std::abs(pr.albedo[2] - 0.125f) < 1e-6f,
          "shader graph: a particle's colour is an input of the graph (colour x 0.5)");
    check(sg::generate(pg, true).find("particleColor") != std::string::npos, "shader graph: the generated shader reads particleColor");
    // Salvar e carregar: o grafo volta igual (o codigo gerado e o mesmo antes e depois do JSON)
    const sg::Graph back = sg::fromJson(sg::toJson(mix));
    check(back.nodes.size() == mix.nodes.size() && sg::generate(back, true) == sg::generate(mix, true) && sg::validate(back, errs),
          "shader graph: the graph survives JSON save and load with the same generated code");
  }
  { // multimaterial por faces: a malha separa-se em um pedaco por slot; slot fora da faixa cai no slot 0; vertices sao os mesmos
    const tool::Mesh cube = tool::Mesh::cube(0.5f);
    const std::size_t tris = cube.idx.size() / 3;   // 12 triangulos
    std::vector<std::uint16_t> faces(tris, 0);
    for (std::size_t t = 0; t < tris / 2; ++t) faces[t] = 1;   // 6 no slot 1
    faces[0] = 9;                                              // fora da faixa (2 slots): volta ao slot 0 -> 5 no slot 1
    const auto parts = editor::mesh_slots::split(cube, faces, 2, 0x40000000u);
    std::size_t n0 = 0, n1 = 0;
    for (const auto& p : parts) { if (p.slot == 0) n0 += p.mesh.idx.size() / 3; else n1 += p.mesh.idx.size() / 3; }
    check(parts.size() == 2 && n0 == 7 && n1 == 5 && parts[0].mesh.pos.size() == cube.pos.size(), "multi-material: faces split by slot, out-of-range slot falls back to 0");
    check(parts[0].mesh.revision != parts[1].mesh.revision, "multi-material: each slot part has its own geometry revision");
  }
  { // pivo e eixos do objeto (MeshImportFix): o padrao nao muda nada; o pivo leva a origem da malha; o espelho inverte o eixo
    const tool::Vec4 p{1.f, 2.f, 3.f, 1.f};
    const tool::Vec4 same = importFixMatrix(MeshImportFix{}).mul(p);
    check(same.x == 1.f && same.y == 2.f && same.z == 3.f, "import fix: default leaves the mesh untouched");
    MeshImportFix fx; fx.pivot[0] = 1.f; fx.flip[1] = -1.f;
    // (1,2,3) menos o pivo (1,0,0) = (0,2,3); depois espelho em Y = (0,-2,3)
    const tool::Vec4 q = importFixMatrix(fx).mul(p);
    check(std::abs(q.x) < 1e-6f && std::abs(q.y + 2.f) < 1e-6f && std::abs(q.z - 3.f) < 1e-6f, "import fix: pivot moves the origin and flip inverts the axis");
  }
  { // escala do elemento do canvas (animacao de crescer e diminuir): a caixa cresce a partir do centro; JSON ida e volta;
    // cena antiga (sem o campo) fica em 1; valor invalido (0, negativo) volta para 1
    using editor::ui_element_scale::scaledBox;
    const auto eb = scaledBox(0.1f, 0.1f, 0.2f, 0.1f, 2.f);
    // Centro original (0.2, 0.15): a caixa dobrada vira x = 0.0 (0.2 - 0.2) e y = 0.05 (0.15 - 0.1).
    check(std::abs(eb.x - 0.f) < 1e-6f && std::abs(eb.y - 0.05f) < 1e-6f && std::abs(eb.w - 0.4f) < 1e-6f && std::abs(eb.h - 0.2f) < 1e-6f,
          "element scale: the box grows from its center");
    check(editor::ui_element_scale::clampScale(0.f) == 1.f && editor::ui_element_scale::clampScale(-3.f) == 1.f &&
              editor::ui_element_scale::clampScale(1000.f) == 100.f, "element scale: invalid values fall back to 1; the range is 0.01..100");
    CanvasComp sc = FullCanvas(); UiElem& se = sc.items[sc.count++]; se.scale = 1.5f;
    const tool::Json sj = itemsJson(sc);
    CanvasComp sback; readItems(sj, sback);
    check(sback.count == 1 && std::abs(sback.items[0].scale - 1.5f) < 1e-6f, "element scale survives save and load");
    tool::Json oldEl = sj.items()[0]; oldEl.erase("scale");
    tool::Json oldArr = tool::Json::array(); oldArr.push(oldEl);
    CanvasComp sold; readItems(oldArr, sold);
    check(sold.count == 1 && sold.items[0].scale == 1.f, "old canvas element without scale loads with scale 1");
  }
  { // N02: elemento Image e Button com imagem de fundo: tipo, caminho, JSON ida e volta e forma entregue ao pintor
    CanvasComp c = FullCanvas(); int sel = canvas_elems::kNone;
    const int img = canvas_elems::Add(c, static_cast<int>(UiKind::Image), sel);
    check(img == 0 && std::string(canvas_elems::KindName(c.items[0].kind)) == "Image", "image: Add cria um elemento do tipo Image");
    check(std::fabs(c.items[0].w - 0.12f) < 1e-6f && std::fabs(c.items[0].h - 0.2f) < 1e-6f, "image: tamanho padrao 0.12 x 0.2 (fracao do canvas)");
    ser::copyStr(c.items[img].image, sizeof c.items[img].image, "Assets/logo.png");
    c.items[img].preserveAspect = true;
    const int btn = canvas_elems::Add(c, static_cast<int>(UiKind::Button), sel);
    ser::copyStr(c.items[btn].image, sizeof c.items[btn].image, "Assets/botao.png");   // botao com imagem de fundo
    c.items[btn].color[3] = 0.5f;
    const tool::Json arr = itemsJson(c);
    CanvasComp back = FullCanvas(); back.count = 0; readItems(arr, back);
    check(back.count == 2 && back.items[0].kind == static_cast<int>(UiKind::Image) && back.items[1].kind == static_cast<int>(UiKind::Button),
          "image json: tipos Image e Button sobrevivem ao salvar e ler");
    check(std::string(back.items[0].image) == "Assets/logo.png" && back.items[0].preserveAspect, "image json: caminho da imagem e preserveAspect ida e volta");
    check(std::string(back.items[1].image) == "Assets/botao.png" && std::fabs(back.items[1].color[3] - 0.5f) < 1e-4f, "button image json: imagem de fundo e opacidade ida e volta");
    // Arquivo antigo: elemento Image sem os campos novos (imagem e preserveAspect) continua sem imagem.
    const auto oldJson = tool::Json::parse("[{\"kind\":4,\"rect\":[0.1,0.1,0.2,0.2]}]");
    CanvasComp old = FullCanvas(); old.count = 0;
    if (oldJson) readItems(*oldJson, old);
    check(oldJson && old.count == 1 && old.items[0].image[0] == 0 && !old.items[0].preserveAspect, "image json: arquivo antigo sem imagem fica sem imagem");
    editor::view::ShapeList shapes;
    canvas_paint::drawImageBox(shapes, editor::view::Pixel{0.f, 0.f}, editor::view::Pixel{100.f, 50.f}, "/abs/Assets/botao.png",
                               editor::view::Rgba(255, 255, 255, 255), true);
    const auto& sl = shapes.shapes();
    check(sl.size() == 1 && sl[0].kind == editor::view::ShapeKind::Image && sl[0].text == "/abs/Assets/botao.png" && sl[0].fit,
          "image shape: o caminho e o encaixe (preserveAspect) chegam ao pintor");
  }
  { // formas 3D extras: indices validos, normais unitarias e faces viradas para fora (ver Mesh::addTri)
    const tool::Mesh shapes[] = {tool::Mesh::cylinder(), tool::Mesh::cone(), tool::Mesh::capsule(), tool::Mesh::wheel(), tool::Mesh::prism(3), tool::Mesh::prism(6)};
    const char* names[] = {"cylinder", "cone", "capsule", "wheel", "triangle prism", "hexagon prism"};
    for (size_t s = 0; s < 6; ++s) {
      const tool::Mesh& m = shapes[s];
      bool idxOk = !m.idx.empty() && m.idx.size() % 3 == 0 && m.normal.size() == m.pos.size(), outOk = true, nrmOk = true;
      for (uint32_t i : m.idx) if (i >= m.pos.size()) idxOk = false;
      for (const tool::Vec3& n : m.normal) if (std::fabs(std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z) - 1.f) > 1e-3f) nrmOk = false;
      for (size_t t = 0; idxOk && t + 2 < m.idx.size(); t += 3) {
        const tool::Vec3 a = m.pos[m.idx[t]], b = m.pos[m.idx[t + 1]], c = m.pos[m.idx[t + 2]], n = m.normal[m.idx[t]];
        const tool::Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
        const float g = (u.y * v.z - u.z * v.y) * n.x + (u.z * v.x - u.x * v.z) * n.y + (u.x * v.y - u.y * v.x) * n.z;
        if (g < -1e-7f) outOk = false;   // a face aponta para dentro
      }
      check(idxOk && nrmOk && outOk, (std::string("shape ") + names[s] + ": valid triangles, unit normals, faces point outwards").c_str());
    }
    const tool::Entity wheelE = ed.makeMesh("Roda", 7, 0, 0, 0);
    check(ed.meshOf(*ed.scene.world().get<MeshRenderer>(wheelE)) == &ed.wheel, "primitives: shape 7 (wheel) maps to its mesh");
    // C05: colisor automatico das primitivas. Cilindro = colisor de cilindro; cone e capsula = casco convexo; cubo = caixa.
    const tool::Entity cylE = ed.makeMesh("ColCil", 4, 0, 0, 0), coneE = ed.makeMesh("ColCone", 5, 0, 0, 0);
    const tool::Entity capE = ed.makeMesh("ColCap", 6, 0, 0, 0), cubeE = ed.makeMesh("ColCube", 0, 0, 0, 0);
    check(ed.colliderFor(cylE).type == Newtoon::ShapeType::Cylinder, "collider: cylinder primitive uses the cylinder collider");
    check(ed.colliderFor(coneE).type == Newtoon::ShapeType::CustomConvex && ed.colliderFor(capE).type == Newtoon::ShapeType::CustomConvex,
          "collider: cone and capsule primitives use their convex hull");
    check(ed.colliderFor(cubeE).type == Newtoon::ShapeType::Box, "collider: cube primitive keeps the box collider");
  { // Mesh Editor (D01): extrude de uma face do cubo. 4 vertices novos e 4 paredes, todas para fora
    auto m = editor::mesh_poly::fromMesh(tool::Mesh::cube(0.5f));
    const std::size_t v0 = m.v.size(), f0 = m.f.size();
    std::vector<std::uint8_t> sel(f0, 0);
    check(!editor::mesh_poly::extrudeRegion(m, sel, 0.25f, nullptr), "mesh edit: extrude without a selected face does nothing");
    sel[0] = 1;
    const bool ok = editor::mesh_poly::extrudeRegion(m, sel, 0.25f, nullptr);
    check(ok && m.v.size() == v0 + 4 && m.f.size() == f0 + 4 && m.isClosedManifold(), "mesh edit: extrude one face adds 4 vertices and 4 walls, still closed");
    bool outward = true;
    for (std::size_t fi = 0; fi < m.f.size(); ++fi) {
      tool::Vec3 c{0.f, 0.f, 0.f};
      for (const auto& l : m.f[fi].loops) c = c + m.v[l.v];
      const tool::Vec3 n = m.faceNormal(fi);
      if (n.x * c.x + n.y * c.y + n.z * c.z < -1e-6f) outward = false;   // o centro do cubo e a origem
    }
    check(outward, "mesh edit: every face points outwards after the extrude");
    const tool::Mesh out = m.toMesh();
    check(out.normal.size() == out.pos.size(), "mesh edit: normals rebuilt");
    const std::string obj = editor::mesh_edit::toObj(out);
    check(obj.find("\nf ") != std::string::npos && obj.find("\nvn ") != std::string::npos, "mesh edit: OBJ text has faces and normals");
  }
  { // Plano 53: casca 4-zonas + Sprite Editor 1.0 + Mesh Editor 1.0 (operacao -> verificacao -> undo)
    const auto layOpen = editor::tool_shell::computeLayout({0.f, 0.f, 900.f, 600.f}, true);
    const auto layClosed = editor::tool_shell::computeLayout({0.f, 0.f, 900.f, 600.f}, false);
    check(layOpen.showLeft && layOpen.showRight && layOpen.bottomOpen && layClosed.viewport.h > layOpen.viewport.h,
          "plan 53 shell: 4-zone layout computes and collapsible bottom panel restores viewport height");

    // Sprite Editor 1.0: fatiamento + pivo + colisor + pintura com alfa + camadas + undo.
    editor::sprite_slicing::SpriteSheetDoc doc;
    doc.texW = 32; doc.texH = 32;
    doc.setFromRects(editor::sprite_slicing::sliceByGridCount(32, 32, 2, 2), "hero");
    const std::size_t n0 = doc.slices.size();
    doc.duplicateSelected(2);
    check(doc.slices.size() == n0 + 1 && doc.undo() && doc.slices.size() == n0,
          "plan 53 sprite: duplicate slice + undo restores slice count");
    doc.applyColliderToSelected(editor::sprite_slicing::ColliderKind::Box, 1.f, 0.f);
    check(doc.slices[0].collider.kind == editor::sprite_slicing::ColliderKind::Box &&
          editor::sprite_slicing::exportSpriteJson(doc.slices, "a.png", 32, 32).find("\"collider\"") != std::string::npos &&
          doc.undo() && doc.slices[0].collider.kind == editor::sprite_slicing::ColliderKind::None,
          "plan 53 sprite: 2D collider + JSON export + undo");

    editor::sprite_paint::State sp;
    std::vector<std::uint8_t> blank(8 * 8 * 4, 0);
    editor::sprite_paint::begin(sp, "st.png", 8, 8, blank);
    sp.tool = editor::sprite_paint::Tool::Pencil;
    sp.color[0] = 180; sp.color[1] = 90; sp.color[2] = 40; sp.color[3] = 200;
    editor::sprite_paint::pushUndo(sp);
    editor::sprite_paint::strokeSegment(sp, 1, 1, 2, 1);
    check(sp.rgba[(1 * 8 + 1) * 4 + 3] == 200 && editor::sprite_paint::undo(sp) && sp.rgba[(1 * 8 + 1) * 4 + 3] == 0,
          "plan 53 sprite paint: pixel stroke with alpha + undo");
    editor::sprite_paint::addLayer(sp, "L2");
    check(sp.layers.size() == 2 && editor::sprite_paint::flattenLayers(sp) && sp.layers.size() == 1 &&
          editor::sprite_paint::undo(sp) && sp.layers.size() == 2,
          "plan 53 sprite layers: add + flatten + undo");

    // Mesh Editor 1.0: modificadores + glTF. Inset, loop cut e desfazer: test_mesh_editor_10 e selftest_mesh.hpp.
    namespace me = editor::mesh_edit;
    const auto cube = editor::mesh_poly::fromMesh(tool::Mesh::cube(0.5f));
    auto mir = cube, tri = cube, dec = editor::mesh_poly::fromMesh(tool::Mesh::sphere(0.5f, 24, 12)), off = cube;
    const std::size_t decFaces = dec.toMesh().idx.size() / 3;
    check(editor::meshModifiersApply(mir, {{me::ModifierKind::Mirror, true, 0, 1.f}}) && mir.isClosedManifold(), "plan 53 mesh: Mirror modifier keeps the cube closed");
    check(editor::meshModifiersApply(tri, {{me::ModifierKind::Triangulate, true, 0, 1.f}}) && tri.f.size() == 12 && tri.isClosedManifold(), "plan 53 mesh: Triangulate gives 12 closed triangles");
    check(editor::meshModifiersApply(dec, {{me::ModifierKind::Decimate, true, 0, 0.5f}}) && dec.f.size() < decFaces && dec.isClosedManifold(), "plan 53 mesh: Decimate reduces the sphere and keeps it closed");
    check(!editor::meshModifiersApply(off, {{me::ModifierKind::Mirror, false, 0, 1.f}}) && off.hash() == cube.hash(), "plan 53 mesh: a disabled modifier does nothing");
    check(me::toGltf(cube.toMesh()).find("\"version\": \"2.0\"") != std::string::npos, "plan 53 mesh: glTF 2.0 export");
  }
  }
  { // bloco padrao da cena no Narrative: um unico bloco fixo com o nome da cena, que acompanha a renomeacao
    editor::NarrativeModel np;
    np.setScene("Fase 1");
    auto countPinned = [&] { int k = 0; const auto* nodes = np.graph().find("nodes"); if (nodes) for (auto& n : nodes->items()) k += n.has("pinned") ? 1 : 0; return k; };
    check(countPinned() == 1, "narrative: the scene block is created once");
    np.setScene("Fase 2");
    const auto* nodes = np.graph().find("nodes");
    check(countPinned() == 1 && nodes && nodes->items()[0]["label"].asString() == "Fase 2", "narrative: the scene block follows the scene name without duplicating");
    tool::narr::Program prog; std::string err;
    check(tool::narr::Compiler().compile(np.graph(), prog, err), "narrative: a graph with the scene block compiles");
  }
  { // codigo da cena + Narrative em Play
    ed.sceneInfo.name = "STest"; ed.sceneInfo.narrative.clear(); ed.sceneInfo.script.clear();
    const bool made = ed.ensureSceneCode();
    check(made && fs::exists(ed.project.resolve(ed.sceneInfo.narrative)) && fs::exists(ed.project.resolve(ed.sceneInfo.script)), "scene code: graph + script are attached to the scene automatically");
    ed.startPlay(); check(ed.narrRun && ed.vars.count("score") == 1, "narrative: graph compiled and runs on Play (Start fired, variables visible to the UI)");
    ed.uiEvents.push_back("add_score"); ed.tick(1.0 / 60.0);
    check(ed.vars["score"] == 1.f, "ui button event add_score raises the 'score' variable");
    check(fs::exists(ed.project.root / "Saves" / "slot1.save.json"), "narrative: SavePoint wrote Saves/slot1.save.json");
    ed.stopPlay(); check(!ed.narrRun, "narrative: stopping Play ends the runtime");
  }
  runScriptChecks(ed, check);
  runScriptPlayChecks(ed, check);
  runInputActionChecks(ed, check);
  runScriptTargetChecks(ed, check);
  runEditorUsabilityChecks(ed, check);
  selfTestPhysicsLinks(t);
  runPlayRestoreChecks(ed, check);
  runFullscreenChecks(ed, check);
  runSpritePlayChecks(ed, check); runPlayQueryChecks(ed, check); runSceneFlowChecks(ed, check);
  runGame2DChecks(ed, check);
  runSceneLayerChecks(ed, check);
  runLayerSpotlightChecks(ed, check); runSceneOrganizeChecks(ed, check);
  runMcpScriptChecks(ed, check);
  runMcpCommandChecks(ed, check);
  runMcpAssetChecks(ed, t.samplesDir, check);
  { // teste de ECS: N esferas filhas do ECScall, criadas durante o Play; o Stop desfaz tudo
    tool::World& w = ed.scene.world();
    size_t physBefore = 0; w.each<PhysicsComp>([&](tool::Entity e, PhysicsComp&) { if (!w.has<Inactive>(e)) ++physBefore; });
    const float previousSimRadius = ed.sceneInfo.physics.simRadius;
    ed.sceneInfo.physics.simRadius = 100.f;
    runConsoleCommand(ed, "test ecsf: 100");   // com fisica; perFrame = 1 -> 100 quadros
    check(ed.playing, "ECS test starts Play by itself");
    for (int i = 0; i < 120; ++i) ed.tick(1.0 / 60.0);
    tool::Entity call = ed.findByName("ECScall");
    int children = 0; w.each<Parent>([&](tool::Entity, Parent& pa) { if (pa.e == call) ++children; });
    check(children == 100, "ECS test: 100 spheres are children of ECScall");
    check(ed.play.ents.size() == physBefore + 100, "ECS test: each sphere gets a Newtoon body (one rebuild per frame)");
    check(ed.play.culled.size() == ed.play.ents.size(), "ECS test: runtime bodies keep simulation-culling state aligned");
    check(w.get<SpawnerComp>(call) && w.get<SpawnerComp>(call)->spawned == 100 && !w.get<SpawnerComp>(call)->armed, "ECS test: spawner finished and disarmed");
    ed.stopPlay();
    ed.sceneInfo.physics.simRadius = previousSimRadius;
    int leftover = 0; w.each<Name>([&](tool::Entity, Name& nm) { if (std::string(nm.text) == "sphere") ++leftover; });
    check(leftover == 0, "ECS test: Stop removes every sphere");
    ed.scene.world().destroy(ed.findByName("ECScall"));
  }
  { // "test ecs: N" (sem fisica): N instancias com MoverComp, nenhum corpo Newtoon, e a posicao muda no tempo
    tool::World& w = ed.scene.world();
    runConsoleCommand(ed, "test ecs: 50");
    check(ed.playing, "test ecs starts Play by itself");
    const size_t bodiesAtStart = ed.play.ents.size();   // corpos da propria cena, criados ao entrar no Play
    for (int i = 0; i < 120; ++i) ed.tick(1.0 / 60.0);
    int movers = 0, withPhysics = 0;
    tool::Entity first{};
    w.each<MoverComp>([&](tool::Entity e, MoverComp&) { if (movers == 0) first = e; ++movers; if (w.has<PhysicsComp>(e)) ++withPhysics; });
    check(movers == 50, "test ecs: 50 instances carry MoverComp");
    check(withPhysics == 0, "test ecs: instances have no PhysicsComp (no physics)");
    check(ed.play.ents.size() == bodiesAtStart, "test ecs: no Newtoon body is created");
    const Transform* t0 = w.get<Transform>(first);
    const float x0 = t0 ? t0->pos[0] : 0.f, y0 = t0 ? t0->pos[1] : 0.f, z0 = t0 ? t0->pos[2] : 0.f;
    for (int i = 0; i < 60; ++i) ed.tick(1.0 / 60.0);
    const Transform* t1 = w.get<Transform>(first);
    const float moved = t1 ? std::fabs(t1->pos[0] - x0) + std::fabs(t1->pos[1] - y0) + std::fabs(t1->pos[2] - z0) : 0.f;
    check(moved > 0.01f, "test ecs: an instance moves over time");
    ed.stopPlay();
    int leftover = 0; w.each<MoverComp>([&](tool::Entity, MoverComp&) { ++leftover; });
    check(leftover == 0, "test ecs: Stop removes every mover");
    ed.scene.world().destroy(ed.findByName("ECScall"));
  }
  { // comandos do Console
    runConsoleCommand(ed, "help");
    runConsoleCommand(ed, "xyz");
    check(!ed.playing, "console: unknown command does nothing");
    // "preset: N" troca o preset grafico (e o valor fora da faixa e recusado sem mudar nada).
    const int presetBefore = ed.graphicsPreset;
    runConsoleCommand(ed, "preset: 4");
    check(ed.graphicsPreset == 4, "console: 'preset: 4' selects Ultra");
    runConsoleCommand(ed, "preset: 9");
    check(ed.graphicsPreset == 4, "console: 'preset: 9' is refused and keeps the preset");
    runConsoleCommand(ed, "preset: 0");
    check(ed.graphicsPreset == 0, "console: 'preset: 0' selects Ultra Low");
    runConsoleCommand(ed, "preset: 2");
    check(ed.graphicsPreset == 2, "console: 'preset: 2' selects Standard");
    ed.graphicsPreset = presetBefore;
    ::editor::applyGraphicsPreset(ed.graphicsPreset, ed.sceneInfo.render, ed.renderScale, ed.renderScaleSet, ed.aaMode);
  }
  { // Q-190: tamanho interno da vista pela contagem de vistas visiveis (o selftest nao tem dock: testa a politica pura)
    int w = 0, h = 0;
    ::editor::viewBudgetSize(1, 800.f, 450.f, w, h);
    check(w == 1920 && h == 1080, "view policy: one view renders at 1920x1080 whatever the panel size");
    ::editor::viewBudgetSize(2, 3000.f, 1688.f, w, h);
    check(w == 1280 && h == 720, "view policy: two views render at 1280x720 each");
    ::editor::viewBudgetSize(2, 1000.f, 1000.f, w, h);
    check(w == 960 && h == 960, "view policy: a square panel keeps the pixel budget and the panel aspect");
    ::editor::viewBudgetSize(1, 0.f, 0.f, w, h);
    check(w == 1920 && h == 1080, "view policy: an empty panel falls back to 16:9");
  }
  { // F4: "Particle" no menu + Create da Hierarquia cria um objeto com ParticleFxComp (fumaca) e "Particle (fire)" o de fogo
    tool::World& w = ed.scene.world();
    const tool::Entity pa = fxlib::makeParticleObject(ed, 0), pb = fxlib::makeParticleObject(ed, 1);
    check(w.has<ParticleFxComp>(pa) && w.has<Transform>(pa) && w.has<Name>(pa), "hierarchy create: Particle makes an object with Transform, Name and ParticleFxComp");
    check(w.get<ParticleFxComp>(pa)->fx.shader == tool::particles::ShaderKind::Alpha && w.get<ParticleFxComp>(pb)->fx.shader == tool::particles::ShaderKind::Bloom,
          "hierarchy create: the Particle objects start with the smoke (alpha) and fire (bloom) presets");
    check(std::string(w.get<Name>(pa)->text) == "Particle", "hierarchy create: the new object is named Particle");
    w.get<Transform>(pa)->pos[0] = 4.f; ed.updateFx(1.f / 30.f);
    check(w.get<Transform>(pa)->pos[0] == 4.f, "hierarchy create: the Particle object moves like any object");
    w.destroy(pa); w.destroy(pb); ed.fxRt.clear();
  }
  { // F5: cena antiga com o ParticleComp (chave "particles") converte para ParticleFxComp mantendo taxa, maximo, cores, area, rota, redemoinho e rebote
    tool::World& w = ed.scene.world();
    const char* oldScene = R"({"name":"VelhoFogo","particles":{"emitting":true,"loop":true,"max":321,"rate":77,"lifetime":2,"speed":4,"spread":33,
      "size":0.5,"sizeEnd":0.1,"gravityScale":-0.5,"bounce":0.6,"floorY":1.5,"color":[0.1,0.2,0.3],"color2":[0.4,0.4,0.4],"color3":[0.7,0.7,0.7],"colorEnd":[1,0.9,0.8],
      "alpha":0.5,"form":3,"area":1,"areaSize":[2,0.4,3],"fadeOpacity":true,"fadeDelay":1,"route":false,"tornado":false}})";
    const char* oldRoute = R"({"name":"VelhaRota","particles":{"max":50,"rate":10,"route":true,"routePts":[[0,0,0],[1,0,0],[2,0,0]],"tornado":true,"tornadoSpeed":2,"tornadoRadius":1.2,"tornadoHeight":5}})";
    const char* oldTornado = R"({"name":"VelhoTornado","particles":{"max":60,"rate":20,"tornado":true,"tornadoSpeed":2,"tornadoRadius":1.2,"tornadoHeight":5,"area":2,"areaSize":[4,4,4]}})";
    auto j1 = tool::Json::parse(oldScene), j2 = tool::Json::parse(oldRoute), j3 = tool::Json::parse(oldTornado);
    check(j1 && j2 && j3, "old scene: the sample JSON parses");
    if (j1 && j2 && j3) {
      const tool::Entity e1 = loadEntity(ed.scene, *j1), e2 = loadEntity(ed.scene, *j2), e3 = loadEntity(ed.scene, *j3);
      ParticleFxComp* c1 = w.get<ParticleFxComp>(e1);
      check(c1 && c1->maxParticles == 321 && c1->playing && std::fabs(c1->fx.emitter.rate - 77.f) < 1e-4f, "old scene: ParticleComp becomes ParticleFxComp with the same rate and maximum");
      const tool::particles::Module* col = c1 ? fxmod::find(c1->fx, tool::particles::ModuleKind::ColorOverLife) : nullptr;
      check(col && col->stops == 4 && c1->fx.init.color == tool::particles::packColor(0.1f, 0.2f, 0.3f, 0.5f), "old scene: the four colors and the opacity are kept");
      check(c1 && c1->fx.emitter.shape == tool::particles::EmitShape::Box && std::fabs(c1->fx.emitter.boxHalf[2] - 1.5f) < 1e-4f && c1->fx.form == 3, "old scene: spawn area (box) and particle shape are kept");
      const tool::particles::Module* fl = c1 ? fxmod::find(c1->fx, tool::particles::ModuleKind::Floor) : nullptr;
      check(fl && std::fabs(fl->bounce - 0.6f) < 1e-5f && fl->floorY == 1.5f && fxmod::find(c1->fx, tool::particles::ModuleKind::Gravity) != nullptr, "old scene: floor bounce and own gravity are kept");
      ParticleFxComp* c2 = w.get<ParticleFxComp>(e2);
      const tool::particles::Module* rt = c2 ? fxmod::find(c2->fx, tool::particles::ModuleKind::Route) : nullptr;
      check(c2 && c2->maxParticles == 50 && rt && rt->routeCount == 3 && rt->pts[2][0] == 2.f && !fxmod::find(c2->fx, tool::particles::ModuleKind::Swirl), "old scene: the route is kept and wins over the tornado");
      ParticleFxComp* c3 = w.get<ParticleFxComp>(e3);
      const tool::particles::Module* sw = c3 ? fxmod::find(c3->fx, tool::particles::ModuleKind::Swirl) : nullptr;
      check(sw && sw->swirlTurns == 2.f && sw->swirlHeight == 5.f && c3->fx.emitter.shape == tool::particles::EmitShape::Sphere && std::fabs(c3->fx.emitter.radius - 2.f) < 1e-4f, "old scene: the tornado and the sphere spawn area are kept");
      // Depois de carregar nao sobra nada do sistema antigo: ao salvar so existe particlesFx, e a cena regravada abre igual.
      const tool::Json s1 = saveEntity(ed.scene, e1);
      check(s1.has("particlesFx") && !s1.has("particles"), "old scene: after loading, no old particle component is left (saved as particlesFx only)");
      const tool::Entity e1b = loadEntity(ed.scene, s1);
      ParticleFxComp* c1b = w.get<ParticleFxComp>(e1b);
      check(c1b && c1b->maxParticles == 321 && std::fabs(c1b->fx.emitter.rate - 77.f) < 1e-4f, "old scene: the converted scene saved and reopened keeps rate and maximum");
      // O objeto convertido simula: respeita o maximo.
      for (int i = 0; i < 60; ++i) ed.updateFx(1.f / 30.f);
      const auto it2 = ed.fxRt.find(e2.index);
      check(it2 != ed.fxRt.end() && it2->second.sys && it2->second.sys->alive() > 0 && it2->second.sys->alive() <= 50, "old scene: the converted emitter simulates and respects the maximum");
      w.destroy(e1); w.destroy(e2); w.destroy(e3); w.destroy(e1b); ed.fxRt.clear();
    }
  }
  { // particulas (biblioteca): objeto com o preset de fumaca, simulacao, quads, Stop, JSON invalido, cena e cena antiga
    tool::World& w = ed.scene.world();
    const tool::Entity fe = ed.make("FxSmoke");
    ParticleFxComp& pf = w.add<ParticleFxComp>(fe);
    auto findTurb = [](tool::particles::Effect& fx) -> tool::particles::Module* {
      if (auto* m = fxmod::find(fx, tool::particles::ModuleKind::CurlTurbulence)) return m;
      return fxmod::find(fx, tool::particles::ModuleKind::Turbulence);
    };
    check(fxlib::applyPreset(ed, pf, 0) && pf.fx.shader == tool::particles::ShaderKind::Alpha && findTurb(pf.fx) != nullptr,
          "particle fx: the smoke preset loads (alpha shader, turbulence module)");
    check(fs::exists(ed.project.root / "Effects" / "smoke.json") && fs::exists(ed.project.root / "Effects" / "fire.json") && fs::exists(ed.project.root / "Effects" / "fluid.json"),
          "particle fx: the presets are written to <project>/Effects");
    check(findTurb(pf.fx)->every == 1, "particle fx: turbulence updates every frame by default (every = 1)");
    for (int i = 0; i < 60; ++i) ed.updateFx(1.f / 30.f);
    auto itFx = ed.fxRt.find(fe.index);
    check(itFx != ed.fxRt.end() && itFx->second.sys && itFx->second.sys->alive() > 0, "particle fx: after N frames there are live particles");
    tool::particles::QuadBatch qb;
    const float R[3] = {1, 0, 0}, U[3] = {0, 1, 0}, F[3] = {0, 0, -1};
    tool::particles::buildQuads(*itFx->second.sys, tool::particles::QuadView::billboard(R, U, F), qb);
    check(qb.quads.size() == itFx->second.sys->alive() && qb.shader == tool::particles::ShaderKind::Alpha && qb.soft > 0.f, "particle fx: one quad per live particle, with the effect's shader and soft distance");
    { // ordenacao de tras para frente: o quad mais longe da camera vem primeiro
      std::vector<tool::particles::QuadInstance> in(3), out; tool::particles::QuadSortScratch sc;
      const float zs[3] = {-1.f, -9.f, -4.f};
      for (int i = 0; i < 3; ++i) { in[static_cast<size_t>(i)] = {}; in[static_cast<size_t>(i)].cz = zs[i]; }
      const float eye[3] = {0, 0, 0};
      tool::particles::sortQuadsBackToFront(in, eye, F, out, sc);
      check(out.size() == 3 && out[0].cz == -9.f && out[1].cz == -4.f && out[2].cz == -1.f, "particle fx: alpha quads are sorted back to front");
    }
    // Turbulencia: so a taxa de amostragem muda quando pedido; o padrao nao muda o resultado.
    pf.cmd = 2; ed.updateFx(0.f);
    check(!pf.playing, "particle fx: Pause stops the simulation");
    const tool::u32 aliveBefore = itFx->second.sys->alive();
    ed.updateFx(1.f / 30.f);
    check(itFx->second.sys->alive() == aliveBefore, "particle fx: paused particles do not move or die");
    pf.cmd = 1; ed.updateFx(1.f / 30.f);
    check(pf.playing, "particle fx: Play resumes");
    pf.cmd = 3; ed.updateFx(0.f);
    check(!pf.playing && itFx->second.sys->alive() == 0, "particle fx: Stop clears every particle");
    tool::particles::buildQuads(*itFx->second.sys, tool::particles::QuadView::billboard(R, U, F), qb);
    check(qb.quads.empty(), "particle fx: no quads after Stop");
    // JSON invalido: rejeitado com aviso, o componente nao muda
    const std::string before = tool::particles::effectToJson(pf.fx).dump();
    check(!tool::particles::effectFromText("{\"modules\":[{\"type\":\"nao_existe\"}]}") && !tool::particles::effectFromText("{\"shader\":\"xyz\"}") &&
          !tool::particles::effectFromText("{\"emitter\":{\"shape\":\"cubo\"}}") && !tool::particles::effectFromText("{\"soft\":-1}") && !tool::particles::effectFromText("nao e json"),
          "particle fx: invalid effect JSON is rejected (module, shader, shape, soft distance, malformed)");
    { std::ofstream bad(ed.project.root / "Effects" / "ruim.json", std::ios::binary); bad << "{\"emitter\":{\"shape\":\"cubo\"}}"; }
    check(!fxlib::loadFile(ed, pf, "Effects/ruim.json") && tool::particles::effectToJson(pf.fx).dump() == before, "particle fx: loading an invalid effect file is refused and the component is unchanged");
    check(!fxlib::loadFile(ed, pf, "../fora.json") && !fxlib::loadFile(ed, pf, "Effects/nao_existe.json"), "particle fx: a path outside the project or a missing file is refused");
    check(fxlib::loadFile(ed, pf, "Effects/fire.json") && pf.fx.shader == tool::particles::ShaderKind::Bloom && pf.fx.emissive > 0.f, "particle fx: a valid effect file loads (fire: bloom shader with emissive)");
    // Cena: ida e volta do componente (efeito completo) e cena antiga so com ParticleComp
    pf.maxParticles = 1234; pf.mode2D = true;
    findTurb(pf.fx)->every = 3;
    const tool::Json saved = saveEntity(ed.scene, fe);
    check(saved.has("particlesFx") && !saved.has("particles"), "particle fx: the scene saves the component under particlesFx");
    const tool::Entity fe2 = loadEntity(ed.scene, saved);
    ParticleFxComp* back = w.get<ParticleFxComp>(fe2);
    check(back && back->maxParticles == 1234 && back->mode2D && back->fx.shader == tool::particles::ShaderKind::Bloom &&
              findTurb(back->fx)->every == 3,
          "particle fx: the component survives save and load (shader, 2D mode, pool size, turbulence rate)");
    // Fluido no componente: a flag vai na cena, e o sistema de fluido gera quads (uma particula viva = um quad).
    pf.fluid = true;
    const tool::Json fluidSaved = saveEntity(ed.scene, fe);
    const tool::Entity fe4 = loadEntity(ed.scene, fluidSaved);
    check(w.has<ParticleFxComp>(fe4) && w.get<ParticleFxComp>(fe4)->fluid, "particle fluid: the fluid flag survives save and load");
    {
      fluid::Sim fs;
      fs.emitters.push_back(fluid::Emitter{});
      fs.emitters[0].rate = 200.f;
      for (int k = 0; k < 30; ++k) fs.step(1.f / 60.f);
      std::vector<tool::particles::QuadInstance> quads;
      fxlib::buildFluidQuads(fs, quads);
      check(!quads.empty() && quads.size() == fs.alive(), "particle fluid: each live fluid particle becomes one quad");
    }
    tool::Json old = tool::Json::object(); old.set("name", "Velho"); old.set("particles", tool::Json::object());
    const tool::Entity fe3 = loadEntity(ed.scene, old);
    check(w.has<ParticleFxComp>(fe3) && w.get<ParticleFxComp>(fe3)->maxParticles == 200 && std::fabs(w.get<ParticleFxComp>(fe3)->fx.emitter.rate - 40.f) < 1e-4f,
          "particle fx: an old scene object with an empty ParticleComp loads as a ParticleFxComp with the old defaults (rate 40, max 200)");
    w.destroy(fe); w.destroy(fe2); w.destroy(fe3); ed.fxRt.clear();
    // Taxa de amostragem: every = 4 aplica a turbulencia em 1 de cada 4 quadros (por chunk); o padrao (1) e o de sempre.
    tool::particles::Effect e1 = *tool::particles::effectFromText(tool::particles::kPresetSmoke);
    tool::particles::Effect e4 = e1; findTurb(e4)->every = 4;
    tool::particles::ParticleSystem s1(e1, 2000), s4(e4, 2000), s1b(e1, 2000);
    for (int i = 0; i < 40; ++i) { s1.update(1.f / 30.f, false); s4.update(1.f / 30.f, false); s1b.update(1.f / 30.f, false); }
    auto sumX = [](const tool::particles::ParticleSystem& s) { double t = 0; for (tool::u32 c = 0; c < s.pool().chunkCount(); ++c) for (tool::u32 i = 0; i < s.pool().chunk(c).count; ++i) t += s.pool().chunk(c).px[i]; return t; };
    check(sumX(s1) == sumX(s1b) && sumX(s1) != sumX(s4), "particle fx: default turbulence rate is deterministic; every = 4 changes the result");
  }
  { // objetos inativos, acao send e culling
    tool::World& w = ed.scene.world();
    const tool::Entity sa = ed.make("SndA"), sb = ed.make("SndB");
    ed.setActiveByName("SndA", false);
    check(w.has<Inactive>(sa), "setActive false marks the object inactive");
    ed.setActiveByName("SndA", true);
    check(!w.has<Inactive>(sa), "setActive true makes it active again");
    ed.objectInbox.clear(); ed.narrPending.clear();
    ed.sendEvent("SndB", "hit");
    check(ed.objectInbox[sb.index].size() == 1 && ed.objectInbox[sb.index][0] == "hit", "send delivers the event to the object by name");
    check(ed.narrPending.size() == 1, "send also queues the event for the narrative graph (fired after the frame)");
    ed.sendEvent("*", "all");
    check(ed.objectInbox[sa.index].size() == 1, "send to * reaches every object");
    tool::Camera cam; cam.eye = {0, 0, 5}; cam.target = {0, 0, 0}; cam.up = {0, 1, 0}; cam.fovY = 0.9f; cam.nearZ = 0.1f; cam.farZ = 100.f;
    const auto pl = Editor::framePlanes(cam, 640, 360);
    auto inside = [&](tool::Vec3 pt, float r) { for (const auto& p : pl) if (p.x * pt.x + p.y * pt.y + p.z * pt.z + p.w < -r) return false; return true; };
    check(inside({0, 0, 0}, 0.5f) && !inside({0, 0, 20}, 0.5f) && !inside({50, 0, 0}, 0.5f), "frustum: object in front is kept, behind or far to the side is culled");
    ed.scene.world().destroy(sa); ed.scene.world().destroy(sb);
  }
  { // pause
    ed.startPlay(); ed.paused = true; const float sun0 = ed.sunRuntime; ed.sunRuntime = sun0; ed.tick(1.0);
    check(ed.sunRuntime == sun0, "pause: tick does nothing while paused"); ed.stopPlay(); check(!ed.paused, "pause: stopping Play clears the pause");
  }
}

} // namespace editor
