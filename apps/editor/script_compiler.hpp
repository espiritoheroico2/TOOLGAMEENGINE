// script_compiler.hpp - Do texto de um .tool.cpp a uma DLL, com cache pelo conteudo. Sem dependencia do editor.
//
// O compilador e chamado direto, com o ambiente do Visual Studio lido uma vez so: chamar o vcvars64.bat em cada script
// custava mais que compilar. Scripts diferentes compilam ao mesmo tempo; o mesmo script pedido duas vezes espera o primeiro.
// O jogo exportado leva as DLLs prontas (packScripts) e nao precisa de compilador.
#pragma once
#include "tool/core/log.hpp"
#include "tool/core/native_script_api.hpp"

#include <algorithm>
#include <cctype>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace editor {

namespace native_script_detail {

inline std::uint64_t fnv1a64(const std::string& s) {
  std::uint64_t h = 14695981039346656037ull;
  for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
  return h;
}

inline std::string hex64(std::uint64_t v) {
  char b[17];
  std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(v));
  return std::string(b);
}

inline std::string fileText(const std::filesystem::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream ss; ss << f.rdbuf();
  return ss.str();
}

inline std::filesystem::path findEngineIncludeDir() {
  std::error_code ec;
  const std::filesystem::path candidates[] = {
#ifdef TOOL_SOURCE_DIR
    std::filesystem::path(TOOL_SOURCE_DIR) / "engine" / "core" / "include",
#endif
    std::filesystem::current_path(ec) / "engine" / "core" / "include",
    std::filesystem::current_path(ec).parent_path() / "engine" / "core" / "include",
    std::filesystem::path("engine/core/include")
  };
  for (const auto& c : candidates) {
    if (std::filesystem::exists(c / "tool" / "core" / "native_script_api.hpp", ec)) return std::filesystem::weakly_canonical(c, ec);
  }
  return {};
}

// Extrai o primeiro erro de compilacao do log do MSVC: "arquivo.cpp(12): error C2065: ..."
inline void parseMsvcError(const std::string& log, int& lineOut, std::string& msgOut) {
  lineOut = 0;
  std::istringstream ss(log);
  std::string line;
  while (std::getline(ss, line)) {
    if (line.find("error ") != std::string::npos || line.find("fatal error ") != std::string::npos) {
      const size_t lp = line.find('('), rp = line.find(')', lp == std::string::npos ? 0 : lp);
      if (lp != std::string::npos && rp != std::string::npos && rp > lp + 1) {
        lineOut = std::atoi(line.substr(lp + 1, rp - lp - 1).c_str());
      }
      msgOut = line;
      return;
    }
  }
  msgOut = log.empty() ? "C++ script compilation failed" : log.substr(0, 240);
}

// Fim do comentario /* */ ou do texto entre aspas que comeca em `i`; o proprio `i` se nao comeca nada ali.
inline std::size_t skipQuoted(std::string_view src, std::size_t i) {
  const char q = src[i];
  if (q == '/' && i + 1 < src.size() && src[i + 1] == '*') return std::min(src.size(), src.find("*/", i + 2) == std::string_view::npos ? src.size() : src.find("*/", i + 2) + 2);
  if (q != '"' && q != '\'') return i;
  for (++i; i < src.size() && src[i] != q; ++i) if (src[i] == '\\') ++i;
  return std::min(src.size(), i + 1);
}

// Detecta `static` mutavel em script C++ (ignora strings, comentarios, const, constexpr, thread_local e static inline de funcao).
inline bool detectMutableStaticInScript(std::string_view src) {
  auto isId = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
  bool visible = false;   // a declaracao seguinte tem "//[visible]": e campo do Inspector, igual para todas as copias
  for (std::size_t i = 0; i < src.size();) {
    const char c = src[i];
    if (c == '/' && i + 1 < src.size() && src[i + 1] == '/') {
      const std::size_t from = i; while (i < src.size() && src[i] != '\n') ++i;
      visible = src.substr(from, i - from).find("[visible]") != std::string_view::npos; continue;
    }
    if (c == ';' || c == '{') visible = false;   // '{': o static de dentro da funcao nao e o campo
    if (const std::size_t end = skipQuoted(src, i); end != i) { i = end; continue; }
    if (isId(c) && (i == 0 || !isId(src[i - 1])) && src.substr(i, 6) == "static" && (i + 6 == src.size() || !isId(src[i + 6]))) {
      std::size_t end = i + 6;
      while (end < src.size() && src[end] != ';' && src[end] != '{' && src[end] != '\n') ++end;
      const std::string_view decl = src.substr(i, end - i);
      const bool safe = visible || decl.find("const") != std::string_view::npos || decl.find("thread_local") != std::string_view::npos ||
                        decl.find("inline") != std::string_view::npos || (decl.find('(') != std::string_view::npos && decl.find('=') == std::string_view::npos);
      if (!safe) return true;
      i = end;
      continue;
    }
    ++i;
  }
  return false;
}

