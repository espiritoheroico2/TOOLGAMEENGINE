// ToolEngine - Entity Manager (EM1): dono de todas as instancias de malha renderizaveis da cena.
//
// Modulo de render (e nao de cena) porque precisa de Mesh, mesh_simplify e InstanceGPU, que moram em tool/render; o modulo
// `scene` fica abaixo (ecs/events) e nao pode depender de render. Nada aqui conhece o editor nem a GPU: o editor registra e
// atualiza proxies; o GpuRenderer/GpuScene (gpu_scene.hpp) consome o pacote de mudancas (takeUpdates) e mantem a copia na GPU.
//
// Dados (orientado a dados, SoA denso):
//   - Proxy de render = uma instancia desenhavel. Colunas densas: mundo (3x4), parametros de material (96 B),
//     malha, material, grupo, flags e dono (id opaco de quem registrou). Handle estavel = (slot, geracao); remocao por swap com
//     o ultimo (o indice denso muda, o handle nao).
//   - Registro de malhas com cadeia de LOD: LOD0 (original) + LOD1 (~50%) + LOD2 (~20%) por mesh_simplify, gerados UMA vez por
//     malha e guardados juntos numa malha combinada (vertices e indices de todos os niveis; cada nivel tem faixa de indices +
//     baseVertex). Malha pequena (poucos triangulos) ou que nao simplifica fica com um nivel so.
//   - Grupos de render: um grupo por (malha, material). Material aqui = o que muda o estado de desenho (textura de albedo, normal
//     map, dupla face); cor/rugosidade etc. variam por instancia (ProxyParams) e NAO quebram o grupo. Cada grupo tem um draw
//     indireto por LOD.
//   - Mudancas: quem altera um proxy marca sujo (so mundo = kDirtyXform; qualquer outra coisa = kDirtyFull). takeUpdates()
//     entrega a lista compacta de indices densos sujos e zera as marcas. Proxy parado custa zero por quadro.
//
// Limites (EM1/EM2): so transformacao afim (a ultima linha da matriz e sempre 0,0,0,1); um proxy por entidade-peca.
#pragma once
#include "tool/core/handle.hpp"
#include "tool/core/types.hpp"
#include "tool/render/frustum_cull.hpp"
#include "tool/render/instance_batch.hpp"
#include "tool/render/mesh_simplify.hpp"
#include "tool/render/shadow_changes.hpp"
#include "tool/render/soft_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <chrono>
#include <deque>
#include <future>
#include <memory>
#include <unordered_map>
#include <vector>

namespace tool::render {

using ProxyHandle = Handle;                 // handle estavel de um proxy (slot + geracao)
using EmMeshId = u32;                       // indice no registro de malhas
using EmMaterialId = u32;                   // indice no registro de materiais
using EmGroupId = u32;                      // indice do grupo (malha, material)
inline constexpr u32 kEmNone = 0xFFFFFFFFu;
inline constexpr u32 kEmMaxLods = 4;        // LOD0 + 3 simplificados (50%, 20%, 7% estilo Nanite por distancia)

// Flags de um proxy (coluna `flags`).
enum EmProxyFlags : u32 {
  kProxyVisible = 1u << 0,      // a GPU pode desenhar o proxy (apagado = selecionado/oculto: a CPU o desenha, ou ninguem)
  kProxyCastShadow = 1u << 1,   // projeta sombra
  kProxyStatic = 1u << 2,       // so informativo: nao se move
  kProxySelected = 1u << 3,     // informativo (o editor tira o proxy do desenho da GPU ao selecionar)
  kProxyNoRayTracing = 1u << 4  // fora da cena de ray tracing (nivel de detalhe longe)
};

// Tipos de sujeira de um proxy.
enum EmDirty : u8 { kDirtyXform = 1, kDirtyFull = 2 };

// Parametros de material POR INSTANCIA (iguais aos 24 floats finais de InstanceGPU, na mesma ordem).
struct ProxyParams {
  f32 color[4] = {0.8f, 0.8f, 0.8f, 1.f};
  f32 metallic = 0.f, roughness = 0.5f, receiveShadow = 1.f, pad = 0.f;
  f32 texInfo[4] = {0.f, 0.f, 0.f, 0.f};
  f32 emissive[4] = {0.f, 0.f, 0.f, 0.f};
  f32 fogColor[4] = {0.f, 0.f, 0.f, 0.f};
  f32 fogParams[4] = {0.f, 0.f, 0.f, 0.f};
  bool operator==(const ProxyParams& o) const { return std::memcmp(this, &o, sizeof *this) == 0; }
};
static_assert(sizeof(ProxyParams) == 96 && sizeof(InstanceGPU) == 64 + sizeof(ProxyParams), "ProxyParams deve casar com o fim de InstanceGPU");

// Matriz afim 3x4: 4 colunas x 3 linhas (a quarta linha e sempre 0,0,0,1). Mesma ordem de memoria de Mat4::m[col][linha].
struct Mat34 { f32 c[4][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}}; bool operator==(const Mat34& o) const { return std::memcmp(this, &o, sizeof *this) == 0; } };
inline Mat34 toMat34(const Mat4& m) { Mat34 r; for (int c = 0; c < 4; ++c) for (int k = 0; k < 3; ++k) r.c[c][k] = m.m[c][k]; return r; }
inline Mat4 toMat4(const Mat34& a) { Mat4 r; for (int c = 0; c < 4; ++c) { for (int k = 0; k < 3; ++k) r.m[c][k] = a.c[c][k]; r.m[c][3] = c == 3 ? 1.f : 0.f; } return r; }
// A matriz e afim (ultima linha 0,0,0,1) e finita? O EM so aceita estas; o resto fica no caminho da CPU.
// Chamada por objeto a cada sincronizacao: por isso so UM isfinite (na soma dos 16 valores: NaN ou infinito contamina a soma; uma soma que
// estoura com valores gigantes tambem recusa, o que so manda o objeto para o caminho da CPU).
inline bool isAffineFinite(const Mat4& m) {
  float sum = 0.f;
  for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) sum += m.m[c][r];
  if (!std::isfinite(sum)) return false;
  if (!(std::abs(m.m[0][3]) <= 1e-5f && std::abs(m.m[1][3]) <= 1e-5f && std::abs(m.m[2][3]) <= 1e-5f && std::abs(m.m[3][3] - 1.f) <= 1e-5f)) return false;
  for (int c = 0; c < 3; ++c) {
    const float lenSq = m.m[c][0] * m.m[c][0] + m.m[c][1] * m.m[c][1] + m.m[c][2] * m.m[c][2];
    if (!(lenSq > 1e-12f)) return false;
  }
  return true;
}

