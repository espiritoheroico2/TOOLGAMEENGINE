// Q-216 (Sprite Editor) e Q-217 (Mesh Editor): cache de imagens que nao guarda falha para sempre, troca de pixels sem vazar
// textura, ferramentas de pintura na coluna esquerda e rig de estudio do Mesh Editor.
#include "test_summary.hpp"
#include "mesh_studio_rig.hpp"
#include "sprite_editor_panel.hpp"
#include "view_painter.hpp"

#include <cmath>
#include <cstdio>
#include <map>
#include <string>

namespace {

int gFailures = 0;
void Check(bool ok, const char* what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what); }
}

// Sink de mentira: so conta o que o cache pede.
class FakeSink final : public editor::sui::UiGpuSink {
public:
  int created = 0, updated = 0, destroyed = 0;
  std::map<std::uint32_t, std::pair<int, int>> live;
  std::uint32_t next = 1;
  std::uint32_t generation() const override { return 7; }
  bool setSlice(std::uint32_t, int, int, const std::uint8_t*, bool) override { return true; }
  bool hasSlice(std::uint32_t) const override { return false; }
  std::uint32_t createDynamic(int w, int h, const std::uint8_t*) override { ++created; live[next] = {w, h}; return next++; }
  void updateDynamic(std::uint32_t id, const std::uint8_t*) override { if (live.count(id)) ++updated; }
  void destroyDynamic(std::uint32_t id) override { if (live.erase(id)) ++destroyed; }
  bool dynamicSize(std::uint32_t id, int& w, int& h) const override {
    const auto it = live.find(id);
    if (it == live.end()) return false;
    w = it->second.first; h = it->second.second;
    return true;
  }
  void bindView(std::uint32_t, std::uint32_t, bool) override {}
  bool drawPacket(const ToolEngine::SpriteUi::Rendering::FramePacket&) override { return true; }
  bool drawGeometry(const editor::sui::UiVertex*, int, const int*, int, std::uint32_t, bool,
                    const ToolEngine::SpriteUi::Rendering::ClipRectGPU*) override { return true; }
};

}  // namespace

int main() {
  namespace ev = editor::view;
  // --- ImageCache: falha nao fica para sempre; replace atualiza sem vazar ---
  {
    FakeSink sink;
    int attempts = 0;
    bool fileExists = false;
    ev::ImageCache& cache = ev::ImageCache::get();
    cache.clear();
    cache.setLoader([&](const std::string&, ev::ImagePixels& px, std::string* err) {
      ++attempts;
      if (!fileExists) { if (err) *err = "missing"; return false; }
      px.w = 2; px.h = 2; px.rgba.assign(16, 200);
      return true;
    }, [](const std::string&) {});
    Check(cache.gpuTexture(sink, "a.png").id == 0 && attempts == 1, "arquivo ausente: placeholder (id 0)");
    Check(cache.gpuTexture(sink, "a.png").id == 0 && attempts == 1, "falha recente nao relê o disco todo quadro");
    fileExists = true;
    cache.invalidate("a.png");   // import / imagem nova
    const auto g = cache.gpuTexture(sink, "a.png");
    Check(g.id != 0 && g.w == 2 && g.h == 2 && attempts == 2, "depois de invalidate a imagem carrega");
    std::vector<std::uint8_t> px(16, 10);
    cache.replace(nullptr, "a.png", px, 2, 2);
    Check(sink.updated == 1 && cache.gpuTexture(sink, "a.png").id == g.id, "replace do mesmo tamanho reenvia pixels na mesma textura");
    std::vector<std::uint8_t> big(4 * 4 * 4, 10);
    cache.replace(nullptr, "a.png", big, 4, 4);
    const auto g2 = cache.gpuTexture(sink, "a.png");
    Check(sink.destroyed == 1 && sink.live.size() == 1, "replace com tamanho novo libera a textura velha");
    Check(g2.id != 0 && g2.w == 4 && g2.h == 4 && attempts == 2, "tamanho novo vem dos pixels em memoria, nao do disco");
    cache.replace(nullptr, "missing.png", px, 2, 2);   // caminho desconhecido: nada acontece
    Check(sink.live.size() == 1, "replace de caminho desconhecido nao cria nada");
    cache.invalidate("a.png");
    Check(sink.live.empty(), "invalidate libera a textura");
    cache.clear();
  }
  // --- Sprite Editor: ferramentas de pintura na coluna esquerda ---
  {
    namespace sp = editor::sprite_editor_panel;
    namespace ts = editor::tool_shell;
    const auto& reg = sp::toolRegistry();
    int paintLeft = 0, paintOther = 0;
    for (const auto& t : reg) {
      if (t.kind != ts::ToolKind::Paint) continue;
      if (t.side == ts::Zone::Left) ++paintLeft; else ++paintOther;
    }
    Check(paintLeft == 7 && paintOther == 0, "lapis, pincel, borracha, balde, conta-gotas, linha e retangulo na coluna esquerda");
    Check(ts::validateRegistry(reg.data(), reg.size()), "registro do Sprite Editor continua valido");
  }
  // --- Mesh Editor: rig de estudio fixo ---
  {
    std::vector<tool::Light> lights;
    tool::Vec3 amb{};
    const int k = editor::mesh_studio::fillRig(lights, amb);
    Check(k == 0 && lights.size() == 2, "rig de estudio: chave + preenchimento");
    Check(lights[0].type == tool::LightType::Directional && !lights[0].castShadow && !lights[1].castShadow, "luzes do estudio sao direcionais e sem sombra");
    Check(lights[1].intensity < lights[0].intensity, "preenchimento mais fraco que a chave");
    Check(std::fabs(amb.x - 0.25f) < 1e-6f && amb.y == amb.x && amb.z == amb.x, "ambiente do estudio 0,25");
  }
  return editor::tests::finish(gFailures);
}
