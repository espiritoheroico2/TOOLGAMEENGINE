// ToolEngine Editor - comandos do Console interativo ligados ao Editor (docs/planos/61_CONSOLE_INTERATIVO.md, etapas B-D).
//
// Incluido por ecs_test.hpp, DEPOIS da definicao de Editor. ConsoleHost junta: o registro de comandos, o executor
// (fila com limite por quadro e adiamento por origem), os trabalhos em andamento (orbit, perf.bench, export), a auditoria
// e o servidor do canal externo. Tudo roda na thread principal; a thread do pipe so enfileira eventos.
//
// Camera (decisao documentada): DURANTE O PLAY, camera.move/camera.orbit/perf.bench orbit=1 movem a camera que a vista
// Game desenha: a primeira de Editor::principalCameras() (entidade com CameraComp + tag Principal; a vista Game usa
// cameraFor(e), isto e, o Transform dela). Fora do Play movem a camera da Scene (orbital/livre). O Transform original da
// camera e restaurado ao parar o Play quando o Play nao tirou snapshot (com snapshot o proprio Stop restaura).
#pragma once

#include "console_cmd.hpp"
#include "console_exec.hpp"
#include "console_proto.hpp"
#include "console_server.hpp"
#include "console_settings.hpp"
#include "perf_stats.hpp"
#include "tool/core/log.hpp"
#include "tool/core/parallel.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace editor {

inline bool runLegacyConsoleCommand(Editor& ed, const std::string& raw);

namespace console_detail {

inline std::string trimCopy(std::string_view s) {
  std::size_t a = 0;
  while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  std::size_t b = s.size();
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return std::string(s.substr(a, b - a));
}

inline bool parseInt(std::string_view s, long long& out) {
  const std::string t = trimCopy(s);
  if (t.empty()) return false;
  char* end = nullptr;
  const long long v = std::strtoll(t.c_str(), &end, 10);
  if (end == t.c_str() || *end != '\0') return false;
  out = v;
  return true;
}

inline bool parseNum(std::string_view s, double& out) {
  const std::string t = trimCopy(s);
  if (t.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end == t.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

inline std::string jn(double v, int dec = 3) {
  if (!std::isfinite(v)) v = 0.0;
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.*f", dec, v);
  return buf;
}

inline const char* jb(bool v) { return v ? "true" : "false"; }

inline std::string q(std::string_view s) { return "\"" + console_cmd::jsonEscape(s) + "\""; }

// Resolve argumento pela ordem declarada (nome=valor primeiro, posicionais preenchem o resto), como console_cmd::argValue.
inline const std::string* arg(const console_cmd::Parsed& p, std::initializer_list<const char*> order, const char* target) {
  std::size_t posIdx = 0;
  for (const char* name : order) {
    const auto it = p.named.find(name);
    const std::string* val = nullptr;
    if (it != p.named.end()) val = &it->second;
    else if (posIdx < p.pos.size()) val = &p.pos[posIdx++];
    if (std::string(name) == target) return val;
  }
  return nullptr;
}

inline std::string trimName(const char* n) {
  std::string s(n);
  return trimCopy(s);
}

inline bool isLegacyCommand(std::string_view raw) {
  std::string low;
  for (char c : trimCopy(raw)) low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  if (low == "scripts") return true;
  if (low.rfind("test ", 0) == 0 || low.rfind("test:", 0) == 0) return true;
  if (low.rfind("preset", 0) == 0) {
    if (low.size() == 6) return true;
    const char next = low[6];
    return next == ':' || next == '=' || std::isspace(static_cast<unsigned char>(next));
  }
  return false;
}

// Loga o texto de um resultado (Info se ok, Error se falhou), uma linha do log por linha de texto.
inline void logResult(const console_cmd::Result& r) {
  if (r.text.empty()) return;
  std::size_t start = 0;
  while (start <= r.text.size()) {
    const std::size_t nl = r.text.find('\n', start);
    const std::string line = r.text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
    if (!line.empty()) {
      if (r.ok) tool::logInfo(line);
      else tool::logError(line);
    }
    if (nl == std::string::npos) break;
    start = nl + 1;
  }
}

}  // namespace console_detail

// Arquivo console_audit.log: uma linha por pedido (aceito ou recusado). Nao ha comando para desliga-lo.
class ConsoleAudit {
 public:
  void open(const std::filesystem::path& dir) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    path_ = dir / "console_audit.log";
  }
  [[nodiscard]] const std::filesystem::path& path() const { return path_; }

  void write(std::string_view origin, std::string_view command, std::string_view code) {
    if (path_.empty()) return;
    std::ofstream f(path_, std::ios::binary | std::ios::app);
    if (f) f << console_proto::formatAuditLine(nowText(), origin, command, code) << "\n";
  }

 private:
  static std::string nowText() {
    const std::time_t t = std::time(nullptr);
    std::tm lt{};
#if defined(_WIN32)
    localtime_s(&lt, &t);
#else
    localtime_r(&t, &lt);
#endif
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d:%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec);
    return buf;
  }
  std::filesystem::path path_;
};

class ConsoleHost {
 public:
  using Result = console_cmd::Result;
  using Perm = console_cmd::Perm;

  explicit ConsoleHost(Editor& ed) : ed_(ed), exec_(reg_, [this](const console_exec::Request& rq, Result&& res) { deliver(rq, std::move(res)); }, makeOptions()) {
    audit_.open(console_server::defaultSessionDir());
    registerCommands();
  }
  ~ConsoleHost() { stopServer(); }
  ConsoleHost(const ConsoleHost&) = delete;
  ConsoleHost& operator=(const ConsoleHost&) = delete;

  // ---- ganchos do painel Profiler (preenchidos pelo main.cpp, que e dono do painel)
  std::function<bool()> beginProfilerExport;          // inicia a exportacao do botao Exportar; false se nao ha painel
  std::function<bool()> profilerExporting;
  std::function<std::string()> profilerExportStatus;
  // ---- ganchos das vistas (o dock e do main.cpp). game=false: Scene; game=true: Game
  std::function<bool(bool game)> viewVisible;         // a vista esta mesmo na tela (aberta e aba ativa, ou flutuante)
  std::function<bool()> showBothViews;                // Scene e Game lado a lado no dock; false sem dock
  std::function<bool(bool game)> showView;            // abre a vista e ativa a aba dela; false sem dock

  // ---- entrada
  // Painel Console: ecoa "> linha" e enfileira (origem 0). Comandos legados (test ..., preset: N, scripts) rodam na hora.
  void submitPanel(const std::string& raw) {
    const std::string line = console_detail::trimCopy(raw);
    if (line.empty()) return;
    tool::logInfo("> " + line);
    if (console_detail::isLegacyCommand(line) && runLegacyConsoleCommand(ed_, line)) {
      audit_.write("painel", line, "ok");
      return;
    }
    console_exec::Request rq;
    rq.origin = 0;
    rq.line = line;
    rq.maxPerm = Perm::Edit;
    if (!exec_.submit(std::move(rq))) {
      tool::logError("fila do console cheia (64 pedidos); tente de novo");
      audit_.write("painel", line, "busy");
    }
    ed_.requestFrame();
  }

  // Executa na hora, fora da fila (selftest e legado). Nao audita.
  Result runNow(const std::string& line, Perm maxPerm = Perm::Edit) { return reg_.execute(line, maxPerm); }

  // ---- canal externo
  bool startServer(std::string& err) {
    return server_.start(console_server::defaultSessionDir(), ed_.project.root.string(), err);
  }
  void stopServer() { server_.stop(); }
  [[nodiscard]] bool serverRunning() const { return server_.running(); }
  [[nodiscard]] const std::string& pipeName() const { return server_.pipeName(); }
  [[nodiscard]] const std::filesystem::path& auditPath() const { return audit_.path(); }

