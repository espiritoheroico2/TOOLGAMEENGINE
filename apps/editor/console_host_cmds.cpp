// ToolEngine Editor - comandos do Console registrados por ConsoleHost, uma secao por metodo.
// O corpo saiu de console_commands.hpp sem mudar as linhas; so o cabecalho de cada metodo e novo.
// Ordem de registro = ordem das chamadas em registerCommands (nao reordenar: o help e a lista dependem dela).
#include "console_asset_cmds.hpp"
#include "console_commands.hpp"
#include "lock_state.hpp"

namespace editor {

void ConsoleHost::registerCommands() {
  using namespace console_cmd;
  using namespace console_detail;
  console_cmd::addBuiltins(reg_, [this]() { ed_.console.clear(); ++ed_.consoleSerial; });

  registerReadCommands();
  registerControlCommands();
  registerPerfCommands();
  registerRenderFeatureCommands();
  registerGameCommands();
  registerEcsPhysicsCommands();

  scene_cmds::registerSceneCommands(reg_, ed_);
  asset_cmds::registerCommands(reg_, ed_, fileUndo_);
  registerScriptCommands();
  registerDiagCommands();
  registerWorldBuilderCommands(reg_, ed_);   // wb.build/rebuild/clear/stats/lock_statics + recusas das fases futuras
}

void ConsoleHost::registerReadCommands() {
  using namespace console_cmd;
  using namespace console_detail;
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
    add(w.has<JointComp>(found), "Joint"); add(w.has<VehicleEngineComp>(found), "VehicleEngine"); add(w.has<WheelComp>(found), "Wheel");
    add(w.has<VehicleControllerComp>(found), "VehicleController"); add(w.has<VehicleEngineAdvancedComp>(found), "VehicleEngineAdvanced"); add(w.has<VehicleControllerAdvancedComp>(found), "VehicleControllerAdvanced");
    add(w.has<RagdollComp>(found), "Ragdoll"); add(w.has<tool::scene::ProjectileComp>(found), "Projectile"); add(w.has<tool::scene::DetailLevelComp>(found), "DetailLevel"); add(w.has<Inactive>(found), "Inactive");
    add(lockSource(w, found) == LockSource::Own, "Locked"); add(lockSource(w, found) == LockSource::Parent, "Locked (parent)");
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

  reg_.add(Command{"profiler.stats", "profiler", "fps, tempos de quadro (avg/p99/max), CPU work e media das zonas do Profiler; mais contadores de RT de dois niveis, CSM e fisica (physSteps, physStretch, physSimRatio) do ultimo quadro", Perm::Read, {},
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
    // RT de dois niveis (acumulado desde o inicio), CSM e fisica do ultimo quadro (mesmas chaves do perf.snapshot).
    const auto sc = ed_.renderFrameStats.shadowCacheTotal();
    const auto& ps = ed_.play.world.stats;
    const std::size_t li = static_cast<std::size_t>((ed_.prof.head + FrameProfiler::kHistory - 1) % FrameProfiler::kHistory);
    const double lastSec = static_cast<double>(ed_.prof.frameMs[li]) * 1e-3;
    const std::string extra = rtFrag(rtNow()) + csmFrag(static_cast<double>(sc.csmCascadesRendered), static_cast<double>(sc.csmCascadesReused), static_cast<double>(sc.csmCascadesDeferred)) +
                              physFrag(ed_.playing, ps.steps, ps.stepStretch, lastSec > 0 ? ps.simulatedSec / lastSec : 0.0, ps.hitStepLimit ? 1.0 : 0.0);
    return okText(b, "{\"frames\":" + std::to_string(ed_.prof.filled) + extra + ",\"playSec\":" + jn(ed_.playSec, 4) + ",\"realSec\":" + jn(static_cast<double>(SDL_GetTicksNS()) * 1e-9, 4) + ",\"fps\":" + jn(st.fps, 2) + ",\"avgMs\":" + jn(st.avg) + ",\"p99Ms\":" + jn(st.p99) +
                         ",\"maxMs\":" + jn(st.max) + ",\"cpuWorkAvgMs\":" + jn(st.workAvg) + ",\"zones\":" + zones + "}");
  }});

