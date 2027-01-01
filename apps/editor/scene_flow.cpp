// Corpos de scene_flow.hpp.
#include "scene_flow.hpp"

#include "canvas_paint.hpp"
#include "play_start.hpp"
#include "play_sound.hpp"
#include "scene_loader.hpp"
#include "view_overlays.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace editor::scene_flow {

enum class Phase { Idle, Leaving, Covering, Revealing };

struct Flow {
  std::optional<SceneFile> home;                              // cena editada, enquanto outra roda
  std::map<std::string, std::unique_ptr<SceneLoader>> loads;  // cenas pedidas: carregando ou prontas
  std::set<std::string> broken;                               // cenas que falharam: avisa uma vez por Play
  std::string asked;                                          // ultimo alvo pedido: sceneProgress() e changeSceneOnLoad()
  Request look;                                               // opcoes desse pedido
  std::optional<Request> mini, change;                        // mini cena que vai entrar; troca que vai acontecer
  std::optional<Request> next;                                // pedido feito durante uma troca: so o ultimo
  Phase phase = Phase::Idle;
  Request going;                                              // troca em andamento; target = cena que entra
  float clock = 0.f;                                          // tempo na fase
  float waited = 0.f;                                         // tempo com imagem ou mini cena, para minTime
  std::string imagePath;
  tool::VoiceId music{};
};

