// ToolEngine - Particulas: geracao dos dados de render (sem desenhar). Para cada particula viva sai um quad de billboard
// em um buffer contiguo (QuadInstance, 32 bytes) pronto para upload como instance buffer. Os quads de um chunk ficam
// em um trecho proprio do buffer (offsets por chunk), entao cada chunk pode ser preenchido em paralelo.
// Billboard 3D: todos os quads usam os eixos right/up da camera (ficam paralelos ao plano da imagem).
// Variante 2D: quads no plano XY (eixos fixos, sem camera), com z = planeZ.
#pragma once
#include <cmath>
#include <cstring>
#include <vector>

#include "tool/core/parallel.hpp"
#include "tool/particles/system.hpp"

namespace tool::particles {

// Instancia de um quad: centro no mundo, tamanho (lado), rotacao no plano, cor RGBA8 (alfa ja multiplicado pelo campo
// de alfa), indice do material e temperatura (para shaders de fogo).
struct QuadInstance {
  f32 cx, cy, cz;
  f32 size;
  f32 rot;        // radianos, no plano do quad
  u32 color;      // RGBA8 (R no byte baixo)
  u32 material;   // indice do material do efeito
  f32 temp;
};
static_assert(sizeof(QuadInstance) == 32, "QuadInstance deve ter 32 bytes para upload direto");

// Orientacao do quad: eixos right/up (unitarios) e a direcao para onde a camera olha (forward).
struct QuadView {
  f32 right[3] = {1, 0, 0};
  f32 up[3] = {0, 1, 0};
  f32 forward[3] = {0, 0, -1};
  bool is2D = false;
  f32 planeZ = 0;   // so no modo 2D

