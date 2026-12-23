// ToolEngine - ponto de entrada unico para importar modelos: detecta o formato pelo CONTEUDO (magic bytes),
// nao so pela extensao, e delega para o parser certo.
//   importModelFile("caixa.glb") -> ImportResult
#pragma once
#include "tool/assets/fbx.hpp"
#include "tool/assets/gltf.hpp"
#include "tool/assets/obj.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>

namespace tool::assets {

// Extensoes que o editor aceita (usado no arrastar-e-soltar).
// Verdade se a extensao (.glb, .gltf, .fbx, sem diferenciar maiusculas) e de um formato aceito.
inline bool isModelExtension(const std::string& path) {
  std::string e = std::filesystem::path(path).extension().string();
  std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return e == ".glb" || e == ".gltf" || e == ".fbx" || e == ".obj";
}

// Importa um modelo ja carregado em memoria, escolhendo o parser pelo conteudo (magic bytes).
// baseDir = pasta usada para resolver arquivos .bin externos do glTF.
inline ImportResult importModelMemory(const std::vector<u8>& bytes, const std::string& baseDir, const ImportOptions& opt = {}) {
  if (bytes.size() >= 4 && std::memcmp(bytes.data(), "glTF", 4) == 0) return importGltf(bytes, baseDir, opt);
  if (bytes.size() >= 20 && std::memcmp(bytes.data(), "Kaydara FBX Binary  ", 20) == 0) return importFbx(bytes, opt);
  if (bytes.size() >= 5 && std::memcmp(bytes.data(), "; FBX", 5) == 0) return importFbx(bytes, opt); // devolve a mensagem de "ASCII nao suportado"
  for (u8 c : bytes) { // .gltf e JSON: o primeiro caractere nao-branco deve ser '{'
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
    if (c == '{') return importGltf(bytes, baseDir, opt);
    break;
  }
  if (looksLikeObj(bytes)) return importObj(bytes, baseDir, opt);
  return failure("formato de modelo nao reconhecido (suportados: .glb, .gltf, .fbx binario, .obj)");
}

// Le o arquivo do disco (respeitando ImportLimits::maxFileBytes) e importa. Erros voltam em ImportResult::error.
inline ImportResult importModelFile(const std::string& path, const ImportOptions& opt = {}) {
  std::vector<u8> bytes;
  std::string err;
  const auto t0 = std::chrono::steady_clock::now();
  bool tooBig = false;
  if (!readFileBytes(path, opt.limits.maxFileBytes, bytes, err, &tooBig)) return failure(err, tooBig ? code::kImportLimit : code::kImportFail);
  const auto t1 = std::chrono::steady_clock::now();
  ImportResult r = importModelMemory(bytes, std::filesystem::path(path).parent_path().string(), opt);
  const auto t2 = std::chrono::steady_clock::now();
  if (r.ok) logInfo("modelo importado: " + path + " [" + r.model.format + "] " + std::to_string(r.model.parts.size()) + " parte(s), " + std::to_string(r.model.triangleCount()) + " triangulos (leitura " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(t1 - t0).count())) + " ms, import " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(t2 - t1).count())) + " ms)");
  return r;
}

} // namespace tool::assets
