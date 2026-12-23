// Testes do fatiamento por alfa do Sprite Editor (sprite_slicing.hpp, plano 43 escopo 7, A3). Funcao pura, sem janela.
#include "test_summary.hpp"
#include "sprite_slicing.hpp"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

int gFailures = 0;
int gChecks = 0;

void Check(bool ok, const char* what) {
  ++gChecks;
  if (!ok) {
    ++gFailures;
    std::printf("FALHOU: %s\n", what);
  }
}

namespace ss = editor::sprite_slicing;

// Imagem w x h com alfa 0 em tudo, exceto nas celulas marcadas com alfa 255 (um texto "#" por celula opaca).
std::vector<std::uint8_t> canvas(int w, int h, const std::vector<std::pair<int, int>>& opaque) {
  std::vector<std::uint8_t> px(static_cast<std::size_t>(w) * h * 4, 0);
  for (auto [x, y] : opaque) px[(static_cast<std::size_t>(y) * w + x) * 4 + 3] = 255;
  return px;
}

}  // namespace

int main() {
  // Dois blocos 2x2 separados por uma coluna transparente: duas regioes, na ordem da esquerda para a direita.
  {
    const auto img = canvas(5, 2, {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {3, 0}, {4, 0}, {3, 1}, {4, 1}});
    const auto r = ss::alphaSlices(img, 5, 2, 0, 1);
    Check(r.size() == 2, "dois blocos separados viram duas regioes");
    Check(r.size() == 2 && r[0].x == 0 && r[0].w == 2 && r[0].h == 2, "primeira regiao e o bloco da esquerda");
    Check(r.size() == 2 && r[1].x == 3 && r[1].w == 2, "segunda regiao e o bloco da direita");
  }
  // Forma em L conectada pelos 4 vizinhos: uma regiao so (a diagonal nao conta como conexao).
  {
    const auto img = canvas(3, 3, {{0, 0}, {0, 1}, {0, 2}, {1, 2}, {2, 2}});
    const auto r = ss::alphaSlices(img, 3, 3, 0, 1);
    Check(r.size() == 1 && r[0].w == 3 && r[0].h == 3, "L conectada vira uma regiao com a caixa inteira");
  }
  {
    // Duas celulas que so se tocam na diagonal: separadas.
    const auto img = canvas(2, 2, {{0, 0}, {1, 1}});
    Check(ss::alphaSlices(img, 2, 2, 0, 1).size() == 2, "diagonal nao conecta");
  }
  // Alfa abaixo do limite nao conta; minArea descarta pixel solto.
  {
    auto img = canvas(3, 1, {{0, 0}, {2, 0}});
    img[(0 * 3 + 0) * 4 + 3] = 10;   // alfa 10 com limite 128: transparente
    const auto r = ss::alphaSlices(img, 3, 1, 128, 1);
    Check(r.size() == 1 && r[0].x == 2, "alfa abaixo do limite nao vira regiao");
    const auto img2 = canvas(3, 1, {{0, 0}, {2, 0}});
    Check(ss::alphaSlices(img2, 3, 1, 0, 2).empty(), "minArea descarta pixels soltos");
  }
  // Entrada invalida: tamanho do buffer errado ou dimensao zero.
  {
    Check(ss::alphaSlices({1, 2, 3}, 2, 2, 0, 1).empty(), "buffer com tamanho errado nao e lido");
    Check(ss::alphaSlices({}, 0, 0, 0, 1).empty(), "imagem vazia nao tem regioes");
  }

  // Nome com quebra de linha, tab e controle: o JSON tem de sair escapado, sem byte cru de controle.
  {
    ss::SpriteSlice s;
    s.pivots.push_back({"a\nb\tc\x01", 0.5f, 0.5f, true});
    const std::string j = ss::pivotsJson(s);
    Check(j.find('\n') == std::string::npos && j.find('\t') == std::string::npos, "pivo com quebra e tab nao sai com byte cru");
    Check(j.find("a\\nb\\tc\\u0001") != std::string::npos, "pivo com quebra, tab e controle sai escapado no JSON");
  }

  std::printf("\n%d de %d verificacoes passaram\n", gChecks - gFailures, gChecks);
  return gFailures == 0 ? 0 : 1;
}