namespace {

Flow& flowOf(Editor& ed) {
  if (!ed.play.flow) ed.play.flow = std::make_shared<Flow>();
  return *ed.play.flow;
}

void fail(Editor& ed, const std::string& scene, const std::string& why) {
  std::string known;
  for (const std::string& n : ed.sceneList) known += (known.empty() ? "" : ", ") + n;
  tool::debug().report("TOOL-S014", tool::Severity::Error,
                       "scene change: '" + scene + "': " + why + ". The current scene keeps running. Scenes: " + known);
}

// "capa" = Assets/Images/capa.png; com barra, vale o que foi escrito. Vazio = nenhum arquivo com esse nome.
std::string findFile(const Project& project, const std::string& name, const char* folder, std::initializer_list<const char*> types) {
  if (name.find('/') != std::string::npos) return name;
  std::error_code ec;
  for (const char* type : types) {
    const std::string rel = std::string(folder) + name + type;
    if (const fs::path p = project.resolve(rel); !p.empty() && fs::is_regular_file(p, ec)) return rel;
  }
  return {};
}

void stopMusic(Editor& ed, Flow& f) {
  if (f.music) ed.audio.stop(f.music);
  f.music = {};
}

void clearLook(Editor& ed, Flow& f) {
  f.imagePath.clear();
  stopMusic(ed, f);
}

void startMusic(Editor& ed, Flow& f, const std::string& name) {
  const std::string rel = findFile(ed.project, name, "Assets/Sounds/", {"", ".wav", ".mp3", ".ogg", ".flac"});
  const tool::AudioClipPtr clip = rel.empty() ? nullptr : ed.lib.sound(rel);
  if (!clip) { tool::debug().report("TOOL-W111", tool::Severity::Warning, "scene change: music '" + name + "' not found in Assets/Sounds"); return; }
  stopMusic(ed, f);
  tool::PlayParams p;
  p.loop = true;
  f.music = ed.audio.play(clip, p);
}

void showLook(Editor& ed, Flow& f, const Request& r) {
  if (!r.image.empty()) {
    const std::string rel = findFile(ed.project, r.image, "Assets/Images/", {"", ".png", ".jpg", ".jpeg"});
    if (rel.empty()) tool::debug().report("TOOL-W111", tool::Severity::Warning, "scene change: image '" + r.image + "' not found in Assets/Images");
    else f.imagePath = ed.project.resolve(rel).string();
  }
  if (!r.music.empty()) startMusic(ed, f, r.music);
  if (!r.image.empty() || !r.mini.empty()) f.waited = 0.f;
}

// A cena editada volta do retrato, com o que ainda nao foi salvo; as outras vem do disco.
bool prepare(Editor& ed, Flow& f, const std::string& name) {
  if (f.loads.count(name)) return true;
  if (f.broken.count(name)) return false;
  std::error_code ec;
  if (!safeName(name) || !fs::is_regular_file(ed.project.scenePath(name), ec)) {
    f.broken.insert(name);
    fail(ed, name, "this scene does not exist");
    return false;
  }
  auto loader = std::make_unique<SceneLoader>();
  const SceneFile editing = f.home ? *f.home : config_canvas::sceneInfoForSave(ed);
  if (name == editing.name && ed.play.binSnapshot.valid) {
    LoadedScene again;
    again.info = editing;
    again.objects = ed.play.binSnapshot;
    loader->adopt(std::move(again));
  } else {
    loader->start(ed.project, name, ed.lib.loadedFiles());
  }
  f.loads[name] = std::move(loader);
  return true;
}

void enter(Editor& ed, Flow& f, const std::string& name) {
  LoadedScene next = std::move(f.loads.at(name)->scene());
  f.loads.erase(name);
  if (!f.home) f.home = config_canvas::sceneInfoForSave(ed);
  stopSceneSystems(ed);
  ed.uiEvents.clear();
  ed.isolatedRoot = {};
  restorePlaySnapshot(ed.scene, next.objects);
  ed.selected = {};
  ed.sceneInfo = std::move(next.info);
  ed.ensureEntityManager();
  resetSceneView(ed);
  keepOnlySnapshot(ed.play);
  startSceneSystems(ed);
  ed.uiEvents.push_back("scene_entered");
  ed.statusLine = "Playing scene: " + name;
  tool::logInfo(ed.statusLine);
}

void begin(Editor& ed, Flow& f, Request r, const std::string& name) {
  r.target = name;
  f.going = std::move(r);
  f.phase = Phase::Leaving;
  f.clock = 0.f;
  ed.uiEvents.push_back("scene_leaving");
}

// Carga que falhou sai da fila com aviso; quem esperava por ela desiste e o jogo segue onde esta.
void pollLoads(Editor& ed, Flow& f) {
  for (auto it = f.loads.begin(); it != f.loads.end();) {
    it->second->poll(ed.lib);
    if (!it->second->failed()) { ++it; continue; }
    const std::string name = it->first;
    f.broken.insert(name);
    fail(ed, name, it->second->scene().error);
    it = f.loads.erase(it);
    if (f.mini && f.mini->mini == name) f.mini.reset();
    if (f.change && f.change->target == name) f.change.reset();
    if (f.asked == name) { f.asked.clear(); clearLook(ed, f); }
  }
}

bool readyToEnter(const Flow& f, const std::string& name) {
  const auto it = f.loads.find(name);
  return it != f.loads.end() && it->second->ready();
}

void startNext(Editor& ed, Flow& f) {
  if (f.next) {
    const Request r = *std::exchange(f.next, std::nullopt);
    request(ed, r);
  }
  if (f.mini) {
    if (readyToEnter(f, f.mini->mini)) { const Request r = *std::exchange(f.mini, std::nullopt); begin(ed, f, r, r.mini); }
    return;
  }
  if (f.change && readyToEnter(f, f.change->target) && f.waited >= f.change->minTime) {
    const Request r = *std::exchange(f.change, std::nullopt);
    begin(ed, f, r, r.target);
  }
}

void swapScene(Editor& ed, Flow& f) {
  const std::string name = f.going.target;
  const bool mini = name == f.going.mini;
  enter(ed, f, name);
  f.imagePath.clear();
  f.waited = 0.f;
  if (!mini) stopMusic(ed, f);   // a musica do carregamento atravessa a mini cena
  if (f.asked == name) f.asked.clear();
}

// Zero segundo passa direto: sem fade e sem animacao, tudo acontece no mesmo quadro.
void advance(Editor& ed, Flow& f, float dt) {
  f.clock += dt;
  if (f.phase == Phase::Leaving && f.clock >= f.going.leaveTime) { f.phase = Phase::Covering; f.clock = 0.f; }
  if (f.phase == Phase::Covering && f.clock >= f.going.fade[3]) {
    swapScene(ed, f);
    f.phase = Phase::Revealing;
    f.clock = 0.f;
    if (f.going.fade[3] > 0.f) return;   // o primeiro quadro da cena nova sai todo coberto
  }
  if (f.phase == Phase::Revealing && f.clock >= f.going.fade[3]) f.phase = Phase::Idle;
}

float coverAmount(const Flow& f) {
  const float seconds = f.going.fade[3];
  if (seconds <= 0.f) return 0.f;
  const float t = std::clamp(f.clock / seconds, 0.f, 1.f);
  if (f.phase == Phase::Covering) return t;
  return f.phase == Phase::Revealing ? 1.f - t : 0.f;
}

// Nome, id ou "a que ja foi pedida". Vazio = nada disso.
std::string targetName(const Editor& ed, const Flow& f, const Request& r) {
  if (!r.target.empty()) return r.target;
  if (r.id >= 0) return static_cast<std::size_t>(r.id) < ed.sceneList.size() ? ed.sceneList[static_cast<std::size_t>(r.id)] : std::string();
  return r.change ? f.asked : std::string();
}

bool sameWish(const Flow& f, const Request& r) {
  if (r.change) return (f.change && f.change->target == r.target) || (f.phase != Phase::Idle && f.going.target == r.target);
  return f.asked == r.target && f.look.mini == r.mini && f.look.image == r.image && f.loads.count(r.target) != 0;
}

// Pedido aceito: carrega o que falta e guarda o que mostrar e para onde ir.
bool accept(Editor& ed, Flow& f, Request r, bool unnamed) {
  if (!prepare(ed, f, r.target)) return false;
  if (!r.mini.empty() && !prepare(ed, f, r.mini)) r.mini.clear();   // sem a mini cena, o alvo continua carregando
  showLook(ed, f, r);
  f.asked = r.target;
  if (!unnamed) f.look = r;
  if (!r.mini.empty() && r.mini != ed.sceneInfo.name) f.mini = r;
  if (r.change) { f.change = std::move(r); f.change->mini.clear(); }
  return true;
}

}  // namespace