// Empacota forca do normal map (0..2) e alpha cutoff (0..1) em UM float exato (24 bits): forcaQ*1024 + cutoffQ, cada metade 0..1023.
// Vai em InstanceGPU.fogParams[3] (sobra do layout de 160 B); o VS do pbr.hlsl desfaz (UnpackNormalCutoff). Fonte unica: o
// GpuRenderer (packMaterialExtra) delega para esta.
inline f32 packMaterialExtra(f32 normalStrength, f32 alphaCutoff) {
  auto q = [](f32 v01) { return static_cast<f32>(static_cast<int>(std::clamp(v01, 0.f, 1.f) * 1023.f + 0.5f)); };
  return q(normalStrength * 0.5f) * 1024.f + q(alphaCutoff);
}
// Empacota hasTex (1b) + shaderMode (4b) + clearcoat (7b: 0..127) + transmission (7b: 0..127) + bits de reflexo SSR (2b) + ssp (1b) + nearest (1b) + alfa da textura (1b, bit 23)
// num float exato (23 bits < 24b mantissa). Os bits de reflexo ficam em 19..20 (kReflShift); ssp em 21; nearest em 22.
// `reflBits` (bit0 = recebe reflexo, bit1 = aparece em reflexos): padrao 3 = objeto comum, que reflete e aparece nos reflexos.
inline constexpr u32 kProxyReflShift = 19u;
inline constexpr u32 kProxySspBit = (1u << 21);
inline constexpr u32 kProxyNearestBit = (1u << 22);
inline constexpr u32 kProxyTexAlphaBit = (1u << 23);   // alfa da textura multiplica o alfa de saida (sprites, so no passe transparente)
inline f32 packShaderInfo(bool hasTex, u8 shaderMode, f32 clearcoat = 0.f, f32 transmission = 0.f, u32 reflBits = 3u, bool sspEnabled = false, bool textureNearest = false, bool texAlpha = false) {
  const int cc = static_cast<int>(std::clamp(clearcoat, 0.f, 1.f) * 127.f + 0.5f);
  const int tr = static_cast<int>(std::clamp(transmission, 0.f, 1.f) * 127.f + 0.5f);
  const int rb = static_cast<int>((reflBits & 3u) << kProxyReflShift);
  const int sb = sspEnabled ? static_cast<int>(kProxySspBit) : 0;
  const int nb = textureNearest ? static_cast<int>(kProxyNearestBit) : 0;
  const int ab = texAlpha ? static_cast<int>(kProxyTexAlphaBit) : 0;
  return static_cast<f32>((hasTex ? 1 : 0) + static_cast<int>(shaderMode & 15u) * 2 + cc * 32 + tr * 4096 + rb + sb + nb + ab);
}
// Troca so os bits de reflexo de um proxy ja empacotado (texInfo.z), sem mexer no resto. Usado pelo EM por camada.
inline void setProxyReflectionBits(ProxyParams& p, u32 reflBits) {
  const u32 v = static_cast<u32>(p.texInfo[2]);   // inteiro exato: somar 0,5 mudaria o valor com o bit 23 ligado
  const u32 keep = v & (((1u << kProxyReflShift) - 1u) | kProxySspBit | kProxyNearestBit | kProxyTexAlphaBit);
  p.texInfo[2] = static_cast<f32>(keep | ((reflBits & 3u) << kProxyReflShift));
}
// Empacota receiveShadow (bit 0) + sssProfileIdx (bits 1..6, 0..63) + clampToRect (bit 7) num float exato (8 bits < 24b mantissa).
// Com sssProfileIdx == 0 devolve exatamente 0.0f ou 1.0f (mantem pbr.hlsl intacto ate Wave 3D ligar SssProfiles).
inline constexpr u32 kClampToRectBit = 1u << 7;   // a leitura da textura nao sai do recorte do sprite
inline f32 packShadowAndSss(bool receiveShadow, u8 sssProfileIdx = 0u, bool clampToRect = false) {
  const u32 idx = static_cast<u32>(sssProfileIdx) & 63u;
  return static_cast<f32>((receiveShadow ? 1u : 0u) | (idx << 1u) | (clampToRect ? kClampToRectBit : 0u));
}
inline u8 unpackSssProfile(f32 packed) {
  const u32 v = static_cast<u32>(std::max(packed, 0.f) + 0.5f);
  return static_cast<u8>((v >> 1u) & 63u);
}
inline bool unpackReceiveShadow(f32 packed) {
  const u32 v = static_cast<u32>(std::max(packed, 0.f) + 0.5f);
  return (v & 1u) != 0u;
}
inline bool unpackClampToRect(f32 packed) { return (static_cast<u32>(std::max(packed, 0.f) + 0.5f) & kClampToRectBit) != 0u; }
inline void setProxySssProfile(ProxyParams& p, bool receiveShadow, u8 sssProfileIdx) {
  p.receiveShadow = packShadowAndSss(receiveShadow, sssProfileIdx, unpackClampToRect(p.receiveShadow));
}
// Textura de albedo/normal utilizavel (carregada e valida): a mesma regra do GpuRenderer::textureFor.
inline bool textureUsable(const Texture* t) { return t && t->valid() && t->id != 0; }

// Parametros por instancia de um Material: a mesma conta de GpuRenderer::makeInstanceGPU (menos a matriz de mundo), para que o caminho
// do Entity Manager desenhe EXATAMENTE como o da lista da CPU. `alpha` = opacidade (1 para opacos).
inline ProxyParams makeProxyParams(const Material& m, f32 alpha = 1.f) {
  ProxyParams p;
  p.color[0] = m.albedo.x; p.color[1] = m.albedo.y; p.color[2] = m.albedo.z; p.color[3] = alpha;
  p.metallic = m.metallic; p.roughness = m.roughness; p.receiveShadow = packShadowAndSss(m.receiveShadow, m.localSss.profileIdx, m.clampToRect);
  const bool tex = textureUsable(m.albedoMap), nrm = textureUsable(m.normalMap);
  p.texInfo[0] = tex ? static_cast<f32>(m.albedoMap->w) : 0.f; p.texInfo[1] = tex ? static_cast<f32>(m.albedoMap->h) : 0.f;
  p.texInfo[2] = packShaderInfo(tex, m.shaderMode, m.clearcoat, m.transmission, 3u, m.sspEnabled, m.textureNearest, m.alphaBlend);
  p.pad = m.uvTiling[0]; p.texInfo[3] = m.uvTiling[1];
  p.emissive[0] = m.emissive.x; p.emissive[1] = m.emissive.y; p.emissive[2] = m.emissive.z; p.emissive[3] = m.uvOffset[0];
  p.fogColor[0] = m.fogColor.x; p.fogColor[1] = m.fogColor.y; p.fogColor[2] = m.fogColor.z; p.fogColor[3] = m.uvOffset[1];
  p.fogParams[0] = m.fogStart; p.fogParams[1] = m.fogEnd; p.fogParams[2] = m.fogAmount;
  p.fogParams[3] = packMaterialExtra(nrm ? m.normalStrength : 0.f, m.alphaCutoff);
  return p;
}

