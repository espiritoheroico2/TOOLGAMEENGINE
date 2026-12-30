#pragma once
// Face sob o clique, em qualquer ponto dela. Antes o modo Face so aceitava clique a 8 px do marcador central.
//
// A conta e feita em coordenadas homogeneas: resolve [A B C] * b = (px, py, 1) com A, B, C = (x, y, w) de cada vertice.
// O ponto esta dentro quando os tres b sao >= 0, e 1/w vale a soma deles. Assim nao depende da convencao de profundidade
// e uma face que passa atras da camera (comum ao editar na Scene) continua clicavel na parte visivel.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace editor::mesh_face_pick {

struct Clip { float x = 0.f, y = 0.f, w = 0.f; };

// Malha projetada no quadro. O retangulo (x0, y0, width, height) e a imagem na janela.
struct Data {
  std::vector<Clip> verts;
  std::vector<std::uint32_t> idx;
  std::vector<std::uint8_t> hidden;
  float x0 = 0.f, y0 = 0.f, width = 0.f, height = 0.f;
};

// Triangulo mais perto da camera sob o ponto da janela, ou -1.
inline int triangleAt(const Data& d, float px, float py) {
  if (d.width <= 0.f || d.height <= 0.f) return -1;
  if (px < d.x0 || py < d.y0 || px > d.x0 + d.width || py > d.y0 + d.height) return -1;
  const float nx = (px - d.x0) / d.width * 2.f - 1.f, ny = 1.f - (py - d.y0) / d.height * 2.f;
  int best = -1;
  float bestInvW = 0.f;   // 1/w: maior = mais perto; atras da camera e negativo
  for (std::size_t t = 0; t + 2 < d.idx.size(); t += 3) {
    const std::size_t tri = t / 3;
    if (tri < d.hidden.size() && d.hidden[tri] != 0) continue;   // oculto nao bloqueia a face visivel de tras
    if (d.idx[t] >= d.verts.size() || d.idx[t + 1] >= d.verts.size() || d.idx[t + 2] >= d.verts.size()) continue;
    // Vertices relativos ao ponto: x - nx*w e y - ny*w zeram sobre o raio do clique.
    const Clip& a = d.verts[d.idx[t]];
    const Clip& b = d.verts[d.idx[t + 1]];
    const Clip& c = d.verts[d.idx[t + 2]];
    const float ax = a.x - nx * a.w, ay = a.y - ny * a.w, bx = b.x - nx * b.w, by = b.y - ny * b.w;
    const float cx = c.x - nx * c.w, cy = c.y - ny * c.w;
    const float ea = bx * cy - by * cx, eb = cx * ay - cy * ax, ec = ax * by - ay * bx;
    const float det = a.w * ea + b.w * eb + c.w * ec;
    if (det == 0.f || !std::isfinite(det)) continue;   // de perfil ou degenerado
    const float u = ea / det, v = eb / det, w = ec / det;
    if (u < 0.f || v < 0.f || w < 0.f) continue;
    const float invW = u + v + w;
    if (invW > bestInvW) { bestInvW = invW; best = static_cast<int>(t / 3); }
  }
  return best;
}

}  // namespace editor::mesh_face_pick