bool request(Editor& ed, Request r) {
  if (!ed.playing) return false;
  Flow& f = flowOf(ed);
  const bool unnamed = r.target.empty() && r.id < 0;
  const std::string name = targetName(ed, f, r);
  if (name.empty()) {
    fail(ed, r.id >= 0 ? "#" + std::to_string(r.id) : std::string(), unnamed ? "no scene was asked before changeSceneOnLoad()" : "there is no scene with this id");
    return false;
  }
  r.target = name;
  if (unnamed) { std::copy_n(f.look.fade, 4, r.fade); r.leaveTime = f.look.leaveTime; r.minTime = f.look.minTime; }   // antes da fila: depois dela o pedido ja tem nome
  if (sameWish(f, r)) return true;   // pode ser chamada todo quadro
  if (f.phase != Phase::Idle) { f.next = std::move(r); return true; }
  return accept(ed, f, std::move(r), unnamed);
}

float progress(const Editor& ed) {
  if (!ed.play.flow || ed.play.flow->asked.empty()) return -1.f;
  const auto it = ed.play.flow->loads.find(ed.play.flow->asked);
  return it == ed.play.flow->loads.end() ? -1.f : it->second->progress();
}

void tick(Editor& ed, float dt) {
  if (!ed.play.flow) return;
  const std::shared_ptr<Flow> keep = ed.play.flow;   // a troca refaz `play`
  Flow& f = *keep;
  f.waited += dt;
  pollLoads(ed, f);
  if (f.phase == Phase::Idle) { startNext(ed, f); dt = 0.f; }
  if (f.phase != Phase::Idle) advance(ed, f, dt);
}

bool covering(const Editor& ed) { return ed.play.flow && ed.play.flow->phase != Phase::Idle; }

void draw(Editor& ed, sui::Box area, view::ShapeList& out) {
  if (!ed.play.flow) return;
  const Flow& f = *ed.play.flow;
  const view::Pixel a{area.x, area.y}, b{area.x + area.w, area.y + area.h};
  if (!f.imagePath.empty()) {
    const float seconds = f.look.fade[3];
    const float alpha = seconds > 0.f ? std::clamp(f.waited / seconds, 0.f, 1.f) : 1.f;
    canvas_paint::drawImageBox(out, a, b, f.imagePath, view::Rgba(255, 255, 255, static_cast<int>(alpha * 255.f)));
  }
  if (const float cover = coverAmount(f); cover > 0.f) {
    const auto byte = [](float v) { return static_cast<int>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
    out.rectFilled(a, b, view::Rgba(byte(f.going.fade[0]), byte(f.going.fade[1]), byte(f.going.fade[2]), byte(cover)));
  }
}

void stop(Editor& ed) {
  if (!ed.play.flow) return;
  Flow& f = *ed.play.flow;
  stopMusic(ed, f);
  for (auto& [name, loader] : f.loads) loader->abandon();
  if (f.home) { ed.sceneInfo = *f.home; ed.clearProbeBakes(); }
  ed.play.flow.reset();
}

const SceneFile* home(const Editor& ed) { return ed.play.flow && ed.play.flow->home ? &*ed.play.flow->home : nullptr; }

bool setCanvasText(Editor& ed, const std::string& canvas, const std::string& element, const std::string& text) {
  const tool::Entity e = ed.findByName(canvas);
  CanvasComp* c = ed.scene.world().alive(e) ? ed.scene.world().get<CanvasComp>(e) : nullptr;
  if (!c) return false;
  for (int i = 0; i < c->count; ++i) {
    UiElem& it = c->items[i];
    if (element != it.name && element != it.id) continue;
    if (it.kind == static_cast<int>(UiKind::Reticle)) return it.reticle.Select(text);   // o texto de uma reticula e a mira ativa; "" esconde
    std::size_t n = std::min(text.size(), sizeof it.text - 1);
    while (n > 0 && n < text.size() && (static_cast<unsigned char>(text[n]) & 0xC0u) == 0x80u) --n;   // nao corta no meio de um acento
    if (n < text.size())
      ed.scriptHost.warn(nullptr, "TOOL-S016", "text: '" + element + "' do Canvas '" + ed.scriptHost.labelOf(canvas) + "' aceita ate " +
                         std::to_string(sizeof it.text - 1) + " bytes; o resto do texto foi cortado");
    text.copy(it.text, n);
    it.text[n] = '\0';
    return true;
  }
  return false;
}

}  // namespace editor::scene_flow
