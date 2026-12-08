// ToolEngine Editor - compressao de texturas NTBC no editor (Settings > Optimization And Tools > NTBC texture compression).
//
// O QUE FAZ: transforma uma imagem do projeto (PNG, JPG, BMP, TGA) num arquivo .ntbc "irmao" (nome da imagem + ".ntbc",
// ex.: "madeira.png.ntbc" ao lado de "madeira.png"). Na carga (editor::loadTextureFile, image_io.cpp) o irmao e preferido
// quando existe e e mais novo que a imagem; qualquer falha cai na imagem original. As cenas continuam apontando para a
// imagem: nenhuma referencia muda.
//
// FORMATOS:
//   - BC1 (padrao): fluxo .ntbc v3 (mip 0 NTBC + mips 1..N BC1 pre-comprimidos; le tambem v1). A GPU recebe blocos BC1:
//     8x menos VRAM. A CPU tambem guarda o RGBA decodificado (software renderer e miniaturas leem Texture::rgba).
//   - BC4 (mapas de 1 canal): fluxo v4 (blocos BC4 com mipmaps; le tambem v2). CRITERIO: o mapa e de 1 canal
//     quando TODOS os pixels tem R == G == B (cinza exato; roughness, AO, height, mascara). O nome do arquivo nao conta.
//     LIMITE ATUAL: o pipeline de materiais amostra a textura como albedo RGB e o RHI nao tem swizzle; um BC4 na GPU
//     entregaria (r, 0, 0). Por isso o BC4 e decodificado no carregamento para RGBA cinza (R = G = B) e sobe como RGBA8:
//     a economia e so em DISCO, nao em VRAM. O RHI ja tem Format::BC4_UNORM (diligent_device.cpp), pronto para quando
//     o shader tiver um caminho de 1 canal.
//   - Imagem com alfa nao opaco: BC1 nao guarda alfa; e PULADA (contada como "skipped"), nunca comprimida.
//
// TRABALHO EM SEGUNDO PLANO: BatchJob roda a compressao num std::thread com progresso atomico; a janela so le os contadores
// e chama poll() na thread principal para pegar o resultado. Nada aqui toca o Editor.
#pragma once
#include "image_io.hpp"
#include "tool/core/json.hpp"
#include "tool/render/ntbc.hpp"
#include "tool/render/texture.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace editor::ntbc_import {

namespace fs = std::filesystem;

// ---- Configuracao (project.json, bloco "ntbc") -----------------------------------------------------------------------
inline constexpr int kStepsMin = 20, kStepsMax = 200, kStepsDefault = 60;

struct Settings {
  bool compressOnImport = false;                 // ao importar uma imagem para Assets, gera tambem o .ntbc
  int trainSteps = kStepsDefault;                // qualidade: passos de treino da MLP (= EncodeOptions::trainSteps)
  bool bc4SingleChannel = true;                  // mapas de 1 canal usam BC4 em vez de BC1

  static int clampSteps(int v) { return std::clamp(v, kStepsMin, kStepsMax); }
  tool::Json toJson() const {
    tool::Json j = tool::Json::object();
    j.set("compressOnImport", compressOnImport);
    j.set("trainSteps", trainSteps);
    j.set("bc4SingleChannel", bc4SingleChannel);
    return j;
  }
  // Chaves ausentes (projeto antigo) ficam com o padrao; valores editados a mao sao presos na faixa.
  static Settings fromJson(const tool::Json& j) {
    Settings s;
    s.compressOnImport = j["compressOnImport"].asBool(s.compressOnImport);
    s.trainSteps = clampSteps(static_cast<int>(j["trainSteps"].asNumber(static_cast<double>(kStepsDefault))));
    s.bc4SingleChannel = j["bc4SingleChannel"].asBool(s.bc4SingleChannel);
    return s;
  }
};

enum class Kind { Bc1, Bc4 };
enum class Status { Compressed, SkippedAlpha, Error };

