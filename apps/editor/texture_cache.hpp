// ToolEngine Editor - compressao nativa das texturas do projeto (BC1/BC4/BC7), com cache em disco.
//
// A imagem abre em RGBA8, como sempre. Uma thread comprime em segundo plano, grava o resultado e troca a textura; nas
// proximas aberturas o cache e lido no lugar da imagem. Comprimir durante a abertura a travaria: um BC7 4096x4096
// leva 5,4 s numa thread (medido em 2026-12-23).
//  * Local: <pasta da imagem>/.cache/<imagem>.<modo>.dds, como o cache de modelos (o export ignora pastas com ponto).
//  * Chave: tamanho e data da imagem e a versao do codificador, nos campos reservados do cabecalho DDS.
//  * Cache velho, corrompido ou que nao grava nunca derruba nada: a imagem original continua valendo.
#pragma once
#include "image_io.hpp"
#include "tool/core/parallel.hpp"
#include "tool/debug/debug.hpp"
#include "tool/render/bc7.hpp"
#include "tool/render/bc_encode.hpp"
#include "tool/render/mipmap.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace editor::texture_cache {

namespace fs = std::filesystem;

enum class Mode { Off, Quality, Memory };   // gravado em project.json: nao reordenar
inline constexpr std::uint32_t kVersion = 1;   // sobe quando o codificador ou os mips mudarem
inline constexpr std::uint32_t kMagic = 0x43544C54u;   // "TLTC"
inline constexpr tool::u32 kMinSide = 64;   // abaixo disso a economia nao paga a perda (icones, pixel art)

struct Stamp {
  std::uint64_t size = 0, time = 0;
  bool operator==(const Stamp&) const = default;
};
inline Stamp stampOf(const fs::path& image) {
  std::error_code ec; Stamp s;
  s.size = static_cast<std::uint64_t>(fs::file_size(image, ec)); if (ec) return {};
  s.time = static_cast<std::uint64_t>(fs::last_write_time(image, ec).time_since_epoch().count()); if (ec) return {};
  return s;
}
inline fs::path cachePath(const fs::path& image, Mode mode) {
  fs::path name = image.filename(); name += mode == Mode::Memory ? ".mem.dds" : ".bc7.dds";
  return image.parent_path() / ".cache" / name;
}
// D3D12 exige lados multiplos de 4 em textura BC; o resto fica em RGBA8.
inline bool eligible(const tool::Texture& t) { return t.hasRgba() && t.w % 4u == 0 && t.h % 4u == 0 && std::min(t.w, t.h) >= kMinSide; }

struct Content { bool gray = true, opaque = true, cutout = true, normal = true; };
// Uma leitura da imagem diz o que ela e: cinza, com alfa, com alfa recortado (so 0 ou 255, na pratica) ou mapa de relevo.
inline Content classify(const tool::Texture& t) {
  const std::size_t n = static_cast<std::size_t>(t.w) * t.h;
  std::size_t soft = 0, unit = 0; std::uint64_t sr = 0, sg = 0;
  Content c;
  for (std::size_t i = 0; i < n; ++i) {
    const tool::u8* p = &t.rgba[i * 4u];
    c.gray &= p[0] == p[1] && p[1] == p[2];
    c.opaque &= p[3] == 255;
    soft += p[3] > 8 && p[3] < 247;
    const float x = p[0] / 127.5f - 1.f, y = p[1] / 127.5f - 1.f, z = p[2] / 127.5f - 1.f;
    unit += z > 0.f && std::abs(x * x + y * y + z * z - 1.f) < 0.12f;
    sr += p[0]; sg += p[1];
  }
  c.cutout = !c.opaque && soft * 20u < n;
  // Ceu azul tambem tem vetores de tamanho 1; num relevo, porem, a media de X e Y fica no zero (128).
  c.normal = unit * 20u >= n * 19u && std::abs(static_cast<double>(sr) / n - 128.0) < 12.0 && std::abs(static_cast<double>(sg) / n - 128.0) < 12.0;
  return c;
}

