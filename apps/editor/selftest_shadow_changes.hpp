// Autoteste do cache de sombra por volume (processo 122): so refaz a cascata ou a face que um caster tocou, e a imagem e igual a de
// refazer tudo. O casterKey muda a cada passo, como no Play, onde sempre ha algum Transform mudando.
#pragma once
#include "selftest_rhi.hpp"
#include "selftest_rt_normals.hpp"   // maxChannelDiff

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace editor {

struct ShadowStep { const char* name; std::function<void()> change; bool redraw; };
struct ShadowShot { std::vector<tool::u8> px; tool::render::ShadowCacheStats st; };

// Cena pequena: chao, uma caixa que se move perto da luz pontual, outra longe de tudo e uma que nao faz sombra.
class ShadowChangeScene {
public:
  ShadowChangeScene(tool::GpuRenderer& gr, const tool::Mesh& plane, const tool::Mesh& cube, bool viaEm) : gr_(gr), viaEm_(viaEm) {
    using namespace tool;
    objs_ = {{&plane, Mat4::scale({40.f, 1.f, 40.f}), true, {}}, {&cube, at(2.f, 0.6f), true, {}}, {&cube, at(300.f, 0.6f), true, {}}, {&cube, at(-2.f, 0.6f), false, {}}};
    if (viaEm_) for (Obj& o : objs_) add(o);
  }
  std::vector<ShadowStep> steps() {
    return {{"parado", [] {}, false},
            {"objeto sem sombra anda perto da luz", [this] { move(3, at(-2.4f, 0.6f)); }, false},
            {"objeto distante anda", [this] { move(2, at(305.f, 0.6f)); }, false},
            {"objeto anda perto da luz", [this] { move(1, at(2.3f, 0.6f)); }, true},
            {"objeto sai do alcance", [this] { move(1, at(300.f, 0.6f)); }, true},
            {"parado depois de sair", [] {}, false},
            {"objeto volta", [this] { move(1, at(2.f, 0.6f)); }, true},
            {"deixa de fazer sombra", [this] { cast(false); }, true},
            {"volta a fazer sombra", [this] { cast(true); }, true},
            {"objeto apagado", [this] { erase(); }, true},
            {"parado no fim", [] {}, false}};
  }
  ShadowShot frame(tool::u64 casterKey) {
    using namespace tool;
    LightingSettings ls; ls.ssao = false; ls.bloom = false; ls.shadows = true;
    LightRig rig; rig.configure(ls);
    Camera cam; cam.eye = {0.f, 5.f, 8.f}; cam.target = {0.f, 0.f, 0.f};
    const Mat4 view = Mat4::lookAt(cam.eye, cam.target, cam.up), proj = cam.projection(96.f, 96.f, false);
    Light sun; sun.type = LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 1.5f; sun.castShadow = true;
    Light lamp; lamp.type = LightType::Point; lamp.position = {0.f, 3.f, 0.f}; lamp.range = 8.f; lamp.intensity = 40.f; lamp.castShadow = true;
    (void)rig.build({sun, lamp}, {0.1f, 0.1f, 0.1f}, cam.eye, view, proj.m[0][0], proj.m[1][1], cam.nearZ, cam.farZ);
    gr_.setEntityManager(viaEm_ ? &em_ : nullptr);
    gr_.begin(cam, {0.1f, 0.1f, 0.1f});
    gr_.setLighting(rig, view, proj, true, casterKey, 0, 77u);
    if (!viaEm_) for (const Obj& o : objs_) { Material m; m.castShadow = o.casts; gr_.draw(*o.mesh, o.world, m); }
    gr_.end();
    ShadowShot out; out.st = gr_.renderStats().shadowCache;
    u32 w = 0, h = 0;
    if (!gr_.readback(out.px, w, h)) out.px.clear();
    return out;
  }
  ~ShadowChangeScene() { gr_.setEntityManager(nullptr); }

private:
  struct Obj { const tool::Mesh* mesh; tool::Mat4 world; bool casts; tool::render::ProxyHandle h; };
  static tool::Mat4 at(float x, float y) { return tool::Mat4::translation({x, y, 0.f}); }
  static tool::u32 flagsOf(bool casts) { return tool::render::kProxyVisible | (casts ? static_cast<tool::u32>(tool::render::kProxyCastShadow) : 0u); }
  void add(Obj& o) {
    tool::render::EntityManager::ProxyDesc d;
    d.mesh = em_.registerMesh(*o.mesh); d.material = em_.registerMaterial(tool::render::EmMaterialKey{}); d.world = o.world;
    d.params = tool::render::makeProxyParams(tool::Material{}); d.flags = flagsOf(o.casts);
    o.h = em_.add(d);
  }
  void move(std::size_t i, const tool::Mat4& w) { objs_[i].world = w; if (viaEm_) (void)em_.setWorld(objs_[i].h, w); }
  void cast(bool on) { objs_[1].casts = on; if (viaEm_) (void)em_.setFlags(objs_[1].h, flagsOf(on)); }
  void erase() { if (viaEm_) (void)em_.remove(objs_[1].h); objs_.erase(objs_.begin() + 1); }

  tool::GpuRenderer& gr_;
  bool viaEm_;
  tool::render::EntityManager em_;
  std::vector<Obj> objs_;
};

inline std::vector<ShadowShot> runShadowSteps(tool::GpuRenderer& gr, const tool::Mesh& plane, const tool::Mesh& cube, bool viaEm, bool full) {
  gr.setShadowFull(full);
  ShadowChangeScene scene(gr, plane, cube, viaEm);
  tool::u64 key = full ? 1000u : 1u;
  std::vector<ShadowShot> out;
  out.push_back(scene.frame(key));
  for (const ShadowStep& s : scene.steps()) { s.change(); out.push_back(scene.frame(++key)); }
  gr.setShadowFull(false);
  return out;
}

template <class Check>
void selfTestShadowChanges(tool::GpuRenderer& gr, const tool::Mesh& plane, const tool::Mesh& cube, const char* tag, const Check& check) {
  for (const bool em : {false, true}) {
    if (em && !gr.entityManagerShadowsSupported()) { std::printf("  skip: sombra por volume com Entity Manager (%s)\n", tag); continue; }
    const auto cached = runShadowSteps(gr, plane, cube, em, false), full = runShadowSteps(gr, plane, cube, em, true);
    std::vector<ShadowStep> names;
    { ShadowChangeScene scene(gr, plane, cube, em); names = scene.steps(); for (ShadowStep& s : names) s.change = nullptr; }
    const std::string where = std::string(" (") + tag + (em ? ", Entity Manager): " : ", objetos soltos): ");
    for (std::size_t i = 0; i < names.size(); ++i) {
      const auto& st = cached[i + 1].st;
      const int diff = maxChannelDiff(cached[i + 1].px, full[i + 1].px);
      std::printf("  sombra por volume%s%s: cascatas %llu, faces %llu, diferenca %d\n", where.c_str(), names[i].name,
                  static_cast<unsigned long long>(st.csmCascadesRendered), static_cast<unsigned long long>(st.pointFacesRendered), diff);
      check(diff == 0, ("Sombra" + where + names[i].name + ": imagem igual a de refazer tudo").c_str());
      if (names[i].redraw) check(st.csmCascadesRendered > 0 && st.pointFacesRendered > 0 && st.pointFacesRendered < 6, ("Sombra" + where + names[i].name + ": refaz so as faces tocadas").c_str());
      else check(st.csmCascadesRendered == 0 && st.pointFacesRendered == 0, ("Sombra" + where + names[i].name + ": nao refaz nenhum mapa").c_str());
    }
    check(full[1].st.csmCascadesRendered > 0 && full[1].st.pointFacesRendered == 6, ("Sombra" + where + "o modo de comparacao refaz tudo").c_str());
    check(maxChannelDiff(cached[3].px, cached[5].px) > 0, ("Sombra" + where + "a cena de teste mostra a sombra que some").c_str());
  }
}

std::uint64_t& viewLayerMask(Editor& ed);   // editor_render_scene.cpp: mascara de camadas da vista que esta sendo desenhada

// O que tira ou poe um caster na vista sem mover ninguem tem de mudar a chave das sombras.
template <class Check>
void checkShadowKeyInputs(Editor& ed, const Check& check) {
  const std::uint64_t mask = viewLayerMask(ed);
  const bool active = ed.renderWorldMatCacheActive_;
  const tool::Entity box = ed.makeMesh("ShadowKeyBox", 0, 0.f, 1.f, 0.f);
  const auto key = [&] {
    ed.casterHashFrameValid_ = false; ed.renderWorldMatCacheActive_ = true; ed.beginWorldMatFrame();
    return ed.shadowContentKey(tool::Camera{}, {});
  };
  const std::uint64_t still = key();
  check(still == key(), "Sombra, chave: igual quando nada muda");
  viewLayerMask(ed) = ~2ull;
  check(key() != still, "Sombra, chave: muda com a mascara de camadas da vista");
  viewLayerMask(ed) = mask;
  const std::uint64_t before = key();
  ed.scene.world().add<RenderLayerComp>(box, RenderLayerComp{});
  check(key() != before, "Sombra, chave: muda quando o objeto troca de camada");
  const auto model = [&] { (void)ed.lib.registerProceduralMesh("selftest:shadow_key", tool::Mesh::cube()); };
  model();
  const std::uint64_t first = key();
  model();
  check(key() != first, "Sombra, chave: muda quando um modelo e trocado por outro com a mesma contagem");
  ed.lib.invalidate("selftest:shadow_key");
  ed.destroy(box);
  ed.renderWorldMatCacheActive_ = active;
  ed.casterHashFrameValid_ = false;
}

} // namespace editor