  // ---- loop principal (uma vez por quadro, depois do ed.prof.beginFrame)
  void tick() {
    // Orbit e bench precisam de imagem nova a cada quadro: sem isto a Scene/Game reaproveitam a textura (viewsIdle) e nada e medido.
    if (orbit_.active || bench_.active) ed_.idleFrames = 0;
    stepOrbit();
    stepBench();
    stepExport();
    restoreCameraIfStopped();
    serverEvents();
    exec_.beginFrame();
    exec_.runFrame();
    if (busy()) ed_.requestFrame();
  }

  [[nodiscard]] bool busy() const {
    return exec_.busy() || orbit_.active || bench_.active || exportActive_;
  }

  console_cmd::Registry& registry() { return reg_; }
  // Textos das ultimas respostas entregues (ate 64) e quantas ja saíram; usados pelo selftest.
  [[nodiscard]] std::size_t deliveredCount() const { return deliveredCount_; }
  [[nodiscard]] bool deliveredText(const std::string& exact) const {
    for (const std::string& t : deliveredTexts_) if (t == exact) return true;
    return false;
  }
  [[nodiscard]] bool deliveredStartsWith(const std::string& prefix) const {
    for (const std::string& t : deliveredTexts_) if (t.rfind(prefix, 0) == 0) return true;
    return false;
  }

 private:
  // ---------------------------------------------------------------- infraestrutura
  console_exec::Options makeOptions() {
    console_exec::Options o;
    o.onRun = [this](const console_exec::Request& rq, const Result& res) { audit_.write(originName(rq.origin), rq.line, res.code); };
    return o;
  }

  static std::string originName(std::uint64_t origin) { return origin == 0 ? "painel" : "canal#" + std::to_string(origin); }

  void deliver(const console_exec::Request& rq, Result&& res) {
    ++deliveredCount_;
    deliveredTexts_.push_back(res.text);   // para os testes (o log do Console pode nao estar ligado no selftest)
    if (deliveredTexts_.size() > 64) deliveredTexts_.erase(deliveredTexts_.begin());
    if (rq.origin == 0) {
      console_detail::logResult(res);
      if (res.ok && res.command == "help" && rq.line.size() <= 4 && !res.text.empty()) {
        tool::logInfo("legado: test ecs: N | test ecsf: N | test chunk: N | test terrain: N:T | test clouds: N | test crowd: N | preset: N | scripts");
      }
    } else {
      server_.respond(rq.origin, console_cmd::responseJson(res, rq.id));
    }
    ed_.requestFrame();
  }

