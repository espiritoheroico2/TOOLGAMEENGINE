#pragma once

// Operacoes de malha do Mesh Editor (plano 43, B3; decisao D01 do backlog): extrudar faces selecionadas, recalcular
// normais e gravar a malha em OBJ. Sem SDL e sem estado: o host guarda o historico (desfazer/refazer) em arquivos.
//
// Convencao: as faces do Mesh Editor sao os triangulos (idx[3t..3t+2]), com a frente em sentido anti-horario
// visto de fora (ver a checagem de "faces viradas para fora" no selftest).

#include "tool/render/soft_renderer.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace editor::mesh_edit {

// Normal de um triangulo (nao normalizada: o modulo e o dobro da area).
inline tool::Vec3 triangleNormal(const tool::Vec3& a, const tool::Vec3& b, const tool::Vec3& c) {
  const tool::Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
  return {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
}

// Normais por vertice: media das normais das faces que tocam o vertice (ponderada pela area, pelo modulo do produto).
inline void recomputeNormals(tool::Mesh& m) {
  m.normal.assign(m.pos.size(), tool::Vec3{0.f, 0.f, 0.f});
  for (std::size_t t = 0; t + 2 < m.idx.size(); t += 3) {
    const std::uint32_t i0 = m.idx[t], i1 = m.idx[t + 1], i2 = m.idx[t + 2];
    if (i0 >= m.pos.size() || i1 >= m.pos.size() || i2 >= m.pos.size()) continue;
    const tool::Vec3 n = triangleNormal(m.pos[i0], m.pos[i1], m.pos[i2]);
    for (std::uint32_t i : {i0, i1, i2}) { m.normal[i].x += n.x; m.normal[i].y += n.y; m.normal[i].z += n.z; }
  }
  for (tool::Vec3& n : m.normal) {
    const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (len > 1e-12f) { n.x /= len; n.y /= len; n.z /= len; } else { n = {0.f, 1.f, 0.f}; }
  }
}

// Extrude das faces (triangulos) marcadas em `sel` (um byte por triangulo, 1 = selecionado) por `distance` ao longo
// da normal media de cada vertice da regiao. Os triangulos selecionados passam a usar vertices novos no topo; as
// bordas da regiao ganham paredes de dois triangulos. Devolve false (sem mudar m) se nao ha face selecionada,
// a distancia e zero ou os indices estao fora do limite.
inline bool extrudeFaces(tool::Mesh& m, const std::vector<std::uint8_t>& sel, float distance) {
  const std::size_t tris = m.idx.size() / 3;
  if (distance == 0.f || !std::isfinite(distance) || sel.size() < tris) return false;
  std::vector<std::size_t> picked;
  for (std::size_t t = 0; t < tris; ++t) if (sel[t]) picked.push_back(t);
  if (picked.empty()) return false;
  for (std::size_t t : picked)
    for (std::size_t k = 0; k < 3; ++k) if (m.idx[t * 3 + k] >= m.pos.size()) return false;

  // Normal media por vertice da regiao (so as faces selecionadas contam).
  std::map<std::uint32_t, tool::Vec3> avg;
  for (std::size_t t : picked) {
    const tool::Vec3 n = triangleNormal(m.pos[m.idx[t * 3]], m.pos[m.idx[t * 3 + 1]], m.pos[m.idx[t * 3 + 2]]);
    for (std::size_t k = 0; k < 3; ++k) {
      tool::Vec3& a = avg[m.idx[t * 3 + k]];
      a.x += n.x; a.y += n.y; a.z += n.z;
    }
  }
  // Vertice novo para cada vertice da regiao, deslocado pela normal media (normalizada).
  std::map<std::uint32_t, std::uint32_t> copyOf;
  for (auto& [v, n] : avg) {
    const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    tool::Vec3 dir = len > 1e-12f ? tool::Vec3{n.x / len, n.y / len, n.z / len} : tool::Vec3{0.f, 1.f, 0.f};
    const tool::Vec3 p = m.pos[v];
    copyOf[v] = static_cast<std::uint32_t>(m.pos.size());
    m.pos.push_back({p.x + dir.x * distance, p.y + dir.y * distance, p.z + dir.z * distance});
  }
  // Arestas direcionadas da regiao (a->b na ordem do triangulo). Aresta sem a oposta na regiao e borda: gera parede.
  std::map<std::pair<std::uint32_t, std::uint32_t>, int> directed;
  for (std::size_t t : picked)
    for (std::size_t k = 0; k < 3; ++k) directed[{m.idx[t * 3 + k], m.idx[t * 3 + (k + 1) % 3]}]++;
  std::vector<std::uint32_t> walls;
  for (const auto& [e, count] : directed) {
    if (directed.count({e.second, e.first})) continue;   // aresta interna (vizinhos na regiao)
    const std::uint32_t a = e.first, b = e.second, a2 = copyOf[a], b2 = copyOf[b];
    // Parede (a, b, b') e (a, b', a'): normal para fora da regiao quando a face e anti-horaria por fora.
    walls.insert(walls.end(), {a, b, b2, a, b2, a2});
  }
  // Os triangulos selecionados passam a usar os vertices de cima.
  for (std::size_t t : picked)
    for (std::size_t k = 0; k < 3; ++k) m.idx[t * 3 + k] = copyOf[m.idx[t * 3 + k]];
  m.idx.insert(m.idx.end(), walls.begin(), walls.end());
  m.uv.clear();   // as coordenadas de textura nao acompanham o extrude; a malha volta a usar a UV padrao
  recomputeNormals(m);
  ++m.revision;
  return true;
}

// Texto OBJ da malha (v, vn e f com indices 1-based). Usa as normais da malha. Vale para importObj.
inline std::string toObj(const tool::Mesh& m) {
  std::string out = "# ToolEngine Mesh Editor\n";
  char buf[160];
  for (const tool::Vec3& p : m.pos) {
    std::snprintf(buf, sizeof buf, "v %.6g %.6g %.6g\n", static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z));
    out += buf;
  }
  const bool hasNormals = m.normal.size() == m.pos.size();
  if (hasNormals) for (const tool::Vec3& n : m.normal) {
    std::snprintf(buf, sizeof buf, "vn %.6g %.6g %.6g\n", static_cast<double>(n.x), static_cast<double>(n.y), static_cast<double>(n.z));
    out += buf;
  }
  for (std::size_t t = 0; t + 2 < m.idx.size(); t += 3) {
    const unsigned a = m.idx[t] + 1u, b = m.idx[t + 1] + 1u, c = m.idx[t + 2] + 1u;
    if (hasNormals) std::snprintf(buf, sizeof buf, "f %u//%u %u//%u %u//%u\n", a, a, b, b, c, c);
    else std::snprintf(buf, sizeof buf, "f %u %u %u\n", a, b, c);
    out += buf;
  }
  return out;
}

} // namespace editor::mesh_edit