// ---- Regras puras ----------------------------------------------------------------------------------------------------
// true quando todo pixel tem R == G == B (mapa de 1 canal).
[[nodiscard]] inline bool isGrayscale(const tool::u8* rgba, tool::u32 w, tool::u32 h) {
  const std::size_t n = static_cast<std::size_t>(w) * h;
  for (std::size_t i = 0; i < n; ++i) {
    const tool::u8* p = rgba + i * 4u;
    if (p[0] != p[1] || p[1] != p[2]) return false;
  }
  return n > 0;
}
// true quando algum pixel tem alfa diferente de 255 (BC1 nao guarda alfa).
[[nodiscard]] inline bool hasRelevantAlpha(const tool::u8* rgba, tool::u32 w, tool::u32 h) {
  const std::size_t n = static_cast<std::size_t>(w) * h;
  for (std::size_t i = 0; i < n; ++i) if (rgba[i * 4u + 3u] != 255u) return true;
  return false;
}
[[nodiscard]] inline Kind chooseKind(const tool::u8* rgba, tool::u32 w, tool::u32 h, const Settings& s) {
  return (s.bc4SingleChannel && isGrayscale(rgba, w, h)) ? Kind::Bc4 : Kind::Bc1;
}

[[nodiscard]] inline bool isCompressibleImage(const fs::path& p) {
  std::string e = p.extension().string();
  std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".bmp" || e == ".tga";
}

// ---- Irmao .ntbc -----------------------------------------------------------------------------------------------------
[[nodiscard]] inline std::string siblingPath(const std::string& imagePath) { return imagePath + ".ntbc"; }

// O irmao existe e foi gravado depois (ou no mesmo instante) da ultima alteracao da imagem?
[[nodiscard]] inline bool siblingIsNewer(const std::string& imagePath) {
  std::error_code ec;
  const std::string sib = siblingPath(imagePath);
  if (!fs::is_regular_file(sib, ec)) return false;
  const auto tSib = fs::last_write_time(sib, ec);
  if (ec) return false;
  const auto tImg = fs::last_write_time(imagePath, ec);
  if (ec) return false;
  return tSib >= tImg;
}

// ---- Compressao e decodificacao --------------------------------------------------------------------------------------
struct Result {
  Status status = Status::Error;
  Kind kind = Kind::Bc1;
  std::size_t vramBefore = 0, vramAfter = 0;     // estimativa na GPU (RGBA8 contra o formato gerado)
  std::uint64_t srcBytes = 0, ntbcBytes = 0;     // tamanhos em disco (so compressImageFile)
  std::string err;
};

// Comprime pixels RGBA8 num fluxo .ntbc. Imagem com alfa nao opaco devolve SkippedAlpha e `out` vazio.
inline Status compressRgba(const tool::u8* rgba, tool::u32 w, tool::u32 h, const Settings& s, std::vector<tool::u8>& out, Result& r) {
  out.clear();
  r = Result{};
  if (!rgba || w == 0 || h == 0) { r.err = "empty image"; return r.status = Status::Error; }
  if (hasRelevantAlpha(rgba, w, h)) return r.status = Status::SkippedAlpha;
  r.kind = chooseKind(rgba, w, h, s);
  if (r.kind == Kind::Bc4) {
    std::vector<tool::u8> gray(static_cast<std::size_t>(w) * h);
    for (std::size_t i = 0; i < gray.size(); ++i) gray[i] = rgba[i * 4u];
    if (!tool::render::ntbc::encodeBc4MipsStream(gray.data(), w, h, out)) { r.err = "BC4 encode failed"; return r.status = Status::Error; }
    std::size_t rawChain = 0;
    for (tool::u32 mw = w, mh = h;; mw = std::max(1u, mw >> 1), mh = std::max(1u, mh >> 1)) {
      rawChain += static_cast<std::size_t>(mw) * mh * 4u;
      if (mw == 1 && mh == 1) break;
    }
    r.vramBefore = rawChain;
    r.vramAfter = r.vramBefore;   // a GPU recebe RGBA8 (ver o cabecalho): sem economia de VRAM
  } else {
    tool::render::ntbc::EncodeOptions opt;
    opt.trainSteps = Settings::clampSteps(s.trainSteps);
    tool::render::ntbc::Stats st;
    if (!tool::render::ntbc::encodeWithMips(rgba, w, h, out, &st, opt)) { r.err = "BC1 encode failed (size 1..8192)"; return r.status = Status::Error; }
    r.vramBefore = st.rawRgbaBytes;
    r.vramAfter = st.bc1Bytes;
  }
  return r.status = Status::Compressed;
}

