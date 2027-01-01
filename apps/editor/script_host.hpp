// script_host.hpp - Runtime 100% C++ Nativo com Hot-Reload por DLL (substitui QuickJS).
//
// Cada script .tool.cpp e compilado nativamente em uma DLL (cacheada por hash do codigo-fonte em .tool_script_cache/)
// e carregada via LoadLibraryW / GetProcAddress (ToolScript_Start, ToolScript_Update, ToolScript_OnEvent, ToolScript_Cleanup).
// Zero ponte JS, zero interpretador, zero GC: o codigo do jogo roda em velocidade nativa C++20.
#pragma once
#if defined(__ANDROID__)
#include <dlfcn.h>
#endif
#include "tool/core/log.hpp"
#include "tool/core/native_script_api.hpp"
#include "script_compiler.hpp"
#include "script_keys.hpp"
#include "script_targets.hpp"
#include "script_watchdog.hpp"
#include "tool/debug/debug.hpp"
#include "tool/input/input.hpp"
#include "tool/input/touch.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif

namespace editor {

namespace native_script_detail {

#if defined(_WIN32)
// Wrappers SEH puros (sem objetos C++ com destrutor na stack, exigencia C2712 do MSVC /EHsc):
// impedem que null-deref ou divisao por zero num .tool.cpp derrube o Editor.
__declspec(noinline) inline bool sehCallStart(ToolScriptStartFn fn, ToolScriptCtx* ctx, unsigned long* codeOut) noexcept {
  __try { fn(ctx); return true; }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (codeOut) *codeOut = GetExceptionCode(); return false; }
}
__declspec(noinline) inline bool sehCallUpdate(ToolScriptUpdateFn fn, ToolScriptCtx* ctx, float dt, unsigned long* codeOut) noexcept {
  __try { fn(ctx, dt); return true; }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (codeOut) *codeOut = GetExceptionCode(); return false; }
}
__declspec(noinline) inline bool sehCallEvent(ToolScriptEventFn fn, ToolScriptCtx* ctx, const char* ev, unsigned long* codeOut) noexcept {
  __try { fn(ctx, ev); return true; }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (codeOut) *codeOut = GetExceptionCode(); return false; }
}
#endif

} // namespace native_script_detail

class ScriptHost {
public:
  enum class CmdKind { Send, SetActive, Instantiate, Destroy, AddComp, RemoveComp, SetPos, SetRot, SetScale, MoveBy, SetCanvasVisible, SetParticlesPlaying, SetSoundPlaying, SetColor, SetMat, SetVel, AddImpulse, Motor, Drive, Ragdoll, Fly, SpritePlay, SpriteSet, SetLayer, SetLens };
  struct Cmd {
    CmdKind kind; std::string a, b; bool flag = false; float delay = 0.f; float v[4] = {0.f, 0.f, 0.f, 0.f};
    uint32_t by = ~0u, byGen = 0;   // Instantiate: quem pediu a copia
  };
  struct InputState {
    std::vector<std::string> held, pressed; float mouseDx = 0.f, mouseDy = 0.f;
  };
  struct Entry {
    uint32_t entity = 0, gen = 0; std::string name, source; bool enabled = true;
    std::string path;   // arquivo do script: junto com o codigo, define o modulo (contexto) que e compartilhado
  };
  struct DllModule {
#if defined(_WIN32)
    HMODULE dll = nullptr;
#elif defined(__ANDROID__)
    void* dll = nullptr;
#endif
    std::filesystem::path loadedDllPath;
    ToolScriptStartFn fnStart = nullptr;
    ToolScriptUpdateFn fnUpdate = nullptr;
    ToolScriptEventFn fnEvent = nullptr;
    ToolScriptCleanupFn fnCleanup = nullptr;   // opcional: script antigo nao exporta
    DllModule() = default;
    DllModule(const DllModule&) = delete;
    DllModule& operator=(const DllModule&) = delete;
    ~DllModule() {
#if defined(_WIN32)
      if (dll) { FreeLibrary(dll); dll = nullptr; }
      std::error_code ec;
      if (!loadedDllPath.empty() && loadedDllPath.filename().string().find("_run_") != std::string::npos) {
        std::filesystem::remove(loadedDllPath, ec);
      }
#elif defined(__ANDROID__)
      if (dll) dlclose(dll);
#endif
    }
  };
  struct Inst {
    uint32_t entity = 0, gen = 0; std::string name; bool started = false, failed = false; std::string error;
    std::string phase;
    std::string selfRef;   // o proprio objeto como alvo de comando (script_targets.hpp)
    int errLine = 0, errCol = 0;
    ScriptHost* host = nullptr;
    ToolScriptCtx ctx{};
    std::shared_ptr<DllModule> mod;
    ToolScriptStartFn fnStart = nullptr;
    ToolScriptUpdateFn fnUpdate = nullptr;
    ToolScriptEventFn fnEvent = nullptr;
  };

  static constexpr bool compiledIn() { return true; }

  static std::string stripModuleKeywords(const std::string& source, int& importLine) {
    importLine = 0;
    return source;
  }

  static bool compileCheck(const std::string& source, const std::string& name, int& line, int& col, std::string& msg) {
    col = 0;
    std::filesystem::path dll;
    return native_script_detail::compileCppToDll(source, dll, line, msg);
  }

  struct BgResult {
    bool ok = false;
    int errLine = 0;
    std::string errMsg;
    std::uint64_t srcHash = 0;
    std::filesystem::path dllPath;
  };
  struct CompiledEntry {
    bool ok = false;
    int errLine = 0;
    std::string errMsg;
    std::filesystem::path dllPath;
  };

  ScriptHost() = default;
  ScriptHost(const ScriptHost&) = delete;
  ScriptHost& operator=(const ScriptHost&) = delete;
  // Sem stopScripts antes, o dono pode ja ter destruido o que as funcoes ligadas capturam.
  ~ScriptHost() {
    lookup = nullptr; exists = nullptr; readLoose = nullptr; readSprite = nullptr; readVehicle = nullptr; readParam = nullptr;
    waitBackgroundBuilds();
    close();
  }