  void serverEvents() {
    if (!server_.running()) return;
    const double now = static_cast<double>(std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now().time_since_epoch()).count()) / 1000.0;
    for (console_server::Event& e : server_.drain()) {
      switch (e.kind) {
        case console_server::Event::Request: {
          console_exec::Request rq;
          rq.origin = e.conn;
          rq.id = e.id;
          rq.line = e.cmd;
          rq.maxPerm = Perm::Edit;   // Danger nunca pelo canal
          if (!exec_.submit(std::move(rq))) {
            audit_.write(originName(e.conn), e.cmd, "busy");
            server_.respond(e.conn, console_cmd::responseJson(console_cmd::fail("busy", "fila cheia"), e.id));
          }
          break;
        }
        case console_server::Event::Disconnect:
          exec_.dropOrigin(e.conn);   // resposta pendente e descartada; camera/estado nao voltam
          break;
        case console_server::Event::Audit:
          if (e.denied) denied_.add();
          else audit_.write(originName(e.conn), e.cmd, e.code);
          break;
      }
    }
    if (const auto n = denied_.poll(now)) {
      audit_.write("canal", "(" + std::to_string(*n) + " pedido(s) com token invalido desde a ultima linha)", "denied");
      tool::logWarn("canal externo: " + std::to_string(*n) + " pedido(s) com token invalido recusado(s)");
    }
  }

  // ---------------------------------------------------------------- camera
  struct Vec3d { double x = 0, y = 0, z = 0; };

  tool::Entity gameCamera() {
    const auto cams = ed_.principalCameras();
    return cams.empty() ? tool::Entity{} : cams[0];
  }

  // Guarda o Transform original da camera do Game na 1a vez que o console a move durante este Play.
  void rememberCamera(tool::Entity e) {
    if (saved_.valid) return;
    if (const auto* t = ed_.scene.world().get<Transform>(e)) {
      saved_.valid = true;
      saved_.e = e;
      saved_.tf = *t;
      saved_.hadSnapshot = ed_.play.hasSnapshot;
    }
  }

  void restoreCameraIfStopped() {
    if (!saved_.valid || ed_.playing) return;
    if (!saved_.hadSnapshot && ed_.scene.world().alive(saved_.e)) {
      if (auto* t = ed_.scene.world().get<Transform>(saved_.e)) *t = saved_.tf;
    }
    saved_ = {};
  }

  Vec3d currentEye() {
    if (ed_.playing) {
      const tool::Entity e = gameCamera();
      if (ed_.scene.world().alive(e)) {
        const tool::Vec3 p = ed_.worldPos(e);
        return {p.x, p.y, p.z};
      }
    }
    const tool::Camera c = ed_.sceneCamera();
    return {c.eye.x, c.eye.y, c.eye.z};
  }

  // Centro da caixa que envolve a origem de todos os MeshRenderer ativos (0,0,0 se nao houver nenhum).
  Vec3d sceneCenter(bool& found) {
    Vec3d lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
    found = false;
    auto& w = ed_.scene.world();
    w.eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer&, const Transform&) {
      if (w.has<Inactive>(e)) return;
      const tool::Vec3 p = ed_.worldPos(e);
      lo = {std::min<double>(lo.x, p.x), std::min<double>(lo.y, p.y), std::min<double>(lo.z, p.z)};
      hi = {std::max<double>(hi.x, p.x), std::max<double>(hi.y, p.y), std::max<double>(hi.z, p.z)};
      found = true;
    });
    if (!found) return {};
    return {(lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5, (lo.z + hi.z) * 0.5};
  }

  // Posiciona a camera do Game (Play) olhando para (lx,ly,lz) se look for true, ou com yaw/pitch em graus.
  bool setGameCamera(tool::Entity e, double x, double y, double z, double yawDeg, double pitchDeg) {
    auto* t = ed_.scene.world().get<Transform>(e);
    if (!t) return false;
    rememberCamera(e);
    t->pos[0] = static_cast<float>(x); t->pos[1] = static_cast<float>(y); t->pos[2] = static_cast<float>(z);
    t->rot[0] = static_cast<float>(pitchDeg); t->rot[1] = static_cast<float>(yawDeg);
    ed_.requestFrame();
    return true;
  }

  static void lookAtAngles(const Vec3d& from, const Vec3d& to, double& yawDeg, double& pitchDeg) {
    double dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
    const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 1e-9) { yawDeg = 0; pitchDeg = 0; return; }
    dx /= len; dy /= len; dz /= len;
    const double rad2deg = 57.29577951308232;
    yawDeg = std::atan2(-dx, -dz) * rad2deg;
    pitchDeg = std::asin(std::clamp(dy, -1.0, 1.0)) * rad2deg;
  }

  // ---------------------------------------------------------------- orbit
  struct Orbit {
    bool active = false;
    bool play = false;           // true: camera do Game (Transform); false: camera da Scene
    tool::Entity cam{};
    std::uint32_t remaining = 0;
    double stepRad = 0;
    double angle = 0;            // azimute atual (Play)
    Vec3d center;
    double radius = 0, height = 0;   // Play: raio 3D e altura absoluta
  };

  bool beginOrbit(double grausPorQuadro, std::uint32_t quadros, const double* raio, const double* altura, std::string& note) {
    bool found = false;
    const Vec3d c = sceneCenter(found);
    if (!found) note = " (sem MeshRenderer ativo: centro em 0,0,0)";
    const Vec3d eye = currentEye();
    const double dx = eye.x - c.x, dy = eye.y - c.y, dz = eye.z - c.z;
    Orbit o;
    o.center = c;
    o.stepRad = grausPorQuadro * 0.017453292519943295;
    o.remaining = quadros;
    o.radius = raio ? *raio : std::max(0.5, std::sqrt(dx * dx + dy * dy + dz * dz));
    o.height = altura ? *altura : eye.y;
    o.play = ed_.playing;
    if (o.play) {
      o.cam = gameCamera();
      if (!ed_.scene.world().alive(o.cam)) return false;
      o.angle = std::atan2(dx, dz);
    } else {
      ed_.freeFly = false;
      o.angle = ed_.yaw;
    }
    o.active = true;
    orbit_ = o;
    return true;
  }

  void applyOrbitPose() {
    const double dy = orbit_.height - orbit_.center.y;
    if (orbit_.play) {
      const double rh = std::sqrt(std::max(orbit_.radius * orbit_.radius - dy * dy, 1e-6));
      const Vec3d pos{orbit_.center.x + rh * std::sin(orbit_.angle), orbit_.height, orbit_.center.z + rh * std::cos(orbit_.angle)};
      double yaw = 0, pitch = 0;
      lookAtAngles(pos, orbit_.center, yaw, pitch);
      setGameCamera(orbit_.cam, pos.x, pos.y, pos.z, yaw, pitch);
    } else {
      ed_.target = {static_cast<float>(orbit_.center.x), static_cast<float>(orbit_.center.y), static_cast<float>(orbit_.center.z)};
      ed_.dist = std::clamp(static_cast<float>(orbit_.radius), 0.5f, 5000.f);
      ed_.pitch = std::asin(std::clamp(static_cast<float>(dy / std::max(orbit_.radius, 1e-6)), -0.99f, 0.99f));
      ed_.yaw = static_cast<float>(orbit_.angle);
      ed_.requestFrame();
    }
  }

  void stepOrbit() {
    if (!orbit_.active) return;
    if (orbit_.play && (!ed_.playing || !ed_.scene.world().alive(orbit_.cam))) {   // Play parou ou a camera sumiu
      orbit_.active = false;
      exec_.resolveKey("orbit", console_cmd::fail("cancelled", "orbit interrompido: o Play parou"));
      return;
    }
    orbit_.angle += orbit_.stepRad;
    applyOrbitPose();
    if (--orbit_.remaining == 0) orbit_.active = false;
  }

  void cancelOrbit(const char* why) {
    orbit_.active = false;
    exec_.resolveKey("orbit", console_cmd::fail("cancelled", std::string("orbit cancelado: ") + why));
  }

  // ---------------------------------------------------------------- perf.bench
  struct Bench {
    bool active = false;
    std::uint32_t frames = 0;
    bool orbit = false;
    double graus = 1.0;
    std::vector<perf_stats::FrameSample> samples;
    std::vector<perf_stats::ZoneSeries> zones;
    double gpuSum = 0;
    std::size_t gpuN = 0;
    std::map<std::string, double> gpuPass;   // zona de GPU -> soma em ms (so com TOOL_GPU_TIMERS=1)
    bool gpuTimers = false;
    std::uint64_t lastIdx = 0;
    bool compare = false;
    int phase = 0;               // compare: 0 = como esta, 1 = so vista Game
    bool savedShowScene = true, savedSceneVisible = true;
    std::size_t sceneDrawn = 0, gameDrawn = 0;   // quadros em que cada vista foi desenhada: sem isso a medicao pode ser da vista errada
    std::string firstJson, firstText;
    bool move = false;                           // move=<objeto>: vai e volta em X a cada quadro (so em Play: o Stop desfaz)
    tool::Entity moveEntity{};
    float moveBaseX = 0.f;
    std::uint32_t skipped0 = 0;                  // envios de vista evitados no inicio da medicao
    std::uint32_t builds0 = 0, refits0 = 0;      // contadores da BVH de RT no inicio da medicao
  };

  struct BenchTel {
    std::uint64_t gpuDraws = 0, sceneObjectsDrawn = 0;
    double ramMB = 0, vramMB = 0;
    bool vramOk = false;
    std::size_t warnings = 0, errors = 0;
  };

  static std::string benchJson(const perf_stats::Summary& s, const std::vector<perf_stats::ZoneStat>& top, bool gpuOn, double gpuMs, std::size_t sceneDrawn, std::size_t gameDrawn, const std::string& passes, std::uint32_t bvhBuilds, std::uint32_t bvhRefits, std::uint32_t uploadsSkipped, const BenchTel& tel) {
    std::string j = "{\"frames\":" + std::to_string(s.frames) + ",\"fps\":" + console_detail::jn(s.fps, 2) +
                    ",\"avgMs\":" + console_detail::jn(s.avgMs) + ",\"minMs\":" + console_detail::jn(s.minMs) + ",\"p50Ms\":" + console_detail::jn(s.p50Ms) + ",\"p95Ms\":" + console_detail::jn(s.p95Ms) +
                    ",\"p99Ms\":" + console_detail::jn(s.p99Ms) + ",\"maxMs\":" + console_detail::jn(s.maxMs) + ",\"stddevMs\":" + console_detail::jn(s.stddevMs) +
                    ",\"over25\":" + std::to_string(s.over25) + ",\"over33\":" + std::to_string(s.over33) +
                    ",\"cpuWorkAvgMs\":" + console_detail::jn(s.workAvgMs) + ",\"cpuWorkMaxMs\":" + console_detail::jn(s.workMaxMs) +
                    ",\"waitAvgMs\":" + console_detail::jn(s.waitAvgMs) + ",\"presentAvgMs\":" + console_detail::jn(s.presentAvgMs) +
                    ",\"gpuMs\":" + (gpuOn ? console_detail::jn(gpuMs) : std::string("null")) +
                    ",\"gpuDraws\":" + std::to_string(tel.gpuDraws) + ",\"sceneObjectsDrawn\":" + std::to_string(tel.sceneObjectsDrawn) +
                    ",\"ramMB\":" + console_detail::jn(tel.ramMB, 1) + ",\"vramMB\":" + (tel.vramOk ? console_detail::jn(tel.vramMB, 1) : std::string("null")) +
                    ",\"warnings\":" + std::to_string(tel.warnings) + ",\"errors\":" + std::to_string(tel.errors) +
                    ",\"sceneDrawnFrames\":" + std::to_string(sceneDrawn) + ",\"gameDrawnFrames\":" + std::to_string(gameDrawn) +
                    ",\"rtBvhBuilds\":" + std::to_string(bvhBuilds) + ",\"rtBvhRefits\":" + std::to_string(bvhRefits) + ",\"viewUploadsSkipped\":" + std::to_string(uploadsSkipped) + ",\"topZones\":[";
    for (std::size_t i = 0; i < top.size(); ++i)
      j += std::string(i ? "," : "") + "{\"name\":" + console_detail::q(top[i].name) + ",\"avgMs\":" + console_detail::jn(top[i].avgMs) + ",\"maxMs\":" + console_detail::jn(top[i].maxMs) + "}";
    return j + "],\"passes\":" + passes + "}";
  }

  // Media por quadro de cada passe: CPU (gravar e enviar) e GPU. Vazio sem TOOL_GPU_TIMERS=1.
  std::string passesJson() const {
    if (!bench_.gpuTimers || bench_.samples.empty()) return "[]";
    const double n = static_cast<double>(bench_.samples.size());
    struct Pass { double cpu = 0, cpuMax = 0, gpu = 0; };
    std::map<std::string, Pass> all;
    for (const auto& e : tool::passCpuLog().entries) { all[e.name].cpu = e.sum / n; all[e.name].cpuMax = e.max; }
    for (const auto& e : bench_.gpuPass) all[e.first].gpu = e.second / n;
    std::string j = "[";
    for (const auto& e : all)
      j += std::string(j.size() > 1 ? "," : "") + "{\"name\":" + console_detail::q(e.first) + ",\"cpuMs\":" + console_detail::jn(e.second.cpu) + ",\"cpuMaxMs\":" + console_detail::jn(e.second.cpuMax) + ",\"gpuMs\":" + console_detail::jn(e.second.gpu) + "}";
    return j + "]";
  }

  static std::string benchText(const perf_stats::Summary& s, std::size_t sceneDrawn, std::size_t gameDrawn, const BenchTel& tel) {
    char vram[32];
    if (tel.vramOk) std::snprintf(vram, sizeof vram, "%.0f MB", tel.vramMB);
    else std::snprintf(vram, sizeof vram, "N/A");
    char b[512];
    std::snprintf(b, sizeof b,
                  "bench: %zu quadros, %.1f fps, avg %.2f ms, min %.2f, p50 %.2f, p95 %.2f, p99 %.2f, max %.2f, desvio %.2f, >25ms %zu, >33ms %zu, cpu work %.2f ms, gpu draws %llu, objs %llu, RAM %.0f MB, VRAM %s, warnings %zu, errors %zu, vistas desenhadas: Scene %zu, Game %zu",
                  s.frames, s.fps, s.avgMs, s.minMs, s.p50Ms, s.p95Ms, s.p99Ms, s.maxMs, s.stddevMs, s.over25, s.over33, s.workAvgMs,
                  static_cast<unsigned long long>(tel.gpuDraws), static_cast<unsigned long long>(tel.sceneObjectsDrawn),
                  tel.ramMB, vram, tel.warnings, tel.errors, sceneDrawn, gameDrawn);
    return b;
  }

  void resetProfiler() {
    FrameProfiler& p = ed_.prof;
    p.head = 0;
    p.filled = 0;
    p.frameMs.fill(0.f);
    p.workMs.fill(0.f);
    for (auto& z : p.zoneMs) z.fill(0.f);
  }

  void startBenchRun() {
    bench_.active = true;
    bench_.samples.clear();
    bench_.samples.reserve(bench_.frames);
    bench_.zones.assign(static_cast<std::size_t>(Zone::Count), {});
    for (std::size_t z = 0; z < bench_.zones.size(); ++z) bench_.zones[z].name = console_detail::trimName(zoneName(static_cast<Zone>(z)));
    bench_.gpuSum = 0;
    bench_.gpuN = 0;
    bench_.gpuPass.clear();
    tool::passCpuLog().clear();
    bench_.sceneDrawn = bench_.gameDrawn = 0;
    bench_.builds0 = ed_.rtBvhBuilds; bench_.refits0 = ed_.rtBvhRefits; bench_.skipped0 = ed_.viewUploadsSkipped;
    bench_.gpuTimers = ed_.gpuDev && ed_.gpuDev->gpuTimersEnabled();
    resetProfiler();
    bench_.lastIdx = ed_.prof.frameIndex;
    if (bench_.orbit) {
      std::string note;
      if (orbit_.active) orbit_.active = false;
      beginOrbit(bench_.graus, bench_.frames, nullptr, nullptr, note);
    }
    ed_.requestFrame();
  }

  void stepBench() {
    if (!bench_.active) return;
    FrameProfiler& p = ed_.prof;
    if (p.frameIndex == bench_.lastIdx) return;   // nenhum quadro novo
    bench_.lastIdx = p.frameIndex;
    const int i = (p.head + FrameProfiler::kHistory - 1) % FrameProfiler::kHistory;
    perf_stats::FrameSample s;
    s.frameMs = p.frameMs[static_cast<std::size_t>(i)];
    s.workMs = p.workMs[static_cast<std::size_t>(i)];
    s.presentMs = p.zoneMs[static_cast<std::size_t>(Zone::Present)][static_cast<std::size_t>(i)];
    s.waitMs = std::max(0.f, s.frameMs - s.workMs - s.presentMs);
    bench_.samples.push_back(s);
    for (std::size_t z = 0; z < bench_.zones.size(); ++z) bench_.zones[z].ms.push_back(p.zoneMs[z][static_cast<std::size_t>(i)]);
    if (p.zoneMs[static_cast<std::size_t>(Zone::SceneRender)][static_cast<std::size_t>(i)] > 0.f) ++bench_.sceneDrawn;
    if (p.zoneMs[static_cast<std::size_t>(Zone::GameRender)][static_cast<std::size_t>(i)] > 0.f) ++bench_.gameDrawn;
    if (bench_.gpuTimers && ed_.gpuDev) {
      double sum = 0;
      for (const auto& z : ed_.gpuDev->gpuZones()) { sum += z.second; bench_.gpuPass[z.first] += z.second; }
      bench_.gpuSum += sum;
      ++bench_.gpuN;
    }
    if (bench_.move && ed_.playing && ed_.scene.world().alive(bench_.moveEntity))
      if (Transform* t = ed_.scene.world().get<Transform>(bench_.moveEntity))
        t->pos[0] = bench_.moveBaseX + 0.5f * std::sin(0.1f * static_cast<float>(bench_.samples.size()));
    ed_.requestFrame();
    if (bench_.samples.size() < bench_.frames) return;
    finishBenchRun();
  }

  void finishBenchRun() {
    bench_.active = false;
    if (orbit_.active && bench_.orbit) orbit_.active = false;
    const perf_stats::Summary s = perf_stats::summarize(bench_.samples);
    // Present (VSync) nao entra no ranking: e espera, nao trabalho.
    std::vector<perf_stats::ZoneSeries> ranked;
    for (std::size_t z = 0; z < bench_.zones.size(); ++z)
      if (static_cast<Zone>(z) != Zone::Present) ranked.push_back(bench_.zones[z]);
    const auto top = perf_stats::topZones(ranked, 8);
    BenchTel tel;
    tel.gpuDraws = ed_.renderFrameStats.backendTotal().backendDrawCalls;
    tel.sceneObjectsDrawn = ed_.prof.last.draws;
    tel.ramMB = processMemoryMB();
    ed_.prof.sys.wait();
    const auto& sysSnap = ed_.prof.sys.get();
    tel.vramOk = sysSnap.vramOk;
    tel.vramMB = sysSnap.vramUsedMB;
    tel.warnings = tool::debug().count(tool::Severity::Warning);
    tel.errors = tool::debug().count(tool::Severity::Error);
    const std::string j = benchJson(s, top, bench_.gpuTimers && bench_.gpuN > 0, bench_.gpuN ? bench_.gpuSum / static_cast<double>(bench_.gpuN) : 0.0, bench_.sceneDrawn, bench_.gameDrawn, passesJson(), ed_.rtBvhBuilds - bench_.builds0, ed_.rtBvhRefits - bench_.refits0, ed_.viewUploadsSkipped - bench_.skipped0, tel);
    const std::string t = benchText(s, bench_.sceneDrawn, bench_.gameDrawn, tel);
    if (bench_.compare && bench_.phase == 0) {
      bench_.firstJson = j;
      bench_.firstText = t;
      bench_.phase = 1;
      bench_.savedSceneVisible = !viewVisible || viewVisible(false);
      bench_.savedShowScene = ed_.showScene;
      if (showView) showView(true);   // fechar a Scene nao basta: a Game pode estar numa aba inativa
      // Na mesma folha do dock, ativar a Game ja esconde a Scene; so fecha (muda o layout) se as duas aparecem lado a lado.
      if (!viewVisible || viewVisible(false)) ed_.showScene = false;
      startBenchRun();
      return;
    }
    if (bench_.compare) {
      ed_.showScene = bench_.savedShowScene;
      if (bench_.savedSceneVisible && showView) showView(false);
      const std::string json = "{\"asIs\":" + bench_.firstJson + ",\"gameOnly\":" + j + "}";
      const std::string text = "compare (cena como esta)\n" + bench_.firstText + "\ncompare (so vista Game)\n" + t;
      bench_.compare = false;
      exec_.resolveKey("bench", console_cmd::okText(text, json));
    } else {
      exec_.resolveKey("bench", console_cmd::okText(t, j));
    }
  }

  // ---------------------------------------------------------------- profiler.export (mesmo arquivo do botao Exportar)
  void stepExport() {
    if (!exportActive_) return;
    const bool still = profilerExporting && profilerExporting();
    const double waited = std::chrono::duration<double>(std::chrono::steady_clock::now() - exportStart_).count();
    if (still && waited < 30.0) { ed_.requestFrame(); return; }
    exportActive_ = false;
    const std::string st = profilerExportStatus ? profilerExportStatus() : std::string();
    if (still) { exec_.resolveKey("export", console_cmd::fail("error", "profiler.export: tempo esgotado")); return; }
    if (st.rfind("Saved: ", 0) == 0) {
      std::string md = st.substr(7), csv;
      const std::size_t andPos = md.find(" and ");
      if (andPos != std::string::npos) { csv = md.substr(andPos + 5); md = md.substr(0, andPos); }
      exec_.resolveKey("export", console_cmd::okText("profiler.export: " + md, "{\"md\":" + console_detail::q(md) + ",\"csv\":" + console_detail::q(csv) + "}"));
    } else {
      exec_.resolveKey("export", console_cmd::fail("error", st.empty() ? "profiler.export: sem resultado" : st));
    }
  }

  // ---------------------------------------------------------------- registro dos comandos
  void registerCommands();

  Editor& ed_;
  console_cmd::Registry reg_;
  console_exec::Executor exec_;
  console_server::ConsoleServer server_;
  ConsoleAudit audit_;
  console_proto::DeniedAggregator denied_;
  Orbit orbit_;
  Bench bench_;
  bool exportActive_ = false;
  std::size_t deliveredCount_ = 0;
  std::vector<std::string> deliveredTexts_;
  std::chrono::steady_clock::time_point exportStart_;
  struct SavedCam { bool valid = false; tool::Entity e{}; Transform tf{}; bool hadSnapshot = false; } saved_;
};

