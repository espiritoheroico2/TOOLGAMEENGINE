// ToolEngine Editor - ferramentas de arquivo do MCP (metodos de ConsoleHost): listar, ler, criar, editar, renomear e mover
// para a lixeira, mais a conferencia em segundo plano dos scripts alterados.
#include "console_asset_cmds.hpp"
#include "console_commands.hpp"

namespace editor {

// Arquivo mudou pelo MCP: atualiza a lista de assets e a janela Coding. Devolve o campo codingStatus da resposta.
std::string ConsoleHost::fileChanged(const std::string& rel, std::string_view kind) {
  asset_cmds::forgetFile(ed_, rel);
  return "\"codingStatus\":" + console_detail::q(ed_.onMcpFileChanged ? ed_.onMcpFileChanged(ed_.project.root / rel, kind) : std::string("not_open"));
}

// Script gravado pelo MCP. A resposta com os problemas so sai quando o compilador terminar (finishScriptCheck).
void ConsoleHost::scriptChanged(const std::string& rel, bool check) {
  if (!console_detail::isScriptCheckTarget(rel)) return;
  mcp_files::FileResult rd = mcp_files::readFile(ed_.project.root, rel);
  if (rd.ok) scriptEdit_ = ScriptEdit{rel, std::move(rd.content), check};
}

// Fim de uma ferramenta: audita e responde, ou deixa a resposta para depois da conferencia do script.
void ConsoleHost::finishTool(std::uint64_t origin, std::int64_t reqId, const Result& res, const std::string& summary) {
  audit_.write(originName(origin), summary, res.code);
  const auto edit = std::exchange(scriptEdit_, std::nullopt);
  const bool wait = res.ok && edit && edit->check;
  if (res.ok && edit && (wait || ed_.playing)) {
    ScriptCheckJob job;
    job.origin = origin; job.reqId = reqId; job.respond = wait;
    job.path = edit->path; job.summary = summary; job.dataJson = res.dataJson;
    scriptJobs_.start(std::move(job), edit->source);
  }
  if (!wait) {
    echoMcp(summary, res.ok, res.text);
    server_.respond(origin, console_cmd::responseJson(res, reqId));
  }
  ed_.requestFrame();
}

bool ConsoleHost::sceneUsesScript(const std::string& rel) {
  bool used = false;
  ed_.scene.world().eachRead<ScriptComp>([&](tool::Entity, const ScriptComp& sc) { used = used || (sc.enabled && rel == sc.path); });
  return used;
}

// Script conferido: sem erro, vale na hora no Play (a DLL ja esta pronta); com erro, o antigo continua rodando.
void ConsoleHost::finishScriptCheck(const ScriptCheckJob& job) {
  const auto bad = std::find_if(job.issues.begin(), job.issues.end(), [](const ScriptIssue& is) { return is.sev == tool::Severity::Error; });
  const bool failed = bad != job.issues.end();
  const bool reload = !failed && job.execKey.empty() && ed_.playing && !scriptJobs_.pending(job.path) && sceneUsesScript(job.path);
  if (reload) { ed_.startScripts(); tool::logInfo("[MCP] " + job.path + ": script reloaded during Play"); }
  if (failed) tool::logError("[MCP] " + job.path + "(" + std::to_string(bad->line) + "): " + bad->msg);
  if (!job.execKey.empty()) {
    exec_.resolveKey(job.execKey, console_cmd::okText(job.summary + (failed ? ": com erro" : ": ok"),
        "{\"path\":" + console_detail::q(job.path) + ",\"compiled\":" + console_cmd::jb(!failed) + ",\"issues\":" + console_detail::issuesToJson(job.issues) + "}"));
  } else if (job.respond) {
    const Result res = console_cmd::okText(job.summary, console_detail::injectJsonFields(job.dataJson,
        "\"issues\":" + console_detail::issuesToJson(job.issues) + ",\"reloaded\":" + console_cmd::jb(reload)));
    echoMcp(job.summary, true);
    deliveredTexts_.push_back(res.dataJson);   // para os testes, como em deliver()
    server_.respond(job.origin, console_cmd::responseJson(res, job.reqId));
  }
  ed_.requestFrame();
}

console_cmd::Result ConsoleHost::executeTool(const std::string& tool, const std::string& argsJson, Perm maxPerm, std::string& outSummary) {
  using namespace console_cmd;
  using namespace console_detail;
  outSummary = buildToolSummary(tool, argsJson);
  if (ed_.project.root.empty()) return fail("no_project", "nenhum projeto aberto");

  Perm needPerm = Perm::Read;
  bool overwrite = false;
  if (tool == "project_list_files" || tool == "project_read_file") {
    needPerm = Perm::Read;
  } else if (tool == "project_create_file") {
    overwrite = jsonBool(argsJson, "overwrite", false);
    needPerm = overwrite ? Perm::Danger : Perm::Edit;
  } else if (tool == "project_edit_file" || tool == "project_rename_file") {
    needPerm = Perm::Edit;
  } else if (tool == "project_trash_file") {
    needPerm = Perm::Danger;
  } else {
    return fail("unknown", "ferramenta desconhecida: " + tool);
  }

  if (static_cast<std::uint8_t>(needPerm) > static_cast<std::uint8_t>(maxPerm)) {
    return fail("denied", ed_.mcpReadOnly ? "editor em modo somente leitura (MCP)" : ("permissao negada: " + tool));
  }

  mcp_files::FileResult fr;
  std::string extraJson;
  if (tool == "project_list_files") {
    const std::string dir = jsonStr(argsJson, "dir").value_or("");
    const std::string ext = jsonStr(argsJson, "ext").value_or("");
    const bool rec = jsonBool(argsJson, "recursive", true);
    const std::size_t maxN = jsonSizeT(argsJson, "max").value_or(200);
    fr = mcp_files::listFiles(ed_.project.root, dir, ext, rec, maxN);
  } else if (tool == "project_read_file") {
    const auto p = jsonStr(argsJson, "path");
    if (!p || p->empty()) return fail("missing_arg", "falta argumento: path");
    fr = mcp_files::readFile(ed_.project.root, *p, jsonSizeT(argsJson, "startLine"), jsonSizeT(argsJson, "endLine"));
    outSummary = buildToolSummary(tool, argsJson, fr.bytes);
  } else if (tool == "project_create_file") {
    const auto p = jsonStr(argsJson, "path");
    const auto content = jsonStr(argsJson, "content");
    if (!p || p->empty()) return fail("missing_arg", "falta argumento: path");
    if (!content) return fail("missing_arg", "falta argumento: content");
    const bool check = jsonBool(argsJson, "check", true);
    fr = mcp_files::createFile(ed_.project.root, *p, *content, overwrite, &fileUndo_);
    outSummary = buildToolSummary(tool, argsJson, fr.bytes);
    if (fr.ok) {
      extraJson = fileChanged(fr.path, "create");
      scriptChanged(fr.path, check);
    }
  } else if (tool == "project_edit_file") {
    const auto p = jsonStr(argsJson, "path");
    const auto oldText = jsonStr(argsJson, "oldText");
    const auto newText = jsonStr(argsJson, "newText");
    if (!p || p->empty()) return fail("missing_arg", "falta argumento: path");
    if (!oldText) return fail("missing_arg", "falta argumento: oldText");
    if (!newText) return fail("missing_arg", "falta argumento: newText");
    const bool replaceAll = jsonBool(argsJson, "replaceAll", false);
    const bool check = jsonBool(argsJson, "check", true);
    fr = mcp_files::editFilePatch(ed_.project.root, *p, *oldText, *newText, replaceAll, &fileUndo_);
    outSummary = buildToolSummary(tool, argsJson, fr.bytes);
    if (fr.ok) {
      extraJson = fileChanged(fr.path, "edit");
      scriptChanged(fr.path, check);
    }
  } else if (tool == "project_rename_file") {
    const auto from = jsonStr(argsJson, "from");
    const auto to = jsonStr(argsJson, "to");
    if (!from || from->empty()) return fail("missing_arg", "falta argumento: from");
    if (!to || to->empty()) return fail("missing_arg", "falta argumento: to");
    fr = mcp_files::renameFile(ed_.project.root, *from, *to, &fileUndo_);
    if (fr.ok) {
      extraJson = fileChanged(fr.to, "rename");
    }
  } else if (tool == "project_trash_file") {
    const auto p = jsonStr(argsJson, "path");
    if (!p || p->empty()) return fail("missing_arg", "falta argumento: path");
    fr = mcp_files::trashFile(ed_.project.root, *p, &fileUndo_);
    if (fr.ok) {
      extraJson = fileChanged(fr.path, "trash");
    }
  }

  if (!fr.ok) return fail(fr.code, fr.message);
  return okText(outSummary, injectJsonFields(fr.dataJson, extraJson));
}

}  // namespace editor