// Faixa de indices de um nivel de LOD dentro da malha combinada.
struct EmMeshLod { u32 firstIndex = 0, indexCount = 0; i32 baseVertex = 0; };

// Ajustes da geracao de LOD. keep = fracao de triangulos que sobra (0..1).
struct EmLodSettings {
  f32 keep1 = 0.50f, keep2 = 0.20f, keep3 = 0.07f;
  u32 minTriangles = 256;       // malha com menos triangulos que isto fica com um nivel so
  u32 maxTriangles = 150000;    // acima disto nao simplifica (o custo da quadrica e alto): um nivel so
};

// Registro de uma malha: a malha combinada (todos os LODs), as faixas e a esfera envolvente (do LOD0, igual a meshSphere do GpuRenderer).
struct EmMeshRecord {
  const Mesh* source = nullptr;                  // malha original (so para identidade; o EM nao a le depois do registro)
  u32 srcRevision = 0; size_t srcVerts = 0, srcIdx = 0;
  Mesh combined;                                  // pos/normal/uv/idx dos niveis, um depois do outro
  EmMeshLod lod[kEmMaxLods];
  u32 lodCount = 1;
  SphereBounds bounds;                            // centro/raio local (valid = false: nunca culla)
  u32 version = 1;                                // sobe quando a geometria combinada e refeita (a GPU sobe de novo)
  u32 refs = 0;                                   // proxies que usam esta malha (so informativo)
};

// Chave de material de um grupo: o que muda o estado de desenho. Ponteiros opacos (o chamador os mantem vivos).
struct EmMaterialKey {
  const void* albedo = nullptr; const void* normal = nullptr; bool doubleSided = false; bool textureNearest = false;
  bool operator==(const EmMaterialKey& o) const {
    return albedo == o.albedo && normal == o.normal && doubleSided == o.doubleSided && textureNearest == o.textureNearest;
  }
};

// Chave de agrupamento de um Material (texturas utilizaveis + dupla face), igual a textureKey do GpuRenderer.
inline EmMaterialKey makeMaterialKey(const Material& m) {
  EmMaterialKey k;
  k.albedo = textureUsable(m.albedoMap) ? static_cast<const void*>(m.albedoMap) : nullptr;
  k.normal = textureUsable(m.normalMap) ? static_cast<const void*>(m.normalMap) : nullptr;
  k.doubleSided = m.doubleSided;
  k.textureNearest = m.textureNearest;
  return k;
}

// Grupo de render: um draw indireto por LOD. `cap` = capacidade (>= count) de cada faixa de indices visiveis; `rangeStart` = onde
// comecam as faixas do grupo no buffer de indices visiveis (lodCount faixas de `cap`, em sequencia). Calculado por layout().
struct EmGroup {
  EmMeshId mesh = kEmNone; EmMaterialId material = kEmNone;
  u32 count = 0, cap = 0, rangeStart = 0;
  u32 singleDense = kEmNone;   // indice denso quando count == 1 (permite frustum skip O(1) na CPU para chunks/terrain tiles)
};

// Pacote de mudancas de um quadro. `full`/`xform` = indices densos a reenviar (inteiro / so a matriz). `rebuild` = mudou tanta
// coisa que e mais barato reenviar tudo (as listas vem vazias). `layoutChanged` = grupos ou faixas mudaram (reenviar a tabela).
struct EmUpdates {
  std::vector<u32> full, xform;
  u32 instanceCount = 0;
  bool rebuild = false, layoutChanged = false, meshesChanged = false;
  bool empty() const { return full.empty() && xform.empty() && !rebuild && !layoutChanged && !meshesChanged; }
};

// Estatisticas (contadores acumulados + estado atual). Os campos da GPU sao preenchidos por quem consome o pacote.
struct EmStats {
  u32 proxies = 0, groups = 0, meshes = 0, materials = 0;
  u64 added = 0, removed = 0, updatesFull = 0, updatesXform = 0, rebuilds = 0;
  u64 uploadBytes = 0;        // bytes enviados a GPU no ultimo quadro (GpuScene)
  u32 visibleLod[kEmMaxLods] = {0, 0, 0, 0};   // distribuicao de LOD do ultimo quadro (so quando lida da GPU: bench/teste)
  double syncMs = 0, scatterMs = 0;
};

class EntityManager {
public:
  EntityManager() : uid_(nextUid()) {}
  EntityManager(const EntityManager&) = delete;
  EntityManager& operator=(const EntityManager&) = delete;

  // Identificador unico desta instancia (nunca repete no processo): a GPU descarta o que guardou se o dono dos proxies trocou.
  u64 uid() const { return uid_; }

  // ---------------------------------------------------------------------------------------------------------------
  // Registro de malhas e materiais
  // ---------------------------------------------------------------------------------------------------------------
  void setLodSettings(const EmLodSettings& s) { lodSettings_ = s; }
  // LODs em segundo plano: a malha entra so com o LOD0 e os niveis simplificados chegam num quadro seguinte (takeUpdates).
  // Sem isto a 1a sincronizacao de uma cena simplificava tudo na thread principal (~650 ms medidos na abertura).
  void setAsyncLods(bool on) { asyncLods_ = on; }
  // Integra os LODs prontos; wait = espera os pendentes (testes e quem precisa da cadeia completa ja).
  void finishLods(bool wait = false) {
    for (std::size_t i = 0; i < lodJobs_.size();) {
      LodJob& j = lodJobs_[i];
      if (!wait && j.fut.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++i; continue; }
      std::vector<Mesh> lods = j.fut.get();
      if (j.id < meshes_.size()) {
        EmMeshRecord& r = meshes_[j.id];
        if (r.version == j.version && r.lodCount == 1 && !lods.empty()) {   // a malha nao foi refeita/liberada enquanto o job rodava
          for (const Mesh& lm : lods) r.lod[r.lodCount++] = appendLod(r.combined, lm, j.withUv);
          ++r.version; r.combined.revision = r.version;
          if (r.refs > 0) shadowChanges_.recordAll();   // a sombra passa a poder usar os LODs novos
          meshesChanged_ = true; ++layoutVersion_;   // lodCount mudou: as faixas dos grupos mudam junto
        }
      }
      lodJobs_[i] = std::move(lodJobs_.back()); lodJobs_.pop_back();
    }
  }
  std::size_t pendingLods() const { return lodJobs_.size(); }
  const EmLodSettings& lodSettings() const { return lodSettings_; }