  void open(const std::vector<Entry>& list) {
    flushReadyBackgroundBuild();   // colhe build assincrono ja pronto antes de compilar para o Play
    close();
    open_ = true;
    now_ = 0.0;   // cada Play comeca com timeNow zerado antes mesmo do primeiro tickScripts
    cmds.clear();
    warned_.clear();
    mouseWanted = false;
    found.clear();
    spawnSeq = 0;
    std::vector<std::string> sources;   // so os ainda nao cacheados nem em compilacao em background entram no lote
    for (const Entry& en : list) {
      if (!en.enabled || en.source.empty()) continue;
      const std::uint64_t srcHash = native_script_detail::scriptSourceHash(en.source);
      if (bgHasPending_ && native_script_detail::scriptSourceHash(bgPendingSource_) == srcHash) bgHasPending_ = false;
      if (hasValidCompiledCache(srcHash)) continue;
      if (bgBusy_ && bgFut_.valid() && bgSrcHash_ == srcHash) continue;
      sources.push_back(en.source);
    }
    native_script_detail::compileMany(std::move(sources));
    for (const Entry& en : list) {
      if (!en.enabled || en.source.empty()) continue;
      awaitMatchingBackgroundBuild(native_script_detail::scriptSourceHash(en.source));
    }
    for (const Entry& en : list) add(en);
  }

  bool add(const Entry& en) {
    if (!en.enabled || en.source.empty()) return false;
    auto in = std::make_unique<Inst>();
    in->entity = en.entity; in->gen = en.gen; in->name = en.name; in->host = this;
    in->phase = "compile";
    // Um modulo (DLL, com seu estado estatico) por arquivo e codigo: dois arquivos com o mesmo texto nao dividem estado.
    const std::uint64_t codeHash = native_script_detail::scriptSourceHash(en.path + '\n' + en.source);
    auto cachedIt = dllCache_.find(codeHash);
    if (cachedIt != dllCache_.end() && cachedIt->second) {
      in->mod = cachedIt->second;
      in->fnStart = in->mod->fnStart;
      in->fnUpdate = in->mod->fnUpdate;
      in->fnEvent = in->mod->fnEvent;
      initCtx(*in);
      insts_.push_back(std::move(in));
      return true;
    }
    std::filesystem::path dllPath;
    int errLine = 0; std::string errMsg;
    if (!resolveCompiledDll(en.source, dllPath, errLine, errMsg)) {
      in->failed = true; in->errLine = errLine; in->error = errMsg;
      error(in.get(), "TOOL-C001", errMsg, errLine);
      insts_.push_back(std::move(in));
      return false;
    }
    auto mod = std::make_shared<DllModule>();
#if defined(_WIN32)
    // 1 shadow-copy + 1 LoadLibraryW compartilhado por todas as entidades que usam o mesmo script compilado.
    std::error_code ec;
    const std::filesystem::path runDll = dllPath.parent_path() / (dllPath.stem().string() + "_run_" + std::to_string(++dllLoadSeq_) + ".dll");
    std::filesystem::copy_file(dllPath, runDll, std::filesystem::copy_options::overwrite_existing, ec);
    const std::filesystem::path loadPath = ec ? dllPath : runDll;
    mod->dll = LoadLibraryW(loadPath.wstring().c_str());
    if (!mod->dll) {
      in->failed = true; in->error = "LoadLibrary failed for native C++ script DLL";
      error(in.get(), "TOOL-C002", in->error);
      insts_.push_back(std::move(in));
      return false;
    }
    mod->loadedDllPath = loadPath;
    if (auto fnVer = reinterpret_cast<ToolScriptApiVersionFn>(GetProcAddress(mod->dll, "ToolScript_ApiVersion"))) {
      if (fnVer() != TOOL_SCRIPT_API_VERSION) {
        FreeLibrary(mod->dll);
        mod->dll = nullptr;
        in->failed = true;
        in->error = "Incompatible script ABI version";
        error(in.get(), "TOOL-C003", in->error);
        insts_.push_back(std::move(in));
        return false;
      }
    }
    mod->fnStart = reinterpret_cast<ToolScriptStartFn>(GetProcAddress(mod->dll, "ToolScript_Start"));
    mod->fnUpdate = reinterpret_cast<ToolScriptUpdateFn>(GetProcAddress(mod->dll, "ToolScript_Update"));
    mod->fnEvent = reinterpret_cast<ToolScriptEventFn>(GetProcAddress(mod->dll, "ToolScript_OnEvent"));
    mod->fnCleanup = reinterpret_cast<ToolScriptCleanupFn>(GetProcAddress(mod->dll, "ToolScript_Cleanup"));
#elif defined(__ANDROID__)
    if (const char* why = openShipped(*mod, dllPath)) {
      in->failed = true; in->error = why;
      error(in.get(), mod->dll ? "TOOL-C003" : "TOOL-C002", in->error);
      insts_.push_back(std::move(in));
      return false;
    }
#endif
    dllCache_[codeHash] = mod;
    in->mod = mod;
    in->fnStart = mod->fnStart;
    in->fnUpdate = mod->fnUpdate;
    in->fnEvent = mod->fnEvent;
    initCtx(*in);
    insts_.push_back(std::move(in));
    return true;
  }

#if defined(__ANDROID__)
  // Script que veio no APK (lib/arm64-v8a): o sistema so deixa abrir codigo que chegou na instalacao. Nulo = abriu.
  static const char* openShipped(DllModule& mod, const std::filesystem::path& name) {
    mod.dll = dlopen(name.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!mod.dll) { const char* why = dlerror(); return why ? why : "dlopen failed for a script"; }
    const auto version = reinterpret_cast<ToolScriptApiVersionFn>(dlsym(mod.dll, "ToolScript_ApiVersion"));
    if (version && version() != TOOL_SCRIPT_API_VERSION) return "Incompatible script ABI version";
    mod.fnStart = reinterpret_cast<ToolScriptStartFn>(dlsym(mod.dll, "ToolScript_Start"));
    mod.fnUpdate = reinterpret_cast<ToolScriptUpdateFn>(dlsym(mod.dll, "ToolScript_Update"));
    mod.fnEvent = reinterpret_cast<ToolScriptEventFn>(dlsym(mod.dll, "ToolScript_OnEvent"));
    mod.fnCleanup = reinterpret_cast<ToolScriptCleanupFn>(dlsym(mod.dll, "ToolScript_Cleanup"));
    return nullptr;
  }
#endif