  // Mesmo efeito do TOOL_RT_FLAT=1: volta a BVH achatada de antes. Serve para comparar os dois caminhos na mesma sessao.
  reg_.add(Command{"rt.flat", "rt", "on|off: liga a BVH achatada do RT Light Prism (fallback TOOL_RT_FLAT); off = BVH de dois niveis (padrao). Sem argumento: mostra o estado", Perm::Edit,
                   {Arg{"modo", false, "on ou off"}},
                   [this](const Parsed& p) -> Result {
    if (const std::string* m = arg(p, {"modo"}, "modo")) {
      bool b = false;
      if (!console_features::detail::parseBool(*m, b)) return fail("bad_arg", "uso: rt.flat on|off");
      ed_.rtFlat_ = b;
      ed_.requestFrame();   // o proximo quadro troca de caminho e reenvia a BVH
    }
    return okText(std::string("rt.flat = ") + (ed_.rtFlat_ ? "on" : "off"), std::string("{\"rtFlat\":") + (ed_.rtFlat_ ? "true" : "false") + ",\"rtTwoLevel\":" + (ed_.gpu.lightPrismTwoLevel() ? "true" : "false") + "}");
  }});

  // Dataset do denoiser neural (Q-199): camera parada; grava GI/AO de 1 quadro, referencia de N quadros, bilateral atual e GBuf.
  reg_.add(Command{"rt.dump", "rt", "dir [frames=256]: grava um par de treino do denoiser do RT (GI/AO de 1 quadro, referencia de N quadros, bilateral, profundidade, normal, cor) na resolucao do RT; camera parada", Perm::Edit,
                   {Arg{"dir", true, "pasta de saida (criada se faltar)"}, Arg{"frames", false, "quadros da referencia, 1..4096 (padrao 256)"}},
                   [this](const Parsed& p) -> Result {
    const std::string* d = arg(p, {"dir", "frames"}, "dir");
    if (!d || d->empty()) return fail("bad_arg", "uso: rt.dump <pasta> [quadros]");
    long long n = 256;
    if (const std::string* s = arg(p, {"dir", "frames"}, "frames")) if (!parseInt(*s, n) || n < 1 || n > 4096) return fail("bad_arg", "frames: inteiro de 1 a 4096");
    if (rtDump_.active) return fail("busy", "rt.dump ja em andamento");
    rtDump_ = RtDumpJob{};
    rtDump_.active = true; rtDump_.dir = *d; rtDump_.frames = static_cast<unsigned>(n);
    ed_.gpu.rtDump() = tool::GpuRenderer::RtDumpCap{};
    ed_.requestFrame();
    Result r = okText("rt.dump: capturando " + std::to_string(n) + " quadros", "null");
    r.deferKey = "rtdump";
    return r;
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
}

void ConsoleHost::registerControlCommands() {
  using namespace console_cmd;
  using namespace console_detail;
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
    if (!ed_.view.freeFly) ed_.view.toggleFreeFly();   // comeca de onde a camera orbital esta
    ed_.view.flyPos = {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
    if (haveYaw) ed_.view.flyYaw = static_cast<float>(yaw * 0.017453292519943295);
    if (havePitch) ed_.view.flyPitch = static_cast<float>(pitch * 0.017453292519943295);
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

  // DRS (Q-013): resolucao dinamica. Segura o tempo de quadro alvo mexendo na escala de render (min 0.5); desligado por padrao.
  reg_.add(Command{"drs.on", "profiler", "liga a resolucao dinamica; ms=tempo de quadro alvo (padrao 16.6). Melhor com TOOL_GPU_TIMERS=1", Perm::Edit, {Arg{"ms", false, "alvo em ms"}},
                   [this](const Parsed& p) -> Result {
    double ms = 16.6;
    if (const std::string* s = arg(p, {"ms"}, "ms")) if (!parseNum(*s, ms) || ms < 4.0 || ms > 100.0) return fail("bad_arg", "ms: numero de 4 a 100");
    ed_.drs.reset(); ed_.drs.setTarget(static_cast<float>(ms));
    ed_.drsOn = true; ed_.settingsDirty = true;
    return okText("drs.on: alvo " + jn(ms, 1) + " ms", "{\"targetMs\":" + jn(ms, 2) + "}");
  }});
  reg_.add(Command{"drs.off", "profiler", "desliga a resolucao dinamica (volta a escala do usuario)", Perm::Edit, {}, [this](const Parsed&) -> Result {
    ed_.drsOn = false; ed_.drs.reset(); ed_.settingsDirty = true;
    return okText("drs.off: desligado", "{}");
  }});

  reg_.add(Command{"spikes.off", "profiler", "desliga o registro de quadros lentos", Perm::Edit, {}, [this](const Parsed&) -> Result {
    ed_.prof.spikeThresholdMs = 0.f;
    ed_.prof.spikeWriter.close();
    std::error_code ec;
    const std::string path = (std::filesystem::current_path(ec) / "spikes.log").string();
    return okText("spikes.off: desligado (" + path + ")", "{\"path\":" + q(path) + "}");
  }});
}

void ConsoleHost::registerPerfCommands() {
  using namespace console_cmd;
  using namespace console_detail;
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
    if (bench_.active || sweep_.active || soak_.active) return "bench ja em andamento";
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

static std::vector<console_cmd::Arg> sweepArgs(std::vector<console_cmd::Arg> args) {
  args.push_back(console_cmd::Arg{"mode", false, "add = cada uma sozinha sobre o minimo (padrao); off = a cena como esta, desligando uma por vez (no Play, tambem physics, ragdoll, scripts, audio, particles, detail)"});
  return args;
}

void ConsoleHost::registerRenderFeatureCommands() {
  using namespace console_cmd;
  using namespace console_detail;
  // ------------------------------------------------------------------ features de render para teste de desempenho (console_features.hpp)
  reg_.add(Command{"feature.list", "feature", "lista cada feature de render com o estado atual (rt, rt.gi, gtao, occlusion, fsr, vsync...)", Perm::Read, {},
                   [this](const Parsed&) -> Result {
    auto c = featCtx();
    return okText(console_features::listText(c), "{\"features\":" + console_features::listJson(c) + "}");
  }});

  // on/off/toggle/set: valida, aplica pela mesma tabela do settings.set e responde com o novo estado.
  auto featReply = [this](const std::string& name) -> Result {
    auto c = featCtx();
    const console_features::Feature* f = console_features::find(name);
    if (!f->game) featApplied();
    return okText(f->name + " = " + f->get(c), "{\"feature\":" + q(f->name) + ",\"value\":" + q(f->get(c)) + "}");
  };
  const char* const kOnOff[2] = {"feature.on", "feature.off"};
  for (int i = 0; i < 2; ++i) {
    reg_.add(Command{kOnOff[i], "feature", i == 0 ? "liga uma feature (feature.list mostra os nomes)" : "desliga uma feature (feature.list mostra os nomes)", Perm::Edit,
                     {Arg{"nome", true, "ex.: rt.gi, gtao, bloom"}},
                     [this, featReply, i](const Parsed& p) -> Result {
      const std::string* n = arg(p, {"nome"}, "nome");
      if (!n || n->empty()) return fail("missing_arg", "uso: " + std::string(i == 0 ? "feature.on" : "feature.off") + " <nome>");
      auto c = featCtx();
      const console_features::Feature* f = console_features::find(*n);
      if (f && f->onValue.empty()) return fail("bad_arg", f->name + ": nao liga/desliga; use feature.set " + f->name + " <valor>");
      const std::string err = console_features::set(c, *n, i == 0 ? "on" : "off");
      if (!err.empty()) return fail("bad_arg", err);
      return featReply(*n);
    }});
  }
  reg_.add(Command{"feature.toggle", "feature", "inverte uma feature liga/desliga", Perm::Edit, {Arg{"nome", true, ""}},
                   [this, featReply](const Parsed& p) -> Result {
    const std::string* n = arg(p, {"nome"}, "nome");
    if (!n || n->empty()) return fail("missing_arg", "uso: feature.toggle <nome>");
    auto c = featCtx();
    const std::string err = console_features::toggle(c, *n);
    if (!err.empty()) return fail("bad_arg", err);
    return featReply(*n);
  }});
  reg_.add(Command{"feature.set", "feature", "define o valor de uma feature (on/off, rt.backend auto|lightprism|dxr|hybrid, occlusion gpu|cpu|off, renderScale, fpsLimit...)", Perm::Edit,
                   {Arg{"nome", true, ""}, Arg{"valor", true, ""}},
                   [this, featReply](const Parsed& p) -> Result {
    const std::string* n = arg(p, {"nome", "valor"}, "nome");
    const std::string* v = arg(p, {"nome", "valor"}, "valor");
    if (!n || !v) return fail("missing_arg", "uso: feature.set <nome> <valor>");
    auto c = featCtx();
    const std::string err = console_features::set(c, *n, *v);
    if (!err.empty()) return fail("bad_arg", err);
    return featReply(*n);
  }});

  reg_.add(Command{"preset.perf", "feature", "preset de desempenho: minimal (tudo pesado off), raster (sem RT, sondas + GTAO), rt (RT com sub-efeitos padrao), all (tudo ligado)", Perm::Edit,
                   {Arg{"nome", true, "minimal, raster, rt ou all"}},
                   [this](const Parsed& p) -> Result {
    const std::string* n = arg(p, {"nome"}, "nome");
    if (!n || n->empty()) return fail("missing_arg", "uso: preset.perf <minimal|raster|rt|all>");
    if (sweep_.active) return fail("busy", "perf.sweep em andamento");
    auto c = featCtx();
    const std::string err = console_features::applyPreset(c, *n);
    if (!err.empty()) return fail("bad_arg", err);
    featApplied();
    return okText("preset.perf: " + console_settings::lower(*n) + "\n" + console_features::listText(c), "{\"preset\":" + q(console_settings::lower(*n)) + ",\"features\":" + console_features::listJson(c) + "}");
  }});

  const std::vector<Arg> snapArgs = {Arg{"frames", false, "10..3600 (padrao 120)"}, Arg{"warmup", false, "quadros de aquecimento 0..600"}, Arg{"json", false, "ou --json: resposta em JSON no texto"}};
  auto snapStart = [this](const Parsed& p, bool sweep) -> Result {
    console_features::SnapArgs a; std::string err = console_features::parseSnapArgs(p, a);
    const std::vector<std::string> steps = console_features::stepsFor(sweep, arg(p, {}, "mode"), ed_.playing, err);
    if (!err.empty()) return fail("bad_arg", err);
    if (ed_.prof.paused) return fail("bad_arg", "o Profiler esta pausado; despause antes");
    if (bench_.active || sweep_.active || soak_.active) return fail("busy", "medicao ja em andamento");
    beginSweep(steps, !sweep, a);
    Result r = okText(std::string(sweep ? "perf.sweep" : "perf.snapshot") + ": medindo " + std::to_string(a.frames) + " quadros" + (sweep ? " por passo" : ""), "null");
    r.deferKey = "bench";
    return r;
  };
  reg_.add(Command{"perf.snapshot", "perf", "media de N quadros com a cena como esta: fps, avg/p99, CPU work, 8 zonas de CPU e de GPU, draw calls, objetos desenhados/culled, tris da BVH de RT, VRAM, RT de dois niveis (blasBuilds/tlasBuilds/tlasRefits/rtInst), CSM por quadro (csmRendered/Reused/Deferred), fisica em Play (physSteps/physStretch/physSimRatio) (--json)",
                   Perm::Edit, snapArgs, [snapStart](const Parsed& p) -> Result { return snapStart(p, false); }});
  reg_.add(Command{"perf.sweep", "perf", "perf.snapshot com cada feature pesada sozinha sobre o minimal (rt.gi, rt.ao, rt.reflections, rt.shadows, gi.probes, gtao, volumetric, shadows, bloom); restaura tudo; tabela de avg/delta/p99",
                   Perm::Edit, sweepArgs(snapArgs), [snapStart](const Parsed& p) -> Result { return snapStart(p, true); }});

  reg_.add(Command{"gpu.memory", "perf", "memoria de GPU por recurso vivo (alvos, texturas, malhas), com o trecho que criou; so o tamanho pedido, sem driver nem swapchain", Perm::Read,
                   {Arg{"max", false, "linhas (padrao 30, 1..1000)"}}, [this](const Parsed& p) -> Result {
    long long maxN = 30;
    if (const std::string* s = arg(p, {"max"}, "max")) if (!parseInt(*s, maxN) || maxN < 1 || maxN > 1000) return fail("bad_arg", "max: inteiro de 1 a 1000");
    const tool::rhi::MemoryLedger* mem = ed_.gpuDev ? ed_.gpuDev->memory() : nullptr;
    if (!mem) return fail("no_gpu", "a API ativa nao conta memoria de GPU");
    auto mb = [](tool::u64 b) { char t[32]; std::snprintf(t, sizeof t, "%.2f", static_cast<double>(b) / 1048576.0); return std::string(t); };
    std::string text = "memoria de GPU: " + mb(mem->total()) + " MB em " + std::to_string(mem->count()) + " recursos (pico " + mb(mem->peak()) + " MB)", rows;
    const auto groups = mem->groups();
    for (size_t i = 0; i < groups.size() && i < static_cast<size_t>(maxN); ++i) {
      const auto& g = groups[i];
      text += "\n  " + mb(g.bytes) + " MB  " + std::to_string(g.count) + "x " + g.what + (g.owner.empty() ? "" : "  [" + g.owner + "]");
      rows += (i ? "," : "") + std::string("{\"what\":") + q(g.what) + ",\"owner\":" + q(g.owner) + ",\"count\":" + std::to_string(g.count) + ",\"bytes\":" + std::to_string(g.bytes) + "}";
    }
    return okText(text, "{\"total\":" + std::to_string(mem->total()) + ",\"peak\":" + std::to_string(mem->peak()) + ",\"count\":" + std::to_string(mem->count()) + ",\"groups\":[" + rows + "]}");
  }});

  reg_.add(Command{"perf.soak", "perf", "corrida longa com a camera orbitando (padrao 60 s, 5..14400): quedas por minuto (>25 ms e >16.7 ms), pior quadro com a zona mais cara, crescimento de RAM/VRAM",
                   Perm::Edit, {Arg{"segundos", false, "5..14400 (padrao 60)"}, Arg{"graus", false, "graus por quadro (padrao 0.5)"}},
                   [this](const Parsed& p) -> Result {
    long long secs = 60;
    double graus = 0.5;
    if (const std::string* s = arg(p, {"segundos", "graus"}, "segundos")) if (!parseInt(*s, secs) || secs < 5 || secs > 14400) return fail("bad_arg", "segundos: inteiro de 5 a 14400");
    if (const std::string* s = arg(p, {"segundos", "graus"}, "graus")) if (!parseNum(*s, graus) || std::fabs(graus) > 360.0) return fail("bad_arg", "graus: numero entre -360 e 360");
    if (bench_.active || sweep_.active || soak_.active) return fail("busy", "medicao ja em andamento");
    if (ed_.prof.paused) return fail("bad_arg", "o Profiler esta pausado; despause antes");
    cancelOrbit("novo soak");
    std::string note;
    if (!beginOrbit(graus, 0xFFFFFFFFu, nullptr, nullptr, note)) return fail("no_camera", "nenhuma camera Principal na cena para a vista Game");
    soak_ = Soak{};
    soak_.seconds = static_cast<double>(secs);
    soak_.graus = graus;
    soak_.t0 = soak_.lastMem = std::chrono::steady_clock::now();
    soak_.lastIdx = ed_.prof.frameIndex;
    soak_.ram0 = soak_.ramPeak = processMemoryMB();
    ed_.prof.sys.wait();
    soak_.vram0 = ed_.prof.sys.get().vramUsedMB;
    soak_.active = true;
    ed_.requestFrame();
    Result r = okText("perf.soak: " + std::to_string(secs) + " s com a camera orbitando" + note, "null");
    r.deferKey = "bench";
    return r;
  }});

  reg_.add(Command{"cull.stats", "perf", "contagens do ultimo quadro por etapa: objetos na cena, culled por frustum/oclusao (CPU), visiveis na GPU, Entity Manager vs lista da CPU, draw calls e instancias", Perm::Read, {},
                   [this](const Parsed&) -> Result {
    std::size_t total = 0;
    auto& w = ed_.scene.world();
    w.eachRead<MeshRenderer>([&](tool::Entity e, const MeshRenderer&) { if (!w.has<Inactive>(e)) ++total; });
    const FrameCounters& fc = ed_.prof.last;
    const auto bt = ed_.renderFrameStats.backendTotal();
    const bool gpuOn = ed_.apiActive != 0;
    const bool gpuCull = gpuOn && ed_.gpu.gpuCullUsedLastFrame();
    const bool gpuOcc = gpuOn && ed_.gpu.gpuOcclusionUsedLastFrame();
    tool::u32 cpuVis = gpuOn ? ed_.gpu.cpuVisibleOpaque() : 0, gpuVis = 0;
    const bool haveGpuVis = gpuCull && ed_.gpu.readGpuVisibleCount(gpuVis);
    tool::u32 lod[8] = {}, emVis = 0;
    const bool emUsed = gpuOn && ed_.gpu.entityManagerUsedLastFrame();
    const bool haveEmVis = emUsed && ed_.gpu.entityScene().culledThisFrame() && ed_.gpu.entityScene().readLodCounts(lod, emVis);
    const tool::u32 emProxies = ed_.emStore_ ? ed_.emStore_->stats().proxies : 0;
    const tool::u32 gpuCulled = (haveEmVis && emProxies > emVis) ? (emProxies - emVis) : 0u;
    char b[1024];
    std::snprintf(b, sizeof b,
                  "cull.stats (ultimo quadro, %u vista(s))\n"
                  "objetos ativos na cena (MeshRenderer): %zu\n"
                  "CPU: desenhados %u, culled %u (frustum %u, oclusao em software %u); modo de oclusao efetivo: %s (motivo: %s)\n"
                  "GPU cull: %s; visiveis so pelo frustum (ref. CPU) %u; visiveis depois de frustum+oclusao %s; oclusao GPU %s\n"
                  "Entity Manager: %s, proxies %u, instancias visiveis %s, gpuCulled %s, draws indiretos %u; lista desenhada pela CPU: %zu\n"
                  "backend: %llu draw calls, %llu triangulos (com draw indireto os draw calls ficam fixos; o que cai e o numero de instancias)",
                  fc.views, total, fc.draws, fc.culled, fc.culled - fc.culledOcc, fc.culledOcc, ed_.occlusionModeUsed, ed_.occlusionOffReason(),
                  gpuCull ? "ativo" : "inativo", cpuVis, haveGpuVis ? std::to_string(gpuVis).c_str() : "n/a", gpuOcc ? "ativa" : "inativa",
                  emUsed ? "em uso" : (ed_.emLive_ ? "vivo" : "inativo"), emProxies, haveEmVis ? std::to_string(emVis).c_str() : "n/a",
                  haveEmVis ? std::to_string(gpuCulled).c_str() : "n/a", gpuOn ? ed_.gpu.entityDraws() : 0u, ed_.emCpuList_.size(),
                  static_cast<unsigned long long>(bt.backendDrawCalls), static_cast<unsigned long long>(bt.backendTriangles));
    const std::string data = "{\"views\":" + std::to_string(fc.views) + ",\"sceneObjects\":" + std::to_string(total) + ",\"cpuDrawn\":" + std::to_string(fc.draws) + ",\"cpuCulled\":" + std::to_string(fc.culled) +
                             ",\"cpuCulledFrustum\":" + std::to_string(fc.culled - fc.culledOcc) + ",\"cpuCulledOcclusion\":" + std::to_string(fc.culledOcc) + ",\"occlusionMode\":" + q(ed_.occlusionModeUsed) +
                             ",\"occlusionOffReason\":" + q(ed_.occlusionOffReason()) +
                             ",\"gpuCull\":" + jb(gpuCull) + ",\"gpuOcclusion\":" + jb(gpuOcc) + ",\"frustumVisible\":" + std::to_string(cpuVis) + ",\"gpuVisible\":" + (haveGpuVis ? std::to_string(gpuVis) : std::string("null")) +
                             ",\"emUsed\":" + jb(emUsed) + ",\"emProxies\":" + std::to_string(emProxies) + ",\"emVisibleInstances\":" + (haveEmVis ? std::to_string(emVis) : std::string("null")) +
                             ",\"gpuCulled\":" + (haveEmVis ? std::to_string(gpuCulled) : std::string("null")) +
                             ",\"emIndirectDraws\":" + std::to_string(gpuOn ? ed_.gpu.entityDraws() : 0u) + ",\"cpuListSize\":" + std::to_string(ed_.emCpuList_.size()) +
                             ",\"drawCalls\":" + std::to_string(bt.backendDrawCalls) + ",\"triangles\":" + std::to_string(bt.backendTriangles) + "}";
    return okText(b, data);
  }});
}

void ConsoleHost::registerEcsPhysicsCommands() {
  using namespace console_cmd;
  using namespace console_detail;
  // ------------------------------------------------------------------ ECS + Fisica (ecs_test.hpp)
  // Se ja estiver em Play, para primeiro via stopPlay() para restaurar o snapshot anterior (removendo esferas/corpos de
  // execucoes previas) antes de startEcsTest() armar um novo SpawnerComp e iniciar um Play limpo com snapshot garantido.
  reg_.add(Command{"ecs.spawn", "ecs", "cria N esferas de teste do ECS e inicia o Play (stop restaura a cena): count=1..1000000 (padrao 10000) physics=0|1 (padrao 0)",
                   Perm::Edit, {Arg{"count", false, "1..1000000 (padrao 10000)"}, Arg{"physics", false, "0 ou 1 (padrao 0)"}},
                   [this](const Parsed& p) -> Result {
    if (bench_.active || sweep_.active || soak_.active) return fail("busy", "medicao em andamento");
    const std::size_t maxPos = (p.named.count("count") ? 0u : 1u) + (p.named.count("physics") ? 0u : 1u);
    if (p.pos.size() > maxPos) return fail("bad_arg", "argumento sobrando: " + p.pos[maxPos]);
    long long count = 10000;
    long long physics = 0;
    if (const std::string* s = arg(p, {"count", "physics"}, "count")) {
      if (!parseInt(*s, count) || count < 1 || count > 1000000)
        return fail("bad_arg", "count: inteiro de 1 a 1000000");
    }
    if (const std::string* s = arg(p, {"count", "physics"}, "physics")) {
      if (!parseInt(*s, physics) || (physics != 0 && physics != 1))
        return fail("bad_arg", "physics: 0 ou 1");
    }
    if (ed_.playing) {
      cancelOrbit("ecs.spawn");
      ed_.stopPlay();
      restoreCameraIfStopped();
    }
    ed_.startEcsTest(count, physics != 0);
    ed_.requestFrame();
    const bool phys = (physics != 0);
    return okText("ecs.spawn: " + std::to_string(count) + " esferas (" + (phys ? "com fisica" : "sem fisica") + ")",
                  "{\"count\":" + std::to_string(count) + ",\"physics\":" + jb(phys) + "}");
  }});

  reg_.add(Command{"file.undo", "file", "desfaz a ultima alteracao de arquivo feita pelo MCP", Perm::Edit, {},
                   [this](const Parsed&) -> Result {
    if (ed_.project.root.empty()) return fail("no_project", "nenhum projeto aberto");
    if (fileUndo_.size() == 0) return fail("empty", "nenhuma alteracao de arquivo para desfazer");
    const mcp_files::FileResult fr = fileUndo_.undo(ed_.project.root);
    if (!fr.ok) return fail(fr.code, fr.message);
    asset_cmds::forgetFile(ed_, fr.path);
    std::string codingStatus = "not_open";
    if (ed_.onMcpFileChanged) codingStatus = ed_.onMcpFileChanged(ed_.project.root / fr.path, "undo");
    scriptChanged(fr.path, false);
    if (const auto edit = std::exchange(scriptEdit_, std::nullopt); edit && ed_.playing) {   // o Play volta junto com o arquivo
      ScriptCheckJob job;
      job.path = edit->path;
      scriptJobs_.start(std::move(job), edit->source);
    }
    const std::string data = "{\"reverted\":true,\"path\":" + q(fr.path) + ",\"codingNotified\":" + q(codingStatus) + "}";
    return okText("file.undo: revertido " + fr.path + " (coding: " + codingStatus + ")", data);
  }});
}

}  // namespace editor