  // Registra a malha (ou devolve o id ja registrado). Se a mesma malha mudou (revisao/tamanho), a malha combinada e refeita no
  // mesmo id e `version` sobe. Gera os LODs aqui, uma vez (ou so LOD0 se generateLods = false). Malha vazia: kEmNone.
  EmMeshId registerMesh(const Mesh& m, bool generateLods = true) {
    if (m.pos.empty() || m.idx.size() < 3 || m.normal.size() != m.pos.size()) return kEmNone;
    auto it = meshIndex_.find(&m);
    if (it != meshIndex_.end()) {
      EmMeshRecord& r = meshes_[it->second];
      if (r.srcRevision == m.revision && r.srcVerts == m.pos.size() && r.srcIdx == m.idx.size()) return it->second;
      buildMesh(it->second, m, generateLods);
      if (r.refs > 0) shadowChanges_.recordAll();
      meshesChanged_ = true; ++layoutVersion_;
      return it->second;
    }
    EmMeshId id;
    if (!freeMeshes_.empty()) {
      id = freeMeshes_.back();
      freeMeshes_.pop_back();
      ++layoutVersion_;
    } else {
      id = static_cast<EmMeshId>(meshes_.size());
      meshes_.emplace_back();
    }
    buildMesh(id, m, generateLods);
    meshIndex_[&m] = id;
    meshesChanged_ = true;
    return id;
  }
  // Libera uma malha sem proxies ativos (refs == 0), devolvendo a RAM de vertices/indices e reciclando o slot.
  bool releaseMesh(EmMeshId id) {
    if (id >= meshes_.size() || meshes_[id].refs > 0) return false;
    EmMeshRecord& r = meshes_[id];
    if (r.lodCount == 0 && !r.source) return false;   // ja liberada: evita duplicata em freeMeshes_
    if (r.source) {
      auto it = meshIndex_.find(r.source);
      if (it != meshIndex_.end() && it->second == id) meshIndex_.erase(it);
    }
    r.source = nullptr; r.combined = Mesh{}; r.lodCount = 0; r.srcRevision = 0; r.srcVerts = 0; r.srcIdx = 0;
    r.bounds = {};
    for (auto& l : r.lod) l = {};
    ++r.version;
    freeMeshes_.push_back(id);
    meshesChanged_ = true; ++layoutVersion_;
    return true;
  }
  // Esquece a ligacao com uma malha original (ela vai ser destruida): o registro fica, mas um novo registerMesh no mesmo endereco refaz.
  void forgetMeshSource(const Mesh& m) { meshIndex_.erase(&m); }
  const EmMeshRecord& mesh(EmMeshId id) const { return meshes_[id]; }
  u32 meshCount() const { return static_cast<u32>(meshes_.size()); }

  EmMaterialId registerMaterial(const EmMaterialKey& k) {
    const u64 h = hashKey(k);
    auto range = matIndex_.equal_range(h);
    for (auto i = range.first; i != range.second; ++i) if (materials_[i->second] == k) return i->second;
    const EmMaterialId id = static_cast<EmMaterialId>(materials_.size());
    materials_.push_back(k);
    matIndex_.emplace(h, id);
    return id;
  }
  const EmMaterialKey& material(EmMaterialId id) const { return materials_[id]; }
  u32 materialCount() const { return static_cast<u32>(materials_.size()); }

  // ---------------------------------------------------------------------------------------------------------------
  // Proxies
  // ---------------------------------------------------------------------------------------------------------------
  struct ProxyDesc {
    EmMeshId mesh = kEmNone; EmMaterialId material = kEmNone;
    Mat4 world; ProxyParams params; u32 flags = kProxyVisible; u64 owner = 0;
  };

  // Cria um proxy. Malha ou material invalidos: handle nulo. Cresce em O(1) amortizado; reserve() evita realocar em lote.
  ProxyHandle add(const ProxyDesc& d) {
    if (d.mesh == kEmNone || d.mesh >= meshes_.size() || meshes_[d.mesh].lodCount == 0 || d.material == kEmNone || d.material >= materials_.size()) return kNullHandle;
    // Garante capacidade antes de qualquer mutacao (strong exception safety em bad_alloc).
    const size_t nextDense = slotOf_.size() + 1;
    ensureCap(slotOf_, nextDense);
    ensureCap(world_, nextDense);
    ensureCap(params_, nextDense);
    ensureCap(mesh_, nextDense);
    ensureCap(mat_, nextDense);
    ensureCap(group_, nextDense);
    ensureCap(flags_, nextDense);
    ensureCap(owner_, nextDense);
    ensureCap(dirty_, nextDense);
    ensureCap(dirtyList_, dirtyList_.size() + 1);
    if (motion_) { ensureCap(prevWorld_, nextDense); ensureCap(movedAt_, nextDense); }
    if (freeSlots_.empty()) {
      ensureCap(slotGen_, slotGen_.size() + 1);
      ensureCap(slotDense_, slotDense_.size() + 1);
    }
    ensureCap(activeGroups_, groups_.size() + 1);
    const EmGroupId g = groupFor(d.mesh, d.material);
    u32 slot;
    if (!freeSlots_.empty()) { slot = freeSlots_.back(); freeSlots_.pop_back(); }
    else { slot = static_cast<u32>(slotGen_.size()); slotGen_.push_back(0); slotDense_.push_back(kEmNone); }
    const u32 dense = static_cast<u32>(slotOf_.size());
    slotDense_[slot] = dense;
    slotOf_.push_back(slot);
    world_.push_back(toMat34(d.world));
    params_.push_back(d.params);
    mesh_.push_back(d.mesh); mat_.push_back(d.material);
    group_.push_back(g);
    flags_.push_back(d.flags); owner_.push_back(d.owner);
    dirty_.push_back(0);
    if (motion_) { prevWorld_.push_back(world_.back()); movedAt_.push_back(0); }   // objeto novo: anterior = atual (velocidade zero)
    if (++groups_[g].count == 1u) { groups_[g].singleDense = dense; activateGroup(g); }
    else groups_[g].singleDense = kEmNone;
    ++meshes_[d.mesh].refs;
    growCap(g);
    markDirty(dense, kDirtyFull);
    noteShadow(dense);
    ++stats_.added;
    return {slot, slotGen_[slot]};
  }
  void reserve(size_t n) {
    slotOf_.reserve(n); world_.reserve(n); params_.reserve(n); mesh_.reserve(n); mat_.reserve(n);
    group_.reserve(n); flags_.reserve(n); owner_.reserve(n); dirty_.reserve(n); dirtyList_.reserve(n);
    slotDense_.reserve(n); slotGen_.reserve(n);
    if (motion_) { prevWorld_.reserve(n); movedAt_.reserve(n); movedList_.reserve(n); }
  }