  // Entidade destruida ou sem o componente: limpa enquanto o objeto ainda existe. Os comandos ficam na fila.
  // Nao chamar de dentro de um laco sobre instances().
  void remove(uint32_t entity, uint32_t gen) {
    for (auto it = insts_.begin(); it != insts_.end();) {
      if ((*it)->entity != entity || (*it)->gen != gen) { ++it; continue; }
      callCleanup(**it);
      it = insts_.erase(it);
    }
  }

  // Stop, recarga e saida. Os comandos que a limpeza enfileirar sao descartados de proposito: o jogo acabou.
  void close() {
    for (auto& in : insts_) callCleanup(*in);   // antes do FreeLibrary (feito por ~DllModule)
    insts_.clear();
    dllCache_.clear();
    cmds.clear();
    warned_.clear();
    mouseWanted = false;
    found.clear();
    now_ = 0.0;   // nao vaza relogio de um Play encerrado para o proximo
    open_ = false;
  }

  bool isOpen() const { return open_; }
  std::size_t loadedModuleCount() const { return dllCache_.size(); }
  std::vector<std::unique_ptr<Inst>>& instances() { return insts_; }

  std::string statusOf(uint32_t entity, uint32_t gen) const {
    for (const auto& in : insts_) {
      if (in->entity == entity && in->gen == gen) {
        if (in->failed) return "error (C++): " + in->error;
        return "running (native C++ DLL)";
      }
    }
    return "not running";
  }

  void pushTransform(Inst& in, const float pos[3], const float rot[3], const float scale[3]) {
    for (int k = 0; k < 3; ++k) { in.ctx.pos[k] = pos[k]; in.ctx.rot[k] = rot[k]; in.ctx.scale[k] = scale[k]; }
    in.ctx.timeNow = now_;
    in.ctx.mouseDx = input.mouseDx;
    in.ctx.mouseDy = input.mouseDy;
  }