inline void ConsoleHost::registerCommands() {
  using namespace console_cmd;
  using namespace console_detail;
  console_cmd::addBuiltins(reg_, [this]() { ed_.console.clear(); ++ed_.consoleSerial; });

  // ------------------------------------------------------------------ Etapa B: leitura
  reg_.add(Command{"scene.list", "scene", "lista as entidades da cena (nome, indice, componentes); max=N limita (padrao 500)", Perm::Read,
                   {Arg{"max", false, "maximo de entidades na resposta (1..100000)"}},
                   [this](const Parsed& p) -> Result {
    long long maxN = 500;
    if (const std::string* m = arg(p, {"max"}, "max")) if (!parseInt(*m, maxN) || maxN < 1 || maxN > 100000) return fail("bad_arg", "max: inteiro de 1 a 100000");
    auto& w = ed_.scene.world();
    std::string data = "[", text;
    std::size_t total = 0, shown = 0;
    w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
      ++total;
      if (static_cast<long long>(shown) >= maxN) return;
      std::string comps = "[";
      std::string ctext;
      auto add = [&](bool has, const char* n) { if (has) { comps += std::string(comps.size() > 1 ? "," : "") + "\"" + n + "\""; ctext += std::string(ctext.empty() ? "" : ",") + n; } };
      add(w.has<MeshRenderer>(e), "MeshRenderer"); add(w.has<SpriteRenderer>(e), "SpriteRenderer"); add(w.has<LightComp>(e), "Light");
      add(w.has<GlobalLight>(e), "GlobalLight"); add(w.has<CameraComp>(e), "Camera"); add(w.has<PhysicsComp>(e), "Physics");
      add(w.has<ScriptComp>(e), "Script"); add(w.has<AudioSource>(e), "Audio"); add(w.has<ParticleFxComp>(e), "Particles");
      add(w.has<Inactive>(e), "Inactive");
      comps += "]";
      data += std::string(shown ? "," : "") + "{\"index\":" + std::to_string(e.index) + ",\"name\":" + q(nm.text) + ",\"components\":" + comps + "}";
      if (shown < 60) text += "#" + std::to_string(e.index) + " " + nm.text + (ctext.empty() ? "" : "  [" + ctext + "]") + "\n";
      ++shown;
    });
    data += "]";
    std::string head = "scene.list: " + std::to_string(total) + " entidades";
    if (shown < total) head += " (resposta com " + std::to_string(shown) + ")";
    if (shown > 60) text += "... (+" + std::to_string(shown - 60) + " no data)";
    return okText(head + "\n" + text, "{\"total\":" + std::to_string(total) + ",\"entities\":" + data + "}");
  }});

  reg_.add(Command{"obj.info", "obj", "transform, componentes e MeshRenderer de um objeto pelo nome", Perm::Read,
                   {Arg{"nome", true, "nome do objeto"}},
                   [this](const Parsed& p) -> Result {
    const std::string* nameArg = arg(p, {"nome"}, "nome");
    if (!nameArg || nameArg->empty()) return fail("missing_arg", "falta argumento: nome");
    auto& w = ed_.scene.world();
    tool::Entity found{};
    bool have = false;
    std::size_t count = 0;
    w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
      if (*nameArg != nm.text) return;
      ++count;
      if (!have) { found = e; have = true; }
    });
    if (!have) return fail("not_found", "objeto nao encontrado: " + *nameArg);
    const Transform t = w.get<Transform>(found) ? *w.get<Transform>(found) : Transform{};
    std::string comps = "[", ctext;
    auto add = [&](bool has, const char* n) { if (has) { comps += std::string(comps.size() > 1 ? "," : "") + "\"" + n + "\""; ctext += std::string(ctext.empty() ? "" : ", ") + n; } };
    add(w.has<MeshRenderer>(found), "MeshRenderer"); add(w.has<SpriteRenderer>(found), "SpriteRenderer"); add(w.has<LightComp>(found), "Light");
    add(w.has<GlobalLight>(found), "GlobalLight"); add(w.has<CameraComp>(found), "Camera"); add(w.has<PhysicsComp>(found), "Physics");
    add(w.has<SolidBodyComp>(found), "SolidBody"); add(w.has<RigidBody2DComp>(found), "RigidBody2D"); add(w.has<ScriptComp>(found), "Script");
    add(w.has<AudioSource>(found), "Audio"); add(w.has<ParticleFxComp>(found), "Particles"); add(w.has<ToolsComp>(found), "Tools");
    add(w.has<Inactive>(found), "Inactive");
    comps += "]";
    auto v3 = [&](const float* a) { return "[" + jn(a[0]) + "," + jn(a[1]) + "," + jn(a[2]) + "]"; };
    std::string mr = "null", mrText;
    if (const MeshRenderer* m = w.get<MeshRenderer>(found)) {
      static const char* const kShapes[] = {"cube", "sphere", "plane"};
      const std::string mesh = m->modelPath()[0] ? std::string(m->modelPath()) : std::string(m->shape >= 0 && m->shape < 3 ? kShapes[m->shape] : "shape#" + std::to_string(m->shape));
      mr = "{\"mesh\":" + q(mesh) + ",\"color\":" + v3(m->color) + "}";
      mrText = " mesh=" + mesh + " cor=(" + jn(m->color[0], 2) + "," + jn(m->color[1], 2) + "," + jn(m->color[2], 2) + ")";
    }
    std::string text = std::string(w.get<Name>(found)->text) + " #" + std::to_string(found.index) + " pos=" + v3(t.pos) + " rot=" + v3(t.rot) + " esc=" + v3(t.scale) +
                       " comps=[" + ctext + "]" + mrText;
    if (count > 1) text += "\naviso: " + std::to_string(count) + " objetos com esse nome; mostrando o primeiro";
    return okText(text, "{\"index\":" + std::to_string(found.index) + ",\"name\":" + q(w.get<Name>(found)->text) + ",\"matches\":" + std::to_string(count) +
                            ",\"pos\":" + v3(t.pos) + ",\"rot\":" + v3(t.rot) + ",\"scale\":" + v3(t.scale) + ",\"components\":" + comps + ",\"meshRenderer\":" + mr + "}");
  }});

  reg_.add(Command{"settings.get", "settings", "le uma configuracao de render da cena pela chave do JSON (sem chave: lista as chaves)", Perm::Read,
                   {Arg{"chave", false, "ex.: rayTracing, rtBackend, fsr1, occlusionMode, shadows"}},
                   [this](const Parsed& p) -> Result {
    const std::string* k = arg(p, {"chave"}, "chave");
    if (!k || k->empty()) return okText(console_settings::keysText(), "{\"keys\":" + console_settings::keysJson() + "}");
    const console_settings::Entry* e = console_settings::find(*k);
    if (!e) return fail("bad_arg", "chave desconhecida: " + *k + " (use settings.get sem argumento para listar)");
    const auto& rs = ed_.sceneInfo.render;
    return okText(e->key + " = " + console_settings::valueText(*e, rs), "{\"key\":" + q(e->key) + ",\"value\":" + console_settings::valueJson(*e, rs) + "}");
  }});

  reg_.add(Command{"profiler.stats", "profiler", "fps, tempos de quadro (avg/p99/max), CPU work e media das zonas do Profiler", Perm::Read, {},
                   [this](const Parsed&) -> Result {
    const FrameProfiler::Stats st = ed_.prof.stats();
    std::string zones = "{";
    bool first = true;
    for (std::size_t z = 0; z < static_cast<std::size_t>(Zone::Count); ++z) {
      zones += std::string(first ? "" : ",") + q(trimName(zoneName(static_cast<Zone>(z)))) + ":" + jn(ed_.prof.zoneAvg(static_cast<Zone>(z)));
      first = false;
    }
    zones += "}";
    char b[200];
    std::snprintf(b, sizeof b, "fps %.1f, avg %.2f ms, p99 %.2f ms, max %.2f ms, cpu work avg %.2f ms (%d quadros)", st.fps, st.avg, st.p99, st.max, st.workAvg, ed_.prof.filled);
    return okText(b, "{\"frames\":" + std::to_string(ed_.prof.filled) + ",\"playSec\":" + jn(ed_.playSec, 4) + ",\"realSec\":" + jn(static_cast<double>(SDL_GetTicksNS()) * 1e-9, 4) + ",\"fps\":" + jn(st.fps, 2) + ",\"avgMs\":" + jn(st.avg) + ",\"p99Ms\":" + jn(st.p99) +
                         ",\"maxMs\":" + jn(st.max) + ",\"cpuWorkAvgMs\":" + jn(st.workAvg) + ",\"zones\":" + zones + "}");
  }});

  reg_.add(Command{"sys.info", "sys", "nucleos logicos/fisicos, afinidade, prioridade, threads do job system e API grafica", Perm::Read, {},
                   [this](const Parsed&) -> Result {
    const unsigned logical = std::max(1u, std::thread::hardware_concurrency());
    unsigned physical = 0;
    std::string affinity = "?", priority = "?";
    unsigned affinityCores = 0;
#if defined(_WIN32)
    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
    if (len) {
      std::vector<unsigned char> buf(len);
      if (GetLogicalProcessorInformationEx(RelationProcessorCore, reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data()), &len)) {
        for (DWORD off = 0; off < len;) {
          const auto* r = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data() + off);
          if (r->Relationship == RelationProcessorCore) ++physical;
          off += r->Size;
          if (r->Size == 0) break;
        }
      }
    }
    DWORD_PTR pm = 0, sm = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &pm, &sm)) {
      char b[32];
      std::snprintf(b, sizeof b, "0x%llx", static_cast<unsigned long long>(pm));
      affinity = b;
      for (DWORD_PTR m = pm; m; m &= (m - 1)) ++affinityCores;
    }
    switch (GetPriorityClass(GetCurrentProcess())) {
      case IDLE_PRIORITY_CLASS: priority = "idle"; break;
      case BELOW_NORMAL_PRIORITY_CLASS: priority = "below_normal"; break;
      case NORMAL_PRIORITY_CLASS: priority = "normal"; break;
      case ABOVE_NORMAL_PRIORITY_CLASS: priority = "above_normal"; break;
      case HIGH_PRIORITY_CLASS: priority = "high"; break;
      case REALTIME_PRIORITY_CLASS: priority = "realtime"; break;
      default: break;
    }