// Texto de todo cabecalho que um script pode incluir (tool/core e subpastas), em ordem fixa. A lista escrita a mao deixava
// arquivo novo de fora, e o script rodava com a DLL velha sem aviso.
inline std::string scriptHeadersText(const std::filesystem::path& incDir) {
  std::error_code ec;
  std::vector<std::filesystem::path> files;
  for (std::filesystem::recursive_directory_iterator it(incDir / "tool" / "core", ec), end; !ec && it != end; it.increment(ec))
    if (it->path().extension() == ".hpp") files.push_back(it->path());
  std::sort(files.begin(), files.end());
  std::string text;
  for (const auto& f : files) text += f.filename().string() + "\n" + fileText(f);
  return text;
}

inline std::uint64_t scriptSourceHash(const std::string& source) {
  std::uint64_t h = fnv1a64(source);
  h ^= static_cast<std::uint64_t>(TOOL_SCRIPT_API_VERSION) * 0x9E3779B97F4A7C15ull;
  return h ? h : 1ull;
}

// Pasta com as DLLs que vieram com o jogo exportado; vazia no editor. Escrita uma vez, antes do primeiro Play.
inline std::filesystem::path& shippedScripts() { static std::filesystem::path dir; return dir; }
inline std::string shippedName(const std::string& source) {
#if defined(__ANDROID__)
  return "libscript_" + hex64(scriptSourceHash(source)) + ".so";   // montado por tools/android/build_apk.py com a mesma conta
#else
  return "script_" + hex64(scriptSourceHash(source)) + ".dll";
#endif
}