// Comprime todos os niveis. `stop` interrompe (devolve falso). `out` sai so com blocos: sem a copia RGBA.
inline bool compress(const tool::Texture& in, Mode mode, tool::Texture& out, const std::atomic<bool>& stop) {
  using namespace tool::render;
  if (mode == Mode::Off || !eligible(in)) return false;
  const Content c = classify(in);
  const bool bc4 = c.gray && c.opaque, bc1 = mode == Mode::Memory && c.opaque && !c.normal && !bc4;
  auto encode = bc4 ? &bc::encodeBc4 : bc1 ? &bc::encodeBc1 : &encodeBc7;
  out = tool::Texture{}; out.w = in.w; out.h = in.h;
  auto& levels = bc4 ? out.bc4Mips : bc1 ? out.bc1Mips : out.bc7Mips;
  auto level = [&](const tool::u8* px, tool::u32 w, tool::u32 h) {
    std::vector<tool::u8> all, part;
    for (tool::u32 y = 0; y < h; y += 64) {   // em faixas, para fechar o editor sem esperar a imagem inteira
      if (stop.load(std::memory_order_relaxed)) return false;
      encode(px + static_cast<std::size_t>(y) * w * 4u, w, std::min(64u, h - y), part);
      all.insert(all.end(), part.begin(), part.end());
    }
    levels.push_back(std::move(all));
    return true;
  };
  if (!level(in.rgba.data(), in.w, in.h)) return false;
  for (const MipLevel& m : generateMips(in.rgba.data(), in.w, in.h, c.normal ? MipMode::Normal : c.cutout ? MipMode::AlphaCutoff : MipMode::Color))
    if (!level(m.rgba.data(), m.w, m.h)) return false;
  return true;
}

// DDS com cabecalho DX10. Grava em ".tmp" e renomeia: uma queda no meio nao deixa meio arquivo.
inline bool save(const fs::path& file, const tool::Texture& t, const Stamp& s) {
  const auto& levels = t.hasBc7Mips() ? t.bc7Mips : t.hasBc4Mips() ? t.bc4Mips : t.bc1Mips;
  if (levels.empty()) return false;
  std::uint32_t h[37] = {};
  h[0] = 0x20534444u; h[1] = 124; h[2] = 0x000A1007u; h[3] = t.h; h[4] = t.w;
  h[5] = static_cast<std::uint32_t>(levels[0].size()); h[7] = static_cast<std::uint32_t>(levels.size());
  h[8] = kMagic; h[9] = kVersion; std::memcpy(&h[10], &s, sizeof s);
  h[19] = 32; h[20] = 4; h[21] = 0x30315844u;   // "DX10"
  h[27] = 0x00401008u;
  h[32] = t.hasBc7Mips() ? 98u : t.hasBc4Mips() ? 80u : 71u; h[33] = 3; h[35] = 1;
  std::error_code ec; fs::create_directories(file.parent_path(), ec);
  fs::path tmp = file; tmp += ".tmp";
  {
    std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
    o.write(reinterpret_cast<const char*>(h), sizeof h);
    for (const auto& l : levels) o.write(reinterpret_cast<const char*>(l.data()), static_cast<std::streamsize>(l.size()));
    if (!o.flush()) { o.close(); fs::remove(tmp, ec); return false; }
  }
  fs::rename(tmp, file, ec);
  if (ec) { std::error_code e2; fs::remove(tmp, e2); }
  return !ec;
}

// Le o cache se ele foi feito desta mesma imagem. Data 0 = pacote exportado: copiar ou descompactar o jogo muda a data.
inline bool load(const fs::path& image, Mode mode, tool::Texture& out) {
  if (mode == Mode::Off) return false;
  const fs::path file = cachePath(image, mode);
  std::uint32_t h[14] = {};
  { std::ifstream f(file, std::ios::binary); if (!f.read(reinterpret_cast<char*>(h), sizeof h)) return false; }
  Stamp s; std::memcpy(&s, &h[10], sizeof s);
  Stamp now = stampOf(image);
  if (s.time == 0) now.time = 0;
  if (h[8] != kMagic || h[9] != kVersion || s.size == 0 || !(s == now)) return false;
  return loadImageFile(file.string(), out, nullptr) && out.levels() == h[7];   // arquivo cortado: faltam niveis
}

