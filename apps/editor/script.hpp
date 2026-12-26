// ToolEngine Editor - scripts dos objetos (arquivos .tool.js em Project/Assets/Scripts).
//
// Todo objeto criado no editor ja nasce com um script ToolObject contendo start(), update(dt), OnDelete() e
// DeleteAndReuse(). O arquivo e texto puro dentro do projeto (entra no controle de versao, pode ser editado em
// qualquer editor de codigo ou na caixa de texto do Inspector).
//
// ESTADO ATUAL (v0.4): o editor cria, guarda, edita e salva os scripts; a EXECUCAO deles (maquina virtual embutida,
// planejada com QuickJS) ainda nao existe - ver docs/NEXT_STEPS.md. Ate la, as funcoes nativas equivalentes
// (tool::ToolObject::DeleteAndReuse etc.) continuam disponiveis em C++.
//
// SEGURANCA: o caminho vem do arquivo de cena (nao confiavel). Todo acesso passa por scriptPathOk():
//   - relativo, sem "..", dentro de "Assets/", terminando em ".js";  - tamanho maximo de 256 KB ao ler.
#pragma once
#include "project.hpp"

#include <cctype>
#include <string>

namespace editor {

inline constexpr size_t kMaxScriptBytes = 256u << 10;

// Script do Entity Manager (agora 100% C++ nativo): caminho legado mantido apenas para compatibilidade.
inline constexpr const char* kEntityManagerScriptRel = "Scripts/EntityManagerScript.tool.cpp";

// true se `rel` e um caminho de script aceitavel (relativo, sem "..", dentro de "Assets/", terminando em ".cpp" ou ".js" legado).
inline bool scriptPathOk(const Project& proj, const std::string& rel) {
  if (rel == kEntityManagerScriptRel || rel == "Scripts/EntityManagerScript.js") return !proj.resolve(rel).empty();
  if (rel.size() < 11 || rel.size() >= 160 || rel.rfind("Assets/", 0) != 0) return false;
  const bool isCpp = rel.size() >= 4 && rel.compare(rel.size() - 4, 4, ".cpp") == 0;
  const bool isJs = rel.size() >= 3 && rel.compare(rel.size() - 3, 3, ".js") == 0;
  if (!isCpp && !isJs) return false;
  return !proj.resolve(rel).empty();
}

// "Cube (2)" -> "Cube2": nome de classe valido (letras/numeros, comeca com letra).
inline std::string scriptClassName(const std::string& objectName) {
  std::string n; bool up = true;
  for (unsigned char c : objectName) {
    if (std::isalnum(c)) { n += static_cast<char>(up ? std::toupper(c) : c); up = false; }
    else up = true;
  }
  if (n.empty() || std::isdigit(static_cast<unsigned char>(n[0]))) n = "Object" + n;
  return n.substr(0, 40);
}

// Texto inicial de um script 100% C++ nativo (compilado em DLL com hot-reload ao salvar com Ctrl+S).
inline std::string scriptTemplate(const std::string& objectName) {
  std::string n; for (char c : objectName) if (c != '"' && c != '\\' && c != '\n' && c != '\r') n += c;
  return "// Native C++ script for \"" + n + "\" (ToolEngine Hot-Reload DLL).\n"
         "//   ToolScript_Start(ctx)        called once when Play starts\n"
         "//   ToolScript_Update(ctx, dt)   called every frame (dt = seconds)\n"
         "//   ToolScript_OnEvent(ctx, ev)  called when an event is sent to this object\n"
         "// Example: ctx->rot[1] += 45.0f * dt;  // spins 45 deg/sec\n"
         "//   tool::Object self(ctx), player(ctx, \"Player\");   // this object and another one, by name\n"
         "//   player.ragdoll.trigger();   player.ragdoll.enable = false;\n"
         "//   self.sprite.play(\"run\");   self.sprite.flip = true;   // animations of the .toolsprite file\n"
         "//   self.body.velocity(0, 5, 0);   self.send(\"open\");   self.destroy(2);\n"
         "#include \"tool/core/script.hpp\"\n"
         "\n"
         "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {\n"
         "  (void)ctx;\n"
         "}\n"
         "\n"
         "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {\n"
         "  (void)ctx; (void)dt;\n"
         "}\n"
         "\n"
         "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {\n"
         "  (void)ctx; (void)name;\n"
         "}\n";
}

// Texto inicial do EntityManagerScript.tool.cpp (C++ nativo).
inline std::string entityManagerTemplate() {
  return "// EntityManagerScript (C++ nativo) - o gerenciamento de GPU, LOD, culling e streaming roda em C++ no motor.\n"
         "#include \"tool/core/native_script_api.hpp\"\n"
         "\n"
         "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) { (void)ctx; }\n"
         "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) { (void)ctx; (void)dt; }\n"
         "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) { (void)ctx; (void)name; }\n";
}

// Cria <projeto>/Scripts/EntityManagerScript.tool.cpp a partir do modelo, so se ainda nao existir. true se o arquivo existe depois.
inline bool ensureEntityManagerScript(const Project& proj) {
  const fs::path p = proj.resolve(kEntityManagerScriptRel);
  if (p.empty()) return false;
  std::error_code ec;
  if (fs::exists(p, ec)) return true;
  fs::create_directories(p.parent_path(), ec);
  return writeTextFile(p, entityManagerTemplate());
}

// Cria Assets/Scripts/<nome>.tool.js (acrescenta " (2)", " (3)"... se ja existir). Retorna o caminho relativo ou "".
inline std::string createScriptFile(const Project& proj, const std::string& objectName) {
  std::string base;
  for (char c : objectName) base += (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') ? c : '_';
  if (base.empty()) base = "Object";
  if (base.size() > 48) base.resize(48);
  std::error_code ec;
  for (int i = 1; i < 1000; ++i) {
    const std::string rel = "Assets/Scripts/" + base + (i == 1 ? "" : " (" + std::to_string(i) + ")") + ".tool.cpp";
    if (!scriptPathOk(proj, rel)) return {};
    const fs::path p = proj.resolve(rel);
    if (fs::exists(p, ec)) continue;
    return writeTextFile(p, scriptTemplate(objectName)) ? rel : std::string();
  }
  return {};
}

inline bool readScript(const Project& proj, const std::string& rel, std::string& out) {
  return scriptPathOk(proj, rel) && readTextFile(proj.resolve(rel), out, kMaxScriptBytes);
}
inline bool writeScript(const Project& proj, const std::string& rel, const std::string& text) {
  return scriptPathOk(proj, rel) && text.size() <= kMaxScriptBytes && writeTextFile(proj.resolve(rel), text);
}

} // namespace editor