  bool alive(ProxyHandle h) const { return h.index < slotGen_.size() && slotGen_[h.index] == h.generation && slotDense_[h.index] != kEmNone; }

  // Remove por swap com o ultimo. O proxy que veio do fim muda de indice denso e fica marcado como sujo (a GPU grava no lugar novo).
  bool remove(ProxyHandle h) {
    if (!alive(h)) return false;
    const u32 d = slotDense_[h.index], last = static_cast<u32>(slotOf_.size()) - 1;
    noteShadow(d);
    const EmGroupId remG = group_[d];
    if (--groups_[remG].count != 1u) {
      groups_[remG].singleDense = kEmNone;
      if (groups_[remG].count == 0u) deactivateGroup(remG);
    } else if (groups_[remG].singleDense == d) {
      groups_[remG].singleDense = kEmNone;
    }
    --meshes_[mesh_[d]].refs;
    slotDense_[h.index] = kEmNone; ++slotGen_[h.index]; freeSlots_.push_back(h.index);
    if (d != last) {
      world_[d] = world_[last]; params_[d] = params_[last]; mesh_[d] = mesh_[last]; mat_[d] = mat_[last];
      group_[d] = group_[last]; flags_[d] = flags_[last]; owner_[d] = owner_[last]; slotOf_[d] = slotOf_[last];
      if (groups_[group_[d]].singleDense == last) groups_[group_[d]].singleDense = d;
      slotDense_[slotOf_[d]] = d;
      dirty_[d] = 0;                  // a marca antiga pertencia ao removido
      markDirty(d, kDirtyFull);       // o movido ocupa um indice novo na GPU
      if (motion_) {                  // a memoria de movimento acompanha o proxy que mudou de indice sem manter entrada velha de d/last
        movedList_.erase(std::remove_if(movedList_.begin(), movedList_.end(), [d, last](u32 idx) { return idx == d || idx == last; }), movedList_.end());
        prevWorld_[d] = prevWorld_[last]; movedAt_[d] = movedAt_[last];
        if (movedAt_[d] == motionTick_) movedList_.push_back(d);
      }
    } else if (motion_) {
      movedList_.erase(std::remove(movedList_.begin(), movedList_.end(), d), movedList_.end());
    }
    world_.pop_back(); params_.pop_back(); mesh_.pop_back(); mat_.pop_back(); group_.pop_back();
    flags_.pop_back(); owner_.pop_back(); slotOf_.pop_back(); dirty_.pop_back();   // entradas velhas na lista de sujos sao ignoradas em takeUpdates
    if (motion_) { prevWorld_.pop_back(); movedAt_.pop_back(); }
    ++stats_.removed;
    return true;
  }

  // Muda so a matriz de mundo. Sem mudanca de bits: nao suja (objeto parado custa zero).
  bool setWorld(ProxyHandle h, const Mat4& w) { return setWorld34(h, toMat34(w)); }
  // `teleport` = salto de posicao (nao e movimento): a matriz anterior vira a nova e o objeto nao conta como "em movimento".
  bool setWorld34(ProxyHandle h, const Mat34& n, bool teleport = false) {
    if (!alive(h)) return false;
    const u32 d = slotDense_[h.index];
    if (n == world_[d]) return false;
    if (motion_) {
      if (teleport) { prevWorld_[d] = n; movedAt_[d] = 0; }
      else if (movedAt_[d] != motionTick_) {   // primeira mudanca neste quadro: guarda a matriz de antes; mudancas seguintes mantem a mesma
        prevWorld_[d] = world_[d]; movedAt_[d] = motionTick_; movedList_.push_back(d);
      }
    }
    noteShadow(d);
    world_[d] = n;
    noteShadow(d);
    markDirty(d, kDirtyXform);
    return true;
  }
  // Muda os parametros de material por instancia e as flags. Sem mudanca: nao suja.
  bool setParams(ProxyHandle h, const ProxyParams& p, u32 flags) {
    if (!alive(h)) return false;
    const u32 d = slotDense_[h.index];
    if (params_[d] == p && flags_[d] == flags) return false;
    params_[d] = p; changeFlags(d, flags);
    markDirty(d, kDirtyFull);
    return true;
  }
  bool setFlags(ProxyHandle h, u32 flags) {
    if (!alive(h)) return false;
    const u32 d = slotDense_[h.index];
    if (flags_[d] == flags) return false;
    changeFlags(d, flags); markDirty(d, kDirtyFull);
    return true;
  }
  // Troca malha e/ou material (muda de grupo).
  bool setMeshMaterial(ProxyHandle h, EmMeshId mesh, EmMaterialId material) {
    if (!alive(h) || mesh >= meshes_.size() || meshes_[mesh].lodCount == 0 || material >= materials_.size()) return false;
    const u32 d = slotDense_[h.index];
    if (mesh_[d] == mesh && mat_[d] == material) return false;
    const EmGroupId oldG = group_[d];
    if (--groups_[oldG].count == 0u) deactivateGroup(oldG);
    groups_[oldG].singleDense = kEmNone;
    --meshes_[mesh_[d]].refs;
    noteShadow(d);
    mesh_[d] = mesh; mat_[d] = material;
    noteShadow(d);
    const EmGroupId g = groupFor(mesh, material);
    group_[d] = g;
    if (++groups_[g].count == 1u) { groups_[g].singleDense = d; activateGroup(g); }
    else groups_[g].singleDense = kEmNone;
    ++meshes_[mesh].refs;
    growCap(g);
    markDirty(d, kDirtyFull);
    return true;
  }
  // Marca tudo como sujo (a GPU refaz as copias, ex.: apos perder os buffers).
  void markAllDirty() { rebuildAll_ = true; }