// Chama fn(caminho) para cada imagem comprimivel da pasta (sem entrar em pastas com ponto).
template <class F> void forEachImage(const fs::path& dir, F&& fn) {
  std::error_code ec;
  for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code e2;
    if (it->path().filename().string().starts_with('.')) { if (it->is_directory(e2)) it.disable_recursion_pending(); continue; }
    std::string ext = it->path().extension().string();
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (it->is_regular_file(e2) && (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp")) fn(it->path());
  }
}

// Exportacao: poe no pacote o cache de cada imagem, para o jogo abrir ja comprimido. Aproveita o cache do projeto e
// grava nele o que faltava. Devolve quantas entraram; falso em `ok` se alguma nao pode ser gravada.
inline std::size_t package(const fs::path& project, const fs::path& out, Mode mode, bool& ok) {
  std::size_t n = 0; ok = true;
  const std::atomic<bool> never{false};
  forEachImage(out, [&](const fs::path& copy) {
    const fs::path image = project / copy.lexically_relative(out);
    tool::Texture t, src;
    if (!load(image, mode, t)) {
      if (!loadImageFile(image.string(), src, nullptr) || !compress(src, mode, t, never)) return;   // pequena ou ilegivel: vai como esta
      (void)save(cachePath(image, mode), t, stampOf(image));   // so acelera a proxima; o pacote abaixo e que vale
    }
    if (save(cachePath(copy, mode), t, {stampOf(copy).size, 0})) ++n; else ok = false;
  });
  return n;
}

// Uma thread, uma textura por vez, sem usar o pool de threads (que e do quadro).
class Compressor {
public:
  struct Done { std::string rel; tool::u64 sourceId = 0; tool::Texture tex; };
  ~Compressor() { stop(); }

  void enqueue(const std::string& rel, const fs::path& image, Mode mode, tool::u64 sourceId) {
    std::lock_guard<std::mutex> g(m_);
    if (stop_) return;
    queue_.push_back({rel, image, mode, sourceId}); ++pending_;
    if (!thread_.joinable()) thread_ = std::thread([this] { loop(); });
    cv_.notify_one();
  }
  std::size_t pending() const { return pending_; }
  // Prontas, entregues juntas quando a fila acaba: cada troca refaz os materiais da cena.
  std::vector<Done> take() {
    if (pending_ != 0) return {};
    std::lock_guard<std::mutex> g(m_);
    return std::exchange(done_, {});
  }
  // Descarta a fila e espera a faixa em curso. Depois disso aceita trabalho novo.
  void stop() {
    { std::lock_guard<std::mutex> g(m_); stop_ = true; queue_.clear(); }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
    thread_ = {}; done_.clear(); pending_ = 0; stop_ = false;
  }

private:
  struct Job { std::string rel; fs::path image; Mode mode = Mode::Off; tool::u64 sourceId = 0; };
  void loop() {
    tool::ParallelPool::inParallelWork() = true;   // parallelFor roda nesta thread, sem prender o pool do quadro
    for (;;) {
      Job j;
      {
        std::unique_lock<std::mutex> l(m_);
        cv_.wait(l, [&] { return stop_ || !queue_.empty(); });
        if (stop_) return;
        j = std::move(queue_.front()); queue_.pop_front();
      }
      Done d{j.rel, j.sourceId, {}};
      const Stamp s = stampOf(j.image);
      tool::Texture src;
      if (loadImageFile(j.image.string(), src, nullptr) && compress(src, j.mode, d.tex, stop_)) {
        d.tex.id = src.id;   // id novo, ainda nao usado por ninguem
        if (!save(cachePath(j.image, j.mode), d.tex, s)) tool::debug().report("TOOL-W165", tool::Severity::Warning, "cache de textura nao gravado (sera refeito na proxima abertura): " + cachePath(j.image, j.mode).string());
        std::lock_guard<std::mutex> g(m_);
        if (!stop_) done_.push_back(std::move(d));
      }
      std::lock_guard<std::mutex> g(m_);
      if (!stop_) --pending_;
    }
  }
  std::mutex m_;
  std::condition_variable cv_;
  std::deque<Job> queue_;
  std::vector<Done> done_;
  std::atomic<std::size_t> pending_{0};
  std::atomic<bool> stop_{false};
  std::thread thread_;
};

} // namespace editor::texture_cache
