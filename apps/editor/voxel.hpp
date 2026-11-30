// voxel.hpp - Chunks de blocos (estilo Minecraft): geracao da malha, terreno de teste e edicao de blocos.
//
// Um chunk e uma grade 16x16x16 (VoxelChunk). Em vez de uma entidade por bloco, a malha do chunk tem so as faces
// que dao para o ar, separadas por tipo de bloco: cada tipo vira um lote desenhado uma vez por chunk. Um chunk de
// terreno com 500 chunks custa ~500 x 7 desenhos, nao milhoes de cubos. Veja docs/planos/10_FISICA.md para a fisica (nao usada aqui).
#pragma once

#include "components.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

namespace editor {

// Malhas de um chunk, uma por tipo de bloco (cada tipo tem o seu material/cor).
struct ChunkMeshes {
  tool::Mesh byType[kBlockTypes];
  unsigned revision = 0;       // revisao do VoxelChunk usada na construcao
  unsigned meshRevision = 0;   // contador monotonico: sobe em todo rebuild (inclusive por vizinho) para o EntityManager detectar
  float cell = 0.f;            // tamanho do bloco usado na construcao
  bool built = false;
  unsigned faces = 0;          // quads emitidos apos Greedy Meshing (estatistica e testes)
  uint64_t stamp = 0;          // revisoes do proprio chunk e dos vizinhos na construcao (muda = refazer a malha)
};

// Vizinhos nas 6 faces: +x, -x, +y, -y, +z, -z. nullptr = sem vizinho (a borda vira face visivel).
using ChunkNeighbors = std::array<const VoxelChunk*, 6>;

// Gera as faces visiveis de um chunk com 2D Greedy Meshing por fatia:
// mescla faces coplanares adjacentes do mesmo tipo de bloco em quads retangulares maximais (corta ~70-95% dos triangulos).
inline void buildChunkMeshes(const VoxelChunk& c, ChunkMeshes& out, const ChunkNeighbors& nb = ChunkNeighbors{}) {
  ++out.meshRevision;
  for (auto& m : out.byType) { m.pos.clear(); m.normal.clear(); m.idx.clear(); m.uv.clear(); m.revision = out.meshRevision; }
  out.faces = 0;
  const float s = c.cell;
  auto solidAt = [&](int x, int y, int z) -> bool {
    if (x >= 0 && y >= 0 && z >= 0 && x < kChunkSize && y < kChunkSize && z < kChunkSize) return c.at(x, y, z) != 0;
    const int face = x >= kChunkSize ? 0 : x < 0 ? 1 : y >= kChunkSize ? 2 : y < 0 ? 3 : z >= kChunkSize ? 4 : 5;
    const VoxelChunk* o = nb[static_cast<size_t>(face)];
    if (!o || o->cell != c.cell) return false;   // vizinho de outro tamanho nao conta (evita faces erradas)
    auto wrap = [](int v) { return v >= kChunkSize ? v - kChunkSize : v < 0 ? v + kChunkSize : v; };
    return o->at(wrap(x), wrap(y), wrap(z)) != 0;
  };
  unsigned char mask[kChunkSize * kChunkSize];
  for (int axis = 0; axis < 3; ++axis) {
    const int u = (axis + 1) % 3, v = (axis + 2) % 3;
    for (int side = -1; side <= 1; side += 2) {
      float nrm[3] = {0, 0, 0}; nrm[axis] = static_cast<float>(side);
      const tool::Vec3 normal{nrm[0], nrm[1], nrm[2]};
      const int base = side > 0 ? 1 : 0;
      for (int slice = 0; slice < kChunkSize; ++slice) {
        int p[3]; p[axis] = slice;
        bool any = false;
        for (int j = 0; j < kChunkSize; ++j) {
          p[v] = j;
          for (int i = 0; i < kChunkSize; ++i) {
            p[u] = i;
            const unsigned char t = c.at(p[0], p[1], p[2]);
            if (!t) { mask[j * kChunkSize + i] = 0; continue; }
            int n[3] = {p[0], p[1], p[2]}; n[axis] += side;
            const unsigned char exposed = solidAt(n[0], n[1], n[2]) ? 0 : t;
            mask[j * kChunkSize + i] = exposed;
            if (exposed) any = true;
          }
        }
        if (!any) continue;
        for (int j = 0; j < kChunkSize; ++j) {
          for (int i = 0; i < kChunkSize; ++i) {
            const unsigned char t = mask[j * kChunkSize + i];
            if (!t) continue;
            int w = 1;
            while (i + w < kChunkSize && mask[j * kChunkSize + (i + w)] == t) ++w;
            int h = 1;
            while (j + h < kChunkSize) {
              bool rowOk = true;
              for (int k = 0; k < w; ++k) {
                if (mask[(j + h) * kChunkSize + (i + k)] != t) { rowOk = false; break; }
              }
              if (!rowOk) break;
              ++h;
            }
            for (int dj = 0; dj < h; ++dj)
              for (int di = 0; di < w; ++di)
                mask[(j + dj) * kChunkSize + (i + di)] = 0;
            tool::Mesh& m = out.byType[t];
            const float cu[4] = {static_cast<float>(i), static_cast<float>(i + w), static_cast<float>(i + w), static_cast<float>(i)};
            const float cv[4] = {static_cast<float>(j), static_cast<float>(j), static_cast<float>(j + h), static_cast<float>(j + h)};
            tool::u32 vi[4];
            for (int k = 0; k < 4; ++k) {
              float pos[3];
              pos[axis] = static_cast<float>(slice + base) * s;
              pos[u] = cu[k] * s;
              pos[v] = cv[k] * s;
              vi[k] = m.addVtx({pos[0], pos[1], pos[2]}, normal);
            }
            if (side > 0) {
              m.addTri(vi[0], vi[1], vi[2]);
              m.addTri(vi[0], vi[2], vi[3]);
            } else {
              m.addTri(vi[0], vi[2], vi[1]);
              m.addTri(vi[0], vi[3], vi[2]);
            }
            ++out.faces;
          }
        }
      }
    }
  }
  out.revision = c.revision; out.cell = c.cell; out.built = true;
}

// Terreno de teste: colinas suaves, camada de grama em cima, terra abaixo, pedra no fundo. Cada chunk (cx, cz) cobre
// as coordenadas globais de blocos [cx*16, cx*16+16) x [cz*16, cz*16+16); a altura usa so as coordenadas globais,
// entao chunks vizinhos encaixam sem costura.
inline float terrainHeight(int gx, int gz) {
  return 6.f + 3.f * std::sin(static_cast<float>(gx) * 0.35f) * std::cos(static_cast<float>(gz) * 0.27f) + 2.f * std::sin(static_cast<float>(gx + gz) * 0.11f);
}
inline void fillTerrain(VoxelChunk& c, int cx, int cz) {
  for (int x = 0; x < kChunkSize; ++x)
    for (int z = 0; z < kChunkSize; ++z) {
      const int h = static_cast<int>(std::floor(terrainHeight(cx * kChunkSize + x, cz * kChunkSize + z)));
      for (int y = 0; y < kChunkSize; ++y) {
        unsigned char t = 0;
        if (y < h - 3) t = 3;            // pedra
        else if (y < h) t = 2;           // terra
        else if (y == h) t = 1;          // grama (topo)
        c.blocks[VoxelChunk::index(x, y, z)] = t;
      }
    }
  ++c.revision;
}

// Ruido 2D deterministico (value noise + fBM + cristas) para o comando "test chunk: N":
// garante 1 camada base de chao (y = 0) em todo lugar e gera morros, vales e montanhas aleatorias com varias camadas.
inline float chunkHash2D(int x, int z, std::uint32_t seed) {
  std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(z) * 668265263u + seed * 1442695041u;
  h = (h ^ (h >> 13)) * 1274126177u;
  h ^= (h >> 16);
  return static_cast<float>(h & 0x00ffffffu) * (1.f / 16777216.f);
}
inline float chunkValueNoise(float x, float z, std::uint32_t seed) {
  const int ix = static_cast<int>(std::floor(x)), iz = static_cast<int>(std::floor(z));
  const float fx = x - static_cast<float>(ix), fz = z - static_cast<float>(iz);
  const float ux = fx * fx * (3.f - 2.f * fx), uz = fz * fz * (3.f - 2.f * fz);
  const float a = chunkHash2D(ix, iz, seed), b = chunkHash2D(ix + 1, iz, seed);
  const float c = chunkHash2D(ix, iz + 1, seed), d = chunkHash2D(ix + 1, iz + 1, seed);
  return (a + (b - a) * ux) + ((c + (d - c) * ux) - (a + (b - a) * ux)) * uz;
}
// Parametros aleatorios sorteados por geracao para variar bastante o relevo entre execucoes de "test chunk".
struct MountainParams {
  std::uint32_t seed = 1u;
  float freqScale = 1.f;
  float mtnAmp = 14.f;
  float hillAmp = 5.f;
  float warpAmp = 6.f;
  float ox = 0.f, oz = 0.f;
  int maxHeight = 20;
  struct Peak { float x, z, radius, height; };
  Peak peaks[5] = {};
};
inline MountainParams makeRandomMountainParams(std::uint32_t seed, float areaRadius = 40.f, int maxHeight = 20) {
  auto nextU = [&seed]() -> std::uint32_t { seed = seed * 1664525u + 1013904223u; return seed; };
  auto rand01 = [&]() -> float { return static_cast<float>(nextU() >> 8) * (1.f / 16777216.f); };
  MountainParams mp;
  mp.seed = nextU();
  mp.freqScale = 0.65f + rand01() * 0.85f;
  mp.mtnAmp = 9.f + rand01() * 14.f;
  mp.hillAmp = 4.5f + rand01() * 5.5f;
  mp.warpAmp = 3.f + rand01() * 9.f;
  mp.ox = (rand01() - 0.5f) * 2000.f;
  mp.oz = (rand01() - 0.5f) * 2000.f;
  mp.maxHeight = std::max(4, maxHeight);
  for (int i = 0; i < 5; ++i) {
    const float ang = rand01() * 6.2831853f;
    const float dist = i < 2 ? (6.f + rand01() * std::min(14.f, std::max(8.f, areaRadius * 0.5f)))
                             : (10.f + rand01() * std::max(12.f, areaRadius * 0.9f));
    mp.peaks[i] = {std::cos(ang) * dist, std::sin(ang) * dist, 5.f + rand01() * 12.f, 5.f + rand01() * static_cast<float>(mp.maxHeight - 4)};
  }
  return mp;
}
inline int mountainTerrainHeight(int gx, int gz, const MountainParams& mp) {
  const float fx = static_cast<float>(gx), fz = static_cast<float>(gz);
  // Domain warping para quebrar simetrias de grade e criar cordilheiras organicas
  const float wx = (chunkValueNoise((fx + mp.ox) * 0.045f, (fz + mp.oz) * 0.045f, mp.seed ^ 0x13579bdfu) - 0.5f) * mp.warpAmp;
  const float wz = (chunkValueNoise((fx + mp.ox) * 0.045f, (fz + mp.oz) * 0.045f, mp.seed ^ 0x2468ace0u) - 0.5f) * mp.warpAmp;
  const float px = (fx + wx + mp.ox) * mp.freqScale;
  const float pz = (fz + wz + mp.oz) * mp.freqScale;
  const float n1 = chunkValueNoise(px * 0.035f, pz * 0.035f, mp.seed);
  const float n2 = chunkValueNoise(px * 0.085f, pz * 0.085f, mp.seed ^ 0x517cc1b7u);
  const float n3 = chunkValueNoise(px * 0.19f, pz * 0.19f, mp.seed ^ 0x9e3779b9u);
  const float ridge = 1.f - std::fabs(chunkValueNoise(px * 0.03f, pz * 0.03f, mp.seed ^ 0x6c8e9cf5u) * 2.f - 1.f);
  float hVal = ridge * ridge * mp.mtnAmp + (n1 * 0.6f + n2 * 0.28f + n3 * 0.12f) * mp.hillAmp - 1.2f;
  // Picos aleatorios ao redor da origem (0,0)
  for (const auto& pk : mp.peaks) {
    const float dx = fx - pk.x, dz = fz - pk.z;
    const float d2 = dx * dx + dz * dz;
    const float r2 = pk.radius * pk.radius;
    if (d2 < r2) {
      const float t = 1.f - std::sqrt(d2) / pk.radius;
      hVal += pk.height * t * t * (3.f - 2.f * t);
    }
  }
  // Clareira suave bem no ponto 0 (raio ~3 blocos) para manter a origem legivel; camada base y = 0 garantida.
  const float dist0 = std::sqrt(fx * fx + fz * fz);
  const float ring = std::clamp((dist0 - 2.5f) / 8.f, 0.f, 1.f);
  return std::clamp(static_cast<int>(std::floor(hVal * ring)), 0, mp.maxHeight);
}
inline int mountainTerrainHeight(int gx, int gz, std::uint32_t seed) {
  return mountainTerrainHeight(gx, gz, makeRandomMountainParams(seed, 28.f, kChunkSize - 1));
}
inline unsigned fillMountainTerrain(VoxelChunk& c, int cx, int cy, int cz, const MountainParams& mp, int* maxPeakOut = nullptr) {
  unsigned solid = 0;
  const int baseY = cy * kChunkSize;
  const int snowH = std::max(10, mp.maxHeight - 4);
  const int rockH = std::max(6, mp.maxHeight / 2);
  for (int x = 0; x < kChunkSize; ++x)
    for (int z = 0; z < kChunkSize; ++z) {
      const int h = mountainTerrainHeight(cx * kChunkSize + x, cz * kChunkSize + z, mp);
      if (maxPeakOut && h > *maxPeakOut) *maxPeakOut = h;
      for (int y = 0; y < kChunkSize; ++y) {
        const int gy = baseY + y;
        unsigned char t = 0;
        if (gy <= h) {
          if (gy == h) t = (h >= snowH) ? 7 : (h >= rockH ? 3 : 1);
          else if (gy >= h - 2) t = 2;
          else t = 3;
          ++solid;
        }
        c.blocks[VoxelChunk::index(x, y, z)] = t;
      }
    }
  ++c.revision;
  return solid;
}
inline void fillMountainTerrain(VoxelChunk& c, int cx, int cz, std::uint32_t seed) {
  const MountainParams mp = makeRandomMountainParams(seed, 28.f, kChunkSize - 1);
  fillMountainTerrain(c, cx, 0, cz, mp);
}

// Edita um bloco. Sobe a revisao: a malha e refeita na proxima vez que o chunk for desenhado.
inline bool setBlock(VoxelChunk& c, int x, int y, int z, unsigned char type) {
  if (x < 0 || y < 0 || z < 0 || x >= kChunkSize || y >= kChunkSize || z >= kChunkSize || type >= kBlockTypes) return false;
  const int i = VoxelChunk::index(x, y, z);
  if (c.blocks[i] == type) return false;
  c.blocks[i] = type; ++c.revision;
  return true;
}

inline void clearChunk(VoxelChunk& c) {
  for (unsigned char& b : c.blocks) b = 0;
  ++c.revision;
}

inline unsigned solidCount(const VoxelChunk& c) {
  unsigned n = 0;
  for (unsigned char b : c.blocks) n += b != 0;
  return n;
}

} // namespace editor