  // ---------------------------------------------------------------------------------------------------------------
  // Consulta (colunas densas; o indice denso e o indice da instancia no buffer da GPU)
  // ---------------------------------------------------------------------------------------------------------------
  u32 size() const { return static_cast<u32>(slotOf_.size()); }
  u32 denseIndex(ProxyHandle h) const { return alive(h) ? slotDense_[h.index] : kEmNone; }
  EmMeshId meshOf(ProxyHandle h) const { return alive(h) ? mesh_[slotDense_[h.index]] : kEmNone; }
  ProxyHandle handleAt(u32 dense) const { const u32 s = slotOf_[dense]; return {s, slotGen_[s]}; }
  u64 ownerAt(u32 dense) const { return owner_[dense]; }
  u32 flagsAt(u32 dense) const { return flags_[dense]; }
  EmGroupId groupAt(u32 dense) const { return group_[dense]; }
  EmMeshId meshAt(u32 dense) const { return mesh_[dense]; }
  EmMaterialId materialAt(u32 dense) const { return mat_[dense]; }
  const Mat34& worldAt(u32 dense) const { return world_[dense]; }

  // ---- Vetores de movimento (docs/planos/motion_vectors.md, passo 3) ----
  // Memoria da matriz anterior, DESLIGADA por padrao (zero custo e zero memoria): o GpuRenderer liga so quando um consumidor de
  // velocidade existe. Ao ligar, tudo comeca parado (anterior = atual). "Quadro" aqui e o carimbo de advanceMotion(), que o dono
  // chama UMA vez por quadro de jogo (antes das setWorld): varias vistas que desenham o mesmo quadro veem o mesmo estado.
  void setMotionTracking(bool on) {
    if (on == motion_) return;
    motion_ = on; movedList_.clear();
    if (on) { prevWorld_ = world_; movedAt_.assign(world_.size(), 0); }
    else { prevWorld_.clear(); prevWorld_.shrink_to_fit(); movedAt_.clear(); movedAt_.shrink_to_fit(); }
  }
  bool motionTracking() const { return motion_; }
  void advanceMotion() { ++motionTick_; movedList_.clear(); }
  // O proxy mudou de matriz neste quadro (setWorld34 sem teleport depois do ultimo advanceMotion).
  bool movedThisFrame(u32 dense) const { return motion_ && dense < movedAt_.size() && movedAt_[dense] == motionTick_; }
  // Matriz do quadro anterior: so difere da atual se o proxy moveu neste quadro (parado = atual, velocidade de objeto zero).
  const Mat34& prevWorldAt(u32 dense) const { return movedThisFrame(dense) ? prevWorld_[dense] : world_[dense]; }
  // Indices densos que mudaram neste quadro (podem repetir ou ficar velhos depois de remove(): confira com movedThisFrame).
  const std::vector<u32>& movedList() const { return movedList_; }
  // Esfera no mundo, CALCULADA SOB DEMANDA (a mesma conta do culling da GPU, que a recalcula da matriz a cada quadro: nao ha coluna
  // guardada, assim mover um objeto nao paga a conta na CPU). Util para testes e consultas na CPU.
  SphereBounds sphereAt(u32 dense) const { const Mat4 w = toMat4(world_[dense]); return transformSphere(w.m, meshes_[mesh_[dense]].bounds); }
  // Diario de quem faz sombra: o GpuRenderer pergunta por volume e fecha o quadro com endFrame().
  ShadowChanges& shadowChanges() { return shadowChanges_; }
  bool singleGroupSphere(u32 g, SphereBounds& out) const {
    if (g >= groups_.size()) return false;
    const EmGroup& gr = groups_[g];
    if (gr.count != 1u || gr.singleDense >= slotOf_.size() || group_[gr.singleDense] != g) return false;
    out = sphereAt(gr.singleDense);
    return out.valid;
  }
  const ProxyParams& paramsAt(u32 dense) const { return params_[dense]; }
  // Instancia completa de 160 B (mundo 4x4 + parametros): o que a GPU guarda por proxy.
  void fillInstance(u32 dense, InstanceGPU& out) const {
    const Mat4 w = toMat4(world_[dense]);
    std::memcpy(out.world, w.m, sizeof out.world);
    std::memcpy(out.color, &params_[dense], sizeof(ProxyParams));
  }
  // So a matriz 4x4 (16 floats, ordem de memoria de Mat4).
  void fillWorld(u32 dense, f32 out[16]) const { const Mat4 w = toMat4(world_[dense]); std::memcpy(out, w.m, 16 * sizeof(f32)); }

  const std::vector<EmGroup>& groups() const { return groups_; }
  // Ids de grupo com instancias (para desenhar sem pular grupos vazios a cada quadro).
  const std::vector<u32>& activeGroups() const { return activeGroups_; }
  u32 groupCount() const { return static_cast<u32>(groups_.size()); }
  // Remove grupos vazios (count == 0) e remapeia indices densos e lookup; dispara rebuild na GPU.
  void compactGroups() {
    if (activeGroups_.size() == groups_.size()) return;
    const u32 oldN = static_cast<u32>(groups_.size());
    std::vector<u32> remap(oldN, kEmNone);
    std::vector<EmGroup> newGroups;
    newGroups.reserve(activeGroups_.size());
    for (u32 oldG = 0; oldG < oldN; ++oldG) {
      if (groups_[oldG].count == 0u) continue;
      remap[oldG] = static_cast<u32>(newGroups.size());
      EmGroup ng = groups_[oldG];
      ng.singleDense = kEmNone;
      newGroups.push_back(ng);
    }
    for (u32 d = 0; d < static_cast<u32>(group_.size()); ++d) {
      const u32 newG = remap[group_[d]];
      group_[d] = newG;
      if (newGroups[newG].count == 1u) newGroups[newG].singleDense = d;
    }
    groups_ = std::move(newGroups);
    groupIndex_.clear();
    groupIndex_.reserve(groups_.size());
    activeGroups_.resize(groups_.size());
    activePos_.resize(groups_.size());
    for (u32 g = 0; g < static_cast<u32>(groups_.size()); ++g) {
      groupIndex_.emplace((static_cast<u64>(groups_[g].mesh) << 32) | groups_[g].material, g);
      activeGroups_[g] = g;
      activePos_[g] = g;
    }
    rebuildAll_ = true;
    ++layoutVersion_;
  }
  // Total de entradas do buffer de indices visiveis (soma de cap * lodCount). Valido depois de layout().
  u32 visibleCapacity() const { return visCapacity_; }
  u64 layoutVersion() const { return layoutVersion_; }