#if defined(_WIN32)
// Roda e espera. `logFile` recebe a saida; vazio = descartada. `env` = bloco de ambiente; vazio = o deste processo. Passado o tempo, encerra o processo que abriu.
inline DWORD runHidden(const char* exe, std::string cmd, const std::filesystem::path& logFile, DWORD timeoutMs, std::string env = {}) {
  SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
  HANDLE log = CreateFileW(logFile.empty() ? L"NUL" : logFile.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &sa,
                           logFile.empty() ? OPEN_EXISTING : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  STARTUPINFOA si{}; si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdOutput = si.hStdError = log;
  PROCESS_INFORMATION pi{};
  DWORD code = 1;
  if (CreateProcessA(exe, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, env.empty() ? nullptr : env.data(), nullptr, &si, &pi)) {
    if (WaitForSingleObject(pi.hProcess, timeoutMs) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
    else { TerminateProcess(pi.hProcess, 1); WaitForSingleObject(pi.hProcess, 5000); }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
  }
  if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
  return code;
}

inline std::string findVcvars64Bat() {
  std::error_code ec;
  const char* roots[] = {"C:\\Program Files\\Microsoft Visual Studio", "C:\\Program Files (x86)\\Microsoft Visual Studio"};
  const char* vers[]  = {"18", "2026", "2022", "2019"};
  const char* eds[]   = {"Community", "Professional", "Enterprise", "BuildTools"};
  for (const char* r : roots)
    for (const char* v : vers)
      for (const char* e : eds) {
        const std::filesystem::path bat = std::filesystem::path(r) / v / e / "VC" / "Auxiliary" / "Build" / "vcvars64.bat";
        if (std::filesystem::exists(bat, ec)) return bat.string();
      }
  char pf86[MAX_PATH] = "C:\\Program Files (x86)";
  GetEnvironmentVariableA("ProgramFiles(x86)", pf86, sizeof pf86);
  const std::filesystem::path vswhere = std::filesystem::path(pf86) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe";
  if (!std::filesystem::exists(vswhere, ec)) return {};
  const std::filesystem::path out = std::filesystem::temp_directory_path(ec) / ("tool_vswhere_" + std::to_string(GetCurrentProcessId()) + ".txt");
  runHidden(nullptr, "\"" + vswhere.string() + "\" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath", out, 15000);
  std::istringstream lines(fileText(out));
  std::filesystem::remove(out, ec);
  std::string line;
  std::getline(lines, line);
  while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
  if (line.empty()) return {};
  const std::filesystem::path bat = std::filesystem::path(line) / "VC" / "Auxiliary" / "Build" / "vcvars64.bat";
  return std::filesystem::exists(bat, ec) ? bat.string() : std::string();
}

// cl.exe e o ambiente dele, lido do vcvars64.bat uma vez. O ambiente do editor nao muda: o PATH do Visual Studio traz outras
// versoes das DLLs de shader. `exe` vazio = sem Visual Studio.
struct Compiler { std::string exe, env; };
inline const Compiler& compiler() {
  static const Compiler c = [] {
    std::error_code ec;
    Compiler r;
    std::string path;
    const std::string vcvars = findVcvars64Bat();
    if (!vcvars.empty()) {
      const auto tmp = std::filesystem::temp_directory_path(ec);
      const std::string tag = "tool_vcenv_" + std::to_string(GetCurrentProcessId());
      const auto bat = tmp / (tag + ".bat"), out = tmp / (tag + ".txt");
      { std::ofstream f(bat, std::ios::trunc); f << "@call \"" << vcvars << "\" >nul 2>&1\r\n@set\r\n"; }
      runHidden(nullptr, "cmd.exe /c \"" + bat.string() + "\"", out, 60000);
      std::istringstream lines(fileText(out));
      for (std::string l; std::getline(lines, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.find('=') == std::string::npos) continue;
        if (_strnicmp(l.c_str(), "PATH=", 5) == 0) path = l.substr(5);
        r.env += l; r.env += '\0';
      }
      if (!r.env.empty()) r.env += '\0';
      std::filesystem::remove(bat, ec);
      std::filesystem::remove(out, ec);
    }
    char found[MAX_PATH * 2] = "";
    const DWORD n = SearchPathA(path.empty() ? nullptr : path.c_str(), "cl.exe", nullptr, sizeof found, found, nullptr);
    if (n > 0 && n < sizeof found) r.exe = found;
    return r;
  }();
  return c;
}
#endif

// Uma compilacao por chave de cada vez: quem chega depois espera e encontra a DLL pronta.
class BuildSlot {
public:
  explicit BuildSlot(std::string key) : key_(std::move(key)) {
    std::unique_lock lk(mu());
    cv().wait(lk, [&] { return busy().insert(key_).second; });
  }
  ~BuildSlot() {
    { const std::lock_guard lk(mu()); busy().erase(key_); }
    cv().notify_all();
  }
  BuildSlot(const BuildSlot&) = delete;
  BuildSlot& operator=(const BuildSlot&) = delete;

private:
  static std::mutex& mu() { static std::mutex m; return m; }
  static std::condition_variable& cv() { static std::condition_variable c; return c; }
  static std::set<std::string>& busy() { static std::set<std::string> s; return s; }
  std::string key_;
};

inline bool compileCppToDll(const std::string& source, std::filesystem::path& dllOut, int& errLine, std::string& errMsg) {
  errLine = 0; errMsg.clear();
#if defined(_WIN32)
  std::error_code ec;
  if (!shippedScripts().empty()) {
    dllOut = shippedScripts() / shippedName(source);
    if (std::filesystem::exists(dllOut, ec)) return true;   // script mudado depois de exportar: cai no compilador, se houver
  }
  const std::filesystem::path cacheDir = std::filesystem::temp_directory_path(ec) / "ToolEngine_CppScripts";
  std::filesystem::create_directories(cacheDir, ec);
  const std::filesystem::path incDir = findEngineIncludeDir();
#if defined(TOOL_CXX23_ENABLED)
  constexpr const char* kCppStdFlag = "/std:c++23preview";
#else
  constexpr const char* kCppStdFlag = "/std:c++20";
#endif
  // /EHsc de proposito: o vigia para um script preso em qualquer instrucao. Com /EHa os destrutores rodariam sobre objetos pela metade
  // e corromperiam a memoria do editor (Editor.ScriptInterrupt); sem eles, o que o script tinha alocado vaza.
  constexpr const char* kOptFlags = "/O2 /EHsc ";
  std::string keyText = std::string(kOptFlags) + kCppStdFlag + "\n" + source;
  keyText += scriptHeadersText(incDir);   // mudou a camada: recompila
  const std::string key = hex64(scriptSourceHash(keyText)), stem = "script_" + key;
  dllOut = cacheDir / (stem + ".dll");
  const BuildSlot slot(key);
  if (detectMutableStaticInScript(source)) {
    tool::logWarn("TOOL-W019: Mutable static detected in script; use tool::state<T>(ctx) for per-instance state.");
  }
  if (std::filesystem::exists(dllOut, ec) && std::filesystem::file_size(dllOut, ec) > 0) return true;

  const Compiler& cl = compiler();
  if (cl.exe.empty()) { errMsg = "Visual Studio C++ build tools not found: this script cannot be compiled here"; return false; }
  const auto part = [&](const char* ext) { return cacheDir / (stem + ".tmp" + ext); };   // so vira a DLL do cache se der certo
  const std::filesystem::path srcFile = cacheDir / (stem + ".cpp");
  {
    std::ofstream out(srcFile, std::ios::binary | std::ios::trunc);
    if (!out) { errMsg = "cannot write temp C++ script source"; return false; }
    out << source;
  }
  const std::string incFlag = incDir.empty() ? std::string() : (" /I\"" + incDir.string() + "\"");
  const DWORD exitCode = runHidden(cl.exe.c_str(), std::string("cl /nologo /LD ") + kOptFlags + kCppStdFlag + incFlag + " \"" + srcFile.string() + "\" /Fe:\"" +
                                   part(".dll").string() + "\" /Fo:\"" + part(".obj").string() + "\"", part(".log"), 60000, cl.env);
  bool ok = exitCode == 0 && std::filesystem::exists(part(".dll"), ec);
  if (ok) {
    std::filesystem::rename(part(".dll"), dllOut, ec);
    if (ec) { ok = false; errMsg = "cannot store the compiled script: " + ec.message(); }
  } else {
    parseMsvcError(fileText(part(".log")), errLine, errMsg);
  }
  for (const char* ext : {".dll", ".obj", ".lib", ".exp", ".log"}) std::filesystem::remove(part(ext), ec);
  if (ok) std::filesystem::remove(srcFile, ec);
  return ok;
#elif defined(__ANDROID__)
  dllOut = shippedName(source);   // nome puro: o dlopen procura na pasta de bibliotecas do aplicativo
  return true;
#else
  (void)source; (void)dllOut;
  errMsg = "Native C++ DLL hot-reload is currently implemented for Windows (MSVC).";
  return false;
#endif
}

// Deixa no cache as DLLs destes textos, ate 4 ao mesmo tempo. Erros aparecem depois, quando cada script for aberto.
inline void compileMany(std::vector<std::string> sources) {
  std::sort(sources.begin(), sources.end());
  sources.erase(std::unique(sources.begin(), sources.end()), sources.end());
  if (sources.size() < 2) return;
  std::mutex mu;
  size_t next = 0;
  const auto work = [&] {
    for (;;) {
      size_t i;
      { const std::lock_guard lk(mu); if (next == sources.size()) return; i = next++; }
      std::filesystem::path dll; int line = 0; std::string err;
      compileCppToDll(sources[i], dll, line, err);
    }
  };
  const size_t cores = std::max(1u, std::thread::hardware_concurrency() / 2);
  std::vector<std::thread> pool;
  for (size_t i = 1; i < std::min<size_t>({4, cores, sources.size()}); ++i) pool.emplace_back(work);
  work();
  for (std::thread& t : pool) t.join();
}

// Exportar: poe em `dir` a DLL de cada texto. Script que nao compila impede a exportacao: o jogo sairia sem ele.
inline bool packScripts(const std::vector<std::string>& sources, const std::filesystem::path& dir, std::string& err) {
  if (sources.empty()) return true;
  compileMany(sources);
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  for (const std::string& s : sources) {
    std::filesystem::path dll; int line = 0; std::string msg;
    if (!compileCppToDll(s, dll, line, msg)) { err = "A script of the game does not compile: " + msg; return false; }
    std::filesystem::copy_file(dll, dir / shippedName(s), std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) { err = "Could not copy a compiled script: " + ec.message(); return false; }
  }
  return true;
}

} // namespace native_script_detail

}  // namespace editor