  // Billboard voltado para a camera: usa os eixos da camera (right, up e forward devem ser unitarios e ortogonais).
  static QuadView billboard(const f32 right[3], const f32 up[3], const f32 forward[3]) {
    QuadView v;
    for (int k = 0; k < 3; ++k) { v.right[k] = right[k]; v.up[k] = up[k]; v.forward[k] = forward[k]; }
    return v;
  }
  // Quads no plano XY, sem camera.
  static QuadView plane2D(f32 z = 0) { QuadView v; v.is2D = true; v.planeZ = z; return v; }
};

// Resultado: buffer contiguo de quads + parametros do efeito para o renderer.
struct QuadBatch {
  QuadView view;
  ShaderKind shader = ShaderKind::Alpha;
  f32 emissive = 0;
  f32 soft = 0;                          // distancia do fade suave perto de superficies (m); 0 = desligado
  bool lit = true;                       // material: false = a malha brilha com a propria cor (so as malhas usam isto)
  std::vector<QuadInstance> quads;       // um por particula viva, chunks em sequencia
  std::vector<u32> chunkOffset;          // primeiro quad de cada chunk (tamanho = chunks + 1)
};

// Multiplica canal a canal duas cores RGBA8 (R no byte baixo). Com b = branco (255 em tudo) devolve a propria a.
inline u32 mulRgba(u32 a, u32 b) {
  u32 out = 0;
  for (int k = 0; k < 4; ++k) {
    const u32 ca = (a >> (8 * k)) & 0xffu, cb = (b >> (8 * k)) & 0xffu;
    out |= ((ca * cb + 127u) / 255u) << (8 * k);
  }
  return out;
}

// Empacotamento de 32 bits em QuadInstance::material (0 = fumaca simples: sem erosao e sem luz):
//   [1:0]   shaderMode (0 = volumetrico/fumaca, 1 = blackbody fogo, 2 = faisca/liquido esticado, 3 = residuo em superficie)
//   [9:2]   noiseSeed  (8 bits)
//   [17:10] stretchAspect (billboard: 1.0..8.0) ou wetness (residuo: 0..1) (8 bits)
//   [30:18] kind/flags (13 bits):
//           - billboard: bit0=blackbody, [4:1]=noiseErosion(4b), [8:5]=litStrength(4b), bit9=isLiquid, [12:10]=material&7
//           - residuo:   [2:0]=ResidueKind(3b), [6:3]=roughness(4b)
//   [31]    no de rastro em fita (ribbon.hpp): size = largura, rot = distancia na fita, temp = 1 se liga ao quad seguinte
inline u32 packQuadMaterial(u8 shaderMode, u8 noiseSeed, u8 stretchOrWet, u16 flags13) {
  return (static_cast<u32>(shaderMode) & 3u) |
         ((static_cast<u32>(noiseSeed) & 0xFFu) << 2) |
         ((static_cast<u32>(stretchOrWet) & 0xFFu) << 10) |
         ((static_cast<u32>(flags13) & 0x1FFFu) << 18);
}

inline u32 packBillboardMaterial(const Effect& fx, u32 particleSeed, f32 stretchAspect) {
  const u8 mode = fx.shaderMode & 3u;
  const u8 seed8 = static_cast<u8>(particleSeed & 0xFFu);
  const u8 stretch8 = static_cast<u8>(std::clamp((stretchAspect - 1.0f) / 7.0f, 0.0f, 1.0f) * 255.0f + 0.5f);
  const u16 bb = (fx.blackbody || mode == 1u) ? 1u : 0u;
  const u16 ero4 = static_cast<u16>(std::clamp(fx.noiseErosion, 0.0f, 1.0f) * 15.0f + 0.5f);
  const u16 lit4 = fx.lit ? static_cast<u16>(std::clamp(fx.litStrength / 2.0f, 0.0f, 1.0f) * 15.0f + 0.5f) : 0u;
  const u16 liq = (mode == 2u && fx.shader == ShaderKind::Alpha) ? 1u : 0u;
  const u16 mat3 = static_cast<u16>(fx.material & 0x7u);
  const u16 flags13 = static_cast<u16>(bb | (ero4 << 1) | (lit4 << 5) | (liq << 9) | (mat3 << 10));
  return packQuadMaterial(mode, seed8, stretch8, flags13);
}

inline u32 packResidueMaterial(u8 kind, u8 noiseSeed, f32 wetness, f32 roughness) {
  const u8 wet8 = static_cast<u8>(std::clamp(wetness, 0.0f, 1.0f) * 255.0f + 0.5f);
  const u16 rough4 = static_cast<u16>(std::clamp(roughness, 0.0f, 1.0f) * 15.0f + 0.5f);
  const u16 flags13 = static_cast<u16>((static_cast<u16>(kind) & 7u) | ((rough4 & 0xFu) << 3));
  return packQuadMaterial(3u, noiseSeed, wet8, flags13);
}

// Codifica normal unitaria em 28 bits octaedricos (14+14) dentro de f32 nao-NaN (expoente 0x80..0x8F) para QuadInstance::temp.
inline f32 packNormalOcta30(Vec3 n) {
  const f32 len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
  if (len > 1e-6f) { n.x /= len; n.y /= len; n.z /= len; } else { n = {0.0f, 1.0f, 0.0f}; }
  const f32 invL1 = 1.0f / (std::fabs(n.x) + std::fabs(n.y) + std::fabs(n.z));
  f32 ox = n.x * invL1, oy = n.y * invL1;
  if (n.z < 0.0f) {
    const f32 tx = (1.0f - std::fabs(oy)) * (ox >= 0.0f ? 1.0f : -1.0f);
    const f32 ty = (1.0f - std::fabs(ox)) * (oy >= 0.0f ? 1.0f : -1.0f);
    ox = tx; oy = ty;
  }
  const u32 qx = static_cast<u32>(std::clamp((ox * 0.5f + 0.5f) * 16383.0f + 0.5f, 0.0f, 16383.0f));
  const u32 qy = static_cast<u32>(std::clamp((oy * 0.5f + 0.5f) * 16383.0f + 0.5f, 0.0f, 16383.0f));
  const u32 bits = 0x40000000u | (qx & 0x3FFFu) | ((qy & 0x3FFFu) << 14);
  f32 out = 0.0f;
  std::memcpy(&out, &bits, sizeof(f32));
  return out;
}

// Preenche `out` (nao escreve alem de c.count itens) com os quads do chunk.
inline void buildChunkQuads(const Chunk& c, const Effect& fx, const QuadView& view, QuadInstance* out) {
  const u32 n = c.count;
  const f32 z = view.planeZ;
  const bool flat = view.is2D;
  const bool doStretch = fx.velStretch > 0.0f;
  for (u32 i = 0; i < n; ++i) {
    QuadInstance& q = out[i];
    q.cx = c.px[i]; q.cy = c.py[i]; q.cz = flat ? z : c.pz[i];
    q.size = c.size[i];
    f32 rot = c.rot[i];
    f32 aspect = 1.0f;
    if (doStretch) {
      const f32 vr = c.vx[i] * view.right[0] + c.vy[i] * view.right[1] + c.vz[i] * view.right[2];
      const f32 vu = c.vx[i] * view.up[0] + c.vy[i] * view.up[1] + c.vz[i] * view.up[2];
      const f32 proj = std::sqrt(vr * vr + vu * vu);
      if (proj > 1e-4f) {
        rot = std::atan2(vu, vr);
        aspect = 1.0f + std::min(7.0f, proj * fx.velStretch);
      }
    }
    q.rot = rot;
    const u32 col = mulRgba(c.color[i], fx.tint);   // material: tint multiplica a cor da particula (branco nao muda)
    const f32 a = std::min(1.0f, std::max(0.0f, c.alpha[i]));
    const u32 a8 = static_cast<u32>(static_cast<f32>(col >> 24) * a + 0.5f);
    q.color = (col & 0x00FFFFFFu) | (a8 << 24);
    q.material = packBillboardMaterial(fx, c.seed[i], aspect);
    q.temp = c.temp[i];
  }
}

// Sangue, respingo e poca espalham ao bater, e secam: escurecem e perdem o brilho.
struct LiquidLook { f32 size = 1.0f, light = 1.0f, wet = 1.0f; };
inline LiquidLook liquidLook(const SurfaceResidue& r) {
  constexpr f32 kDrySeconds = 25.0f;
  if (r.kind < static_cast<u8>(ResidueKind::Blood)) return {};
  const f32 dry = std::clamp(r.age / kDrySeconds, 0.0f, 1.0f);
  return {1.0f - 0.55f * std::exp(-9.0f * r.age), 1.0f - 0.5f * dry, 1.0f - 0.8f * dry};
}

// Gera quads alinhados a superficie (offset +0.005 m ao longo da normal contra z-fighting) para todos os residuos ativos.
inline void buildResidueQuads(const ParticleSystem& s, std::vector<QuadInstance>& out) {
  out.clear();
  const size_t n = s.residueCount();
  if (n == 0) return;
  out.reserve(n);
  constexpr f32 kSurfaceOffset = 0.005f;
  for (size_t i = 0; i < n; ++i) {
    const SurfaceResidue& r = s.residueAt(i);
    if (r.age >= r.lifetime) continue;
    f32 fade = 1.0f;
    if (r.fadeOut > 1e-5f) {
      const f32 fadeStart = std::max(0.0f, r.lifetime - r.fadeOut);
      if (r.age > fadeStart) {
        fade = std::clamp(1.0f - (r.age - fadeStart) / std::max(1e-5f, r.lifetime - fadeStart), 0.0f, 1.0f);
      }
    }
    if (fade <= 0.0f) continue;
    Vec3 nrm = r.normal;
    const f32 nl = std::sqrt(nrm.x * nrm.x + nrm.y * nrm.y + nrm.z * nrm.z);
    if (nl > 1e-6f) { nrm.x /= nl; nrm.y /= nl; nrm.z /= nl; } else { nrm = {0.0f, 1.0f, 0.0f}; }
    QuadInstance q{};
    q.cx = r.pos.x + nrm.x * kSurfaceOffset;
    q.cy = r.pos.y + nrm.y * kSurfaceOffset;
    q.cz = r.pos.z + nrm.z * kSurfaceOffset;
    const LiquidLook look = liquidLook(r);
    q.size = std::max(0.01f, r.radius * 2.0f * look.size);
    q.rot = r.rot;
    q.color = packColor(r.color[0] * look.light, r.color[1] * look.light, r.color[2] * look.light, r.color[3] * fade);
    q.material = packResidueMaterial(r.kind, static_cast<u8>(r.seed & 0xFFu), r.wetness * look.wet, r.roughness);
    q.temp = packNormalOcta30(nrm);
    out.push_back(q);
  }
}

// Gera os quads de todas as particulas vivas do sistema. `parallel` preenche os chunks em paralelo.
inline void buildQuads(const ParticleSystem& s, const QuadView& view, QuadBatch& batch, bool parallel = true) {
  const ParticlePool& pool = s.pool();
  const u32 nc = pool.chunkCount();
  batch.view = view;
  batch.shader = s.effect().shader;
  batch.emissive = s.effect().emissive;
  batch.soft = s.effect().soft;
  batch.lit = s.effect().lit;
  batch.chunkOffset.assign(static_cast<size_t>(nc) + 1, 0);
  for (u32 c = 0; c < nc; ++c) batch.chunkOffset[c + 1] = batch.chunkOffset[c] + pool.chunk(c).count;
  batch.quads.resize(batch.chunkOffset[nc]);
  auto fill = [&](size_t b, size_t e) {
    for (size_t c = b; c < e; ++c)
      buildChunkQuads(pool.chunk(static_cast<u32>(c)), s.effect(), view, batch.quads.data() + batch.chunkOffset[c]);
  };
  if (parallel && nc > 1) parallelFor(nc, 1, fill);
  else if (nc > 0) fill(size_t{0}, size_t{nc});
}

// Auxiliar da ordenacao por profundidade (reaproveitado entre quadros: sem alocar em regime).
struct QuadSortScratch {
  std::vector<u32> bucket;   // balde de cada quad
  std::vector<u32> count;    // contagem por balde (depois, deslocamento)
};

// Ordena os quads de TRAS para FRENTE (o mais longe primeiro), pela profundidade ao longo de `fwd` a partir de `eye`.
// Ordenacao aproximada em O(n): 1024 baldes lineares entre a menor e a maior profundidade (estavel dentro do balde).
// Serve para o blend alfa (o aditivo nao precisa de ordem). `out` recebe o resultado; `in` nao muda.
inline void sortQuadsBackToFront(const std::vector<QuadInstance>& in, const f32 eye[3], const f32 fwd[3],
                                 std::vector<QuadInstance>& out, QuadSortScratch& sc) {
  constexpr u32 kBuckets = 1024;
  const size_t n = in.size();
  out.resize(n);
  if (n == 0) return;
  sc.bucket.resize(n);
  f32 lo = 1e30f, hi = -1e30f;
  for (size_t i = 0; i < n; ++i) {
    const QuadInstance& q = in[i];
    const f32 d = (q.cx - eye[0]) * fwd[0] + (q.cy - eye[1]) * fwd[1] + (q.cz - eye[2]) * fwd[2];
    // Guarda a profundidade temporariamente como bits no vetor de baldes (reinterpretacao sem aliasing: memcpy).
    std::memcpy(&sc.bucket[i], &d, sizeof(f32));
    lo = std::min(lo, d); hi = std::max(hi, d);
  }
  const f32 span = hi - lo;
  const f32 scale = span > 1e-6f ? static_cast<f32>(kBuckets - 1) / span : 0.0f;
  sc.count.assign(kBuckets + 1, 0);
  for (size_t i = 0; i < n; ++i) {
    f32 d; std::memcpy(&d, &sc.bucket[i], sizeof(f32));
    const u32 b = static_cast<u32>((hi - d) * scale);   // mais longe (d maior) = balde menor = desenha primeiro
    sc.bucket[i] = std::min(b, kBuckets - 1);
    ++sc.count[sc.bucket[i] + 1];
  }
  for (u32 b = 0; b < kBuckets; ++b) sc.count[b + 1] += sc.count[b];
  for (size_t i = 0; i < n; ++i) out[sc.count[sc.bucket[i]]++] = in[i];
}

// Cantos do quad no mundo (ordem: inferior-esquerdo, inferior-direito, superior-direito, superior-esquerdo), com a
// rotacao aplicada. Util para renderer em CPU e para testes.
inline void quadCorners(const QuadView& v, const QuadInstance& q, f32 out[4][3]) {
  const f32 h = q.size * 0.5f, cs = std::cos(q.rot), sn = std::sin(q.rot);
  f32 r[3], u[3];
  for (int k = 0; k < 3; ++k) {
    r[k] = (v.right[k] * cs + v.up[k] * sn) * h;
    u[k] = (-v.right[k] * sn + v.up[k] * cs) * h;
  }
  const f32 sx[4] = {-1, 1, 1, -1}, sy[4] = {-1, -1, 1, 1};
  const f32 c[3] = {q.cx, q.cy, q.cz};
  for (int i = 0; i < 4; ++i)
    for (int k = 0; k < 3; ++k) out[i][k] = c[k] + sx[i] * r[k] + sy[i] * u[k];
}

} // namespace tool::particles