#endif
    const std::size_t jobThreads = tool::ParallelPool::get().threads();
    const std::string api = ed_.apiStatus;
    const std::string gpu = ed_.gpuDev ? ed_.gpuDev->deviceName() : std::string("(software renderer)");
    const std::string text = "nucleos logicos " + std::to_string(logical) + ", fisicos " + std::to_string(physical) + ", afinidade " + affinity + " (" + std::to_string(affinityCores) +
                             " nucleos), prioridade " + priority + ", threads do job system " + std::to_string(jobThreads) + ", API " + api + ", GPU " + gpu;
    return okText(text, "{\"logicalCores\":" + std::to_string(logical) + ",\"physicalCores\":" + std::to_string(physical) + ",\"affinityMask\":" + q(affinity) +
                            ",\"affinityCores\":" + std::to_string(affinityCores) + ",\"priority\":" + q(priority) + ",\"jobThreads\":" + std::to_string(jobThreads) +
                            ",\"api\":" + q(api) + ",\"gpu\":" + q(gpu) + "}");
  }});

  // ------------------------------------------------------------------ Etapa C: controle
  reg_.add(Command{"play", "play", "inicia o Play (Editor::startPlay)", Perm::Edit, {}, [this](const Parsed&) -> Result {
    if (ed_.playing) return okText("play: ja esta em Play", "{\"playing\":true}");
    ed_.startPlay();
    ed_.requestFrame();
    return okText("play: iniciado", "{\"playing\":true}");
  }});

  reg_.add(Command{"stop", "play", "para o Play e restaura a cena (Editor::stopPlay)", Perm::Edit, {}, [this](const Parsed&) -> Result {
    cancelOrbit("stop");
    if (!ed_.playing) return okText("stop: nao estava em Play", "{\"playing\":false}");
    ed_.stopPlay();
    restoreCameraIfStopped();
    ed_.requestFrame();
    return okText("stop: parado", "{\"playing\":false}");
  }});

  reg_.add(Command{"camera.move", "camera", "posiciona a camera: x y z [yaw] [pitch] (graus). Em Play: camera do Game; fora: camera da Scene", Perm::Edit,
                   {Arg{"x", true, ""}, Arg{"y", true, ""}, Arg{"z", true, ""}, Arg{"yaw", false, "graus"}, Arg{"pitch", false, "graus"}},
                   [this](const Parsed& p) -> Result {
    double v[3] = {0, 0, 0};
    const char* names[3] = {"x", "y", "z"};
    for (int i = 0; i < 3; ++i) {
      const std::string* s = arg(p, {"x", "y", "z", "yaw", "pitch"}, names[i]);
      if (!s || !parseNum(*s, v[i])) return fail("bad_arg", std::string(names[i]) + ": numero esperado");
    }
    double yaw = 0, pitch = 0;
    bool haveYaw = false, havePitch = false;
    if (const std::string* s = arg(p, {"x", "y", "z", "yaw", "pitch"}, "yaw")) { if (!parseNum(*s, yaw)) return fail("bad_arg", "yaw: numero esperado"); haveYaw = true; }
    if (const std::string* s = arg(p, {"x", "y", "z", "yaw", "pitch"}, "pitch")) { if (!parseNum(*s, pitch)) return fail("bad_arg", "pitch: numero esperado"); havePitch = true; }
    if (std::fabs(pitch) > 89.9) return fail("bad_arg", "pitch: entre -89.9 e 89.9 graus");
    cancelOrbit("camera.move");
    if (ed_.playing) {
      const tool::Entity cam = gameCamera();
      if (!ed_.scene.world().alive(cam)) return fail("no_camera", "nenhuma camera Principal na cena para a vista Game");
      const Transform* t = ed_.scene.world().get<Transform>(cam);
      if (!haveYaw) yaw = t->rot[1];
      if (!havePitch) pitch = t->rot[0];
      setGameCamera(cam, v[0], v[1], v[2], yaw, pitch);
      return okText("camera.move (Game): " + jn(v[0]) + " " + jn(v[1]) + " " + jn(v[2]),
                    "{\"view\":\"game\",\"pos\":[" + jn(v[0]) + "," + jn(v[1]) + "," + jn(v[2]) + "],\"yaw\":" + jn(yaw) + ",\"pitch\":" + jn(pitch) + "}");
    }
    if (!ed_.freeFly) ed_.toggleFreeFly();   // comeca de onde a camera orbital esta
    ed_.flyPos = {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
    if (haveYaw) ed_.flyYaw = static_cast<float>(yaw * 0.017453292519943295);
    if (havePitch) ed_.flyPitch = static_cast<float>(pitch * 0.017453292519943295);
    ed_.requestFrame();
    return okText("camera.move (Scene): " + jn(v[0]) + " " + jn(v[1]) + " " + jn(v[2]),
                  "{\"view\":\"scene\",\"pos\":[" + jn(v[0]) + "," + jn(v[1]) + "," + jn(v[2]) + "]}");
  }});

  reg_.add(Command{"camera.orbit", "camera", "gira a camera em volta do centro da cena, um passo por quadro; graus=1 quadros=120 raio altura", Perm::Edit,
                   {Arg{"graus", false, "graus por quadro (padrao 1)"}, Arg{"quadros", false, "1..3600 (padrao 120)"}, Arg{"raio", false, "padrao: distancia atual ao centro"},
                    Arg{"altura", false, "padrao: altura atual"}},
                   [this](const Parsed& p) -> Result {
    double graus = 1.0, raio = 0, altura = 0;
    long long quadros = 120;
    bool haveRaio = false, haveAltura = false;
    if (const std::string* s = arg(p, {"graus", "quadros", "raio", "altura"}, "graus")) if (!parseNum(*s, graus) || std::fabs(graus) > 360.0) return fail("bad_arg", "graus: numero entre -360 e 360");
    if (const std::string* s = arg(p, {"graus", "quadros", "raio", "altura"}, "quadros")) if (!parseInt(*s, quadros) || quadros < 1 || quadros > 3600) return fail("bad_arg", "quadros: inteiro de 1 a 3600");
    if (const std::string* s = arg(p, {"graus", "quadros", "raio", "altura"}, "raio")) { if (!parseNum(*s, raio) || raio <= 0.0 || raio > 100000.0) return fail("bad_arg", "raio: numero maior que 0"); haveRaio = true; }
    if (const std::string* s = arg(p, {"graus", "quadros", "raio", "altura"}, "altura")) { if (!parseNum(*s, altura) || std::fabs(altura) > 1e6) return fail("bad_arg", "altura: numero esperado"); haveAltura = true; }
    cancelOrbit("novo orbit");
    std::string note;
    if (!beginOrbit(graus, static_cast<std::uint32_t>(quadros), haveRaio ? &raio : nullptr, haveAltura ? &altura : nullptr, note))
      return fail("no_camera", "nenhuma camera Principal na cena para a vista Game");
    Result r = okText("camera.orbit: " + std::to_string(quadros) + " quadros, " + jn(graus, 2) + " graus/quadro, " + (orbit_.play ? "camera do Game" : "camera da Scene") + note,
                      "{\"quadros\":" + std::to_string(quadros) + ",\"graus\":" + jn(graus, 3) + ",\"view\":" + q(orbit_.play ? "game" : "scene") + "}");
    r.deferFrames = static_cast<std::uint32_t>(quadros);
    r.deferKey = "orbit";
    return r;
  }});

  reg_.add(Command{"settings.set", "settings", "altera uma configuracao de render da cena (mesma tabela do settings.get; valida tipo e faixa)", Perm::Edit,
                   {Arg{"chave", true, ""}, Arg{"valor", true, ""}},
                   [this](const Parsed& p) -> Result {
    const std::string* k = arg(p, {"chave", "valor"}, "chave");
    const std::string* v = arg(p, {"chave", "valor"}, "valor");
    if (!k || !v) return fail("missing_arg", "uso: settings.set <chave> <valor>");
    const console_settings::Entry* e = console_settings::find(*k);
    if (!e) return fail("bad_arg", "chave desconhecida: " + *k);
    auto& rs = ed_.sceneInfo.render;
    const std::string err = console_settings::set(*e, rs, *v);
    if (!err.empty()) return fail("bad_arg", err);
    ed_.settingsDirty = true;   // mesmo efeito da janela Settings: a cena fica marcada como alterada
    ed_.requestViews();
    return okText(e->key + " = " + console_settings::valueText(*e, rs), "{\"key\":" + q(e->key) + ",\"value\":" + console_settings::valueJson(*e, rs) + "}");
  }});

  reg_.add(Command{"profiler.export", "profiler", "grava o mesmo arquivo do botao Exportar do Profiler (5 amostras, ~5 s) e devolve o caminho", Perm::Edit, {},
                   [this](const Parsed&) -> Result {
    if (exportActive_) return fail("busy", "exportacao ja em andamento");
    if (!beginProfilerExport || !beginProfilerExport()) return fail("unavailable", "painel Profiler indisponivel");
    exportActive_ = true;
    exportStart_ = std::chrono::steady_clock::now();
    ed_.requestFrame();
    Result r = okText("profiler.export: coletando", "null");
    r.deferKey = "export";
    return r;
  }});

  reg_.add(Command{"wait", "console", "segura a fila desta origem por N quadros (1..3600)", Perm::Edit, {Arg{"quadros", true, "1..3600"}},
                   [](const Parsed& p) -> Result {
    long long n = 0;
    const std::string* s = arg(p, {"quadros"}, "quadros");
    if (!s || !parseInt(*s, n) || n < 1 || n > 3600) return fail("bad_arg", "quadros: inteiro de 1 a 3600");
    Result r = okText("wait: " + std::to_string(n) + " quadros", "{\"quadros\":" + std::to_string(n) + "}");
    r.deferFrames = static_cast<std::uint32_t>(n);
    return r;
  }});

  reg_.add(Command{"spikes.on", "profiler", "liga o registro de quadros lentos (spikes.log); ms=limite (padrao 25)", Perm::Edit, {Arg{"ms", false, "limite em ms"}},
                   [this](const Parsed& p) -> Result {
    double ms = spike_log::kDefaultThresholdMs;
    if (const std::string* s = arg(p, {"ms"}, "ms")) if (!parseNum(*s, ms) || ms <= 0.0 || ms > 10000.0) return fail("bad_arg", "ms: numero de 0 a 10000");
    ed_.prof.spikeThresholdMs = static_cast<float>(ms);
    std::error_code ec;
    const std::string path = (std::filesystem::current_path(ec) / "spikes.log").string();
    return okText("spikes.on: limite " + jn(ms, 1) + " ms -> " + path, "{\"thresholdMs\":" + jn(ms, 2) + ",\"path\":" + q(path) + "}");
  }});

  reg_.add(Command{"spikes.off", "profiler", "desliga o registro de quadros lentos", Perm::Edit, {}, [this](const Parsed&) -> Result {
    ed_.prof.spikeThresholdMs = 0.f;
    ed_.prof.spikeWriter.close();
    std::error_code ec;
    const std::string path = (std::filesystem::current_path(ec) / "spikes.log").string();
    return okText("spikes.off: desligado (" + path + ")", "{\"path\":" + q(path) + "}");
  }});

  // ------------------------------------------------------------------ desempenho para testes automatizados
  reg_.add(Command{"view.show", "view", "ativa a aba da vista Scene ou Game; both = as duas lado a lado; so=1 fecha a outra vista (view.show reabre)", Perm::Edit,
                   {Arg{"vista", true, "scene, game ou both"}, Arg{"so", false, "0/1 (padrao 0)"}},
                   [this](const Parsed& p) -> Result {
    const std::string* v = arg(p, {"vista", "so"}, "vista");
    if (v && *v == "both") {   // duas vistas na tela: o caso em que o zero-copy nao vale
      if (bench_.active) return fail("busy", "bench em andamento");
      if (!showBothViews || !showBothViews()) return fail("error", "sem dock nesta sessao, ou a Scene esta fora dele");
      return okText("view.show: both", "{\"view\":\"both\"}");
    }
    if (!v || (*v != "scene" && *v != "game")) return fail("bad_arg", "vista: scene, game ou both");
    long long only = 0;
    if (const std::string* s = arg(p, {"vista", "so"}, "so")) if (!parseInt(*s, only) || (only != 0 && only != 1)) return fail("bad_arg", "so: 0 ou 1");
    if (bench_.active) return fail("busy", "bench em andamento");
    const bool game = *v == "game";
    if (!showView || !showView(game)) return fail("error", "sem dock nesta sessao");
    if (only == 1) (game ? ed_.showScene : ed_.showGame) = false;
    return okText("view.show: " + *v, "{\"view\":" + q(*v) + "}");
  }});

  auto benchArgs = [this](const Parsed& p, long long& frames, bool& orbit, double& graus) -> std::string {
    frames = 300; orbit = true; graus = 1.0;
    if (const std::string* s = arg(p, {"quadros", "orbit", "graus"}, "quadros")) if (!parseInt(*s, frames) || frames < 10 || frames > 3600) return "quadros: inteiro de 10 a 3600";
    if (const std::string* s = arg(p, {"quadros", "orbit", "graus"}, "orbit")) { long long o = 0; if (!parseInt(*s, o) || (o != 0 && o != 1)) return "orbit: 0 ou 1"; orbit = o == 1; }
    if (const std::string* s = arg(p, {"quadros", "orbit", "graus"}, "graus")) if (!parseNum(*s, graus) || std::fabs(graus) > 360.0) return "graus: numero entre -360 e 360";
    if (ed_.prof.paused) return "o Profiler esta pausado; despause antes";
    if (bench_.active) return "bench ja em andamento";
    return {};
  };

  reg_.add(Command{"perf.bench", "perf", "mede N quadros (orbitando a camera se orbit=1) e devolve fps, percentis, desvio, quadros lentos, CPU/wait/Present/GPU e as 8 zonas mais caras",
                   Perm::Edit, {Arg{"quadros", false, "10..3600 (padrao 300)"}, Arg{"orbit", false, "0/1 (padrao 1)"}, Arg{"graus", false, "graus por quadro (padrao 1)"}, Arg{"move", false, "nome de um objeto para mover a cada quadro (so em Play)"}},
                   [this, benchArgs](const Parsed& p) -> Result {
    long long frames = 0; bool orbit = true; double graus = 1.0;
    const std::string err = benchArgs(p, frames, orbit, graus);
    if (!err.empty()) return fail(err.rfind("bench ja", 0) == 0 ? "busy" : "bad_arg", err);
    Bench b;
    if (const std::string* mv = arg(p, {"quadros", "orbit", "graus", "move"}, "move")) {
      if (!ed_.playing) return fail("bad_arg", "move: so em Play (fora dele a cena editada seria alterada)");
      ed_.scene.world().eachRead<Name, Transform>([&](tool::Entity e, const Name& nm, const Transform& t) {
        if (!b.move && *mv == nm.text) { b.move = true; b.moveEntity = e; b.moveBaseX = t.pos[0]; }
      });
      if (!b.move) return fail("not_found", "objeto nao encontrado: " + *mv);
    }
    bench_ = std::move(b);
    bench_.frames = static_cast<std::uint32_t>(frames);
    bench_.orbit = orbit;
    bench_.graus = graus;
    startBenchRun();
    Result r = okText("perf.bench: medindo " + std::to_string(frames) + " quadros", "null");
    r.deferKey = "bench";
    return r;
  }});

  reg_.add(Command{"perf.compare", "perf", "roda perf.bench com a cena como esta e depois so com a vista Game (a Scene e desligada durante a 2a medicao)",
                   Perm::Edit, {Arg{"quadros", false, "10..3600 (padrao 300)"}, Arg{"orbit", false, "0/1 (padrao 1)"}, Arg{"graus", false, "graus por quadro (padrao 1)"}},
                   [this, benchArgs](const Parsed& p) -> Result {
    long long frames = 0; bool orbit = true; double graus = 1.0;
    const std::string err = benchArgs(p, frames, orbit, graus);
    if (!err.empty()) return fail(err.rfind("bench ja", 0) == 0 ? "busy" : "bad_arg", err);
    if (!ed_.showGame) return fail("bad_arg", "a vista Game esta fechada; abra-a para comparar");
    bench_ = Bench{};
    bench_.frames = static_cast<std::uint32_t>(frames);
    bench_.orbit = orbit;
    bench_.graus = graus;
    bench_.compare = true;
    startBenchRun();
    Result r = okText("perf.compare: medindo " + std::to_string(frames) + " quadros duas vezes", "null");
    r.deferKey = "bench";
    return r;
  }});
}

// ---- acesso global ao host de um Editor
inline ConsoleHost& consoleHostOf(Editor& ed) {
  if (!ed.consoleHost) ed.consoleHost = std::make_shared<ConsoleHost>(ed);
  return *ed.consoleHost;
}
inline bool consoleBusy(Editor& ed) { return ed.consoleHost && ed.consoleHost->busy(); }
inline void consoleTick(Editor& ed) { if (ed.consoleHost) ed.consoleHost->tick(); }

}  // namespace editor