// Fluxo .ntbc (v1..v4) -> Texture com rgba preenchido (CPU). BC1 preenche bc1 (e bc1Mips quando v3 ou 1x1).
// Nao define Texture::id (quem carrega define).
inline bool decodeToTexture(const std::vector<tool::u8>& bytes, tool::Texture& out) {
  namespace nt = tool::render::ntbc;
  tool::Texture t;
  const tool::u32 ver = nt::streamVersion(bytes);
  if (ver == nt::kVersion || ver == nt::kVersionBc1Mips) {
    if (!nt::decodeToBc1Mips(bytes, t.bc1Mips, t.w, t.h) || t.bc1Mips.empty()) return false;
    t.bc1 = t.bc1Mips[0];
    if (!nt::decodeBc1ToRgba(t.bc1, t.w, t.h, t.rgba)) return false;
    if (ver == nt::kVersion && (t.w > 1 || t.h > 1)) t.bc1Mips.clear(); // v1: GpuRenderer gera mips 1..N
  } else if (ver == nt::kVersionBc4 || ver == nt::kVersionBc4Mips) {
    std::vector<std::vector<tool::u8>> bc4Mips;
    std::vector<tool::u8> gray;
    if (!nt::decodeBc4MipsStream(bytes, bc4Mips, t.w, t.h) || bc4Mips.empty()) return false;
    if (!nt::decodeBc4ToGray(bc4Mips[0], t.w, t.h, gray)) return false;
    t.rgba.resize(static_cast<std::size_t>(t.w) * t.h * 4u);
    for (std::size_t i = 0; i < gray.size(); ++i) {
      t.rgba[i * 4u] = t.rgba[i * 4u + 1u] = t.rgba[i * 4u + 2u] = gray[i];
      t.rgba[i * 4u + 3u] = 255u;
    }
  } else {
    return false;
  }
  const tool::u64 keepId = out.id;
  out = std::move(t);
  out.id = keepId;
  return out.valid();
}

// Le a imagem, comprime e grava <imagem>.ntbc ao lado dela.
inline Result compressImageFile(const fs::path& image, const Settings& s) {
  Result r;
  std::error_code ec;
  r.srcBytes = fs::is_regular_file(image, ec) ? static_cast<std::uint64_t>(fs::file_size(image, ec)) : 0u;
  if (!isCompressibleImage(image)) { r.err = "not an image file"; return r; }
  tool::Texture tex;
  if (!loadImageFile(image.string(), tex, &r.err)) return r;
  if (tex.rgba.empty()) {
    if (!tex.valid()) { r.err = "empty image"; return r; }
    tex.rgba.resize(static_cast<std::size_t>(tex.w) * tex.h * 4u);
    const float invW = 1.f / static_cast<float>(tex.w), invH = 1.f / static_cast<float>(tex.h);
    for (tool::u32 y = 0; y < tex.h; ++y) {
      const float v = (static_cast<float>(y) + 0.5f) * invH;
      for (tool::u32 x = 0; x < tex.w; ++x)
        tex.texel((static_cast<float>(x) + 0.5f) * invW, v, &tex.rgba[(static_cast<std::size_t>(y) * tex.w + x) * 4u]);
    }
  }
  std::vector<tool::u8> bytes;
  const std::uint64_t src = r.srcBytes;
  compressRgba(tex.rgba.data(), tex.w, tex.h, s, bytes, r);
  r.srcBytes = src;
  if (r.status != Status::Compressed) return r;
  std::ofstream f(siblingPath(image.string()), std::ios::binary | std::ios::trunc);
  if (!f) { r.err = "could not write the .ntbc file"; r.status = Status::Error; return r; }
  f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  f.close();
  if (!f) { r.err = "write failed"; r.status = Status::Error; return r; }
  r.ntbcBytes = bytes.size();
  return r;
}