  bool pullTransform(Inst& in, float pos[3], float rot[3], float scale[3]) {
    auto ok3 = [](const float v[3]) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); };
    if (!ok3(in.ctx.pos) || !ok3(in.ctx.rot) || !ok3(in.ctx.scale)) {
      warn(&in, "TOOL-C004", "transform recebeu NaN/Inf no script C++ (ignorado)");
      return false;
    }
    for (int k = 0; k < 3; ++k) { pos[k] = in.ctx.pos[k]; rot[k] = in.ctx.rot[k]; scale[k] = in.ctx.scale[k]; }
    return true;
  }

  void reportCrash(Inst& in, const char* fnName, unsigned long sehCode) {
    if (sehCode == kScriptInterruptCode) {   // parado pelo vigia: o codigo parou no meio, entao ninguem mais usa esta DLL
      for (auto& other : insts_) if (other->mod == in.mod) { other->failed = true; other->error = "stopped"; }
      in.failed = true;
      in.error = std::string("stopped in ") + fnName + ": it did not return. Objects with this script stay off until the next Play";
      error(&in, "TOOL-E005", in.error);
      return;
    }
    char hex[32];
    std::snprintf(hex, sizeof hex, "0x%08lX", sehCode);
    in.failed = true;
    in.error = std::string("native crash in ") + fnName + " (SEH exception " + hex + ")";
    error(&in, "TOOL-C005", in.error);
  }

  bool callStart(Inst& in) {
    if (in.failed) return false;
    in.started = true;
    if (!in.fnStart) return true;
    in.phase = "start";
    const ScriptWatchdog::Call guard(watchdog, in.name, reinterpret_cast<const void*>(in.fnStart));
#if defined(_WIN32)
    unsigned long sehCode = 0;
    if (!native_script_detail::sehCallStart(in.fnStart, &in.ctx, &sehCode)) {
      reportCrash(in, "ToolScript_Start", sehCode);
      return false;
    }
#else
    in.fnStart(&in.ctx);
#endif
    return !in.failed;
  }

  bool callUpdate(Inst& in, float dt) {
    if (in.failed) return false;
    if (!in.fnUpdate) return true;
    in.phase = "update";
    const ScriptWatchdog::Call guard(watchdog, in.name, reinterpret_cast<const void*>(in.fnUpdate));
#if defined(_WIN32)
    unsigned long sehCode = 0;
    if (!native_script_detail::sehCallUpdate(in.fnUpdate, &in.ctx, dt, &sehCode)) {
      reportCrash(in, "ToolScript_Update", sehCode);
      return false;
    }
#else
    in.fnUpdate(&in.ctx, dt);
#endif
    return !in.failed;
  }

  bool callEvent(Inst& in, const std::string& ev) {
    if (in.failed) return false;
    if (!in.fnEvent) return true;
    in.phase = "OnEvent";
    const ScriptWatchdog::Call guard(watchdog, in.name, reinterpret_cast<const void*>(in.fnEvent));
#if defined(_WIN32)
    unsigned long sehCode = 0;
    if (!native_script_detail::sehCallEvent(in.fnEvent, &in.ctx, ev.c_str(), &sehCode)) {
      reportCrash(in, "ToolScript_OnEvent", sehCode);
      return false;
    }
#else
    in.fnEvent(&in.ctx, ev.c_str());
#endif
    return !in.failed;
  }

  // O ambiente do compilador leva segundos para ler: comeca ao abrir o editor, para o primeiro script nao esperar.
  void warmUp() {
#if defined(_WIN32)
    warm_ = std::async(std::launch::async, [] { (void)native_script_detail::compiler(); });
#endif
  }

  // Compilacao em background ao salvar/checar um .tool.cpp no painel Coding (nao trava o editor; fila de 1 slot para Ctrl+S seguidos).
  bool requestBackgroundBuild(const std::string& source, const std::string& name) {
    const std::uint64_t srcHash = native_script_detail::scriptSourceHash(source);
    if (bgBusy_) {
      if (!bgHasPending_ && bgSrcHash_ == srcHash) return true;   // ja esta compilando exatamente este codigo
      bgHasPending_ = true;
      bgPendingSource_ = source;
      bgPendingName_ = name;
      return true;
    }
    if (hasValidCompiledCache(srcHash)) return false;   // ja compilado e em cache: evita disparar cl.exe de novo
    launchBackgroundBuild(source, name, srcHash);
    return true;
  }
  bool backgroundBuildBusy() const { return bgBusy_; }
  int pollBackgroundBuild(std::string* msgOut = nullptr) {
    if (!bgBusy_ || !bgFut_.valid()) return 0;
    if (bgFut_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return 0;
    return finishBackgroundBuild(msgOut);
  }
  // Recolhe sem bloquear qualquer compilacao em background que ja tenha terminado (ex.: antes de startPlay).
  void flushReadyBackgroundBuild() {
    if (bgBusy_ && bgFut_.valid() && bgFut_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
      (void)finishBackgroundBuild(nullptr);
    }
  }

  std::vector<Cmd> cmds;
  double now_ = 0.0;
  void setTime(double now) { now_ = now; }
  bool mouseWanted = false;   // tool::lockMouse: quem prende de verdade e mouse_lock.hpp
  InputState input;
  std::function<bool(const std::string&, float out[3])> lookup;
  uint32_t spawnSeq = 0;
  std::function<bool(const std::string&)> exists;
  std::function<bool(const std::string&)> readLoose;                             // ragdoll solto?
  std::function<std::string(const std::string&)> readSprite;                     // clipe que esta tocando
  std::function<bool(const std::string&, float&, float&, int&)> readVehicle;   // velocidade, rpm, marcha
  std::function<bool(const std::string&, float v[3], bool&, int&)> readBody;    // velocidade, no chao, tipo do corpo
  std::function<bool(const std::string&, const std::string&)> readTag;           // o objeto tem a tag?
  std::function<std::string(const std::string&, int)> readTagged;                // referencia do objeto numero i com a tag
  std::function<bool(const std::string&, float&)> readVar;                       // false = a variavel nao existe
  std::function<void(const std::string&, float)> writeVar;
  std::function<bool(const std::string&, const std::string&, float&)> readParam;   // leitura de active/pos/rot/scale para getParam
  std::function<bool(const std::string&, tool::ActionState&)> readAction;        // false = a acao nao existe no Mapa de botoes
  std::function<std::string()> actionNames;
  std::function<bool(uint32_t, uint32_t, const ToolCastQuery&, ToolCastHit&)> castPhysics;   // indice e geracao de quem pergunta
  std::function<bool(const ToolSceneRequest&)> requestScene;                     // false = a cena nao existe
  std::function<float()> readSceneProgress;
  std::function<bool(const std::string&, const std::string&, const std::string&)> writeCanvasText;   // canvas, elemento, texto
  std::function<std::string(const std::string&, const std::string&)> readChild;   // dono, nome da parte -> referencia
  std::string child_;   // texto devolvido por childOf e spawn
  std::function<bool(const std::string&, const std::string&, int, float)> commandReticle;   // canvas, elemento, op, valor (canvas_hud_play)
  std::function<bool(int, tool::Touch&)> readTouch;                              // false = acabaram os toques
  ScriptWatchdog* watchdog = nullptr;   // do Editor; avisa quando um script nao volta
  ScriptFound found;   // nomes ja achados neste quadro: a aplicacao do comando nao varre a cena de novo

  // Os pedidos do quadro foram aplicados: as copias existem (ou o aviso ja saiu).
  void clearBorn() { born_.clear(); }

  // Para mensagens: a referencia do proprio objeto vira o nome dele.
  std::string labelOf(const std::string& target) const {
    ScriptRef ref;
    if (!decodeScriptRef(target, ref)) return target;
    for (const auto& in : insts_) if (in->entity == ref.index && in->gen == ref.generation) return in->name;
    return "(objeto destruido)";
  }

  bool checkTarget(Inst* in, const std::string& name, const char* fn) {
    if (!exists || (in && name == in->selfRef) || born_.count(name) || exists(name)) return true;   // o proprio existe: esta rodando
    warn(in, "TOOL-S005", std::string(fn) + ": objeto '" + name + "' nao existe na cena");
    return false;
  }

  void forgetWarnings() { warned_.clear(); }   // testes: o mesmo aviso sai de novo
  void warn(Inst* in, const std::string& code, const std::string& msg) {
    const std::string key = (in ? in->name : std::string()) + "|" + code + "|" + msg;
    if (!warned_.insert(key).second) return;
    tool::debug().report(code.c_str(), tool::Severity::Warning, (in ? "[" + in->name + "] " : std::string()) + msg);
  }

  void error(Inst* in, const std::string& code, const std::string& msg, int line = 0) {
    tool::debug().report(code.c_str(), tool::Severity::Error, (in ? "[" + in->name + "] " : std::string()) + msg, "", line);
  }

private:
  // Uma vez por instancia iniciada. Instancia com falha nao executa mais nada do script.
  void callCleanup(Inst& in) {
    if (!in.started) return;
    in.started = false;
    if (in.failed || !in.mod || !in.mod->fnCleanup) return;
    in.phase = "cleanup";
    const ScriptWatchdog::Call guard(watchdog, in.name, reinterpret_cast<const void*>(in.mod->fnCleanup));
#if defined(_WIN32)
    unsigned long sehCode = 0;
    // Mesma assinatura do Start: o mesmo wrapper SEH serve.
    if (!native_script_detail::sehCallStart(in.mod->fnCleanup, &in.ctx, &sehCode)) reportCrash(in, "ToolScript_Cleanup", sehCode);
#else
    in.mod->fnCleanup(&in.ctx);
#endif
  }

  std::unordered_set<std::string> born_;   // nomes das copias pedidas e ainda nao criadas
  std::future<void> warm_;
  std::string spriteClip_;   // texto devolvido por spriteClip
  std::string tagged_;       // texto devolvido por findByTag

  static void cbLogInfo(void* h, const char* m) { if (m) tool::logInfo(std::string("[C++ Script] ") + m); (void)h; }
  static void cbLogWarn(void* h, const char* m) { if (auto* in = static_cast<Inst*>(h); in && in->host && m) in->host->warn(in, "TOOL-C010", m); }
  static void cbLogError(void* h, const char* m) { if (auto* in = static_cast<Inst*>(h); in && in->host && m) in->host->error(in, "TOOL-C011", m); }
  static bool hasKey(Inst* in, const std::vector<std::string>& keys, const char* k) {
    for (const std::string& s : keys) if (sameKeyName(s, k)) return true;
    // Nome que nao existe nunca dispararia: o aviso sai uma vez, em vez de a tecla parecer quebrada.
    if (!isScriptKey(k)) in->host->warn(in, "TOOL-S004", std::string("tecla '") + k + "' nao existe. Nomes aceitos: " + scriptKeyList(" "));
    return false;
  }
  static bool cbKeyDown(void* h, const char* k) {
    auto* in = static_cast<Inst*>(h);
    return in && in->host && k && hasKey(in, in->host->input.held, k);
  }
  static bool cbKeyPressed(void* h, const char* k) {
    auto* in = static_cast<Inst*>(h);
    return in && in->host && k && hasKey(in, in->host->input.pressed, k);
  }
  // ctx->name passado como alvo (o mesmo ponteiro) e "eu mesmo", mesmo com nomes repetidos; outro texto e um nome.
  static const char* own(const Inst* in, const char* target) { return target == in->ctx.name ? in->selfRef.c_str() : target; }
  static void cbSendEvent(void* h, const char* target, const char* ev) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target || !ev) return;
    target = own(in, target);
    const std::string_view to(target);   // "*" (todos) e "tag:<tag>" sao grupos (Editor::sendEvent), nao nomes de objeto
    if (to != "*" && to.rfind("tag:", 0) != 0 && !in->host->checkTarget(in, target, "sendEvent")) return;
    in->host->cmds.push_back({CmdKind::Send, target, ev});
  }
  static void cbSetActive(void* h, const char* target, bool on) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target) return;
    target = own(in, target);
    if (!in->host->checkTarget(in, target, "setActive")) return;
    in->host->cmds.push_back({CmdKind::SetActive, target, "", on});
  }
  static void cbDestroy(void* h, const char* target, float delaySec) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target) return;
    target = own(in, target);
    if (!in->host->checkTarget(in, target, "destroyObject")) return;
    in->host->cmds.push_back({CmdKind::Destroy, target, "", false, std::max(0.f, delaySec)});
  }
  static void cbSetPos(void* h, const char* target, float x, float y, float z) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target) return;
    target = own(in, target);
    if (!in->host->checkTarget(in, target, "setPosition")) return;
    Cmd c{CmdKind::SetPos, target, ""}; c.v[0] = x; c.v[1] = y; c.v[2] = z;
    in->host->cmds.push_back(std::move(c));
  }
  static void cbSetRot(void* h, const char* target, float x, float y, float z) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target) return;
    target = own(in, target);
    if (!in->host->checkTarget(in, target, "setRotation")) return;
    Cmd c{CmdKind::SetRot, target, ""}; c.v[0] = x; c.v[1] = y; c.v[2] = z;
    in->host->cmds.push_back(std::move(c));
  }
  static void cbSetScale(void* h, const char* target, float x, float y, float z) { pushMotion(h, CmdKind::SetScale, "setScale", target, x, y, z); }
  static void cbMoveBy(void* h, const char* target, float dx, float dy, float dz) { pushMotion(h, CmdKind::MoveBy, "moveBy", target, dx, dy, dz); }
  static bool cbGetParam(void* h, const char* target, const char* param, float* outVal) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->readParam || !target || !param || !outVal) return false;
    *outVal = 0.f;
    target = own(in, target);
    if (!in->host->checkTarget(in, target, "getParam")) return false;
    if (in->host->readParam(target, param, *outVal)) return true;
    in->host->warn(in, "TOOL-S006", std::string("getParam: parametro '") + param + "' invalido ou objeto '" + in->host->labelOf(target) + "' sem Transform");
    return false;
  }
  static void cbSetCanvasVisible(void* h, const char* target, bool visible) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target) return;
    target = own(in, target);
    if (!in->host->checkTarget(in, target, "setCanvasVisible")) return;
    in->host->cmds.push_back({CmdKind::SetCanvasVisible, target, "", visible});
  }
  static void cbSetParticlesPlaying(void* h, const char* target, bool playing) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target) return;
    target = own(in, target);
    if (!in->host->checkTarget(in, target, "setParticlesPlaying")) return;
    in->host->cmds.push_back({CmdKind::SetParticlesPlaying, target, "", playing});
  }
  static bool cbSceneRequest(void* h, const ToolSceneRequest* request) {
    auto* in = static_cast<Inst*>(h);
    return in && in->host && in->host->requestScene && request && in->host->requestScene(*request);
  }
  static float cbSceneProgress(void* h) {
    auto* in = static_cast<Inst*>(h);
    return in && in->host && in->host->readSceneProgress ? in->host->readSceneProgress() : -1.f;
  }
  static void cbSetCanvasText(void* h, const char* canvas, const char* element, const char* text) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->writeCanvasText || !canvas || !element || !text) return;
    if (!in->host->writeCanvasText(canvas, element, text))
      in->host->warn(in, "TOOL-S005", std::string("text: o Canvas '") + canvas + "' com o elemento '" + element + "' nao existe na cena (numa reticula, confira tambem o nome da mira)");
  }
  static const char* cbChildOf(void* h, const char* parent, const char* name) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->readChild || !parent || !name) return "";
    in->host->child_ = in->host->readChild(own(in, parent), name);
    return in->host->child_.c_str();
  }
  static const char* cbSpawn(void* h, const char* src, const float* pos3) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !src || !in->host->checkTarget(in, own(in, src), "spawn")) return "";
    // O texto cabe em 40 mesmo quando o molde tem um nome comprido.
    in->host->child_ = in->host->labelOf(own(in, src)).substr(0, 28) + "#" + std::to_string(++in->host->spawnSeq);
    cbSpawnCopy(h, src, in->host->child_.c_str(), pos3);
    return in->host->child_.c_str();
  }
  static void cbReticleCommand(void* h, const char* canvas, const char* element, int op, float value) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->commandReticle || !canvas || !element) return;
    if (!in->host->commandReticle(canvas, element, op, value))
      in->host->warn(in, "TOOL-S005", std::string("reticle: o Canvas '") + canvas + "' com a reticula '" + element + "' nao existe na cena");
  }
  static void cbLockMouse(void* h, bool on) {
    auto* in = static_cast<Inst*>(h);
    if (in && in->host) in->host->mouseWanted = on;
  }
  static void cbSetRenderLayer(void* h, const char* target, const char* layer) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target || !layer) return;
    target = own(in, target);
    if (in->host->checkTarget(in, target, "layer")) in->host->cmds.push_back({CmdKind::SetLayer, target, layer});
  }
  static void cbSetCameraLens(void* h, const char* camera, float fov, float zoom) {
    pushMotion(h, CmdKind::SetLens, "fov/zoom", camera, fov, zoom, 0.f);
  }
  static void cbSetSoundPlaying(void* h, const char* target, bool playing) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target) return;
    target = own(in, target);
    if (std::strncmp(target, "Assets/", 7) != 0 && !in->host->checkTarget(in, target, "sound")) return;
    in->host->cmds.push_back({CmdKind::SetSoundPlaying, target, "", playing});
  }
  static bool validCast(const ToolCastQuery& q) {
    float sum = q.maxDistance;
    for (int i = 0; i < 3; ++i) sum += q.origin[i] * 0.f + q.direction[i] * 0.f + q.size[i] * 0.f + q.rotation[i] * 0.f;   // NaN e infinito contaminam
    if (!std::isfinite(sum) || q.maxDistance <= 0.f) return false;
    const int sizes = q.shape == TOOL_CAST_RAY ? 0 : q.shape == TOOL_CAST_ROUND ? 1 : q.space;
    return std::all_of(q.size, q.size + sizes, [](float side) { return side > 0.f; });
  }
  static bool cbCastPhysics(void* h, const ToolCastQuery* q, ToolCastHit* hit) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->castPhysics || !q || !hit) return false;
    if (validCast(*q)) return in->host->castPhysics(in->entity, in->gen, *q, *hit);
    in->host->warn(in, "TOOL-S006", "physics: a distancia e o tamanho do volume tem de ser maiores que zero, e nenhum valor pode ser NaN ou infinito");
    return false;
  }
  static void cbSetVel(void* h, const char* target, float x, float y, float z) { pushMotion(h, CmdKind::SetVel, "setVelocity", target, x, y, z); }
  static void cbAddImpulse(void* h, const char* target, float x, float y, float z) { pushMotion(h, CmdKind::AddImpulse, "addImpulse", target, x, y, z); }
  static void cbSetMotor(void* h, const char* target, float speed) { pushMotion(h, CmdKind::Motor, "setMotor", target, speed, 0.f, 0.f); }
  static void cbDrive(void* h, const char* target, float throttle, float steer, float brake) { pushMotion(h, CmdKind::Drive, "drive", target, throttle, steer, brake); }
  static void cbSetRagdoll(void* h, const char* target, bool loose) { pushMotion(h, CmdKind::Ragdoll, "setRagdoll", target, loose ? 1.f : 0.f, 0.f, 0.f); }
  static void cbFly(void* h, const char* target, float throttle, float pitch, float roll, float yaw) {
    pushMotion(h, CmdKind::Fly, "fly", target, throttle, pitch, roll, yaw);
  }
  static bool cbRagdollLoose(void* h, const char* target) {
    auto* in = static_cast<Inst*>(h);
    return in && in->host && in->host->readLoose && target && in->host->readLoose(own(in, target));
  }
  static void cbSpritePlay(void* h, const char* target, const char* clip, bool restart) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target || !clip) return;
    target = own(in, target);
    if (in->host->checkTarget(in, target, "sprite.play")) in->host->cmds.push_back({CmdKind::SpritePlay, target, clip, restart});
  }
  static void cbSpriteSet(void* h, const char* target, const char* field, float value) {
    if (!field) return;
    const std::string f = field;
    if (f != "flipX" && f != "flipY" && f != "speed") {
      if (auto* in = static_cast<Inst*>(h); in && in->host) in->host->warn(in, "TOOL-S006", "spriteSet: '" + f + "' nao existe (use flipX, flipY ou speed)");
      return;
    }
    pushMotion(h, CmdKind::SpriteSet, "sprite", target, value, 0.f, 0.f, 0.f, field);
  }
  static const char* cbSpriteClip(void* h, const char* target) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->readSprite || !target) return "";
    in->host->spriteClip_ = in->host->readSprite(own(in, target));
    return in->host->spriteClip_.c_str();
  }
  static bool cbBodyState(void* h, const char* target, float velocity[3], bool* grounded, int* kind) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->readBody || !target || !velocity || !grounded || !kind) return false;
    velocity[0] = velocity[1] = velocity[2] = 0.f; *grounded = false; *kind = 0;
    target = own(in, target);
    if (!in->host->checkTarget(in, target, "body")) return false;
    if (in->host->readBody(target, velocity, *grounded, *kind)) return true;
    in->host->warn(in, "TOOL-S010", "body: o objeto '" + in->host->labelOf(target) + "' nao tem corpo de fisica neste Play");
    return false;
  }
  static bool cbHasTag(void* h, const char* target, const char* tag) {
    auto* in = static_cast<Inst*>(h);
    return in && in->host && in->host->readTag && target && tag && in->host->readTag(own(in, target), tag);
  }
  static const char* cbFindByTag(void* h, const char* tag, int index) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->readTagged || !tag || index < 0) return "";
    in->host->tagged_ = in->host->readTagged(tag, index);
    return in->host->tagged_.c_str();
  }
  // So letras, numeros e _: e o que o texto {nome} do Canvas e os blocos do Narrative aceitam.
  static bool checkVar(Inst* in, const std::string& name) {
    bool ok = !name.empty() && name.size() < 40 && !(name[0] >= '0' && name[0] <= '9');
    for (const char c : name) ok = ok && (std::isalnum(static_cast<unsigned char>(c)) || c == '_');
    if (!ok) in->host->warn(in, "TOOL-S006", "game: '" + name + "' nao serve como nome de variavel (letras sem acento, numeros e _)");
    return ok;
  }
  static float cbVarGet(void* h, const char* name, float fallback) {
    auto* in = static_cast<Inst*>(h);
    float v = fallback;
    if (in && in->host && in->host->readVar && name && checkVar(in, name) && !in->host->readVar(name, v)) return fallback;
    return v;
  }
  static void cbVarSet(void* h, const char* name, float value) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->writeVar || !name || !checkVar(in, name)) return;
    if (!std::isfinite(value)) { in->host->warn(in, "TOOL-S006", "game.set: valor NaN ou infinito ignorado"); return; }
    in->host->writeVar(name, value);
  }
  static bool cbActionState(void* h, const char* action, float* value, bool* down, bool* pressed, bool* released) {
    auto* in = static_cast<Inst*>(h);
    if (!value || !down || !pressed || !released) return false;
    *value = 0.f; *down = *pressed = *released = false;
    if (!in || !in->host || !in->host->readAction || !action) return false;
    tool::ActionState s;
    if (!in->host->readAction(action, s)) {
      in->host->warn(in, "TOOL-S012", std::string("input: a acao '") + action + "' nao existe no Mapa de botoes. Acoes: " + in->host->actionNames());
      return false;
    }
    *value = s.value; *down = s.down; *pressed = s.pressed; *released = s.released;
    return true;
  }
  static bool cbTouchState(void* h, int index, float position[2], int* finger, bool* pressed, bool* released) {
    auto* in = static_cast<Inst*>(h);
    tool::Touch t;
    if (!in || !in->host || !in->host->readTouch || !position || !finger || !pressed || !released || !in->host->readTouch(index, t)) return false;
    position[0] = t.x; position[1] = t.y; *finger = t.finger; *pressed = t.pressed; *released = t.released;
    return true;
  }
  static bool cbVehicleState(void* h, const char* target, float* speed, float* rpm, int* gear) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->readVehicle || !target || !speed || !rpm || !gear) return false;
    return in->host->readVehicle(own(in, target), *speed, *rpm, *gear);
  }
  static void pushMotion(void* h, CmdKind kind, const char* fn, const char* target, float x, float y, float z, float w = 0.f, const char* detail = "") {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target) return;
    target = own(in, target);
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(w)) {
      in->host->warn(in, "TOOL-S006", std::string(fn) + ": valor NaN ou infinito ignorado");
      return;
    }
    if (!in->host->checkTarget(in, target, fn)) return;
    Cmd c{kind, target, detail}; c.v[0] = x; c.v[1] = y; c.v[2] = z; c.v[3] = w;
    in->host->cmds.push_back(std::move(c));
  }
  static void cbSetColor(void* h, const char* target, float r, float g, float b) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target) return;
    target = own(in, target);
    if (!in->host->checkTarget(in, target, "setColor")) return;
    Cmd c{CmdKind::SetColor, target, ""}; c.v[0] = r; c.v[1] = g; c.v[2] = b;
    in->host->cmds.push_back(std::move(c));
  }
  // Propriedade do material (roughness, metallic, emissive, opacity). Nome desconhecido e recusado com aviso.
  static void cbSetMat(void* h, const char* target, const char* prop, float value) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !target || !prop) return;
    target = own(in, target);
    const std::string p = prop;
    if (p != "roughness" && p != "metallic" && p != "emissive" && p != "opacity") {
      in->host->warn(in, "TOOL-S006", "setMaterialValue: propriedade '" + p + "' nao existe (use roughness, metallic, emissive ou opacity)");
      return;
    }
    if (!in->host->checkTarget(in, target, "setMaterialValue")) return;
    Cmd c{CmdKind::SetMat, target, p}; c.v[0] = value;
    in->host->cmds.push_back(std::move(c));
  }
  static bool cbLookupPos(void* h, const char* target, float outPos[3]) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !in->host->lookup || !target || !outPos) return false;
    return in->host->lookup(own(in, target), outPos);
  }
  static void cbSpawnCopy(void* h, const char* src, const char* newName, const float* pos3) {
    auto* in = static_cast<Inst*>(h);
    if (!in || !in->host || !src || !in->host->checkTarget(in, own(in, src), "spawnCopy")) return;
    // O nome da copia sai do nome digitado, nao da referencia.
    std::string copyName = newName ? std::string(newName) : (std::string(src) + "#" + std::to_string(++in->host->spawnSeq));
    Cmd c{CmdKind::Instantiate, own(in, src), std::move(copyName)};
    c.by = in->entity; c.byGen = in->gen;
    if (pos3) { c.flag = true; c.v[0] = pos3[0]; c.v[1] = pos3[1]; c.v[2] = pos3[2]; }
    in->host->born_.insert(c.b);   // comando seguinte neste quadro ja pode falar com a copia
    in->host->cmds.push_back(std::move(c));
  }

  void initCtx(Inst& in) {
    in.ctx = ToolScriptCtx{};
    in.ctx.apiVersion = TOOL_SCRIPT_API_VERSION;
    in.ctx.structSize = static_cast<uint32_t>(sizeof(ToolScriptCtx));
    in.ctx.entityIndex = in.entity;
    in.ctx.entityGen = in.gen;
    in.ctx.name = in.name.c_str();
    in.selfRef = scriptRefOf(in.entity, in.gen);
    in.ctx.selfRef = in.selfRef.c_str();
    in.ctx.scale[0] = in.ctx.scale[1] = in.ctx.scale[2] = 1.f;
    in.ctx.host = &in;
    in.ctx.logInfo = &cbLogInfo;
    in.ctx.logWarn = &cbLogWarn;
    in.ctx.logError = &cbLogError;
    in.ctx.keyDown = &cbKeyDown;
    in.ctx.keyPressed = &cbKeyPressed;
    in.ctx.sendEvent = &cbSendEvent;
    in.ctx.setActive = &cbSetActive;
    in.ctx.destroyObject = &cbDestroy;
    in.ctx.setPosition = &cbSetPos;
    in.ctx.setRotation = &cbSetRot;
    in.ctx.setColor = &cbSetColor;
    in.ctx.lookupPos = &cbLookupPos;
    in.ctx.spawnCopy = &cbSpawnCopy;
    in.ctx.setMaterialValue = &cbSetMat;
    in.ctx.setVelocity = &cbSetVel;
    in.ctx.addImpulse = &cbAddImpulse;
    in.ctx.setMotor = &cbSetMotor;
    in.ctx.drive = &cbDrive;
    in.ctx.setRagdoll = &cbSetRagdoll;
    in.ctx.fly = &cbFly;
    in.ctx.ragdollLoose = &cbRagdollLoose;
    in.ctx.vehicleState = &cbVehicleState;
    in.ctx.spritePlay = &cbSpritePlay;
    in.ctx.spriteSet = &cbSpriteSet;
    in.ctx.spriteClip = &cbSpriteClip;
    in.ctx.bodyState = &cbBodyState;
    in.ctx.hasTag = &cbHasTag;
    in.ctx.findByTag = &cbFindByTag;
    in.ctx.varGet = &cbVarGet;
    in.ctx.varSet = &cbVarSet;
    in.ctx.actionState = &cbActionState;
    in.ctx.touchState = &cbTouchState;
    in.ctx.setScale = &cbSetScale;
    in.ctx.moveBy = &cbMoveBy;
    in.ctx.getParam = &cbGetParam;
    in.ctx.setCanvasVisible = &cbSetCanvasVisible;
    in.ctx.setParticlesPlaying = &cbSetParticlesPlaying;
    in.ctx.setSoundPlaying = &cbSetSoundPlaying;
    in.ctx.castPhysics = &cbCastPhysics;
    in.ctx.sceneRequest = &cbSceneRequest;
    in.ctx.sceneProgress = &cbSceneProgress;
    in.ctx.setCanvasText = &cbSetCanvasText;
    in.ctx.lockMouse = &cbLockMouse;
    in.ctx.setRenderLayer = &cbSetRenderLayer;
    in.ctx.setCameraLens = &cbSetCameraLens;
    in.ctx.reticleCommand = &cbReticleCommand;
    in.ctx.childOf = &cbChildOf;
    in.ctx.spawn = &cbSpawn;
  }

  bool hasValidCompiledCache(std::uint64_t srcHash) const {
    const auto it = compiledCache_.find(srcHash);
    if (it == compiledCache_.end() || !it->second.ok || it->second.dllPath.empty()) return false;
    std::error_code ec;
    return std::filesystem::exists(it->second.dllPath, ec) && std::filesystem::file_size(it->second.dllPath, ec) > 0;
  }

  void storeCompiledResult(const BgResult& r) {
    if (r.srcHash == 0) return;
    compiledCache_[r.srcHash] = CompiledEntry{r.ok, r.errLine, r.errMsg, r.dllPath};
  }

  int finishBackgroundBuild(std::string* msgOut) {
    bgBusy_ = false;
    const std::string finishedName = bgName_;
    const BgResult r = bgFut_.get();
    bgSrcHash_ = 0;
    storeCompiledResult(r);
    if (bgHasPending_) {
      bgHasPending_ = false;
      std::string nextSrc = std::move(bgPendingSource_);
      std::string nextName = std::move(bgPendingName_);
      const std::uint64_t nextHash = native_script_detail::scriptSourceHash(nextSrc);
      if (!hasValidCompiledCache(nextHash)) launchBackgroundBuild(nextSrc, nextName, nextHash);
    }
    if (r.ok) {
      if (msgOut) *msgOut = "C++ script compiled OK: " + finishedName + " (ready for hot-reload)";
      return 1;
    }
    if (msgOut) *msgOut = "C++ compile error [" + finishedName + "]: " + r.errMsg;
    return -1;
  }

  void awaitMatchingBackgroundBuild(std::uint64_t srcHash) {
    while (bgBusy_ && bgFut_.valid() && bgSrcHash_ == srcHash) {
      bgFut_.wait();
      (void)finishBackgroundBuild(nullptr);
    }
  }

  void waitBackgroundBuilds() {
    bgHasPending_ = false;
    if (bgBusy_ && bgFut_.valid()) {
      bgFut_.wait();
      bgBusy_ = false;
      (void)bgFut_.get();
    }
    if (warm_.valid()) warm_.wait();
  }

  bool resolveCompiledDll(const std::string& source, std::filesystem::path& dllOut, int& errLine, std::string& errMsg) {
    const std::uint64_t srcHash = native_script_detail::scriptSourceHash(source);
    awaitMatchingBackgroundBuild(srcHash);
    if (hasValidCompiledCache(srcHash)) {
      dllOut = compiledCache_[srcHash].dllPath;
      errLine = 0;
      errMsg.clear();
      return true;
    }
    const bool ok = native_script_detail::compileCppToDll(source, dllOut, errLine, errMsg);
    compiledCache_[srcHash] = CompiledEntry{ok, errLine, errMsg, dllOut};
    return ok;
  }

  void launchBackgroundBuild(const std::string& source, const std::string& name, std::uint64_t srcHash) {
    bgBusy_ = true;
    bgName_ = name;
    bgSrcHash_ = srcHash;
    bgFut_ = std::async(std::launch::async, [source, srcHash]() -> BgResult {
      BgResult r;
      r.srcHash = srcHash;
      r.ok = native_script_detail::compileCppToDll(source, r.dllPath, r.errLine, r.errMsg);
      return r;
    });
  }

  bool open_ = false;
  std::vector<std::unique_ptr<Inst>> insts_;
  std::unordered_map<std::uint64_t, std::shared_ptr<DllModule>> dllCache_;
  std::unordered_map<std::uint64_t, CompiledEntry> compiledCache_;
  std::set<std::string> warned_;
  uint64_t dllLoadSeq_ = 0;
  bool bgBusy_ = false;
  bool bgHasPending_ = false;
  std::uint64_t bgSrcHash_ = 0;
  std::string bgName_, bgPendingName_, bgPendingSource_;
  std::future<BgResult> bgFut_;
};

} // namespace editor