  // Recalcula as faixas (rangeStart) dos grupos se alguma capacidade ou malha mudou. Devolve true se mudou algo.
  bool layout() {
    if (layoutBuilt_ == layoutVersion_) return false;
    u32 at = 0;
    for (EmGroup& g : groups_) { g.rangeStart = at; at += g.cap * meshes_[g.mesh].lodCount; }
    visCapacity_ = at; layoutBuilt_ = layoutVersion_;
    return true;
  }

  // Entrega o que mudou desde a ultima chamada e zera as marcas. Muita coisa suja (mais da metade e acima de 4096): rebuild.
  void takeUpdates(EmUpdates& out) {
    if (!lodJobs_.empty()) finishLods();
    out.full.clear(); out.xform.clear();
    out.instanceCount = size();
    out.layoutChanged = layout() || layoutReported_ != layoutBuilt_;
    layoutReported_ = layoutBuilt_;
    out.meshesChanged = meshesChanged_; meshesChanged_ = false;
    out.rebuild = rebuildAll_; rebuildAll_ = false;
    const size_t n = dirtyList_.size();
    // So dispara rebuild completo (184 B/instancia) quando mais da metade tem mudanca FULL (criacao/remocao/material);
    // quando os objetos apenas se movem (kDirtyXform), envia apenas as matrizes via scatterXform (80 B/instancia, zero rebuild de grupos).
    if (!out.rebuild && n > 4096 && n > size() / 2) {
      size_t fullN = 0;
      for (u32 d : dirtyList_) if (d < dirty_.size() && (dirty_[d] & kDirtyFull)) ++fullN;
      if (fullN > 4096 && fullN > size() / 2) out.rebuild = true;
    }
    if (out.rebuild) {
      std::fill(dirty_.begin(), dirty_.end(), u8{0}); dirtyList_.clear();
      ++stats_.rebuilds;
      return;
    }
    out.full.reserve(n); out.xform.reserve(n);
    for (u32 d : dirtyList_) {
      if (d >= dirty_.size() || dirty_[d] == 0) continue;     // removido, ou ja entregue (entrada repetida)
      (dirty_[d] & kDirtyFull ? out.full : out.xform).push_back(d);
      dirty_[d] = 0;
    }
    dirtyList_.clear();
    stats_.updatesFull += out.full.size(); stats_.updatesXform += out.xform.size();
  }
  // Quantos proxies estao sujos agora (aproximado: conta entradas da lista, pode ter repetidas).
  size_t pendingUpdates() const { return dirtyList_.size() + (rebuildAll_ ? 1u : 0u); }

  EmStats stats() const { EmStats s = stats_; s.proxies = size(); s.groups = groupCount(); s.meshes = meshCount(); s.materials = materialCount(); return s; }
  EmStats& statsMutable() { return stats_; }

private:
  // Anota onde o proxy faz sombra agora. Chamado antes e depois de cada mudanca: a sombra antiga tambem tem de sair do mapa.
  void noteShadow(u32 d) {
    constexpr u32 kCasts = kProxyVisible | kProxyCastShadow;
    if ((flags_[d] & kCasts) == kCasts && !shadowChanges_.full()) shadowChanges_.record(sphereAt(d));
  }
  void changeFlags(u32 d, u32 flags) {
    if (flags_[d] == flags) return;
    noteShadow(d);
    flags_[d] = flags;
    noteShadow(d);
  }
  ShadowChanges shadowChanges_;

  // Crescimento geometrico (1.5x): reserve(size() + 1) no MSVC evita crescimento exponencial e causa O(N^2).
  template <class V>
  static void ensureCap(V& v, size_t need) {
    if (need <= v.capacity()) return;
    const size_t cur = v.capacity();
    const size_t grown = cur ? (cur + (cur >> 1) + 1) : 16;
    v.reserve(std::max(need, grown));
  }
  static u64 nextUid() { static u64 n = 0; return ++n; }
  static u64 hashKey(const EmMaterialKey& k) {
    u64 h = reinterpret_cast<std::uintptr_t>(k.albedo) * 0x9E3779B97F4A7C15ull;
    h ^= (reinterpret_cast<std::uintptr_t>(k.normal) + 0x7F4A7C15ull + (h << 6) + (h >> 2)) * 0xBF58476D1CE4E5B9ull;
    h ^= (k.doubleSided ? 0x94D049BB133111EBull : 0ull);
    return h ^ (k.textureNearest ? 0xD6E8FEB86659FD93ull : 0ull);
  }

  EmGroupId groupFor(EmMeshId mesh, EmMaterialId mat) {
    const u64 key = (static_cast<u64>(mesh) << 32) | mat;
    auto it = groupIndex_.find(key);
    if (it != groupIndex_.end()) return it->second;
    const EmGroupId g = static_cast<EmGroupId>(groups_.size());
    ensureCap(groups_, groups_.size() + 1);
    ensureCap(activePos_, activePos_.size() + 1);
    groupIndex_.emplace(key, g);   // aloca no mapa antes de alterar os vetores para manter estado integro em bad_alloc
    EmGroup ng; ng.mesh = mesh; ng.material = mat;
    groups_.push_back(ng);
    activePos_.push_back(kEmNone);
    ++layoutVersion_;
    return g;
  }
  void activateGroup(EmGroupId g) {
    if (activePos_[g] != kEmNone) return;
    activePos_[g] = static_cast<u32>(activeGroups_.size());
    activeGroups_.push_back(g);
  }
  void deactivateGroup(EmGroupId g) {
    const u32 pos = activePos_[g];
    if (pos == kEmNone) return;
    const u32 lastG = activeGroups_.back();
    activeGroups_[pos] = lastG;
    activePos_[lastG] = pos;
    activeGroups_.pop_back();
    activePos_[g] = kEmNone;
  }
  // Capacidade com folga (25% + 16, multiplo de 16): evita reorganizar as faixas a cada proxy novo.
  void growCap(EmGroupId g) {
    EmGroup& gr = groups_[g];
    if (gr.count <= gr.cap) return;
    gr.cap = std::max<u32>(((gr.count + gr.count / 4 + 16) + 15u) & ~15u, gr.cap * 2u);
    ++layoutVersion_;
  }
  void markDirty(u32 d, u8 kind) {
    if (dirty_[d] == 0) dirtyList_.push_back(d);
    dirty_[d] |= kind;
  }