// ---- Trabalho em segundo plano ---------------------------------------------------------------------------------------
struct BatchSummary {
  int total = 0, compressed = 0, skippedAlpha = 0, errors = 0;
  std::uint64_t bytesBefore = 0, bytesAfter = 0;   // disco: imagens originais comprimidas e seus .ntbc
  std::uint64_t vramSaved = 0;                     // estimativa de VRAM economizada (so BC1)
  std::string firstError;
};

// Um lote por vez. `running()` vale de start() ate o poll() que entrega o resultado (mesmo se o thread ja acabou).
class BatchJob {
 public:
  BatchJob() = default;
  BatchJob(const BatchJob&) = delete;
  BatchJob& operator=(const BatchJob&) = delete;
  ~BatchJob() { if (th_.joinable()) th_.join(); }

  bool start(std::vector<fs::path> files, Settings s) {
    if (busy_.load()) return false;
    if (th_.joinable()) th_.join();
    done_ = 0;
    total_ = static_cast<int>(files.size());
    finished_ = false;
    busy_ = true;
    th_ = std::thread([this, files = std::move(files), s] {
      BatchSummary sum;
      sum.total = static_cast<int>(files.size());
      for (const fs::path& f : files) {
        const Result r = compressImageFile(f, s);
        if (r.status == Status::Compressed) {
          ++sum.compressed;
          sum.bytesBefore += r.srcBytes;
          sum.bytesAfter += r.ntbcBytes;
          sum.vramSaved += r.vramBefore - r.vramAfter;
        } else if (r.status == Status::SkippedAlpha) {
          ++sum.skippedAlpha;
        } else {
          ++sum.errors;
          if (sum.firstError.empty()) sum.firstError = f.filename().string() + ": " + r.err;
        }
        ++done_;
      }
      summary_ = std::move(sum);
      finished_.store(true, std::memory_order_release);
    });
    return true;
  }
  [[nodiscard]] bool running() const { return busy_.load(); }
  [[nodiscard]] int done() const { return done_.load(); }
  [[nodiscard]] int total() const { return total_.load(); }
  // Thread principal: devolve true UMA vez quando o lote terminou, com o resultado em `out`.
  bool poll(BatchSummary& out) {
    if (!busy_.load() || !finished_.load(std::memory_order_acquire)) return false;
    if (th_.joinable()) th_.join();
    out = std::move(summary_);
    finished_ = false;
    busy_ = false;
    return true;
  }

 private:
  std::thread th_;
  std::atomic<bool> busy_{false}, finished_{false};
  std::atomic<int> done_{0}, total_{0};
  BatchSummary summary_;
};

// Imagens (nao .ntbc) de uma pasta, recursivamente, em ordem estavel.
[[nodiscard]] inline std::vector<fs::path> listImages(const fs::path& dir) {
  std::vector<fs::path> out;
  std::error_code ec;
  if (!fs::is_directory(dir, ec)) return out;
  for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->is_regular_file(ec) && isCompressibleImage(it->path())) out.push_back(it->path());
  }
  std::sort(out.begin(), out.end());
  return out;
}

// Estado unico do editor: o lote em andamento, a fila (importacoes e "Compress all") e a ultima mensagem de status.
// So a thread principal mexe em pending/running/status; o thread de trabalho so le a copia que recebeu.
struct Service {
  BatchJob job;
  std::vector<fs::path> pending;     // esperando o lote atual acabar
  std::vector<fs::path> running;     // arquivos do lote em andamento (para recarregar as texturas ao fim)
  BatchSummary last;                 // ultimo resultado
  bool hasLast = false;
};
inline Service& service() { static Service s; return s; }

// Enfileira imagens para comprimir (sem duplicar).
inline void enqueue(const std::vector<fs::path>& files) {
  Service& s = service();
  for (const fs::path& f : files) if (std::find(s.pending.begin(), s.pending.end(), f) == s.pending.end()) s.pending.push_back(f);
}

}  // namespace editor::ntbc_import
