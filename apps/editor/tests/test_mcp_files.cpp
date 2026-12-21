// Testes sem janela e sem Editor: motor puro de arquivos MCP (mcp_files.hpp).
// Cobre confinamento, extensoes, binarios, limite 256 KB, patch CRLF/LF, rename, lixeira e undo.
#include "mcp_files.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

namespace fs = std::filesystem;
namespace mf = mcp_files;

int gPassed = 0;
int gFailed = 0;

void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (ok) ++gPassed;
  else ++gFailed;
}

bool Contains(const std::string& s, const std::string& sub) {
  return s.find(sub) != std::string::npos;
}

struct TempDir {
  fs::path path;
  TempDir() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    path = fs::temp_directory_path() / ("toolengine_mcp_files_test_" + std::to_string(stamp));
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
  }
  ~TempDir() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
};

void WriteRawBytes(const fs::path& p, const std::string& data) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
}

std::string ReadRawBytes(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

}  // namespace

int main() {
  TempDir tmp;
  const fs::path& root = tmp.path;
  mf::FileUndoStack undo;

  {  // Confinamento: traversal '..', caminho absoluto, reservados e pastas protegidas
    Check(!mf::readFile(root, "../fora.txt").ok && mf::readFile(root, "../fora.txt").code == "denied",
          "traversal '..' recusado");
    Check(!mf::createFile(root, "Assets/../../fora.txt", "x").ok &&
              mf::createFile(root, "Assets/../../fora.txt", "x").code == "denied",
          "traversal '..' em subpasta recusado");
    Check(!mf::readFile(root, "C:/Windows/win.ini").ok &&
              mf::readFile(root, "C:/Windows/win.ini").code == "denied",
          "caminho absoluto Windows recusado");
    Check(!mf::readFile(root, "/etc/passwd").ok &&
              mf::readFile(root, "/etc/passwd").code == "denied",
          "caminho absoluto POSIX recusado");
    Check(!mf::createFile(root, "Assets/CON.txt", "x").ok &&
              mf::createFile(root, "Assets/CON.txt", "x").code == "denied",
          "nome reservado Windows CON.txt recusado");
    Check(!mf::createFile(root, "Assets/nul.cpp", "x").ok,
          "nome reservado Windows nul.cpp recusado");
    Check(!mf::createFile(root, ".git/config.txt", "x").ok,
          "pasta .git protegida recusada");
    Check(!mf::createFile(root, ".tool_trash/hack.txt", "x").ok,
          "pasta .tool_trash protegida recusada");
  }

  {  // Extensao proibida (.exe, .dll)
    const auto r1 = mf::createFile(root, "Assets/evil.exe", "MZ");
    Check(!r1.ok && r1.code == "denied", "extensao .exe recusada na criacao");
    WriteRawBytes(root / "Assets" / "bin.dll", "abc");
    const auto r2 = mf::readFile(root, "Assets/bin.dll");
    Check(!r2.ok && r2.code == "denied", "extensao .dll recusada na leitura");
  }

  {  // Bloqueio de binario (byte 0 nos primeiros 4 KB)
    std::string binData = "header\0payload";
    binData.assign("header\0payload", 14);
    WriteRawBytes(root / "Assets" / "raw.txt", binData);
    const auto rRead = mf::readFile(root, "Assets/raw.txt");
    Check(!rRead.ok && rRead.code == "binary", "arquivo com byte zero recusado na leitura");
    const auto rCreate = mf::createFile(root, "Assets/raw2.txt", binData);
    Check(!rCreate.ok && rCreate.code == "binary", "conteudo com byte zero recusado na criacao");
  }

  {  // Limite 256 KB
    const std::string big(mf::kMaxFileBytes + 1, 'a');
    const auto rBigCreate = mf::createFile(root, "Assets/big.txt", big);
    Check(!rBigCreate.ok && rBigCreate.code == "too_large", "createFile acima de 256 KB recusado");

    WriteRawBytes(root / "Assets" / "big_disk.txt", big);
    const auto rBigRead = mf::readFile(root, "Assets/big_disk.txt");
    Check(!rBigRead.ok && rBigRead.code == "too_large", "readFile acima de 256 KB recusado");
  }

  {  // createFile + undo de create
    const auto rCreate = mf::createFile(root, "Assets/Scripts/NewObj.tool.cpp", "int x = 1;\n", false, &undo);
    Check(rCreate.ok && rCreate.created && fs::exists(root / "Assets/Scripts/NewObj.tool.cpp"),
          "createFile cria arquivo novo");
    const auto rDup = mf::createFile(root, "Assets/Scripts/NewObj.tool.cpp", "int y = 2;\n", false, &undo);
    Check(!rDup.ok && rDup.code == "exists", "createFile sem overwrite recusa arquivo existente");

    const auto rUndo = undo.undo(root);
    Check(rUndo.ok && !fs::exists(root / "Assets/Scripts/NewObj.tool.cpp"),
          "undo de create remove arquivo criado");
  }

  {  // editFilePatch unico / ambiguo / sem match + preservacao de CRLF + undo de edit
    const std::string crlfInitial = "linha 1\r\nvalor = 10;\r\nvalor = 10;\r\nlinha 4\r\n";
    const auto rInit = mf::createFile(root, "Assets/Scripts/Crlf.tool.cpp", crlfInitial, false, &undo);
    Check(rInit.ok, "cria arquivo CRLF inicial");

    const auto rNoMatch = mf::editFilePatch(root, "Assets/Scripts/Crlf.tool.cpp",
                                            "nao_existe", "x", false, &undo);
    Check(!rNoMatch.ok && rNoMatch.code == "no_match", "editFilePatch sem match retorna no_match");
    Check(ReadRawBytes(root / "Assets/Scripts/Crlf.tool.cpp") == crlfInitial,
          "no_match nao altera arquivo em disco");

    const auto rAmb = mf::editFilePatch(root, "Assets/Scripts/Crlf.tool.cpp",
                                        "valor = 10;", "valor = 20;", false, &undo);
    Check(!rAmb.ok && rAmb.code == "ambiguous", "editFilePatch ambiguo retorna ambiguous");
    Check(ReadRawBytes(root / "Assets/Scripts/Crlf.tool.cpp") == crlfInitial,
          "ambiguous nao altera arquivo em disco");

    // Patch unico enviado com LF deve preservar CRLF do arquivo original
    const auto rPatch = mf::editFilePatch(root, "Assets/Scripts/Crlf.tool.cpp",
                                          "linha 1\nvalor = 10;", "linha 1\nvalor = 99;",
                                          false, &undo);
    Check(rPatch.ok && rPatch.replacements == 1, "editFilePatch unico aplica 1 substituicao");
    const std::string afterPatch = ReadRawBytes(root / "Assets/Scripts/Crlf.tool.cpp");
    Check(afterPatch == "linha 1\r\nvalor = 99;\r\nvalor = 10;\r\nlinha 4\r\n",
          "editFilePatch preserva CRLF mesmo com patch em LF");

    // readFile com intervalo de linhas
    const auto rSlice = mf::readFile(root, "Assets/Scripts/Crlf.tool.cpp", 2, 3);
    Check(rSlice.ok && rSlice.totalLines == 4 && rSlice.content == "valor = 99;\r\nvalor = 10;\r\n",
          "readFile com startLine/endLine retorna fatia exata");

    // undo de edit restaura conteudo anterior exato
    const auto rUndoEdit = undo.undo(root);
    Check(rUndoEdit.ok && ReadRawBytes(root / "Assets/Scripts/Crlf.tool.cpp") == crlfInitial,
          "undo de edit restaura conteudo CRLF anterior");
  }

  {  // renameFile para destino existente e rename valido + undo
    mf::createFile(root, "Assets/Scripts/A.tool.cpp", "// A\n", false, &undo);
    mf::createFile(root, "Assets/Scripts/B.tool.cpp", "// B\n", false, &undo);

    const auto rConflict = mf::renameFile(root, "Assets/Scripts/A.tool.cpp", "Assets/Scripts/B.tool.cpp", &undo);
    Check(!rConflict.ok && rConflict.code == "exists", "renameFile para destino existente retorna exists");

    const auto rRen = mf::renameFile(root, "Assets/Scripts/A.tool.cpp", "Assets/Scripts/A2.tool.cpp", &undo);
    Check(rRen.ok && !fs::exists(root / "Assets/Scripts/A.tool.cpp") &&
              fs::exists(root / "Assets/Scripts/A2.tool.cpp"),
          "renameFile move arquivo para novo nome");

    const auto rUndoRen = undo.undo(root);
    Check(rUndoRen.ok && fs::exists(root / "Assets/Scripts/A.tool.cpp") &&
              !fs::exists(root / "Assets/Scripts/A2.tool.cpp"),
          "undo de rename restaura nome original");
  }

  {  // trashFile + undo + listFiles ignorando .tool_trash
    const auto rTrash = mf::trashFile(root, "Assets/Scripts/B.tool.cpp", &undo);
    Check(rTrash.ok && !fs::exists(root / "Assets/Scripts/B.tool.cpp") &&
              Contains(rTrash.trashPath, ".tool_trash/") &&
              fs::exists(root / rTrash.trashPath),
          "trashFile move para .tool_trash sem apagar");

    const auto rList = mf::listFiles(root, "", ".cpp", true, 100);
    Check(rList.ok, "listFiles funciona");
    bool sawTrash = false;
    for (const auto& e : rList.entries) {
      if (Contains(e.rel, ".tool_trash")) sawTrash = true;
    }
    Check(!sawTrash, "listFiles ignora .tool_trash");

    const auto rUndoTrash = undo.undo(root);
    Check(rUndoTrash.ok && fs::exists(root / "Assets/Scripts/B.tool.cpp") &&
              !fs::exists(root / rTrash.trashPath),
          "undo de trashFile tira arquivo da lixeira e restaura");
  }

  {  // Serializacao JSON do resultado
    const auto okRes = mf::readFile(root, "Assets/Scripts/A.tool.cpp");
    const std::string okJson = mf::resultToJson(okRes);
    Check(Contains(okJson, "\"ok\":true") && Contains(okJson, "\"data\":"),
          "resultToJson serializa sucesso");

    const auto errRes = mf::readFile(root, "Assets/Scripts/NaoExiste.tool.cpp");
    const std::string errJson = mf::resultToJson(errRes);
    Check(Contains(errJson, "\"ok\":false") && Contains(errJson, "\"code\":\"not_found\""),
          "resultToJson serializa erro");
  }

  std::printf("%d passed, %d failed\n", gPassed, gFailed);
  return gFailed == 0 ? 0 : 1;
}