  // Esfera envolvente local, mesma conta de GpuRenderer::meshSphere (centro da caixa, raio maximo): o culling da GPU usa a mesma.
  static SphereBounds boundsOf(const Mesh& m) {
    if (m.pos.empty()) return {};
    Vec3 lo = m.pos.front(), hi = m.pos.front();
    auto finite = [](Vec3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); };
    if (!finite(lo)) return {};
    for (const Vec3& p : m.pos) {
      if (!finite(p)) return {};
      lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
      hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    const Vec3 c{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f};
    f32 r2 = 0.f;
    for (const Vec3& p : m.pos) { const Vec3 d = p - c; r2 = std::max(r2, dot(d, d)); }
    const f32 r = std::sqrt(r2);
    if (!std::isfinite(r)) return {};
    return {{c.x, c.y, c.z}, r, true};
  }

  // Anexa um nivel (malha `lm`) a malha combinada e devolve a faixa dele.
  // Cadeia LOD1..3 (cada nivel simplifica o anterior); para quando quase nao simplifica ou falha.
  static std::vector<Mesh> simplifyChain(const Mesh& m, const EmLodSettings& set) {
    std::vector<Mesh> out;
    out.reserve(3);   // prev aponta para out.back(): sem realocar
    const u32 tris = static_cast<u32>(m.idx.size() / 3);
    u32 prevTris = tris;
    const f32 keeps[3] = {set.keep1, set.keep2, set.keep3};
    const f32 hardDeg[3] = {60.f, 75.f, 95.f};   // relaxa quinas internas nos LODs distantes; bordas abertas continuam 100% travadas
    const Mesh* prev = &m;
    for (int k = 0; k < 3; ++k) {
      const f32 relKeep = std::clamp((static_cast<f32>(tris) * keeps[k]) / static_cast<f32>(std::max(1u, prevTris)), 0.05f, 0.9f);
      Mesh s = SimplifyMesh(*prev, relKeep, hardDeg[k]);
      const u32 st = static_cast<u32>(s.idx.size() / 3);
      if (st == 0 || s.normal.size() != s.pos.size() || st * 10u >= prevTris * 9u) break;
      prevTris = st;
      out.push_back(std::move(s));
      prev = &out.back();
    }
    return out;
  }
  static EmMeshLod appendLod(Mesh& dst, const Mesh& lm, bool withUv) {
    EmMeshLod l;
    l.baseVertex = static_cast<i32>(dst.pos.size());
    l.firstIndex = static_cast<u32>(dst.idx.size());
    l.indexCount = static_cast<u32>(lm.idx.size());
    dst.pos.insert(dst.pos.end(), lm.pos.begin(), lm.pos.end());
    dst.normal.insert(dst.normal.end(), lm.normal.begin(), lm.normal.end());
    if (withUv) {
      if (lm.uv.size() == lm.pos.size() * 2) dst.uv.insert(dst.uv.end(), lm.uv.begin(), lm.uv.end());
      else dst.uv.resize(dst.uv.size() + lm.pos.size() * 2, 0.f);
    }
    dst.idx.insert(dst.idx.end(), lm.idx.begin(), lm.idx.end());   // indices locais ao nivel: o baseVertex do draw os desloca
    return l;
  }

  void buildMesh(EmMeshId id, const Mesh& m, bool generateLods = true) {
    EmMeshRecord& r = meshes_[id];
    r.source = &m; r.srcRevision = m.revision; r.srcVerts = m.pos.size(); r.srcIdx = m.idx.size();
    r.bounds = boundsOf(m);
    r.lodCount = 1;
    if (!generateLods) {
      r.combined = m;
      r.lod[0] = {0, static_cast<u32>(m.idx.size()), 0};
    } else {
      r.combined = Mesh{};
      const bool withUv = m.uv.size() == m.pos.size() * 2;
      r.lod[0] = appendLod(r.combined, m, withUv);
      const u32 tris = static_cast<u32>(m.idx.size() / 3);
      if (tris >= lodSettings_.minTriangles && tris <= lodSettings_.maxTriangles) {
        if (!asyncLods_) {
          for (const Mesh& lm : simplifyChain(m, lodSettings_)) r.lod[r.lodCount++] = appendLod(r.combined, lm, withUv);
        } else {
          ++r.version; r.combined.revision = r.version;
          // Copia a fonte: o chamador pode trocar/liberar a malha antes do job acabar.
          lodJobs_.push_back({id, r.version, withUv,
                              std::async(std::launch::async, [src = m, set = lodSettings_] { return simplifyChain(src, set); })});
          return;
        }
      }
    }
    ++r.version;
    r.combined.revision = r.version;
  }

  // --- colunas densas dos proxies ---
  std::vector<u32> slotOf_;           // denso -> slot do handle
  std::vector<Mat34> world_;
  std::vector<Mat34> prevWorld_;   // paralelo a world_; so existe com motion_ (setMotionTracking)
  std::vector<u32> movedAt_;       // paralelo a world_: carimbo (motionTick_) da ultima mudanca de matriz; 0 = nunca
  std::vector<u32> movedList_;
  u32 motionTick_ = 1;
  bool motion_ = false;
  std::vector<ProxyParams> params_;
  std::vector<EmMeshId> mesh_; std::vector<EmMaterialId> mat_; std::vector<EmGroupId> group_;
  std::vector<u32> flags_; std::vector<u64> owner_;
  std::vector<u8> dirty_;
  std::vector<u32> dirtyList_;
  // --- mapa de slots (handle estavel) ---
  std::vector<u32> slotGen_, slotDense_, freeSlots_;
  // --- registros ---
  std::deque<EmMeshRecord> meshes_;   // deque: o endereco de cada registro (e da malha combinada) nao muda ao registrar outra
  std::vector<EmMeshId> freeMeshes_;
  std::unordered_map<const Mesh*, EmMeshId> meshIndex_;
  std::vector<EmMaterialKey> materials_;
  std::unordered_multimap<u64, EmMaterialId> matIndex_;
  std::vector<EmGroup> groups_;
  std::vector<u32> activeGroups_;
  std::vector<u32> activePos_;
  std::unordered_map<u64, EmGroupId> groupIndex_;
  u64 layoutVersion_ = 1, layoutBuilt_ = 0, layoutReported_ = 0;
  u32 visCapacity_ = 0;
  bool meshesChanged_ = false, rebuildAll_ = false;
  EmLodSettings lodSettings_;
  struct LodJob { EmMeshId id; u32 version; bool withUv; std::future<std::vector<Mesh>> fut; };
  std::vector<LodJob> lodJobs_;   // ultimo membro: destruido primeiro, espera os jobs antes do resto sumir
  bool asyncLods_ = false;
  EmStats stats_;
  u64 uid_ = 0;
};

}  // namespace tool::render
